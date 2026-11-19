#include "audio.h"
#include "nucamera.h"
#include "nurand.h"
#include "nustring.h"
#include "numem.h"
#include "gcutscn.h"
#include <string.h>

void fnAudioSample(NUFPAR *f);

/* The game's sound layer (PS2: gamelib/audio.c). */

// GLOBAL: BIONICLE 0x6c1490
static int NumSfx;

// GLOBAL: BIONICLE 0x6c1494
static int NumSfxNames;

// GLOBAL: BIONICLE 0x6c1498
static int NumSfxInst;

// GLOBAL: BIONICLE 0x6c149c
int g_lenGroupBuffer;

// GLOBAL: BIONICLE 0x6c14a0
int g_numGroups;

// GLOBAL: BIONICLE 0x6c14a4
NUSOUND_FILENAME_INFO *g_music;

// GLOBAL: BIONICLE 0x6c14a8
int SFX_MUSIC_COUNT;

// GLOBAL: BIONICLE 0x6c14ac
static float g_audioVersion;

// GLOBAL: BIONICLE 0x6c14b0
int NOSOUND;

// GLOBAL: BIONICLE 0x6c14b4
int NOMUSIC;

// GLOBAL: BIONICLE 0x6c14c0
int fake_seeking;

// GLOBAL: BIONICLE 0x607fa8
static float MusicVolume = 1.0f;

// GLOBAL: BIONICLE 0x607fac
static float CutVolume = 0.8f;

// GLOBAL: BIONICLE 0x607fb0
static unsigned int seed = 0x20558057;

// GLOBAL: BIONICLE 0x607fb4
float MASTERVOLUME = 1.0f;

// GLOBAL: BIONICLE 0x607fd8
AUDIOMUSIC Music = {0, -1, 0, -1, 0, -1, 0, 0, 0, 0, {0, 0}, 0.0f, 0.0f, 0, -1, NULL};

// GLOBAL: BIONICLE 0x35772c0
NUSOUND_FILENAME_INFO SfxInfo[1021];

// GLOBAL: BIONICLE 0x3567340
SoundInfo g_soundInfo[1020];

// GLOBAL: BIONICLE 0x35573a0
unsigned short SfxBits[64];

// GLOBAL: BIONICLE 0x3577240
unsigned short GlobalSfxBits[64];

// GLOBAL: BIONICLE 0x6b1550
static char sfx_filename[1021][64];

// GLOBAL: BIONICLE 0x6a95b0
static char sfx_name[1021][32];

// GLOBAL: BIONICLE 0x3557440
SoundInfo g_revertSoundInfo[1020];

// GLOBAL: BIONICLE 0x3557420
short *g_soundMap;

// GLOBAL: BIONICLE 0x3556fa0
short g_groupBuffer[512];

// GLOBAL: BIONICLE 0x3556ba0
GroupInfo g_groups[128];

// GLOBAL: BIONICLE 0x357c2a0
unsigned int g_crc_table[256];

static const unsigned int g_crc_key = 0x04c11db7;

/* Fills g_crc_table (CRC-32, MPEG-2 polynomial). */
// FUNCTION: BIONICLE 0x4c18a0
void CRC_Init(void) {
    unsigned int i;
    int j;
    unsigned int reg;
    int topBit;

    for (i = 0; i < 256; i++) {
        reg = i << 24;
        for (j = 0; j < 8; j++) {
            topBit = reg >> 31;
            reg <<= 1;
            if (topBit) {
                reg ^= g_crc_key;
            }
        }
        g_crc_table[i] = reg;
    }
}

/* CRC of a string, upper-casing as it goes. */
// FUNCTION: BIONICLE 0x4c1940
unsigned int CRC_ProcessStringIgnoreCase(char *ptr) {
    unsigned int reg = 0;
    unsigned int top;
    char c;

    while (*ptr != '\0') {
        top = reg >> 24;
        c = *ptr++;
        if (c >= 'a' && c <= 'z') {
            c -= 0x20;
        }
        reg = (reg << 8) ^ g_crc_table[c ^ top];
    }
    return reg;
}

