#ifndef FRONTEND_H
#define FRONTEND_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nugscn.h"
#include "nuspecial.h"
#include "nuvport.h"
#include "nufpar.h"
#include "rtl/rtl.h"
#include "gcutscn.h"
}
#include "things.h"
#include "support.h"
#include "gamesys.h"
#include "gui/guimaker/guimaker.h"

/* game/frontend.cpp (PS2: Bionicle.ps2/frontend.cpp): the front end, the hub the game
 * starts in (title, map room, shop, unlock room, boss room, creature rooms). The PC's
 * layout is the PS2's (orig/ps2proto/stdump/types.h), vptr first. */

struct FrontEnd;
struct leveldata_s;
struct CONTEXTMOVEDATA;
struct creaturedata_s;
struct PUZZLE;
struct AIMESSAGE;
struct BaseCamera;
struct CutInfo;
struct CutSceneInfo;

/* One block of memory the front end's rooms take turns loading into. */
enum slotowner {
    SLOTOWNER_NULL = 0,
    SLOTOWNER_MAPROOM = 1,
    SLOTOWNER_UNLOCKROOM = 2,
    SLOTOWNER_CREATUREROOMA = 3,
    SLOTOWNER_CREATUREROOMB = 4,
    SLOTOWNER_CREATUREROOMC = 5,
    SLOTOWNER_PIRAKACUTSCENES = 6,
    SLOTOWNER_BOSSROOM = 7,
    SLOTOWNER_SHOP = 8,
    SLOTOWNER_FMV = 9
};

struct FENDMEMSLOT {
    slotowner CurrentOwner;
    VARIPTR BufferStart;
    VARIPTR BufferPntr;
    VARIPTR BufferEnd;
    int BlockTimer;
};

struct UNLOCKBONUSDATA {
    char *Name;
    char *DescString;
    char *StatsString;
    char *ImagePath;
    char Ability[4];
};

/* A fake target the front end's rooms give the camera (PS2: TARGETHOLDER, 0xc0: a
 * TargetInfo (0x60, fields up to 0x44 named) then its box and matrix). */
struct TARGETHOLDER {
    /* 0x00 */ float Radius;
    /* 0x04 */ float RadiusSqr;
    /* 0x08 */ float RadiusYScale;
    /* 0x0c */ float MaxTargetRange;
    /* 0x10 */ float ExtraWidth;
    /* 0x14 */ int NumSubTargets;
    /* 0x18 */ VuVec *RadiusVec;
    /* 0x1c */ VuVec *pMin;
    /* 0x20 */ VuVec *pMax;
    /* 0x24 */ unsigned int Lockable : 1;
    unsigned int Targetable : 1;
    unsigned int Vortex : 1;
    unsigned int Creature : 1;
    unsigned int Pickup : 1;
    unsigned int LegoTarget : 2;
    unsigned int LowPriority : 1;
    unsigned int HighPriority : 1;
    unsigned int AbilityTarget : 1;
    unsigned int SniperTarget : 1;
    unsigned int AbilityRed : 1;
    unsigned int AbilityBlue : 1;
    unsigned int AbilityJump : 1;
    unsigned int AbilityClimb : 1;
    unsigned int NoLineSightReq : 1;
    unsigned int LookIndirectlyAt : 1;
    unsigned int Critter : 1;
    unsigned int ForceWeaponReflect : 1;
    unsigned int ContextInterest : 1;
    unsigned int ContactDamage : 1;
    /* 0x28 */ int ContactDamageAmount;
    /* 0x2c */ VuVec *SubTargetOffsets;
    /* 0x30 */ VuMtx *Mtx;
    /* 0x34 */ VuVec *Velocity;
    /* 0x38 */ void *SubTargetFn;
    /* 0x3c */ void *DamageFn;
    /* 0x40 */ void *DamageFnDataParent;
    char pad_44[0x1c];
    /* 0x60 */ VuVec Min;
    /* 0x70 */ VuVec Max;
    /* 0x80 */ VuMtx Mtx0;
};

struct CreatureRoomStuff {
    /* 0x00 */ CONTEXTMOVEDATA *ContextArea;
    /* 0x04 */ char *BaseName;
    /* 0x08 */ int BaseType;
    /* 0x0c */ int AllLoaded;
    /* 0x10 */ int LoadingStage;
    /* 0x14 */ int Active;
    /* 0x18 */ creaturedata_s *CurrentCData[6];
    /* 0x30 */ FrontEnd *Parent;

