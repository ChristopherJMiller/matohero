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
#include "gui/gamemenu/apimenu.h"
#include "nutexanim.h"
#include "nufile.h"
#include "nutime.h"
#include "nurain.h"
#include "nutimebar.h"
#include "nurndr.h"
#include "gamelib/edgra.h"
#include "rtl/rtl.h"
#include "nurndr.h"
void NuPCEmptyFolded(...);
}
#include "creature.h"
#include "creaturemgr.h"
#include "scenemgr.h"
#include "Engine/DynoScene.h"
/* The plugin hook points (docs/plugins.md 2.6): empty unless the port build has BH_PLUGINS=ON. */
#include "../plugin/bh_hooks.h"
/* The test aids' seam (docs/running.md, "Test aids"): empty unless the port build has BH_TEST_AIDS. */
#include "../../port/testaids/bh_testaids.h"

/* A flag the game start-up sets (name unknown). */
// GLOBAL: BIONICLE 0x616c68
static int DAT_00616c68 = 1;

/* A flag the game start-up sets (name unknown). */
// GLOBAL: BIONICLE 0x616c6c
static int DAT_00616c6c = 1;

// GLOBAL: BIONICLE 0x618afc
static int DAT_00618afc = 8;

/* The big buffer's start. */
// GLOBAL: BIONICLE 0x64ecc8
static bh_uintptr_t DAT_0064ecc8;

// GLOBAL: BIONICLE 0x650658
static int DAT_00650658;

/* A pre-allocated big buffer's address (PC; name unknown). */
// GLOBAL: BIONICLE 0x652444
static void *DAT_00652444;

// GLOBAL: BIONICLE 0x652448
static int DAT_00652448;

/* The size of that buffer (PC; name unknown). */
// GLOBAL: BIONICLE 0x652464
static int DAT_00652464;

// GLOBAL: BIONICLE 0x652528
static volatile float DAT_00652528;

// GLOBAL: BIONICLE 0x652540
static int DAT_00652540;

// GLOBAL: BIONICLE 0x652564
static int DAT_00652564;

/* A value the game start-up clears (name unknown). */
// GLOBAL: BIONICLE 0x348f7dc
static int DAT_0348f7dc;

// GLOBAL: BIONICLE 0x35bd250
static int DAT_035bd250;

// GLOBAL: BIONICLE 0x968b3c
static NUFNT *system_fnt;

/* game/main.cpp (PC 0x486240-0x489be0; PS2: Bionicle.ps2/main.cpp). */

/* Placeholder globals of other game files. */
extern int DAT_0065250c;
extern int gui_input_blocked_65251c;
extern int DAT_00652508;
extern int DAT_00652450;
extern int DAT_00652554;
void InitHardwareSFX();
extern "C" void NuGScnUpdate(NUGSCN *scn, float dt);
extern float DAT_0069a9fc;
void InitHardware(int *tbcols);
void InitGlobalAllocator(VARIPTR *ptr, VARIPTR end);
void SetPalNtsc(int pal);
void SetOverrides(int argc, char **argv);
__declspec(noreturn) void StartGame();
extern GUIIcon *TooltipIconFire;
extern GUIIcon *TooltipIconChange;
extern GUIIcon *TooltipIconConst;
extern GUIIcon *TooltipIconGold;
extern int gui_text_raised_65245c; /* PS2: PAL */
extern char DAT_00651eb0[128];
extern void *DAT_006524f0;
void GUI_AddGameSpecificActions(GUIMaker *pGUIMaker);
void GUI_AddGameSpecificQueries(GUIMaker *pGUIMaker);
void InitGuiGame();
void InfoScreenLoop();
extern "C" void bgProcInit(void);
extern "C" int multithreaded;
extern FPSPlayer *DAT_00652cbc;
extern "C" int edmainProcess(float frametime, NUPAD *ctlpad);
extern CreatureData CData;
void InitEditorClasses();
void Func_49fa80(VARIPTR *Buffer, VARIPTR End, char *File);
extern "C" void edppDestroyAllPages(void);
extern "C" int edppLoadPage(char *file, char list, NUGSCN *base_scene);
extern "C" void edbitsRegisterSaveFormat(char *general_save_directory, char *general_save_name,
                                         char *general_save_extension, char *level_save_directory,
                                         char *level_save_name, char *level_save_extension);
int Func_49f990(VARIPTR *Buffer, VARIPTR End, char *File);
extern bh_intptr_t DAT_00648c40;
extern char *DAT_006509e8;
leveldata_s *LoadLevel(int slot, VARIPTR *Ptr, VARIPTR End);
/* A pointer to the pad recorder's file name (placeholder name; named only here, so file-local). */
// GLOBAL: BIONICLE 0x60526c
// STRING: BIONICLE 0x5d47ac
static char *DAT_0060526c = "PadRec.Rec";
extern GUIMaker *theGuiMaker;
extern int *DAT_0064dc44;
extern float FRAMETIME;
extern "C" int NuPs2ReadPad(NUPAD *pad);
extern "C" void NuEmptyFolded();
extern "C" void NuRndrClear(int flags, unsigned int colour, float depth);
extern bh_uintptr_t DAT_0064eccc; /* the big buffer's end */
extern VARIPTR *DAT_0064ecd0;     /* ... and its current position */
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
                NuPortalVisibility(((leveldata_s *)DAT_006509e8)->Scene);
                NuGScnRndr3(((leveldata_s *)DAT_006509e8)->Scene);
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
static char cmdfile_buffer[1024];
/* The word after cmdfile_buffer: an out-parameter of InitHardware (NuInitHardware's tbhandle). */
// GLOBAL: BIONICLE 0x652438
int tbhandle;
/* The CD/DVD mode, the other out-parameter (PS2: DVD). */
// GLOBAL: BIONICLE 0x652460
int DVD;
// GLOBAL: BIONICLE 0x652548
static char cmdfile_buffer_pos;
// GLOBAL: BIONICLE 0x65254c
static int cmdfile_argc;

