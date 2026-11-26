#include "soundmgr.h"
#include "gamesys.h"
#include "levelmgr.h"
#include "player.h"
#include "profile.h"
#include "credits.h"
#include "support.h"
#include "creature.h"
#include "cutscn.h"
#include "lev.h"
#include "nuvec.h"

extern "C" {
#include "gamelib/audio.h"
#include "nusound.h"
#include "folded.h"
}

extern FPSPlayer *DAT_00652cbc;
extern char *DAT_006509e8;
extern int *DAT_0064dc44;
extern float FRAMETIME;
extern RadarManager *theRadar;
extern CutSceneManager *theCutSceneManager;
extern LevelManager *DAT_006517c0;
extern int DAT_00648c40; /* the Credits (an int placeholder) */
extern float DAT_0065173c;
extern float DAT_0069a9e8;
extern float CALCPOW_0_3f;
extern NUPAD *jpad[2];
extern "C" int PCSoundSetOptionD14(int mode);

#define CURLEV ((leveldata_s *)DAT_006509e8)

/* game/soundmgr.cpp (PS2: Bionicle.ps2/soundmgr.cpp, PC 0x4a0a30-0x4a1600): the manager's
 * members; the SFX table builders (0x4a10b0-0x4a1480) are not decompiled yet. */

/* The streams the CFG's MUSIC lines name (0x14-byte entries, ended by a null name). */
// GLOBAL: BIONICLE 0x69a84c
NUSOUND_FILENAME_INFO *SoundStreamTable;

/* How long a music change blocks the next one. */
// GLOBAL: BIONICLE 0x6075dc
static float suppress_duration = 6.0f;

// FUNCTION: BIONICLE 0x4a0a60
void SoundManager::SFXAddSoundByID(int iSoundID) {
    int i;

    if (iSoundID != -1 && g_iLevelSoundBufferCount < 0x3f) {
        for (i = 0; i < g_iLevelSoundBufferCount; i++) {
            if (g_iLevelSoundBuffer[i] == iSoundID) {
                return;
            }
        }
        g_iLevelSoundBuffer[g_iLevelSoundBufferCount] = iSoundID;
        g_iLevelSoundBufferCount++;
    }
}

