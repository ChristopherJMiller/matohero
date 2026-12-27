#ifndef LEVELMGR_H
#define LEVELMGR_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nugscn.h"
#include "nuspecial.h"
#include "numtl.h"
}
#include "DynoSDK/VuVec.h"
#include "support.h"
#include "shootable.h"
#include "things.h"

/* game/levelmgr.cpp: the level manager (PS2: Bionicle.ps2/levelmgr.cpp). Names and layouts
 * are the PS2 prototype's (orig/ps2proto/stdump/types.h). The PC's offsets are the PS2's up
 * to GuiOffSplines (0x994), then 0x10 lower from FinalBossPositions on (the PS2 pads
 * LevelProgress to 16 bytes before it); the object is 0x2200 bytes. */

class GUIWindow;
class GUIMaker;
struct SHOOTABLE;
struct SHOOTABLEINIT;
struct TargetInfo;
struct AIMESSAGE;
struct instNUGCUTSCENE_s;
struct PUZZLE;
struct PUZZLESEGMENT;
struct CONTEXTMOVEINIT;
struct FORCEFIELDINIT;
struct burnset_s;
struct COLLSPLINE;
struct ABILITYINIT;
struct CONTEXTCAMERAINIT;

/* The day and night tint materials and lights (PS2: DayNightStuff; 0xb8 bytes). */
struct DayNightStuff {
    NUMTL *tint_mtl[4];
    float Alpha[10];
    float BurnoutLevel;
    int NumObj[10];
    NUHSPECIAL *Obj[10];
    float Transition;
    float DayToNightTime;
    int State;
    float StateTimers[8];

    void Init(VARIPTR *Buffer, VARIPTR *BufferEnd);
    int IsNightTime();
    void FindSplines(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void RenderTints(); /* src/stubs/0x46f210.cpp */
    void Render();
    void CheckSplines();
    void Process();
};

/* The ambient sounds (PS2: AmbSfxMgr). */
struct AmbSfxMgr {
    short m_NumSoundsUsed;
    int m_iSounds[10];
    int Disable;