    void BGLoad(DOWNLOADINFO *Info);
    static void BGLoadCallback(DOWNLOADINFO *Info);
    int RemoveStuff();
    void Process(gamepad_s *GamePad);
};

struct PlayGRoomStuff {
    /* 0x00 */ FrontEnd *Parent;
    /* 0x04 */ int JustPlayed;
    /* 0x08 */ int NegSoundId;
    /* 0x0c */ int CutSceneLoadingId;
    /* 0x10 */ int RequestLoadCutscene;
    /* 0x14 */ int CutSceneTriggered;
    /* 0x18 */ CutInfo PirCutInfo;
    /* 0x50 */ CutSceneInfo PircsInfo;
    /* 0x98 */ instNUGCUTSCENE *instPirCs;

    int RequestLoadCutScene(int Id);
    int Process();
    int PirCutFinished(int id);
    void BgLoadCutScene(DOWNLOADINFO *Info);
};

struct BossRoomStuff {
    /* 0x000 */ CONTEXTMOVEDATA *ContextArea;
    /* 0x004 */ int State;
    /* 0x008 */ int SelIndx;
    /* 0x00c */ RTLDATA RtlLights;
    /* 0x150 */ VuMtx BossMtx;
    /* 0x190 */ int LoadingStage;
    /* 0x194 */ int Active;
    /* 0x198 */ int BossActive;
    /* 0x19c */ creaturedata_s *CurrentCData;
    /* 0x1a0 */ creaturedata_s *RequestCData;
    /* 0x1a4 */ struct charinst_s *CharInst;
    /* 0x1a8 */ NUGSCN *DonorScene;
    /* 0x1ac */ FrontEnd *Parent;
    /* 0x1b0 */ NUGCUTLOCATOR *RotCanLoc[12];
    /* 0x1e0 */ NUGCUTLOCATOR *RotLidLoc[12];
    /* 0x210 */ NUGCUTLOCATOR *CreatLoc;
    /* 0x220 */ VuMtx CanMtx[12];
    /* 0x520 */ VuMtx LidMtx[12];
    /* 0x820 */ VuMtx CreatMtx;
    /* 0x860 */ NUGCUTLOCATOR *SelLoc[3];
    /* 0x86c */ NUHSPECIAL CanSp;
    /* 0x878 */ NUHSPECIAL LidSp;
    /* 0x884 */ instNUGCUTSCENE *CutScenes[2];
    /* 0x88c */ int SfxId[3];
    /* 0x898 */ GUIWindow *BossDescWin;
    /* 0x89c */ GUIWindow *BossInfoWin;
    /* 0x8a0 */ int SFXRotate;
    /* 0x8a4 */ int SFXOpenCanister;
    /* 0x8a8 */ GUIWindow *BossHelp[2];
    /* 0x8b0 */ int AnimVal;
    /* 0x8b4 */ float AnimTimer;
    /* 0x8b8 */ VARIPTR CharBuffPtr;
    /* 0x8bc */ int FirstLoad;

    int GetBossUnlocked(int Indx);
    int Exit();
    void SetCharInst();
    int RemoveStuff();
    int ProcessCharInst();
    int RenderCharInst();
    void Initialise(int SoftReset, FrontEnd *_Parent);
    void SwitchBoss(int dir);
    void Render();
    void LoadTempStuff(FENDMEMSLOT *Slot);
    void UpdateLoc();
    void Process(gamepad_s *GamePad);
    void BGLoad(DOWNLOADINFO *Info);
    static void BGLoadCallback(DOWNLOADINFO *Info);
    void Cleanup();
};

