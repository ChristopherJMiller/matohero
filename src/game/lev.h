#ifndef LEV_H
#define LEV_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nugscn.h"
#include "nufpar.h"
}
#include "support.h"
#include "gamesys.h"

/* game/lev.cpp: the level list and the level config parser (PS2: Bionicle.ps2/lev.cpp).
 * Names and layouts are the PS2 prototype's (orig/ps2proto/stdump/types.h). */

/* A buffer the config parser carves memory from (PS2: MemoryBuffer). */
struct MemoryBuffer {
    VARIPTR *MemPtr;
    VARIPTR *MemEnd;
    int Allocated;
    int Remaining;

    MemoryBuffer(VARIPTR *Ptr, VARIPTR *End) {
        MemPtr = Ptr;
        MemEnd = End;
        Allocated = 0;
        Remaining = End->intaddr - Ptr->intaddr;
    }
    char *MemAllocString(char *String);
};

/* One FMV the level plays (the level config's FMV section; 0x48 bytes). */
struct LEVELFMV {
    char Name[0x40];
    int Type;
    short Skippable;
};

/* lightdef_s: a level's lights. */
struct LIGHTDEF {
    NUCOLOUR3 Colour[3];
    NUVEC DirectionSpec;
    NUVEC Direction[3];
    NUVEC4 Ambient;
    float Specular;
};

struct TINTCOLOUR {
    char *Name;
    int Col;
    int Mode;
    float Burn;
};

struct TINTSPLINE {
    char *Name;
    TINTCOLOUR *TintColour[8];
    float Alphas[8];
    BIOSPLINE *InSpline;
    BIOSPLINE *OutSpline;
    unsigned int Active : 1;
};

struct AMB_SFX {
    char *Name;
    float Vol;
    int MinTime;
    int MaxTime;
    float Timer;
    float Playing;
    char *Sample;
    int id;
    unsigned int Looping : 1;
};

struct AMB_AREA {
    char *Name;
    float Vol;
    AMB_SFX *Sfx[4];
    BIOSPLINE *InSpline;
    BIOSPLINE *OutSpline;
    unsigned int Active : 1;
    float radius;
    int positioned;
    VuVec playPos;
    int Type;
    float Transition;
};

/* levelmusic_s: a music stream and the seek points the level can start it from. */
struct LEVELMUSIC {
    short Track;
    short NumSeek;
    float Seek[6];
};

struct NUANGVECS {
    short x;
    short y;
    short z;
};

struct CutInfo;
/* creaturedata_s (CREATUREDATA): only the fields lev.cpp touches. */
struct creaturedata_s {
    char pad_000[0x2a8];
    /* 0x2a8 */ unsigned int IsBoss;
    char pad_2ac[0x788 - 0x2ac];
    /* 0x788 */ int DiffRemapIndxA;
    /* 0x78c */ int DiffRemapIndxB;
};

/* The creature data table (PS2: CreatureData CData). */
struct CreatureData {
    creaturedata_s *GetCData(char *name);
};

/* rigidexplosion: one rigid body explosion of the level config. */
struct RIGIDEXPLOSION {
    char *Name;
    int Id;
    int NumToCreate;
    int NumToSpawn;
    float SpinVal;
    float MinX;
    float MaxX;
    float MinY;
    float MaxY;
    RIGIDEXPLOSION *next;
};
struct SHOOTABLE;
struct PUZZLE;
struct PUZZLESEGMENT;
struct FORCEFIELDINIT;
struct PUZZLESFROMREF;
struct NUGCUTSCENE;
struct instNUGCUTSCENE;
struct AIMESSAGE;
struct PUZZLEREFCUTSCENES;

struct SHOOTABLEOBJINIT {
    char *Name;
    char *OtherName;
};

struct SHOOTABLEEXTRA {
    char *Name;
    char *RespawnGoldPuzzleName;
    SHOOTABLEEXTRA *Next;
};

/* How a shootable reacts to a message (PS2: messagemode). */
typedef int messagemode;

