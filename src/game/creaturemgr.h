#ifndef CREATUREMGR_H
#define CREATUREMGR_H

extern "C" {
#include "nutypes.h"
#include "numtl.h"
}
#include <string.h>
#include "DynoSDK/VuVec.h"
#include "things.h"
#include "creature.h"

/* game/creaturemgr.cpp (PC 0x419ad0-0x41d330; PS2: Bionicle.ps2/creaturemgr.cpp). Names
 * and layouts are the PS2 prototype's (orig/ps2proto/stdump/types.h); the PC's CreatureManager
 * is the PS2's with the vtable first, 32 glass materials instead of 16, and is 0x23a4 bytes
 * (Boss creature at 0x2398). */

struct AIMESSAGE;
#ifdef __clang__
typedef struct AIAREA_s AIAREA; /* the port builds: aisys.h's (ai/aisys/aiobj.h), which PLAYER_IN_AREA reads */
#else
struct AIAREA;
#endif
struct SHOOTABLE;
struct PUZZLE;
struct contextmovedata_s;
class GUIIcon;
struct AISYS_s;
struct AIGROUP_s;
struct AIPATHINFO_s;
struct BIOSPLINE;

/* What a creature set's switch watches (PS2: CreatureSwitch; 0x1c bytes). */
struct CreatureSwitch {
    /* 0x00 */ AIMESSAGE *Message;
    /* 0x04 */ AIAREA *Area;
    /* 0x08 */ SHOOTABLE *Shootable;
    /* 0x0c */ PUZZLE *Puzzle;
    /* 0x10 */ contextmovedata_s *Context;
    /* 0x14 */ int SetId;
    /* 0x18 */ int Val;

    CreatureSwitch() {
        Message = NULL;
        Area = NULL;
        Shootable = NULL;
        Puzzle = NULL;
        Context = NULL;
        SetId = 0;
        Val = 0;
    }
    int GetState();
    void GetName(char *name, int len);
};

/* A set of creatures that activate, respawn and deactivate together (PS2: CreatureSet; 0x64 bytes). */
struct CreatureSet {
    /* 0x00 */ char NumAlive;
    /* 0x01 */ char NumActive;
    /* 0x02 */ char NumWaiting;
    /* 0x03 */ char NumRespawn;
    /* 0x04 */ char MaxAlive;
    /* 0x05 */ char MaxRespawn;
    /* 0x06 */ char TotalMembers;
    /* 0x07 */ unsigned char State : 2;
    unsigned char Respawn : 1;
    unsigned char RespawnFilling : 1;
    unsigned char RespawnOnEmpty : 1;
    unsigned char bRespawnOffScreen : 1;
    unsigned char PortalCheck : 1;
    /* 0x08 */ float fRespawnOffScreenRangeXZ;
    /* 0x0c */ float fResumeRangeXZ;
    /* 0x10 */ CreatureSwitch ActivationSwitch;
    /* 0x2c */ CreatureSwitch DeactivationSwitch;
    /* 0x48 */ CreatureSwitch RespawnSwitch;

    void Update();
    CreatureSet() {
        Reset();
    }
    int GetNumActive();
    int GetNumRespawned();
    int GetNumAlive();
    __inline int GetNumCreatures();
    int CanRespawn();

    /* The state the manager's Reset puts every set in. */
    void Reset() {
        NumAlive = 0;
        NumRespawn = 0;
        MaxAlive = 0;
        MaxRespawn = 0;
        State = 0;
        Respawn = 1;
        RespawnFilling = 0;
        RespawnOnEmpty = 0;
        bRespawnOffScreen = 0;
        fRespawnOffScreenRangeXZ = 3.0f;
        fResumeRangeXZ = -1.0f;
    }
};

/* Two areas' occupancy as a message (PS2: CreatureMsgCont; 0x20 bytes). */
struct CreatureMsgCont {
    union {
        struct {
            unsigned int bPrevState1 : 1;
            unsigned int bPrevState2 : 1;
            unsigned int bStickyState1 : 1;
            unsigned int bStickyState2 : 1;
        };
        /* 0x00 */ unsigned int iFlags;
    };
    /* 0x04 */ AIAREA *mpArea1;
    /* 0x08 */ AIAREA *mpArea2;
    /* 0x0c */ int iMode;
    /* 0x10 */ char mcMessage[16];

    CreatureMsgCont() {
        mpArea1 = NULL;
        mpArea2 = NULL;
        iMode = 0;
        iFlags = 0;
        memset(mcMessage, 0, sizeof(mcMessage));
    }
    void Process();
    void Reset() {
        mpArea1 = NULL;
        mpArea2 = NULL;
        iMode = 0;
        iFlags = 0;
        memset(mcMessage, 0, sizeof(mcMessage));
    }
};

