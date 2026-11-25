#include <string.h>
#include "main.h"
#include "gamesys.h"
#include "lev.h"
#include "cutscn.h"
#include "profile.h"
#include "download.h"
#include "support.h"
#include "gui/guimaker/guimaker.h"

#include "edlevel/edsubsys.h"

extern "C" {
#include "debris.h"
#include "vfx/vfx_sys.h"
#include "nuapi.h"
#include "nucamera.h"
#include "nuportal.h"
#include "nugscn.h"
#include "nuwind.h"
#include "nuobject.h"
#include "nurand.h"
#include "numtx.h"
#include "nutex.h"
#include "nulight.h"
#include "nufpar.h"
#include "nuvideo.h"
#include "gamelib/NewTerrain.h"
#include "nustring.h"
#include "nurndr.h"
#include "gamelib/edgra.h"
void NuPCEmptyFolded(...);
}

/* game/main.cpp (PC 0x486240-0x489be0; PS2: Bionicle.ps2/main.cpp). */

/* Placeholder globals of other game files. */
extern char *DAT_0064e1f8; /* Game.GenFlags (0x120) */
extern int DAT_0064e510;
extern int DAT_0064e498;
void MainRenderFx(int rtarget, int ztarget, pipwindow_s *PipWindow);
extern int DAT_0064e1dc;
extern int DAT_0065250c;
extern int gui_input_blocked_65251c;
extern int DAT_00652540;
extern int DAT_00652508;
extern int DAT_00652450;
extern int DAT_00648c40;
extern int DAT_0064e4b4;
extern char *DAT_006509e8;
extern float DAT_00652528;
extern int DAT_035bd250;
leveldata_s *LoadLevel(int slot, VARIPTR *Ptr, VARIPTR End);
extern char *DAT_0060526c; /* the pad recorder's "PadRec Rec" text */
extern GUIMaker *theGuiMaker;
extern int *DAT_0064dc44;
extern float FRAMETIME;
extern "C" int NuPs2ReadPad(NUPAD *pad);
extern "C" void NuEmptyFolded();
extern "C" void NuRndrClear(int flags, unsigned int colour, float depth);
extern unsigned int DAT_0064eccc; /* the big buffer's end */
extern VARIPTR *DAT_0064ecd0;     /* ... and its current position */
extern LEVELFMV LevelFMV[3]; /* the level's movies (Game + 0xaf4) */
extern int DAT_0064e24c;
extern int DAT_0064e514;
extern int DAT_00650658;
extern int DAT_00652564;
extern int DAT_00652448;
extern unsigned int DAT_0064ecc8; /* the big buffer's start */
extern int DAT_0064ebc0;
extern NUFNT *DAT_006524ec;
extern int DAT_0064e4a8; /* set when the level is over */
extern float DEBUG_FRAMETIME;
extern float DAT_0064e504; /* the debris thinning level */
extern unsigned int DAT_0064e608;


/* The two controllers' processed state (PS2: jpad) and the game's pad state for them. */
// GLOBAL: BIONICLE 0x651e20
NUPAD *jpad[2];
// GLOBAL: BIONICLE 0x651da0
gamepad_s GamePad[2];

