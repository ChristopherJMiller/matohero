#include "things.h"
#include "gamesys.h"
#include "gamemgr.h"
#include "jiggy.h"
#include "soundmgr.h"
#include "download.h"
#include "cutscn.h"
#include "effectsmgr.h"
#include "gameai.h"
#include "scenemgr.h"
#include "frontend.h"
#include "creaturemgr.h"
#include "target.h"
#include "WeaponManager.h"
#include "creature.h"
#include "pickup.h"
#include "help.h"
#include "camera.h"
#include "debug.h"
#include "credits.h"
#include "main.h" /* pipwindow_s, for its named fields (docs/64bit.md 3.2) */

extern "C" {
#include "nutimebar.h"
#include "edtools/edui.h"
#include "folded.h"
#include <stdio.h>
}

extern char *thingNames[];
extern NUFNT *DAT_006524ec;
extern EDUIATTR DAT_006052ec;
extern int DAT_006052e8;
extern int TimeBarMode;

/* game/things.cpp (PS2: Bionicle.ps2/things.cpp): the list of things. The first
 * NumOnceOnlyThings are made once at start-up; the rest per level. */

// GLOBAL: BIONICLE 0x69b198
static Thing *Things[75];
// GLOBAL: BIONICLE 0x69b2c4
static int NumOnceOnlyThings;
// GLOBAL: BIONICLE 0x69b2c8
static int NumThings;
// GLOBAL: BIONICLE 0x69b190
static int AddThingAfterCount;
// GLOBAL: BIONICLE 0x69b2cc
int tbThings;
// GLOBAL: BIONICLE 0x69b2d0
int tbThingIx;

/* The sizes AddOnceOnlyThings, AddLevelExtraThing and AddLevelOnlyThings allocate. */
typedef char check_size_SoundManager[BH_LAYOUT32(sizeof(SoundManager) == 0x1d0) ? 1 : -1];
typedef char check_size_DownloadManager[BH_LAYOUT32(sizeof(DownloadManager) == 0x4100) ? 1 : -1];
typedef char check_size_CutSceneManager[BH_LAYOUT32(sizeof(CutSceneManager) == 0x10c0) ? 1 : -1];
typedef char check_size_EffectsManager[BH_LAYOUT32(sizeof(EffectsManager) == 0x1cf0) ? 1 : -1];
typedef char check_size_SceneManager[BH_LAYOUT32(sizeof(SceneManager) == 0x28) ? 1 : -1];
typedef char check_size_CreatureManager[BH_LAYOUT32(sizeof(CreatureManager) == 0x23a8) ? 1 : -1];
typedef char check_size_TargetManager[BH_LAYOUT32(sizeof(TargetManager) == 0x6a0) ? 1 : -1];
typedef char check_size_WeaponManager[BH_LAYOUT32(sizeof(WeaponManager) == 0x93b0) ? 1 : -1];
typedef char check_size_FPSPlayer[BH_LAYOUT32(sizeof(FPSPlayer) == 0x1fc0) ? 1 : -1];
typedef char check_size_LevelManager[BH_LAYOUT32(sizeof(LevelManager) == 0x2200) ? 1 : -1];
typedef char check_size_PickupManager[BH_LAYOUT32(sizeof(PickupManager) == 0x1e80) ? 1 : -1];
typedef char check_size_Help[BH_LAYOUT32(sizeof(Help) == 0x220) ? 1 : -1];
typedef char check_size_RadarManager[BH_LAYOUT32(sizeof(RadarManager) == 0x1c4) ? 1 : -1];
typedef char check_size_Camera[BH_LAYOUT32(sizeof(Camera) == 0x1f0) ? 1 : -1];
typedef char check_size_FrontEnd[BH_LAYOUT32(sizeof(FrontEnd) == 0x4060) ? 1 : -1];
typedef char check_size_DbugCamera2[BH_LAYOUT32(sizeof(DbugCamera2) == 0xa4) ? 1 : -1];

extern char *DAT_006509e8; /* the level's data (leveldata_s) */
int NuStrICmp(char *a, char *b);

/* Inlined where the original calls it (the PS2's AddThing): the thing goes in the list,
 * and the ones it asked to follow it (AddThingAfterThis) are skipped over. */
static __forceinline void AddThing(Thing *Summit) {
    if (Summit != NULL && NumThings < 75) {
        Things[NumThings] = Summit;
        NumThings++;
    }
    NumThings += AddThingAfterCount;
    AddThingAfterCount = 0;
}

