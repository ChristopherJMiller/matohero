#include "creatureboss.h"
#include "pickup.h"
#include "gamesys.h"
#include "player.h"
#include "download.h"
#include "support.h"
#include "levelmgr.h"
#include "creature.h"
#include "scenemgr.h"
#include "scenemgr_spherecast.h"
#include "soundmgr.h"
#include "gui/guimaker/guimaker.h"
extern "C" {
#include "gamelib/audio.h"
#include "nuvu0.h"
}

extern "C" {
#include "nuspecial.h"
#include "nuvec.h"
#include "nutrig.h"
#include "debris.h"
#include "numtx.h"
#include "nuportal.h"
#include "nustring.h"
}
#include "charsys/charbase.h"
#include "DynoSDK/Engine/DynoScene.h"
#include "DynoSDK/Entities/RigidBody.h"
#include "DynoSDK/Engine/RigidMass.h"
#include "DynoSDK/Geoms/Geom.h"


/* game/pickup.cpp (PS2: Bionicle.ps2/pickup.cpp): 0x489db0-0x48ea70. */

/* DynDebris's empty constructor was folded into VuVec's by the original's linker (0x48b330);
 * declared only in pickup.h so the array constructor keeps its iterator call. */
#pragma comment(linker, "/alternatename:??0DynDebris@@QAE@XZ=??0VuVec@@QAE@XZ")

extern float FRAMETIME;
extern LevelManager *DAT_006517c0;
extern FPSPlayer *DAT_00652cbc;
extern Profile TheProfile;

// GLOBAL: BIONICLE 0x6529e8
PickupManager *ThePickupManager;

// GLOBAL: BIONICLE 0x652c80
static int UnlockIndx;

/* The PS2 lists this inline's mIn and pm1 among DynDebris::Render's locals. As a member
 * inline its `this` is not shared with Render's later &Mtx: the original reloads the address
 * (lea at 0x48a80f) after the call at 0x48a802. */
inline void VuMtx::NonAlignedCopy(VuMtx &mIn) {
    NuMtxCopy((NUMTX *)this, (NUMTX *)&mIn);
}

// FUNCTION: BIONICLE 0x48a7e0
void DynDebris::Render() {
    VuMtx Mtx;
    VuMtx *Source;

    Source = &Body->GetTransform();
    if (Source != NULL) {
        Mtx.NonAlignedCopy(*Source);
        if (DrawOffset != NULL) {
            NuMtxPreTranslate((NUMTX *)&Mtx, (NUVEC *)DrawOffset);
        }
        Mtx.m[0][3] = 0.0f;
        Mtx.m[1][3] = 0.0f;
        Mtx.m[2][3] = 0.0f;
        Mtx.m[3][3] = 1.0f;
        NuSpecialForceMtl(Mtl);
        if (CharInst != NULL) {
            CharInst->mtx = *(NUMTX *)&Mtx;
            charbaseRenderInst(CharInst, NULL, NULL, NULL, 0);
        }
        if (Special != NULL) {
            NuSpecialDrawAt(Special, (NUMTX *)&Mtx);
        }
        NuSpecialForceMtl(NULL);
    }
}

