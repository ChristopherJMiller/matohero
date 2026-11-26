#include "gamesys.h"
#include "gui/guimaker/guimaker.h"
#include "soundmgr.h"
#include "lev.h"
#include "levelmgr.h"
#include "creaturemgr.h"
#include "terrchar.h"
#include "support.h"
#include "pickup.h"
#include "download.h"

/* game/player.cpp (PS2: Bionicle.ps2/player.cpp): the player, FPSPlayer. PC 0x48e950-0x499150. */

extern CHARACTERATTRIB DAT_0063a7c0[6];
extern GUIMaker *theGuiMaker;
extern SoundManager *theSoundManager;
extern FPSPlayer *DAT_00652cbc;
extern int *DAT_0064dc44;
extern GUIWindow *DAT_00652d00;
extern int DAT_00648c40;
extern int DAT_0064e274;
extern int DAT_0064e278;
int ZonePiraka(int LevSlot);
extern int LastDeadCount;
extern float DAT_006507a8, DAT_006507ac, DAT_006507b0, DAT_006507b4;
void FUN_00458ca0();
extern int DAT_0064e498;
extern int DAT_0064e1dc;
extern int DAT_0064e4cc;
extern int DAT_0064e510;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
extern Profile TheProfile;
extern char *DAT_0064dc80;
extern char *DAT_0064e1f8;
extern char *DAT_006509b8;
extern float DAT_0060598c;
extern float FRAMETIME;
extern float CALCPOW_0_05f;
extern float CALCPOW_0_1f;
extern float CALCPOW_0_25f;
extern "C" {
#include "gamelib/audio.h"
#include "vfx/vfx_sys.h"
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

// FUNCTION: BIONICLE 0x48ea20
int FPSPlayer::GetNextCharacterSlot() {
    int i;

    for (i = 1; i < 7; i++) {
        if (TheMasks[i].character != -1 && CharacterDeathTime[TheMasks[i].character] == 0.0f) {
            return TheMasks[i].character;
        }
    }
    return TheMasks[0].character;
}

// FUNCTION: BIONICLE 0x48ea70
int FPSPlayer::GetPrevCharacterSlot() {
    int i;

    for (i = 6; i > 0; i--) {
        if (TheMasks[i].character != -1 && CharacterDeathTime[TheMasks[i].character] == 0.0f) {
            return TheMasks[i].character;
        }
    }
    return TheMasks[0].character;
}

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

// FUNCTION: BIONICLE 0x48ec30
void FPSPlayer::ActivateHUD(bool bActivate, bool SniperToo) {
    if (theGuiMaker == 0) {
        return;
    }
    if ((unsigned int)bActivate == (unsigned int)HUDStatus && DAT_0064dc44 == 0) {
        return;
    }
    if (bActivate != 0) {
        if (DAT_00648c40 != 0) {
            return;
        }
        if (CurrentGuiReticle != 0) {
            CurrentGuiReticle->Activate(0);
        }
        if (DAT_0064e1f8[0x25] != 0 && CurrentGuiBorder != 0) {
            CurrentGuiBorder->Activate(1);
        }
        // STRING: BIONICLE 0x5d5184
        if ((DAT_00652d00 != 0 || (DAT_00652d00 = theGuiMaker->FindWindow("hex_char", 1)) != 0) && DAT_00652d00->active == 0 && DAT_006517c0->GUIOffCanIActivate("hex_char") != 0 && (DAT_0064dc44 == 0 || (FE_I(0x1a04) != 1 && FE_I(0x1aa4) != 1))) {
            DAT_00652d00->Activate(1);
            DAT_00652d00->Process(FRAMETIME, 1);
        }
        if (RadarWindow != 0) {
            if ((DAT_0064dc44 == 0 || FE_I(0x3018) != 0) && DAT_0064e1f8[0x24] == 0 && (DAT_006517c0 == 0 || (((char *)DAT_006517c0)[0x988] & 2) == 0) && DAT_006517c0->GUIOffCanIActivate("radar") != 0) {
                RadarWindow->Activate(1);
                RadarWindow->Process(FRAMETIME, 1);
            } else {
                RadarWindow->Activate(0);
            }
        }
        if (ScopeOn != 0 && SniperToo) {
            // STRING: BIONICLE 0x5d517c
            theGuiMaker->ActivateWindow("Scope", 1);
        }
        if (theCreatureManager->BossCreature == 0) {
            goto done;
        }
        theGuiMaker->ActivateWindow("boss_health", 1);
    
    } else {
        if (CurrentGuiReticle != 0) {
            CurrentGuiReticle->Activate(0);
        }
        if (CurrentGuiReticle2 != 0) {
            CurrentGuiReticle2->Activate(0);
        }
        if (CurrentGuiReticleConstract != 0) {
            CurrentGuiReticleConstract->Activate(0);
        }
        if (CurrentGuiReticleJump != 0) {
            CurrentGuiReticleJump->Activate(0);
        }
        if (CurrentGuiReticleLego != 0) {
            CurrentGuiReticleLego->Activate(0);
        }
        if (CurrentGuiReticleShootable != 0) {
            CurrentGuiReticleShootable->Activate(0);
        }
        if (CurrentGuiBorder != 0) {
            CurrentGuiBorder->Activate(0);
        }
        if (ZamorWindow != 0) {
            ZamorWindow->Activate(0);
        }
        if (RadarWindow != 0) {
            RadarWindow->Activate(0);
        }
        if (SniperToo) {
            theGuiMaker->ActivateWindow("Scope", 0);
        }
        if (DAT_00652d00 == 0) {
            DAT_00652d00 = theGuiMaker->FindWindow("hex_char", 1);
        }
        DAT_00652d00->Activate(0);
        // STRING: BIONICLE 0x5d5170
        theGuiMaker->ActivateWindow("lego_score", 0);
        theGuiMaker->ActivateWindow("boss_health", 0);
    }
done:
    HUDStatus = bActivate;
}

/* CalcRanking: the override (-1 = none). */
// GLOBAL: BIONICLE 0x605b14
static int RankingOverride = -1;

// FUNCTION: BIONICLE 0x4947d0
int FPSPlayer::CalcRanking(int level_no) {
    int pts;
    int rules;
    LEGOSTATIC *p;

    if (RankingOverride != -1) {
        return RankingOverride;
    }
    rules = Game.LevelsAvailable->RulesType[DAT_0064e274];
    if (level_no > -1) {
        rules = Game.LevelsAvailable->RulesType[level_no];
    }
    switch (rules) {
    case 1:
        pts = 5 - NumMasksLost * 2 - NumDeaths * 3;
        ProcessBossKill();
        ThePickupManager->GetNextUnlockPickup(1);
        while ((p = ThePickupManager->GetNextUnlockPickup(0)) != 0) {
            if (p->BeenCollected != 0 && p->UnlockId >= 0 && p->UnlockId < 100) {
                pts += 10;
            }
        }
        if (CollectedLegoCount >= 300.0f) {
            pts += 5;
        }
        if (CollectedLegoCount >= 500.0f) {
            pts += 5;
        }
        if (CollectedLegoCount >= 750.0f) {
            pts += 5;
        }
        if (CollectedLegoCount >= 1000.0f) {
            pts += 10;
        }
        if (CollectedLegoCount >= 1500.0f) {
            pts += 10;
        }
        if (pts <= 20) {
            return 1;
        }
        if (pts <= 30) {
            return 2;
        }
        return (pts > 50) + 3;
    case 2:
        if (LastDeadCount <= 5) {
            pts = 0;
        } else if (LastDeadCount <= 50) {
            pts = 50;
        } else if (LastDeadCount <= 100) {
            pts = 70;
        } else {
            pts = ((LastDeadCount > 150) - 1 & -40) + 130;
        }
        break;
    case 3:
        if (LastDeadCount <= 5) {
            pts = 0;
        } else if (LastDeadCount <= 50) {
            pts = 50;
        } else if (LastDeadCount <= 75) {
            pts = 70;
        } else {
            pts = ((LastDeadCount > 100) - 1 & -40) + 130;
        }
        break;
    case 4:
        if (LastDeadCount <= 5) {
            pts = 0;
        } else if (LastDeadCount <= 20) {
            pts = 50;
        } else if (LastDeadCount <= 40) {
            pts = 70;
        } else {
            pts = ((LastDeadCount > 55) - 1 & -40) + 130;
        }
        break;
    default:
        pts = 5 - NumMasksLost * 2 - NumDeaths * 3;
        ProcessBossKill();
        ThePickupManager->GetNextUnlockPickup(1);
        while ((p = ThePickupManager->GetNextUnlockPickup(0)) != 0) {
            if (p->BeenCollected != 0 && p->UnlockId >= 0) {
                if (p->UnlockId >= 100) {
                    pts += 7;
                } else {
                    pts += 10;
                }
            }
        }
        if (BossFinalKill != 0) {
            pts += 5;
        }
        if (CollectedLegoCount >= 2500.0f) {
            pts += 5;
        }
        if (CollectedLegoCount >= 5000.0f) {
            pts += 5;
        }
        if (CollectedLegoCount >= 7500.0f) {
            pts += 5;
        }
        if (CollectedLegoCount >= 10000.0f) {
            pts += 10;
        }
        if (CollectedLegoCount >= 15000.0f) {
            pts += 10;
        }
        if (pts <= 50) {
            return 1;
        }
        if (pts <= 70) {
            return 2;
        }
        return (pts > 90) + 3;
    }
    RankingPoints = pts;
    if (pts <= 50) {
        return 1;
    }
    if (pts <= 70) {
        return 2;
    }
    return (pts > 90) + 3;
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
        if (theCreatureManager->BossCreature == 0) {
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
        if (Level != 0 || TheDownloadManager->Weapon.AnimState[5] == 0) {
            Result = 1;
        }
        break;
    }
    return Result;
}

/* ProcessWeapons: the earliest the character change may come after firing. */
// GLOBAL: BIONICLE 0x6059a0
static float FireChangeDelay = 3.0f;

// FUNCTION: BIONICLE 0x4963c0
void FPSPlayer::ProcessWeapons(gamepad_s *GamePad) {
    int Fire;
    GenWeapon *w;
    int i;

    Fire = 0;
    if (GamePad->FirePrimary && BlockFireTimer == 0.0f) {
        Fire = 1;
        if (IdealCharacterChangeTimer != 0.0f && IdealCharacterChangeTimer < FireChangeDelay) {
            IdealCharacterChangeTimer = FireChangeDelay;
        }
    }
    Attack |= Fire;
    w = Weapon[CurrentCharacterSlot] ? Weapon[CurrentCharacterSlot] : Weapon[0];
    if (w != 0 && ProhibitFire == 0) {
        if (w->Attack(Attack, CanIFireYet()) != 0) {
            TheDownloadManager->Weapon.BeginFire(TheDownloadManager->Weapon.GetCurrentSlot());
        }
    }
    for (i = 0; i < 7; i++) {
        if (Weapon[i] != 0) {
            Weapon[i]->Process(i == CurrentCharacterSlot);
        }
    }
    ProcessRecoil();
}

/* ProcessCharacters: how long the character change is held after the weapon is fired. */
// GLOBAL: BIONICLE 0x60599c
static float CharacterChangeDelay = 4.0f;

// FUNCTION: BIONICLE 0x496220
void FPSPlayer::ProcessCharacters(gamepad_s *GamePad) {
    int OldSlot;
    int Slot;
    GenWeapon *w;
    unsigned int Flags;

    OldSlot = CurrentCharacterSlot;
    w = Weapon[OldSlot] ? Weapon[OldSlot] : Weapon[0];
    if (VFX_UsingEditor() == 0) {
        Flags = *(unsigned int *)((char *)this + 0x690);
        if ((Flags & 4) != 0) {
            Slot = 5;
        } else if ((Flags & 8) != 0) {
            Slot = 1;
        } else if ((Flags & 0x10) != 0) {
            Slot = 0;
        } else {
            if (InhibitCharacterChange == 0) {
                if (GamePad->ChangeCharacter && (TheDownloadManager->Toy.Anim_State < 0x16 || TheDownloadManager->Toy.Anim_State > 0x19)) {
                    if (DAT_006509b8 != 0 && *(short *)(DAT_006509b8 + 0xb0) != -1 && IdealCharacterChangeTimer == 0.0f) {
                        Slot = *(short *)(DAT_006509b8 + 0xb0);
                        if (DAT_00652cbc->CurrentCharacterSlot == Slot) {
                            IdealCharacterChangeTimer = CharacterChangeDelay;
                            goto next;
                        }
                    } else {
                        if (IdealCharacterChangeTimer != 0.0f) {
                            IdealCharacterChangeTimer = CharacterChangeDelay;
                        }
next:
                        Slot = GetNextCharacterSlot();
                    }
                    SetupCharacterFromSlot(Slot);
                }
                if (GamePad->NextCharacter && (TheDownloadManager->Toy.Anim_State < 0x16 || TheDownloadManager->Toy.Anim_State > 0x19)) {
                    SetupCharacterFromSlot(GetNextCharacterSlot());
                }
                if (GamePad->PrevCharacter && (TheDownloadManager->Toy.Anim_State < 0x16 || TheDownloadManager->Toy.Anim_State > 0x19)) {
                    Slot = GetPrevCharacterSlot();
                    goto setup;
                }
            }
            goto check;
        }
        if (CurrentCharacterSlot != Slot) {
setup:
            SetupCharacterFromSlot(Slot);
        }
check:
        if (CurrentCharacterSlot != OldSlot) {
            w->FlushPoiTrackingEffects();
            PlaySfxById(SfxIdWearMask, 0);
        }
    }
    if (InhibitCharacterChange != 0) {
        InhibitCharacterChange--;
    }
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

// FUNCTION: BIONICLE 0x4965e0
void FPSPlayer::ProcessCheckpoints(gamepad_s *GamePad) {
    int Prog;
    int i;
    unsigned int Flags;

    Prog = DAT_006517c0->CalcLevelProgress(&Pos, LevelProgressIndx);
    LevelProgressIndx = Prog;
    Flags = *(unsigned int *)((char *)this + 0x690);
    if ((Flags & 0x1c) == 0 && (*(unsigned int *)((char *)this + 0xf30) & 0x18000000) == 0 && *(int *)((char *)this + 0x670) != 0) {
        MaxLevelProgressIndx = Prog;
    } else {
        MinLevelProgressIndx = Prog + 1;
    }
    DAT_006517c0->TestCutsceneTriggerSplines(&Pos);
    if (DAT_006517c0->LevelComplete(&Pos, 1, 0) != 0 && LevelCompleteTimer == 0.0f) {
        LevelCompleteTimer = 5.0f;
        if (ThePickupManager != 0) {
            ThePickupManager->AddPickupsUnlocked();
        }
        TheProfile.AddLegoCollected((int)CollectedLegoCount, 0);
        for (i = 0; i < 13; i++) {
            TheProfile.AddTotalWeaponCreatureKills(i, CreatureWeaponKills[i], 0);
        }
        for (i = 0; i < 3; i++) {
            TheProfile.AddCreatureKills(i, CreatureKills[i], 0);
        }
        TheProfile.AddTotalCreatureKills(TotalCreatureKills, 0);
        DAT_0064e274 = Game.LevelsAvailable->CurrentLevelSlot;
        if (Game.LevelsAvailable->CompletionId[DAT_0064e274] != 0) {
            DAT_0064e1f8[0x4c] = 1;
        }
        DAT_0064e278 = CalcRanking(-1);
        TheProfile.SetLevelCompleted(Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->CurrentLevelSlot], DAT_0064e278, 0);
        if (theGuiMaker != 0) {
            // STRING: BIONICLE 0x5d5278
            theGuiMaker->ActivateWindow("Fadeout_instant", 1);
        }
    }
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

// FUNCTION: BIONICLE 0x4971a0
void FPSPlayer::SetupMasksFromCheckpoint(int Indx) {
    int MaskIndx;
    int InitialMasks;
    int DefaultMask;
    int PirakaType;
    int i;

    MaskIndx = 0;
    InitialMasks = GetCheckpointInitialMasks(Indx);
    DefaultMask = GetCheckpointDefaultMask(Indx);
    for (i = 0; i < 7; i++) {
        TheMasks[i].character = -1;
        ClrAnmMasks[i].active = 0;
        ClrAnmMasks[i].DestOffset = 0.0f;
        ClrAnmMasks[i].timer = 0.0f;
        ClrAnmMasks[i].animSize = 1.0f;
    }
    mScrollOffset = 0.0f;
    if (DefaultMask != -1) {
        TheMasks[0].character = DefaultMask;
        MaskIndx = 1;
    }
    PirakaType = ZonePiraka(-1);
    if (PirakaType != -1) {
        PirakaType -= 6;
        if (PirakaType >= 0 && TheProfile.GetPirakaUnlocked(PirakaType) != 0) {
            InitialMasks |= 0x40;
        }
    } else {
        InitialMasks &= ~0x40;
    }
    if (DAT_0064e1f8[0x51] != 0) {
        InitialMasks &= ~0x40;
    }
    for (i = 0; i < 7; i++) {
        if ((InitialMasks & (1 << i)) != 0) {
            CharacterDeathTime[i] = 0.0f;
            if (TheMasks[0].character != i) {
                TheMasks[MaskIndx].character = i;
                MaskIndx++;
            }
        } else {
            CharacterDeathTime[i] = 1.0f;
        }
    }
    if (TheMasks[0].character != -1) {
        SetupCharacterFromSlot(TheMasks[0].character);
    }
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

/* PickupCounter's tables: the hit counter amounts and the lego values per pickup size. */
// GLOBAL: BIONICLE 0x605a54
static int HitCounterAmount[3] = {1, 10, 100};
// GLOBAL: BIONICLE 0x605a60
static int LegoAmount[3] = {1, 5, 25};
// GLOBAL: BIONICLE 0x605ab8
static float HealthGlowTime = 0.2f;

// FUNCTION: BIONICLE 0x498ab0
void FPSPlayer::PickupCounter(int CounterType, int Indx) {
    int newHealth;
    float _Health;

    switch (CounterType) {
    case 0:
        if (Game.LevelsAvailable->CurrentLevelSlot == 3 || Game.LevelsAvailable->CurrentLevelSlot == 4) {
            TheProfile.AddLegoCollected(1, 1);
        } else {
            CurrentLegoCount += 1.0f;
            CollectedLegoCount += 1.0f;
        }
        PlaySfxById(SfxIdCollectLego, 0);
        break;
    case 1:
        PlaySfxById(SfxIdCollectCanister, 0);
        if (Indx == 0) {
            DAT_006507a8 = 0;
            DAT_006507b0 = 0.9f;
        } else {
            DAT_006507ac = 0;
            DAT_006507b4 = 0.9f;
        }
        if (DAT_006517c0->PendingCanisterCol[0] != 0) {
            DAT_006517c0->CollCannisters += DAT_006517c0->PendingCanisterCol[0];
            DAT_006517c0->PendingCanisterCol[0] = 0;
        }
        if (DAT_006517c0->PendingCanisterCol[1] != 0) {
            DAT_006517c0->CollBonCannisters += DAT_006517c0->PendingCanisterCol[1];
            DAT_006517c0->PendingCanisterCol[1] = 0;
        }
        break;
    case 4:
        CurrentZamorsCount += HitCounterAmount[Indx];
        PlaySfxById(SfxIdCollectHitCounter, 0);
        break;
    case 3:
        if (Game.LevelsAvailable->CurrentLevelSlot == 3 || Game.LevelsAvailable->CurrentLevelSlot == 4) {
            TheProfile.AddLegoCollected(LegoAmount[Indx], 1);
        } else {
            CurrentLegoCount += (float)LegoAmount[Indx];
            CollectedLegoCount += (float)LegoAmount[Indx];
        }
        ZamorWindowActivate();
        FUN_00458ca0();
        PlaySfxById(SfxIdCollectHitCounter, 0);
        break;
    case 2:
        newHealth = (int)PlayerHealth;
        if (Indx != 0) {
            newHealth += MaxHealth;
        } else {
            newHealth += 20;
        }
        PlayerHealth = (float)newHealth > (float)MaxHealth ? (float)MaxHealth : (float)newHealth;
        if (GlowMode == 0) {
            GlowMode = 2;
            GlowModeTimer = HealthGlowTime;
        }
        PlaySfxById(SfxIdCollectHealth, 0);
        break;
    case 5:
        _Health = (float)MaxHealth;
        PlayerHealth = _Health > _Health ? _Health : (float)MaxHealth;
        PickupMask(Indx, 1);
        PlaySfxById(SfxIdWearMask, 0);
        break;
    }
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

// FUNCTION: BIONICLE 0x4990a0
void FPSPlayer::ResetToCheckpoint(char *Name, int KeepMasks) {
    int i;
    int Indx;

    for (i = 0; i < DAT_006517c0->NumCheckpoints; i++) {
        if (NuStrICmp(Name, *(char **)((char *)DAT_006517c0->CheckpointData[i].Bounds + 0x28)) == 0) {
            Indx = i;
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
    }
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
