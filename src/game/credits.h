#ifndef CREDITS_H
#define CREDITS_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
}
#include "DynoSDK/VuVec.h"
#include "things.h"

struct gamepad_s;

/* game/credits.cpp (PS2: Bionicle.ps2/credits.cpp; PC 0x41d370-0x41d750): the scrolling
 * credits. The PC's pointer to the one instance is DAT_00648c40 (an int placeholder in the
 * other game files). The deletes are empty, so the scalar deleting destructor has no flag. */
// VTABLE: BIONICLE 0x5c92b8
struct Credits : Thing {
    /* 0x08 */ int MAX_CREDITS;
    /* 0x0c */ float m_TimePassed;
    /* 0x10 */ float m_ScrollSpeed;
    /* 0x14 */ float m_ScrollLength;
    /* 0x18 */ float m_ScrollOffset;
    /* 0x1c */ float m_CamDist;
    /* 0x20 */ int m_FadingOut;
    char pad_024[0x30 - 0x24];
    /* 0x30 */ VuVec CursorPosition;
    /* 0x40 */ VuMtx CameraMtx;
    /* 0x80 */ int CamRotate;
    /* 0x84 */ int *m_CreditStyle;
    /* 0x88 */ NUWCHAR **m_CreditText;
    /* 0x8c */ int m_CreditCount;

    static void operator delete(void *mem) {
    }
    /* Thing::operator new(size, clear)'s placement delete: declaring only the one above would
     * hide Thing's, and AddLevelExtraThing would lose the EH states around `new Credits`. */
    static void operator delete(void *mem, int clear) {
    }

    Credits(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~Credits();
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Reset();
};

typedef char chk_Credits_Fading[BH_LAYOUT32((int)&((Credits *)0)->m_FadingOut == 0x20) ? 1 : -1];
typedef char chk_Credits_Cursor[BH_LAYOUT32((int)&((Credits *)0)->CursorPosition == 0x30) ? 1 : -1];
typedef char chk_Credits_Mtx[BH_LAYOUT32((int)&((Credits *)0)->CameraMtx == 0x40) ? 1 : -1];
typedef char chk_Credits_Rot[BH_LAYOUT32((int)&((Credits *)0)->CamRotate == 0x80) ? 1 : -1];
typedef char chk_Credits_Count[BH_LAYOUT32((int)&((Credits *)0)->m_CreditCount == 0x8c) ? 1 : -1];
typedef char chk_Credits_Size[BH_LAYOUT32(sizeof(Credits) == 0x90) ? 1 : -1];

#endif
