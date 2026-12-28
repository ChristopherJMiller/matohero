#ifndef CREATURE_H
#define CREATURE_H

extern "C" {
#include "nutypes.h"
#include "numemblk.h"
#include "numath.h"
#include "nuspecial.h"
}
#include <string.h>
#include "DynoSDK/VuVec.h"
#include "radarmap/radarmap.h"
#include "things.h"

/* game/creature.cpp (PS2: Bionicle.ps2/creature.cpp): the creature class. Only what
 * creaturemgr.cpp touches is spelled out; the PC's layout is the PS2's up to 0x2c0-ish and
 * then differs (the flags word at PS2 0xf10 is at 0xf20 on the PC; Boss is bit 2 of the
 * word at 0xf24). */

struct TerrainCharacter;
#ifdef __clang__
/* The port builds hold the TerrainCharacter itself (TerrCharMem below), the AI's APIOBJECT and AIPACKET
 * (apiobj, ai), the AILOCATORs, the TargetInfo and the RTLDATA. */
#include "terrchartype.h"
#include "ai/aisys/aiobj.h"
#include "shootable.h" /* TargetInfo (Target) */
extern "C" {
#include "rtl/rtl.h" /* RTLDATA (RtlDataMem) */
}
/* A member of Creature's placed on FIELD of TYPE, or at OFF, in the union it is in (each in a struct of its
 * own, after that many bytes). */
#define BH_CREATURE_AT(TYPE, FIELD, DECL) BH_CREATURE_AT_OFF(__builtin_offsetof(TYPE, FIELD), DECL)
#define BH_CREATURE_AT_OFF(OFF, DECL) struct { char BH_CREATURE_CAT(bh_at_, __LINE__)[OFF]; DECL; }
#define BH_CREATURE_CAT(a, b) BH_CREATURE_CAT2(a, b)
#define BH_CREATURE_CAT2(a, b) a##b
#endif
struct rtldata_s;
typedef rtldata_s RTLDATA;
struct RigidBody;
struct TargetInfo;

struct BIOSPLINE; /* in support.h */
struct creaturedata_s; /* in lev.h */
struct AISYS_s;
struct AIPACKET_s;
struct APIOBJECT_s;
struct AIPATHINFO_s;
struct AIGROUP_s;

/* One queued animation or state (PS2: ANIMENTRY). */
struct ANIMENTRY {
    /* 0x00 */ int type; /* 0: an animation (set, id), 1: a state */
    /* 0x04 */ int set;
    /* 0x08 */ int id;
    /* 0x0c */ int priority;
    /* 0x10 */ int flags;
    /* 0x14 */ float expires;
};

struct charinst_s;
typedef charinst_s CHARINST;
struct charanimpoiinfo_s;
typedef charanimpoiinfo_s CHARANIMPOIINFO;
struct CREATUREATTACKDATA;

/* A creature's queue of requested animations, highest priority first. */
struct CreatureAnimQueue {
    /* 0x000 */ ANIMENTRY entries[16];
    /* 0x180 */ int count;

    void PushRaw(int type, int set, int id, int flags, float expires, int priority);
    void PushAnim(int set, int id, int flags, float expires, int priority);
    void PushState(int state, int id, int flags, float expires, int priority);
    void Remove(int id);
    void RemoveExpired();
    int Exists(int id);
    void Process(creaturedata_s *cdata, charinst_s *inst);
};

/* game/creature.cpp (PS2: Bionicle.ps2/creature.cpp): the creature class. Offsets are the
 * PC's: the PS2's up to 0x43c, +4 around the body, and +0x10 from the terrain character
 * (0x5e0) on. Only what is used is spelled out. */

/* A creature's AI pad: what the AI asks the creature to do this frame (PS2: CREATUREPAD). */
struct CREATUREPAD {
    /* 0x00 */ VuVec movedir;
    /* 0x10 */ VuVec facedir;
    /* 0x20 */ float speed;
    /* 0x24 */ int attacks;
    /* 0x28 */ int jump : 1;
    int strafe : 1;
    int defend : 1;
    int aijump : 1;
    int aijumphigh : 1;
    int aijumplong : 1;
    char pad_2c[4];
};

/* A creature's attack state (PS2: ATTACKINFO, 0x40 bytes). */
struct ATTACKINFO {
    /* 0x00 */ VuVec FirePos;
    /* 0x10 */ VuVec FireAcc1;
    /* 0x20 */ VuVec FireAcc2;
    /* 0x30 */ int Attack : 1;
    int Initialise : 1;
    /* 0x34 */ int ShotsFired;
    /* 0x38 */ float StartTime;
    /* 0x3c */ float FireTime;
};

/* A creature's hit target description (PS2: SUBTARGET, 0x48 bytes). */
struct SUBTARGET {
    /* 0x00 */ char *Name;
    /* 0x04 */ float Radius;
    /* 0x08 */ float YScale;
    /* 0x0c */ int InitialHealth;
    /* 0x10 */ int MaxShotDamage;
    /* 0x14 */ int MtlIds[4];
    /* 0x24 */ int NumMtlIds;
    /* 0x28 */ char *MessageName;
    /* 0x2c */ int MessageMode;
    /* 0x30 */ float MessageVal;
    /* 0x34 */ char *ScriptState;
    /* 0x38 */ int ScriptHealthDrop;
    /* 0x3c */ float DamageMultiplyer;
    /* 0x40 */ int HitAnim;
    /* 0x44 */ int DeathAnim;
};

/* One of a creature's hit targets (PS2: HITTARGET, 0xe0 bytes). */
struct HITTARGET {
    /* 0x00 */ struct Creature *Owner;
    /* 0x04 */ SUBTARGET *Data;
    /* 0x08 */ int Health;
    /* 0x0c */ int Active;
    /* 0x10 */ float FlashTime;
    /* 0x14 */ int Enabled;
    char pad_18[0x20 - 0x18];
    /* 0x20 */ VuVec AABBMin;
    /* 0x30 */ VuVec AABBMax;
    /* 0x40 */ VuMtx Mtx;
#ifdef __clang__
    /* 0x80 */ TargetInfo Target; /* the type itself in the port builds (HITTARGET_TARGET) */
#else
    /* 0x80 */ char Target[0x60]; /* TargetInfo */
#endif
};

/* What a contact does to its victim (PS2: POIDODAMAGEDATA, 0x14 bytes). */
struct POIDODAMAGEDATA {
    /* 0x00 */ int DamageAmount;
    /* 0x04 */ int DamageType;
    /* 0x08 */ int DamageHits;
    /* 0x0c */ float DamageDelay;
    /* 0x10 */ float CameraShake;
};

/* A creature's collider description (PS2: COLLIDERDATA, 0x20 bytes). */
struct COLLIDERDATA {
    /* 0x00 */ char *Name;
    /* 0x04 */ float Radius;
    /* 0x08 */ float YScale;
    /* 0x0c */ POIDODAMAGEDATA Damage;
};

/* One of a creature's colliders (PS2: COLLIDER, 0x20 bytes). */
struct COLLIDER {
    /* 0x00 */ struct Creature *Owner;
    /* 0x04 */ COLLIDERDATA *Data;
    /* 0x08 */ int Active;
    /* 0x0c */ int Enabled;
    /* 0x10 */ float Pos[4]; /* a VuVec; the model-space position, then the world one */
};

/* What the point-of-interest parsers keep in a POI's data. */
struct POITARGET {
    char *name;
    int ix;
};

struct POICOLLIDER {
    char *name;
    int ix;
};

struct POIOBJECT {
    char *name;
    NUHSPECIAL obj;
    float start;
    float end;
};

struct POIINCMESSAGE {
    char *name;
    char pad_04[0xc];
    float value;
    char pad_14[4];
};

struct POIATTACK {
    int slot;
    float *list;
};

struct Creature;
struct PUZZLESEGMENT;
struct SHOOTABLE;
struct ABILITYTRIGGER;
struct legostatic_s;
struct DynLegoBlock;
struct GameProgress;

/* One of a creature's look-at joints (PS2: LOOKJOINT; the data is a LOOKJOINTDATA of lev.h). */
struct CREATURELOOKJOINT {
    /* 0x0 */ void *Data;
    /* 0x4 */ short AngX; /* the angles the joint has turned to (eased towards the target) */
    /* 0x6 */ short AngY;
    /* 0x8 */ Creature *Owner;
};