/* Draws one window's view of the level: the scene, the effects, the debris. */
// FUNCTION: BIONICLE 0x486550
void DrawObj(pipwindow_s *PipWindow) {
    NUCAMERA cam;
    float dt;

    SetSceneLights();
    if ((PipWindow->Flags & 8) != 0) {
        if (DAT_006509e8 != NULL) {
            if (VFX_DisableLevelDrawRequested() == 0) {
                if (DAT_0064e498 == 0 && Game.CameraShake > 0.0f) {
                    NuCameraGet(&cam);
                    NuMtxPreRotateX(&cam.mtx, (NUANG)((NuRandFloat() * Game.CameraShake * 2.0f - Game.CameraShake) * 364.0f));
                    NuMtxPreRotateY(&cam.mtx, (NUANG)((NuRandFloat() * Game.CameraShake * 2.0f - Game.CameraShake) * 364.0f));
                    NuMtxPreRotateZ(&cam.mtx, (NUANG)((NuRandFloat() * Game.CameraShake * 2.0f - Game.CameraShake) * 364.0f));
                    NuCameraSet(&cam);
                }
                NuPortalVisibility(*(NUGSCN **)(DAT_006509e8 + 0xc));
                NuGScnRndr3(*(NUGSCN **)(DAT_006509e8 + 0xc));
                NuWindDraw();
                NuFadeObjDraw();
            }
        }
        Game.Effects();
    }
    Game.Render(PipWindow);
    if ((PipWindow->Flags & 1) != 0) {
        if (DAT_0064e498 != 0) {
            dt = 0.0f;
        } else {
            dt = FRAMETIME;
        }
        VFX_UpdateSystems(dt);
    }
    Game.PostRender(PipWindow);
    if ((PipWindow->Flags & 1) != 0) {
        theEdSystem.Render();
    }
    if ((PipWindow->Flags & 1) != 0 && DAT_0064e1f8[0x68] == 0) {
        Debris(DAT_0064e1dc != 0 || (DAT_0064e498 != 0 && gui_input_blocked_65251c == 0));
    }
}

/* The command line: "CMDFILE name" splices a file's words in (PS2: static in main.cpp). */
// GLOBAL: BIONICLE 0x651f30
static char *cmdfile_argv[64];
// GLOBAL: BIONICLE 0x652038
static char cmdfile_buffer[1032];
// GLOBAL: BIONICLE 0x652548
static char cmdfile_buffer_pos;
// GLOBAL: BIONICLE 0x65254c
static int cmdfile_argc;

/* Reads a command file's words into cmdfile_argv (register arguments: the name comes in eax). */
// FUNCTION: BIONICLE 0x486720
static void OpenCmdFile(char *fname, char ***argv, int *argc) {
    NUFPAR *fp;
    char *word;
    int len;

    fp = NuFParCreate(fname);
    if (fp != NULL) {
        while (NuFParGetLine(fp) != 0) {
            while (NuFParGetWord(fp) != 0) {
                if (cmdfile_argc >= 64) {
                    goto done;
                }
                cmdfile_argv[cmdfile_argc] = cmdfile_buffer + cmdfile_buffer_pos;
                word = fp->wbuff;
                len = 0;
                while (word[len] != '\0') {
                    len++;
                }
                cmdfile_buffer_pos += len + 1;
                NuStrCpy(cmdfile_argv[cmdfile_argc], fp->wbuff);
                cmdfile_argc++;
            }
            if (cmdfile_argc >= 64) {
                break;
            }
        }
    done:
        NuFParDestroy(fp);
    }
    *argv = cmdfile_argv;
    *argc = cmdfile_argc;
}

/* Spec map, glass and tint materials (PS2: glass_mtl, glass_spec_mtl, PlayerTintMtl). */
// GLOBAL: BIONICLE 0x652440
static int spec_tid;
// GLOBAL: BIONICLE 0x651d88
static NUMTL *glass_mtl;
// GLOBAL: BIONICLE 0x65243c
static NUMTL *glass_spec_mtl;
// GLOBAL: BIONICLE 0x652034
static NUMTL *PlayerTintMtl;

/* Loads the specular texture and makes the glass, specular-glass and player tint materials. */
// FUNCTION: BIONICLE 0x487be0
void InitSpecialMaterials(VARIPTR *ptr, VARIPTR end) {
    NUMTL *mtl;

    // STRING: BIONICLE 0x5d4b10
    spec_tid = NuTexRead("spectxtf", ptr, end);
    mtl = NuMtlCreate(1);
    glass_mtl = mtl;
    mtl->tid = (short)spec_tid;
    mtl->diffuse.r = 1.0f;
    mtl->diffuse.g = 1.0f;
    mtl->diffuse.b = 1.0f;
    mtl->alpha = 1.0f;
    *(unsigned int *)&mtl->attrib = (*(unsigned int *)&mtl->attrib & 0xfffd7532) | 0x14502;
    mtl->fxid = 0x81;
    NuMtlUpdate(glass_mtl);
    mtl = NuMtlCreate(1);
    glass_spec_mtl = mtl;
    mtl->fxid = 0x82;
    mtl->power = 0.0625f;
    mtl->diffuse.r = 1.0f;
    mtl->diffuse.g = 1.0f;
    mtl->diffuse.b = 1.0f;
    NuMtlUpdate(glass_spec_mtl);
    glass_spec_mtl->next = glass_mtl;
    mtl = NuMtlCreate(1);
    PlayerTintMtl = mtl;
    mtl->tid = 0;
    mtl->diffuse.r = 1.0f;
    mtl->diffuse.g = 1.0f;
    mtl->diffuse.b = 1.0f;
    mtl->alpha = 1.0f;
    *(unsigned int *)&mtl->attrib = (*(unsigned int *)&mtl->attrib & 0xfffef531) | 0x2c501;
    NuMtlUpdate(PlayerTintMtl);
}