// FUNCTION: BIONICLE 0x4ac0f0
void AddOnceOnlyThings(VARIPTR *Pntr, VARIPTR *End) {
    NumThings = 0;
    AddThingAfterCount = 0;
    // STRING: BIONICLE 0x5d8b00
    Game.MemWatchStart("TimingBars");
    tbThings = NuTimeBarCreateSet(NULL);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d8aec
    Game.MemWatchStart("Game Manager Code");
    AddThing(new (1) GameManager(Pntr, End));
    Game.MemWatchStop();
    if (Game.GenFlags[0x2a] == 0) {
        // STRING: BIONICLE 0x5d8ad8
        Game.MemWatchStart("Jiggy Manager Code");
        AddThing(new (1) JiggyManager(Pntr, End));
        Game.MemWatchStop();
    }
    if (Game.AudioOff == 0) {
        // STRING: BIONICLE 0x5d8ac4
        Game.MemWatchStart("Sound Manager Code");
        AddThing(new (1) SoundManager());
        Game.MemWatchStop();
    }
    // STRING: BIONICLE 0x5d8aac
    Game.MemWatchStart("Download Manager Code");
    AddThing(new (1) DownloadManager(Pntr, End));
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d8a94
    Game.MemWatchStart("Cutscene Manager Code");
    AddThing(new (1) CutSceneManager(Pntr, End));
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d8a7c
    Game.MemWatchStart("Effects Manager Code");
    AddThing(new (1) EffectsManager());
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d8a6c
    Game.MemWatchStart("game AI code");
    AddThing(new (1) GameAI());
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d8a5c
    Game.MemWatchStart("Scene Manager");
    AddThing(new (1) SceneManager());
    Game.MemWatchStop();
    NumOnceOnlyThings = NumThings;
}

// FUNCTION: BIONICLE 0x4ac680
void AddLevelExtraThing(leveldata_s *LevData, char *Name, int Param, VARIPTR *Pntr, VARIPTR *End) {
    // STRING: BIONICLE 0x5d8bb0
    if (NuStrICmp("HubCode", Name) == 0) {
    }
    // STRING: BIONICLE 0x5d8ba0
    if (NuStrICmp("FrontEndCode", Name) == 0) {
        Game.MemWatchStart(Name);
        AddThing(new (1) FrontEnd(LevData, Param, Pntr, End));
        Game.MemWatchStop();
    }
    // STRING: BIONICLE 0x5d8b94
    if (NuStrICmp("Standard", Name) == 0) {
        // STRING: BIONICLE 0x5d8b7c
        Game.MemWatchStart("Creature Manager Code");
        AddThing(new (1) CreatureManager());
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5d8b6c
        Game.MemWatchStart("Target manager");
        AddThing(new (1) TargetManager(Pntr, End));
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5d8b5c
        Game.MemWatchStart("Weapon Manager");
        AddThing(new (1) WeaponManager(Pntr, End));
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5d8b50
        Game.MemWatchStart("FPS Player");
        AddThing((Thing *)new (1) FPSPlayer(Pntr, End));
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5d8b40
        Game.MemWatchStart("Level Manager");
        AddThing(new (1) LevelManager(Pntr, End));
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5d8b30
        Game.MemWatchStart("Pickup Manager");
        AddThing(new (1) PickupManager(Pntr, End));
        Game.MemWatchStop();
        Game.MemWatchStart(Name);
        AddThing(new (1) Help(LevData, Param, Pntr, End));
        Game.MemWatchStop();
        if (Game.GenFlags[0xa6] == 0) {
            // STRING: BIONICLE 0x5d8b24
            Game.MemWatchStart("Radar mgr");
            AddThing(new (1) RadarManager(Pntr, End));
            Game.MemWatchStop();
        }
    }
    // STRING: BIONICLE 0x5d8b1c
    if (NuStrICmp("Camera", Name) == 0) {
        // STRING: BIONICLE 0x5d8b0c
        Game.MemWatchStart("FPS Game cam");
        AddThing(new (1) Camera(NULL, NULL));
        Game.MemWatchStop();
    }
    if (NuStrICmp("Credits", Name) == 0) {
        Game.MemWatchStart("Credits");
        AddThing(new (1) Credits(Pntr, End));
        Game.MemWatchStop();
    }
}

