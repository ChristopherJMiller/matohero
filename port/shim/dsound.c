/* DirectSound 8 for the Linux build (docs/linux.md 1.7, 2.4; stage L3): the objects nusound.cpp makes,
 * on the port's mixer (port/mixer), which plays them through SDL3's audio.
 *
 * - Secondary buffers hold their bytes (Lock/Unlock on real memory, wrapping at the end), their volume,
 *   pan, frequency and format; DuplicateSoundBuffer shares the bytes and copies the settings, as
 *   DirectSound's do. A playing buffer is a mixer source: its play position moves as the mixer renders,
 *   a one-shot stops at its end (back at 0), a looping one wraps. GetCurrentPosition reads the mixer's
 *   position, the write cursor 10 ms ahead (Wine's lead).
 * - Levels (mixer.h): volume in hundredths of a decibel, 10^(mB/2000), -10000 silent; pan attenuates
 *   the other channel; 3D buffers pan by the azimuth of their position in the listener's frame, after
 *   distance attenuation with DirectSound's minimum and maximum distances and rolloff (the game sets
 *   both distances to 1e9 and rolloff 0, so only the pan is left: nusound.cpp's Setup3DVoice). DS3D_DEFERRED
 *   settings wait for the listener's CommitDeferredSettings, which the game calls every frame.
 * - Position notifications are signalled from the mixer as the play position passes them, on the
 *   output's clock; DSBPN_OFFSETSTOP on Stop and when a one-shot ends.
 * - DirectSound 8's checks the game could meet: a 3D buffer must be mono and can't have a pan control, a
 *   control the buffer wasn't created with is unavailable, volume, pan and frequency have their ranges.
 * - BH_DSOUND_LOG=N logs the first N calls that change what plays, stamped with the mixer's clock (the
 *   time in a recording of the output).
 *
 * Objects are C structs whose first member points at the interface's functions in dsound.h's
 * order (the Itanium layout, `this` first, cdecl). */
#include <windows.h>
#include <dsound.h>

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../mixer/mixer.h"
#include "shim.h"

#define E_NOINTERFACE_ ((HRESULT)0x80004002L)
#define E_NOTIMPL_ ((HRESULT)0x80004001L)
#define DSERR_CONTROLUNAVAIL_ MAKE_DSHRESULT(30)
#define DSERR_INVALIDCALL_ MAKE_DSHRESULT(50)
#define DSERR_BADFORMAT_ MAKE_DSHRESULT(100)
#define DSBPAN_LEFT_ -10000
#define DSBPAN_RIGHT_ 10000
#define DSBFREQUENCY_MIN_ 100
#define DSBFREQUENCY_MAX_ 200000
#define DSBSIZE_MIN_ 4
#define DSBSIZE_MAX_ 0x0fffffff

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

/* A 3D buffer's parameters (DS3DBUFFER's, the ones that change what is heard). */
typedef struct {
    float position[3];
    float min_distance, max_distance;
    DWORD mode;
} bh_3d;

/* The listener's (DS3DLISTENER's). */
typedef struct {
    float position[3], front[3], top[3];
    float rolloff, distance_factor, doppler_factor;
} bh_listener;

struct bh_dsbuffer {
    const void *const *vtbl;
    LONG refs;
    bh_facet facet_3d, facet_listener, facet_notify;
    bh_dsdata *data;
    DWORD flags;
    WAVEFORMATEX format;
    LONG volume, pan;
    DWORD frequency; /* 0: the format's */
    int looping;
    bh_mix_source source;
    DSBPOSITIONNOTIFY *notify;
    DWORD notify_count;
    bh_3d now, deferred;
    int deferred_set;
    bh_dsbuffer *prev, *next; /* every buffer, for CommitDeferredSettings */
};

/* Under bh_mix_lock: every buffer, and the listener (now and deferred). */
static bh_dsbuffer *buffers;
static bh_listener listener = {{0, 0, 0}, {0, 0, 1}, {0, 1, 0}, 1, 1, 1};
static bh_listener listener_deferred = {{0, 0, 0}, {0, 0, 1}, {0, 1, 0}, 1, 1, 1};
static int listener_deferred_set;