/* A shootable's description from the level config (0x190 bytes). */
struct SHOOTABLEINIT {
    /* 0x000 */ char *Name;
    /* 0x004 */ SHOOTABLEOBJINIT Objs[8];
    /* 0x044 */ int type;
    /* 0x048 */ SHOOTABLEINIT *Amend;
    /* 0x04c */ int Amended;
    /* 0x050 */ int DetonatePartId;
    /* 0x054 */ int DetonateParticleId[3];
    /* 0x060 */ int DetonateSFXId;
    /* 0x064 */ int CutsceneSFXId;
    /* 0x068 */ int EffectId;
    /* 0x06c */ char *RespawnGoldPuzzleName;
    /* 0x070 */ int SpawnMin;
    /* 0x074 */ int SpawnMax;
    /* 0x078 */ char *SpawnCritters[4];
    /* 0x088 */ int SpawnCount;
    /* 0x08c */ char *SpawnPuzzleName;
    /* 0x090 */ float SpawnPuzzleChance;
    /* 0x094 */ PUZZLE *SpawnPuzzle;
    /* 0x098 */ float PuzzYOff;
    /* 0x09c */ int MinLegoPickups;
    /* 0x0a0 */ int MaxLegoPickups;
    /* 0x0a4 */ int NumZamorspheres[3];
    /* 0x0b0 */ int LegoMaskPickup;
    /* 0x0b4 */ int NumCanisters[2];
    /* 0x0bc */ int ContactDamageAmount;
    /* 0x0c0 */ int S2CLoopMax;
    /* 0x0c4 */ char *ActionName;
    /* 0x0c8 */ char *DetonatePartName;
    /* 0x0cc */ char *DetonateParticleName[3];
    /* 0x0d8 */ char *DetonateSFXName;
    /* 0x0dc */ char *EffectName;
    /* 0x0e0 */ char *StopOnPuzzleName;
    /* 0x0e4 */ char *CutsceneName;
    /* 0x0e8 */ char *CutsceneSfxName;
    /* 0x0ec */ char *RebuildCutsceneName;
    /* 0x0f0 */ char *InvMessageName;
    /* 0x0f4 */ char *ForceFieldName;
    /* 0x0f8 */ char *HiddenByShootableName;
    /* 0x0fc */ char *HiddenByPuzzleName;
    /* 0x100 */ char *TargetHiddenByShootableName;
    /* 0x104 */ char *SplineName;
    /* 0x108 */ float SpawnDelay;
    /* 0x10c */ float RandomTimeMin;
    /* 0x110 */ float RandomTimeMax;
    /* 0x114 */ SHOOTABLE *HiddenByShootable;
    /* 0x118 */ SHOOTABLE *TargetHiddenByShootable;
    /* 0x11c */ PUZZLE *HiddenByPuzzle;
    /* 0x120 */ char NumCombinedObjs;
    /* 0x121 */ char CutTriggerVal;
    /* 0x122 */ char CutTriggerCount;
    /* 0x123 */ char CutTriggerMode;
    /* 0x124 */ char LegoTarget;
    /* 0x128 */ float MaxTargetRange;
    /* 0x12c */ char *MessageName;
    /* 0x130 */ float MessageVal;
    /* 0x134 */ messagemode MessageMode;
    /* 0x138 */ float InvMessageVal;
    /* 0x13c */ float BlastRadius;
    /* 0x140 */ int BlastDamage;
    /* 0x144 */ float BlastImpulse;
    /* 0x148 */ float DynoMass;
    /* 0x14c */ float CamRel;
    /* 0x150 */ int InitialHits;
    /* 0x154 */ int Vulnerable;
    /* 0x158 */ int NotVulnerable;
    /* 0x15c */ int SnipeOnly;
    /* 0x160 */ float WobbleScale;
    /* 0x164 */ float HealthPickupChance;
    /* 0x168 */ float CollRadius;
    /* 0x16c */ float CollRadiusYScale;
    /* 0x170 */ VuVec CollRadiusVec;
    /* 0x180 */ union {
        struct {
            unsigned int GameCriticalProgress : 8;
            unsigned int InitialActive : 1;
            unsigned int Targetable : 1;
            unsigned int ReallyNotTargetable : 1;
            unsigned int NotLockable : 1;
            unsigned int Vortex : 1;
            unsigned int SmartBomb : 1;
            unsigned int UseCollRadiusVec : 1;
            unsigned int Grow : 1;
            unsigned int AiTarget : 1;
            unsigned int HighPriority : 1;
            unsigned int BossVortex : 1;
            unsigned int RefOnly : 1;
            unsigned int RebuildCutsceneDir : 1;
            unsigned int ContactDamage : 1;
            unsigned int S2CLoop : 1;
        };
        int bits;
    };
    /* 0x184 */ unsigned char NoRayCast : 1;
    unsigned char Pad : 7;
    /* 0x188 */ SHOOTABLEINIT *Next;
};

