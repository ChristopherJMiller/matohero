#ifndef PICKUP_H
#define PICKUP_H

#include "things.h"
#include "shootable.h"
#include "gamesys.h"
#include "DynoSDK/VuVec.h"
extern "C" {
#include "numemblk.h"
}

/* game/pickup.cpp (PS2: Bionicle.ps2/pickup.cpp): the pickups (masks, Lego pieces, health).
 * Names and offsets are the PS2's (the PC's Thing has the vtable first, as the PS2's does
 * in this dump, so they agree); only what pickup.cpp touches is spelled out. */

struct RigidBody;
struct chardef_s;
struct charinst_s;
typedef charinst_s CHARINST;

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

/* One dynamic Lego block flying about (PS2: DynLegoBlock, 0x90 bytes; a CSListLink). */
struct DynLegoBlock {
    /* 0x00 */ DynLegoBlock *next;
    /* 0x04 */ DynLegoBlock *prev;
    /* 0x08 */ NUHSPECIAL *Obj;
    /* 0x0c */ NUMTL *ForceMtl;
    /* 0x10 */ VuMtx Mtx;
    /* 0x50 */ VuVec Velocity;
    /* 0x60 */ float Radius;
    /* 0x64 */ CHARINST *CharInst;
    /* 0x68 */ float Time;
    /* 0x6c */ float CanPickupTime;
    /* 0x70 */ float NextCollisionTime;
    /* 0x74 */ float AutoPickupTime;
    /* 0x78 */ int Type;
    /* 0x7c */ int Unique;
    /* 0x80 */ unsigned int bigPiece : 1;
    unsigned int CanBePicked : 1;
    unsigned int UniqueIndx : 3;
    unsigned int Sleeping : 1;
    unsigned int BounceIndx : 2;
    /* 0x81:0 */ unsigned int FirstFrame : 1;
    char pad_084[0x90 - 0x84];

    static NUMEMBLK *memblk;
};

/* A Lego piece flying to the HUD counter. */
struct LegoPickupScreen {
    /* 0x00 */ VuMtx Mtx;
    /* 0x40 */ VuVec Vel;
    /* 0x50 */ NUHSPECIAL *Obj;
    /* 0x54 */ NUMTL *ForceMtl;
    /* 0x58 */ float VelSeekScale;
    /* 0x5c */ float Scale;
    /* 0x60 */ float InitScaleVal;
    /* 0x64 */ float ActiveTimer;
    /* 0x68 */ int Active;
    /* 0x6c */ int Type;
    /* 0x70 */ int CounterType;
    /* 0x74 */ int Indx;
    /* 0x78 */ int Locked;
    /* 0x7c */ int Unique;

    void Init(VuMtx *_Mtx, VuVec *_Vel, NUHSPECIAL *_Obj, NUMTL *_ForceMtl, int _Type, int _CounterType, int _Indx, int Unique);
};

struct DYNAMICPICKUPINIT {
    /* 0x00 */ VuMtx *Mtx;
    /* 0x04 */ VuVec *BaseImpulse;
    /* 0x08 */ float Radius;
    /* 0x0c */ float RadiusYScale;
    /* 0x10 */ float ImpScaleXZMin;
    /* 0x14 */ float ImpScaleXZMax;
    /* 0x18 */ float ImpScaleYMin;
    /* 0x1c */ float ImpScaleYMax;
    /* 0x20 */ float MaxSpin;
    /* 0x24 */ float BaseTime;
    /* 0x28 */ int InstantCollect;
    /* 0x2c */ int NumRandomLego;
    /* 0x30 */ int NumColLego[3];
    /* 0x3c */ int NumZamorSpheres[3];
    /* 0x48 */ int NumHealth;
    /* 0x4c */ int NumGoldHealth;
    /* 0x50 */ int MaskType;
    /* 0x54 */ int CanisterType;
    /* 0x58 */ int Unique;
};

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

    /* The PC's array destructor calls 0x48ce10, which holds only padding (int3). */
    ~DynDebris() {
    }
    void Render();
    void Init(DYNDEBRISINIT *Init);
    void Remove();
};

struct PickupManager : Thing {
    char pad_008[0xc - 0x8];
    /* 0x00c */ int FlashCounter;
    /* 0x010 */ int UniqueIndxCounter;
    char pad_014[0x20 - 0x14];
    /* 0x020 */ VuMtx PickupAngDeltaMtx[4][4];
    char pad_420[0x460 - 0x420];
    /* 0x460 */ VuMtx LegoStaticDrawMtx[5];
    char pad_5a0[0x718 - 0x5a0];
    /* 0x718 */ CHARINST *MaskCharInst[7];
    char pad_734[0x740 - 0x734];
    /* 0x740 */ int PickupBossMask;
    /* 0x744 */ LEGOSTATIC *StaticPickups;
    char pad_748[0x754 - 0x748];
    /* 0x754 */ int NumStatic;
    char pad_758[0x760 - 0x758];
    /* 0x760 */ DynDebris DynDebrisBits[16];
    /* 0xe60 */ DynLegoBlock *DynamicHead;
    /* 0xe64 */ DynLegoBlock *DynamicTail;
    /* 0xe68 */ int DynamicCount;
    char pad_e6c[4];
    /* 0xe70 */ LegoPickupScreen LegoPick2d[32];
    char pad_1e70[0x1e80 - 0x1e70];

    ~PickupManager();
    virtual void Reset();
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void Find(VARIPTR *Buffer, VARIPTR *BufferEnd);
    int AnyCounterActive(int Type, int Indx);
    LegoPickupScreen *FindLegoPickupScreen();
    void ForceFreeDynLego();
    void DestroyDynLegoBlock(DynLegoBlock *p);
    void PickBlock(DynLegoBlock *LegoBlock);
    void CalcFaceMtx(VuMtx *DestMtx, VuMtx *SourceMtx, int ScaleIt);
    void AddLegoCount(VuMtx *Mtx, VuVec *Vel, NUHSPECIAL *Obj, NUMTL *ForceMtl, int Type, int Unique);
    void GenerateDynamicEllipseCheckStack();
    int GenerateDynamicElipseOnStack(DYNAMICPICKUPINIT *InitData, int InstantCollect);
    int GenerateDynamicEllipseEmitBitsWithLimit(DYNAMICPICKUPINIT *InitData, int InstantCollect, int EmitLimit);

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
