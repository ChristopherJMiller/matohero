#ifndef LEV_H
#define LEV_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nugscn.h"
#include "nufpar.h"
#include "gcutscn.h"
}
#include "support.h"
#include "shootable.h"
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
        Remaining = (int)(End->intaddr - Ptr->intaddr);
        MemPtr = Ptr;
        MemEnd = End;
        Allocated = 0;
    }
    /* The PS2 prototype also has a default constructor and Initialise(). */
    MemoryBuffer() {
        Allocated = 0;
        Remaining = 0;
    }
    void Initialise(VARIPTR *Ptr, VARIPTR *End) {
        MemPtr = Ptr;
        MemEnd = End;
        Allocated = 0;
        Remaining = (int)(End->intaddr - Ptr->intaddr);
    }
    char *MemAllocString(char *String);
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
    float Seek[5];
    short SeekCurrent;
};
typedef char check_LEVELMUSIC_size[sizeof(LEVELMUSIC) == 0x1c ? 1 : -1];

struct NUANGVECS {
    short x;
    short y;
    short z;
};

/* A hit reaction in the creature's data (PS2: HITANIM, 0x10 bytes). */
struct HITANIM {
    /* 0x0 */ int Anim;
    /* 0x4 */ int AnimSet;
    /* 0x8 */ int DamageFlags;
    /* 0xc */ float Weight;
};

/* A death animation in the creature's data (PS2: DEATHANIM, 0x1c bytes). */
struct DEATHANIM {
    /* 0x00 */ int Anim;
    /* 0x04 */ int FallAnim;
    /* 0x08 */ int AnimSet;
    /* 0x0c */ int DamageFlags;
    /* 0x10 */ float Weight;
    /* 0x14 */ float MinTime;
    /* 0x18 */ float MaxTime;
};

struct CutInfo;
struct SUBTARGET;
struct COLLIDERDATA;
struct POIDODAMAGEDATA;
struct chardef_s;
typedef char *charptrArray;

/* The default priority of an animation id (PS2: CREATUREANIMINFO). */
struct CREATUREANIMINFO {
    char *name;
    int priority;
};

/* A creature effect: its name in the config and the id FixUpCreatureData looks up (PS2:
 * FXDATA; download.h has another FXDATA, the resident data's). */
struct CREATUREFXDATA {
    /* 0x0 */ char *Name;
    /* 0x4 */ int Id;
};

/* A joint the creature turns to look (PS2: LOOKJOINTDATA, 0x28 bytes). */
struct LOOKJOINTDATA {
    /* 0x00 */ int JointId;
    /* 0x04 */ int Type;
    /* 0x08 */ int AnimFlag;
    /* 0x0c */ int Ang;
    /* 0x10 */ int BaseAngY;
    /* 0x14 */ int BaseAngX;
    /* 0x18 */ float InitialLookY;
    /* 0x1c */ float InitialLookX;
    /* 0x20 */ float *InitialSeekY;
    /* 0x24 */ float *InitialSeekX;
};

/* A jump's animations (PS2: JUMPDATA, 0x10 bytes). */
struct JUMPDATA {
    /* 0x0 */ int Anim[3];
    /* 0xc */ short Set;
    /* 0xe */ short Flags;
};

/* A charge attack (PS2: CHARGEATTACKDATA, 0x1c bytes). */
struct CHARGEATTACKDATA {
    /* 0x00 */ int Anim1;
    /* 0x04 */ int Anim2;
    /* 0x08 */ float Range;
    /* 0x0c */ float PauseTime;
    /* 0x10 */ int ScaleAnim;
    /* 0x14 */ int Damage;
    /* 0x18 */ float Shake;
};

/* One attack's description in the creature's data (PC 0x38 bytes; the PS2's ATTACKDATA is
 * 0x2c: the attack function is a 16-byte member function pointer here). */
struct CREATUREATTACKDATA {
    /* 0x00 */ int Fn[4]; /* the attack function (a member function pointer) */
    /* 0x10 */ int Anim;
    /* 0x14 */ int AnimSet;
    /* 0x18 */ char *BulletName;
    /* 0x1c */ int BulletType;
    /* 0x20 */ float Accuracy;
    /* 0x24 */ float Duration;
    /* 0x28 */ float Cycle;
    /* 0x2c */ float Reload;
    /* 0x30 */ int NumShots;
    char pad_34[4];
};

/* creaturedata_s (CREATUREDATA): a creature's definition, read from its config file
 * (PS2: creaturedata_s, 0x728 bytes; the PC's is 0x7a0: it differs from 0x2a8 on and from 0x570 by
 * 16-byte member function pointers). */
