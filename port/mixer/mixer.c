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

/* Band-limited resampling (docs/linux.md 2.4): a Kaiser-windowed sinc of BH_MIX_TAPS taps, tabulated at
 * BH_MIX_PHASES fractional positions (linearly interpolated between them), cut off at 0.44 of the lower of
 * the source's and the output's rate: flat to 0.38 of that rate, -0.4 dB at 0.40, -6 dB at 0.44, and images
 * 62 dB down or more from 0.5 (74 dB from 0.6). Close to Wine's dsound (its 66-tap FIR: -0.4 dB at 0.40,
 * -4 dB at 0.42, 75 dB or more down from 0.48), where linear interpolation lost 1.4 dB at 0.25 of a 22050 Hz
 * sample's rate, 3-5 dB from 0.35 to 0.5, and left its images 7-27 dB down. */
#define BH_MIX_TAPS 32
#define BH_MIX_PHASES 256
#define BH_MIX_CUTOFF 0.44
#define BH_MIX_KAISER_BETA 6.0
static float sinc_table[BH_MIX_PHASES + 1][BH_MIX_TAPS];

static double bessel_i0(double x) {
    double sum = 1.0, term = 1.0;
    int k;

    for (k = 1; k < 40; k++) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

/* sinc_table[p][k]: the weight of the frame k - (TAPS / 2 - 1) frames from the one before the position, when
 * the position is p / PHASES of a frame past it. Each phase's weights sum to 1 (DC passes unchanged). */
static void sinc_init(void) {
    const double pi = 3.14159265358979323846, half = BH_MIX_TAPS / 2;
    int p, k;

    for (p = 0; p <= BH_MIX_PHASES; p++) {
        double sum = 0.0, w[BH_MIX_TAPS];

        for (k = 0; k < BH_MIX_TAPS; k++) {
            double x = (k - (half - 1)) - (double)p / BH_MIX_PHASES, t = 2.0 * BH_MIX_CUTOFF * x, r = x / half;
            double s = t == 0.0 ? 1.0 : sin(pi * t) / (pi * t);

            w[k] = r <= -1.0 || r >= 1.0 ? 0.0 : s * bessel_i0(BH_MIX_KAISER_BETA * sqrt(1.0 - r * r));
            sum += w[k];
        }
        for (k = 0; k < BH_MIX_TAPS; k++) {
            sinc_table[p][k] = (float)(w[k] / sum);
        }
    }
}

static void mix_init(void) {
    pthread_mutexattr_t a;

    sinc_init();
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

/* The frame at index i of a source as floats; outside the data, the wrapped frame of a looping source or
 * silence. */
static void read_frame_at(const bh_mix_source *s, long i, long count, float *l, float *r) {
    if (i < 0 || i >= count) {
        if (!s->looping) {
            *l = *r = 0.0f;
            return;
        }
        i %= count;
        if (i < 0) {
            i += count;
        }
    }
    read_frame(s, (unsigned)i, l, r);
}

/* The windowed sinc's value x frames from the centre (|x| < TAPS / 2), from the table. */
static float kernel_at(double x) {
    double u = x < 0 ? -x : x, c = ceil(u), f = (c - u) * BH_MIX_PHASES;
    int k = (int)c + BH_MIX_TAPS / 2 - 1, p = (int)f;
    float a, b;

    if (k < 0 || k >= BH_MIX_TAPS) {
        return 0.0f;
    }
    if (p >= BH_MIX_PHASES) {
        p = BH_MIX_PHASES - 1;
    }
    a = sinc_table[p][k];
    b = sinc_table[p + 1][k];
    return a + (b - a) * (float)(f - p);
}

/* One output frame of source s at its position: band-limited interpolation of its frames around it. */
static void interpolate(const bh_mix_source *s, unsigned long long pos, long count, unsigned long long step, float *l,
                        float *r) {
    long at = (long)(pos >> 32), first = at - (BH_MIX_TAPS / 2 - 1), k;
    double frac = (double)(unsigned)pos * (1.0 / 4294967296.0);
    float sl = 0.0f, sr = 0.0f, fl, fr;

    if (step <= (1ull << 32)) {
        /* Up to the output's rate: the source's own band. */
        double fp = frac * BH_MIX_PHASES;
        int p = (int)fp;
        float t = (float)(fp - p);
        const float *w0, *w1;

        if (p >= BH_MIX_PHASES) {
            p = BH_MIX_PHASES - 1;
        }
        w0 = sinc_table[p];
        w1 = sinc_table[p + 1];
        if (first >= 0 && first + BH_MIX_TAPS <= count && s->bits == 16 && s->channels == 1) {
            const short *d = (const short *)s->data + first;

            for (k = 0; k < BH_MIX_TAPS; k++) {
                sl += d[k] * (w0[k] + (w1[k] - w0[k]) * t);
            }
            *l = *r = sl * (1.0f / 32768.0f);
            return;
        }
        for (k = 0; k < BH_MIX_TAPS; k++) {
            float w = w0[k] + (w1[k] - w0[k]) * t;

            read_frame_at(s, first + k, count, &fl, &fr);
            sl += fl * w;
            sr += fr * w;
        }
    } else {
        /* Above it: the sinc stretched to the output's band, over proportionally more frames. */
        double scale = 4294967296.0 / (double)step, reach = (BH_MIX_TAPS / 2) / scale, norm = 0.0;
        long lo = at - (long)ceil(reach) + 1, hi = at + (long)ceil(reach);

        for (k = lo; k <= hi; k++) {
            float w = kernel_at(((double)(k - at) - frac) * scale);

            norm += w;
            read_frame_at(s, k, count, &fl, &fr);
            sl += fl * w;
            sr += fr * w;
        }
        if (norm != 0.0) {
            sl = (float)(sl / norm);
            sr = (float)(sr / norm);
        }
    }
    *l = sl;
    *r = sr;
}

/* Mixes one source into out; 1 when a one-shot reached its end. A source at the output's rate, on a whole
 * frame, is copied; any other is resampled by interpolate. */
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
        float l, r;

        while (s->pos >= end) {
            if (!s->looping) {
                return 1;
            }
            s->pos -= end;
        }
        if (step == (1ull << 32) && (unsigned)s->pos == 0) {
            read_frame(s, (unsigned)(s->pos >> 32), &l, &r);
        } else {
            interpolate(s, s->pos, (long)count, step, &l, &r);
        }
        out[2 * i] += l * (g0 + d0 * i);
        out[2 * i + 1] += r * (g1 + d1 * i);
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
