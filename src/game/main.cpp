#include <string.h>
#include "main.h"
#include "gamesys.h"
#include "lev.h"
#include "cutscn.h"
#include "profile.h"
#include "support.h"
#include "gui/guimaker/guimaker.h"

extern "C" {
#include "nuapi.h"
void NuPCEmptyFolded(...);
}

/* game/main.cpp (PC 0x486240-0x489be0; PS2: Bionicle.ps2/main.cpp). */

/* Placeholder globals of other game files. */
extern char *DAT_0064e1f8; /* Game.GenFlags (0x120) */
extern int DAT_0064e510;
extern int DAT_0064e498;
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

/* The two controllers' processed state (PS2: jpad) and the game's pad state for them. */
// GLOBAL: BIONICLE 0x651e20
NUPAD *jpad[2];
// GLOBAL: BIONICLE 0x651da0
gamepad_s GamePad[2];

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
