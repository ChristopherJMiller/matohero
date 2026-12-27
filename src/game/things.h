#ifndef THINGS_H
#define THINGS_H

extern "C" {
#include "nutypes.h"
#include "nupad.h"
#include <string.h>
}

/* game/things.cpp (PS2: Bionicle.ps2/things.cpp): the game's list of "things" (managers,
 * cameras, the front end...), each a class with a vtable. The PC vtable has the destructor
 * first and a slot at 0x30 the PS2 prototype's list doesn't show. */

struct pipwindow_s;
struct leveldata_s;

enum thingtype {
    TT_THING = 0,
    TT_SUPPORT = 1,
    TT_BASECAM = 2,
    TT_DBUGCAM1 = 3,
    TT_DBUGCAM2 = 4,
    TT_CUTSCENEMANAGER = 5,
    TT_PARTICLETHING = 6,
    TT_FPSPLAYER = 7,
    TT_SCENEMANAGER = 8,
    TT_CHARACTERMANAGER = 9,
    TT_TARGETMANAGER = 10,
    TT_WEAPONMANAGER = 11,
    TT_LEVELMANAGER = 12,
    TT_EFFECTSMANAGER = 13,
    TT_HUB = 14,
    TT_FRONTEND = 15,
    TT_HELP = 16,
    TT_GAMEMANAGER = 17,
    TT_DOWNLOADMANAGER = 18,
    TT_SOUNDMANAGER = 19,
    TT_RADARMANAGER = 20,
    TT_GAMECAMERA = 21,
    TT_JIGGYMANAGER = 22,
    TT_PICKUPMANAGER = 23,
    TT_GAMEAI = 24,
    TT_CREDITS = 25
};

struct gamepad_s;

/* The level buffer's bump pointer (a stub global, gamesys.h's type). */
extern VARIPTR *DAT_0064ecd0;

// VTABLE: BIONICLE 0x5c7498
struct Thing {
    /* 0x00 vtable */
    /* 0x04 */ thingtype Type;

    /* Things come out of the level's buffer (16-byte aligned), zeroed when clear is set;
     * the deletes are empty. */
    static void *operator new(size_t size, int clear) {
        void *mem;

        mem = (void *)((DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        DAT_0064ecd0->intaddr += size;
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        if (clear != 0) {
            memset(mem, 0, size);
        }
        return mem;
    }
    static void operator delete(void *mem) {
    }
    static void operator delete(void *mem, int clear) {
    }

    /* Inline and empty, as the PC's base vtable is (0x5c7498: slots at the exe-wide empty
     * functions, the destructor at 0x4029a0): a derived constructor or destructor inlines
     * the base's vptr store. */
    // SYNTHETIC: BIONICLE 0x402980 SYMBOL
    // ??1Thing@@UAE@XZ

    virtual ~Thing() {
    }
    virtual void LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    }
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    }
    virtual void ExitLevel(leveldata_s *Lev, int Completed) {
    }
    virtual int RemoveDependancies(int DepType, bh_intptr_t Id) {
        return 1;
    }
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad) {
    }
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    }
    virtual void ProcessOnlyWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    }
    virtual void ProcessLateEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    }
    virtual void Render(int Param) {
    }
    virtual void PostFxRender(int Param) {
    }
    virtual void PostRender(int Param) {
    }
    virtual void Slot30() {
    }
    virtual void ResetGame() {
    }
    virtual void Reset() {
    }
    virtual void Effects() {
    }
    virtual void Display() {
    }
};

void RemoveTemporaryThings();
void LoadLevelDataThings(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
void EnterLevelThings(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
void ExitLevelThings(leveldata_s *Lev, int Completed);
void ResetGameThings();
int RemoveDependanciesThings(int DepType, bh_intptr_t Id);
void ProcessThings(gamepad_s *GamePad, NUPAD **Pad, int Paused);
void RenderThings(pipwindow_s *PipWindow);
void RenderThingsPostFx(pipwindow_s *PipWindow);
void PostRenderThings(pipwindow_s *PipWindow);
void DisplayThings();
void ResetThings();
void EffectsThings();

#endif
