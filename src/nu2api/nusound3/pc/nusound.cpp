#include <windows.h>
#include <dsound.h>
#include <mmsystem.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#pragma comment(lib, "dsound.lib")
#pragma comment(lib, "winmm.lib")

extern "C" {
#include "nufile.h"
#include "numem.h"
#include "nustring.h"
#include "nuapi.h"
#include "nusound.h"
#include "nucamera.h"
#include "nuvec.h"
#include "nufloat.h"
}
#include "../../../../port/replay/bh_replay.h"

/* The PC sound layer over DirectSound: the sound voice manager (sample table, one-shot
 * and looping voices, 3D positioning), the NuSound entry points the game calls, a
 * RIFF/WAVE reader and the streaming queue (music and cut-scene audio through a DirectSound
 * ring buffer filled by its own thread). The PS2 names are used where the PC implements a
 * PS2 API. The structure follows the PC decompilation of LEGO Star Wars: The Complete Saga
 * (opensagadev/saga-pc, src/nu2api/nusound3/pc/nusound.cpp, GPL-3.0), written from our own
 * assembly; this build is an earlier version (voice slots of 0x30 bytes, .rad sample files,
 * no global volume scale). Compiled with the project flags (optimised).
 * Part 1: 0x5717b0-0x5743b4. */

/* dsound.dll's DirectSoundCreate8 import thunk (the SDK header doesn't declare dllimport,
 * so the call goes through a jmp). */
// LIBRARY: BIONICLE 0x587df8
// _DirectSoundCreate8@12

/* winmm's timeGetTime and the interface ids the sound layer asks for. */
// GLOBAL: BIONICLE 0x5eab04
extern "C" const GUID PCIID_DirectSound3DBuffer = {0x279afa86, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};

// GLOBAL: BIONICLE 0x5eab14
extern "C" const GUID PCIID_DirectSound3DListener = {0x279afa84, 0x4981, 0x11ce, {0xa5, 0x21, 0x00, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};

// GLOBAL: BIONICLE 0x5eab24
extern "C" const GUID PCIID_DirectSoundBuffer8 = {0x6825a449, 0x7524, 0x4d82, {0x92, 0x0f, 0x50, 0xe3, 0x6a, 0xb3, 0xab, 0x1e}};

// GLOBAL: BIONICLE 0x5eaaf4
extern "C" const GUID PCIID_DirectSoundNotify = {0xb0210783, 0x89cd, 0x11d0, {0xaf, 0x08, 0x00, 0xa0, 0xc9, 0x25, 0xcd, 0x16}};

/* The 3D algorithm of a sample buffer: the default (all zero). */
// GLOBAL: BIONICLE 0x5ef6ec
extern "C" const GUID PCDS3DAlgorithmDefault = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};

// STRING: BIONICLE 0x5e09bc
// __FILE__, passed to NuMemAllocAt and NuMemFreeAt: ".\\pc\\nusound.cpp"

#define PCMIN(a, b) (((a) < (b)) ? (a) : (b))

extern HWND pc_hwnd;
/* Whether the application window is active (pcapi); voices are only allocated then. */
extern "C" int pc_app_active;

/* The PS2 structures NuSoundInitPS and NuSoundPlayStereoPS take (ps2proto). */
struct NUSOUNDINITINFO {
    VARIPTR *buff;
    VARIPTR buffend;
    int stream_channels;
    NUSOUND_FILENAME_INFO *nfi;
    int maxsamples;
    int reverbtype;
    int reverbvol;
    int additional_data_streams;
    int defer_pak_load;
};

struct NUSOUNDPLAYSTEREOINFO {
    unsigned int looptype;
    unsigned int use_looptype;
    int stereostream;
    int SSampleL;
    int SSampleR;
    int VolL;
    int VolR;
    int Pitch;
    float foffset;
};

/* A WAV file read a few samples at a time (the stream queue's source). */
class WavReader {
public:
    HANDLE file;           /* +0x00 */
    WAVEFORMATEX format;   /* +0x04 (the 16-byte fmt chunk; the extra size is zeroed) */
    int start_sample;      /* +0x18 */
    int end_sample;        /* +0x1c */
    int current_sample;    /* +0x20 */
    int data_start;        /* +0x24 file offset of the sample data */
    int data_size;         /* +0x28 */

    WavReader() {
        file = NULL;
    }
    ~WavReader() {
        Close();
    }
    __inline void Close(void) {
        if (file != NULL) {
            CloseHandle(file);
            file = NULL;
        }
    }

    int FindChunk(HANDLE h, const char *tag, DWORD *chunk);
    int SkipChunk(HANDLE h, DWORD *chunk);
    int Open(const char *path, WAVEFORMATEX *out);
    int GetSize(void);
    int Read(void *buffer, DWORD bytes, DWORD *read);
    int SeekTime(float seconds);
};

/* Streams a WAV file through a looping DirectSound buffer on its own thread; commands
 * (set file, set flags and start, stop, pause, resume, quit) go through an 8-entry ring. */
class SoundQueue {
public:
    int valid;                   /* +0x00 */
    int stream_open;             /* +0x04 -1 none, 1 the file is open */
    int state;                   /* +0x08 0 stopped, 2 playing, 3 paused */
    int unknown_c;               /* +0x0c */
    int config;                  /* +0x10 which format (1-8) */
    WAVEFORMATEX format;         /* +0x14 */
    DSBUFFERDESC desc;           /* +0x28 */
    IDirectSoundBuffer8 *buffer; /* +0x4c */
    int sections;                /* +0x50 */
    HANDLE notify_event;         /* +0x54 */
    HANDLE command_event;        /* +0x58 */
    HANDLE thread;               /* +0x5c */
    DWORD thread_id;             /* +0x60 */
    CRITICAL_SECTION queue_lock; /* +0x64 */
    CRITICAL_SECTION state_lock; /* +0x7c */
    int commands[8];             /* +0x94 */
    int args[8];                 /* +0xb4 */
    int count;                   /* +0xd4 */
    int head;                    /* +0xd8 */
    int tail;                    /* +0xdc */
    int unknown_e0;              /* +0xe0 */
    int read_position;           /* +0xe4 bytes of the file consumed */
    int write_position;          /* +0xe8 where the next block goes in the ring */
    int flags;                   /* +0xec */
    int unknown_f0;              /* +0xf0 */
    WavReader *reader;           /* +0xf4 */
    char filename[0x105];        /* +0xf8 */
    char next_filename[0x105];   /* +0x1fd */
    float start_time;            /* +0x304 */
    float next_start_time;       /* +0x308 */
    CRITICAL_SECTION name_lock;  /* +0x30c */
    int suspended;               /* +0x324 */

    SoundQueue(IDirectSound8 *ds, int format);
    ~SoundQueue();
    int SendCommand(int command, int arg);
    int FillBuffer(int bytes, int flags);
    int Run(void);
    int SetStreamFile(const char *name, float start);
    int SetStreamFlags(int flags);
    int Stop(void);
    int Pause(void);
    int Resume(void);
    int SetVolume(int volume);
    int GetStatus(void);
    void SuspendForFocus(void);
    void CancelPause(void);
};

/* One playing sample sound: the DirectSound buffer duplicated from the sample's, its 3D
 * interface and the loop-voice bookkeeping. */
struct SoundVoicePC {
    IDirectSoundBuffer *voice;  /* +0x00 */
    IDirectSound3DBuffer *aux;  /* +0x04 */
    struct SoundSamplePC *sample; /* +0x08 */
    int is_spatial;             /* +0x0c */
    int sample_id;              /* +0x10 */
    bh_intptr_t sound_key;              /* +0x14 the position pointer a loop was started with */
    char unknown_18;            /* +0x18 */
    char unknown_19;            /* +0x19 the loop's hold time ran out */
    float fade_start;           /* +0x1c */
    float fade_end;             /* +0x20 */
    int volume_index;           /* +0x24 */
    int clock;                  /* +0x28 when the loop was last asked for */
    int hold_time;              /* +0x2c */
};

struct SoundSamplePC {
    IDirectSoundBuffer *buffer; /* +0x000 */
    char file_name[0x400];      /* +0x004 */
    unsigned char valid_byte;   /* +0x404 loaded */
    unsigned char failed_byte;  /* +0x405 */
};

class SoundVoiceManagerPC {
public:
    int state_000;                  /* +0x000 */
    char unknown_4;                 /* +0x004 */
    char option5;                   /* +0x005 */
    char option6;                   /* +0x006 */
    int unknown_8;                  /* +0x008 */
    SoundVoicePC voices[64];        /* +0x00c */
    SoundSamplePC *samples;         /* +0xc0c */
    int active_count;               /* +0xc10 */
    unsigned char option_d14;       /* +0xc14 */
    IDirectSound8 *factory;         /* +0xc18 */
    DSCAPS caps;                    /* +0xc1c */
    DWORD speaker_config;           /* +0xc7c */
    IDirectSoundBuffer *primary_buffer; /* +0xc80 */
    DSBUFFERDESC primary_desc;      /* +0xc84 */
    IUnknown *unknown_ca8;          /* +0xca8 */
    IUnknown *unknown_cac;          /* +0xcac */
    IUnknown *unknown_cb0;          /* +0xcb0 */

    ~SoundVoiceManagerPC();
    void UnloadSample(int index);
    void Init(int unused, char option5_value, char option6_value);
    void SetSampleName(const char *name, int index);
    void LoadSample(const char *name, int index);
    void ClearSamples(void);
    int AllocateVoice(int sample_id, int bank);
    void SetVoice(int voice_id, bool spatial, float volume, int parameter);
    // FUNCTION: BIONICLE 0x572050
    void StopVoice(int voice_id) {
        if (voices[voice_id].voice != NULL) {
            if (voices[voice_id].aux != NULL) {
                voices[voice_id].aux->Release();
            }
            voices[voice_id].voice->Stop();
            voices[voice_id].voice->Release();
            voices[voice_id].voice = NULL;
            voices[voice_id].aux = NULL;
            --active_count;
        }
        memset(&voices[voice_id], 0, sizeof(voices[voice_id]));
    }
    void SetVoiceLoopInfo(int voice_id, bh_intptr_t sound_key, int unused, float fade_start, float fade_end, int volume_index);
    bool FindLoopVoice(NUVEC *position, int sample_id, int *voice_id);
    void Setup3DVoice(int voice_id, NUVEC *position, int update_mode);
    void SetVolumeTableIndex(int voice_id, int volume_index);
    void SetFrequencyParameter(int voice_id, int parameter);
    void StopAllVoices(void);
    void UpdateVoices(void);
};