// FUNCTION: BIONICLE 0x48a8a0
DynDebris *PickupManager::FindFreeDynDebris() {
    int i;

    for (i = 0; i < 16; i++) {
        if (DynDebrisBits[i].Life == 0.0f) {
            return &DynDebrisBits[i];
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x48a9b0
void PickupManager::InitMask() {
    int i;

    for (i = 0; i < 7; i++) {
        MaskCharInst[i] = NULL;
    }
    for (i = 0; i < 6; i++) {
        if (TheDownloadManager->Face.CurrentAttrib[i] != NULL) {
            MaskCharInst[i] = charbaseAllocInstByCharDef(TheDownloadManager->Face.CurrentAttrib[i]->CharDef);
        }
    }
    if (TheDownloadManager->Character.BossMaskCharDef != NULL) {
        MaskCharInst[6] = charbaseAllocInstByCharDef(TheDownloadManager->Character.BossMaskCharDef);
    }
}

// FUNCTION: BIONICLE 0x48aa40
void PickupManager::ProcessMask() {
    int i;

    for (i = 0; i < 7; i++) {
        if (MaskCharInst[i] != NULL) {
            charbaseUpdateInst(MaskCharInst[i], FRAMETIME);
        } else if (TheDownloadManager->Face.CurrentAttrib[i] != NULL) {
            MaskCharInst[i] = charbaseAllocInstByCharDef(TheDownloadManager->Face.CurrentAttrib[i]->CharDef);
        }
    }
    i = 0;
    do {
        if (MaskCharInst[i] != NULL) {
            charbaseUpdateInst(MaskCharInst[i], FRAMETIME);
        } else if (i == 6) {
            if (TheDownloadManager->Character.BossMaskCharDef != NULL) {
                MaskCharInst[6] = charbaseAllocInstByCharDef(TheDownloadManager->Character.BossMaskCharDef);
            }
        } else if (TheDownloadManager->Face.CurrentAttrib[i] != NULL) {
            MaskCharInst[i] = charbaseAllocInstByCharDef(TheDownloadManager->Face.CurrentAttrib[i]->CharDef);
        }
        i++;
    } while (i < 6);
}

// FUNCTION: BIONICLE 0x48ab10
void PickupManager::RemoveMask() {
    int i;

    for (i = 0; i < 7; i++) {
        if (MaskCharInst[i] != NULL) {
            charbaseFreeInst(MaskCharInst[i]);
            MaskCharInst[i] = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x48b0f0
void GetCounterTypeIndx(int Type, int &CounterType, int &Indx) {
    if (Type < 6) {
        CounterType = 0;
    } else if (Type >= 25 && Type <= 27) {
        CounterType = 4;
        Indx = Type - 25;
    } else if (Type >= 22 && Type <= 24) {
        CounterType = 3;
        Indx = Type - 22;
    } else if (Type >= 18 && Type <= 19) {
        CounterType = 1;
        Indx = Type - 18;
    } else if (Type == 20 || Type == 21) {
        CounterType = 2;
        Indx = Type - 20;
    } else {
        CounterType = 5;
        Indx = Type - 100;
    }
}

// FUNCTION: BIONICLE 0x48b190
inline LEGOSTATIC *PickupManager::GetNextUnlockPickup(int Init) {
    if (StaticPickups != NULL) {
        if (Init != 0) {
            UnlockIndx = 0;
        } else {
            while (UnlockIndx < NumStatic) {
                if (StaticPickups[UnlockIndx].UnlockId != -1) {
                    return &StaticPickups[UnlockIndx++];
                }
                UnlockIndx++;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x48b200
void PickupManager::AddPickupsUnlocked() {
    LEGOSTATIC *p;
    int slot;

    GetNextUnlockPickup(1);
    while ((p = GetNextUnlockPickup(0)) != NULL) {
        if (p->BeenCollected != 0 || Game.GenFlags[0x91] != 0) {
            if (p->UnlockId < 100) {
                TheProfile.SetRequirement(0, p->UnlockId / 10, p->UnlockId - p->UnlockId / 10 * 10, 0, 1, 0, NULL);
            } else {
                slot = Game.LevelsAvailable->UnlockBonusId[Game.LevelsAvailable->CurrentLevelSlot];
                if (slot != -1) {
                    TheProfile.SetRequirement(1, slot / 6, slot - slot / 6 * 6, p->UnlockId - 100, 1, 0, NULL);
                }
            }
        }
    }
    if (Game.GenFlags[0x91] != 0) {
        DAT_00652cbc->ActivateLevelCompleteFlagTimer = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x48b440
void DynDebris::Remove() {
    if (Body != NULL) {
        SceneMgr->Scene->RemoveBody(Body);
        delete Body;
        Body = NULL;
    }
    if (CharInst != NULL) {
        charbaseFreeInst(CharInst);
        CharInst = NULL;
    }
    Life = 0.0f;
}

// FUNCTION: BIONICLE 0x48ce10
DynDebris::~DynDebris() {
    Remove();
}

// FUNCTION: BIONICLE 0x48b4a0
void PickupManager::RemoveMyDynDebris(ParentData *Parent) {
    int i;

    for (i = 0; i < 16; i++) {
        DynDebris *d = &DynDebrisBits[i];
        if (d->Life != 0.0f && d->Parent.Type == Parent->Type && d->Parent.Pntr == Parent->Pntr) {
            d->Remove();
        }
    }
}

// FUNCTION: BIONICLE 0x48bec0
void PickupManager::SetStaticPickupHidden(int HiddenId, int Val) {
    LEGOSTATIC *p;

    if (HiddenId != -1) {
        GetNextUnlockPickup(1);
        while ((p = GetNextUnlockPickup(0)) != NULL) {
            if (p->UnlockId == HiddenId) {
                p->Hidden = Val;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x48d070
void PickupManager::AddDynDebris(DYNDEBRISINIT *Init) {
    DynDebris *d = FindFreeDynDebris();
    if (d != NULL) {
        d->Init(Init);
    }
}

// GLOBAL: BIONICLE 0x6529ec
NUMEMBLK *DynLegoBlock::memblk;

/* The dynamic ellipses waiting for room: eight slots with their own copies of the matrix
 * and impulse (PS2: statics of pickup.cpp). */
// GLOBAL: BIONICLE 0x652670
static DYNAMICPICKUPINIT EllipseStack[8];

// GLOBAL: BIONICLE 0x6529dc
static char EllipseStackActive[8];

// GLOBAL: BIONICLE 0x652a00
static VuMtx EllipseStackMtx[8];

// GLOBAL: BIONICLE 0x652c00
static VuVec EllipseStackVec[8];

// FUNCTION: BIONICLE 0x48a770
int PickupManager::AnyCounterActive(int Type, int Indx) {
    int i;

    for (i = 0; i < 32; i++) {
        if (LegoPick2d[i].Active != 0 && LegoPick2d[i].CounterType == Type && LegoPick2d[i].Indx == Indx) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x48a7b0
LegoPickupScreen *PickupManager::FindLegoPickupScreen() {
    int i;

    for (i = 0; i < 32; i++) {
        if (LegoPick2d[i].Active == 0) {
            return &LegoPick2d[i];
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x48a8e0
int PickupManager::GenerateDynamicElipseOnStack(DYNAMICPICKUPINIT *InitData, int InstantCollect) {
    int i;

    for (i = 0; i < 8; i++) {
        if (EllipseStackActive[i] == 0) {
            EllipseStackActive[i] = 1;
            EllipseStack[i] = *InitData;
            EllipseStack[i].Mtx = InitData->Mtx != NULL ? &EllipseStackMtx[i] : NULL;
            EllipseStack[i].BaseImpulse = InitData->BaseImpulse != NULL ? &EllipseStackVec[i] : NULL;
            if (InitData->Mtx != NULL) {
                NuMtxCopy((NUMTX *)&EllipseStackMtx[i], (NUMTX *)InitData->Mtx);
            }
            if (InitData->BaseImpulse != NULL) {
                EllipseStackVec[i] = *InitData->BaseImpulse;
            }
            EllipseStack[i].InstantCollect = InstantCollect;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x48b4f0
void PickupManager::DestroyDynLegoBlock(DynLegoBlock *p) {
    if (p != NULL) {
        if (p->next != NULL) {
            p->next->prev = p->prev;
        } else {
            DynamicList.Tail = p->prev;
        }
        if (p->prev != NULL) {
            p->prev->next = p->next;
        } else {
            DynamicList.Head = p->next;
        }
        p->next = NULL;
        p->prev = NULL;
        DynamicList.Count--;
        if (p->CharInst != NULL) {
            charbaseFreeInst(p->CharInst);
            p->CharInst = NULL;
        }
        NuMemBlkFree(DynLegoBlock::memblk, p);
    }
}

// FUNCTION: BIONICLE 0x48d090
void PickupManager::ForceFreeDynLego() {
    DynLegoBlock *p;

    for (p = DynamicList.Head; p != NULL; p = p->next) {
        if (p->Type >= 100 || (p->Type >= 18 && p->Type <= 21)) {
            continue;
        }
        DestroyDynLegoBlock(p);
        return;
    }
}

// FUNCTION: BIONICLE 0x48dcb0
void PickupManager::GenerateDynamicEllipseCheckStack() {
    int i;

    for (i = 0; i < 8; i++) {
        if (EllipseStackActive[i] != 0) {
            if (GenerateDynamicEllipseEmitBitsWithLimit(&EllipseStack[i], EllipseStack[i].InstantCollect, 2) != 0) {
                EllipseStackActive[i] = 0;
            }
        }
    }
}

/* Angles (in degrees per second) the pickups spin by: an X and a Y rotation for each of the
 * 4 by 4 delta matrices. */
// GLOBAL: BIONICLE 0x605750
static int PickupAngDeltas[16][2] = {
    {360, 270}, {280, -220}, {-140, 90}, {-45, 60},
    {270, 340}, {290, 210}, {100, 110}, {-30, -55},
    {-335, 245}, {-262, -207}, {-110, -99}, {40, 48},
    {-310, -269}, {-257, 219}, {138, -108}, {57, -72},
};

extern float DAT_0069a9b0;
extern float DAT_0069a9e0;

// FUNCTION: BIONICLE 0x48cc10
void PickupManager::Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int j;
    int (*Ang)[2];
    VuMtx *Mtx;

    if (SoftReset == 0) {
        Find(Buffer, BufferEnd);
        Ang = PickupAngDeltas;
        Mtx = &PickupAngDeltaMtx[0][0];
        do {
            j = 4;
            do {
                float Y = Ang[0][1] * DAT_0069a9b0 * 182.04445f;
                NuMtxSetRotationX((NUMTX *)Mtx, (short)(Ang[0][0] * DAT_0069a9b0 * 182.04445f));
                NuMtxRotateY((NUMTX *)Mtx, (short)Y);
                Ang++;
                Mtx++;
                j--;
            } while (j != 0);
        } while ((bh_intptr_t)Ang < (bh_intptr_t)&PickupAngDeltas[16]);
    }
    FlashCounter = 0;
    UniqueIndxCounter = 0;
}

// FUNCTION: BIONICLE 0x48c830
void PickupManager::AddLegoCount(VuMtx *Mtx, VuVec *Vel, NUHSPECIAL *Obj, NUMTL *ForceMtl, int Type, int Unique) {
    int CounterType, Indx;
    LegoPickupScreen *Screen;

    GetCounterTypeIndx(Type, CounterType, Indx);
    if (DAT_00652cbc != NULL && DAT_00652cbc->DeathTime == 0.0f) {
        if (Mtx != NULL && (CounterType == 5 || NuSpecialExistsFn(Obj) != 0)) {
            Screen = FindLegoPickupScreen();
            if (Screen != NULL) {
                Screen->Init(Mtx, Vel, Obj, ForceMtl, Type, CounterType, Indx, -1);
                return;
            }
        }
        DAT_00652cbc->PickupCounter(CounterType, Indx);
    }
}

/* A plain 16-byte copy (the PS2's _VUVEC), not VuVec::operator=: the original copies the source pointer to
 * a second register and moves the four words through one (0x48c973). */
static __inline void SetTrans(VuMtx *m, VuVec &v) {
    *(_VUVEC *)&m->m[3][0] = *(_VUVEC *)&v;
}

// FUNCTION: BIONICLE 0x48c8f0
void PickupManager::PickBlock(LEGOSTATIC *LegoBlock) {
    int CounterType, Indx;
    VuMtx Mtx;
    VuVec Vel;
    float Speed;

    Indx = 0;
    GetCounterTypeIndx(LegoBlock->Type, CounterType, Indx);
    if (CounterType == 5) {
        if (AnyCounterActive(5, Indx) != 0) {
            return;
        }
        if (LegoBlock->BeenCollected != 0 && DAT_00652cbc->CharacterDeathTime[Indx] == 0.0f) {
            return;
        }
        DAT_00652cbc->CharacterPendingResurrection[Indx] = 1;
        SetTrans(LegoBlock->BaseDrawMtx, LegoBlock->Pos);
        CalcFaceMtx(&Mtx, LegoBlock->BaseDrawMtx, 0);
    } else {
        if (CounterType == 1) {
            if (LegoBlock->UnlockId < 100) {
                if (DAT_00652cbc->CanistWinGold != NULL) {
                    DAT_00652cbc->CanistWinGold->Activate(1);
                }
                if (TheProfile.GetRequirement(0, LegoBlock->UnlockId / 10, LegoBlock->UnlockId - LegoBlock->UnlockId / 10 * 10, 0) == 0) {
                    DAT_006517c0->PendingCanisterCol[1]++;
                }
            } else {
                if (DAT_00652cbc->CanistWinSilv != NULL) {
                    DAT_00652cbc->CanistWinSilv->Activate(1);
                }
                if (TheProfile.GetRequirement(1, LegoBlock->UnlockId / 6, LegoBlock->UnlockId - LegoBlock->UnlockId / 6 * 6, Indx) == 0) {
                    DAT_006517c0->PendingCanisterCol[0]++;
                }
            }
        }
        *(VuVec *)&Mtx.m[0][0] = *(VuVec *)&LegoBlock->BaseDrawMtx->m[0][0];
        *(VuVec *)&Mtx.m[1][0] = *(VuVec *)&LegoBlock->BaseDrawMtx->m[1][0];
        *(VuVec *)&Mtx.m[2][0] = *(VuVec *)&LegoBlock->BaseDrawMtx->m[2][0];
        *(VuVec *)&Mtx.m[3][0] = LegoBlock->Pos;
    }
    Speed = ZamorOffset[LegoBlock->BounceIndx + 1];
    Vel.x = ((VuVec *)&v010)->x * Speed;
    Vel.y = ((VuVec *)&v010)->y * Speed;
    Vel.z = ((VuVec *)&v010)->z * Speed;
    AddLegoCount(&Mtx, &Vel, LegoBlock->Obj, LegoBlock->ForceMtl, LegoBlock->Type, -1);
    LegoBlock->BeenCollected = 1;
    LegoBlock->ActiveState = 0;
    if (LegoBlock->RegenPuzzle != NULL && (*(PUZZLESEGMENT **)LegoBlock->RegenPuzzle)->Completed == 0) {
        LegoBlock->RespawnTime = Game.LevelTime + Game.PickupRespawnTime;
    }
}

// GLOBAL: BIONICLE 0x605834
float LEGOBLOCKLIFT = 2.5f;

// FUNCTION: BIONICLE 0x48cb50
void PickupManager::PickBlock(DynLegoBlock *LegoBlock) {
    int CounterType, Indx;
    VuMtx Mtx;

    GetCounterTypeIndx(LegoBlock->Type, CounterType, Indx);
    if (CounterType == 5) {
        *(VuVec *)&LegoStaticDrawMtx[0].m[3][0] = *(VuVec *)&LegoBlock->Mtx.m[3][0];
        CalcFaceMtx(&Mtx, &LegoStaticDrawMtx[0], 0);
        Mtx.m[3][1] = LEGOBLOCKLIFT + Mtx.m[3][1];
        AddLegoCount(&Mtx, &LegoBlock->Velocity, NULL, NULL, LegoBlock->Type, -1);
    } else {
        AddLegoCount(&LegoBlock->Mtx, &LegoBlock->Velocity, LegoBlock->Obj, LegoBlock->ForceMtl, LegoBlock->Type, -1);
    }
    DestroyDynLegoBlock(LegoBlock);
}

/* VuVec::Magnitude expanded in place (the SSE code with a pointer local; see ContactPoint.h). */
#ifdef __clang__
#define VU_MAGNITUDE(vec, result) { (result) = bh_vu_magnitude(&(vec)); } /* the asm below in C (VuVec.h) */
#else
#define VU_MAGNITUDE(vec, result) \
    { \
        VuVec *vp_ = &(vec); \
        __asm mov eax, vp_ \
        __asm movaps xmm0, [eax] \
        __asm mulps xmm0, xmm0 \
        __asm movaps xmm1, xmm0 \
        __asm shufps xmm1, xmm1, 0x55 \
        __asm addss xmm0, xmm1 \
        __asm movhlps xmm1, xmm0 \
        __asm addss xmm0, xmm1 \
        __asm sqrtss xmm0, xmm0 \
        __asm movss result, xmm0 \
    }
#endif

// GLOBAL: BIONICLE 0x60581c
static int MAXLAUNCHEDLEGO = 75;

// GLOBAL: BIONICLE 0x605820
static int LEGORINGMODE = 1;

// GLOBAL: BIONICLE 0x605824
static float MASKLAUNCHSCALE = 4.0f;

// FUNCTION: BIONICLE 0x48d630
void PickupManager::GenerateDynamicEllipse_(VuMtx *Mtx, int Quantity, VuVec *BaseImpulse, float Radius, float RadiusYScale, float ImpScaleXZMin, float ImpScaleXZMax, float ImpScaleYMin, float ImpScaleYMax, float MaxSpin, float BaseTime, RIGIDEXPLOSION *rigidExplosion, int InstantCollect, int ForcedType, int Unique) {
    VuMtx LocalMtx;
    VuVec Impulse;
    VuVec Temp;
    VuVec AngVel;
    int Type;
    int MaxQuantity;
    float fx, fy, fz, fMag, s;
    int Ang;
    int DeltaAng;
    int i;

    Ang = RandomInt(0, 0xffff);
    if (Quantity != 0) {
        NuMtxCopy((NUMTX *)&LocalMtx, &numtx_identity);
        MaxQuantity = MAXLAUNCHEDLEGO;
        Radius = Radius * 0.3f;
        if (Quantity > MaxQuantity) {
            DeltaAng = 0x10000 / MaxQuantity;
        } else {
            DeltaAng = 0x10000 / Quantity;
        }
        for (i = 0; i < Quantity; i++) {
            if (LEGORINGMODE != 0) {
                Temp.Set(0.0f, 0.0f, Radius);
                NuVecRotateY((NUVEC *)&Temp, (NUVEC *)&Temp, Ang);
                LocalMtx.m[3][0] = Temp[0] + Mtx->m[3][0];
                Ang += DeltaAng;
                LocalMtx.m[3][1] = Temp[1] + Mtx->m[3][1];
                LocalMtx.m[3][2] = Temp[2] + Mtx->m[3][2];
                s = RandomFloat(ImpScaleXZMin, ImpScaleXZMax) / Radius;
                Impulse.x = Temp.x * s;
                Impulse.y = Temp.y * s;
                Impulse.z = Temp.z * s;
                Impulse.y = RandomFloat(ImpScaleYMin, ImpScaleYMax) + Impulse.y;
            } else {
                NuMtxSetRotationY((NUMTX *)&LocalMtx, RandomInt(0, 0xffff));
                fx = NuRandFloat() * 2.0f - 1.0f;
                fy = NuRandFloat() * 2.0f - 1.0f;
                fz = NuRandFloat() * 2.0f - 1.0f;
                Temp.Set(fz, fy, fx);
                VU_MAGNITUDE(Temp, fMag);
                if (fMag != 0.0f) {
                    s = Radius / fMag * NuRandFloat();
                    Temp.x = Temp.x * s;
                    Temp.y = Temp.y * s;
                    Temp.z = Temp.z * s;
                }
                Temp.y = Temp.y * RadiusYScale;
                NuVecMtxTransform((NUVEC *)&LocalMtx.m[3][0], (NUVEC *)&Temp, (NUMTX *)Mtx);
                s = RandomFloat(ImpScaleYMin, ImpScaleYMax);
                Impulse.x = LocalMtx.m[1][0] * s;
                Impulse.y = LocalMtx.m[1][1] * s;
                Impulse.z = LocalMtx.m[1][2] * s;
                VuVecScaleAccum(&Impulse, (VuVec *)&LocalMtx.m[2][0], RandomFloat(ImpScaleXZMin, ImpScaleXZMax));
            }
            if (BaseImpulse != NULL) {
                Impulse.x = Impulse.x + BaseImpulse->x;
                Impulse.y = Impulse.y + BaseImpulse->y;
                Impulse.z = Impulse.z + BaseImpulse->z;
            }
            NuRandFloat();
            NuRandFloat();
            NuRandFloat();
            Type = ForcedType;
            if (Type == 0) {
                Type = RandomInt(0, 5);
            }
            if (Type >= 100) {
                LocalMtx.m[0][0] = LocalMtx.m[0][0] * MASKLAUNCHSCALE;
                Impulse.x = ((VuVec *)&v010)->x;
                LocalMtx.m[0][3] = 0.0f;
                LocalMtx.m[0][1] = LocalMtx.m[0][1] * MASKLAUNCHSCALE;
                LocalMtx.m[1][3] = 0.0f;
                LocalMtx.m[2][3] = 0.0f;
                Impulse.y = ((VuVec *)&v010)->y;
                Impulse.z = ((VuVec *)&v010)->z;
                Impulse.w = ((VuVec *)&v010)->w;
                LocalMtx.m[0][2] = LocalMtx.m[0][2] * MASKLAUNCHSCALE;
                LocalMtx.m[1][0] = LocalMtx.m[1][0] * MASKLAUNCHSCALE;
                LocalMtx.m[1][1] = LocalMtx.m[1][1] * MASKLAUNCHSCALE;
                LocalMtx.m[1][2] = LocalMtx.m[1][2] * MASKLAUNCHSCALE;
                LocalMtx.m[2][0] = LocalMtx.m[2][0] * MASKLAUNCHSCALE;
                LocalMtx.m[2][1] = LocalMtx.m[2][1] * MASKLAUNCHSCALE;
                LocalMtx.m[2][2] = LocalMtx.m[2][2] * MASKLAUNCHSCALE;
            }
            if (i < MaxQuantity) {
                LaunchDynLegoBlock(Type, &LocalMtx, Impulse, AngVel, NuRandFloat() + BaseTime - 1.0f, 0, InstantCollect, Unique);
            } else {
                AddLegoCount(&LocalMtx, &Impulse, &TheEffectsManager->LegoObj[Type], TheEffectsManager->EffectMtl[0], Type, Unique);
            }
        }
    }
}

// SYNTHETIC: BIONICLE 0x48e950
// PickupManager::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x48d200
PickupManager::~PickupManager() {
    int i;

    if (ThePickupManager == this) {
        ThePickupManager = NULL;
    }
    for (i = 0; i < 32; i++) {
        LegoPick2d[i].Active = 0;
    }
    RemoveMask();
}

// FUNCTION: BIONICLE 0x48ccc0
void PickupManager::Reset() {
    DynLegoBlock *p;
    LEGOSTATIC *Static;
    int i;

    FlashCounter = 0;
    UniqueIndxCounter = 0;
    Static = StaticPickups;
    for (i = 0; i < 16; i++) {
        DynDebris *d = &DynDebrisBits[i];
        if (d->Life != 0.0f) {
            if (d->Body != NULL) {
                SceneMgr->Scene->RemoveBody(d->Body);
                delete d->Body;
                d->Body = NULL;
            }
            if (d->CharInst != NULL) {
                charbaseFreeInst(d->CharInst);
                d->CharInst = NULL;
            }
            d->Life = 0.0f;
        }
    }
    for (i = 0; i < NumStatic; i++) {
        if (Static[i].BeenCollected != 2) {
            Static[i].ActiveState = 1;
            Static[i].BeenCollected = 0;
            Static[i].RespawnTime = 0.0f;
        }
    }
next:
    p = DynamicList.Head;
    while (p != NULL) {
        if (p->next != NULL) {
            p->next->prev = p->prev;
        } else {
            DynamicList.Tail = p->prev;
        }
        if (p->prev != NULL) {
            p->prev->next = p->next;
        } else {
            DynamicList.Head = p->next;
        }
        p->next = NULL;
        p->prev = NULL;
        DynamicList.Count--;
        if (p->CharInst != NULL) {
            charbaseFreeInst(p->CharInst);
            p->CharInst = NULL;
        }
        NuMemBlkFree(DynLegoBlock::memblk, p);
        goto next;
    }
    memset(EllipseStackActive, 0, sizeof(EllipseStackActive));
}

/* Static tunables (PS2 names; 0x605720-0x605760 are the PC's, in the PS2's order). */
// GLOBAL: BIONICLE 0x605720
static float MASKSCALEVAL = 3.0f;

// GLOBAL: BIONICLE 0x60572c
static float MAGCREDVAL = 0.005f;

// GLOBAL: BIONICLE 0x605730
static float MAGCREDVALMASK = 0.015f;

// GLOBAL: BIONICLE 0x605734
static float LOCALPICKUPSPEED = 1.0f;

// GLOBAL: BIONICLE 0x605738
static float Local2dPickupScale[6] = {0.065f, 0.015f, 0.125f, 0.065f, 0.05f, 0.125f};

// GLOBAL: BIONICLE 0x605718
static float LOCALPICKUPFACING = 0.5f;

/* The spots (screen-local) the pickups fly to, per counter type; w is 1. */
// GLOBAL: BIONICLE 0x605910
static float Local2dPickupPos[6][4] = {
    {0.0f, 0.275f, 1.0f, 1.0f},    {0.2f, -0.25f, 1.0f, 1.0f},  {-0.38f, -0.335f, 1.0f, 1.0f},
    {0.0f, 0.275f, 1.0f, 1.0f},    {0.0f, 0.34f, 1.0f, 1.0f},   {-0.225f, 0.31f, 1.0f, 1.0f},
};

// GLOBAL: BIONICLE 0x6057d0
static int RECALCSCEENMASKMTX = 1;

extern float CALCPOW_0_3f;
extern float CALCPOW_0_2f;

/* The camera's matrices (the PC's camera object: view matrix at 0x110, its inverse at 0x150; camera.h). */
extern char *DAT_0063a2cc;
#define CAM_INV_MTX ((NUMTX *)&((Camera *)DAT_0063a2cc)->CamDrawMtx)
#define CAM_MTX ((NUMTX *)&((Camera *)DAT_0063a2cc)->OldCamDrawMtx)

// GLOBAL: BIONICLE 0x60570c
static float ZAMORRADIUS = 0.45f;

// GLOBAL: BIONICLE 0x605710
static float MASKRADIUS = 0.45f;

// GLOBAL: BIONICLE 0x60580c
static float AUTOPICKUPDISTSQR = 900.0f;

// GLOBAL: BIONICLE 0x605810
static float CANPICKUPBASE = 0.5f;

// GLOBAL: BIONICLE 0x605814
static float CANPICKUPSPREAD = 0.5f;

// GLOBAL: BIONICLE 0x605818
static float AUTOPICKUPTIME = 0.75f;

static __inline DynLegoBlock *NewDynLegoBlock() {
    DynLegoBlock *mem = (DynLegoBlock *)NuMemBlkAlloc(DynLegoBlock::memblk);
    DynLegoBlock *p;

    if (mem != NULL) {
        memset(mem, 0, sizeof(DynLegoBlock));
        mem->next = NULL;
        mem->prev = NULL;
        p = mem;
    } else {
        p = NULL;
    }
    return p;
}

// FUNCTION: BIONICLE 0x48d2a0
void PickupManager::LaunchDynLegoBlock(int Type, VuMtx *CMtx, VuVec &Impulse, VuVec &AngVel, float Time, int BigPieceFlag, int InstantCollect, int Unique) {
    float DistSqr;
    VuVec Temp;
    NUMTL *ForceMtl;
    int PickupAuto;
    DynLegoBlock *p;

    DistSqr = VuVecDistSqr((VuVec *)&CMtx->m[3][0], (VuVec *)&((Camera *)DAT_0063a2cc)->CamDrawMtx.m[3][0]);
    ForceMtl = NULL;
    PickupAuto = 0;
    NUHSPECIAL *Obj = !(Type < 100) ? &TheEffectsManager->LegoObj[0] : &TheEffectsManager->LegoObj[Type];
    if (Time < 0.0f) {
        Time = 0.0f;
    }
    if (Type >= 100) {
        InstantCollect = -1;
    }
    if (Type >= 22 && Type <= 24) {
        Obj = &TheEffectsManager->LegoObj[RandomInt(0, 5)];
        ForceMtl = TheEffectsManager->EffectMtl[Type - 19];
    }
    if (BigPieceFlag == 0 && DAT_00652cbc->Dead == 0 && InstantCollect != -1 &&
        (DistSqr > AUTOPICKUPDISTSQR || (DAT_00652cbc->Flags2 & 0x10000000) != 0 || DAT_00652cbc->InsideContext != 0 || InstantCollect == 1)) {
        PickupAuto = 1;
    }
    p = NewDynLegoBlock();
    if (p == NULL) {
        if (Type >= 100 || (Type >= 18 && Type <= 21)) {
            ForceFreeDynLego();
            p = NewDynLegoBlock();
        }
        if (NULL == p) {
            AddLegoCount(CMtx, &Impulse, Obj, ForceMtl, Type, -1);
            return;
        }
    }
    p->AutoPickupTime = PickupAuto != 0 ? AUTOPICKUPTIME : 0.0f;
    p->UniqueIndx = UniqueIndxCounter & 3;
    UniqueIndxCounter++;
    p->Type = Type;
    p->Obj = Obj;
    p->ForceMtl = ForceMtl;
    p->Time = Time;
    p->NextCollisionTime = 0.0f;
    p->CanPickupTime = NuRandFloat() * CANPICKUPSPREAD + CANPICKUPBASE;
    p->Sleeping = 0;
    p->bigPiece = BigPieceFlag & 1;
    p->BounceIndx = 0;
    p->CharInst = NULL;
    p->FirstFrame = 1;
    if (0 == p->bigPiece) {
        p->CanBePicked = 1;
    }
    p->Velocity = Impulse;
    if (!(Type < 100)) {
        p->Radius = MASKRADIUS;
        if (Type == 106) {
            if (NuSpecialExistsFn(&BossMaskSpecial) != 0) {
                p->Obj = &BossMaskSpecial;
            } else {
                p->CharInst = charbaseAllocInstByCharDef(TheDownloadManager->Character.BossMaskCharDef);
            }
        } else if (TheDownloadManager->Face.CurrentAttrib[Type - 100] != NULL && (Type < 106 || NuSpecialExistsFn(&BossMaskSpecial) == 0)) {
            p->CharInst = charbaseAllocInstByCharDef(TheDownloadManager->Face.CurrentAttrib[Type - 100]->CharDef);
        }
        p->UniqueIndx -= 4;
    } else {
        if (Type >= 25 && Type <= 27) {
            p->Radius = ZAMORRADIUS;
            p->UniqueIndx -= 4;
        } else {
            NuSpecialGetRadius(p->Obj, (NUVEC *)&Temp, &p->Radius);
        }
    }
    NuMtxCopy((NUMTX *)&p->Mtx, (NUMTX *)CMtx);
    p->next = NULL;
    p->prev = DynamicList.Tail;
    if (DynamicList.Tail != NULL) {
        DynamicList.Tail->next = p;
    }
    DynamicList.Tail = p;
    if (DynamicList.Head == NULL) {
        DynamicList.Head = p;
    }
    DynamicList.Count++;
}


// FUNCTION: BIONICLE 0x48a040
void LegoPickupScreen::Init(VuMtx *_Mtx, VuVec *_Vel, NUHSPECIAL *_Obj, NUMTL *_ForceMtl, int _Type, int _CounterType, int _Indx, int Unique) {
    VuVec Rel;
    VuVec OldLocal;
    VuVec *Pos;
    VuVec *SrcPos;

    Obj = _Obj;
    ForceMtl = _ForceMtl;
    Type = _Type;
    CounterType = _CounterType;
    Indx = _Indx;
    Active = 1;
    Locked = 0;
    VelSeekScale = 1.0f;
    this->Unique = Unique;
    NuVecInvMtxRotate((NUVEC *)&Vel, (NUVEC *)_Vel, CAM_INV_MTX);
    NuVecInvMtxRotate((NUVEC *)&Mtx.m[0][0], (NUVEC *)&_Mtx->m[0][0], CAM_INV_MTX);
    NuVecInvMtxRotate((NUVEC *)&Mtx.m[1][0], (NUVEC *)&_Mtx->m[1][0], CAM_INV_MTX);
    NuVecInvMtxRotate((NUVEC *)&Mtx.m[2][0], (NUVEC *)&_Mtx->m[2][0], CAM_INV_MTX);
    SrcPos = (VuVec *)&_Mtx->m[3][0];
    Pos = (VuVec *)&Mtx.m[3][0];
    NuVecInvMtxTransform((NUVEC *)Pos, (NUVEC *)SrcPos, CAM_INV_MTX);
    NuVecInvMtxTransform((NUVEC *)&OldLocal, (NUVEC *)SrcPos, CAM_MTX);
    Rel.x = Pos->x - OldLocal.x;
    Rel.y = Pos->y - OldLocal.y;
    Rel.z = Pos->z - OldLocal.z;
    VuVecScaleAccum(&Vel, &Rel, DAT_0069a9e0);
    if (Mtx.m[3][2] > 0.2f) {
        Scale = 1.0f / Mtx.m[3][2];
    } else {
        Scale = 1.0f;
    }
    Vel *= Scale;
    *Pos *= Scale;
    switch (CounterType) {
    case 5:
        Scale = MASKSCALEVAL * Scale;
        break;
    case 4:
        DAT_00652cbc->ZamorWindowActivate();
        break;
    case 1:
        if (Indx == 0 && DAT_00652cbc->CanistWinSilv != NULL) {
            DAT_00652cbc->CanistWinSilv->Activate(1);
        }
        if (Indx == 1 && DAT_00652cbc->CanistWinGold != NULL) {
            DAT_00652cbc->CanistWinGold->Activate(1);
        }
        break;
    case 3:
        DAT_00652cbc->ZamorWindowActivate();
        if (DAT_00652cbc != NULL) {
            if (Indx == 2) {
                PlaySfxById(DAT_00652cbc->SfxIdCollectBlue, NULL);
            } else {
                PlaySfxById(DAT_00652cbc->SfxIdCollectSilverGold, NULL);
            }
        }
        break;
    }
    {
        float Dist2d = VuVecDist((VuVec *)Local2dPickupPos[CounterType], (VuVec *)&Mtx.m[3][0]);
        if (Dist2d != 0.0f) {
            InitScaleVal = (Scale - Local2dPickupScale[CounterType]) / Dist2d;
            ActiveTimer = 0.0f;
        } else {
            InitScaleVal = 0.00001f;
            ActiveTimer = 0.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x48a2d0
void LegoPickupScreen::Process() {
    VuVec DestVel;
    VuVec Rel;
    VuVec Temp;
    VuVec RelXY;
    NUQUAT TempQuat;
    NUQUAT TempQuat2;
    float MagXY;
    float PickDist;
    float fMag;
    int Close;
    VuVec *Pos;
    VuVec *Target;

    ActiveTimer = FRAMETIME + ActiveTimer;
    if (CounterType == 5) {
        PickDist = MAGCREDVALMASK;
    } else {
        PickDist = MAGCREDVAL;
    }
    Target = (VuVec *)Local2dPickupPos[CounterType];
    Pos = (VuVec *)&Mtx.m[3][0];
    Rel.x = Target->x - Pos->x;
    Rel.y = Target->y - Pos->y;
    Rel[2] = Target->z - Pos->z;
    RelXY.x = Rel.x;
    RelXY.y = Rel.y;
    RelXY.z = 0.0f;
    RelXY.w = 0.0f;
    VU_MAGNITUDE(RelXY, fMag)
    MagXY = fMag;
    if (MagXY == 0.0f) {
        MagXY = 0.00001f;
    }
    if (ActiveTimer > 5.0f && MagXY > 40.0f) {
        PickDist = MagXY;
    }
    if (ActiveTimer > 1.0f) {
        PickDist = PickDist * ActiveTimer;
    }
    {
        float s = LOCALPICKUPSPEED / MagXY;
        DestVel.x = Rel.x * s;
        DestVel.y = Rel.y * s;
        DestVel.z = Rel.z * s;
    }
    NewSeekHalfLife(&Vel, &DestVel, (CALCPOW_0_3f - 1.0f) * VelSeekScale + 1.0f);
    VuVecAddScale(&Temp, Pos, &Vel, FRAMETIME);
    if (LOCALPICKUPSPEED * FRAMETIME > MagXY || Locked != 0) {
        VuVecTween(Pos, (VuVec *)Local2dPickupPos[CounterType], &Temp, VelSeekScale);
    } else {
        *Pos = Temp;
    }
    Close = 0;
    if (MagXY < PickDist && Rel.z * Rel.z + Rel.y * Rel.y + Rel.x * Rel.x < PickDist * PickDist) {
        Close = 1;
    }
    if (Close) {
        if (CounterType == 5 && ThePickupManager->MaskScreenMtx[2].Dot(Mtx[2]) < LOCALPICKUPFACING) {
            Locked = 1;
            VelSeekScale = 0.0f;
            Close = 0;
        }
    }
    if (Close || (CounterType == 5 && VelSeekScale == 0.0f)) {
        DAT_00652cbc->PickupCounter(CounterType, Indx);
        Active = 0;
        return;
    }
    if (CounterType == 5) {
        Temp = *Pos;
        NuMtxToQuat((NUMTX *)&Mtx, &TempQuat);
        NuQuatSlerp(&TempQuat2, &TempQuat, &ThePickupManager->MaskScreenQuat, CALCPOW_0_2f);
        NuQuatToMtx(&TempQuat2, (NUMTX *)&Mtx);
        *Pos = Temp;
    }
    Scale = MagXY * InitScaleVal + Local2dPickupScale[CounterType];
    VelSeekScale = VelSeekScale - FRAMETIME;
    if (VelSeekScale < 0.0f) {
        VelSeekScale = 0.0f;
    }
}

/* The PS2's VuMtx product, out of line (A in eax, B in ecx, the destination on the stack). */
// FUNCTION: BIONICLE 0x489e00
static void VuMtxMul(VuMtx *Dest, VuMtx *B, VuMtx *A) {
    VuMtx T;
    T.m[0][3] = 0.0f;
    T.m[1][3] = 0.0f;
    {float x = B->m[0][0] * A->m[0][0]; float y = B->m[0][2] * A->m[2][0]; T.m[0][0] = (x + y) + A->m[1][0] * B->m[0][1];}
    {float x = B->m[0][2] * A->m[2][1]; float y = A->m[1][1] * B->m[0][1]; float z = A->m[0][1] * B->m[0][0]; T.m[0][1] = x + y + z;}
    {float x = A->m[2][2] * B->m[0][2]; float y = A->m[1][2] * B->m[0][1]; float z = B->m[0][0] * A->m[0][2]; T.m[0][2] = x + y + z;}
    {float x = B->m[1][2] * A->m[2][0]; float y = B->m[1][0] * A->m[0][0]; float z = B->m[1][1] * A->m[1][0]; T.m[1][0] = x + y + z;}
    {float x = B->m[1][2] * A->m[2][1]; float y = B->m[1][1] * A->m[1][1]; float z = A->m[0][1] * B->m[1][0]; T.m[1][1] = x + y + z;}
    {float x = B->m[1][1] * A->m[1][2]; float y = B->m[1][0] * A->m[0][2]; float z = B->m[1][2] * A->m[2][2]; T.m[1][2] = x + y + z;}
    {float x = B->m[2][2] * A->m[2][0]; float y = B->m[2][0] * A->m[0][0]; T.m[2][0] = (x + y) + A->m[1][0] * B->m[2][1];}
    {float x = B->m[2][2] * A->m[2][1]; float y = A->m[0][1] * B->m[2][0]; float z = A->m[1][1] * B->m[2][1]; T.m[2][1] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][1]; float y = B->m[2][0] * A->m[0][2]; T.m[2][2] = (x + y) + B->m[2][2] * A->m[2][2];}
    {float x = B->m[3][1] * A->m[1][0]; float y = B->m[3][2] * A->m[2][0]; float z = B->m[3][0] * A->m[0][0]; T.m[3][0] = x + y + z + A->m[3][0];}
    {float x = B->m[3][1] * A->m[1][1]; float y = B->m[3][0] * A->m[0][1]; float z = B->m[3][2] * A->m[2][1]; T.m[3][1] = x + y + z + A->m[3][1];}
    {float x = B->m[3][0] * A->m[0][2]; float y = A->m[2][2] * B->m[3][2]; float z = A->m[1][2] * B->m[3][1]; T.m[3][2] = x + y + z + A->m[3][2];}
    T.m[2][3] = 0.0f;
    T.m[3][3] = 1.0f;
    NuMtxCopy((NUMTX *)Dest, (NUMTX *)&T);
}

// FUNCTION: BIONICLE 0x489f80
Geom *SceneManager::SphereCast(VuVec &Origin, VuVec &Dir, float Radius, float &Tofi, int GroupMask, RayResult *Result) {
    DynoRay Ray;
    RayResult Local;

    if (Result == NULL) {
        Result = &Local;
    }
    Ray.Origin = Origin;
    Ray.Normal = Dir;
    Ray.Length = Tofi;
    Ray.MinTime = 0.0f;
    Ray.MaxTime = Ray.Length;
    Ray.Radius = Radius;
    Ray.YScale = 1.0f;
    Geom *G = Scene->SphereCast(Ray, *Result, (RayFlags)0, (unsigned short)GroupMask);
    Tofi = Result->Tofi;
    return G;
}

// FUNCTION: BIONICLE 0x48b340
void LegoPickupScreen::Render() {
    VuMtx DrawMtx;
    float DrawScale;

    DrawScale = Scale;
    DrawMtx.m[3][0] = Mtx.m[3][0];
    DrawMtx.m[3][1] = Mtx.m[3][1];
    DrawMtx.m[3][2] = Mtx.m[3][2];
    DrawMtx.m[0][3] = 0.0f;
    DrawMtx.m[1][3] = 0.0f;
    DrawMtx.m[2][3] = 0.0f;
    DrawMtx.m[3][3] = 1.0f;
    DrawMtx.m[0][0] = DrawScale * Mtx.m[0][0];
    DrawMtx.m[0][1] = DrawScale * Mtx.m[0][1];
    DrawMtx.m[0][2] = DrawScale * Mtx.m[0][2];
    DrawMtx.m[1][0] = DrawScale * Mtx.m[1][0];
    DrawMtx.m[1][1] = DrawScale * Mtx.m[1][1];
    DrawMtx.m[1][2] = DrawScale * Mtx.m[1][2];
    DrawMtx.m[2][0] = DrawScale * Mtx.m[2][0];
    DrawMtx.m[2][1] = DrawScale * Mtx.m[2][1];
    DrawMtx.m[2][2] = DrawScale * Mtx.m[2][2];
    VuMtxMul(&DrawMtx, &DrawMtx, (VuMtx *)CAM_INV_MTX);
    NuSpecialForceMtl(ForceMtl);
    if (CounterType >= 0) {
        if (CounterType > 4) {
            if (CounterType == 5) {
                ThePickupManager->RenderMask(&DrawMtx, Indx, 0, 1.0f);
            }
        } else {
            NuSpecialDrawAt(Obj, (NUMTX *)&DrawMtx);
        }
    }
}

// FUNCTION: BIONICLE 0x48a620
void PickupManager::ProcessLegoPickupScreen() {
    int i;
    LegoPickupScreen *p;

    if (TheDownloadManager != NULL && RECALCSCEENMASKMTX != 0) {
        NuVecInvMtxRotate((NUVEC *)&MaskScreenMtx.m[0][0], (NUVEC *)&TheDownloadManager->Face.DrawMtx.m[0][0], CAM_INV_MTX);
        NuVecInvMtxRotate((NUVEC *)&MaskScreenMtx.m[1][0], (NUVEC *)&TheDownloadManager->Face.DrawMtx.m[1][0], CAM_INV_MTX);
        NuVecInvMtxRotate((NUVEC *)&MaskScreenMtx.m[2][0], (NUVEC *)&TheDownloadManager->Face.DrawMtx.m[2][0], CAM_INV_MTX);
        NuVecInvMtxTransform((NUVEC *)&MaskScreenMtx.m[3][0], (NUVEC *)&TheDownloadManager->Face.DrawMtx.m[3][0], CAM_INV_MTX);
        if (MaskScreenMtx.m[3][2] > 0.1f) {
            float s = 1.0f / MaskScreenMtx.m[3][2];
            Local2dPickupScale[5] = s;
            *(VuVec *)&MaskScreenMtx.m[3][0] *= Local2dPickupScale[5];
            NuMtxToQuat((NUMTX *)&MaskScreenMtx, &MaskScreenQuat);
            NuQuatNormalise(&MaskScreenQuat, &MaskScreenQuat);
            *(VuVec *)Local2dPickupPos[5] = *(VuVec *)&MaskScreenMtx.m[3][0];
        }
    }
    for (i = 0; i < 32; i++) {
        p = &LegoPick2d[i];
        if (p->Active != 0) {
            p->Process();
        }
    }
}

/* The PS2's PickupManager(PickupManager*, int, void) wrapper at 0x48e950 (the destructor
 * thunk, no delete) and the empty slots are compiled from the class declaration. */

// FUNCTION: BIONICLE 0x48a030
void PickupManager::LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
}

void PickupManager::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
}

// FUNCTION: BIONICLE 0x48a020
void PickupManager::ExitLevel(leveldata_s *Lev, int Completed) {
    Reset();
}

/* The pool's element is sizeof(DynLegoBlock): cl's 0x90; larger where pointers are 8 bytes (docs/64bit.md step 10). */
typedef char check_DynLegoBlock_pool_size[BH_LAYOUT32(sizeof(DynLegoBlock) == 0x90) ? 1 : -1];

// FUNCTION: BIONICLE 0x48d0c0
PickupManager::PickupManager(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;
    int size;

    Type = TT_PICKUPMANAGER;
    ThePickupManager = this;
    ConsoleId = -1;
    Initialise(0, Buffer, BufferEnd);
    size = NuMemBlkSize(sizeof(DynLegoBlock), 0xc0, 0xf);
    Buffer->intaddr = (Buffer->intaddr + 0xf) & ~0xf;
    DynLegoBlock::memblk = NuMemBlkCreateEx(sizeof(DynLegoBlock), 0xc0, 0xf, Buffer->voidptr);
    Buffer->intaddr += size;
    // STRING: BIONICLE 0x5d50f0
    DynamicParticleId = LookupDebrisEffectPage("DynamicPickup", 0);
    // STRING: BIONICLE 0x5d50e0
    CollectibleParticleId = LookupDebrisEffectPage("collect_orbit", 0);
    InitMask();
    for (i = 0; i < 32; i++) {
        LegoPick2d[i].Active = 0;
    }
}

/* Static vectors (PS2: bss statics; initialised in the PC's data). */
// GLOBAL: BIONICLE 0x6058d0
static float MASKCOLLSIZE[4] = {0.1f, 0.15f, 0.1f, 1.0f};

// GLOBAL: BIONICLE 0x6058e0
static float MASKINITIMPULSE[4] = {0.0f, 1.45f, -3.5f, 1.0f};

// GLOBAL: BIONICLE 0x605724
static float MASKMASS = 10.0f;

// GLOBAL: BIONICLE 0x605728
static float MASKSPIN = 4.0f;

/* The PS2's vector rotation by a matrix's 3x3, out of line (vector in ecx, matrix in eax,
 * destination on the stack) at 0x489db0. */
// FUNCTION: BIONICLE 0x489db0
static void VuVecRotate(VuVec *Dest, VuVec *V, VuMtx *M) {
    float x, y, z;

    x = M->m[2][0] * V->z + M->m[1][0] * V->y + V->x * M->m[0][0];
    y = M->m[2][1] * V->z + V->x * M->m[0][1];
    y = y + M->m[1][1] * V->y;
    z = M->m[2][2] * V->z + V->x * M->m[0][2];
    z = z + M->m[1][2] * V->y;
    Dest->z = z;
    Dest->x = x;
    Dest->y = y;
}

// FUNCTION: BIONICLE 0x48ce20
void DynDebris::Init(DYNDEBRISINIT *Init) {
    VuVec CollSize;
    VuVec Max;
    VuVec Min;
    VuVec Temp;
    VuVec v;
    VuMtx Mtx;
    float SpinY, SpinZ;
    Geom *G;

    if (Init == NULL) {
        return;
    }
    if (Init->CharDef != NULL) {
        CharInst = charbaseAllocInstByCharDef(Init->CharDef);
        CollSize = *(VuVec *)MASKCOLLSIZE;
    } else {
        CharInst = NULL;
    }
    if (Init->BoxSize == NULL) {
        if (Init->Special != NULL) {
            NuSpecialGetBounds(Init->Special, (NUVEC *)&Min, (NUVEC *)&Max);
            CollSize = (Max - Min) * 0.5f;
        }
    } else {
        CollSize = *Init->BoxSize;
    }
    if (CharInst != NULL || Init->Special != NULL) {
        Body = DynoScene::CreateBox(MASKMASS, CollSize);
        if (Body != NULL) {
            NuMtxCopy((NUMTX *)&Mtx, (NUMTX *)Init->Mtx);
            BodyData.Type = 0;
            BodyData.Owner = NULL;
            BodyData.Damage = 0;
            G = Body->Geometry;
            if (G != NULL) {
                G->Castable = 0;
            }
            Body->SetUserData((DynoUserData *)&BodyData);
            VuVecRotate((VuVec *)&Body->MyRigidMass->LinearVelocity, (VuVec *)MASKINITIMPULSE, Init->Mtx);
            SpinZ = (NuRandFloat() - 0.5f) * MASKSPIN;
            SpinY = (NuRandFloat() - 0.5f) * MASKSPIN;
            Body->MyRigidMass->AngularVelocity.Set((NuRandFloat() - 0.5f) * MASKSPIN, SpinY, SpinZ);
            Body->WakeUp();
            if ((DrawOffset = Init->Offset) != NULL) {
                VuVecRotate(&Temp, DrawOffset, &Mtx);
                Mtx.m[3][0] = Mtx.m[3][0] - Temp.x;
                Mtx.m[3][1] = Mtx.m[3][1] - Temp.y;
                Mtx.m[3][2] = Mtx.m[3][2] - Temp.z;
            }
            Body->SetTransform(Mtx);
            SceneMgr->Scene->AddBody(Body);
            Special = Init->Special;
            Life = Init->Life;
            Mtl = Init->Mtl;
            Parent = Init->Parent;
            DrawOffset = Init->Offset;
            return;
        }
    }
    Remove();
}

// FUNCTION: BIONICLE 0x48ab40
void PickupManager::CalcFaceMtx(VuMtx *DestMtx, VuMtx *SourceMtx, int ScaleIt) {
    VuVec Dir;
    VuVec *SrcPos;
    VuVec *Row1;

    SrcPos = (VuVec *)&SourceMtx->m[3][0];
    Dir.x = SrcPos->x - DAT_00652cbc->UseCamMtx.m[3][0];
    Dir.y = SrcPos->y - DAT_00652cbc->UseCamMtx.m[3][1];
    Dir.z = SrcPos->z - DAT_00652cbc->UseCamMtx.m[3][2];
    Dir.y = 0.0f;
    NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
    VuVec *Row2;
    Row2 = (VuVec *)&DestMtx->m[2][0];
    Dir.w = 1.0f;
    *(_VUVEC *)Row2 = *(_VUVEC *)&Dir;
    Row1 = (VuVec *)&DestMtx->m[1][0];
    *(_VUVEC *)Row1 = *(_VUVEC *)&v010;
    NuVecCross((NUVEC *)DestMtx, (NUVEC *)Row1, (NUVEC *)Row2);
    VuMtxMul(DestMtx, &LegoStaticDrawMtx[0], DestMtx);
    if (ScaleIt != 0) {
        DestMtx->m[0][0] = MASKSCALEVAL * DestMtx->m[0][0];
        DestMtx->m[0][1] = MASKSCALEVAL * DestMtx->m[0][1];
        DestMtx->m[0][2] = MASKSCALEVAL * DestMtx->m[0][2];
        DestMtx->m[1][0] = MASKSCALEVAL * DestMtx->m[1][0];
        DestMtx->m[1][1] = MASKSCALEVAL * DestMtx->m[1][1];
        DestMtx->m[1][2] = MASKSCALEVAL * DestMtx->m[1][2];
        Row2->x = MASKSCALEVAL * Row2->x;
        Row2->y = MASKSCALEVAL * Row2->y;
        Row2->z = MASKSCALEVAL * Row2->z;
    }
    *(_VUVEC *)&DestMtx->m[3][0] = *(_VUVEC *)SrcPos;
    DestMtx->m[0][3] = 0.0f;
    DestMtx->m[1][3] = 0.0f;
    DestMtx->m[2][3] = 0.0f;
}

// GLOBAL: BIONICLE 0x6056f0
static float PICKUPFLASHVAL = 2.0f;

// GLOBAL: BIONICLE 0x60587c
static float SPINXSPEED = 12000.0f;

// GLOBAL: BIONICLE 0x605828
static float MASKHALOALPHA = 0.5f;

// GLOBAL: BIONICLE 0x60582c
static float HALOMASKOFF = 0.25f;

// GLOBAL: BIONICLE 0x605830
static float HALOMASKOFFBOSS = -0.2f;

// GLOBAL: BIONICLE 0x605864
static float DELTALEGOANGY[5] = {16384.0f, 16384.0f, -16384.0f, 8192.0f, -8192.0f};

// GLOBAL: BIONICLE 0x605878
static float DELTALEGOANGY2 = 40000.0f;

// GLOBAL: BIONICLE 0x6529f0
static float HALOMASKOFFBOSSPIRAK;

// GLOBAL: BIONICLE 0x6529f4
static int DRAWPICKUPCOLL;


/* The debug draw call (empty on PC, folded into 0x5af030). */
#define DrawDebugSphere ((void (*)(VuVec *, float, float, int, int, int, float))NuEmptyFolded)
void NuEmptyFolded();

// FUNCTION: BIONICLE 0x48bf50
void PickupManager::Render(int Flags) {
    int i, j;
    int Flash[7];
    float Sin;
    short AngX[1]; /* an array: the original keeps the PS2's short in a word slot (mov word [esp+0xc], 0x48c05b/0x48c076) */
    DynLegoBlock *p;
    LEGOSTATIC *Static;
    VuMtx FaceMtx;

    for (i = 0; i < 16; i++) {
        if (DynDebrisBits[i].Life != 0.0f) {
            DynDebrisBits[i].Render();
        }
    }
    if (Game.Field3c0 == 0) {
        for (i = 0; i < 5; i++) {
            NewDrawAngY[i] += (short)(FRAMETIME * DELTALEGOANGY[i]);
        }
    }
    SpinningAngY += (short)(DELTALEGOANGY2 * FRAMETIME);
    NuMtxSetRotationX((NUMTX *)&LegoSpinningDrawMtx, 0x71c);
    NuMtxRotateY((NUMTX *)&LegoSpinningDrawMtx, SpinningAngY);
    Sin = NU_SIN_LUT((int)(Game.LevelTime * SPINXSPEED));
    NuMtxSetRotationY((NUMTX *)&LegoStaticDrawMtx[0], NewDrawAngY[0]);
    NuMtxRotateX((NUMTX *)&LegoStaticDrawMtx[0], 0x71c);
    NuMtxRotateY((NUMTX *)&LegoStaticDrawMtx[0], -NewDrawAngY[0]);
    AngX[0] = (short)(Sin * 1820.0f);
    for (i = 1; i < 5; i++) {
        NewDrawAngX[i] = AngX[0];
        NuMtxSetRotationX((NUMTX *)&LegoStaticDrawMtx[i], AngX[0]);
        NuMtxRotateY((NUMTX *)&LegoStaticDrawMtx[i], NewDrawAngY[i]);
    }
    for (i = 0; i < 32; i++) {
        if (LegoPick2d[i].Active != 0) {
            LegoPick2d[i].Render();
        }
    }
    NuSpecialForceMtl(NULL);
    Static = StaticPickups;
    for (i = 0; i < (int)StaticRoomCounts[0]; i++, Static++) {
        if (Static->ActiveState != 0 && Static->Hidden == 0) {
            RenderStaticLegoBlock(Static);
        }
    }
    for (j = 0; j < Game.NumPortalRooms; j++) {
        if (Game.PortalRoomList[0][j] != 0) {
            if (StaticRoomCounts[j] != StaticRoomCounts[j + 1]) {
                Static = StaticPickups + StaticRoomCounts[j];
                for (i = StaticRoomCounts[j]; i < (int)StaticRoomCounts[j + 1]; i++, Static++) {
                    if (Static->ActiveState != 0 && Static->Hidden == 0) {
                        RenderStaticLegoBlock(Static);
                    }
                }
            }
        }
    }
    NuSpecialForceMtl(NULL);
    Flash[0] = FlashCounter & 4;
    Flash[1] = (FlashCounter + 2) & 4;
    Flash[2] = (FlashCounter - 4) & 4;
    Flash[3] = (FlashCounter - 2) & 4;
    for (p = DynamicList.Head; p != NULL; p = p->next) {
        if (p->Time > PICKUPFLASHVAL || Flash[p->UniqueIndx & 3] != 0 || p->CanBePicked == 0) {
            NuSpecialForceMtl(p->ForceMtl);
            if (p->CharInst != NULL) {
                *(VuVecData *)&LegoStaticDrawMtx[0].m[3][0] = *(VuVecData *)&p->Mtx.m[3][0];
                CalcFaceMtx(&FaceMtx, &LegoStaticDrawMtx[0], 1);
                FaceMtx.m[3][1] = LEGOBLOCKLIFT + FaceMtx.m[3][1];
                *(VuMtx *)&p->CharInst->mtx = FaceMtx;
                charbaseRenderInst(p->CharInst, NULL, NULL, NULL, 0);
                if (p->Type == 106) {
                    FaceMtx.m[3][1] = HALOMASKOFFBOSS + FaceMtx.m[3][1];
                    DAT_006517c0->RenderHalo(FaceMtx, MASKHALOALPHA, 7);
                } else {
                    FaceMtx.m[3][1] = HALOMASKOFF + FaceMtx.m[3][1];
                    DAT_006517c0->RenderHalo(FaceMtx, MASKHALOALPHA, p->Type - 99);
                }
            } else if (p->Type >= 100) {
                *(VuVecData *)&LegoStaticDrawMtx[0].m[3][0] = *(VuVecData *)&p->Mtx.m[3][0];
                CalcFaceMtx(&FaceMtx, &LegoStaticDrawMtx[0], 1);
                FaceMtx.m[3][1] = LEGOBLOCKLIFT + FaceMtx.m[3][1];
                NuSpecialDrawAt(p->Obj, (NUMTX *)&FaceMtx);
                if (p->Type == 106) {
                    FaceMtx.m[3][1] = HALOMASKOFFBOSSPIRAK + FaceMtx.m[3][1];
                    DAT_006517c0->RenderHalo(FaceMtx, MASKHALOALPHA, 7);
                } else {
                    FaceMtx.m[3][1] = HALOMASKOFF + FaceMtx.m[3][1];
                    DAT_006517c0->RenderHalo(FaceMtx, MASKHALOALPHA, p->Type - 99);
                }
            } else if (p->Type >= 20 && p->Type <= 21) {
                *(VuVec *)&LegoSpinningDrawMtx.m[3][0] = *(VuVec *)&p->Mtx.m[3][0];
                NuSpecialDrawAt(p->Obj, (NUMTX *)&LegoSpinningDrawMtx);
            } else {
                NuSpecialDrawAt(p->Obj, (NUMTX *)&p->Mtx);
            }
        }
    }
    NuSpecialForceMtl(NULL);
    if (DRAWPICKUPCOLL != 0 && GameDebug.DrawEnabled != 0) {
        for (p = DynamicList.Head; p != NULL; p = p->next) {
            DrawDebugSphere((VuVec *)&p->Mtx.m[3][0], p->Radius, 1.0f, 0xff0000, 1, 2, 2500.0f);
        }
    }
}


// GLOBAL: BIONICLE 0x6058b0
static float STATICHALOALPHA = 0.5f;

/* ProcessZamorSpheres' constants: the bobbing period, the amplitude, the limit scale, the
 * smooth-motion switch, and the scale range. */
// GLOBAL: BIONICLE 0x605844
static float ZamorPeriod = 1.75f;
// GLOBAL: BIONICLE 0x605848
static float ZamorAmplitude = 0.25f;
// GLOBAL: BIONICLE 0x60584c
static float ZamorMaxScale = 1.5f;
// GLOBAL: BIONICLE 0x605850
static int ZamorSmooth = 1;
// GLOBAL: BIONICLE 0x605854
static float ZamorScaleLo = 0.5f;
// GLOBAL: BIONICLE 0x605858
static float ZamorScaleHi = 1.5f;

extern float DAT_0069a9e0;

/* An absolute value through a separate result (as the PS2's abs.s has one). */
static __inline float AbsResult(float f) {
    float result;

    *(int *)&result = *(int *)&f & 0x7fffffff;
    return result;
}

// FUNCTION: BIONICLE 0x48aea0
void PickupManager::ProcessZamorSpheres() {
    float Temp;
    float Scale;
    float DeltaScale;
    float OldVal;
    int i;
    int Delta;
    float Timer;

    Temp = ZamorTimer / ZamorPeriod * 65536.0f;
    Timer = FRAMETIME + ZamorTimer;
    ZamorTimer = Timer;
    if (ZamorSmooth != 0) {
        Scale = ZamorScaleLo;
        DeltaScale = (ZamorScaleHi - ZamorScaleLo) / 32.0f;
        for (i = 0; i < 32; i++) {
            OldVal = ZamorScale[i];
            ZamorScale[i] = ZamorAmplitude * AbsResult(NuTrigTable[(unsigned short)(int)(Scale * Temp) >> 1]);
            ZamorOffset[i + 1] = (ZamorScale[i] - OldVal) * DAT_0069a9e0;
            Scale += DeltaScale;
        }
    } else {
        if (Timer >= ZamorMaxScale * ZamorPeriod) {
            ZamorTimer = Timer - ZamorMaxScale * ZamorPeriod;
        }
        Delta = (int)(ZamorMaxScale * 2048.0f);
        for (i = 0; i < 32; i++) {
            OldVal = ZamorScale[i];
            ZamorScale[i] = ZamorAmplitude * AbsResult(NuTrigTable[(unsigned short)(int)Temp >> 1]);
            ZamorOffset[i + 1] = (ZamorScale[i] - OldVal) * DAT_0069a9e0;
            Temp += (float)Delta;
        }
    }
    ZamorOffset[0] = 0.0f;
    ZamorOffset[33] = 0.0f;
}

// FUNCTION: BIONICLE 0x48acb0
void PickupManager::RenderMask(VuMtx *SourceMtx, int Slot, int Real3D, float Alpha) {
    VuMtx Mtx;
    CHARINST *CharInst;
    RTLDATA RtlLights;

    if (Slot == 6 && NuSpecialExistsFn(&BossMaskSpecial) != 0) {
        if (NuSpecialExistsFn(&BossMaskSpecial) == 0) {
            return;
        }
        if (Real3D != 0) {
            CalcFaceMtx(&Mtx, SourceMtx, 1);
            NuSpecialDrawAt(&BossMaskSpecial, (NUMTX *)&Mtx);
            Mtx.m[3][1] = HALOMASKOFF + Mtx.m[3][1];
            DAT_006517c0->RenderHalo(Mtx, MASKHALOALPHA, 7);
        } else {
            NuSpecialDrawAt(&BossMaskSpecial, (NUMTX *)SourceMtx);
        }
        return;
    }
    CharInst = MaskCharInst[Slot];
    if (CharInst != NULL) {
        if (Real3D != 0) {
            CalcFaceMtx(&Mtx, SourceMtx, 1);
            *(VuMtx *)&CharInst->mtx = Mtx;
            Mtx.m[3][1] = HALOMASKOFF + Mtx.m[3][1];
            if (Slot < 6) {
                DAT_006517c0->RenderHalo(Mtx, MASKHALOALPHA, Slot + 1);
            } else {
                DAT_006517c0->RenderHalo(Mtx, MASKHALOALPHA, 7);
            }
            Mtx.m[3][1] = Mtx.m[3][1] - HALOMASKOFF;
        } else {
            *(VuMtx *)&CharInst->mtx = *SourceMtx;
        }
        if (DAT_006517c0 != NULL) {
            rtlResetEx(&RtlLights, 1);
            rtlApplySetScale(DAT_006517c0->rtl, &RtlLights, (NUVEC *)&((VuMtx *)&CharInst->mtx)->m[3][0], NULL, -1, 1.0f);
            DAT_006517c0->SetLights(&RtlLights.cols[0], &RtlLights.dirs[0], &RtlLights.cols[1], &RtlLights.dirs[1], &RtlLights.cols[2], &RtlLights.dirs[2], (NUVEC *)&RtlLights.amb, &RtlLights.specular_dir, RtlLights.specular_intensity);
        }
        charbaseRenderInst(CharInst, NULL, NULL, NULL, 0);
    }
}

// FUNCTION: BIONICLE 0x48b010
void PickupManager::RenderStaticLegoBlock(LEGOSTATIC *LegoBlock) {
    NUVEC4 *Dst = (NUVEC4 *)&LegoBlock->BaseDrawMtx->m[3][0];
    NUVEC4 *Src;

    LegoBlock->Pos.y = ZamorScale[LegoBlock->BounceIndx] + LegoBlock->BasePosY;
    Src = (NUVEC4 *)LegoBlock;
    *Dst = *Src;
    if (LegoBlock->HaloDrawMtx != NULL) {
        Dst = (NUVEC4 *)&LegoBlock->HaloDrawMtx->m[3][0];
        Src = (NUVEC4 *)LegoBlock;
        *Dst = *Src;
        if (LegoBlock->Type == 18) {
            DAT_006517c0->RenderHalo(*LegoBlock->HaloDrawMtx, STATICHALOALPHA, 9);
        }
        if (LegoBlock->Type == 19) {
            DAT_006517c0->RenderHalo(*LegoBlock->HaloDrawMtx, STATICHALOALPHA, 10);
        }
    }
    NuSpecialForceMtl(LegoBlock->ForceMtl);
    if (LegoBlock->Obj != NULL) {
        NuSpecialDrawAt(LegoBlock->Obj, (NUMTX *)LegoBlock->BaseDrawMtx);
        return;
    }
    if (LegoBlock->Type >= 100) {
        RenderMask(LegoBlock->BaseDrawMtx, LegoBlock->Type - 100, 1, 1.0f);
    }
}

/* Find's statics: what a debug hook reads, and the shuffled bounce-phase table. */
// GLOBAL: BIONICLE 0x652950
static int FindCounter;
// GLOBAL: BIONICLE 0x652958
static int BounceTable[32];
// GLOBAL: BIONICLE 0x60585c
static int FindNumStatic = -1;
// GLOBAL: BIONICLE 0x605860
static int FindIndx = -1;

extern char *DAT_006509e8;
extern NAMEID ColourList[18];
#define LEV ((leveldata_s *)DAT_006509e8)

static __forceinline void SetMtxIdentityInl(VuMtx *d) {
    d->m[0][0] = numtx_identity._00;
    d->m[0][1] = numtx_identity._01;
    d->m[0][2] = numtx_identity._02;
    d->m[0][3] = numtx_identity._03;
    d->m[1][0] = numtx_identity._10;
    d->m[1][1] = numtx_identity._11;
    d->m[1][2] = numtx_identity._12;
    d->m[1][3] = numtx_identity._13;
    d->m[2][0] = numtx_identity._20;
    d->m[2][1] = numtx_identity._21;
    d->m[2][2] = numtx_identity._22;
    d->m[2][3] = numtx_identity._23;
    d->m[3][0] = numtx_identity._30;
    d->m[3][1] = numtx_identity._31;
    d->m[3][2] = numtx_identity._32;
    d->m[3][3] = numtx_identity._33;
}

// FUNCTION: BIONICLE 0x48b570
void PickupManager::Find(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER GenSplines[256];
    int NumStaticLegoSplines;
    int ObjType;
    int NumInSpline;
    short RoomId[1000];
    LEGOSTATIC *LegoBlock;
    char *SubName;
    char *Terminator;
    int j;
    NUHSPECIAL *Obj = TheEffectsManager->LegoObj;
    int BounceValIndx;
    char *SplineName;
    NUMTL *ForceMtl;
    int UnlockId;
    PUZZLE *RegenPuzzle;
    char RegenPuzzleName[64];
    int NumGoldMasksFound;
    int BaseMtxIndx;
    int Valid;
    int i;
    int Temp;
    int PickupRadiusIndx;

    NumGoldMasksFound = 0;
    BaseMtxIndx = 0;
    Game.NumLevelMaskIds = 0;
    for (i = 0; i < 16; i++) {
        DynDebrisBits[i].Life = 0.0f;
    }
    for (i = 0; i < 32; i++) {
        BounceTable[i] = i;
    }
    for (i = 0; i < 32; i++) {
        Temp = RandomInt(0, 31);
        j = BounceTable[i];
        BounceTable[i] = BounceTable[Temp];
        BounceTable[Temp] = j;
    }
    NumStatic = 0;
    for (i = 0; i < 5; i++) {
        NewDrawAngX[i] = 0;
        NewDrawAngY[i] = 0;
    }
    NumStaticLegoSplines = GenSplineFindAllBeg(LEV->Scene, "Lego", GenSplines, 256);
    NumStatic = 0;
    for (i = 0; i < NumStaticLegoSplines; i++) {
        NumStatic += GenSplineGetNumPoints(&GenSplines[i], 1);
    }
    StaticPickups = (LEGOSTATIC *)((Buffer->intaddr + 0xf) & ~0xf);
    Buffer->intaddr = ((Buffer->intaddr + 0xf) & ~0xf) + NumStatic * sizeof(LEGOSTATIC);
    memset(StaticPickups, 0, NumStatic * sizeof(LEGOSTATIC));
    LegoBlock = StaticPickups;
    BounceValIndx = 0;
    NumStatic = 0;
    for (i = 0; i < NumStaticLegoSplines; i++) {
        UnlockId = -1;
        Valid = 1;
        RegenPuzzle = NULL;
        SplineName = GenSplineGetName(&GenSplines[i]);
        PickupRadiusIndx = 0;
        NumInSpline = GenSplineGetNumPoints(&GenSplines[i], 1);
        ObjType = -1;
        SubName = NuStrIStr(SplineName, "Puzzle");
        if (SubName != NULL) {
            SubName += 6;
            Terminator = NuStrIStr(SubName, (char *)L"?");
            if (Terminator == NULL) {
                RegenPuzzle = DAT_006517c0->FindPuzzleByName(SubName);
            } else {
                NuStrNCpy(RegenPuzzleName, SubName, (int)(Terminator - SubName + 1));
                RegenPuzzle = DAT_006517c0->FindPuzzleByName(RegenPuzzleName);
            }
            if (Game.GenFlags[0x7f] == 0) {
                Valid = 0;
            }
        }
        Terminator = NuStrIStr(SplineName, "Type");
        if (Terminator != NULL) {
            ObjType = Terminator[4] - '0';
            if (ObjType < 0) {
                ObjType = -1;
            }
        } else if (NuStrIStr(SplineName, "Health") != NULL) {
            ObjType = 0x14;
        // STRING: BIONICLE 0x5d50c8
        } else if (NuStrIStr(SplineName, "GoldHealth") != NULL) {
            ObjType = 0x15;
        // STRING: BIONICLE 0x5d50bc
        } else if (NuStrIStr(SplineName, "ZamorSilver") != NULL) {
            ObjType = 0x19;
        // STRING: BIONICLE 0x5d50b0
        } else if (NuStrIStr(SplineName, "ZamorGold") != NULL) {
            ObjType = 0x1a;
        // STRING: BIONICLE 0x5d50a4
        } else if (NuStrIStr(SplineName, "ZamorBlack") != NULL) {
            ObjType = 0x1b;
        // STRING: BIONICLE 0x5d5098
        } else if (NuStrIStr(SplineName, "Canister") != NULL) {
            PickupRadiusIndx = 2;
            // STRING: BIONICLE 0x5d5090
            if (NuStrIStr(SplineName, "Bonus") != NULL && NumInSpline < 5) {
                ObjType = 0x13;
                Temp = NuStrLen(SplineName);
                UnlockId = SplineName[Temp - 2] * 10 + SplineName[Temp - 1] - 0x210;
                if (Game.NumLevelMaskIds < 4) {
                    Game.LevelMaskIds[Game.NumLevelMaskIds] = UnlockId;
                    Game.NumLevelMaskIds++;
                }
                if (NumGoldMasksFound < 4) {
                    Game.LevelsAvailable->OriginalGoldCanisterMask[Game.LevelsAvailable->CurrentLevelSlot][NumGoldMasksFound] = UnlockId;
                    if (Game.GenFlags[0x90] != 0) {
                        Game.LevelsAvailable->GoldCanisterMask[Game.LevelsAvailable->CurrentLevelSlot][NumGoldMasksFound] = UnlockId;
                        NumGoldMasksFound++;
                    } else {
                        UnlockId = Game.LevelsAvailable->GoldCanisterMask[Game.LevelsAvailable->CurrentLevelSlot][NumGoldMasksFound];
                        NumGoldMasksFound++;
                    }
                }
            } else {
                ObjType = 0x12;
                UnlockId = -2;
            }
        } else if (NuStrIStr(SplineName, "Mask") != NULL) {
            PickupRadiusIndx = 1;
            for (j = 0; j < 6; j++) {
                if (NuStrIStr(SplineName, ConvertIdToName(ColourList, j)) != NULL) {
                    ObjType = j + 100;
                    break;
                }
            }
            if (j == 6) {
                // STRING: BIONICLE 0x5d5088
                if (NuStrIStr(SplineName, "Next") != NULL || NuStrIStr(SplineName, "Boss") != NULL) {
                    ObjType = 0x6a;
                }
            }
        } else {
            ObjType = 0x19;
        }
        ForceMtl = NULL;
        if (Game.GenFlags[0x42] == 0) {
            if (ObjType == -1 || ObjType == 0x19) {
                ForceMtl = TheEffectsManager->EffectMtl[3];
                ObjType = 0x16;
            } else if (ObjType == 0x1a) {
                ForceMtl = TheEffectsManager->EffectMtl[4];
                ObjType = 0x17;
            } else if (ObjType == 0x1b) {
                ForceMtl = TheEffectsManager->EffectMtl[5];
                ObjType = 0x18;
            }
        }
        if (Valid != 0) {
            Valid = 0;
            for (j = 0; j < NumInSpline; j++) {
                NumStatic++;
                LegoBlock->ActiveState = 1;
                LegoBlock->BeenCollected = 0;
                LegoBlock->RegenPuzzle = RegenPuzzle;
                LegoBlock->RespawnTime = 0.0f;
                if (ObjType == 0x13 || ObjType == 0x12) {
                    LegoBlock->HaloDrawMtx = (VuMtx *)((Buffer->intaddr + 0x3f) & ~0x3f);
                    Buffer->intaddr = ((Buffer->intaddr + 0x3f) & ~0x3f) + 0x40;
                    SetMtxIdentityInl(LegoBlock->HaloDrawMtx);
                } else {
                    LegoBlock->HaloDrawMtx = NULL;
                }
                BounceValIndx++;
                if (BounceValIndx >= 32) {
                    BounceValIndx = 0;
                }
                if (UnlockId == -2) {
                    LegoBlock->UnlockId = j + 100;
                    Temp = Game.LevelsAvailable->UnlockBonusId[Game.LevelsAvailable->CurrentLevelSlot];
                    if (Temp != -1) {
                        Temp = TheProfile.GetRequirement(1, Temp / 6, Temp - Temp / 6 * 6, j);
                        goto GotReq;
                    }
                } else {
                    LegoBlock->UnlockId = UnlockId;
                    if (LegoBlock->UnlockId >= 0) {
                        Temp = TheProfile.GetRequirement(0, LegoBlock->UnlockId / 10, LegoBlock->UnlockId - LegoBlock->UnlockId / 10 * 10, 0);
                    GotReq:
                        if (Temp != 0) {
                            LegoBlock->ActiveState = 0;
                            LegoBlock->BeenCollected = 2;
                        }
                    }
                }
                if (ZamorSmooth != 0) {
                    LegoBlock->BounceIndx = BounceTable[BounceValIndx];
                } else {
                    LegoBlock->BounceIndx = BounceValIndx;
                }
                Temp = ObjType;
                if (ObjType == -1) {
                    Temp = RandomInt(0, 5);
                }
                LegoBlock->Type = Temp;
                if (!(LegoBlock->Type < 100)) {
                    LegoBlock->MtxIndx = 0;
                } else {
                    BaseMtxIndx++;
                    LegoBlock->MtxIndx = (BaseMtxIndx & 3) + 1;
                }
                LegoBlock->BaseDrawMtx = &LegoStaticDrawMtx[LegoBlock->MtxIndx];
                GenSplineGetPoint(&GenSplines[i], 1, j, &LegoBlock->Pos);
                LegoBlock->Pos.w = 1.0f;
                LegoBlock->BasePosY = LegoBlock->Pos.y;
                LegoBlock->ForceMtl = ForceMtl;
                if (LegoBlock->Type >= 0x16 && LegoBlock->Type <= 0x18) {
                    LegoBlock->Obj = &Obj[RandomInt(0, 5)];
                } else if (LegoBlock->Type < 100 && NuSpecialExistsFn(&Obj[LegoBlock->Type]) != 0) {
                    LegoBlock->Obj = &Obj[LegoBlock->Type];
                } else {
                    LegoBlock->Obj = NULL;
                }
                LegoBlock->PickRadIndx = PickupRadiusIndx;
                LegoBlock++;
            }
        }
    }
    StaticRoomCounts = (unsigned short *)((Buffer->intaddr + 1) & ~1);
    Buffer->intaddr = (Buffer->intaddr + 1) & ~1;
    Buffer->intaddr += Game.NumPortalRooms * 2 + 2;
    for (i = 0; i < NumStatic; i++) {
        FindIndx = i;
        FindNumStatic = NumStatic;
        if (i == 0x290) {
            FindCounter++;
        }
        RoomId[i] = NuPortalWhichRoom(LEV->Scene, (NUVEC *)&StaticPickups[i]);
    }
    SortRoomInfo(StaticPickups, sizeof(LEGOSTATIC), RoomId, NumStatic, StaticRoomCounts, *Buffer, BufferEnd);
    NumStaticMasks = 0;
    LegoBlock = StaticPickups;
    for (i = 0; i < NumStatic; i++, LegoBlock++) {
        if ((LegoBlock->Type >= 100 && LegoBlock->Type <= 0x6a) || LegoBlock->Type == 0x12 || LegoBlock->Type == 0x13) {
            NumStaticMasks++;
        }
    }
    MaskStaticPickups = (LEGOSTATIC **)((Buffer->intaddr + 3) & ~3);
    Buffer->intaddr = ((Buffer->intaddr + 3) & ~3) + NumStaticMasks * (int)sizeof(LEGOSTATIC *);
    NumStaticMasks = 0;
    LegoBlock = StaticPickups;
    for (i = 0; i < NumStatic; i++, LegoBlock++) {
        if ((LegoBlock->Type >= 100 && LegoBlock->Type <= 0x6a) || LegoBlock->Type == 0x12 || LegoBlock->Type == 0x13) {
            MaskStaticPickups[NumStaticMasks] = LegoBlock;
            NumStaticMasks++;
        }
    }
    // STRING: BIONICLE 0x5d507c
    NuSpecialFind(LEV->Scene, &BossMaskSpecial, "Boss_Head", 0);
}

// FUNCTION: BIONICLE 0x48c460
void PickupManager::Slot30() {
    int i, j;
    int Flash[7];
    float Sin;
    short AngX[1]; /* an array: the original keeps the PS2's short in a word slot (mov word [esp+0xc], 0x48c05b/0x48c076) */
    DynLegoBlock *p;
    LEGOSTATIC *Static;
    VuMtx FaceMtx;

    for (i = 0; i < 16; i++) {
        if (DynDebrisBits[i].Life != 0.0f) {
            DynDebrisBits[i].Render();
        }
    }
    NuMtxSetRotationX((NUMTX *)&LegoSpinningDrawMtx, 0x71c);
    NuMtxRotateY((NUMTX *)&LegoSpinningDrawMtx, SpinningAngY);
    Sin = NU_SIN_LUT((int)(Game.LevelTime * SPINXSPEED));
    NuMtxSetRotationY((NUMTX *)&LegoStaticDrawMtx[0], NewDrawAngY[0]);
    NuMtxRotateX((NUMTX *)&LegoStaticDrawMtx[0], 0x71c);
    NuMtxRotateY((NUMTX *)&LegoStaticDrawMtx[0], -NewDrawAngY[0]);
    AngX[0] = (short)(Sin * 1820.0f);
    for (i = 1; i < 5; i++) {
        NewDrawAngX[i] = AngX[0];
        NuMtxSetRotationX((NUMTX *)&LegoStaticDrawMtx[i], AngX[0]);
        NuMtxRotateY((NUMTX *)&LegoStaticDrawMtx[i], NewDrawAngY[i]);
    }
    for (i = 0; i < 32; i++) {
        if (LegoPick2d[i].Active != 0) {
            LegoPick2d[i].Render();
        }
    }
    NuSpecialForceMtl(NULL);
    Static = StaticPickups;
    for (i = 0; i < (int)StaticRoomCounts[0]; i++, Static++) {
        if (Static->ActiveState != 0 && Static->Hidden == 0) {
            RenderStaticLegoBlock(Static);
        }
    }
    for (j = 0; j < Game.NumPortalRooms; j++) {
        if (Game.PortalRoomList[0][j] != 0) {
            if (StaticRoomCounts[j] != StaticRoomCounts[j + 1]) {
                Static = StaticPickups + StaticRoomCounts[j];
                for (i = StaticRoomCounts[j]; i < (int)StaticRoomCounts[j + 1]; i++, Static++) {
                    if (Static->ActiveState != 0 && Static->Hidden == 0) {
                        RenderStaticLegoBlock(Static);
                    }
                }
            }
        }
    }
    NuSpecialForceMtl(NULL);
    Flash[0] = FlashCounter & 4;
    Flash[1] = (FlashCounter + 2) & 4;
    Flash[2] = (FlashCounter - 4) & 4;
    Flash[3] = (FlashCounter - 2) & 4;
    for (p = DynamicList.Head; p != NULL; p = p->next) {
        if (p->Time > PICKUPFLASHVAL || Flash[p->UniqueIndx & 3] != 0 || p->CanBePicked == 0) {
            NuSpecialForceMtl(p->ForceMtl);
            if (p->CharInst != NULL) {
                *(VuVecData *)&LegoStaticDrawMtx[0].m[3][0] = *(VuVecData *)&p->Mtx.m[3][0];
                CalcFaceMtx(&FaceMtx, &LegoStaticDrawMtx[0], 1);
                FaceMtx.m[3][1] = LEGOBLOCKLIFT + FaceMtx.m[3][1];
                *(VuMtx *)&p->CharInst->mtx = FaceMtx;
                charbaseRenderInst(p->CharInst, NULL, NULL, NULL, 0);
            } else if (p->Type >= 100) {
                *(VuVecData *)&LegoStaticDrawMtx[0].m[3][0] = *(VuVecData *)&p->Mtx.m[3][0];
                CalcFaceMtx(&FaceMtx, &LegoStaticDrawMtx[0], 1);
                FaceMtx.m[3][1] = LEGOBLOCKLIFT + FaceMtx.m[3][1];
                NuSpecialDrawAt(p->Obj, (NUMTX *)&FaceMtx);
            } else if (p->Type >= 20 && p->Type <= 21) {
                *(VuVec *)&LegoSpinningDrawMtx.m[3][0] = *(VuVec *)&p->Mtx.m[3][0];
                NuSpecialDrawAt(p->Obj, (NUMTX *)&LegoSpinningDrawMtx);
            } else {
                NuSpecialDrawAt(p->Obj, (NUMTX *)&p->Mtx);
            }
        }
    }
    NuSpecialForceMtl(NULL);
}

// FUNCTION: BIONICLE 0x48da60
int PickupManager::GenerateDynamicEllipseEmitBitsWithLimit(DYNAMICPICKUPINIT *InitData, int InstantCollect, int EmitLimit) {
    int temp;
    int i;

    temp = InitData->NumHealth;
    if (temp > EmitLimit && EmitLimit != 0) {
        temp = EmitLimit;
    }
    GenerateDynamicEllipse_(InitData->Mtx, temp, InitData->BaseImpulse, InitData->Radius, InitData->RadiusYScale, InitData->ImpScaleXZMin, InitData->ImpScaleXZMax, InitData->ImpScaleYMin, InitData->ImpScaleYMax, 5.0f, InitData->BaseTime, NULL, InstantCollect, 20, -1);
    if (EmitLimit != 0) {
        InitData->NumHealth -= temp;
        EmitLimit -= temp;
        if (EmitLimit <= 0) {
            return 0;
        }
    }
    temp = InitData->NumGoldHealth;
    if (temp > EmitLimit && EmitLimit != 0) {
        temp = EmitLimit;
    }
    GenerateDynamicEllipse_(InitData->Mtx, temp, InitData->BaseImpulse, InitData->Radius, InitData->RadiusYScale, InitData->ImpScaleXZMin, InitData->ImpScaleXZMax, InitData->ImpScaleYMin, InitData->ImpScaleYMax, 5.0f, InitData->BaseTime, NULL, InstantCollect, 21, -1);
    if (EmitLimit != 0) {
        InitData->NumGoldHealth -= temp;
        EmitLimit -= temp;
        if (EmitLimit <= 0) {
            return 0;
        }
    }
    for (i = 0; i < 3; i++) {
        temp = InitData->NumZamorSpheres[i];
        if (temp > EmitLimit && EmitLimit != 0) {
            temp = EmitLimit;
        }
        GenerateDynamicEllipse_(InitData->Mtx, temp, InitData->BaseImpulse, InitData->Radius, InitData->RadiusYScale, InitData->ImpScaleXZMin, InitData->ImpScaleXZMax, InitData->ImpScaleYMin, InitData->ImpScaleYMax, 5.0f, InitData->BaseTime, NULL, InstantCollect, i + 25, -1);
        if (EmitLimit != 0) {
            InitData->NumZamorSpheres[i] -= temp;
            EmitLimit -= temp;
            if (EmitLimit <= 0) {
                return 0;
            }
        }
    }
    for (i = 0; i < 3; i++) {
        temp = InitData->NumColLego[i];
        if (temp > EmitLimit && EmitLimit != 0) {
            temp = EmitLimit;
        }
        GenerateDynamicEllipse_(InitData->Mtx, temp, InitData->BaseImpulse, InitData->Radius, InitData->RadiusYScale, InitData->ImpScaleXZMin, InitData->ImpScaleXZMax, InitData->ImpScaleYMin, InitData->ImpScaleYMax, 5.0f, InitData->BaseTime, NULL, InstantCollect, i + 22, -1);
        if (EmitLimit != 0) {
            InitData->NumColLego[i] -= temp;
            EmitLimit -= temp;
            if (EmitLimit <= 0) {
                return 0;
            }
        }
    }
    temp = InitData->NumRandomLego;
    if (temp > EmitLimit && EmitLimit != 0) {
        temp = EmitLimit;
    }
    GenerateDynamicEllipse_(InitData->Mtx, temp, InitData->BaseImpulse, InitData->Radius, InitData->RadiusYScale, InitData->ImpScaleXZMin, InitData->ImpScaleXZMax, InitData->ImpScaleYMin, InitData->ImpScaleYMax, 5.0f, InitData->BaseTime, NULL, InstantCollect, 0, -1);
    if (EmitLimit != 0) {
        InitData->NumRandomLego -= temp;
        if (EmitLimit - temp <= 0) {
            return 0;
        }
    }
    return 1;
}

extern int LegoAmount[3];

// FUNCTION: BIONICLE 0x48dd00
void PickupManager::GenerateDynamicEllipse(DYNAMICPICKUPINIT *InitData) {
    int InstantCollect;
    int Temp;

#define CLAMP100(field) \
    Temp = (field); \
    if (Temp > 100) { \
        Temp = 100; \
    } \
    (field) = Temp;
    CLAMP100(InitData->NumRandomLego)
    CLAMP100(InitData->NumColLego[0])
    CLAMP100(InitData->NumColLego[1])
    CLAMP100(InitData->NumColLego[2])
    CLAMP100(InitData->NumZamorSpheres[0])
    CLAMP100(InitData->NumZamorSpheres[1])
    CLAMP100(InitData->NumZamorSpheres[2])
#undef CLAMP100
    InitData->NumHealth = InitData->NumHealth > 100 ? 100 : InitData->NumHealth;
    InitData->NumGoldHealth = InitData->NumGoldHealth > 100 ? 100 : InitData->NumGoldHealth;
    if (InitData->NumGoldHealth != 0 && DAT_00652cbc->PlayerHealth > 30.0f) {
        InitData->NumHealth += InitData->NumGoldHealth;
        InitData->NumGoldHealth = 0;
    }
    if (DAT_00652cbc->PlayerHealth > 50.0f) {
        if (NuRandFloat() < 0.5f) {
            InitData->NumHealth = 0;
            InitData->NumGoldHealth = 0;
        }
    }
    if (Game.GenFlags[0x42] == 0) {
        for (int i = 0; i < 3; i++) {
            InitData->NumColLego[i] += InitData->NumZamorSpheres[i];
            InitData->NumZamorSpheres[i] = 0;
        }
        Temp = InitData->NumRandomLego;
        if (Temp > 15) {
            Temp = 15;
        }
        InitData->NumRandomLego -= Temp;
        InitData->NumColLego[0] += Temp;
        while (InitData->NumRandomLego >= LegoAmount[2]) {
            InitData->NumRandomLego -= LegoAmount[2];
            InitData->NumColLego[2]++;
        }
        while (InitData->NumRandomLego >= LegoAmount[1]) {
            InitData->NumRandomLego -= LegoAmount[1];
            InitData->NumColLego[1]++;
        }
        InitData->NumColLego[1] += InitData->NumRandomLego;
        InitData->NumRandomLego = 0;
    }
    InstantCollect = InitData->InstantCollect;
    if (DAT_006517c0->InsideAutoPickup((VuVec *)&InitData->Mtx->m[3][0]) != 0) {
        InstantCollect = 1;
    }
    if (InitData->MaskType != 0) {
        GenerateDynamicEllipse_(InitData->Mtx, 1, InitData->BaseImpulse, InitData->Radius, InitData->RadiusYScale, InitData->ImpScaleXZMin, InitData->ImpScaleXZMax, InitData->ImpScaleYMin, InitData->ImpScaleYMax, 5.0f, InitData->BaseTime, NULL, InstantCollect, InitData->MaskType, -1);
    }
    if (InitData->CanisterType != 0) {
        GenerateDynamicEllipse_(InitData->Mtx, 1, InitData->BaseImpulse, InitData->Radius, InitData->RadiusYScale, InitData->ImpScaleXZMin, InitData->ImpScaleXZMax, InitData->ImpScaleYMin, InitData->ImpScaleYMax, 5.0f, InitData->BaseTime, NULL, InstantCollect, InitData->CanisterType, 3);
    }
    if (GenerateDynamicElipseOnStack(InitData, InstantCollect) == 0) {
        GenerateDynamicEllipseEmitBitsWithLimit(InitData, InstantCollect, 0);
    }
}

/* Process' constants: gravity, the floor-normal limit, the bounce damping per bounce count, the
 * collect distance, the bounce push, the static pickups' radii (squared) and the cast time of
 * the low types. */
// GLOBAL: BIONICLE 0x6056f4
static float DYNGRAVITY = -14.7f;
// GLOBAL: BIONICLE 0x6056f8
static float FLOORNORMALY = 0.5f;
// GLOBAL: BIONICLE 0x6056fc
static float BOUNCEDAMP[4] = {0.8f, 0.6f, 0.2f, 0.0f};
// GLOBAL: BIONICLE 0x605714
static float PICKUPDISTSQR = 36.0f;
// GLOBAL: BIONICLE 0x60571c
static float BOUNCEPUSH = 0.1f;
// GLOBAL: BIONICLE 0x6058b8
static float STATICPICKRADSQR[3] = {25.0f, 25.0f, 12.25f};
// GLOBAL: BIONICLE 0x6058c4
static float LOWTYPECASTTIME = 0.5f;
// GLOBAL: BIONICLE 0x6529f8
static int FREEZEDYNTIME;

extern float FRAMESCALE2;
extern char *DAT_0064dc80;

// FUNCTION: BIONICLE 0x48df50
void PickupManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    float fMag;
    RayResult Result;
    VuVec *PlayerPos;
    VuVec RayDir;
    VuVec *Normal;
    VuVec *Vel;
    float ToFi;
    float OrigToFi;
    int CanPickup;
    int NormalMove;
    LEGOSTATIC *LegoBlock;
    LEGOSTATIC **MaskPickupPntr;
    DynLegoBlock *p;
    DynLegoBlock *Next;
    float TimeBasePickupTime;
    float fDot;
    float Mag;
    int j;

    CanPickup = DAT_00652cbc != NULL && DAT_00652cbc->DeathTime == 0.0f ? 1 : 0;
    if (Game.GenFlags[0x4a] != 0) {
        Game.GenFlags[0x4a] = 0;
        GetNextUnlockPickup(1);
        while (GetNextUnlockPickup(0) != NULL) {
        }
    }
    ProcessZamorSpheres();
    FlashCounter += (int)FRAMESCALE2;
    PlayerPos = FPSPLAYER_TERRPOS(DAT_00652cbc);
    {
        int i;
        for (i = 0; i < 16; i++) {
            if (DynDebrisBits[i].Life != 0.0f) {
                DynDebrisBits[i].Life = DynDebrisBits[i].Life - FRAMETIME;
                if (DynDebrisBits[i].Life < 0.0f) {
                    DynDebrisBits[i].Remove();
                } else if (DynDebrisBits[i].CharInst != NULL) {
                    charbaseUpdateInst(DynDebrisBits[i].CharInst, FRAMETIME);
                }
            }
        }
    }
    p = DynamicList.Head;
    TimeBasePickupTime = FRAMETIME;
    if (((CutCameraActive(theCutSceneManager) != 0) && theCutSceneManager->m_CamPanning != 0) || FREEZEDYNTIME != 0) {
        TimeBasePickupTime = 0.0f;
    }
    for (; p != NULL; p = Next) {
        Next = p->next;
        if (p->Type < 100) {
            p->Time = p->Time - TimeBasePickupTime;
        }
        p->CanPickupTime = p->CanPickupTime - FRAMETIME;
        if (p->CharInst != NULL) {
            charbaseUpdateInst(p->CharInst, FRAMETIME);
        }
        if (p->Sleeping == 0) {
            NormalMove = 1;
            if (Game.LevelTime >= p->NextCollisionTime) {
                ToFi = p->Type >= 0x12 ? FRAMETIME : LOWTYPECASTTIME;
                Vel = &p->Velocity;
                RayDir.x = ToFi * Vel->x;
                RayDir.y = ToFi * Vel->y;
                RayDir.z = ToFi * Vel->z;
                RayDir.y = (float)(ToFi * ToFi * 0.5f) * DYNGRAVITY + RayDir.y;
                p->NextCollisionTime = (Game.LevelTime - FRAMETIME) + ToFi;
                VU_MAGNITUDE(RayDir, fMag);
                OrigToFi = fMag;
                if (fMag != 0.0f) {
                    /* The original scales all three components by the reciprocal kept on the x87
                     * stack (0x48e1ea-0x48e219: fld; fmul st(1) for x, y and z), storing it only
                     * for the NextCollisionTime product below; per-component statements reloaded
                     * the rounded copy for y and z. */
                    RayDir *= 1.0f / fMag;
                    Geom *C;
                    C = p->Type >= 0x12 ? SceneMgr->SphereCast(*(VuVec *)&p->Mtx.m[3][0], RayDir, p->Radius, 1.0f, OrigToFi, &Result) : SceneMgr->SphereCast(*(VuVec *)&p->Mtx.m[3][0], RayDir, p->Radius, OrigToFi, 2, &Result);
                    if (C != NULL) {
                        if (Result.Embedded != 0 && p->Type >= 0x12) {
                            p->Sleeping = 1;
                        } else {
                            p->NextCollisionTime = (Game.LevelTime - FRAMETIME) + (1.0f / fMag) * OrigToFi * ToFi;
                            if (Game.LevelTime >= p->NextCollisionTime) {
                                Normal = &Result.HitNormal;
                                if (Result.HitNormal.y > FLOORNORMALY) {
                                    Normal = (VuVec *)&v010;
                                }
                                fDot = (Vel->z * Normal->z + Vel->y * Normal->y) + Vel->x * Normal->x;
                                if (fDot > 0.0f) {
                                    VU_MAGNITUDE(*Vel, Mag);
                                } else {
                                    VuVecScaleAccum(&p->Velocity, Normal, -((BOUNCEDAMP[p->BounceIndx] + 1.0f) * fDot));
                                    if (p->BounceIndx > 2) {
                                        p->BounceIndx = 3;
                                        if (Normal->y > FLOORNORMALY) {
                                            p->Sleeping = 1;
                                        } else {
                                            VuVecScaleAccum(&p->Velocity, Normal, BOUNCEPUSH);
                                        }
                                    } else {
                                        p->BounceIndx = p->BounceIndx + 1;
                                    }
                                    if (p->Type >= 100) {
                                        p->Mtx.m[3][1] = OrigToFi * RayDir.y + p->Mtx.m[3][1];
                                    } else {
                                        VuVecScaleAccum((VuVec *)&p->Mtx.m[3][0], &RayDir, OrigToFi);
                                    }
                                    NormalMove = 0;
                                }
                            }
                        }
                    } else if (p->FirstFrame != 0) {
                        p->NextCollisionTime = (Game.LevelTime - FRAMETIME) + RandomFloat(0.0f, ToFi);
                        p->FirstFrame = 0;
                    }
                }
            }
            if (NormalMove != 0) {
                if (p->Type >= 100) {
                    p->Mtx.m[3][1] = FRAMETIME * p->Velocity.y + p->Mtx.m[3][1];
                } else {
                    VuVecScaleAccum((VuVec *)&p->Mtx.m[3][0], &p->Velocity, FRAMETIME);
                }
            }
            p->Velocity.y = DYNGRAVITY * FRAMETIME + p->Velocity.y;
        }
        if (p->UniqueIndx < 4) {
            VuMtxMul(&p->Mtx, &PickupAngDeltaMtx[p->UniqueIndx][p->BounceIndx], &p->Mtx);
        }
        if (p->AutoPickupTime != 0.0f && ProcessTimer(p->AutoPickupTime) != 0) {
            if (p->Type != 0x6a) {
                PickBlock(p);
            } else {
                // STRING: BIONICLE 0x5d515c
                char *fenrahk = "FenrahkComing";
                SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "MaskCollected", GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), fenrahk, NULL) + 1.0f, NULL);
                DestroyDynLegoBlock(p);
            }
        } else if (!(p->Time > 0.0f)) {
            goto destroy;
        } else {
            if (p->Type >= 100 && theRadar != NULL) {
                theRadar->AddBlip(p);
            }
            if (p->Sleeping == 0 && DynamicParticleId != -1) {
                AddVariableShotDebrisEffect(DynamicParticleId, (NUVEC *)&p->Mtx.m[3][0], 1, 0, 0);
            }
            if (p->CanBePicked != 0 && CanPickup != 0 && p->CanPickupTime <= 0.0f &&
                VuVecDistSqr((VuVec *)&p->Mtx.m[3][0], PlayerPos) < PICKUPDISTSQR) {
                if (p->Type != 0x6a) {
                    PickBlock(p);
                } else {
                    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "MaskCollected", GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "FenrahkComing", NULL) + 1.0f, NULL);
                destroy:
                    DestroyDynLegoBlock(p);
                }
            }
        }
    }
    MaskPickupPntr = MaskStaticPickups;
    {
        int i;
        for (i = 0; i < NumStaticMasks; i++, MaskPickupPntr++) {
            LegoBlock = *MaskPickupPntr;
            if (LegoBlock->Type != 0x12 && LegoBlock->Type != 0x13 && LegoBlock->BeenCollected != 0 && LegoBlock->Type != 0x6a) {
                if (DAT_00652cbc->CharacterDeathTime[LegoBlock->Type - 100] == 0.0f || DAT_00652cbc->CharacterPendingResurrection[LegoBlock->Type - 100] != 0) {
                    LegoBlock->ActiveState = 0;
                } else {
                    LegoBlock->ActiveState = 1;
                }
            }
            if (theRadar != NULL) {
                theRadar->AddBlip(*MaskPickupPntr);
            }
        }
    }
    if (CanPickup != 0) {
        LegoBlock = StaticPickups;
        {
            int i;
            for (i = 0; i < StaticRoomCounts[0]; i++, LegoBlock++) {
                if (LegoBlock->Hidden == 0) {
                    if (LegoBlock->ActiveState != 0) {
                        if (VuVecDistSqr(&LegoBlock->Pos, PlayerPos) < STATICPICKRADSQR[LegoBlock->PickRadIndx]) {
                            PickBlock(LegoBlock);
                        }
                    } else if (LegoBlock->RespawnTime != 0.0f && Game.LevelTime >= LegoBlock->RespawnTime) {
                        LegoBlock->RespawnTime = 0.0f;
                        LegoBlock->ActiveState = 2;
                        LegoBlock->ForceMtl = TheEffectsManager->EffectMtl[9];
                    }
                }
            }
        }
        {
            int i;
            for (i = 0; i < Game.NumPortalRooms; i++) {
                if (StaticRoomCounts[i] != StaticRoomCounts[i + 1] && Game.PortalRoomList[0][i] != 0) {
                    LegoBlock = &StaticPickups[StaticRoomCounts[i]];
                    for (j = StaticRoomCounts[i]; j < StaticRoomCounts[i + 1]; j++, LegoBlock++) {
                        if (LegoBlock->Hidden == 0) {
                            if (LegoBlock->ActiveState != 0) {
                                if (VuVecDistSqr(&LegoBlock->Pos, PlayerPos) < STATICPICKRADSQR[LegoBlock->PickRadIndx]) {
                                    if (LegoBlock->Type == 0x6a) {
                                        SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "MaskCollected", GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "FenrahkComing", NULL) + 1.0f, NULL);
                                        LegoBlock->BeenCollected = 1;
                                        LegoBlock->ActiveState = 0;
                                    } else {
                                        PickBlock(LegoBlock);
                                    }
                                }
                            } else if (LegoBlock->RespawnTime != 0.0f && Game.LevelTime >= LegoBlock->RespawnTime) {
                                LegoBlock->RespawnTime = 0.0f;
                                LegoBlock->ActiveState = 2;
                                LegoBlock->ForceMtl = TheEffectsManager->EffectMtl[9];
                            }
                        }
                    }
                }
            }
        }
    }
    ProcessLegoPickupScreen();
    {
        int i;
        for (i = 0; i < 7; i++) {
            if (TheDownloadManager->Face.CurrentAttrib[i] != NULL) {
                if (MaskCharInst[i] != NULL) {
                    charbaseSetAnim(MaskCharInst[i], TheDownloadManager->Face.CurrentAttrib[i]->Anim[14], 0);
                    charbaseUpdateInst(MaskCharInst[i], FRAMETIME);
                } else if (i == 6) {
                    if (TheDownloadManager->Character.BossMaskCharDef != NULL) {
                        MaskCharInst[6] = charbaseAllocInstByCharDef(TheDownloadManager->Character.BossMaskCharDef);
                    }
                } else {
                    MaskCharInst[i] = charbaseAllocInstByCharDef(TheDownloadManager->Face.CurrentAttrib[i]->CharDef);
                }
            }
        }
    }
    ProcessMask();
    GenerateDynamicEllipseCheckStack();
}

#ifndef _MSC_VER
/* Linux: cl emits an inline function out of line wherever it doesn't inline a call, and other
 * files call that copy (the declarations they see aren't inline); clang keeps a copy only when
 * asked. These are the ones other files call (docs/linux.md 1.11). */
static LEGOSTATIC *(PickupManager::*const bh_keep_GetNextUnlockPickup)(int) __attribute__((used)) =
    &PickupManager::GetNextUnlockPickup;
#endif