struct creaturedata_s {
    /* 0x000 */ char *name;
    /* 0x004 */ charptrArray *RefCutName;
    /* 0x008 */ charptrArray *CutScene;
    /* 0x00c */ charptrArray *Character;
    /* 0x010 */ charptrArray *Scene;
    /* 0x014 */ int NumWeaponCutscenes;
    /* 0x018 */ float WALKSPEED;
    /* 0x01c */ float RUNSPEED;
    /* 0x020 */ float CHARGESPEED;
    /* 0x024 */ float FLYINGSPEED;
    /* 0x028 */ float TURNSPEED;
    /* 0x02c */ int VIEWANGLE;
    /* 0x030 */ float COSVIEWANGLE;
    /* 0x034 */ float VIEWDISTANCE;
    /* 0x038 */ float VIEWDISTANCE2;
    /* 0x03c */ float HEARDISTANCE;
    /* 0x040 */ float HEARDISTANCE2;
    /* 0x044 */ float MAX_VIEWHEIGHT;
    /* 0x048 */ float MIN_VIEWHEIGHT;
    /* 0x04c */ float MINRANGE;
    /* 0x050 */ float MAXRANGE;
    /* 0x054 */ float SHORTRANGE;
    /* 0x058 */ float LONGRANGE;
    /* 0x05c */ float LONGATTACKRANGE;
    /* 0x060 */ float SHORTATTACKRANGE;
    /* 0x064 */ float RADIUS;
    /* 0x068 */ int PUSHPRIORITY;
    /* 0x06c */ float MASS;
    /* 0x070 */ float SCALE;
    /* 0x074 */ float YOFFSET;
    /* 0x078 */ float VENGEANCE;
    /* 0x07c */ int HEALTH;
    /* 0x080 */ int INVULNERABILITY;
    /* 0x084 */ float DIEWAIT[2];
    /* 0x08c */ float RESURECTION;
    /* 0x090 */ float RESURECTIONHEALTH;
    /* 0x094 */ float VS_ELEMENTAL[16];
    /* 0x0d4 */ int AIMANIMSET;
    /* 0x0d8 */ int EDGECOLLISION;
    /* 0x0dc */ float TARGETHEIGHT;
    /* 0x0e0 */ int TERRAINMODE;
    /* 0x0e4 */ float SUSPENDDIST;
    /* 0x0e8 */ float RESUMEDIST;
    /* 0x0ec */ float SUSPENDDISTSQR;
    /* 0x0f0 */ float SUSPENDDIST2SQR;
    /* 0x0f4 */ float RESUMEDIST2SQR;
    /* 0x0f8 */ int ABILITIES;
    /* 0x0fc */ int GOLDFREEZE;
    /* 0x100 */ int GOLDDAMAGE;
    /* 0x104 */ float FXBRIGHT;
    /* 0x108 */ float PRIORITY;
    /* 0x10c */ float HITDELAYTIME;
    /* 0x110 */ SUBTARGET *SubTargets;
    /* 0x114 */ int NumSubTargets;
    /* 0x118 */ COLLIDERDATA *ColliderData;
    /* 0x11c */ int NumColliderData;
    /* 0x120 */ LOOKJOINTDATA LookJoints[4];
    /* 0x1c0 */ int NumLookJoints;
    /* 0x1c4 */ CREATUREFXDATA LegoParts[16];
    /* 0x244 */ int NumLegoParts;
    /* 0x248 */ int MinLegoPickups;
    /* 0x24c */ int MaxLegoPickups;
    /* 0x250 */ int InstantCollect;
    /* 0x254 */ int NumZamorspheres[6];
    /* 0x26c */ int LegoMaskPickup;
    /* 0x270 */ int BossKamikazee;
    /* 0x274 */ float HealthPickupChance;
    /* 0x278 */ int SfxIdFootSteps[11];
    /* 0x2a4 */ unsigned int NoShockwaveImpulse : 1;
    unsigned int DropLegoOnDamage : 1;
    unsigned int AbilityTarget : 1;
    unsigned int AutoConstractOffPath : 1;
    /* 0x2a8 */ unsigned int IsBoss;
    /* 0x2ac */ unsigned int IsBossMask;
    /* 0x2b0 */ unsigned int IsFriendly; /* SetRadarFriendly writes it */
    /* 0x2b4 */ float AutoConstractTime;
    /* 0x2b8 */ char *RigidExplosionName[5];
    /* 0x2cc */ int RigidExplosionId;
    /* 0x2d0 */ CREATUREFXDATA ShieldVFX;
    /* 0x2d8 */ CREATUREFXDATA ShieldHitVFX;
    /* 0x2e0 */ CREATUREFXDATA DeathVFX;
    /* 0x2e8 */ CREATUREFXDATA DeathSFX;
    /* 0x2f0 */ CREATUREFXDATA HitSFX;
    /* 0x2f8 */ CREATUREFXDATA MutterSFX;
    /* 0x300 */ CREATUREFXDATA BounceSFX;
    /* 0x308 */ int ShieldPoi;
    /* 0x30c */ int Anims[4][21];
    /* 0x45c */ int Pois[3];
    /* 0x468 */ int Joints[3];
    /* 0x474 */ JUMPDATA *Jumps[2];
    /* 0x47c */ int NumJumps;
    /* 0x480 */ HITANIM HitAnims[4];
    /* 0x4c0 */ int NumHitAnims;
    /* 0x4c4 */ DEATHANIM DeathAnims[5];
    /* 0x550 */ int NumDeathAnims;
    /* 0x554 */ int CharWallViewType;
    /* 0x558 */ float CharWallHeightOffset;
    /* 0x55c */ float CharWallCamDist;
    /* 0x560 */ struct chardef_s *CharDef;
    /* 0x564 */ int id;
    /* 0x568 */ int LoadType;
    char pad_56c[4];
    /* 0x570 */ CREATUREATTACKDATA Attacks[8];
    /* 0x730 */ CHARGEATTACKDATA ChargeAttack;
    char pad_74c[4];
    /* 0x750 */ float GlassFadeTime;
    /* 0x754 */ float GlassColR;
    /* 0x758 */ float GlassColG;
    /* 0x75c */ float GlassColB;
    /* 0x760 */ int MoveFn[4]; /* a member function pointer */
    /* 0x770 */ int MoveAnimFn[4]; /* a member function pointer */
    /* 0x780 */ VARIPTR MemStart;
    /* 0x784 */ VARIPTR MemEnd;
    /* 0x788 */ int DiffRemapIndxA;
    /* 0x78c */ int DiffRemapIndxB;
    /* 0x790 */ char *BossMask; /* PS2: BossIconName, the boss's health icon's name */
    /* 0x794 */ int NoShadow;
    /* 0x798 */ POIDODAMAGEDATA *BossContactDamage;
    char pad_79c[4];
};