/* BH_DSOUND_LOG=N: the first N calls that change what plays (creation, Play, Stop, levels), on stderr. */
static int log_left = -1;

static void dslog(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void dslog(const char *format, ...) {
    va_list ap;

    if (log_left < 0) {
        const char *e = getenv("BH_DSOUND_LOG");

        log_left = e != NULL ? atoi(e) : 0;
    }
    if (log_left == 0) {
        return;
    }
    log_left--;
    va_start(ap, format);
    /* The mixer's clock (seconds of output so far: the time in a recording of it). */
    fprintf(stderr, "bh-dsound: [%.3f] ", (double)bh_mix_frames() / BH_MIX_RATE);
    vfprintf(stderr, format, ap);
    fputc('\n', stderr);
    va_end(ap);
}

static int is_primary(const bh_dsbuffer *b) {
    return (b->flags & DSBCAPS_PRIMARYBUFFER) != 0;
}

static float dot3(const float *a, const float *b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/* Under the lock: the mixer's gains and rate from the buffer's volume, pan, 3D parameters and frequency. */
static void update_source(bh_dsbuffer *b) {
    b->source.rate = b->frequency != 0 ? b->frequency : b->format.nSamplesPerSec;
    if ((b->flags & DSBCAPS_CTRL3D) && !is_primary(b) && b->now.mode != DS3DMODE_DISABLE) {
        float v[3], d, dmin = b->now.min_distance, dmax = b->now.max_distance, gain[2];
        long volume = b->volume;

        if (b->now.mode == DS3DMODE_HEADRELATIVE) {
            memcpy(v, b->now.position, sizeof(v));
        } else {
            /* Into the listener's frame: right = top x front (left-handed), up = top, ahead = front. */
            float rel[3], right[3];
            const float *f = listener.front, *t = listener.top;

            rel[0] = b->now.position[0] - listener.position[0];
            rel[1] = b->now.position[1] - listener.position[1];
            rel[2] = b->now.position[2] - listener.position[2];
            right[0] = t[1] * f[2] - t[2] * f[1];
            right[1] = t[2] * f[0] - t[0] * f[2];
            right[2] = t[0] * f[1] - t[1] * f[0];
            v[0] = dot3(rel, right);
            v[1] = dot3(rel, t);
            v[2] = dot3(rel, f);
        }
        /* Distance: clamped to [min, max] (silent beyond max with DSBCAPS_MUTE3DATMAXDISTANCE), then 6 dB
         * per doubling beyond min, the rolloff factor scaling the distance past min, as Wine 11.0 does.
         * Microsoft's documentation makes the rolloff a multiple of the decibels instead: the same for
         * rolloff 0 and 1, and the game uses 0 (docs/linux.md 1.18). */
        d = sqrtf(dot3(v, v));
        if (d > dmax && (b->flags & DSBCAPS_MUTE3DATMAXDISTANCE)) {
            volume = DSBVOLUME_MIN;
        } else {
            if (d > dmax) {
                d = dmax;
            }
            if (d < dmin) {
                d = dmin;
            }
            d = dmin + (d - dmin) * listener.rolloff;
            if (dmin > 0 && d > dmin) {
                volume -= (long)(2000.0 * log10(d / dmin));
            }
        }
        bh_mix_3d_gains(v[0], v[1], v[2], gain);
        b->source.gain[0] = gain[0] * bh_mix_volume_gain(volume);
        b->source.gain[1] = gain[1] * bh_mix_volume_gain(volume);
    } else {
        bh_mix_pan_gains(b->volume, b->pan, b->source.gain);
    }
}

/* The mixer's report (under the lock): signal the notifications the play position passed ([from, to),
 * through the end when to <= from), and DSBPN_OFFSETSTOP when a one-shot ended. */
static void source_passed(bh_mix_source *s, unsigned from, unsigned to, int stopped) {
    bh_dsbuffer *b = s->owner;
    DWORD i;

    for (i = 0; i < b->notify_count; i++) {
        DWORD at = b->notify[i].dwOffset;
        int hit;

        if (at == DSBPN_OFFSETSTOP) {
            hit = stopped;
        } else if (to > from) {
            hit = at >= from && at < to;
        } else {
            hit = at >= from || at < to;
        }
        if (hit) {
            SetEvent(b->notify[i].hEventNotify);
        }
    }
}

/* IUnknown, shared by the buffer and its facets */

static HRESULT buffer_query_interface(bh_dsbuffer *self, const GUID *iid, void **out);

static ULONG buffer_add_ref(bh_dsbuffer *self) {
    return (ULONG)__atomic_add_fetch(&self->refs, 1, __ATOMIC_SEQ_CST);
}

static ULONG buffer_release(bh_dsbuffer *self) {
    LONG refs = __atomic_sub_fetch(&self->refs, 1, __ATOMIC_SEQ_CST);

    if (refs == 0) {
        bh_mix_lock();
        bh_mix_stop(&self->source);
        if (self->prev != NULL) {
            self->prev->next = self->next;
        } else {
            buffers = self->next;
        }
        if (self->next != NULL) {
            self->next->prev = self->prev;
        }
        bh_mix_unlock();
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
    DWORD pos, size = self->data->size;
    int playing;

    bh_mix_lock();
    pos = size != 0 ? bh_mix_position(&self->source) % size : 0;
    playing = self->source.playing;
    bh_mix_unlock();
    if (play != NULL) {
        *play = pos;
    }
    /* The write cursor: 10 ms (at the buffer's rate) ahead of the play cursor while it plays, as Wine's. */
    if (write != NULL) {
        DWORD rate = self->frequency != 0 ? self->frequency : self->format.nSamplesPerSec;

        *write = playing && size != 0 ? (pos + rate / 100 * self->format.nBlockAlign) % size : pos;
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
    if (!(self->flags & DSBCAPS_CTRLVOLUME)) {
        return DSERR_CONTROLUNAVAIL_;
    }
    *volume = self->volume;
    return DS_OK;
}

static HRESULT buffer_get_pan(bh_dsbuffer *self, LONG *pan) {
    if (!(self->flags & DSBCAPS_CTRLPAN)) {
        return DSERR_CONTROLUNAVAIL_;
    }
    *pan = self->pan;
    return DS_OK;
}

static HRESULT buffer_get_frequency(bh_dsbuffer *self, DWORD *frequency) {
    if (!(self->flags & DSBCAPS_CTRLFREQUENCY)) {
        return DSERR_CONTROLUNAVAIL_;
    }
    *frequency = self->frequency != 0 ? self->frequency : self->format.nSamplesPerSec;
    return DS_OK;
}

static HRESULT buffer_get_status(bh_dsbuffer *self, DWORD *status) {
    bh_mix_lock();
    *status = self->source.playing ? DSBSTATUS_PLAYING | (self->looping ? DSBSTATUS_LOOPING : 0) : 0;
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT buffer_lock(bh_dsbuffer *self, DWORD offset, DWORD bytes, void **ptr1, DWORD *bytes1, void **ptr2,
                           DWORD *bytes2, DWORD flags) {
    DWORD size = self->data->size;

    if (is_primary(self)) {
        return DSERR_INVALIDCALL_;
    }
    if (flags & DSBLOCK_ENTIREBUFFER) {
        offset = 0;
        bytes = size;
    } else if (flags & DSBLOCK_FROMWRITECURSOR) {
        buffer_get_current_position(self, NULL, &offset);
    }
    if (size == 0 || offset >= size || bytes > size || bytes == 0) {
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
    if (is_primary(self)) {
        return DS_OK;
    }
    bh_mix_lock();
    self->looping = (flags & DSBPLAY_LOOPING) != 0;
    self->source.looping = self->looping;
    update_source(self);
    dslog("%p Play(%#lx) at %u of %lu, %u Hz, volume %ld, gains %.3f %.3f%s", (void *)self, (unsigned long)flags,
          bh_mix_position(&self->source), (unsigned long)self->data->size, self->source.rate, (long)self->volume,
          self->source.gain[0], self->source.gain[1], self->source.playing ? " (playing)" : "");
    bh_mix_play(&self->source);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT buffer_set_current_position(bh_dsbuffer *self, DWORD position) {
    if (is_primary(self)) {
        return DSERR_INVALIDCALL_;
    }
    bh_mix_lock();
    bh_mix_set_position(&self->source, self->data->size != 0 ? position % self->data->size : 0);
    bh_mix_unlock();
    return DS_OK;
}

/* Only the primary buffer has a format to set; the mixer's output stays 44.1 kHz stereo (the game asks for
 * 44.1 kHz, 16-bit stereo). */
static HRESULT buffer_set_format(bh_dsbuffer *self, const WAVEFORMATEX *format) {
    if (!is_primary(self)) {
        return DSERR_INVALIDCALL_;
    }
    self->format = *format;
    self->format.cbSize = 0;
    return DS_OK;
}

static HRESULT buffer_set_volume(bh_dsbuffer *self, LONG volume) {
    if (!(self->flags & DSBCAPS_CTRLVOLUME)) {
        return DSERR_CONTROLUNAVAIL_;
    }
    if (volume < DSBVOLUME_MIN || volume > DSBVOLUME_MAX) {
        return DSERR_INVALIDPARAM;
    }
    bh_mix_lock();
    if (volume != self->volume) {
        dslog("%p SetVolume(%ld)", (void *)self, (long)volume);
    }
    self->volume = volume;
    update_source(self);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT buffer_set_pan(bh_dsbuffer *self, LONG pan) {
    if (!(self->flags & DSBCAPS_CTRLPAN)) {
        return DSERR_CONTROLUNAVAIL_;
    }
    if (pan < DSBPAN_LEFT_ || pan > DSBPAN_RIGHT_) {
        return DSERR_INVALIDPARAM;
    }
    bh_mix_lock();
    self->pan = pan;
    update_source(self);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT buffer_set_frequency(bh_dsbuffer *self, DWORD frequency) {
    if (!(self->flags & DSBCAPS_CTRLFREQUENCY) || is_primary(self)) {
        return DSERR_CONTROLUNAVAIL_;
    }
    if (frequency != 0 && (frequency < DSBFREQUENCY_MIN_ || frequency > DSBFREQUENCY_MAX_)) {
        return DSERR_INVALIDPARAM;
    }
    bh_mix_lock();
    self->frequency = frequency;
    update_source(self);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT buffer_stop(bh_dsbuffer *self) {
    int was;

    bh_mix_lock();
    was = self->source.playing;
    dslog("%p Stop at %u%s", (void *)self, bh_mix_position(&self->source), was ? "" : " (stopped)");
    bh_mix_stop(&self->source);
    /* DirectSound signals a DSBPN_OFFSETSTOP notification when a playing buffer stops. */
    if (was) {
        DWORD i;

        for (i = 0; i < self->notify_count; i++) {
            if (self->notify[i].dwOffset == DSBPN_OFFSETSTOP) {
                SetEvent(self->notify[i].hEventNotify);
            }
        }
    }
    bh_mix_unlock();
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

/* IDirectSound3DBuffer: position, distances and mode, now or at the next CommitDeferredSettings. Cones,
 * velocity (Doppler) and SetAllParameters are accepted and change nothing: the game uses none of them. */

/* Under the lock: the parameters a Set changes (the deferred copy, started from the current one). An
 * immediate Set changes the current ones, and a pending deferred copy too (the caller does that). */
static bh_3d *params_to_set(bh_dsbuffer *b, DWORD apply) {
    if (apply == DS3D_DEFERRED) {
        if (!b->deferred_set) {
            b->deferred = b->now;
            b->deferred_set = 1;
        }
        return &b->deferred;
    }
    return &b->now;
}

static void applied(bh_dsbuffer *b, DWORD apply) {
    if (apply != DS3D_DEFERRED) {
        update_source(b);
    }
}

static HRESULT b3d_get_max_distance(bh_facet *self, float *d) {
    *d = self->buffer->now.max_distance;
    return DS_OK;
}

static HRESULT b3d_get_min_distance(bh_facet *self, float *d) {
    *d = self->buffer->now.min_distance;
    return DS_OK;
}

static HRESULT b3d_get_mode(bh_facet *self, DWORD *mode) {
    *mode = self->buffer->now.mode;
    return DS_OK;
}

static HRESULT b3d_get_position(bh_facet *self, D3DVECTOR *v) {
    v->x = self->buffer->now.position[0];
    v->y = self->buffer->now.position[1];
    v->z = self->buffer->now.position[2];
    return DS_OK;
}

static HRESULT b3d_set_max_distance(bh_facet *self, float d, DWORD apply) {
    bh_dsbuffer *b = self->buffer;

    if (!(d > 0.0f)) {
        return DSERR_INVALIDPARAM;
    }
    bh_mix_lock();
    params_to_set(b, apply)->max_distance = d;
    if (apply != DS3D_DEFERRED && b->deferred_set) {
        b->deferred.max_distance = d;
    }
    applied(b, apply);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT b3d_set_min_distance(bh_facet *self, float d, DWORD apply) {
    bh_dsbuffer *b = self->buffer;

    if (!(d > 0.0f)) {
        return DSERR_INVALIDPARAM;
    }
    bh_mix_lock();
    params_to_set(b, apply)->min_distance = d;
    if (apply != DS3D_DEFERRED && b->deferred_set) {
        b->deferred.min_distance = d;
    }
    applied(b, apply);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT b3d_set_mode(bh_facet *self, DWORD mode, DWORD apply) {
    bh_dsbuffer *b = self->buffer;

    if (mode > DS3DMODE_DISABLE) {
        return DSERR_INVALIDPARAM;
    }
    bh_mix_lock();
    params_to_set(b, apply)->mode = mode;
    if (apply != DS3D_DEFERRED && b->deferred_set) {
        b->deferred.mode = mode;
    }
    applied(b, apply);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT b3d_set_position(bh_facet *self, float x, float y, float z, DWORD apply) {
    bh_dsbuffer *b = self->buffer;
    bh_3d *p;

    bh_mix_lock();
    p = params_to_set(b, apply);
    p->position[0] = x;
    p->position[1] = y;
    p->position[2] = z;
    if (apply != DS3D_DEFERRED && b->deferred_set) {
        memcpy(b->deferred.position, p->position, sizeof(p->position));
    }
    applied(b, apply);
    bh_mix_unlock();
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

/* IDirectSound3DListener (the primary buffer's): position, orientation and rolloff, now or deferred; the
 * distance and Doppler factors are kept (Doppler isn't modelled: the game sets no velocities). */

static bh_listener *listener_to_set(DWORD apply) {
    if (apply == DS3D_DEFERRED) {
        if (!listener_deferred_set) {
            listener_deferred = listener;
            listener_deferred_set = 1;
        }
        return &listener_deferred;
    }
    return &listener;
}

static void listener_applied(DWORD apply) {
    bh_dsbuffer *b;

    if (apply != DS3D_DEFERRED) {
        for (b = buffers; b != NULL; b = b->next) {
            update_source(b);
        }
    }
}

static HRESULT listener_get_position(bh_facet *self, D3DVECTOR *v) {
    v->x = listener.position[0];
    v->y = listener.position[1];
    v->z = listener.position[2];
    return DS_OK;
}

static HRESULT listener_get_orientation(bh_facet *self, D3DVECTOR *front, D3DVECTOR *top) {
    front->x = listener.front[0];
    front->y = listener.front[1];
    front->z = listener.front[2];
    top->x = listener.top[0];
    top->y = listener.top[1];
    top->z = listener.top[2];
    return DS_OK;
}

static HRESULT listener_get_rolloff(bh_facet *self, float *f) {
    *f = listener.rolloff;
    return DS_OK;
}

static HRESULT listener_get_distance_factor(bh_facet *self, float *f) {
    *f = listener.distance_factor;
    return DS_OK;
}

static HRESULT listener_get_doppler_factor(bh_facet *self, float *f) {
    *f = listener.doppler_factor;
    return DS_OK;
}

static HRESULT listener_set_position(bh_facet *self, float x, float y, float z, DWORD apply) {
    bh_listener *l;

    bh_mix_lock();
    l = listener_to_set(apply);
    l->position[0] = x;
    l->position[1] = y;
    l->position[2] = z;
    if (apply != DS3D_DEFERRED && listener_deferred_set) {
        memcpy(listener_deferred.position, l->position, sizeof(l->position));
    }
    listener_applied(apply);
    bh_mix_unlock();
    return DS_OK;
}

/* Front and top normalised; DirectSound requires them not to be parallel (not checked). */
static HRESULT listener_set_orientation(bh_facet *self, float xf, float yf, float zf, float xt, float yt, float zt,
                                        DWORD apply) {
    float nf = sqrtf(xf * xf + yf * yf + zf * zf), nt = sqrtf(xt * xt + yt * yt + zt * zt);
    bh_listener *l;

    if (nf == 0.0f || nt == 0.0f) {
        return DSERR_INVALIDPARAM;
    }
    bh_mix_lock();
    l = listener_to_set(apply);
    l->front[0] = xf / nf;
    l->front[1] = yf / nf;
    l->front[2] = zf / nf;
    l->top[0] = xt / nt;
    l->top[1] = yt / nt;
    l->top[2] = zt / nt;
    if (apply != DS3D_DEFERRED && listener_deferred_set) {
        memcpy(listener_deferred.front, l->front, sizeof(l->front));
        memcpy(listener_deferred.top, l->top, sizeof(l->top));
    }
    listener_applied(apply);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT listener_set_rolloff(bh_facet *self, float f, DWORD apply) {
    if (f < 0.0f || f > 10.0f) {
        return DSERR_INVALIDPARAM;
    }
    bh_mix_lock();
    listener_to_set(apply)->rolloff = f;
    if (apply != DS3D_DEFERRED && listener_deferred_set) {
        listener_deferred.rolloff = f;
    }
    listener_applied(apply);
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT listener_set_distance_factor(bh_facet *self, float f, DWORD apply) {
    bh_mix_lock();
    listener_to_set(apply)->distance_factor = f;
    bh_mix_unlock();
    return DS_OK;
}

static HRESULT listener_set_doppler_factor(bh_facet *self, float f, DWORD apply) {
    bh_mix_lock();
    listener_to_set(apply)->doppler_factor = f;
    bh_mix_unlock();
    return DS_OK;
}

/* Every deferred setting, of the listener and of each buffer, takes effect. */
static HRESULT listener_commit(bh_facet *self) {
    bh_dsbuffer *b;

    bh_mix_lock();
    if (listener_deferred_set) {
        listener = listener_deferred;
        listener_deferred_set = 0;
    }
    for (b = buffers; b != NULL; b = b->next) {
        if (b->deferred_set) {
            b->now = b->deferred;
            b->deferred_set = 0;
        }
        update_source(b);
    }
    bh_mix_unlock();
    return DS_OK;
}

static const void *const listener_vtbl[] = {
    (void *)facet_query_interface, (void *)facet_add_ref, (void *)facet_release,
    (void *)ds_not_implemented, /* GetAllParameters */
    (void *)listener_get_distance_factor, (void *)listener_get_doppler_factor, (void *)listener_get_orientation,
    (void *)listener_get_position, (void *)listener_get_rolloff,
    (void *)ds_not_implemented, /* GetVelocity */
    (void *)ds_ok,              /* SetAllParameters */
    (void *)listener_set_distance_factor, (void *)listener_set_doppler_factor, (void *)listener_set_orientation,
    (void *)listener_set_position, (void *)listener_set_rolloff,
    (void *)ds_ok, /* SetVelocity */
    (void *)listener_commit,
};

/* IDirectSoundNotify: offsets inside the buffer or DSBPN_OFFSETSTOP; the buffer must be stopped. */

static HRESULT notify_set_positions(bh_facet *self, DWORD count, const DSBPOSITIONNOTIFY *positions) {
    bh_dsbuffer *b = self->buffer;
    DSBPOSITIONNOTIFY *copy = count != 0 ? malloc(count * sizeof(*copy)) : NULL;
    DWORD i;

    if (count != 0 && (positions == NULL || copy == NULL)) {
        free(copy);
        return DSERR_INVALIDPARAM;
    }
    for (i = 0; i < count; i++) {
        if (positions[i].dwOffset != DSBPN_OFFSETSTOP && positions[i].dwOffset >= b->data->size) {
            free(copy);
            return DSERR_INVALIDPARAM;
        }
    }
    if (count != 0) {
        memcpy(copy, positions, count * sizeof(*copy));
    }
    bh_mix_lock();
    if (b->source.playing) {
        bh_mix_unlock();
        free(copy);
        return DSERR_INVALIDCALL_;
    }
    free(b->notify);
    b->notify = copy;
    b->notify_count = count;
    dslog("%p SetNotificationPositions(%lu)", (void *)b, (unsigned long)count);
    bh_mix_unlock();
    return DS_OK;
}

static const void *const notify_vtbl[] = {
    (void *)facet_query_interface, (void *)facet_add_ref, (void *)facet_release, (void *)notify_set_positions,
};

/* The interfaces a buffer has: the 3D one with DSBCAPS_CTRL3D (the listener on the primary buffer
 * only), the notify one with DSBCAPS_CTRLPOSITIONNOTIFY. */
static HRESULT buffer_query_interface(bh_dsbuffer *self, const GUID *iid, void **out) {
    void *found = NULL;

    if (memcmp(iid, &iid_buffer, sizeof(GUID)) == 0 || memcmp(iid, &iid_buffer8, sizeof(GUID)) == 0) {
        found = self;
    } else if (memcmp(iid, &iid_3d_buffer, sizeof(GUID)) == 0) {
        found = (self->flags & DSBCAPS_CTRL3D) && !is_primary(self) ? &self->facet_3d : NULL;
    } else if (memcmp(iid, &iid_3d_listener, sizeof(GUID)) == 0) {
        found = (self->flags & DSBCAPS_CTRL3D) && is_primary(self) ? &self->facet_listener : NULL;
    } else if (memcmp(iid, &iid_notify, sizeof(GUID)) == 0) {
        found = (self->flags & DSBCAPS_CTRLPOSITIONNOTIFY) ? &self->facet_notify : NULL;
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
    /* DirectSound's defaults (DS3D_DEFAULTMINDISTANCE, DS3D_DEFAULTMAXDISTANCE, DS3DMODE_NORMAL). */
    b->now.min_distance = 1.0f;
    b->now.max_distance = 1e9f;
    b->now.mode = DS3DMODE_NORMAL;
    b->source.data = data->data;
    b->source.size = data->size;
    b->source.channels = b->format.nChannels;
    b->source.bits = b->format.wBitsPerSample;
    b->source.passed = source_passed;
    b->source.owner = b;
    bh_mix_lock();
    update_source(b);
    b->next = buffers;
    if (buffers != NULL) {
        buffers->prev = b;
    }
    buffers = b;
    bh_mix_unlock();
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
    int primary = (desc->dwFlags & DSBCAPS_PRIMARYBUFFER) != 0;
    DWORD size = primary ? 0 : desc->dwBufferBytes;
    const WAVEFORMATEX *wf = desc->lpwfxFormat;
    bh_dsdata *data;
    bh_dsbuffer *b;

    *out = NULL;
    if (!primary) {
        /* DirectSound 8's checks (as Wine's dsound.c makes them for an IDirectSound8). */
        if (wf == NULL || size < DSBSIZE_MIN_ || size > DSBSIZE_MAX_) {
            return DSERR_INVALIDPARAM;
        }
        if (wf->wFormatTag != 1 || (wf->nChannels != 1 && wf->nChannels != 2) ||
            (wf->wBitsPerSample != 8 && wf->wBitsPerSample != 16) ||
            wf->nBlockAlign != wf->nChannels * wf->wBitsPerSample / 8 || wf->nSamplesPerSec < DSBFREQUENCY_MIN_ ||
            wf->nSamplesPerSec > DSBFREQUENCY_MAX_) {
            bh_port_log("dsound: CreateSoundBuffer: format %u, %u channels, %u bits, %lu Hz not taken", wf->wFormatTag,
                        wf->nChannels, wf->wBitsPerSample, (unsigned long)wf->nSamplesPerSec);
            return DSERR_BADFORMAT_;
        }
        if ((desc->dwFlags & DSBCAPS_CTRL3D) && (wf->nChannels != 1 || (desc->dwFlags & DSBCAPS_CTRLPAN))) {
            bh_port_log("dsound: CreateSoundBuffer: a 3D buffer with %u channels, flags %#lx: DSERR_INVALIDPARAM",
                        wf->nChannels, (unsigned long)desc->dwFlags);
            return DSERR_INVALIDPARAM;
        }
    }
    data = calloc(1, sizeof(bh_dsdata) + size);
    if (data == NULL) {
        return DSERR_GENERIC;
    }
    data->refs = 1;
    data->size = size;
    b = new_buffer(data, desc->dwFlags, primary ? NULL : wf);
    if (b == NULL) {
        free(data);
        return DSERR_GENERIC;
    }
    dslog("%p CreateSoundBuffer(flags %#lx, %lu bytes, %u ch, %u bits, %lu Hz)", (void *)b, (unsigned long)desc->dwFlags,
          (unsigned long)size, b->format.nChannels, b->format.wBitsPerSample, (unsigned long)b->format.nSamplesPerSec);
    *out = b;
    return DS_OK;
}

static HRESULT ds_get_caps(bh_dsound *self, DSCAPS *caps) {
    DWORD size = caps->dwSize;

    memset(caps, 0, size < sizeof(*caps) ? size : sizeof(*caps));
    caps->dwSize = size;
    caps->dwMinSecondarySampleRate = DSBFREQUENCY_MIN_;
    caps->dwMaxSecondarySampleRate = DSBFREQUENCY_MAX_;
    caps->dwPrimaryBuffers = 1;
    return DS_OK;
}

static HRESULT ds_duplicate_sound_buffer(bh_dsound *self, bh_dsbuffer *original, void **out) {
    bh_dsbuffer *b;

    *out = NULL;
    if (original == NULL || is_primary(original)) {
        return DSERR_INVALIDPARAM;
    }
    b = new_buffer(original->data, original->flags, &original->format);
    if (b == NULL) {
        return DSERR_GENERIC;
    }
    __atomic_add_fetch(&original->data->refs, 1, __ATOMIC_SEQ_CST);
    bh_mix_lock();
    b->volume = original->volume;
    b->pan = original->pan;
    b->frequency = original->frequency;
    b->now = original->now;
    update_source(b);
    bh_mix_unlock();
    dslog("%p DuplicateSoundBuffer(%p)", (void *)b, (void *)original);
    *out = b;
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
    BH_STUB("() = DS_OK, on the port's mixer");
    bh_mix_start();
    *ds = (IDirectSound8 *)&dsound;
    return DS_OK;
}
