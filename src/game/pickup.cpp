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
extern char *DAT_0064e1f8;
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
        if (MaskCharInst[i] == NULL) {
            if (TheDownloadManager->Face.CurrentAttrib[i] != NULL) {
                MaskCharInst[i] = charbaseAllocInstByCharDef(TheDownloadManager->Face.CurrentAttrib[i]->CharDef);
            }
        } else {
            charbaseUpdateInst(MaskCharInst[i], FRAMETIME);
        }
    }
    i = 0;
    do {
        if (MaskCharInst[i] == NULL) {
            if (i == 6) {
                if (TheDownloadManager->Character.BossMaskCharDef != NULL) {
                    MaskCharInst[6] = charbaseAllocInstByCharDef(TheDownloadManager->Character.BossMaskCharDef);
                }
            } else if (TheDownloadManager->Face.CurrentAttrib[i] != NULL) {
                MaskCharInst[i] = charbaseAllocInstByCharDef(TheDownloadManager->Face.CurrentAttrib[i]->CharDef);
            }
        } else {
            charbaseUpdateInst(MaskCharInst[i], FRAMETIME);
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
        if (p->BeenCollected != 0 || DAT_0064e1f8[0x91] != 0) {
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
    if (DAT_0064e1f8[0x91] != 0) {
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
