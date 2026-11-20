#include "LoadingScreen.h"
#include "gamesys.h"
#include "profile.h"
#include "support.h"
#include "soundmgr.h"
#include "gui/guimaker/guimaker.h"

extern "C" {
#include "nuapi.h"
#include "nurndr.h"
#include "bgproc.h"
#include "gamelib/audio.h"
#include "debris.h"
void NuRndrClear(int flags, unsigned int colour, float depth);
int NuRndrBeginSceneEx(int id, int layer, int mode);
}

/* game/LoadingScreen.cpp (PC 0x47f5b0-0x484e28; PS2: Bionicle.ps2/LoadingScreen.cpp). */

/* Placeholder globals of other game files. */
extern float FRAMETIME;
extern char *DAT_0064e1f8;
extern int DAT_0064e660; /* Game.BuildInfo (0x588) */
extern int DAT_006518f4;
extern int DAT_0064e510;
extern int DAT_0064e274; /* Game: the current level slot */
extern int DAT_0064e2a0;
/* 0x651840: the level boss stage's "already got it" flag (set here only so far). */
// GLOBAL: BIONICLE 0x651840
int DAT_00651840;
int ZonePirakaType(int slot);
extern unsigned int DAT_006518d4;
extern int DAT_006518d8;
extern int DAT_0065183c;
extern float DAT_00604de8;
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

/* The background load's ack function: the load has finished. */
// FUNCTION: BIONICLE 0x47f5a0
void LoadingScreenAck(bgprocinfo_s *info) {
    DAT_0065183c = 1;
}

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
    theCutSceneManager->FadeIn(1);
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

/* Level-complete sparkle: a debris burst (page spblastsilver/gold/all) at pos, scaled down. */
// GLOBAL: BIONICLE 0x605200
static float status_debris_fudge = 0.95f;

// FUNCTION: BIONICLE 0x480220
void TriggerLoadingPtl(int id, VuVec *pos) {
    int type;
    int key;
    VuVec adjusted_pos;

    switch (id) {
    case 0:
        // STRING: BIONICLE 0x5d44bc
        type = LookupDebrisEffectPage("spblastsilver", 0);
        break;
    case 1:
        // STRING: BIONICLE 0x5d44cc
        type = LookupDebrisEffectPage("spblastgold", 0);
        break;
    case 2:
        // STRING: BIONICLE 0x5d44d8
        type = LookupDebrisEffectPage("spblastall", 0);
        break;
    default:
        return;
    }
    if (type >= 0 && pos != NULL) {
        *(int *)&adjusted_pos.x = *(int *)&pos->x;
        *(int *)&adjusted_pos.y = *(int *)&pos->y;
        *(int *)&adjusted_pos.z = *(int *)&pos->z;
        adjusted_pos.z = adjusted_pos.z - 0.1f;
        adjusted_pos.x = status_debris_fudge * adjusted_pos.x;
        adjusted_pos.y = status_debris_fudge * adjusted_pos.y;
        key = -1;
        *(int *)&adjusted_pos.w = *(int *)&pos->w;
        AddFiniteShotDebrisEffect(&key, type, (NUVEC *)&adjusted_pos, 1);
    }
}

/* The plain loading screen: posts the load and presents empty frames until it is acked. */
// FUNCTION: BIONICLE 0x480170
void LoadingScreenLoop(LoadingBgFn *dofn, int total) {
    DAT_006518d8 = 0;
    DAT_0065183c = 0;
    DAT_0064e510 = 1;
    bgPostRequest((bgprocdofn *)dofn, (bgprocackfn *)LoadingScreenAck, NULL, 0);
    if (DAT_0065183c == 0) {
        do {
            if (DAT_006518d8 > 1) {
                DAT_006518d8 = 100;
            }
            if (DAT_006518d8 > 4) {
                Game.ScriptPrint = 0;
            }
            NuFrameBegin();
            NuRndrBeginSceneEx(1, 2, 1);
            NuRndrEndScene();
            FRAMETIME = NuFrameEnd();
            CalcFrameTimes();
        } while (DAT_0065183c == 0);
    }
    DAT_0064e510 = 0;
    DAT_0064e1f8[0x72] = 1;
}

