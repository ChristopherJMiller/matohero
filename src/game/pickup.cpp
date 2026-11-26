#include "pickup.h"
#include "gamesys.h"

extern "C" {
#include "nuspecial.h"
#include "numtx.h"
}
#include "charsys/charbase.h"
#include "DynoSDK/Engine/DynoScene.h"
#include "DynoSDK/Entities/RigidBody.h"

/* The game's scene manager (SceneMgr.cpp): only its Dyno scene is used here. */
struct SceneManager {
    char pad_000[8];
    DynoScene *Dyno;
};
extern SceneManager *SceneMgr;

/* game/pickup.cpp (PS2: Bionicle.ps2/pickup.cpp): 0x489db0-0x48ea70. */

extern float FRAMETIME;
extern FPSPlayer *DAT_00652cbc;
extern Profile TheProfile;

// GLOBAL: BIONICLE 0x6529e8
PickupManager *ThePickupManager;

// GLOBAL: BIONICLE 0x652c80
static int UnlockIndx;

// FUNCTION: BIONICLE 0x48a7e0
void DynDebris::Render() {
    VuMtx Mtx;
    VuMtx *Source;

    Source = &Body->GetTransform();
    if (Source != NULL) {
        NuMtxCopy((NUMTX *)&Mtx, (NUMTX *)Source);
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
        SceneMgr->Dyno->RemoveBody(Body);
        delete Body;
        Body = NULL;
    }
    if (CharInst != NULL) {
        charbaseFreeInst(CharInst);
        CharInst = NULL;
    }
    Life = 0.0f;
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
            DynamicTail = p->prev;
        }
        if (p->prev != NULL) {
            p->prev->next = p->next;
        } else {
            DynamicHead = p->next;
        }
        p->next = NULL;
        p->prev = NULL;
        DynamicCount--;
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

    for (p = DynamicHead; p != NULL; p = p->next) {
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
        } while ((int)Ang < (int)&PickupAngDeltas[16]);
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

    Static = StaticPickups;
    FlashCounter = 0;
    UniqueIndxCounter = 0;
    for (i = 0; i < 16; i++) {
        DynDebris *d = &DynDebrisBits[i];
        if (d->Life != 0.0f) {
            if (d->Body != NULL) {
                SceneMgr->Dyno->RemoveBody(d->Body);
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
    while ((p = DynamicHead) != NULL) {
        if (p->next != NULL) {
            p->next->prev = p->prev;
        } else {
            DynamicTail = p->prev;
        }
        if (p->prev != NULL) {
            p->prev->next = p->next;
        } else {
            DynamicHead = p->next;
        }
        p->next = NULL;
        p->prev = NULL;
        DynamicCount--;
        if (p->CharInst != NULL) {
            charbaseFreeInst(p->CharInst);
            p->CharInst = NULL;
        }
        NuMemBlkFree(DynLegoBlock::memblk, p);
    }
    *(int *)&EllipseStackActive[0] = 0;
    *(int *)&EllipseStackActive[4] = 0;
}
