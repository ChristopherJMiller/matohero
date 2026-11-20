#include "things.h"
#include "gamesys.h"

extern "C" {
#include "nutimebar.h"
#include <stdio.h>
}

extern int DAT_0064e498;
extern char *thingNames[];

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
int RemoveDependanciesThings(int DepType, int Id) {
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
    if (DAT_0064e498 != 0) {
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

    if (*(Thing **)((char *)PipWindow + 0x18) != NULL) {
        (*(Thing **)((char *)PipWindow + 0x18))->Render(*(int *)((char *)PipWindow + 0x14));
        return;
    }

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            // STRING: BIONICLE 0x5d8be0
            TIMEBAR_BEGIN(1, "Rnd")
            Things[i]->Render(*(int *)((char *)PipWindow + 0x14));
            TIMEBAR_END(1)
        }
    }
}

// FUNCTION: BIONICLE 0x4ad3c0
void RenderThingsPostFx(pipwindow_s *PipWindow) {
    int i;

    if (*(Thing **)((char *)PipWindow + 0x18) != NULL) {
        (*(Thing **)((char *)PipWindow + 0x18))->PostFxRender(*(int *)((char *)PipWindow + 0x14));
        return;
    }

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            Things[i]->PostFxRender(*(int *)((char *)PipWindow + 0x14));
        }
    }
}

// FUNCTION: BIONICLE 0x4ad410
void PostRenderThings(pipwindow_s *PipWindow) {
    int i;

    if (*(Thing **)((char *)PipWindow + 0x18) != NULL) {
        (*(Thing **)((char *)PipWindow + 0x18))->PostRender(*(int *)((char *)PipWindow + 0x14));
        return;
    }

    for (i = 0; i < NumThings; i++) {
        if (Things[i] != NULL) {
            TIMEBAR_BEGIN(1, "Rnd")
            Things[i]->PostRender(*(int *)((char *)PipWindow + 0x14));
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
