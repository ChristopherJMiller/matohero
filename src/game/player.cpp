#include <math.h>
#include "gamesys.h"
#include "help.h"
#include "gui/guimaker/guimaker.h"
#include "soundmgr.h"
#include "lev.h"
#include "levelmgr.h"
#include "creaturemgr.h"
#include "terrchar.h"
#include "support.h"
#include "pickup.h"
#include "download.h"
#include "camera.h"

/* game/player.cpp (PS2: Bionicle.ps2/player.cpp): the player, FPSPlayer. PC 0x48e950-0x499150. */

extern CHARACTERATTRIB DAT_0063a7c0[6];
extern GUIMaker *theGuiMaker;
extern SoundManager *theSoundManager;
extern FPSPlayer *DAT_00652cbc;
extern int *DAT_0064dc44;
extern GUIWindow *DAT_00652d00;
extern int DAT_00648c40;
int ZonePiraka(int LevSlot);
extern int LastDeadCount;
extern float DAT_006507a8, DAT_006507ac, DAT_006507b0, DAT_006507b4;
void PulseZamor();
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
extern Profile TheProfile;
extern char *DAT_0064dc80;
extern float DAT_0060598c;
extern float FRAMETIME;
extern float DAT_00652cc8;
extern float DAT_00605974;
extern float DAT_00652cd8;
extern char *DAT_0063a2cc;
extern float CALCPOW_0_2f;
extern "C" int PcInput_PortIsKeyboard(int pad);
extern "C" float NuRandFloat(void);
extern float DAT_00605970;
void NewSeekHalfLife(float *Val, float Target, float PowVal);
void NewSeekHalfLife(VuVec *Val, VuVec *Target, float PowVal);
extern float CALCPOW_0_5f;
void NewSeekHalfLife(short *Ang, short TargAng, float PowVal);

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
    if (Game.DemoPan > 0) {
        return 0;
    }
    if (Game.Field3c0 != 0) {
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
    if (Game.HudOff != 0) {
        return 0;
    }
    return Game.Field438 == 0;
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
        if (Game.GenFlags[0x25] != 0 && CurrentGuiBorder != 0) {
            CurrentGuiBorder->Activate(1);
        }
        // STRING: BIONICLE 0x5d5184
        if ((DAT_00652d00 != 0 || (DAT_00652d00 = theGuiMaker->FindWindow("hex_char", 1)) != 0) && DAT_00652d00->active == 0 && DAT_006517c0->GUIOffCanIActivate("hex_char") != 0 && (DAT_0064dc44 == 0 || (FE_I(0x1a04) != 1 && FE_I(0x1aa4) != 1))) {
            DAT_00652d00->Activate(1);
            DAT_00652d00->Process(FRAMETIME, 1);
        }
        if (RadarWindow != 0) {
            if ((DAT_0064dc44 == 0 || FE_I(0x3018) != 0) && Game.GenFlags[0x24] == 0 && (DAT_006517c0 == 0 || (((char *)DAT_006517c0)[0x988] & 2) == 0) && DAT_006517c0->GUIOffCanIActivate("radar") != 0) {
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
    rules = Game.LevelsAvailable->RulesType[Game.LastLevelPlayed];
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
        RankingPoints = pts;
        if (pts <= 50) {
            return 1;
        }
        if (pts <= 70) {
            return 2;
        }
        return (pts > 90) + 3;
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
        RankingPoints = pts;
        if (pts <= 50) {
            return 1;
        }
        if (pts <= 70) {
            return 2;
        }
        return (pts > 90) + 3;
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
        RankingPoints = pts;
        if (pts <= 50) {
            return 1;
        }
        if (pts <= 70) {
            return 2;
        }
        return (pts > 90) + 3;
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
    if (IsHUDRequired() && Game.HudOff == 0 && ZamorWindow != 0) {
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

    if (Game.GenFlags[0x9b] != 0) {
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

    OldSlot = CurrentCharacterSlot;
    w = Weapon[OldSlot] ? Weapon[OldSlot] : Weapon[0];
    if (VFX_UsingEditor() == 0) {
        if (ClimbWallMode != 0) {
            Slot = 5;
        } else if (WalkWaterMode != 0) {
            Slot = 1;
        } else if (WalkFireMode != 0) {
            Slot = 0;
        } else {
            if (InhibitCharacterChange == 0) {
                if (GamePad->ChangeCharacter && (TheDownloadManager->Toy.Anim_State < 0x16 || TheDownloadManager->Toy.Anim_State > 0x19)) {
                    if (TheHelp != 0 && TheHelp->IdealToa != -1 && IdealCharacterChangeTimer == 0.0f) {
                        Slot = TheHelp->IdealToa;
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
            if (Game.HudOff == 0 && Health < LastHealth) {
                ProcessHitZone();
            }
            if (PlayerHealth <= 0.0f) {
                if (Game.GenFlags[2] != 0) {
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

    Prog = DAT_006517c0->CalcLevelProgress(&Pos, LevelProgressIndx);
    LevelProgressIndx = Prog;
    if (ClimbWallMode == 0 && WalkWaterMode == 0 && WalkFireMode == 0 && (Flags2 & 0x18000000) == 0 && TerrEdgeFlag != 0) {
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
        Game.LastLevelPlayed = Game.LevelsAvailable->CurrentLevelSlot;
        if (Game.LevelsAvailable->CompletionId[Game.LastLevelPlayed] != 0) {
            Game.GenFlags[0x4c] = 1;
        }
        Game.LastLevelCompleted = CalcRanking(-1);
        TheProfile.SetLevelCompleted(Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->CurrentLevelSlot], Game.LastLevelCompleted, 0);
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
        if (TheHelp != 0) {
            TheHelp->PickedMask = Id;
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
    if (Game.GenFlags[10] == 0) {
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
    if (Game.GenFlags[0x51] != 0) {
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
        if (Character == TheMasks[i].character) {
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
int LegoAmount[3] = {1, 5, 25};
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
        PulseZamor();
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

// FUNCTION: BIONICLE 0x48ef20
void FPSPlayer::VortexJump(VuVec *JumpTo) {
    VuVec start;
    VuVec ray;
    VuVec end;
    VuVec off;

    VortexScale = 1.0f;
    start = *JumpTo;
    ray = *(VuVec *)&DAT_00652cbc->TerrChar()->Mtx.m[0][0];
    NuVecNorm((NUVEC *)&ray, (NUVEC *)&ray);
    ray.w = 1.0f;
    off = ray * 0.6f;
    end = start + off;
    VortexJumpStage2 = end;
    DAT_00652cc8 = 0.56666666f;
    VortexJumpTarget = start;
    VortexJumping = 1;
    TheDownloadManager->Toy.toyAnmBeginVortexJump();
}

/* ProcessRadiusChange's tunables (initialised statics). */
// GLOBAL: BIONICLE 0x6059b4
static float WidthNormal = 1.2f;
// GLOBAL: BIONICLE 0x6059b8
static float HeightNormal = 1.7f;
// GLOBAL: BIONICLE 0x6059bc
static float Radius2DNormal = 3.0f;
// GLOBAL: BIONICLE 0x6059c0
static float WidthClimb = 1.12f;
// GLOBAL: BIONICLE 0x6059c4
static float HeightClimb = 1.12f;
// GLOBAL: BIONICLE 0x6059c8
static float CamHeightClimb = 1.2f;

// FUNCTION: BIONICLE 0x48f170
void FPSPlayer::ProcessRadiusChange(gamepad_s *GPad) {
    float DestWidth;
    float DestHeight;
    float CamHeight;
    VuVec DestCamOffset;

    DestWidth = WidthNormal;
    DestHeight = HeightNormal;
    CamHeight = DAT_00605974 * CharAttrib->StandHeight * DeathCamHeightScale;
    if (ClimbWallMode) {
        DestHeight = HeightClimb;
        DestWidth = WidthClimb;
        CamHeight = CamHeightClimb * DeathCamHeightScale;
    }
    NewSeekHalfLife(&Width, DAT_00605974 * DestWidth, CALCPOW_0_5f);
    NewSeekHalfLife(&Height, DAT_00605974 * DestHeight, CALCPOW_0_5f);
    TargetRadiusYScale = Height / Width;
    TerrChar()->SetRadius(Width, TargetRadiusYScale, Radius2DNormal * DAT_00605974);
    CamHeight = CamHeight - TerrChar()->RadiusOffset.y;
    DestCamOffset.x = CamHeight * TerrChar()->Upwards.x;
    DestCamOffset.y = CamHeight * TerrChar()->Upwards.y;
    DestCamOffset.z = CamHeight * TerrChar()->Upwards.z;
    NewSeekHalfLife(&CameraOffset, &DestCamOffset, CALCPOW_0_5f);
}

/* ProcessMegaJump's tunables. */
// GLOBAL: BIONICLE 0x605a4c
static short MegaJumpLookAng = 0x1000;
// GLOBAL: BIONICLE 0x605a50
static float MegaJumpMinVelY = -40.0f;

// FUNCTION: BIONICLE 0x4916b0
void FPSPlayer::ProcessMegaJump(gamepad_s *GPad) {
    TerrainCharacter *Terr = TerrChar();

    if (Terr->JumpClearanceTimer > 0.0f) {
        Terr->JumpClearanceTimer = Terr->JumpClearanceTimer - FRAMETIME;
    } else {
        Terr->JumpClearanceTimer = 0.0f;
    }
    if (TerrEdgeFlag != 0 && Terr->JumpClearanceTimer == 0.0f) {
        if (MegaJump != 0 && TheDownloadManager != NULL) {
            TheDownloadManager->Toy.toyAnmBeginLand();
            if (TheProfile.ToolTips[38] != 0) {
                TheProfile.ToolTips[38] = 0;
            }
            if (TheProfile.ToolTips[39] != 0) {
                TheProfile.ToolTips[39] = 0;
            }
            Terr->Velocity = *(VuVec *)&v000;
        }
        MegaJump = 0;
        MegaJumpVelocity = *(VuVec *)&v000;
    }
    if (MegaJump != 0) {
        BlockFireTimer = DAT_00605970;
        NewSeekHalfLife(&AngX, MegaJumpLookAng, CALCPOW_0_5f);
        if (Terr->Velocity.y < MegaJumpMinVelY) {
            Terr->Velocity.y = MegaJumpMinVelY;
        }
    } else if (TheDownloadManager->Toy.Anim_State >= 0x17 && TheDownloadManager->Toy.Anim_State <= 0x19) {
        TheDownloadManager->Toy.toyAnmBeginLand();
    }
}

/* The default slot table (inline in InitCharacters on the PS2; our name). */
// FUNCTION: BIONICLE 0x48e9b0
void FPSPlayer::ResetCharacterSlots() {
    CharacterSlots[0] = 0;
    CharacterSlots[1] = 1;
    CharacterSlots[2] = 2;
    CharacterSlots[3] = 3;
    CharacterSlots[4] = 4;
    CharacterSlots[5] = 5;
    CharacterSlots[6] = 13;
    CharacterSlots[6] = ZonePiraka(-1);
    if (CharacterSlots[6] == -1) {
        CharacterSlots[6] = 13;
    }
}

/* ProcessFreeLook's tunables. */
// GLOBAL: BIONICLE 0x605a1c
static float FreeLookResetTime = 3.0f;
// GLOBAL: BIONICLE 0x6059dc
static float FreeLookSpeedX = 10923.0f;
// GLOBAL: BIONICLE 0x6059e0
static float FreeLookSpeedY = 10923.0f;
// GLOBAL: BIONICLE 0x605a18
static float MaxLookAngle = 6000.0f;

// FUNCTION: BIONICLE 0x48f370
void FPSPlayer::ProcessFreeLook(gamepad_s *GPad) {
    float LookLeftRight;
    float LookUpDown;
    float AngOffMagSqr;
    float Scale;
    float MaxLookAngSqr;
    float MaxLookAng;
    float Temp;
    int Mode;

    if (MoveState == 0 && GPad->Move == 0.0f && GPad->Turn == 0.0f && (GPad->FreeLookX != 0.0f || GPad->FreeLookY != 0.0f || FreeLookMode == 2)) {
        NextFreeLookMode = 2;
    }
    if (NextFreeLookMode == 0 && CharAttrib->WalkSpeed == 0.0f) {
        NextFreeLookMode = 1;
    }
    if (Game.GenFlags[0xa3] == 0 && (Flags2 & 0x8000000) == 0) {
        NextFreeLookMode = 0;
    }
    if (Game.GenFlags[9] == 0) {
        Mode = ZoomState;
        if ((Mode == 0 || Mode == 3) && (Flags2 & 0x8000000) == 0 && CharAttrib->WalkSpeed != 0.0f) {
            JustEnteredFreeLook = 0;
            NextFreeLookMode = 0;
        }
        if (GPad->FreeLookX == 0.0f && GPad->FreeLookY == 0.0f && (Flags2 & 0x8000000) == 0 && (Mode == 0 || Mode == 3)) {
            if (MoveState == 0) {
                if (ProcessTimer(QuickResetTime)) {
                    DestMasterFreeLookScale = 0.0f;
                }
            } else {
                QuickResetTime = 0.0f;
                DestMasterFreeLookScale = 0.0f;
            }
        } else {
            DestMasterFreeLookScale = 2.0f;
            QuickResetTime = FreeLookResetTime;
        }
        if (DestMasterFreeLookScale > FreeLookScale) {
            NewSeekHalfLife(&MasterFreeLookScale, DestMasterFreeLookScale, CALCPOW_0_05f);
        } else {
            NewSeekHalfLife(&MasterFreeLookScale, DestMasterFreeLookScale, CALCPOW_0_5f);
        }
        if (MasterFreeLookScale > 1.0f) {
            FreeLookScale = 1.0f;
        } else {
            FreeLookScale = MasterFreeLookScale;
        }
    } else if (NextFreeLookMode != 0) {
        FreeLookScale = 1.0f;
    } else {
        FreeLookScale = 0.0f;
    }
    FreeLookMode = NextFreeLookMode;
    NextFreeLookMode = 0;
    if (FreeLookMode == 0 && Game.GenFlags[9] != 0) {
        NewSeekHalfLife(&AngOffX, 0, CALCPOW_0_2f);
        NewSeekHalfLife(&AngOffY, 0, CALCPOW_0_2f);
        AngOffMomX = 0.0f;
        AngOffMomY = 0.0f;
    } else {
        if (Game.GenFlags[0xa3] == 0 && (Flags2 & 0x8000000) == 0) {
            LookUpDown = 1.0f - (1.0f - ZoomLevel) * StraffeScale;
        } else {
            LookUpDown = 1.0f - StraffeScale;
        }
        LookUpDown = LookUpDown * GPad->FreeLookY;
        LookUpDown = LookUpDown * FreeLookScale;
        if (GPad->Move == 0.0f) {
            JustEnteredFreeLook = 0;
        }
        if (JustEnteredFreeLook == 0 && FreeLookMode != 0) {
            LookUpDown = LookUpDown + GPad->Move;
        } else if (InsideContext != 0 && DAT_006517c0->CurrentContextMoveArea != 0 && DAT_006517c0->CurrentContextMoveArea->Type == 1) {
            LookUpDown = DAT_006517c0->CurrentContextMoveAreaFullyEntered * GPad->Move + LookUpDown;
        }
        if (PcInput_PortIsKeyboard(0)) {
            if (LookUpDown > 4.0f) {
                LookUpDown = 4.0f;
            } else if (LookUpDown < -4.0f) {
                LookUpDown = -4.0f;
            }
        } else {
            if (LookUpDown > 1.0f) {
                LookUpDown = 1.0f;
            } else if (LookUpDown < -1.0f) {
                LookUpDown = -1.0f;
            }
        }
        if (Game.GenFlags[9] == 0) {
            LookLeftRight = 0.0f;
        } else {
            LookLeftRight = GPad->FreeLookX * FreeLookScale + GPad->Turn;
            if (LookLeftRight > 1.0f) {
                LookLeftRight = 1.0f;
            } else if (LookLeftRight < -1.0f) {
                LookLeftRight = -1.0f;
            }
        }
        if (TheProfile.Preferences.Field1c == 0) {
            LookUpDown = -LookUpDown;
        }
        Temp = FreeLookSpeedX * ZoomLookScale;
        NewSeekHalfLife(&AngOffMomX, Temp * LookUpDown, CALCPOW_0_1f);
        AngOffX += (short)(FRAMETIME * AngOffMomX);
        Temp = FreeLookSpeedY * ZoomLookScale;
        NewSeekHalfLife(&AngOffMomY, Temp * LookLeftRight, CALCPOW_0_1f);
        AngOffY += (short)(FRAMETIME * AngOffMomY + 0.5f);
        AngOffMagSqr = (float)AngOffX * (float)AngOffX + (float)AngOffY * (float)AngOffY;
        MaxLookAng = MaxLookAngle * ZoomLookScale;
        MaxLookAngSqr = MaxLookAng * MaxLookAng;
        if (AngOffMagSqr > MaxLookAngSqr) {
            Scale = MaxLookAng / NuFsqrt(AngOffMagSqr);
            AngOffX = (short)((float)AngOffX * Scale);
            AngOffY = (short)((float)AngOffY * Scale);
        }
        if (AngX + AngOffX < MaxLookUp) {
            AngOffX = MaxLookUp - AngX;
        } else if (AngX + AngOffX > MaxLookDown) {
            AngOffX = MaxLookDown - AngX;
        }
    }
    if (ChangedTarget != 0 || CurrentTargetId == 0) {
        AngX += AngOffX;
        NuMtxPreRotateY((NUMTX *)&TerrChar()->Mtx, AngOffY);
        AngOffX = 0;
    }
}

// FUNCTION: BIONICLE 0x48f2f0
void FPSPlayer::TintWindowActivate() {
    if (Game.HudOff == 0 && TintWindow != 0) {
        if (theCutSceneManager != 0 && theCutSceneManager->Func_405800() != 0) {
            return;
        }
        TintWindow->Activate(1);
    }
}

/* The look limits for the zoom. */
// GLOBAL: BIONICLE 0x605984
static float MaxLookUpScale = -6400.0f;
// GLOBAL: BIONICLE 0x605988
static float MaxLookDownScale = 6400.0f;

// FUNCTION: BIONICLE 0x48f330
void FPSPlayer::ProcessLookLimits(gamepad_s *GPad) {
    float s;

    s = NuFsqrt(ZoomMagnification);
    MaxLookUp = (short)(MaxLookUpScale * s);
    MaxLookDown = (short)(MaxLookDownScale * s);
}

/* Crouch aim (inline in ProcessMove on the PS2; our name). */
// FUNCTION: BIONICLE 0x48f8d0
void FPSPlayer::ProcessCrouchAim(gamepad_s *GPad) {
    if (GPad->CrouchAim && TerrEdgeFlag != 0) {
        if (CrouchAimMode == 0) {
            JustEnteredFreeLook = 1;
            JustCrouched = 1;
            CrouchAimMode = 1;
        }
    } else {
        CrouchAimMode = 0;
    }
    if (CrouchAimMode != 0) {
        if (GPad->Move == 0.0f) {
            JustCrouched = 0;
        }
    }
    if (CrouchAimMode != 0) {
        NextFreeLookMode = 1;
    }
}

// FUNCTION: BIONICLE 0x492420
void FPSPlayer::ProcessHealthBar() {
    float Ratio;

    Ratio = PlayerHealth / (float)MaxHealth;
    if (Ratio <= 0.0f) {
        HealthBars = 0;
    } else if (Ratio >= 1.0f) {
        HealthBars = 9;
    } else {
        HealthBars = 1 - (int)(Ratio * -9.0f);
    }
}

// FUNCTION: BIONICLE 0x492830
float FPSPlayer::GetHealthNormalised(int characterslot) {
    return PlayerHealth / (float)MaxHealth;
}

// FUNCTION: BIONICLE 0x492840
void FPSPlayer::ProcessPrediction() {
    int Next;

    if (PredictionData[PredictionStart].Time + PredictionStep < Game.LevelTime) {
        Next = PredictionStart + 1;
        PredictionStart = Next;
        if (Next >= 32) {
            PredictionStart = 0;
        }
        PredictionData[PredictionStart].Pos = Pos;
        PredictionData[PredictionStart].Vel = *(VuVec *)&TerrChar()->Velocity;
        PredictionData[PredictionStart].Time = Game.LevelTime;
    }
}

// FUNCTION: BIONICLE 0x492dc0
void FPSPlayer::ProcessCharInst(gamepad_s *GamePad) {
    if (TheDownloadManager != 0 && Game.GenFlags[0x29] == 0) {
        TheDownloadManager->Toy.IdleCamActive = 0;
        TheDownloadManager->Toy.ProcessCharAnim(GamePad);
        if (Game.GenFlags[0x9b] == 0) {
            TheDownloadManager->Weapon.ProcessAnims();
        }
        TheDownloadManager->Toy.ProcessCharInst();
        TheDownloadManager->Face.ProcessCharInst();
        TheDownloadManager->Weapon.ProcessCharInst();
    }
    IsConstracting = 0;
}

/* Frees the weapons and the face window (the destructor calls it; our name). */
// FUNCTION: BIONICLE 0x497a60
void FPSPlayer::FreeWeaponsAndFace() {
    int i;

    for (i = 0; i < 7; i++) {
        if (Weapon[i] != 0) {
            Weapon[i]->UpdateLights();
            Weapon[i] = 0;
        }
        if (Face != 0) {
            if (Face->Cam != 0) {
                delete Face->Cam;
            }
            Face = 0;
        }
    }
}

/* The shoulder camera's base offsets (PS2: DEFAULTBASESHOULDERCAM, BACKTOTHEWALLSHOULDERCAM,
 * CURRENTBASESHOULDERCAM). */
// GLOBAL: BIONICLE 0x605b20
static VuVecData DEFAULTBASESHOULDERCAM_D = {0.375f, 1.0f, -0.25f, 1.0f};
// GLOBAL: BIONICLE 0x605b30
static VuVecData BACKTOTHEWALLSHOULDERCAM_D = {0.5f, 1.2f, -0.5f, 1.0f};
// GLOBAL: BIONICLE 0x652d10
static VuVec CURRENTBASESHOULDERCAM;
#define DEFAULTBASESHOULDERCAM (*(VuVec *)&DEFAULTBASESHOULDERCAM_D)
#define BACKTOTHEWALLSHOULDERCAM (*(VuVec *)&BACKTOTHEWALLSHOULDERCAM_D)

// GLOBAL: BIONICLE 0x605a2c
static float DeathCamDistScale = 2.0f;

// FUNCTION: BIONICLE 0x490690
void FPSPlayer::CalcCameraMtx() {
    VuVec Scale;
    float CamDist;
    weapattrib_s *WAttrib;
    GenWeapon *w;
    int AngOffsetSum;
    VuVec *CamPos;

    Scale.x = 1.0f;
    Scale.y = 1.0f;
    Scale.z = 1.0f / ZoomMagnification;
    Scale.w = 1.0f;
    CamDist = DAT_006517c0->ContextCameraCamDist();
    if (DAT_00652cd8 != 0.0f) {
        CamDist = DAT_00652cd8;
    }
    if (VortexJumping == 0) {
        NuMtxCopy((NUMTX *)&CameraMtx, (NUMTX *)&TerrChar()->Mtx);
        CamPos = (VuVec *)CameraMtx.m[3];
        CamPos->x = CameraOffset.x + CamPos->x;
        CamPos->y = CameraOffset.y + CamPos->y;
        CamPos->z = CameraOffset.z + CamPos->z;
        AngOffsetSum = AngOffX + DeathCamAngX + AngX;
        NuMtxPreRotateX((NUMTX *)&CameraMtx, AngOffsetSum);
        NuMtxCopy((NUMTX *)&OldPreZoomCameraMtx, (NUMTX *)&PreZoomCameraMtx);
        NuMtxCopy((NUMTX *)&PreZoomCameraMtx, (NUMTX *)&CameraMtx);
        if (DeathCamAngZ != 0) {
            NuMtxPreRotateZ((NUMTX *)&CameraMtx, DeathCamAngZ);
        }
        if (Dead != 0) {
            CamDist = (1.0f - DeathEffect) * CamDist + DeathCamDistScale * DeathEffect;
        }
        NuMtxPreScale((NUMTX *)&CameraMtx, (NUVEC *)&Scale);
        w = Weapon[CurrentCharacterSlot];
        if (w != 0) {
            WAttrib = *(weapattrib_s **)((char *)w + 0x610);
        } else {
            WAttrib = 0;
        }
        if (((Camera *)DAT_0063a2cc)->CurrentCamDist < 2.5f && (CurrentCharacterSlot == 0 || CurrentCharacterSlot == 2 || CurrentCharacterSlot == 1)) {
            NewSeekHalfLife(&CURRENTBASESHOULDERCAM, &BACKTOTHEWALLSHOULDERCAM, CALCPOW_0_1f);
        } else {
            NewSeekHalfLife(&CURRENTBASESHOULDERCAM, &DEFAULTBASESHOULDERCAM, CALCPOW_0_1f);
        }
        if (WAttrib != 0 && *(float *)((char *)WAttrib + 0x34) != 0.0f) {
            NewSeekHalfLife(&BaseShoulderCam, (VuVec *)((char *)WAttrib + 0x30), CALCPOW_0_1f);
        } else {
            NewSeekHalfLife(&BaseShoulderCam, &CURRENTBASESHOULDERCAM, CALCPOW_0_1f);
        }
    }
    if (DAT_0063a2cc != 0 && VortexJumping == 0) {
        ((Camera *)DAT_0063a2cc)->UpdatePlayerCamera(this, &UseCamMtx, DAT_00605974 * CamDist, &BaseShoulderCam);
    } else {
        NuMtxCopy((NUMTX *)&UseCamMtx, (NUMTX *)&PreZoomCameraMtx);
    }
}

// FUNCTION: BIONICLE 0x492910
void FPSPlayer::GetPredictedPosition(VuVec &pos, float delay, float amount) {
    float dt;
    float time;
    int ix;
    int PredictionEnd;

    time = Game.LevelTime - delay;
    ix = PredictionStart;
    PredictionEnd = ix + 1;
    if (PredictionEnd > 32) {
        PredictionEnd = 0;
    }
    if (ix != PredictionEnd) {
        do {
            if (PredictionData[ix].Time < time) {
                goto found;
            }
            ix--;
            if (ix < 0) {
                ix = 31;
            }
        } while (ix != PredictionEnd);
        return;
    found:
        dt = Game.LevelTime - PredictionData[ix].Time;
        pos = PredictionData[ix].Pos + PredictionData[ix].Vel * dt * amount;
    }
}

extern int DAT_00652ce8;
extern float DAT_006059e8;

// FUNCTION: BIONICLE 0x492b50
void FPSPlayer::Jump() {
    int TargetId;
    ABILITYTRIGGER *Trigger;
    float Time;
    float Sxz;
    float Ratio;
    VuVec Rel;

    TargetId = AbilityTargetId;
    if (JumpTargetId != 0) {
        TargetId = JumpTargetId;
    }
    JumpTargetId = 0;
    if (TargetId != 0) {
        Trigger = (ABILITYTRIGGER *)((TargetInfo *)TargetId)->DamageFnDataParent;
        if (Trigger == NULL) {
            return;
        }
        MegaJump = 1;
        TerrChar()->JumpClearanceTimer = 0.3f;
        Ratio = Trigger->Mtx.m[2][1] / NuFsqrt(Trigger->Mtx.m[2][2] * Trigger->Mtx.m[2][2] + Trigger->Mtx.m[2][0] * Trigger->Mtx.m[2][0]);
        Rel.x = Trigger->Mtx.m[3][0] - Pos.x;
        Rel.y = Trigger->Mtx.m[3][1] - Pos.y;
        Rel.z = Trigger->Mtx.m[3][2] - Pos.z;
        Rel.x += TerrChar()->RadiusOffset.x;
        Rel.y += TerrChar()->RadiusOffset.y;
        Rel.z += TerrChar()->RadiusOffset.z;
        Sxz = NuFsqrt(Rel.x * Rel.x + Rel.z * Rel.z);
        float Sy = Rel.y;
        if (DAT_00652ce8 != 0) {
            Rel.x = -Rel.x;
            Rel.z = -Rel.z;
            Ratio = -Ratio;
            Sxz = -Sxz;
            Sy = Ratio;
        }
        Time = NuFsqrt(DAT_006059e8 * Sxz * Sxz / ((Sy - Sxz * Ratio) + (Sy - Sxz * Ratio)));
        Ratio = Ratio * Time;
        if (DAT_00652ce8 != 0) {
            Ratio = Sxz / Time * DAT_006059e8 + Ratio;
        }
        Time = Time / Sxz;
        TerrChar()->Velocity.x = Rel.x * Time;
        TerrChar()->Velocity.y = 0.0f * Time;
        TerrChar()->Velocity.z = Time * Rel.z;
        MegaJumpVelocity = TerrChar()->Velocity;
        VuVecScaleAccum(&TerrChar()->Velocity, (VuVec *)&v010, Ratio);
        MegaJumpVelocity = TerrChar()->Velocity;
        ForcedVelocityScale = 0.0f;
        ForcedVelocity = *(VuVec *)&v000;
        TerrChar()->ShouldBeOnGround = 0;
        TerrEdgeFlag = 0;
        if (Trigger->Init != NULL && *(short *)((char *)Trigger->Init + 0x10) != 0) {
            DAT_006517c0->FinishedProgressTask(Trigger);
            JumpNow = 0;
            return;
        }
    } else {
        TheDownloadManager->Toy.toyAnmBeginLand();
    }
    JumpNow = 0;
}

static __inline float ZoomAbs(float f) {
    float result;
    *(int *)&result = *(int *)&f & 0x7fffffff;
    return result;
}

/* ProcessZoomDrift's tunables: the drift's amount and limit (pad, then keyboard), and the
 * timer's base and spread. */
// GLOBAL: BIONICLE 0x605a84
static float ZoomDriftAmountPad = 0.15f;
// GLOBAL: BIONICLE 0x605a88
static float ZoomDriftAmountKey = 0.03f;
// GLOBAL: BIONICLE 0x605a8c
static float ZoomDriftTimerBase = 0.25f;
// GLOBAL: BIONICLE 0x605a90
static float ZoomDriftTimerSpread = 0.5f;
// GLOBAL: BIONICLE 0x605a94
static float ZoomDriftTotalPad = 0.5f;
// GLOBAL: BIONICLE 0x605a98
static float ZoomDriftTotalKey = 0.4f;

// FUNCTION: BIONICLE 0x492130
void FPSPlayer::ProcessZoomDrift(gamepad_s *GPad) {
    float l_DriftMaxAmount;
    float l_ZoomMaxTotalDrift;
    float OldDriftTimer;
    float r;

    if (PcInput_PortIsKeyboard(0) == 0) {
        l_DriftMaxAmount = ZoomDriftAmountPad;
        l_ZoomMaxTotalDrift = ZoomDriftTotalPad;
    } else {
        l_DriftMaxAmount = ZoomDriftAmountKey;
        l_ZoomMaxTotalDrift = ZoomDriftTotalKey;
    }
    if (ScopeOn != 0 && ZoomState == 2) {
        if (GPad->MoveOrFreeLook || GPad->MouseX != 0.0f || GPad->MouseY != 0.0f) {
            ZoomDriftTimer = -(NuRandFloat() * ZoomDriftTimerSpread + ZoomDriftTimerBase);
        }
        OldDriftTimer = ZoomDriftTimer;
        if (ZoomDriftTimer >= 0.0f) {
            ZoomDriftTimer = ZoomDriftTimer - FRAMETIME;
            if (OldDriftTimer >= 0.0f) {
                if (ZoomDriftTimer < 0.0f) {
                    if (ZoomAbs(ZoomDriftAccumulatedX) < l_ZoomMaxTotalDrift) {
                        r = NuRandFloat();
                        ZoomDriftTargetX = r * l_DriftMaxAmount + r * l_DriftMaxAmount - l_DriftMaxAmount;
                    } else {
                        r = NuRandFloat();
                        ZoomDriftTargetX = r * l_DriftMaxAmount;
                        if (ZoomDriftAccumulatedX > 0.0f) {
                            ZoomDriftTargetX = -(r * l_DriftMaxAmount);
                        }
                    }
                    if (ZoomAbs(ZoomDriftAccumulatedY) < l_ZoomMaxTotalDrift) {
                        r = NuRandFloat();
                        ZoomDriftTargetY = r * l_DriftMaxAmount + r * l_DriftMaxAmount - l_DriftMaxAmount;
                    } else {
                        r = NuRandFloat();
                        ZoomDriftTargetY = r * l_DriftMaxAmount;
                        if (ZoomDriftAccumulatedY > 0.0f) {
                            ZoomDriftTargetY = -(r * l_DriftMaxAmount);
                        }
                    }
                    ZoomDriftTimer = NuRandFloat() * ZoomDriftTimerSpread + ZoomDriftTimerBase;
                }
                NewSeekHalfLife(&ZoomDriftCurrentX, ZoomDriftTargetX, CALCPOW_0_5f);
                NewSeekHalfLife(&ZoomDriftCurrentY, ZoomDriftTargetY, CALCPOW_0_5f);
                ZoomDriftAccumulatedX = ZoomDriftAccumulatedX + ZoomDriftCurrentX;
                ZoomDriftAccumulatedY = ZoomDriftCurrentY + ZoomDriftAccumulatedY;
                GPad->FreeLookX = ZoomDriftCurrentX;
                GPad->FreeLookY = ZoomDriftCurrentY;
            }
        } else {
            ZoomDriftTimer = FRAMETIME + ZoomDriftTimer;
            ZoomDriftAccumulatedY = 0.0f;
            ZoomDriftAccumulatedX = 0.0f;
            ZoomDriftTargetY = 0.0f;
            ZoomDriftTargetX = 0.0f;
            ZoomDriftCurrentY = 0.0f;
            ZoomDriftCurrentX = 0.0f;
            if (ZoomDriftTimer > 0.0f) {
                ZoomDriftTimer = 0.0f;
            }
        }
    } else {
        ZoomDriftTimer = 0.0f;
        ZoomDriftTargetX = 0.0f;
        ZoomDriftCurrentX = 0.0f;
        ZoomDriftTargetY = 0.0f;
        ZoomDriftCurrentY = 0.0f;
        ZoomDriftAccumulatedY = 0.0f;
        ZoomDriftAccumulatedX = 0.0f;
    }
}

/* The masks' count after the last reorder and its change (+1 gained, -1 lost, 0 same). */
// GLOBAL: BIONICLE 0x652cf0
int MaskCountChange;
// GLOBAL: BIONICLE 0x652cf4
int MaskCount;

/* Rotates TheMasks to start at Character, keeping the living masks (our name; the PS2 has
 * no such function: its UpdateTheMaskGivenChoice has the same NewMasks[7] local). */
// FUNCTION: BIONICLE 0x492e50
void FPSPlayer::RotateMasksTo(int Character) {
    int NewMasks[7];
    int NumMasks;
    int Indx;
    int i;
    int OldCount;
    int Count;
    int Position;

    Position = -1;
    NumMasks = 0;
    Count = 0;
    for (i = 0; i < 7; i++) {
        if (Character == TheMasks[i].character) {
            Position = i;
            break;
        }
    }
    Indx = Position;
    if (Indx >= 7) {
        Indx = Indx - 7;
    }
    for (i = 0; i < 7; i++) {
        if (TheMasks[Indx].character != -1 && CharacterDeathTime[TheMasks[Indx].character] == 0.0f) {
            NewMasks[NumMasks] = TheMasks[Indx].character;
            NumMasks++;
        }
        Indx++;
        if (Indx >= 7) {
            Indx -= 7;
        }
    }
    for (i = 0; i < NumMasks; i++) {
        TheMasks[i].character = NewMasks[i];
    }
    for (; i < 7; i++) {
        TheMasks[i].character = -1;
    }
    for (i = 0; i < 7; i++) {
        if (TheMasks[i].character > -1) {
            Count++;
        }
    }
    OldCount = MaskCount;
    MaskCount = Count;
    if (MaskCount > OldCount) {
        MaskCountChange = 1;
    } else {
        MaskCountChange = (MaskCount >= OldCount) - 1;
    }
}

/* ProcessMasks's copy of the mask order from the last frame. */
// GLOBAL: BIONICLE 0x652c90
int MaskHistory[7];

// FUNCTION: BIONICLE 0x493080
void FPSPlayer::ProcessMasks(gamepad_s *GamePad) {
    int Count;
    int Pos;
    int i;
    int c;
    float f;
    ANIMMASKDATA *a;

    Pos = 0;
    Count = 0;
    if (TheMasks[0].character > -1) {
        Count = 1;
    }
    for (i = 1; i < 7; i++) {
        if (TheMasks[i].character > -1) {
            Count++;
        }
    }
    for (i = 0; i < 7; i++) {
        c = TheMasks[i].character;
        if (c > -1 && ClrAnmMasks[c].active != 0) {
            if (MaskCountChange == 1) {
                ClrAnmMasks[c].DestOffset = ClrAnmMasks[TheMasks[i + 1].character].DestOffset - 1.0f;
                mScrollOffset = mScrollOffset - 1.0f;
            } else if (MaskCountChange == -1) {
                ClrAnmMasks[c].DestOffset = 0.0f;
                mScrollOffset = 0.0f;
            }
            Pos = (int)ClrAnmMasks[c].DestOffset;
            break;
        }
    }
    for (i = 0; i < 7; i++) {
        if (ClrAnmMasks[i].active != 2 && (ClrAnmMasks[i].active != -1 || ClrAnmMasks[i].timer == 1.0f)) {
            ClrAnmMasks[i].active = 0;
        }
    }
    for (i = 0; i < 7; i++) {
        if (TheMasks[i].character > -1) {
            a = &ClrAnmMasks[TheMasks[i].character];
            if (a->active != -1 && a->active != 2) {
                a->active = 1;
            }
            if (Count <= MaskCount) {
                if (Count < 3 || MaskHistory[Count - 1] != TheMasks[0].character) {
                    f = (float)Pos;
                } else {
                    f = (float)Pos - (float)Count;
                }
                a->DestOffset = f;
            }
            Pos++;
        }
    }
    NewSeekHalfLife(&mScrollOffset, ClrAnmMasks[TheMasks[0].character].DestOffset, CALCPOW_0_1f);
    for (i = 0; i < 7; i++) {
        MaskHistory[i] = TheMasks[i].character;
        if (ClrAnmMasks[i].active == -1) {
            if (1.0f <= ClrAnmMasks[i].timer) {
                ClrAnmMasks[i].timer = 1.0f;
            } else {
                ClrAnmMasks[i].timer = FRAMETIME + ClrAnmMasks[i].timer;
            }
        }
        if (ClrAnmMasks[i].active == 2) {
            if (1.0f <= ClrAnmMasks[i].timer) {
                ClrAnmMasks[i].timer = 0.0f;
                ClrAnmMasks[i].active = 1;
            } else {
                ClrAnmMasks[i].timer = FRAMETIME + ClrAnmMasks[i].timer;
            }
        }
    }
    MaskCount = Count;
    if (MaskCountChange != 0) {
        MaskCountChange = 0;
    }
}