extern "C" {
/* The stereo stream ids; the game's music code checks the last one (the PS2 names). */
// GLOBAL: BIONICLE 0x34d631c
int NUSOUND_STREAM_0;
// GLOBAL: BIONICLE 0x617a14
int NUSOUND_STREAM_1 = 1;
// GLOBAL: BIONICLE 0x617a18
int NUSOUND_STREAM_2 = 2;
// GLOBAL: BIONICLE 0x617a1c
int NUSOUND_STREAM_3 = 3;

/* How far a positioned sound is heard: full volume inside the first, silent beyond the
 * second. */
// GLOBAL: BIONICLE 0x617a0c
float nusound_fade_end = 15.0f;
// GLOBAL: BIONICLE 0x617a10
float nusound_fade_start = 2.0f;
}

/* The volume offset every voice's volume has subtracted, the loop hold time (ms) and
 * whether samples load at all. */
// GLOBAL: BIONICLE 0x617a28
int SoundVoiceVolumeOffset = 600;
// GLOBAL: BIONICLE 0x617a30
int NuSound3LoopHoldTime = 133;
// GLOBAL: BIONICLE 0x617a38
int PCSampleLoadEnabled = 1;

// GLOBAL: BIONICLE 0x34d62d0
int NuSound3Initialized;
// GLOBAL: BIONICLE 0x34d62d4
CRITICAL_SECTION SoundSampleCriticalSection;
// GLOBAL: BIONICLE 0x34d62ec
static NUSOUND_FILENAME_INFO *PCSoundSampleTable;
// GLOBAL: BIONICLE 0x34d62f0
CRITICAL_SECTION SoundVoiceCriticalSection;
// GLOBAL: BIONICLE 0x34d6308
static int SoundSampleCount;
/* The request bits the game fills (one per sample) and their copy the loader thread reads. */
// GLOBAL: BIONICLE 0x34d630c
short *PCSoundMixSource;
// GLOBAL: BIONICLE 0x34d6314
int PCSoundMixSampleCount;
// GLOBAL: BIONICLE 0x34d6318
unsigned short *PCSoundMixDestination;
// GLOBAL: BIONICLE 0x34d6320
int PCSoundSampleLimit;
// GLOBAL: BIONICLE 0x34d6324
SoundQueue *NuSound3StereoStreams[2];
#if BH_REPLAY
/* The replay harness (docs/replay.md, "Music streams"): each stereo stream's queue does its commands on a thread of
 * its own, and the game reads where it has got to (GetStatus: a cutscene with streamed audio waits for the music's
 * seek, CutSceneManager::Process). That is real time, not the fixed step: a seek done a frame later starts the
 * cutscene a frame later (replay2's whub2 and hub1, frames 20070 and 6507). While recording or replaying, GetStatus
 * first waits until the queue's thread has done every command sent to it, so the game sees a thread that is never
 * late. Counted outside the class (its layout is the original's): commands sent (the main thread) and done (the
 * queue's thread), per stream. */
static int bh_queue_sent[2];
static int bh_queue_done[2];

static int bh_queue_index(SoundQueue *q) {
    return q == NuSound3StereoStreams[1];
}

static void bh_queue_settle(SoundQueue *q) {
    int i = bh_queue_index(q);
    int ms;

    for (ms = 0; ms < 5000; ms++) {
        if (__atomic_load_n(&bh_queue_done[i], __ATOMIC_ACQUIRE) == __atomic_load_n(&bh_queue_sent[i], __ATOMIC_ACQUIRE)) {
            return;
        }
        Sleep(1);
    }
    bh_diag_printf("replay: stream %d's queue still busy after 5 s (%d of %d commands done)\n", i,
            __atomic_load_n(&bh_queue_done[i], __ATOMIC_ACQUIRE), __atomic_load_n(&bh_queue_sent[i], __ATOMIC_ACQUIRE));
}

/* The sample voices (docs/replay.md, "Real time and threads"; replay4): a voice's DirectSound status follows the
 * mixer, which plays in real time (a one-shot ends when the mixer has played it, Wine's DirectSound or the Linux
 * build's mixer), and the loops' hold time is timeGetTime's. The game's logic never reads either (replay3), but
 * while recording or replaying the status SetVoice and UpdateVoices read is the one a mixer in step with the fixed
 * step would give, and the hold time runs on the frames' clock (bh_replay_ticks, as BH_REPLAY_TICKS): a voice plays
 * from its Play for its length at its frequency, a looping one until it is stopped, and one not started (a voice
 * AllocateVoice has just given out) is stopped. Kept outside the class (its layout is the original's), per voice. */
static IDirectSoundBuffer *bh_voice_buffer[64]; /* the buffer the game started in the voice; NULL: not started */
static unsigned int bh_voice_start[64];         /* when, bh_replay_ticks() */
static unsigned int bh_voice_length[64];        /* how long it plays, ms; looping: until stopped */
static int bh_voice_looping[64];

static void bh_voice_played(int voice_id, IDirectSoundBuffer *buf, DWORD flags) {
    DSBCAPS caps;
    union {
        WAVEFORMATEX wfx;
        char room[64];
    } format;
    DWORD frequency = 0;
    unsigned long long per_second = 0;

    bh_voice_buffer[voice_id] = buf;
    bh_voice_start[voice_id] = bh_replay_ticks();
    bh_voice_looping[voice_id] = (flags & DSBPLAY_LOOPING) != 0;
    bh_voice_length[voice_id] = 0;
    memset(&caps, 0, sizeof(caps));
    caps.dwSize = sizeof(caps);
    memset(&format, 0, sizeof(format));
    if (buf->GetCaps(&caps) >= 0 && buf->GetFormat(&format.wfx, sizeof(format), NULL) >= 0 && format.wfx.nBlockAlign) {
        if (buf->GetFrequency(&frequency) < 0 || frequency == 0) {
            frequency = format.wfx.nSamplesPerSec;
        }
        per_second = (unsigned long long)frequency * format.wfx.nBlockAlign;
    }
    if (per_second != 0) {
        bh_voice_length[voice_id] = (unsigned int)((unsigned long long)caps.dwBufferBytes * 1000u / per_second);
    }
}

static void bh_voice_status(int voice_id, IDirectSoundBuffer *buf, DWORD *status) {
    if (buf == NULL || bh_voice_buffer[voice_id] != buf) {
        *status = 0;
    } else if (bh_voice_looping[voice_id]) {
        *status = DSBSTATUS_PLAYING | DSBSTATUS_LOOPING;
    } else {
        *status = bh_replay_ticks() - bh_voice_start[voice_id] < bh_voice_length[voice_id] ? DSBSTATUS_PLAYING : 0;
    }
}
#endif
// GLOBAL: BIONICLE 0x34d6330
int PCSoundStartedOneShotCount;
// GLOBAL: BIONICLE 0x34d6334
int PCSoundStartedLoopCount;
// GLOBAL: BIONICLE 0x34d6338
int PCSoundUpdatedLoopCount;
// GLOBAL: BIONICLE 0x34d633c
int PCSoundUpdateClock;
// GLOBAL: BIONICLE 0x34d6340
int PCSoundLoopVoiceCount;
/* Static: only UpdateVoices writes it, and with file linkage MSVC keeps the original's
 * load, inc and store around the vtable load (0x572d9e-0x572da7) instead of `inc [mem]`. */
// GLOBAL: BIONICLE 0x34d6344
static int PCSoundOneShotVoiceCount;
// GLOBAL: BIONICLE 0x34d6348
HANDLE PCSoundMixEvent;
// GLOBAL: BIONICLE 0x34d634c
HANDLE PCSoundSampleWorkerHandle;
// GLOBAL: BIONICLE 0x34d6350
char PCSoundSampleWorkerStop;
// GLOBAL: BIONICLE 0x34d6354
IDirectSound3DListener *PCSoundCommitTarget;
// GLOBAL: BIONICLE 0x34d6358
NUMTX *NuSound3Listener;
// GLOBAL: BIONICLE 0x34c62d0
float NuSound3VolumeTable[0x4000];
// GLOBAL: BIONICLE 0x34d6360
SoundVoiceManagerPC SoundVoiceManager;
/* The sample file extension the command line chose (NULL: .wav). */
// GLOBAL: BIONICLE 0x34d7014
char *PCSampleFilenameExtension;

/* Resumes the stream queues after the window got the focus back. */
// FUNCTION: BIONICLE 0x5717b0
extern "C" void NuSound3ResumeAfterFocus(void) {
    if (NuSound3Initialized != 0) {
        NuSound3StereoStreams[0]->CancelPause();
        NuSound3StereoStreams[1]->CancelPause();
    }
}

/* Releases a sample's buffer. */
// FUNCTION: BIONICLE 0x5717d0
void SoundVoiceManagerPC::UnloadSample(int index) {
    EnterCriticalSection(&SoundVoiceCriticalSection);
    if (samples[index].buffer != NULL) {
        samples[index].buffer->Release();
        samples[index].buffer = NULL;
    }
    samples[index].buffer = NULL;
    samples[index].valid_byte = 0;
    LeaveCriticalSection(&SoundVoiceCriticalSection);
}