struct MapRoomStuff {
    /* 0x0000 */ GUIWindow *LevelSelectMenu;
    /* 0x0004 */ GUIWindow *TitleWindow;
    /* 0x0008 */ GUIWindow *NewZoneSelectWindow;
    /* 0x000c */ GUIWindow *NewLevelSelectWindowA;
    /* 0x0010 */ GUIWindow *NewLevelSelectWindowB;
    /* 0x0014 */ GUIWindow *NewLevelSelectWindowC;
    /* 0x0018 */ GUIWindow *LevelInfoWindow;
    /* 0x001c */ GUIWindow *ZoneInfoWindow;
    /* 0x0020 */ GUIWindow *LevelInfoWindowSpec;
    /* 0x0024 */ GUIWindow *LevelInfoWindowBonus;
    /* 0x0028 */ instNUGCUTSCENE *ZoneUnlockCuts[8];
    /* 0x0048 */ instNUGCUTSCENE *LevelUnlockCuts[8][4];
    /* 0x00c8 */ NUHSPECIAL LevelVortex[8][4];
    /* 0x0248 */ NUHSPECIAL VortexMasks[8][2];
    /* 0x0308 */ PUZZLE *LevelSelectPuzzles[8][4];
    /* 0x0388 */ int AboutToPlayACutScene;
    /* 0x038c */ CONTEXTMOVEDATA *ContextArea;
    /* 0x0390 */ int GotTempStuff;
    /* 0x0394 */ int ChosenZone;
    /* 0x0398 */ int ChosenLevelIndx;
    /* 0x039c */ int vortexChosen;
    /* 0x03a0 */ int LevelSelected;
    /* 0x03a4 */ int PortalOpenSfx;
    /* 0x03a8 */ BIOSPLINE *ZoneCutTriggerSpline;
    /* 0x03ac */ BIOSPLINE *LevelCutTriggerSpline[8];
    /* 0x03cc */ BIOSPLINE *BigBadTrigger;
    /* 0x03d0 */ BIOSPLINE *NoZoneSelectSpline;
    /* 0x03d4 */ BIOSPLINE *ZoneSelectSpline[8];
    /* 0x03f4 */ BIOSPLINE *LevelSelectSpline[8][4];
    /* 0x0474 */ BIOSPLINE *ZoneWindowOn;
    /* 0x0478 */ BIOSPLINE *ZoneDirections[6];
    /* 0x0490 */ VuMtx BaseDoorDrawMtx[8][4];
    /* 0x0c90 */ VuMtx BaseVortexDrawMtx[8][4];
    /* 0x1490 */ NUHSPECIAL NewDoors[8][4];
    /* 0x1610 */ int Selected[8];
    /* 0x1630 */ int DoorIndx;
    /* 0x1634 */ int Active;
    /* 0x1638 */ int MapRoomInfoOn;
    /* 0x163c */ NUMTL *DoorMtl[8][4];
    /* 0x16bc */ NUGSCN *DonorScene;
    /* 0x16c0 */ FrontEnd *Parent;
    char pad_16c4[0xc]; /* the PS2 pads the struct to 16 bytes */

    void LoadTempStuff(FENDMEMSLOT *Slot);
    int Enter();
    int Exit();
    void Initialise(int SoftReset, FrontEnd *_Parent, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void Render();
    void Process(gamepad_s *GamePad);
    static void BGLoadCallback(DOWNLOADINFO *Info);
};

struct ButtonWall {
    /* 0x000 */ VuMtx Centre;
    /* 0x040 */ char SubInfoText[2][32];
    /* 0x080 */ char *BgLoadFile;
    /* 0x084 */ char *RequestBgLoadFile;
    /* 0x088 */ float *ButtonScale;
    /* 0x08c */ NUHSPECIAL *Button;
    /* 0x090 */ NUHSPECIAL LockedButton[5];
    char pad_0cc[4];
    /* 0x0d0 */ TARGETHOLDER TargetH;
    /* 0x190 */ RTLDATA RtlLights;
    /* 0x2d4 */ int CursorX;
    /* 0x2d8 */ int CursorY;
    /* 0x2dc */ int Width;
    /* 0x2e0 */ int Height;
    /* 0x2e4 */ int Indx;
    /* 0x2e8 */ int BgReqMade;
    /* 0x2ec */ float CamDist;
    /* 0x2f0 */ NUGSCN *DonorScene;
    /* 0x2f4 */ GUIWindow *SubInfoWindow;
    /* 0x2f8 */ GUIWindow *MainInfoWindow;
    /* 0x2fc */ NUVIEWPORT2 ViewPort;
    /* 0x33c */ BaseCamera *Cam;
    /* 0x340 */ NUMTL *CurrentScreenMtl;
    /* 0x344 */ int CurrentScreenTexId;
    /* 0x348 */ creaturedata_s *CurrentCData;
    /* 0x34c */ creaturedata_s *RequestCData;
    /* 0x350 */ struct charinst_s *CharInst;
    /* 0x354 */ short TurnAngY;
    /* 0x356 */ short TurnStage;
    /* 0x358 */ float TurnTimer;
    /* 0x35c */ int LoadingStage;

