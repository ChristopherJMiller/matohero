/* DirectSound 8 for the Linux build, stage L1: a silent device (docs/linux.md 1.7, 2.4). Every
 * object the game makes works as DirectSound's does, but nothing is mixed or heard: the mixer and
 * an SDL audio stream come in L3.
 *
 * Why now: SoundVoiceManagerPC::Init returns early when DirectSoundCreate8 fails, but the sample
 * worker (PCSoundSampleWorker -> LoadSample) then calls CreateSoundBuffer on the NULL object, as the
 * original would on a machine without sound. So start-up needs a DirectSound that exists.
 *
 * - Buffers hold their bytes (Lock/Unlock on real memory, wrapping at the end), their volume, pan,
 *   frequency and format. DuplicateSoundBuffer shares the bytes, as DirectSound's do.
 * - Playing runs on the clock: the play position advances at the buffer's byte rate (times its
 *   frequency over the format's), a one-shot stops at its end, a looping buffer wraps. GetStatus
 *   and GetCurrentPosition read it.
 * - Position notifications (the streams, SoundQueue) are signalled by a clock thread as the play
 *   position passes them, every 10 ms.
 * - 3D buffers and the listener (QueryInterface) accept and return their parameters.
 *
 * Objects are C structs whose first member points at the interface's functions in dsound.h's
 * order (the Itanium layout, `this` first, cdecl). */
#include <windows.h>
#include <dsound.h>

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "shim.h"

#define E_NOINTERFACE_ ((HRESULT)0x80004002L)
#define E_NOTIMPL_ ((HRESULT)0x80004001L)
#define DSBCAPS_PRIMARYBUFFER_ 0x00000001
#define DSBCAPS_CTRL3D_ 0x00000010
#define DSBCAPS_CTRLPOSITIONNOTIFY_ 0x00000100
#define DSBSTATUS_PLAYING_ 0x00000001
#define DSBSTATUS_LOOPING_ 0x00000004
#define DSBPLAY_LOOPING_ 0x00000001
#define DSBPN_OFFSETSTOP_ 0xffffffffu

