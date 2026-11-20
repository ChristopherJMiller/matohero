#ifndef PICKUP_H
#define PICKUP_H

#include "things.h"
#include "gamesys.h"
#include "DynoSDK/VuVec.h"

/* game/pickup.cpp (PS2: Bionicle.ps2/pickup.cpp): the pickups (masks, Lego pieces, health).
 * Names and offsets are the PS2's (the PC's Thing has the vtable first, as the PS2's does
 * in this dump, so they agree); only what pickup.cpp touches is spelled out. */

struct RigidBody;
struct chardef_s;
struct charinst_s;
typedef charinst_s CHARINST;

enum parenttype {
    PARENT_NULL = 0,
    PARENT_SHOOTABLE = 1,
    PARENT_SHOOTABLEINIT = 2,
    PARENT_PUZZLESEGMENT = 3,
    PARENT_PUZZLE = 4,
    PARENT_PLAYER = 5,
    PARENT_CREATURE = 6,
    PARENT_CONTEXTMOVE = 7
};

/* What owns a thing (shared with the shootables and puzzles; the pointer's type depends on
 * Type). */
struct ParentData {
    parenttype Type;
    void *Pntr;
};

/* One static pickup of the level. */
struct legostatic_s {
    /* 0x00 */ VuVec Pos;
    /* 0x10 */ VuMtx *BaseDrawMtx;
    /* 0x14 */ VuMtx *HaloDrawMtx;
    /* 0x18 */ NUHSPECIAL *Obj;
    /* 0x1c */ NUMTL *ForceMtl;
    /* 0x20 */ unsigned char ActiveState;
    /* 0x21 */ unsigned char Type;
    /* 0x22 */ unsigned char PickRadIndx;
    /* 0x23 */ unsigned char BeenCollected;
    /* 0x24 */ signed char UnlockId;
    /* 0x25 */ unsigned char BounceIndx;
    /* 0x26 */ unsigned char Hidden;
    /* 0x27 */ unsigned char MtxIndx;
    /* 0x28 */ void *RegenPuzzle;
    /* 0x2c */ float RespawnTime;
    /* 0x30 */ float BasePosY;
    char pad_034[0x40 - 0x34];
};
typedef legostatic_s LEGOSTATIC;

struct dyndebrisinit_s {
    /* 0x00 */ float Life;
    /* 0x04 */ NUHSPECIAL *Special;
    /* 0x08 */ chardef_s *CharDef;
    /* 0x0c */ NUMTL *Mtl;
    /* 0x10 */ VuVec *Velocity;
    /* 0x14 */ VuVec *BoxSize;
    /* 0x18 */ VuVec *Offset;
    /* 0x1c */ VuMtx *Mtx;
    /* 0x20 */ ParentData Parent;
};
typedef dyndebrisinit_s DYNDEBRISINIT;

/* A bit of debris flying about under the physics engine. */
struct __declspec(align(16)) DynDebris {
    /* 0x00 */ float Life;
    /* 0x04 */ RigidBody *Body;
    char pad_008[0x50 - 0x8]; /* 0x10: RigidBodyData */
    /* 0x50 */ NUMTL *Mtl;
    /* 0x54 */ CHARINST *CharInst;
    /* 0x58 */ NUHSPECIAL *Special;
    /* 0x5c */ VuVec *DrawOffset;
    /* 0x60 */ ParentData Parent;

    void Render();
    void Init(DYNDEBRISINIT *Init);
    void Remove();
};

struct PickupManager : Thing {
    char pad_008[0x718 - 0x8];
    /* 0x718 */ CHARINST *MaskCharInst[7];
    char pad_734[0x740 - 0x734];
    /* 0x740 */ int PickupBossMask;
    /* 0x744 */ LEGOSTATIC *StaticPickups;
    char pad_748[0x754 - 0x748];
    /* 0x754 */ int NumStatic;
    char pad_758[0x760 - 0x758];
    /* 0x760 */ DynDebris DynDebrisBits[16];
    char pad_e60[0x1e80 - 0xe60];

    void InitMask();
    void AddPickupsUnlocked();
    void ProcessMask();
    void RemoveMask();
    DynDebris *FindFreeDynDebris();
    void RemoveMyDynDebris(ParentData *Parent);
    void AddDynDebris(DYNDEBRISINIT *Init);
    void SetStaticPickupHidden(int HiddenId, int Val);
    LEGOSTATIC *GetNextUnlockPickup(int Init);
};

void GetCounterTypeIndx(int Type, int &CounterType, int &Indx);

extern PickupManager *ThePickupManager;

#endif