struct ABILITYINITDATA;

/* abilityinit_s: a Toa ability the level grants (0x20 bytes). */
struct ABILITYINIT {
    ABILITYINIT *Next;
    char *Name;
    char *HiddenByShootableName;
    ABILITYINITDATA *Data;
    short GameCriticalProgress;
    short ClimbStrafeMode;
    float ClimbStrafeSplineLookAhead;
    char *ClimbStrafeSplineName[2];
};

/* contextmoveinit_s */
struct CONTEXTMOVEINIT {
    char *Name;
    char *BoundsName;
    char *FrontName;
    char *BackName;
    char *PointName;
    char *InterestName;
    char *CentreName;
    char *TargetName;
    char *TargetShootableName;
    char *EdgeName;
    char *SetMessageName;
    char *WaitStartMessageName;
    char *WaitEndMessageName;
    int SetMessageVal;
    int WaitStartMessageVal;
    int WaitEndMessageVal;
    int InitActive;
    int Type;
    int Closed;
    int AllowCheckpoint;
    int AllowAbilityTarget;
    float TargetWidth;
    CONTEXTMOVEINIT *Next;
};

/* contextcamerainit_s */
struct CONTEXTCAMERAINIT {
    char *Name;
    char *BoundsName;
    char *SplineName;
    int InitActive;
    int Type;
    int Closed;
    float CamDist;
    int NoAuto;
    CONTEXTCAMERAINIT *Next;
};

struct LEVELCONTROL {
    CONTEXTCAMERAINIT *ContextCameraInit;
    CONTEXTMOVEINIT *ContextMoveInit;
    SHOOTABLEINIT *ShootableInit;
    SHOOTABLEEXTRA *ShootableExtra;
    FORCEFIELDINIT *ForceFieldInit;
    PUZZLE *PuzzleInit;
    PUZZLE *PuzzleRef;
    ABILITYINIT *AbilityInit;
};

/* forcefieldinit_s */
struct FORCEFIELDINIT {
    /* 0x00 */ char *Name;
    /* 0x04 */ char *DrawObjName;
    /* 0x08 */ char *ReactivateResetName;
    /* 0x0c */ char *DeactivateTriggerName;
    /* 0x10 */ char *MessageName;
    /* 0x14 */ float DeactivateMessageVal;
    /* 0x18 */ float ActivateMessageVal;
    /* 0x1c */ int Flicker;
    /* 0x20 */ float DeactiveTime;
    /* 0x24 */ FORCEFIELDINIT *Next;
};

