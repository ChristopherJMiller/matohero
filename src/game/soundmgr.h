#ifndef SOUNDMGR_H
#define SOUNDMGR_H

#include "things.h"

/* game/soundmgr.cpp: the game's sound manager (PS2: Bionicle.ps2/soundmgr.cpp). Only the
 * members other game files call are declared so far. */
struct instNUGCUTSCENE_s;
struct SoundManager : Thing {
    char pad_008[0x1d0 - 0x8];

    SoundManager();
    int FindStreamByName(char *name);
    int PlayCutAudio(int Sfx, int Mode, instNUGCUTSCENE_s *inst);
    void PreSeekMusicForAfterCutscene();
    void ClearCutAudio();
    void SetMusicOverride(short music);
    void ResetLevelMusic();
    void SFXAddSoundByID(int iSoundID);
    void PlayGoldMusic();
};

extern SoundManager *theSoundManager;

#endif