// FUNCTION: BIONICLE 0x4802d0
void NewStatusLevelBoss::Init() {
    int InZoneIndx;

    Stage = 0;
    Skipping = 0;
    SkipTimer = 0.0f;
    InZoneIndx = Game.LevelsAvailable->pad_1000[DAT_0064e274];
    if (TheProfile.LevelsCompleted[Game.LevelsAvailable->CompletionId[DAT_0064e274]] != 0 && (InZoneIndx == 0 || InZoneIndx == 2)) {
        DAT_00651840 = 1;
    } else {
        DAT_00651840 = 0;
    }
    Getting = (InZoneIndx == 0 || InZoneIndx == 2) ? 1 : 0;
    if (DAT_00651840 != 0) {
        Getting = 1;
    }
    DAT_0064e2a0 = Game.LevelsAvailable->UnlockCharId[DAT_0064e274];
    if (DAT_0064e2a0 == -1) {
        Getting = 0;
        DAT_00651840 = 0;
    }
}

// FUNCTION: BIONICLE 0x480610
void NewStatusBoss3D::Init() {
    int CompletionId;

    Stage = 0;
    Skipping = 0;
    SkipTimer = 0.0f;
    CompletionId = Game.LevelsAvailable->CompletionId[DAT_0064e274];
    Got = TheProfile.LevelsCompleted[CompletionId];
    Getting = TheProfile.IsPirakaPending(ZonePirakaType(Game.LevelsAvailable->LevelType[DAT_0064e274]) + -6);
    if (Got != 0) {
        Getting = 1;
    }
    if (Game.LevelsAvailable->pad_1000[DAT_0064e274] != 3 && CompletionId != 0x19) {
        Getting = 0;
        Got = 0;
    }
}

// FUNCTION: BIONICLE 0x481120
void NewStatusAchievements::CalcWibbleFriendsForce(int MeX, int MeY, int ThemX, int ThemY, float ForceVal) {
    float DeltaZ;
    int Me;
    int Them;

    if (ThemX >= 0 && ThemX < 7 && ThemY >= 0 && ThemY < 7 && WibbleImpactActive != 0
        && (WibbleImpactX >= MeX || ThemX >= MeX) && (WibbleImpactX <= MeX || ThemX <= MeX)
        && (WibbleImpactY >= MeY || ThemY >= MeY) && (WibbleImpactY <= MeY || ThemY <= MeY)) {
        Me = MeY * 7 + MeX;
        Them = ThemY * 7 + ThemX;
        DeltaZ = GridMtx[0][Me].m[3][2] - GridMtx[0][Them].m[3][2];
        GridVelZ[0][Them] = DeltaZ * FRAMETIME * ForceVal * 30.0f + GridVelZ[0][Them];
    }
}

// FUNCTION: BIONICLE 0x481450
void NewStatusAchievements::AddWibble(int Indx, float MinVal, float MaxVal) {
    int i;
    int j;
    int IndxX;

    if (Indx == -1) {
        for (i = 0; i < 7; i++) {
            for (j = 0; j < 7; j++) {
                GridVelZ[i][j] = RandomFloat(MinVal, MaxVal) + GridVelZ[i][j];
            }
        }
        WibbleImpactActive = 0;
    } else {
        IndxX = Indx - Indx / 7 * 7;
        WibbleImpactX = IndxX;
        WibbleImpactActive = 1;
        WibbleImpactY = Indx / 7;
        GridVelZ[Indx / 7][IndxX] = RandomFloat(MinVal, MaxVal) + GridVelZ[Indx / 7][IndxX];
    }
}