/* puzzle_s: a puzzle of the level config. */
struct PUZZLE {
    /* 0x00 */ PUZZLESEGMENT *PuzzleSegment;
    /* 0x04 */ char *Name;
    /* 0x08 */ char *MessageName;
    /* 0x0c */ NUGCUTSCENE *RefCutScene;
    /* 0x10 */ char *HiddenByPuzzleName;
    /* 0x14 */ PUZZLE *HiddenByPuzzle;
    /* 0x18 */ char *HiddenByShootableName;
    /* 0x1c */ SHOOTABLE *HiddenByShootable;
    /* 0x20 */ int HiddenByUnlockIndex;
    /* 0x24 */ int HiddenByUnlockY;
    /* 0x28 */ int HiddenByUnlockX;
    /* 0x2c */ int CompletedByUnlockY;
    /* 0x30 */ int CompletedByUnlockX;
    /* 0x34 */ int HiddenByUnlockCutX;
    /* 0x38 */ int HiddenByUnlockCutY;
    /* 0x3c */ SHOOTABLE *BecomeShootable;
    /* 0x40 */ short NumSegments;
    /* 0x42 */ short Progress;
    /* 0x44 */ short GameCriticalProgress;
    /* 0x46 */ short RoomId;
    /* 0x48 */ int LevelAccessId;
    /* 0x4c */ char Colour;
    /* 0x4d */ char RadarVisible : 1;
    char Ref : 1;
    char FromRef : 1;
    char Complete : 1;
    char Grow : 1;
    char MovedToRoot : 1;
    char SuppressLego : 1;
    char ColourUpgrade : 1;
    /* 0x50 */ float RootOffset;
    /* 0x54 */ char RepeatCount;
    /* 0x55 */ char RepeatCountInit;
    /* 0x56 */ char NumRepeats;
    /* 0x58 */ PUZZLE *Next;
    /* 0x5c */ PUZZLE *Prev;
    /* 0x60 */ PUZZLESFROMREF *Child;
    /* 0x64 */ PUZZLE *Parent;
    /* 0x70 */ VuVec Pos;
    /* 0x80 */ float YOff;
    /* 0x84 */ float MessageVal;
    /* 0x88 */ messagemode MessageMode;
    /* 0x8c */ float RepeatTime;
    /* 0x90 */ float RepeatTimer;
    /* 0x94 */ char *ResetToCheckpointName;
};

