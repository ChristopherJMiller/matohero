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
};

/* The player (PS2: FPSPlayer); the debug menus read a few of its fields. */
struct FPSPlayer {
    char pad_000[0x690];
    unsigned int unk690 : 2;
    unsigned int ClimbWallMode : 1;
    char pad_694[0x6e0 - 0x694];
    VuVec Pos;
    char pad_6f0[0x1178 - 0x6f0];
    float Field1178; /* set to 1.0 when the pickups are unlocked from the debug flag */
    char pad_117c[0x12a4 - 0x117c];
    /* The current Toa, by element: 0 Tahu (fire: can walk on fire), 1 Gali (water: on
     * water)...; indexes the Toa weapon levels too. */
    int Toa;
    char pad_12a8[0x12c8 - 0x12a8];
    float Health;
    char pad_12cc[0x1740 - 0x12cc];
    /* A second player position (the front end's map room doors face it). */
    float Pos1740[3];
    char pad_174c[0x17f0 - 0x174c];
    GenWeapon *Weapon[6];
    void TakeEdgeCollisionDamage();
    void PickupMask(int Id, int Flag);
    void Func_499040(int Id, int Flag);
    void ResetToMtx(struct numtx_s *Mtx);
    void SetHealth(float Health, int Flags);
};

/* The cutscene manager (cutscn.cpp): only the members the game files call. Play is
 * cutscn.cpp's Trigger (0x420290). */
struct CUTSCENE;
struct instNUGCUTSCENE_s;
struct CutSceneManager {
    CUTSCENE *Find(unsigned int Node);
    void Play(CUTSCENE *Cs, VuMtx *mtx, int forwards, int waitatend, int reset, int jump_to_end, char *audio_name, int sfxid, VuVec *sfxpos, int cut_none);
    instNUGCUTSCENE_s *FindCutSceneInst(char *name);
    char pad_000[0xa0];
    int Field0a0;
    int Field0a4;
    char pad_0a8[4];
    struct CutSceneInfo *Field0ac;
    int Func_46df70();
    int Func_420bc0(char *Name, VuMtx *Mtx, int Forwards, int WaitAtEnd, int Reset, int a, int b);
    int Func_405800();
    void FadeIn(int Immediate); /* 0x41e7b0 */
};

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
    char pad_c18[0xe70 - 0xc18];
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

/* A background load request (download.cpp). */
struct DOWNLOADINFO {
    void (*Func)(DOWNLOADINFO *Info);
    int BGAction;
    int BGParamA;
    int BGParamB;
};

/* Placeholder layouts of other game files' data the debug menus read. */
struct Unk64ce84 {
    int BGLoading();
    void BGPostRequest(int Priority, DOWNLOADINFO *Info);
    void BGPostRequest(int Priority, int Type, int ParamA, int ParamB);
    char pad_0000[0x1f88];
    int PirakaCost[7];
    char pad_1fa4[0x3d18 - 0x1fa4];
    /* The masks' character definitions (CHARDEF *at +0 of each). */
    CHARDEF **MaskDef[6];
    char pad_3d30[0x3e48 - 0x3d30];
    struct {
        int Cost;
        char pad_004[0x28];
    } ToaWeapon[6];
    char pad_3f50[0x3fa0 - 0x3f50];
    int Field3fa0;
    char pad_3fa4[0x40a4 - 0x3fa4];
    CHARDEF *BossMaskDef;
    char pad_40a8[0x40b0 - 0x40a8];
    int Field40b0;
};

struct WEAPSET {
    char pad_000[0x690];
};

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
    char pad_0c4[0x14];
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
    char pad_164[0x134];
    /* 0x298 */ int Quitting;
    /* 0x29c */ float QuittingVal;
    /* 0x2a0 */ float QuitBlackHoldTimer;
    char pad_2a4[0xcc];
    /* 0x370 */ int ScriptPrint;
    char pad_374[0x50];
    /* 0x3c4 */ int QuitFlag3c4;
    /* 0x3c8 */ int QuitFlag3c8;
    char pad_3cc[0x10];
    /* 0x3dc */ int LevelSlotToLoad;
    char pad_3e0[0x20];
    /* 0x400 */ int NoEffects;
    char pad_404[0x124];
    /* 0x528 */ int TintStrength0;
    char pad_52c[0x5c];
    /* 0x588 */ int BuildInfo;
    char pad_58c[0x2c];
    /* 0x5b8 */ int RecMode;
    /* 0x5bc */ int RecIndx;
    /* 0x5c0 */ int RecActive;
    /* 0x5c4 */ int PadRecBufferSize;
    /* 0x5c8 */ char *PadRecBuffer;
    /* 0x5cc */ float AttractFadeOut;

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
    void Process();
    void Reset();
};

/* gamesys.cpp's globals and other game files' (placeholder names are DAT_<address>). */

extern GameSystem Game;
extern DebugSupport GameDebug;

#endif
