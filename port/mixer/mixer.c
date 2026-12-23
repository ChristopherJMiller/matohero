/* The port's audio mixer (mixer.h; docs/linux.md 2.4). Ours. */
#include "mixer.h"

#include <SDL3/SDL.h>

#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../shim/shim.h"

static pthread_mutex_t mix_mutex;
static pthread_once_t mix_once = PTHREAD_ONCE_INIT;
static bh_mix_source *active[BH_MIX_MAX_SOURCES];
static int active_count;
static unsigned long long frames_rendered;
static int started;
static unsigned long long log_every;
static float log_peak;

struct bh_mix_queue {
    unsigned rate, channels;
    float *ring; /* capacity frames of channels floats */
    unsigned capacity, head, count;
    unsigned long long pos; /* the read position within the ring's first frame, 32.32 (fraction only) */
    unsigned long long played;
    float gain, cur_gain;
    bh_mix_queue *next;
};
static bh_mix_queue *queues;

static void mix_init(void) {
    pthread_mutexattr_t a;

    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&mix_mutex, &a);
    pthread_mutexattr_destroy(&a);
}

void bh_mix_lock(void) {
    pthread_once(&mix_once, mix_init);
    pthread_mutex_lock(&mix_mutex);
}

void bh_mix_unlock(void) {
    pthread_mutex_unlock(&mix_mutex);
}

/* Levels */

float bh_mix_volume_gain(long millibels) {
    if (millibels <= -10000) {
        return 0.0f;
    }
    if (millibels >= 0) {
        return 1.0f;
    }
    return (float)pow(10.0, (double)millibels / 2000.0);
}

void bh_mix_pan_gains(long volume, long pan, float gain[2]) {
    gain[0] = bh_mix_volume_gain(volume - (pan > 0 ? pan : 0));
    gain[1] = bh_mix_volume_gain(volume + (pan < 0 ? pan : 0));
}

/* Wine 11.0's DSOUND_Calc3DBuffer for a stereo output (dlls/dsound/sound3d.c, LGPL-2.1+; the angle
 * computation and the speaker law re-written here, not copied): the azimuth from the angle to the
 * listener's left (front x top) and to its front, then the two speakers at -90 and +90 degrees. */
void bh_mix_3d_gains(float x, float y, float z, float gain[2]) {
    const double pi = 3.14159265358979323846;
    double r = sqrt((double)x * x + (double)y * y + (double)z * z), angle, a;

    if (r == 0.0) {
        angle = 0.0;
    } else {
        double c_left = -x / r, c_front = z / r;

        angle = acos(c_left < -1.0 ? -1.0 : c_left > 1.0 ? 1.0 : c_left);
        if (acos(c_front < -1.0 ? -1.0 : c_front > 1.0 ? 1.0 : c_front) > pi / 2) {
            angle = -angle;
        }
        angle -= pi / 2;
        if (angle < -pi) {
            angle += 2 * pi;
        }
    }
    if (angle >= -pi / 2 && angle < pi / 2) {
        a = (angle + pi / 2) / pi;
        gain[0] = (float)sqrt(1.0 - a);
        gain[1] = (float)sqrt(a);
    } else {
        /* Behind: between the right speaker and the left one, the long way round. */
        if (angle < -pi / 2) {
            angle += 2 * pi;
        }
        a = (angle - pi / 2) / pi;
        gain[1] = (float)sqrt(1.0 - a);
        gain[0] = (float)sqrt(a);
    }
}

/* Sources */

void bh_mix_play(bh_mix_source *s) {
    bh_mix_lock();
    if (!s->playing) {
        if (active_count < BH_MIX_MAX_SOURCES) {
            s->slot = active_count;
            active[active_count++] = s;
            s->playing = 1;
            /* No ramp up from silence for a new sound: it starts at its level, as DirectSound's do. */
            s->cur_gain[0] = s->gain[0];
            s->cur_gain[1] = s->gain[1];
        } else {
            static int warned;

            if (!warned) {
                warned = 1;
                bh_port_log("mixer: more than %d sources at once; the rest are silent", BH_MIX_MAX_SOURCES);
            }
        }
    }
    bh_mix_unlock();
}

