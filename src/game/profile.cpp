#include "profile.h"
#include "pickup.h"
#include "gamesys.h"
#include "support.h"
#include "folded.h"
#include "gui/guimaker/guimaker.h"
extern "C" {
#include "gui/gamemenu/apimenu.h"
#include "gui/gamemenu/apisave.h"
}

extern "C" {
#include "saveload.h"
#include <stdio.h>
#include <string.h>
#include "nutypes.h"
#include "nufile.h"
}
extern "C" {
#include "gamelib/audio.h"
}

/* game/profile.cpp (PC 0x499f30-0x49ee60): the player's save profile. */

/* Placeholder globals of other game files. */
extern "C" int PCGetConfigValue(int index);
extern "C" void PCSetConfigValue(int index, int value);
extern "C" float MENUTEXTSCALE;
extern "C" float MENUSCALE;
extern char DAT_00651d8c[16];
extern "C" int MenuLoadOccurred;
extern float FRAMETIME;
extern float DAT_0069a9bc;
void NuEmptyFolded();
int ZonePirakaType(int Type);

extern "C" int DAT_006c9578;
extern GUIMaker *theGuiMaker;
extern int *DAT_0064dc44;
extern char DAT_00651eb0[128];
extern char DAT_00651e28[128];
extern int DAT_006518f4;
extern CHARACTERATTRIB DAT_0063a7c0[6];
extern FPSPlayer *DAT_00652cbc;
extern PickupManager *ThePickupManager;
extern LevelManager *DAT_006517c0;

/* The PS2's DummyLockItem (a static of GetLockItem). */
// GLOBAL: BIONICLE 0x6547f4
static LOCKITEM DummyLockItem;

// GLOBAL: BIONICLE 0x605b80
static int PIRAKAREMAPTOLEVSET[7] = {2, 3, 6, 5, 4, 7, 8};

// GLOBAL: BIONICLE 0x652d24
TOACFG1 *Profile::ToaUpgrade;

/* The PS2's LastPlayerSel (the last slot played; the save callback reports it). */
// GLOBAL: BIONICLE 0x652d28
static float Debug3;

/* The timer ProcessHardware waits on before saving (PS2: not a named variable). */
// GLOBAL: BIONICLE 0x652d2c
static float SaveTimer;

// GLOBAL: BIONICLE 0x652d34
int LastPlayerSel;

// GLOBAL: BIONICLE 0x652d38
Profile TheProfile;

/* The game's name on the memory card (Shift-JIS), and its icon file. */
// GLOBAL: BIONICLE 0x605210
static char SaveGameName[0x44] = "\x82\x61\x82\x68\x82\x6e\x82\x6d\x82\x68\x82\x62\x82\x6b\x82\x64";

// STRING: BIONICLE 0x5d47c0
// GLOBAL: BIONICLE 0x605254
static char *SaveIconName = "lego.ico";