static const GUID iid_3d_buffer = {0x279afa86, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
static const GUID iid_3d_listener = {0x279afa84, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
static const GUID iid_notify = {0xb0210783, 0x89cd, 0x11d0, {0xaf, 0x08, 0x00, 0xa0, 0xc9, 0x25, 0xcd, 0x16}};
static const GUID iid_buffer = {0x279afa85, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
static const GUID iid_buffer8 = {0x6825a449, 0x7524, 0x4d82, {0x92, 0x0f, 0x50, 0xe3, 0x6a, 0xb3, 0xab, 0x1e}};

typedef struct bh_dsbuffer bh_dsbuffer;

/* What a buffer's QueryInterface gives: an interface of the same buffer. */
typedef struct {
    const void *const *vtbl;
    bh_dsbuffer *buffer;
} bh_facet;

typedef struct {
    LONG refs;
    DWORD size;
    unsigned char data[];
} bh_dsdata;

struct bh_dsbuffer {
    const void *const *vtbl;
    LONG refs;
    bh_facet facet_3d, facet_listener, facet_notify;
    bh_dsdata *data;
    DWORD flags;
    WAVEFORMATEX format;
    LONG volume, pan;
    DWORD frequency;
    /* Playing: since when (ns), from where (bytes), looping. */
    int playing, looping;
    unsigned long long started;
    DWORD start_position;
    DSBPOSITIONNOTIFY *notify;
    DWORD notify_count;
    DWORD last_position;
    int listed;
    float position[3], min_distance, max_distance;
    DWORD mode;
    bh_dsbuffer *next;
};

static pthread_mutex_t ds_lock = PTHREAD_MUTEX_INITIALIZER;
static bh_dsbuffer *notified_buffers;
static int clock_started;

static unsigned long long now_ns(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + (unsigned long long)ts.tv_nsec;
}

/* Under ds_lock: bytes played since Play, at the buffer's frequency. */
static unsigned long long played_bytes(bh_dsbuffer *b) {
    unsigned long long rate = b->format.nAvgBytesPerSec;

    if (b->frequency != 0 && b->format.nSamplesPerSec != 0) {
        rate = (unsigned long long)b->format.nBlockAlign * b->frequency;
    }
    return (now_ns() - b->started) * rate / 1000000000ull;
}

/* Under ds_lock: the play position, stopping a one-shot that has reached its end. */
static DWORD play_position(bh_dsbuffer *b) {
    unsigned long long p;

    if (!b->playing || b->data->size == 0) {
        return b->start_position;
    }
    p = b->start_position + played_bytes(b);
    if (b->looping) {
        return (DWORD)(p % b->data->size);
    }
    if (p >= b->data->size) {
        b->playing = 0;
        b->start_position = 0;
        return 0;
    }
    return (DWORD)p;
}

/* Signals the notifications whose offsets the play position passed since the last look. */
static void *clock_main(void *arg) {
    for (;;) {
        bh_dsbuffer *b;

        usleep(10000);
        pthread_mutex_lock(&ds_lock);
        for (b = notified_buffers; b != NULL; b = b->next) {
            DWORD pos, i;

            if (!b->playing) {
                continue;
            }
            pos = play_position(b);
            for (i = 0; i < b->notify_count; i++) {
                DWORD at = b->notify[i].dwOffset;
                int passed = pos >= b->last_position ? at >= b->last_position && at < pos
                                                     : at >= b->last_position || at < pos;

                if (at != DSBPN_OFFSETSTOP_ && passed) {
                    SetEvent(b->notify[i].hEventNotify);
                }
            }
            b->last_position = pos;
        }
        pthread_mutex_unlock(&ds_lock);
    }
    return NULL;
}

/* IUnknown, shared by the buffer and its facets */

static HRESULT buffer_query_interface(bh_dsbuffer *self, const GUID *iid, void **out);

static ULONG buffer_add_ref(bh_dsbuffer *self) {
    return (ULONG)__atomic_add_fetch(&self->refs, 1, __ATOMIC_SEQ_CST);
}

static ULONG buffer_release(bh_dsbuffer *self) {
    LONG refs = __atomic_sub_fetch(&self->refs, 1, __ATOMIC_SEQ_CST);

    if (refs == 0) {
        bh_dsbuffer **p;

        pthread_mutex_lock(&ds_lock);
        for (p = &notified_buffers; *p != NULL; p = &(*p)->next) {
            if (*p == self) {
                *p = self->next;
                break;
            }
        }
        pthread_mutex_unlock(&ds_lock);
        if (__atomic_sub_fetch(&self->data->refs, 1, __ATOMIC_SEQ_CST) == 0) {
            free(self->data);
        }
        free(self->notify);
        free(self);
    }
    return (ULONG)refs;
}

static HRESULT facet_query_interface(bh_facet *self, const GUID *iid, void **out) {
    return buffer_query_interface(self->buffer, iid, out);
}

static ULONG facet_add_ref(bh_facet *self) {
    return buffer_add_ref(self->buffer);
}

static ULONG facet_release(bh_facet *self) {
    return buffer_release(self->buffer);
}

static HRESULT ds_ok(void *self) {
    return DS_OK;
}

static HRESULT ds_not_implemented(void *self) {
    return E_NOTIMPL_;
}

/* IDirectSoundBuffer8 */

static HRESULT buffer_get_caps(bh_dsbuffer *self, DSBCAPS *caps) {
    caps->dwFlags = self->flags;
    caps->dwBufferBytes = self->data->size;
    caps->dwUnlockTransferRate = 0;
    caps->dwPlayCpuOverhead = 0;
    return DS_OK;
}

static HRESULT buffer_get_current_position(bh_dsbuffer *self, DWORD *play, DWORD *write) {
    DWORD pos;

    pthread_mutex_lock(&ds_lock);
    pos = play_position(self);
    pthread_mutex_unlock(&ds_lock);
    if (play != NULL) {
        *play = pos;
    }
    /* DirectSound's write cursor runs about 15 ms ahead of the play cursor. */
    if (write != NULL) {
        *write = self->data->size != 0 ? (pos + self->format.nAvgBytesPerSec * 15 / 1000) % self->data->size : 0;
    }
    return DS_OK;
}

static HRESULT buffer_get_format(bh_dsbuffer *self, WAVEFORMATEX *format, DWORD size, DWORD *written) {
    DWORD n = size < sizeof(WAVEFORMATEX) ? size : (DWORD)sizeof(WAVEFORMATEX);

    if (format != NULL) {
        memcpy(format, &self->format, n);
    }
    if (written != NULL) {
        *written = format != NULL ? n : (DWORD)sizeof(WAVEFORMATEX);
    }
    return DS_OK;
}

static HRESULT buffer_get_volume(bh_dsbuffer *self, LONG *volume) {
    *volume = self->volume;
    return DS_OK;
}

static HRESULT buffer_get_pan(bh_dsbuffer *self, LONG *pan) {
    *pan = self->pan;
    return DS_OK;
}

static HRESULT buffer_get_frequency(bh_dsbuffer *self, DWORD *frequency) {
    *frequency = self->frequency != 0 ? self->frequency : self->format.nSamplesPerSec;
    return DS_OK;
}

static HRESULT buffer_get_status(bh_dsbuffer *self, DWORD *status) {
    pthread_mutex_lock(&ds_lock);
    play_position(self);
    *status = self->playing ? DSBSTATUS_PLAYING_ | (self->looping ? DSBSTATUS_LOOPING_ : 0) : 0;
    pthread_mutex_unlock(&ds_lock);
    return DS_OK;
}

static HRESULT buffer_lock(bh_dsbuffer *self, DWORD offset, DWORD bytes, void **ptr1, DWORD *bytes1, void **ptr2,
                           DWORD *bytes2, DWORD flags) {
    DWORD size = self->data->size;

    if (flags & 2) { /* DSBLOCK_ENTIREBUFFER */
        offset = 0;
        bytes = size;
    } else if (flags & 1) { /* DSBLOCK_FROMWRITECURSOR */
        buffer_get_current_position(self, NULL, &offset);
    }
    if (size == 0 || offset >= size || bytes > size) {
        return DSERR_INVALIDPARAM;
    }
    *ptr1 = self->data->data + offset;
    *bytes1 = offset + bytes <= size ? bytes : size - offset;
    if (ptr2 != NULL) {
        *ptr2 = offset + bytes > size ? self->data->data : NULL;
    }
    if (bytes2 != NULL) {
        *bytes2 = offset + bytes > size ? bytes - *bytes1 : 0;
    }
    return DS_OK;
}

static HRESULT buffer_play(bh_dsbuffer *self, DWORD reserved, DWORD priority, DWORD flags) {
    pthread_mutex_lock(&ds_lock);
    self->start_position = play_position(self);
    self->last_position = self->start_position;
    self->started = now_ns();
    self->playing = 1;
    self->looping = (flags & DSBPLAY_LOOPING_) != 0;
    pthread_mutex_unlock(&ds_lock);
    return DS_OK;
}

static HRESULT buffer_set_current_position(bh_dsbuffer *self, DWORD position) {
    pthread_mutex_lock(&ds_lock);
    self->start_position = self->data->size != 0 ? position % self->data->size : 0;
    self->last_position = self->start_position;
    self->started = now_ns();
    pthread_mutex_unlock(&ds_lock);
    return DS_OK;
}

static HRESULT buffer_set_format(bh_dsbuffer *self, const WAVEFORMATEX *format) {
    self->format = *format;
    self->format.cbSize = 0;
    return DS_OK;
}

static HRESULT buffer_set_volume(bh_dsbuffer *self, LONG volume) {
    self->volume = volume;
    return DS_OK;
}

static HRESULT buffer_set_pan(bh_dsbuffer *self, LONG pan) {
    self->pan = pan;
    return DS_OK;
}

static HRESULT buffer_set_frequency(bh_dsbuffer *self, DWORD frequency) {
    pthread_mutex_lock(&ds_lock);
    /* Keep the position: restart the clock from here at the new rate. */
    self->start_position = play_position(self);
    self->started = now_ns();
    self->frequency = frequency;
    pthread_mutex_unlock(&ds_lock);
    return DS_OK;
}

static HRESULT buffer_stop(bh_dsbuffer *self) {
    pthread_mutex_lock(&ds_lock);
    self->start_position = play_position(self);
    self->playing = 0;
    pthread_mutex_unlock(&ds_lock);
    /* DirectSound signals a DSBPN_OFFSETSTOP notification on Stop. */
    if (self->notify != NULL) {
        DWORD i;

        for (i = 0; i < self->notify_count; i++) {
            if (self->notify[i].dwOffset == DSBPN_OFFSETSTOP_) {
                SetEvent(self->notify[i].hEventNotify);
            }
        }
    }
    return DS_OK;
}

static const void *const buffer_vtbl[] = {
    (void *)buffer_query_interface, (void *)buffer_add_ref, (void *)buffer_release, (void *)buffer_get_caps,
    (void *)buffer_get_current_position, (void *)buffer_get_format, (void *)buffer_get_volume,
    (void *)buffer_get_pan, (void *)buffer_get_frequency, (void *)buffer_get_status,
    (void *)ds_ok, /* Initialize */
    (void *)buffer_lock, (void *)buffer_play, (void *)buffer_set_current_position, (void *)buffer_set_format,
    (void *)buffer_set_volume, (void *)buffer_set_pan, (void *)buffer_set_frequency, (void *)buffer_stop,
    (void *)ds_ok, /* Unlock */
    (void *)ds_ok, /* Restore */
    (void *)ds_not_implemented, /* SetFX */
    (void *)ds_not_implemented, /* AcquireResources */
    (void *)ds_not_implemented, /* GetObjectInPath */
};

/* IDirectSound3DBuffer: the parameters the game sets (position, distances, mode) are kept. */

static HRESULT b3d_get_max_distance(bh_facet *self, float *d) {
    *d = self->buffer->max_distance;
    return DS_OK;
}

static HRESULT b3d_get_min_distance(bh_facet *self, float *d) {
    *d = self->buffer->min_distance;
    return DS_OK;
}

static HRESULT b3d_get_mode(bh_facet *self, DWORD *mode) {
    *mode = self->buffer->mode;
    return DS_OK;
}

static HRESULT b3d_get_position(bh_facet *self, D3DVECTOR *v) {
    v->x = self->buffer->position[0];
    v->y = self->buffer->position[1];
    v->z = self->buffer->position[2];
    return DS_OK;
}

static HRESULT b3d_set_max_distance(bh_facet *self, float d, DWORD apply) {
    self->buffer->max_distance = d;
    return DS_OK;
}

static HRESULT b3d_set_min_distance(bh_facet *self, float d, DWORD apply) {
    self->buffer->min_distance = d;
    return DS_OK;
}

static HRESULT b3d_set_mode(bh_facet *self, DWORD mode, DWORD apply) {
    self->buffer->mode = mode;
    return DS_OK;
}

static HRESULT b3d_set_position(bh_facet *self, float x, float y, float z, DWORD apply) {
    self->buffer->position[0] = x;
    self->buffer->position[1] = y;
    self->buffer->position[2] = z;
    return DS_OK;
}

static const void *const buffer3d_vtbl[] = {
    (void *)facet_query_interface, (void *)facet_add_ref, (void *)facet_release,
    (void *)ds_not_implemented, /* GetAllParameters */
    (void *)ds_not_implemented, /* GetConeAngles */
    (void *)ds_not_implemented, /* GetConeOrientation */
    (void *)ds_not_implemented, /* GetConeOutsideVolume */
    (void *)b3d_get_max_distance, (void *)b3d_get_min_distance, (void *)b3d_get_mode, (void *)b3d_get_position,
    (void *)ds_not_implemented, /* GetVelocity */
    (void *)ds_ok,              /* SetAllParameters */
    (void *)ds_ok,              /* SetConeAngles */
    (void *)ds_ok,              /* SetConeOrientation */
    (void *)ds_ok,              /* SetConeOutsideVolume */
    (void *)b3d_set_max_distance, (void *)b3d_set_min_distance, (void *)b3d_set_mode, (void *)b3d_set_position,
    (void *)ds_ok, /* SetVelocity */
};

/* IDirectSound3DListener: every setting accepted (nothing is panned yet). */
static const void *const listener_vtbl[] = {
    (void *)facet_query_interface, (void *)facet_add_ref, (void *)facet_release,
    (void *)ds_not_implemented, (void *)ds_not_implemented, (void *)ds_not_implemented, (void *)ds_not_implemented,
    (void *)ds_not_implemented, (void *)ds_not_implemented, (void *)ds_not_implemented, /* Get... */
    (void *)ds_ok, (void *)ds_ok, (void *)ds_ok, (void *)ds_ok, (void *)ds_ok, (void *)ds_ok, (void *)ds_ok, /* Set... */
    (void *)ds_ok, /* CommitDeferredSettings */
};

/* IDirectSoundNotify */

static HRESULT notify_set_positions(bh_facet *self, DWORD count, const DSBPOSITIONNOTIFY *positions) {
    bh_dsbuffer *b = self->buffer;
    DSBPOSITIONNOTIFY *copy = count != 0 ? malloc(count * sizeof(*copy)) : NULL;
    pthread_t thread;

    if (count != 0 && copy == NULL) {
        return DSERR_GENERIC;
    }
    if (count != 0) {
        memcpy(copy, positions, count * sizeof(*copy));
    }
    pthread_mutex_lock(&ds_lock);
    free(b->notify);
    b->notify = copy;
    b->notify_count = count;
    if (!b->listed) {
        b->listed = 1;
        b->next = notified_buffers;
        notified_buffers = b;
    }
    if (!clock_started) {
        clock_started = 1;
        pthread_create(&thread, NULL, clock_main, NULL);
        pthread_detach(thread);
    }
    pthread_mutex_unlock(&ds_lock);
    return DS_OK;
}

static const void *const notify_vtbl[] = {
    (void *)facet_query_interface, (void *)facet_add_ref, (void *)facet_release, (void *)notify_set_positions,
};

static HRESULT buffer_query_interface(bh_dsbuffer *self, const GUID *iid, void **out) {
    void *found = NULL;

    if (memcmp(iid, &iid_buffer, sizeof(GUID)) == 0 || memcmp(iid, &iid_buffer8, sizeof(GUID)) == 0) {
        found = self;
    } else if (memcmp(iid, &iid_3d_buffer, sizeof(GUID)) == 0) {
        found = &self->facet_3d;
    } else if (memcmp(iid, &iid_3d_listener, sizeof(GUID)) == 0) {
        found = &self->facet_listener;
    } else if (memcmp(iid, &iid_notify, sizeof(GUID)) == 0) {
        found = &self->facet_notify;
    }
    *out = found;
    if (found == NULL) {
        return E_NOINTERFACE_;
    }
    buffer_add_ref(self);
    return DS_OK;
}

static bh_dsbuffer *new_buffer(bh_dsdata *data, DWORD flags, const WAVEFORMATEX *format) {
    bh_dsbuffer *b = calloc(1, sizeof(*b));

    if (b == NULL) {
        return NULL;
    }
    b->vtbl = buffer_vtbl;
    b->refs = 1;
    b->facet_3d.vtbl = buffer3d_vtbl;
    b->facet_listener.vtbl = listener_vtbl;
    b->facet_notify.vtbl = notify_vtbl;
    b->facet_3d.buffer = b->facet_listener.buffer = b->facet_notify.buffer = b;
    b->data = data;
    b->flags = flags;
    if (format != NULL) {
        b->format = *format;
        b->format.cbSize = 0;
    } else {
        /* The primary buffer's default: 22 kHz, 8-bit, stereo. */
        b->format.wFormatTag = 1;
        b->format.nChannels = 2;
        b->format.nSamplesPerSec = 22050;
        b->format.wBitsPerSample = 8;
        b->format.nBlockAlign = 2;
        b->format.nAvgBytesPerSec = 44100;
    }
    b->max_distance = 1e9f;
    b->min_distance = 1.0f;
    return b;
}

/* IDirectSound8 */

typedef struct {
    const void *const *vtbl;
} bh_dsound;

static HRESULT ds_query_interface(bh_dsound *self, const GUID *iid, void **out) {
    *out = NULL;
    return E_NOINTERFACE_;
}

static ULONG ds_add_ref(bh_dsound *self) {
    return 1;
}

static ULONG ds_release(bh_dsound *self) {
    return 1;
}

static HRESULT ds_create_sound_buffer(bh_dsound *self, const DSBUFFERDESC *desc, void **out, void *outer) {
    DWORD size = desc->dwFlags & DSBCAPS_PRIMARYBUFFER_ ? 0 : desc->dwBufferBytes;
    bh_dsdata *data = calloc(1, sizeof(bh_dsdata) + size);
    bh_dsbuffer *b;

    *out = NULL;
    if (data == NULL) {
        return DSERR_GENERIC;
    }
    data->refs = 1;
    data->size = size;
    b = new_buffer(data, desc->dwFlags, desc->lpwfxFormat);
    if (b == NULL) {
        free(data);
        return DSERR_GENERIC;
    }
    *out = b;
    return DS_OK;
}

static HRESULT ds_get_caps(bh_dsound *self, DSCAPS *caps) {
    DWORD size = caps->dwSize;

    memset(caps, 0, size < sizeof(*caps) ? size : sizeof(*caps));
    caps->dwSize = size;
    caps->dwMinSecondarySampleRate = 100;
    caps->dwMaxSecondarySampleRate = 200000;
    caps->dwPrimaryBuffers = 1;
    return DS_OK;
}

static HRESULT ds_duplicate_sound_buffer(bh_dsound *self, bh_dsbuffer *original, void **out) {
    bh_dsbuffer *b = new_buffer(original->data, original->flags, &original->format);

    *out = b;
    if (b == NULL) {
        return DSERR_GENERIC;
    }
    __atomic_add_fetch(&original->data->refs, 1, __ATOMIC_SEQ_CST);
    b->volume = original->volume;
    b->pan = original->pan;
    b->frequency = original->frequency;
    return DS_OK;
}

/* Stereo (DSSPEAKER_STEREO, geometry wide). */
static HRESULT ds_get_speaker_config(bh_dsound *self, DWORD *config) {
    *config = 0x00050004;
    return DS_OK;
}

static HRESULT ds_verify_certification(bh_dsound *self, DWORD *certified) {
    *certified = 0;
    return DS_OK;
}

static const void *const dsound_vtbl[] = {
    (void *)ds_query_interface, (void *)ds_add_ref, (void *)ds_release, (void *)ds_create_sound_buffer,
    (void *)ds_get_caps, (void *)ds_duplicate_sound_buffer,
    (void *)ds_ok, /* SetCooperativeLevel */
    (void *)ds_ok, /* Compact */
    (void *)ds_get_speaker_config,
    (void *)ds_ok, /* SetSpeakerConfig */
    (void *)ds_ok, /* Initialize */
    (void *)ds_verify_certification,
};

static bh_dsound dsound = {dsound_vtbl};

HRESULT WINAPI DirectSoundCreate8(LPCGUID device, IDirectSound8 **ds, LPUNKNOWN outer) {
    BH_STUB("() = DS_OK, a silent device (L3: the mixer)");
    *ds = (IDirectSound8 *)&dsound;
    return DS_OK;
}