void bh_mix_stop(bh_mix_source *s) {
    bh_mix_lock();
    if (s->playing) {
        int i = s->slot;

        active[i] = active[--active_count];
        active[i]->slot = i;
        s->playing = 0;
    }
    bh_mix_unlock();
}

static unsigned block_bytes(const bh_mix_source *s) {
    return s->channels * (s->bits / 8);
}

unsigned bh_mix_position(const bh_mix_source *s) {
    return (unsigned)(s->pos >> 32) * block_bytes(s);
}

void bh_mix_set_position(bh_mix_source *s, unsigned bytes) {
    unsigned block = block_bytes(s);

    s->pos = block != 0 ? (unsigned long long)(bytes / block) << 32 : 0;
}

static void read_frame(const bh_mix_source *s, unsigned i, float *l, float *r) {
    if (s->bits == 16) {
        const short *p = (const short *)s->data;

        if (s->channels == 2) {
            *l = p[2 * i] * (1.0f / 32768.0f);
            *r = p[2 * i + 1] * (1.0f / 32768.0f);
        } else {
            *l = *r = p[i] * (1.0f / 32768.0f);
        }
    } else {
        const unsigned char *p = s->data;

        if (s->channels == 2) {
            *l = (p[2 * i] - 128) * (1.0f / 128.0f);
            *r = (p[2 * i + 1] - 128) * (1.0f / 128.0f);
        } else {
            *l = *r = (p[i] - 128) * (1.0f / 128.0f);
        }
    }
}

/* Mixes one source into out; 1 when a one-shot reached its end. Linear interpolation between frames. */
static int mix_source(bh_mix_source *s, float *out, int frames) {
    unsigned block = block_bytes(s), count = block != 0 ? s->size / block : 0;
    unsigned long long step = ((unsigned long long)s->rate << 32) / BH_MIX_RATE;
    unsigned long long end = (unsigned long long)count << 32;
    float g0 = s->cur_gain[0], g1 = s->cur_gain[1];
    float d0 = (s->gain[0] - g0) / frames, d1 = (s->gain[1] - g1) / frames;
    int i;

    if (count == 0 || s->data == NULL || (s->bits != 8 && s->bits != 16) || s->channels < 1 || s->channels > 2) {
        return !s->looping;
    }
    for (i = 0; i < frames; i++) {
        unsigned at, next;
        float l0, r0, l1, r1, t;

        while (s->pos >= end) {
            if (!s->looping) {
                return 1;
            }
            s->pos -= end;
        }
        at = (unsigned)(s->pos >> 32);
        next = at + 1 < count ? at + 1 : s->looping ? 0 : at;
        t = (float)(unsigned)s->pos * (1.0f / 4294967296.0f);
        read_frame(s, at, &l0, &r0);
        read_frame(s, next, &l1, &r1);
        out[2 * i] += (l0 + (l1 - l0) * t) * (g0 + d0 * i);
        out[2 * i + 1] += (r0 + (r1 - r0) * t) * (g1 + d1 * i);
        s->pos += step;
    }
    s->cur_gain[0] = s->gain[0];
    s->cur_gain[1] = s->gain[1];
    while (s->pos >= end) {
        if (!s->looping) {
            return 1;
        }
        s->pos -= end;
    }
    return 0;
}

/* Queues */

bh_mix_queue *bh_mix_queue_new(unsigned rate, unsigned channels) {
    bh_mix_queue *q = calloc(1, sizeof(*q));

    if (q == NULL) {
        return NULL;
    }
    q->rate = rate != 0 ? rate : BH_MIX_RATE;
    q->channels = channels == 2 ? 2 : 1;
    q->gain = q->cur_gain = 1.0f;
    bh_mix_lock();
    q->next = queues;
    queues = q;
    bh_mix_unlock();
    return q;
}

void bh_mix_queue_free(bh_mix_queue *q) {
    bh_mix_queue **p;

    if (q == NULL) {
        return;
    }
    bh_mix_lock();
    for (p = &queues; *p != NULL; p = &(*p)->next) {
        if (*p == q) {
            *p = q->next;
            break;
        }
    }
    bh_mix_unlock();
    free(q->ring);
    free(q);
}

