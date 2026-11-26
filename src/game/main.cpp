#include <string.h>
#include <stdio.h>
#include "main.h"
#include "gamesys.h"
#include "levelmgr.h"
#include "lev.h"
#include "cutscn.h"
#include "profile.h"
#include "download.h"
#include "GenWeapon.h"
#include "effectsmgr.h"
#include "soundmgr.h"
#include "charsys/charbase.h"
#include "support.h"
#include "gui/guimaker/guimaker.h"

#include "edlevel/edsubsys.h"

extern "C" {
#include "debris.h"
#include "vfx/vfx_sys.h"
#include "nuapi.h"
#include "numem.h"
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
#include "nufmv.h"
#include "gamelib/audio.h"
#include "nulang.h"
#include "gamelib/NewTerrain.h"
#include "nustring.h"
#include "nurain.h"
#include "nutimebar.h"
#include "nurndr.h"
#include "gamelib/edgra.h"
#include "rtl/rtl.h"
#include "nurndr.h"
void NuPCEmptyFolded(...);
}

/* game/main.cpp (PC 0x486240-0x489be0; PS2: Bionicle.ps2/main.cpp). */

/* Placeholder globals of other game files. */
extern int DAT_0065250c;
extern int gui_input_blocked_65251c;
extern int DAT_00652540;
extern int DAT_00652508;
extern int DAT_00652450;
extern int DAT_00648c40;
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
extern int DAT_00650658;
extern int DAT_00652564;
extern int DAT_00652448;
extern unsigned int DAT_0064ecc8; /* the big buffer's start */
extern NUFNT *DAT_006524ec;
extern float DEBUG_FRAMETIME;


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
                if (Game.Field3c0 == 0 && Game.CameraShake > 0.0f) {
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
        if (Game.Field3c0 != 0) {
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
    if ((PipWindow->Flags & 1) != 0 && Game.GenFlags[0x68] == 0) {
        Debris(Game.DemoPan != 0 || (Game.Field3c0 != 0 && gui_input_blocked_65251c == 0));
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
    if (Game.NumDebrisChunks != 0) {
        NumChunks = Game.NumDebrisChunks;
    }
    NuMtlSetCurrentRenderPlane(14);
    // STRING: BIONICLE 0x5d4b1c
    DebrisSetup(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, "misc\\particle", NumChunks, 0x80, 0x146);
    edgraSetup(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, 0x200, 0x20, 0x40);
    NuMtlSetCurrentRenderPlane(0);
    DebrisRegisterCutoffCameraVec((NUVEC *)&global_camera.mtx._30);
    DebrisGlassInit();
    Game.ParticleThinning = 1.0f;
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
        NuRndrClear(clear, Game.BackgroundColour, 1.0f);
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
    if (Game.GenFlags[1] == 0) {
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

    Game.QuitLevelNow = 0;
    if (DAT_0063a2cc != NULL) {
        *(int *)(DAT_0063a2cc + 0x1d0) = 1;
    }
    NuVideoSetSwapMode(NUVIDEO_SWAPMODE_ROLLING2FRAMES);
    NuEmptyFolded();
    do {
        ProcessScreenDump();
    } while (Game.QuitLevelNow == 0 || (TheDownloadManager != NULL && TheDownloadManager->BGProc != NULL));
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

    if (Game.GenFlags[0x2d] != 0) {
        for (i = 0; i < 3; i++) {
            if (Game.CurrentLevelFMV[i].Name[0] != 0 && Game.CurrentLevelFMV[i].Type == type) {
                PlayFMV(Game.CurrentLevelFMV[i].Name, Game.CurrentLevelFMV[i].Skippable, 1, NULL, NULL);
            }
        }
    }
}

/* Plays a level: the level loop, then unloads it and plays its end movies. */
// FUNCTION: BIONICLE 0x489320
void PlayLevel() {
    unsigned int len;
    char skip;

    Game.LevelWon = 0;
    Game.Pause(0);
    Game.Field43c = 1;
    DAT_00650658 = 0;
    LoadingScreenLoop_New(LoadLevelFn, 0);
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
    skip = Game.GenFlags[0x2c];
    DAT_00652448 = 1;
    if (skip != 0) {
        // STRING: BIONICLE 0x5d4f18
        theGuiMaker->ActivateWindow("DemoSplash", 1);
    } else {
        if (Game.LevelWon != 0) {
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
    if (jpad[0]->paddata_db != 0 || Game.Field438 != 0 || jpad[0]->l_alg_x < 0x40 || jpad[0]->l_alg_y < 0x40 ||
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
        if (theCutSceneManager->Field0a4 != NULL && (jpad[0]->paddata_db & 0x1810) != 0 && Game.GenFlags[0x4e] != 0) {
            theCutSceneManager->Skip(theCutSceneManager->Field0a4);
        }
    }
    if (theCutSceneManager == NULL ||
        !((theCutSceneManager->Field0ac != NULL && *(int *)(*(int *)((char *)theCutSceneManager->Field0ac + 0x58) + 0x10) != 0) ||
          theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != NULL)) {
        if (Game.Field3c0 == 0 && (jpad[0]->paddata_db & 0x800) != 0 && Game.Field438 == 0 && Game.DemoPan == 0 &&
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

/* The debug menu's items at 0x605444 ("dbgt", "tv01": the time bars and the texture viewer):
 * their callbacks. The viewer's state: the texture shown, its zoom and its mip level. */
// GLOBAL: BIONICLE 0x605454
float TexViewScale = 1.0f;
// GLOBAL: BIONICLE 0x652520
int TexViewIndex;
// GLOBAL: BIONICLE 0x652524
int TexViewMip;

extern int TimeBarMode;

/* The time bar item: switches TimeBarMode between its two values. */
// FUNCTION: BIONICLE 0x486160
int DebugTimeBarToggle(int Param) {
    TimeBarMode = 1 - TimeBarMode;
    return 2;
}

/* The texture viewer's pad: the d-pad and the shoulder buttons pick the texture, its zoom and mip. */
// FUNCTION: BIONICLE 0x486180
int TexViewProcess(int Param, NUPAD *Pad) {
    unsigned int Down = Pad->paddata_db;
    unsigned int Held;

    if ((Down & 8) != 0) {
        TexViewIndex++;
    }
    if ((Down & 4) != 0) {
        TexViewIndex--;
    }
    Held = Pad->paddata;
    if ((Held & 2) != 0) {
        TexViewIndex++;
    }
    if ((Held & 1) != 0) {
        TexViewIndex--;
    }
    if (TexViewIndex < 0) {
        TexViewIndex = 0;
    }
    if ((Down & 0x1000) != 0) {
        TexViewScale += 0.1f;
    }
    if ((Down & 0x4000) != 0) {
        TexViewScale -= 0.1f;
    }
    if ((Down & 0x20) != 0) {
        TexViewMip++;
        if (TexViewMip > 7) {
            TexViewMip = 0;
        }
    }
    return (Down >> 11) & 1;
}

/* The viewer's text (the PS2's print is empty on PC). */
// FUNCTION: BIONICLE 0x486220
void TexViewDisplay() {
    ((void (*)(int, float, int))NuEmptyFolded)(TexViewIndex, TexViewScale, TexViewMip);
}

/* Loads the level in the current slot (the PC's loading progress goes 10, 20, then 30 or 40). */
// FUNCTION: BIONICLE 0x486240
void InitLevelObj(VARIPTR *Ptr, VARIPTR End) {
    *(volatile float *)&DAT_00652528 = 10.0f;
    DAT_00652528 = 20.0f;
    DAT_006509e8 = (char *)LoadLevel(Game.LevelSlotToLoad, Ptr, End);
    DAT_035bd250 = 0;
    DAT_00652528 = 30.0f;
    if (Game.LevelSlotToLoad >= 0) {
        DAT_00652528 = 40.0f;
    }
}

/* The fog palette (PS2: FogPal) and the two fog colours it blends between. */
// GLOBAL: BIONICLE 0x651988
int FogPal[256];
// GLOBAL: BIONICLE 0x652530
unsigned int FogPalFrom;
// GLOBAL: BIONICLE 0x65253c
unsigned int FogPalTo;

/* Blends the fog colour into a 256-entry palette (the original writes FogPal[1..256]). */
// FUNCTION: BIONICLE 0x487670
void FogPalCalc() {
    int lp;
    int rf, gf, bf, af;
    int rn, gn, bn, an;

    if (FogPalTo != 0) {
        gf = (FogPalFrom >> 8) & 0xff;
        bf = (FogPalFrom >> 16) & 0xff;
        af = (FogPalFrom >> 24) & 0xff;
        gn = (FogPalTo >> 8) & 0xff;
        bn = (FogPalTo >> 16) & 0xff;
        an = (FogPalTo >> 24) & 0xff;
        rf = FogPalFrom & 0xff;
        rn = FogPalTo & 0xff;
        for (lp = 0; lp < 256; lp++) {
            FogPal[256 - lp] = ((((an << 8) - lp * an + lp * af) & 0xff00) << 16) |
                               ((((bn << 8) - lp * bn + lp * bf) & 0xff00) << 8) |
                               (((gn << 8) - lp * gn + lp * gf) & 0xff00) | ((((rn << 8) - lp * rn + lp * rf) >> 8) & 0xff);
        }
        ((void (*)(int *))NuEmptyFolded)(FogPal);
    } else {
        ((void (*)(int *))NuEmptyFolded)(NULL);
    }
}

/* The character modules' sizes (set before charbaseInit adds them). */
void CharModuleVfxSetMax(int n);
void CharModuleBSetMax(int n);
void CharModuleCSetMax(int n);
extern CHARMODULE CharModuleVfx;
extern CHARMODULE CharModuleB;
extern CHARMODULE CharModuleC;
void *Func_49f790(int Size, int Align);
char *readcfgStringAlloc(char *String);

/* Sets up the character system with the game's sizes and callbacks, then the weapons and toys. */
// FUNCTION: BIONICLE 0x487b00
void InitCharBase() {
    CharModuleCSetMax(1);
    CharModuleBSetMax(8);
    CharModuleVfxSetMax(8);
    charbaseInit(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, CB_CHARMAXCHARDEFS, 0x6e, CB_CHARMAXANIMS, 0x654,
                 CB_CHARMAXANIMNEXTS, 700, CB_CHARMAXANIMSEMS, 0x80, CB_CHARMAXANIMENTRYS, 0x69a,
                 CB_CHARMAXANIMGROUPS, 0x62c, CB_CHARMAXPOIDEFS, 600, CB_CHARMAXPOIDATAHANDLERS, 0x20,
                 CB_CHARMAXSEMHANDLERS, 0x20, CB_CHARMAXANIMLAYERS, 800, CB_CHARMAXJOINTDEFS, 200,
                 CB_CHARMAXANIMFLAGS, 200, CB_CHARMAXINSTS, 0x4e, CB_CHARMAXPOIREQS, 0x180,
                 CB_CHARMAXANIMPOIS, 0x898, CB_ALLOC, Func_49f790, CB_STRINGALLOC, readcfgStringAlloc,
                 CB_APPDATAALLOC, CreatureData::AppDataAlloc, CB_APPDATAPARSE, CreatureData::AppDataParse,
                 CB_USEPAKFILE, Game.OnlyUsePakFile, CB_DONTUSEPAKFILE, Game.DontUsePakFile, CB_MODULE,
                 &CharModuleC, CB_MODULE, &CharModuleB, CB_MODULE, &CharModuleVfx, CB_END);
    InitCharBaseWeapons();
    InitCharBaseToys();
}

/* Movie state: whether it can be skipped, its minimum play time, whether it was. */
// GLOBAL: BIONICLE 0x60559c
int FMVSkippable;
// GLOBAL: BIONICLE 0x605418
float FMVSkipDelay = -1.0f;
// GLOBAL: BIONICLE 0x652514
int FMVSkipped;
// GLOBAL: BIONICLE 0x652518
float FMVTimer;
// GLOBAL: BIONICLE 0x652550
int FMVDrawGui;

extern "C" int PCGetConfigValue(int index);
extern "C" int PcInput_KeyChanged(int scan_code);
extern "C" void PcInput_ClearPolledFlags(void);
extern "C" int PcInput_PollKeyboard(void);

/* The movie player's per-frame callback: returns 1 when the player skips it. */
// FUNCTION: BIONICLE 0x487850
static NUFMV_CMD cbPlayVideo() {
    NUFMV_CMD status;
    int canskip;
    int wide;
    GUIMaker *gm;

    status = (NUFMV_CMD)0;
    NuPadUpdatePads();
    PcInput_ClearPolledFlags();
    FRAMETIME = 1.0f / 60.0f;
    canskip = ProcessTimer(FMVTimer);
    if (canskip != 0 && FMVSkipDelay > -1.0f) {
        canskip = ProcessTimer(FMVSkipDelay) == 0;
    }
    if (FMVSkippable != 0 && canskip != 0) {
        if (PcInput_KeyChanged(0x1c) != 0 || PcInput_KeyChanged(0x39) != 0 || PcInput_KeyChanged(1) != 0) {
            PcInput_ClearPolledFlags();
            PcInput_PollKeyboard();
            status = (NUFMV_CMD)1;
            FMVSkipped = 1;
        }
        if ((jpad[0]->valid && (jpad[0]->paddata_db & 0x840) != 0) || (jpad[1]->valid && (jpad[1]->paddata_db & 0x840) != 0)) {
            status = (NUFMV_CMD)1;
            FMVSkipped = 1;
        }
    }
    if (FMVDrawGui != 0 && theGuiMaker != NULL) {
        wide = TheProfile.GetPrefWideScreen();
        gm = theGuiMaker;
        gm->m_Widescreen = wide;
        gm->m_WideMultiplier = wide != 0 ? 0.75f : 1.0f;
        theGuiMaker->Render();
    }
    return status;
}

/* Plays a movie (the intro's sound track depends on the language), then clears the screen. */
// FUNCTION: BIONICLE 0x487980
void PlayFMV(char *fname, int skippable, int FinalClear, VARIPTR *BuffStart, VARIPTR *BuffEnd) {
    char temp[256];
    int i;
    int audio;

    if (fname != NULL) {
        if (BuffStart == NULL) {
            BuffStart = (VARIPTR *)&DAT_0064ecc8;
        }
        if (BuffEnd == NULL) {
            BuffEnd = (VARIPTR *)&DAT_0064eccc;
        }
        if (BuffStart->intaddr == 0) {
            return;
        }
        NuStrCpy(temp, fname);
        NuStrCat(temp, ".bik");
        FMVSkippable = skippable;
        FMVTimer = 3.0f;
        audio = 0;
        // STRING: BIONICLE 0x5d4ae8
        if (NuStrCmp(fname, "movies\\Bionicle_IntroV3_PC_1109") == 0) {
            switch (NuLanguageGet()) {
            case 3:
                audio = 5;
                break;
            case 2:
                audio = 2;
                break;
            case 4:
                audio = 3;
                break;
            case 5:
                audio = 4;
                break;
            case 8:
                audio = 1;
                break;
            default:
                audio = 0;
            }
        }
        NuFmvPlayV(NUFMV_PLAYTOK_FILENAME, temp, NUFMV_PLAYTOK_HASAUDIO, NUFMV_PLAYTOK_BUFFER, BuffStart, *BuffEnd, NUFMV_PLAYTOK_ASPECT,
                   PCGetConfigValue(0x15) != 0 ? 3 : 1, NUFMV_PLAYTOK_AUDIOCHANNEL, audio, NUFMV_PLAYTOK_CALLBACK, cbPlayVideo,
                   NUFMV_PLAYTOK_END);
    }
    if (FinalClear != 0) {
        for (i = 3; i != 0; i--) {
            NuFrameBegin();
            NuRndrBeginSceneEx(1, 2, 1);
            NuRndrClear(0xb00, 0, 1.0f);
            NuRndrEndScene();
            NuFrameEnd();
        }
    }
}

/* The loading screen's progress: the stage, a running count, and the stage's name. */
// GLOBAL: BIONICLE 0x6055a4
float LoadingStage;
// GLOBAL: BIONICLE 0x6055a0
int LoadStartPending;
// GLOBAL: BIONICLE 0x65255c
int LoadingProgress;
// GLOBAL: BIONICLE 0x651d9c
char *LoadingText;

/* The level and the CFG data pool's progress (readcfg.cpp). */
int CurrentDataPoolUsed();
void DataPoolNewLevel();
extern int DAT_0064ecc0; /* where the level started in the big buffer */

/* edlevel/edcontrol.h can't be included here: the editor library's MemoryBuffer and CStack
 * clash with the game's (lev.h, guimaker.h). Only Load is used, so this stands in for it (the
 * symbols are the same). */
class LevelEditor {
public:
    int Load(char *filename, VARIPTR *mem, VARIPTR *end);
};
extern LevelEditor theLevelEditor;

#define CURLEV ((leveldata_s *)DAT_006509e8)

/* The background loader's level load: the level object, effects, editor data, the wind, the level's data. */
// FUNCTION: BIONICLE 0x488340
void LoadLevelFn(bgprocinfo_s *info) {
    char filename[128];

    LoadingStage = 16.0f;
    SoundStopMusic();
    if (theSoundManager != NULL) {
        /* a SoundManager member, folded into the empty GUIMaker::DataSetLoaded */
        ((GUIMaker *)theSoundManager)->DataSetLoaded(1);
    }
    if (LoadStartPending != 0) {
        LoadStartFn(info);
    }
    DataPoolNewLevel();
    LoadingProgress += 10000;
    LoadingText = "Level"; /* (the string is the editor's, edptl.c's 0x5ca0a0) */
    InitLevelObj(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc);
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4e9c
    LoadingText = "Effects Data";
    if (TheEffectsManager != NULL) {
        TheEffectsManager->LoadEffectsData(CURLEV, DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
    }
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4e8c
    LoadingText = "Level Pre Load";
    Game.LevelPreLoad(CURLEV, DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4e7c
    LoadingText = "LevEdit Data";
    // STRING: BIONICLE 0x5d4e70
    sprintf(filename, "%s/%s.led", CURLEV->Path, CURLEV->Name);
    // STRING: BIONICLE 0x5d4e5c
    Game.MemWatchStart("Level Editor Load");
    theLevelEditor.Load(filename, DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
    Game.MemWatchStop();
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4e4c
    LoadingText = "Wind Fade Data";
    NuWindInit();
    NuFadeObjInit();
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4e3c
    LoadingText = "Add Level Only";
    Game.AddLevelOnly(DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
    Game.BeginLevel(CURLEV, DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
    Game.LevelsAvailable->BufferSizeUsed[Game.LevelsAvailable->CurrentLevelSlot] = DAT_0064ecd0->intaddr - DAT_0064ecc0;
    Game.LevelsAvailable->DataPoolSize[Game.LevelsAvailable->CurrentLevelSlot] = CurrentDataPoolUsed();
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4dc8
    LoadingText = "Done";
    if (theSoundManager != NULL) {
        ((GUIMaker *)theSoundManager)->DataSetLoaded(0);
    }
}

extern LevelManager *DAT_006517c0;
extern float DAT_0069a9e8; /* the frame's time step */

/* Blends the fog between the last set and the one the camera is in (PS2: static in main.cpp). */
// FUNCTION: BIONICLE 0x488900
void ApplyFog() {
    // GLOBAL: BIONICLE 0x652578
    static FOGSET blended;
    // GLOBAL: BIONICLE 0x6525c4
    static float blend;
    // GLOBAL: BIONICLE 0x6525c8
    static FOGSET *to;
    // GLOBAL: BIONICLE 0x6525d0
    static FOGSET from;
    // GLOBAL: BIONICLE 0x652620
    static FOGSET none;
    // GLOBAL: BIONICLE 0x65266c
    static short initialised;
    FOGSET *fog;
    unsigned char a;
    unsigned char r;
    unsigned char g;
    unsigned char b;

    if (initialised == 0) {
        memset(&none, 0, sizeof(none));
        initialised = 1;
    }
    fog = NULL;
    if (gui_input_blocked_65251c != 0) {
        fog = edrtlGetFogSet();
    } else if (DAT_006517c0 != NULL) {
        fog = rtlGetFogSet(DAT_006517c0->rtl, (NUVEC *)&global_camera.mtx._30);
    }
    if (fog == NULL) {
        fog = &none;
    }
    if (from.fog_density > 0.1f) {
        from.fog_density = 0.1f;
    }
    if (to != NULL && to->fog_density > 0.1f) {
        to->fog_density = 0.1f;
    }
    if (gui_input_blocked_65251c != 0) {
        blend = 0.99999f;
        NuMemMove(&from, &blended, sizeof(FOGSET));
        to = fog;
    } else if (to != fog) {
        if (DAT_00652564 != 0) {
            NuMemMove(&from, fog, sizeof(FOGSET));
            NuMemMove(&blended, fog, sizeof(FOGSET));
            DAT_00652564 = 0;
        } else {
            blend = 0.0f;
            NuMemMove(&from, &blended, sizeof(FOGSET));
        }
        to = fog;
    }
    if (blend < 1.0f) {
        a = (unsigned char)(int)((float)((unsigned char *)&to->colour)[3] * blend + (float)((unsigned char *)&from.colour)[3] * (1.0f - blend));
        b = (unsigned char)(int)((float)((unsigned char *)&to->colour)[2] * blend + (float)((unsigned char *)&from.colour)[2] * (1.0f - blend));
        g = (unsigned char)(int)((float)((unsigned char *)&to->colour)[1] * blend + (float)((unsigned char *)&from.colour)[1] * (1.0f - blend));
        r = (unsigned char)(int)((float)(to->colour & 0xff) * blend + (float)(from.colour & 0xff) * (1.0f - blend));
        blended.colour = ((((a << 8) | b) << 8 | g) << 8) | r;
        blended.start = blend * to->start + from.start * (1.0f - blend);
        blended.end = blend * to->end + (1.0f - blend) * from.end;
        blended.fog_density = blend * to->fog_density + (1.0f - blend) * from.fog_density;
        blend = DAT_0069a9e8 + blend;
    }
    NuLightFogG(blended.start, blended.end, blended.colour, 0, 0, 1, blended.fog_density);
}

/* The post effects' calls (engine functions without headers yet). */
extern "C" void NuLgtRenderAll(int paused, NUVEC *pos);
extern "C" void NuBurnoutRender(int paused, float threshold, float intensity, float flare);
extern int DAT_00618afc;
extern int tbThings;

/* Draws a window's effects: the debris and fog, then the burnout, motion blur, depth of field and shadows. */
// FUNCTION: BIONICLE 0x488ba0
void MainRenderFx(int rtarget, int ztarget, pipwindow_s *PipWindow) {
    int PipFlags;
    float BurnoutThreshold;
    float BurnoutIntensity;
    float BurnoutFlare;
    bool BloomEnabled;
    bool DofOn;
    bool ShadowsOn;

    PipFlags = PipWindow->Flags;
    if ((PipFlags & 0x200) != 0) {
        DebrisDraw(0, 1);
        FogPalCalc();
        ApplyFog();
        DebrisDraw(0, 0);
        DebrisRenderToTarget();
        NuLgtRenderAll(Game.Paused(), (NUVEC *)&global_camera.mtx._30);
    }
    if ((PipFlags & 0x100) != 0 && Game.GenFlags[0x4f] == 0) {
        DAT_00618afc = 8;
        ((void (*)(int))NuEmptyFolded)(0);
        if ((DAT_006517c0 != NULL && DAT_006517c0->burnset->dataloaded != 0) || RTL_EditorActive != 0) {
            edrtlCalculateBurnout(DAT_006517c0->burnset, &BurnoutThreshold, &BurnoutIntensity, &BurnoutFlare,
                                  (NUVEC *)&global_camera.mtx._30, FRAMETIME);
            BloomEnabled = true;
        } else if (Game.BurnoutEnabled != 0 && Game.BurnoutIntensity > 0.0f) {
            BurnoutThreshold = Game.BurnoutThreshold;
            BurnoutIntensity = Game.BurnoutIntensity + Game.BurnoutIntensity;
            BurnoutFlare = Game.BurnoutFlare;
            BloomEnabled = true;
        } else {
            BloomEnabled = false;
        }
        DofOn = Game.DofEnabled != 0 && theCutSceneManager->Field0a0 == 0 && theCutSceneManager->Field0a4 == NULL;
        ShadowsOn = Game.Field514 != 0 && theCutSceneManager->Field0a0 == 0 && theCutSceneManager->Field0a4 == NULL &&
                    Game.DemoPan == 0;
        if (BloomEnabled || Game.MotionBlurEnabled != 0 || DofOn || ShadowsOn) {
            NuRndrBeginSceneEx(rtarget, ztarget, 1);
            if (BloomEnabled) {
                NuBurnoutRender(Game.Paused(), BurnoutThreshold, BurnoutIntensity, BurnoutFlare);
            }
            if (Game.MotionBlurEnabled != 0) {
                NuCameraMotionBlurEffect(&Game.MotionBlurViewProj, &Game.MotionBlurPreViewProj, Game.MotionBlurTimeElapsed,
                                         Game.MotionBlurShutterSpeed, Game.MotionBlurThreshold);
            }
            if (DofOn) {
                NuDepthOfFieldEffect(Game.DofAperture, Game.DofFocalLength, Game.DofPlaneInFocus);
            }
            if (ShadowsOn) {
                NuDynamicLightingRenderShadows();
            }
            NuRndrEndScene();
        }
    }
}

/* More of the render calls' state: the debug-call values, the editor's render, the time bar flags. */
// GLOBAL: BIONICLE 0x6052e8
int DAT_006052e8 = 12;
// GLOBAL: BIONICLE 0x652500
int TimeBarMode;
extern "C" void edmainRender(void);
extern "C" void DrawMenu(int paused);

/* Draws the 2d layer: the day and night tint, the player tint, the GUI, the menus, the rain. */
// FUNCTION: BIONICLE 0x488de0
void MainRender2d(int rtarget, int ztarget) {
    GUIMaker *gm;
    int wide;

    NuRndrBeginSceneEx(rtarget, ztarget, 1);
    DAT_006517c0->DayNight.RenderTints();
    if (Game.PlayerTint != 0) {
        NuRndrRect2di(0, 0, 0x2800, 0xf00, *(NUCOLOUR32 *)&Game.PlayerTintColour, PlayerTintMtl);
    }
    if (theGuiMaker != NULL) {
        if (gui_input_blocked_65251c == 0) {
            theGuiMaker->render_gui = Game.GenFlags[0x64] == 0;
        }
        wide = TheProfile.GetPrefWideScreen();
        gm = theGuiMaker;
        gm->m_Widescreen = wide;
        gm->m_WideMultiplier = wide != 0 ? 0.75f : 1.0f;
        Game.Display();
        theGuiMaker->Render();
        if (Game.BlockingTrcMenu(0) == 0) {
            DrawMenu(0);
        }
    }
    NuRainProcess(gui_input_blocked_65251c);
    if (gui_input_blocked_65251c != 0) {
        ((void (*)(int, int))NuEmptyFolded)(DAT_006052e8, DAT_006052e8);
        edmainRender();
    }
    ((void (*)(int, int))NuEmptyFolded)(DAT_006052e4 * 2, DAT_006052e4 * 2);
    if (TimeBarMode != 0 && GameDebug.DebugDisplay == 0) {
        if (TimeBarMode > 1) {
            NuTimeBarSetRender(tbThings);
        } else {
            NuTimeBarSetRender(0);
        }
    }
    NuRndrEndScene();
}

/* The portal, rain and picture-in-picture state ProcessScreenDump drives. */
extern "C" int NuPortalEnabled(int on);
extern "C" void NuRainSetFall(float fall);
extern "C" void NuPause(int paused);
extern "C" void DebrisSetTimeIncrement(float ti);
extern "C" void NuPortalRoomClipTestAll(NUGSCN *gsc, char *RoomList);
void MainProcessFrame();
void CalcFrameTimes();
extern char *DAT_0063a2cc;
// GLOBAL: BIONICLE 0x605490
float FogNearestNow = 100.0f;
// GLOBAL: BIONICLE 0x605494
float FogFarthestNow = 500.0f;
// GLOBAL: BIONICLE 0x605310
float ScreenshotRatioX = 0.9f;
// GLOBAL: BIONICLE 0x605314
float ScreenshotRatioY = 1.2f;

/* One frame: reads the inputs and runs the game, then renders each window and the 2d layer. */
// FUNCTION: BIONICLE 0x489000
void ProcessScreenDump() {
    pipwindow_s *Window;
    int PortalOn;

    PortalOn = 1;
    if (gui_input_blocked_65251c != 0 || (char *)DAT_0063a2c8 != DAT_0063a2cc) {
        PortalOn = 0;
    }
    NuPortalEnabled(PortalOn);
    NuFrameBegin();
    if (Game.Fog > 0.0f) {
        if (Game.Rain != 0) {
            NuRainSetFall(Game.RainStrength);
        } else {
            NuRainSetFall(0.0f);
        }
        FogPalFrom = ((int)((float)(Game.FogColour >> 24) * Game.Fog) << 24) + (Game.FogColour & 0xffffff);
        FogNearestNow = Game.FogNearest;
        FogFarthestNow = Game.FogFarthest;
    }
    if (FogNearestNow >= FogFarthestNow) {
        FogNearestNow = FogFarthestNow - 0.01f;
    }
    MainProcessFrame();
    if (Game.Paused() != 0 && gui_input_blocked_65251c == 0) {
        NuWaterTimeScale(0.0f);
        NuPause(1);
    } else {
        NuWaterTimeScale(FRAMETIME * 60.0f);
        NuPause(0);
    }
    ThePicInPic.ResetForRender();
    while ((Window = ThePicInPic.NextWindow(2, 0)) != NULL) {
        RenderPipWindow(Window);
    }
    MainRender2d(1, 2);
    ThePicInPic.ResetForRender();
    while ((Window = ThePicInPic.NextWindow(2, 2)) != NULL) {
        RenderPipWindow(Window);
    }
    DAT_0063a2c8 = GameDebug.CameraEnabled != 0 ? DebugCam : (BaseCamera *)DAT_0063a2cc;
    DAT_0063a2c8->Set(gui_input_blocked_65251c);
    if (Game.PortalRoomList != NULL) {
        NuPortalRoomClipTestAll(CURLEV->Scene, Game.PortalRoomList);
    }
    if (DAT_00652508 != 0) {
        if (DAT_00652508 == 1) {
            // STRING: BIONICLE 0x5d4ad8
            ((void (*)(char *, int, float, float, int, int, int))NuPCEmptyFolded)("pictures\\scr", 1, ScreenshotRatioX, ScreenshotRatioY, -1, 0, 0);
            Game.Pause(0);
        }
        DAT_00652508--;
    }
    DEBUG_FRAMETIME = FRAMETIME = NuFrameEnd();
    DebrisSetTimeIncrement(FRAMETIME);
    CalcFrameTimes();
}