/* Marks a sound as used in SfxBits. */
// FUNCTION: BIONICLE 0x4c1980
void SetSfxBit_On(int sfx) {
    int i;

    if (sfx >= 0) {
        i = g_soundInfo[sfx].index;
        if (i >= 0 && i < 1020 && i / 16 < 64) {
            SfxBits[i / 16] |= 1 << (i & 15);
        }
    }
}

/* Whether a sound is marked in SfxBits (0 for no sound, -1 for a bad index). */
// FUNCTION: BIONICLE 0x4c19d0
int SfxBit(int sfx) {
    int i;

    if (sfx >= 0) {
        i = g_soundInfo[sfx].index;
        if (i >= 0 && i < 1020 && i / 16 < 64) {
            return (SfxBits[i / 16] & (1 << (i & 15))) != 0;
        }
        return -1;
    }
    return 0;
}

/* Reverts SfxBits to the global set. */
// FUNCTION: BIONICLE 0x4c1a30
void ResetSounds(void) {
    NuMemMove(SfxBits, GlobalSfxBits, sizeof(SfxBits));
}

/* Picks a sample of a group: the next in sequence, or at random. */
// FUNCTION: BIONICLE 0x4c1a50
int GroupBuffer_GetSample(int group, int seqmode) {
    int gindex = g_groups[group].index;
    int gnum = g_groups[group].num;
    int r;

    if (seqmode) {
        r = g_groups[group].seq++;
        if (g_groups[group].seq >= gnum) {
            g_groups[group].seq = 0;
        }
    } else {
        seed = NuRandIntSeeded(&seed);
        if (gnum == 0) {
            gnum = 1;
        }
        r = (seed >> 16) % gnum;
    }
    return g_groupBuffer[gindex + r];
}

/* Looks a sound up by name in the hash table. */
// FUNCTION: BIONICLE 0x4c1ae0
int GetSfxId(char *name) {
    unsigned int hash;
    int index;

    if (name == NULL) {
        return -1;
    }
    if (g_soundMap == NULL) {
        return -1;
    }
    hash = CRC_ProcessStringIgnoreCase(name) & 0xff;
    index = g_soundMap[hash];
    while (index != -1) {
        if (NuStrNICmp(name, g_soundInfo[index].name, 32) == 0) {
            return index;
        }
        index = g_soundInfo[index].next;
    }
    return -1;
}

/* Looks a sound up by the first size characters of its name. */
// FUNCTION: BIONICLE 0x4c1b60
int GetSfxIdN(char *name, unsigned int size) {
    int i;

    for (i = 0; i < 1020; i++) {
        if (NuStrNICmp(name, g_soundInfo[i].name, size) == 0) {
            return i;
        }
    }
    return -1;
}

/* The name of a sound. */
// FUNCTION: BIONICLE 0x4c1ba0
char *GetSfxName(int id) {
    if (id >= 0) {
        return g_soundInfo[id].name;
    }
    return NULL;
}

/* Sets the master volume. */
// FUNCTION: BIONICLE 0x4c1bc0
void SetSoundVolume(float vol) {
    MASTERVOLUME = vol;
}

/* The master volume. */
// FUNCTION: BIONICLE 0x4c1bd0
float GetSoundVolume(void) {
    return MASTERVOLUME;
}

/* Whether a sound loops (-1 for no sound). */
// FUNCTION: BIONICLE 0x4c1be0
int IsSfxLooping(int id) {
    if (id != -1) {
        return g_soundInfo[id].loop;
    }
    return -1;
}

/* Plays a sound by id: picks a sample from its group, applies the random pitch/volume
 * and the overrides, and starts it positioned (pos), looping, or plain. */