/* Creates DirectSound, the 3D listener and the two stream queues. */
// FUNCTION: BIONICLE 0x571840
void SoundVoiceManagerPC::Init(int unused, char option5_value, char option6_value) {
    option5 = option5_value;
    option6 = option6_value;
    HRESULT hr = DirectSoundCreate8(NULL, &factory, NULL);
    if (hr < 0) {
        return;
    }
    factory->SetCooperativeLevel(pc_hwnd, DSSCL_PRIORITY);
    caps.dwSize = sizeof(caps);
    factory->GetCaps(&caps);
    factory->GetSpeakerConfig(&speaker_config);
    memset(&primary_desc, 0, sizeof(primary_desc));
    primary_desc.dwSize = sizeof(primary_desc);
    primary_desc.dwBufferBytes = 0;
    primary_desc.lpwfxFormat = NULL;
    primary_desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
    factory->CreateSoundBuffer(&primary_desc, &primary_buffer, NULL);
    if (primary_buffer != NULL) {
        WAVEFORMATEX wf;
        wf.wFormatTag = 1;
        wf.nChannels = 2;
        wf.wBitsPerSample = 16;
        wf.nSamplesPerSec = 44100;
        wf.nBlockAlign = 4;
        wf.nAvgBytesPerSec = 176400;
        wf.cbSize = 0;
        primary_buffer->SetFormat(&wf);
    }
    primary_buffer->QueryInterface(PCIID_DirectSound3DListener, (void **)&PCSoundCommitTarget);
    if (PCSoundCommitTarget != NULL) {
        PCSoundCommitTarget->SetPosition(0, 0, 0, DS3D_DEFERRED);
        PCSoundCommitTarget->SetOrientation(0, 0, 1.0f, 0, 1.0f, 0, DS3D_DEFERRED);
        PCSoundCommitTarget->SetRolloffFactor(0, DS3D_DEFERRED);
        PCSoundCommitTarget->CommitDeferredSettings();
    }
    memset(voices, 0, sizeof(voices));
    NuSound3StereoStreams[0] = new SoundQueue(SoundVoiceManager.factory, 6);
    NuSound3StereoStreams[1] = new SoundQueue(SoundVoiceManager.factory, 6);
}

/* Stores a sample's file name (lower case, without the _l suffix, with the extension). */
// FUNCTION: BIONICLE 0x571a40
void SoundVoiceManagerPC::SetSampleName(const char *name, int index) {
    int length;

    samples[index].valid_byte = 1;
    NuStrCpy(samples[index].file_name, (char *)name);
    NuStrLwr(samples[index].file_name, samples[index].file_name);
    length = NuStrLen((char *)name);
    if (length > 2 && samples[index].file_name[length - 1] == 'l' && samples[index].file_name[length - 2] == '_') {
        samples[index].file_name[length - 2] = '\0';
    }
    if (PCSampleFilenameExtension != NULL) {
        NuStrCat(samples[index].file_name, PCSampleFilenameExtension);
    } else {
        NuStrCat(samples[index].file_name, ".wav");
    }
}

/* Loads a sample's .rad file (from the dat or the disk) into a DirectSound buffer. */
// FUNCTION: BIONICLE 0x571af0
void SoundVoiceManagerPC::LoadSample(const char *name, int index) {
    HANDLE h;
    NUDATHDR *dat;
    char path[0x104];
    char dir[0x104];
    int start;
    int len;
    DWORD got;
    DWORD header[4];
    WAVEFORMATEX wf;
    DSBUFFERDESC desc;
    void *p1;
    void *p2;
    DWORD n2;
    DWORD n1;
    int bytes_per_sample;

    if (PCSampleLoadEnabled == 0) {
        return;
    }
    dat = NuDatGet();
    if (dat != NULL) {
        // STRING: BIONICLE 0x5e0994
        sprintf(path, "%s.rad", name);
        if (NuDatGetFileInfo(dat, path, &start, &len) != 0) {
            h = CreateFileA(dat->name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (INVALID_HANDLE_VALUE != h) {
                SetFilePointer(h, start, NULL, FILE_BEGIN);
                goto opened;
            }
        }
    }
    NuFileGetCurrentDirectory(dir);
    // STRING: BIONICLE 0x5e0988
    sprintf(path, "%s%s.rad", dir, name);
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        samples[index].failed_byte = 1;
        return;
    }
opened:
    if (!ReadFile(h, header, 0x10, &got, NULL) || got != 0x10) {
        CloseHandle(h);
        samples[index].failed_byte = 1;
        return;
    }
    wf.wFormatTag = 1;
    wf.nChannels = (signed char)(header[3] >> 8);
    wf.nSamplesPerSec = header[1];
    bytes_per_sample = ((signed char)header[3]) * ((signed char)(header[3] >> 8));
    wf.nAvgBytesPerSec = bytes_per_sample * header[1];
    wf.nBlockAlign = (WORD)bytes_per_sample;
    wf.wBitsPerSample = (WORD)(((signed char)header[3]) << 3);
    wf.cbSize = 0;
    memset(&desc, 0, sizeof(desc));
    desc.guid3DAlgorithm = PCDS3DAlgorithmDefault;
    desc.dwBufferBytes = bytes_per_sample * header[2];
    desc.lpwfxFormat = &wf;
    desc.dwSize = sizeof(desc);
    desc.dwFlags = 0xb8;
    if (factory->CreateSoundBuffer(&desc, &samples[index].buffer, NULL) < 0) {
        CloseHandle(h);
        samples[index].failed_byte = 1;
        return;
    }
    if (samples[index].buffer->Lock(0, desc.dwBufferBytes, &p1, &n1, &p2, &n2, 0) < 0) {
        CloseHandle(h);
        samples[index].failed_byte = 1;
        return;
    }
    if (!ReadFile(h, p1, n1, &got, NULL) || got != desc.dwBufferBytes) {
        samples[index].failed_byte = 1;
    }
    samples[index].buffer->Unlock(p1, n1, p2, n2);
    CloseHandle(h);
    samples[index].valid_byte = 1;
}

/* Releases every voice and sample buffer. */
// FUNCTION: BIONICLE 0x571e10
void SoundVoiceManagerPC::ClearSamples(void) {
    int i;

    EnterCriticalSection(&SoundSampleCriticalSection);
    for (i = 0; i < 64; i++) {
        if (voices[i].voice != NULL) {
            voices[i].voice->Release();
            voices[i].voice = NULL;
        }
    }
    for (i = 0; i < PCSoundSampleLimit; i++) {
        if (samples[i].buffer != NULL) {
            samples[i].buffer->Release();
            samples[i].buffer = NULL;
        }
        samples[i].valid_byte = 0;
        samples[i].failed_byte = 0;
    }
    active_count = 0;
    state_000 = 0;
    LeaveCriticalSection(&SoundSampleCriticalSection);
}

/* Duplicates a sample's buffer into a free voice of the one-shot (0-0x1f) or loop
 * (0x20-0x3f) bank; -1 when there is none. */
// FUNCTION: BIONICLE 0x571ec0
int SoundVoiceManagerPC::AllocateVoice(int sample_id, int bank) {
    int first;
    int last;
    int voice_id;
    HRESULT result;

    if (factory == NULL) {
        return -1;
    }
    if (pc_app_active == 0) {
        return -1;
    }
    if (samples[sample_id].valid_byte == 0) {
        return -1;
    }
    if (bank != 0) {
        first = 0x20;
        last = 0x40;
    } else {
        first = 0;
        last = 0x20;
    }
    for (voice_id = first; voice_id < last; voice_id++) {
        if (voices[voice_id].voice == NULL) {
            result = E_FAIL;
            EnterCriticalSection(&SoundVoiceCriticalSection);
            if (samples[sample_id].buffer != NULL) {
                result = factory->DuplicateSoundBuffer(samples[sample_id].buffer, &voices[voice_id].voice);
            }
            LeaveCriticalSection(&SoundVoiceCriticalSection);
            if (result < 0) {
                return -1;
            }
#if BH_REPLAY
            bh_voice_buffer[voice_id] = NULL; /* a new voice: not started */
#endif
            voices[voice_id].sample_id = sample_id;
            voices[voice_id].sample = &samples[sample_id];
            active_count++;
            return voice_id;
        }
    }
    return -1;
}

/* Sets a voice's volume and starts it unless it is playing. */
// FUNCTION: BIONICLE 0x571fc0
void SoundVoiceManagerPC::SetVoice(int voice_id, bool spatial, float volume, int parameter) {
    IDirectSoundBuffer *v = voices[voice_id].voice;
    int level;
    DWORD status;

    if (v == NULL) {
        return;
    }
    voices[voice_id].is_spatial = 0;
    if (spatial) {
        voices[voice_id].is_spatial = 1;
    }
    level = (int)volume - SoundVoiceVolumeOffset;
    level = level > 0 ? 0 : level;
    if (level < -10000) {
        level = -10000;
    }
    v->SetVolume(level);
    voices[voice_id].voice->GetStatus(&status);
#if BH_REPLAY
    if (bh_replay_mode) {
        bh_voice_status(voice_id, voices[voice_id].voice, &status);
    }
#endif
    if ((status & 1) == 0) {
        voices[voice_id].voice->Play(0, 0, voices[voice_id].is_spatial);
#if BH_REPLAY
        if (bh_replay_mode) {
            bh_voice_played(voice_id, voices[voice_id].voice, voices[voice_id].is_spatial);
        }
#endif
    }
}

/* Stops and releases a voice (StopVoice is defined with the class). */

/* Records a loop voice's key, fade distances and volume. */
// FUNCTION: BIONICLE 0x5720b0
void SoundVoiceManagerPC::SetVoiceLoopInfo(int voice_id, bh_intptr_t key, int unused, float fade_start, float fade_end, int volume_index) {
    voices[voice_id].sound_key = key;
    voices[voice_id].fade_start = fade_start;
    voices[voice_id].fade_end = fade_end;
    int now = PCSoundUpdateClock;
    voices[voice_id].volume_index = volume_index;
    int hold = NuSound3LoopHoldTime;
    voices[voice_id].unknown_18 = 1;
    voices[voice_id].clock = now;
    voices[voice_id].hold_time = hold;
}