// FUNCTION: BIONICLE 0x4ace50
void AddLevelOnlyThings(VARIPTR *Pntr, VARIPTR *End) {
    leveldata_s *Lev = (leveldata_s *)DAT_006509e8;
    int i;

    for (i = 0; i < Lev->NumLevelExtraThings; i++) {
        AddLevelExtraThing(Lev, Lev->LevelExtraThingNames[i], Lev->LevelExtraThingParams[i], Pntr, End);
    }
    if (GameDebug.Enabled != 0) {
        // STRING: BIONICLE 0x5d8bb8
        Game.MemWatchStart("Deb cam2");
        AddThing(new (1) DbugCamera2());
        Game.MemWatchStop();
    }
}

// FUNCTION: BIONICLE 0x4acf70
void RemoveTemporaryThings() {
    int i;

    for (i = NumThings - 1; i >= NumOnceOnlyThings; i--) {
        if (Things[i] != NULL) {
            delete Things[i];
        }
        Things[i] = NULL;
    }
    NumThings = NumOnceOnlyThings;
}

// FUNCTION: BIONICLE 0x4acfb0
void LoadLevelDataThings(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    int i;
    char text[128];

    for (i = 0; i < NumThings; i++) {
        // STRING: BIONICLE 0x5d8bc4
        sprintf(text, "LD %s", thingNames[Things[i]->Type]);
        Game.MemWatchStart(text);
        Things[i]->LoadLevelData(Lev, Pntr, End);
        Game.MemWatchStop();
    }
}

// FUNCTION: BIONICLE 0x4ad060
void EnterLevelThings(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    int i;

    // STRING: BIONICLE 0x5d8bcc
    Game.MemWatchStart("BeginLevel");
    for (i = 0; i < NumThings; i++) {
        Things[i]->BeginLevel(Lev, Pntr, End);
    }
    Game.MemWatchStop();
}

// FUNCTION: BIONICLE 0x4ad0c0
void ExitLevelThings(leveldata_s *Lev, int Completed) {
    int i;

    for (i = 0; i < NumThings; i++) {
        Things[i]->ExitLevel(Lev, Completed);
    }
}

// FUNCTION: BIONICLE 0x4ad100
void ResetGameThings() {
    int i;

    for (i = 0; i < NumThings; i++) {
        Things[i]->ResetGame();
    }
}

// FUNCTION: BIONICLE 0x4ad130
int RemoveDependanciesThings(int DepType, bh_intptr_t Id) {
    int Success;
    int i;

    Success = 1;
    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            Success &= Things[i]->RemoveDependancies(DepType, Id);
        }
    }
    return Success;
}

#define TIMEBAR_BEGIN(slot, name) \
    if (i == tbThingIx) { \
        _NuTimeBarSlotBegin(tbThings, slot, name); \
    }
#define TIMEBAR_END(slot) \
    if (i == tbThingIx) { \
        _NuTimeBarSlotEnd(tbThings, slot); \
    }

// FUNCTION: BIONICLE 0x4ad180
void ProcessThings(gamepad_s *GamePad, NUPAD **Pad, int Paused) {
    int i;

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            // STRING: BIONICLE 0x5d8bd8
            TIMEBAR_BEGIN(0, "PROC")
            Things[i]->ProcessEvenWhenPaused(GamePad, Pad);
            TIMEBAR_END(0)
        }
    }
    if (Game.Field3c0 != 0) {
        for (i = 0; i < NumThings; i++) {
            if (Things[i] != NULL) {
                TIMEBAR_BEGIN(0, "PROC")
                Things[i]->ProcessOnlyWhenPaused(GamePad, Pad);
                TIMEBAR_END(0)
            }
        }
    } else {
        for (i = 0; i < NumThings; i++) {
            if (Things[i] != NULL) {
                TIMEBAR_BEGIN(0, "PROC")
                Things[i]->Process(GamePad, Pad);
                TIMEBAR_END(0)
            }
        }
    }
    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            TIMEBAR_BEGIN(0, "PROC")
            Things[i]->ProcessLateEvenWhenPaused(GamePad, Pad);
            TIMEBAR_END(0)
        }
    }
}

// FUNCTION: BIONICLE 0x4ad330
void RenderThings(pipwindow_s *PipWindow) {
    int i;

    if (PipWindow->SpecificThing != NULL) {
        ((Thing *)PipWindow->SpecificThing)->Render(PipWindow->Flags);
        return;
    }

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            // STRING: BIONICLE 0x5d8be0
            TIMEBAR_BEGIN(1, "Rnd")
            Things[i]->Render(PipWindow->Flags);
            TIMEBAR_END(1)
        }
    }
}

