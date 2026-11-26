#include "soundmgr.h"
#include "gamesys.h"
#include "levelmgr.h"
#include "player.h"
#include "profile.h"
#include "credits.h"
#include "support.h"

extern "C" {
#include "gamelib/audio.h"
#include "nusound.h"
#include "folded.h"
}

extern FPSPlayer *DAT_00652cbc;
extern LevelManager *DAT_006517c0;
extern int DAT_00648c40; /* the Credits (an int placeholder) */
extern float DAT_0065173c;
extern float DAT_0069a9e8;
extern float CALCPOW_0_3f;
extern NUPAD *jpad[2];

/* game/soundmgr.cpp (PS2: Bionicle.ps2/soundmgr.cpp, PC 0x4a0a30-0x4a1600): the manager's
 * virtuals so far; its other members are stubs. */

// FUNCTION: BIONICLE 0x4a1000
void SoundManager::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    Reset();
    if (m_GoldMusic == -1) {
        // STRING: BIONICLE 0x5d8664
        m_GoldMusic = FindStreamByName("gold_mode");
    }
}

// FUNCTION: BIONICLE 0x4a1030
void SoundManager::Reset() {
    m_CurrentMusic = -1;
    m_PreSeekMusic = -1;
    m_MusicState = 1;
    m_MusicOverride = -1;
    m_CutsceneMusic = -1;
    m_SuppressMusicChange = 0.2f;
}

// FUNCTION: BIONICLE 0x4a1230
void SoundManager::ExitLevel(leveldata_s *Lev, int Completed) {
    ResetSounds();
    NuSoundStopSFX();
    NuEmptyFolded();
}

// FUNCTION: BIONICLE 0x4a1060
void SoundManager::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    int quiet;
    int silent;
    float target;
    unsigned char vibration;

    quiet = 0;
    silent = 0;
    if (Game.GenFlags[0x39] != 0) {
        if ((DAT_00652cbc != NULL && (DAT_00652cbc->VortexJumping != 0 || DAT_00652cbc->LevelCompleteTimer != 0.0f)) ||
            (DAT_006517c0 != NULL && DAT_006517c0->FadeOutLevelNow != 0) || Game.Field438 != 0 ||
            (DAT_00648c40 != 0 && ((Credits *)DAT_00648c40)->m_FadingOut != 0)) {
            quiet = 1;
            silent = 1;
        }
        if (Game.Field3c0 != 0 && Game.DemoPan == 0) {
            quiet = 1;
        }
        if (Game.IsOnStatusScreen != 0 && DAT_006517c0 == NULL) {
            silent = 0;
        }
        target = 0.0f;
        if (quiet == 0) {
            target = 1.0f;
        }
        NewSeekHalfLife(&m_MusicFader, target, CALCPOW_0_3f);
        target = 0.0f;
        if (silent == 0) {
            target = 1.0f;
        }
        NewSeekHalfLife(&m_SoundFader, target, CALCPOW_0_3f);
        m_MusicFader = (1.0f - DAT_0065173c) * m_MusicFader;
        m_SoundFader = (1.0f - DAT_0065173c) * m_SoundFader;
        if (m_MusicFader != 1.0f) {
            SetMusicVolume(TheProfile.Preferences.MusicVol * m_MusicFader);
        }
        if (m_SoundFader != 1.0f) {
            SetSoundVolume(TheProfile.Preferences.SFXVol * m_SoundFader);
        }
        ProcessLevelMusic();
    }
    vibration = TheProfile.Preferences.Vibration != 0;
    m_VibrationOn = vibration;
    ((void (*)(int, NUPAD *))NuEmptyFolded)(0, m_VibrationOn ? jpad[0] : NULL);
    SoundUpdate(DAT_0069a9e8);
    NuSoundUpdate();
    if (Game.Field3c0 == 0 && silent == 0 && Game.Field438 == 0) {
        ResetSounds();
    }
}
