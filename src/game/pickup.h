#ifndef PICKUP_H
#define PICKUP_H

#include "things.h"
#include "shootable.h"
#include "gamesys.h"
#include "DynoSDK/VuVec.h"
extern "C" {
#include "numemblk.h"
#include "nuquat.h"
}

/* game/pickup.cpp (PS2: Bionicle.ps2/pickup.cpp): the pickups (masks, Lego pieces, health).
 * Names and offsets are the PS2's (the PC's Thing has the vtable first, as the PS2's does
 * in this dump, so they agree); only what pickup.cpp touches is spelled out. */

struct RigidBody;
struct RIGIDEXPLOSION;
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
    void Process();
    void Render();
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

/* The user data of a rigid body (PS2: RigidBodyData, 0x40 bytes; only what the pickups set). */
struct __declspec(align(16)) RigidBodyData {
    /* 0x00 */ void *Owner;
    /* 0x04 */ char Type;
    /* 0x05 */ char Damage;
    /* 0x06 */ char DamageType;
    /* 0x07 */ unsigned char Flags;
    /* 0x08 */ char TerrainType;
    char pad_009[0x20 - 0x9];
    /* 0x20 */ VuVec ContactNormal;
    /* 0x30 */ char TerrType;
};

/* A bit of debris flying about under the physics engine. */
struct __declspec(align(16)) DynDebris {
    /* 0x00 */ float Life;
    /* 0x04 */ RigidBody *Body;
    char pad_008[0x10 - 0x8];
    /* 0x10 */ RigidBodyData BodyData;
    /* 0x50 */ NUMTL *Mtl;
    /* 0x54 */ CHARINST *CharInst;
    /* 0x58 */ NUHSPECIAL *Special;
    /* 0x5c */ VuVec *DrawOffset;
    /* 0x60 */ ParentData Parent;

    /* The PC's array constructor calls 0x48b330 (VuVec's, folded) and the destructor 0x48ce10
     * (a tail call to Remove). */
    DynDebris();
    ~DynDebris();
    void Render();
    void Init(DYNDEBRISINIT *Init);
    void Remove();
};

/* The PS2's DynLegoBlockList: head, tail and count of the dynamic blocks. */
struct DynLegoBlockList {
    DynLegoBlock *Head;
    DynLegoBlock *Tail;
    int Count;

    __inline DynLegoBlockList() {
        if (this != NULL) {
            Head = NULL;
            Tail = NULL;
            Count = 0;
        }
    }
};

// VTABLE: BIONICLE 0x5d5100
struct PickupManager : Thing {
    /* 0x008 */ int ConsoleId;
    /* 0x00c */ int FlashCounter;
    /* 0x010 */ int UniqueIndxCounter;
    char pad_014[0x20 - 0x14];
    /* 0x020 */ VuMtx PickupAngDeltaMtx[4][4];
    /* 0x420 */ VuMtx LegoSpinningDrawMtx;
    /* 0x460 */ VuMtx LegoStaticDrawMtx[5];
    /* 0x5a0 */ VuMtx MaskScreenMtx;
    /* 0x5e0 */ NUQUAT MaskScreenQuat;
    /* 0x5f0 */ short NewDrawAngX[5];
    /* 0x5fa */ short NewDrawAngY[5];
    /* 0x604 */ short SpinningAngY;
    char pad_606[0x60c - 0x606];
    /* 0x60c */ float ZamorTimer;
    /* 0x610 */ float ZamorScale[32];
    /* 0x690 */ float ZamorOffset[34];
    /* 0x718 */ CHARINST *MaskCharInst[7];
    /* 0x734 */ NUHSPECIAL BossMaskSpecial;
    /* 0x740 */ int PickupBossMask;
    /* 0x744 */ LEGOSTATIC *StaticPickups;
    /* 0x748 */ LEGOSTATIC **MaskStaticPickups;
    /* 0x74c */ int NumStaticMasks;
    /* 0x750 */ unsigned short *StaticRoomCounts;
    /* 0x754 */ int NumStatic;
    char pad_758[0x760 - 0x758];
    /* 0x760 */ DynDebris DynDebrisBits[16];
    /* 0xe60 */ DynLegoBlockList DynamicList;
    char pad_e6c[4];
    /* 0xe70 */ LegoPickupScreen LegoPick2d[32];
    /* 0x1e70 */ int DynamicParticleId;
    /* 0x1e74 */ int CollectibleParticleId;
    char pad_1e78[0x1e80 - 0x1e78];