/* Finds the loop voice already started for this position and sample (true), else
 * allocates one from the loop bank (false). */
// FUNCTION: BIONICLE 0x572100
bool SoundVoiceManagerPC::FindLoopVoice(NUVEC *position, int sample_id, int *voice_id) {
    int i;

    if (pc_app_active == 0) {
        *voice_id = -1;
        return false;
    }
    for (i = 0; i < 64; i++) {
        if (voices[i].sample_id == sample_id && voices[i].sound_key == (bh_intptr_t)position && voices[i].unknown_19 == 0) {
            *voice_id = i;
            return true;
        }
    }
    *voice_id = AllocateVoice(sample_id, 1);
    return false;
}

/* The volume a sound at position is heard at from the listener (0 beyond the fade end);
 * relative gets its position in the listener's space. */
// FUNCTION: BIONICLE 0x572170
static int PCSoundPositionVolume(NUVEC *relative, NUVEC *position, int volume) {
    float distsq;
    float dist;
    float scale;

    if (NuSound3Listener == NULL) {
        NuSound3Listener = &global_camera.mtx;
    }
    if (nusound_fade_end <= nusound_fade_start) {
        nusound_fade_end = nusound_fade_start;
    }
    NuVecInvMtxTransform(relative, position, NuSound3Listener);
    distsq = NuVecMagSqr(relative);
    if (distsq > nusound_fade_end * nusound_fade_end) {
        return 0;
    }
    dist = NuFsqrt(distsq);
    if (dist > nusound_fade_start) {
        scale = (nusound_fade_end - dist) / (nusound_fade_end - nusound_fade_start);
    } else {
        scale = 1.0f;
    }
    return (int)(volume * scale);
}

/* Queries a voice's 3D interface (first time) and sets its position. */
// FUNCTION: BIONICLE 0x572230
void SoundVoiceManagerPC::Setup3DVoice(int voice_id, NUVEC *position, int update_mode) {
    SoundVoicePC *slot = &voices[voice_id];
    DWORD apply = update_mode == 0;

    if (slot->aux == NULL) {
        if (slot->voice->QueryInterface(PCIID_DirectSound3DBuffer, (void **)&slot->aux) < 0) {
            return;
        }
        slot->aux->SetMaxDistance(1.0e9f, apply);
        slot->aux->SetMinDistance(1.0e9f, apply);
        slot->aux->SetMode(DS3DMODE_HEADRELATIVE, apply);
    }
    slot->aux->SetPosition(position->x, position->y, position->z, apply);
}

/* Sets a loop voice's volume from the table. */
// FUNCTION: BIONICLE 0x5722b0
void SoundVoiceManagerPC::SetVolumeTableIndex(int voice_id, int volume_index) {
    IDirectSoundBuffer *v = voices[voice_id].voice;
    int index;
    int level;

    voices[voice_id].volume_index = volume_index;
    if (v == NULL) {
        return;
    }
    index = volume_index;
    if (index > 0x3fff) {
        index = 0;
    }
    level = (int)NuSound3VolumeTable[index] - SoundVoiceVolumeOffset;
    level = level > 0 ? 0 : level;
    if (level < -10000) {
        level = -10000;
    }
    v->SetVolume(level);
}

/* Sets a voice's playback frequency from a pitch parameter. */
// FUNCTION: BIONICLE 0x572310
void SoundVoiceManagerPC::SetFrequencyParameter(int voice_id, int parameter) {
    if (voices[voice_id].voice == NULL) {
        return;
    }
    if (parameter < 0) {
        parameter = -parameter;
    }
    voices[voice_id].voice->SetFrequency((DWORD)((float)(parameter * 44100.0f) * 0.00026574542f));
}

/* The sound layer's DirectSound object (Bink opens its audio on it). */
// FUNCTION: BIONICLE 0x572360
extern "C" IDirectSound8 *NuFmvGetSoundFactory(void) {
    return SoundVoiceManager.factory;
}

/* Sets a flag on the voice manager (nothing in the game reads it; name ours); returns the old. */
// FUNCTION: BIONICLE 0x572370
extern "C" int PCSoundSetOptionD14(int mode) {
    int old = SoundVoiceManager.option_d14;
    SoundVoiceManager.option_d14 = mode != 0;
    return old;
}

/* Builds the volume table and the sample names; the first call also creates DirectSound. */
// FUNCTION: BIONICLE 0x572390
extern "C" void NuSoundSetSampleTable(NUSOUND_FILENAME_INFO *nfi, VARIPTR *buff, VARIPTR end) {
    char dir[0x800];
    char filename[0x800];
    int i;

    if (PCSoundSampleTable == NULL) {
        SoundVoiceManager.Init(0, 0, 1);
    } else {
        SoundVoiceManager.ClearSamples();
    }
    PCSoundSampleTable = nfi;
    SoundSampleCount = 0;
    while (nfi[SoundSampleCount].ID != -1) {
        SoundSampleCount++;
    }
    for (i = 0; i <= 0x3fff; i++) {
        if (i == 0) {
            NuSound3VolumeTable[i] = -10000.0f;
        } else {
            NuSound3VolumeTable[i] = (float)log10((float)i * 6.1038881e-05f) * 2000.0f;
        }
    }
    for (i = 0; i < SoundSampleCount; i++) {
        NuStrLen(PCSoundSampleTable[i].Filename);
        NuFileGetCurrentDirectory(dir);
        // STRING: BIONICLE 0x5d9ff8
        sprintf(filename, "%s%s", dir, PCSoundSampleTable[i].Filename);
        if (PCSoundSampleTable[i].ID < 0x1000) {
            SoundVoiceManager.SetSampleName(filename, i);
        }
    }
}

/* The loader thread: when the game's request bits change, loads or unloads the samples. */
// FUNCTION: BIONICLE 0x5724e0
static DWORD WINAPI PCSoundSampleWorker(void *unused) {
    char dir[0x104];
    char filename[0x104];
    int i;

    do {
        WaitForSingleObject(PCSoundMixEvent, INFINITE);
        if (PCSoundSampleWorkerStop != 0) {
            break;
        }
        if (PCSoundMixDestination != NULL) {
            EnterCriticalSection(&SoundSampleCriticalSection);
            for (i = 0; i < SoundSampleCount; i++) {
                if (PCSoundSampleWorkerStop != 0) {
                    break;
                }
                bool loaded = SoundVoiceManager.samples[i].valid_byte;
                unsigned short bits = PCSoundMixDestination[i / 16] & (1 << (i & 15));
                bool requested = bits != 0;
                if (requested != loaded) {
                    if (requested) {
                        if (SoundVoiceManager.samples[i].failed_byte == 0) {
                            NuFileGetCurrentDirectory(dir);
                            sprintf(filename, "%s%s", dir, PCSoundSampleTable[i].Filename);
                            if (PCSoundSampleTable[i].ID < 0x1000) {
                                SoundVoiceManager.SetSampleName(filename, i);
                            } else {
                                SoundVoiceManager.LoadSample(PCSoundSampleTable[i].Filename, i);
                            }
                        }
                    } else {
                        SoundVoiceManager.UnloadSample(i);
                    }
                }
            }
            LeaveCriticalSection(&SoundSampleCriticalSection);
        }
    } while (PCSoundSampleWorkerStop == 0);
    PCSoundSampleWorkerHandle = NULL;
    return 0;
}

/* Sets up the sample array in the caller's buffer, the sample table, the locks and the
 * loader thread. */
// FUNCTION: BIONICLE 0x572670
extern "C" int NuSoundInitPS(NUSOUNDINITINFO *info) {
    VARIPTR zero;

    SoundVoiceManager.samples = (SoundSamplePC *)(((bh_uintptr_t)info->buff->voidptr + 3) & ~(bh_uintptr_t)3);
    info->buff->intaddr = (info->buff->intaddr + 3) & ~(bh_uintptr_t)3;
    info->buff->intaddr += info->maxsamples * sizeof(SoundSamplePC);
    memset(SoundVoiceManager.samples, 0, info->maxsamples * sizeof(SoundSamplePC));
    PCSoundSampleLimit = info->maxsamples;
    zero.intaddr = 0;
    if (info->nfi != NULL) {
        NuSoundSetSampleTable(info->nfi, NULL, zero);
    }
    InitializeCriticalSection(&SoundVoiceCriticalSection);
    InitializeCriticalSection(&SoundSampleCriticalSection);
    // STRING: BIONICLE 0x5e09a8
    PCSoundMixEvent = CreateEventA(NULL, FALSE, FALSE, "SpotManager Event");
    if (PCSoundMixEvent != NULL) {
        PCSoundSampleWorkerHandle = CreateThread(NULL, 0, PCSoundSampleWorker, NULL, CREATE_SUSPENDED, NULL);
        if (PCSoundSampleWorkerHandle == NULL) {
            DeleteObject(PCSoundMixEvent);
            PCSoundMixEvent = NULL;
        }
        SetThreadPriority(PCSoundSampleWorkerHandle, THREAD_PRIORITY_LOWEST);
        ResumeThread(PCSoundSampleWorkerHandle);
    }
    NuSound3Initialized = 1;
    return 1;
}

/* Plays a sample (the priority is ignored, so NuSoundPlay shares this function). */
// FUNCTION: BIONICLE 0x572770
extern "C" void NuSoundPlayPri(int SSample, int VolL, int VolR, int Pitch, float BuzzTimer, int RumbleStrength, float Sustain, float Release, int pri) {
    int voice;
    int index;

    if (SoundVoiceManager.samples[SSample].valid_byte != 0) {
        voice = SoundVoiceManager.AllocateVoice(SSample, 0);
        if (voice > -1) {
            index = VolL;
            if (index > 0x3fff) {
                index = 0;
            }
            SoundVoiceManager.SetVoice(voice, false, NuSound3VolumeTable[index], 0);
        }
    }
}