void bh_mix_queue_push(bh_mix_queue *q, const float *frames, unsigned count) {
    unsigned i, c = q->channels;

    bh_mix_lock();
    if (q->count + count > q->capacity) {
        unsigned capacity = q->capacity != 0 ? q->capacity : 4096, j;
        float *ring;

        while (capacity < q->count + count) {
            capacity *= 2;
        }
        ring = malloc((size_t)capacity * c * sizeof(float));
        if (ring == NULL) {
            bh_mix_unlock();
            return;
        }
        for (j = 0; j < q->count; j++) {
            memcpy(ring + (size_t)j * c, q->ring + (size_t)((q->head + j) % q->capacity) * c, c * sizeof(float));
        }
        free(q->ring);
        q->ring = ring;
        q->capacity = capacity;
        q->head = 0;
    }
    for (i = 0; i < count; i++) {
        memcpy(q->ring + (size_t)((q->head + q->count + i) % q->capacity) * c, frames + (size_t)i * c, c * sizeof(float));
    }
    q->count += count;
    bh_mix_unlock();
}

void bh_mix_queue_clear(bh_mix_queue *q) {
    bh_mix_lock();
    q->head = q->count = 0;
    q->pos = 0;
    q->played = 0;
    bh_mix_unlock();
}

void bh_mix_queue_set_gain(bh_mix_queue *q, float gain) {
    bh_mix_lock();
    q->gain = gain;
    bh_mix_unlock();
}

unsigned long long bh_mix_queue_played(bh_mix_queue *q) {
    unsigned long long n;

    bh_mix_lock();
    n = q->played;
    bh_mix_unlock();
    return n;
}

unsigned bh_mix_queue_queued(bh_mix_queue *q) {
    unsigned n;

    bh_mix_lock();
    n = q->count;
    bh_mix_unlock();
    return n;
}

static void mix_queue(bh_mix_queue *q, float *out, int frames) {
    unsigned long long step = ((unsigned long long)q->rate << 32) / BH_MIX_RATE;
    float g = q->cur_gain, d = (q->gain - g) / frames;
    int i;

    for (i = 0; i < frames && q->count >= 2; i++) {
        const float *a = q->ring + (size_t)q->head * q->channels;
        const float *b = q->ring + (size_t)((q->head + 1) % q->capacity) * q->channels;
        float t = (float)(unsigned)q->pos * (1.0f / 4294967296.0f), gi = g + d * i;
        float l = a[0] + (b[0] - a[0]) * t;
        float r = q->channels == 2 ? a[1] + (b[1] - a[1]) * t : l;

        out[2 * i] += l * gi;
        out[2 * i + 1] += r * gi;
        q->pos += step;
        while ((q->pos >> 32) != 0 && q->count > 0) {
            q->pos -= 1ull << 32;
            q->head = (q->head + 1) % q->capacity;
            q->count--;
            q->played++;
        }
    }
    q->cur_gain = q->gain;
}

/* The mix */

static void render_block(float *out, int frames) {
    int i;
    bh_mix_queue *q;

    memset(out, 0, (size_t)frames * 2 * sizeof(float));
    for (i = 0; i < active_count;) {
        bh_mix_source *s = active[i];
        unsigned from = bh_mix_position(s);
        int stopped = mix_source(s, out, frames);

        if (stopped) {
            /* DirectSound's one-shot at its end: stopped, back at the start. */
            s->pos = 0;
            bh_mix_stop(s);
        } else {
            i++;
        }
        if (s->passed != NULL) {
            s->passed(s, from, stopped ? 0 : bh_mix_position(s), stopped);
        }
    }
    for (q = queues; q != NULL; q = q->next) {
        mix_queue(q, out, frames);
    }
    for (i = 0; i < frames * 2; i++) {
        out[i] = out[i] > 1.0f ? 1.0f : out[i] < -1.0f ? -1.0f : out[i];
    }
    if (log_every != 0) {
        /* BH_MIX_LOG=S: every S seconds of output, the sources playing and the peak since the last line. */
        for (i = 0; i < frames * 2; i++) {
            float a = out[i] < 0 ? -out[i] : out[i];

            log_peak = a > log_peak ? a : log_peak;
        }
        if ((frames_rendered + frames) / log_every != frames_rendered / log_every) {
            int queued = 0;

            for (q = queues; q != NULL; q = q->next) {
                queued++;
            }
            bh_port_log("mixer: %.1f s: %d sources, %d queues, peak %.3f", (double)(frames_rendered + frames) / BH_MIX_RATE,
                        active_count, queued, log_peak);
            log_peak = 0;
        }
    }
    frames_rendered += (unsigned long long)frames;
}