// FUNCTION: BIONICLE 0x4c1c00
void PlaySfxByIdEx(int id, NUVEC *pos, float volume_override, float pitch_override) {
    int sfx;
    int pitch;
    int vol;
    int loop;
    int pri;
    float pan;
    float oldnear;
    float oldfar;
    int rumbleStr = 0;
    float buzzTimer = 0.0f;
    float rumbleSustain;
    float rumbleRelease;
    float r;
    int lvol;
    int rvol;

    if (id == -1) {
        return;
    }
    if (g_soundInfo[id].disable || g_soundInfo[id].comment) {
        return;
    }
    pri = g_soundInfo[id].priority;
    if (g_soundInfo[id].group != -1) {
        id = GroupBuffer_GetSample(g_soundInfo[id].group, g_soundInfo[id].seq);
    }
    pitch = (int)((float)g_soundInfo[id].pitch * 3763.0f / 44100.0f);
    sfx = g_soundInfo[id].index;
    loop = g_soundInfo[id].loop;
    pan = g_soundInfo[id].pan;
    rumbleStr = g_soundInfo[id].rumbleStrength;
    buzzTimer = g_soundInfo[id].buzzTimer;
    rumbleSustain = g_soundInfo[id].rumbleSustain;
    rumbleRelease = g_soundInfo[id].rumbleRelease;
    oldnear = nusound_fade_start;
    oldfar = nusound_fade_end;
    if (g_soundInfo[id].fallOff_near != 0.0f || g_soundInfo[id].fallOff_far != 0.0f) {
        nusound_fade_start = oldnear * g_soundInfo[id].fallOff_near / 2.0f;
        nusound_fade_end = oldfar * g_soundInfo[id].fallOff_far / 15.0f;
    }
    if (pos != NULL) {
        NUVEC d;

        d.z = pos->z - global_camera.mtx._32;
        d.y = pos->y - global_camera.mtx._31;
        d.x = pos->x - global_camera.mtx._30;
        if (d.x * d.x + d.y * d.y + d.z * d.z > nusound_fade_end * nusound_fade_end) {
            if (g_soundInfo[id].fallOff_near != 0.0f || g_soundInfo[id].fallOff_far != 0.0f) {
                nusound_fade_start = oldnear;
                nusound_fade_end = oldfar;
            }
            return;
        }
    }
    if (pitch_override != 1.0f) {
        pitch = (int)((float)g_soundInfo[id].pitch * pitch_override * 3763.0f / 44100.0f);
    }
    if (volume_override != 1.0f) {
        if (volume_override > 1.0f) {
            volume_override = 1.0f;
        }
        vol = (int)((float)g_soundInfo[id].volume * volume_override);
    } else {
        vol = g_soundInfo[id].volume;
    }
    vol = (int)((float)vol * MASTERVOLUME);
    if (g_soundInfo[id].pitch_rnd != 0.0f) {
        r = NuRandFloatSeeded(&seed) * g_soundInfo[id].pitch_rnd;
        if (NuRandIntSeeded(&seed) & 1) {
            r = r + 1.0f;
        } else {
            r = 1.0f - r * 0.5f;
        }
        pitch = (int)((float)pitch * r);
        if (g_soundInfo[id].loop) {
            pitch = -pitch;
        }
    }
    if (g_soundInfo[id].volume_rnd != 0.0f) {
        r = NuRandFloatSeeded(&seed) * g_soundInfo[id].volume_rnd + 1.0f;
        vol = (int)((float)vol * r);
    }
    if (sfx >= 0 && sfx < 1020) {
        if (pos != NULL) {
            if (loop) {
                NuSoundPlay3dLoopSfx(pos, sfx, vol, vol, pitch, buzzTimer, rumbleStr, rumbleSustain, rumbleRelease);
            } else if (pri != 0) {
                NuSoundPlay3dPri(pos, sfx, vol, vol, pitch, buzzTimer, rumbleStr, rumbleSustain, rumbleRelease, pri);
            } else {
                NuSoundPlay3d(pos, sfx, vol, vol, pitch, buzzTimer, rumbleStr, rumbleSustain, rumbleRelease);
            }
        } else {
            static NUVEC pos;

            if (pan < 0.0f) {
                lvol = vol;
            } else {
                lvol = (int)((1.0f - pan) * (float)vol);
            }
            if (pan > 0.0f) {
                rvol = vol;
            } else {
                rvol = (int)((pan + 1.0f) * (float)vol);
            }
            if (loop) {
                pos = *NUMTX_GET_ROW_VEC(&global_camera.mtx, 3);
                NuVecAdd(&pos, &pos, NUMTX_GET_ROW_VEC(&global_camera.mtx, 2));
                NuSoundPlay3dLoopSfx(&pos, sfx, lvol, rvol, pitch, buzzTimer, rumbleStr, rumbleSustain, rumbleRelease);
            } else if (pri != 0) {
                NuSoundPlayPri(sfx, lvol, rvol, pitch, buzzTimer, rumbleStr, rumbleSustain, rumbleRelease, pri);
            } else {
                NuSoundPlay(sfx, lvol, rvol, pitch, buzzTimer, rumbleStr, rumbleSustain, rumbleRelease);
            }
        }
    }
    if (g_soundInfo[id].fallOff_near != 0.0f || g_soundInfo[id].fallOff_far != 0.0f) {
        nusound_fade_start = oldnear;
        nusound_fade_end = oldfar;
    }
}

