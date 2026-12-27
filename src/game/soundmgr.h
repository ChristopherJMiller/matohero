#ifndef SOUNDMGR_H
#define SOUNDMGR_H

#include "things.h"
extern "C" {
#include "gamelib/audio.h"
}

/* game/soundmgr.cpp: the game's sound manager (PS2: Bionicle.ps2/soundmgr.cpp). Only the
 * members other game files call are declared so far. */
struct instNUGCUTSCENE_s;
// VTABLE: BIONICLE 0x5d86b0
struct SoundManager : Thing {
    /* 0x008 */ SoundTable *g_pCurrentTable;
    /* 0x00c */ SoundTable g_levelSounds;
    /* 0x090 */ int g_iLevelSoundBuffer[64];
    /* 0x190 */ int g_iLevelSoundBufferCount;
    /* 0x194 */ int m_LastMusic;
    /* 0x198 */ int m_CurrentMusic;
    /* 0x19c */ int m_PreSeekMusic;
    /* 0x1a0 */ short m_MusicState;
    /* 0x1a4 */ int m_MusicOverride;
    /* 0x1a8 */ int m_CutsceneMusic;
    /* 0x1ac */ int m_GoldMusic;
    /* 0x1b0 */ float m_SuppressMusicChange;
    /* 0x1b4 */ short m_VibrationOn;
    /* 0x1b6 */ short ReverbEnabled;
    /* 0x1b8 */ short SoundPaused;
    /* 0x1bc */ float TargetSeekVol;
    /* 0x1c0 */ float m_MusicFader;
    /* 0x1c4 */ float m_SoundFader;
    /* 0x1c8 */ int post_cutscene_delay;
    /* 0x1cc */ int post_cutscene_timer;

    SoundManager();
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Reset();
    int MusicChangeAllowed(); /* 0x4a0b70 */
    int MusicTempo(); /* 0x4a0d00 */
    int MusicChangeRequired(); /* 0x4a0d40 */
    void ProcessLevelMusic();
    int FindStreamByName(char *name);
    int PlayCutAudio(int Sfx, int Mode, instNUGCUTSCENE_s *inst);
    void PreSeekMusicForAfterCutscene();
    void ClearCutAudio();
    void SetMusicOverride(short music);
    void ResetLevelMusic();
    void SFXAddSoundByID(int iSoundID);
    void PlayGoldMusic();
};

typedef char check_SoundManager_size[BH_LAYOUT32(sizeof(SoundManager) == 0x1d0) ? 1 : -1];
typedef char check_SoundManager_Buf[BH_LAYOUT32((int)&((SoundManager *)0)->g_iLevelSoundBuffer == 0x90) ? 1 : -1];
typedef char check_SoundManager_GoldMusic[BH_LAYOUT32((int)&((SoundManager *)0)->m_GoldMusic == 0x1ac) ? 1 : -1];
typedef char check_SoundManager_Suppress[BH_LAYOUT32((int)&((SoundManager *)0)->m_SuppressMusicChange == 0x1b0) ? 1 : -1];

extern SoundManager *theSoundManager;

#endif