/* One blip of the radar (PS2: RadarBlip, a CSListLink first: next/prev). */
struct RadarBlip {
    RadarBlip *next;
    RadarBlip *prev;
    char pad_08[8];
    VuVec pos;
    float range_sqr;
    short type;
    short colour : 8;
    short critical : 1;
    short unused : 7;

    RadarBlip() {
        next = NULL;
        prev = NULL;
    }
    static NUMEMBLK *memblk; /* the blips' memory block (0x654804) */
};

/* PS2: RadarBlipList (a CSListHeader<RadarBlip>). */
struct RadarBlipList {
    RadarBlip *head;
    RadarBlip *tail;
    int count;

    RadarBlipList() {
        if (this != NULL) {
            head = NULL;
            tail = NULL;
            count = 0;
        }
    }
    void Clear(); /* 0x49efb0: frees every blip */
};

/* The radar (PS2: RadarManager, theRadar, a Thing; radar.cpp has its virtuals, the blip adders
 * are in GuiGame.cpp, the constructor and AddBlipInternal are stubs). */
// VTABLE: BIONICLE 0x5d5620
struct RadarManager : Thing {
    RadarBlipList Blips;
    GameProgress *prog;
    short show_all : 1;
    short suspended : 1;
    short found_hostile : 1;
    short hostiles_nearby : 1;
    short unused : 12;
    short mask_required;
    float m_HostileRange;
    RadarMap radarMap;

    RadarManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
    virtual ~RadarManager();
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    void ClearBlips(); /* 0x49eff0 */
    void AddBlip(Creature *cr);
    void AddBlip(PUZZLESEGMENT *seg);
    void AddBlip(SHOOTABLE *shoot); /* 0x49f2c0 (stub) */
    void AddBlip(ABILITYTRIGGER *trig); /* 0x49f300 (stub) */
    void AddBlip(legostatic_s *mask); /* 0x49f4d0 (LEGOSTATIC) */
    void AddBlip(DynLegoBlock *mask); /* 0x49f5a0 */
    RadarBlip *AddBlipInternal(VuVec *vec, int critical);
};
typedef char RadarManagerCheck_prog[BH_LAYOUT32((int)&((RadarManager *)0)->prog == 0x14) ? 1 : -1];
typedef char RadarBlipCheck_pos[BH_LAYOUT32((int)&((RadarBlip *)0)->pos == 0x10) ? 1 : -1];
typedef char RadarBlipCheck_type[BH_LAYOUT32((int)&((RadarBlip *)0)->type == 0x24) ? 1 : -1];
typedef char RadarManagerCheck_mask[BH_LAYOUT32((int)&((RadarManager *)0)->mask_required == 0x1a) ? 1 : -1];
typedef char RadarManagerCheck_map[BH_LAYOUT32((int)&((RadarManager *)0)->radarMap == 0x20) ? 1 : -1];
extern RadarManager *theRadar;

struct CreatureList;

/* The push velocity: a VuVec with the out-of-line -= (0x405710) that only creaturemgr.cpp
 * calls. It is a subclass because a new member in VuVec itself changes the code of the
 * Dyno contact functions (GetManifoldTerrainBox drops to 91%). */
struct PushVec : VuVec {
    PushVec &operator-=(const VuVec &b);
};