/* Reads a command file's words into cmdfile_argv (register arguments: the name comes in eax). */
// FUNCTION: BIONICLE 0x486720
static void OpenCmdFile(char *fname, char ***argv, int *argc) {
    NUFPAR *fp;
    int len;

    fp = NuFParCreate(fname);
    if (fp != NULL) {
        while (NuFParGetLine(fp) != 0) {
            while (NuFParGetWord(fp) != 0) {
                if (cmdfile_argc >= 64) {
                    goto done;
                }
                cmdfile_argv[cmdfile_argc] = cmdfile_buffer + cmdfile_buffer_pos;
                len = strlen(fp->wbuff);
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
        ((void (*)(void *))NuEmptyFolded)(DAT_0063a2c8->ChangedLastFrame != 0 ? (void *)DAT_0063a2c8->NuCam
                                                                               : (void *)&DAT_0063a2c8->MtxLastFrame);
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
        ((Camera *)DAT_0063a2cc)->Enabled = 1;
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
    BH_HOOK_LEVEL_START();
    DAT_00652564 = 1;
    ((void (*)(NUFNT *))NuEmptyFolded)(DAT_006524ec);
    ((void (*)(int, int))NuEmptyFolded)(DAT_006052e4, DAT_006052e4);
    MainLevelLoop();
    BH_HOOK_LEVEL_EXIT();
    Game.ExitLevel((leveldata_s *)DAT_006509e8, 1);
    Game.RemoveTempOnly();
    if (DAT_006509e8 != NULL) {
        NuGScnRemoveEmpty(&((leveldata_s *)DAT_006509e8)->Scene);
        NuGScnRemoveEmpty(&((leveldata_s *)DAT_006509e8)->Skydome);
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
    len = (unsigned int)(DAT_0064eccc - DAT_0064ecd0->intaddr);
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
    BH_FILTER_INPUT(jpad, NumPadInputs);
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
    if ((jpad[0]->paddata & 4) == 0 && (jpad[0]->paddata & 8) == 0 && theCutSceneManager != NULL) {
        if (theCutSceneManager->Field0a4 != NULL && (jpad[0]->paddata_db & 0x1810) != 0 && Game.GenFlags[0x4e] != 0) {
            theCutSceneManager->Skip(theCutSceneManager->Field0a4);
        }
    }
    if (theCutSceneManager == NULL || !CinematicInProgress(theCutSceneManager)) {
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
    DAT_00652528 = 10.0f;
    DAT_00652528 = 20.0f;
    DAT_006509e8 = (char *)LoadLevel(Game.LevelSlotToLoad, Ptr, End);
    DAT_035bd250 = 0;
    DAT_00652528 = 30.0f;
    if (Game.LevelSlotToLoad >= 0) {
        DAT_00652528 = 40.0f;
    }
}

/* The fog palette (PS2: FogPal[256]) and the two fog colours it blends between. FogPalCalc
 * writes FogPal[256], one past the PS2's array, as the original does (there the next dword is
 * glass_mtl, 0x651d88): the extra entry keeps that write inside FogPal in our own link. In the
 * hook DLL FogPal binds to the exe's, so the write lands on the exe's glass_mtl, as the original. */
// GLOBAL: BIONICLE 0x651988
int FogPal[257];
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

    if (0 != FogPalTo) {
        rf = FogPalFrom & 0xff;
        gf = (FogPalFrom >> 8) & 0xff;
        bf = (unsigned char)(FogPalFrom >> 16);
        af = (unsigned char)(FogPalFrom >> 24);
        rn = FogPalTo & 0xff;
        gn = (FogPalTo >> 8) & 0xff;
        bn = (unsigned char)(FogPalTo >> 16);
        an = (unsigned char)(FogPalTo >> 24);
        lp = 0;
        if (lp < 256) {
            do {
                FogPal[256 - lp] = ((((an * (256 - lp) + af * lp) >> 8) & 0xff) << 24) |
                                   ((((bn * (256 - lp) + bf * lp) >> 8) & 0xff) << 16) |
                                   ((((gn * (256 - lp) + gf * lp) >> 8) & 0xff) << 8) | (((rn * (256 - lp) + rf * lp) >> 8) & 0xff);
                lp++;
            } while (lp < 256);
        }
        ((void (*)(int *))NuEmptyFolded)(FogPal);
    } else {
        ((void (*)(int *))NuEmptyFolded)(NULL);
    }
}

/* The pad recorder's buffer shape (PS2: in NuMain; the PC makes it a static taking the allocator in edi). */
// GLOBAL: BIONICLE 0x605264
int PadRecLength = 120;
// GLOBAL: BIONICLE 0x605268
int PadRecPads = 1;

/* Reserves the pad recorder's buffer when recording or playing back (and hands it to the pad code). */
// FUNCTION: BIONICLE 0x4877f0
static void PadRecordInit(VARIPTR *Mem) {
    bh_intptr_t Base;
    int n;
    int pads;

    if (DAT_00652450 > 0 && DAT_00652450 <= 2) {
        Base = (Mem->intaddr + 15) & ~15;
        pads = PadRecPads;
        n = PadRecLength * pads;
        Mem->intaddr = (((Mem->intaddr + 15) & ~15) + n * 0x4b0 + 0x10 + 15) & ~15;
        ((void (*)(char *, int, int, int, int))NuPCEmptyFolded)(DAT_0060526c, DAT_00652450, n * 0x3c, Base, pads);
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

/* Loads the TCR (save/load dialog) strings into the menu text pointers. */
// FUNCTION: BIONICLE 0x487d50
void LoadTCRStrings() {
    char tcr_filename[256];
    char *lang;

    // STRING: BIONICLE 0x5d4db0
    NuStrCpy(tcr_filename, "gui\\strings_TCR_all.csv");
    lang = theGuiMaker->GetCurrentLanguageString();
    NuStringTableSetBank(2);
    NuStringTableSetFormat(0);
    // STRING: BIONICLE 0x5d4da8
    NuStringTableLoadCSV(tcr_filename, DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, "LABEL", lang);
    // STRING: BIONICLE 0x5d4d9c
    apiGameName = (char *)NuStringTableGetByName("BIONICLE");
    // STRING: BIONICLE 0x5d4d94
    apitxt_YES = (char *)NuStringTableGetByName("TCR_YES");
    // STRING: BIONICLE 0x5d4d8c
    apitxt_NO = (char *)NuStringTableGetByName("TCR_NO");
    // STRING: BIONICLE 0x5d4d84
    apitxt_OK = (char *)NuStringTableGetByName("TCR_OK");
    // STRING: BIONICLE 0x5d4d78
    apitxt_CANCEL = (char *)NuStringTableGetByName("TCR_CANCEL");
    // STRING: BIONICLE 0x5d4d6c
    apitxt_RETRY = (char *)NuStringTableGetByName("TCR_RETRY");
    // STRING: BIONICLE 0x5d4d60
    apitxt_SLOT = (char *)NuStringTableGetByName("TCR_SLOT");
    // STRING: BIONICLE 0x5d4d54
    apitxt_PRESENT = (char *)NuStringTableGetByName("TCR_PRESENT");
    // STRING: BIONICLE 0x5d4d48
    apitxt_EMPTY = (char *)NuStringTableGetByName("TCR_EMPTY");
    // STRING: BIONICLE 0x5d4d3c
    apitxt_NOSPACE = (char *)NuStringTableGetByName("TCR_NOSPACE");
    // STRING: BIONICLE 0x5d4d2c
    apitxt_CONTINUE = (char *)NuStringTableGetByName("TCR_CONTINUE");
    // STRING: BIONICLE 0x5d4d1c
    apitxt_SAVEGAME = (char *)NuStringTableGetByName("TCR_SAVEGAME");
    // STRING: BIONICLE 0x5d4d0c
    apitxt_LOADGAME = (char *)NuStringTableGetByName("TCR_LOADGAME");
    // STRING: BIONICLE 0x5d4cfc
    apitxt_DELETEGAME = (char *)NuStringTableGetByName("TCR_DELETEGAME");
    // STRING: BIONICLE 0x5d4cec
    apitxt_GAMESAVED = (char *)NuStringTableGetByName("TCR_GAMESAVED");
    // STRING: BIONICLE 0x5d4cdc
    apitxt_GAMELOADED = (char *)NuStringTableGetByName("TCR_GAMELOADED");
    // STRING: BIONICLE 0x5d4ccc
    apitxt_DELETING = (char *)NuStringTableGetByName("TCR_DELETING");
    // STRING: BIONICLE 0x5d4cbc
    apitxt_FORMATTING = (char *)NuStringTableGetByName("TCR_FORMATTING");
    // STRING: BIONICLE 0x5d4ca8
    apitxt_GAMEOVERWRITING = (char *)NuStringTableGetByName("TCR_GAMEOVERWRITING");
    // STRING: BIONICLE 0x5d4c98
    apitxt_CORRUPTLOAD = (char *)NuStringTableGetByName("TCR_CORRUPTLOAD");
    // STRING: BIONICLE 0x5d4c88
    apitxt_CONFIRMLOAD = (char *)NuStringTableGetByName("TCR_CONFIRMLOAD");
    // STRING: BIONICLE 0x5d4c78
    apitxt_CONFIRMSAVE = (char *)NuStringTableGetByName("TCR_CONFIRMSAVE");
    // STRING: BIONICLE 0x5d4c60
    apitxt_CONFIRMOVERWRITE = (char *)NuStringTableGetByName("TCR_CONFIRMOVERWRITE");
    // STRING: BIONICLE 0x5d4c48
    apitxt_DOYOUWANTTOSTART = (char *)NuStringTableGetByName("TCR_DOYOUWANTTOSTART");
    // STRING: BIONICLE 0x5d4c30
    apitxt_DOYOUWANTTOABORT = (char *)NuStringTableGetByName("TCR_DOYOUWANTTOABORT");
    // STRING: BIONICLE 0x5d4c14
    apitxt_DOYOUWANTTOABORTLOAD = (char *)NuStringTableGetByName("TCR_DOYOUWANTTOABORTLOAD");
    // STRING: BIONICLE 0x5d4bf8
    apitxt_CONTINUEWITHOUTSAVING = (char *)NuStringTableGetByName("TCR_CONTINUEWITHOUTSAVING");
    // STRING: BIONICLE 0x5d4bec
    apitxt_NEWSAVE = (char *)NuStringTableGetByName("TCR_NEWSAVE");
    // STRING: BIONICLE 0x5d4bdc
    apitxt_GAMESAVING = (char *)NuStringTableGetByName("PC_GAMESAVING");
    // STRING: BIONICLE 0x5d4bcc
    apitxt_GAMELOADING = (char *)NuStringTableGetByName("PC_GAMELOADING");
    // STRING: BIONICLE 0x5d4bbc
    apitxt_FAILEDTOLOAD = (char *)NuStringTableGetByName("PC_FAILEDTOLOAD");
    // STRING: BIONICLE 0x5d4bac
    apitxt_FAILEDTOSAVE = (char *)NuStringTableGetByName("PC_FAILEDTOSAVE");
    // STRING: BIONICLE 0x5d4b94
    apitxt_FAILEDTOOVERWRITE = (char *)NuStringTableGetByName("PC_FAILEDTOOVERWRITE");
    // STRING: BIONICLE 0x5d4b80
    apitxt_NODATAAVAILABLE = (char *)NuStringTableGetByName("PC_NODATAAVAILABLE");
    // STRING: BIONICLE 0x5d4b6c
    apitxt_AUTOSAVE_ENABLED = (char *)NuStringTableGetByName("PC_AUTOSAVE_ENABLED");
    // STRING: BIONICLE 0x5d4b54
    apitxt_FORMATTINGCOMPLETE = (char *)NuStringTableGetByName("PC_FORMATTINGCOMPLETE");
    // STRING: BIONICLE 0x5d4b40
    apitxt_DELETECOMPLETE = (char *)NuStringTableGetByName("PC_DELETECOMPLETE");
    // STRING: BIONICLE 0x5d4b2c
    apitxt_NOTENOUGHSPACE = (char *)NuStringTableGetByName("PC_NOTENOUGHSPACE");
    NuStringTableSetFormat(1);
    Game.StringsLoaded = 1;
}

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
int FMVSkippable = 1;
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

/* How long the logo movie can't be skipped (PS2: a local of PlayIntro). */
// GLOBAL: BIONICLE 0x6055a8
float LogoSkipDelay = 50.0f;
// GLOBAL: BIONICLE 0x652560
int AttractCount;

/* The attract mode's movie: the logo on odd runs, the intro on even ones. */
// FUNCTION: BIONICLE 0x4885b0
void PlayAttract(VARIPTR *BuffStart, VARIPTR *BuffEnd) {
    NuLanguageGet();
    FMVSkipped = 0;
    if ((AttractCount & 1) != 0) {
        // STRING: BIONICLE 0x5d4ef8
        PlayFMV("movies\\Eidos_TT_Logo_PC_0409", 1, 0, BuffStart, BuffEnd);
    } else {
        PlayFMV("movies\\Bionicle_IntroV3_PC_1109", 1, 0, BuffStart, BuffEnd);
    }
    AttractCount++;
}

/* The start-up movies: the logo (skippable only after a delay), then the intro. */
// FUNCTION: BIONICLE 0x488620
void PlayIntro() {
    NuLanguageGet();
    FMVSkipped = 0;
    FMVSkipDelay = LogoSkipDelay;
    PlayFMV("movies\\Eidos_TT_Logo_PC_0409", 1, 1, NULL, NULL);
    FMVSkipDelay = -1.0f;
    if (FMVSkipped != 0) {
        // STRING: BIONICLE 0x5d4ed4
        PlayFMV("movies\\SHORT_Eidos_TT_Logo_PC_1109", 1, 1, NULL, NULL);
    }
    PlayFMV("movies\\Bionicle_IntroV3_PC_1109", 1, 1, NULL, NULL);
}

/* The trailer movie. */
// FUNCTION: BIONICLE 0x488690
void PlayTrailer(VARIPTR *BuffStart, VARIPTR *BuffEnd) {
    NuLanguageGet();
    // STRING: BIONICLE 0x5d4eac
    PlayFMV("movies\\LSW_Attract_PCXBOX_PAL_110706", 1, 0, BuffStart, BuffEnd);
}

/* The loading screen's progress: the stage, a running count, and the stage's name. */
// GLOBAL: BIONICLE 0x6055a4
float LoadingStage = -1.0f;
// GLOBAL: BIONICLE 0x6055a0
int LoadStartPending = 1;
// GLOBAL: BIONICLE 0x65255c
int LoadingProgress;
// GLOBAL: BIONICLE 0x651d9c
char *LoadingText;

/* The level and the CFG data pool's progress (readcfg.cpp). */
int CurrentDataPoolUsed();
void DataPoolNewLevel();
extern bh_intptr_t DAT_0064ecc0; /* where the level started in the big buffer */

/* edlevel/edcontrol.h can't be included here: the editor library's MemoryBuffer and CStack
 * clash with the game's (lev.h, guimaker.h). Only Load is used, so this stands in for it (the
 * symbols are the same). */
class LevelEditor {
public:
    void Initalise(VARIPTR &mem, VARIPTR &end, int EDITMODE);
    int Load(char *filename, VARIPTR *mem, VARIPTR *end);
};
extern LevelEditor theLevelEditor;

#define CURLEV ((leveldata_s *)DAT_006509e8)

/* main.cpp's configuration data (PS2 names; the PC keeps them in .data). */
// GLOBAL: BIONICLE 0x6055dc
int PC_BIGBUFFSIZE = 0x4100000;
// GLOBAL: BIONICLE 0x605280
// STRING: BIONICLE 0x5d4790
static char *BionicleDefault_CfgName = "Bionicle.cfg";
// GLOBAL: BIONICLE 0x605284
static char *BionicleDefault_CarAvailName = "default";
// GLOBAL: BIONICLE 0x605288
static char *BionicleDefault_LevelAvailName = "default";
// GLOBAL: BIONICLE 0x6052d8
static char bionicle_product_code[12] = "TEST99999";
// GLOBAL: BIONICLE 0x605318
char guifile[128] = "GUI\\game_global.gui";
// GLOBAL: BIONICLE 0x605398
char guifileboot[128] = "GUI\\game_language.gui";

/* The one-time start-up: the texture animation and debris systems, the editors, the CFG data. */
// FUNCTION: BIONICLE 0x488020
void LoadStartFn(bgprocinfo_s *info) {
    LoadStartPending = 0;
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4e38
    LoadingText = "ATS";
    LoadingStage = 1.1f;
    NuTexAnimProgSysInit();
    LoadingStage = 1.2f;
    Game.MemWatchStart("ATS");
    // STRING: BIONICLE 0x5d4e2c
    NuTexAnimProgReadCFG("ats/ATS.cfg", DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc);
    Game.ATSSignals = 0xffff;
    Game.ATSMask = 0xffff;
    Game.ATSPauseMask = 0;
    Game.UVMtlMask = 0xffffff;
    Game.UVMtlPauseMask = 0xffffffff;
    Game.MemWatchStop();
    LoadingProgress += 10000;
    LoadingStage = 2.0f;
    // STRING: BIONICLE 0x5d4e20
    LoadingText = "Debris init";
    Game.MemWatchStart("Debris init");
    InitDebrisStuff();
    Game.MemWatchStop();
    LoadingStage = 3.0f;
    Game.MemWatchStart("Editors");
    LoadingStage = 4.0f;
    InitHardwareSFX();
    SetSoundVolume(TheProfile.Preferences.SFXVol);
    SetMusicVolume(TheProfile.Preferences.MusicVol);
    LoadingStage = 5.0f;
    LoadingProgress += 10000;
    LoadingText = "Editors";
    theLevelEditor.Initalise(*DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, 0);
    InitEditorClasses();
    gui_input_blocked_65251c = 0;
    edbitsRegisterSaveFormat("misc", "general", NULL, "misc", "Level", NULL);
    LoadingStage = 6.0f;
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d4e08
    Game.MemWatchStart("General Particle list");
    LoadingStage = 7.0f;
    edppDestroyAllPages();
    // STRING: BIONICLE 0x5d4df4
    if (NuFileSize("misc\\general.ptl") > 0) {
        edppLoadPage("misc\\general.ptl", 0, NULL);
        DAT_00652554 = 1;
    }
    LoadingStage = 8.0f;
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d4de4
    Game.MemWatchStart("Creature Init");
    CData.Initialise();
    LoadingStage = 9.0f;
    Game.MemWatchStop();
    LoadingStage = 10.0f;
    NuTimeGetTime();
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4998
    LoadingText = "CFG";
    // STRING: BIONICLE 0x5d4ddc
    Game.MemWatchStart("ReadCFG");
    LoadingStage = 11.0f;
    if (Game.CondensedCfg != 0) {
        Func_49f990(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, Game.CfgName);
    } else {
        Func_49fa80(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, Game.CfgName);
    }
    Game.MemWatchStop();
    NuTimeGetTime();
    LoadingStage = 12.0f;
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4dd0
    LoadingText = "Once Only";
    Game.AddOnceOnly(DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
    DAT_0064ecc8 = DAT_0064ecd0->intaddr;
    LoadingProgress += 10000;
    LoadingText = "Done";
    LoadingStage = 14.0f;
    Game.ResetGame();
    Game.GameSetupCompleted = 1;
    LoadingStage = 15.0f;
}

#if defined(__clang__) && !defined(_MSC_VER)
extern "C" void bh_dxvk_wait_compiles(void); /* port/shim/dxvk.c */
extern "C" void bh_precomp_level_loaded(const char *level); /* port/precomp/precomp.h */
#endif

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
    Game.LevelsAvailable->BufferSizeUsed[Game.LevelsAvailable->CurrentLevelSlot] = (int)(DAT_0064ecd0->intaddr - DAT_0064ecc0);
    Game.LevelsAvailable->DataPoolSize[Game.LevelsAvailable->CurrentLevelSlot] = CurrentDataPoolUsed();
    LoadingProgress += 10000;
    // STRING: BIONICLE 0x5d4dc8
    LoadingText = "Done";
    if (theSoundManager != NULL) {
        ((GUIMaker *)theSoundManager)->DataSetLoaded(0);
    }
#if defined(__clang__) && !defined(_MSC_VER)
    /* The Linux build (docs/linux.md 1.28): the level's recorded pipeline states, drawn once off-screen so the driver
     * compiles them now; then (1.27) DXVK compiles the pipelines of the shaders the load created on threads of its
     * own; wait for them here, while the loading screen is still up, rather than in the first frame of play. */
    bh_precomp_level_loaded(CURLEV->Name);
    bh_dxvk_wait_compiles();
#endif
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
    BH_HOOK_RENDER_2D();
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
    if (Game.PortalRoomList[0] != NULL) {
        NuPortalRoomClipTestAll(CURLEV->Scene, Game.PortalRoomList[0]);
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

/* One frame's game logic: the radar, the game, the pads, the GUI, the scene's animation. */
// FUNCTION: BIONICLE 0x4886c0
void MainProcessFrame() {
    if (theRadar != NULL) {
        theRadar->ClearBlips();
    }
    Game.Process();
    if (Game.SoftReset != 0) {
        ((void (*)(int))NuEmptyFolded)(0);
        Game.Reset();
        Game.SoftReset = 0;
    }
    ProcessInputs();
    if (theGuiMaker != NULL) {
        theGuiMaker->Process(FRAMETIME);
    }
    if (gui_input_blocked_65251c != 0) {
        if (edmainProcess(FRAMETIME, jpad[0]) == 1) {
            gui_input_blocked_65251c = 0;
            jpad[0]->paddata = 0;
            jpad[0]->paddata_db = 0;
            theGuiMaker->render_gui = 1;
        }
    }
    if (DAT_00652508 != 0) {
        Game.Pause(1);
        if (theGuiMaker != NULL) {
            theGuiMaker->render_gui = 0;
        }
    } else if (theGuiMaker != NULL && gui_input_blocked_65251c == 0) {
        theGuiMaker->render_gui = 1;
    }
    NuGScnUpdate(CURLEV->Scene, DAT_0069a9fc);
    if (SceneMgr != NULL) {
        SceneMgr->Scene->UpdatePlatforms();
    }
    Game.Process(GamePad, jpad, Game.Paused() != 0 || gui_input_blocked_65251c != 0);
    NuTexAnimSetSignals(Game.ATSSignals);
    if (Game.Paused() != 0 && gui_input_blocked_65251c == 0) {
        NuTexAnimSetMask(Game.ATSPauseMask);
        NuMtlAnimateSetMask(Game.UVMtlPauseMask);
        NuMtlAnimateSetSpeedScale(0.0f);
    } else {
        NuTexAnimSetMask(Game.ATSMask);
        NuMtlAnimateSetMask(Game.UVMtlMask);
        NuMtlAnimateSetSpeedScale(1.0f);
    }
    if (DAT_00652cbc != NULL) {
        NuWindUpdate((NUVEC *)&DAT_00652cbc->GetPos());
        NuFadeObjUpdate((NUVEC *)&DAT_00652cbc->GetPos());
    }
    BH_HOOK_FRAME();
    Game.UpdatePauseFlagAtEndOfFrame();
}

/* The start-up options' state (PS2 names, main.cpp's statics). */
// GLOBAL: BIONICLE 0x605270
// STRING: BIONICLE 0x5d47a0
static char *DefaultStartPos = "StartPos";
// GLOBAL: BIONICLE 0x605290
char sys_path[64] = "sys300";
// GLOBAL: BIONICLE 0x6052d0
// STRING: BIONICLE 0x5d4764
char *DefaultServerPath = "\\\\dev4\\drive\\projects\\bionicle\\working\\data";
// GLOBAL: BIONICLE 0x6052d4
// STRING: BIONICLE 0x5d4748
char *DefaultLocalPath = "c:\\localdata\\bionicledata\\";
// GLOBAL: BIONICLE 0x60530c
char *dfs_name = "";
// GLOBAL: BIONICLE 0x605498
static char aviname[256] = "bionicle";
// GLOBAL: BIONICLE 0x605598
static char *space = " ";
// GLOBAL: BIONICLE 0x652468
char app_path[64];
// GLOBAL: BIONICLE 0x6524a8
char dll_path[64];
// GLOBAL: BIONICLE 0x6524e8
int cur_fs;
// GLOBAL: BIONICLE 0x6524f8
int profile_enabled;
// GLOBAL: BIONICLE 0x652544
int HIGHRESGRAB;
// GLOBAL: BIONICLE 0x34bec94
int logfiles;
extern "C" void PCSetSampleFilenameExtension(char *ext);
extern "C" float NuAToF(char *string);

/* The command line (PS2: main.cpp's static; the PC's has the same options), as game and debug settings. */
// FUNCTION: BIONICLE 0x486810
void SetOverrides(int argc, char **argv) {
    char **ptr;
    char cmds[512];
    int last_argc;
    char *NewAppPath;
    char **p;

    ptr = argv;
    NewAppPath = NULL;
    NuLanguageSet(1);
    Game.RecMode = 0;
    Game.InstantWeaponSwitch = 1;
    Game.GameType = 0;
    Game.LevelName = "FrontEnd_Hub";
    Game.DefaultStartPos = DefaultStartPos;
    Game.ScriptPrintCmd = 0;
    if (argc > 0) {
        cmds[0] = 0;
        while (*ptr != NULL) {
            strcat(cmds, *ptr);
            strcat(cmds, space);
            ptr++;
        }
        argc--;
        argv++;
        while (argc != 0) {
            last_argc = argc;
            if (*argv == NULL)
                break;
            // STRING: BIONICLE 0x5d4ad0
            if (NuStrICmp(*argv, "CMDFILE") == 0) {
                argv++;
                ptr = argv;
                argc--;
                OpenCmdFile(*argv, &ptr, &argc);
                last_argc = argc;
                cmds[0] = 0;
                argv = ptr;
                p = argv;
                while (*p != NULL) {
                    strcat(cmds, *p);
                    strcat(cmds, " ");
                    p++;
                }
                // STRING: BIONICLE 0x5d4ac0
                printf("Commands %s\n", cmds);
            }
            // STRING: BIONICLE 0x5d4ab4
            if (NuStrNICmp("SetFlag_", *argv, -1) == 0) {
                Game.SetGenFlag(*argv + 8, 1);
                argc--;
                argv++;
            }
            // STRING: BIONICLE 0x5d4aac
            if (NuStrNICmp("AVIPAD1", *argv, -1) == 0) {
                argc--;
                Game.AviOnPad1 = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4aa0
            if (NuStrNICmp("TargetColl", *argv, -1) == 0) {
                argc--;
                Game.ViewTargetCollision = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a90
            if (NuStrICmp("RenderTerrain", *argv) == 0) {
                argc--;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a84
            if (NuStrICmp("DISPLAYFPS", *argv) == 0) {
                argc--;
                Game.DisplayFPS = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a78
            if (NuStrICmp("WEAPON0OFF", *argv) == 0) {
                argc--;
                Game.WeaponOff[0] = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a6c
            if (NuStrICmp("WEAPON1OFF", *argv) == 0) {
                argc--;
                Game.WeaponOff[1] = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a68
            if (NuStrICmp("Pal", *argv) == 0) {
                argc--;
                gui_text_raised_65245c = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a5c
            if (NuStrICmp("SCRIPTPRINT", *argv) == 0) {
                argc--;
                Game.ScriptPrintCmd = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a54
            if (NuStrICmp("NOAI", *argv) == 0) {
                argc--;
                Game.NoAiCreatures = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a44
            if (NuStrICmp("INSTWEAPSWITCH", *argv) == 0) {
                argc--;
                Game.InstantWeaponSwitch = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a30
            if (NuStrICmp("NOINSTWEAPSWITCH", *argv) == 0) {
                argc--;
                Game.InstantWeaponSwitch = 0;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a28
            if (NuStrICmp("LOCAL", *argv) == 0) {
                Game.GenFlags[0x4e] = 1;
                NewAppPath = DefaultLocalPath;
                argc--;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a1c
            if (NuStrICmp("NOAUTOLOOK", *argv) == 0) {
                argc--;
                Game.NoAutoLook = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4a0c
            if (NuStrICmp("DBUGFACELOAD", *argv) == 0) {
                argc--;
                Game.DebugFaceLoading = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d49fc
            if (NuStrICmp("DBUGWEAPONLOAD", *argv) == 0) {
                argc--;
                Game.DebugWeaponLoading = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d49e8
            if (NuStrICmp("DBUGCHARACTERLOAD", *argv) == 0) {
                argc--;
                Game.DebugCharacterLoading = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d49dc
            if (NuStrICmp("MinFComp", *argv) == 0) {
                Game.MinFCompFrames = NuAToI(argv[1]);
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d49d0
            if (NuStrICmp("MaxFComp", *argv) == 0) {
                Game.MaxFCompFrames = NuAToI(argv[1]);
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d49c4
            if (NuStrICmp("DebChunks", *argv) == 0) {
                Game.NumDebrisChunks = NuAToI(argv[1]);
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d49c0
            if (NuStrNICmp("Rec", *argv, -1) == 0) {
                argc--;
                Game.RecMode = 1;
                argv++;
            }
            if (NuStrNICmp("Play", *argv, -1) == 0) {
                argc--;
                Game.RecMode = 2;
                argv++;
            }
            // STRING: BIONICLE 0x5d49b4
            if (NuStrNICmp("PADRECORD", *argv, -1) == 0) {
                DAT_00652450 = 1;
                if ((*argv)[9] == '@') {
                    DAT_0060526c = (*argv + 10);
                }
                argc--;
                argv++;
            }
            // STRING: BIONICLE 0x5d49ac
            if (NuStrNICmp("PADPLAY", *argv, -1) == 0) {
                DAT_00652450 = 2;
                if ((*argv)[7] == '@') {
                    DAT_0060526c = (*argv + 8);
                }
                argc--;
                argv++;
            }
            // STRING: BIONICLE 0x5d49a4
            if (NuStrNICmp("STEP@", *argv, -1) == 0) {
                GameDebug.Enabled = 1;
                GameDebug.StepAtFrame = NuAToI(*argv + 5);
                argc--;
                argv++;
            }
            // STRING: BIONICLE 0x5d499c
            if (NuStrNICmp("RESET@", *argv, -1) == 0) {
                GameDebug.ResetAtFrame = NuAToI(*argv + 6);
                argc--;
                argv++;
            }
            if (NuStrICmp("CFG", *argv) == 0) {
                Game.CfgName = argv[1];
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d4990
            if (NuStrICmp("PROFILE", *argv) == 0) {
                argc--;
                profile_enabled = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4980
            if (NuStrICmp("-RELAUNCHMCE", *argv) == 0) {
                argc--;
                argv++;
            }
            if (NuStrICmp("Level", *argv) == 0) {
                Game.GenFlags[0x4e] = 1;
                Game.GenFlags[0x71] = 1;
                Game.LevelName = argv[1];
                argc -= 2;
                Game.SkipLanguageSelect = 1;
                GameDebug.FinalMenus = 0;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d4974
            if (NuStrICmp("LevelSAVAIL", *argv) == 0) {
                Game.LevelAvailName = argv[1];
                argc -= 2;
                argv += 2;
            }
            if (NuStrICmp(*argv, "PATH") == 0) {
                NewAppPath = argv[1];
                argc -= 2;
                argv += 2;
            }
            if (NuStrICmp(*argv, "START") == 0) {
                Game.DefaultStartPos = argv[1];
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d4964
            if (NuStrICmp("HUDOFF", *argv) == 0) {
                argc--;
                Game.HudOff = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4958
            if (NuStrICmp(*argv, "DBUGDRAW") == 0) {
                GameDebug.Enabled = 1;
                GameDebug.DrawEnabled = 1;
                GameDebug.Cam2 = 1;
                argc--;
                Game.GenFlags[0x4e] = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4950
            if (NuStrNICmp("DBUG", *argv, -1) == 0 ||
                // STRING: BIONICLE 0x5d4948
                NuStrNICmp("DEBUG", *argv, -1) == 0) {
                GameDebug.Enabled = 1;
                GameDebug.DebugDisplay = 0;
                GameDebug.Cam2 = 1;
                if ((*argv)[4] == '@') {
                    GameDebug.DebugDisplay = NuAToI(*argv + 5);
                }
                argc--;
                argv++;
            }
            // STRING: BIONICLE 0x5d4944
            if (NuStrICmp(*argv, "AVI") == 0) {
                strcpy(aviname, argv[1]);
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d493c
            if (NuStrICmp(*argv, "CDROM") == 0 ||
                // STRING: BIONICLE 0x5d4934
                NuStrICmp(*argv, "DVDROM") == 0) {
                argc--;
                cur_fs = 2;
                Game.cdrom = 1;
                argv++;
            }
            if (NuStrICmp(*argv, "DFS") == 0) {
                dfs_name = argv[1];
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d4928
            if (NuStrICmp(*argv, "NOBGLOAD") == 0) {
                argc--;
                argv++;
                multithreaded = 0;
            }
            // STRING: BIONICLE 0x5d4918
            if (NuStrICmp(*argv, "GUI_CONDENSE") == 0) {
                argc--;
                Game.UseOriginalGUIScripts = 2;
                argv++;
            }
            // STRING: BIONICLE 0x5d490c
            if (NuStrICmp(*argv, "GUI_SOURCE") == 0) {
                argc--;
                Game.UseOriginalGUIScripts = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4900
            if (NuStrICmp(*argv, "GUI_NOGFX") == 0) {
                argc--;
                GameDebug.Gui_NoGfx = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48f8
            if (NuStrICmp(*argv, "MKFONT") == 0) {
                GUIMaker::SetFontFile(argv[1]);
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d48f0
            if (NuStrICmp(*argv, "NOSOUND") == 0) {
                argc--;
                Game.AudioOff = 1;
                NOSOUND = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48e8
            if (NuStrICmp(*argv, "NOMUSIC") == 0) {
                Game.GenFlags[0x39] = 0;
                argc--;
                NOMUSIC = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d3280
            if (NuStrICmp(*argv, "MUSIC") == 0) {
                Game.GenFlags[0x39] = 1;
                argc--;
                NOMUSIC = 0;
                argv++;
            }
            /* "UNLOCK" is pooled with lev.cpp's (0x5d3758). */
            if (NuStrICmp(*argv, "UNLOCK") == 0) {
                argc--;
                Game.Unlocked = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48dc
            if (NuStrICmp(*argv, "JAPANESE") == 0) {
                NuLanguageSet(0);
                argc--;
                argv++;
            }
            // STRING: BIONICLE 0x5d48d4
            if (NuStrICmp(*argv, "ENGLISH") == 0) {
                NuLanguageSet(1);
                argc--;
                Game.SkipLanguageSelect = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48cc
            if (NuStrICmp(*argv, "FRENCH") == 0) {
                NuLanguageSet(2);
                argc--;
                Game.SkipLanguageSelect = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48c4
            if (NuStrICmp(*argv, "SPANISH") == 0) {
                NuLanguageSet(3);
                argc--;
                Game.SkipLanguageSelect = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48bc
            if (NuStrICmp(*argv, "ITALIAN") == 0) {
                NuLanguageSet(5);
                argc--;
                Game.SkipLanguageSelect = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48b4
            if (NuStrICmp(*argv, "GERMAN") == 0) {
                NuLanguageSet(4);
                argc--;
                Game.SkipLanguageSelect = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48ac
            if (NuStrICmp(*argv, "DANISH") == 0) {
                NuLanguageSet(8);
                argc--;
                Game.SkipLanguageSelect = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d48a4
            if (NuStrICmp(*argv, "POLISH") == 0) {
                NuLanguageSet(0xb);
                argc--;
                Game.SkipLanguageSelect = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d489c
            if (NuStrICmp(*argv, "RUSSIAN") == 0) {
                NuLanguageSet(0xc);
                argc--;
                Game.SkipLanguageSelect = 1;
                argv++;
            }
            // STRING: BIONICLE 0x5d4890
            if (NuStrICmp(*argv, "SCREENSHOT") == 0) {
                argv++;
                DAT_00652540 = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d4884
            if (NuStrICmp(*argv, "HIGHRESGRAB") == 0) {
                argv++;
                DAT_00652540 = 1;
                HIGHRESGRAB = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d487c
            if (NuStrICmp(*argv, "CONSOLE") == 0) {
                argv++;
                argc--;
            }
            // STRING: BIONICLE 0x5d4870
            if (NuStrICmp(*argv, "_NOCONSOLE") == 0) {
                argv++;
                argc--;
            }
            // STRING: BIONICLE 0x5d4864
            if (NuStrICmp(*argv, "BIGBUFFER") == 0) {
                PC_BIGBUFFSIZE = (int)(NuAToF(argv[1]) * 1048576.0f);
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d4858
            if (NuStrICmp(*argv, "DiffLevel") == 0) {
                Game.OverrideCreatureDifficulty = NuAToI(argv[1]);
                argc -= 2;
                argv += 2;
            }
            // STRING: BIONICLE 0x5d4850
            if (NuStrICmp(*argv, "autogui") == 0) {
                argv++;
                Game.AutoGui = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d4844
            if (NuStrICmp(*argv, "consolelog") == 0) {
                argv++;
                argc--;
            }
            if (NuStrICmp(*argv, "cfgc") == 0) {
                argv++;
                Game.CondensedCfg = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d4834
            if (NuStrICmp(*argv, "creature_dbg") == 0) {
                argv++;
                Game.CreatureDbg = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d482c
            if (NuStrICmp(*argv, "NODYNOS") == 0) {
                argv++;
                Game.NoDynos = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d4824
            if (NuStrICmp(*argv, "AIFILE") == 0) {
                NuStrCpy(Game.CmdLineLevel, argv[1]);
                argv += 2;
                argc -= 2;
            }
            // STRING: BIONICLE 0x5d481c
            if (NuStrICmp(*argv, "NOPAK") == 0) {
                argv++;
                Game.DontUsePakFile = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d4810
            if (NuStrICmp(*argv, "FORCEPAK") == 0) {
                argv++;
                Game.OnlyUsePakFile = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d4800
            if (NuStrICmp(*argv, "CreaturePhysics") == 0) {
                argv++;
                Game.CreaturePhysics = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d47f4
            if (NuStrICmp(*argv, "logfiles") == 0) {
                argv++;
                logfiles = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d47f0
            if (NuStrICmp(*argv, "loz") == 0) {
                GameDebug.Enabled = 1;
                GameDebug.DebugDisplay = 0;
                GameDebug.Cam2 = 1;
                dfs_name = "bionicle.dat";
                Game.GenFlags[0x39] = 1;
                NOMUSIC = 0;
                NuLanguageSet(1);
                argv++;
                Game.SkipLanguageSelect = 1;
                DAT_00652540 = 1;
                HIGHRESGRAB = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d47e8
            if (NuStrICmp(*argv, "lozcd") == 0) {
                GameDebug.Enabled = 1;
                GameDebug.DebugDisplay = 0;
                GameDebug.Cam2 = 1;
                cur_fs = 2;
                Game.cdrom = 1;
                dfs_name = "bionicle.dat";
                Game.GenFlags[0x39] = 1;
                NOMUSIC = 0;
                NuLanguageSet(1);
                argv++;
                Game.SkipLanguageSelect = 1;
                DAT_00652540 = 1;
                HIGHRESGRAB = 1;
                argc--;
            }
            // STRING: BIONICLE 0x5d47dc
            if (NuStrICmp(*argv, "STREAM_EXT") == 0) {
                PCSetSampleFilenameExtension(argv[1]);
                argc -= 2;
                argv += 2;
            }
            if (last_argc == argc) {
                Game.SetGenFlag(*argv, 1);
                argc--;
                argv++;
            }
        }
    }
    if (Game.GenFlags[0x2c] != 0) {
        Game.LevelName = "Water1";
        Game.GenFlags[0x57] = 1;
        Game.GenFlags[0x54] = 1;
    }
    Game.GenFlags[0x73] = Game.GenFlags[0x73] == 0;
    Game.GenFlags[0xa7] = 1;
    if (Game.GenFlags[0x71] == 0) {
        Game.QuitFlag3c8 = 1;
        NOMUSIC = 0;
    }
    if (Game.GenFlags[0x4d] != 0) {
        Game.GenFlags[0x71] = 1;
    }
    Game.GenFlags[0x55] = 1;
    if (NewAppPath != NULL) {
        strcpy(app_path, NewAppPath);
    }
    Game.GenFlags[0xa7] = 1;
}

/* The program: the memory, the engine's and the game's one-time set-up, then StartGame. */
// FUNCTION: BIONICLE 0x4897c0
int NuMain(int argc, char **argv) {
    VARIPTR big_buffer;
    VARIPTR big_end;
    int tbcols[15];
    char *platform;
    void *mem;

    tbcols[7] = -1;
    tbcols[8] = -1;
    tbcols[9] = -1;
    tbcols[10] = -1;
    tbcols[11] = -1;
    tbcols[12] = -1;
    tbcols[13] = -1;
    tbcols[14] = -1;
    tbcols[0] = 0x80ff0000;
    tbcols[1] = 0x8000ff00;
    tbcols[2] = 0x800000ff;
    tbcols[3] = 0x80ffff00;
    tbcols[4] = 0x80ff00ff;
    tbcols[5] = 0x8000ffff;
    tbcols[6] = 0x80ffffff;
    GameDebug.FinalMenus = 1;
    Game.MinFCompFrames = 1;
    Game.MaxFCompFrames = 6;
    SetOverrides(argc, argv);
    BH_PLUGINS_LOAD(argc, argv);
    BH_TEST_AIDS_START();
    if (gui_text_raised_65245c != 0) {
        // STRING: BIONICLE 0x5d5028
        platform = "PAL";
    } else {
        // STRING: BIONICLE 0x5d5020
        platform = "NTSC";
    }
    sprintf(DAT_00651eb0,
            // STRING: BIONICLE 0x5d4fd4
            "Version %1.2f, Build on %s at %s (%s)", 1.2f,
            // STRING: BIONICLE 0x5d4ffc
            "Oct 26 2006",
            // STRING: BIONICLE 0x5d5008
            "19:58:00", platform);
    Game.ProductCode = bionicle_product_code;
    if (DAT_00652464 > 0) {
        PC_BIGBUFFSIZE = DAT_00652464;
        mem = DAT_00652444;
    } else {
        // STRING: BIONICLE 0x5d4fc8
        mem = NuMemAllocFn(PC_BIGBUFFSIZE, ".\\main.cpp", 4147);
        if (mem == NULL) {
            mem = NuMemAllocFn(0x400000, ".\\main.cpp", 4152);
            Game.BigBufferFailed = 1;
        }
    }
    big_buffer.voidptr = mem;
    big_end.intaddr = big_buffer.intaddr + PC_BIGBUFFSIZE;
    InitGlobalAllocator(&big_buffer, big_end);
    BigBuffer.MemPtr = DAT_0064ecd0;
    BigBuffer.MemEnd = (VARIPTR *)&DAT_0064eccc;
    BigBuffer.Allocated = 0;
    BigBuffer.Remaining = (int)(DAT_0064eccc - DAT_0064ecd0->intaddr);
    // STRING: BIONICLE 0x5d4fb8
    Game.MemWatchStart("Init Hardware");
    InitHardware(tbcols);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d4fb0
    Game.MemWatchStart("Fonts");
    DAT_006524ec = system_fnt;
    DAT_006524f0 = system_qfont;
    NuQFntSet(system_qfont);
    ((void (*)(int))NuEmptyFolded)(1);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d4fa0
    Game.MemWatchStart("Init CharBase");
    InitCharBase();
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d4f94
    Game.MemWatchStart("GameInit");
    Game.Initialise(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d4f84
    Game.MemWatchStart("Creature Once");
    CreatureManager::Initialise(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d4f78
    Game.MemWatchStart("Pickup Once");
    ((void (*)(VARIPTR *, unsigned int))NuEmptyFolded)(DAT_0064ecd0, DAT_0064eccc);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d4f6c
    Game.MemWatchStart("PadRecord");
    PadRecordInit(DAT_0064ecd0);
    Game.MemWatchStop();
    SetPalNtsc(gui_text_raised_65245c);
    ((void (*)())NuEmptyFolded)();
    InitSpecialMaterials(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc);
    DAT_0348f7dc = 0;
    DAT_00616c6c = 1;
    DAT_00616c68 = 1;
    StartGame();
}

/* The game's start: the defaults, the language, the GUI, the intro, then the level loop (never returns). */
// FUNCTION: BIONICLE 0x489480
void StartGame() {
    int lang;
    int nolang;
    bh_intptr_t mark;

    if (Game.CfgName == NULL) {
        Game.CfgName = BionicleDefault_CfgName;
    }
    if (Game.CarAvailName == NULL) {
        Game.CarAvailName = BionicleDefault_CarAvailName;
    }
    if (Game.LevelAvailName == NULL) {
        Game.LevelAvailName = BionicleDefault_LevelAvailName;
    }
    Game.BackgroundColour = 0x80000000;
    lang = NuLanguageGet();
    nolang = (lang == 1 || lang == 0x12 || lang == 2 || lang == 4 || lang == 5 || lang == 3 || lang == 8 || lang == 0xc ||
              lang == 0xb)
                 ? 0
                 : 1;
    if (nolang != 0) {
        NuLanguageSet(1);
    }
    if (gui_text_raised_65245c == 0 && NuLanguageGet() == 1) {
        NuLanguageSet(0x12);
    }
    if (lang == 0xc || lang == 0xb) {
        // STRING: BIONICLE 0x5d4f54
        NuStrCpy(guifile, "GUI\\game_global_ru.gui");
    }
    // STRING: BIONICLE 0x5d4f48
    Game.MemWatchStart("GUIMaker");
    GUIMaker::Create(2);
    Game.MemWatchStop();
    if (theGuiMaker != NULL) {
        theGuiMaker->m_UseRawScripts = Game.UseOriginalGUIScripts;
        GUI_AddGameSpecificActions(theGuiMaker);
        GUI_AddGameSpecificQueries(theGuiMaker);
        BH_HOOK_GUI_REGISTER();
    }
    if ((lang == 1 || nolang != 0) && theGuiMaker != NULL && guifileboot[0] != 0 &&
        (Game.SkipLanguageSelect == 0 || Game.BigBufferFailed != 0) && Game.GenFlags[0x80] != 0) {
        Game.InsidePreLoop = 1;
        mark = DAT_0064ecd0->intaddr;
        theGuiMaker->Clear();
        theGuiMaker->LoadDataSet(0, DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, guifileboot);
        ((void (*)(int))InfoScreenLoop)(nolang);
        theGuiMaker->UnloadDataSet(0);
        DAT_0064ecd0->intaddr = mark;
        Game.InsidePreLoop = 0;
        TooltipIconFire = NULL;
        TooltipIconChange = NULL;
        TooltipIconConst = NULL;
        TooltipIconGold = NULL;
    }
    if (Game.GenFlags[0x2d] != 0) {
        DAT_0064ecc8 = DAT_0064ecd0->intaddr;
        PlayIntro();
        memset((void *)DAT_0064ecc8, 0, DAT_0064eccc - DAT_0064ecc8);
        DAT_0064ecc8 = 0;
    }
    bgProcInit();
    if (Game.GenFlags[0x45] != 0) {
        NuMtlSetCullOption(1);
    }
    // STRING: BIONICLE 0x5d4f3c
    Game.MemWatchStart("TCR strings");
    LoadTCRStrings();
    Game.MemWatchStop();
    if (theGuiMaker != NULL && guifile[0] != 0) {
        theGuiMaker->Clear();
        LoadingProgress += 10000;
        // STRING: BIONICLE 0x5d4f24
        LoadingText = "Gui Data";
        // STRING: BIONICLE 0x5d4f30
        Game.MemWatchStart("GuiScript");
        theGuiMaker->LoadDataSet(0, DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, guifile);
        Game.MemWatchStop();
        InitGuiGame();
        theGuiMaker->ActivateWindow("Splash", 1);
    }
    memset((void *)DAT_0064ecd0->intaddr, 0xcd, DAT_0064eccc - DAT_0064ecd0->intaddr);
    if (theGuiMaker != NULL) {
        SetGameFont(theGuiMaker->FindFont("default")->qfnt);
    }
    BH_HOOK_GAME_READY();
    for (;;) {
        PlayLevel();
    }
}
