#ifndef SHOOTABLE_H
#define SHOOTABLE_H

#include "support.h"

/* game/levelmgr.cpp's shootables: the level config's description of one (PS2:
 * SHOOTABLEINIT). Split from lev.h so that levelmgr.h can hold one by value. */

struct SHOOTABLE;
struct PUZZLE;
struct PUZZLESEGMENT;
struct EditorObject;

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


struct instNUGCUTSCENE_s;

/* What the editor wraps a level object in (PS2: EditorObject, vtable-based; the PC's slots are
 * the PS2's minus the leading one). Only called through the shootables' arrays, never built here.
 * Slot 0 is the destructor; the slots are NuSpecial wrappers. */
struct EditorObject {
    virtual ~EditorObject();
    virtual NUHSPECIAL *GetNuHSpecial();
    virtual int Exists();
    virtual char *GetName();
    virtual int GetNumMtls();
    virtual NUMTL *GetMtl(int i);
    virtual int GetVisibility();
    virtual void SetVisibility(int Visible);
    virtual int GetCollision();
    virtual void SetCollision(int Collision);
    virtual float GetRadius();
    virtual NUMTX *GetMatrix();
    virtual void SetMatrix(NUMTX *Mtx);
    virtual NUMTX *GetDrawMatrix();
    virtual void SetDrawMatrix(NUMTX *Mtx);
    virtual NUVEC *GetPosition();
    virtual void SetPosition(NUVEC *Pos);
    virtual NUVEC *GetDrawPosition();
    virtual void SetDrawPosition(NUVEC *Pos);
    virtual void Render();
    virtual void RenderAt(NUMTX *Mtx);
    int Type;
};

enum parenttype {
    PARENT_NULL = 0,
    PARENT_SHOOTABLE = 1,
    PARENT_SHOOTABLEINIT = 2,
    PARENT_PUZZLESEGMENT = 3,
    PARENT_PUZZLE = 4,
    PARENT_PLAYER = 5,
    PARENT_CREATURE = 6,
    PARENT_CONTEXTMOVE = 7
};

/* What owns a thing (the pointer's type depends on Type: PS2 PARENTPNTR is a union). */
struct ParentData {
    parenttype Type;
    void *Pntr;
};

struct TargetInfo;
/* Called when a target is damaged (PS2: TARGETDAMAGEFN, parameters unknown there; the PC
 * call in CollideContactDamageTargets passes seven). */
typedef void (*TARGETDAMAGEFN)(TargetInfo *Target, int Damage, int Flags, int Id, TargetInfo *Aggressor, int B, VuVec *Impulse);

/* What can be aimed at (PS2: TargetInfo, 0x60; the PC's is 0x58, which shifts everything
 * after it in SHOOTABLE by -8). */
struct TargetInfo {
    /* 0x00 */ float Radius;
    /* 0x04 */ float RadiusSqr;
    /* 0x08 */ float RadiusYScale;
    /* 0x0c */ float MaxTargetRange;
    /* 0x10 */ float ExtraWidth;
    /* 0x14 */ int NumSubTargets;
    /* 0x18 */ VuVec *RadiusVec;
    /* 0x1c */ VuVec *Min;
    /* 0x20 */ VuVec *Max;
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
    /* 0x3c */ TARGETDAMAGEFN DamageFn;
    /* 0x40 */ void *DamageFnDataParent;
    /* 0x44 */ int type;
    /* 0x48 */ PUZZLESEGMENT *Constraction;
    /* 0x4c */ SHOOTABLE *Shootable;
    /* 0x50 */ ParentData Parent;
};

/* A growing shootable's cutscene bank (PS2: SPLINEGROWABLE, 0x40). */
struct SPLINEGROWABLE {
    int location;
    instNUGCUTSCENE_s *icut[12];
    VuMtx *EndMtx;
    unsigned char started;
    float delaytimer;
};

/* A shootable object in the level (PS2: SHOOTABLE, 0x130; the PC's is 0x128 padded). */
struct SHOOTABLE {
    /* 0x000 */ VuMtx Mtx;
    /* 0x040 */ VuVec TargetMin;
    /* 0x050 */ VuVec TargetMax;
    /* 0x060 */ TargetInfo Target;
    /* 0x0b8 */ int NumOriginalObj;
    /* 0x0bc */ int NumReplacementObj;
    /* 0x0c0 */ int TargetObjIndx;
    /* 0x0c4 */ EditorObject **OriginalObj;
    /* 0x0c8 */ EditorObject **ReplacementObj;
    /* 0x0cc */ instNUGCUTSCENE_s *Cutscene;
    /* 0x0d0 */ instNUGCUTSCENE_s *RebuildCutscene;
    /* 0x0d4 */ SPLINEGROWABLE *RebuildCutsceneBank;
    /* 0x0d8 */ VuMtx *EndMtx;
    /* 0x0dc */ char *Name;
    /* 0x0e0 */ SHOOTABLEINIT *Init;
    /* 0x0e4 */ PUZZLE *FromPuzzle;
    /* 0x0e8 */ PUZZLE *ToPuzzle;
    /* 0x0ec */ PUZZLE *StopByPuzzle;
    /* 0x0f0 */ char *RespawnGoldPuzzleName;
    /* 0x0f4 */ PUZZLE *RespawnGoldPuzzle;
    /* 0x0f8 */ float RespawnTime;
    /* 0x0fc */ short Hits;
    /* 0x0fe */ short RoomId;
    /* 0x100 */ short Active;
    /* 0x102 */ short Triggered;
    /* 0x104 */ float Timer;
    /* 0x108 */ float FlashTimer;
    /* 0x10c */ float WobbleTime;
    /* 0x110 */ float SpawnTimer;
    /* 0x114 */ float SfxRequested;
    /* 0x118 */ int ParticleKey;
    /* 0x11c */ int Vortex : 1;
    int SmartBomb : 1;
    int ReadyToGrow : 1;
    int Growing : 1;
    int Grown : 1;
    int StartedGrowing : 1;
    int ManualDraw : 1;
    int Flash : 1;
    int SpecialCase : 1;
    int Constract : 1;
    int NoRaycast : 1;
    int S2CLoop : 1;
    int S2CLoopCnt : 4;
    /* 0x120 */ int Rebuilding;
};

#endif