/* Sets up the debris and the graphics-effect clumps from the big buffer. */
// FUNCTION: BIONICLE 0x487cc0
void InitDebrisStuff() {
    int NumChunks;

    NumChunks = 0x80;
    if (DAT_0064e24c != 0) {
        NumChunks = DAT_0064e24c;
    }
    NuMtlSetCurrentRenderPlane(14);
    // STRING: BIONICLE 0x5d4b1c
    DebrisSetup(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, "misc\\particle", NumChunks, 0x80, 0x146);
    edgraSetup(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, 0x200, 0x20, 0x40);
    NuMtlSetCurrentRenderPlane(0);
    DebrisRegisterCutoffCameraVec((NUVEC *)&global_camera.mtx._30);
    DebrisGlassInit();
    DAT_0064e504 = 1.0f;
    DebrisSetThinningLevel(1.0f);
    DebrisSetForcedThinning(1);
}

/* The window's camera, set by RenderPipWindow (PS2: the PIP camera). */
// GLOBAL: BIONICLE 0x63a2c8
BaseCamera *DAT_0063a2c8;

/* Clears and draws one window's level (the folded debug call takes the camera's matrix). */
// FUNCTION: BIONICLE 0x4888a0
void MainRender3d(int rtarget, int ztarget, int clear, pipwindow_s *PipWindow) {
    if ((PipWindow->Flags & 1) != 0 && DAT_0063a2c8 != NULL) {
        ((void (*)(void *))NuEmptyFolded)(DAT_0063a2c8->ChangedLastFrame != 0 ? *(void **)((char *)DAT_0063a2c8 + 8)
                                                                               : (char *)DAT_0063a2c8 + 0x50);
    }
    if ((PipWindow->Flags & 0x40) != 0) {
        NuRndrClear(clear, DAT_0064e608, 1.0f);
    }
    SetSceneLights();
    DrawObj(PipWindow);
    SetSceneLights();
}

/* Renders a window: the 3d scene, the effects, then its post effects. */
// FUNCTION: BIONICLE 0x488f40
void RenderPipWindow(pipwindow_s *PipWindow) {
    int PipFlags;

    PipFlags = PipWindow->Flags;
    DAT_0063a2c8 = PipWindow->Cam;
    NuRndrBeginSceneEx(1, 2, 1);
    if (DAT_0063a2c8 != NULL) {
        DAT_0063a2c8->Set(gui_input_blocked_65251c);
    }
    if ((PipFlags & 0x20) != 0 && DAT_0063a2c8 != NULL) {
        DAT_0063a2c8->Set(gui_input_blocked_65251c);
    }
    SetSceneLights();
    MainRender3d(1, 2, 0xb00, PipWindow);
    NuEmptyFolded();
    NuRndrEndScene();
    ((void(__fastcall *)(GameSystem *))NuEmptyFolded)(&Game);
    MainRenderFx(1, 2, PipWindow);
    if (DAT_0064e1f8[1] == 0) {
        NuRndrBeginSceneEx(1, 2, 1);
        SetSceneLights();
        Game.RenderPostFx(PipWindow);
        NuRndrEndScene();
    }
}

/* The PC's camera object whose field 0x1d0 is set on entering the level loop. */
// GLOBAL: BIONICLE 0x63a2cc
char *DAT_0063a2cc;

