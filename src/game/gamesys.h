#ifndef GAMESYS_H
#define GAMESYS_H

extern "C" {
#include "nutypes.h"
#include "numtl.h"
#include "nupad.h"
}
#include "DynoSDK/VuVec.h"

/* game/gamesys.cpp: the game's top-level system object (PS2: Bionicle.ps2/gamesys.cpp).
 * Names are the PS2 prototype's (orig/ps2proto/stdump/types.h); offsets are the PC's: the
 * vtable pointer comes first (the PS2 has it last), so most offsets are the PS2's plus 4,
 * and the PC has more fields further down (the pad recorder is 0x1c later). Only what
 * gamesys.cpp touches is spelled out. */

struct leveldata_s;
struct pipwindow_s;
struct chardef_s;
typedef chardef_s CHARDEF;

/* Other game files' classes (only the members gamesys.cpp calls). */
#include "profile.h"

struct weapattrib_s;
struct creaturedata_s;

#include "GenWeapon.h"

#include "player.h"

#include "cutscn.h"

#include "levelmgr.h"

/* One set of levels (PS2: levelset_s). */
struct LEVELSET {
    char *Name;
    int Indx;
    int LevType;
    int NumLevels;
};

/* The available levels' table (PS2: levelsavail_s; the PC's layout is the same). Only the
 * members gamesys.cpp uses are named. */
struct LEVELSAVAIL {
    char *Name;
    int NumLevelsAvail;
    int NumLevelSets;
    int CurrentLevelSlot;
    char *LevelName[50];
    char *RemapName[50]; /* lev.h LevelsAvailData, whose view this is: the same offsets on every target */
    int BufferSizeUsed[50]; /* the big buffer a level took (PS2: BufferSizeUsed) */
    signed char GoldCanisterMask[50][4]; /* per level: the 4 canisters' unlock ids (Y * 10 + X), -1 if none (Profile) */
    signed char OriginalGoldCanisterMask[50][4]; /* the masks at the level's start (PS2: OriginalGoldMasksAvailable) */
    int DataPoolSize[50]; /* the CFG data pool a level used (PS2: DataPoolSize) */
    LEVELSET LevelSet[30];
    int UnlockCharId[50];
    int UnlockBonusId[50];
    int CompletionId[50];
    int UnlockedById[50]; /* the completion id that unlocks this level (0: none) */
    int BossUnlock[50];
    int AllMem[50];
    int BonusStage[50];
    int RulesType[50]; /* how the level is ranked (PS2: RulesType; CalcRanking) */
    char *LevelCFGPath[50];
    int Unlocked[50]; /* per level: the player can pick it (PS2: Unlocked) */
    int Status[50];
    int LevelType[50];
    int LevelTypeSlot[50];
    int LevelSetSlot[50];
    int InitUnlocked[50]; /* the Unlocked table a new game starts from (GameManager::ResetGame) */
};

typedef char check_LEVELSAVAIL_Unlocked[BH_LAYOUT32((int)&((LEVELSAVAIL *)0)->Unlocked == 0xda8) ? 1 : -1];
typedef char check_LEVELSAVAIL_Status[BH_LAYOUT32((int)&((LEVELSAVAIL *)0)->Status == 0xe70) ? 1 : -1];
typedef char check_LEVELSAVAIL_OriginalGoldCanisterMask[BH_LAYOUT32((int)&((LEVELSAVAIL *)0)->OriginalGoldCanisterMask == 0x330) ? 1 : -1];
typedef char check_LEVELSAVAIL_CompletionId[BH_LAYOUT32((int)&((LEVELSAVAIL *)0)->CompletionId == 0x830) ? 1 : -1];
typedef char check_LEVELSAVAIL_InitUnlocked[BH_LAYOUT32((int)&((LEVELSAVAIL *)0)->InitUnlocked == 0x1190) ? 1 : -1];

/* The game pad's state for one frame (PS2: gamepad_s, 0x40 bytes; the PC's is the same). */
struct gamepad_s {
    float DebugFloat[4];
    int DebugInt[4];
    float Turn;
    float Move;
    float Strafe;
    float FreeLookX;
    float FreeLookY;
    float MouseX;
    float MouseY;
#ifdef __clang__
    union {
        struct {
#endif
    unsigned int ChangeCharacter : 1;
    unsigned int NextCharacter : 1;
    unsigned int PrevCharacter : 1;
    unsigned int FirePrimary : 1;
    unsigned int CrouchAim : 1;
    unsigned int AlterZoom : 1;
    unsigned int DebugRun : 1;
    unsigned int MenuUp : 1;
    unsigned int MenuRight : 1;
    unsigned int MenuDown : 1;
    unsigned int MenuLeft : 1;
    unsigned int MenuActivate : 1;
    unsigned int MenuCancel : 1;
    unsigned int MenuCheat : 1;
    unsigned int SpecialAbility : 1;
    unsigned int SpecialAbilityDB : 1;
    unsigned int MenuLeftNoDB : 1;
    unsigned int MenuRightNoDB : 1;
    unsigned int MoveOrFreeLook : 1;
    unsigned int ActivateGoldMode : 1;
    unsigned int StrafeLock : 1;
    unsigned int rastickl_db : 1;
    unsigned int rastickr_db : 1;
    unsigned int rasticku_db : 1;
    unsigned int rastickd_db : 1;
    unsigned int AnyButtonPressed : 1;
    unsigned int BringOnHud : 1;
#ifdef __clang__
        };
        unsigned int Flags; /* the bits above as one word (InterpretPad ORs the keyboard's in) */
    };
#endif
};
#ifdef __clang__
/* The port builds' word of the flags; cl's member list stays as it was (a header's members move cl's code in
 * other files: docs/matching.md, the header hazard), and InterpretPad reads cl's word by offset. */
