#include "gamesys.h"
#include "gui/guimaker/guimaker.h"
#include "soundmgr.h"
#include "lev.h"
#include "levelmgr.h"
#include "terrchar.h"
#include "support.h"

/* game/player.cpp (PS2: Bionicle.ps2/player.cpp): the player, FPSPlayer. PC 0x48e950-0x499150. */

extern CHARACTERATTRIB DAT_0063a7c0[6];
extern GUIMaker *theGuiMaker;
extern SoundManager *theSoundManager;
extern FPSPlayer *DAT_00652cbc;
extern int *DAT_0064dc44;
extern int DAT_0064e498;
extern int DAT_0064e1dc;
extern int DAT_0064e4cc;
extern int DAT_0064e510;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
struct CreatureManager;
extern CreatureManager *theCreatureManager;
extern Profile TheProfile;
extern char *DAT_0064dc80;
extern char *DAT_0064e1f8;
extern char *DAT_006509b8;
extern Unk64ce84 *DAT_0064ce84;
extern float DAT_0060598c;
extern float FRAMETIME;
extern float CALCPOW_0_05f;
extern float CALCPOW_0_1f;
extern float CALCPOW_0_25f;
extern "C" {
extern float NuTrigTable[32768];
void *SetAIMessage(void *sys, char *name, float val, void *message);
float GetAIMessage(void *sys, char *name, void *message);
int NuAtan2D(float dx, float dy);
float NuFsqrt(float f);
}
#define AISYS (*(void **)(DAT_0064dc80 + 0x1564))

/* GetGoldPrice's price and its step (initialised statics). */
// GLOBAL: BIONICLE 0x6059a4
static float GoldPrice = 650.0f;
// GLOBAL: BIONICLE 0x6059a8
static float GoldPriceStep = 25.0f;

/* Game (0x64e0d8) fields: 0x64e1dc, 0x64e4cc and 0x64e510 stay placeholders (a field of a global
 * object doesn't match the original's bare address). */
/* The front end's fields (frontend.h names few of them). */
#define FE_I(off) (*(int *)((char *)DAT_0064dc44 + (off)))

// FUNCTION: BIONICLE 0x48eac0
CHARACTERATTRIB *FPSPlayer::GetCharacterFromSlot(int Slot) {
    int Indx;

    if (Slot == -1) {
        Slot = CurrentCharacterSlot;
    }
    Indx = CharacterSlots[Slot];
    if (Indx == 13) {
        return 0;
    }
    return &DAT_0063a7c0[Indx];
}

// FUNCTION: BIONICLE 0x48eaf0
int FPSPlayer::GetCharacterIndxFromSlot(int Slot) {
    if (Slot == -1) {
        Slot = CurrentCharacterSlot;
    }
    return CharacterSlots[Slot];
}