/* Resets a sound table entry to its defaults, naming it from the name pool, and keeps a
 * copy to revert to. */
// FUNCTION: BIONICLE 0x4c2160
void InitSoundInfo(int index) {
    g_soundInfo[index].name = sfx_name[NumSfxInst];
    g_soundInfo[index].loop = 0;
    g_soundInfo[index].seq = 0;
    g_soundInfo[index].global = 0;
    g_soundInfo[index].disable = 0;
    g_soundInfo[index].dirty = 0;
    g_soundInfo[index].revertable = 0;
    g_soundInfo[index].index = -1;
    g_soundInfo[index].priority = 0;
    g_soundInfo[index].pan = 0.0f;
    g_soundInfo[index].pitch_rnd = 0.0f;
    g_soundInfo[index].volume_rnd = 0.0f;
    g_soundInfo[index].fallOff_near = 0.0f;
    g_soundInfo[index].fallOff_far = 0.0f;
    g_soundInfo[index].buzzTimer = 0.0f;
    g_soundInfo[index].rumbleStrength = 0;
    g_soundInfo[index].rumbleSustain = 0.0f;
    g_soundInfo[index].rumbleRelease = 0.0f;
    g_soundInfo[index].category = 0;
    g_soundInfo[index].pitch = 22050;
    g_soundInfo[index].volume = 0x3fff;
    g_soundInfo[index].group = -1;
    g_revertSoundInfo[index] = g_soundInfo[index];
}

/* Audio script command: the script's version. */
// FUNCTION: BIONICLE 0x4c2210
static void fnAudioAudio(NUFPAR *f) {
    g_audioVersion = NuFParGetFloat(f);
}

/* Starts a new group holding one sample (GroupBuffer_MakeGroup on the PS2). */
static __inline int GroupBuffer_MakeGroup(int sample) {
    if (g_numGroups == 128) {
        return -1;
    }
    if (g_lenGroupBuffer == 512) {
        return -1;
    }
    g_groups[g_numGroups].index = g_lenGroupBuffer;
    g_groups[g_numGroups].num = 1;
    g_soundInfo[sample].group = g_numGroups;
    g_groupBuffer[g_lenGroupBuffer++] = sample;
    g_groups[g_numGroups].seq = 0;
    return g_numGroups++;
}

static __inline void GroupBuffer_AddToGroup(int group, int sample) {
    if (sample != -1 && g_lenGroupBuffer != 512) {
        g_groupBuffer[g_lenGroupBuffer++] = sample;
        g_groups[group].num++;
        g_groups[group].seq = 0;
    }
}

/* Audio script command: a group of sounds, the first word starting the group. */
// FUNCTION: BIONICLE 0x4c2b20
static void fnAudioGroup(NUFPAR *f) {
    int first = 1;
    int group = -1;
    int id;

    while (NuFParGetWord(f)) {
        if (first) {
            id = GetSfxId(f->wbuff);
            if (id == -1) {
                return;
            }
            group = GroupBuffer_MakeGroup(id);
            first = 0;
        } else {
            id = GetSfxId(f->wbuff);
            GroupBuffer_AddToGroup(group, id);
        }
    }
}

/* The audio script's commands. */
// GLOBAL: BIONICLE 0x607fb8
static NUFPCOMJMP audioCom[] = {
    {"Audio", fnAudioAudio},
    {"Sample", fnAudioSample},
    {"Group", fnAudioGroup},
    {NULL, NULL}
};

