#ifndef WEAPONARC_H
#define WEAPONARC_H

#include <string.h>
#include "DynoSDK/VuVec.h"
#include "things.h"

extern "C" {
#include "nutypes.h"
#include "numemblk.h"
}

/* game/WeaponArc.cpp (PC 0x4ad8e0-0x4afea5; PS2: Bionicle.ps2/WeaponArc.cpp): the water
 * weapon's arc. Names and layouts are the PS2's (orig/ps2proto/stdump/types.h), with the PC's
 * smaller Thing (the vtable pointer and the type; the arcs start at 0x10 for their 16-byte
 * aligned vectors). */

struct TargetInfo;
struct bulletdef_s;
struct gamepad_s;
struct WaterWeaponArc;

/* A target the arc has hit, in the arc's list (PS2: ArcTarget, 0x10 bytes; a CSListLink). */
struct ArcTarget {
    /* 0x0 */ ArcTarget *next;
    /* 0x4 */ ArcTarget *prev;
    /* 0x8 */ TargetInfo *target;
    /* 0xc */ float range;

    static NUMEMBLK *memblk;
};

/* PS2: ArcTargetList, a CSListHeader<ArcTarget> (0xc bytes). */
struct ArcTargetList {
    /* 0x0 */ ArcTarget *head;
    /* 0x4 */ ArcTarget *tail;
    /* 0x8 */ int m_count;

    ArcTargetList() {
        if (this != NULL) {
            head = NULL;
            tail = NULL;
            m_count = 0;
        }
    }
    void FreeAll();
    void FreeAllInline();
};

/* The same loop, inlined (the original's callers inline it in Flush and call it elsewhere). */
inline void ArcTargetList::FreeAllInline() {
    ArcTarget *link;
    ArcTarget *prev;

    link = head;
    while (link != NULL) {
        prev = link;
        link = link->next;
        NuMemBlkFree(ArcTarget::memblk, prev);
    }
    m_count = 0;
    head = NULL;
    tail = NULL;
}

/* One jet of water between two points (PS2: WaterArc, 0x390). */
struct WaterArc {
    /* 0x000 */ VuVec m_Source;
    /* 0x010 */ VuVec m_Target;
    /* 0x020 */ TargetInfo *m_TargetArray[3];
    /* 0x030 */ VuVec m_ReferencePoints[25];
    /* 0x1c0 */ VuVec m_VisiblePoints[25];
    /* 0x350 */ char m_ReferenceCount;
    /* 0x351 */ char m_VisibleCount;
    /* 0x352 */ char m_TargetCount;
    /* 0x353 */ char m_NewArc;
    /* 0x354 */ float m_Timeout;
    /* 0x358 */ float m_Timein;
    /* 0x35c */ float m_PointSpacing;
    /* 0x360 */ float m_DamageTime;
    /* 0x364 */ float m_BackEdge;
    /* 0x368 */ float m_FrontEdge;
    /* 0x36c */ float m_Speed;
    /* 0x370 */ float m_Spacing;
    /* 0x374 */ short m_Locked;
    /* 0x376 */ short m_Decaying;
    /* 0x378 */ bulletdef_s *m_Bullet;
    /* 0x37c */ TargetInfo *m_Owner;
    /* 0x380 */ WaterWeaponArc *m_Parent;
    /* 0x384 */ ArcTargetList m_TargetList;

    WaterArc() {
        Flush();
    }
    void Flush() {
        m_Timeout = 0.0f;
        m_Locked = 0;
        m_Decaying = 0;
        m_Owner = NULL;
        m_DamageTime = 0.0f;
        m_TargetList.FreeAllInline();
    }
    void Init(VuVec &src, VuVec &trg);
    int SetArcPos(VuVec &src, VuVec &trg);
    int FindTargets();
    int Process();
    void Render();
    int RemoveDependancies(int DepType, int Id);
};

extern VARIPTR *DAT_0064ecd0;

// VTABLE: BIONICLE 0x5d8c20
struct WaterWeaponArc : Thing {
    /* 0x0010 */ WaterArc m_Arc[8];
    /* 0x1c90 */ int m_SineAngle;
    /* 0x1c94 */ float m_SineWobble[25];
    /* 0x1cf8 */ float m_JointMoveSpeed[25];
    /* 0x1d5c */ bulletdef_s *m_BulletDef;

    WaterWeaponArc(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~WaterWeaponArc() {
    }
    virtual int RemoveDependancies(int DepType, int Id);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual int IsPointCloseToArc(VuVec &rVec, float fRange) {
        return 0;
    }
    virtual int Slot18() {
        return 0;
    }
    virtual void Render();
    void Trigger(VuVec &rSource, VuVec &rDir, bulletdef_s *bullet, TargetInfo *Owner);

    /* Taken from the level's buffer, 16-byte aligned and cleared. */
    static void *operator new(size_t size) {
        void *mem;

        mem = (void *)((DAT_0064ecd0->intaddr + 0xf) & 0xfffffff0);
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & 0xfffffff0;
        DAT_0064ecd0->intaddr += size;
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & 0xfffffff0;
        memset(mem, 0, size);
        return mem;
    }
    static void operator delete(void *mem) {
    }
};

#endif