// FUNCTION: BIONICLE 0x48eb10
int FPSPlayer::HasCharacter(int Slot) {
    int i;

    for (i = 0; i < 7; i++) {
        if (TheMasks[i].character == Slot) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x48eb40
int FPSPlayer::IsHUDRequired() {
    if (theCutSceneManager != 0 && ((theCutSceneManager->Field0ac != 0 && *(int *)(*(int *)((char *)theCutSceneManager->Field0ac + 0x58) + 0x10) != 0) || theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != 0)) {
        return 0;
    }
    if (DAT_00652cbc != 0 && DAT_00652cbc->HudOffTimer > 0.0f) {
        return 0;
    }
    if (DAT_0064e1dc > 0) {
        return 0;
    }
    if (DAT_0064e498 != 0) {
        return 0;
    }
    if (theSoundManager != 0 && *(int *)((char *)theSoundManager + 0x1cc) > 0) {
        return 0;
    }
    if (DAT_0064dc44 != 0) {
        if (FE_I(0x1a04) != 0) {
            return 0;
        }
        if (FE_I(0x1aa4) != 0) {
            return 0;
        }
        if (FE_I(0x2684) != 0) {
            return 0;
        }
        if ((((char *)DAT_0064dc44)[0x3a8] & 1) != 0) {
            return 0;
        }
        if (FE_I(0x2dc4) != 0) {
            return 0;
        }
        if (FE_I(0x2df8) != 0) {
            return 0;
        }
        if (FE_I(0x2e2c) != 0) {
            return 0;
        }
    }
    if (DAT_0064e4cc != 0) {
        return 0;
    }
    return DAT_0064e510 == 0;
}

// FUNCTION: BIONICLE 0x48eef0
void FPSPlayer::ActivateLetterbox(bool bActivate) {
    if (theGuiMaker != 0 && GuiLetterbox != 0) {
        GuiLetterbox->Activate(bActivate);
    }
}

// FUNCTION: BIONICLE 0x48ff20
void FPSPlayer::ForceLookAtTarget(int TargetId) {
    ForcedTargetId = TargetId;
}

// FUNCTION: BIONICLE 0x490670
weapattrib_s *FPSPlayer::GetCurrentWeaponAttrib() {
    GenWeapon *w = Weapon[CurrentCharacterSlot];

    if (w != 0) {
        return *(weapattrib_s **)((char *)w + 0x610);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x48f0b0
float FPSPlayer::GetGoldPrice() {
    PUZZLE *Puzz;
    PUZZLESEGMENT *Seg;
    int Count;
    int Index;

    if (DAT_006517c0 != 0) {
        GoldPrice = 0.0f;
        Puzz = DAT_006517c0->FindNextGoldConstraction();
        if (Puzz != 0) {
            Seg = Puzz->PuzzleSegment;
            Count = Puzz->Progress - 1;
            if (Count > 0) {
                do {
                    Count--;
                    Seg = Seg->Next;
                } while (Count != 0);
            }
            Index = Puzz->NumRepeats;
            if (Index < Seg->GoldAmountsStored) {
                GoldPrice = (float)Seg->GoldAmountRequired[Index];
            }
        }
        if (GoldPrice == 0.0f) {
            if (DAT_006509e8 != 0) {
                GoldPrice = (float)*(short *)(DAT_006509e8 + 0x194);
            } else {
                GoldPrice = 650.0f;
            }
        }
        GoldPriceStep = GoldPrice * (1.0f / 26.0f);
    }
    return TheProfile.CreatureDiffLev * GoldPriceStep + GoldPrice;
}

// FUNCTION: BIONICLE 0x48f2a0
void FPSPlayer::ZamorWindowActivate() {
    if (IsHUDRequired() && DAT_0064e4cc == 0 && ZamorWindow != 0) {
        if (theCutSceneManager != 0 && theCutSceneManager->Func_405800() != 0) {
            return;
        }
        if (*(int *)((char *)theCreatureManager + 0x2398) == 0) {
            ZamorWindow->Activate(1);
        }
    }
}

/* Static tunables (PS2 names). */
// GLOBAL: BIONICLE 0x605998
static float EDGEDAMAGE = 10.0f;
// GLOBAL: BIONICLE 0x605a30
static int RECOILRESET = 1;
// GLOBAL: BIONICLE 0x652ce0
static float SINERECOILANG;

// FUNCTION: BIONICLE 0x4909f0
void FPSPlayer::AddRecoil(int Type, float Amount, float ThreshHold) {
    RecoilThreshHold = ThreshHold;
    MasterRecoilType = (float)Type;
    if (Type == 0) {
        MasterRecoilScale = Amount;
        RecoilSpeed = &CALCPOW_0_25f;
        return;
    }
    NewSeekHalfLife(&MasterRecoilScale, Amount, CALCPOW_0_1f);
    RecoilSpeed = &CALCPOW_0_25f;
}

// FUNCTION: BIONICLE 0x4908e0
void FPSPlayer::ProcessRecoil() {
    float *Master;
    float *Scale;

    if (RECOILRESET != 0 && RecoilSpeed != 0) {
        Master = &MasterRecoilScale;
        if (MasterRecoilType == 1.0f || MasterRecoilType == 2.0f) {
            SINERECOILANG += FRAMETIME * RecoilThreshHold * 65536.0f;
            NewSeekHalfLife(&RecoilScale, (NuTrigTable[(unsigned short)(int)SINERECOILANG >> 1] + 1.0f) * *Master, CALCPOW_0_05f);
            NewSeekHalfLife(Master, 0.0f, CALCPOW_0_25f);
        } else {
            NewSeekHalfLife(Master, 0.0f, *RecoilSpeed);
            Scale = &RecoilScale;
            NewSeekHalfLife(Scale, *Master, CALCPOW_0_05f);
            if (RecoilScale > RecoilThreshHold) {
                *Scale = RecoilThreshHold;
                if (*Master > RecoilThreshHold) {
                    *Master = RecoilThreshHold;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x490a50
int FPSPlayer::CanIFireYet() {
    int Result = 0;
    int Level;

    if (DAT_0064e1f8[0x9b] != 0) {
        return 1;
    }
    if (SwitchFireTimer > 0.0f) {
        return 0;
    }
    Level = TheProfile.GetToaWeaponLevel(CurrentCharacterSlot);
    switch (CurrentCharacterSlot) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    default:
        Result = 1;
        break;
    case 5:
        if (Level != 0 || *(int *)((char *)DAT_0064ce84 + 0x3fbc) == 0) {
            Result = 1;
        }
        break;
    }
    return Result;
}

// FUNCTION: BIONICLE 0x4964e0
void FPSPlayer::SetHealth(float Health, int Flags) {
    float LastHealth;

    LastHealth = PlayerHealth;
    if (Health > (float)MaxHealth) {
        Health = (float)MaxHealth;
    }
    if (Flags == 0 && !(PlayerHealth <= Health)) {
        if (InvulnerabilityTime == 0.0f) {
            PlayerHealth = Health;
            InvulnerabilityTime = DAT_0060598c;
            if (DAT_0064e4cc == 0 && Health < LastHealth) {
                ProcessHitZone();
            }
            if (PlayerHealth <= 0.0f) {
                if (DAT_0064e1f8[2] != 0) {
                    PlayerHealth = (float)MaxHealth;
                    return;
                }
                DAT_00652cbc->OnDeathFlag = 1;
                PlayerHealth = 0.0f;
                return;
            }
        }
    } else {
        PlayerHealth = Health;
    }
}

// FUNCTION: BIONICLE 0x497b30
void FPSPlayer::TakeEdgeCollisionDamage() {
    SetHealth(PlayerHealth - EDGEDAMAGE, 0);
}

// STRING: BIONICLE 0x5d514c
// "MaskCollected"
// FUNCTION: BIONICLE 0x497ab0
int FPSPlayer::PickupMask(int Id, int Flag) {
    if (Flag != 0) {
        if (DAT_006509b8 != 0) {
            *(int *)(DAT_006509b8 + 0x194) = Id;
        }
        if (Id == 6) {
            SetAIMessage(AISYS, "MaskCollected", 1.0f, 0);
            return 0;
        }
    }
    if (CharacterSlots[Id] == 13) {
        return 0;
    }
    UpdateTheMaskGivenChoice(Id);
    CharacterPendingResurrection[Id] = 0;
    if (DAT_0064e1f8[10] == 0) {
        SetupCharacterFromSlot(Id);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x497440
void FPSPlayer::AddTheMask(int Character) {
    int Position;
    int i;

    Position = -1;
    for (i = 0; i < 7; i++) {
        if (TheMasks[i].character == Character) {
            Position = i;
            break;
        }
    }
    if (Position == -1) {
        for (i = 6; i >= 0; i--) {
            if (TheMasks[i].character == -1) {
                TheMasks[i].character = Character;
                ClrAnmMasks[Character].active = 2;
                ClrAnmMasks[Character].timer = 0.0f;
                return;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4974b0
void FPSPlayer::UpdateTheMaskGivenChoice(int Character) {
    PlayerHealth = (float)MaxHealth;
    CharacterDeathTime[Character] = 0.0f;
    *(int *)((char *)this + 0x5f0) = 1;
    if (Character != CurrentCharacterSlot && Weapon[Character] != 0) {
        *(int *)((char *)Weapon[Character] + 0x828) = 0;
    }
    AddTheMask(Character);
}

// FUNCTION: BIONICLE 0x498d50
void FPSPlayer::ResetToMtx(numtx_s *Mtx) {
    VuMtx Copy;

    Copy = *(VuMtx *)Mtx;
    Initialise(2, 0, 0);
    TerrainCharacter *Terr = (TerrainCharacter *)((char *)this + 0x5f0);
    Terr->SetMtx(Copy, 0);
    AngX = (short)NuAtan2D(-Terr->Mtx.m[2][1], NuFsqrt(Terr->Mtx.m[2][2] * Terr->Mtx.m[2][2] + Terr->Mtx.m[2][0] * Terr->Mtx.m[2][0]));
    LookFloorAngX = AngX;
}

// FUNCTION: BIONICLE 0x499020
void FPSPlayer::SetPlayerToFinalPosition() {
    if (DAT_006517c0->FinalBossPositionsActive != 0) {
        ResetToMtx((numtx_s *)&DAT_006517c0->FinalBossPositions[0]);
    }
}

// FUNCTION: BIONICLE 0x499040
void FPSPlayer::ResetToCheckpoint(int Indx, int KeepMasks) {
    if (Indx == -1) {
        Indx = DAT_006517c0->GetBestCheckpointId();
    }
    if (KeepMasks == 0) {
        SetupMasksFromCheckpoint(Indx);
    }
    ResetToMtx((numtx_s *)DAT_006517c0->GetCheckpointMtx(Indx));
    DAT_006517c0->SetCheckpointMessage(Indx);
    DAT_006517c0->ResetPuzzlesForCheckpoint(Indx);
}

// STRING: BIONICLE 0x5d51c8
// "BOSSKILLED"
// FUNCTION: BIONICLE 0x492a80
void FPSPlayer::ProcessBossKill() {
    float Killed;

    if (DAT_006517c0->m_BossKilledMsg == 0) {
        DAT_006517c0->m_BossKilledMsg = (AIMESSAGE *)SetAIMessage(AISYS, "BOSSKILLED", 0.0f, 0);
    }
    Killed = (float)(GetAIMessage(AISYS, "BOSSKILLED", DAT_006517c0->m_BossKilledMsg) > 0.0f);
    if (Killed != 0.0f && DAT_006517c0 != 0 && DAT_006517c0->m_BossKilledMsg != 0) {
        BossFinalKill = (int)Killed;
    }
}

#include <stddef.h>
char (*chk_a)[(int)offsetof(FPSPlayer, OnDeathFlag) == 0x1ed8 ? 1 : -1];
char (*chk_b)[(int)offsetof(FPSPlayer, TheMasks) == 0x1eec ? 1 : -1];
char (*chk_c)[(int)offsetof(FPSPlayer, Weapon) == 0x17f0 ? 1 : -1];
char (*chk_d)[(int)offsetof(FPSPlayer, PredictionStep) == 0x1e10 ? 1 : -1];
char (*chk_e)[(int)offsetof(FPSPlayer, AngX) == 0x1e48 ? 1 : -1];
char (*chk_f)[(int)offsetof(FPSPlayer, ClrAnmMasks) == 0x1f08 ? 1 : -1];