/* Plays a sample at a position, attenuated by distance. */
// FUNCTION: BIONICLE 0x5727d0
extern "C" void NuSoundPlay3dPri(NUVEC *pos, int SSample, int VolL, int VolR, int Pitch, float BuzzTimer, int RumbleStrength, float RumbleSustain, float RumbleRelease, int pri) {
    NUVEC relative;
    int volume;
    int voice;
    int index;

    if (SoundVoiceManager.samples[SSample].valid_byte != 0) {
        volume = PCSoundPositionVolume(&relative, pos, VolL);
        if (volume != 0) {
            voice = SoundVoiceManager.AllocateVoice(SSample, 0);
            if (voice > -1) {
                SoundVoiceManager.Setup3DVoice(voice, &relative, 1);
                index = volume;
                if (index > 0x3fff) {
                    index = 0;
                }
                SoundVoiceManager.SetVoice(voice, false, NuSound3VolumeTable[index], 0);
                PCSoundStartedOneShotCount++;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x572870
extern "C" void NuSoundPlay3d(NUVEC *pos, int SSample, int VolL, int VolR, int Pitch, float BuzzTimer, int RumbleStrength, float RumbleSustain, float RumbleRelease) {
    NuSoundPlay3dPri(pos, SSample, VolL, VolR, Pitch, BuzzTimer, RumbleStrength, RumbleSustain, RumbleRelease, 0);
}

/* Plays (or updates) a looping sample at a position. */
// FUNCTION: BIONICLE 0x5728b0
extern "C" void NuSoundPlay3dLoopSfx(NUVEC *pos, int SSample, int VolL, int VolR, int Pitch, float BuzzTimer, int RumbleStrength, float RumbleSustain, float RumbleRelease) {
    NUVEC relative;
    int volume;
    int voice;
    bool found;
    int index;

    if (SoundVoiceManager.samples[SSample].valid_byte != 0) {
        volume = PCSoundPositionVolume(&relative, pos, VolL);
        if (volume != 0) {
            found = SoundVoiceManager.FindLoopVoice(pos, SSample, &voice);
            if (voice > -1) {
                SoundVoiceManager.SetVoiceLoopInfo(voice, (bh_intptr_t)pos, SSample, nusound_fade_start, nusound_fade_end, VolL);
                if (!found) {
                    SoundVoiceManager.Setup3DVoice(voice, &relative, 1);
                    index = volume;
                    if (index > 0x3fff) {
                        index = 0;
                    }
                    SoundVoiceManager.SetVoice(voice, true, NuSound3VolumeTable[index], 0);
                    PCSoundStartedLoopCount++;
                } else {
                    SoundVoiceManager.Setup3DVoice(voice, &relative, 0);
                    SoundVoiceManager.SetVolumeTableIndex(voice, volume);
                    SoundVoiceManager.SetFrequencyParameter(voice, Pitch);
                    PCSoundUpdatedLoopCount++;
                }
            }
        }
    }
}

/* Stops a stereo stream (0 or 1). */
// FUNCTION: BIONICLE 0x5729d0
extern "C" void NuSoundStopStereoStream(int stereostream) {
    if (stereostream >= 0 && stereostream <= 1) {
        NuSound3StereoStreams[stereostream]->Stop();
    }
}

// FUNCTION: BIONICLE 0x5729f0
extern "C" void NuSoundResumeStereoStream(int stereostream) {
    if (stereostream >= 0 && stereostream <= 1) {
        NuSound3StereoStreams[stereostream]->Resume();
    }
}

// FUNCTION: BIONICLE 0x572a10
extern "C" void NuSoundPauseStereoStream(int stereostream) {
    if (stereostream >= 0 && stereostream <= 1) {
        NuSound3StereoStreams[stereostream]->Pause();
    }
}

#ifdef __clang__
extern "C" int NuFParOriginalBytes(long long offset, void *out, int n); /* nufpar.c */

/* (int)NuSound3VolumeTable[index] as the original reads it. A negative volume (the music fader, which
 * SoundManager multiplies by 1 - the screen fade, goes below 0 while the fade is over 1) gets past the
 * guard below and reads 4 * -index bytes before the table (0x34c62d0). From -7548 to -2068 that is
 * nufpar.c's .bss: from -7548 to -3453 its four file buffers (0x34bece0), the text the parsers last
 * read, which the port's buffers hold as well; then its parsers. The port builds read those bytes;
 * further from the table (other files' globals) they take 0, what most of it reads as in the original
 * (docs/linux.md 1.22). Such a float can be anything: out of int's range or a NaN it converts to
 * 0x80000000, as the original's __ftol makes it (DirectSound refuses that volume). */
static int NuSound3VolumeLevel(int index) {
    float f = 0.0f;

    if (index >= 0) {
        return (int)NuSound3VolumeTable[index];
    }
    NuFParOriginalBytes(0x34c62d0LL - 0x34bece0 + 4LL * index, &f, 4);
    if (!(f >= -2147483648.0f && f < 2147483648.0f)) {
        return -2147483647 - 1;
    }
    return (int)f;
}
#endif

// FUNCTION: BIONICLE 0x572a30
extern "C" void NuSoundSetStereoStreamVolume(int stereostream, int vol) {
    int index;

    if (stereostream >= 0 && stereostream <= 1) {
        index = vol;
        if (index > 0x3fff) {
            index = 0;
        }
#ifdef __clang__
        NuSound3StereoStreams[stereostream]->SetVolume(NuSound3VolumeLevel(index));
#else
        NuSound3StereoStreams[stereostream]->SetVolume((int)NuSound3VolumeTable[index]);
#endif
    }
}

/* The status of the queue a stream id belongs to. */
// FUNCTION: BIONICLE 0x572a70
__inline int NuSound3GetStereoStreamStatus(int stream) {
    int queue;

    if (stream == NUSOUND_STREAM_0 || stream == NUSOUND_STREAM_1) {
        queue = 0;
    } else if (stream == NUSOUND_STREAM_2 || stream == NUSOUND_STREAM_3) {
        queue = 1;
    } else {
        return 0;
    }
    return NuSound3StereoStreams[queue]->GetStatus();
}

// FUNCTION: BIONICLE 0x572ac0
extern "C" NUSOUNDSTREAMSTATUS NuSoundGetStereoStreamStatus(int stereostream) {
    if (stereostream == 0) {
        return (NUSOUNDSTREAMSTATUS)NuSound3GetStereoStreamStatus(NUSOUND_STREAM_0);
    }
    return (NUSOUNDSTREAMSTATUS)NuSound3GetStereoStreamStatus(NUSOUND_STREAM_2);
}

/* Starts a stereo stream playing from the sample table's file. */
// FUNCTION: BIONICLE 0x572af0
extern "C" void NuSoundPlayStereoPS(NUSOUNDPLAYSTEREOINFO *i) {
    int a;
    int b;
    int flags;

    if (i->stereostream != 0) {
        a = NUSOUND_STREAM_2;
        b = NUSOUND_STREAM_3;
    } else {
        a = NUSOUND_STREAM_0;
        b = NUSOUND_STREAM_1;
    }
    if (i->SSampleR == -1) {
        i->SSampleR = i->SSampleL + 1;
    }
    if (a != -1 && b != -1) {
        flags = 0;
        if (i->Pitch == 0) {
            flags = 2;
        }
        if (PCSoundSampleTable[i->SSampleL].LoopInfo == 0) {
            flags |= 1;
        }
        NuSound3StereoStreams[i->stereostream]->Stop();
        NuSound3StereoStreams[i->stereostream]->SetStreamFile(SoundVoiceManager.samples[i->SSampleL].file_name, i->foffset);
        NuSound3StereoStreams[i->stereostream]->SetStreamFlags(flags);
    }
}

/* Sets the request table: one bit per sample, shortcount shorts. */
// FUNCTION: BIONICLE 0x572ba0
extern "C" void NuSoundSetRequestTable(short *tab, int shortcount) {
    if (PCSoundMixSampleCount != shortcount) {
        PCSoundMixDestination = (unsigned short *)NuMemAllocAt(shortcount * 2, 0x73b);
        memset(PCSoundMixDestination, 0, shortcount * 2);
    }
    PCSoundMixSampleCount = shortcount;
    PCSoundMixSource = tab;
}

/* Stops the queue of a stream id. */
// FUNCTION: BIONICLE 0x572c10
extern "C" void NuSoundStopStereo(int stream) {
    char text[0x40];

    // STRING: BIONICLE 0x5e09d0
    sprintf(text, ">>> NuSoundStopStereo %d", stream);
    if (stream == NUSOUND_STREAM_0) {
        NuSound3StereoStreams[0]->Stop();
    } else {
        NuSound3StereoStreams[1]->Stop();
    }
}

/* Stops and releases every voice. */
// FUNCTION: BIONICLE 0x572c60
void SoundVoiceManagerPC::StopAllVoices(void) {
    int i;

    for (i = 0; i < 64; i++) {
        StopVoice(i);
    }
}

/* Counts the playing voices, fades loops whose hold time ran out and stops finished
 * one-shots. */
// FUNCTION: BIONICLE 0x572cd0
void SoundVoiceManagerPC::UpdateVoices(void) {
    int i;
    DWORD status;
    int elapsed;
    int level;
    IDirectSoundBuffer *buf;

    PCSoundLoopVoiceCount = 0;
    PCSoundOneShotVoiceCount = 0;
    PCSoundUpdateClock = BH_REPLAY_TICKS(timeGetTime()) & 0x7fffffff;
    for (i = 0x20; i < 0x40; i++) {
        buf = voices[i].voice;
        if (buf != NULL) {
            PCSoundLoopVoiceCount++;
            buf->GetStatus(&status);
#if BH_REPLAY
            if (bh_replay_mode) {
                bh_voice_status(i, buf, &status);
            }
#endif
            if (voices[i].sound_key != 0 && (status & DSBSTATUS_LOOPING) != 0) {
                elapsed = PCSoundUpdateClock - voices[i].clock;
                if (elapsed < 0) {
                    elapsed -= 0x80000000;
                }
                voices[i].unknown_19 = elapsed > voices[i].hold_time;
                if (voices[i].unknown_19 != 0) {
                    LONG volume = 0;
                    voices[i].voice->GetVolume(&volume);
                    volume += (int)(nuapi.last_frame_time * -3500.0f);
                    if (volume < -7000) {
                        StopVoice(i);
                    } else {
                        buf = voices[i].voice;
                        level = volume - SoundVoiceVolumeOffset;
                        level = level > 0 ? 0 : level;
                        if (level < -10000) {
                            level = -10000;
                        }
                        buf->SetVolume(level);
                    }
                }
                voices[i].unknown_18 = 0;
            }
        }
    }
    for (i = 0; i < 0x20; i++) {
        buf = voices[i].voice;
        if (buf != NULL) {
            PCSoundOneShotVoiceCount++;
            buf->GetStatus(&status);
#if BH_REPLAY
            if (bh_replay_mode) {
                bh_voice_status(i, buf, &status);
            }
#endif
            if ((status & DSBSTATUS_PLAYING) == 0) {
                StopVoice(i);
            }
        }
    }
}

/* Frees the stream queues, stops the loader thread and frees the request table. */
// FUNCTION: BIONICLE 0x572e50
extern "C" void NuSoundClose(void) {
    if (NuSound3Initialized != 0) {
        if (NuSound3StereoStreams[1] != NULL) {
            delete NuSound3StereoStreams[1];
        }
        if (NuSound3StereoStreams[0] != NULL) {
            delete NuSound3StereoStreams[0];
        }
        NuSound3StereoStreams[1] = NULL;
        NuSound3StereoStreams[0] = NULL;
        if (PCSoundMixEvent != NULL && PCSoundSampleWorkerHandle != NULL) {
            PCSoundSampleWorkerStop = 1;
            SetEvent(PCSoundMixEvent);
            while (PCSoundSampleWorkerHandle != NULL) {
                Sleep(10);
            }
            DeleteObject(PCSoundMixEvent);
            PCSoundMixEvent = NULL;
            PCSoundSampleWorkerHandle = NULL;
        }
        if (PCSoundMixDestination != NULL) {
                NuMemFreeAt(PCSoundMixDestination, 0x5d4);
        }
        PCSoundMixDestination = NULL;
        NuSound3Initialized = 0;
    }
}

/* Per frame: copies the request bits for the loader thread, wakes it, commits the 3D
 * settings and updates the voices. */
// FUNCTION: BIONICLE 0x572f20
extern "C" void NuSoundUpdate(void) {
    if (PCSoundMixDestination != NULL) {
        if (PCSoundMixSource != NULL && PCSoundMixSampleCount != 0) {
            memcpy(PCSoundMixDestination, PCSoundMixSource, PCSoundMixSampleCount * 2);
        }
        if (PCSoundMixEvent != NULL) {
            SetEvent(PCSoundMixEvent);
        }
        if (PCSoundCommitTarget != NULL) {
            PCSoundCommitTarget->CommitDeferredSettings();
        }
        SoundVoiceManager.UpdateVoices();
    }
}

// FUNCTION: BIONICLE 0x572f80
extern "C" void NuSoundKillAllAudio(void) {
    NuSound3StereoStreams[0]->Stop();
    NuSound3StereoStreams[1]->Stop();
    SoundVoiceManager.StopAllVoices();
}

// FUNCTION: BIONICLE 0x572fa0
extern "C" void NuSoundStopSFX(void) {
    SoundVoiceManager.StopAllVoices();
}

/* Before a movie: stops the voices and, if asked, the streams, and waits for the streams
 * to finish. */
// FUNCTION: BIONICLE 0x572fb0
extern "C" void NuFmvStopSound(int stopstreams) {
    SoundVoiceManager.StopAllVoices();
    if (stopstreams != 0) {
        NuSoundStopStereo(NUSOUND_STREAM_0);
        NuSoundStopStereo(NUSOUND_STREAM_2);
        while (NuSound3GetStereoStreamStatus(NUSOUND_STREAM_0) != 0 || NuSound3GetStereoStreamStatus(NUSOUND_STREAM_2) != 0) {
            Sleep(10);
        }
    }
}

/* When the window loses the focus: stops the voices and suspends the streams. */
// FUNCTION: BIONICLE 0x573030
extern "C" void NuSound3SuspendForFocus(void) {
    if (NuSound3Initialized != 0) {
        SoundVoiceManager.StopAllVoices();
        NuSound3StereoStreams[0]->SuspendForFocus();
        NuSound3StereoStreams[1]->SuspendForFocus();
    }
}

/* The static destructor: closes the sound system and releases DirectSound. */
// FUNCTION: BIONICLE 0x573060
SoundVoiceManagerPC::~SoundVoiceManagerPC() {
    int i;

    NuSoundClose();
    for (i = 0; i < 64; i++) {
        if (voices[i].voice != NULL) {
            voices[i].voice->Release();
            voices[i].voice = NULL;
        }
    }
    for (i = 0; i < PCSoundSampleLimit; i++) {
        if (samples[i].buffer != NULL) {
            samples[i].buffer->Release();
            samples[i].buffer = NULL;
        }
    }
    if (unknown_ca8 != NULL) {
        unknown_ca8->Release();
        unknown_ca8 = NULL;
    }
    if (PCSoundCommitTarget != NULL) {
        PCSoundCommitTarget->Release();
        PCSoundCommitTarget = NULL;
    }
    if (primary_buffer != NULL) {
        primary_buffer->Release();
        primary_buffer = NULL;
    }
    if (factory != NULL) {
        factory->Release();
        factory = NULL;
    }
    if (unknown_cac != NULL) {
        unknown_cac->Release();
        unknown_cac = NULL;
    }
    if (unknown_cb0 != NULL) {
        unknown_cb0->Release();
        unknown_cb0 = NULL;
    }
}

/* NuSoundInit with a tag list (NUSOUNDINITTOK ids 1-6: sample table, max samples (+16),
 * reverb type, reverb volume, additional data streams, defer pak load). */
// FUNCTION: BIONICLE 0x573160
extern "C" int NuSoundInitV(VARIPTR *buff, VARIPTR buffend, int StreamChannels, int tokid, ...) {
    NUSOUNDINITINFO i;
    va_list args;

    if (NuSound3Initialized != 0) {
        return 1;
    }
    i.buff = buff;
    i.buffend = buffend;
    i.stream_channels = StreamChannels;
    i.nfi = NULL;
    i.maxsamples = 0x40;
    i.reverbtype = 0;
    i.reverbvol = 0x1fff;
    i.additional_data_streams = 1;
    i.defer_pak_load = 0;
    va_start(args, tokid);
    while (tokid != 0) {
        switch (tokid) {
        case 1:
            i.nfi = va_arg(args, NUSOUND_FILENAME_INFO *);
            break;
        case 2:
            i.maxsamples = va_arg(args, int) + 0x10;
            break;
        case 3:
            i.reverbtype = va_arg(args, int);
            break;
        case 4:
            i.reverbvol = va_arg(args, int);
            break;
        case 5:
            i.additional_data_streams = va_arg(args, int);
            break;
        case 6:
            i.defer_pak_load = va_arg(args, int);
            break;
        }
        tokid = va_arg(args, int);
    }
    return NuSoundInitPS(&i);
}

/* NuSoundPlayStereo with a tag list. */
// FUNCTION: BIONICLE 0x573250
extern "C" void NuSoundPlayStereoV(NUSOUNDPLAYTOK tok, ...) {
    NUSOUNDPLAYSTEREOINFO i;
    va_list args;

    if (NuSound3Initialized != 0) {
        i.stereostream = 0;
        i.use_looptype = -1;
        i.SSampleR = -1;
        i.SSampleL = -1;
        i.VolR = 0x3fff;
        i.VolL = 0x3fff;
        i.Pitch = -1;
        i.foffset = 0.0f;
        va_start(args, tok);
        while (NUSOUNDPLAYTOK_END != tok) {
            switch (tok) {
            case NUSOUNDPLAYTOK_NULL:
            case NUSOUNDPLAYTOK_END:
                goto next;
            case NUSOUNDPLAYTOK_STEREOSTREAM:
                i.stereostream = va_arg(args, int);
                break;
            case NUSOUNDPLAYTOK_SAMPLE:
                i.SSampleL = va_arg(args, int);
                i.SSampleR = i.SSampleL + 1;
                break;
            case NUSOUNDPLAYTOK_SAMPLEL:
                i.SSampleL = va_arg(args, int);
                break;
            case NUSOUNDPLAYTOK_SAMPLER:
                i.SSampleR = va_arg(args, int);
                break;
            case NUSOUNDPLAYTOK_VOL:
                i.VolL = i.VolR = va_arg(args, int);
                break;
            case NUSOUNDPLAYTOK_VOLL:
                i.VolL = va_arg(args, int);
                break;
            case NUSOUNDPLAYTOK_VOLR:
                i.VolR = va_arg(args, int);
                break;
            case NUSOUNDPLAYTOK_PITCH:
                i.Pitch = va_arg(args, int);
                break;
            case NUSOUNDPLAYTOK_STARTOFFSET:
                i.foffset = (float)va_arg(args, double);
                break;
            case NUSOUNDPLAYTOK_LOOPTYPE:
                i.looptype = va_arg(args, int);
                break;
            case NUSOUNDPLAYTOK_PAUSED:
                i.Pitch = 0;
                break;
            }
        next:
            tok = (NUSOUNDPLAYTOK)va_arg(args, int);
        }
        if (i.SSampleR == -1) {
            i.SSampleR = i.SSampleL + 1;
        }
        NuSoundPlayStereoPS(&i);
    }
}

/* Chooses the sample file extension (from the command line). */
// FUNCTION: BIONICLE 0x5733d0
extern "C" void PCSetSampleFilenameExtension(char *ext) {
    PCSampleFilenameExtension = ext;
}

/* Scans the file's chunks for the one with this four-character tag; chunk gets its id, size
 * and the file offset of its data. */
// FUNCTION: BIONICLE 0x5733e0
int WavReader::FindChunk(HANDLE h, const char *tag, DWORD *chunk) {
    DWORD id;
    DWORD got;

    id = (tag[3] << 8 | tag[2]) << 8 | tag[1];
    id = id << 8 | tag[0];
    while (ReadFile(h, chunk, 8, &got, NULL) && got == 8) {
        if (chunk[0] == id) {
            chunk[2] = SetFilePointer(h, 0, NULL, FILE_CURRENT);
            return 1;
        }
        if (SetFilePointer(h, chunk[1], NULL, FILE_CURRENT) == -1) {
            break;
        }
    }
    return 0;
}

/* Seeks past a chunk. */
// FUNCTION: BIONICLE 0x573480
int WavReader::SkipChunk(HANDLE h, DWORD *chunk) {
    return SetFilePointer(h, chunk[2] + chunk[1], NULL, FILE_BEGIN) != -1;
}

/* Opens a WAVE file and finds its format and data; format gets a copy of the format. */
// FUNCTION: BIONICLE 0x5734b0
int WavReader::Open(const char *path, WAVEFORMATEX *out) {
    DWORD chunk[3];
    DWORD header[3];
    DWORD got;

    file = NULL;
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        if (ReadFile(file, header, 0xc, &got, NULL) && got == 0xc && header[0] == 0x46464952 && header[2] == 0x45564157) {
            // STRING: BIONICLE 0x5e09f8
            if (FindChunk(file, "fmt ", chunk) && chunk[1] >= 0x10) {
                if (ReadFile(file, &format, 0x10, &got, NULL) && got == 0x10) {
                    format.cbSize = 0;
                    if (out != NULL) {
                        *out = format;
                    }
                    if (format.wFormatTag == 1) {
                        SkipChunk(file, chunk);
                        // STRING: BIONICLE 0x5e09f0
                        if (FindChunk(file, "data", chunk)) {
                            data_start = chunk[2];
                            data_size = chunk[1];
                            if (data_size != 0) {
                                start_sample = 0;
                                end_sample = data_size / format.nBlockAlign - 1;
                                return 0;
                            }
                        }
                    }
                }
            }
        }
        CloseHandle(file);
        file = NULL;
    }
    return E_FAIL;
}

/* The size of the sample data in bytes. */
// FUNCTION: BIONICLE 0x573620
__inline int WavReader::GetSize(void) {
    if (file != NULL) {
        return (end_sample - start_sample) * format.nBlockAlign;
    }
    return 0;
}

/* Reads up to bytes of whole samples at the current position. */
// FUNCTION: BIONICLE 0x573640
int WavReader::Read(void *buffer, DWORD bytes, DWORD *read) {
    DWORD got;
    int samples;
    int total;
    int pos;

    if (file != NULL) {
        samples = bytes / format.nBlockAlign;
        if (samples >= end_sample - current_sample) {
            samples = end_sample - current_sample;
        }
        total = format.nBlockAlign * samples;
        // The seek offset is a value of its own: the original multiplies it (0x573668) before
        // loading data_start (0x57366d) and adds data_start + pos (0x573677).
        pos = current_sample * format.nBlockAlign;
        if (SetFilePointer(file, data_start + pos, NULL, FILE_BEGIN) != -1) {
            if (ReadFile(file, buffer, total, &got, NULL) && total == got) {
                if (read != NULL) {
                    *read = got;
                }
                current_sample += samples;
                return 0;
            }
        }
    }
    if (read != NULL) {
        *read = 0;
    }
    return E_FAIL;
}

/* Seeks to a time in seconds (clamped to the data); returns the byte position. */
// FUNCTION: BIONICLE 0x5736e0
int WavReader::SeekTime(float seconds) {
    int align = format.nBlockAlign;
    int sample;
    int limit;
    int result;

    sample = (int)((format.nAvgBytesPerSec / align) * seconds);
    current_sample = sample;
    limit = PCMIN(end_sample, sample);
    if (start_sample > limit) {
        result = start_sample;
    } else {
        result = end_sample;
        if (result >= sample) {
            result = sample;
        }
    }
    current_sample = result;
    return align * result;
}

/* Queues a command for the stream thread; false when the queue (8 entries) is full. */
// FUNCTION: BIONICLE 0x573750
int SoundQueue::SendCommand(int command, int arg) {
    int queued = 0;

    EnterCriticalSection(&queue_lock);
    if (count < 8) {
        commands[tail] = command;
        args[tail] = arg;
        tail = (tail + 1) & 7;
        count++;
        queued = 1;
#if BH_REPLAY
        __atomic_fetch_add(&bh_queue_sent[bh_queue_index(this)], 1, __ATOMIC_RELEASE);
#endif
    }
    LeaveCriticalSection(&queue_lock);
    if (queued != 0) {
        SetEvent(command_event);
    }
    return queued;
}

/* Reads the next bytes of the file into the ring buffer at the write position (silence
 * past the end, or the file again from the start when looping). */
// FUNCTION: BIONICLE 0x5737d0
int SoundQueue::FillBuffer(int bytes, int flags) {
    DWORD play;
    void *p1;
    void *p2;
    DWORD n1;
    DWORD n2;
    DWORD got;
    int done;
    int chunk;
    HRESULT hr;

    if ((flags & 2) == 0) {
        if (buffer->GetCurrentPosition(&play, NULL) >= 0) {
            if ((int)play >= write_position && (int)play < write_position + bytes) {
                return 0;
            }
        }
    }
    done = PCMIN(bytes, reader->GetSize() - read_position);
    hr = buffer->Lock(write_position, bytes, &p1, &n1, &p2, &n2, 0);
    if (hr == DSERR_BUFFERLOST) {
        if (buffer->Restore() < 0) {
            return bytes;
        }
        hr = buffer->Lock(write_position, bytes, &p1, &n1, &p2, &n2, 0);
    }
    if (hr >= 0) {
        if (n1 < (DWORD)bytes) {
            buffer->Unlock(p1, 0, p2, 0);
        } else {
            if ((flags & 1) != 0) {
                done = 0;
            } else if (done != 0) {
                hr = reader->Read(p1, done, &got);
                if (hr < 0) {
                    read_position = reader->GetSize();
                    done = 0;
                    hr = buffer->Stop();
                    if (hr >= 0) {
                        state = 0;
                    }
                } else if (got != (DWORD)done) {
                    read_position = reader->GetSize();
                    done = 0;
                    hr = buffer->Stop();
                    if (hr >= 0) {
                        state = 0;
                    }
                }
            }
            if ((this->flags & 1) != 0) {
                if (done < bytes) {
                    do {
                        if (reader->file != NULL) {
                            reader->current_sample = reader->start_sample;
                        }
                        read_position = 0;
                        chunk = PCMIN(reader->GetSize() - read_position, bytes - done);
                        hr = reader->Read((char *)p1 + done, chunk, &got);
                        if (hr < 0 || got != (DWORD)chunk) {
                            read_position = reader->GetSize();
                            memset(p1, 0, bytes);
                            if (buffer->Stop() >= 0) {
                                state = 0;
                            }
                            done = chunk;
                            break;
                        }
                        done += chunk;
                        if (done >= bytes) {
                            done = chunk;
                            break;
                        }
                    } while (1);
                }
            } else if (done < bytes) {
                memset((char *)p1 + done, 0, bytes - done);
            }
            buffer->Unlock(p1, bytes, p2, 0);
        }
        EnterCriticalSection(&queue_lock);
        read_position += done;
        write_position = (write_position + bytes) % (sections * (int)format.nAvgBytesPerSec);
        LeaveCriticalSection(&queue_lock);
        return 1;
    }
    return bytes;
}

/* The stream thread: refills the ring buffer when its notifications fire and carries out
 * the queued commands (1 set file, 2 set flags and start, 3 stop, 4 pause, 5 resume,
 * 6 quit). */
// FUNCTION: BIONICLE 0x573b10
int SoundQueue::Run(void) {
    int quit = 0;
    int cmd;
    int arg;
    int size;
    WAVEFORMATEX format2;

    do {
        switch (WaitForMultipleObjects(2, &notify_event, FALSE, INFINITE)) {
        case WAIT_OBJECT_0:
            if (stream_open >= 0) {
                FillBuffer(sections * format.nAvgBytesPerSec / 4, 0);
            }
            break;
        case WAIT_OBJECT_0 + 1:
            ResetEvent(command_event);
            cmd = 0;
            EnterCriticalSection(&queue_lock);
            if (count > 0) {
                arg = args[head];
                cmd = commands[head];
                head = (head + 1) & 7;
                count--;
            }
            LeaveCriticalSection(&queue_lock);
            while (cmd != 0) {
                EnterCriticalSection(&state_lock);
                switch (cmd) {
                case 1:
                    NuStrNCpy(next_filename, filename, 0x104);
                    next_start_time = start_time;
                    LeaveCriticalSection(&name_lock);
                    if (state == 2) {
                        buffer->Stop();
                        state = 0;
                    }
                    read_position = 0;
                    write_position = 0;
                    stream_open = -1;
                    reader->Close();
                    if (reader->Open(next_filename, &format2) >= 0) {
                        stream_open = 1;
                    }
                    break;
                case 2:
                    if (stream_open >= 0 && state != 2) {
                        read_position = 0;
                        write_position = 0;
                        flags = 0;
                        if (reader->file != NULL) {
                            reader->current_sample = reader->start_sample;
                        }
                        size = sections * format.nAvgBytesPerSec;
                        state = 1;
                        read_position = reader->SeekTime(next_start_time);
                        FillBuffer(size, 2);
                        if (buffer->SetCurrentPosition(0) >= 0) {
                            if ((arg & 2) != 0) {
                                state = 3;
                                flags = arg;
                            } else if (buffer->Play(0, 0, DSBPLAY_LOOPING) >= 0) {
                                state = 2;
                                flags = arg;
                            }
                        }
                    }
                    break;
                case 3:
                    if (buffer->Stop() >= 0) {
                        write_position = 0;
                        FillBuffer(sections * format.nAvgBytesPerSec, 3);
                    }
                    state = 0;
                    break;
                case 4:
                    if (state == 2) {
                        if (buffer->Stop() >= 0) {
                            state = 3;
                        }
                    }
                    break;
                case 5:
                    if (state == 3) {
                        if (buffer->Play(0, 0, DSBPLAY_LOOPING) >= 0) {
                            state = 2;
                        }
                    }
                    break;
                case 6:
                    thread = NULL;
                    quit = 1;
                    break;
                }
                LeaveCriticalSection(&state_lock);
#if BH_REPLAY
                __atomic_fetch_add(&bh_queue_done[bh_queue_index(this)], 1, __ATOMIC_RELEASE);
#endif
                cmd = 0;
                EnterCriticalSection(&queue_lock);
                if (count > 0) {
                    arg = args[head];
                    cmd = commands[head];
                    head = (head + 1) & 7;
                    count--;
                }
                LeaveCriticalSection(&queue_lock);
            }
            break;
        }
    } while (quit == 0);
    return 0;
}

/* Sets the file (and start time) to stream. */
// FUNCTION: BIONICLE 0x573e20
int SoundQueue::SetStreamFile(const char *name, float start) {
    if (this == NULL) {
        return 0;
    }
    if (valid == 0) {
        return 0;
    }
    EnterCriticalSection(&name_lock);
    NuStrNCpy(filename, (char *)name, 0x104);
    start_time = start;
    return SendCommand(1, 0);
}

// FUNCTION: BIONICLE 0x573e80
int SoundQueue::SetStreamFlags(int flags) {
    if (this == NULL) {
        return 0;
    }
    if (valid == 0) {
        return 0;
    }
    return SendCommand(2, flags);
}

// FUNCTION: BIONICLE 0x573ea0
int SoundQueue::Stop(void) {
    if (this == NULL) {
        return 0;
    }
    if (valid == 0) {
        return 0;
    }
    return SendCommand(3, 0);
}

// FUNCTION: BIONICLE 0x573ec0
int SoundQueue::Pause(void) {
    if (this == NULL) {
        return 0;
    }
    if (valid == 0) {
        return 0;
    }
    return SendCommand(4, 0);
}

// FUNCTION: BIONICLE 0x573ee0
int SoundQueue::Resume(void) {
    if (this == NULL) {
        return 0;
    }
    if (valid == 0) {
        return 0;
    }
    return SendCommand(5, 0);
}

// FUNCTION: BIONICLE 0x573f00
int SoundQueue::SetVolume(int volume) {
    if (this == NULL) {
        return 0;
    }
    buffer->SetVolume(volume);
    return 1;
}

/* 0 idle, 1 playing, 2 busy (commands pending or starting). */
// FUNCTION: BIONICLE 0x573f20
int SoundQueue::GetStatus(void) {
    if (this != NULL) {
#if BH_REPLAY
        if (bh_replay_mode) {
            bh_queue_settle(this);
        }
#endif
        if (state == 2) {
            return 1;
        }
        if (count == 0) {
            if (state == 0) {
                return 0;
            }
            if (state == 3) {
                return 0;
            }
        }
        return 2;
    }
    return 0;
}

/* Pauses the buffer for a lost focus; the state lock stays held until CancelPause. */
// FUNCTION: BIONICLE 0x573f50
void SoundQueue::SuspendForFocus(void) {
    if (this != NULL) {
        EnterCriticalSection(&state_lock);
        if (state == 2) {
            buffer->Stop();
        }
        suspended = 1;
    }
}

// FUNCTION: BIONICLE 0x573f80
void SoundQueue::CancelPause(void) {
    if (this != NULL && suspended != 0) {
        if (state == 2) {
            buffer->Play(0, 0, DSBPLAY_LOOPING);
        }
        suspended = 0;
        LeaveCriticalSection(&state_lock);
    }
}

/* The stream thread's entry point. */
// FUNCTION: BIONICLE 0x573fc0
static DWORD WINAPI PCSoundStreamWorker(void *queue) {
    return ((SoundQueue *)queue)->Run();
}

/* Sets up the format (config 1-8), the DirectSound ring buffer with four notification
 * points, the events and the thread. */
// FUNCTION: BIONICLE 0x573fd0
SoundQueue::SoundQueue(IDirectSound8 *ds, int fmt) {
    IDirectSoundBuffer *tmp;
    IDirectSoundNotify *notify;
    DSBPOSITIONNOTIFY positions[16];
    DWORD total;

    config = fmt;
    valid = 0;
    memset(&format, 0, sizeof(format));
    memset(filename, 0, sizeof(filename));
    memset(next_filename, 0, sizeof(next_filename));
    format.wFormatTag = 1;
    switch (config) {
    case 1:
        format.nChannels = 1;
        format.nSamplesPerSec = 22050;
        format.nBlockAlign = 1;
        format.wBitsPerSample = 8;
        sections = 4;
        break;
    case 2:
        format.nChannels = 1;
        format.nSamplesPerSec = 22050;
        format.nBlockAlign = 2;
        format.wBitsPerSample = 16;
        sections = 3;
        break;
    case 3:
        format.nChannels = 2;
        format.nSamplesPerSec = 22050;
        format.nBlockAlign = 2;
        format.wBitsPerSample = 8;
        sections = 3;
        break;
    case 4:
        format.nChannels = 2;
        format.nSamplesPerSec = 22050;
        format.nBlockAlign = 4;
        format.wBitsPerSample = 16;
        sections = 3;
        break;
    case 5:
        format.nChannels = 1;
        format.nSamplesPerSec = 44100;
        format.nBlockAlign = 2;
        format.wBitsPerSample = 16;
        sections = 3;
        break;
    case 6:
        format.nChannels = 2;
        format.nSamplesPerSec = 44100;
        format.nBlockAlign = 4;
        format.wBitsPerSample = 16;
        sections = 3;
        break;
    case 7:
        format.nChannels = 1;
        format.nSamplesPerSec = 48000;
        format.nBlockAlign = 2;
        format.wBitsPerSample = 16;
        sections = 3;
        break;
    case 8:
        format.nChannels = 2;
        format.nSamplesPerSec = 48000;
        format.nBlockAlign = 4;
        format.wBitsPerSample = 16;
        sections = 3;
        break;
    }
    format.nAvgBytesPerSec = format.nBlockAlign * format.nSamplesPerSec;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPOSITIONNOTIFY;
    desc.dwBufferBytes = sections * format.nAvgBytesPerSec;
    desc.lpwfxFormat = &format;
    tmp = NULL;
    buffer = NULL;
    command_event = (HANDLE)-1;
    notify_event = (HANDLE)-1;
    tail = 0;
    head = 0;
    count = 0;
    stream_open = -1;
    flags = 0;
    suspended = 0;
    reader = new WavReader;
    state = 0;
    InitializeCriticalSection(&queue_lock);
    InitializeCriticalSection(&state_lock);
    InitializeCriticalSection(&name_lock);
    if (ds->CreateSoundBuffer(&desc, &tmp, NULL) >= 0) {
        if (tmp->QueryInterface(PCIID_DirectSoundBuffer8, (void **)&buffer) >= 0) {
            notify_event = CreateEventA(NULL, FALSE, FALSE, NULL);
            command_event = CreateEventA(NULL, TRUE, FALSE, NULL);
            if (notify_event != (HANDLE)-1 && command_event != (HANDLE)-1) {
                if (buffer->QueryInterface(PCIID_DirectSoundNotify, (void **)&notify) >= 0) {
                    HANDLE ev = notify_event;
                    total = sections * format.nAvgBytesPerSec;
                    positions[1].dwOffset = total / 4;
                    positions[2].dwOffset = total * 2 / 4;
                    positions[3].dwOffset = total * 3 / 4;
                    positions[0].dwOffset = 0;
                    positions[0].hEventNotify = ev;
                    positions[1].hEventNotify = ev;
                    positions[2].hEventNotify = ev;
                    positions[3].hEventNotify = ev;
                    if (notify->SetNotificationPositions(4, positions) >= 0) {
                        thread = CreateThread(NULL, 0, PCSoundStreamWorker, this, CREATE_SUSPENDED, &thread_id);
                        if (thread != NULL) {
                            SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
                            ResumeThread(thread);
                            valid = 1;
                        }
                    }
                    notify->Release();
                }
            }
        }
        tmp->Release();
    }
}

/* Stops the thread and releases the buffer, events and locks. */
// FUNCTION: BIONICLE 0x5742e0
SoundQueue::~SoundQueue() {
    if (valid != 0) {
        if (suspended != 0) {
            CancelPause();
        }
        if (valid != 0) {
            SendCommand(3, 0);
        }
        SendCommand(6, 0);
        while (thread != NULL) {
            Sleep(10);
        }
    }
    if (reader != NULL) {
        delete reader;
    }
    reader = NULL;
    DeleteCriticalSection(&name_lock);
    DeleteCriticalSection(&state_lock);
    DeleteCriticalSection(&queue_lock);
    if (command_event != (HANDLE)-1) {
        CloseHandle(command_event);
    }
    if (notify_event != (HANDLE)-1) {
        CloseHandle(notify_event);
    }
    command_event = (HANDLE)-1;
    notify_event = (HANDLE)-1;
    if (buffer != NULL) {
        buffer->Release();
    }
    buffer = NULL;
    valid = 0;
}