    static void operator delete(void *mem) {
    }
    static void operator delete(void *mem, int clear) {
    }
    PickupManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~PickupManager();
    virtual void LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Flags);
    virtual void Slot30();
    virtual void Reset();
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void Find(VARIPTR *Buffer, VARIPTR *BufferEnd);
    int AnyCounterActive(int Type, int Indx);
    LegoPickupScreen *FindLegoPickupScreen();
    void ForceFreeDynLego();
    void DestroyDynLegoBlock(DynLegoBlock *p);
    void LaunchDynLegoBlock(int Type, VuMtx *CMtx, VuVec &Impulse, VuVec &AngVel, float Time, int BigPieceFlag, int InstantCollect, int Unique);
    void PickBlock(DynLegoBlock *LegoBlock);
    void PickBlock(LEGOSTATIC *LegoBlock);
    void CalcFaceMtx(VuMtx *DestMtx, VuMtx *SourceMtx, int ScaleIt);
    void AddLegoCount(VuMtx *Mtx, VuVec *Vel, NUHSPECIAL *Obj, NUMTL *ForceMtl, int Type, int Unique);
    void GenerateDynamicEllipseCheckStack();
    int GenerateDynamicElipseOnStack(DYNAMICPICKUPINIT *InitData, int InstantCollect);
    void GenerateDynamicEllipse(DYNAMICPICKUPINIT *InitData);
    void GenerateDynamicEllipse_(VuMtx *Mtx, int Quantity, VuVec *BaseImpulse, float Radius, float RadiusYScale, float ImpScaleXZMin, float ImpScaleXZMax, float ImpScaleYMin, float ImpScaleYMax, float MaxSpin, float BaseTime, RIGIDEXPLOSION *rigidExplosion, int InstantCollect, int ForcedType, int Unique);
    int GenerateDynamicEllipseEmitBitsWithLimit(DYNAMICPICKUPINIT *InitData, int InstantCollect, int EmitLimit);

    void ProcessZamorSpheres();
    void ProcessLegoPickupScreen();
    void InitMask();
    void AddPickupsUnlocked();
    void ProcessMask();
    void RemoveMask();
    void RenderStaticLegoBlock(LEGOSTATIC *LegoBlock);
    void RenderMask(VuMtx *SourceMtx, int Slot, int Real3D, float Alpha);
    DynDebris *FindFreeDynDebris();
    void RemoveMyDynDebris(ParentData *Parent);
    void AddDynDebris(DYNDEBRISINIT *Init);
    void SetStaticPickupHidden(int HiddenId, int Val);
    LEGOSTATIC *GetNextUnlockPickup(int Init);
};

typedef char chk_DynamicList[BH_LAYOUT32((int)&((PickupManager *)0)->DynamicList == 0xe60) ? 1 : -1];
typedef char chk_LegoPick2d[BH_LAYOUT32((int)&((PickupManager *)0)->LegoPick2d == 0xe70) ? 1 : -1];
typedef char chk_DynamicParticleId[BH_LAYOUT32((int)&((PickupManager *)0)->DynamicParticleId == 0x1e70) ? 1 : -1];
typedef char chk_StaticRoomCounts[BH_LAYOUT32((int)&((PickupManager *)0)->StaticRoomCounts == 0x750) ? 1 : -1];
typedef char chk_SpinningAngY[BH_LAYOUT32((int)&((PickupManager *)0)->SpinningAngY == 0x604) ? 1 : -1];
typedef char chk_MaskScreenQuat[BH_LAYOUT32((int)&((PickupManager *)0)->MaskScreenQuat == 0x5e0) ? 1 : -1];
typedef char chk_ZamorScale[BH_LAYOUT32((int)&((PickupManager *)0)->ZamorScale == 0x610) ? 1 : -1];
typedef char chk_BossMaskSpecial[BH_LAYOUT32((int)&((PickupManager *)0)->BossMaskSpecial == 0x734) ? 1 : -1];
typedef char chk_PickupBossMask[BH_LAYOUT32((int)&((PickupManager *)0)->PickupBossMask == 0x740) ? 1 : -1];
typedef char chk_ZamorOffset[BH_LAYOUT32((int)&((PickupManager *)0)->ZamorOffset == 0x690) ? 1 : -1];
typedef char chk_MaskStaticPickups[BH_LAYOUT32((int)&((PickupManager *)0)->MaskStaticPickups == 0x748) ? 1 : -1];
typedef char chk_MaskCharInst[BH_LAYOUT32((int)&((PickupManager *)0)->MaskCharInst == 0x718) ? 1 : -1];

void GetCounterTypeIndx(int Type, int &CounterType, int &Indx);

extern PickupManager *ThePickupManager;

#endif
