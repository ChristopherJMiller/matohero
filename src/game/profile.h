#ifndef PROFILE_H
#define PROFILE_H

extern "C" {
#include "nutypes.h"
#include "nupad.h"
#include "nufile.h"
}

/* game/profile.h: the player's save profile (PS2: Bionicle.ps2/profile.cpp, PC
 * 0x499f30-0x49ee60). Names and the layout are the PS2's (orig/ps2proto/stdump/types.h); the
 * PC has no vtable and the offsets match up to the preferences (0x18b0), which are 0xc bigger
 * here (as are the two backups), so the rest is the PS2's plus 0x24, and the PC has six memory
 * card slots. */

class GUIWindow;

struct newunlock_s {
    int UnlockType;
    int UnlockId;
};
typedef newunlock_s NEWUNLOCK;

/* One chunk header of the save image. */
struct PHDR {
    int Type;
    int SubVersion;
    int Size;
};

struct unlockitem_s {
    char Locked;
    char Requirements[5];
    char NumRequirementsNeeded;
};
typedef unlockitem_s LOCKITEM;

struct pendingunlock_s {
    int Indx;
    int X;
    int Y;
    int Requirement;
    int State;
};
typedef pendingunlock_s PENDINGUNLOCK;

/* The PC's preferences (PS2: 0x20 bytes). */
struct preferences_s {
    /* 0x00 */ int WideScreenMode;
    /* 0x04 */ float SFXVol;
    /* 0x08 */ float MusicVol;
    /* 0x0c */ int ScreenOffset[2];
    /* 0x14 */ int Vibration;
    /* 0x18 */ int Field18;
    /* 0x1c */ int Field1c;
    /* 0x20 */ float Field20;
    /* 0x24 */ float MouseSens;
    /* 0x28 */ int InvertedLookup;
};
typedef preferences_s PREFERENCES;

/* One memory card slot's save info (PS2: MemCardInfoStuff, 0x30; the PC's is 4 bytes bigger). */
struct MemCardInfoStuff {
    /* 0x00 */ int active;
    /* 0x04 */ char Time[16];
    /* 0x14 */ char Date[16];
    /* 0x24 */ int Percent;
    /* 0x28 */ int Mask;
    /* 0x2c */ int Selected;
    /* 0x30 */ int Slot;
};

struct TOAUPGRADEINFO1 {
    char level;
    int stringID;
    union {
        float damage;
        int activate;
    };
    int Price;
};

struct TOACFG1 {
    TOAUPGRADEINFO1 Weapon[11];
    TOAUPGRADEINFO1 Ability[11];
    TOAUPGRADEINFO1 Armour[11];
};

struct Profile {
    /* 0x0000 */ int DataStart;
    /* 0x0004 */ int Version;
    /* 0x0008 */ unlockitem_s CharLocks[6][6];
    /* 0x0104 */ unlockitem_s MaskLocks[10][10];
    /* 0x03c0 */ char GoodieLocks[2][64];
    /* 0x0440 */ char SavedPuzzle[2][12];
    /* 0x0458 */ char LevelsCompleted[48];
    /* 0x0488 */ char LevelsUnlocked[48];
    /* 0x04b8 */ char AchievmentsUnlocked[49];
    /* 0x04e9 */ char WatchLevelsCompleted[48];
    /* 0x051c */ float ToaDamagePercentage[6];
    /* 0x0534 */ char ToaStrengthLevel[6];
    /* 0x053a */ char ToaAbilityLevel[6];
    /* 0x0540 */ char ToaWeaponLevel[6];
    /* 0x0548 */ int NumCheats;
    /* 0x054c */ char PirakaUnlocked[7];
    /* 0x0554 */ int TotalLegoCollected;
    /* 0x0558 */ int TotalLegoSpent;
    /* 0x055c */ float GameTime;
    /* 0x0560 */ int CreatureKills[3];
    /* 0x056c */ int BonusKills[3];
    /* 0x0578 */ int TotalCreatureKills;
    /* 0x057c */ int ToolTips[53];
    /* 0x0650 */ int TotalCreatureWeaponKills[13];
    /* 0x0684 */ int PendingLegoCollected;
    /* 0x0688 */ int PendingCreatureKills[3];
    /* 0x0694 */ int PendingAdditionalCreatureKills;
    /* 0x0698 */ int NumPending;
    /* 0x069c */ pendingunlock_s Pending[20];
    /* 0x082c */ int LevelCompletePending;
    /* 0x0830 */ int LevelCompletePendingState;
    /* 0x0834 */ int NextPendingCounts[3];
    /* 0x0840 */ int PendingCreatureWeaponKills[13];
    /* 0x0874 */ char PlayedZoneUnlockCutscene[8];
    /* 0x087c */ char PlayedLevelUnlockCutscene[8][4];
    /* 0x089c */ char EverPlayedOutro;
    /* 0x08a0 */ int LvlsCompSinceShop;
    /* 0x08a4 */ char ShopMessageUnlocked[3];
    /* 0x08a8 */ int CreatureDiffLev;
    /* 0x08ac */ int DataEnd;
    /* 0x08b0 */ char SaveMem[4096];
    /* 0x18b0 */ PREFERENCES Preferences;
    /* 0x18dc */ preferences_s NewBackupPreferences[2];
    /* 0x1934 */ int AwaitingLoading;
    /* 0x1938 */ int OkToCheckHardware;
    /* 0x193c */ int HaveCheckedHardware;
    /* 0x1940 */ int HaveCheckedHardwareCompleted;
    /* 0x1944 */ int PleaseNewGame;
    /* 0x1948 */ int PleaseLoadGame;
    /* 0x194c */ int PleaseSaveGame;
    /* 0x1950 */ int PleaseAutoSaveGame;
    /* 0x1954 */ int PleaseNewGameCheck;
    /* 0x1958 */ int SaveLoadInProgress;
    /* 0x195c */ GUIWindow *AutosaveWindow;
    /* 0x1960 */ GUIWindow *AutosaveWindow2;
    /* 0x1964 */ GUIWindow *SaveBackdropWindow;
    /* 0x1968 */ GUIWindow *MemCardWindow[6];
    /* 0x1980 */ float GameCompletion;
    /* 0x1984 */ MemCardInfoStuff MemCardInfo[6];