/* What a character's appdata holds (PS2: CREATUREAPPDATA); see CreatureSounds. */
/* A creature's attached sounds (PS2: CreatureSounds). */
struct CreatureSounds {
    /* 0x0 */ int NumSounds;
    /* 0x4 */ short *Sounds;
    void AttachSounds(short *SoundIds, short NumSoundIds, VARIPTR *Mem, VARIPTR End);
    void LoadSounds();
};

struct CREATUREAPPDATA {
    /* 0x0 */ CreatureSounds m_sounds;
};

/* The creature data table (PS2: CreatureData CData). The config parser's callbacks and
 * tables are file statics of creaturedata.cpp. */
struct CreatureData {
    /* 0x000 */ creaturedata_s *m_CData[96];
    /* 0x180 */ int m_NumCData;
    /* 0x184 */ int AF_JUMP;
    /* 0x188 */ int AF_DONTDRAWGUN;
    /* 0x18c */ int AF_LOCKED;

    static CREATUREANIMINFO m_Anims[21];
    static CreatureData *m_ParThis;
    static int ms_iQuitParser;

    CreatureData() {
        m_ParThis = this;
    }
    int ReadCData(char *name);
    static void xCreature(NUFPAR *Fp);
    void Initialise();
    creaturedata_s *GetCData(char *name);
    int GetID(char *name);
    creaturedata_s *GetCData(int id) {
        if (id >= 0) {
            return m_CData[id];
        }
        return NULL;
    }
    void FixUpCreatureData(creaturedata_s *CData);
    int GetAnimIdFromName(char *name);
    void ReleaseLevelCreatures();
    void LoadLevelCreatures();
    static void *AppDataAlloc();
    static void AppDataParse(NUFPAR *fp, struct chardef_s *cd);
    static void ReadPoiAttackList(NUFPAR *fp, struct charanimpoiinfo_s *poiinfo, int slot);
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
struct instNUGCUTSCENE_s;
struct AIMESSAGE;
struct PUZZLEREFCUTSCENES;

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

/* The puzzles an instanced reference puzzle made (PS2: PUZZLESFROMREF, 0xc8). */
struct PUZZLESFROMREF {
    PUZZLE *child[50];
};

/* The cutscene instances a reference puzzle's segment plays (PS2: PUZZLEREFCUTSCENES, 0x28; the PC's, 0x30). */
struct PUZZLEREFCUTSCENES {
    instNUGCUTSCENE_s *RefCuts[6];
    PUZZLESEGMENT *CurOwner[6]; /* the PC clears six (PS2: [4]) */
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
    /* 0x000 */ TargetInfo Trigger;
    char pad_58[8];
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
    /* 0x118 */ instNUGCUTSCENE_s *ICut;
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

    /* The empty function folded into 0x5af030 (declared only; levelmgr.cpp aliases it). */
    void DebugDraw();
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
/* The config reader's shared helpers (readcfg; 0x49f7d0, 0x49f810, 0x49fab0). */
char *readcfgStringAlloc(char *String);
char *readcfgStringAllocBuff(char *String, VARIPTR *Buff, VARIPTR End);
void readcfgInclude(NUFPAR *Fp);
void readcfgIncludeCtx(NUFPAR *Fp, void *Data);
/* The main CFG table's keyword handlers in the other files (readcfg.cpp's thunks call them). */
void DefineLevel(NUFPAR *Fp);
void DefineLevelsAvail(NUFPAR *Fp);
void DefineGlobal(NUFPAR *Fp);
void DefineUnlockBonus(NUFPAR *Fp);
void DefineUpgradeStuff(NUFPAR *Fp);
void DefineWeaponStuff(NUFPAR *Fp);
void DefineCharacterAttribs(NUFPAR *Fp);

int ChangeLevel(int NextSlot, int FEndStart);
void ChangeLevel(char *Name, int FEndStart);
int FindLevelByName(char *name);

#endif