// FUNCTION: BIONICLE 0x4a0ab0
int SoundManager::FindStreamByName(char *name) {
    int i;

    for (i = 0; SoundStreamTable[i].Filename != NULL; i++) {
        if (NuStrIStr(SoundStreamTable[i].Filename, name) != NULL) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4a0b00
void SoundManager::PlayGoldMusic() {
    m_CurrentMusic = m_GoldMusic;
    PlayMusic(m_GoldMusic, 1);
}

// FUNCTION: BIONICLE 0x4a0b20
void SoundManager::SetMusicOverride(short music) {
    m_MusicOverride = music;
    if (music != -1) {
        m_MusicState = 2;
        m_PreSeekMusic = -1;
    }
}

// FUNCTION: BIONICLE 0x4a0b50
void SoundManager::ResetLevelMusic() {
    m_CurrentMusic = -1;
    m_PreSeekMusic = -1;
    m_MusicState = 2;
}

// FUNCTION: BIONICLE 0x4a0b70
int SoundManager::MusicChangeAllowed() {
    int allowed;

    if (post_cutscene_timer != 0) {
        post_cutscene_timer--;
    }
    allowed = 1;
    if (DAT_00652cbc != NULL && DAT_00652cbc->LevelCompleteTimer != 0.0f) {
        allowed = 0;
    }
    if (Game.Field438 != 0) {
        m_SuppressMusicChange = 0.2f;
        allowed = 0;
    } else if (m_SuppressMusicChange > 0.0f) {
        allowed = 0;
    } else {
        if ((theCutSceneManager->Field0ac != NULL && theCutSceneManager->Field0ac->cutscene->cameras != NULL) ||
            theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != NULL) {
            post_cutscene_timer = post_cutscene_delay;
            allowed = 0;
            return allowed;
        }
        if (post_cutscene_timer != 0 || MusicSeeking() != 0 || MusicState() == 7 || MusicState() == 8 ||
            MusicState() == 9 || MusicState() == 10 || MusicState() == 5 || MusicState() == 6) {
            allowed = 0;
        } else if (DAT_00652cbc != NULL && DAT_00652cbc->GoldMode != 0) {
            m_MusicState = 0;
            if (m_CurrentMusic != m_GoldMusic) {
                PlayGoldMusic();
            }
            allowed = 0;
        } else if (m_CurrentMusic == m_GoldMusic && m_MusicState < 2) {
            m_PreSeekMusic = -1;
            m_MusicState = 2;
            m_CurrentMusic = m_GoldMusic;
            m_SuppressMusicChange = 0.2f;
            allowed = 0;
        }
    }
    return allowed;
}

// FUNCTION: BIONICLE 0x4a0d00
__inline int SoundManager::MusicTempo() {
    if (DAT_0064dc44 != NULL) {
        if (DAT_006517c0 != NULL && DAT_006517c0->DayNight.IsNightTime() != 0) {
            return 1;
        }
    } else if (theRadar != NULL && theRadar->hostiles_nearby) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a0d40
int SoundManager::MusicChangeRequired() {
    int target_state;

    if (m_MusicOverride > -1) {
        return m_CurrentMusic != m_MusicOverride;
    }
    target_state = MusicTempo();
    if (DAT_006509e8 == NULL) {
        return 0;
    }
    return m_CurrentMusic != CURLEV->LevelMusic[target_state].Track;
}

// FUNCTION: BIONICLE 0x4a0dd0
void SoundManager::ProcessLevelMusic() {
    int new_music;
    float seek_pos;
    LEVELMUSIC *lm;

    m_SuppressMusicChange -= FRAMETIME;
    if (m_SuppressMusicChange < 0.0f) {
        m_SuppressMusicChange = 0.0f;
    }
    if (Game.GenFlags[0x39] != 0 && DAT_006509e8 != NULL && MusicSeeking() == 0 && MusicChangeAllowed() != 0) {
        if (MusicChangeRequired() != 0) {
            new_music = m_MusicOverride;
            if (new_music > -1) {
                m_MusicState = 0;
            } else {
                if (m_MusicState > 1) {
                    m_MusicState = MusicTempo();
                } else {
                    m_MusicState = 1 - m_MusicState;
                }
                new_music = CURLEV->LevelMusic[m_MusicState].Track;
            }
            if (new_music == m_PreSeekMusic || (new_music == m_LastMusic && MusicState() != 4)) {
                SwapMusic((m_MusicState != 0) + 2);
                m_PreSeekMusic = -1;
            } else if (m_CurrentMusic == -1) {
                SoundStopMusic();
                PlayMusic(new_music, 1);
            } else {
                PlayMusic(new_music, 3);
            }
            m_LastMusic = m_CurrentMusic;
            m_CurrentMusic = new_music;
            m_SuppressMusicChange = suppress_duration;
        }
        if (CURLEV->LevelMusic[0].Track != CURLEV->LevelMusic[1].Track && m_PreSeekMusic == -1 && MusicState() == 4 &&
            m_CurrentMusic != m_MusicOverride) {
            seek_pos = 0.0f;
            if (m_MusicOverride > -1) {
                m_PreSeekMusic = m_MusicOverride;
            } else {
                lm = &CURLEV->LevelMusic[1 - m_MusicState];
                if (lm->NumSeek > 0) {
                    seek_pos = lm->Seek[lm->SeekCurrent];
                    lm->SeekCurrent = (lm->SeekCurrent + 1) % lm->NumSeek;
                }
                m_PreSeekMusic = lm->Track;
            }
            ResetPreSeek();
            SetPreSeekStartPoint(seek_pos);
            MusicPreSeek(m_PreSeekMusic);
        }
    }
}

// FUNCTION: BIONICLE 0x4a14b0
SoundManager::SoundManager() {
    Type = TT_SOUNDMANAGER;
    theSoundManager = this;
    m_LastMusic = -1;
    m_CurrentMusic = -1;
    m_GoldMusic = -1;
    g_iLevelSoundBuffer[0] = -1;
    SoundPaused = 0;
    g_pCurrentTable = &g_levelSounds;
    g_iLevelSoundBufferCount = 0;
    m_VibrationOn = -2;
    ReverbEnabled = -2;
    PCSoundSetOptionD14(0);
    ReverbEnabled = 0;
    post_cutscene_timer = 0;
    post_cutscene_delay = 10;
}

// FUNCTION: BIONICLE 0x4a1540
int SoundManager::PlayCutAudio(int Sfx, int Mode, instNUGCUTSCENE_s *inst) {
    if (Game.GenFlags[0xab] == 0) {
        Mode = 12;
    } else if (Mode != 12) {
        goto skip;
    }
    m_CurrentMusic = -1;
    m_PreSeekMusic = -1;
    m_MusicState = 2;
skip:
    m_CutsceneMusic = Sfx;
    return PlayCutMusic(Sfx, Mode, inst);
}

// FUNCTION: BIONICLE 0x4a15a0
void SoundManager::PreSeekMusicForAfterCutscene() {
    int music;

    if (Game.GenFlags[0xab] != 0) {
        music = -1;
        if (DAT_006509e8 != NULL) {
            music = CURLEV->LevelMusic[MusicTempo()].Track;
        }
        if (m_MusicOverride != 0) {
            music = m_MusicOverride;
        }
        MusicPreSeek(music);
        m_CurrentMusic = music;
    }
}

// FUNCTION: BIONICLE 0x4a1600
void SoundManager::ClearCutAudio() {
    if (m_CutsceneMusic == m_CurrentMusic) {
        SoundStopMusic();
        m_CurrentMusic = -1;
        m_PreSeekMusic = -1;
        m_MusicState = 2;
    }
    m_CutsceneMusic = -1;
}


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