// FUNCTION: BIONICLE 0x499f30
int Profile::BlockingMenuInProgress() {
    if (GameMenuLevel > 0 && DAT_006c9578 == 0) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x499f50
int __stdcall Profile::UpdateState(LOCKITEM *LockItem) {
    int OldLocked = LockItem->Locked;
    int i;

    LockItem->Locked = 0;
    for (i = 0; i < LockItem->NumRequirementsNeeded; i++) {
        if (LockItem->Requirements[i] == 0) {
            LockItem->Locked = 1;
            break;
        }
    }
    if (LockItem->Locked == 0 && OldLocked != 0) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x499f90
LOCKITEM *Profile::GetLockItem(int Indx, int Y, int X) {
    LEVELSAVAIL *Avail = Game.LevelsAvailable;
    int numLevels = Avail->NumLevelsAvail;
    int i;
    int id;
    int LevelIndex;
    int CompletionId;

    if (Indx == 0) {
        return &MaskLocks[Y][X];
    }
    if (Indx == 1) {
        if (Y <= 2) {
            return &CharLocks[Y][X];
        }
        id = Y * 6 + X;
        LevelIndex = -1;
        DummyLockItem.Locked = 1;
        DummyLockItem.NumRequirementsNeeded = 1;
        DummyLockItem.Requirements[0] = 0;
        for (i = 0; i < numLevels; i++) {
            if (Game.LevelsAvailable->UnlockCharId[i] == id) {
                LevelIndex = i;
                break;
            }
        }
        if (LevelIndex > -1) {
            CompletionId = Game.LevelsAvailable->CompletionId[LevelIndex];
            if (LevelsCompleted[CompletionId] != 0) {
                DummyLockItem.Locked = 0;
                DummyLockItem.Requirements[0] = 1;
            }
        }
        return &DummyLockItem;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x49a060
int Profile::GetLevelUnlocked(int CompletionId) {
    if (LevelsUnlocked[CompletionId] != 0 || Game.GenFlags[0x78] != 0) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x49a090
int Profile::ActionPendingLegoCount(int Amount) {
    if (Amount <= PendingLegoCollected) {
        Game.LevelLegoCollected += Amount;
        PendingLegoCollected -= Amount;
    } else {
        Game.LevelLegoCollected += PendingLegoCollected;
        Amount = PendingLegoCollected;
        PendingLegoCollected = 0;
    }
    TotalLegoCollected += Amount;
    return PendingLegoCollected > 0;
}

// FUNCTION: BIONICLE 0x49a0e0
void Profile::AddLegoCollected(int Amount, int Immediate) {
    Game.LevelLegoCollected = 0;
    if (Immediate != 0) {
        TotalLegoCollected += Amount;
        return;
    }
    PendingLegoCollected += Amount;
}

// FUNCTION: BIONICLE 0x49a120
void Profile::AddTotalWeaponCreatureKills(int WeaponType, int Amount, int Immediate) {
    if (Immediate != 0) {
        TotalCreatureWeaponKills[WeaponType] += Amount;
        return;
    }
    PendingCreatureWeaponKills[WeaponType] += Amount;
}

// FUNCTION: BIONICLE 0x49a150
void Profile::AddCreatureKills(int Type, int Amount, int Immediate) {
    if (Immediate != 0) {
        CreatureKills[Type] += Amount;
        return;
    }
    PendingCreatureKills[Type] += Amount;
}

// FUNCTION: BIONICLE 0x49a180
void Profile::AddTotalCreatureKills(int Amount, int Immediate) {
    if (Immediate != 0) {
        TotalCreatureKills += Amount;
        return;
    }
    PendingAdditionalCreatureKills += Amount;
}

// FUNCTION: BIONICLE 0x49a1c0
int Profile::GetNumRequirements(LOCKITEM *LockItem) {
    int Count = 0;
    int i;

    if (LockItem != NULL) {
        for (i = 0; i < LockItem->NumRequirementsNeeded; i++) {
            if (LockItem->Requirements[i] != 0) {
                Count++;
            }
        }
    }
    return Count;
}

// FUNCTION: BIONICLE 0x49a1f0
int Profile::GetRequirement(int Indx, int Y, int X, int Requirement) {
    int i;
    int id;
    int numLevels = Game.LevelsAvailable->NumLevelsAvail;
    int LevelIndex;
    int CompletionId;

    if (Indx == 0) {
        return MaskLocks[Y][X].Requirements[Requirement];
    }
    if (Indx == 1) {
        if (Y <= 2) {
            return CharLocks[Y][X].Requirements[Requirement];
        }
        id = Y * 6 + X;
        LevelIndex = -1;
        for (i = 0; i < numLevels; i++) {
            if (Game.LevelsAvailable->UnlockCharId[i] == id) {
                LevelIndex = i;
                break;
            }
        }
        if (LevelIndex > -1) {
            CompletionId = Game.LevelsAvailable->CompletionId[LevelIndex];
            return LevelsCompleted[CompletionId] != 0;
        }
        return 0;
    }
    return AchievmentsUnlocked[Y * 7 + X];
}

// FUNCTION: BIONICLE 0x49a2b0
int Profile::GetLocked(int Indx, int Y, int X) {
    int i;
    int id;
    int numLevels = Game.LevelsAvailable->NumLevelsAvail;
    int LevelIndex;
    int CompletionId;

    if (Indx == 0) {
        return MaskLocks[Y][X].Locked;
    }
    if (Indx == 1) {
        if (Y <= 2) {
            return CharLocks[Y][X].Locked;
        }
        id = Y * 6 + X;
        LevelIndex = -1;
        for (i = 0; i < numLevels; i++) {
            if (Game.LevelsAvailable->UnlockCharId[i] == id) {
                LevelIndex = i;
                break;
            }
        }
        if (LevelIndex > -1) {
            CompletionId = Game.LevelsAvailable->CompletionId[LevelIndex];
            return LevelsCompleted[CompletionId] == 0;
        }
        return 1;
    }
    return AchievmentsUnlocked[Y * 7 + X] == 0;
}

// FUNCTION: BIONICLE 0x49a380
void Profile::ActionPendingBionicle() {
    int i;

    for (i = 0; i < 3; i++) {
        CreatureKills[i] += PendingCreatureKills[i];
    }
    for (i = 0; i < 3; i++) {
        PendingCreatureKills[i] = 0;
    }
    TotalCreatureKills += PendingAdditionalCreatureKills;
    PendingAdditionalCreatureKills = 0;
    for (i = 0; i < 13; i++) {
        TotalCreatureWeaponKills[i] += PendingCreatureWeaponKills[i];
        PendingCreatureWeaponKills[i] = 0;
    }
}

// FUNCTION: BIONICLE 0x49a410
int Profile::GetPrefWideScreen() {
    return Preferences.WideScreenMode;
}

// FUNCTION: BIONICLE 0x49a420
void Profile::SetPrefWideScreen(int Val) {
    Preferences.WideScreenMode = Val;
}

// FUNCTION: BIONICLE 0x49a430
__inline int Profile::GetPirakaUnlocked(int Slot) {
    int Cheat = Game.GenFlags[5] != 0 && Slot < 6;

    return PirakaUnlocked[Slot] | PirakaUnlocked[6] | Cheat;
}

// FUNCTION: BIONICLE 0x49a470
int Profile::IsPirakaPending(int PirakaId) {
    int CompletionId;

    if (GetPirakaUnlocked(PirakaId) != 0) {
        return 0;
    }
    CompletionId = Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->LevelSet[PIRAKAREMAPTOLEVSET[PirakaId] + 1].Indx - 1];
    if (LevelCompletePending != CompletionId) {
        if (LevelsCompleted[CompletionId] == 0) {
            return 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x49a4f0
int Profile::SetRequirement(int Indx, int Y, int X, int Requirement, int State, int Immediate, NEWUNLOCK *NewUnlock) {
    LOCKITEM *LockItem;

    if (Immediate == 0 && NumPending < 20) {
        Pending[NumPending].Indx = Indx;
        Pending[NumPending].Y = Y;
        Pending[NumPending].X = X;
        Pending[NumPending].Requirement = Requirement;
        Pending[NumPending].State = State;
        NumPending++;
    } else {
        LockItem = GetLockItem(Indx, Y, X);
        if (LockItem != NULL) {
            LockItem->Requirements[Requirement] = State;
            if (UpdateState(LockItem) != 0) {
                if (NewUnlock != NULL) {
                    NewUnlock->UnlockType = Indx;
                    NewUnlock->UnlockId = X + (Indx == 0 ? Y * 5 : Y * 3) * 2;
                }
                return 1;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x49a5d0
void __stdcall Profile::SetLocked(LOCKITEM *LockItem, int State) {
    int i;

    if (LockItem != NULL) {
        for (i = 0; i < LockItem->NumRequirementsNeeded; i++) {
            LockItem->Requirements[i] = State == 0;
        }
        LockItem->Locked = 0;
        for (i = 0; i < LockItem->NumRequirementsNeeded; i++) {
            if (LockItem->Requirements[i] == 0) {
                LockItem->Locked = 1;
                break;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x49a630
void Profile::SetLocked(int Indx, int Y, int X, int State) {
    SetLocked(GetLockItem(Indx, Y, X), State);
}

// FUNCTION: BIONICLE 0x49a660
void Profile::CalcCreatureDifficulty() {
    int i;

    CreatureDiffLev = 0;
    for (i = 1; i <= 24; i++) {
        if (LevelsCompleted[i] != 0) {
            CreatureDiffLev++;
        }
    }
    if (CreatureDiffLev > 24) {
        CreatureDiffLev = 24;
    }
}

// FUNCTION: BIONICLE 0x49a6e0
void Profile::SetPirakaUnlocked(int Slot, int State) {
    if (State != 0 && GetPirakaUnlocked(Slot) == 0) {
        Game.PirakaUnlocked = Slot;
    }
    PirakaUnlocked[Slot] = State;
}

// FUNCTION: BIONICLE 0x49a740
__inline void Profile::SetPrefSFXVolume(float Vol) {
    if (Preferences.SFXVol != Vol) {
        Preferences.SFXVol = Vol;
    }
}

// FUNCTION: BIONICLE 0x49a760
__inline void Profile::SetPrefMusicVolume(float Vol) {
    if (Preferences.MusicVol != Vol) {
        Preferences.MusicVol = Vol;
    }
}

// FUNCTION: BIONICLE 0x49a780
PENDINGUNLOCK *Profile::GetNextPending(int IndxRequired) {
    if (IndxRequired == -1) {
        NextPendingCounts[0] = 0;
        NextPendingCounts[1] = 0;
        NextPendingCounts[2] = 0;
        return NULL;
    }
    while (NextPendingCounts[IndxRequired] < NumPending) {
        if (Pending[NextPendingCounts[IndxRequired]].Indx == IndxRequired) {
            return &Pending[NextPendingCounts[IndxRequired]++];
        }
        NextPendingCounts[IndxRequired]++;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x49a800
void xCreateToaUpgradeList() {
    if (Profile::ToaUpgrade == NULL) {
        Profile::ToaUpgrade = (TOACFG1 *)BigBuffer.MemPtr->voidptr;
        BigBuffer.MemPtr->intaddr += sizeof(TOACFG1) * 6;
        memset(Profile::ToaUpgrade, 0, sizeof(TOACFG1) * 6);
    }
}

// FUNCTION: BIONICLE 0x49a830
void Profile::FillUpgradeToaLevel(int Slot, int Type, int Lev, float Val) {
    if (Slot > 6 || Slot < 0) {
        return;
    }
    switch (Type) {
    case 0:
        ToaUpgrade[Slot].Weapon[Lev].activate = (int)Val;
        break;
    case 1:
        ToaUpgrade[Slot].Ability[Lev].activate = (int)Val;
        break;
    case 2:
        ToaUpgrade[Slot].Armour[Lev].damage = Val;
        break;
    }
}

// FUNCTION: BIONICLE 0x49a8c0
float Profile::GetToaStrengthLevel(int Slot) {
    if (Slot < 6) {
        return ToaUpgrade[Slot].Armour[ToaStrengthLevel[Slot]].damage;
    }
    return 0.4f;
}

// FUNCTION: BIONICLE 0x49a900
int Profile::GetToaAbilityLevel(int Slot) {
    if (Slot < 6) {
        return ToaUpgrade[Slot].Ability[ToaAbilityLevel[Slot]].activate;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x49a930
__inline int Profile::GetToaWeaponLevel(int Slot) {
    if (Slot < 6) {
        return ToaUpgrade[Slot].Weapon[ToaWeaponLevel[Slot]].activate;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x49a960
int Profile::HardwareCheckCompleted() {
    if (Game.GenFlags[0x6a] == 0 && HaveCheckedHardwareCompleted == 0) {
        return 0;
    }
    return 1;
}

/* PS2 DrawAutoSaveFunc: shows the "Autosave" window (or "Autosave2" in a game menu). */
// GLOBAL: BIONICLE 0x652d30
static int AutoSaveDisabled;

// FUNCTION: BIONICLE 0x49a980
void Profile::DrawAutoSaveFunc() {
    if (AutoSaveDisabled == 0) {
        if (AutosaveWindow == NULL && theGuiMaker != NULL) {
            // STRING: BIONICLE 0x5d55c8
            AutosaveWindow = theGuiMaker->FindWindow("Autosave", 1);
        }
        if (AutosaveWindow2 == NULL && theGuiMaker != NULL) {
            // STRING: BIONICLE 0x5d55bc
            AutosaveWindow2 = theGuiMaker->FindWindow("Autosave2", 1);
        }
        if (GameMenuLevel > 0 && theGuiMaker != NULL) {
            if (AutosaveWindow2 != NULL) {
                AutosaveWindow2->Activate(1);
            }
        } else if (AutosaveWindow != NULL) {
            AutosaveWindow->Activate(1);
        }
    }
}

// FUNCTION: BIONICLE 0x49aa70
void Profile::MemCardSlotDraw(float x, float y, int highlight, int slot) {
    GUIWindow *w;
    MemCardInfoStuff *info;
    unsigned int code;
    int idx;
    float ww;

    if (theGuiMaker != NULL) {
        idx = slot % 6;
        info = &MemCardInfo[idx];
        w = MemCardWindow[idx];
        if (w != NULL) {
            info->active = (unsigned char)(saveload_slotused[slot] != 0);
            info->Slot = slot;
            code = saveload_slotcode[slot];
            if (code != 0xff) {
                info->Mask = code >> 16;
                info->Percent = code & 0xffff;
            } else {
                info->Mask = 0;
                info->Percent = 0;
            }
            w->Activate(1);
            ww = w->w;
            if (Preferences.WideScreenMode != 0) {
                x *= 1.33f;
            }
            w->SetCurrentPos((x * 380.0f + 320.0f) - ww * 0.5f, (y * 480.0f + 315.0f) - w->h * 0.5f);
            if (highlight == 0) {
                NewSeekHalfLife(&w->aalpha[0], 0.4f, DAT_0069a9bc);
                info->Selected = 0;
            } else {
                NewSeekHalfLife(&w->aalpha[0], 1.0f, DAT_0069a9bc);
                info->Selected = 1;
            }
        }
    }
}

/* The memory card slot whose window is the given window's topmost parent (-1: none). */
// FUNCTION: BIONICLE 0x49aa30
int Profile::FindMemCardSlot(GUIWindow *w) {
    GUIWindow *top = theGuiMaker->GetTopmostParent(w);
    int i;

    for (i = 0; i < 6; i++) {
        if (top == MemCardWindow[i]) {
            return i;
        }
    }
    return -1;
}

/* The PS2's achievement ids, one per achievement slot (NuOnlineAchievementAchieved is empty on PC). */
// GLOBAL: BIONICLE 0x5d54f8
static int AchievementIds[49] = {1,  2,  3,  4,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18,
                                 19, 20, 21, 22, 23, 24, 25, 26, 30, 31, 32, 27, 28, 29, 33, 34, 35,
                                 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 50, 52};

extern "C" void NuOnlineAchievementAchieved(int achievementID);

// FUNCTION: BIONICLE 0x49bcb0
int Profile::UpdateBionicleUnlocksAchievments() {
    int NewUnlocks[48];
    int NewAchievments[49];
    int BossLevelIndx;
    int NumLev4Completed;
    int NumZonesOpened;
    int NumExtraUnlocksRequired;
    int Indx;
    int CompId;
    int ZoneType;
    int *Final;
    int NoPiraka;
    int i;
    int j;

    for (i = 0; i < 48; i++) {
        NewUnlocks[i] = 0;
    }
    for (i = 0; i < 49; i++) {
        NewAchievments[i] = 0;
    }
    for (i = 0; i < 50; i++) {
        if (Game.LevelsAvailable->CompletionId[i] != 0 &&
            (Game.LevelsAvailable->UnlockedById[i] == 0 ||
             LevelsCompleted[Game.LevelsAvailable->UnlockedById[i]] != 0)) {
            NewUnlocks[Game.LevelsAvailable->CompletionId[i]] = 1;
        }
    }
    if (Game.GenFlags[0x9c] == 0) {
        NumLev4Completed = 0;
        for (i = 0; i < 6; i++) {
            Indx = Game.LevelsAvailable->LevelSet[i + 2].Indx + Game.LevelsAvailable->LevelSet[i + 2].NumLevels;
            if (LevelsCompleted[Game.LevelsAvailable->CompletionId[Indx - 1]] != 0) {
                NumLev4Completed++;
            }
        }
        NumZonesOpened = 0;
        for (i = 0; i < 6; i++) {
            Indx = Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->LevelSet[i + 2].Indx];
            if (NewUnlocks[Indx] != 0) {
                NumZonesOpened++;
            }
        }
        NumExtraUnlocksRequired = NumLev4Completed - NumZonesOpened + 3;
        if (NumLev4Completed != 0 && NumExtraUnlocksRequired > 0) {
            for (i = 0; i < 6; i++) {
                if (NumExtraUnlocksRequired > 0) {
                    Indx = Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->LevelSet[i + 2].Indx];
                    if (NewUnlocks[Indx] == 0) {
                        NewUnlocks[Indx] = 1;
                        NumExtraUnlocksRequired--;
                    }
                }
            }
        }
    }
    BossLevelIndx = Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->LevelSet[8].Indx];
    Final = &NewUnlocks[BossLevelIndx];
    *Final = 1;
    for (i = 0; i < 6; i++) {
        Indx = Game.LevelsAvailable->LevelSet[i + 2].Indx + Game.LevelsAvailable->LevelSet[i + 2].NumLevels;
        if (LevelsCompleted[Game.LevelsAvailable->CompletionId[Indx - 1]] == 0) {
            *Final = 0;
        }
    }
    for (i = 0; i < 50; i++) {
        if (Game.LevelsAvailable->CompletionId[i] != 0 &&
            LevelsCompleted[Game.LevelsAvailable->CompletionId[i]] != 0) {
            ZoneType = ZonePirakaType(Game.LevelsAvailable->LevelType[i]) - 6;
            if (ZoneType == 6 || (ZoneType >= 0 && Game.LevelsAvailable->LevelTypeSlot[i] == 3)) {
                if (Game.GenFlags[5] == 0 || ZoneType >= 6) {
                    NoPiraka = 0;
                } else {
                    NoPiraka = 1;
                }
                if ((PirakaUnlocked[6] | PirakaUnlocked[ZoneType] | NoPiraka) == 0) {
                    Game.PirakaUnlocked = ZoneType;
                }
                PirakaUnlocked[ZoneType] = 1;
            }
        }
    }
    if (LevelsCompleted[BossLevelIndx] != 0) {
        if (PirakaUnlocked[6] == 0) {
            Game.PirakaUnlocked = 6;
        }
        PirakaUnlocked[6] = 1;
    }
    LevelsUnlocked[0] = 1;
    for (i = 1; i < 48; i++) {
        if (NewUnlocks[i] != 0 && LevelsUnlocked[i] == 0 && Game.NumLevelsUnlocked < 50) {
            for (j = 0; j < 50; j++) {
                if (Game.LevelsAvailable->CompletionId[j] == i) {
                    Game.LevelsUnlocked[Game.NumLevelsUnlocked] = j;
                    Game.NumLevelsUnlocked++;
                }
            }
        }
        LevelsUnlocked[i] = NewUnlocks[i];
    }
    LevelsUnlocked[26] = GoodieLocks[1][13];
    LevelsUnlocked[27] = GoodieLocks[1][14];
    LevelsUnlocked[28] = GoodieLocks[1][15];
    for (i = 0; i < 25; i++) {
        NewAchievments[i] = LevelsCompleted[i + 1];
    }
    if (CreatureKills[0] >= 100) {
        NewAchievments[0x1c] = 4;
    }
    if (CreatureKills[0] >= 500) {
        NewAchievments[0x1d] = 4;
    }
    if (CreatureKills[0] >= 1000) {
        NewAchievments[0x1e] = 4;
    }
    if (CreatureKills[1] >= 100) {
        NewAchievments[0x19] = 4;
    }
    if (CreatureKills[1] >= 500) {
        NewAchievments[0x1a] = 4;
    }
    if (CreatureKills[1] >= 1000) {
        NewAchievments[0x1b] = 4;
    }
    if (CreatureKills[2] >= 50) {
        NewAchievments[0x1f] = 4;
    }
    if (CreatureKills[2] >= 250) {
        NewAchievments[0x20] = 4;
    }
    if (CreatureKills[2] >= 500) {
        NewAchievments[0x21] = 4;
    }
    if (TotalCreatureWeaponKills[0] >= 100) {
        NewAchievments[0x22] = 4;
    }
    if (TotalCreatureWeaponKills[0] >= 250) {
        NewAchievments[0x23] = 4;
    }
    if (TotalCreatureWeaponKills[2] >= 100) {
        NewAchievments[0x24] = 4;
    }
    if (TotalCreatureWeaponKills[2] >= 250) {
        NewAchievments[0x25] = 4;
    }
    if (TotalCreatureWeaponKills[4] >= 100) {
        NewAchievments[0x26] = 4;
    }
    if (TotalCreatureWeaponKills[4] >= 250) {
        NewAchievments[0x27] = 4;
    }
    if (TotalCreatureWeaponKills[5] >= 50) {
        NewAchievments[0x28] = 4;
    }
    if (TotalCreatureWeaponKills[5] >= 150) {
        NewAchievments[0x29] = 4;
    }
    if (TotalCreatureWeaponKills[1] >= 100) {
        NewAchievments[0x2a] = 4;
    }
    if (TotalCreatureWeaponKills[1] >= 200) {
        NewAchievments[0x2b] = 4;
    }
    if (TotalCreatureWeaponKills[3] >= 50) {
        NewAchievments[0x2c] = 4;
    }
    if (TotalCreatureWeaponKills[3] >= 150) {
        NewAchievments[0x2d] = 4;
    }
    if (TotalLegoCollected >= 250000) {
        NewAchievments[0x2e] = 4;
    }
    if (TotalLegoCollected >= 500000) {
        NewAchievments[0x2f] = 4;
    }
    TheProfile.CalcGamePendingCompletion(0);
    if (TheProfile.GameCompletion >= 100.0f) {
        NewAchievments[0x30] = 4;
    }
    Game.NumAchievmentsUnlocked = 0;
    for (i = 0; i < 49; i++) {
        if (NewAchievments[i] != 0 && AchievmentsUnlocked[i] == 0) {
            Game.AchievmentsUnlocked[Game.NumAchievmentsUnlocked] = i;
            Game.NumAchievmentsUnlocked++;
            NuOnlineAchievementAchieved(AchievementIds[i]);
        }
        AchievmentsUnlocked[i] = NewAchievments[i];
    }
    return 0;
}

/* CalcGameCompletion inlines GetLockItem and GetLocked. */
static __inline LOCKITEM *CalcGetLockItem(Profile *p, int Indx, int Y, int X) {
    int i;
    int id;
    int numLevels;
    int LevelIndex;
    int CompletionId;

    numLevels = Game.LevelsAvailable->NumLevelsAvail;
    if (Indx == 0) {
        return &p->MaskLocks[Y][X];
    }
    if (Indx == 1) {
        if (Y <= 2) {
            return &p->CharLocks[Y][X];
        }
        id = Y * 6 + X;
        LevelIndex = -1;
        DummyLockItem.Locked = 1;
        DummyLockItem.NumRequirementsNeeded = 1;
        DummyLockItem.Requirements[0] = 0;
        for (i = 0; i < numLevels; i++) {
            if (Game.LevelsAvailable->UnlockCharId[i] == id) {
                LevelIndex = i;
                break;
            }
        }
        if (LevelIndex > -1) {
            CompletionId = Game.LevelsAvailable->CompletionId[LevelIndex];
            if (p->LevelsCompleted[CompletionId] != 0) {
                DummyLockItem.Locked = 0;
                DummyLockItem.Requirements[0] = 1;
            }
        }
        return &DummyLockItem;
    }
    return NULL;
}

static __inline int CalcGetLocked(Profile *p, int Indx, int Y, int X) {
    int i;
    int id;
    int numLevels;
    int LevelIndex;
    int CompletionId;

    numLevels = Game.LevelsAvailable->NumLevelsAvail;
    if (Indx == 0) {
        return p->MaskLocks[Y][X].Locked;
    }
    if (Indx == 1) {
        if (Y <= 2) {
            return p->CharLocks[Y][X].Locked;
        }
        id = Y * 6 + X;
        LevelIndex = -1;
        for (i = 0; i < numLevels; i++) {
            if (Game.LevelsAvailable->UnlockCharId[i] == id) {
                LevelIndex = i;
                break;
            }
        }
        if (LevelIndex > -1) {
            CompletionId = Game.LevelsAvailable->CompletionId[LevelIndex];
            return p->LevelsCompleted[CompletionId] == 0;
        }
        return 1;
    }
    return p->AchievmentsUnlocked[Y * 7 + X] == 0;
}

// FUNCTION: BIONICLE 0x49c940
void Profile::CalcGameCompletion() {
    int is_100_pct;
    int i;
    int j;
    int k;
    float lvlscore;
    char lc;

    float progress = 0.0f;
    is_100_pct = 1;
    LOCKITEM *lock;
    if (Game.GenFlags[0xac] != 0) {
        Game.GenFlags[0xac] = 0;
        for (i = 1; i <= 25; i++) {
            LevelsCompleted[i] = 4;
        }
        for (i = 0; i < 6; i++) {
            for (j = 0; j < 6; j++) {
                lock = CalcGetLockItem(&TheProfile, 1, i, j);
                lock->Locked = 0;
                for (k = 0; k < lock->NumRequirementsNeeded; k++) {
                    lock->Requirements[k] = 1;
                }
            }
        }
        for (i = 0; i < 10; i++) {
            for (j = 0; j < 10; j++) {
                lock = CalcGetLockItem(&TheProfile, 0, i, j);
                lock->Locked = 0;
                for (k = 0; k < lock->NumRequirementsNeeded; k++) {
                    lock->Requirements[k] = 1;
                }
            }
        }
        for (i = 1; i <= 25; i++) {
            LevelsCompleted[i] = 4;
        }
        CreatureKills[0] = 1000;
        CreatureKills[1] = 1000;
        CreatureKills[2] = 1000;
        for (i = 0; i < 13; i++) {
            TotalCreatureWeaponKills[i] = 1000;
        }
        TotalCreatureWeaponKills[5] = 149;
        for (i = 1; i < 7; i++) {
            PirakaUnlocked[i] = 1;
        }
        for (i = 0; i < 6; i++) {
            TheProfile.ToaStrengthLevel[i] = 10;
            TheProfile.ToaAbilityLevel[i] = 10;
            TheProfile.ToaWeaponLevel[i] = 10;
        }
        for (i = 0; i < NumCheats; i++) {
            GoodieLocks[1][i] = 1;
        }
        UpdateBionicleUnlocksAchievments();
    }
    for (i = 1; i <= 25; i++) {
        if (LevelsCompleted[i] != 0) {
            lvlscore = (float)LevelsCompleted[i] * 0.2f + 1.2f;
            progress += lvlscore;
        }
        if (LevelsCompleted[i] != 4) {
            is_100_pct = 0;
        }
    }
    for (i = 0; i < 6; i++) {
        for (j = 0; j < 6; j++) {
            progress += (float)(CalcGetLocked(&TheProfile, 1, i, j) == 0) * 0.2777778f;
            if (CalcGetLocked(&TheProfile, 1, i, j) != 0) {
                is_100_pct = 0;
            }
        }
    }
    for (i = 0; 10 > i; i++) {
        for (j = 0; j < 10; j++) {
            progress += (float)(CalcGetLocked(&TheProfile, 0, i, j) == 0) * 0.15f;
        }
    }
#define ACH_TERM(j)                                                                                                    \
    progress += (float)(CalcGetLocked(&TheProfile, 2, i, j) == 0) * 0.08163265f;                                       \
    if (CalcGetLocked(&TheProfile, 2, i, j) != 0) {                                                                    \
        is_100_pct = 0;                                                                                                \
    }
    for (i = 0; i < 7; i++) {
        ACH_TERM(0)
        ACH_TERM(1)
        ACH_TERM(2)
        ACH_TERM(3)
        ACH_TERM(4)
        ACH_TERM(5)
        progress += (float)(CalcGetLocked(&TheProfile, 2, i, 6) == 0) * 0.08163265f;
        if (CalcGetLocked(&TheProfile, 2, i, 6) != 0 && i != 6) {
            is_100_pct = 0;
        }
    }
#undef ACH_TERM
#define PIRAKA_TERM(k)                                                                                                 \
    progress += (float)((char)(TheProfile.PirakaUnlocked[k] | TheProfile.PirakaUnlocked[6]) | (Game.GenFlags[5] != 0)) * 0.2857143f; \
    if (((char)(TheProfile.PirakaUnlocked[k] | TheProfile.PirakaUnlocked[6]) | (Game.GenFlags[5] != 0)) == 0) {         \
        is_100_pct = 0;                                                                                                \
    }
    PIRAKA_TERM(0)
    PIRAKA_TERM(1)
    PIRAKA_TERM(2)
    PIRAKA_TERM(3)
    PIRAKA_TERM(4)
    PIRAKA_TERM(5)
#undef PIRAKA_TERM
    progress += (float)TheProfile.PirakaUnlocked[6] * 0.2857143f;
    if (TheProfile.PirakaUnlocked[6] == 0) {
        is_100_pct = 0;
    }
#define TOA_TERM(k)                                                                                                    \
    progress += (float)TheProfile.ToaAbilityLevel[k] * 0.072222225f;                                                   \
    progress += (float)TheProfile.ToaStrengthLevel[k] * 0.072222225f;                                                  \
    progress += (float)TheProfile.ToaWeaponLevel[k] * 0.072222225f;                                                    \
    if (TheProfile.ToaAbilityLevel[k] < 10 || TheProfile.ToaStrengthLevel[k] < 10 || TheProfile.ToaWeaponLevel[k] < 10) { \
        is_100_pct = 0;                                                                                                \
    }
    TOA_TERM(0)
    TOA_TERM(1)
    TOA_TERM(2)
    TOA_TERM(3)
    TOA_TERM(4)
    TOA_TERM(5)
#undef TOA_TERM
    if (0 < NumCheats) {
        for (i = 0; i < NumCheats; i++) {
            progress = progress + (float)TheProfile.GoodieLocks[1][i] * (6.0f / (float)NumCheats);
            if (TheProfile.GoodieLocks[1][i] == 0) {
                is_100_pct = 0;
            }
        }
    }
    GameCompletion = is_100_pct != 0 ? 100.0f : progress;
}

// FUNCTION: BIONICLE 0x49d680
void Profile::CalcGamePendingCompletion(int use_current_level) {
    int rank;
    int CompletionId;
    int i;
    int local;
    int num_unlocked_this_level;
    int unlock_character;
    int slot;
    LEGOSTATIC *LegoBlock;
    LOCKITEM *lock;

    CalcGameCompletion();
    if (use_current_level != 0 || (use_current_level = LevelCompletePending, use_current_level != 0 && LevelCompletePendingState != 0)) {
        use_current_level = LevelCompletePending;
        float cf;
        if (use_current_level == 0 || LevelCompletePendingState == 0) {
            CompletionId = Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->CurrentLevelSlot];
            rank = LevelsCompleted[CompletionId];
            cf = (float)CompletionId;
        } else {
            CompletionId = use_current_level;
            rank = LevelsCompleted[use_current_level];
            cf = (float)CompletionId;
        }
        if (!(cf > 25.0f)) {
            if (rank == 0 && LevelCompletePendingState != 0) {
                GameCompletion = GameCompletion + 0.08163265f;
            }
            if (LevelCompletePendingState > rank) {
                if (rank > 0) {
                    GameCompletion = GameCompletion - ((float)rank * 0.2f + 1.2f);
                }
                GameCompletion = ((float)LevelCompletePendingState * 0.2f + 1.2f) + GameCompletion;
            }
        }
    }
    int num_collected;
    num_collected = 0;
    num_unlocked_this_level = 0;
    if (ThePickupManager == NULL || DAT_006517c0 == NULL || DAT_0064dc44 != NULL) {
        if (NumPending != 0) {
            num_unlocked_this_level = 0;
            unlock_character = 0;
            i = 0;
            while (i < NumPending) {
                if (Pending[i].Indx == 0 && GetRequirement(0, Pending[i].Y, Pending[i].X, Pending[i].Requirement) == 0) {
                    GameCompletion = GameCompletion + 0.15f;
                } else if (Pending[i].Indx == 1) {
                    unlock_character++;
                }
                i++;
            }
            num_collected = 0;
            slot = Game.LevelsAvailable->UnlockBonusId[use_current_level];
            lock = GetLockItem(1, slot / 6, slot - slot / 6 * 6);
            if (lock != NULL) {
                i = lock->NumRequirementsNeeded;
                num_unlocked_this_level = i;
                if (lock->Locked != 0) {
                    num_unlocked_this_level = num_collected;
                    for (local = 0; local < i; local++) {
                        if (lock->Requirements[local] != 0) {
                            num_collected++;
                        }
                        num_unlocked_this_level = num_collected;
                    }
                }
                if (num_unlocked_this_level != i && unlock_character == i) {
                    GameCompletion = GameCompletion + 0.2777778f;
                }
            }
        }
        local = CreatureKills[0];
        if (PendingCreatureKills[0] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureKills[0] + local >= 500 && local < 500) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureKills[0] + local >= 1000 && local < 1000) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = CreatureKills[1];
        if (PendingCreatureKills[1] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureKills[1] + local >= 500 && local < 500) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureKills[1] + local >= 1000 && local < 1000) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = CreatureKills[2];
        if (PendingCreatureKills[2] + local >= 50 && local < 50) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureKills[2] + local >= 250 && local < 250) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureKills[2] + local >= 500 && local < 500) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[0];
        if (PendingCreatureWeaponKills[0] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureWeaponKills[0] + local >= 250 && local < 250) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[2];
        if (PendingCreatureWeaponKills[2] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureWeaponKills[2] + local >= 250 && local < 250) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[4];
        if (PendingCreatureWeaponKills[4] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureWeaponKills[4] + local >= 250 && local < 250) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[5];
        if (PendingCreatureWeaponKills[5] + local >= 50 && local < 50) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureWeaponKills[5] + local >= 150 && local < 150) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[1];
        if (PendingCreatureWeaponKills[1] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureWeaponKills[1] + local >= 200 && local < 200) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[3];
        if (PendingCreatureWeaponKills[3] + local >= 50 && local < 50) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingCreatureWeaponKills[3] + local >= 150 && local < 150) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalLegoCollected;
        if (PendingLegoCollected + local >= 250000 && local < 250000) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (PendingLegoCollected + local >= 500000 && local < 500000) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
    } else {
        ThePickupManager->GetNextUnlockPickup(1);
        if ((LegoBlock = ThePickupManager->GetNextUnlockPickup(0)) != NULL) {
            do {
                if (!(LegoBlock->UnlockId < 100)) {
                    continue;
                }
                lock = &MaskLocks[0][LegoBlock->UnlockId];
                if (lock != NULL && lock->Locked == 0) {
                    num_unlocked_this_level++;
                }
            } while ((LegoBlock = ThePickupManager->GetNextUnlockPickup(0)) != NULL);
        }
        if (Game.LevelsAvailable->BonusStage[Game.LevelsAvailable->CurrentLevelSlot] != 0) {
            memset(&DAT_006517c0->CollCannisters, 0, 8);
        }
        GameCompletion = (float)(DAT_006517c0->CollBonCannisters - num_unlocked_this_level) * 0.15f + GameCompletion;
        slot = Game.LevelsAvailable->UnlockBonusId[Game.LevelsAvailable->CurrentLevelSlot];
        lock = GetLockItem(1, slot / 6, slot - slot / 6 * 6);
        if (lock != NULL) {
            i = lock->NumRequirementsNeeded;
            num_unlocked_this_level = i;
            if (lock->Locked != 0) {
                num_unlocked_this_level = num_collected;
                for (local = 0; local < i; local++) {
                    if (lock->Requirements[local] != 0) {
                        num_collected++;
                    }
                    num_unlocked_this_level = num_collected;
                }
            }
            if (i != num_unlocked_this_level && DAT_006517c0->CollCannisters == i) {
                GameCompletion = GameCompletion + 0.2777778f;
            }
        }
        local = CreatureKills[0];
        if (DAT_00652cbc->CreatureKills[0] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureKills[0] + local >= 500 && local < 500) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureKills[0] + local >= 1000 && local < 1000) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = CreatureKills[1];
        if (DAT_00652cbc->CreatureKills[1] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureKills[1] + local >= 500 && local < 500) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureKills[1] + local >= 1000 && local < 1000) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = CreatureKills[2];
        if (DAT_00652cbc->CreatureKills[2] + local >= 50 && local < 50) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureKills[2] + local >= 250 && local < 250) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureKills[2] + local >= 500 && local < 500) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[0];
        if (DAT_00652cbc->CreatureWeaponKills[0] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureWeaponKills[0] + local >= 250 && local < 250) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[2];
        if (DAT_00652cbc->CreatureWeaponKills[2] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureWeaponKills[2] + local >= 250 && local < 250) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[4];
        if (DAT_00652cbc->CreatureWeaponKills[4] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureWeaponKills[4] + local >= 250 && local < 250) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[5];
        if (DAT_00652cbc->CreatureWeaponKills[5] + local >= 50 && local < 50) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureWeaponKills[5] + local >= 150 && local < 150) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[1];
        if (DAT_00652cbc->CreatureWeaponKills[1] + local >= 100 && local < 100) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureWeaponKills[1] + local >= 200 && local < 200) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalCreatureWeaponKills[3];
        if (DAT_00652cbc->CreatureWeaponKills[3] + local >= 50 && local < 50) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (DAT_00652cbc->CreatureWeaponKills[3] + local >= 150 && local < 150) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        local = TotalLegoCollected;
        if (250000.0f <= (float)local + DAT_00652cbc->CollectedLegoCount && local < 250000) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
        if (500000.0f <= (float)local + DAT_00652cbc->CollectedLegoCount && local < 500000) {
            GameCompletion = GameCompletion + 0.08163265f;
        }
    }
    /* The PS2's loop (`slti i,7`). The original's PC code has it unrolled by MSVC, which
       `for (i = 0; i < 7; i++)` with `(Game.GenFlags[5] != 0 && i < 6)` reproduces; written
       `7 > i` it stays rolled and, until the function-wide 0/1 registers (ebx/edi) are
       solved, scores higher (82.8% against 76.0%). Not the original's shape: switch back
       then (build/scratch/notes.CalcGamePendingCompletion.md). */
    for (i = 0; 7 > i; i++) {
        if ((TheProfile.PirakaUnlocked[i] | TheProfile.PirakaUnlocked[6] | (i != 6 && Game.GenFlags[5] != 0)) != 0) {
            use_current_level = 0;
        } else {
            slot = Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->LevelSet[PIRAKAREMAPTOLEVSET[i] + 1].Indx - 1];
            if (TheProfile.LevelCompletePending == slot || TheProfile.LevelsCompleted[slot] != 0) {
                use_current_level = 1;
            } else {
                use_current_level = 0;
            }
        }
        GameCompletion = (float)use_current_level * 0.2857143f + GameCompletion;
    }
    if (!(0.08163265f + GameCompletion > 99.999f)) {
        return;
    }
    GameCompletion = 100.0f;
    
}

// FUNCTION: BIONICLE 0x49bba0
int Profile::GetCollectedGoldCanisters(int *canisters) {
    int i;
    int j;
    int slot;

    if (canisters == NULL) {
        return 0;
    }
    if (Game.LevelsAvailable->GoldCanisterMask[Game.LastLevelPlayed][0] == -1) {
        return 0;
    }
    canisters[0] = 0;
    canisters[1] = 0;
    canisters[2] = 0;
    canisters[3] = 0;
    for (i = 0; i < NumPending; i++) {
        slot = Pending[i].X + Pending[i].Y * 10;
        for (j = 0; j < 4; j++) {
            if (Game.LevelsAvailable->GoldCanisterMask[Game.LastLevelPlayed][j] == slot) {
                canisters[j] = 1;
            }
        }
    }
    return 4;
}

// FUNCTION: BIONICLE 0x49bc50
int Profile::GetCollectedSilverCanisters(int *canisters) {
    int i;
    int Count = 0;

    if (canisters != NULL) {
        canisters[0] = 0;
        canisters[1] = 0;
        canisters[2] = 0;
        canisters[3] = 0;
        canisters[4] = 0;
        for (i = 0; i < NumPending; i++) {
            if (Pending[i].Indx == 1) {
                canisters[Pending[i].Requirement] = 1;
                Count++;
            }
        }
    }
    return Count;
}

// FUNCTION: BIONICLE 0x49c470
void Profile::SetLevelCompleted(int CompletionId, int State, int Immediate) {
    if (Immediate == 0) {
        LevelCompletePending = CompletionId;
        if (State > LevelsCompleted[CompletionId]) {
            LevelCompletePendingState = State;
        } else {
            LevelCompletePendingState = LevelsCompleted[CompletionId];
        }
        return;
    }
    if (CompletionId > 0 && State > LevelsCompleted[CompletionId]) {
        LevelsCompleted[CompletionId] = State;
    }
    CalcCreatureDifficulty();
}

// FUNCTION: BIONICLE 0x49c4d0
void Profile::ActionPendingBionicleLevel() {
    int i;
    int j;
    int LevelIndex;

    for (i = 0; i < 48; i++) {
        WatchLevelsCompleted[i] = LevelsCompleted[i];
    }
    if (LevelCompletePending != 0) {
        int State = LevelCompletePendingState;
        if (LevelCompletePending > 0 && State > LevelsCompleted[LevelCompletePending]) {
            LevelsCompleted[LevelCompletePending] = State;
        }
        CalcCreatureDifficulty();
    }
    Game.LastUnlockedChar = -1;
    for (i = 0; i < 48; i++) {
        if (LevelsCompleted[i] > 0 && WatchLevelsCompleted[i] == 0) {
            LevelIndex = -1;
            for (j = 0; j < 48; j++) {
                if (Game.LevelsAvailable->CompletionId[j] == i) {
                    LevelIndex = j;
                    break;
                }
            }
            Game.LastUnlockedChar = Game.LevelsAvailable->UnlockCharId[LevelIndex];
            break;
        }
    }
    LevelCompletePending = 0;
}

// FUNCTION: BIONICLE 0x49c580
int Profile::ActionPending(PENDINGUNLOCK *_Pending, NEWUNLOCK *NewUnlock, int *Already) {
    if (_Pending != NULL) {
        if (Already != NULL) {
            *Already = GetRequirement(_Pending->Indx, _Pending->Y, _Pending->X, _Pending->Requirement);
        }
        return SetRequirement(_Pending->Indx, _Pending->Y, _Pending->X, _Pending->Requirement, _Pending->State, 1, NewUnlock);
    }
    if (Already != NULL) {
        *Already = 0;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x49c5e0
void Profile::FlushPending() {
    int i;
    LOCKITEM *LockItem;

    TotalLegoCollected += PendingLegoCollected;
    PendingLegoCollected = 0;
    ActionPendingBionicleLevel();
    ActionPendingBionicle();
    for (i = 0; i < NumPending; i++) {
        PENDINGUNLOCK *Pen = &Pending[i];

        if (Pen != NULL) {
            int State = Pen->State;
            int Req = Pen->Requirement;

            LockItem = GetLockItem(Pen->Indx, Pen->Y, Pen->X);
            if (LockItem != NULL) {
                int j;

                LockItem->Requirements[Req] = State;
                LockItem->Locked = 0;
                for (j = 0; j < LockItem->NumRequirementsNeeded; j++) {
                    if (LockItem->Requirements[j] == 0) {
                        LockItem->Locked = 1;
                        break;
                    }
                }
            }
        }
    }
    NumPending = 0;
    LevelCompletePendingState = 0;
}

// FUNCTION: BIONICLE 0x49c6b0
void Profile::BeginLevel() {
    char Name[128];
    int i;

    for (i = 0; i < 6; i++) {
        if (MemCardWindow[i] == NULL) {
            // STRING: BIONICLE 0x5d55e4
            sprintf(Name, "MemSlot%d", i + 1);
            MemCardWindow[i] = theGuiMaker->FindWindow(Name, 1);
        }
    }
    if (DAT_0064dc44 == NULL) {
        FlushPending();
    }
}

// FUNCTION: BIONICLE 0x49b350
void Profile::FixUpMouseSens() {
    if (Preferences.MouseSens > 0.0f) {
        Game.MouseLook = 1;
        Game.MouseSensitivity = Preferences.MouseSens * 0.00035f;
    } else {
        Game.MouseLook = 0;
        Game.MouseSensitivity = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x49c790
void Profile::NewGame() {
    int tempNumCheats = NumCheats;
    PREFERENCES TempPreferences = Preferences;
    int i;
    int j;
    int k;
    LOCKITEM *LockItem;

    memset(&DataStart, 0, (char *)&DataEnd - (char *)&DataStart);
    Preferences = TempPreferences;
    NumCheats = tempNumCheats;
    CreatureDiffLev = 0;
    UpdateBionicleUnlocksAchievments();
    Game.NumAchievmentsUnlocked = 0;
    Game.NumLevelsUnlocked = 0;
    Game.PirakaUnlocked = -1;
    if (DAT_0064dc44 != NULL) {
        DAT_0064dc44[0x2f6c / 4] = 1;
    }
    for (i = 0; i < 6; i++) {
        ToaStrengthLevel[i] = 0;
        ToaAbilityLevel[i] = 0;
        ToaWeaponLevel[i] = 0;
    }
    for (i = 0; i < 7; i++) {
        PirakaUnlocked[i] = 0;
    }
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 10; j++) {
            LockItem = &MaskLocks[i][j];
            if (LockItem != NULL) {
                LockItem->NumRequirementsNeeded = 1;
                for (k = 0; k < LockItem->NumRequirementsNeeded; k++) {
                    LockItem->Requirements[k] = 0;
                }
                LockItem->Locked = 0;
                for (k = 0; k < LockItem->NumRequirementsNeeded; k++) {
                    if (LockItem->Requirements[k] == 0) {
                        LockItem->Locked = 1;
                        break;
                    }
                }
            }
        }
    }
    for (i = 0; i < 6; i++) {
        for (j = 0; j < 6; j++) {
            LockItem = GetLockItem(1, i, j);
            if (LockItem != NULL) {
                LockItem->NumRequirementsNeeded = 5;
                for (k = 0; k < LockItem->NumRequirementsNeeded; k++) {
                    LockItem->Requirements[k] = 0;
                }
                LockItem->Locked = 0;
                for (k = 0; k < LockItem->NumRequirementsNeeded; k++) {
                    if (LockItem->Requirements[k] == 0) {
                        LockItem->Locked = 1;
                        break;
                    }
                }
            }
        }
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 64; j++) {
            GoodieLocks[i][j] = 0;
        }
    }
    for (i = 0; i < 2; i++) {
        memset(SavedPuzzle[i], 0, 12);
    }
    for (i = 0; i < 53; i++) {
        ToolTips[i] = 1000;
    }
    BonusKills[0] = 0;
    BonusKills[1] = 0;
    BonusKills[2] = 0;
    MemStateFixUpWeapon();
}

// FUNCTION: BIONICLE 0x49c740
void Profile::SetPrefMouseSens(float Sens) {
    if (Preferences.MouseSens != Sens) {
        Preferences.MouseSens = Sens;
        FixUpMouseSens();
    }
}

// FUNCTION: BIONICLE 0x49c770
void Profile::SetPrefLookupInverted(int Val) {
    if (Preferences.InvertedLookup != Val) {
        Preferences.InvertedLookup = Val;
        Game.InvertedLookup = Val;
    }
}

/* The memory-card image: a version int, then chunks, each with a PHDR (type, subversion,
 * size) in front, written by MemStateWritePHdr once the chunk is complete. */

// GLOBAL: BIONICLE 0x652d20
static int PHdrMarkFPos;

/* MemStateMarkPHdr: the PS2 has it out of line, the PC inlines it at each writer. */
__inline void Profile::MemStateMarkPHdr(NUFILE Fh) {
    PHdrMarkFPos = NuFilePos(Fh);
    NuFileWriteInt(Fh, 0x01234567);
    NuFileWriteInt(Fh, 0x89abcdef);
    NuFileWriteInt(Fh, 0x02468ace);
}

// FUNCTION: BIONICLE 0x49abb0
void Profile::MemStateWritePHdr(NUFILE Fh, int _Type, int _SubVersion) {
    int Pos = NuFilePos(Fh);
    int Size;

    if (PHdrMarkFPos != -1) {
        NuFileSeek(Fh, PHdrMarkFPos, 0);
        Size = Pos - PHdrMarkFPos;
    } else {
        Size = 0xc;
    }
    NuFileWriteInt(Fh, _Type);
    NuFileWriteInt(Fh, _SubVersion);
    NuFileWriteInt(Fh, Size);
    if (PHdrMarkFPos != -1) {
        NuFileSeek(Fh, Pos, 0);
    }
    PHdrMarkFPos = -1;
}

// FUNCTION: BIONICLE 0x49ac30
void Profile::MemStateWriteHeader(NUFILE Fh) {
    int i;
    int j;

    MemStateMarkPHdr(Fh);
    for (i = 0; i < 6; i++) {
        NuFileWriteChar(Fh, ToaStrengthLevel[i]);
    }
    for (i = 0; i < 6; i++) {
        NuFileWriteChar(Fh, ToaAbilityLevel[i]);
    }
    for (i = 0; i < 6; i++) {
        NuFileWriteChar(Fh, ToaWeaponLevel[i]);
    }
    for (i = 0; i < 7; i++) {
        NuFileWriteChar(Fh, PirakaUnlocked[i]);
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 64; j++) {
            NuFileWriteChar(Fh, GoodieLocks[i][j]);
        }
    }
    for (i = 0; i < 3; i++) {
        NuFileWriteChar(Fh, ShopMessageUnlocked[i]);
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 12; j++) {
            NuFileWriteChar(Fh, SavedPuzzle[i][j]);
        }
    }
    NuFileWriteInt(Fh, TotalLegoCollected);
    NuFileWriteInt(Fh, TotalLegoSpent);
    NuFileWriteFloat(Fh, GameTime);
    for (i = 0; i < 3; i++) {
        NuFileWriteInt(Fh, CreatureKills[i]);
    }
    NuFileWriteInt(Fh, TotalCreatureKills);
    for (i = 0; i < 13; i++) {
        NuFileWriteInt(Fh, TotalCreatureWeaponKills[i]);
    }
    for (i = 0; i < 53; i++) {
        NuFileWriteInt(Fh, ToolTips[i]);
    }
    for (i = 0; i < 3; i++) {
        NuFileWriteInt(Fh, BonusKills[i]);
    }
    NuFileWriteInt(Fh, LvlsCompSinceShop);
    MemStateWritePHdr(Fh, 1, 4);
}

// FUNCTION: BIONICLE 0x49ae60
void Profile::MemStateReadHeader(NUFILE Fh, PHDR *PHdr, int *Initialised) {
    int i;
    int j;

    for (i = 0; i < 6; i++) {
        ToaStrengthLevel[i] = NuFileReadChar(Fh);
    }
    for (i = 0; i < 6; i++) {
        ToaAbilityLevel[i] = NuFileReadChar(Fh);
    }
    for (i = 0; i < 6; i++) {
        ToaWeaponLevel[i] = NuFileReadChar(Fh);
    }
    for (i = 0; i < 7; i++) {
        PirakaUnlocked[i] = NuFileReadChar(Fh);
    }
    if (PHdr->SubVersion > 1) {
        for (i = 0; i < 2; i++) {
            for (j = 0; j < 64; j++) {
                GoodieLocks[i][j] = NuFileReadChar(Fh);
            }
        }
        if (PHdr->SubVersion > 2) {
            for (i = 0; i < 3; i++) {
                ShopMessageUnlocked[i] = NuFileReadChar(Fh);
            }
            for (i = 0; i < 2; i++) {
                for (j = 0; j < 12; j++) {
                    SavedPuzzle[i][j] = NuFileReadChar(Fh);
                }
            }
        }
    } else {
        for (i = 0; i < 19; i++) {
            NuFileReadChar(Fh);
        }
        for (i = 0; i < 12; i++) {
            NuFileReadChar(Fh);
        }
    }
    TotalLegoCollected = NuFileReadInt(Fh);
    TotalLegoSpent = NuFileReadInt(Fh);
    GameTime = NuFileReadFloat(Fh);
    for (i = 0; i < 3; i++) {
        CreatureKills[i] = NuFileReadInt(Fh);
    }
    TotalCreatureKills = NuFileReadInt(Fh);
    if (PHdr->SubVersion >= 2) {
        for (i = 0; i < 13; i++) {
            TotalCreatureWeaponKills[i] = NuFileReadInt(Fh);
        }
    }
    for (i = 0; i < 53; i++) {
        ToolTips[i] = NuFileReadInt(Fh);
    }
    if (PHdr->SubVersion >= 4) {
        for (i = 0; i < 3; i++) {
            BonusKills[i] = NuFileReadInt(Fh);
        }
    } else {
        BonusKills[0] = 0;
        BonusKills[1] = 0;
        BonusKills[2] = 0;
    }
    if (PHdr->SubVersion >= 4) {
        LvlsCompSinceShop = NuFileReadInt(Fh);
    }
    *Initialised = 1;
}

// FUNCTION: BIONICLE 0x49b0b0
void Profile::MemStateWritePreferences(NUFILE Fh) {
    int i;

    MemStateMarkPHdr(Fh);
    for (i = 0; i < 128; i++) {
        NuFileWriteChar(Fh, DAT_00651eb0[i]);
    }
    NuFileWriteChar(Fh, (char)Preferences.WideScreenMode);
    NuFileWriteChar(Fh, (char)Preferences.Vibration);
    NuFileWriteChar(Fh, (char)Preferences.Field1c);
    NuFileWriteFloat(Fh, Preferences.SFXVol);
    NuFileWriteFloat(Fh, Preferences.MusicVol);
    NuFileWriteFloat(Fh, Preferences.Field20);
    NuFileWriteInt(Fh, Preferences.ScreenOffset[0]);
    NuFileWriteInt(Fh, Preferences.ScreenOffset[1]);
    NuFileWriteInt(Fh, DAT_006518f4 & 2);
    NuFileWriteInt(Fh, DAT_006518f4 & 4);
    NuFileWriteInt(Fh, DAT_006518f4 & 8);
    NuFileWriteFloat(Fh, Preferences.MouseSens);
    NuFileWriteFloat(Fh, (float)Preferences.InvertedLookup);
    MemStateWritePHdr(Fh, 5, 8);
}

// FUNCTION: BIONICLE 0x49b1e0
void Profile::MemStateReadPreferences(NUFILE Fh, PHDR *PHdr, int *Initialised) {
    int i;

    if (PHdr->SubVersion >= 5) {
        for (i = 0; i < 128; i++) {
            DAT_00651e28[i] = NuFileReadChar(Fh);
        }
    } else {
        DAT_00651e28[0] = 0;
    }
    if (PHdr->SubVersion >= 2) {
        Preferences.WideScreenMode = NuFileReadChar(Fh);
        Preferences.Vibration = NuFileReadChar(Fh);
        Preferences.Field1c = NuFileReadChar(Fh);
        Preferences.SFXVol = NuFileReadFloat(Fh);
        Preferences.MusicVol = NuFileReadFloat(Fh);
        Preferences.Field20 = NuFileReadFloat(Fh);
    }
    if (PHdr->SubVersion >= 3) {
        Preferences.ScreenOffset[0] = NuFileReadInt(Fh);
        Preferences.ScreenOffset[1] = NuFileReadInt(Fh);
    }
    if (PHdr->SubVersion >= 4 && NuFileReadInt(Fh) != 0) {
        Game.GenFlags[0x78] = 1;
        DAT_006518f4 = 1;
    }
    if (PHdr->SubVersion >= 6) {
        if (NuFileReadInt(Fh) != 0) {
            Game.GenFlags[5] = 1;
            DAT_006518f4 = 1;
        }
        if (NuFileReadInt(Fh) != 0) {
            Game.GenFlags[0x4d] = 1;
            DAT_006518f4 = 1;
        }
    }
    if (PHdr->SubVersion >= 7) {
        Preferences.MouseSens = NuFileReadFloat(Fh);
    }
    if (PHdr->SubVersion >= 8) {
        Preferences.InvertedLookup = NuFileReadInt(Fh);
    }
    *Initialised = 1;
}

// FUNCTION: BIONICLE 0x49b3a0
void Profile::MemStateWriteLevelUnlocks(NUFILE Fh) {
    int i;
    int j;

    MemStateMarkPHdr(Fh);
    for (i = 0; i < 48; i++) {
        NuFileWriteChar(Fh, LevelsCompleted[i]);
    }
    for (i = 0; i < 8; i++) {
        NuFileWriteChar(Fh, PlayedZoneUnlockCutscene[i]);
    }
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 4; j++) {
            NuFileWriteChar(Fh, PlayedLevelUnlockCutscene[i][j]);
        }
    }
    NuFileWriteChar(Fh, EverPlayedOutro);
    MemStateWritePHdr(Fh, 2, 3);
}

// FUNCTION: BIONICLE 0x49b480
void Profile::MemStateWriteCharacterUnlocks(NUFILE Fh) {
    int i;
    int j;
    int k;

    MemStateMarkPHdr(Fh);
    for (i = 0; i < 6; i++) {
        for (j = 0; j < 6; j++) {
            NuFileWriteChar(Fh, CharLocks[i][j].NumRequirementsNeeded);
            for (k = 0; k < 5; k++) {
                NuFileWriteChar(Fh, CharLocks[i][j].Requirements[k]);
            }
        }
    }
    MemStateWritePHdr(Fh, 3, 2);
}

// FUNCTION: BIONICLE 0x49b520
void Profile::MemStateReadCharacterUnlocks(NUFILE Fh, PHDR *PHdr, int *Initialised) {
    int i;
    int j;
    int k;
    LOCKITEM *LockItem;

    if (PHdr->SubVersion >= 2) {
        LockItem = &CharLocks[0][0];
        for (i = 0; i < 6; i++) {
            for (j = 0; j < 6; j++) {
                LockItem->NumRequirementsNeeded = NuFileReadChar(Fh);
                for (k = 0; k < 5; k++) {
                    LockItem->Requirements[k] = NuFileReadChar(Fh);
                }
                LockItem->Locked = 0;
                for (k = 0; k < LockItem->NumRequirementsNeeded; k++) {
                    if (LockItem->Requirements[k] == 0) {
                        LockItem->Locked = 1;
                        break;
                    }
                }
                LockItem++;
            }
        }
    } else {
        LockItem = &CharLocks[0][0];
        for (i = 0; i < 6; i++) {
            for (j = 0; j < 6; j++) {
                LockItem->NumRequirementsNeeded = 5;
                for (k = 0; k < 5; k++) {
                    LockItem->Requirements[k] = NuFileReadChar(Fh);
                }
                LockItem->Locked = 0;
                for (k = 0; k < LockItem->NumRequirementsNeeded; k++) {
                    if (LockItem->Requirements[k] == 0) {
                        LockItem->Locked = 1;
                        break;
                    }
                }
                LockItem++;
            }
        }
    }
    *Initialised = 1;
}

// FUNCTION: BIONICLE 0x49b620
void Profile::MemStateWriteMaskUnlocks(NUFILE Fh) {
    int i;
    int j;
    int k;

    MemStateMarkPHdr(Fh);
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 10; j++) {
            NuFileWriteChar(Fh, MaskLocks[i][j].NumRequirementsNeeded);
            for (k = 0; k < 5; k++) {
                NuFileWriteChar(Fh, MaskLocks[i][j].Requirements[k]);
            }
        }
    }
    MemStateWritePHdr(Fh, 4, 2);
}