typedef char check_gamepad_s_Flags[BH_LAYOUT32((int)&((gamepad_s *)0)->Flags == 0x3c && sizeof(gamepad_s) == 0x40) ? 1 : -1];
#define GAMEPAD_FLAGS(p) ((p)->Flags)
#else
#define GAMEPAD_FLAGS(p) (*(unsigned int *)((char *)(p) + 0x3c))
#endif

#include "download.h"

#include "debug.h"

/* The memory watch tree (the debug menu's memory use per area). */
struct memwatch_s {
    char *Name;
    int MemUsed;
    bh_uintptr_t Start;
    bh_uintptr_t Stop;
    int Permanant;
    memwatch_s *Next;
    memwatch_s *Child;
    memwatch_s *Parent;
};

typedef memwatch_s MEMWATCH;

/* One FMV the level plays (the level config's FMV section; 0x48 bytes). */
struct LEVELFMV {
    char Name[0x40];
    int Type;
    short Skippable;
};

struct GameSystem {
    /* 0x000 */ void *vptr;
    /* 0x004 */ int IsPaused;
    /* 0x008 */ int PausePending;
    /* 0x00c */ int IsOnStatusScreen;
    /* 0x010 */ unsigned short SuppressFireButton : 1;
    unsigned short DisabledPause : 1;
    unsigned short unused : 14;
    char pad_012[0x2];
    /* 0x014 */ void *CarsAvailable;
    /* 0x018 */ LEVELSAVAIL *LevelsAvailable;
    /* 0x01c */ int NeedToSetScreenOffsets;
    /* 0x020 */ float HoldBlackAfterBlockingTimer;
    /* 0x024 */ NUMTL *LoadingScreenMtl[8];
    /* 0x044 */ NUMTL *LoadingMasksMtl[6];
    /* 0x05c */ int LoadingScreenTexId[8];
    /* 0x07c */ int LoadingMasksTexId[6];
    /* 0x094 */ int LoadingScreenCurrentSlotA;
    /* 0x098 */ int LoadingScreenCurrentSlotB;
    /* 0x09c */ VARIPTR LoadingScreenBufferStart;
    /* 0x0a0 */ VARIPTR LoadingScreenBufferPntr;
    /* 0x0a4 */ VARIPTR LoadingScreenBufferEnd;
    /* 0x0a8 */ VARIPTR LoadingMasksStart;
    /* 0x0ac */ VARIPTR LoadingMasksPntr;
    /* 0x0b0 */ VARIPTR LoadingMasksEnd;
    /* 0x0b4 */ int GameType; /* PS2 0x0b0 */
    /* 0x0b8 */ int SoftReset;
    /* 0x0bc */ int HardwareCheckState;
    /* 0x0c0 */ int BlockXButtonTillReleased;
    /* 0x0c4 */ int IsInteractive;
    /* 0x0c8 */ int InOptionsMenu;
    /* 0x0cc */ float SpinnerAngle;
    /* 0x0d0 */ float SpinAngle; /* what GUI_GetSpinnerAngle advances (360 degrees round); the PS2's SpinnerAngle is above */
    /* 0x0d4 */ int FrontEndEnterLocation;
    /* 0x0d8 */ int InsidePreLoop;
    /* 0x0dc */ int ReturnToNewGameMainMenu;
    /* 0x0e0 */ int WasFromNewGameMainMenu;
    /* 0x0e4 */ MEMWATCH *MemoryWatchCurrent;
    /* 0x0e8 */ MEMWATCH *MemoryWatchFirst;
    /* 0x0ec */ int MemWatchMemPermanent;
    /* 0x0f0 */ int NumPortalRooms;
    /* 0x0f4 */ char *PortalRoomList[1];
    /* 0x0f8 */ int LevelLegoCollected;
    /* 0x0fc */ float AttractTimer;
    /* 0x100 */ int NoMemCardCheckRequired;
    /* 0x104 */ int DemoPan;
    /* 0x108 */ int Field108; /* PC: nonzero once the quit-level screen has been through (GUI_QuitLevel) */
    /* 0x10c */ char *CfgName; /* PS2 0x108 */
    /* 0x110 */ char *LevelName;
    /* 0x114 */ char *CarAvailName;
    /* 0x118 */ char *LevelAvailName;
    /* 0x11c */ char *FakeMemCardPath;
    /* 0x120 */ char *GenFlags;
    /* 0x124 */ short GenFlagCount;
    char pad_126[0xa];
    /* 0x130 */ int CharPermMemSize[3];
    /* 0x13c */ int WeapPermMemSize[7];
    /* 0x158 */ int IdleAnimMemSize;
    /* 0x15c */ int PirakaMemSlotSize;
    /* 0x160 */ int ReserveMemSize;
    /* 0x164 */ int InstantWeaponSwitch;
    /* 0x168 */ int ViewTargetCollision;
    /* 0x16c */ int WeaponOff[2];
    /* 0x174 */ int NumDebrisChunks;
    /* 0x178 */ int RenderTerrain;
    /* 0x17c */ int OverrideHaloScale;
    /* 0x180 */ float OverrideHaloScaleX;
    /* 0x184 */ float OverrideHaloScaleY;
    /* 0x188 */ int OverrideTargetScale;
    /* 0x18c */ float OverrideTargetScaleX;
    /* 0x190 */ float OverrideTargetScaleY;
    /* 0x194 */ float OverrideTargetScaleZ;
    /* 0x198 */ int OverrideCreatureDifficulty;
    /* 0x19c */ int LastLevelPlayed;
    /* 0x1a0 */ int LastLevelCompleted;
    /* 0x1a4 */ int LevelMaskIds[4]; /* the level's four gold canisters' bonus unlock ids (Y * 10 + X) */
    /* 0x1b4 */ int NumLevelMaskIds;
    /* 0x1b8 */ int LastMaskUnlocked;
    /* 0x1bc */ int LastLevelUnlocked;
    /* 0x1c0 */ int LastAchievmentUnlocked;
    /* 0x1c4 */ int LastPirakaUnlocked;
    /* 0x1c8 */ int LastUnlockedChar;
    /* 0x1cc */ int PirakaUnlocked;
    /* 0x1d0 */ int NumAchievmentsUnlocked;
    /* 0x1d4 */ int AchievmentsUnlocked[49]; /* the pending list: the status screen pops from the end */
    /* 0x298 */ int Quitting;
    /* 0x29c */ float QuittingVal;
    /* 0x2a0 */ float QuitBlackHoldTimer;
    /* 0x2a4 */ int LevelsUnlocked[50]; /* likewise (NumLevelsUnlocked is the count) */
    /* 0x36c */ int NumLevelsUnlocked;
    /* 0x370 */ int ScriptPrint;
    /* 0x374 */ int ScriptPrintCmd; /* PC only: set by the SCRIPTPRINT argument */
    /* 0x378 */ int NumShotsFired;
    /* 0x37c */ int NumLegoFired;
    /* 0x380 */ float GoldRegenSpeed;
    /* 0x384 */ float PickupRespawnTime;
    /* 0x388 */ float ShootableRespawnTime;
    char pad_38c[0x8];
    /* 0x394 */ unsigned int EssentialRandSeed;
    /* 0x398 */ int NoAiCreatures;
    /* 0x39c */ int DebugToyLoading;
    /* 0x3a0 */ int DebugFaceLoading;
    /* 0x3a4 */ int DebugWeaponLoading;
    /* 0x3a8 */ int DebugCharacterLoading;
    /* 0x3ac */ int In3DMenu;
    /* 0x3b0 */ int MinFCompFrames;
    /* 0x3b4 */ int MaxFCompFrames;
    /* 0x3b8 */ int DisplayFPS;
    /* 0x3bc */ int AviOnPad1;
    /* 0x3c0 */ int Field3c0; /* PS2 UsePaused? (the keyboard UI override and pause gate) */
    /* 0x3c4 */ int QuitFlag3c4;
    /* 0x3c8 */ int QuitFlag3c8;
    /* 0x3cc */ int QuitLevelTimer;
    /* 0x3d0 */ int QuitLevelNow;
    /* 0x3d4 */ float Field3d4; /* PC only: a timer (Update, with Field3d8) */
    /* 0x3d8 */ char Field3d8; /* PC only */
    char pad_3d9[0x3];
    /* 0x3dc */ int LevelSlotToLoad;
    /* 0x3e0 */ int BigBufferFailed;
    /* 0x3e4 */ int MaxFrameRate;
    /* 0x3e8 */ int NoAutoLook;
    /* 0x3ec */ int CollDrawOn;
    /* 0x3f0 */ int CollDrawOn2d;
    /* 0x3f4 */ int HudOff;
    char pad_3f8[0x8];
    /* 0x400 */ int NoEffects;
    char pad_404[0x8];
    /* 0x40c */ int ShineLit;
    /* 0x410 */ float Fog;
    /* 0x414 */ int Rain;
    /* 0x418 */ float RainStrength;
    /* 0x41c */ float water_speed;
    /* 0x420 */ float water_refraction;
    /* 0x424 */ float water_movement;
    /* 0x428 */ float water_specular;
    /* 0x42c */ float ParticleThinning;
    /* 0x430 */ char *DefaultStartPos;
    /* 0x434 */ int GameSetupCompleted; /* PS2 0x424 */
    /* 0x438 */ int Field438; /* PS2 BusyLoading? a nonzero value ignores the pad (a modal screen) */
    /* 0x43c */ int Field43c; /* PS2 InGameEngine? the pause menu is allowed while nonzero */
    /* 0x440 */ int Unlocked;
    /* 0x444 */ unsigned int ATSSignals;
    /* 0x448 */ unsigned short ATSMask;
    /* 0x44a */ unsigned short ATSPauseMask;
    /* 0x44c */ unsigned int UVMtlMask;
    /* 0x450 */ unsigned int UVMtlPauseMask;
    /* 0x454 */ int cdrom;
    /* 0x458 */ int ReverseTrack;
    /* 0x45c */ int BurnoutEnabled;
    /* 0x460 */ float BurnoutThreshold;
    /* 0x464 */ float BurnoutIntensity;
    /* 0x468 */ float BurnoutFlare;
    /* 0x46c: PC: the mouse-look flag, which is also the slot MainRenderFx reads as the PS2's
     * MotionBlurEnabled (the two uses share it) */
    union {
        int MouseLook;
        int MotionBlurEnabled;
    };
    /* 0x470 */ NUMTX MotionBlurViewProj;
    /* 0x4b0 */ NUMTX MotionBlurPreViewProj;
    /* 0x4f0: PC: the mouse sensitivity scale, also the PS2's MotionBlurShutterSpeed's slot */
    union {
        float MouseSensitivity;
        float MotionBlurShutterSpeed;
    };
    /* 0x4f4 */ float MotionBlurThreshold;
    /* 0x4f8 */ float MotionBlurTimeElapsed;
    /* 0x4fc */ int DofEnabled;
    /* 0x500 */ float DofAperture;
    /* 0x504 */ float DofFocalLength;
    /* 0x508 */ float DofPlaneInFocus;
    /* 0x50c */ int InvertedLookup; /* PC only */
    /* 0x510 */ int Field510; /* PC only */
    /* 0x514 */ int Field514; /* PC only */
    /* 0x518 */ int PlayerTint;
    /* 0x51c */ unsigned int PlayerTintColour;
    /* 0x520 */ int ForceDayNight;
    /* 0x524 */ float CameraShake; /* PS2 0x508; the largest shake this frame */
    /* 0x528 */ float IntoLevelTime; /* PS2 0x50c */
    char pad_52c[0x4];
    /* 0x530 */ unsigned int BackgroundColour;
    /* 0x534 */ int TintScreenOverride;
    /* 0x538 */ int TintScreenNum[2];
    /* 0x540 */ int TintStrength[2];
    char pad_548[0x4];
    /* 0x54c */ int TintMode[2];
    /* 0x554 */ int AudioOff; /* PS2 0x538 */
    /* 0x558 */ int MusicOff;
    /* 0x55c */ unsigned int FogColour;
    /* 0x560 */ float FogNearest;
    /* 0x564 */ float FogFarthest;
    /* 0x568 */ float FogNearVariance;
    /* 0x56c */ float FogFarVariance;
    /* 0x570 */ int UseOriginalGUIScripts; /* PC: 1 = GUI_SOURCE, 2 = GUI_CONDENSE; the GUIMaker's m_UseRawScripts */
    /* 0x574 */ int SortPrioritySky;
    /* 0x578 */ int SortPriorityHorizon;
    /* 0x57c */ int SortPrioritySpecular;
    /* 0x580 */ int SkipLanguageSelect;
    /* 0x584 */ int AutoGui;
    /* 0x588 */ int BuildInfo;
    char pad_58c[0x4];
    /* 0x590 */ int CondensedCfg; /* the CFGC argument: LoadStartFn reads the CFG through the pak file */
    /* 0x594 */ int CreatureDbg; /* PS2 0x578: Creature::Display's switch (GenFlags[0xc]) */
    /* 0x598 */ int NoDynos;
    /* 0x59c */ int DrawGeoms;
    /* 0x5a0 */ int DrawColliders;
    /* 0x5a4 */ int DontUsePakFile; /* PC only, command line: charbaseInit's CB_DONTUSEPAKFILE; GameAI turns AiSysUsePackFile off */
    /* 0x5a8 */ int OnlyUsePakFile; /* PC only, command line: charbaseInit's CB_USEPAKFILE; GameAI's AiSysOnlyUsePakFile */
    /* 0x5ac */ int CreaturePhysics;
    /* 0x5b0 */ int ForcePlayerOpponent; /* PS2 0x594 */
    /* 0x5b4 */ int StringsLoaded;
    /* 0x5b8 */ int RecMode;
    /* 0x5bc */ int RecIndx;
    /* 0x5c0 */ int RecActive;
    /* 0x5c4 */ int PadRecBufferSize;
    /* 0x5c8 */ char *PadRecBuffer;
    /* 0x5cc */ float AttractFadeOut;
    /* 0x5d0 */ int Field5d0; /* PC: cleared by GUI_PlayTrailer */
    /* 0x5d4 */ int Field5d4; /* PC only */
    /* 0x5d8 */ float LastAnaloguePadStoreVals[2][2];
    /* 0x5e8 */ int PadAnalogueIgnoreState[2];
    char pad_5f0[0x80];
    /* 0x670 */ char CmdLineLevel[0x40]; /* PC only: a level name from the command line (GameAI::LoadLevelData) */
    /* 0x6b0 */ int CreatureDiffLevels[32][3][2];
    /* 0x9b0 */ creaturedata_s *CreatureDiffRemaps[18]; /* PS2 [3][6] */
    /* 0x9f8 */ creaturedata_s *CreatureColourRemaps[18]; /* PS2 [3][6] */
    /* 0xa40 */ char *CreatureDiffSimpleName[3][2]; /* PS2 0xa20 */
    /* 0xa58 */ char *PermCreatureName[16];
    /* 0xa98 */ creaturedata_s *PermCreature[16];
    /* 0xad8 */ int NumPermCreatures;
    /* 0xadc */ float LevelTime;
    /* 0xae0 */ float GlobalTime;
    /* 0xae4 */ float PadIdleTimer; /* seconds the pad has gone without input (ProcessInputs); PS2 InactivityTime */
    /* 0xae8 */ int LevelWon;
    /* 0xaec */ int difficulty;
    /* 0xaf0 */ int IgnoreDiffRemap;
    /* 0xaf4 */ LEVELFMV CurrentLevelFMV[3];
    /* 0xbcc */ char *ProductCode;

