#ifndef SOUNDMGR_H
#define SOUNDMGR_H

#include "things.h"

/* game/soundmgr.cpp: the game's sound manager (PS2: Bionicle.ps2/soundmgr.cpp). Only the
 * members other game files call are declared so far. */
struct instNUGCUTSCENE_s;
// VTABLE: BIONICLE 0x5d86b0
struct SoundManager : Thing {
    char pad_008[0x198 - 0x8];
    /* 0x198 */ int m_CurrentMusic;
    /* 0x19c */ int m_PreSeekMusic;
    /* 0x1a0 */ short m_MusicState;
    /* 0x1a4 */ int m_MusicOverride;
    /* 0x1a8 */ int m_CutsceneMusic;
    /* 0x1ac */ int m_GoldMusic;
    /* 0x1b0 */ float m_SuppressMusicChange;
    /* 0x1b4 */ short m_VibrationOn;
    char pad_1b6[0x1c0 - 0x1b6];
    /* 0x1c0 */ float m_MusicFader;
    /* 0x1c4 */ float m_SoundFader;
    char pad_1c8[0x1d0 - 0x1c8];

    SoundManager();
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Reset();
    void ProcessLevelMusic(); /* 0x4a0dd0 (stub) */
    int FindStreamByName(char *name);
    int PlayCutAudio(int Sfx, int Mode, instNUGCUTSCENE_s *inst);
    void PreSeekMusicForAfterCutscene();
    void ClearCutAudio();
    void SetMusicOverride(short music);
    void ResetLevelMusic();
    void SFXAddSoundByID(int iSoundID);
    void PlayGoldMusic();
};

typedef char check_SoundManager_GoldMusic[(int)&((SoundManager *)0)->m_GoldMusic == 0x1ac ? 1 : -1];
typedef char check_SoundManager_Suppress[(int)&((SoundManager *)0)->m_SuppressMusicChange == 0x1b0 ? 1 : -1];

extern SoundManager *theSoundManager;

#endif