/* puzzlesegment_s: one stage of a puzzle cutscene (0x1f0 bytes). */
struct PUZZLESEGMENT {
    /* 0x000 */ char Trigger[0x60];
    /* 0x060 */ VuMtx TriggerMtx;
    /* 0x0a0 */ VuMtx MagnetMtx;
    /* 0x0e0 */ VuVec HaloPos;
    /* 0x0f0 */ VuVec CritterPos;
    /* 0x100 */ float ConstractCollision2D;
    /* 0x104 */ char *ConstractCollisionSplineName;
    /* 0x108 */ BIOSPLINE *ConstractCollisionSpline;
    /* 0x10c */ int MagnetMode;
    /* 0x110 */ int CanisterHiddenId;
    /* 0x114 */ char *CutsceneName;
    /* 0x118 */ instNUGCUTSCENE *ICut;
    /* 0x11c */ SHOOTABLE *Shootable;
    /* 0x120 */ float PlayRate;
    /* 0x124 */ float YOff;
    /* 0x128 */ char *HiddenByShootableName;
    /* 0x12c */ SHOOTABLE *HiddenByShootable;
    /* 0x130 */ PUZZLE *Parent;
    /* 0x134 */ PUZZLESEGMENT *Next;
    /* 0x138 */ PUZZLESEGMENT *Prev;
    /* 0x13c */ PUZZLEREFCUTSCENES *InstCutScenes;
    /* 0x140 */ char *ExplodePartName;
    /* 0x144 */ int ExplodePart;
    /* 0x148 */ int ResetToFrame;
    /* 0x14c */ int IsMagnet;
    /* 0x150 */ char *BecomeShootableType;
    /* 0x154 */ char *BecomeShootableName;
    /* 0x158 */ SHOOTABLE *BecomeShootable;
    /* 0x15c */ char *TriggerBoundsName;
    /* 0x160 */ BIOSPLINE *TriggerBounds;
    /* 0x164 */ char *WaitMessageName;
    /* 0x168 */ AIMESSAGE *WaitMessage;
    /* 0x16c */ float WaitMessageVal;
    /* 0x170 */ char *MessageName;
    /* 0x174 */ float MessageVal;
    /* 0x178 */ float MessageTime;
    /* 0x17c */ messagemode MessageMode;
    /* 0x180 */ char *ShockwaveName;
    /* 0x184 */ char *ShockwaveVFX;
    /* 0x188 */ char SpawnMin;
    /* 0x189 */ char SpawnMax;
    /* 0x18c */ char *SpawnCritters[4];
    /* 0x19c */ char SpawnCount;
    /* 0x19d */ char SpawnMode;
    /* 0x1a0 */ char *SfxName;
    /* 0x1a4 */ int SfxId;
    /* 0x1a8 */ float FailTime;
    /* 0x1ac */ float HopScale;
    /* 0x1b0 */ float HopAngScale;
    /* 0x1b4 */ float HaloX;
    /* 0x1b8 */ float HaloY;
    /* 0x1bc */ float TriggerRadius;
    /* 0x1c0 */ float HoldDuration;
    /* 0x1c4 */ float PickupDelay;
    /* 0x1c8 */ char MinLegoPickups;
    /* 0x1c9 */ char MaxLegoPickups;
    /* 0x1ca */ char NumZamorspheres[3];
    /* 0x1cd */ char LegoMaskPickup;
    /* 0x1ce */ char NumCanisters[2];
    /* 0x1d0 */ char Stage;
    /* 0x1d1 */ char MagnetLocIx;
    /* 0x1d2 */ char TargetLocIx;
    /* 0x1d3 */ char BossMaskLocIx;
    /* 0x1d4 */ char Repeat;
    /* 0x1d5 */ char SegColour;
    /* 0x1d6 */ short GoldAmountRequired[4];
    /* 0x1de */ char GoldAmountsStored;
    /* 0x1e0 */ short Completed : 1;
    short Automatic : 1;
    short ResetFirst : 1;
    short HideHotSpot : 1;
    short HideEntireCutscene : 1;
    short NoHoldButton : 1;
    short NoMagnet : 1;
    short CritterSpawned : 1;
    short NoJiggy : 1;
    short NoPressButton : 1;
    short NoLockCamera : 1;
    short SfxRequested : 1;
    short MagnetShake : 1;
    short HoldComplete : 1;
    short bPickupDelay : 1;
    short bPickupDelayComp : 1;
    short bJiggying : 1;
    short RefPuzzleLink : 5;
    short NoGoldShockwave : 1;
    short ResetToStage : 1;
    short ResetToStageNumber : 4;
    short SegColourUpgrade : 1;
    short NoLoopSfx : 1;
    short LockCamera : 1;
};