    void Init(char *MainWindowName, char *SubWindowName, int _Width, int _Height, int _Indx, float _CamDist, NUHSPECIAL *_CentreObj, CONTEXTMOVEDATA *ContextArea, int BackupAngY, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void Load(FENDMEMSLOT *Slot, char *Base, char *FileName);
    void RenderPipWindow();
    void LoadCurrentScreen(VARIPTR *Start, VARIPTR *End);
    void SetCharInst();
    void DumpCurrentScreen();
    int DumpCurrentModel();
    void LoadCurrentModel(VARIPTR *Start, VARIPTR *End);
    int RemoveStuff();
    void InitTargetHolder();
    void Render();
    void BGLoad(DOWNLOADINFO *Info);
    static void BGLoadImageCallback(DOWNLOADINFO *Info);
    static void BGLoadModelCallback(DOWNLOADINFO *Info);
    void Process(int Active, int Current, gamepad_s *GamePad, int &MenuDepth, CONTEXTMOVEDATA *ContextArea);
    void ProcessLinkUpWindow(float X, float Y, float Width, float Height);
    __forceinline int Cleanup(int Force);
    ~ButtonWall();
};

struct UnlockRoomStuff {
    /* 0x000 */ CONTEXTMOVEDATA *ContextArea;
    /* 0x004 */ int Active;
    /* 0x008 */ int LoadingStage;
    /* 0x00c */ int BaseLoaded;
    /* 0x010 */ int MenuDepth;
    /* 0x014 */ int MenuIndx;
    /* 0x018 */ char pad_018[8];
    /* 0x020 */ ButtonWall CharWall;
    /* 0x380 */ ButtonWall MaskWall;
    /* 0x6e0 */ ButtonWall AchievementsWall;
    /* 0xa40 */ VARIPTR CurrentScreenStart;
    /* 0xa44 */ VARIPTR CurrentScreenPntr;
    /* 0xa48 */ VARIPTR CurrentScreenEnd;
    /* 0xa4c */ FrontEnd *Parent;