void bh_mix_render(float *out, int frames) {
    bh_mix_lock();
    while (frames > 0) {
        int n = frames < BH_MIX_BLOCK ? frames : BH_MIX_BLOCK;

        render_block(out, n);
        out += 2 * n;
        frames -= n;
    }
    bh_mix_unlock();
}

unsigned long long bh_mix_frames(void) {
    unsigned long long n;

    bh_mix_lock();
    n = frames_rendered;
    bh_mix_unlock();
    return n;
}

/* The output */

static void SDLCALL device_callback(void *userdata, SDL_AudioStream *stream, int additional, int total) {
    float buffer[BH_MIX_BLOCK * 2];

    while (additional > 0) {
        int frames = (additional + 7) / 8;

        if (frames > BH_MIX_BLOCK) {
            frames = BH_MIX_BLOCK;
        }
        bh_mix_render(buffer, frames);
        SDL_PutAudioStreamData(stream, buffer, frames * 8);
        additional -= frames * 8;
    }
}

/* No device: blocks at real time, dropped. */
static void *clock_main(void *arg) {
    float buffer[BH_MIX_BLOCK * 2];
    struct timespec t;
    unsigned long long n = 0;
    long long start;

    clock_gettime(CLOCK_MONOTONIC, &t);
    start = (long long)t.tv_sec * 1000000000ll + t.tv_nsec;
    for (;;) {
        long long due;

        bh_mix_render(buffer, BH_MIX_BLOCK);
        n += BH_MIX_BLOCK;
        due = start + (long long)(n * 1000000000ull / BH_MIX_RATE);
        t.tv_sec = (time_t)(due / 1000000000ll);
        t.tv_nsec = (long)(due % 1000000000ll);
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, NULL);
    }
    return NULL;
}

void bh_mix_start(void) {
    const char *mode = getenv("BH_AUDIO");
    SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, BH_MIX_RATE};
    SDL_AudioStream *stream = NULL;
    pthread_t thread;

    bh_mix_lock();
    if (started) {
        bh_mix_unlock();
        return;
    }
    started = 1;
    if (getenv("BH_MIX_LOG") != NULL) {
        log_every = (unsigned long long)(atof(getenv("BH_MIX_LOG")) * BH_MIX_RATE);
    }
    bh_mix_unlock();
    if (mode == NULL || strcmp(mode, "none") != 0) {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            bh_port_log("mixer: no SDL audio (%s)", SDL_GetError());
        } else if ((stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, device_callback,
                                                       NULL)) == NULL) {
            bh_port_log("mixer: no audio device (%s, driver %s)", SDL_GetError(),
                        SDL_GetCurrentAudioDriver() != NULL ? SDL_GetCurrentAudioDriver() : "none");
        }
    }
    if (stream != NULL) {
        SDL_AudioSpec device;
        int sample_frames = 0;

        SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream), &device, &sample_frames);
        bh_port_log("mixer: SDL audio driver %s, device %s: %d Hz, %d channels, format %#x, %d frames a buffer",
                    SDL_GetCurrentAudioDriver(), SDL_GetAudioDeviceName(SDL_GetAudioStreamDevice(stream)), device.freq,
                    device.channels, (unsigned)device.format, sample_frames);
        SDL_ResumeAudioStreamDevice(stream);
    } else {
        bh_port_log("mixer: no output; the mix runs on a clock of its own and is dropped");
        pthread_create(&thread, NULL, clock_main, NULL);
        pthread_detach(thread);
    }
}