// FUNCTION: BIONICLE 0x49b6c0
void Profile::MemStateReadMaskUnlocks(NUFILE Fh, PHDR *PHdr, int *Initialised) {
    int i;
    int j;
    int k;
    LOCKITEM *LockItem;

    if (PHdr->SubVersion >= 2) {
        LockItem = &MaskLocks[0][0];
        for (i = 0; i < 10; i++) {
            for (j = 0; j < 10; j++) {
                LockItem->NumRequirementsNeeded = NuFileReadChar(Fh);
                for (k = 0; k < 5; k++) {
                    LockItem->Requirements[k] = NuFileReadChar(Fh);
                }
                LockItem->Locked = 0;
                for (k = 0; k < LockItem->NumRequirementsNeeded; k++) {
                    if (LockItem->Requirements[k] == 0) {
                        LockItem->Locked = 1;
                        break;
                    }
                }
                LockItem++;
            }
        }
    } else {
        LockItem = &MaskLocks[0][0];
        for (i = 0; i < 10; i++) {
            for (j = 0; j < 10; j++) {
                LockItem->NumRequirementsNeeded = 1;
                for (k = 0; k < 5; k++) {
                    LockItem->Requirements[k] = NuFileReadChar(Fh);
                }
                LockItem->Locked = 0;
                for (k = 0; k < LockItem->NumRequirementsNeeded; k++) {
                    if (LockItem->Requirements[k] == 0) {
                        LockItem->Locked = 1;
                        break;
                    }
                }
                LockItem++;
            }
        }
    }
    *Initialised = 1;
}