    char *GetCurrentSubInfo(int Line);
    char *GetCurrentSubStr(int entry);
    int GetCurrentInt(int id, int offset);
    NUMTL *GetCurrentSubImg();
    void LoadTempStuff(FENDMEMSLOT *Slot);
    int Exit();
    void Initialise(int SoftReset, FrontEnd *_Parent, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void Cleanup();
    static void BGLoadCallback(DOWNLOADINFO *Info);
    void Process(gamepad_s *GamePad);
    ~UnlockRoomStuff();
};

/* A shop upgrade's price and text (PS2: TOAUPGRADEINFO, TOACFG: the shop.cfg's tables). */
struct TOAUPGRADEINFO {
    char level;
    int stringID;
    union {
        float damage;
        int activate;
    };
    int Price;
};

struct TOACFG {
    TOAUPGRADEINFO Weapon[11];
    TOAUPGRADEINFO Ability[11];
    TOAUPGRADEINFO Armour[11];
};

struct HintBox {
    unsigned int TitleId;
    unsigned int DescId;
    unsigned int Lego;
    unsigned char bought : 1;
    unsigned char piraka : 1;
    unsigned char pad : 6;
};

/* The shop (PS2: CShopRoom). The PC's layout is the PS2's, fields from 0x354 included. */
struct CShopRoom {
    /* 0x000 */ int CamerasCreated;
    /* 0x004 */ int ConfirmValue;
    /* 0x008 */ FrontEnd *Parent;
    char pad_00c[4];
    /* 0x010 */ VuMtx ShopMtx;
    /* 0x050 */ instNUGCUTSCENE *TopShelfCut;
    /* 0x054 */ instNUGCUTSCENE *MidShelfCut;
    /* 0x058 */ instNUGCUTSCENE *BotShelfCut;
    /* 0x05c */ char ShelfPlay[3];
    char pad_05f[1];
    /* 0x060 */ NUHSPECIAL HintIcon;
    /* 0x06c */ NUHSPECIAL CheatIcon;
    /* 0x078 */ NUHSPECIAL SoldIcon;
    /* 0x084 */ NUHSPECIAL MaskIcon[6];
    /* 0x0cc */ NUHSPECIAL cursor;
    /* 0x0d8 */ NUHSPECIAL ClipFrame;
    /* 0x0e4 */ int TopLoc[9];
    /* 0x108 */ int MidLoc[9];
    /* 0x12c */ int BotLoc[9];
    /* 0x150 */ NUMTX CursMtx;
    /* 0x190 */ struct charinst_s *ToaBody;
    /* 0x194 */ struct charinst_s *ToaWeapon;
    /* 0x198 */ char CurAnim;
    char pad_199[3];
    /* 0x19c */ int ConfirmPrice;
    /* 0x1a0 */ TARGETHOLDER TargetH;
    /* 0x260 */ VuMtx Centre;
    /* 0x2a0 */ int FixItVal[3];
    /* 0x2ac */ int ToaUpgradeRotate;
    /* 0x2b0 */ CONTEXTMOVEDATA *ContextArea;
    /* 0x2b4 */ int UnlockedID[3];
    /* 0x2c0 */ int NumUnlocks;
    /* 0x2c4 */ float toadist;
    /* 0x2c8 */ GUIWindow *HintWindow;
    /* 0x2cc */ GUIWindow *BHintWindow;
    /* 0x2d0 */ GUIWindow *UpgradeWindow;
    /* 0x2d4 */ GUIWindow *ShelfName;
    /* 0x2d8 */ GUIWindow *Confirm;
    /* 0x2dc */ GUIWindow *Debt;
    /* 0x2e0 */ GUIWindow *XContinue;
    /* 0x2e4 */ GUIWindow *DebtUpgrade;
    /* 0x2e8 */ GUIWindow *EnterShop;
    /* 0x2ec */ GUIWindow *Tint;
    /* 0x2f0 */ GUIWindow *Unlocked;
    /* 0x2f4 */ GUIWindow *LegoCount;
    /* 0x2f8 */ GUIWindow *UpgradeConfirm;
    /* 0x2fc */ GUIWindow *ExitPrompt;
    /* 0x300 */ GUIWindow *ShopHelp;
    /* 0x304 */ GUIWindow *UpgradeConfirmWeapon;
    /* 0x308 */ GUIWindow *UpgradeConfirmAbility;
    /* 0x30c */ GUIWindow *UpgradeConfirmHealth;
    /* 0x310 */ NUGSCN *ShopScene;
    /* 0x314 */ NUVIEWPORT2 ViewPort;
    /* 0x354 */ BaseCamera *Cam;
    /* 0x358 */ short TurnAngY;
    /* 0x35a */ short TurnStage;
    /* 0x35c */ float TurnTimer;
    /* 0x360 */ float FixTimer;
    /* 0x364 */ int UserDir[3];
    /* 0x370 */ float rowSpeed[3];
    /* 0x37c */ int PendingSelection[3];
    /* 0x388 */ int CurSelection[3];
    /* 0x394 */ int curRow;
    /* 0x398 */ unsigned char bActive : 1;
    unsigned char bAutosave : 1;
    unsigned char bUnlockChecked : 1;
    unsigned char bit3 : 1; /* the buy prompt is up (PS2 name unknown) */
    char pad_399[1];
    /* 0x39a */ char UpgradeAttrib; /* the PC's fields from here on are the PS2's, +1 up to 0x39c */
    /* 0x39b */ unsigned char HintStateContext;
    /* 0x39c */ char ShopState;
    char pad_39d[3];
    /* 0x3a0 */ int LoopedCutscenes;
    /* 0x3a4 */ float dscroll;
    /* 0x3a8 */ int BuyHintSFX;
    /* 0x3ac */ int ConveyorSFX;
    /* 0x3b0 */ int BuyCheatSFX;
    /* 0x3b4 */ int NonBuySFX;
    /* 0x3b8 */ int UpgradeSFX;
    /* 0x3bc */ int CompleteSFX;

    static HintBox BoxText[64];
    static HintBox CheatText[64];
    static TOACFG *Toa;
    static TOACFG *curToa;

