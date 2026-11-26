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

/* The player's weapon (only what the debug menus touch). */
struct GenWeapon {
    void Reset();
    void InitWeapon(weapattrib_s *Attrib);
    int Attack(int TriggerPressed, int CanIFire);
    void Process(int Current);
    void FlushPoiTrackingEffects();
    static void FixUpAnims(CHARDEF *cd);
};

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
    char pad_0d8[0x268 - 0xd8];
    signed char GoldCanisterMask[50][4]; /* per level: the 4 canisters' unlock ids (Y * 10 + X), -1 if none (Profile) */
    char pad_330[0x4c0 - 0x330];
    LEVELSET LevelSet[30];
    int UnlockCharId[50];
    int UnlockBonusId[50];
    int CompletionId[50];
    char pad_8f8[0xa88 - 0x8f8];
    int AllMem[50];
    int BonusStage[50];
    int RulesType[50]; /* how the level is ranked (PS2: RulesType; CalcRanking) */
    char pad_ce0[0xe70 - 0xce0];
    int Status[50];
    int LevelType[50];
    int pad_1000[50];
    int LevelSetSlot[50];
};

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
};

#include "download.h"

struct DebugSupport {
    void Initialise(VARIPTR *Pntr, VARIPTR End);
    void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    void Draw();
    void Reset();
};

/* The memory watch tree (the debug menu's memory use per area). */
struct memwatch_s {
    char *Name;
    int MemUsed;
    unsigned int Start;
    unsigned int Stop;
    int Permanant;
    memwatch_s *Next;
    memwatch_s *Child;
    memwatch_s *Parent;
};

typedef memwatch_s MEMWATCH;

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
    char pad_094[0x8];
    /* 0x09c */ VARIPTR LoadingScreenBufferStart;
    /* 0x0a0 */ VARIPTR LoadingScreenBufferPntr;
    /* 0x0a4 */ VARIPTR LoadingScreenBufferEnd;
    /* 0x0a8 */ VARIPTR LoadingMasksStart;
    /* 0x0ac */ VARIPTR LoadingMasksPntr;
    /* 0x0b0 */ VARIPTR LoadingMasksEnd;
    char pad_0b4[0x4];
    /* 0x0b8 */ int SoftReset;
    /* 0x0bc */ int HardwareCheckState;
    /* 0x0c0 */ int BlockXButtonTillReleased;
    /* 0x0c4 */ int IsInteractive;
    /* 0x0c8 */ int InOptionsMenu;
    char pad_0cc[0xc];
    /* 0x0d8 */ int InsidePreLoop;
    /* 0x0dc */ int ReturnToNewGameMainMenu;
    /* 0x0e0 */ int WasFromNewGameMainMenu;
    /* 0x0e4 */ MEMWATCH *MemoryWatchCurrent;
    /* 0x0e8 */ MEMWATCH *MemoryWatchFirst;
    /* 0x0ec */ int MemWatchMemPermanent;
    /* 0x0f0 */ int NumPortalRooms;
    /* 0x0f4 */ char *PortalRoomList;
    char pad_0f8[0x4];
    /* 0x0fc */ float AttractTimer;
    /* 0x100 */ int NoMemCardCheckRequired;
    /* 0x104 */ int DemoPan;
    char pad_108[0x8];
    /* 0x110 */ char *LevelName;
    char pad_114[0xc];
    /* 0x120 */ char *GenFlags;
    char pad_124[0x3c];
    /* 0x160 */ int ReserveMemSize;
    char pad_164[0x40];
    /* 0x1a4 */ int LevelMaskIds[4]; /* the level's four gold canisters' bonus unlock ids (Y * 10 + X) */
    char pad_1b4[0xe4];
    /* 0x298 */ int Quitting;
    /* 0x29c */ float QuittingVal;
    /* 0x2a0 */ float QuitBlackHoldTimer;
    char pad_2a4[0xcc];
    /* 0x370 */ int ScriptPrint;
    char pad_374[0x4c];
    /* 0x3c0 */ int Field3c0; /* PS2 WaitForGame? (the keyboard UI override and pause gate) */
    /* 0x3c4 */ int QuitFlag3c4;
    /* 0x3c8 */ int QuitFlag3c8;
    char pad_3cc[0x10];
    /* 0x3dc */ int LevelSlotToLoad;
    char pad_3e0[0x20];
    /* 0x400 */ int NoEffects;
    char pad_404[0x34];
    /* 0x438 */ int Field438; /* a nonzero value ignores the pad (a modal screen) */
    /* 0x43c */ int Field43c; /* the pause menu is allowed while nonzero */
    char pad_440[0x524 - 0x440];
    /* 0x524 */ float CameraShake; /* PS2 0x508; the largest shake this frame */
    /* 0x528 */ int TintStrength0;
    char pad_52c[0x5c];
    /* 0x588 */ int BuildInfo;
    char pad_58c[0x24];
    /* 0x5b0 */ int ForcePlayerOpponent; /* PS2 0x594 */
    char pad_5b4[0x4];
    /* 0x5b8 */ int RecMode;
    /* 0x5bc */ int RecIndx;
    /* 0x5c0 */ int RecActive;
    /* 0x5c4 */ int PadRecBufferSize;
    /* 0x5c8 */ char *PadRecBuffer;
    /* 0x5cc */ float AttractFadeOut;
    char pad_5d0[0xae4 - 0x5d0];
    /* 0xae4 */ float PadIdleTimer; /* seconds the pad has gone without input (ProcessInputs) */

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
    void LoadLoadingScreen(char **FileName, NUMTL **p_Mtl, int *TexIds, int NumFiles, int a5,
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
    void RemoveDependancies(int DepType, int Id);
    void SetupRoomVisList(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void GetParamInfo(int id, char **name, float **ptr);
    void AddAnalogueStickToDpad(NUPAD *Pad, unsigned int *paddata, unsigned int *paddata_db);
    MEMWATCH *NextFreeMemWatch(char *Name);
    void MemWatchResetToPermMem();
    void MemWatchStart(char *Name);
    void MemWatchStop();
    void LoadLoadingScreen1(char *FileName, int a5, VARIPTR *Pntr, int Size);
    void LoadLoadingMasks(int a5, VARIPTR *Pntr, int Size);
    void RemoveTempOnly();
    void AddOnceOnly(VARIPTR *Pntr, VARIPTR *End);
    void AddLevelOnly(VARIPTR *Pntr, VARIPTR *End);
    GameSystem();
    void MonitorHardwareTRC(NUPAD *JPad);
    void InterpretPad(gamepad_s *GamePad, NUPAD **Pad, int *NumInputs);
    void Process();
    void Reset();
};

/* gamesys.cpp's globals and other game files' (placeholder names are DAT_<address>). */

extern GameSystem Game;
extern DebugSupport GameDebug;

#endif