struct CREATUREINFO {
    /* 0x0 */ unsigned char Dead : 1;
    unsigned char Suspended : 1;
    unsigned char Group : 1;
    /* 0x1 */ char RoomId;
    /* 0x2 */ short NumRespawn;
    /* 0x4 */ short Health;
    /* 0x8 */ float NextCheckTime;
    /* 0xc */ Creature *cr;
};

struct CREATURESHAREDINFO {
    /* 0x0 */ int NumActive;
    /* 0x4 */ int NumAttacking;
};

struct CREATUREGLASSMTL {
    /* 0x0 */ NUMTL *Mtl;
    /* 0x4 */ int Used;
};

// VTABLE: BIONICLE 0x5c9210
struct CreatureManager : Thing {
    /* 0x0008 */ CreatureList m_Creatures;
    /* 0x0014 */ CreatureSet m_CreatureSets[33];
    /* 0x0cf8 */ CreatureMsgCont m_MsgCont[8];
    /* 0x0df8 */ unsigned __int64 m_LOSTable[48];
    /* 0x0f78 */ Creature *m_LOSCreatures[2];
    /* 0x0f80 */ int KamikazeeActive;
    /* 0x0f84 */ float KamikazeeTime;
    /* 0x0f88 */ int m_LOSPath;
    /* 0x0f8c */ int m_LOSNode;
    /* 0x0f90 */ int m_LOSLocatorGroup;
    /* 0x0f94 */ int m_LOSLocatorIx;
    /* 0x0f98 */ CREATUREINFO m_CreatureInfo[256];
    /* 0x1f98 */ CREATURESHAREDINFO m_SharedInfo[96];
    /* 0x2298 */ CREATUREGLASSMTL m_CreatureGlassMtls[32];
    /* 0x2398 */ Creature *BossCreature;
    /* 0x239c */ GUIIcon *BossMaskIcon;
    /* 0x23a0 */ int FrameCreatureDeaths;

    static NUMTL *m_CreatureHitMtl;
    static NUMTL *m_CreatureGlassMtlPool[32];

    virtual int RemoveDependancies(int DepType, bh_intptr_t Id);
    virtual void Reset();
    CreatureManager();
    virtual ~CreatureManager();
    static void Initialise(VARIPTR *Buffer, VARIPTR BufferEnd);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Render(int Param);
    virtual void PostFxRender(int Param);
    virtual void PostRender(int Param);
    virtual void Slot30();
    virtual void Display();

    Creature *FindNamedCreature(char *name);
    void ReleaseGlassMtl(NUMTL *mtl);
    void SetAttackStatus(Creature *cre, int AmAttacking);
    void SetBossCreature(Creature *c);
    void InitAICreatures(AISYS_s *aisys);
    Creature *NewCreature(int id);
    Creature *AddDynamicCreature(int id, VuVec &pos, int yrot, char *scriptname, AIPATHINFO_s *pathinfo, AIGROUP_s *group, int set_on_surface, int creature_set);
    Creature *AddDynamicSplineCreature(int id, char *scriptname, AIGROUP_s *group, BIOSPLINE *spline, VuVec *offset);
    int GetNumAttackers(Creature *cre);
    int GotLOS(Creature *a, Creature *b);
    void SetLOS(Creature *cr0, Creature *cr1, int b);
    CreatureMsgCont *GetMsgCont();
    NUMTL *GetGlassMtl();
    Creature *GetCreById(int id);

    /* The set accessors the AI conditions use: out-of-range set numbers read as 0. */
    int CreatureSet_NumAlive(int set) {
        if (set > 0 && set < 33) {
            return m_CreatureSets[set].GetNumAlive();
        }
        return 0;
    }
    int CreatureSet_NumActive(int set) {
        if (set > 0 && set < 33) {
            return m_CreatureSets[set].GetNumActive();
        }
        return 0;
    }
    int CreatureSet_NumRespawned(int set) {
        if (set > 0 && set < 33) {
            return m_CreatureSets[set].GetNumRespawned();
        }
        return 0;
    }
    int CreatureSet_CanRespawn(int set) {
        if (set > 0 && set < 33) {
            return m_CreatureSets[set].CanRespawn();
        }
        return 0;
    }
    int CreatureSet_IsEmpty(int set) {
        if (set > 0 && set < 33) {
            return m_CreatureSets[set].NumAlive == 0;
        }
        return 0;
    }
    int CreatureSet_IsFull(int set) {
        if (set > 0 && set < 33) {
            CreatureSet *cs = &m_CreatureSets[set];
            return cs->NumAlive == cs->TotalMembers;
        }
        return 0;
    }
    void KamikazeeCreatures();
    void ProcessCreatureLOS();
    void ProcessCreatureSFX(AISYS_s *aisys);
    void ProcessOnPlayerDeath();
    void ProcessNodeLOS();
    void ProcessLocatorLOS();
    void ProcessPush();
    void ManageAICreatures(AISYS_s *aisys);
    int CreatureSet_GetState(int set);
    void RemoveCreature(Creature *cr);
};

extern CreatureManager *theCreatureManager;

#endif