    int GetAttribPrice(int attrib);
    int GetToaLevel(int attrib);
    void ProcessLinkUpWindow(float X, float Y, float Width, float Height);
    int GetHintTextTitle();
    int GetAttribName();
    int GetUnlockMessage();
    int GetWeaponName();
    int GetHintTextDesc();
    int GetHintTextCost();
    /* Whether the selected hint is the Piraka beach one. Inlined in GUI_GetBoughtCheatText (the PS2 lists
     * a `CShopRoom *this` local there; the original tests the bit as an int, 0x45f566-0x45f576); the name
     * is ours. */
    int IsPirakaHint() {
        if (curRow == 1) {
            return CheatText[CurSelection[1]].piraka;
        }
        return 0;
    }
    int GetUpgradeAttrib();
    int GetCurSelectedToa();
    int FindActiveUpgrade();
    int GetToaName();
    void Initialise(int SoftReset, FrontEnd *_Parent);
    void InitTargetHolder();
    int Exit();
    void ExitLevel();
    void Process(gamepad_s *GamePad);
    void ProcessUpgrades(gamepad_s *GamePad);
    void Render();
    void RenderPipWindow();
    void UpgradeToa(int attrib);
    void Buy(bool yesno);
    bool CanBuy();
    bool CheckForUnlock(char frontendcheck);
    void ProcessShelfMove(struct gamepad_s *GamePad);
    void InitUpgradeWindow();
    void CleanUpgradeWindow();
    void ChangeState(char state);
    int UpdateShopContext();
    static int NumItems[3];
    int IsShopComplete();
    CShopRoom();
    ~CShopRoom();

    /* shop.cfg: the tables and what they call. */
    static NUFPCOMJMP shop_cfg[7];
    static NUFPCOMJMP shop_hint[4];
    static NUFPCOMJMP shop_cheat[6];
    static NUFPCOMJMP shop_weapon[3];
    static NUFPCOMJMP shop_health[3];
    static NUFPCOMJMP shop_ability[3];
    static void ReadShopCFG();
    static void End(NUFPAR *fp);
    static void ShopEnd(NUFPAR *fp);
    static void SetHint(NUFPAR *fp);
    static void SetHPrice(NUFPAR *fp);
    static void SetHDesc(NUFPAR *fp);
    static void HEnd(NUFPAR *fp);
    static void SetCheat(NUFPAR *fp);
    static void SetPiraka(NUFPAR *fp);
    static void SetCPrice(NUFPAR *fp);
    static void SetCAction(NUFPAR *fp);
    static void SetCDesc(NUFPAR *fp);
    static void CEnd(NUFPAR *fp);
    static void SetWeapon(NUFPAR *fp);
    static void SetWLevel(NUFPAR *fp);
    static void SetHealth(NUFPAR *fp);
    static void SetHLevel(NUFPAR *fp);
    static void SetAbility(NUFPAR *fp);
    static void SetALevel(NUFPAR *fp);
};

/* One zone of the front end's hub: the splines that enter and leave a room, and what to
 * do on each (PS2: FrontEndZoneSpline). */
struct FrontEndZoneSpline {
    char *SplineEnterName;
    char *SplineExitName;
    BIOSPLINE *Enter;
    BIOSPLINE *Exit;
    int (*OnEnter)();
    int (*OnExit)();
    int Inside;
};
extern FrontEndZoneSpline FrontEndSplines[9];

// VTABLE: BIONICLE 0x5caed0
struct FrontEnd : Thing {
    /* 0x0008 */ int MainHub;
    /* 0x000c */ char pad_00c[4];
    /* 0x0010 */ CShopRoom ShopRoom;
    /* 0x03d0 */ MapRoomStuff MapRoom;
    /* 0x1aa0 */ UnlockRoomStuff UnlockRoom;
    /* 0x24f0 */ BossRoomStuff BossRoom;
    /* 0x2db0 */ CreatureRoomStuff CreatureRoom[3];
    /* 0x2e4c */ PlayGRoomStuff PlayGround;
    /* 0x2ee8 */ unsigned int UnlockedPiraka : 1;
    unsigned int UnlockedTrophy : 1;
    unsigned int UnlockedCreature : 1;
    /* 0x2eec */ BIOSPLINE *ChangeArea;
    /* 0x2ef0 */ GUIWindow *LockedWindow;
    /* 0x2ef4 */ BIOSPLINE *BonusAreaLock[4];
    /* 0x2f04 */ NUHSPECIAL AllObj[4];
    /* 0x2f34 */ FENDMEMSLOT *MemSlots;
    /* 0x2f38 */ int NumMemSlots;
    /* 0x2f3c */ int NumZones;
    /* 0x2f40 */ int InsideZone : 1;
    /* 0x2f44 */ int ZoneMusic[8];
    /* 0x2f64 */ int TitleMusic;
    /* 0x2f68 */ int ChangingLevel;
    /* 0x2f6c */ int NewSessionStart;
    /* 0x2f70 */ int IgnoreZonesCounter;
    /* 0x2f74 */ int NumLevelToLoadFromLevelSet;
    /* 0x2f78 */ char MenuName[64];
    /* 0x2fb8 */ int nActiveFrontEndZoneSpline;
    /* 0x2fbc */ float CamDist;
    /* 0x2fc0 */ int ForceCamera;
    char pad_2fc4[0xc];
    /* 0x2fd0 */ VuMtx ForceCameraMtx;
    /* 0x3010 */ int FlushedPending;
    /* 0x3014 */ float NightTime;
    /* 0x3018 */ int OnBeach;
    /* 0x301c */ UNLOCKBONUSDATA UnlockableCharData[36];
    /* 0x32ec */ UNLOCKBONUSDATA UnlockableMaskData[100];
    /* 0x3abc */ UNLOCKBONUSDATA UnlockableAchieveData[64];
    /* 0x3fbc */ AIMESSAGE *m_AITurnOnMsg[4][6];
    /* 0x401c */ AIMESSAGE *m_BeachOnMsg;
    /* 0x4020 */ GUIWindow *RoomDescWin;
    /* 0x4024 */ char RoomDescStr[24];
    /* 0x403c */ NUANG CamRotate;
    /* 0x4040 */ int NavHelp[3];
    /* 0x404c */ int SelCreatSet;
    /* 0x4050 */ GUIWindow *CreatNameWin;
    /* 0x4054 */ GUIWindow *HudWin;
    char pad_4058[8];