// FUNCTION: BIONICLE 0x49b7c0
void Profile::MemStateWritePending(NUFILE Fh) {
    int i;
    PENDINGUNLOCK *p;

    MemStateMarkPHdr(Fh);
    NuFileWriteInt(Fh, PendingLegoCollected);
    for (i = 0; i < 3; i++) {
        NuFileWriteInt(Fh, PendingCreatureKills[i]);
    }
    NuFileWriteInt(Fh, PendingAdditionalCreatureKills);
    NuFileWriteInt(Fh, NumPending);
    for (i = 0; i < NumPending; i++) {
        p = &Pending[i];
        NuFileWriteInt(Fh, p->Indx);
        NuFileWriteInt(Fh, p->X);
        NuFileWriteInt(Fh, p->Y);
        NuFileWriteInt(Fh, p->Requirement);
        NuFileWriteInt(Fh, p->State);
    }
    NuFileWriteInt(Fh, LevelCompletePending);
    NuFileWriteInt(Fh, LevelCompletePendingState);
    for (i = 0; i < 3; i++) {
        NuFileWriteInt(Fh, NextPendingCounts[i]);
    }
    for (i = 0; i < 13; i++) {
        NuFileWriteInt(Fh, PendingCreatureWeaponKills[i]);
    }
    MemStateWritePHdr(Fh, 7, 4);
}

