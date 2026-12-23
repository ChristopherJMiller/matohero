/* The port's audio mixer (docs/linux.md 2.4, stage L3): every sound the game makes, mixed in software to
 * one stereo stream of floats at 44.1 kHz and played through SDL3's audio. DirectSound's buffers
 * (port/shim/dsound.c) are its sources, and the movie's audio (port/bink) is a queue of decoded frames.
 *
 * The mix runs on the output's clock: SDL's audio thread asks for more, the mixer renders it in blocks of
 * up to BH_MIX_BLOCK frames, and each source's play position moves on by what was rendered. So a play
 * position, and the notifications it passes, follow what the device has taken, as DirectSound's mixer
 * does. Without an audio device the same blocks are rendered by a thread of our own at real time.
 *
 * Not seen by the decompiled source. */
#ifndef BH_PORT_MIXER_H
#define BH_PORT_MIXER_H

#ifdef __cplusplus
extern "C" {
#endif

#define BH_MIX_RATE 44100
/* Frames per rendered block (11.6 ms): the granularity of play positions and notifications. */
#define BH_MIX_BLOCK 512
/* Sources playing at once: the game's 64 voices, its two streams, the movie, and room to spare. */
#define BH_MIX_MAX_SOURCES 128

typedef struct bh_mix_source bh_mix_source;

/* A buffer of PCM that plays: 8-bit unsigned or 16-bit signed, 1 or 2 channels, interleaved. The owner
 * sets the fields marked (owner) under bh_mix_lock; the mixer moves pos and playing. */
struct bh_mix_source {
    const unsigned char *data; /* (owner) */
    unsigned size;             /* (owner) bytes, a whole number of frames */
    unsigned channels, bits;   /* (owner) */
    unsigned rate;             /* (owner) frames per second it plays at */
    int looping;               /* (owner) wrap at the end; otherwise stop there */
    /* (owner) the gains of the output's left and right channel: a mono source goes to both, a stereo
     * one left to left and right to right. The mixer ramps to new values over one block. */
    float gain[2];
    /* (owner) called under the lock after each block the source played in: the bytes the play position
     * passed, from `from` up to (not including) `to`, wrapping past the end when to <= from; stopped is
     * 1 when a one-shot reached its end (it has stopped, at position 0). May be NULL. */
    void (*passed)(bh_mix_source *s, unsigned from, unsigned to, int stopped);
    void *owner;
    /* The mixer's. */
    int playing;
    unsigned long long pos; /* frames, 32.32 fixed point */
    float cur_gain[2];
    int slot;
};

/* Starts the output (once; later calls do nothing): SDL3's default playback device at 44.1 kHz stereo,
 * float, or the clock thread when there is none. SDL_AUDIO_DRIVER picks the driver (disk writes a file:
 * SDL_AUDIO_DISK_OUTPUT_FILE). BH_AUDIO=none skips SDL: the clock thread renders and drops the mix.
 * BH_MIX_LOG=S logs, every S seconds of output, the sources and queues playing and the peak level. */
void bh_mix_start(void);

/* The lock over every source's fields and the mix itself (recursive). */
void bh_mix_lock(void);
void bh_mix_unlock(void);

/* Under the lock: a source starts (from its pos) or stops (keeping its pos). */
void bh_mix_play(bh_mix_source *s);
void bh_mix_stop(bh_mix_source *s);
/* The play position in bytes (whole frames). */
unsigned bh_mix_position(const bh_mix_source *s);
void bh_mix_set_position(bh_mix_source *s, unsigned bytes);

/* Renders frames (any number) of the mix into out (interleaved stereo float, clipped to +-1), moving every
 * source on. The output calls it; a test can call it without starting the output. Takes the lock. */
void bh_mix_render(float *out, int frames);
/* Frames rendered so far: the mixer's clock. */
unsigned long long bh_mix_frames(void);

/* A queue of decoded frames (float, interleaved, 1 or 2 channels at its own rate) that plays as it is filled:
 * the movie's audio. It plays from the first frame pushed and pauses when it runs dry. */
typedef struct bh_mix_queue bh_mix_queue;
bh_mix_queue *bh_mix_queue_new(unsigned rate, unsigned channels);
void bh_mix_queue_free(bh_mix_queue *q);
/* Appends frames (grows as needed). */
void bh_mix_queue_push(bh_mix_queue *q, const float *frames, unsigned count);
/* Drops what is queued and pauses (a seek). */
void bh_mix_queue_clear(bh_mix_queue *q);
void bh_mix_queue_set_gain(bh_mix_queue *q, float gain);
/* Frames played (at the queue's rate) since it was made or cleared, and frames waiting. */
unsigned long long bh_mix_queue_played(bh_mix_queue *q);
unsigned bh_mix_queue_queued(bh_mix_queue *q);

/* DirectSound's levels (hundredths of a decibel) as gains.
 * Volume: 10^(mB / 2000), with -10000 (DSBVOLUME_MIN) and below silent.
 * Pan (2D buffers, IDirectSoundBuffer::SetPan): the other channel is attenuated by |pan| mB, as
 * DirectSound's documentation says; pan 0 leaves both at the volume.
 * 3D (DS3DALG_NO_VIRTUALIZATION, the default algorithm, on a stereo output): the azimuth of (x, y, z) in
 * the listener's frame (x right, y up, z ahead, left-handed) between the two speakers at -90 and +90
 * degrees, with the square-root (constant power) law: left = sqrt(1 - a), right = sqrt(a) for a source in
 * front, a = (azimuth + 90) / 180, and mirrored behind; a source at the listener is centred (both 0.707).
 * That is Wine 11.0's dsound (sound3d.c, after OpenAL Soft's panning), the only DirectSound here to
 * measure; Windows' own wasn't measured (docs/linux.md, L3). */
float bh_mix_volume_gain(long millibels);
void bh_mix_pan_gains(long volume, long pan, float gain[2]);
void bh_mix_3d_gains(float x, float y, float z, float gain[2]);

#ifdef __cplusplus
}
#endif

#endif