    static void operator delete(void *mem) {
    }
    static void operator delete(void *mem, int clear) {
    }
    FrontEnd(leveldata_s *LevData, int Param, VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~FrontEnd();
    void InitAI();
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    void ProcessZones();
    void ExitAllZones();
    void InitZones(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void Process(gamepad_s *GamePad, NUPAD **Pad);
    void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    void Render(int Flags);
    void Reset();
    void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    void ExitLevel(leveldata_s *Lev, int Completed);
    void InitSlots(VARIPTR *Buffer, VARIPTR *BufferEnd);
    __forceinline void InitSlot(FENDMEMSLOT *Slot, float SizeK, VARIPTR *Buffer, VARIPTR *BufferEnd);
};

/* cl's offsets of the unlock tables, which the configuration's unlock commands fill (lev.cpp's xUnlockBonus,
 * xUnlockMask, xUnlockAchieve), and their 20-byte records. */
typedef char chk_UnlockBonusData_Size[BH_LAYOUT32(sizeof(UNLOCKBONUSDATA) == 20) ? 1 : -1];
typedef char chk_UnlockBonusData_Ability[BH_LAYOUT32((int)&((UNLOCKBONUSDATA *)0)->Ability == 0x10) ? 1 : -1];
typedef char chk_FrontEnd_AllObj[BH_LAYOUT32((int)&((FrontEnd *)0)->AllObj == 0x2f04) ? 1 : -1];
typedef char chk_FrontEnd_UnlockChar[BH_LAYOUT32((int)&((FrontEnd *)0)->UnlockableCharData == 0x301c) ? 1 : -1];
typedef char chk_FrontEnd_UnlockMask[BH_LAYOUT32((int)&((FrontEnd *)0)->UnlockableMaskData == 0x32ec) ? 1 : -1];
typedef char chk_FrontEnd_UnlockAchieve[BH_LAYOUT32((int)&((FrontEnd *)0)->UnlockableAchieveData == 0x3abc) ? 1 : -1];
/* the character wall's current character (gamesys.cpp's CHARWALL) and the map room's cutscene flag (levelmgr.cpp) */
typedef char chk_FrontEnd_CharWallCData[BH_LAYOUT32((int)&((FrontEnd *)0)->UnlockRoom.CharWall.CurrentCData == 0x1e08) ? 1 : -1];
typedef char chk_FrontEnd_AboutToPlay[BH_LAYOUT32((int)&((FrontEnd *)0)->MapRoom.AboutToPlayACutScene == 0x758) ? 1 : -1];
typedef char chk_FrontEnd_ChangingLevel[BH_LAYOUT32((int)&((FrontEnd *)0)->ChangingLevel == 0x2f68) ? 1 : -1];

#endif