// FUNCTION: BIONICLE 0x49b910
void Profile::MemStateReadPending(NUFILE Fh, PHDR *PHdr, int *Initialised) {
    int i;
    int n;
    PENDINGUNLOCK *p;

    PendingLegoCollected = NuFileReadInt(Fh);
    for (i = 0; i < 3; i++) {
        PendingCreatureKills[i] = NuFileReadInt(Fh);
    }
    PendingAdditionalCreatureKills = NuFileReadInt(Fh);
    NumPending = NuFileReadInt(Fh);
    for (i = 0;; i++) {
        if (PHdr->SubVersion >= 3) {
            n = NumPending;
        } else {
            n = 20;
        }
        if (i >= n) {
            break;
        }
        p = &Pending[i];
        p->Indx = NuFileReadInt(Fh);
        p->X = NuFileReadInt(Fh);
        p->Y = NuFileReadInt(Fh);
        p->Requirement = NuFileReadInt(Fh);
        p->State = NuFileReadInt(Fh);
    }
    LevelCompletePending = NuFileReadInt(Fh);
    if (PHdr->SubVersion >= 4) {
        LevelCompletePendingState = NuFileReadInt(Fh);
    } else {
        LevelCompletePendingState = 2;
    }
    for (i = 0; i < 3; i++) {
        NextPendingCounts[i] = NuFileReadInt(Fh);
    }
    if (PHdr->SubVersion >= 2) {
        for (i = 0; i < 13; i++) {
            PendingCreatureWeaponKills[i] = NuFileReadInt(Fh);
        }
    }
    *Initialised = 1;
}