/* Runs frames until the level is over, then clears the screen to black a few times. */
// FUNCTION: BIONICLE 0x489240
void MainLevelLoop() {
    int i;

    DAT_0064e4a8 = 0;
    if (DAT_0063a2cc != NULL) {
        *(int *)(DAT_0063a2cc + 0x1d0) = 1;
    }
    NuVideoSetSwapMode(NUVIDEO_SWAPMODE_ROLLING2FRAMES);
    NuEmptyFolded();
    do {
        ProcessScreenDump();
    } while (DAT_0064e4a8 == 0 || (TheDownloadManager != NULL && TheDownloadManager->BGProc != NULL));
    NuVideoSetSwapMode(NUVIDEO_SWAPMODE_MIN2FIELD);
    Game.Pause(0);
    theGuiMaker->CloseAllWindowsImmediately(NULL);
    theGuiMaker->Process(0.1f);
    for (i = 5; i > 0; i--) {
        NuFrameBegin();
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, 0x80000000, 1.0f);
        NuRndrEndScene();
        DEBUG_FRAMETIME = FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
    }
}

/* The value the debug calls in PlayLevel are given (a .data int). */
// GLOBAL: BIONICLE 0x6052e4
int DAT_006052e4 = 12;

/* Plays the movies of the level's table that are for this type (the end-of-level ones). */
// FUNCTION: BIONICLE 0x488560
void PlayLevelFMV(int type) {
    int i;

    if (DAT_0064e1f8[0x2d] != 0) {
        for (i = 0; i < 3; i++) {
            if (LevelFMV[i].Name[0] != 0 && LevelFMV[i].Type == type) {
                PlayFMV(LevelFMV[i].Name, LevelFMV[i].Skippable, 1, NULL, NULL);
            }
        }
    }
}

/* Plays a level: the level loop, then unloads it and plays its end movies. */
// FUNCTION: BIONICLE 0x489320
void PlayLevel() {
    unsigned int len;
    char skip;

    DAT_0064ebc0 = 0;
    Game.Pause(0);
    DAT_0064e514 = 1;
    DAT_00650658 = 0;
    GUI_ProcessStatusScr(LoadLevelFn, 0);
    Game.Reset();
    DAT_00652564 = 1;
    ((void (*)(NUFNT *))NuEmptyFolded)(DAT_006524ec);
    ((void (*)(int, int))NuEmptyFolded)(DAT_006052e4, DAT_006052e4);
    MainLevelLoop();
    Game.ExitLevel((leveldata_s *)DAT_006509e8, 1);
    Game.RemoveTempOnly();
    if (DAT_006509e8 != NULL) {
        NuGScnRemoveEmpty((NUGSCN **)(DAT_006509e8 + 0xc));
        NuGScnRemoveEmpty((NUGSCN **)(DAT_006509e8 + 0x478));
    }
    DAT_006509e8 = NULL;
    TerrainSetCur(NULL);
    skip = DAT_0064e1f8[0x2c];
    DAT_00652448 = 1;
    if (skip != 0) {
        // STRING: BIONICLE 0x5d4f18
        theGuiMaker->ActivateWindow("DemoSplash", 1);
    } else {
        if (DAT_0064ebc0 != 0) {
            PlayLevelFMV(2);
        } else {
            PlayLevelFMV(3);
        }
    }
    PlayLevelFMV(1);
    *DAT_0064ecd0 = *(VARIPTR *)&DAT_0064ecc8;
    theGuiMaker->ResetBuffer(*DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc);
    len = DAT_0064eccc - DAT_0064ecd0->intaddr;
    memset(DAT_0064ecd0->voidptr, 0xcd, len);
}