    static TOACFG1 *ToaUpgrade;

    void InitialiseOnce(VARIPTR *Buff, VARIPTR End);
    int BlockingMenuInProgress();
    LOCKITEM *GetLockItem(int Indx, int Y, int X);
    int GetLevelUnlocked(int CompletionId);
    int ActionPendingLegoCount(int Amount);
    void AddLegoCollected(int Amount, int Immediate);
    void AddTotalWeaponCreatureKills(int WeaponType, int Amount, int Immediate);
    void AddCreatureKills(int Type, int Amount, int Immediate);
    void AddTotalCreatureKills(int Amount, int Immediate);
    int GetNumRequirements(LOCKITEM *LockItem);
    int GetRequirement(int Indx, int Y, int X, int Requirement);
    int GetLocked(int Indx, int Y, int X);
    void ActionPendingBionicle();
    int GetPrefWideScreen();
    void SetPrefWideScreen(int Val);
    int GetPirakaUnlocked(int Slot);
    int IsPirakaPending(int PirakaId);
    int SetRequirement(int Indx, int Y, int X, int Requirement, int State, int Immediate, NEWUNLOCK *NewUnlock);
    static int __stdcall UpdateState(LOCKITEM *LockItem);
    static void __stdcall SetLocked(LOCKITEM *LockItem, int State);
    void SetLocked(int Indx, int Y, int X, int State);
    void CalcCreatureDifficulty();
    void SetPirakaUnlocked(int Slot, int State);
    void SetPrefSFXVolume(float Vol);
    void SetPrefMusicVolume(float Vol);
    PENDINGUNLOCK *GetNextPending(int IndxRequired);
    void FillUpgradeToaLevel(int Slot, int Type, int Lev, float Val);
    float GetToaStrengthLevel(int Slot);
    int GetToaAbilityLevel(int Slot);
    int GetToaWeaponLevel(int Slot);
    int HardwareCheckCompleted();
    void ActionPendingBionicleLevel();
    void FixUpMouseSens();
    void MemStateMarkPHdr(NUFILE Fh);
    void MemStateWritePHdr(NUFILE Fh, int _Type, int _SubVersion);
    void MemStateWriteHeader(NUFILE Fh);
    void MemStateReadHeader(NUFILE Fh, PHDR *PHdr, int *Initialised);
    void MemStateWritePreferences(NUFILE Fh);
    void MemStateReadPreferences(NUFILE Fh, PHDR *PHdr, int *Initialised);
    void MemStateWriteLevelUnlocks(NUFILE Fh);
    void MemStateReadLevelUnlocks(NUFILE Fh, PHDR *PHdr, int *Initialised);
    void MemStateWriteCharacterUnlocks(NUFILE Fh);
    void MemStateReadCharacterUnlocks(NUFILE Fh, PHDR *PHdr, int *Initialised);
    void MemStateWriteMaskUnlocks(NUFILE Fh);
    void MemStateReadMaskUnlocks(NUFILE Fh, PHDR *PHdr, int *Initialised);
    void MemStateWritePending(NUFILE Fh);
    void MemStateReadPending(NUFILE Fh, PHDR *PHdr, int *Initialised);
    void MemStateFixUpWeapon();
    void GameToMemState();
    void MemStateToGame();
    int UpdateBionicleUnlocksAchievments();
    void SetPrefMouseSens(float Sens);
    void SetPrefLookupInverted(int Val);
    void SetLevelCompleted(int CompletionId, int State, int Immediate);
    int ActionPending(PENDINGUNLOCK *Pending, NEWUNLOCK *NewUnlock, int *Already);
    void FlushPending();
    void NewGame();
    int GetAllAchievements(char *unlocks);
    void CalcGamePendingCompletion(int use_current_level);
    void DrawAutoSaveFunc();
    void MemCardSlotDraw(float x, float y, int highlight, int slot);
    static void DrawAutoSaveFuncCB();
    static void DrawMemCardSlotCB(float x, float y, int highlight, int slot);
    unsigned int SaveMemCardInt();
    static unsigned int SaveMemCardIntCB();
    int GetCollectedGoldCanisters(int *canisters);
    int GetCollectedSilverCanisters(int *canisters);
    void BeginLevel();
    void ProcessHardware(NUPAD *Pad);
    void CalcGameCompletion(); /* 0x49c940 */
    void WriteNuConfig(); /* 0x49bb00: writes nuconfig.txt (PCWriteNuConfig); name ours */
    int FindMemCardSlot(GUIWindow *w); /* 0x49aa30; name ours */