/* The original reads TheProfile here, not this. */
// FUNCTION: BIONICLE 0x49ba60
void Profile::MemStateFixUpWeapon() {
    int i;
    weapattrib_s *Weap;

    for (i = 0; i < 6; i++) {
        Weap = (weapattrib_s *)&DAT_0063a7c0[i];
        if (TheDownloadManager != NULL) {
            TheDownloadManager->Weapon.AllLoaded = 0;
        }
        if (DAT_00652cbc != NULL && Weap != NULL) {
            DAT_00652cbc->Weapon[i]->Reset();
            DAT_00652cbc->Weapon[i]->InitWeapon((weapattrib_s *)((char *)Weap + TheProfile.GetToaWeaponLevel(i) * 0x130 + 0x2b0));
        }
    }
}

// FUNCTION: BIONICLE 0x49bb10
void Profile::GameToMemState() {
    NUFILE Fh;

    memset(SaveMem, 0, sizeof(SaveMem));
    Fh = NuMemFileOpen(SaveMem, 0x1000, NUFILE_WRITE);
    NuFileWriteInt(Fh, 14);
    PHdrMarkFPos = -1;
    MemStateWriteHeader(Fh);
    MemStateWritePending(Fh);
    MemStateWritePreferences(Fh);
    MemStateWriteLevelUnlocks(Fh);
    MemStateWriteCharacterUnlocks(Fh);
    MemStateWriteMaskUnlocks(Fh);
    MemStateWritePHdr(Fh, 6, 0);
    NuFileClose(Fh);
}