/* Reads the pads and the cutscene state each frame. */
// FUNCTION: BIONICLE 0x4862e0
void ProcessInputs() {
    int NumPadInputs[2];
    int suspend_game_input;
    int i;

    Game.PadIdleTimer = FRAMETIME + Game.PadIdleTimer;
    suspend_game_input = 0;
    NumPadInputs[0] = 0;
    NumPadInputs[1] = 0;
    if (theCutSceneManager != NULL && (theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != NULL)) {
        suspend_game_input = 1;
    }
    for (i = 0; i < 2; i++) {
        if (jpad[i] != NULL) {
            NumPadInputs[i] = NuPs2ReadPad(jpad[i]);
            if (DAT_0065250c != 0) {
                DAT_0065250c--;
            }
        }
    }
    Game.MonitorHardwareTRC(jpad[0]);
    if (Game.IsInteractive != 0 && jpad[0] != NULL && jpad[0]->valid && (jpad[0]->paddata & 0x40) != 0) {
        jpad[0]->paddata_db &= ~0x40;
        jpad[0]->paddata &= ~0x40;
    } else {
        Game.IsInteractive = 0;
    }
    if (jpad[0]->paddata_db != 0 || DAT_0064e510 != 0 || jpad[0]->l_alg_x < 0x40 || jpad[0]->l_alg_y < 0x40 ||
        jpad[0]->l_alg_x > 0xc0 || jpad[0]->l_alg_y > 0xc0 || jpad[0]->r_alg_x < 0x40 || jpad[0]->r_alg_y < 0x40 ||
        jpad[0]->r_alg_x > 0xc0 || jpad[0]->r_alg_y > 0xc0) {
        Game.PadIdleTimer = 0.0f;
    }
    if (gui_input_blocked_65251c == 0 && suspend_game_input == 0) {
        Game.InterpretPad(GamePad, jpad, NumPadInputs);
    } else {
        memset(GamePad, 0, sizeof(GamePad));
    }
    if ((jpad[0]->paddata & 0xc) == 0 && theCutSceneManager != NULL) {
        if (theCutSceneManager->Field0a4 != NULL && (jpad[0]->paddata_db & 0x1810) != 0 && DAT_0064e1f8[0x4e] != 0) {
            theCutSceneManager->Skip(theCutSceneManager->Field0a4);
        }
    }
    if (theCutSceneManager == NULL ||
        !((theCutSceneManager->Field0ac != NULL && *(int *)(*(int *)((char *)theCutSceneManager->Field0ac + 0x58) + 0x10) != 0) ||
          theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != NULL)) {
        if (DAT_0064e498 == 0 && (jpad[0]->paddata_db & 0x800) != 0 && DAT_0064e510 == 0 && DAT_0064e1dc == 0 &&
            DAT_00648c40 == 0 && gui_input_blocked_65251c == 0 && Game.Paused() == 0 && Game.CanPause() != 0 &&
            Game.Field43c != 0 && theGuiMaker != NULL) {
            SummonPauseMenu();
        }
    }
    if (DAT_00652540 != 0 && gui_input_blocked_65251c == 0 && (jpad[0]->paddata & 1) != 0) {
        DAT_00652508 = 3;
    }
    if (DAT_00652450 == 1 && (jpad[0]->paddata_db & 0x800) != 0) {
        NuPCEmptyFolded(DAT_0060526c);
    }
    Game.InOptionsMenu = 0;
}

/* Pauses the game and opens the pause menu (the front end's when it is up). */
// FUNCTION: BIONICLE 0x4862a0
void SummonPauseMenu() {
    Game.Pause(1);
    if (DAT_0064dc44 != NULL) {
        // STRING: BIONICLE 0x5cb0e0
        theGuiMaker->ActivateWindow("PauseMenuFrontEnd", 1);
    } else {
        // STRING: BIONICLE 0x5d47cc
        theGuiMaker->ActivateWindow("PauseMenu", 1);
    }
}

/* Loads the level in the current slot (the PC's loading progress goes 10, 20, then 30 or 40). */
// FUNCTION: BIONICLE 0x486240
void InitLevelObj(VARIPTR *Ptr, VARIPTR End) {
    *(volatile float *)&DAT_00652528 = 10.0f;
    DAT_00652528 = 20.0f;
    DAT_006509e8 = (char *)LoadLevel(DAT_0064e4b4, Ptr, End);
    DAT_035bd250 = 0;
    DAT_00652528 = 30.0f;
    if (DAT_0064e4b4 >= 0) {
        DAT_00652528 = 40.0f;
    }
}