struct Creature {
    /* 0x000 */ Creature *next;
    /* 0x004 */ Creature *prev;
    /* 0x008 */ int m_ok;
    /* 0x00c */ int m_id;
    /* 0x010 */ int m_IsPlayer;
    char pad_014[4];
    /* 0x018 */ unsigned __int64 m_KnowsAbout;
    /* 0x020 */ creaturedata_s *cdata;
#ifdef __clang__
    /* The port builds hold cl's APIOBJECT and AIPACKET as the types themselves (docs/64bit.md 5, step 8), as
     * the PS2 does (apiobj, ai): their fields follow the pointer width. The names cl's layout gives them below
     * are placed on the same fields (BH_CREATURE_AT; cl's offsets in the comments, and on i686, which the checks
     * below hold). cl's declarations are in the #else. */
    char pad_024[4];
    /* 0x028 */ union {
        APIOBJECT apiobj;
        BH_CREATURE_AT(APIOBJECT, objptr, Creature *ApiOwner); /* 0x030 */
        BH_CREATURE_AT(APIOBJECT, ai, void *ApiAi); /* 0x034 */
        BH_CREATURE_AT(APIOBJECT, RADIUS, float ApiRadius); /* 0x038 */
        BH_CREATURE_AT(APIOBJECT, pos, NUVEC ApiPos); /* 0x03c */
        BH_CREATURE_AT(APIOBJECT, min, NUVEC ApiMin); /* 0x048 */
        BH_CREATURE_AT(APIOBJECT, max, NUVEC ApiMax); /* 0x054 */
        BH_CREATURE_AT(APIOBJECT, stuck_time, float StuckTime); /* 0x06c */
        BH_CREATURE_AT(APIOBJECT, flags, unsigned int ApiFlags0); /* 0x070 */
        BH_CREATURE_AT_OFF(__builtin_offsetof(APIOBJECT, flags) + sizeof(unsigned int), unsigned int ApiFlags); /* 0x074 */
        BH_CREATURE_AT(APIOBJECT, viewdistance, float ApiViewDistance); /* 0x07c */
        BH_CREATURE_AT(APIOBJECT, heardistance, float ApiHearDistance); /* 0x080 */
        BH_CREATURE_AT(APIOBJECT, maxviewheight, float ApiMaxViewHeight); /* 0x084 */
        BH_CREATURE_AT(APIOBJECT, minviewheight, float ApiMinViewHeight); /* 0x088 */
        BH_CREATURE_AT(APIOBJECT, yrot, short ApiAngY); /* 0x08c */
        BH_CREATURE_AT(APIOBJECT, player_id, unsigned char ApiType); /* 0x090 */
        BH_CREATURE_AT(APIOBJECT, ground, char ApiGround); /* 0x091 */
        BH_CREATURE_AT(APIOBJECT, dead, char ApiDead); /* 0x092 */
        BH_CREATURE_AT(APIOBJECT, objid, unsigned char ApiId); /* 0x093 */
        BH_CREATURE_AT(APIOBJECT, push_priority, unsigned short ApiPushPriority); /* 0x094 */
        BH_CREATURE_AT(APIOBJECT, priority_pushed_by, short ApiAngZ); /* 0x096 */
    };
    /* 0x0a8 */ union {
        AIPACKET ai;
        void *ai_base_aiscript; /* 0x0a8 */
        BH_CREATURE_AT(AIPACKET, processor.aiscript, char *ai_aiscript); /* 0x0ac */
        BH_CREATURE_AT(AIPACKET, processor.aistate, struct AISTATE_s *ai_aistate); /* 0x0b0 */
        BH_CREATURE_AT(AIPACKET, processor.aiactionlnk, struct nulistlnk_s *ai_aiactionlnk); /* 0x0b4 */
        BH_CREATURE_AT(AIPACKET, processor.scriptparams, float ai_scriptparams[4]); /* 0x0bc */
        BH_CREATURE_AT(AIPACKET, processor.action_pos, NUVEC ai_action_pos); /* 0x120 */
        BH_CREATURE_AT(AIPACKET, apiobj, void *ai_apiobj); /* 0x158 */
        BH_CREATURE_AT(AIPACKET, nearest_opponent, void *ai_nearest_opponent); /* 0x15c */
        BH_CREATURE_AT(AIPACKET, nearest_opponent_range, float ai_nearest_opponent_range); /* 0x160 */
        BH_CREATURE_AT(AIPACKET, working_nearest_opponent, void *ai_working_nearest_opponent); /* 0x164 */
        BH_CREATURE_AT(AIPACKET, working_nearest_opponent_range, float ai_working_nearest_opponent_range); /* 0x168 */
        BH_CREATURE_AT(AIPACKET, opponent, void *ai_opponent); /* 0x16c */
        BH_CREATURE_AT(AIPACKET, opponent_rng, float ai_opponent_rng); /* 0x170 */
        BH_CREATURE_AT(AIPACKET, working_opponent, void *ai_working_opponent); /* 0x174 */
        BH_CREATURE_AT(AIPACKET, working_opponent_rng, float ai_working_opponent_rng); /* 0x178 */
        BH_CREATURE_AT(AIPACKET, knows_about, unsigned __int64 ai_knows_about); /* 0x180 */
        BH_CREATURE_AT(AIPACKET, goalp, NUVEC ai_goalp); /* 0x188 */
        BH_CREATURE_AT(AIPACKET, goalr, float ai_goalr); /* 0x194 */
        BH_CREATURE_AT(AIPACKET, movep, NUVEC ai_movep); /* 0x198 */
        BH_CREATURE_AT(AIPACKET, mover, float ai_mover); /* 0x1a4 */
        BH_CREATURE_AT(AIPACKET, insidenodeix, short ai_insidenodeix); /* 0x1a8 */
        BH_CREATURE_AT(AIPACKET, typemask, unsigned __int64 ai_typemask); /* 0x1b0 */
        BH_CREATURE_AT(AIPACKET, creatdataix, unsigned char AiIndex); /* 0x1b8 */
        BH_CREATURE_AT(AIPACKET, jumpmode, unsigned char ai_x1b9); /* 0x1b9 */
        BH_CREATURE_AT(AIPACKET, current_route, unsigned char ai_current_route); /* 0x1bc */
        BH_CREATURE_AT(AIPACKET, next_route, unsigned char ai_next_route); /* 0x1bd */
        BH_CREATURE_AT(AIPACKET, state, unsigned char ai_state); /* 0x1be */
        BH_CREATURE_AT(AIPACKET, speed, unsigned char ai_x1bf); /* 0x1bf */
        BH_CREATURE_AT(AIPACKET, group, AIGROUP_s *ai_group); /* 0x1d0 */
        BH_CREATURE_AT(AIPACKET, groupix, unsigned char ai_groupix); /* 0x1d4 */
        BH_CREATURE_AT(AIPACKET, column, unsigned char ai_formx); /* 0x1d5 */
        BH_CREATURE_AT(AIPACKET, row, unsigned char ai_formz); /* 0x1d6 */
        BH_CREATURE_AT(AIPACKET, area, void *ai_area); /* 0x1d8 */
        BH_CREATURE_AT(AIPACKET, locator, void *ai_locator); /* 0x1dc */
        BH_CREATURE_AT(AIPACKET, aipos, NUVEC AiLocatorPos); /* 0x1e0 */
        BH_CREATURE_AT(AIPACKET, pathinfo, bh_intptr_t ai_pathinfo[sizeof(AIPATHINFO) / sizeof(bh_intptr_t)]); /* 0x1ec */
        BH_CREATURE_AT(AIPACKET, pathpos, NUVEC ai_pathpos); /* 0x204 */
        BH_CREATURE_AT(AIPACKET, jumptonode, char *ai_x218); /* 0x218 */
        BH_CREATURE_AT(AIPACKET, antinode_timer, int ai_x220); /* 0x220 */
        BH_CREATURE_AT(AIPACKET, respawn_locator, void *ai_respawn_locator); /* 0x244 */
        BH_CREATURE_AT(AIPACKET, facepos, NUVEC *ai_facepos); /* 0x274 */
        BH_CREATURE_AT_OFF(__builtin_offsetof(AIPACKET, facepos) + sizeof(NUVEC *), unsigned int ai_flags); /* 0x278 */
        BH_CREATURE_AT(AIPACKET, capabilities, int ai_abilities); /* 0x284 */
        BH_CREATURE_AT(AIPACKET, n_times_spawned, int ai_n_times_spawned); /* 0x28c */
    };
#else
    char pad_024[0x30 - 0x24];
    /* 0x030 */ Creature *ApiOwner;
    /* 0x034 */ void *ApiAi; /* the APIOBJECT's AI packet (AIPACKET *, at 0xa8 in the creature) */
    /* 0x038 */ float ApiRadius;
    /* 0x03c */ NUVEC ApiPos; /* the APIOBJECT's pos (the object's position for the AI) */
    /* 0x048 */ NUVEC ApiMin;
    /* 0x054 */ NUVEC ApiMax;
    char pad_60[0xc];
    /* 0x06c */ float StuckTime; /* how long it has tried to move without getting anywhere */
    /* 0x070 */ unsigned int ApiFlags0; /* the APIOBJECT's flags (bit 0x4000: set by ResetAICreature) */
    /* 0x074 */ unsigned int ApiFlags; /* the APIOBJECT's flags */
    char pad_78[0x4];
    /* 0x07c */ float ApiViewDistance;
    /* 0x080 */ float ApiHearDistance;
    /* 0x084 */ float ApiMaxViewHeight;
    /* 0x088 */ float ApiMinViewHeight;
    /* 0x08c */ short ApiAngY; /* the APIOBJECT's facing */
    char pad_8e[0x2];
    /* 0x090 */ unsigned char ApiType;
    /* 0x091 */ char ApiGround;
    /* 0x092 */ char ApiDead; /* APIOBJECT.dead */
    /* 0x093 */ unsigned char ApiId; /* the creature's id */
    /* 0x094 */ unsigned short ApiPushPriority; /* APIOBJECT.push_priority */
    /* 0x096 */ short ApiAngZ;
    char pad_98[0x10];
    /* 0x0a8 */ void *ai_base_aiscript; /* ai.processor.base_aiscript */
    /* 0x0ac */ char *ai_aiscript; /* AISCRIPT *: its scriptparams[k].name at 0x18 + 8 * k */
    /* 0x0b0 */ struct AISTATE_s *ai_aistate; /* ai.processor.aistate */
    /* 0x0b4 */ struct nulistlnk_s *ai_aiactionlnk; /* an AIACTION (its link is first) */
    char pad_0b8[0xbc - 0xb8];
    /* 0x0bc */ float ai_scriptparams[4];
    char pad_0cc[0x120 - 0xcc];
    /* 0x120 */ NUVEC ai_action_pos; /* ai.processor.action_pos: the action's position, or three of its
                                      * parameters (Roodaka's jump start, delay and end) */
    char pad_12c[0x158 - 0x12c];
    /* The AI packet's (AIPACKET) tail, from 0xa8 (ai_base_aiscript is its processor's). */
    /* 0x158 */ void *ai_apiobj;
    /* 0x15c */ void *ai_nearest_opponent;
    /* 0x160 */ float ai_nearest_opponent_range;
    /* 0x164 */ void *ai_working_nearest_opponent;
    /* 0x168 */ float ai_working_nearest_opponent_range;
    /* 0x16c */ void *ai_opponent; /* in the AI packet; cleared with Opponent */
    /* 0x170 */ float ai_opponent_rng;
    /* 0x174 */ void *ai_working_opponent;
    /* 0x178 */ float ai_working_opponent_rng;
    char pad_17c[4];
    /* 0x180 */ unsigned __int64 ai_knows_about;
    /* 0x188 */ NUVEC ai_goalp; /* ai.goalp */
    /* 0x194 */ float ai_goalr; /* ai.goalr */
    /* 0x198 */ NUVEC ai_movep; /* ai.movep */
    /* 0x1a4 */ float ai_mover;
    /* 0x1a8 */ short ai_insidenodeix;
    char pad_1aa[0x6];
    /* 0x1b0 */ unsigned __int64 ai_typemask;
    /* 0x1b8 */ unsigned char AiIndex; /* into the AI system's creatures; 0xff for none */
    /* 0x1b9 */ unsigned char ai_x1b9;
    char pad_1ba[0x2];
    /* 0x1bc */ unsigned char ai_current_route;
    /* 0x1bd */ unsigned char ai_next_route;
    /* 0x1be */ unsigned char ai_state;
    /* 0x1bf */ unsigned char ai_x1bf;
    char pad_1c0[0x10];
    /* 0x1d0 */ AIGROUP_s *ai_group;
    /* 0x1d4 */ unsigned char ai_groupix; /* its place in the group's members */
    /* 0x1d5 */ unsigned char ai_formx; /* the creature's place in its group's formation */
    /* 0x1d6 */ unsigned char ai_formz;
    char pad_1d7[1];
    /* 0x1d8 */ void *ai_area; /* ai.area (AIAREA *) */
    /* 0x1dc */ void *ai_locator; /* ai.locator (AILOCATOR *) */
    /* 0x1e0 */ NUVEC AiLocatorPos; /* ailocator.pos */
    /* 0x1ec */ bh_intptr_t ai_pathinfo[6]; /* AIPATHINFO */
    /* 0x204 */ NUVEC ai_pathpos; /* ai.pathpos */
    char pad_210[0x218 - 0x210];
    /* 0x218 */ char *ai_x218; /* an APIOBJECT (its pos at +4) */
    char pad_21c[4];
    /* 0x220 */ int ai_x220;
    char pad_224[0x244 - 0x224];
    /* 0x244 */ void *ai_respawn_locator; /* ai.respawn_locator (AILOCATOR *) */
    char pad_248[0x274 - 0x248];
    /* 0x274 */ NUVEC *ai_facepos; /* ai.facepos */
    /* 0x278 */ unsigned int ai_flags; /* bit 7: aicreat flag 1; bit 17 set on reset */
    char pad_27c[0x284 - 0x27c];
    /* 0x284 */ int ai_abilities;
    char pad_288[0x4];
    /* 0x28c */ int ai_n_times_spawned; /* ai.n_times_spawned */
    char pad_290[0x2a0 - 0x290];
#endif
#ifdef __clang__
    /* 0x2a0 */ AILOCATOR AiLocatorMem; /* the type itself in the port builds (CREATURE_LOCATOR): 0x3c bytes on
                                      * i686, 0x48 on x86_64 (PS2: ailocator) */
#else
    /* 0x2a0 */ char AiLocatorMem[0x3c]; /* AILOCATOR (PS2: ailocator) */
#endif
    /* 0x2dc */ void *aispline; /* BIOSPLINE * */
#ifdef __clang__
    /* 0x2e0 */ RTLDATA RtlDataMem; /* the type itself in the port builds (CREATURE_RTL): 0x144 bytes on i686,
                                   * 0x178 on x86_64 (PS2: rtl) */
#else
    /* 0x2e0 */ char RtlDataMem[0x144]; /* RTLDATA (PS2: rtl) */
#endif
    /* 0x424 */ int field_424;
    /* 0x428 */ int room_id;
    /* 0x42c */ int on_screen;
    /* 0x430 */ int Set; /* the creature set it belongs to */
    /* 0x434 */ float LastTimeDamaged;
    /* 0x438 */ float LastTimeTargeted;
    /* 0x43c */ charinst_s *CharInst;
    /* 0x440 */ VuMtx *EvalMtxArray;
    /* 0x444 */ unsigned short EvalLayerMask;
    char pad_446[0xa];
    /* 0x450 */ NUVEC AABBMin;
    char pad_45c[0x4];
    /* 0x460 */ NUVEC AABBMax;
    char pad_46c[0x4];
    /* 0x470 */ VuMtx RenderMtx;
    /* 0x4b0 */ VuVec JitterVec;
    /* 0x4c0 */ VuVec HaloPos;
    /* 0x4d0 */ VuMtx ReflectionMtx;
    /* 0x510 */ VuVec RootMove;
    /* 0x520 */ VuVec RootOldPos[2];
    /* 0x540 */ VuMtx MagnetisedMtx;
    /* 0x580 */ float RootAnimTime[2];
    /* 0x588 */ int RootAnimState[2];
    /* 0x590 */ CREATUREPAD CPad;
    /* 0x5c0 */ struct numtl_s *GlassMtl[2];
    /* 0x5c8 */ float GlassAlpha;
    /* 0x5cc */ float GlassDisabledTime;
    /* 0x5d0 */ RigidBody *Body;
    char pad_5d4[0x5e0 - 0x5d4];
    /* 0x5e0 */ union {
#ifdef __clang__
        /* The type itself in the port builds (docs/64bit.md 3.2): its size and fields follow the pointer
         * width, where cl's 0x210 bytes fit i686 only. CREATURE_TERRCHAR(cr) is its address in both. */
        TerrainCharacter TerrCharMem;
#else
        __declspec(align(16)) char TerrCharMem[0x210]; /* TerrainCharacter */
#endif
        /* The player's code reads these of it as its own members (FPSPlayer is the only user):
         * offsets within the TerrainCharacter (the PC's player offsets minus 0x5f0). */
        struct {
#ifdef __clang__
            /* The same fields, placed by the TerrainCharacter's own offsets (the same numbers on i686). */
            char pad_t00[__builtin_offsetof(TerrainCharacter, OnGround)];
            int TerrEdgeFlag; /* OnGround, tested as an int */
            char pad_t84[__builtin_offsetof(TerrainCharacter, TerrainType) - __builtin_offsetof(TerrainCharacter, OnGround) - sizeof(int)];
            int TerrainType;
            char pad_t98[__builtin_offsetof(TerrainCharacter, HitFlags) - sizeof(unsigned int) - __builtin_offsetof(TerrainCharacter, TerrainType) - sizeof(int)];
            unsigned int unk690 : 2; /* the unit before HitFlags: RequiresHeight, CanWalkOnWalls */
            unsigned int ClimbWallMode : 1;
            unsigned int WalkWaterMode : 1;
            unsigned int WalkFireMode : 1;
            char pad_t0a4[__builtin_offsetof(TerrainCharacter, RadiusVec) + sizeof(float) - __builtin_offsetof(TerrainCharacter, HitFlags)];
            float TerrRadiusVecY; /* RadiusVec.y */
            char pad_t148[__builtin_offsetof(TerrainCharacter, RadiusOffset) - __builtin_offsetof(TerrainCharacter, RadiusVec) - sizeof(float)];
            float TerrRadiusOffsetY; /* RadiusOffset.y */
#else
            char pad_t00[0x80];
            int TerrEdgeFlag; /* 0x80, tested as an int */
            char pad_t84[0x94 - 0x84];
            int TerrainType; /* 0x94 */
            char pad_t98[0xa0 - 0x98];
            unsigned int unk690 : 2;
            unsigned int ClimbWallMode : 1;
            unsigned int WalkWaterMode : 1;
            unsigned int WalkFireMode : 1;
            char pad_t0a4[0x144 - 0xa4];
            float TerrRadiusVecY; /* RadiusVec.y */
            char pad_t148[0x154 - 0x148];
            float TerrRadiusOffsetY; /* RadiusOffset.y */
#endif
        };
    };
    /* 0x7f0 */ VuMtx FacingMtx;
    /* 0x830 */ float AngVelY;
    /* 0x834 */ short Facing;
    /* 0x836 */ short RotY;
    /* 0x838 */ short FacingGoal;
    /* 0x83a */ short LookAng;
    /* 0x83c */ CREATURELOOKJOINT LookJoints[4];
    /* 0x86c */ short AnimTurn;
    /* 0x86e */ short AnimTurnPrev;
    /* 0x870 */ PushVec PushVel;
#ifdef __clang__
    /* 0x880 */ TargetInfo Target; /* the type itself in the port builds (CREATURE_TARGET): 0x58 bytes on i686,
                                    * 0x90 on x86_64, where cl's 0x60 fit i686 only */
#else
    /* 0x880 */ char Target[0x60]; /* TargetInfo */
#endif
    /* 0x8e0 */ VuMtx TargetMtx; /* its translation is at 0x910 */
    /* 0x920 */ HITTARGET *HitTargets;
    /* 0x924 */ COLLIDER *Colliders;
    /* 0x928 */ Creature *LastHitBy;
    char pad_92c[0x4];
    /* 0x930 */ VuVec LastHitVec;
    /* 0x940 */ float TimeLastHit;
    /* 0x944 */ float TimeLastShotAt;
    /* 0x948 */ float TimeLastTargeted;
    /* 0x94c */ float DamageFlashTime;
    /* 0x950 */ int DamageFlashHits;
    /* 0x954 */ Creature *KilledBy;
    /* 0x958 */ float DeathTime;
    /* 0x95c */ int DeathFallMode;
    /* 0x960 */ int DeathAnimState;
    /* 0x964 */ float DeathCycleTime;
    /* 0x968 */ CreatureAnimQueue AnimQueue;
    /* 0xaec */ int AnimSet;
    /* 0xaf0 */ int AnimSetAuto;
    /* 0xaf4 */ int TeamId;
    /* 0xaf8 */ float ConstractionProgress;
    /* 0xafc */ int Health;
    /* 0xb00 */ int MaxHealth;
    /* 0xb04 */ int MinHealth;
    char pad_b08[0x8];
    /* 0xb10 */ float InvulnerableTime;
    /* 0xb14 */ int AttackMode;
    /* 0xb18 */ BIOSPLINE *FollowingSpline;
    char pad_b1c[0x44];
    /* 0xb60 */ ATTACKINFO AttackInfo[8];
    /* 0xd60 */ VuVec AttackPos;
    /* 0xd70 */ float AIGravityAccel;
    /* 0xd74 */ float FallSpeedCap;
    /* 0xd78 */ float JumpTime;
    /* 0xd7c */ int JumpRatio;
    /* 0xd80 */ NUVEC *JumpToPos;
    /* 0xd84 */ struct JUMPDATA *JumpData;
    /* 0xd88 */ int Bounce;
    /* 0xd8c */ float CruisingHeight;
    /* 0xd90 */ float CruisingHeightBob;
    /* 0xd94 */ float TargetFlyingHeight;
    /* 0xd98 */ int MovementMode;
    /* 0xd9c */ int ContextMove;
    /* 0xda0 */ int ContextStage;
    char pad_da4[0xc];
    /* 0xdb0 */ VuVec AimUp; /* starts as v010 */
    char pad_dc0[0x10];
    /* 0xdd0 */ VuVec TargVel;
    /* 0xde0 */ void *HiddenNode; /* AIPATHNODE * */
    /* 0xde4 */ Creature *Opponent;
#ifdef __clang__
    /* 0xde8 */ AILOCATOR OpponentLastSeenLocatorMem; /* the type itself in the port builds (CREATURE_LASTSEEN) */
#else
    /* 0xde8 */ char OpponentLastSeenLocatorMem[0x3c]; /* AILOCATOR */
#endif
    /* 0xe24 */ float OpponentLockTime;
    /* 0xe28 */ float OpponentLOSTime;
    /* 0xe2c */ float AimTime;
    /* 0xe30 */ POIDODAMAGEDATA *ContactDamage;
    /* 0xe34 */ int ContactDamageHits;
    /* 0xe38 */ float ContactDamageTime;
    /* 0xe3c */ Creature *LastTouched;
    /* 0xe40 */ float ClampTurnSpeed;
    /* 0xe44 */ float SpeedOverride;
    /* 0xe48 */ int FireCount;
    char pad_e4c[0xe50 - 0xe4c];
    /* 0xe50 */ VuMtx InvulnerableMtx; /* the shield's matrix: its translation (0xe80) is where it sits, from the creature's feet */
    /* 0xe90 */ int ShieldVfxHandle;
    /* 0xe94 */ int ShieldHitVfxHandle;
    /* 0xe98 */ float ShieldHitTime;
    /* 0xe9c */ int ForceShieldInvisible;
    /* 0xea0 */ float SpecialMoveTimer; /* counts down in MidSpecialMove (name ours) */
    /* 0xea4 */ int SpecialMoveState[2]; /* cleared by MidSpecialMove when the move is over (name ours) */
    /* 0xeac */ float SpecialMoveDist; /* the AI's distance to the connection it is about to jump (PreparingForSpecialMove; name ours) */
    /* 0xeb0 */ float ShowHealthTimer;
    /* 0xeb4 */ float OffPathTime;
    /* 0xeb8 */ float MutterSFXTime;
    /* 0xebc */ float HitSFXTime;
    /* 0xec0 */ float NextHitTime;
    /* 0xec4 */ float TimeSinceLastOnHit;
    /* 0xec8 */ float MaxOnHitFrequency;
    /* 0xecc */ void *PickupLocator; /* AILOCATOR * */
    /* 0xed0 */ Creature *AttachedTo;
    char pad_ed4[0xee0 - 0xed4];
    /* 0xee0 */ VuMtx AttachedMtx;
    /* 0xf20 (PS2 0xf10): the flag bits; 0xf24 (PS2 0xf14) */
    union {
        unsigned int Flags2; /* the first flag word as FPSPlayer reads it */
        struct {
        /* 0xf20 */ unsigned int RequiresReflection : 1;
        unsigned int RequiresHeight : 1;
        unsigned int RequiresHiddenNode : 1;
        unsigned int LastHitFlag : 1;
        unsigned int SeekingVengeance : 1;
        unsigned int MadeANoise : 1;
        unsigned int CanLand : 1;
        unsigned int HasSetAttackMode : 1;
        unsigned int DestroyImmediately : 1;
        unsigned int Resurected : 1;
        unsigned int UnDead : 1;
        unsigned int Flying : 1;
        unsigned int Constracting : 1;
        unsigned int HaloLocator : 1;
        unsigned int Targetable : 1;
        unsigned int Pushable : 1;
        unsigned int JumpFlag : 1;
        unsigned int CanUseSpline : 1;
        unsigned int OnResurrectedEnabled : 1;
        unsigned int OnDeadEnabled : 1;
        unsigned int OnHitEnabled : 1;
        unsigned int Ball : 1;
        unsigned int Invulnerable : 1;
        unsigned int InvulnerableOneFrame : 1;
        unsigned int ForceGlassOn : 1;
        unsigned int ForceGlassOff : 1;
        unsigned int ForceLookAtOpponent : 1;
        unsigned int Magnetised : 1;
        unsigned int WasMagnetised : 1;
        unsigned int NoShockwaveImpulse : 1;
        unsigned int DropLegoOnDamage : 1;
        unsigned int CutsceneControl : 1;

        };
    };
    /* 0xf24 */ unsigned int IgnoreHitAnim : 1;
    unsigned int AllowedToTurnWhilstAnimLocked : 1;
    unsigned int Boss : 1;
    unsigned int Vezon : 1;
    unsigned int NoCollision : 1;
    unsigned int NoRadarBlip : 1;
    unsigned int TurnWithoutAnim : 1;
    unsigned int Flags1Rest : 25;
    /* 0xf28 */ int FootWaterFx[2]; /* debris effect pages for a foot in water (-1 for none) */
    /* 0xf30 */ int FrozenVFX;