// FUNCTION: BIONICLE 0x49d3b0
void Profile::MemStateReadLevelUnlocks(NUFILE Fh, PHDR *PHdr, int *Initialised) {
    int i;
    int j;

    for (i = 0; i < 48; i++) {
        LevelsCompleted[i] = NuFileReadChar(Fh);
    }
    if (PHdr->SubVersion >= 2) {
        for (i = 0; i < 8; i++) {
            PlayedZoneUnlockCutscene[i] = NuFileReadChar(Fh);
        }
        for (i = 0; i < 8; i++) {
            for (j = 0; j < 4; j++) {
                PlayedLevelUnlockCutscene[i][j] = NuFileReadChar(Fh);
            }
        }
    } else {
        for (i = 0; i < 8; i++) {
            PlayedZoneUnlockCutscene[i] = 0;
        }
        for (i = 0; i < 8; i++) {
            for (j = 0; j < 4; j++) {
                PlayedLevelUnlockCutscene[i][j] = 0;
            }
        }
    }
    if (PHdr->SubVersion >= 3) {
        EverPlayedOutro = NuFileReadChar(Fh);
    } else {
        EverPlayedOutro = 0;
    }
    UpdateBionicleUnlocksAchievments();
    *Initialised = 1;
}

// FUNCTION: BIONICLE 0x49d4b0
void Profile::MemStateToGame() {
    NUFILE Fh;
    PHDR PHdr;
    int Initialised[8];
    int SavedNumCheats;
    int Pos;

    Fh = NuMemFileOpen(SaveMem, 0x1000, NUFILE_READ);
    if (Fh != 0) {
        SavedNumCheats = NumCheats;
        memset(&DataStart, 0, (char *)&DataEnd - (char *)&DataStart);
        NumCheats = SavedNumCheats;
        Version = NuFileReadInt(Fh);
        Pos = NuFilePos(Fh);
        do {
            NuFileSeek(Fh, Pos, 0);
            PHdr.Type = NuFileReadInt(Fh);
            PHdr.SubVersion = NuFileReadInt(Fh);
            PHdr.Size = NuFileReadInt(Fh);
            Pos += PHdr.Size;
            switch (PHdr.Type) {
            case 1:
                MemStateReadHeader(Fh, &PHdr, &Initialised[PHdr.Type]);
                break;
            case 2:
                MemStateReadLevelUnlocks(Fh, &PHdr, &Initialised[PHdr.Type]);
                break;
            case 3:
                MemStateReadCharacterUnlocks(Fh, &PHdr, &Initialised[PHdr.Type]);
                break;
            case 4:
                MemStateReadMaskUnlocks(Fh, &PHdr, &Initialised[PHdr.Type]);
                break;
            case 7:
                MemStateReadPending(Fh, &PHdr, &Initialised[PHdr.Type]);
                break;
            case 5:
                MemStateReadPreferences(Fh, &PHdr, &Initialised[PHdr.Type]);
                break;
            }
        } while (PHdr.Type != 6);
        NuFileClose(Fh);
        Game.SetScreenOffsets(0);
        Game.HoldBlackAfterBlockingTimer = 0.5f;
        SetSoundVolume(Preferences.SFXVol);
        SetMusicVolume(Preferences.MusicVol);
        if (Preferences.MouseSens > 0.0f) {
            Game.MouseLook = 1;
            Game.MouseSensitivity = Preferences.MouseSens * 0.00035f;
        } else {
            Game.MouseLook = 0;
            Game.MouseSensitivity = 0.0f;
        }
        Game.InvertedLookup = Preferences.InvertedLookup;
        MemStateFixUpWeapon();
        FlushPending();
    }
}

/* The memory card callbacks the PC keeps (DrawAutoSaveFuncCB, DrawMemCardSlotCB, the save
 * code callback); SaveMemCardInt is inlined into the last. */
// FUNCTION: BIONICLE 0x49aa20
void Profile::DrawAutoSaveFuncCB() {
    TheProfile.DrawAutoSaveFunc();
}

// FUNCTION: BIONICLE 0x49d390
void Profile::DrawMemCardSlotCB(float x, float y, int highlight, int slot) {
    TheProfile.MemCardSlotDraw(x, y, highlight, slot);
}

__inline unsigned int Profile::SaveMemCardInt() {
    int Percent;
    int Player;

    CalcGamePendingCompletion(0);
    Percent = (int)(GameCompletion * 10.0f);
    Player = LastPlayerSel;
    if (Player <= -1 || Player >= 16) {
        Player = 0;
    }
    return (Player << 16) | Percent;
}

// FUNCTION: BIONICLE 0x49eb70
unsigned int Profile::SaveMemCardIntCB() {
    return TheProfile.SaveMemCardInt();
}

