#ifndef SHOOTABLE_H
#define SHOOTABLE_H

#include "support.h"

/* game/levelmgr.cpp's shootables: the level config's description of one (PS2:
 * SHOOTABLEINIT). Split from lev.h so that levelmgr.h can hold one by value. */

struct SHOOTABLE;
struct PUZZLE;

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

#endif