/* leveldata_s: one level's data (0xcf0 on the PS2). */
struct leveldata_s {
    /* 0x000 */ char *Name;
    /* 0x004 */ char *Path;
    /* 0x008 */ char *SceneName;
    /* 0x00c */ NUGSCN *Scene;
    /* 0x010 */ int WaitIntroCutscene;
    /* 0x014 */ short *RndrTab;
    /* 0x018 */ int RndrCnt;
    /* 0x01c */ int CanIgnoreCreatureRemaps;
    /* 0x020 */ char *CharAreaName[9];
    /* 0x044 */ int CharAreaStart[9];
    /* 0x068 */ int NumCharAreas;
    /* 0x06c */ char *MaskCheckPointNames[12];
    /* 0x09c */ int MaskCheckpointInitial[12];
    /* 0x0cc */ int MaskCheckpointDefault[12];
    /* 0x0fc */ int NumMaskCheckpoints;
    /* 0x100 */ int NewToaId;
    /* 0x104 */ creaturedata_s *LevelChars[16];
    /* 0x144 */ int NumLevelChars;
    /* 0x148 */ float CreatureKillY;
    /* 0x14c */ int CharacterMemSize;
    /* 0x150 */ LEVELCONTROL LevelControl;
    /* 0x170 */ char *LevelExtraThingNames[4];
    /* 0x180 */ int LevelExtraThingParams[4];
    /* 0x190 */ int NumLevelExtraThings;
    /* 0x194 */ short DefaultGoldAmount;
    /* 0x1a0 */ VuMtx StartMtx;
    /* 0x1e0 */ NUVEC StartPos;
    /* 0x1ec */ NUANGVECS StartAng;
    /* 0x1f4 */ int CurrentLightType;
    /* 0x1f8 */ LIGHTDEF Lights[6];
    /* 0x468 */ int EnvBright;
    /* 0x46c */ int IntEnvBright;
    /* 0x470 */ char BitDepth;
    /* 0x472 */ short SkydomeIndex[2];
    /* 0x478 */ NUGSCN *Skydome;
    /* 0x47c */ short DirtType;
    /* 0x480 */ float FarPlane;
    /* 0x484 */ float NearPlane;
    /* 0x488 */ float BurnoutIntensity;
    /* 0x48c */ float BurnoutThreshold;
    /* 0x490 */ float BurnoutFlare;
    /* 0x494 */ float FogAlpha;
    /* 0x498 */ int FogColour;
    /* 0x49c */ float FogNear;
    /* 0x4a0 */ float FogFar;
    /* 0x4a4 */ TINTSPLINE TintSplines[10];
    /* 0x7c4 */ TINTCOLOUR TintColours[15];
    /* 0x8c0 */ AMB_AREA AmbArea[7];
    /* 0xaf0 */ AMB_SFX AmbSfx[10];
    /* 0xc58 */ float DayTransitions[8];
    /* 0xc78 */ CutInfo *LevelCutscenes;
    /* 0xc7c */ short LevelMusicCount;
    /* 0xc80 */ LEVELMUSIC LevelMusic[2];
    /* 0xcb8 */ char *SfxPakName;
    /* 0xcbc */ int DesiredZamors;
    /* 0xcc0 */ char *RadarLevelName[8];
    /* 0xce0 */ int NumRadarLevels;
    /* 0xce4 */ char *GUIScript;
};

/* levelset_s: LEVELSET, in gamesys.h. */

/* levelsavail_s: the list of the game's levels (gamesys.h has a partial copy named
 * LEVELSAVAIL). */
struct LevelsAvailData {
    /* 0x0000 */ char *Name;
    /* 0x0004 */ int NumLevelsAvail;
    /* 0x0008 */ int NumLevelSets;
    /* 0x000c */ int CurrentLevelSlot;
    /* 0x0010 */ char *LevelName[50];
    /* 0x00d8 */ char *RemapName[50];
    /* 0x01a0 */ int BufferSizeUsed[50];
    /* 0x0268 */ char GoldMasksAvailable[50][4];
    /* 0x0330 */ char OriginalGoldMasksAvailable[50][4];
    /* 0x03f8 */ int DataPoolSize[50];
    /* 0x04c0 */ LEVELSET LevelSet[30];
    /* 0x06a0 */ int UnlockCharId[50];
    /* 0x0768 */ int UnlockBonusId[50];
    /* 0x0830 */ int CompletionId[50];
    /* 0x08f8 */ int UnlockedById[50];
    /* 0x09c0 */ int BossUnlock[50];
    /* 0x0a88 */ int AllMem[50];
    /* 0x0b50 */ int BonusStage[50];
    /* 0x0c18 */ int RulesType[50];
    /* 0x0ce0 */ char *LevelCFGPath[50];
    /* 0x0da8 */ int Unlocked[50];
    /* 0x0e70 */ int Status[50];
    /* 0x0f38 */ int LevelType[50];
    /* 0x1000 */ int LevelTypeSlot[50];
    /* 0x10c8 */ int LevelSetSlot[50];
    /* 0x1190 */ int InitUnlocked[50];
};

void InitShootableInit(SHOOTABLEINIT *ShootableInit, SHOOTABLEINIT *InitFrom, char *Name);
void xCreateToaUpgradeList();
void SetSceneLights();
TINTCOLOUR *FindTintColour(char *name);
AMB_SFX *FindAmbSound(char *name);
int FindLevelSlotByName(char *Name);
leveldata_s *AssesAllAvailableLevels(VARIPTR *Ptr, VARIPTR End);
int ChangeLevel(int NextSlot, int FEndStart);
int FindLevelByName(char *name);

#endif