// FUNCTION: BIONICLE 0x49ebb0
void Profile::InitialiseOnce(VARIPTR *Buff, VARIPTR End) {
    int Val;
    float Vol;

    if (Game.GenFlags[0x6a] == 0) {
        saveloadInit(Buff, End, 0x1000, DAT_00651d8c, SaveIconName, SaveGameName, 8);
        SaveSystemInitialiseEx(3, SaveMemCardIntCB, SaveMem, 0x1000, 1, DrawAutoSaveFuncCB);
        MenuInitialise(NULL, 0, 1, DrawMemCardSlotCB, 0, 0);
        MENUTEXTSCALE = 0.7f;
        MENUSCALE = 1.2f;
    }
    Preferences.SFXVol = 1.0f;
    Preferences.MusicVol = 0.8f;
    Preferences.MouseSens = 10.0f;
    Preferences.InvertedLookup = 1;
    Preferences.Field20 = 1.0f;
    Preferences.WideScreenMode = 0;
    Preferences.Vibration = 1;
    Preferences.ScreenOffset[0] = 0;
    Preferences.ScreenOffset[1] = 0;
    Val = PCGetConfigValue(9);
    if (Val < 0 || Val > 9) {
        Val = 4;
    }
    PCSetConfigValue(9, Val);
    TheProfile.Preferences.Field20 = ((float)Val + 1.0f) * 0.4f;
    Val = PCGetConfigValue(9);
    if (Val < 0 || Val > 9) {
        Val = 4;
    }
    PCSetConfigValue(9, Val);
    TheProfile.Preferences.Field20 = ((float)Val + 1.0f) * 0.4f;
    if (PCGetConfigValue(0x14) > -1) {
        TheProfile.Preferences.Field18 = (char)PCGetConfigValue(0x14);
    }
    if (PCGetConfigValue(0x15) > -1) {
        TheProfile.Preferences.WideScreenMode = PCGetConfigValue(0x15);
    }
    if (PCGetConfigValue(6) > -1) {
        Vol = (float)PCGetConfigValue(6) * 0.1f;
        SetSoundVolume(Vol);
        TheProfile.SetPrefSFXVolume(Vol);
    }
    if (PCGetConfigValue(5) > -1) {
        Vol = (float)PCGetConfigValue(5) * 0.1f;
        SetMusicVolume(Vol);
        TheProfile.SetPrefMusicVolume(Vol);
    }
    MenuReset();
    MenuSetColours(0x70, 0x70, 0x70, 0, 0x60, 0, 0x60, 0xff, 0x60, 0x70, 0, 0, 0x20, 0x44, 0x20, 0x20, 0xff, 0x20);
    MENUTEXTSCALE = 0.8f;
    MenuSetPulsateSpeed(2.0f);
}

// FUNCTION: BIONICLE 0x49e4b0
void Profile::ProcessHardware(NUPAD *Pad) {
    unsigned int PadBitsDb;
    unsigned int PadBits;

    Debug3 = 1.0f;
    if (Game.GenFlags[0x6a] == 0 && HaveCheckedHardware == 0 && OkToCheckHardware != 0) {
        NewMenu(0x3fa, -1, -1);
        HaveCheckedHardware = 1;
    }
    if (HaveCheckedHardware != 0 && HaveCheckedHardwareCompleted == 0 && (GameMenuLevel <= 0 || DAT_006c9578 != 0)) {
        HaveCheckedHardwareCompleted = 1;
    }
    if (Game.GenFlags[0x69] != 0 && Game.Field3c0 == 0) {
        Game.GenFlags[0x69] = 0;
        PleaseAutoSaveGame = 1;
        SaveLoadInProgress = 1;
    }
    Debug3 = 3.0f;
    if (PleaseNewGame != 0) {
        NewGame();
        AwaitingLoading = 0;
        PleaseNewGame = 0;
        PleaseNewGameCheck = 1;
        SaveLoadInProgress = 1;
        Game.ReadyToPlay();
        Game.Field5d4 = 1;
    }
    if (PleaseNewGameCheck != 0) {
        NewMenu(0x3fd, -1, -1);
        PleaseNewGameCheck = 0;
        SaveLoadInProgress = 4;
    }
    if (GameMenuLevel <= 0 && SaveLoadInProgress == 4) {
        Game.WasFromNewGameMainMenu = 1;
        PleaseSaveGame = 1;
        SaveLoadInProgress = 1;
    }
    if (Game.GenFlags[0x6a] != 0) {
        SaveLoadInProgress = 0;
    } else {
        Debug3 = 5.0f;
        if (PleaseLoadGame != 0) {
            PleaseLoadGame = 0;
            MenuLoadOccurred = 0;
            NewMenu(0x3f4, -1, -1);
            AwaitingLoading = 1;
            SaveLoadInProgress = 3;
        }
        if ((DAT_0064dc44 != NULL && DAT_0064dc44[0x3010 / 4] == 1 && Game.LevelTime > 1.0f) || Game.Field5d4 != 0) {
            if (theCutSceneManager != NULL && theCutSceneManager->Func_405800() != 0) {
                SaveTimer = 3.0f;
            }
            if (ProcessTimer(SaveTimer) != 0) {
                Debug3 = 6.0f;
                if (PleaseAutoSaveGame != 0 || PleaseSaveGame != 0) {
                    if (PleaseAutoSaveGame != 0) {
                        Game.WasFromNewGameMainMenu = 0;
                        Game.ReturnToNewGameMainMenu = 0;
                    }
                    MenuLoadOccurred = 0;
                    AwaitingLoading = 0;
                    GameToMemState();
                }
                Debug3 = 7.0f;
                if (PleaseAutoSaveGame != 0) {
                    PleaseAutoSaveGame = 0;
                    SaveLoadInProgress = 2;
                    if (TriggerAutoSave() == 0) {
                        PleaseSaveGame = 1;
                    }
                }
                Debug3 = 8.0f;
                if (PleaseSaveGame != 0) {
                    NewMenu(1000, -1, -1);
                    PleaseSaveGame = 0;
                    SaveLoadInProgress = 3;
                }
            }
        }
    }
    Debug3 = 10.0f;
    if (HaveCheckedHardware != 0) {
        loadsaveCallEachFrame();
    }
    Debug3 = 11.0f;
    Game.AddAnalogueStickToDpad(Pad, &PadBits, &PadBitsDb);
    if (((int(__fastcall *)(GameSystem *))NuZeroFolded)(&Game) != 0) {
        PadBitsDb = 0;
        PadBits = 0;
    }
    if (UpdateMenu(PadBits, PadBitsDb, 0, 0, FRAMETIME, 0x40, 0x10, 0x800, 0x100) == 2 && Game.WasFromNewGameMainMenu != 0) {
        Game.ReturnToNewGameMainMenu = 1;
    }
    if (GameMenuLevel > 0 && DAT_006c9578 == 0) {
        theGuiMaker->RequestBackout((GUINamed *)5);
    }
    if (DAT_006c9578 != 0 && SaveLoadInProgress == 2) {
        SaveLoadInProgress = 3;
    }
    if (GameMenuLevel <= 0 && SaveLoadInProgress == 3 && DAT_006c9578 == 0) {
        if (AutosaveWindow == NULL || (*(unsigned char *)((char *)AutosaveWindow + 0x58) & 1) == 0) {
            SaveLoadInProgress = 0;
        }
    }
    Debug3 = 14.0f;
    if (AwaitingLoading != 0) {
        if (MenuLoadOccurred != 0) {
            MemStateToGame();
            Game.NumAchievmentsUnlocked = 0;
            Game.NumLevelsUnlocked = 0;
            Game.PirakaUnlocked = -1;
            if (DAT_0064dc44 != NULL) {
                DAT_0064dc44[0x2f6c / 4] = 1;
            }
            AwaitingLoading = 0;
            Game.ReadyToPlay();
        } else if (SaveLoadInProgress == 0) {
            AwaitingLoading = 0;
            Game.LoadFailed();
        }
    }
    Debug3 = 15.0f;
    if (GameMenuLevel > 0 && DAT_006c9578 == 0) {
        if (SaveBackdropWindow == NULL && theGuiMaker != NULL) {
            // STRING: BIONICLE 0x5d560c
            SaveBackdropWindow = theGuiMaker->FindWindow("SaveBackdrop", 1);
        }
        if (SaveBackdropWindow != NULL && theGuiMaker != NULL) {
            SaveBackdropWindow->Activate(1);
        }
    }
    Debug3 = 16.0f;
}

// FUNCTION: BIONICLE 0x49e910
int Profile::GetAllAchievements(char *unlocks) {
    int new_achievements[49];
    int numAchievments = 0;
    int i;

    if (unlocks != NULL) {
        new_achievements[0] = 0;
        for (i = 1; i < 49; i++) {
            new_achievements[i] = 0;
        }
        for (i = 0; i < 25; i++) {
            new_achievements[i] = LevelsCompleted[i + 1];
        }
        if (LevelCompletePending < 26) {
            new_achievements[LevelCompletePending - 1] = LevelCompletePendingState;
        }
        numAchievments = PendingCreatureKills[0] + CreatureKills[0];
        if (numAchievments >= 100) {
            new_achievements[28] = 4;
        }
        if (numAchievments >= 500) {
            new_achievements[29] = 4;
        }
        if (numAchievments >= 1000) {
            new_achievements[30] = 4;
        }
        numAchievments = PendingCreatureKills[1] + CreatureKills[1];
        if (numAchievments >= 100) {
            new_achievements[25] = 4;
        }
        if (numAchievments >= 500) {
            new_achievements[26] = 4;
        }
        if (numAchievments >= 1000) {
            new_achievements[27] = 4;
        }
        numAchievments = PendingCreatureKills[2] + CreatureKills[2];
        if (numAchievments >= 50) {
            new_achievements[31] = 4;
        }
        if (numAchievments >= 250) {
            new_achievements[32] = 4;
        }
        if (numAchievments >= 500) {
            new_achievements[33] = 4;
        }
        numAchievments = PendingCreatureWeaponKills[0] + TotalCreatureWeaponKills[0];
        if (numAchievments >= 100) {
            new_achievements[34] = 4;
        }
        if (numAchievments >= 250) {
            new_achievements[35] = 4;
        }
        numAchievments = PendingCreatureWeaponKills[2] + TotalCreatureWeaponKills[2];
        if (numAchievments >= 100) {
            new_achievements[36] = 4;
        }
        if (numAchievments >= 250) {
            new_achievements[37] = 4;
        }
        numAchievments = PendingCreatureWeaponKills[4] + TotalCreatureWeaponKills[4];
        if (numAchievments >= 100) {
            new_achievements[38] = 4;
        }
        if (numAchievments >= 250) {
            new_achievements[39] = 4;
        }
        numAchievments = PendingCreatureWeaponKills[5] + TotalCreatureWeaponKills[5];
        if (numAchievments >= 50) {
            new_achievements[40] = 4;
        }
        if (numAchievments >= 150) {
            new_achievements[41] = 4;
        }
        numAchievments = PendingCreatureWeaponKills[1] + TotalCreatureWeaponKills[1];
        if (numAchievments >= 100) {
            new_achievements[42] = 4;
        }
        if (numAchievments >= 200) {
            new_achievements[43] = 4;
        }
        numAchievments = PendingCreatureWeaponKills[3] + TotalCreatureWeaponKills[3];
        if (numAchievments >= 50) {
            new_achievements[44] = 4;
        }
        if (numAchievments >= 150) {
            new_achievements[45] = 4;
        }
        numAchievments = PendingLegoCollected + TotalLegoCollected;
        if (numAchievments >= 250000) {
            new_achievements[46] = 4;
        }
        if (numAchievments >= 500000) {
            new_achievements[47] = 4;
        }
        TheProfile.CalcGamePendingCompletion(0);
        if (TheProfile.GameCompletion >= 100.0f) {
            new_achievements[48] = 4;
        }
        numAchievments = 0;
        for (i = 0; i < 49; i++) {
            if (new_achievements[i] != 0) {
                numAchievments++;
            }
            unlocks[i] = (char)new_achievements[i];
        }
    }
    return numAchievments;
}