    /* Inline accessors the PS2 declares (its fields are private there; the PC code calls them inline). */
    __inline void RequestLoadGame() { PleaseLoadGame = 1; SaveLoadInProgress = 1; }
    __inline void RequestSaveGame() { PleaseSaveGame = 1; SaveLoadInProgress = 1; }
    __inline void RequestNewGame() { PleaseNewGame = 1; SaveLoadInProgress = 1; }
    __inline void RequestAutoSaveGame() { PleaseAutoSaveGame = 1; SaveLoadInProgress = 1; }
    __inline void SpendLego(int Amount) { TotalLegoSpent += Amount; }
    __inline int GetSaveLoadInProgress() { return SaveLoadInProgress; }
    __inline float GetGameCompletion() { return GameCompletion; }
    __inline int GetCreatureDiffLevel() { return CreatureDiffLev; }
    __inline void SetCreatureDiffLevel(int Val) { CreatureDiffLev = Val; }
    __inline int GetPlayedZoneUnlockCutscene(int Zone) { return PlayedZoneUnlockCutscene[Zone]; }
    __inline int GetPlayedLevelUnlockCutscene(int Zone, int Level) { return PlayedLevelUnlockCutscene[Zone][Level]; }
    __inline void SetPlayedZoneUnlockCutscene(int Zone, int Val) { PlayedZoneUnlockCutscene[Zone] = Val; }
    __inline void SetPlayedLevelUnlockCutscene(int Zone, int Level, int Val) { PlayedLevelUnlockCutscene[Zone][Level] = Val; }
    __inline int GetEverPlayedOutro() { return EverPlayedOutro; }
    __inline void SetEverPlayedOutro(int Val) { EverPlayedOutro = Val; }
    __inline int GetTotalLegoCollected() { return TotalLegoCollected; }
    __inline int GetTotalLegoSpent() { return TotalLegoSpent; }
    __inline int GetTotalLegoAvailable() { return TotalLegoCollected - TotalLegoSpent; }
    __inline int GetLvlsCompSinceShop() { return LvlsCompSinceShop; }
    __inline void SetLvlsCompSinceShop(int Val) { LvlsCompSinceShop = Val; }
    __inline int GetToolTipVal(int Indx) { return ToolTips[Indx]; }
    __inline void SetToolTipVal(int Indx, int Val) { ToolTips[Indx] = Val; }
    __inline int GetLevelCompleted(int CompletionId) { return LevelsCompleted[CompletionId]; }
    __inline int GetLevelCompletePending() { return LevelCompletePending; }
    __inline int GetLevelCompletePendingState() { return LevelCompletePendingState; }
    __inline int GetCreatureKills(int Indx) { return CreatureKills[Indx]; }
    __inline int GetBonusKills(int Indx) { return BonusKills[Indx]; }
    __inline void SetBonusKills(int Indx, int Val) { BonusKills[Indx] = Val; }
};

void xCreateToaUpgradeList();

extern Profile TheProfile;

#endif