/* Reads the audio script and registers its samples with the sound system. */
// FUNCTION: BIONICLE 0x4c2c30
void LoadSfx(char *filename, VARIPTR *ptr, VARIPTR endMem) {
    NUFPAR *f;

    f = NuFParCreate(filename);
    if (f != NULL) {
        NuFParPushCom(f, audioCom);
        while (NuFParGetLine(f)) {
            NuFParGetWord(f);
            if (*f->wbuff != '\0') {
                NuFParInterpretWord(f);
            }
        }
        NuFParDestroy(f);
    }
    SfxInfo[NumSfx].Filename = NULL;
    SfxInfo[NumSfx].Pitch = 0;
    SfxInfo[NumSfx].LoopInfo = 0;
    SfxInfo[NumSfx].ID = -1;
    NuSoundSetSampleTable(SfxInfo, ptr, endMem);
    memset(SfxBits, 0, sizeof(SfxBits));
    if (NOSOUND == 0) {
        NuSoundSetRequestTable(SfxBits, 0x40);
    }
    NuSoundUpdate();
}

/* Sets up the sound tables: the name hash, the music files, the script, and the global
 * sound bits. */
// FUNCTION: BIONICLE 0x4c2d10
void InitSfx(VARIPTR *ptr, VARIPTR endMem, char *filename) {
    int i;
    int j;

    ptr->intaddr = (ptr->intaddr + 3) & ~3;
    g_soundMap = ptr->s16;
    ptr->intaddr += 0x200;
    CRC_Init();
    for (i = 0; i < 256; i++) {
        g_soundMap[i] = -1;
    }
    NumSfx = 0;
    NumSfxInst = 0;
    for (i = 0; i < SFX_MUSIC_COUNT; i++) {
        SfxInfo[i] = g_music[i];
        SfxInfo[i].ID = i;
        NuStrCpy(sfx_filename[i], SfxInfo[i].Filename);
        SfxInfo[i].Filename = sfx_filename[i];
        NumSfx++;
        NumSfxNames++;
    }
    SfxInfo[i].Filename = NULL;
    SfxInfo[i].Pitch = 0;
    SfxInfo[i].LoopInfo = 0;
    SfxInfo[i].ID = -1;
    LoadSfx(filename, ptr, endMem);
    memset(GlobalSfxBits, 0, sizeof(GlobalSfxBits));
    for (i = 0; i < NumSfxInst; i++) {
        if (g_soundInfo[i].global) {
            j = g_soundInfo[i].index;
            GlobalSfxBits[j >> 4] |= 1 << (j & 15);
        }
    }
    NuMemMove(SfxBits, GlobalSfxBits, 0x80);
}

/* The number of sounds (groups counted once is not applied: every sound entry). */
// FUNCTION: BIONICLE 0x4c2e90
int GetLogicalSfxCount(void) {
    return NumSfxInst;
}

/* Records the music table and counts its entries. */
// FUNCTION: BIONICLE 0x4c2ea0
void RegisterMusic(NUSOUND_FILENAME_INFO *music) {
    int i;

    g_music = music;
    SFX_MUSIC_COUNT = 0;
    if (music != NULL) {
        for (i = 0; music[i].Filename != NULL; i++) {
            NuStrLen(music[i].Filename);
            SFX_MUSIC_COUNT++;
        }
    }
}

/* Starts a music track on one of the two stereo streams. */
// FUNCTION: BIONICLE 0x4c2f60
void PlayAMusic(int stereostream, int sfx, int vol, int paused) {
    if (NOSOUND == 0 && NOMUSIC == 0) {
        NuSoundStopStereoStream(stereostream);
        NuSoundUpdate();
        NuSoundPlayStereoV(NUSOUNDPLAYTOK_STEREOSTREAM, stereostream, NUSOUNDPLAYTOK_SAMPLE, sfx, NUSOUNDPLAYTOK_VOL, vol, paused ? NUSOUNDPLAYTOK_PAUSED : NUSOUNDPLAYTOK_NULL, NUSOUNDPLAYTOK_END);
        NuSoundUpdate();
        Music.CurSeekChan = stereostream;
        Music.CurPlayCnt = 0;
    }
}

/* Where in the next music track to start. */
// FUNCTION: BIONICLE 0x4c2fc0
void SetPreSeekStartPoint(float offset) {
    Music.PreSeekStartPoint = offset;
}

/* Sets the music volume and applies it to the playing stream. */
// FUNCTION: BIONICLE 0x4c2fd0
void SetMusicVolume(float MusicVol) {
    if (NOSOUND == 0 && NOMUSIC == 0) {
        MusicVolume = MusicVol;
        if (Music.CurMode == MUSIC_ACTIVE) {
            NuSoundSetStereoStreamVolume(Music.CurStream, (int)((float)g_music[Music.CurSfx].ID * MusicVol));
        }
    }
}