    void OkToCheckHardware();
    int HardwareCheckCompleted();
    int BlockingTrcMenu(int MemCardAsWell);
    void Initialise(VARIPTR *Pntr, VARIPTR End);
    int MaxGenFlag();
    int SetGenFlag(char *Name, int Val);
    void ExitGame(int reason);
    void ReadyToPlay();
    void GameQuitted();
    void SetScreenOffsets(int Now);
    void ProcessQuitting();
    void LoadFailed();
    void Render(pipwindow_s *PipWindow);
    void RenderPostFx(pipwindow_s *PipWindow);
    void PostRender(pipwindow_s *PipWindow);
    void LoadLoadingScreen(char **FileName, NUMTL **p_Mtl, int *TexIds, int NumFiles, bh_intptr_t a5,
                           VARIPTR *Pntr, int Size, void *a8, void *a9, void *a10);
    void DumpLoadingScreen(VARIPTR *End, int ResetEnd, int numScreens, int *TexIds,
                           NUMTL **p_Mtl, int *Slot, VARIPTR *SavedEnd);
    void LevelPreLoad(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    void Display();
    void Effects();
    void Pause(int pause);
    int Paused();
    int CanPause();
    void UpdatePauseFlagAtEndOfFrame();
    void ExitLevel(leveldata_s *Lev, int Completed);
    void ResetGame();
    void RemoveDependancies(int DepType, bh_intptr_t Id);
    void SetupRoomVisList(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void GetParamInfo(int id, char **name, float **ptr);
    void AddAnalogueStickToDpad(NUPAD *Pad, unsigned int *paddata, unsigned int *paddata_db);
    MEMWATCH *NextFreeMemWatch(char *Name);
    void MemWatchResetToPermMem();
    void MemWatchStart(char *Name);
    void MemWatchStop();
    void LoadLoadingScreen1(char *FileName, bh_intptr_t a5, VARIPTR *Pntr, int Size);
    void LoadLoadingMasks(bh_intptr_t a5, VARIPTR *Pntr, int Size);
    void RemoveTempOnly();
    void AddOnceOnly(VARIPTR *Pntr, VARIPTR *End);
    void AddLevelOnly(VARIPTR *Pntr, VARIPTR *End);
    GameSystem();
    void MonitorHardwareTRC(NUPAD *JPad);
    void InterpretPad(gamepad_s *GamePad, NUPAD **Pad, int *NumInputs);
    void Process();
    void Process(gamepad_s *GamePad, NUPAD **Pad, int Val);
    void Reset();
};

/* Offset checks (a wrong field offset is a compile error). */
#define GS_OFFSET(f, o) typedef char gs_check_##f[BH_LAYOUT32((int)&((GameSystem *)0)->f == (o)) ? 1 : -1]
GS_OFFSET(vptr, 0x0);
GS_OFFSET(IsPaused, 0x4);
GS_OFFSET(PausePending, 0x8);
GS_OFFSET(IsOnStatusScreen, 0xc);
GS_OFFSET(CarsAvailable, 0x14);
GS_OFFSET(LevelsAvailable, 0x18);
GS_OFFSET(NeedToSetScreenOffsets, 0x1c);
GS_OFFSET(HoldBlackAfterBlockingTimer, 0x20);
GS_OFFSET(LoadingScreenMtl, 0x24);
GS_OFFSET(LoadingMasksMtl, 0x44);
GS_OFFSET(LoadingScreenTexId, 0x5c);
GS_OFFSET(LoadingMasksTexId, 0x7c);
GS_OFFSET(LoadingScreenCurrentSlotA, 0x94);
GS_OFFSET(LoadingScreenCurrentSlotB, 0x98);
GS_OFFSET(LoadingScreenBufferStart, 0x9c);
GS_OFFSET(LoadingScreenBufferPntr, 0xa0);
GS_OFFSET(LoadingScreenBufferEnd, 0xa4);
GS_OFFSET(LoadingMasksStart, 0xa8);
GS_OFFSET(LoadingMasksPntr, 0xac);
GS_OFFSET(LoadingMasksEnd, 0xb0);
GS_OFFSET(SoftReset, 0xb8);
GS_OFFSET(HardwareCheckState, 0xbc);
GS_OFFSET(BlockXButtonTillReleased, 0xc0);
GS_OFFSET(IsInteractive, 0xc4);
GS_OFFSET(InOptionsMenu, 0xc8);
GS_OFFSET(SpinnerAngle, 0xcc);
GS_OFFSET(SpinAngle, 0xd0);
GS_OFFSET(FrontEndEnterLocation, 0xd4);
GS_OFFSET(InsidePreLoop, 0xd8);
GS_OFFSET(ReturnToNewGameMainMenu, 0xdc);
GS_OFFSET(WasFromNewGameMainMenu, 0xe0);
GS_OFFSET(MemoryWatchCurrent, 0xe4);
GS_OFFSET(MemoryWatchFirst, 0xe8);
GS_OFFSET(MemWatchMemPermanent, 0xec);
GS_OFFSET(NumPortalRooms, 0xf0);
GS_OFFSET(PortalRoomList, 0xf4);
GS_OFFSET(LevelLegoCollected, 0xf8);
GS_OFFSET(AttractTimer, 0xfc);
GS_OFFSET(NoMemCardCheckRequired, 0x100);
GS_OFFSET(DemoPan, 0x104);
GS_OFFSET(LevelName, 0x110);
GS_OFFSET(LevelAvailName, 0x118);
GS_OFFSET(GenFlags, 0x120);
GS_OFFSET(GenFlagCount, 0x124);
GS_OFFSET(CharPermMemSize, 0x130);
GS_OFFSET(WeapPermMemSize, 0x13c);
GS_OFFSET(IdleAnimMemSize, 0x158);
GS_OFFSET(PirakaMemSlotSize, 0x15c);
GS_OFFSET(ReserveMemSize, 0x160);
GS_OFFSET(InstantWeaponSwitch, 0x164);
GS_OFFSET(ViewTargetCollision, 0x168);
GS_OFFSET(WeaponOff, 0x16c);
GS_OFFSET(NumDebrisChunks, 0x174);
GS_OFFSET(RenderTerrain, 0x178);
GS_OFFSET(OverrideHaloScale, 0x17c);
GS_OFFSET(OverrideHaloScaleX, 0x180);
GS_OFFSET(OverrideHaloScaleY, 0x184);
GS_OFFSET(OverrideTargetScale, 0x188);
GS_OFFSET(OverrideTargetScaleX, 0x18c);
GS_OFFSET(OverrideTargetScaleY, 0x190);
GS_OFFSET(OverrideTargetScaleZ, 0x194);
GS_OFFSET(OverrideCreatureDifficulty, 0x198);
GS_OFFSET(LastLevelPlayed, 0x19c);
GS_OFFSET(LastLevelCompleted, 0x1a0);
GS_OFFSET(LevelMaskIds, 0x1a4);
GS_OFFSET(LastMaskUnlocked, 0x1b8);
GS_OFFSET(LastPirakaUnlocked, 0x1c4);
GS_OFFSET(LastUnlockedChar, 0x1c8);
GS_OFFSET(PirakaUnlocked, 0x1cc);
GS_OFFSET(NumAchievmentsUnlocked, 0x1d0);
GS_OFFSET(AchievmentsUnlocked, 0x1d4);
GS_OFFSET(Quitting, 0x298);
GS_OFFSET(QuittingVal, 0x29c);
GS_OFFSET(QuitBlackHoldTimer, 0x2a0);
GS_OFFSET(LevelsUnlocked, 0x2a4);
GS_OFFSET(NumLevelsUnlocked, 0x36c);
GS_OFFSET(ScriptPrint, 0x370);
GS_OFFSET(NumShotsFired, 0x378);
GS_OFFSET(NumLegoFired, 0x37c);
GS_OFFSET(GoldRegenSpeed, 0x380);
GS_OFFSET(PickupRespawnTime, 0x384);
GS_OFFSET(ShootableRespawnTime, 0x388);
GS_OFFSET(EssentialRandSeed, 0x394);
GS_OFFSET(NoAiCreatures, 0x398);
GS_OFFSET(DebugToyLoading, 0x39c);
GS_OFFSET(DebugFaceLoading, 0x3a0);
GS_OFFSET(DebugWeaponLoading, 0x3a4);
GS_OFFSET(DebugCharacterLoading, 0x3a8);
GS_OFFSET(In3DMenu, 0x3ac);
GS_OFFSET(DisplayFPS, 0x3b8);
GS_OFFSET(Field3c0, 0x3c0);
GS_OFFSET(QuitFlag3c4, 0x3c4);
GS_OFFSET(QuitFlag3c8, 0x3c8);
GS_OFFSET(QuitLevelTimer, 0x3cc);
GS_OFFSET(Field108, 0x108);
GS_OFFSET(Field5d0, 0x5d0);
GS_OFFSET(QuitLevelNow, 0x3d0);
GS_OFFSET(Field3d4, 0x3d4);
GS_OFFSET(Field3d8, 0x3d8);
GS_OFFSET(LevelSlotToLoad, 0x3dc);
GS_OFFSET(NoAutoLook, 0x3e8);
GS_OFFSET(CollDrawOn, 0x3ec);
GS_OFFSET(CollDrawOn2d, 0x3f0);
GS_OFFSET(HudOff, 0x3f4);
GS_OFFSET(NoEffects, 0x400);
GS_OFFSET(ShineLit, 0x40c);
GS_OFFSET(Fog, 0x410);
GS_OFFSET(RainStrength, 0x418);
GS_OFFSET(water_speed, 0x41c);
GS_OFFSET(water_refraction, 0x420);
GS_OFFSET(water_movement, 0x424);
GS_OFFSET(water_specular, 0x428);
GS_OFFSET(ParticleThinning, 0x42c);
GS_OFFSET(DefaultStartPos, 0x430);
GS_OFFSET(Field438, 0x438);
GS_OFFSET(Field43c, 0x43c);
GS_OFFSET(BurnoutEnabled, 0x45c);
GS_OFFSET(BurnoutThreshold, 0x460);
GS_OFFSET(BurnoutIntensity, 0x464);
GS_OFFSET(BurnoutFlare, 0x468);
GS_OFFSET(MouseLook, 0x46c);
GS_OFFSET(MotionBlurViewProj, 0x470);
GS_OFFSET(MotionBlurPreViewProj, 0x4b0);
GS_OFFSET(MouseSensitivity, 0x4f0);
GS_OFFSET(MotionBlurThreshold, 0x4f4);
GS_OFFSET(MotionBlurTimeElapsed, 0x4f8);
GS_OFFSET(DofEnabled, 0x4fc);
GS_OFFSET(DofAperture, 0x500);
GS_OFFSET(DofPlaneInFocus, 0x508);
GS_OFFSET(InvertedLookup, 0x50c);
GS_OFFSET(Field510, 0x510);
GS_OFFSET(Field514, 0x514);
GS_OFFSET(PlayerTint, 0x518);
GS_OFFSET(PlayerTintColour, 0x51c);
GS_OFFSET(ForceDayNight, 0x520);
GS_OFFSET(CameraShake, 0x524);
GS_OFFSET(IntoLevelTime, 0x528);
GS_OFFSET(BackgroundColour, 0x530);
GS_OFFSET(TintScreenOverride, 0x534);
GS_OFFSET(TintScreenNum, 0x538);
GS_OFFSET(TintStrength, 0x540);
GS_OFFSET(TintMode, 0x54c);
GS_OFFSET(AudioOff, 0x554);
GS_OFFSET(MusicOff, 0x558);
GS_OFFSET(FogColour, 0x55c);
GS_OFFSET(FogNearest, 0x560);
GS_OFFSET(FogFarthest, 0x564);
GS_OFFSET(FogNearVariance, 0x568);
GS_OFFSET(FogFarVariance, 0x56c);
GS_OFFSET(SortPrioritySky, 0x574);
GS_OFFSET(SortPriorityHorizon, 0x578);
GS_OFFSET(SortPrioritySpecular, 0x57c);
GS_OFFSET(BuildInfo, 0x588);
GS_OFFSET(CfgName, 0x10c);
GS_OFFSET(CarAvailName, 0x114);
GS_OFFSET(FakeMemCardPath, 0x11c);
GS_OFFSET(GameSetupCompleted, 0x434);
GS_OFFSET(Unlocked, 0x440);
GS_OFFSET(ATSSignals, 0x444);
GS_OFFSET(ATSMask, 0x448);
GS_OFFSET(ATSPauseMask, 0x44a);
GS_OFFSET(UVMtlMask, 0x44c);
GS_OFFSET(UVMtlPauseMask, 0x450);
GS_OFFSET(cdrom, 0x454);
GS_OFFSET(ReverseTrack, 0x458);
GS_OFFSET(CondensedCfg, 0x590);
GS_OFFSET(GameType, 0xb4);
GS_OFFSET(ScriptPrintCmd, 0x374);
GS_OFFSET(MinFCompFrames, 0x3b0);
GS_OFFSET(MaxFCompFrames, 0x3b4);
GS_OFFSET(AviOnPad1, 0x3bc);
GS_OFFSET(BigBufferFailed, 0x3e0);
GS_OFFSET(MaxFrameRate, 0x3e4);
GS_OFFSET(UseOriginalGUIScripts, 0x570);
GS_OFFSET(SkipLanguageSelect, 0x580);
GS_OFFSET(AutoGui, 0x584);
GS_OFFSET(NoDynos, 0x598);
GS_OFFSET(DrawGeoms, 0x59c);
GS_OFFSET(DrawColliders, 0x5a0);
GS_OFFSET(CreatureDbg, 0x594);
GS_OFFSET(DontUsePakFile, 0x5a4);
GS_OFFSET(OnlyUsePakFile, 0x5a8);
GS_OFFSET(CreaturePhysics, 0x5ac);
GS_OFFSET(ForcePlayerOpponent, 0x5b0);
GS_OFFSET(StringsLoaded, 0x5b4);
GS_OFFSET(RecMode, 0x5b8);
GS_OFFSET(RecIndx, 0x5bc);
GS_OFFSET(RecActive, 0x5c0);
GS_OFFSET(PadRecBufferSize, 0x5c4);
GS_OFFSET(PadRecBuffer, 0x5c8);
GS_OFFSET(AttractFadeOut, 0x5cc);
GS_OFFSET(Field5d4, 0x5d4);
GS_OFFSET(LastAnaloguePadStoreVals, 0x5d8);
GS_OFFSET(PadAnalogueIgnoreState, 0x5e8);
GS_OFFSET(CmdLineLevel, 0x670);
GS_OFFSET(CreatureDiffLevels, 0x6b0);
GS_OFFSET(CreatureDiffRemaps, 0x9b0);
GS_OFFSET(CreatureColourRemaps, 0x9f8);
GS_OFFSET(PermCreatureName, 0xa58);
GS_OFFSET(PermCreature, 0xa98);
GS_OFFSET(NumPermCreatures, 0xad8);
GS_OFFSET(LevelTime, 0xadc);
GS_OFFSET(GlobalTime, 0xae0);
GS_OFFSET(PadIdleTimer, 0xae4);
GS_OFFSET(LevelWon, 0xae8);
GS_OFFSET(difficulty, 0xaec);
GS_OFFSET(IgnoreDiffRemap, 0xaf0);
GS_OFFSET(CurrentLevelFMV, 0xaf4);
GS_OFFSET(ProductCode, 0xbcc);
typedef char gs_check_size[BH_LAYOUT32(sizeof(GameSystem) == 0xbd0) ? 1 : -1];

/* gamesys.cpp's globals and other game files' (placeholder names are DAT_<address>). */

extern GameSystem Game;

/* GlobalAllocator.cpp (0x454f60): 16-byte aligned memory from the level buffer. */
void *AllocMem16(int size);

/* The level data's fields gamesys.cpp reads (DAT_006509e8 is the level's leveldata_s, which lev.h declares; lev.h
 * includes this header, and gamesys.cpp includes lev.h): by name (docs/64bit.md 5, step 8). */
#define GS_LEV_SCENE (((leveldata_s *)DAT_006509e8)->Scene)
#define GS_LEV_TINTS ((char *)((leveldata_s *)DAT_006509e8)->TintColours)
#define GS_LEV_CUTSCENES (((leveldata_s *)DAT_006509e8)->LevelCutscenes)

/* The level editor's scene (edcontrol.h's LevelEditor::Scene), which lev.cpp sets: lev.cpp can't see LevelEditor
 * (lev.h's MemoryBuffer is not edbase.h's), so the port builds take its address from edcontrol.cpp; cl's offset
 * 0x60 under cl, where lev.cpp declares theLevelEditor. */
#ifdef __clang__
struct nugscn_s **bh_leveditor_scene(void);
#define GS_LEVED_SCENE (*bh_leveditor_scene())
#else
#define GS_LEVED_SCENE (*(NUGSCN **)((char *)&theLevelEditor + 0x60))
#endif

#endif
