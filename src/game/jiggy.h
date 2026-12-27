#ifndef JIGGY_H
#define JIGGY_H

#include "things.h"
#include "shootable.h"
#include "DynoSDK/VuVec.h"
extern "C" {
#include "nutypes.h"
#include "numtx.h"
#include "nuspecial.h"
}

/* game/jiggy.cpp (PS2: Bionicle.ps2/jiggy.cpp): the wobbling bits of a puzzle segment
 * that is being built (the "jiggy"). Names and layouts are the PS2's (the PC's vtable
 * pointer comes first, as the PS2 dump shows it). */

struct PUZZLESEGMENT;

/* One wobbling bit (an object of the segment's cutscene), 0x90 bytes. */
struct JIGGYBIT {
    /* 0x00 */ VuMtx BaseMtx;
    /* 0x40 */ NUMTX InstMtx;
    /* 0x80 */ NUHSPECIAL *Obj;
    /* 0x84 */ float WobbleTime;
    /* 0x88:0 */ int WobbleAxis : 7;
    /* 0x88:7 */ int Instanced : 1;
    /* 0x8c */ JIGGYBIT *Next;
};

/* One jiggling puzzle segment, 0x24 bytes. */
struct JIGGY {
    /* 0x00 */ bh_intptr_t Id;
    /* 0x04 */ float HopScale;
    /* 0x08 */ float HopAngScale;
    /* 0x0c */ float HowMuch;
    /* 0x10 */ int Frame;
    /* 0x14 */ int NumBits;
    /* 0x18 */ JIGGYBIT *Bit;
    /* 0x1c */ ParentData Parent;
};

// VTABLE: BIONICLE 0x5d2a30
struct JiggyManager : Thing {
    /* 0x08 */ JIGGYBIT *JiggyBits;
    /* 0x0c */ JIGGYBIT *FreeJiggyBits;
    /* 0x10 */ JIGGY *Jiggys;
    /* 0x14 */ int NumJiggys;
    /* 0x18 */ int NumJiggyBits;
    /* 0x1c */ int NumJigglesActive;
    /* 0x20 */ int NumJiggleBitsActive;
    /* 0x24 */ int NumJiggleBitsFree;
    /* 0x28 */ int Frame;
    /* 0x2c */ float MinRequestVal;
    /* 0x30 */ float MaxRequestFail;
    /* 0x34 */ int FreeJiggyBitCount;

    JiggyManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~JiggyManager();
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Flags);
    virtual void Reset();
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void AddJiggy(PUZZLESEGMENT *PuzzleSegment, float HowMuch);
    void RemoveJiggy(PUZZLESEGMENT *PuzzleSegment);
    JIGGY *FindJiggy(bh_intptr_t Id);
    JIGGYBIT *GetFreeBit();
    void FreeBitList(JIGGYBIT **Pntr);
};

typedef char check_jiggy_size[BH_LAYOUT32(sizeof(JiggyManager) == 0x38) ? 1 : -1];

extern JiggyManager *TheJiggyManager;

#endif