// FUNCTION: BIONICLE 0x4ad3c0
void RenderThingsPostFx(pipwindow_s *PipWindow) {
    int i;

    if (PipWindow->SpecificThing != NULL) {
        ((Thing *)PipWindow->SpecificThing)->PostFxRender(PipWindow->Flags);
        return;
    }

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            Things[i]->PostFxRender(PipWindow->Flags);
        }
    }
}

// FUNCTION: BIONICLE 0x4ad410
void PostRenderThings(pipwindow_s *PipWindow) {
    int i;

    if (PipWindow->SpecificThing != NULL) {
        ((Thing *)PipWindow->SpecificThing)->PostRender(PipWindow->Flags);
        return;
    }

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            TIMEBAR_BEGIN(1, "Rnd")
            Things[i]->PostRender(PipWindow->Flags);
            TIMEBAR_END(1)
        }
    }
}

// FUNCTION: BIONICLE 0x4ad4a0
void DisplayThings() {
    int i;

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            // STRING: BIONICLE 0x5d8be4
            TIMEBAR_BEGIN(3, "Dis")
            Things[i]->Display();
            TIMEBAR_END(3)
        }
    }
}

// FUNCTION: BIONICLE 0x4ad510
void ResetThings() {
    int i;

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            // STRING: BIONICLE 0x5d8be8
            TIMEBAR_BEGIN(4, "Res")
            Things[i]->Reset();
            TIMEBAR_END(4)
        }
    }
}

// FUNCTION: BIONICLE 0x4ad580
void EffectsThings() {
    int i;

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            // STRING: BIONICLE 0x5d8bec
            TIMEBAR_BEGIN(5, "Fx")
            Things[i]->Effects();
            TIMEBAR_END(5)
        }
    }
}

/* The editor's timings menu: picks the thing the time bar shows (tbThingIx; the first two
 * items turn the bar off, or show the system's). */
// GLOBAL: BIONICLE 0x69b2d4
static EDUIMENU *edTimingMenu;

// FUNCTION: BIONICLE 0x4ad5f0
static void cbEdTrackCancel(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(menu);
    edTimingMenu = NULL;
}

// FUNCTION: BIONICLE 0x4ad610
static void cbEdTimingSelect(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    TimeBarMode = (int)item->uval;
    tbThingIx = (int)(item->uval - 2);
    eduiMenuDestroy(menu);
    edTimingMenu = NULL;
}

// FUNCTION: BIONICLE 0x4ad650
static void edTimingInit() {
    TimeBarMode = 0;
}

// FUNCTION: BIONICLE 0x4ad660
static void edTimingEnter() {
    int i;

    // STRING: BIONICLE 0x5d88c8
    edTimingMenu = eduiMenuCreate(30, 30, 180, 250, DAT_006524ec, cbEdTrackCancel, "Timings");
    if (edTimingMenu != NULL) {
        eduiMenuAddItem(edTimingMenu, eduiItemSelCreate(0, &DAT_006052ec, 0, 1, cbEdTimingSelect, "Off"));
        // STRING: BIONICLE 0x5d8bf0
        eduiMenuAddItem(edTimingMenu, eduiItemSelCreate(1, &DAT_006052ec, 0, 1, cbEdTimingSelect, "System"));
        for (i = 0; i < NumThings; i++) {
            eduiMenuAddItem(edTimingMenu,
                            eduiItemSelCreate(i + 2, &DAT_006052ec, 0, 1, cbEdTimingSelect, thingNames[Things[i]->Type]));
        }
    }
}

// FUNCTION: BIONICLE 0x4ad740
static int edTimingProc(float frametime, NUPAD *ctlpad) {
    ((void (*)(NUFNT *))NuEmptyFolded)(DAT_006524ec);
    ((void (*)(int, int))NuEmptyFolded)(DAT_006052e8, DAT_006052e8);
    eduiMenuProcess(edTimingMenu, frametime, ctlpad);
    return edTimingMenu != NULL ? 0 : 2;
}

// FUNCTION: BIONICLE 0x4ad790
static void edTimingRender() {
    eduiMenuRender(edTimingMenu);
}

// GLOBAL: BIONICLE 0x607828
EDREG edTimingDesc = {NULL, NULL, "Timings", edTimingInit, NULL, edTimingEnter, NULL, NULL, NULL, NULL, 0x656d6974, edTimingProc, edTimingRender, 0};
