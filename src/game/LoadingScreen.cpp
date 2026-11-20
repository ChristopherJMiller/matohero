#include "LoadingScreen.h"
#include "gamesys.h"
#include "profile.h"
#include "support.h"
#include "soundmgr.h"
#include "gui/guimaker/guimaker.h"

extern "C" {
#include "nuapi.h"
#include "nurndr.h"
#include "gamelib/audio.h"
void NuRndrClear(int flags, unsigned int colour, float depth);
int NuRndrBeginSceneEx(int id, int layer, int mode);
}

/* game/LoadingScreen.cpp (PC 0x47f5b0-0x484e28; PS2: Bionicle.ps2/LoadingScreen.cpp). */

/* Placeholder globals of other game files. */
extern float FRAMETIME;
extern char *DAT_0064e1f8;
extern int DAT_0064e660; /* Game.BuildInfo (0x588) */
extern int DAT_006518f4;
extern unsigned int DAT_006518d4;
extern int DAT_006518d8;
extern int DAT_0065183c;
extern float DAT_00604de8;
extern CutSceneManager *DAT_00648c50;
void FUN_004862e0();

/* This file's statics (the PS2's SparkleTimer and SfxId1..6). */
// GLOBAL: BIONICLE 0x6518fc
float SparkleTimer;
// GLOBAL: BIONICLE 0x604db0
int SfxId1 = -1;
// GLOBAL: BIONICLE 0x604db4
int SfxId2 = -1;
// GLOBAL: BIONICLE 0x604db8
int SfxId3 = -1;
// GLOBAL: BIONICLE 0x604dbc
int SfxId4 = -1;
// GLOBAL: BIONICLE 0x604dc0
int SfxId5 = -1;
// GLOBAL: BIONICLE 0x604dc4
int SfxId6 = -1;

/* Debug build info: a pad combination ready (PS2 build stage 11) turns on the build info
 * screens. */
// FUNCTION: BIONICLE 0x47f5b0
void ProcessBuildInfoStage(int &Stage) {
    if (gui_pad_651e20 != NULL && DAT_006518f4 != 0) {
        Stage = 11;
        if ((gui_pad_651e20->paddata & 4) != 0) {
            if ((gui_pad_651e20->paddata & 1) != 0 && (gui_pad_651e20->paddata & 8) != 0 && (gui_pad_651e20->paddata & 2) != 0) {
                if ((gui_pad_651e20->paddata & 0x100) != 0) {
                    DAT_0064e660 = 60;
                }
                if ((gui_pad_651e20->paddata & 0x200) != 0 && (gui_pad_651e20->paddata & 0x400) != 0) {
                    DAT_0064e660 = 60;
                    DAT_0064e1f8[0x4d] = 1;
                    DAT_0064e1f8[0x6a] = 1;
                }
                if ((gui_pad_651e20->paddata & 0x10) != 0) {
                    DAT_0064e660 = 60;
                    DAT_0064e1f8[0x78] = 1;
                }
                if ((gui_pad_651e20->paddata & 0x20) != 0) {
                    DAT_0064e660 = 60;
                    DAT_0064e1f8[2] = 1;
                }
                if ((gui_pad_651e20->paddata & 0x80) != 0) {
                    DAT_0064e660 = 60;
                    DAT_0064e1f8[0x74] = 1;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x47f690
void ResetSparkleTimer() {
    SparkleTimer = 0.4f;
}

// FUNCTION: BIONICLE 0x47f6a0
void PlayStatusSfx(int n) {
    if (n == 0) {
        PlaySfxById(SfxId1, NULL);
    } else if (n == 1) {
        PlaySfxById(SfxId2, NULL);
    } else if (n == 2) {
        PlaySfxById(SfxId3, NULL);
    } else if (n == 3) {
        PlaySfxById(SfxId4, NULL);
    } else if (n == 4) {
        PlaySfxById(SfxId5, NULL);
    }
}

// FUNCTION: BIONICLE 0x47f720
void ProcessSparkleSfx() {
    if (SfxId1 == -1) {
        // STRING: BIONICLE 0x5cb0a4
        SfxId1 = GetSfxId("Shop_Buy_Cheat");
    }
    if (SfxId2 == -1) {
        // STRING: BIONICLE 0x5d4464
        SfxId2 = GetSfxId("canister_hit_screen");
    }
    if (SfxId3 == -1) {
        // STRING: BIONICLE 0x5d4454
        SfxId3 = GetSfxId("level_unlock");
    }
    if (SfxId4 == -1) {
        // STRING: BIONICLE 0x5d4448
        SfxId4 = GetSfxId("pu_counter");
    }
    if (SfxId5 == -1) {
        // STRING: BIONICLE 0x5d4434
        SfxId5 = GetSfxId("canister_fill_slot");
    }
    if (SfxId6 == -1) {
        // STRING: BIONICLE 0x5d4420
        SfxId6 = GetSfxId("StatusScreenLoop");
    }
    SetSoundBitsBySingleId(SfxId1, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId2, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId3, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId4, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId5, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId6, SetSfxBit_On);
    if (theSoundManager != NULL) {
        theSoundManager->ProcessEvenWhenPaused(NULL, NULL);
    }
}

// FUNCTION: BIONICLE 0x47f840
void LoadingScreenLoop_NoBgLoad(LoadingBgFn *dofn, int total) {
    int exitTimer;
    int wide;
    GUIMaker *gm;

    TheProfile.OkToCheckHardware = 1;
    // STRING: BIONICLE 0x5d4478
    theGuiMaker->ActivateWindow("LoadingNoBgLoad", 1);
    DAT_006518d8 = 100;
    exitTimer = 30;
    do {
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
        NuFrameBegin();
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, DAT_006518d4, 1.0f);
        if (theGuiMaker != NULL) {
            wide = TheProfile.GetPrefWideScreen();
            gm = theGuiMaker;
            gm->m_Widescreen = wide;
            gm->m_WideMultiplier = wide != 0 ? 0.75f : 1.0f;
            theGuiMaker->Render();
        }
        NuRndrEndScene();
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
        exitTimer--;
    } while (exitTimer != 0);
    dofn(0);
    DAT_0065183c = 1;
    theGuiMaker->CloseAllWindows(NULL);
    DAT_00648c50->FadeIn(1);
    exitTimer = 30;
    do {
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
        NuFrameBegin();
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, DAT_006518d4, 1.0f);
        if (theGuiMaker != NULL) {
            theGuiMaker->Render();
        }
        NuRndrEndScene();
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
        exitTimer--;
    } while (exitTimer != 0);
}

// FUNCTION: BIONICLE 0x47f9b0
void InfoScreenLoop() {
    float HardwareTimer;

    HardwareTimer = DAT_00604de8;
    Game.Display();
    if (theGuiMaker != NULL) {
        theGuiMaker->ActivateWindow("Splash", 1);
    }
    FRAMETIME = 0.1f;
    Game.InsidePreLoop = 0;
    while (theGuiMaker->AnyWindowsActive() != 0) {
        NuFrameBegin();
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, DAT_006518d4, 1.0f);
        if (theGuiMaker != NULL) {
            theGuiMaker->Render();
        }
        NuRndrEndScene();
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
        FUN_004862e0();
        if (ProcessTimer(HardwareTimer) != 0) {
            Game.OkToCheckHardware();
            Game.InsidePreLoop = 1;
        }
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
    }
}