    void Init(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindSplines(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void Display();
    void CheckSplines();
    void DetachSound(int soundId);
    void ProcessEvenWhenPaused();
    void Process();
};
typedef char levelmgr_check_AmbSfxMgr[sizeof(AmbSfxMgr) == 0x30 ? 1 : -1];

struct ABILITYTRIGGER {
    VuMtx Mtx;
    VuMtx TargetMtx;
    BIOSPLINE *Bounds;
    int Type;
    SHOOTABLE *HiddenByShootable;
    PUZZLE *HiddenByPuzzle;
    BIOSPLINE *ClimbStrafeSpline[2];
    ABILITYINIT *Init;
    TargetInfo *Target;
    char *Name;
    unsigned char Triggered : 1;
    unsigned char Unused : 7;
};

struct LEVELPROGRESSDATA {
    BIOSPLINE **Splines;
    int NumSplines;
    int TotalNumPoints;
    BIOSPLINE **Exclusions;
    int NumExclusions;
};

struct CHECKPOINTDATA {
    VuMtx Mtx;
    BIOSPLINE *Bounds;
    int DefaultMask;
    int InitialMasks;
    instNUGCUTSCENE_s *CutPan;
};

struct CONTEXTMOVEDATA {
    char *Name;
    BIOSPLINE *Bounds;
    BIOSPLINE *FrontSpline;
    BIOSPLINE *BackSpline;
    BIOSPLINE *PointSpline;
    BIOSPLINE *InterestSpline;
    BIOSPLINE *CentreSpline;
    BIOSPLINE *TargetSpline;
    COLLSPLINE *EdgeSpline;
    AIMESSAGE *SetMessage;
    AIMESSAGE *WaitStartMessage;
    AIMESSAGE *WaitEndMessage;
    int NumTargets;
    void *TargetHolder;
    SHOOTABLE *TargetShootable;
    int ForcedInterestPoint;
    int ForcedExit;
    int Backoff;
    int Active;
    int InitialActive;
    int Type;
    int DisableTargets;
    float ConditionsMetTimer;
    CONTEXTMOVEINIT *Init;
};

struct CHARDEFDOWNLOADDATA {
    char *Name;
    BIOSPLINE *Bounds;
    int DownloadId;
};

struct CONTEXTCAMERADATA {
    char *Name;
    BIOSPLINE *Bounds;
    BIOSPLINE *Spline;
    int Type;
    CONTEXTCAMERAINIT *Init;
};

struct LEVACTION {
    char *Name;
    BIOSPLINE *Bounds;
    int Action;
    PUZZLE *Puzzle;
};

struct POINTOFINTEREST {
    VuVec Pos;
    unsigned short Active : 1;
    unsigned short Visible : 1;
    unsigned short NoRayCast : 1;
    unsigned short IgnoreHeightExtraCheck : 1;
    char RoomId;
    char Pad;
    char *Name;
    BIOSPLINE *AreaBounds;
    int P0;
};

struct FACEON3D {
    NUHSPECIAL Gfx;
    short Data;
    char Type;
    char RoomId;
};

struct FORCEFIELD {
    FORCEFIELDINIT *Init;
    NUHSPECIAL DrawObj;
};

struct FOOTPRINT {
    float lifeSpan;
    int type;
    NUMTX mtx;
    int active : 1;
};

struct shootablelist_s {
    SHOOTABLE **Shootables;
    int Size;
};

struct guiOffSpline_s {
    BIOSPLINE **Splines;
    int NumSplines;
    GUIWindow *GUIOffWindow;
    char Name[24];
    unsigned int PrevState : 1;
    unsigned int Inside : 1;
    unsigned int WasInside : 1;
};

/* The critical progress tasks (PS2: GameProgressList, a CSListHeader<GameProgress>). */
struct GameProgress {
    GameProgress *next;
    GameProgress *prev;
    void *Task;
    short Type;
    short Order;
};
struct GameProgressList {
    GameProgress *head;
    GameProgress *tail;
    int m_count;

    /* Inline in LevelManager's constructor (the original's `this != NULL` test stays). */
    GameProgressList() {
        if (this != NULL) {
            head = NULL;
            tail = NULL;
            m_count = 0;
        }
    }
    void Clear();
    void InsertBefore(GameProgress *link, GameProgress *at);
};

struct Geom;

// VTABLE: BIONICLE 0x5d3a90
struct LevelManager : Thing {
    virtual ~LevelManager();
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Param);
    virtual void Reset();

    void *rtl;
    burnset_s *burnset;
    int rtldirhandle;
    NUVEC *rtldir;
    NUHSPECIAL special_object_handle[32];
    int special_object_count;
    NUHSPECIAL skyObj[30];
    int numSkyObj;
    int numSkyEd;
    int numSkyScale;
    DayNightStuff DayNight;
    AmbSfxMgr AmbSfx;
    int AbilityParticleId[7];
    int pickup_rotation;
    NUVEC pickup_scale;
    float pickup_bob;
    float vortex_pulsate;
    float fast_pulsate;
    float lego_anim_rotate;
    float anim_rotate;
    float anim_rotate2;
    float anim_reticle;
    int ConstrStartSFX;
    int ConstrLoopSFX;
    int ConstrInterruptSFX;
    int ConstrDestructSFX;
    int HubUnlockSfx;
    int m_NewHaloOn[11];
    float m_NewHaloAlpha[11];
    float m_NewHaloScaleX[11];
    float m_NewHaloScaleY[11];
    NUHSPECIAL m_NewHaloObj[11][2];
    VuMtx m_NewHaloMtx[11];
    NUHSPECIAL m_HaloLightObj;
    int m_RequestCheckPointWindow;
    AIMESSAGE *m_LevelCompleteMsg;
    AIMESSAGE *m_GoldModeOffMsg;
    AIMESSAGE *m_BossKilledMsg;
    int NumAbilityTriggers;
    ABILITYTRIGGER *AbilityTrigger;
    int NumAbilityExitSplines;
    BIOSPLINE **AbilityExitSpline;
    VuVec *AbilityHelpPoints[6];
    int NumAbilityHelpPoints[6];
    int NumContextMove;
    CONTEXTMOVEDATA *ContextMoveData;
    CONTEXTMOVEDATA *CurrentContextMoveArea;
    float CurrentContextMoveAreaFullyEntered;
    int CurrentContextMoveAreaId;
    int NextCheckContextMoveAreaId;
    int NumContextCamera;
    CONTEXTCAMERADATA *ContextCameraData;
    CONTEXTCAMERADATA *CurrentContextCameraArea;
    int CurrentContextCameraAreaId;
    int NextCheckContextCameraAreaId;
    int ContextMovementDisabled;
    int NumActions;
    LEVACTION *Actions;
    float DebugEdgeCollisionSplineTimer;
    COLLSPLINE *DebugEdgeCollisionSpline;
    COLLSPLINE **EdgeCollisionSpline;
    int NumEdgeCollisionSplines;
    COLLSPLINE **ClimbEdgeCollisionSpline;
    int NumClimbEdgeCollisionSplines;
    BIOSPLINE **NoRadarSplines;
    int NumNoRadarSplines;
    GUIWindow *NoRadarWindow;
    unsigned char NoRadarSplinesPrevState : 1;
    unsigned char NoRadarSplinesInside : 1;
    unsigned char NoRadarSplinesWasInside : 1;
    unsigned char TriggerGrowable : 1;
    unsigned char Pad : 4;
    float LevelCompleteSafetyTimer;
    float CutscenePendingSafetyTimer;
    guiOffSpline_s GuiOffSplines[3];
    LEVELPROGRESSDATA LevelProgress;
    VuMtx FinalBossPositions[2];
    int FinalBossPositionsActive;
    int NumCheckpoints;
    CHECKPOINTDATA *CheckpointData;
    CHECKPOINTDATA *CurrentCheckpointArea;
    int BestCheckpointAreaId;
    int CurrentCheckpointAreaId;
    int NextCheckCheckpointAreaId;
    int NumSafeExclusions;
    BIOSPLINE **SafeExclusions;
    int NumCharDefAreas;
    CHARDEFDOWNLOADDATA *CharDefAreaData;
    CHARDEFDOWNLOADDATA *CurrentCharDefArea;
    int CurrentCharDefAreaId;
    int NextCheckCharDefAreaId;
    BIOSPLINE *LevelCompleteBounds;
    BIOSPLINE **AutoPickupBounds;
    int AutoPickupCount;
    AIMESSAGE *AutoPickupMessage;
    POINTOFINTEREST *PointOfInterest;
    int NumPointsOfInterest;
    int NextPointOfInterestVisCheck;
    unsigned short *RoomPoiCounts;
    FACEON3D *FaceOns3D;
    int NumFaceOns3D;
    unsigned short *RoomFaceOn3dCounts;
    SHOOTABLE *ShootableData;
    int NumShootable;
    int ShootableCount;
    int S2CCount;
    shootablelist_s ShootableLists[2];
    SHOOTABLEINIT DefaultPuzzleShootableInit;
    int ConstractionCollisionActive;
    float ConstractionCollisionRadius2D;
    VuVec *ConstractionCollisionPos;
    BIOSPLINE *ConstractionCollisionSpline;
    short CutsceneTriggerCount;
    BIOSPLINE *CutsceneTriggerBounds[32];
    char *CutsceneTriggerNames[32];
    short CutsceneTriggerFlag[32];
    NUHSPECIAL *ReflectionBoxes;
    VuVec *ReflectionAAMin;
    VuVec *ReflectionAAMax;
    int NumReflectionBoxes;
    int NumForceFields;
    FORCEFIELD *ForceFields;
    FOOTPRINT FootPrints[64];
    NUHSPECIAL FootSpecials[4];
    int ComplexShadowsActive;
    VuVec DefaultShadowLightDir;
    unsigned int DefaultShadowColour;
    float DefaultShadowFadeDist;
    float DefaultShadowFadeFar;
    GameProgressList CriticalProgressList;
    GameProgress *CurrentCriticalProgressTask;
    VuVec CurrentCriticalProgressPos;
    VuVec CurrentCriticalProgressPosOld;
    float CurrentCriticalProgressHaloAlpha;
    float CurrentCriticalProgressHaloAlphaOld;
    float CurrentCriticalProgressScale;
    float CurrentCriticalProgressScaleOld;
    float CurrentCriticalProgressHaloTransition;
    int CurrentCriticalProgressSuppressed;
    int CurrentCriticalProgressSet;
    short CurrentGameCriticalProgress;
    int ConsoleId;
    int GoldPuzzleActive;
    float MagnetFadeVal;
    int MagnetFadeMode;
    short FadeOutLevelNow;
    int sniper_particle;
    int CollCannisters;
    int CollBonCannisters;
    int PendingCanisterCol[2];
    int WaitIntroCutscene;

    void SetDefaultComplexShadows();
    void ProcessComplexShadows();
    static void ProcessCustomFade();
    void SetLights(NUCOLOUR3 *vCOL0, NUVEC *vDIR0, NUCOLOUR3 *vCOL1, NUVEC *vDIR1, NUCOLOUR3 *vCOL2, NUVEC *vDIR2,
                   NUVEC *vAMB, NUVEC *vSPEC, float SpecIntensity);
    int LevelComplete(VuVec *Vec, int FromPlayer, int IgnoreCinematic);
    void InitSkydome();
    int InsideAutoPickup(VuVec *Pos);
    void FindAutoPickup(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindLevelComplete(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindCutsceneTriggerSplines(VARIPTR *Buffer, VARIPTR *BufferEnd);
    int TestCutsceneTriggerSplines(VuVec *Vec);
    void DisableCutsceneTriggerSplines(char *pcDisable);
    void ResetCutsceneTriggerSplines();
    void RenderCutsceneTriggerSplines();
    void FindColSplineMessages();
    void FindNoRadarSplines(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void ProcessNoRadarSplines();
    void FindGUIOffSplines(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void ProcessGUIOffSplines();
    int GUIOffCanIActivate(char *name);
    CONTEXTMOVEDATA *FindContextMovementByName(char *name);
    void ResetContextMovement();
    int CollideWithContextMovement(VuMtx &Mtx, VuMtx &StraffeMtx);
    void FindContextCamera(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void RenderContextCamera();
    float ContextCameraCamDist();
    void ProcessContextCamera();
    void FindLevelProgress(VARIPTR *Buffer, VARIPTR *BufferEnd);
    int CalcIndxFromSplineAndIndx(int SplIndx, int Spline);
    void CalcSplineAndIndx(int Indx, int *SplIndx, int *Spline);
    void RenderLevelProgress();
    void GetLevelProgressMtx(VuMtx *Mtx, int Indx);
    void FindSafeExclusions(VARIPTR *Buffer, VARIPTR *BufferEnd);
    int InSafeExclusion(VuVec *Pos);
    void RenderCheckpoints();
    VuMtx *GetCheckpointMtx(int Indx);
    int GetBestCheckpointId();
    void SetCheckpointMessage(int Indx);
    void ProcessCheckpoints();
    void FindCharDefAreas(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void RenderCharDefAreas();
    void ProcessCharDefAreas();
    void FindFaceOns3D(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void ProcessFaceOn3D(FACEON3D *FaceOn);
    void ProcessFaceOns3D();
    void RenderFaceOns3D();
    int IsPuzzleCompleted(PUZZLE *Puzzle);
    void FindFootPrints();
    PUZZLE *FindPuzzleByAccessId(int AccessId);
    int PuzzleSegmentNeedsButton(PUZZLESEGMENT *seg);
    void ShutdownPuzzles();
    PUZZLE *FindRefPuzzleByName(char *Name);
    PUZZLE *FindPuzzleByName(char *Name);
    void OrganisePuzzleList();
    int CountSplineGrowables();
    ABILITYTRIGGER *CollideAbilityTrigger(VuVec *Pos, VuVec **HelpPoints);
    int CollideWithContextCamera(VuMtx *Mtx, VuVec *Out, int Count, float Step);
    int GetClimbStrafeMtx(VuMtx &PlayerMtx, ABILITYTRIGGER *Trigger, int ClimbStrafeMode, float LookAhead, VuMtx &StrafeMtx);
    int CollideAbilityTriggerExit(VuVec *Pos, int Type);
    void FindPointsOfInterest(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void ResetPointsOfInterest();
    void FindHalo();
    void ProcessHaloColumn();
    void FinishedProgressTask(void *task);
    PUZZLE *FindNextConstraction();
    PUZZLE *FindNextGoldConstraction();
    void ResetPuzzlesForCheckpoint(int Indx);
    void FindActions(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void ProcessActions();
    GameProgress *GetCurrentProgressTask();
    void SetCurrentProgressPos(VuVec *Pos);
    void FindReflectionBoxes(VARIPTR *Buffer, VARIPTR *BufferEnd);
    int GetReflectionMtx(VuVec &Pos, VuMtx &WorldMtx, VuMtx &ReflectionMtx);
    int GetReflectionPos(VuVec &Pos, VuVec &ReflectionPos);
    void ProcessFootPrints();
    void RenderFootPrints();
    void ProcessAnimRotate();
    void FindShootablesForPuzzles();
    int ShootableUsesSpecialObj(SHOOTABLE *Shootable, NUHSPECIAL *Obj);
    int ShootableIsGeomMine(SHOOTABLE *Shoot, Geom *Geo);
    POINTOFINTEREST *GetPointOfInterest(int First, VuMtx *Mtx);
    void FindFinalBossPositions();
    void AddShootableExtra();
    void ShutdownShootable();
    void ShootableUpdateMtx(SHOOTABLE *Data, VuVec *Position);
    int CalcLevelProgress(VuVec *Pos, int Indx);
    void ShootableSetManualDraw(SHOOTABLE *Shoot, int ManualDraw);
    void ShootableManualDraw(SHOOTABLE *Shoot);
    void InitShootable();
    void CalcCanistersCollected();
    void SortProgressList();
    void Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd);
    LevelManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindPuzzles(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindPuzzleCutscenes(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindShootable(VARIPTR *Buffer, VARIPTR *BufferEnd);
    SHOOTABLE *RegisterShootable(SHOOTABLEINIT *Init, VARIPTR *Buffer, VARIPTR *BufferEnd, SHOOTABLE *Data, VuVec *position);
    void RegisterShootableSingle(SHOOTABLEINIT *Init, char *MatchName, PUZZLESEGMENT *Seg, VARIPTR *Buffer, VARIPTR *BufferEnd, SHOOTABLE *Data, VuVec *position);
    SHOOTABLE *FindSplineGrowables(char *SplineName, SHOOTABLE *Data, SHOOTABLEINIT *init, VARIPTR *buff, VARIPTR *buffEnd);
    PUZZLE *CreateInstPuzzleByName(char *szPuzzleName, VuVec *pos, SHOOTABLE *shoot, VARIPTR *buff, VARIPTR *buffend, SHOOTABLE *data);
    void FindContextMovement(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindCheckpoints(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindAbilityTrigger(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void FindEdgeCollision(VARIPTR *Buffer, VARIPTR *BufferEnd);
    void AddEdgeCollisionToTerrSeg(VuVec *Min, VuVec *Max, struct TerrainCharacter *Char);
    void ProcessContextMovement();
    void ProcessPointsOfInterest();
    void ProcessShootable();
    void ProcessPuzzles(gamepad_s *GamePad);
    int IsGamePadAbility(gamepad_s *GamePad, PUZZLESEGMENT *Seg, int RequiredState);
    int IsGamePadAbilityDB(gamepad_s *GamePad, PUZZLESEGMENT *Seg, int RequiredState);
    void SpawnPuzzlePickups(PUZZLESEGMENT *seg);
    void AddJiggy(PUZZLESEGMENT *Seg); /* 0x474280 */
    void PlantPuzzle(SHOOTABLE *shoot); /* 0x475d80 */
    void ShootableDamage(SHOOTABLE *Shootable, int DamageAmount, int DamageType, int SubTargetId, TargetInfo *Aggressor, int Flags, VuVec *Impulse); /* 0x47c180 */
    void PuzzleSegmentInProgress(PUZZLE *puzz, PUZZLESEGMENT *seg, gamepad_s *GamePad);
    void PuzzleSegmentCompleted(PUZZLE *puzz, PUZZLESEGMENT *seg);
    void PuzzleSegmentWaitingToStart(PUZZLE *puzz, PUZZLESEGMENT *seg, gamepad_s *GamePad);
    void ProcessPuzzleSfx();
    void ProcessMagnet();
    void ProcessHalo();
    void RenderContextMovement();
    void RenderAbilityTrigger();
    void RenderShootable();
    void RenderPuzzle();
    void RenderPuzzleSfx();
    void RenderSkydome();
    void RenderHalo(VuMtx &HaloMtx, float HaloAlpha, int HaloIndx);
    void RenderHaloColumn();
    void ResetShootable();
    static void ShootableResetDrawPos(SHOOTABLE *Data);
    void ResetShootable(SHOOTABLE *Data);
    void ResetPuzzles();
    void ResetPuzzle(PUZZLE *puzz, int stage);
    void ResetPuzzleSegmentLocators(PUZZLESEGMENT *seg);
    SHOOTABLEINIT *FindNamedShootableInit(char *Name);
    struct Rigid *GenerateRigidObject(struct EditorObject *so, float mass);
    SHOOTABLE *FindShootableByName(char *name);
    void TriggerShootable(SHOOTABLE *Shootable, TargetInfo *Aggressor);
    void AddProgressTask(SHOOTABLEINIT *task);
    void AddProgressTask(ABILITYTRIGGER *task);
    void AddProgressTask(PUZZLE *task);
};

/* PC offsets (checked against the exe). */
typedef char levelmgr_check_skyObj[BH_LAYOUT32((int)&((LevelManager *)0)->skyObj == 0x19c) ? 1 : -1];
typedef char levelmgr_check_numSkyObj[BH_LAYOUT32((int)&((LevelManager *)0)->numSkyObj == 0x304) ? 1 : -1];
typedef char levelmgr_check_numSkyEd[BH_LAYOUT32((int)&((LevelManager *)0)->numSkyEd == 0x308) ? 1 : -1];
typedef char levelmgr_check_numSkyScale[BH_LAYOUT32((int)&((LevelManager *)0)->numSkyScale == 0x30c) ? 1 : -1];
typedef char levelmgr_check_DayNight[BH_LAYOUT32((int)&((LevelManager *)0)->DayNight == 0x310) ? 1 : -1];
typedef char levelmgr_check_AmbSfx[BH_LAYOUT32((int)&((LevelManager *)0)->AmbSfx == 0x3c8) ? 1 : -1];
typedef char levelmgr_check_pickup_rotation[BH_LAYOUT32((int)&((LevelManager *)0)->pickup_rotation == 0x414) ? 1 : -1];
typedef char levelmgr_check_pickup_bob[BH_LAYOUT32((int)&((LevelManager *)0)->pickup_bob == 0x424) ? 1 : -1];
typedef char levelmgr_check_m_NewHaloAlpha[BH_LAYOUT32((int)&((LevelManager *)0)->m_NewHaloAlpha == 0x480) ? 1 : -1];
typedef char levelmgr_check_m_NewHaloMtx[BH_LAYOUT32((int)&((LevelManager *)0)->m_NewHaloMtx == 0x610) ? 1 : -1];
typedef char levelmgr_check_NumAbilityTriggers[BH_LAYOUT32((int)&((LevelManager *)0)->NumAbilityTriggers == 0x8ec) ? 1 : -1];
typedef char levelmgr_check_AbilityTrigger[BH_LAYOUT32((int)&((LevelManager *)0)->AbilityTrigger == 0x8f0) ? 1 : -1];
typedef char levelmgr_check_NumContextMove[BH_LAYOUT32((int)&((LevelManager *)0)->NumContextMove == 0x92c) ? 1 : -1];
typedef char levelmgr_check_ContextMoveData[BH_LAYOUT32((int)&((LevelManager *)0)->ContextMoveData == 0x930) ? 1 : -1];
typedef char levelmgr_check_DebugEdgeCollisionSplineTimer[BH_LAYOUT32((int)&((LevelManager *)0)->DebugEdgeCollisionSplineTimer == 0x964) ? 1 : -1];
typedef char levelmgr_check_ShootableData[BH_LAYOUT32((int)&((LevelManager *)0)->ShootableData == 0xb04) ? 1 : -1];
typedef char levelmgr_check_NumShootable[BH_LAYOUT32((int)&((LevelManager *)0)->NumShootable == 0xb08) ? 1 : -1];
typedef char levelmgr_check_ConstractionCollisionActive[BH_LAYOUT32((int)&((LevelManager *)0)->ConstractionCollisionActive == 0xcc0) ? 1 : -1];
typedef char levelmgr_check_GoldPuzzleActive[BH_LAYOUT32((int)&((LevelManager *)0)->GoldPuzzleActive == 0x21d4) ? 1 : -1];
typedef char levelmgr_check_FadeOutLevelNow[BH_LAYOUT32((int)&((LevelManager *)0)->FadeOutLevelNow == 0x21e0) ? 1 : -1];
typedef char levelmgr_check_WaitIntroCutscene[BH_LAYOUT32((int)&((LevelManager *)0)->WaitIntroCutscene == 0x21f8) ? 1 : -1];
/* the fields other files read by cl's offset before they took the members (gamesys.cpp, cutscn.cpp, frontend.cpp) */
typedef char levelmgr_check_DayNightAlpha[BH_LAYOUT32((int)&((LevelManager *)0)->DayNight.Alpha == 0x320) ? 1 : -1];
typedef char levelmgr_check_LevelCompleteMsg[BH_LAYOUT32((int)&((LevelManager *)0)->m_LevelCompleteMsg == 0x8e0) ? 1 : -1];
typedef char levelmgr_check_CurrentContextMoveArea[BH_LAYOUT32((int)&((LevelManager *)0)->CurrentContextMoveArea == 0x934) ? 1 : -1];

int GetCheckpointDefaultMask(int Indx);
int GetCheckpointInitialMasks(int Indx);
void FindSpecialRooms(NUGSCN *Scene, NUHSPECIAL *Special, short *RoomInfo, int Num);
void SortRoomInfo(void *ObjListVoid, int ObjSize, short *RoomInfo, int NumObj, unsigned short *RoomIndexList, VARIPTR TempBuffer, VARIPTR *BufferEnd);
void SetLights(NUCOLOUR3 *vCOL0, NUVEC *vDIR0, NUCOLOUR3 *vCOL1, NUVEC *vDIR1, NUCOLOUR3 *vCOL2, NUVEC *vDIR2, NUVEC *vAMB, NUVEC *vSPEC, float SpecIntensity);
/* Called from the C code (gameapi/rtl). */
extern "C" char *rtlGetEnvPath();
extern "C" char *rtlGetEnvSceneName();
extern "C" void *rtlGetEnvSet();

#endif
