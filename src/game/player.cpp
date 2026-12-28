#include <math.h>
#include "gamesys.h"
#include "help.h"
#include "gui/guimaker/guimaker.h"
#include "soundmgr.h"
#include "lev.h"
#include "levelmgr.h"
#include "frontend.h"
#include "creaturemgr.h"
#include "terrchar.h"
#include "support.h"
#include "pickup.h"
#include "download.h"
#include "camera.h"
#include "effectsmgr.h"
#include "GenWeapon.h"
#include "main.h"
#include "Entities/RigidBody.h"
#include "debug.h"
#include "creature.h"
#include "aicreat.h"
#include "scenemgr.h"
#include "scenemgr_raycast.h"
#include "numtx.h"
#include "target.h"
/* The port's level-change lines (docs/linux.md 1.24). Not even included by cl: the include alone changed cl's
 * registers in a function of frontend.cpp. */
#ifdef __clang__
#include "../../port/diag/bh_levlog.h"
#endif

/* game/player.cpp (PS2: Bionicle.ps2/player.cpp): the player, FPSPlayer. PC 0x48e950-0x499150. */

extern CHARACTERATTRIB DAT_0063a7c0[];
extern TargetManager *TheTargetManager;
extern GUIMaker *theGuiMaker;
extern SoundManager *theSoundManager;
extern FPSPlayer *DAT_00652cbc;
extern int LastPlayerSel;
extern int DAT_00652508;
void NuRndrShadowDirCol(NUVEC *lightdir, unsigned int col, float fadedist, float fadefar);
/* The player's HUD material (created at level start; PS2: not a named variable). */
// GLOBAL: BIONICLE 0x652cb8
static NUMTL *DAT_00652cb8;
#include <new>
extern "C" void NuMtlDestroy(NUMTL *mtl);
extern PickupManager *ThePickupManager;
void PulseHeart(int Indx, float Val);
extern int DAT_00652d04;
extern CreatureData CData;
extern "C" unsigned int NuRandInt(void);
int charbaseUpdateInst(CHARINST *i, float time_inc);
extern int *DAT_0064dc44;
extern GUIWindow *DAT_00652d00;
extern bh_intptr_t DAT_00648c40;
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
extern float CALCPOW_0_03f;
extern float CALCPOW_0_25f;
extern "C" {
#include "gamelib/audio.h"
#include "vfx/vfx_sys.h"
extern float NuTrigTable[32768];
void NuEmptyFolded();
void *SetAIMessage(void *sys, char *name, float val, void *message);
float GetAIMessage(void *sys, char *name, void *message);
int NuAtan2D(float dx, float dy);
float NuFsqrt(float f);
}
#define AISYS ((void *)((GameAI *)DAT_0064dc80)->aimessagesys)
#include "gameai.h"
/* GetGoldPrice's price and its step (initialised statics). */
// GLOBAL: BIONICLE 0x6059a4
static float GoldPrice = 650.0f;
// GLOBAL: BIONICLE 0x6059a8
static float GoldPriceStep = 25.0f;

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
inline CHARACTERATTRIB *FPSPlayer::GetCharacterFromSlot(int Slot) {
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
    if (theCutSceneManager != 0 && CinematicInProgress(theCutSceneManager)) {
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
    if (theSoundManager != 0 && theSoundManager->post_cutscene_timer > 0) {
        return 0;
    }
    if (DAT_0064dc44 != 0) {
        if (((FrontEnd *)DAT_0064dc44)->MapRoom.Active != 0) {
            return 0;
        }
        if (((FrontEnd *)DAT_0064dc44)->UnlockRoom.Active != 0) {
            return 0;
        }
        if (((FrontEnd *)DAT_0064dc44)->BossRoom.Active != 0) {
            return 0;
        }
        if (((FrontEnd *)DAT_0064dc44)->ShopRoom.bActive != 0) {
            return 0;
        }
        if (((FrontEnd *)DAT_0064dc44)->CreatureRoom[0].Active != 0) {
            return 0;
        }
        if (((FrontEnd *)DAT_0064dc44)->CreatureRoom[1].Active != 0) {
            return 0;
        }
        if (((FrontEnd *)DAT_0064dc44)->CreatureRoom[2].Active != 0) {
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
        if ((DAT_00652d00 != 0 || (DAT_00652d00 = theGuiMaker->FindWindow("hex_char", 1)) != 0) && DAT_00652d00->active == 0 && DAT_006517c0->GUIOffCanIActivate("hex_char") != 0 && (DAT_0064dc44 == 0 || (((FrontEnd *)DAT_0064dc44)->MapRoom.Active != 1 && ((FrontEnd *)DAT_0064dc44)->UnlockRoom.Active != 1))) {
            DAT_00652d00->Activate(1);
            DAT_00652d00->Process(FRAMETIME, 1);
        }
        if (RadarWindow != 0) {
            if ((DAT_0064dc44 == 0 || ((FrontEnd *)DAT_0064dc44)->OnBeach != 0) && Game.GenFlags[0x24] == 0 && (DAT_006517c0 == 0 || DAT_006517c0->NoRadarSplinesInside == 0) && DAT_006517c0->GUIOffCanIActivate("radar") != 0) {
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
void FPSPlayer::ForceLookAtTarget(bh_intptr_t TargetId) {
    ForcedTargetId = TargetId;
}

// FUNCTION: BIONICLE 0x490670
weapattrib_s *FPSPlayer::GetCurrentWeaponAttrib() {
    GenWeapon *w = Weapon[CurrentCharacterSlot];

    if (w != 0) {
        return w->WeapAttrib;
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
                GoldPrice = (float)((leveldata_s *)DAT_006509e8)->DefaultGoldAmount;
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
        if (MasterRecoilType == 1.0f) {
            SINERECOILANG += FRAMETIME * RecoilThreshHold * 65536.0f;
            NewSeekHalfLife(&RecoilScale, (NuTrigTable[(unsigned short)(int)SINERECOILANG >> 1] + 1.0f) * *Master, CALCPOW_0_05f);
            NewSeekHalfLife(Master, 0.0f, CALCPOW_0_25f);
        } else if (MasterRecoilType == 2.0f) {
            SINERECOILANG += FRAMETIME * RecoilThreshHold * 65536.0f;
            NewSeekHalfLife(&RecoilScale, (NuTrigTable[(unsigned short)(int)SINERECOILANG >> 1] + 1.0f) * *Master, CALCPOW_0_05f);
            NewSeekHalfLife(Master, 0.0f, CALCPOW_0_25f);
        } else {
            NewSeekHalfLife(Master, 0.0f, *RecoilSpeed);
            Scale = &RecoilScale;
            NewSeekHalfLife(Scale, *Master, CALCPOW_0_05f);
            if (RecoilScale > RecoilThreshHold) {
                RecoilScale = RecoilThreshHold;
                if (MasterRecoilScale > RecoilThreshHold) {
                    MasterRecoilScale = RecoilThreshHold;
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
    case 5:
        if (Level != 0 || TheDownloadManager->Weapon.AnimState[5] == 0) {
            Result = 1;
        }
        break;
    case 0:
        Result = 1;
        break;
    case 1:
        Result = 1;
        break;
    case 2:
        Result = 1;
        break;
    case 3:
        Result = 1;
        break;
    case 4:
        Result = 1;
        break;
    default:
        Result = 1;
        break;
    }
    return Result;
}

/* ProcessWeapons: the earliest the character change may come after firing. */
// GLOBAL: BIONICLE 0x6059a0
static float FireChangeDelay = 3.0f;

// FUNCTION: BIONICLE 0x4963c0
void FPSPlayer::ProcessWeapons(gamepad_s *GamePad) {
    int FirePrimary;
    GenWeapon *CurrentWeapon;
    int i;

    if (GamePad->FirePrimary && BlockFireTimer == 0.0f) {
        FirePrimary = 1;
    } else {
        FirePrimary = 0;
    }
    if (FirePrimary) {
        if (IdealCharacterChangeTimer != 0.0f && IdealCharacterChangeTimer < FireChangeDelay) {
            IdealCharacterChangeTimer = FireChangeDelay;
        }
    }
    Attack |= FirePrimary;
    CurrentWeapon = Weapon[CurrentCharacterSlot] ? Weapon[CurrentCharacterSlot] : Weapon[0];
    if (CurrentWeapon != 0 && ProhibitFire == 0) {
        if (CurrentWeapon->Attack(Attack, CanIFireYet()) != 0) {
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
    int prev_character_slot;
    int RequiredSlot;
    GenWeapon *CurrentWeapon;

    prev_character_slot = CurrentCharacterSlot;
    CurrentWeapon = Weapon[prev_character_slot] ? Weapon[prev_character_slot] : Weapon[0];
    if (VFX_UsingEditor() == 0) {
        RequiredSlot = -1;
        if (ClimbWallMode != 0) {
            RequiredSlot = 5;
        } else if (WalkWaterMode != 0) {
            RequiredSlot = 1;
        } else if (WalkFireMode != 0) {
            RequiredSlot = 0;
        }
        if (RequiredSlot == -1) {
            if (InhibitCharacterChange == 0) {
                if (GamePad->ChangeCharacter && (TheDownloadManager->Toy.Anim_State < 0x16 || TheDownloadManager->Toy.Anim_State > 0x19)) {
                    if (TheHelp != 0 && TheHelp->IdealToa != -1 && IdealCharacterChangeTimer == 0.0f) {
                        RequiredSlot = TheHelp->IdealToa;
                        if (DAT_00652cbc->CurrentCharacterSlot == RequiredSlot) {
                            IdealCharacterChangeTimer = CharacterChangeDelay;
                            SetupCharacterFromSlot(GetNextCharacterSlot());
                        } else {
                            SetupCharacterFromSlot(RequiredSlot);
                        }
                    } else {
                        if (IdealCharacterChangeTimer != 0.0f) {
                            IdealCharacterChangeTimer = CharacterChangeDelay;
                        }
                        SetupCharacterFromSlot(GetNextCharacterSlot());
                    }
                }
                if (GamePad->NextCharacter && (TheDownloadManager->Toy.Anim_State < 0x16 || TheDownloadManager->Toy.Anim_State > 0x19)) {
                    SetupCharacterFromSlot(GetNextCharacterSlot());
                }
                if (GamePad->PrevCharacter && (TheDownloadManager->Toy.Anim_State < 0x16 || TheDownloadManager->Toy.Anim_State > 0x19)) {
                    SetupCharacterFromSlot(GetPrevCharacterSlot());
                }
            }
        } else if (CurrentCharacterSlot != RequiredSlot) {
            SetupCharacterFromSlot(RequiredSlot);
        }
        if (CurrentCharacterSlot != prev_character_slot) {
            CurrentWeapon->FlushPoiTrackingEffects();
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

    Prog = DAT_006517c0->CalcLevelProgress(&GetPos(), LevelProgressIndx);
    LevelProgressIndx = Prog;
    if (ClimbWallMode == 0 && WalkWaterMode == 0 && WalkFireMode == 0 && (Flags2 & 0x18000000) == 0 && TerrEdgeFlag != 0) {
        MaxLevelProgressIndx = Prog;
    } else {
        MinLevelProgressIndx = Prog + 1;
    }
    DAT_006517c0->TestCutsceneTriggerSplines(&GetPos());
    if (DAT_006517c0->LevelComplete(&GetPos(), 1, 0) != 0 && LevelCompleteTimer == 0.0f) {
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
    float _Health;

    _Health = (float)MaxHealth;
    PlayerHealth = _Health > _Health ? _Health : (float)MaxHealth;
    CharacterDeathTime[Character] = 0.0f;
    CREATURE_TERRCHAR(this)->Active = 1;
    if (Character != CurrentCharacterSlot && Weapon[Character] != 0) {
        Weapon[Character]->WasDead = 0;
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

/* SetHealth with Regardless set, inlined (its `_Health` parameter is a stack slot; the PS2 lists the
 * inline's `_Health` in PickupCounter, ProcessGoldMode and ProcessPlayerDeath). __forceinline: with
 * __inline MSVC leaves PickupCounter's two uses as calls, and the original has none (0x498c89, 0x498ce2). */
static __forceinline void SetHealthInline(FPSPlayer *p, float _Health) {
    if (_Health > (float)p->MaxHealth) {
        _Health = (float)p->MaxHealth;
    }
    p->PlayerHealth = _Health;
}

// FUNCTION: BIONICLE 0x498ab0
void FPSPlayer::PickupCounter(int CounterType, int Indx) {
    int newHealth;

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
        SetHealthInline(this, (float)newHealth);
        if (GlowMode == 0) {
            GlowMode = 2;
            GlowModeTimer = HealthGlowTime;
        }
        PlaySfxById(SfxIdCollectHealth, 0);
        break;
    case 5:
        SetHealthInline(this, (float)MaxHealth);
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
    TerrChar()->SetMtx(Copy, 0);
    AngX = (short)NuAtan2D(-TerrMtx().m[2][1], NuFsqrt(TerrMtx().m[2][2] * TerrMtx().m[2][2] + TerrMtx().m[2][0] * TerrMtx().m[2][0]));
    LookFloorAngX = AngX;
}

// FUNCTION: BIONICLE 0x4990a0
void FPSPlayer::ResetToCheckpoint(char *Name, int KeepMasks) {
    int i;
    int Indx;

    for (i = 0; i < DAT_006517c0->NumCheckpoints; i++) {
        if (NuStrICmp(Name, DAT_006517c0->CheckpointData[i].Bounds->Name) == 0) {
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
char (*chk_a)[BH_LAYOUT32((int)offsetof(FPSPlayer, OnDeathFlag) == 0x1ed8) ? 1 : -1];
char (*chk_b)[BH_LAYOUT32((int)offsetof(FPSPlayer, TheMasks) == 0x1eec) ? 1 : -1];
char (*chk_c)[BH_LAYOUT32((int)offsetof(FPSPlayer, Weapon) == 0x17f0) ? 1 : -1];
char (*chk_d)[BH_LAYOUT32((int)offsetof(FPSPlayer, PredictionStep) == 0x1e10) ? 1 : -1];
char (*chk_e)[BH_LAYOUT32((int)offsetof(FPSPlayer, AngX) == 0x1e48) ? 1 : -1];
char (*chk_f)[BH_LAYOUT32((int)offsetof(FPSPlayer, ClrAnmMasks) == 0x1f08) ? 1 : -1];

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
#if BH_LEVLOG
    {
        int slot = DAT_0064dc44 != 0 ? ((FrontEnd *)DAT_0064dc44)->MapRoom.vortexChosen : -1;
        VuVec d = start - DAT_00652cbc->GetPos();

        bh_levlog("vortex jump %s: level slot %d %s (MapRoom.vortexChosen), the door %.1f away", VortexJumping != 0 ? "restarted" : "started",
                  slot, bh_levlog_name(slot), sqrt((double)d.x * d.x + (double)d.z * d.z));
    }
#endif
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
    CREATURE_TARGET(this)->RadiusYScale = Height / Width;
    TerrChar()->SetRadius(Width, CREATURE_TARGET(this)->RadiusYScale, Radius2DNormal * DAT_00605974);
    CamHeight = CamHeight - TerrRadiusOffsetY;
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
        PredictionData[PredictionStart].Pos = GetPos();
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
#define DEFAULTBASESHOULDERCAM (*(VuVec *)&DEFAULTBASESHOULDERCAM_D)
/* Starts as the default (a dynamic initialiser, the original's 0x5c6960). */
// GLOBAL: BIONICLE 0x652d10
static VuVec CURRENTBASESHOULDERCAM = DEFAULTBASESHOULDERCAM;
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
            WAttrib = w->WeapAttrib;
        } else {
            WAttrib = 0;
        }
        if (((Camera *)DAT_0063a2cc)->CurrentCamDist < 2.5f && (CurrentCharacterSlot == 0 || CurrentCharacterSlot == 2 || CurrentCharacterSlot == 1)) {
            NewSeekHalfLife(&CURRENTBASESHOULDERCAM, &BACKTOTHEWALLSHOULDERCAM, CALCPOW_0_1f);
        } else {
            NewSeekHalfLife(&CURRENTBASESHOULDERCAM, &DEFAULTBASESHOULDERCAM, CALCPOW_0_1f);
        }
        if (WAttrib != 0 && WAttrib->ShoulderCamBase.y != 0.0f) {
            NewSeekHalfLife(&BaseShoulderCam, &WAttrib->ShoulderCamBase, CALCPOW_0_1f);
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

/* GetPredictedPosition has VuVec's operator* and operator+ expanded in place (the other callers call them). */
static __forceinline VuVec VuVecScaleInl(VuVec &v, float s) {
    VuVec r;
    r.x = v.x * s;
    r.y = v.y * s;
    r.z = v.z * s;
    return r;
}
static __forceinline VuVec VuVecAddInl(VuVec &a, const VuVec &v) {
    VuVec r;
    r.x = v.x + a.x;
    r.y = v.y + a.y;
    r.z = v.z + a.z;
    return r;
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
#ifdef __clang__ /* cl binds the temporary to VuVec & (cmake/clang-compat.h) */
        pos = VuVecAddInl(PredictionData[ix].Pos, VuVecScaleInl(bh_lvalue(VuVecScaleInl(PredictionData[ix].Vel, dt)), amount));
#else
        pos = VuVecAddInl(PredictionData[ix].Pos, VuVecScaleInl(VuVecScaleInl(PredictionData[ix].Vel, dt), amount));
#endif
    }
}

extern int DAT_00652ce8;
extern float DAT_006059e8;

// FUNCTION: BIONICLE 0x492b50
void FPSPlayer::Jump() {
    bh_intptr_t TargetId;
    ABILITYTRIGGER *Trigger;
    float Time;
    float Sxz;
    float Ratio;
    float Uxz;
    float Uy;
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
        Rel.x = Trigger->Mtx.m[3][0] - GetPos().x;
        Rel.y = Trigger->Mtx.m[3][1] - GetPos().y;
        Rel.z = Trigger->Mtx.m[3][2] - GetPos().z;
        Rel.x += TerrChar()->RadiusOffset.x;
        Rel.y += TerrRadiusOffsetY;
        Rel.z += TerrChar()->RadiusOffset.z;
        Sxz = NuFsqrt(Rel.x * Rel.x + Rel.z * Rel.z);
        float Sy;
        if (DAT_00652ce8 != 0) {
            Rel.x = -Rel.x;
            Rel.z = -Rel.z;
            Ratio = -Ratio;
            Sxz = -Sxz;
            Sy = Ratio;
        } else {
            Sy = Rel.y;
        }
        Time = NuFsqrt(DAT_006059e8 * Sxz * Sxz / ((Sy - Sxz * Ratio) + (Sy - Sxz * Ratio)));
        Uy = Ratio * Time;
        if (DAT_00652ce8 != 0) {
            Uy = (Sxz / Time) * DAT_006059e8 + Uy;
        }
        Uxz = Time / Sxz;
        /* The original holds the velocity's address in edi from here (0x492cb5 lea edi,[esi+0x720]) and
         * stores the three components through it (0x492cc1, 0x492ccb, 0x492cd2) before passing it on. */
        VuVec *Vel = &TerrChar()->Velocity;
        Vel->x = Rel.x * Uxz;
        Vel->y = 0.0f * Uxz;
        Vel->z = Uxz * Rel.z;
        MegaJumpVelocity = TerrChar()->Velocity;
        VuVecScaleAccum(Vel, (VuVec *)&v010, Uy);
        MegaJumpVelocity = TerrChar()->Velocity;
        ForcedVelocityScale = 0.0f;
        ForcedVelocity = *(VuVec *)&v000;
        TerrChar()->ShouldBeOnGround = 0;
        TerrEdgeFlag = 0;
        if (Trigger->Init != NULL && Trigger->Init->GameCriticalProgress != 0) {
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
    int i;
    int OldCount;
    int Count;
    int Position;

    Position = -1;
    Count = 0;
    for (i = 0; i < 7; i++) {
        if (Character == TheMasks[i].character) {
            Position = i;
            break;
        }
    }
    NumMasks = 0;
    if (Position >= 7) {
        Position -= 7;
    }
    for (i = 0; i < 7; i++) {
        if (TheMasks[Position].character != -1 && CharacterDeathTime[TheMasks[Position].character] == 0.0f) {
            NewMasks[NumMasks] = TheMasks[Position].character;
            NumMasks++;
        }
        Position++;
        if (Position >= 7) {
            Position -= 7;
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
    int Max;
    int Pos;
    int i;
    int c;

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
    Max = MaskCount;
    for (i = 0; i < 7; i++) {
        if (i >= 7) {
            i -= 7;
        }
        c = TheMasks[i].character;
        if (c > -1) {
            if (ClrAnmMasks[c].active != -1 && ClrAnmMasks[c].active != 2) {
                ClrAnmMasks[c].active = 1;
            }
            if (Max >= Count) {
                ClrAnmMasks[c].DestOffset = (Count > 2 && MaskHistory[Count - 1] == TheMasks[0].character) ? (float)Pos - (float)Count : (float)Pos;
            }
            Pos++;
        }
    }
    NewSeekHalfLife(&mScrollOffset, ClrAnmMasks[TheMasks[0].character].DestOffset, CALCPOW_0_1f);
    for (i = 0; i < 7; i++) {
        MaskHistory[i] = TheMasks[i].character;
        if (ClrAnmMasks[i].active == -1) {
            if (ClrAnmMasks[i].timer < 1.0f) {
                ClrAnmMasks[i].timer = FRAMETIME + ClrAnmMasks[i].timer;
            } else {
                ClrAnmMasks[i].timer = 1.0f;
            }
        }
        if (ClrAnmMasks[i].active == 2) {
            if (ClrAnmMasks[i].timer < 1.0f) {
                ClrAnmMasks[i].timer = FRAMETIME + ClrAnmMasks[i].timer;
            } else {
                ClrAnmMasks[i].timer = 0.0f;
                ClrAnmMasks[i].active = 1;
            }
        }
    }
    MaskCount = Count;
    if (MaskCountChange != 0) {
        MaskCountChange = 0;
    }
}

/* VuVec::Magnitude expanded in place (SSE inline assembly; see creature.cpp). */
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

// FUNCTION: BIONICLE 0x492490
void FPSPlayer::ProcessHitZone() {
    NUVEC endPoint;
    GUIWindow *hitWin;
    float Angle;
    NUVEC corners[4];
    NUVEC midPoint;
    float sin;
    float cos;
    float tx;
    float ty;
    NUVEC centreLine;
    float s;
    float t;

    // STRING: BIONICLE 0x5d51bc
    hitWin = theGuiMaker->CloneWindow(theGuiMaker->FindWindow("hit_zone", 1));
    if (hitWin != 0) {
        VuVec hitVec = LastHitVec;
        {
            float fMag;
            VU_MAGNITUDE(hitVec, fMag)
            hitVec.x = hitVec.x / fMag;
        }
        {
            float fMag;
            VU_MAGNITUDE(hitVec, fMag)
            hitVec.y = hitVec.y / fMag;
        }
        {
            float fMag;
            VU_MAGNITUDE(hitVec, fMag)
            hitVec.z = hitVec.z / fMag;
        }
        {
            VuVec ZLook;
            float hitAngle;
            float lookAngle;

            ZLook.x = CameraMtx.m[2][0];
            ZLook.z = CameraMtx.m[2][2];
            hitAngle = ((float)NuAtan2D(hitVec.x, hitVec.z) * 1.5258789e-05f) * 360.0f;
            lookAngle = ((float)NuAtan2D(ZLook.x, ZLook.z) * 1.5258789e-05f) * 360.0f;
            Angle = (hitAngle - lookAngle) + 180.0f;
        }
        hitWin->aangle[0] = Angle;
        hitWin->aangle[1] = Angle;
        hitWin->aangle[2] = Angle;
        corners[0].x = 0.0f;
        corners[0].y = 0.0f;
        corners[0].z = 0.0f;
        corners[1].x = 640.0f;
        corners[1].y = 0.0f;
        corners[1].z = 0.0f;
        corners[2].x = 640.0f;
        corners[2].y = 480.0f;
        corners[2].z = 0.0f;
        corners[3].x = 0.0f;
        corners[3].y = 480.0f;
        corners[3].z = 0.0f;
        midPoint.x = 320.0f;
        midPoint.y = 240.0f;
        midPoint.z = 0.0f;
        sin = NuTrigTable[((int)((Angle * 0.0027777778f) * 65536.0f) >> 1) & 0x7fff];
        cos = NuTrigTable[((int)(((Angle * 0.0027777778f) * 65536.0f) + 16384.0f) >> 1) & 0x7fff];
        endPoint.z = 0.0f;
        tx = (0.0f * cos - sin * -500.0f) + 320.0f;
        ty = (sin * 0.0f - cos * 500.0f) + 240.0f;
        endPoint.x = tx;
        endPoint.y = ty;
        NuVecSub(&centreLine, &endPoint, &midPoint);
        s = 0.0f;
        {
            int i;
            int B;
            NUVEC Line1;

            for (i = 0; 4 > i; i++) {
                B = i + 1;
                if (i == 3) {
                    B = 0;
                }
                NuVecSub(&Line1, &corners[B], &corners[i]);
                NuLineLineIntersect(&midPoint, &centreLine, &corners[i], &Line1, &s, &t);
                if (t > 0.0f && t <= 1.0f && s > 0.0f && s <= 1.0f) {
                    break;
                }
            }
        }
        if (s > 0.0f && s <= 1.0f) {
            hitWin->ay[0] = s * 500.0f;
        }
        hitWin->Activate(1);
    }
}

int IfEqThenZero(bh_intptr_t &A, bh_intptr_t B);

// FUNCTION: BIONICLE 0x493e60
void FPSPlayer::RemoveTargetIdRef(bh_intptr_t Id) {
    IfEqThenZero(IncidentalTargetId, Id);
    IfEqThenZero(ForcedTargetId, Id);
    IfEqThenZero(CurrentTargetId, Id);
    IfEqThenZero(UseTargetId, Id);
    IfEqThenZero(FireTargetId, Id);
    IfEqThenZero(LastTargetId, Id);
    IfEqThenZero(SniperTargetId, Id);
    IfEqThenZero(LegoTargetId, Id);
    IfEqThenZero(ZoomTargetId, Id);
    if (IfEqThenZero(AbilityTargetId, Id) != 0) {
        AbilityTargetInfo = 0;
    }
}

/* PostFxRender's lights: the toy's lights get this much brighter (the scale), and each
 * colour is at least the floor. */
// GLOBAL: BIONICLE 0x605af8
static float PostFxLightScale = 3.25f;

// FUNCTION: BIONICLE 0x493f60
void FPSPlayer::PostFxRender(int Flags) {
    RTLDATA Rtl;
    int Body;
    int i;

    if (VFX_UsingEditor() == 0 && (theCutSceneManager == 0 || theCutSceneManager->Field0a0 == 0) && Dead == 0 &&
        GlowMode != 0 && DAT_00652d04 == 0 && Game.GenFlags[0x29] == 0) {
        Rtl = TheDownloadManager->Toy.RtlLights;
        Rtl.amb.r = PostFxLightScale * Rtl.amb.r;
        Rtl.amb.g = PostFxLightScale * Rtl.amb.g;
        Rtl.amb.b = PostFxLightScale * Rtl.amb.b;
        if (Rtl.amb.r < 1.1f) {
            Rtl.amb.r = 1.1f;
        }
        if (Rtl.amb.g < 1.1f) {
            Rtl.amb.g = 1.1f;
        }
        if (Rtl.amb.b < 1.1f) {
            Rtl.amb.b = 1.1f;
        }
        Body = TheDownloadManager->Toy.GetCurrentBody();
        TheDownloadManager->Toy.RenderCharInst(0, &Rtl, 1);
        TheDownloadManager->Face.RenderCharInst(0, &Rtl, 1);
        if ((TheDownloadManager->Toy.BodyCharInst[Body]->anim_flags & (1 << CData.AF_DONTDRAWGUN)) == 0) {
            TheDownloadManager->Weapon.RenderCharInst(0, &Rtl, 1);
        }
        if (Body != 0) {
            TheDownloadManager->Spine.RenderCharInst(0, &Rtl, 1);
        }
        if ((Flags & 1) != 0 && Game.WeaponOff[0] == 0) {
            for (i = 0; i < 7; i++) {
                if (Weapon[i] != 0) {
                    Weapon[i]->Render();
                }
            }
        }
    }
}

/* ProcessHealthPulse: how long the health border pulses for, in seconds. */
// GLOBAL: BIONICLE 0x605aec
static float HealthPulseTime = 1.2f;

/* VuVec::Magnitude as an out-of-line function (the exe has one copy, 0x48e980, in player.o's range;
 * download.cpp calls it too). */
// FUNCTION: BIONICLE 0x48e980
float VuVecMagOut(VuVec *v) {
#ifdef __clang__
    return bh_vu_magnitude(v); /* the asm below in C (VuVec.h) */
#else
    float result;

    __asm {
        mov eax, v
        movaps xmm0, [eax]
        mulps xmm0, xmm0
        movaps xmm1, xmm0
        shufps xmm1, xmm1, 0x55
        addss xmm0, xmm1
        movhlps xmm1, xmm0
        addss xmm0, xmm1
        sqrtss xmm0, xmm0
        movss result, xmm0
    }
    return result;
#endif
}

#include "nufloat.h"

/* ProcessContextMovement: how long the input counts as an error after walking into the wrong way. */
// GLOBAL: BIONICLE 0x605980
static float ContextErrorTime = 2.0f;

// FUNCTION: BIONICLE 0x491820
void FPSPlayer::ProcessContextMovement(gamepad_s *GPad) {
    int WasStraffing;
    VuVec *Fwd;
    float Dot;
    float Speed;
    float Scale;
    float FabsDot;
    float Dist;

    WasStraffing = AutoStraffe;
    AutoStraffe = 0;
    ForcedVelocity.x = 0.0f;
    ForcedVelocity.y = 0.0f;
    ForcedVelocity.z = 0.0f;
    ForcedVelocity.w = 1.0f;
    ForcedDirection.x = 0.0f;
    ForcedDirection.y = 0.0f;
    ForcedDirection.z = 0.0f;
    ForcedDirection.w = 1.0f;
    NewSeekHalfLife(&ForcedDirectionScale, 0.0f, CALCPOW_0_1f);
    if ((Flags2 & 0x8000000) != 0) {
        VuVec *Vel;
        Vel = &TerrChar()->TargetMove;

        Vel->x = MagnetisedMtx.m[3][0] - GetPos().x;
        Vel->y = MagnetisedMtx.m[3][1] - GetPos().y;
        Vel->z = MagnetisedMtx.m[3][2] - GetPos().z;
        NextFreeLookMode = 1;
        return;
    }
    VuVec Dir;
    if (DAT_006517c0->ContextMovementDisabled == 0 && DAT_006517c0->CollideWithContextMovement(TerrMtx(), AutoStraffeMtx) != 0) {
        float *Strf = (float *)&AutoStraffeMtx;

        if (WasStraffing == 0 &&
            PreZoomCameraMtx.m[0][2] * Strf[2] + PreZoomCameraMtx.m[0][1] * Strf[1] + Strf[0] * PreZoomCameraMtx.m[0][0] <
                0.866f) {
            ErroredInputTimer = ContextErrorTime;
        }
        if (Game.GenFlags[0xe] != 0) {
            ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)((VuVec *)&AutoStraffeMtx, 0.3f, 0xff0000, 0, 2, 2500.0f);
            ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)((VuVec *)&TerrMtx(), 0.3f, 0xff00, 0, 2, 2500.0f);
            ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)((VuVec *)&AutoStraffeMtx.m[3][0], &GetPos(), 0xff00ff, 0, 2, 2500.0f);
        }
        Fwd = (VuVec *)&AutoStraffeMtx.m[2][0];
        Speed = 10.0f;
        Dot = VuVecDotRel(Fwd, (VuVec *)&AutoStraffeMtx.m[3][0], &GetPos());
        NewSeekHalfLife(&ForcedVelocityScale, 1.0f, CALCPOW_0_1f);
        if (InsideContext == 2) {
            TerrChar()->TargetMove.x = Dot * Fwd->x;
            TerrChar()->TargetMove.y = Fwd->y * Dot;
            TerrChar()->TargetMove.z = Dot * Fwd->z;
        } else {
        if (DAT_006517c0->CurrentContextMoveArea != 0 && 2 == DAT_006517c0->CurrentContextMoveArea->Type) {
            FabsDot = NuFabs(Dot);
            VuVec *V = &TerrChar()->Velocity;
            Dist = VuVecMagOut(V);
            if (Dist > 0.1f) {
                Dist = 1.0f / Dist;
                Dir.x = Dist * V->x;
                Dir.y = Dist * V->y;
                Dir.z = Dist * V->z;
            } else {
                Dir = *(VuVec *)&TerrChar()->Mtx.m[2][0];
            }
            Dist = VuVecDotXZNormFirst(&Dir, Fwd);
            if (FabsDot < 1.0f) {
                Speed = FabsDot * 10.0f;
                if (Speed < 1.0f) {
                    Speed = 1.0f;
                }
            }
            if (DAT_006517c0->CurrentContextMoveArea->ForcedExit != 0) {
                if (Dist <= 0.99f) {
                    Dist = 0.0f;
                }
            } else if (Dist <= 0.1f) {
                Dist = 0.1f;
            }
            if (DAT_006517c0->CurrentContextMoveArea->Backoff == 0) {
                Speed = Dist * Speed;
            }
        }
        if (InsideContext == 0) {
            InsideContext = 1;
        }
        if (Dot > 0.01f) {
            ForcedVelocity.x = Fwd->x * Speed;
            ForcedVelocity.y = Speed * Fwd->y;
            ForcedVelocity.z = Speed * Fwd->z;
        } else if (Dot < -0.01f) {
            Speed = -Speed;
            ForcedVelocity.x = Speed * Fwd->x;
            ForcedVelocity.y = Speed * Fwd->y;
            ForcedVelocity.z = Speed * Fwd->z;
        } else {
            InsideContext = 2;
        }
        }
        AutoStraffe = 1;
        return;
    }
    InsideContext = 0;
    ForcedVelocityScale = 0.0f;
}

/* DropLegoPickups: the factor on the forward vector, as an initialised static. */
// GLOBAL: BIONICLE 0x605ac0
static float DropForwardScale = 1.0f;
/* OnDeath: how long the death takes after losing a mask, and after the last one. */
// GLOBAL: BIONICLE 0x605ac4
static float DeathTimeMaskLost = 2.0f;
// GLOBAL: BIONICLE 0x605ac8
static float DeathTimeFull = 5.0f;
/* DropLegoPickups: the pickups' impulse is the forward vector times this. */
// GLOBAL: BIONICLE 0x605acc
static float DropImpulseScale = 3.0f;
/* OnDeath: the fractions of the Lego and the Zamors dropped, on a full death and on losing a mask. */
// GLOBAL: BIONICLE 0x605ad0
static float LegoDropFull = 0.1f;
// GLOBAL: BIONICLE 0x605ad4
static float ZamorDropFull = 0.1f;
// GLOBAL: BIONICLE 0x605ad8
static float LegoDropMask = 0.1f;
// GLOBAL: BIONICLE 0x605adc
static float ZamorDropMask = 0.05f;

// FUNCTION: BIONICLE 0x493780
void FPSPlayer::DropLegoPickups(int Quantity, int ZamorQuantity) {
    DYNAMICPICKUPINIT Init;
    VuMtx Mtx;
    VuVec Impulse;
    VuMtx *pm1;
    int Zamors[3];
    int i;

    if (GoldMode != 0 || CanGoGold != 0) {
        ZamorWindowActivate();
    }
    NuMtxCopy((NUMTX *)&Mtx, (NUMTX *)&TerrMtx());
    VuVecScaleAccum((VuVec *)&Mtx.m[3][0], (VuVec *)&Mtx.m[2][0], DropForwardScale);
    pm1 = &Mtx;
    Impulse.x = pm1->m[2][0] * DropImpulseScale;
    Impulse.y = pm1->m[2][1] * DropImpulseScale;
    Impulse.z = pm1->m[2][2] * DropImpulseScale;
    Zamors[2] = 0;
    Zamors[1] = 0;
    Zamors[0] = 0;
    Zamors[0] = ZamorQuantity > 15 ? 15 : ZamorQuantity;
    ZamorQuantity -= Zamors[0];
    while (ZamorQuantity >= 100) {
        ZamorQuantity -= 100;
        Zamors[2]++;
    }
    while (ZamorQuantity >= 10) {
        ZamorQuantity -= 10;
        Zamors[1]++;
    }
    Zamors[0] += ZamorQuantity;
    memset(&Init, 0, sizeof(Init));
    Init.Mtx = (VuMtx *)&TerrMtx();
    Init.NumRandomLego = Quantity;
    Init.Radius = CREATURE_TARGET(this)->Radius;
    Init.RadiusYScale = CREATURE_TARGET(this)->RadiusYScale;
    Init.BaseTime = 0.8f * TimeTakesToDie;
    Init.InstantCollect = 0;
    Init.ImpScaleXZMin = 0.3f;
    Init.ImpScaleXZMax = 0.5f;
    Init.ImpScaleYMin = 3.0f;
    Init.ImpScaleYMax = 3.0f;
    Init.BaseImpulse = &Impulse;
    for (i = 0; i < 3; i++) {
        Init.NumZamorSpheres[i] = Zamors[i];
    }
    ThePickupManager->GenerateDynamicEllipse(&Init);
}

/* OnDeath's test that a character other than the current one is still alive. */
#define OTHER_ALIVE(i) (CurrentCharacterSlot != (i) && CharacterDeathTime[i] == 0.0f && CharacterSlots[i] != 13)

// FUNCTION: BIONICLE 0x493910
void FPSPlayer::OnDeath() {
    int LostMask;
    int Zamors;
    int ZamorsLost;
    int Lego;
    int LegoLost;
    int Collected;
    int CollectedLost;
    float ZamorFrac;
    float LegoFrac;

    LostMask = 0;
    if (OTHER_ALIVE(0)) {
        LostMask = 1;
    }
    if (OTHER_ALIVE(1)) {
        LostMask = 1;
    }
    if (OTHER_ALIVE(2)) {
        LostMask = 1;
    }
    if (OTHER_ALIVE(3)) {
        LostMask = 1;
    }
    if (OTHER_ALIVE(4)) {
        LostMask = 1;
    }
    if (OTHER_ALIVE(5)) {
        LostMask = 1;
    }
    if (OTHER_ALIVE(6)) {
        LostMask = 1;
    }
    NumMasksLost++;
    if (LostMask != 0) {
        TimeTakesToDie = DeathTimeMaskLost;
        ZamorFrac = ZamorDropMask;
        LegoFrac = LegoDropMask;
    } else {
        NumDeaths++;
        TimeTakesToDie = DeathTimeFull;
        ZamorFrac = ZamorDropFull;
        LegoFrac = LegoDropFull;
    }
    Zamors = CurrentZamorsCount;
    ZamorsLost = (int)(((float)Zamors + 0.8f) * ZamorFrac);
    if (ZamorsLost > Zamors) {
        ZamorsLost = Zamors;
    }
    LegoLost = (int)((CurrentLegoCount + 0.8f) * LegoFrac);
    Lego = (int)CurrentLegoCount;
    if (LegoLost > Lego) {
        LegoLost = Lego;
    }
    CollectedLost = (int)((CollectedLegoCount + 0.8f) * LegoFrac);
    Collected = (int)CollectedLegoCount;
    if (CollectedLost > Collected) {
        CollectedLost = Collected;
    }
    CurrentZamorsCount = Zamors - ZamorsLost;
    CollectedLegoCount = CollectedLegoCount - (float)CollectedLost;
    CurrentLegoCount = CurrentLegoCount - (float)LegoLost;
    if (DeathTime == 0.0f) {
        DeathTime = 0.01f;
    }
    DropLegoPickups(CollectedLost, ZamorsLost);
    int slot = CurrentCharacterSlot;
    int Full = LostMask == 0;
    ClrAnmMasks[slot].active = -1;
    ClrAnmMasks[slot].timer = 0.0f;
    if (Full != 0) {
        Dead = 1;
        RespawnFullDeath = 1;
        TerrChar()->Active = 0;
        PlaySfxById(SfxIdDeath, 0);
    } else {
        Stunned = 1;
        if (TheHelp != 0) {
            TheHelp->LostMask = 1;
        }
        PlaySfxById(SfxIdLoseMask, 0);
        switch (CurrentCharacterSlot) {
        case 0:
            // STRING: BIONICLE 0x5d5224
            theGuiMaker->ActivateWindow("MaskLostRed", 1);
            break;
        case 2:
            // STRING: BIONICLE 0x5d5214
            theGuiMaker->ActivateWindow("MaskLostGreen", 1);
            break;
        case 1:
            // STRING: BIONICLE 0x5d5204
            theGuiMaker->ActivateWindow("MaskLostBlue", 1);
            break;
        case 3:
            // STRING: BIONICLE 0x5d51f4
            theGuiMaker->ActivateWindow("MaskLostWhite", 1);
            break;
        case 4:
            // STRING: BIONICLE 0x5d51e4
            theGuiMaker->ActivateWindow("MaskLostBrown", 1);
            break;
        case 5:
            // STRING: BIONICLE 0x5d51d4
            theGuiMaker->ActivateWindow("MaskLostBlack", 1);
            break;
        }
    }
    if (TheDownloadManager != 0) {
        TheDownloadManager->Toy.DieExplode(CurrentCharacterSlot, Full);
    }
    CurrentDeathSlot = CurrentCharacterSlot;
}

// FUNCTION: BIONICLE 0x493ca0
void FPSPlayer::ProcessHealthPulse() {
    float Val;

    if (CinematicInProgress(theCutSceneManager)) {
        if (CurrentHealthBorder != 0 && CurrentHealthBorder->active) {
            CurrentHealthBorder->ActivateWithoutAnim(0);
        }
    } else {
        if (Dead == 0) {
            Val = PlayerHealth / (float)MaxHealth;
            if (Val <= 0.2f && HealthPulseTimer <= 0.0f && Val > 0.0f) {
                if (Val > 0.1f) {
                    HealthPulseTimer = HealthPulseTime;
                    PulseHeart(0, 1.0f);
                    SceneMgr->AddTremor(0.2f, 1.0f, 10.0f, GetPos());
                } else {
                    HealthPulseTimer = HealthPulseTime * 0.5f;
                    PulseHeart(0, 1.0f);
                    SceneMgr->AddTremor(0.4f, 1.0f, 10.0f, GetPos());
                }
                if (CurrentHealthBorder != 0 && theGuiMaker != 0) {
                    CurrentHealthBorder->Activate(1);
                }
                if (SfxIdHeartBeat != 0) {
                    PlaySfxById(SfxIdHeartBeat, (NUVEC *)&DAT_00652cbc->CameraMtx.m[3][0]);
                }
            }
        }
        if (HealthPulseTimer <= 0.0f && CurrentHealthBorder != 0 && CurrentHealthBorder->active) {
            CurrentHealthBorder->Activate(0);
        }
        if (HealthPulseTimer >= 0.0f) {
            HealthPulseTimer -= FRAMETIME;
        }
    }
}

/* Render: the debug draws (empty on PC, folded into 0x5af030): a sphere at a point, and a line. */
#define DrawDebugPoint ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugSeg ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)

/* Render: the respawn flash's rate, and the fraction of it that shows the flash. */
// GLOBAL: BIONICLE 0x605af0
static float InvulFlashRate = 6.0f;
// GLOBAL: BIONICLE 0x605af4
static float InvulFlashFrac = 0.5f;

extern float DAT_00604b10;
extern int DAT_00652d08;

// FUNCTION: BIONICLE 0x494140
void FPSPlayer::Render(int Flags) {
    RTLDATA *Rtl;
    RTLDATA LocalRtl;
    int Body;
    int HitFlash;
    NUMTL *FaceMtl;
    NUMTL *ToyMtl;
    int i;
    float f;

    HitFlash = 0;
    Rtl = &TheDownloadManager->Toy.RtlLights;
    if (GameDebug.DrawEnabled != 0) {
        DrawDebugPoint(&GetPos(), 0.5f, 0xff00ff, 1, 1, 2500.0f);
        if (Game.GenFlags[0x9f] != 0) {
            ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)(&GetPos(), TerrChar()->Radius2D, 0xff00ff, 1, 1, 2500.0f);
        }
    }
    if (VFX_UsingEditor() != 0) {
        return;
    }
    if (DAT_00648c40 != 0) {
        return;
    }
    if (Game.DemoPan != 0) {
        return;
    }
    if (theCutSceneManager != 0 && theCutSceneManager->Field0a0 == 3) {
        return;
    }
    if (Dead != 0) {
        return;
    }
    if (DAT_0064dc44 != 0 && ((FrontEnd *)DAT_0064dc44)->ShopRoom.bActive != 0 && ((FrontEnd *)DAT_0064dc44)->ShopRoom.ShopState == 7) {
        return;
    }
    if (DAT_00652d08 != 0) {
        GlowMode = 3;
    }
    if (Game.GenFlags[0x49] == 0) {
        NuRndrShadowDirCol((NUVEC *)&v000, 0, 0, 0);
    }
    if (Game.GenFlags[0x29] == 0) {
        ToyMtl = 0;
        FaceMtl = 0;
        if (RespawnInvulTime != 0.0f) {
            f = InvulFlashRate * RespawnInvulTime;
            if (f - (float)(int)f > InvulFlashFrac) {
                FaceMtl = TheEffectsManager->EffectMtl[9];
                if (RespawnFullDeath != 0) {
                    ToyMtl = FaceMtl;
                }
            }
        }
        if (Game.GenFlags[1] == 0 && DAT_00652d04 == 0 && GlowMode != 0) {
            switch (GlowMode) {
            case 1:
                ToyMtl = TheEffectsManager->EffectMtl[7];
                FaceMtl = ToyMtl;
            default:
                /* Any other non-zero GlowMode also flashes (0x494314: mov eax, 1, no material set). */
                HitFlash = 1;
                break;
            case 3:
                ToyMtl = TheEffectsManager->EffectMtl[0];
                FaceMtl = ToyMtl;
                HitFlash = 1;
                break;
            case 2:
                ToyMtl = TheEffectsManager->EffectMtl[1];
                FaceMtl = ToyMtl;
                HitFlash = 1;
                break;
            }
        }
        if (0 != TheDownloadManager) {
            if (HitFlash != 0) {
                Rtl = &LocalRtl;
                rtlResetEx(Rtl, 1);
                LocalRtl.specular_intensity = DAT_00604b10;
                LocalRtl.amb.r = 2.0f;
                LocalRtl.amb.g = 2.0f;
                LocalRtl.amb.b = 2.0f;
                for (i = 0; i < 3; i++) {
                    LocalRtl.cols[i].b = 0.0f;
                    LocalRtl.cols[i].g = 0.0f;
                    LocalRtl.cols[i].r = 0.0f;
                }
            }
            SetShadow(Rtl, 1);
            TheDownloadManager->Toy.RenderCharInst((NUMTX *)ToyMtl, Rtl, 0);
            if (Stunned == 0) {
                TheDownloadManager->Face.RenderCharInst((NUMTX *)FaceMtl, Rtl, 0);
                Body = TheDownloadManager->Toy.GetCurrentBody();
                if (TheDownloadManager->Toy.BodyCharInst[Body] != 0 &&
                    (TheDownloadManager->Toy.BodyCharInst[Body]->anim_flags & (1 << CData.AF_DONTDRAWGUN)) == 0) {
                    TheDownloadManager->Weapon.RenderCharInst((NUMTX *)ToyMtl, Rtl, 0);
                }
                if (Body != 0) {
                    TheDownloadManager->Spine.RenderCharInst((NUMTX *)ToyMtl, Rtl, 0);
                }
            }
        }
        if ((Flags & 1) != 0 && Game.WeaponOff[0] == 0) {
            for (i = 0; i < 7; i++) {
                if (Weapon[i] != 0) {
                    Weapon[i]->Render();
                }
            }
        }
    }
    if (Game.GenFlags[0x33] != 0 && TerrChar()->Body != 0) {
        TerrChar()->Body->RenderGeoms();
    }
    if (Game.GenFlags[0x32] != 0) {
        VuVec P;
        VuVec D;
        TerrChar()->Render();
        P = GetPos();
        D = PushVel;
        D.Normalise();
        D.x *= 3.0f;
        D.y *= 3.0f;
        D.z *= 3.0f;
        D.x += P.x;
        D.y += P.y;
        D.z += P.z;
        DrawDebugSeg(&P, &D, NuRandInt(), 1, 2, 2500.0f);
    }
    if (Game.GenFlags[0x3a] != 0) {
        VuVec P;
        P = GetPos();
        VuVec Q;
        Q = GetPos() - *(VuVec *)&TerrChar()->Mtx.m[2][0] * 2.0f;
        DrawDebugSeg(&P, &Q, 0x80808080, 1, 2, 2500.0f);
    }
    if (Game.GenFlags[0x3b] != 0) {
        NUVEC P;
        P = CREATURE_LOCATOR(this)->pos;
        DrawDebugPoint((VuVec *)&P, 1.0f, NuRandInt(), 1, 2, 2500.0f);
    }
    DAT_006517c0->SetDefaultComplexShadows();
    ProcessMasks(0);
}

// FUNCTION: BIONICLE 0x493f10
int FPSPlayer::RemoveDependancies(int DepType, bh_intptr_t Id) {
    int Ret;
    int i;

    Ret = 1;
    if (DepType == 1) {
        RemoveTargetIdRef(Id);
    }
    for (i = 0; i < 7; i++) {
        if (Weapon[i] != 0) {
            if (Weapon[i]->RemoveDependancies(DepType, Id) == 0) {
                Ret = 0;
            }
        }
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x4936f0
void FPSPlayer::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    int Status;
    int Required;
    int i;

    if (DAT_00652d00 != 0 && DAT_00652d00->active) {
        Status = 1;
    } else {
        Status = 0;
    }
    HUDStatus = Status;
    Required = IsHUDRequired();
    if (Status != Required) {
        if (Game.Paused() != 0) {
            ActivateHUD(Required != 0, 0);
        } else {
            ActivateHUD(Required != 0, 1);
        }
    }
    for (i = 0; i < 7; i++) {
        if (Weapon[i] != 0) {
            Weapon[i]->ProcessEvenWhenPaused(i == CurrentCharacterSlot);
        }
    }
}

// SYNTHETIC: BIONICLE 0x498930
// FPSPlayer::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x498890
FPSPlayer::~FPSPlayer() {
#if BH_LEVLOG
    if (VortexJumping != 0) {
        bh_levlog("vortex jump ended (VortexJumping %d) with the level: its player freed", VortexJumping);
    }
#endif
    FreeWeaponsAndFace();
    if (DAT_00652cbc == this) {
        DAT_00652cbc = 0;
    }
    if (DAT_00652cb8 != 0) {
        NuMtlDestroy(DAT_00652cb8);
        DAT_00652cb8 = 0;
    }
    if (Face != 0) {
        BaseCamera *Cam = Face->Cam;
        if (Cam != 0) {
            delete Cam;
        }
    }
}

// FUNCTION: BIONICLE 0x498940
FPSPlayer::FPSPlayer(VARIPTR *Buffer, VARIPTR *BufferEnd) : Creature(0, 1) {
    Type = TT_FPSPLAYER;
    DAT_00652cbc = this;
    m_IsPlayer = 1;
    ApiFlags0 |= 0x4002;
    ApiFlags |= 0x1080;
    CurrentGuiBorder = 0;
    CurrentGuiReticle = 0;
    CurrentGuiReticle2 = 0;
    CurrentGuiReticleConstract = 0;
    CurrentGuiReticleJump = 0;
    CurrentGuiReticleLego = 0;
    CurrentGuiReticleShootable = 0;
    CurrentGuiReticleIcon = 0;
    CurrentGuiReticleTIcon = 0;
    GuiLetterbox = 0;
    // STRING: BIONICLE 0x5d54e4
    HurtSfxId = GetSfxId("Hurt");
    Initialise(0, Buffer, BufferEnd);
    HudOffTimer = 1.0f;
}

// FUNCTION: BIONICLE 0x498a40
void FPSPlayer::Reset() {
    if (Game.GenFlags[5] != 0) {
        Game.GenFlags[5] = 1;
    }
    NuMtxCopy((NUMTX *)&TheDownloadManager->Toy.HeadPositionMtx[0], &numtx_identity);
    NuMtxCopy((NUMTX *)&TheDownloadManager->Toy.WeaponPositionMtx[0], &numtx_identity);
    TheDownloadManager->Toy.ResetToy();
    Initialise(1, 0, 0);
    LastCharacterSlot = CurrentCharacterSlot;
}

/* Plays one of the face's animations on the slot's face instance. */
// FUNCTION: BIONICLE 0x4946b0
void FaceInfo::SetAnim(int Anim, int Flags, int Slot) {
    if (Anim != -1 && TheDownloadManager != 0) {
        charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], Anim, Flags);
    }
}

/* The face's idle time (seconds): the next idle change is rand * time + time away. */
// GLOBAL: BIONICLE 0x605afc
static float FaceIdleTime = 30.0f;

/* The pip window's camera: its position is the forward axis times this, and its field of view. */
// GLOBAL: BIONICLE 0x605b00
static float PipPosScale = -1.0f;
// GLOBAL: BIONICLE 0x605b04
static float PipFov = 0.5f;

/* The face's state variables (initialised statics, all -1): which attack, hurt and death
 * animation the current state plays. */
// GLOBAL: BIONICLE 0x605b08
static int FaceAttackType = -1;
// GLOBAL: BIONICLE 0x605b0c
static int FaceHurtType = -1;
// GLOBAL: BIONICLE 0x605b10
static int FaceDeadType = -1;

// FUNCTION: BIONICLE 0x4946e0
void FaceInfo::beginIdle() {
    IdleTimer = (NuRandFloat() * FaceIdleTime) + FaceIdleTime;
    FaceState = 0;
    RandomState = -1;
}

// FUNCTION: BIONICLE 0x494710
void FaceInfo::stateDead(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst) {
    int Anim;

    switch (FaceDeadType) {
    case 0:
        Anim = FaceAttrib->Anim[10];
        if (Anim != -1) {
            if (TheDownloadManager != 0) {
                charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], Anim, 0);
            }
        }
        break;
    case 1:
        Anim = FaceAttrib->Anim[11];
        if (Anim != -1) {
            if (TheDownloadManager != 0) {
                charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], Anim, 0);
            }
        }
        break;
    }
}

// FUNCTION: BIONICLE 0x494de0
void FPSPlayer::SetupCharacterFromSlot(int Slot) {
    int i;

    if (WalkWaterMode == 0 && WalkFireMode == 0) {
        RotateMasksTo(Slot);
        LastPlayerSel = Slot;
        if (SwitchFireTimer < 0.6f) {
            SwitchFireTimer = SwitchFireTimer + 0.18f;
        }
        if (LastPlayerSel == 6) {
            LastPlayerSel = TheDownloadManager->Toy.PirakaCharacterIndx;
        }
        if (CharAttrib != 0 && CharAttrib->WalkSpeed == 0.0f) {
            DestMasterFreeLookScale = 0.0f;
            MasterFreeLookScale = 0.0f;
            FreeLookScale = 0.0f;
        }
        CurrentCharacterSlot = Slot;
        CharAttrib = CharacterSlots[Slot] == 13 ? 0 : &DAT_0063a7c0[CharacterSlots[Slot]];
        if (CurrentGuiBorder != 0) {
            CurrentGuiBorder->Activate(0);
        }
        CurrentGuiBorder = theGuiMaker->FindWindow(CharAttrib->HudBorderName, 1);
        BlockFireTimer = DAT_00605970;
        if (CharAttrib->WalkSpeed == 0.0f) {
            JustEnteredFreeLook = 1;
        }
        ZoomLevel = 0.0f;
        {
            float f = DAT_00605974 * CharAttrib->StandHeight - TerrRadiusOffsetY;
            CameraOffset.x = f * TerrChar()->Upwards.x;
            CameraOffset.y = f * TerrChar()->Upwards.y;
            CameraOffset.z = f * TerrChar()->Upwards.z;
        }
        if (CharacterDeathTime[Slot] != 0.0f) {
            DeathEffect = 1.0f;
        } else {
            DeathEffect = 0.0f;
        }
        if (DAT_00652cbc->Face != 0) {
            DAT_00652cbc->Face->beginIdle();
        }
        for (i = 0; i < 7; i++) {
            if (TheMasks[i].character > -1 && TheMasks[i].character >= 0 && ClrAnmMasks[TheMasks[i].character].active < 0) {
                ClrAnmMasks[i].active = 1;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x494760
void FaceInfo::InitOnce() {
    ((void (*)(NUGSCN *))NuEmptyFolded)(TheEffectsManager->GeneralScene);
    // STRING: BIONICLE 0x5d5244
    NuSpecialFind(TheEffectsManager->GeneralScene, &Window, "windowframe", 0);
    // STRING: BIONICLE 0x5d523c
    NuSpecialFind(TheEffectsManager->GeneralScene, &Clock, "Clock", 0);
    // STRING: BIONICLE 0x5d5230
    NuSpecialFind(TheEffectsManager->GeneralScene, &ClockHand, "ClockHand", 0);
}

/* PS2 member 0x381698 (inline): Width, Height, then the y scale, then SetRadius. */
__inline void FPSPlayer::InitRadius() {
    Width = WidthNormal;
    Height = HeightNormal;
    CREATURE_TARGET(this)->RadiusYScale = HeightNormal / WidthNormal;
    TerrChar()->SetRadius(WidthNormal, HeightNormal / WidthNormal, 0.0f);
}

// FUNCTION: BIONICLE 0x494b20
void FPSPlayer::InitCharacters(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;
    NUMTL *mtl;
    int Slot;
    CHARACTERATTRIB *Attrib;
    FaceInfo *f;

    InFrontEnd = 0;
    if (SoftReset != 2) {
        CharacterSlots[0] = 13;
        if (SoftReset == 0) {
            Weapon[0] = 0;
        }
        CharacterSlots[1] = 13;
        if (SoftReset == 0) {
            Weapon[1] = 0;
        }
        CharacterSlots[2] = 13;
        if (SoftReset == 0) {
            Weapon[2] = 0;
        }
        CharacterSlots[3] = 13;
        if (SoftReset == 0) {
            Weapon[3] = 0;
        }
        CharacterSlots[4] = 13;
        if (SoftReset == 0) {
            Weapon[4] = 0;
        }
        CharacterSlots[5] = 13;
        if (SoftReset == 0) {
            Weapon[5] = 0;
        }
        CharacterSlots[6] = 13;
        if (SoftReset == 0) {
            Weapon[6] = 0;
        }
        CurrentCharacterSlot = 0;
        ResetCharacterSlots();
        RespawnFullDeath = 0;
    }
    if (SoftReset == 0) {
        mtl = NuMtlCreate(1);
        mtl->diffuse.r = 0.5f;
        mtl->diffuse.g = 0.5f;
        mtl->diffuse.b = 0.5f;
        DAT_00652cb8 = mtl;
        mtl->alpha = 1.0f;
        mtl->attrib.alpha = 0;
        mtl->attrib.cull = 2;
        mtl->attrib.zmode = 3;
        mtl->attrib.colour = 1;
        NuMtlUpdate(mtl);
        for (i = 0; i < 7; i++) {
            Slot = i;
            if (i == -1) {
                Slot = CurrentCharacterSlot;
            }
            Slot = CharacterSlots[Slot];
            if (Slot != 13 && (Attrib = &DAT_0063a7c0[Slot]) != 0) {
                if (Weapon[i] == 0) {
                    GenWeapon *w = new (1) GenWeapon(i);
                    Weapon[i] = w;
                }
                if (Weapon[i] != 0) {
                    Weapon[i]->Reset();
                    Weapon[i]->InitWeapon(&Attrib->NewWeaponAttrib[i < 6 ? TheProfile.GetToaWeaponLevel(i) : 0]);
                }
            }
        }
    } else {
        for (i = 0; i < 7; i++) {
            if (Weapon[i] != 0) {
                Weapon[i]->Reset();
            }
            f = Face;
            if (f != 0) {
                f->Hurt = 0;
                f->Dead = 0;
                f->Attack = 0;
                f->IdleTimer = 0.0f;
                f->RandomState = -1;
                f->FaceState = 0;
                rtlResetEx(&f->RtlLights, 1);
            }
        }
    }
    InitRadius();
    if (DAT_006517c0 != 0) {
        DAT_006517c0->m_GoldModeOffMsg = NULL;
        DAT_006517c0->m_BossKilledMsg = NULL;
    }
}

/* Initialise's tunables (initialised statics). */
// GLOBAL: BIONICLE 0x605990
static float EdgeHitTimerInit = 1.0f;
// GLOBAL: BIONICLE 0x605994
static float ZoomTargetDistInit = 20.0f;
// GLOBAL: BIONICLE 0x60597c
static float RespawnInvulInit = 3.0f;

// FUNCTION: BIONICLE 0x497b50
void FPSPlayer::Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int i;
    int Found;
    int FrontEndFlag;

    GoldModePrice = GetGoldPrice();
    CharacterPlayerScale = 1.0f;
    MegaJumpSafety1 = 0.0f;
    MegaJumpSafety2 = 0.0f;
    RecoilScale = 0.0f;
    MasterRecoilScale = 0.0f;
    RecoilThreshHold = 0.0f;
    RecoilSpeed = 0;
    InitCharacters(SoftReset, Buffer, BufferEnd);
    InhibitCharacterChange = 0;
    IdealCharacterChangeTimer = 0.0f;
    InhibitStrafe = 0;
    SwitchFireTimer = 0.0f;
    if (ThePickupManager != 0) {
        ParentData Parent;

        Parent.Pntr = this;
        Parent.Type = PARENT_PLAYER;
        ThePickupManager->RemoveMyDynDebris(&Parent);
    }
    CREATURE_TARGET(this)->Parent.Pntr = this;
    CREATURE_TARGET(this)->Parent.Type = PARENT_PLAYER;
    ClimbWallModeEnterTimer = 0.0f;
    TerrChar()->Active = 1;
    GlowMode = 0;
    GuarenteeBossFinishTimer = 0.0f;
    ActivateLevelCompleteFlagTimer = 0.0f;
    if (SoftReset == 0 && Face != 0) {
        Face->InitOnce();
    }
    if (theGuiMaker != 0) {
        // STRING: BIONICLE 0x5d5488
        theGuiMaker->ActivateWindow("WellDone", 0);
        // STRING: BIONICLE 0x5d547c
        theGuiMaker->ActivateWindow("GameOver", 0);
        // STRING: BIONICLE 0x5d5468
        theGuiMaker->FindWindow("HealthBorderPulse", 0);
    }
    for (i = 0; i < 7; i++) {
        EdgeNormal[i] = *(VuVec *)&v000;
        EdgeHitTimer[i] = EdgeHitTimerInit;
    }
    if (DAT_006517c0 != 0) {
        DAT_006517c0->CurrentContextMoveArea = NULL;
    }
    FireTargetTimer = 0.0f;
    LegoTargetTimer = 0.0f;
    ClimbStrafeMode = 0;
    JumpTargetId = 0;
    ZoomTargetId = 0;
    ZoomTargetVec = *(VuVec *)&v000;
    ZoomLevel = 0.0f;
    FreeLookScale = 0.0f;
    MasterFreeLookScale = 0.0f;
    DestMasterFreeLookScale = 0.0f;
    FullClimbMode = 0;
    MegaJump = 0;
    MegaJumpVelocity = *(VuVec *)&v000;
    CurrentAbilityTrigger = 0;
    ClimbAbilityTrigger = 0;
    JumpNow = 0;
    MoveState = 0;
    InvulnerabilityTime = DAT_0060598c;
    ZoomState = 0;
    ZoomMagnification = 1.0f;
    ZoomLookScale = 1.0f;
    ZoomOutScale = 1.0f;
    ZoomTargetDistZ = ZoomTargetDistInit;
    SubTargetId = 0;
    OffGroundTimer = 0.0f;
    LevelCompleteTimer = 0.0f;
    AutoStraffe = 0;
    NuMtxSetIdentity((NUMTX *)&AutoStraffeMtx);
    StrafeOn = 0;
    ForcedTargetId = 0;
    TargetWidth = 0.2f;
    if (CurrentDeathSlot == -1 || SoftReset != 2) {
        DeathCamAngX = 0;
        DeathCamAngZ = 0;
        DeathCamHeightScale = 1.0f;
        DeathTime = 0.0f;
    }
    TurnSpeedScale = 1.0f;
    AbilityWeaponHeldTimer = 0.0f;
    ErroredInputTimer = 0.0f;
    JustEnteredFreeLook = 0;
    InsideContext = 0;
    ForcedDirectionScale = 0.0f;
    ForcedDirection.Set(0.0f, 0.0f, 0.0f);
    ForcedVelocityScale = 0.0f;
    ForcedVelocity.Set(0.0f, 0.0f, 0.0f);
    Resolved.Set(0.0f, 0.0f, 0.0f);
    TerrChar()->EdgeCollision = 1;
    JustJumpHeld = 0;
    CrouchAimMode = 0;
    FreeLookMode = 0;
    NextFreeLookMode = 0;
    GlideMode = 0;
    AngX = 0;
    LookTargetsAngX = 0;
    LookFloorAngX = 0;
    AngMomY = 0.0f;
    AngMomX = 0.0f;
    KillCount = 0;
    TargetLookAngX = 0;
    PendingLevelSelect = 0;
#if BH_LEVLOG
    /* 0: a new player, whose fields hold nothing yet */
    if (SoftReset != 0 && VortexJumping != 0) {
        bh_levlog("vortex jump cleared (VortexJumping %d) by FPSPlayer::Initialise(%d): %s", VortexJumping, SoftReset,
                  SoftReset == 1 ? "FPSPlayer::Reset" : "FPSPlayer::ResetToMtx (a respawn, a checkpoint, the debug menu)");
    }
#endif
    VortexJumping = 0;
    CurrentTargetId = 0;
    LastTargetId = 0;
    UseTargetId = 0;
    SniperTargetId = 0;
    FireTargetId = 0;
    LegoTargetId = 0;
    AbilityTargetId = 0;
    IncidentalTargetId = 0;
    TargetHeldTime = 0.0f;
    TargetNotPressedTime = 0.0f;
    TargetLocked = 0;
    StraffeScale = 0.0f;
    ProhibitFire = 0;
    LockedToLego = 0;
    unk690 |= 1;
    TerrChar()->SimulateStepHeight = 0.4f;
    NumPossibleTargets = 0;
    IsConstracting = 0;
    Hurt = 0;
    Dead = 0;
    Stunned = 0;
    Attack = 0;
    DizzyTimer = 0.0f;
    DizzyNowTimer = 0.0f;
    MaxLookUp = (short)MaxLookUpScale;
    MaxLookDown = (short)MaxLookDownScale;
    ZoomDriftTimer = 0.0f;
    ZoomDriftTargetX = 0.0f;
    ZoomDriftCurrentX = 0.0f;
    ZoomDriftTargetY = 0.0f;
    ZoomDriftCurrentY = 0.0f;
    // STRING: BIONICLE 0x5d5454
    SfxIdCollectLego = GetSfxId("ui_technics_count");
    // STRING: BIONICLE 0x5d5448
    SfxIdCollectHealth = GetSfxId("ui_health");
    // STRING: BIONICLE 0x5d5438
    SfxIdCollectMask = GetSfxId("ui_mask_collect");
    // STRING: BIONICLE 0x5d5428
    SfxIdWearMask = GetSfxId("ui_mask_wear");
    // STRING: BIONICLE 0x5d5418
    SfxIdCollectSilverGold = GetSfxId("pu_silvergold");
    // STRING: BIONICLE 0x5d5410
    SfxIdCollectBlue = GetSfxId("pu_blue");
    SfxIdCollectHitCounter = GetSfxId("pu_counter");
    // STRING: BIONICLE 0x5d53fc
    SfxIdCollectCanister = GetSfxId("ui_canister_collect");
    // STRING: BIONICLE 0x5d53f0
    SfxIdHeartBeat = GetSfxId("HeartBeat");
    // STRING: BIONICLE 0x5d53e4
    SfxIdGoldMode = GetSfxId("ui_GoldMode");
    // STRING: BIONICLE 0x5d53d8
    SfxIdLoseMask = GetSfxId("ui_masklose");
    // STRING: BIONICLE 0x5d53c8
    SfxIdDeath = GetSfxId("en_dest_small");
    // STRING: BIONICLE 0x5d53b8
    SfxIdCheckpoint = GetSfxId("ui_checkpoint");
    ScopeOn = 0;
    if (theGuiMaker != 0) {
        theGuiMaker->ActivateWindow("Scope", 0);
    }
    leveldata_s *Level = (leveldata_s *)DAT_006509e8;

    if (Level != 0) {
        NUHSPECIAL Special;
        VuMtx Mtx;

        if (((DAT_0064dc44 != 0 && ((FrontEnd *)DAT_0064dc44)->MainHub != 0) || Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed] != 0)) {
            if (Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed] == 0) {
                FrontEndFlag = 0;
                if (DAT_0064dc44 != 0) {
                    FrontEndFlag = ((FrontEnd *)DAT_0064dc44)->NewSessionStart;
                }
                if (Game.LastLevelCompleted != 0) {
                    TheProfile.ToolTips[52] = 1000;
                    TheProfile.LvlsCompSinceShop = TheProfile.LvlsCompSinceShop + 1;
                }
                if (Game.QuitFlag3c4 == 0) {
                    if (FrontEndFlag == 0) {
                        if (((FrontEnd *)DAT_0064dc44)->MainHub != 0 && Game.FrontEndEnterLocation == 3) {
                            // STRING: BIONICLE 0x5d53a8
                            Found = NuSpecialFind(Level->Scene, &Special, "StartPosBonus", 0);
                            if (Found != 0) {
                                goto SetSpecialMtx;
                            }
                            if (Game.QuitFlag3c4 != 0) {
                                goto DefaultMtx;
                            }
                            Level = (leveldata_s *)DAT_006509e8;
                        }
                        // STRING: BIONICLE 0x5d5398
                        Found = NuSpecialFind(Level->Scene, &Special, "StartPosLevels", 0);
                        if (Found == 0) {
                            goto DefaultMtx2;
                        }
                        Mtx = *(VuMtx *)NuSpecialGetMtx(&Special);
                        TerrChar()->SetMtx(Mtx, 0);
                        goto SetAng;
                    }
                    goto StartPos;
                }
                if (FrontEndFlag == 0) {
                    goto DefaultMtx;
                }
            StartPos:
                Found = NuSpecialFind(Level->Scene, &Special, "StartPos", 0);
                if (Found == 0) {
                    goto DefaultMtx2;
                }
                Mtx = *(VuMtx *)NuSpecialGetMtx(&Special);
                TerrChar()->SetMtx(Mtx, 0);
                goto SetAng;
            }
            // STRING: BIONICLE 0x5d5388
            Found = NuSpecialFind(Level->Scene, &Special, "startposBonus", 0);
            if (Found == 0) {
                goto DefaultMtx;
            }
        SetSpecialMtx:
            Mtx = *(VuMtx *)NuSpecialGetMtx(&Special);
            TerrChar()->SetMtx(Mtx, 0);
        } else {
        DefaultMtx2:
            Level = (leveldata_s *)DAT_006509e8;
        DefaultMtx:
            TerrChar()->SetMtx(Level->StartMtx, 0);
        }
    SetAng:
        AngX = (short)NuAtan2D(-TerrMtx().m[2][1], NuFsqrt(TerrMtx().m[2][2] * TerrMtx().m[2][2] + TerrMtx().m[2][0] * TerrMtx().m[2][0]));
        LookFloorAngX = AngX;
    }
    TerrChar()->Initialise(FPSPLAYER_CREATURE(this), 40.0f, 0.8f, 1.0f, 0);
    TerrChar()->Activate();
    TargetTimer = 0.0f;
    TargetScale = 0.0f;
    TargetSweet = 0;
    TargetSweetMet = 0;
    bProcessOnFlag = 1;
    ApiDead = 0;
    ApiFlags |= 0x1000;
    Flags2 &= 0xe7ffffff;
    CREATURE_TERRCHAR(this)->ParentPlayer = this;
    BlockFireTimer = 0.0f;
    if (SoftReset != 2) {
        BaseShoulderCam = *(VuVec *)&DEFAULTBASESHOULDERCAM;
        MagnetisedErrorVal = 0.0f;
        StaticMaskCollected = 0;
        GoldMode = 0;
        CanGoGold = 0;
        LevelProgressIndx = -1;
        MaxLevelProgressIndx = -1;
        MinLevelProgressIndx = -1;
        HealthBars = 9;
        Health = MaxHealth;
        {
            float Health = (float)MaxHealth;
            if (Health > (float)MaxHealth) Health = (float)MaxHealth;
            PlayerHealth = Health;
        }
        for (i = 0; i < 7; i++) {
            CharacterDeathTime[i] = 0.0f;
            CharacterPendingResurrection[i] = 0;
        }
        DeathEffect = 0.0f;
        CreatureWeaponKills[0] = 0;
        CreatureWeaponKills[1] = 0;
        CreatureWeaponKills[2] = 0;
        CreatureWeaponKills[3] = 0;
        CreatureWeaponKills[4] = 0;
        CreatureWeaponKills[5] = 0;
        CreatureWeaponKills[6] = 0;
        CreatureWeaponKills[7] = 0;
        CreatureWeaponKills[8] = 0;
        CreatureWeaponKills[9] = 0;
        CreatureWeaponKills[10] = 0;
        CreatureWeaponKills[11] = 0;
        CreatureWeaponKills[12] = 0;
        CreatureKills[0] = 0;
        CreatureKills[1] = 0;
        CreatureKills[2] = 0;
        TotalCreatureKills = 0;
        CurrentLegoCount = 0.0f;
        CollectedLegoCount = 0.0f;
        CurrentZamorsCount = 0;
        CurrentCharacterSlot = 0;
        NumMasksLost = 0;
        NumDeaths = 0;
        BossFinalKill = 0;
        if (theGuiMaker != 0) {
            if (Game.GenFlags[0x65] != 0) {
                // STRING: BIONICLE 0x5d537c
                ZamorWindow = theGuiMaker->FindWindow("hero_bar", 1);
            } else {
                // STRING: BIONICLE 0x5d5370
                ZamorWindow = theGuiMaker->FindWindow("zamor_bar", 1);
            }
            // STRING: BIONICLE 0x5d5368
            RadarWindow = theGuiMaker->FindWindow("Radar", 1);
            // STRING: BIONICLE 0x5d535c
            TintWindow = theGuiMaker->FindWindow("tint_screen", 1);
            // STRING: BIONICLE 0x5d534c
            CanistWinGold = theGuiMaker->FindWindow("Canister_gold", 1);
            // STRING: BIONICLE 0x5d533c
            CanistWinSilv = theGuiMaker->FindWindow("Canister_silver", 1);
        }
        // STRING: BIONICLE 0x5d532c
        CharacterAliveIcons[0] = theGuiMaker->FindWindowIncChildren("char_red_button");
        // STRING: BIONICLE 0x5d5318
        CharacterAliveIcons[1] = theGuiMaker->FindWindowIncChildren("char_blue_button");
        // STRING: BIONICLE 0x5d5304
        CharacterAliveIcons[2] = theGuiMaker->FindWindowIncChildren("char_green_button");
        // STRING: BIONICLE 0x5d52f0
        CharacterAliveIcons[3] = theGuiMaker->FindWindowIncChildren("char_white_button");
        // STRING: BIONICLE 0x5d52dc
        CharacterAliveIcons[4] = theGuiMaker->FindWindowIncChildren("char_brown_button");
        // STRING: BIONICLE 0x5d52c8
        CharacterAliveIcons[5] = theGuiMaker->FindWindowIncChildren("char_black_button");
        if (TheProfile.GetPrefWideScreen() != 0) {
            // STRING: BIONICLE 0x5d52b8
            GuiLetterbox = theGuiMaker->FindWindowIncChildren("letterboxtiny");
        } else {
            // STRING: BIONICLE 0x5d52ac
            GuiLetterbox = theGuiMaker->FindWindowIncChildren("letterbox");
        }
    }
    PredictionStep = 0.1f;
    PredictionStart = 0;
    memset(PredictionData, 0, sizeof(PredictionData));
    Game.CameraShake = 0.0f;
    *(VuVec *)LastSafeMtx.m[0] = *(VuVec *)TerrMtx().m[0];
    *(VuVec *)LastSafeMtx.m[1] = *(VuVec *)TerrMtx().m[1];
    *(VuVec *)LastSafeMtx.m[2] = *(VuVec *)TerrMtx().m[2];
    *(VuVec *)LastSafeMtx.m[3] = *(VuVec *)TerrMtx().m[3];
    if (SoftReset != 2) {
        SetupMasksFromCheckpoint(-2);
    }
    if (TheDownloadManager != 0) {
        TheDownloadManager->Toy.toyAnmBeginIdle();
    }
    HealthPulseTimer = 0.0f;
    GoldPulseTimer = 0.0f;
    CurrentHealthBorder = theGuiMaker->FindWindow("HealthBorderPulse", 1);
    if (SoftReset == 2) {
        RespawnInvulTime = RespawnInvulInit;
    }
    TurnPredictionSpeedFast = 0.0f;
    TurnPredictionSpeedSlow = 0.0f;
    if (SoftReset != 2) {
        CurrentDeathSlot = -1;
    }
}

// FUNCTION: BIONICLE 0x497520
void FaceInfo::ManagePipWindow() {
    PIPWINDOWREQ Req;
    VuMtx Mtx;

    Req.UniqueId = (bh_intptr_t)this;
    Req.OwnerId = (bh_intptr_t)this;
    Req.Flags = 4;
    Req.Cam = Cam;
    Req.SpecificThing = DAT_00652cbc;
    ThePicInPic.RequestPipWindow(&Req);
    NuMtxCopy((NUMTX *)&Mtx, &numtx_identity);
    Mtx.m[3][0] = PipPosScale * Mtx.m[2][0];
    Mtx.m[3][1] = PipPosScale * Mtx.m[2][1];
    Mtx.m[3][2] = PipPosScale * Mtx.m[2][2];
    *(VuMtx *)Cam->NuCam = Mtx;
    Cam->NuCam->fov = PipFov;
}

// FUNCTION: BIONICLE 0x4975c0
void FaceInfo::stateIdle(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst) {
    if (IdleTimer > 0.0f) {
        IdleTimer -= FRAMETIME;
    }
    if (IdleTimer <= 0.0f) {
        if (RandomState == -1) {
            RandomState = NuRandInt() % 3;
        } else if (CharInst->cur_state.cycle_time == 1.0f) {
            beginIdle();
            return;
        }
        switch (RandomState) {
        case 0:
            SetAnim(FaceAttrib->Anim[5], 0, Slot);
            break;
        case 1:
            SetAnim(FaceAttrib->Anim[1], 0, Slot);
            break;
        case 2:
            SetAnim(FaceAttrib->Anim[6], 0, Slot);
            break;
        }
    } else {
        if (FaceAttrib->Anim[0] != -1 && TheDownloadManager != 0) {
            charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], FaceAttrib->Anim[0], 0);
        }
    }
    if (Parent->Dead == 0 && Parent->DeathTime == 0.0f) {
        if (Parent->Hurt != 0) {
            FaceState = 4;
            FaceHurtType = NuRandInt() & 1;
            return;
        }
        if (Parent->Attack != 0) {
            FaceState = 3;
            FaceAttackType = 0;
            return;
        }
        if (Parent->MoveState == 1 || Parent->MoveState == 5 || Parent->MoveState == 6) {
            FaceState = 1;
        } else if (Parent->MoveState == 3) {
            FaceState = 2;
        }
    } else {
        FaceState = 5;
        FaceDeadType = NuRandInt() & 1;
    }
}

// FUNCTION: BIONICLE 0x497790
void FaceInfo::stateAttack(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst) {
    if (Parent->Dead == 0 && Parent->DeathTime == 0.0f) {
        if (Parent->Attack == 0) {
            beginIdle();
            return;
        }
    } else {
        FaceState = 5;
        FaceDeadType = NuRandInt() & 1;
    }
    if (FaceAttackType == 0 && FaceAttrib->Anim[12] != -1 && TheDownloadManager != 0) {
        charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], FaceAttrib->Anim[12], 4);
    }
}

// FUNCTION: BIONICLE 0x497820
void FaceInfo::stateRun(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst) {
    if (Parent->Dead == 0 && Parent->DeathTime == 0.0f) {
        if (Parent->Hurt != 0) {
            FaceState = 4;
            FaceHurtType = NuRandInt() & 1;
            return;
        }
        if (Parent->Attack != 0) {
            FaceAttackType = 0;
            FaceState = 3;
            return;
        }
        if (Parent->MoveState != 3) {
            beginIdle();
            return;
        }
    } else {
        FaceState = 5;
        FaceDeadType = NuRandInt() & 1;
    }
    if (FaceAttrib->Anim[13] != -1 && TheDownloadManager != 0) {
        charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], FaceAttrib->Anim[13], 0);
    }
}

// FUNCTION: BIONICLE 0x4978f0
void FaceInfo::stateWalk(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst) {
    if (Parent->Dead == 0 && Parent->DeathTime == 0.0f) {
        if (Parent->Hurt != 0) {
            FaceState = 4;
            FaceHurtType = NuRandInt() & 1;
            return;
        }
        if (Parent->Attack != 0) {
            FaceAttackType = 0;
            FaceState = 3;
            return;
        }
        if (Parent->MoveState != 1) {
            beginIdle();
            return;
        }
    } else {
        FaceState = 5;
        FaceDeadType = NuRandInt() & 1;
    }
    if (FaceAttrib->Anim[13] != -1 && TheDownloadManager != 0) {
        charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], FaceAttrib->Anim[13], 0);
    }
}

// FUNCTION: BIONICLE 0x4979c0
void FaceInfo::stateHurt(FACEATTRIB *FaceAttrib, int Slot, charinst_s *CharInst) {

    if (Parent->Dead == 0 && Parent->DeathTime == 0.0f) {
        if (CharInst->cur_state.cycle_time == 1.0f) {
            beginIdle();
            return;
        }
    } else {
        FaceState = 5;
        FaceDeadType = NuRandInt() & 1;
    }
    switch (FaceHurtType) {
    case 1: {
        int Anim = FaceAttrib->Anim[9];
        if (Anim != -1 && TheDownloadManager != 0) {
            charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], Anim, 0);
        }
        break;
    }
    case 0: {
        int Anim = FaceAttrib->Anim[8];
        if (Anim != -1 && TheDownloadManager != 0) {
            charbaseSetAnim(TheDownloadManager->Face.CharInst[Slot], Anim, 0);
        }
        break;
    }
    }
}

// FUNCTION: BIONICLE 0x498de0
void FaceInfo::Process(gamepad_s *GPad) {
    int Slot;
    CHARACTERATTRIB *Char;
    CHARINST *CharInst;
    FACEATTRIB *FaceAttrib;
    short Ang;
    VuVec Tr;

    Slot = Parent->CurrentCharacterSlot;
    Char = Parent->GetCharacterFromSlot(Slot);
    Active = 0;
    if (Char != 0 && TheDownloadManager != 0 && TheDownloadManager->Face.CurrentAttrib[Slot] != 0 &&
        TheDownloadManager->Face.CurrentAttrib[Slot] == &Char->FaceAttrib &&
        TheDownloadManager->Face.CharInst[Slot] != 0) {
        Active = 1;
    }
    if (Game.HudOff != 0 || DAT_00652508 != 0) {
        Active = 0;
    }
    if (Active != 0 && TheDownloadManager != 0) {
        CharInst = TheDownloadManager->Face.CharInst[Slot];
        FaceAttrib = TheDownloadManager->Face.CurrentAttrib[Slot];
        switch (FaceState) {
        case 0:
            stateIdle(FaceAttrib, Slot, CharInst);
            break;
        case 1:
            stateWalk(FaceAttrib, Slot, CharInst);
            break;
        case 2:
            stateRun(FaceAttrib, Slot, CharInst);
            break;
        case 3:
            stateAttack(FaceAttrib, Slot, CharInst);
            break;
        case 4:
            stateHurt(FaceAttrib, Slot, CharInst);
            break;
        case 5:
            stateDead(FaceAttrib, Slot, CharInst);
            break;
        }
        Tr = *(VuVec *)&LocalMtx._30;
        NuMtxSetRotationX(&LocalMtx, AngX);
        NuMtxRotateY(&LocalMtx, AngY);
        NuMtxRotateZ(&LocalMtx, AngZ);
        NuMtxScale(&LocalMtx, (NUVEC *)&Scale);
        LocalMtx._30 = Tr.x;
        LocalMtx._31 = Tr.y;
        LocalMtx._32 = Tr.z;
        LocalMtx._33 = Tr.w;
        CharInst->mtx = *(NUMTX *)&Parent->TerrMtx();
        charbaseUpdateInst(CharInst, FRAMETIME);
        if (DAT_006517c0 != 0) {
            rtlApplySetScale(DAT_006517c0->rtl, &RtlLights, (NUVEC *)&v000, NULL, -1, 1.0f);
        }
    }
    if (Game.HudOff == 0 && DAT_00652508 == 0) {
        ManagePipWindow();
    }
}

/* ProcessGoldMode: how long the hero (gold) mode's pulse takes. */
// GLOBAL: BIONICLE 0x605ab4
static float GoldPulseTime = 1.5f;

extern int DAT_00652cec;

// FUNCTION: BIONICLE 0x496770
void FPSPlayer::ProcessGoldMode(gamepad_s *GamePad) {
    float cycle;
    float Health;
    int i;
    PUZZLESEGMENT *Seg;

    GoldModePrice = GetGoldPrice();
    if (Game.GenFlags[0x96] != 0 && GamePad->ActivateGoldMode != 0) {
        if (GoldMode != 0) {
            CurrentLegoCount = -0.1f;
            GoldMode = 0;
        } else {
            CurrentLegoCount = 1.0f + GoldModePrice;
        }
    }
    CanGoGold = ((Game.GenFlags[0x44] == 0 && !(GoldModePrice <= CurrentLegoCount)) || GoldMode != 0) ? 0 : 1;
    if (DAT_00652cbc->InFrontEnd == 0 && CanGoGold != 0 &&
        (Game.GenFlags[0x87] == 0 || GamePad->ActivateGoldMode != 0 || Game.GenFlags[0x44] != 0)) {
        TheProfile.ToolTips[7] = 0;
        GoldMode = 1;
        PlaySfxById(SfxIdGoldMode, (NUVEC *)&CameraMtx.m[3][0]);
        if (theSoundManager != 0) {
            theSoundManager->PlayGoldMusic();
        }
        LegoAtGoldTime = (int)CurrentLegoCount;
        Health = PlayerHealth + 20.0f;
        DAT_00652cec = 0;
        if (Health < (float)MaxHealth * 0.5f) {
            Health = (float)MaxHealth * 0.5f;
        }
        SetHealthInline(this, Health);
        GoldFovOutTimer = 1.0f;
        // STRING: BIONICLE 0x5d52a0
        theGuiMaker->ActivateWindow("Hero_Mode", 1);
        // STRING: BIONICLE 0x5d5294
        SceneMgr->AddShockWave("Goldmode", GetPos(), CREATURE_TARGET(this), 0);
        TheDownloadManager->Toy.toyAnmBeginHero();
    }
    if (CanGoGold != 0) {
        if (GoldPulseTimer <= 0.0f) {
            GoldPulseTimer = 0.5f;
        }
        GoldPulseTimer -= FRAMETIME;
    }
    if (GoldMode != 0) {
        GlowMode = 1;
        GlowModeTimer = 0.01f;
        InvulnerabilityTime = DAT_0060598c;
        if (GoldPulseTimer <= 0.0f) {
            GoldPulseTimer = GoldPulseTime;
        }
        cycle = ((NuTrigTable[(int)(GoldPulseTimer / GoldPulseTime * 65536.0f) >> 1 & 0x7fff] + 1.0f) * 0.5f) * 0.08f;
        for (i = 0; i < 6; i++) {
            PulseHeart(i, cycle);
        }
        if (GoldPulseTimer >= 0.0f) {
            GoldPulseTimer -= FRAMETIME;
        }
    }
    if (GoldMode == 0) {
        LegoAtGoldTime = -1;
    }
    if (DAT_006517c0->m_GoldModeOffMsg == 0) {
        // STRING: BIONICLE 0x5d5288
        DAT_006517c0->m_GoldModeOffMsg = (AIMESSAGE *)SetAIMessage(AISYS, "GOLDMODEOFF", 0.0f, 0);
    }
    if (GetAIMessage(AISYS, "GOLDMODEOFF", DAT_006517c0->m_GoldModeOffMsg) > 0.0f) {
        GoldMode = 0;
        if (DAT_006517c0 != 0 && DAT_006517c0->m_GoldModeOffMsg != 0) {
            DAT_006517c0->m_GoldModeOffMsg->val = 0.0f;
        }
    }
    if (GoldMode != 0) {
        if (CurrentGoldConstraction != 0) {
            if (!CurrentGoldConstraction->Completed) {
                return;
            }
            GoldMode = 0;
            CurrentLegoCount = -0.1f;
        } else {
            if (AbilityTargetInfo == 0) {
                return;
            }
            Seg = AbilityTargetInfo->Constraction;
            if (Seg == 0 || Seg->SegColour != 7 || Seg->Automatic || Seg->ICut == 0 ||
                !Seg->ICut->is_playing) {
                return;
            }
            CurrentGoldConstraction = Seg;
            return;
        }
    }
    CurrentGoldConstraction = 0;
}

/* ProcessDeath: where the death camera drifts to (height scale, pitch), and the time a lost
 * character stays dead. */
// GLOBAL: BIONICLE 0x605ae0
static float DeathCamHeightScaleDest = 1.0f;
// GLOBAL: BIONICLE 0x605ae4
static short DeathCamAngXDest = 0x71c;
// GLOBAL: BIONICLE 0x605ae8
static float CharacterDeathTimeFull = 20.0f;

// FUNCTION: BIONICLE 0x499150
void FPSPlayer::ProcessDeath(gamepad_s *GPad) {
    int NoControl;
    int AnyMasksQ;
    int i;
    int Indx;
    VuMtx _Mtx;

    NoControl = 0;
    AnyMasksQ = 0;
    if (ClimbWallMode == 0 && WalkWaterMode == 0 && WalkFireMode == 0 && TerrEdgeFlag != 0 && MegaJump == 0 &&
        DAT_006517c0->InSafeExclusion(&GetPos()) == 0) {
        NuMtxCopy((NUMTX *)&LastSafeMtx, (NUMTX *)&TerrMtx());
    }
    NoControl = CharacterDeathTime[CurrentCharacterSlot] != 0.0f;
    if (DeathTime != 0.0f) {
        if (DeathTime < TimeTakesToDie) {
            TintWindowActivate();
            DeathTime = FRAMETIME + DeathTime;
            if (DeathTime >= TimeTakesToDie) {
                for (i = 0; i < 7; i++) {
                    if (CurrentCharacterSlot != i && CharacterDeathTime[i] == 0.0f && CharacterSlots[i] != 0xd) {
                        AnyMasksQ = 1;
                    }
                }
                if (CurrentCharacterSlot == 1 && WalkWaterMode != 0) {
                    NuMtxCopy((NUMTX *)&_Mtx, (NUMTX *)DAT_006517c0->GetCheckpointMtx(-1));
                    NuMtxCopy((NUMTX *)&LastSafeMtx, (NUMTX *)&_Mtx);
                }
                if (AnyMasksQ != 0) {
                    if (CurrentDeathSlot > -1) {
                        CharacterDeathTime[CurrentDeathSlot] = CharacterDeathTimeFull;
                    } else {
                        CharacterDeathTime[CurrentCharacterSlot] = CharacterDeathTimeFull;
                    }
                    ResetToMtx((numtx_s *)&LastSafeMtx);
                } else {
                    if (CurrentDeathSlot > -1) {
                        CharacterDeathTime[CurrentDeathSlot] = CharacterDeathTimeFull;
                    } else {
                        CharacterDeathTime[CurrentCharacterSlot] = CharacterDeathTimeFull;
                    }
                    Indx = DAT_006517c0->GetBestCheckpointId();
                    SetupMasksFromCheckpoint(Indx);
                    ResetToMtx((numtx_s *)DAT_006517c0->GetCheckpointMtx(Indx));
                    DAT_006517c0->SetCheckpointMessage(Indx);
                    DAT_006517c0->ResetPuzzlesForCheckpoint(Indx);
                }
                CurrentDeathSlot = -1;
                theCreatureManager->ProcessOnPlayerDeath();
                if (AnyMasksQ != 0) {
                    SetupCharacterFromSlot(GetNextCharacterSlot());
                }
                SetHealthInline(this, (float)MaxHealth);
                if (CharacterDeathTime[CurrentCharacterSlot] != 0.0f && Game.GenFlags[6] == 0) {
                    CharacterDeathTime[CurrentCharacterSlot] = 0.0f;
                }
                DeathCamHeightScale = 1.0f;
                DeathTime = 0.0f;
                DeathCamAngZ = 0;
                DeathCamAngX = 0;
                ApiDead = 0;
                ApiFlags |= 0x1000;
            } else {
                NewSeekHalfLife(&DeathCamHeightScale, DeathCamHeightScaleDest, CALCPOW_0_1f);
                NewSeekHalfLife(&DeathCamAngX, DeathCamAngXDest, CALCPOW_0_1f);
                NewSeekHalfLife(&DeathEffect, 1.0f, CALCPOW_0_1f);
                SetHealthInline(this, 0.0f);
                GPad->ChangeCharacter = 0;
                GPad->NextCharacter = 0;
                GPad->PrevCharacter = 0;
                NoControl = 1;
            }
        }
    } else if (CharacterDeathTime[CurrentCharacterSlot] == 0.0f) {
        NewSeekHalfLife(&DeathEffect, 0.0f, CALCPOW_0_1f);
    }
    if (NoControl != 0) {
        GPad->Turn = 0.0f;
        GPad->Move = 0.0f;
        GPad->FirePrimary = 0;
        GPad->CrouchAim = 0;
        GPad->AlterZoom = 0;
        GPad->DebugRun = 0;
        GPad->SpecialAbility = 0;
        GPad->SpecialAbilityDB = 0;
        GPad->Strafe = 0.0f;
    }
}

/* ProcessZoom's tunables: the distance past which the zoom grows, how much of the zoom must be
 * reached before it counts as in, the magnification below which it counts as out, the
 * keyboard's blend, and whether the zoom keeps re-aiming at its target. */
// GLOBAL: BIONICLE 0x605a6c
static float ZoomTolerence = 3.0f;
// GLOBAL: BIONICLE 0x605a70
static float ZoomOutTolerence = 0.4f;
// GLOBAL: BIONICLE 0x605a74
static float ZoomLookDistTemp = 2.0f;
// GLOBAL: BIONICLE 0x605a7c
static float ZoomKeyBlend = 0.06f;
// GLOBAL: BIONICLE 0x605a80
static int UpdateZoomTarget = 1;

extern float DAT_00652cc0;

/* A matrix row, normalised (PS2: inline VuMtx method; the exe has one copy, 0x48e960, taking
 * the vector in both esi and eax like jiggy.cpp's). */
// FUNCTION: BIONICLE 0x48e960
static void NormaliseRow(VuVec *dst, VuVec *src) {
    NuVecNorm((NUVEC *)dst, (NUVEC *)src);
    dst->w = 1.0f;
}

// FUNCTION: BIONICLE 0x491c40
void FPSPlayer::ProcessZoom(gamepad_s *GPad) {
    float DestZoom;
    float DestTurnScale;
    float DestOutScale;
    float DestZoomLevel;
    int PossZoomOn;
    int ZoomAlready;
    VuVec LocalDir;
    short DeltaAngY;
    int ang2;
    VuVec *TPos;
    VuVec *Dir;
    VuVec &(VuVec::*Assign)(const VuVec &) = &VuVec::operator=;

    DestTurnScale = 1.0f;
    DestOutScale = 1.0f;
    if (ZoomState == 1 || ZoomState == 2) {
        ZoomAlready = 1;
    } else {
        ZoomAlready = 0;
    }
    if (Game.In3DMenu != 0 || DeathTime != 0.0f || CharacterDeathTime[CurrentCharacterSlot] != 0.0f ||
        ((GPad->SpecialAbilityDB == 0 || ZoomAlready != 0) && (GPad->SpecialAbilityDB != 0 || ZoomAlready == 0))) {
        PossZoomOn = 0;
    } else {
        PossZoomOn = 1;
    }
    if (AbilityTargetInfo != 0 && AbilityTargetInfo->Constraction != 0 &&
        (AbilityTargetInfo->Constraction->SegColour == CurrentCharacterSlot ||
         (AbilityTargetInfo->Constraction->SegColour == 7 && GoldMode != 0))) {
        PossZoomOn = 0;
    }
    if (ScopeOn != 0 && TheDownloadManager != 0) {
        TheDownloadManager->Toy.ResetIdleTimer();
    }
    if (Weapon[CurrentCharacterSlot] != 0 && Weapon[CurrentCharacterSlot]->TargetMagnification > 1.0f && PossZoomOn != 0) {
        if (ZoomState == 0) {
            ZoomTargetId = UseTargetId;
            if (UseTargetId == 0) {
                ZoomTargetId = SniperTargetId;
            }
            if (ZoomTargetId != 0) {
                TPos = GetTargetPos(ZoomTargetId);
                Dir = &ZoomTargetVec;
                Dir->x = TPos->x - GetPos().x;
                Dir->y = TPos->y - GetPos().y;
                Dir->z = TPos->z - GetPos().z;
                NormaliseRow(Dir, Dir);
            } else {
                (ZoomTargetVec.*Assign)(*(VuVec *)&PreZoomCameraMtx.m[2][0]);
            }
            JustEnteredFreeLook = 1;
        }
        if (GPad->MoveOrFreeLook != 0 || GPad->MouseX != 0.0f) {
            ZoomTargetId = 0;
        }
        NextFreeLookMode = 1;
        if (ScopeOn == 0) {
            ScopeOn = 1;
            if (theGuiMaker != 0) {
                theGuiMaker->ActivateWindow("Scope", 1);
                if (CurrentGuiReticle != 0) {
                    CurrentGuiReticle->Activate(0);
                }
            }
            PlaySfx("wpn_sniper_on", 0);
        }
        DestTurnScale = Weapon[CurrentCharacterSlot]->TargetTurnScale;
        DestZoom = Weapon[CurrentCharacterSlot]->TargetMagnification;
        DestZoomLevel = 1.0f;
        if (ZoomTargetDistZ > ZoomTolerence) {
            DestZoom = ZoomTargetDistZ / ZoomTolerence;
            DestTurnScale = 1.0f / DestZoom;
            if (PcInput_PortIsKeyboard(0) != 0) {
                DestTurnScale = (1.0f - DestTurnScale) * ZoomKeyBlend + DestTurnScale;
            }
        }
        if (ZoomState == 2 || ZoomMagnification / DestZoom > 1.0f - ZoomOutTolerence) {
            ZoomState = 2;
        } else {
            ZoomState = 1;
        }
        if (ZoomTargetId != 0) {
            if (ZoomState == 1 && UpdateZoomTarget != 0) {
                TPos = GetTargetPos(ZoomTargetId);
                Dir = &ZoomTargetVec;
                Dir->x = TPos->x - GetPos().x;
                Dir->y = TPos->y - GetPos().y;
                Dir->z = TPos->z - GetPos().z;
                NormaliseRow(Dir, Dir);
            }
            if (PcInput_PortIsKeyboard(0) != 0 && ZoomState != 2) {
                NuVecInvMtxRotate((NUVEC *)&LocalDir, (NUVEC *)&ZoomTargetVec, (NUMTX *)&PreZoomCameraMtx);
                ang2 = NuAtan2D(LocalDir.x, LocalDir.z);
                DeltaAngY = 0;
                NewSeekHalfLife(&DeltaAngY, ang2, CALCPOW_0_1f);
                NuMtxPreRotateY((NUMTX *)&TerrMtx(), DeltaAngY);
                AngX += NuAtan2D(-LocalDir.y, NuFsqrt(LocalDir.z * LocalDir.z + LocalDir.x * LocalDir.x));
            }
        }
    } else {
        ZoomTargetId = 0;
        SubTargetId = 0;
        DestZoom = 1.0f;
        DestZoomLevel = 0.0f;
        if (ZoomState == 0 || ZoomMagnification < ZoomLookDistTemp) {
            ZoomState = 0;
        } else {
            ZoomState = 3;
            DestOutScale = 1.0f / ZoomMagnification;
            QuickResetTime = 0.0f;
            ZoomOutScale = DestOutScale;
        }
        if (ScopeOn != 0) {
            ScopeOn = 0;
            if (theGuiMaker != 0) {
                theGuiMaker->ActivateWindow("Scope", 0);
                if (CurrentGuiReticle != 0) {
                    CurrentGuiReticle->Activate(1);
                }
            }
            // STRING: BIONICLE 0x5d51a0
            PlaySfx("wpn_sniper_off", 0);
        }
    }
    SubTargetId = 0;
    NewSeekHalfLife(&ZoomMagnification, DestZoom, CALCPOW_0_2f);
    NewSeekHalfLife(&ZoomLookScale, DestTurnScale, CALCPOW_0_05f);
    NewSeekHalfLife(&ZoomOutScale, DestOutScale, CALCPOW_0_2f);
    NewSeekHalfLife(&ZoomLevel, DestZoomLevel, CALCPOW_0_2f);
    DAT_00652cc0 = ZoomMagnification / DestZoom;
}

/* ProcessAbilityTrigger: how long the climb's entry lasts, the smallest up-vector that lets
 * the forced climb direction apply, and that direction's length. */
// GLOBAL: BIONICLE 0x605978
static float ClimbEnterTime = 1.0f;
// GLOBAL: BIONICLE 0x605aa4
static float ClimbForceMinUp = 0.5f;
// GLOBAL: BIONICLE 0x605aa8
static float ClimbForceLength = 4.0f;

// FUNCTION: BIONICLE 0x496b40
void FPSPlayer::ProcessAbilityTrigger(gamepad_s *GamePad) {
    int Facing;
    int CanDo;
    int InClimbTrigger;
    int i;
    ABILITYTRIGGER *Trigger;
    TargetInfo *Ability;
    float fDot;
    VuVec *Dir;
    VuVec &(VuVec::*Assign)(const VuVec &) = &VuVec::operator=;

    CurrentAbilityTrigger = DAT_006517c0->CollideAbilityTrigger(&GetPos(), (VuVec **)AbilityHelpPoints);
    InClimbTrigger = 0;
    WalkWaterMode = 0;
    WalkFireMode = 0;
    Ability = (TargetInfo *)AbilityTargetId;
    if (Ability != 0 && Ability->AbilityJump != 0 &&
        (Trigger = (ABILITYTRIGGER *)Ability->DamageFnDataParent, Game.GenFlags[0xf] != 0 || CurrentCharacterSlot == Trigger->Type - 1) &&
        CharacterDeathTime[Trigger->Type - 1] == 0.0f && GamePad->SpecialAbility != 0 &&
        TerrChar()->ShouldBeOnGround != 0 && TheDownloadManager != 0) {
        MegaJumpSafety1 = 1.0f;
        TheDownloadManager->Toy.toyAnmBeginJump();
    }
    if (ProcessTimer(MegaJumpSafety2) != 0) {
        if (MegaJump != 0) {
            TerrChar()->Velocity = *(VuVec *)&v000;
        }
        MegaJumpVelocity = *(VuVec *)&v000;
        MegaJump = 0;
    }
    if (MegaJump == 0 && (JumpNow != 0 || (MegaJumpSafety1 != 0.0f && ProcessTimer(MegaJumpSafety1) != 0))) {
        MegaJumpSafety2 = 2.5f;
        MegaJumpSafety1 = 0.0f;
        Jump();
    }
    Trigger = CurrentAbilityTrigger;
    if (Trigger != 0) {
        CanDo = Game.GenFlags[0xf] == 0 && CurrentCharacterSlot != Trigger->Type - 1 && Trigger->Type != 0 ? 0 : 1;
        if (CharacterDeathTime[Trigger->Type - 1] != 0.0f && Trigger->Type != 0) {
            CanDo = 0;
        }
        switch (Trigger->Type) {
        case 6:
            fDot = ((VuVec *)&TerrMtx().m[2][0])->Dot(*(VuVec *)&Trigger->Mtx.m[2][0]);
            Facing = fDot > 0.0f;
            if (CanDo != 0 && (ClimbWallModeEnterTimer != 0.0f || (GamePad->SpecialAbility != 0 && Facing != 0))) {
                ClimbAbilityTrigger = Trigger;
                if (TerrMtx().m[1][1] > ClimbForceMinUp && FullClimbMode == 0) {
                    Dir = &ForcedDirection;
                    Dir->x = ClimbForceLength * Trigger->Mtx.m[2][0];
                    Dir->y = ClimbForceLength * Trigger->Mtx.m[2][1];
                    Dir->z = ClimbForceLength * Trigger->Mtx.m[2][2];
                    (ForcedVelocity.*Assign)(*Dir);
                    InClimbTrigger = 1;
                    ForcedVelocityScale = 1.0f;
                    ForcedDirectionScale = 1.0f;
                } else {
                    ForcedVelocityScale = 0.0f;
                    ForcedDirectionScale = 0.0f;
                }
                if (ClimbWallMode == 0) {
                    NuMtxCopy((NUMTX *)&AutoStraffeMtx, (NUMTX *)&TerrMtx());
                }
                ClimbWallMode = 1;
                if (ClimbWallModeEnterTimer == 0.0f) {
                    ClimbWallModeEnterTimer = ClimbEnterTime;
                }
                if (TheDownloadManager != 0) {
                    TheDownloadManager->Toy.toyAnmBeginClimb(0);
                }
                Trigger = CurrentAbilityTrigger;
                if (Trigger->Init != 0) {
                    ClimbStrafeMode = Trigger->Init->ClimbStrafeMode;
                    ClimbStrafeSplineLookAhead = (int)Trigger->Init->ClimbStrafeSplineLookAhead;
                } else {
                    ClimbStrafeMode = 1;
                    ClimbStrafeSplineLookAhead = 0;
                }
                if (Trigger->Triggered == 0) {
                    if (Trigger->Init != 0 && Trigger->Init->GameCriticalProgress != 0) {
                        DAT_006517c0->FinishedProgressTask(Trigger);
                    }
                    CurrentAbilityTrigger->Triggered = 1;
                }
                if (TheProfile.ToolTips[48] != 0) {
                    TheProfile.ToolTips[48] = 0;
                }
                if (TheProfile.ToolTips[49] != 0) {
                    TheProfile.ToolTips[49] = 0;
                }
            }
            break;
        case 1:
            if (CanDo != 0) {
                if (Trigger->Triggered == 0 && Trigger->Init != 0 && Trigger->Init->GameCriticalProgress != 0) {
                    DAT_006517c0->FinishedProgressTask(Trigger);
                    CurrentAbilityTrigger->Triggered = 1;
                }
                WalkFireMode = 1;
                if (TheProfile.ToolTips[30] != 0) {
                    TheProfile.ToolTips[30] = 0;
                }
                if (TheProfile.ToolTips[31] != 0) {
                    TheProfile.ToolTips[31] = 0;
                }
            }
            break;
        case 2:
            if (CanDo != 0) {
                if (Trigger->Triggered == 0 && Trigger->Init != 0 && Trigger->Init->GameCriticalProgress != 0) {
                    DAT_006517c0->FinishedProgressTask(Trigger);
                    CurrentAbilityTrigger->Triggered = 1;
                }
                WalkWaterMode = 1;
                if (TheProfile.ToolTips[35] != 0) {
                    TheProfile.ToolTips[35] = 0;
                }
                if (TheProfile.ToolTips[34] != 0) {
                    TheProfile.ToolTips[34] = 0;
                }
            }
            break;
        case 0:
            if (CanDo != 0 && Trigger->Triggered == 0 && Trigger->Init != 0 && Trigger->Init->GameCriticalProgress != 0) {
                DAT_006517c0->FinishedProgressTask(Trigger);
                CurrentAbilityTrigger->Triggered = 1;
            }
            break;
        }
    }
    if (ClimbWallMode != 0 && ClimbWallModeEnterTimer == 0.0f && TerrChar()->Upwards.y > 0.95f &&
        ((i = DAT_006517c0->CollideAbilityTriggerExit(&GetPos(), 6)) == 6 || i == 0)) {
        ClimbWallMode = 0;
        if (TheDownloadManager != 0) {
            TheDownloadManager->Toy.toyAnmBeginIdle();
        }
    }
    for (i = 0; i < 7; i++) {
        EdgeHitTimer[i] = FRAMETIME + EdgeHitTimer[i];
    }
    FullClimbMode = ClimbWallMode != 0 && InClimbTrigger == 0 ? 1 : 0;
    if (TheDownloadManager != 0 && FullClimbMode != 0 && TheDownloadManager->Toy.Anim_State != 0xb) {
        TheDownloadManager->Toy.toyAnmBeginClimb(0);
    }
    if (ClimbWallMode == 0) {
        ClimbAbilityTrigger = 0;
    }
}

/* ProcessAutoLook: the cast lengths, the range of the target search, and whether a missed cast stops the
 * reference points counting. */
// GLOBAL: BIONICLE 0x605a20
static float AutoLookCastLen = 6.0f;
// GLOBAL: BIONICLE 0x605a24
static float AutoLookRange = 150.0f;
// GLOBAL: BIONICLE 0x605a28
static int AutoLookStopOnMiss = 1;
/* Debug: draw the auto-look casts; force the floor look angle. */
// GLOBAL: BIONICLE 0x652cd0
static int DrawAutoLook;
// GLOBAL: BIONICLE 0x652cd4
static short DebugLookAngX;

static inline float ALDot(VuVec *a, VuVec *b) {
    float result;
    result = (a->x * b->x + a->y * b->y) + a->z * b->z;
    return result;
}

// FUNCTION: BIONICLE 0x48f940
void FPSPlayer::ProcessAutoLook(gamepad_s *GPad) {
    float TargetPriority;
    int DestAngX;
    int NumValidPoints;
    float ToFi;
    float CountF;
    float AngAccumF;
    float Importance;
    VuVec Temp;
    VuVec Down;
    VuVec Base;
    VuVec Start;
    VuVec TempStart;
    VuVec ReferencePoints[3];
    int i;
    short Dest;

    TargetPriority = 0.0f;
    DestAngX = 0;
    TargetLookAngX = 0;
    if (LastTargetId == 0 && MegaJump == 0 && FreeLookMode == 0) {
        if (Game.NoAutoLook != 0) {
            goto NoFloor;
        }
        int Hit = (int)TheTargetManager->FindBestTarget(TerrMtx(), UseCamMtx, 0, 2, 0.6f, AutoLookRange, &TargetPriority);
        LookTargetsAngX = (short)Hit;
        TargetLookAngX = Hit & 0x10000;
    }
    if (Game.NoAutoLook == 0 && FreeLookMode == 0 && StrafeOn == 0) {
        ToFi = AutoLookCastLen - 1.5f;
        Down.x = -TerrMtx().m[1][0];
        Down.y = -TerrMtx().m[1][1];
        Down.z = -TerrMtx().m[1][2];
        if (SceneMgr->RayCast(GetPos(), Down, ToFi, 6, 0) != 0) {
            VuVecAddScale(&Base, &GetPos(), &Down, ToFi);
            if (DrawAutoLook != 0) {
                DrawDebugSeg(&GetPos(), &Base, 0xffff, 0, 2, 2500.0f);
                DrawDebugPoint(&Base, 0.5f, 0xffff, 0, 2, 2500.0f);
            }
            NumValidPoints = DAT_006517c0->CollideWithContextCamera(&UseCamMtx, ReferencePoints, 3, 2.0f);
            if (NumValidPoints >= 0) {
                if (NumValidPoints < 3) {
                    float MaxDist = 6.5f;
                    float Dist;
                    VuVecAddScale(&Start, &GetPos(), &FPSPLAYER_TERRCHAR(this)->Upwards, 1.5f);
                    SceneMgr->RayCast(Start, *(VuVec *)&TerrMtx().m[2][0], MaxDist, 6, 0);
                    if (DrawAutoLook != 0) {
                        VuVecAddScale(&Temp, &Start, (VuVec *)&TerrMtx().m[2][0], MaxDist);
                        DrawDebugSeg(&Start, &Temp, 0xffff00, 0, 2, 2500.0f);
                        DrawDebugPoint(&Temp, 0.5f, 0xffff00, 0, 2, 2500.0f);
                    }
                    MaxDist = MaxDist - 0.3f;
                    Dist = (float)(NumValidPoints + 1) + (float)(NumValidPoints + 1);
                    for (i = NumValidPoints; i < 3; i++) {
                        if (!(Dist < MaxDist)) {
                            break;
                        }
                        VuVecAddScale(&TempStart, &Start, (VuVec *)&TerrMtx().m[2][0], Dist);
                        ToFi = AutoLookCastLen;
                        bh_intptr_t Hit = (bh_intptr_t)SceneMgr->RayCast(TempStart, Down, ToFi, 6, 0);
                        VuVecAddScale(&ReferencePoints[NumValidPoints], &TempStart, &Down, ToFi);
                        if (DrawAutoLook != 0) {
                            int Colour;
                            Colour = 0xff00;
                            if (Hit == 0) {
                                Colour = 0xff0000;
                            }
                            DrawDebugPoint(&TempStart, 0.5f, Colour, 0, 2, 2500.0f);
                            DrawDebugSeg(&TempStart, &ReferencePoints[NumValidPoints], Colour, 0, 2, 2500.0f);
                            DrawDebugPoint(&ReferencePoints[NumValidPoints], 0.5f, Colour, 0, 2, 2500.0f);
                        }
                        if (Hit != 0 || AutoLookStopOnMiss == 0) {
                            NumValidPoints++;
                        }
                        Dist = Dist + 2.0f;
                    }
                }
                if (NumValidPoints >= 0) {
                    if (NumValidPoints != 0) {
                        CountF = 0.0f;
                        AngAccumF = 0.0f;
                        if (NumValidPoints > 0) {
                            for (i = 0; i < NumValidPoints; i++) {
                                float Right, Up, Fwd;

                                Temp.x = ReferencePoints[i].x - Base.x;
                                Temp.z = ReferencePoints[i].z - Base.z;
                                Temp.y = ReferencePoints[i].y - Base.y;
                                Right = ALDot(&Temp, (VuVec *)&TerrMtx().m[0][0]);
                                Up = ALDot(&Temp, (VuVec *)&TerrMtx().m[1][0]);
                                Fwd = ALDot(&Temp, (VuVec *)&TerrMtx().m[2][0]);
                                float Dist = NuFsqrt(Fwd * Fwd + Right * Right);
                                if (Fwd > 0.1f) {
                                    Importance = Fwd / Dist;
                                    AngAccumF += (float)NuAtan2D(-Up, Dist) * Importance;
                                    CountF += Importance;
                                }
                            }
                            DestAngX = CountF != 0.0f ? (int)(AngAccumF / CountF) : 0;
                        }
                    }
                    NewSeekHalfLife(&LookFloorAngX, (short)DestAngX, CALCPOW_0_1f);
                }
            }
            goto Limits;
        }
    }
NoFloor:
    LookFloorAngX = 0;
Limits:
    if (DebugLookAngX != 0) {
        LookFloorAngX = DebugLookAngX;
    }
    if (FreeLookMode == 0 && CurrentTargetId == 0 && MegaJump == 0) {
        Dest = (short)((float)LookFloorAngX * (1.0f - TargetPriority) + (float)LookTargetsAngX * TargetPriority);
        if (Dest < MaxLookUp) {
            Dest = MaxLookUp;
        } else if (Dest > MaxLookDown) {
            Dest = MaxLookDown;
        }
        NewSeekHalfLife(&AngX, Dest, (1.0f - FreeLookScale) * CALCPOW_0_5f);
        AngMomX = 0.0f;
    }
}

#define V000 (*(VuVec *)&v000)

/* Terrain: the vortex jump's pull-in test reads the literal 0.99f from the constant pool
 * (0x5c878c), not a global of its own. */

/* Terrain saves the whole terrain matrix before TerrainCharacter::Move but restores only
 * its orientation (rows 0-2, 12 dwords): row 3 is Pos, which Move has just updated. */
struct TerrRot {
    int Dw[12];
};
#define TERR_RESTORE_ROT(src) \
    (*(VuVec *)TerrMtx().m[0] = *(VuVec *)(src).m[0], *(VuVec *)TerrMtx().m[1] = *(VuVec *)(src).m[1], \
     *(VuVec *)TerrMtx().m[2] = *(VuVec *)(src).m[2])

// FUNCTION: BIONICLE 0x48ff30
void FPSPlayer::Terrain() {
    int Body;
    VuMtx Mtx;
    VuVec move;
    int HeroIdle;
    int SfxId;
    float timeScale;
    int overrideAnimWait;
    CHARINST *Inst;

    HeroIdle = (Flags2 >> 27) & 1;
    if (HeroIdle == 0 && (Flags2 & 0x10000000) == 0) {
        MagnetisedErrorVal = 0.0f;
    }
    WasOnGround = TerrEdgeFlag;
    if (InsideContext == 0 || DAT_006517c0->CurrentContextMoveArea == 0 || DAT_006517c0->CurrentContextMoveArea->Type != 1) {
        if (VortexJumping != 0) {
            SfxId = TheDownloadManager->Toy.JumpSfxId[2];
            move.x = DAT_00652cbc->GetPos().x;
            move.y = DAT_00652cbc->GetPos().y;
            move.z = DAT_00652cbc->GetPos().z;
            if (VortexJumping == 1 && ProcessTimer(DAT_00652cc8) != 0) {
                VortexJumping = VortexJumping + 1;
                DAT_00652cc8 = 4.0f;
                PlaySfxById(SfxId, (NUVEC *)&GetPos());
            }
            if (VortexJumping == 2) {
                if (TheDownloadManager->Face.BodyScale.x >= 0.99f) {
                    NewSeekHalfLife(&move.x, DAT_00652cbc->VortexJumpTarget.x, CALCPOW_0_5f);
                    NewSeekHalfLife(&move.y, DAT_00652cbc->VortexJumpTarget.y, CALCPOW_0_5f);
                    NewSeekHalfLife(&move.z, DAT_00652cbc->VortexJumpTarget.z, CALCPOW_0_5f);
                } else {
                    NewSeekHalfLife(&move.x, DAT_00652cbc->VortexJumpStage2.x, CALCPOW_0_1f);
                    NewSeekHalfLife(&move.y, DAT_00652cbc->VortexJumpStage2.y - 2.8f, CALCPOW_0_1f);
                    NewSeekHalfLife(&move.z, DAT_00652cbc->VortexJumpStage2.z, CALCPOW_0_1f);
                }
            }
            Body = TheDownloadManager->Toy.GetCurrentBody();
            Inst = TheDownloadManager->Toy.BodyCharInst[Body];
            timeScale = Inst->cur_state.cycle_time;
            if (Inst->cur_state.state != VortexAnim) {
                timeScale = 0.0f;
            }
            overrideAnimWait = 0;
            if (VortexJumping == 2 && ProcessTimer(DAT_00652cc8) != 0) {
                overrideAnimWait = 1;
            }
            {
                VuMtx *PM = &DAT_00652cbc->TerrMtx();
                *(VuVec *)&PM->m[3][0] = move;
                PM->m[3][3] = 1.0f;
            }
            if (timeScale >= 0.95f || overrideAnimWait != 0) {
                if (((FrontEnd *)DAT_0064dc44)->MapRoom.vortexChosen > -1) {
                    if (Game.LevelsAvailable->BonusStage[((FrontEnd *)DAT_0064dc44)->MapRoom.vortexChosen] != 0) {
                        TheProfile.CreatureDiffLev = 0;
                    }
                    ChangeLevel(((FrontEnd *)DAT_0064dc44)->MapRoom.vortexChosen, 0);
                } else {
                    ChangeLevel("FrontEnd_Hub", 2);
                }
            }
        } else if (HeroIdle == 0) {
            int Mega = MegaJump;
            Mtx = TerrMtx();
            if (Mega != 0) {
                TerrChar()->Velocity.x = MegaJumpVelocity.x;
                TerrChar()->Velocity.y = MegaJumpVelocity.y;
                TerrChar()->Velocity.z = MegaJumpVelocity.z;
            }
            VuVec *Move = &TerrChar()->TargetMove;
            VuVecScaleAccum(Move, &TerrChar()->Velocity, FRAMETIME);
            TerrChar()->EdgeCollision = MegaJump == 0;
            if (TheDownloadManager != 0) {
                VuVec *Root = &TheDownloadManager->Toy.RootMove;
                Move->x = Root->x + Move->x;
                Move->y = Root->y + Move->y;
                Move->z = Root->z + Move->z;
                TheDownloadManager->Toy.RootMove = V000;
            }
            if (ClimbWallMode == 0 && Game.NoAiCreatures == 0) {
                *Move += PushVel;
            }
            PushVel.x = 0.0f;
            PushVel.y = 0.0f;
            PushVel.z = 0.0f;
            PushVel.w = 1.0f;
            if (Dead == 0) {
                TerrChar()->Move(EdgeNormal, EdgeHitTimer);
            }
            TERR_RESTORE_ROT(Mtx);
        } else {
            GetPos().x = TerrChar()->TargetMove.x + GetPos().x;
            GetPos().y = TerrChar()->TargetMove.y + GetPos().y;
            GetPos().z = TerrChar()->TargetMove.z + GetPos().z;
            TheTargetManager->CollideContactDamageTargets(TerrMtx(), TerrChar()->RadiusVec);
            if (TerrChar()->Body != 0) {
                VuMtx &T = TerrChar()->Body->GetTransform();
                *(VuVec *)&T.m[3][0] = GetPos();
                TerrChar()->Body->UpdateTransforms();
            }
        }
    } else {
        VuVec *Dir = (VuVec *)&AutoStraffeMtx.m[2][0];
        Mtx = TerrMtx();
        VuVec *Move = &TerrChar()->TargetMove;
        VuVecScaleAccum(Move, &TerrChar()->Velocity, FRAMETIME);
        if (TheDownloadManager != 0) {
            VuVec *Root = &TheDownloadManager->Toy.RootMove;
            Move->x = Root->x + Move->x;
            Move->y = Root->y + Move->y;
            Move->z = Root->z + Move->z;
            TheDownloadManager->Toy.RootMove = V000;
        }
        if (ClimbWallMode == 0 && Game.NoAiCreatures == 0) {
            *Move += PushVel;
        }
        PushVel.x = 0.0f;
        PushVel.y = 0.0f;
        PushVel.z = 0.0f;
        PushVel.w = 1.0f;
        VuVecScaleAccum(Move, Dir,
                        -(((AutoStraffeMtx.m[3][0] - GetPos().x) * Dir->x + (AutoStraffeMtx.m[3][1] - GetPos().y) * Dir->y +
                           (AutoStraffeMtx.m[3][2] - GetPos().z) * Dir->z) -
                          (Dir->z * Move->z + Dir->x * Move->x + Dir->y * Move->y)) *
                        DAT_006517c0->CurrentContextMoveAreaFullyEntered);
        TerrChar()->EdgeCollision = MegaJump == 0;
        if (Dead == 0) {
            TerrChar()->Move(EdgeNormal, EdgeHitTimer);
        }
        TERR_RESTORE_ROT(Mtx);
    }
    MovePhysicsShadow(GetPos());
    TerrChar()->TargetMove = V000;
}

/* ProcessTarget's tunables: the target width when no context area narrows it, the time and
 * tolerances of the lock, the range of the sniper's cast, and the range of the zoom-less
 * character. */
// GLOBAL: BIONICLE 0x605a34
static float TargetReleaseTime = 0.33f;
// GLOBAL: BIONICLE 0x605a38
static float TargetWidthBase = 0.2f;
// GLOBAL: BIONICLE 0x605a3c
static float TargetScaleRate = 1.0f;
// GLOBAL: BIONICLE 0x605a40
static float TargetSweetMin = 0.45f;
// GLOBAL: BIONICLE 0x605a44
static float TargetSweetMax = 0.55f;
// GLOBAL: BIONICLE 0x605a48
static float TargetRangeNoZoom = 25.0f;
/* Debug copies of the lego, use and ability targets, and a count of frames with no ability target. */
// GLOBAL: BIONICLE 0x652cac
static bh_intptr_t DebugLegoTarget;
// GLOBAL: BIONICLE 0x652cb0
static bh_intptr_t DebugUseTarget;
// GLOBAL: BIONICLE 0x652cb4
static bh_intptr_t DebugAbilityTarget;
// GLOBAL: BIONICLE 0x652ce4
static int NoAbilityTargetFrames;

struct Vec4Copy {
    int a, b, c, d;
};
#define TI(x) ((TargetInfo *)(x))
/* A creature target whose creature isn't targetable (any more) is let go: the creature's Targetable bit, 0x4000 of
 * its first flag word (Flags2, 0xf20 where pointers are 4 bytes; read at that raw offset on x86_64 it was another
 * field, and the target was let go: docs/64bit.md step 12). */
#define TARGET_GONE(Id) (Id != 0 && TI(Id)->Creature && TI(Id)->DamageFnDataParent != 0 && (((Creature *)TI(Id)->DamageFnDataParent)->Flags2 & 0x4000) == 0)

// FUNCTION: BIONICLE 0x490ae0
void FPSPlayer::ProcessTarget(gamepad_s *GPad) {
    bh_intptr_t NextTargetId;
    int ForceReleased;
    float DestTargetWidth;
    float Range;
    VuMtx WeaponRayOrigin;
    VuVec LocalDir;
    bh_intptr_t OldLegoTarget;
    bh_intptr_t OldFireTarget;
    GenWeapon *currentWeapon;
    bh_intptr_t LockTargetId;
    bh_intptr_t TargetId;

    NextTargetId = CurrentTargetId;
    ForceReleased = 0;
    Range = 1.0f;
    if (LastTargetId != 0 && !TI(LastTargetId)->Targetable) {
        LastTargetId = 0;
    }
    currentWeapon = Weapon[CurrentCharacterSlot];
    if ((currentWeapon != 0 ? currentWeapon : Weapon[0]) != 0) {
        if (currentWeapon == 0) {
            currentWeapon = Weapon[0];
        }
        Range = currentWeapon->TargetRange;
    }
    if (CurrentCharacterSlot == 3 && ZoomState == 0) {
        Range = TargetRangeNoZoom;
    }
    if (TARGET_GONE(UseTargetId)) {
        UseTargetId = 0;
    }
    if (TARGET_GONE(CurrentTargetId)) {
        CurrentTargetId = 0;
    }
    if (TARGET_GONE(FireTargetId)) {
        FireTargetId = 0;
    }
    if (TARGET_GONE(LastTargetId)) {
        LastTargetId = 0;
    }
    OldLegoTarget = LegoTargetId;
    OldFireTarget = FireTargetId;
    AbilityTargetInfo = 0;
    ShootableTargetInfo = 0;
    DestTargetWidth = TargetWidthBase;
    if (InsideContext != 0 && DAT_006517c0->CurrentContextMoveArea != 0 &&
        DAT_006517c0->CurrentContextMoveArea->Init->TargetWidth != 0.0f) {
        DestTargetWidth = (DAT_006517c0->CurrentContextMoveArea->Init->TargetWidth - TargetWidthBase) * DAT_006517c0->CurrentContextMoveAreaFullyEntered + TargetWidthBase;
    }
    NewSeekHalfLife(&TargetWidth, DestTargetWidth, CALCPOW_0_1f);
    TargetLocked = GPad->StrafeLock;
    if (Game.GenFlags[0xa3] == 0 && (Flags2 & 0x8000000) == 0 && ZoomState != 0) {
        TargetLocked = 1;
        UseTargetId = 0;
        CurrentTargetId = 0;
        FireTargetId = 0;
        OldFireTarget = 0;
        LastTargetId = 0;
    }
    if (ZoomState == 0 && GPad->FirePrimary && FreeLookMode == 0) {
        TargetLocked = 1;
    }
    if (PcInput_PortIsKeyboard(0) != 0) {
        TargetLocked = 0;
    }
    if (ForcedTargetId != 0) {
        TargetLocked = 1;
        TargetTimer = FRAMETIME + TargetTimer;
        NextTargetId = ForcedTargetId;
        TargetNotPressedTime = 0.0f;
    } else if (TargetLocked != 0) {
        TargetTimer = FRAMETIME + TargetTimer;
        if (TargetNotPressedTime == 0.0f && CurrentTargetId != 0 && TheTargetManager->TargetValid(CurrentTargetId) == 0) {
            CurrentTargetId = 0;
            TargetNotPressedTime = 0.1f;
            ForceReleased = 1;
        }
        if (CurrentTargetId == 0) {
            TargetNotPressedTime = 0.1f;
            NextTargetId = 0;
        }
        if (TargetNotPressedTime != 0.0f) {
            NextTargetId = TheTargetManager->FindBestTarget(TerrMtx(), UseCamMtx, SubTargetId, 0, TargetWidth, Range, 0);
        }
        if (ForceReleased != 0 && NextTargetId == 0) {
            LastTargetId = 0;
        }
        TargetNotPressedTime = 0.0f;
    } else {
        TargetTimer = 0.0f;
        TargetSweetMet = 0;
        NextTargetId = 0;
        if (TargetNotPressedTime < TargetReleaseTime) {
            TargetNotPressedTime = FRAMETIME + TargetNotPressedTime;
            if (TargetNotPressedTime >= TargetReleaseTime) {
                LastTargetId = 0;
            }
        }
    }
    LegoTargetId = 0;
    if ((DAT_00652cbc->InsideContext == 0 ||
         (DAT_006517c0->CurrentContextMoveArea != 0 && DAT_006517c0->CurrentContextMoveArea->Init->AllowAbilityTarget != 0)) &&
        ZoomState == 0) {
        AbilityTargetId = TheTargetManager->FindBestTarget(TerrMtx(), UseCamMtx, 0, 6, TargetWidth, 100.0f, 0);
    } else {
        AbilityTargetId = 0;
    }
    AbilityTargetInfo = (TargetInfo *)AbilityTargetId;
    if (AbilityTargetId == 0) {
        NoAbilityTargetFrames++;
    }
    StrafeOn = (TargetLocked == 0 && AutoStraffe == 0 && (ClimbWallMode == 0 || ClimbStrafeMode == 0)) ? 0 : 1;
    if (PcInput_PortIsKeyboard(0) != 0 && AbilityTargetId == 0 && (ClimbWallMode == 0 || ClimbStrafeMode == 0) &&
        Game.In3DMenu == 0 && DAT_00652cbc->InsideContext == 0 && DAT_0064dc44 != 0) {
        StrafeOn = 0;
    }
    TargetScale = TargetScaleRate * TargetTimer;
    if (TargetScale > 1.0f) {
        TargetScale = 1.0f;
    }
    if (TargetScale >= TargetSweetMin && TargetScale <= TargetSweetMax) {
        TargetSweet = 1;
    } else {
        TargetSweet = 0;
    }
    ChangedTarget = NextTargetId != CurrentTargetId;
    if (ChangedTarget != 0) {
        CurrentTargetId = NextTargetId;
    }
    if (NextTargetId == 0 || ChangedTarget != 0) {
        TargetHeldTime = 0.0f;
    } else {
        TargetHeldTime = FRAMETIME + TargetHeldTime;
    }
    if (Game.GenFlags[0x23] != 0) {
        TheTargetManager->FindBestTarget(TerrMtx(), UseCamMtx, SubTargetId, 1, TargetWidth, Range, 0);
    }
    if (CurrentTargetId != 0) {
        LastTargetId = CurrentTargetId;
        CurrentTargetTime = FRAMETIME + CurrentTargetTime;
    } else {
        CurrentTargetTime = 0.0f;
    }
    TargetId = LastTargetId;
    if (UseTargetId != TargetId) {
        UseTargetId = TargetId;
    }
    LockedToLego = 0;
    if (TargetId == 0 && (FreeLookMode == 0 || (Flags2 & 0x8000000) != 0)) {
        UseTargetId = TheTargetManager->FindBestTarget(TerrMtx(), UseCamMtx, 0, 3, TargetWidth, Range, 0);
    }
    if (UseTargetId == 0) {
        UseTargetId = LegoTargetId;
    } else {
        TargetId = LegoTargetId;
        if (TargetId == 0 || !TI(TargetId)->HighPriority) {
            LegoTargetId = 0;
        } else {
            float A = TheTargetManager->FindTargetVal(LegoTargetId, &UseCamMtx);
            float B = TheTargetManager->FindTargetVal(UseTargetId, &UseCamMtx);
            if (B >= A) {
                UseTargetId = LegoTargetId;
            } else {
                LegoTargetId = 0;
            }
        }
    }
    NuMtxCopy((NUMTX *)&WeaponRayOrigin, (NUMTX *)&PreZoomCameraMtx);
    currentWeapon = Weapon[CurrentCharacterSlot];
    if (currentWeapon != 0 || (currentWeapon = Weapon[0]) != 0) {
        VuVec Temp;
        Temp = *(VuVec *)&currentWeapon->FirePositionMtx.m[3][0];
        *(VuVec *)&WeaponRayOrigin.m[3][0] = Temp;
        TargetId = UseTargetId;
        LockTargetId = TargetId;
        FireTargetId = TargetId;
        if (TargetLocked != 0 && ForcedTargetId == 0 && LegoTargetId != 0) {
            LockTargetId = LegoTargetId;
        }
        if (LockTargetId != 0 && (!TI(LockTargetId)->Lockable || (TI(LockTargetId)->Constraction != 0 && GPad->FirePrimary))) {
            LockTargetId = 0;
        }
        if (ZoomState != 0) {
            LockTargetId = 0;
        }
        if (TargetId != 0 && TI(TargetId)->Constraction != 0 && GPad->FirePrimary) {
            FireTargetId = 0;
        }
        TheTargetManager->GenerateTargetMtx(&TargetMtx, LockTargetId, &PreZoomCameraMtx);
        NuMtxCopy((NUMTX *)&WeaponRayOrigin, (NUMTX *)&PreZoomCameraMtx);
        currentWeapon = Weapon[CurrentCharacterSlot];
        if (currentWeapon != 0) {
            WeaponRayOrigin.m[3][0] = currentWeapon->FirePositionMtx.m[3][0];
            WeaponRayOrigin.m[3][1] = currentWeapon->FirePositionMtx.m[3][1];
            WeaponRayOrigin.m[3][2] = currentWeapon->FirePositionMtx.m[3][2];
            WeaponRayOrigin.m[3][3] = currentWeapon->FirePositionMtx.m[3][3];
        }
        TheTargetManager->GenerateTargetMtx(&TargetMtx2, FireTargetId, &WeaponRayOrigin);
        NuMtxCopy((NUMTX *)&TargetMtxLego, (NUMTX *)&TargetMtx2);
        if (LastTargetId != 0) {
            NuVecInvMtxRotate((NUVEC *)&LocalDir, (NUVEC *)&TargetMtx.m[2][0], (NUMTX *)&TerrMtx());
            short Dest = (short)NuAtan2D(-LocalDir.y, NuFsqrt(LocalDir.z * LocalDir.z + LocalDir.x * LocalDir.x));
            if (Dest < MaxLookUp) {
                Dest = MaxLookUp;
            } else if (Dest > MaxLookDown) {
                Dest = MaxLookDown;
            }
            if (ZoomState == 1) {
                NewSeekHalfLife(&AngX, Dest, CALCPOW_0_03f);
            } else {
                NewSeekHalfLife(&AngX, Dest, CALCPOW_0_2f * ZoomOutScale);
            }
            AngMomX = 0.0f;
        }
        if (FreeLookMode == 0 || (Flags2 & 0x8000000) != 0) {
            ZoomTargetDistZ = ZoomTargetDistInit;
        } else {
            if (LastTargetId != 0) {
                ZoomTargetDistZ = VuVecMtxZDist(GetTargetPos(LastTargetId), &PreZoomCameraMtx);
            } else {
                ZoomTargetDistZ = ZoomTargetDistInit;
            }
            VuVec AimPos;
            VuVecAddScale(&AimPos, (VuVec *)&PreZoomCameraMtx.m[3][0], (VuVec *)&PreZoomCameraMtx.m[2][0], ZoomTargetDistZ);
            NuMtxCopy((NUMTX *)&WeaponRayOrigin, (NUMTX *)&PreZoomCameraMtx);
            currentWeapon = Weapon[CurrentCharacterSlot];
            if (currentWeapon != 0) {
                WeaponRayOrigin.m[3][0] = currentWeapon->FirePositionMtx.m[3][0];
                WeaponRayOrigin.m[3][1] = currentWeapon->FirePositionMtx.m[3][1];
                WeaponRayOrigin.m[3][2] = currentWeapon->FirePositionMtx.m[3][2];
                WeaponRayOrigin.m[3][3] = currentWeapon->FirePositionMtx.m[3][3];
            }
            TheTargetManager->GenerateTargetMtx(&TargetMtx2, &AimPos, &WeaponRayOrigin);
        }
        if (StrafeOn != 0) {
            float DestStraffe = ZoomLevel;

            if (Game.GenFlags[0xa3] == 0 && (Flags2 & 0x8000000) == 0) {
                DestStraffe = 0.0f;
            }
            if (DAT_006517c0->CurrentContextMoveArea == 0) {
                NewSeekHalfLife(&StraffeScale, 1.0f - DestStraffe, CALCPOW_0_1f);
            } else if (DAT_006517c0->CurrentContextMoveArea->ForcedExit != 0) {
                NewSeekHalfLife(&StraffeScale, 1.0f - DestStraffe, CALCPOW_0_1f);
            } else {
                NewSeekHalfLife(&StraffeScale, 1.0f - DestStraffe, CALCPOW_0_1f * DAT_006517c0->CurrentContextMoveAreaFullyEntered);
            }
        } else {
            NewSeekHalfLife(&StraffeScale, 0.0f, CALCPOW_0_1f);
        }
        if (Weapon[3] != 0) {
            SniperTargetId = TheTargetManager->FindBestTarget(TerrMtx(), UseCamMtx, 0, 7, TargetWidth, Weapon[3]->TargetRange, 0);
        } else {
            SniperTargetId = 0;
        }
        if (ZoomState == 2) {
            TheTargetManager->GenerateTargetMtx(&WeaponTargetMtx, (bh_intptr_t)0, &PreZoomCameraMtx);
        } else {
            NuMtxCopy((NUMTX *)&WeaponTargetMtx, (NUMTX *)&UseCamMtx);
            *(Vec4Copy *)&WeaponTargetMtx.m[3][0] = *(Vec4Copy *)&TargetMtx.m[3][0];
        }
        if (TargetLocked == 0 && LastTargetId == 0) {
            IsTargetted = 0;
        } else {
            IsTargetted = 1;
        }
        DebugUseTarget = UseTargetId;
        DebugAbilityTarget = AbilityTargetId;
        DebugLegoTarget = LegoTargetId;
        if (OldFireTarget == FireTargetId) {
            FireTargetTimer = FRAMETIME + FireTargetTimer;
            if (FireTargetTimer > 1.0f) {
                FireTargetTimer = 1.0f;
            }
        } else {
            FireTargetTimer = 0.0f;
        }
        if (OldLegoTarget == LegoTargetId) {
            LegoTargetTimer = FRAMETIME + LegoTargetTimer;
            if (LegoTargetTimer > 1.0f) {
                LegoTargetTimer = 1.0f;
            }
        } else {
            LegoTargetTimer = 0.0f;
        }
        if (FireTargetId != 0 && TI(FireTargetId)->Creature && TI(FireTargetId)->type == 1) {
            ((Creature *)TI(FireTargetId)->DamageFnDataParent)->LastTimeTargeted = Game.LevelTime;
        }
    }
}

/* ProcessMove's tunables: the friction rates, the turn and look rates, the speed thresholds of the animations. */
// GLOBAL: BIONICLE 0x6059cc
static float MoveFrictionXRate = 10.0f;
// GLOBAL: BIONICLE 0x6059d0
static float MoveFrictionZRate = 10.0f;
// GLOBAL: BIONICLE 0x6059d4
static float FreeLookTurnScale = 0.5f;
// GLOBAL: BIONICLE 0x6059d8
static float TurnAngRate = 21845.0f;
// GLOBAL: BIONICLE 0x6059e4
static float LockTurnScale = 5.0f;
// GLOBAL: BIONICLE 0x6059ec
static float LookTurnScale = 0.5f;
// GLOBAL: BIONICLE 0x6059f0
static float GlideTurnScale = 0.5f;
// GLOBAL: BIONICLE 0x6059f4
static float DebugRunScale = 5.0f;
// GLOBAL: BIONICLE 0x6059f8
static float RunSpeedSqr = 20.25f;
/* 0.45 squared in float (0x3e4f5c28): the literal 0.2025f rounds one ulp higher. */
// GLOBAL: BIONICLE 0x6059fc
static float WalkSpeedSqr = 0.45f * 0.45f;
// GLOBAL: BIONICLE 0x605a00
static float BackwardScale = 0.5f;
// GLOBAL: BIONICLE 0x605a04
static float TurnWalkLimit = 0.3f;
// GLOBAL: BIONICLE 0x605a08
static float MouseTurnScale = 1.5f;
// GLOBAL: BIONICLE 0x605a0c
static float MouseLookYScale = -1.5f;
// GLOBAL: BIONICLE 0x605a10
static float MouseStrafeScale = 1.5f;
// GLOBAL: BIONICLE 0x605a14
static float ZoomMoveScale = 0.5f;

extern float DAT_006059e8;
extern float CALCPOW_0_3f;

// FUNCTION: BIONICLE 0x494fb0
void FPSPlayer::ProcessMove(gamepad_s *GPad) {
    float KeyLook;
    VuVec StraffeDir;
    float FrictionX;
    float FrictionZ;
    float Gravity;
    float Turn;
    float MoveSpeed;
    float DirectSideStepSpeed;
    float MaxTurn;
    float f;
    float prev;
    int Dir;
    int DeltaAngY;
    int st;
    VuMtx NewMtx;
    VuVec LocalDir;
    VuVec Temp;

    if (Game.GenFlags[0xa3] == 0 && (Flags2 & 0x8000000) == 0) {
        NewSeekHalfLife(&MainSideStepSpeed, (1.0f - ZoomMoveScale * ZoomLevel) * CharAttrib->SideStepSpeed * DAT_00605974, CALCPOW_0_3f);
        NewSeekHalfLife(&MainWalkSpeed, (1.0f - ZoomMoveScale * ZoomLevel) * CharAttrib->WalkSpeed * DAT_00605974, CALCPOW_0_3f);
    } else {
        NewSeekHalfLife(&MainSideStepSpeed, DAT_00605974 * CharAttrib->SideStepSpeed, CALCPOW_0_3f);
        NewSeekHalfLife(&MainWalkSpeed, DAT_00605974 * CharAttrib->WalkSpeed, CALCPOW_0_3f);
    }
    NewSeekHalfLife(&MainTurnSpeed, CharAttrib->TurnSpeed, CALCPOW_0_3f);
    if (InhibitStrafe != 0) {
        MainSideStepSpeed = 0.0f;
    }
    FrictionX = MoveFrictionXRate * FRAMETIME;
    FrictionZ = MoveFrictionZRate * FRAMETIME;
    NuMtxCopy((NUMTX *)&NewMtx, &numtx_identity);
    *(int *)&Turn = *(int *)&GPad->Turn;
    DirectSideStepSpeed = GPad->Strafe * MainSideStepSpeed;
    float SideStepSpeed;
    unsigned int Bits;
    VuVec *Up;
    {
    float Scale = 1.0f;
    Gravity = DAT_006059e8;
    DeltaAngY = 0;
    float MoveIn = GPad->Move;
    if (VortexJumping != 0) {
        return;
    }
    if (StrafeOn != 0) {
        f = MouseStrafeScale * GPad->MouseX;
    } else {
        f = MouseTurnScale * GPad->MouseX;
    }
    Turn = Turn + f;
    MaxTurn = NuFabs(f);
    if (MaxTurn < 1.0f) {
        MaxTurn = 1.0f;
    }
    MoveSpeed = MoveIn * MainWalkSpeed;
    if (PcInput_PortIsKeyboard(0) != 0) {
        GPad->FreeLookY = GPad->FreeLookY + MouseLookYScale * GPad->MouseY;
        if (ZoomState == 2) {
            GPad->FreeLookX = MouseTurnScale * GPad->MouseX + GPad->FreeLookX;
        }
    }
    SideStepSpeed = Turn * MainSideStepSpeed;
    Bits = *((unsigned int *)GPad + 0xf);
    if (TheDownloadManager != 0 &&
        ((((((Bits & 8) != 0 || GPad->Move != 0.0f) || Turn != 0.0f) || ((Bits & 0x84000) != 0 || GPad->FreeLookX != 0.0f)) || GPad->FreeLookY != 0.0f) ||
         (Bits & 0x27) != 0)) {
        TheDownloadManager->Toy.ResetIdleTimer();
    }
    if (MoveSpeed < 0.0f) {
        if (Game.GenFlags[0xa3] == 0 && (Flags2 & 0x8000000) == 0) {
            f = 1.0f - (1.0f - ZoomLevel) * BackwardScale;
            MoveSpeed = f * MoveSpeed;
        } else {
            MoveSpeed = BackwardScale * MoveSpeed;
        }
    }
    if (Game.In3DMenu != 0) {
        DirectSideStepSpeed = 0.0f;
    }
    if (MegaJump != 0 ||
        (TheDownloadManager != 0 && (TheDownloadManager->Toy.Anim_State == 0x15 || TheDownloadManager->Toy.Anim_State == 0x16)) ||
        (theCutSceneManager != 0 && theCutSceneManager->CutCameraInUseCount != 0)) {
        MoveSpeed = 0.0f;
        DirectSideStepSpeed = 0.0f;
        SideStepSpeed = 0.0f;
    }
    if ((*((unsigned int *)GPad + 0xf) & 0x40) != 0) {
        MoveSpeed = DebugRunScale * MoveSpeed;
        Gravity = DebugRunScale * Gravity;
    }
    if (ErroredInputTimer != 0.0f) {
        f = 1.0f - ErroredInputTimer / ContextErrorTime;
        if (Turn == 0.0f && GPad->Move == 0.0f) {
            ErroredInputTimer = 0.0f;
        }
        ProcessTimer(ErroredInputTimer);
        Turn *= f;
        MoveSpeed = f * MoveSpeed;
        SideStepSpeed = f * SideStepSpeed;
    }
    if (((InsideContext != 0 && DAT_006517c0->CurrentContextMoveArea != 0 && DAT_006517c0->CurrentContextMoveArea->Type == 1) ||
         TheDownloadManager->Toy.Anim_State == 0x28) &&
        (MoveSpeed = 0.0f, TheDownloadManager->Toy.Anim_State == 0x28)) {
        SideStepSpeed = 0.0f;
    }
    if (Game.GenFlags[9] == 0) {
        if (FreeLookMode != 0) {
            GlideMode = 0;
            if (CharAttrib->WalkSpeed != 0.0f || JustEnteredFreeLook == 0) {
                MoveSpeed = 0.0f;
                SideStepSpeed = 0.0f;
            }
            f = Turn + GPad->FreeLookX;
            if (f > 1.0f) {
                f = 1.0f;
            } else if (f < -1.0f) {
                f = -1.0f;
            }
            Turn = FreeLookTurnScale * FreeLookScale * f;
        } else if (Game.GenFlags[0xa3] == 0 && (Flags2 & 0x8000000) == 0) {
            Turn = FreeLookScale * GPad->FreeLookX * FreeLookTurnScale + (1.0f - ZoomLevel) * Turn;
        } else {
            Turn = FreeLookScale * GPad->FreeLookX * FreeLookTurnScale + Turn;
        }
        if (Turn > MaxTurn) {
            Turn = MaxTurn;
        } else {
            if (Turn < -MaxTurn) {
                Turn = -MaxTurn;
            }
        }
    } else if (FreeLookMode != 0) {
        Turn = 0.0f;
        Scale = LookTurnScale * ZoomLookScale;
        GlideMode = 0;
        MoveSpeed = 0.0f;
        SideStepSpeed = 0.0f;
    }
    if (GlideMode != 0) {
        Scale = GlideTurnScale;
    }
    if (0 == StrafeOn) {
        SideStepSpeed = 0.0f;
    } else if (SideStepSpeed > 6.0f) {
        SideStepSpeed = 6.0f;
    } else {
        if (SideStepSpeed < -6.0f) {
            SideStepSpeed = -6.0f;
        }
    }
    if (StrafeOn != 0) {
        if (ClimbWallMode != 0 && ClimbStrafeMode != 0) {
            AutoStraffe = DAT_006517c0->GetClimbStrafeMtx(TerrMtx(), ClimbAbilityTrigger, ClimbStrafeMode, (float)ClimbStrafeSplineLookAhead, AutoStraffeMtx);
        }
        if (TargetLocked == 0 || ((LastTargetId == 0 && LockedToLego == 0) || ZoomState != 0)) {
            if (AutoStraffe != 0 && FreeLookMode == 0) {
                NuVecInvMtxRotate((NUVEC *)&LocalDir, (NUVEC *)&AutoStraffeMtx, (NUMTX *)&TerrMtx());
                Dir = NuAtan2D(LocalDir.x, LocalDir.z);
                f = ZoomOutScale * StraffeScale;
                Dir = Dir - 0x4000;
                f = f * CALCPOW_0_2f;
                NewSeekHalfLife((short *)&DeltaAngY, (short)Dir, f);
            }
        } else {
            NuVecInvMtxRotate((NUVEC *)&LocalDir, (NUVEC *)&TargetMtx.m[2][0], (NUMTX *)&TerrMtx());
            Dir = NuAtan2D(LocalDir.x, LocalDir.z);
            if (ZoomState == 1) {
                NewSeekHalfLife((short *)&DeltaAngY, (short)Dir, CALCPOW_0_03f);
            } else {
                NewSeekHalfLife((short *)&DeltaAngY, (short)Dir, ZoomOutScale * StraffeScale * LockTurnScale * CALCPOW_0_2f);
            }
        }
    }
    if (ClimbWallMode == 0) {
        ClimbStrafeMode = 0;
    }
    if (ClimbWallMode != 0 && ForcedDirectionScale != 0.0f) {
        NuVecInvMtxRotate((NUVEC *)&LocalDir, (NUVEC *)&ForcedDirection, (NUMTX *)&TerrMtx());
        Dir = NuAtan2D(LocalDir.x, LocalDir.z);
        NewSeekHalfLife((short *)&DeltaAngY, (short)Dir, CALCPOW_0_2f * ForcedDirectionScale);
    }
    f = StraffeScale;
    if (Game.GenFlags[0xa3] == 0 && (Flags2 & 0x8000000) == 0) {
        f = (1.0f - ZoomLevel) * f;
    }
    f = 1.0f - f;
    NewSeekHalfLife(&TurnSpeedScale, f * Scale, CALCPOW_0_2f);
    prev = TurnAngRate * ZoomLookScale;
    NewSeekHalfLife(&AngMomY, ((prev * Turn) * TurnSpeedScale) * MainTurnSpeed, CALCPOW_0_1f);
    DeltaAngY = DeltaAngY + (int)((f * AngMomY) * FRAMETIME);
    NuMtxCopy((NUMTX *)&NewMtx, &numtx_identity);
    Up = &TerrChar()->Upwards;
    *(VuVec *)&NewMtx.m[1][0] = *Up;
    NuVecCross((NUVEC *)&NewMtx.m[0][0], (NUVEC *)&NewMtx.m[1][0], (NUVEC *)&TerrMtx().m[2][0]);
    NuVecNorm((NUVEC *)&NewMtx.m[0][0], (NUVEC *)&NewMtx.m[0][0]);
    NewMtx.m[0][3] = 1.0f;
    NuVecCross((NUVEC *)&NewMtx.m[2][0], (NUVEC *)&NewMtx.m[0][0], (NUVEC *)&NewMtx.m[1][0]);
    NewMtx.m[0][3] = 0.0f;
    NewMtx.m[1][3] = 0.0f;
    NewMtx.m[2][3] = 0.0f;
    NewMtx.m[3][3] = 1.0f;
    NewMtx.m[3][0] = 1.0f;
    NewMtx.m[3][1] = 0.0f;
    NewMtx.m[3][2] = 0.0f;
    NuMtxPreRotateY((NUMTX *)&NewMtx, (short)DeltaAngY);
    if (TerrEdgeFlag != 0) {
        OffGroundTimer = 0.0f;
    } else {
        OffGroundTimer = FRAMETIME + OffGroundTimer;
        // FRAMETIME * Gravity stays on the x87 stack through the glide test and is stored once, as the
        // original (0x49594f-0x49595b): the ternary keeps it there, an if stored and reloaded it.
        Scale = GlideMode != 0 ? FRAMETIME * Gravity * 0.5f : FRAMETIME * Gravity;
        VuVecScaleAccum(&TerrChar()->Velocity, Up, Scale);
        if (MegaJump != 0) {
            MegaJumpVelocity.y = Scale + MegaJumpVelocity.y;
        }
    }
    }
    GlideMode = 0;
    VuVec *Vel;
    Vel = &TerrChar()->Velocity;
    NuVecInvMtxRotate((NUVEC *)&Resolved, (NUVEC *)Vel, (NUMTX *)&TerrMtx());
    if (Resolved.x > FrictionX) {
        Resolved.x = Resolved.x - FrictionX;
    } else if (-FrictionX > Resolved.x) {
        Resolved.x = FrictionX + Resolved.x;
    } else {
        Resolved.x = 0.0f;
    }
    if (Resolved.z > FrictionZ) {
        Resolved.z = Resolved.z - FrictionZ;
    } else if (-FrictionZ > Resolved.z) {
        Resolved.z = FrictionZ + Resolved.z;
    } else {
        Resolved.z = 0.0f;
    }
    NewSeekHalfLife(&Resolved.z, MoveSpeed, CALCPOW_0_1f);
    NuVecMtxRotate((NUVEC *)Vel, (NUVEC *)&Resolved, (NUMTX *)&NewMtx);
    if (MegaJump != 0) {
        Vel->x = MegaJumpVelocity.x;
        TerrChar()->Velocity.y = MegaJumpVelocity.y;
        TerrChar()->Velocity.z = MegaJumpVelocity.z;
    }
    if (FreeLookMode == 0 || DirectSideStepSpeed != 0.0f) {
        float cur;

        if (LastTargetId == 0 || ZoomState != 0) {
            if (AutoStraffe != 0) {
                StraffeDir = *(VuVec *)&AutoStraffeMtx.m[0][0];
            } else {
                StraffeDir = *(VuVec *)&NewMtx.m[0][0];
            }
        } else {
            VuVec *TPos = GetTargetPos(LastTargetId);

            Temp.x = GetPos().x - TPos->x;
            Temp.y = GetPos().y - TPos->y;
            Temp.z = GetPos().z - TPos->z;
            NuVecCross((NUVEC *)&Temp, (NUVEC *)&Temp, (NUVEC *)Up);
            NuVecNorm((NUVEC *)&StraffeDir, (NUVEC *)&Temp);
            StraffeDir.w = 1.0f;
        }
        f = StraffeScale;
        float SumAbs;
        SumAbs = NuFabs(SideStepSpeed + DirectSideStepSpeed);
        if (SumAbs > MainSideStepSpeed) {
            float k = MainSideStepSpeed / SumAbs;

            SideStepSpeed = SideStepSpeed * k;
            DirectSideStepSpeed = k * DirectSideStepSpeed;
        }
        if (DirectSideStepSpeed != 0.0f) {
            f = (SideStepSpeed * StraffeScale + DirectSideStepSpeed) / (SideStepSpeed + DirectSideStepSpeed);
        }
        prev = cur = StraffeDir.x * Vel->x + StraffeDir.y * Vel->y + StraffeDir.z * Vel->z;
        NewSeekHalfLife(&cur, SideStepSpeed + DirectSideStepSpeed, CALCPOW_0_1f);
        if (MegaJump == 0) {
            VuVecScaleAccum(Vel, &StraffeDir, (cur - prev) * f);
        }
        NuVecInvMtxRotate((NUVEC *)&Resolved, (NUVEC *)Vel, (NUMTX *)&TerrMtx());
    }
    *(Vec4Copy *)&TerrMtx().m[0][0] = *(Vec4Copy *)&NewMtx.m[0][0];
    *(Vec4Copy *)&TerrMtx().m[1][0] = *(Vec4Copy *)&NewMtx.m[1][0];
    *(Vec4Copy *)&TerrMtx().m[2][0] = *(Vec4Copy *)&NewMtx.m[2][0];
    if (ForcedVelocityScale != 0.0f) {
        VuVec *FV = &ForcedVelocity;
        f = FV->z * FV->z + FV->y * FV->y + FV->x * FV->x;
        if (f != 0.0f && MegaJump == 0) {
            VuVecScaleAccum(Vel, FV,
                            (1.0f - (FV->x * Vel->x + FV->y * Vel->y +
                                     FV->z * Vel->z) / f) * ForcedVelocityScale);
        }
    }
    {
        VuVec FloorVel;

        VuVecAddScale(&FloorVel, Vel, Up,
                      -(Up->x * Vel->x + Up->y * Vel->y +
                        Up->z * Vel->z));
        prev = 0.0f;
        f = FloorVel.x * FloorVel.x + (FloorVel.y * FloorVel.y + FloorVel.z * FloorVel.z);
    }
    MaxTurn = SideStepSpeed + DirectSideStepSpeed;
    if (PcInput_PortIsKeyboard(0) != 0) {
        prev = 0.5f;
    }
    if (ClimbWallMode == 0) {
        goto Anim;
    }
    if (TheDownloadManager != 0) {
        float absMoveSpeed;
        absMoveSpeed = NuFabs(MoveSpeed);
        if (MoveSpeed >= WalkSpeedSqr) {
            TheDownloadManager->Toy.toyAnmBeginClimb(1);
        } else if (-WalkSpeedSqr >= MoveSpeed) {
            TheDownloadManager->Toy.toyAnmBeginClimb(2);
        } else {
            TheDownloadManager->Toy.toyAnmBeginClimb(0);
        }
        if (MaxTurn > absMoveSpeed) {
            TheDownloadManager->Toy.toyAnmBeginClimb(3);
        } else if (-absMoveSpeed > MaxTurn) {
            TheDownloadManager->Toy.toyAnmBeginClimb(4);
        }
        goto Anim;
    }
    goto Fixups;
Anim:
    if (TheDownloadManager != 0 && (st = TheDownloadManager->Toy.Anim_State, st != 0x16) && st != 0x15 && st != 0x17 && st != 0x18 && st != 0x19 &&
        st != 10 && st != 0xb && st != 0xc && st != 8 && st != 9 && st != 0x1a && st != 0x28 && DizzyNowTimer == 0.0f) {
        if (f >= RunSpeedSqr) {
            MoveState = 3;
            TheDownloadManager->Toy.toyAnmBeginRun(3);
        } else if (f >= WalkSpeedSqr || MoveSpeed * MoveSpeed + MaxTurn * MaxTurn >= WalkSpeedSqr) {
            if (GPad->Move > 0.5f || GPad->Move < -0.5f) {
                if (GPad->Move > 0.0f) {
                    MoveState = 3;
                    TheDownloadManager->Toy.toyAnmBeginRun(3);
                } else {
                    MoveState = 4;
                    TheDownloadManager->Toy.toyAnmBeginRun(4);
                }
            } else {
                MoveState = 1;
                if (GPad->Move > 0.05f) {
                    TheDownloadManager->Toy.toyAnmBeginRun(1);
                } else if (GPad->Move < -0.05f) {
                    MoveState = 2;
                    TheDownloadManager->Toy.toyAnmBeginRun(2);
                } else {
                    goto Fixups;
                }
            }
        } else {
            float f;
            if (StrafeOn == 0 && (f = NuFabs(Turn)) > prev && (DAT_00652cbc->Flags2 & 0x8000000) == 0 && ScopeOn == 0) {
                if (NuFabs(Turn) >= TurnWalkLimit) {
                    MoveState = 3;
                    TheDownloadManager->Toy.toyAnmBeginRun(3);
                } else {
                    MoveState = 1;
                    TheDownloadManager->Toy.toyAnmBeginRun(MoveState);
                }
            } else {
                MoveState = 0;
                if (TheDownloadManager->Toy.Anim_State != 0x16 && TheDownloadManager->Toy.Anim_State != 0x15) {
                    TheDownloadManager->Toy.toyAnmBeginIdle();
                }
                goto Fixups;
            }
        }
    }
Fixups:
    st = MoveState;
    if (st == 1 || st == 3) {
        float FabsMoveSpeed;
        FabsMoveSpeed = NuFabs(MoveSpeed);
        if (MaxTurn > FabsMoveSpeed) {
            MoveState = 6;
            if (TheDownloadManager != 0) {
                TheDownloadManager->Toy.toyAnmBeginRun(6);
            }
        } else if (-FabsMoveSpeed > MaxTurn) {
            MoveState = 5;
            if (TheDownloadManager != 0) {
                TheDownloadManager->Toy.toyAnmBeginRun(5);
            }
        } else if (MoveSpeed < 0.0f) {
            if (st == 3) {
                MoveState = 4;
                if (TheDownloadManager != 0) {
                    TheDownloadManager->Toy.toyAnmBeginRun(4);
                }
            } else {
                MoveState = 2;
                if (TheDownloadManager != 0) {
                    TheDownloadManager->Toy.toyAnmBeginRun(2);
                }
            }
        }
    }
Final:
    if ((Flags2 & 0x8000000) != 0 || StrafeOn != 0) {
        Turn = 0.0f;
    }
    f = Turn;
    if (TheDownloadManager != 0) {
        TheDownloadManager->Toy.CurTurnSpeed = Turn;
    }
    NewSeekHalfLife(&TurnPredictionSpeedFast, Turn, CALCPOW_0_1f);
    NewSeekHalfLife(&TurnPredictionSpeedSlow, f, CALCPOW_0_2f);
}

/* Process: how far the player may fall before dying, and the glow modes' times. */
// GLOBAL: BIONICLE 0x605a9c
static float OffGroundDeathTime = 1000.0f;
// GLOBAL: BIONICLE 0x605abc
static float GlowTimeHurt = 0.1f;
/* Whether the creatures are to blow up (set by the cheats), and last frame's fire button. */
// GLOBAL: BIONICLE 0x652cf8
static int KamikazeeOn;
// GLOBAL: BIONICLE 0x652cfc
static int LastFirePressed;

// FUNCTION: BIONICLE 0x4995b0
void FPSPlayer::Process(gamepad_s *GamePad, NUPAD **Pad) {
    int FireDb;
    int Fire;
    int i;
    int LevSlot;

    if (theCutSceneManager != 0 && (theCutSceneManager->CutCameraInUseCount != 0 || theCutSceneManager->CutCameraScene != 0)) {
        return;
    }
    if (KamikazeeOn != 0 && theCreatureManager != 0) {
        theCreatureManager->KamikazeeCreatures();
    }
    if (bProcessOnFlag == 0) {
        return;
    }
    if (DAT_00648c40 != 0) {
        return;
    }
    if (Game.DemoPan != 0) {
        return;
    }
    if (OffGroundTimer > OffGroundDeathTime) {
        Dead = 1;
    }
    FireDb = 0;
    if (GamePad->FirePrimary != 0 && LastFirePressed != GamePad->FirePrimary) {
        FireDb = 1;
    }
    LastFirePressed = GamePad->FirePrimary;
    if (SwitchFireTimer > 0.0f && SwitchFireTimer < 0.55f && FireDb != 0 && LastCharacterSlot != CurrentCharacterSlot) {
        SwitchFireTimer = SwitchFireTimer + 0.4f;
    }
    if (GamePad->FirePrimary != 0) {
        LastCharacterSlot = CurrentCharacterSlot;
    }
    ProcessTimer(SwitchFireTimer);
    if (GamePad->FirePrimary == 0) {
        BlockFireTimer = 0.0f;
    } else {
        ProcessTimer(BlockFireTimer);
    }
    ProcessTimer(IdealCharacterChangeTimer);
    LevSlot = Game.LevelsAvailable->CurrentLevelSlot;
    if (GamePad->BringOnHud != 0 && theCutSceneManager->CutCameraInUseCount == 0 && DAT_0064dc44 == 0 && Game.LevelsAvailable->BonusStage[LevSlot] == 0 && LevSlot > -1) {
        if (CanistWinGold != 0) {
            CanistWinGold->Activate(1);
        }
        if (CanistWinSilv != 0 && Game.LevelsAvailable->LevelTypeSlot[LevSlot] != 3 && Game.LevelsAvailable->LevelSetSlot[LevSlot] != 8) {
            CanistWinSilv->Activate(1);
        }
        if (ZamorWindow != 0 && Game.LevelsAvailable->LevelTypeSlot[LevSlot] != 3 && Game.LevelsAvailable->LevelSetSlot[LevSlot] != 8) {
            ZamorWindow->Activate(1);
        }
    }
    if (ActivateLevelCompleteFlagTimer != 0.0f && ProcessTimer(ActivateLevelCompleteFlagTimer) != 0) {
        Game.GenFlags[0x4b] = 1;
    }
    if (GuarenteeBossFinishTimer != 0.0f) {
        if (ProcessTimer(GuarenteeBossFinishTimer) != 0) {
            SetAIMessage(AISYS, "MaskCollected", 1.0f, 0);
            ActivateLevelCompleteFlagTimer = 30.0f;
        }
    }
    if (Game.GenFlags[4] != 0 || OnDeathFlag != 0) {
        Game.GenFlags[4] = 0;
        OnDeathFlag = 0;
        OnDeath();
    }
    if (Game.GenFlags[5] == 1) {
        if (DAT_0064dc44 != 0) {
            for (i = 0; i < 6; i++) {
                if (CharacterSlots[i] != 13) {
                    UpdateTheMaskGivenChoice(i);
                    CharacterPendingResurrection[i] = 0;
                    if (Game.GenFlags[0xa] == 0) {
                        SetupCharacterFromSlot(i);
                    }
                }
            }
        } else {
            for (i = 0; i < 7; i++) {
                if (CharacterSlots[i] != 13) {
                    UpdateTheMaskGivenChoice(i);
                    CharacterPendingResurrection[i] = 0;
                    if (Game.GenFlags[0xa] == 0) {
                        SetupCharacterFromSlot(i);
                    }
                }
            }
        }
        Game.GenFlags[5] = 2;
    }
    if (Game.GenFlags[0x3e] != 0) {
        Game.GenFlags[0x3e] = 0;
        CurrentLegoCount = DAT_00652cbc->GetGoldPrice() + CurrentLegoCount;
        CollectedLegoCount = DAT_00652cbc->GetGoldPrice() + CollectedLegoCount;
    }
    if (Game.GenFlags[0x89] != 0) {
        Game.GenFlags[0x89] = 0;
        CurrentLegoCount = CurrentLegoCount + 1000000.0f;
        CollectedLegoCount = CollectedLegoCount + 1000000.0f;
    }
    if (InsideContext != 0 && DAT_006517c0->CurrentContextMoveArea != 0 && DAT_006517c0->CurrentContextMoveArea->Type == 2) {
        GamePad->Move = 0.0f;
        GamePad->Turn = 0.0f;
        GamePad->FreeLookX = 0.0f;
        GamePad->FreeLookY = 0.0f;
        GamePad->FirePrimary = 0;
    }
    ProcessTimer(ClimbWallModeEnterTimer);
    ProcessTimer(InvulnerabilityTime);
    if (ProcessTimer(RespawnInvulTime) == 0) {
        InvulnerabilityTime = 0.1f;
    } else if (Dead == 0) {
        RespawnFullDeath = 0;
    }
    Attack = 0;
    if (Game.GenFlags[0x40] != 0) {
        Game.GenFlags[0x40] = 0;
        {
            float h;
            h = (float)((int)PlayerHealth + 20);
            float m;
            m = (float)MaxHealth;

            PlayerHealth = h > m ? m : h;
        }
        if (GlowMode == 0) {
            GlowMode = 2;
            GlowModeTimer = HealthGlowTime;
        }
        PlaySfxById(SfxIdCollectHealth, 0);
    }
    TerrChar()->ProcessBegin();
    *(VuVec *)&AABBMin = GetPos();
    AABBMin.x = AABBMin.x - TerrChar()->RadiusVec.x;
    AABBMin.y = AABBMin.y - TerrRadiusVecY;
    AABBMin.z = AABBMin.z - TerrChar()->RadiusVec.z;
    *(VuVec *)&AABBMax = GetPos();
    AABBMax.x = AABBMax.x + TerrChar()->RadiusVec.x;
    AABBMax.y = TerrRadiusVecY + AABBMax.y;
    AABBMax.z = TerrChar()->RadiusVec.z + AABBMax.z;
    ProcessDeath(GamePad);
    if (ProcessTimer(GlowModeTimer) != 0) {
        GlowMode = 0;
    }
    ProcessGoldMode(GamePad);
    ProcessHealthPulse();
    ProcessAbilityTrigger(GamePad);
    ProcessCheckpoints(GamePad);
    ProcessBossKill();
    ProcessCrouchAim(GamePad);
    ProcessRadiusChange(GamePad);
    ProcessZoomDrift(GamePad);
    ProcessMove(GamePad);
    ProcessLookLimits(GamePad);
    ProcessContextMovement(GamePad);
    Terrain();
    ProcessAutoLook(GamePad);
    ProcessMegaJump(GamePad);
    ProcessFreeLook(GamePad);
    CalcCameraMtx();
    if (DAT_006517c0 == 0 || DAT_006517c0->MagnetFadeMode == 0) {
        ProcessTarget(GamePad);
    }
    ProcessZoom(GamePad);
    ProcessCharacters(GamePad);
    ProcessCharInst(GamePad);
    ProcessWeapons(GamePad);
    ProcessHealthBar();
    ProcessPlayer();
    if (Face != 0) {
        Face->Process(GamePad);
    }
    ProcessPrediction();
    if (Hurt != 0) {
        if (GlowMode == 0) {
            GlowMode = 3;
            GlowModeTimer = GlowTimeHurt;
        }
        PlaySfxById(HurtSfxId, (NUVEC *)&GetPos());
    }
    Hurt = 0;
    ForcedTargetId = 0;
    UpdateMagnetised();
    int IsGameOver;
    IsGameOver = 1;
    for (i = 0; i < 7; i++) {
        if (CharacterDeathTime[i] == 0.0f && CharacterSlots[i] != 13) {
            IsGameOver = 0;
        }
    }
    if (IsGameOver != 0 && theGuiMaker != 0) {
        theGuiMaker->ActivateWindow("GameOver", 1);
    }
    if (ZamorWindow != 0) {
        if (CurrentZamorsCount >= ((leveldata_s *)DAT_006509e8)->DesiredZamors && theCutSceneManager->CutCameraInUseCount == 0) {
            ZamorWindow->Activate(1);
        }
        if (theCutSceneManager->CutCameraInUseCount != 0 && ZamorWindow->active != 0) {
            ZamorWindow->Activate(0);
        }
    }
    TerrChar()->ProcessEnd();
    Fire = 0;
    if (AbilityTargetInfo != 0 && AbilityTargetInfo->type == 1 && DAT_00652cbc->CurrentCharacterSlot == 4) {
        if (AbilityTargetInfo != CritterTargetInfo) {
            Fire = GamePad->SpecialAbilityDB;
        } else {
            Fire = GamePad->SpecialAbility;
        }
        if (Fire != 0) {
            ((Creature *)AbilityTargetInfo->DamageFnDataParent)->Constract();
            CritterTargetInfo = AbilityTargetInfo;
            DAT_00652cbc->ForcedTargetId = (bh_intptr_t)AbilityTargetInfo;
            TheDownloadManager->Toy.toyAnmBeginConstract(MoveState);
        }
    }
    if (Fire == 0) {
        CritterTargetInfo = 0;
    }
    if (AbilityTargetInfo != 0 && AbilityTargetInfo->type == 3 && DAT_00652cbc->CurrentCharacterSlot == 4) {
        if (AbilityTargetInfo != RebuildTargetInfo) {
            Fire = GamePad->SpecialAbilityDB;
        } else {
            Fire = GamePad->SpecialAbility;
        }
        if (Fire != 0) {
            AbilityTargetInfo->Shootable->Constract = 1;
            RebuildTargetInfo = AbilityTargetInfo;
            DAT_00652cbc->ForcedTargetId = (bh_intptr_t)AbilityTargetInfo;
            TheDownloadManager->Toy.toyAnmBeginConstract(MoveState);
        }
    }
    if (Fire == 0) {
        RebuildTargetInfo = 0;
    }
    if (HudOffTimer > 0.0f) {
        if (theCutSceneManager == 0 || theCutSceneManager->CutCameraInUseCount == 0) {
            HudOffTimer = HudOffTimer - FRAMETIME;
            if (HudOffTimer < 0.0f) {
                HudOffTimer = 0.0f;
            }
        }
    }
    if (GoldMode != 0 || CanGoGold != 0) {
        ZamorWindowActivate();
    }
}

#ifndef _MSC_VER
/* Linux: cl emits an inline function out of line wherever it doesn't inline a call, and other
 * files call that copy (the declarations they see aren't inline); clang keeps a copy only when
 * asked. These are the ones other files call (docs/linux.md 1.11). */
static CHARACTERATTRIB *(FPSPlayer::*const bh_keep_GetCharacterFromSlot)(int) __attribute__((used)) =
    &FPSPlayer::GetCharacterFromSlot;
#endif