/* Forgets the pre-seeked track. */
// FUNCTION: BIONICLE 0x4c3030
void ResetPreSeek(void) {
    if (Music.CurMode == MUSIC_CUT) {
        Music.CurSfx = -1;
        Music.PreSeekStartPoint = 0.0f;
    } else {
        Music.OppSfx = -1;
        Music.CurPreSeek = -1;
        Music.SeekNotDone = 0;
        Music.PreSeekStartPoint = 0.0f;
    }
}

/* Stops both music streams and clears the music state. */
// FUNCTION: BIONICLE 0x4c3200
void SoundStopMusic(void) {
    if (NOSOUND == 0 && NOMUSIC == 0) {
        NuSoundStopStereoStream(0);
        NuSoundStopStereoStream(1);
        Music.CurMode = MUSIC_NONE;
        Music.CurPreSeek = -1;
        Music.CurSfx = -1;
        Music.OppSfx = -1;
        Music.CurVol = 0.0f;
        Music.CurStream = 0;
        Music.CurPlayCnt = 0;
        Music.SeekNotDone = 0;
        Music.CutSceneWaitCnt = 0;
        Music.CutSound[0] = 0;
        Music.CutSound[1] = 0;
        Music.AltActive = 0;
        Music.UnpaseMusic = 0;
        Music.AltSfx = -1;
    }
}

/* Stops the music and every sound. */
// FUNCTION: BIONICLE 0x4c3290
void SoundKillAll(void) {
    SoundStopMusic();
    NuSoundFlushLoops();
    NuSoundKillAllAudio();
    NuSoundUpdate();
}

/* Forgets the cutscene whose music is playing (any cutscene, if inst is NULL). */
// FUNCTION: BIONICLE 0x4c32b0
void ClearLinkedCutSceneMusic(instNUGCUTSCENE *inst) {
    if (inst == NULL || inst == Music.CutInst) {
        Music.CutInst = NULL;
    }
}

/* The music state machine's current mode. */
// FUNCTION: BIONICLE 0x4c3d10
int MusicState(void) {
    return Music.CurMode;
}

/* Whether a music track is still being sought to. */
// FUNCTION: BIONICLE 0x4c3d20
int MusicSeeking(void) {
    if (fake_seeking != 0 || Music.SeekNotDone != 0 || NuSoundGetStereoStreamStatus(0) == NUSOUNDSTREAMSTATUS_BUSY || NuSoundGetStereoStreamStatus(1) == NUSOUNDSTREAMSTATUS_BUSY) {
        return 1;
    }
    return 0;
}

/* Calls SetFn for a sound and for every sound of its group. */
// FUNCTION: BIONICLE 0x4c3d60
void SetSoundBitsBySingleId(int id, SetSfxBit_Fn *SetFn) {
    int group;
    int num;
    int i;

    if (id >= 0) {
        SetFn(id);
        group = g_soundInfo[id].group;
        if (group != -1) {
            num = g_groups[group].num;
            for (i = 0; i < num; i++) {
                SetFn(g_groupBuffer[g_groups[group].index + i]);
            }
        }
    }
}

/* Plays a sound at full volume and normal pitch. */
// FUNCTION: BIONICLE 0x4c3dc0
void PlaySfxById(int id, NUVEC *pos) {
    PlaySfxByIdEx(id, pos, 1.0f, 1.0f);
}

// FUNCTION: BIONICLE 0x4c3de0
void PlaySfxByIdAndSetVolume(int id, NUVEC *pos, float volume) {
    PlaySfxByIdEx(id, pos, volume, 1.0f);
}

// FUNCTION: BIONICLE 0x4c3e00
void PlaySfxByIdAndSetPitch(int id, NUVEC *pos, float pitch) {
    PlaySfxByIdEx(id, pos, 1.0f, pitch);
}

/* Plays a sound by name, if there is one. */
// FUNCTION: BIONICLE 0x4c3e20
void PlaySfx(char *name, NUVEC *pos) {
    int id = GetSfxId(name);

    if (id != -1) {
        PlaySfxByIdEx(id, pos, 1.0f, 1.0f);
    }
}