    /* The terrain character's matrix translation (TerrChar.Mtx._30). */
    VuVec &GetPos() {
#ifdef __clang__
        return *(VuVec *)&TerrCharMem.Mtx.m[3][0];
#else
        return *(VuVec *)(TerrCharMem + 0xf0);
#endif
    }

    static int HitTargetHaloEnabled;
    static VuMtx EvalMtxBuffer[512];

    /* From the creature block's pool (CreatureList::memblk), cleared. */
    static void *operator new(size_t size);
    static void operator delete(void *mem) {
    }
    /* `new (1) Creature`: the same allocation; its placement delete (the new-expression's
     * unwind code) hands the block back to the pool. */
    static void *operator new(size_t size, int clear);
    static void operator delete(void *mem, int clear);
    Creature(int id, int isplayer);
    ~Creature();
    void ResetDynamicCreature(VuVec &pos, int yrot, char *scriptname, AIPATHINFO_s *pathinfo, AIGROUP_s *group, void *aicreat, int set_on_surface, char creature_set);
    void MagnetiseToPoint(VuMtx *Mtx);
    void Kamikazee();
    int ManageAiState();
    void GenerateLegoParts();
    void ProcessShieldHit();
    void ResetAICreature(AISYS_s *aisys);
    void ApplyContactDamage(Creature *Aggressor, POIDODAMAGEDATA *DamageParams);
    int GetParam(char *name, float *param);
    void SetAiScriptParams();
    void UpdateMagnetised();
    void UpdateSFX();
    void UpdateOnScreen();
    void Constract();
    void Deconstract();
    int IsFrozen();
    __inline int IsFrozenInline();
    void UpdateShield();
    CHARINST *SetCharInst();
    void EvalAnimRoot(NUMTX *mtx, NUVEC *_t0, NUVEC *_t1, NUVEC *loc_off, float blend);
    static void EvalAnimRootCallback(NUMTX *mtx, void *data, NUVEC *trans1, NUVEC *trans2, NUVEC *loc_off, float blend);
    void *FindHiddenNode();
    void UpdateHiddenNode();
    void ChooseOpponent();
    int CanSeeOpponent(Creature *other, float dist, VuVec &dv);
    void TargetDamage(int Damage, int DamageType, int HitLocation, TargetInfo *Aggressor, int Flags, VuVec *Impulse);
    void HitTargetDamage(HITTARGET *Hit, int Damage, int DamageType, int HitLocation, TargetInfo *Aggressor, int Flags, VuVec *Impulse);
    static void TargetDamageCallback(TargetInfo *Who, int DamageAmount, int DamageType, int SubTargetId, TargetInfo *Aggressor, int Flags, VuVec *Impulse);
    static void HitTargetDamageCallback(TargetInfo *Who, int DamageAmount, int DamageType, int SubTargetId, TargetInfo *Aggressor, int Flags, VuVec *Impulse);
    void UpdateTargVel();
    void UpdateAiPad();
    void UpdateAnimState();
    void UpdateAiJump();
    void Render();
    void PostRender();
    void Display();
    void SetShadow(RTLDATA *RtlLights, int always);
    void SetTargetFlyingHeight(float AbsoluteHeight);
    void SetTargetFlyingHeightAboveGround(float Height);
    void JointLookAt(CHARINST *i, NUMTX *WT, CREATURELOOKJOINT *lookjoint);
    static void JointLookAtCallback(CHARINST *i, NUMTX *mtx, void *Data);
    void UpdateTerrChar();
    void UpdateWeapon();
    void UpdateHitTargets();
    void UpdateGlass();
    void UpdateConstraction();
    void GetShieldMtx(VuMtx &ShieldMtx, VuVec *Dir);
    void UpdateJump();
    void UpdateAttack();
    void ProcessPlayer();
    void RequestSpecialAnim(char *animstate, char *animname, float expires, float priority);
    int GetMoveDirection2D(VuVec &VelIn, float speed);
    void LimitTrajectory(VuVec &Dir, int Limit);
    void GetPredictedTargetPos(VuVec &FirePos, int BulletType, VuVec &TargetPos, int PredictedPos);
    void AdjustTargetPos(VuVec &TargetPos);
    void AdjustTrajectory(VuVec &Dir, int BulletType);
    int GetHitAnim(int flags);
    void GetDeathAnim(int flags, int &deathanim, int &fallanim, float &cycletime);
    VuVec GetFootPos();
    void GetAimDirection(VuVec &FirePos, int BulletType, float Delay, VuVec &vAimDirOut);
    void GetFootMtx(VuMtx *Mtx);
    int IsInvulnerable();
    void UpdateApiObject();
    void DefaultMoveMagnetism();
    void UpdateColliders();
    void ProcessHealthGraphic();
    void CreatePhysicsShadow();
    void MovePhysicsShadow(VuVec &NewPos);
    int RemoveDependancies(int DepType, bh_intptr_t Id);
    void ProcessBegin();
    void ProcessAi();
    void ProcessMove();
    int GenericDamage(int Damage, int DamageType, TargetInfo *Aggressor, SUBTARGET *sub, int Flags);
    void DefaultAttack(ATTACKINFO *Info, CREATUREATTACKDATA *Data, int Flags);
    void SweepAttack(ATTACKINFO *Info, CREATUREATTACKDATA *Data, int Flags);
    void NewDefaultMove();
    void NidhikiMove();
    void RoodakaMove();
    int DefaultMoveAnim();
    int NidhikiMoveAnim();
    int RoodakaMoveAnim();
    /* The point-of-interest channels (creaturedata.cpp's callbacks hand them to these). */
    void PoiAttack(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiAttackMidPt(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiAttackSrc(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiTarget(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiCollider(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiTurn(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiObject(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiIncMessage(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiAbilityHalo(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiCameraShake(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void PoiAttachment(NUMTX *lmtx, CHARANIMPOIINFO *poi);
    void CheckFeetInWater(NUMTX *poiMtx);
    void SetInvulnerability(CHARANIMPOIINFO *poi, NUMTX *lmtx);
    void SetShieldEffect(CHARANIMPOIINFO *poi, NUMTX *lmtx);
    static void PoiAttackCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiAttackMidPtCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiAttackSrcCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiTargetCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiColliderCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiTurnCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiObjectCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiIncMessageCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiAbilityHaloCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiCameraShakeCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void PoiAttachmentCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void SetInvulnerabilityCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void SetShieldEffectCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void FootstepPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    static void SetDoDamageCallback(CHARINST *i, NUMTX *lmtx, void *Data, CHARANIMPOIINFO *poi);
    int BrutakaProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet);
    int RahkshiProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet);
    int PanrahkProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet);
    int LerahkProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet);
    int VorahkProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet);
    int SidorakProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet);
    int NidhikiProcess(AISYS_s *ai_system, AIPACKET_s *ai_packet);
};

/* A creature's AI object (APIOBJECT, the PS2's apiobj) and AI packet (AIPACKET, ai), as pointers: the members in
 * the port builds, cl's offsets (0x28, 0xa8) as the original reaches them. */
#ifdef __clang__
#define CREATURE_APIOBJ(cr) (&(cr)->apiobj)
#define CREATURE_AI(cr) (&(cr)->ai)
#else
#define CREATURE_APIOBJ(cr) ((APIOBJECT_s *)((char *)(cr) + 0x28))
#define CREATURE_AI(cr) ((AIPACKET_s *)((char *)(cr) + 0xa8))
#endif

/* A creature's TargetInfo (a pointer; the player's too, a Creature) and a hit target's: the type itself in the
 * port builds, cl's char array cast as the original does. */
#ifdef __clang__
#define CREATURE_TARGET(cr) (&(cr)->Target)
#define HITTARGET_TARGET(h) (&(h)->Target)
#else
#define CREATURE_TARGET(cr) ((TargetInfo *)(cr)->Target)
#define HITTARGET_TARGET(h) ((TargetInfo *)(h)->Target)
#endif

/* A creature's own AILOCATOR (where it spawns) and the one where it saw its opponent last (pointers): the type
 * itself in the port builds, cl's char array cast as the original does (AILOCATOR is aicreat.h's or aisys.h's). */
#ifdef __clang__
#define CREATURE_LOCATOR(cr) (&(cr)->AiLocatorMem)
#define CREATURE_LASTSEEN(cr) (&(cr)->OpponentLastSeenLocatorMem)
#else
#define CREATURE_LOCATOR(cr) ((AILOCATOR *)(cr)->AiLocatorMem)
#define CREATURE_LASTSEEN(cr) ((AILOCATOR *)(cr)->OpponentLastSeenLocatorMem)
#endif

/* A creature's lights (RTLDATA, a pointer): the type itself in the port builds, cl's char array cast as the
 * original does. */
#ifdef __clang__
#define CREATURE_RTL(cr) (&(cr)->RtlDataMem)
#else
#define CREATURE_RTL(cr) ((RTLDATA *)(cr)->RtlDataMem)
#endif

/* A creature's TerrainCharacter (a pointer), and its position as a VuVec pointer: the type itself in the
 * port builds, cl's char array cast as the original does. */
#ifdef __clang__
#define CREATURE_TERRCHAR(cr) (&(cr)->TerrCharMem)
#define CREATURE_TERRPOS(cr) ((VuVec *)&(cr)->TerrCharMem.Mtx.m[3][0])
#else
#define CREATURE_TERRCHAR(cr) ((TerrainCharacter *)(cr)->TerrCharMem)
#define CREATURE_TERRPOS(cr) ((VuVec *)((cr)->TerrCharMem + 0xf0))
#endif

typedef char CreatureCheck_EvalMtxArray[BH_LAYOUT32((int)&((Creature *)0)->EvalMtxArray == 0x440) ? 1 : -1];
typedef char CreatureCheck_EvalLayerMask[BH_LAYOUT32((int)&((Creature *)0)->EvalLayerMask == 0x444) ? 1 : -1];
typedef char CreatureCheck_SpecialMoveTimer[BH_LAYOUT32((int)&((Creature *)0)->SpecialMoveTimer == 0xea0) ? 1 : -1];
typedef char CreatureCheck_SpecialMoveDist[BH_LAYOUT32((int)&((Creature *)0)->SpecialMoveDist == 0xeac) ? 1 : -1];
typedef char CreatureCheck_InvulnerableMtx[BH_LAYOUT32((int)&((Creature *)0)->InvulnerableMtx == 0xe50) ? 1 : -1];
typedef char CreatureCheck_ShieldVfxHandle[BH_LAYOUT32((int)&((Creature *)0)->ShieldVfxHandle == 0xe90) ? 1 : -1];
typedef char CreatureCheck_AngVelY[BH_LAYOUT32((int)&((Creature *)0)->AngVelY == 0x830) ? 1 : -1];
typedef char CreatureCheck_RotY[BH_LAYOUT32((int)&((Creature *)0)->RotY == 0x836) ? 1 : -1];
typedef char CreatureCheck_LookAng[BH_LAYOUT32((int)&((Creature *)0)->LookAng == 0x83a) ? 1 : -1];
typedef char CreatureCheck_AnimTurn[BH_LAYOUT32((int)&((Creature *)0)->AnimTurn == 0x86c) ? 1 : -1];
typedef char CreatureCheck_TargetMtx[BH_LAYOUT32((int)&((Creature *)0)->TargetMtx == 0x8e0) ? 1 : -1];
typedef char CreatureCheck_HitTargets[BH_LAYOUT32((int)&((Creature *)0)->HitTargets == 0x920) ? 1 : -1];
typedef char CreatureCheck_pathpos[BH_LAYOUT32((int)&((Creature *)0)->ai_pathpos == 0x204) ? 1 : -1];
#ifdef __clang__
/* Checks of fields named for the 64-bit port (docs/64bit.md 3.2), for the clang builds only: under cl 7.1 a
 * new typedef here changed MapRoomStuff::Initialise (frontend.cpp: two loads in the other order). */
typedef char CreatureCheck_action_pos[BH_LAYOUT32((int)&((Creature *)0)->ai_action_pos == 0x120) ? 1 : -1];
/* The AI object and packet and the names on their fields (cl's offsets; they hold on i686). */
typedef char CreatureCheck_apiobj[BH_LAYOUT32((int)&((Creature *)0)->apiobj == 0x28) ? 1 : -1];
typedef char CreatureCheck_ai[BH_LAYOUT32((int)&((Creature *)0)->ai == 0xa8) ? 1 : -1];
typedef char CreatureCheck_AiLocatorMem[BH_LAYOUT32((int)&((Creature *)0)->AiLocatorMem == 0x2a0) ? 1 : -1];
typedef char CreatureCheck_ApiOwner[BH_LAYOUT32((int)&((Creature *)0)->ApiOwner == 0x30) ? 1 : -1];
typedef char CreatureCheck_ApiAi[BH_LAYOUT32((int)&((Creature *)0)->ApiAi == 0x34) ? 1 : -1];
typedef char CreatureCheck_ApiRadius[BH_LAYOUT32((int)&((Creature *)0)->ApiRadius == 0x38) ? 1 : -1];
typedef char CreatureCheck_ApiPos[BH_LAYOUT32((int)&((Creature *)0)->ApiPos == 0x3c) ? 1 : -1];
typedef char CreatureCheck_ApiMin[BH_LAYOUT32((int)&((Creature *)0)->ApiMin == 0x48) ? 1 : -1];
typedef char CreatureCheck_ApiMax[BH_LAYOUT32((int)&((Creature *)0)->ApiMax == 0x54) ? 1 : -1];
typedef char CreatureCheck_StuckTime[BH_LAYOUT32((int)&((Creature *)0)->StuckTime == 0x6c) ? 1 : -1];
typedef char CreatureCheck_ApiFlags0[BH_LAYOUT32((int)&((Creature *)0)->ApiFlags0 == 0x70) ? 1 : -1];
typedef char CreatureCheck_ApiFlags[BH_LAYOUT32((int)&((Creature *)0)->ApiFlags == 0x74) ? 1 : -1];
typedef char CreatureCheck_ApiViewDistance[BH_LAYOUT32((int)&((Creature *)0)->ApiViewDistance == 0x7c) ? 1 : -1];
typedef char CreatureCheck_ApiHearDistance[BH_LAYOUT32((int)&((Creature *)0)->ApiHearDistance == 0x80) ? 1 : -1];
typedef char CreatureCheck_ApiMaxViewHeight[BH_LAYOUT32((int)&((Creature *)0)->ApiMaxViewHeight == 0x84) ? 1 : -1];
typedef char CreatureCheck_ApiMinViewHeight[BH_LAYOUT32((int)&((Creature *)0)->ApiMinViewHeight == 0x88) ? 1 : -1];
typedef char CreatureCheck_ApiAngY[BH_LAYOUT32((int)&((Creature *)0)->ApiAngY == 0x8c) ? 1 : -1];
typedef char CreatureCheck_ApiType[BH_LAYOUT32((int)&((Creature *)0)->ApiType == 0x90) ? 1 : -1];
typedef char CreatureCheck_ApiGround[BH_LAYOUT32((int)&((Creature *)0)->ApiGround == 0x91) ? 1 : -1];
typedef char CreatureCheck_ApiDead[BH_LAYOUT32((int)&((Creature *)0)->ApiDead == 0x92) ? 1 : -1];
typedef char CreatureCheck_ApiId[BH_LAYOUT32((int)&((Creature *)0)->ApiId == 0x93) ? 1 : -1];
typedef char CreatureCheck_ApiPushPriority[BH_LAYOUT32((int)&((Creature *)0)->ApiPushPriority == 0x94) ? 1 : -1];
typedef char CreatureCheck_ApiAngZ[BH_LAYOUT32((int)&((Creature *)0)->ApiAngZ == 0x96) ? 1 : -1];
typedef char CreatureCheck_ai_base_aiscript[BH_LAYOUT32((int)&((Creature *)0)->ai_base_aiscript == 0xa8) ? 1 : -1];
typedef char CreatureCheck_ai_aiscript[BH_LAYOUT32((int)&((Creature *)0)->ai_aiscript == 0xac) ? 1 : -1];
typedef char CreatureCheck_ai_aistate[BH_LAYOUT32((int)&((Creature *)0)->ai_aistate == 0xb0) ? 1 : -1];
typedef char CreatureCheck_ai_aiactionlnk[BH_LAYOUT32((int)&((Creature *)0)->ai_aiactionlnk == 0xb4) ? 1 : -1];
typedef char CreatureCheck_ai_scriptparams[BH_LAYOUT32((int)&((Creature *)0)->ai_scriptparams == 0xbc) ? 1 : -1];
typedef char CreatureCheck_ai_action_pos[BH_LAYOUT32((int)&((Creature *)0)->ai_action_pos == 0x120) ? 1 : -1];
typedef char CreatureCheck_ai_apiobj[BH_LAYOUT32((int)&((Creature *)0)->ai_apiobj == 0x158) ? 1 : -1];
typedef char CreatureCheck_ai_nearest_opponent[BH_LAYOUT32((int)&((Creature *)0)->ai_nearest_opponent == 0x15c) ? 1 : -1];
typedef char CreatureCheck_ai_nearest_opponent_range[BH_LAYOUT32((int)&((Creature *)0)->ai_nearest_opponent_range == 0x160) ? 1 : -1];
typedef char CreatureCheck_ai_working_nearest_opponent[BH_LAYOUT32((int)&((Creature *)0)->ai_working_nearest_opponent == 0x164) ? 1 : -1];
typedef char CreatureCheck_ai_working_nearest_opponent_range[BH_LAYOUT32((int)&((Creature *)0)->ai_working_nearest_opponent_range == 0x168) ? 1 : -1];
typedef char CreatureCheck_ai_opponent[BH_LAYOUT32((int)&((Creature *)0)->ai_opponent == 0x16c) ? 1 : -1];
typedef char CreatureCheck_ai_opponent_rng[BH_LAYOUT32((int)&((Creature *)0)->ai_opponent_rng == 0x170) ? 1 : -1];
typedef char CreatureCheck_ai_working_opponent[BH_LAYOUT32((int)&((Creature *)0)->ai_working_opponent == 0x174) ? 1 : -1];
typedef char CreatureCheck_ai_working_opponent_rng[BH_LAYOUT32((int)&((Creature *)0)->ai_working_opponent_rng == 0x178) ? 1 : -1];
typedef char CreatureCheck_ai_knows_about[BH_LAYOUT32((int)&((Creature *)0)->ai_knows_about == 0x180) ? 1 : -1];
typedef char CreatureCheck_ai_goalp[BH_LAYOUT32((int)&((Creature *)0)->ai_goalp == 0x188) ? 1 : -1];
typedef char CreatureCheck_ai_goalr[BH_LAYOUT32((int)&((Creature *)0)->ai_goalr == 0x194) ? 1 : -1];
typedef char CreatureCheck_ai_movep[BH_LAYOUT32((int)&((Creature *)0)->ai_movep == 0x198) ? 1 : -1];
typedef char CreatureCheck_ai_mover[BH_LAYOUT32((int)&((Creature *)0)->ai_mover == 0x1a4) ? 1 : -1];
typedef char CreatureCheck_ai_insidenodeix[BH_LAYOUT32((int)&((Creature *)0)->ai_insidenodeix == 0x1a8) ? 1 : -1];
typedef char CreatureCheck_ai_typemask[BH_LAYOUT32((int)&((Creature *)0)->ai_typemask == 0x1b0) ? 1 : -1];
typedef char CreatureCheck_AiIndex[BH_LAYOUT32((int)&((Creature *)0)->AiIndex == 0x1b8) ? 1 : -1];
typedef char CreatureCheck_ai_x1b9[BH_LAYOUT32((int)&((Creature *)0)->ai_x1b9 == 0x1b9) ? 1 : -1];
typedef char CreatureCheck_ai_current_route[BH_LAYOUT32((int)&((Creature *)0)->ai_current_route == 0x1bc) ? 1 : -1];
typedef char CreatureCheck_ai_next_route[BH_LAYOUT32((int)&((Creature *)0)->ai_next_route == 0x1bd) ? 1 : -1];
typedef char CreatureCheck_ai_state[BH_LAYOUT32((int)&((Creature *)0)->ai_state == 0x1be) ? 1 : -1];
typedef char CreatureCheck_ai_x1bf[BH_LAYOUT32((int)&((Creature *)0)->ai_x1bf == 0x1bf) ? 1 : -1];
typedef char CreatureCheck_ai_group[BH_LAYOUT32((int)&((Creature *)0)->ai_group == 0x1d0) ? 1 : -1];
typedef char CreatureCheck_ai_groupix[BH_LAYOUT32((int)&((Creature *)0)->ai_groupix == 0x1d4) ? 1 : -1];
typedef char CreatureCheck_ai_formx[BH_LAYOUT32((int)&((Creature *)0)->ai_formx == 0x1d5) ? 1 : -1];
typedef char CreatureCheck_ai_formz[BH_LAYOUT32((int)&((Creature *)0)->ai_formz == 0x1d6) ? 1 : -1];
typedef char CreatureCheck_ai_area[BH_LAYOUT32((int)&((Creature *)0)->ai_area == 0x1d8) ? 1 : -1];
typedef char CreatureCheck_ai_locator[BH_LAYOUT32((int)&((Creature *)0)->ai_locator == 0x1dc) ? 1 : -1];
typedef char CreatureCheck_AiLocatorPos[BH_LAYOUT32((int)&((Creature *)0)->AiLocatorPos == 0x1e0) ? 1 : -1];
typedef char CreatureCheck_ai_pathinfo[BH_LAYOUT32((int)&((Creature *)0)->ai_pathinfo == 0x1ec) ? 1 : -1];
typedef char CreatureCheck_ai_pathpos[BH_LAYOUT32((int)&((Creature *)0)->ai_pathpos == 0x204) ? 1 : -1];
typedef char CreatureCheck_ai_x218[BH_LAYOUT32((int)&((Creature *)0)->ai_x218 == 0x218) ? 1 : -1];
typedef char CreatureCheck_ai_x220[BH_LAYOUT32((int)&((Creature *)0)->ai_x220 == 0x220) ? 1 : -1];
typedef char CreatureCheck_ai_respawn_locator[BH_LAYOUT32((int)&((Creature *)0)->ai_respawn_locator == 0x244) ? 1 : -1];
typedef char CreatureCheck_ai_facepos[BH_LAYOUT32((int)&((Creature *)0)->ai_facepos == 0x274) ? 1 : -1];
typedef char CreatureCheck_ai_flags[BH_LAYOUT32((int)&((Creature *)0)->ai_flags == 0x278) ? 1 : -1];
typedef char CreatureCheck_ai_abilities[BH_LAYOUT32((int)&((Creature *)0)->ai_abilities == 0x284) ? 1 : -1];
typedef char CreatureCheck_ai_n_times_spawned[BH_LAYOUT32((int)&((Creature *)0)->ai_n_times_spawned == 0x28c) ? 1 : -1];
/* The TargetInfo blocks (cl's offsets and sizes; they hold on i686). */
typedef char CreatureCheck_Target[BH_LAYOUT32((int)&((Creature *)0)->Target == 0x880) ? 1 : -1];
typedef char HITTARGETCheck_Target[BH_LAYOUT32((int)&((HITTARGET *)0)->Target == 0x80) ? 1 : -1];
typedef char HITTARGETCheck_size[BH_LAYOUT32(sizeof(HITTARGET) == 0xe0) ? 1 : -1];
/* The RTLDATA block (cl's offsets; they hold on i686). */
typedef char CreatureCheck_RtlDataMem[BH_LAYOUT32((int)&((Creature *)0)->RtlDataMem == 0x2e0) ? 1 : -1];
typedef char CreatureCheck_field_424[BH_LAYOUT32((int)&((Creature *)0)->field_424 == 0x424) ? 1 : -1];
/* The AILOCATOR blocks (cl's offsets; they hold on i686). */
typedef char CreatureCheck_aispline[BH_LAYOUT32((int)&((Creature *)0)->aispline == 0x2dc) ? 1 : -1];
typedef char CreatureCheck_OpponentLastSeenLocatorMem[BH_LAYOUT32((int)&((Creature *)0)->OpponentLastSeenLocatorMem == 0xde8) ? 1 : -1];
typedef char CreatureCheck_OpponentLockTime[BH_LAYOUT32((int)&((Creature *)0)->OpponentLockTime == 0xe24) ? 1 : -1];
/* The TerrainCharacter and the player's view of it (cl's offsets; they hold on i686). */
typedef char CreatureCheck_TerrCharMem[BH_LAYOUT32((int)&((Creature *)0)->TerrCharMem == 0x5e0) ? 1 : -1];
typedef char CreatureCheck_TerrCharMtx[BH_LAYOUT32((int)&((Creature *)0)->TerrCharMem.Mtx == 0x6a0) ? 1 : -1];
typedef char CreatureCheck_TerrEdgeFlag[BH_LAYOUT32((int)&((Creature *)0)->TerrEdgeFlag == 0x5e0 + 0x80) ? 1 : -1];
typedef char CreatureCheck_TerrainType[BH_LAYOUT32((int)&((Creature *)0)->TerrainType == 0x5e0 + 0x94) ? 1 : -1];
typedef char CreatureCheck_TerrRadiusVecY[BH_LAYOUT32((int)&((Creature *)0)->TerrRadiusVecY == 0x5e0 + 0x144) ? 1 : -1];
typedef char CreatureCheck_TerrRadiusOffsetY[BH_LAYOUT32((int)&((Creature *)0)->TerrRadiusOffsetY == 0x5e0 + 0x154) ? 1 : -1];
#endif
typedef char CreatureCheck_TargetFlyingHeight[BH_LAYOUT32((int)&((Creature *)0)->TargetFlyingHeight == 0xd94) ? 1 : -1];
typedef char CreatureCheck_AttackPos[BH_LAYOUT32((int)&((Creature *)0)->AttackPos == 0xd60) ? 1 : -1];
typedef char CreatureCheck_JumpRatio[BH_LAYOUT32((int)&((Creature *)0)->JumpRatio == 0xd7c) ? 1 : -1];
typedef char CreatureCheck_JumpData[BH_LAYOUT32((int)&((Creature *)0)->JumpData == 0xd84) ? 1 : -1];
typedef char CreatureCheck_ContextStage[BH_LAYOUT32((int)&((Creature *)0)->ContextStage == 0xda0) ? 1 : -1];

/* The boss creature the Process members above are running (set on their first call; Reset clears it). */
extern Creature *CurrentBoss;

/* The creature list (PS2: CreatureList, a CSListHeader<Creature>). */
struct CreatureList {
    /* 0x0 */ Creature *head;
    /* 0x4 */ Creature *tail;
    /* 0x8 */ int m_count;

    static NUMEMBLK *memblk;

    CreatureList() {
        if (this != NULL) {
            head = NULL;
            tail = NULL;
            m_count = 0;
        }
    }
    int RemoveDependancies(int DepType, bh_intptr_t Id);
    void ProcessBegin();
    void ProcessAi();
    void ProcessMove();
    void ProcessOnPlayerDeath();
    void Render();
    void PostRender();
    void PostFxRender();
    void Display();
    void Add(Creature *link);

    /* CSListHeader<Creature>::Unlink, inlined. */
    void Unlink(Creature *link) {
        if (link->next != NULL) {
            link->next->prev = link->prev;
        } else {
            tail = link->prev;
        }
        if (link->prev != NULL) {
            link->prev->next = link->next;
        } else {
            head = link->next;
        }
        link->next = NULL;
        link->prev = NULL;
        m_count--;
    }
};

inline void *Creature::operator new(size_t size) {
    void *mem = NuMemBlkAlloc(CreatureList::memblk);
    if (mem != NULL) {
        memset(mem, 0, sizeof(Creature));
    }
    return mem;
}

inline void *Creature::operator new(size_t size, int clear) {
    void *mem = NuMemBlkAlloc(CreatureList::memblk);
    if (mem != NULL) {
        memset(mem, 0, sizeof(Creature));
    }
    return mem;
}

// SYNTHETIC: BIONICLE 0x419b20 SYMBOL
// ??3Creature@@SAXPAXH@Z

inline void Creature::operator delete(void *mem, int clear) {
    NuMemBlkFree(CreatureList::memblk, mem);
}

#endif
