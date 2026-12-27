/* game/gameaiscript.cpp (PC 0x43cb40-0x44b0d0; PS2: Bionicle.ps2/gameaiscript.cpp): the game's
 * AI script conditions and actions, the callbacks the interpreter in gameapi/ai/aisys/aiscript.c
 * calls through the two tables this file registers (conditions at 0x600a08, actions at 0x600c48).
 * Part 1: the conditions. */

/* The game headers forward-declare AIMESSAGE and AIAREA as classes of their own; aisys.h
 * typedefs them from AIMESSAGE_s and AIAREA_s (docs/matching.md: the clash crashes the compiler),
 * so the game headers see the tag names through macros. */
extern "C" {
#include "ai/aisys/aisys.h"
#include "nustring.h"
#include "nuvec.h"
#include "nutrig.h"
#include "gcutscn.h"
float GetAIMessage(AIMESSAGESYS *sys, char *name, AIMESSAGE *message);
#include "gamelib/audio.h"
#include "gamelib/edbits.h"
#include "numath.h"
#include "numtx.h"
#include "nurand.h"
#include "nuspecial.h"
#include "vfx/vfx_sys.h"
}
#include "folded.h"
#define AIMESSAGE AIMESSAGE_s
#define AIAREA AIAREA_s
#include "creature.h"
#include "creaturemgr.h"
#include "lev.h"
#include "cutscn.h"
#include "gamesys.h"
#include "levelmgr.h"
#include "player.h"
#include "profile.h"
#include "scenemgr.h"
#include "soundmgr.h"
#include "frontend.h"
#include "gameai.h"
#include "terrchar.h"
#include "target.h"
#include "WeaponManager.h"
#include "download.h"
#undef AIMESSAGE
#undef AIAREA

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>


/* Placeholder globals of other game files. */
extern char *DAT_0064dc80;
extern FPSPlayer *DAT_00652cbc;
extern LevelManager *DAT_006517c0;
extern float FRAMETIME;
extern char *DAT_006509e8; /* the level scene holder: the scene at +0xc */
extern TargetManager *TheTargetManager;
extern NAMEID VulnerableList[24];
extern int *DAT_0064dc44; /* the front end, typed int * by its placeholder */
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)

/* The debug draw call (empty on PC, folded into 0x5af030): a sphere. */
#define DrawDebugSphere3 ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)

/* The game's AI object (the owner of the AISYS and the message system). */
#define GAMEAI_AISYS(g) (*(AISYS **)((g) + 0x10))
#define GAMEAI_MSGSYS(g) (*(AIMESSAGESYS **)((g) + 0x1564))

typedef char OffsetCheck1[BH_LAYOUT32(offsetof(LevelManager, NumContextMove) == 0x92c) ? 1 : -1];
typedef char OffsetCheck2[BH_LAYOUT32(offsetof(LevelManager, CurrentContextMoveArea) == 0x934) ? 1 : -1];
typedef char OffsetCheck3[BH_LAYOUT32(offsetof(FPSPlayer, UseTargetId) == 0x1414) ? 1 : -1];
typedef char OffsetCheck5[BH_LAYOUT32(offsetof(AISYS, nlocators) == 0x20) ? 1 : -1];
typedef char OffsetCheck6[BH_LAYOUT32(offsetof(Creature, ai_locator) == 0x1dc) ? 1 : -1];
typedef char OffsetCheck4[BH_LAYOUT32(offsetof(AIPACKET, apiobj) == 0xb0) ? 1 : -1];

/* VuVec::Magnitude, inlined (SSE inline assembly on PC). */
__inline float VuVecLength(VuVec *v) {
#ifdef __clang__
    return bh_vu_magnitude(v); /* the asm below in C (VuVec.h) */
#else
    float result;

    __asm {
        mov eax, v
        movaps xmm0, [eax]
        mulps xmm0, xmm0
        movaps xmm1, xmm0
        shufps xmm1, xmm1, 0x55
        addss xmm0, xmm1
        movhlps xmm1, xmm0
        addss xmm0, xmm1
        sqrtss xmm0, xmm0
        movss result, xmm0
    }
    return result;
#endif
}

extern float AIFloat_6009e8;

/* VuVecLength written out where the compiler won't inline the helper (big functions). */
#ifdef __clang__
#define VUVEC_LENGTH(result, vec) { (result) = bh_vu_magnitude(vec); } /* the asm below in C (VuVec.h) */
#else
#define VUVEC_LENGTH(result, vec) \
    { \
        VuVec *vl_v = (vec); \
        float vl_r; \
        __asm { mov eax, vl_v } \
        __asm { movaps xmm0, [eax] } \
        __asm { mulps xmm0, xmm0 } \
        __asm { movaps xmm1, xmm0 } \
        __asm { shufps xmm1, xmm1, 0x55 } \
        __asm { addss xmm0, xmm1 } \
        __asm { movhlps xmm1, xmm0 } \
        __asm { addss xmm0, xmm1 } \
        __asm { sqrtss xmm0, xmm0 } \
        __asm { movss vl_r, xmm0 } \
        (result) = vl_r; \
    }
#endif

/* A creature's terrain character, the player's (at 0x5f0 of FPSPlayer), and a matrix row. */
#define TERRCHAR(cr) CREATURE_TERRCHAR(cr)
#define PLAYER_TERRCHAR(p) FPSPLAYER_TERRCHAR(p)
#define TC_ROW(tc, n) (*(VuVec *)(tc)->Mtx.m[n])
/* The API object inside a creature (PS2: Creature::apiobj). */
#define CREATURE_APIOBJ(cr) ((APIOBJECT *)((char *)(cr) + 0x28))
typedef char OffsetCheck9[BH_LAYOUT32(offsetof(APIOBJECT, dead) == 0x6a) ? 1 : -1];
/* The AI packet inside a creature (PS2: Creature::ai). */
#define CREATURE_AI(cr) ((AIPACKET *)((char *)(cr) + 0xa8))
typedef char OffsetCheck7[BH_LAYOUT32(offsetof(AIPACKET, pathinfo) == 0x144) ? 1 : -1];
typedef char OffsetCheck8[BH_LAYOUT32(offsetof(AIPACKET, pathpos) == 0x15c) ? 1 : -1];

/* The creature behind an AI packet. */
#define AI_CREATURE(ai) ((Creature *)(ai)->apiobj->objptr)

// FUNCTION: BIONICLE 0x43cbb0
static void *Condition_MessageInit(AISYS *aisys, char *arg) {
    AIMESSAGE *message = NULL;

    if (arg != NULL && GAMEAI_AISYS(DAT_0064dc80) != NULL && GAMEAI_MSGSYS(DAT_0064dc80) != NULL) {
        message = CheckAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), arg, message);
    }
    return message;
}

// FUNCTION: BIONICLE 0x43cbe0
static float Condition_Message(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (varg != NULL) {
        return ((AIMESSAGE *)varg)->val;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cc00
static float Condition_BeenHit(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL && AI_CREATURE(ai)->LastHitBy != NULL) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cc40
static void *Condition_NumShotsRemainingInit(AISYS *aisys, char *arg) {
    return (void *)(bh_intptr_t)NuAToI(arg);
}

// FUNCTION: BIONICLE 0x43cc50
static float Condition_NumShotsRemaining(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr = AI_CREATURE(ai);
    int attack = (int)(bh_intptr_t)varg;
    int remaining = 1000;
    CREATUREATTACKDATA *data = &cr->cdata->Attacks[attack];

    if (data->NumShots > 0) {
        remaining = data->NumShots - cr->AttackInfo[attack].ShotsFired;
        if (remaining < 0) {
            remaining = 0;
        }
    }
    return (float)remaining;
}

// FUNCTION: BIONICLE 0x43cca0
static float Condition_NumShotsFired(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        return (float)AI_CREATURE(ai)->FireCount;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43ccd0
static float Condition_AutoTargetedByPlayer(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && DAT_00652cbc != NULL) {
        if (DAT_00652cbc->UseTargetId == (bh_intptr_t)AI_CREATURE(ai)->Target) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cd10
static float Condition_TargetedByPlayer(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && DAT_00652cbc != NULL) {
        if (DAT_00652cbc->CurrentTargetId == (bh_intptr_t)AI_CREATURE(ai)->Target) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cd50
static float Condition_ShotAtByPlayer(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && DAT_00652cbc != NULL) {
        if (DAT_00652cbc->UseTargetId == (bh_intptr_t)AI_CREATURE(ai)->Target && DAT_00652cbc->Attack != 0) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cda0
static float Condition_GotHiddenNode(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL && AI_CREATURE(ai)->HiddenNode != NULL) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cde0
static float Condition_NearlyDead(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL && AI_CREATURE(ai)->Health <= 25) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43ce10
static float Condition_SeekingVengeance(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL && AI_CREATURE(ai)->SeekingVengeance) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43ce40
static float Condition_NumAttackers(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL) {
        return (float)theCreatureManager->GetNumAttackers(AI_CREATURE(ai));
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43ce80
static float Condition_PercentageHealth(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        return (float)cr->Health * 100.0f / (float)cr->MaxHealth;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cec0
static void *Condition_IsCutSceneFinishedInit(AISYS *aisys, char *arg) {
    if (theCutSceneManager != NULL && arg != NULL) {
        return theCutSceneManager->FindCutSceneInst(arg);
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x43cee0
static float Condition_IsCutSceneFinished(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (theCutSceneManager != NULL) {
        if (varg == NULL || instNuGCutSceneIsFinished((instNUGCUTSCENE *)varg) == 0) {
            return 0.0f;
        }
    }
    return 1.0f;
}

// FUNCTION: BIONICLE 0x43cf10
static float Condition_IsCutScenePlaying(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (varg == NULL) {
        return 0.0f;
    }
    return ((instNUGCUTSCENE *)varg)->is_playing ? 1.0f : 0.0f;
}

// FUNCTION: BIONICLE 0x43cf40
static void *Condition_InContextMoveInit(AISYS *aisys, char *arg) {
    int i;
    CONTEXTMOVEDATA *cm;

    if (DAT_006517c0 != NULL && DAT_006517c0->NumContextMove != 0 && arg != NULL) {
        cm = DAT_006517c0->ContextMoveData;
        for (i = 0; i < DAT_006517c0->NumContextMove; i++, cm++) {
            if (NuStrICmp(DAT_006517c0->ContextMoveData[i].Name, arg) == 0) {
                return cm;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x43cfb0
static float Condition_InContextMove(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (DAT_006517c0 != NULL && varg != NULL && ((CONTEXTMOVEDATA *)varg)->Active != 0) {
        if (DAT_006517c0->CurrentContextMoveArea == (CONTEXTMOVEDATA *)varg) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cfe0
static float Condition_PlayerIsOpponent(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        if (cr->Opponent == (DAT_00652cbc != NULL ? (Creature *)((char *)DAT_00652cbc + 0x10) : NULL)) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d020
static float Condition_MovingBeyondOpponent(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *ch;
    VuVec vToOpponent;
    VuVec vMoveDir;

    if (ai != NULL && ai->apiobj != NULL && (ch = AI_CREATURE(ai)) != NULL && ch->Opponent != NULL) {
        NuVecSub((NUVEC *)&vToOpponent, (NUVEC *)((char *)ch->Opponent + 0x3c), &ai->apiobj->pos);
        vMoveDir = -*(VuVec *)CREATURE_TERRCHAR(ch)->Mtx.m[2];
        if (vToOpponent.x * vMoveDir.x + vMoveDir.y * vToOpponent.y + vToOpponent.z * vMoveDir.z < 0.0f) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d0c0
static float Condition_DidContactDamage(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        return AI_CREATURE(ai)->ContactDamageTime + 1.0f > Game.LevelTime ? 1.0f : 0.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d110
static float Condition_YawToOpponent(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    NUVEC dp;

    if (ai != NULL && ai->apiobj != NULL && ai->opponent != NULL) {
        dp.x = ai->opponent->pos.x - ai->apiobj->pos.x;
        dp.z = ai->opponent->pos.z - ai->apiobj->pos.z;
        NuVecRotateY(&dp, &dp, 0x8000 - ai->apiobj->yrot);
        return (float)(short)NuAtan2D(dp.x, dp.z) * 0.0054931640625f;
    }
    return -180.0f;
}

// FUNCTION: BIONICLE 0x43d1a0
static float Condition_PlayerIsGold(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (DAT_00652cbc != NULL && DAT_00652cbc->GoldMode != 0) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d1d0
static float Condition_PlayerCanGoGold(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (DAT_00652cbc != NULL && (DAT_00652cbc->CanGoGold != 0 || DAT_00652cbc->GoldMode != 0)) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d200
static float Condition_PlayerToShootable(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    SHOOTABLE *shootable;
    VuVec d;
    VuVec *pd;

    if (arg != NULL && DAT_00652cbc != NULL && (shootable = DAT_006517c0->FindShootableByName(arg)) != NULL) {
        d.x = shootable->Mtx.m[3][0] - DAT_00652cbc->GetPos().x;
        d.y = shootable->Mtx.m[3][1] - DAT_00652cbc->GetPos().y;
        d.z = shootable->Mtx.m[3][2] - DAT_00652cbc->GetPos().z;
        pd = &d;
        return VuVecLength(pd);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d2a0
static float Condition_CreatureExists(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;

    if (arg != NULL && (cr = theCreatureManager->FindNamedCreature(arg)) != NULL && !((float)cr->Health <= 0.0f)) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d2e0
static float Condition_ShootableTriggered(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    SHOOTABLE *shootable;

    if (arg != NULL && (shootable = DAT_006517c0->FindShootableByName(arg)) != NULL && shootable->Triggered != 0) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d310
static float Condition_NumHitTargetsDestroyed(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;
    int i;
    int n;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        n = 0;
        for (i = 0; i < cr->cdata->NumSubTargets; i++) {
            if ((float)cr->HitTargets[i].Health == 0.0f) {
                n++;
            }
        }
        return (float)n;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d420
static float Condition_HitTargetHealth(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;
    int i;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        for (i = 0; i < cr->cdata->NumSubTargets; i++) {
            if (NuStrICmp(cr->HitTargets[i].Data->Name, arg) == 0) {
                return (float)cr->HitTargets[i].Health;
            }
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d4a0
static float Condition_CanReachPlayer(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    AIPATHINFO aipathinfo;
    AIPATHINFO *playerpathinfo;

    if (ai != NULL && ai->apiobj != NULL && aisys != NULL && aisys->player != NULL && aisys->player->ai != NULL) {
        aipathinfo = ai->pathinfo;
        playerpathinfo = &aisys->player->ai->pathinfo;
        if (playerpathinfo->path == NULL || aipathinfo.path == NULL || playerpathinfo->path != aipathinfo.path) {
            memset(&aipathinfo, 0, sizeof(aipathinfo));
            aipathinfo.path = playerpathinfo->path;
            aipathinfo.nextcheck = 0;
            AISysGetPathPos(aisys, &ai->apiobj->pos, &aipathinfo, playerpathinfo->path, 256);
            if (!aipathinfo.onpath) {
                return 0.0f;
            }
        }
        if (aipathinfo.cnx->ix[0] == playerpathinfo->cnx->ix[0] ||
            aipathinfo.path->routes[aipathinfo.cnx->ix[0]][playerpathinfo->cnx->ix[0]] != 0xff) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d5c0
static float Condition_CanSeeOpponent(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr->Opponent != NULL) {
            return theCreatureManager->GotLOS(cr, cr->Opponent) ? 1.0f : 0.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d610
static float Condition_OpponentIsConstracted(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *opponent;

    if (ai != NULL && ai->apiobj != NULL && (opponent = AI_CREATURE(ai)->Opponent) != NULL && opponent->Constracting) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d650
static float Condition_GotSpline(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai)->aispline != NULL) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d680
static void *Condition_IsSetAliveInit(AISYS *aisys, char *arg) {
    int set;

    if (arg != NULL && (set = NuAToI(arg)) > 0 && set <= 33) {
        return (void *)(bh_intptr_t)set;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x43d6a0
static float Condition_IsSetAlive(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int set = (int)AIParamToFloatEx(ai, processor, arg);

    int state = 0;

    if (set > 0 && set < 33) {
        state = theCreatureManager->m_CreatureSets[set].State;
    }
    if (state == 1) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d6f0
static float Condition_IsSetEmpty(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int set = (int)AIParamToFloatEx(ai, processor, arg);

    if (set != 0) {
        return (float)theCreatureManager->CreatureSet_IsEmpty(set);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d750
static float Condition_IsSetFull(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int set = (int)AIParamToFloatEx(ai, processor, arg);

    if (set != 0) {
        return (float)theCreatureManager->CreatureSet_IsFull(set);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d7b0
static float Condition_NumInSetRespawned(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int set = (int)AIParamToFloatEx(ai, processor, arg);

    if (set != 0) {
        return (float)theCreatureManager->CreatureSet_NumRespawned(set);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d810
static float Condition_NumInSetAlive(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int set = (int)AIParamToFloatEx(ai, processor, arg);

    if (set != 0) {
        return (float)theCreatureManager->CreatureSet_NumAlive(set);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d870
static float Condition_NumInSetActive(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int set = (int)AIParamToFloatEx(ai, processor, arg);

    if (set != 0) {
        return (float)theCreatureManager->CreatureSet_NumActive(set);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d8d0
static float Condition_CanSetRespawn(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int set = (int)AIParamToFloatEx(ai, processor, arg);

    if (set != 0) {
        return (float)theCreatureManager->CreatureSet_CanRespawn(set);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d930
static float Condition_NumInArea(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    AIAREA *area;
    int i;
    int n;

    if (aisys != NULL && aisys->player != NULL) {
        area = (AIAREA *)varg;
        if (area != NULL || (ai != NULL && (area = ai->area) != NULL)) {
            n = 0;
            for (i = 0; i < 64; i++) {
                if (area->checks & ((u64)1 << i)) {
                    n++;
                }
            }
            return (float)n;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43da00
static float Condition_OpponentRangeXZ(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->opponent != NULL && ai->apiobj != NULL) {
        return NuVecXZDist(&ai->opponent->pos, &ai->apiobj->pos, NULL);
    }
    return 3.4028235e38f;
}

// FUNCTION: BIONICLE 0x43da40
static float Condition_OpponentRangeY(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->opponent != NULL && ai->apiobj != NULL) {
        return ai->apiobj->pos.y - ai->opponent->pos.y;
    }
    return 3.4028235e38f;
}

// FUNCTION: BIONICLE 0x43da70
static float Condition_GotLocator(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && ai->locator != NULL) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43daa0
static float Condition_PlayerRangeY(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    float dy;
    float result;

    if (ai != NULL && ai->apiobj != NULL && aisys != NULL && aisys->player != NULL) {
        dy = aisys->player->pos.y - ai->apiobj->pos.y;
        *(int *)&result = *(int *)&dy & 0x7fffffff;
        return result;
    }
    return 3.4028235e38f;
}

// FUNCTION: BIONICLE 0x43daf0
static void *Condition_CSLocatorDistInit(AISYS *aisys, char *arg) {
    return theCutSceneManager->AllocUniqueController(arg);
}

// FUNCTION: BIONICLE 0x43db10
static float Condition_CSLocatorDist(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    CutSceneController *ctrl = (CutSceneController *)varg;
    Creature *cr;

    if (ctrl != NULL && ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL && ctrl->AIQueryLocIx != -1) {
        cr = AI_CREATURE(ai);
        VuVec Pos(&ctrl->AIQueryMtx.m[3][0]);
        VuVec Pos2(&cr->ApiPos.x);
        DrawDebugSphere3(&Pos, 1.0f, 0xff80, 0, 2, 2500.0f);
        DrawDebugSphere3(&Pos2, 1.0f, 0x80ff, 0, 2, 2500.0f);
        NuVecDist(&cr->ApiPos, (NUVEC *)&ctrl->AIQueryMtx.m[3][0], NULL);
        return NuVecDist(&cr->ApiPos, (NUVEC *)&ctrl->AIQueryMtx.m[3][0], NULL);
    }
    return 3.4028235e38f;
}

// FUNCTION: BIONICLE 0x43dbe0
static float Condition_IsMinHealth(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && cr->MinHealth >= cr->Health) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43dc20
static float Condition_PercentComplete(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int savedPending = TheProfile.LevelCompletePending;
    int savedState = TheProfile.LevelCompletePendingState;

    TheProfile.LevelCompletePending = Game.LevelsAvailable->CompletionId[Game.LevelsAvailable->CurrentLevelSlot];
    TheProfile.LevelCompletePendingState = DAT_00652cbc->CalcRanking(Game.LevelsAvailable->CurrentLevelSlot);
    TheProfile.CalcGamePendingCompletion(1);
    float percent = TheProfile.GameCompletion;
    TheProfile.LevelCompletePendingState = savedState;
    TheProfile.LevelCompletePending = savedPending;
    return percent;
}

// FUNCTION: BIONICLE 0x43dc80
static float Condition_EverPlayedOutro(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (TheProfile.EverPlayedOutro) {
        return 1.0f;
    }
    return 0.0f;
}

/* The boss's health bars (SetBossHits fills them, BossHit steps through them). */
// GLOBAL: BIONICLE 0x64dca8
static int CurrentBossHit;
// GLOBAL: BIONICLE 0x64dcac
static int NumBossHits;
// GLOBAL: BIONICLE 0x64dcb0
static int BossHits[21];

#define GAMEACT(n) static int Action_##n(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char **params, int nparams, int init, float dt)

// FUNCTION: BIONICLE 0x440120
GAMEACT(PlaySfx) {
    int SfxId;
    float Timer;
    int i;
    char *c;

    if (init) {
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cbe8c
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                c += NuStrLen("name") + 1;
                SfxId = GetSfxId(c);
                processor->action_data4 = (float)SfxId;
            } else {
                // STRING: BIONICLE 0x5cbf50
                c = NuStrIStr(params[i], "duration=");
                if (c != NULL) {
                    // STRING: BIONICLE 0x5cbf44
                    c += NuStrLen("duration") + 1;
                    processor->action_data5 = AIParamToFloatEx(ai, &ai->processor, c);
                }
            }
        }
    }
    SfxId = (int)processor->action_data4;
    Timer = processor->action_data5;
    if (Timer > 0.0f) {
        SetSoundBitsBySingleId(SfxId, SetSfxBit_On);
        PlaySfxById(SfxId, NULL);
        processor->action_data5 = Timer - FRAMETIME;
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x440600
GAMEACT(RequestPirCutScene) {
    char *c;
    int i;
    /* Not initialised in the original: with no id parameter it is whatever its slot holds,
     * which MSVC made init's (0x440606: mov ebp,[esp+0x20], apart from the test's own load). */
    int id;

    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "id");
            if (c != NULL) {
                id = (int)AIParamToFloatEx(ai, &ai->processor, c + 3);
            }
        }
        if (id != 0) {
            return TheFrontEnd->PlayGround.RequestLoadCutScene(id);
        }
        return 0;
    }
    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "id");
        if (c != NULL) {
            id = (int)AIParamToFloatEx(ai, &ai->processor, c + 3);
        }
    }
    return TheFrontEnd->PlayGround.PirCutFinished(id);
}

// FUNCTION: BIONICLE 0x4406d0
GAMEACT(PlayMusic) {
    float &sfx_id = processor->action_data4;
    char *c;
    int i;

    if (theSoundManager == NULL) {
        return 1;
    }
    if (init) {
        sfx_id = -1.0f;
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name");
            if (c != NULL) {
                c += NuStrLen("name") + 1;
                sfx_id = (float)theSoundManager->FindStreamByName(c);
            }
        }
    }
    theSoundManager->SetMusicOverride((short)(int)sfx_id);
    return 1;
}

// FUNCTION: BIONICLE 0x440770
GAMEACT(TriggerDebris) {
    int switch_value = (int)AIParamToFloatEx(ai, &ai->processor, params[0]);

    if (switch_value >= 0) {
        object_switches[switch_value] = 2;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4407a0
GAMEACT(CameraShake) {
    float shake = AIParamToFloatEx(ai, &ai->processor, params[0]);

    if (shake > Game.CameraShake) {
        Game.CameraShake = shake;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4407e0
GAMEACT(Shockwave) {
    int i;
    char *c;
    char *name = NULL;
    Creature *ch;

    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name");
            if (c != NULL) {
                name = c + NuStrLen("name") + 1;
            }
        }
        if (name != NULL && ai != NULL && ai->apiobj != NULL) {
            ch = AI_CREATURE(ai);
            SceneMgr->AddShockWave(name, ch->GetPos(), NULL, 0);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x440870
GAMEACT(ClearLastHitBy) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        cr->LastHitBy = NULL;
        cr->LastHitFlag = 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4408b0
GAMEACT(ClearShotsFired) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        cr->FireCount = 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x441210
GAMEACT(SetGravity) {
    Creature *cr;

    if (ai != NULL && (cr = AI_CREATURE(ai)) != NULL && init) {
        if (nparams == 0) {
            cr->AIGravityAccel = -19.6f;
        } else if (nparams == 1) {
            cr->AIGravityAccel = -AIParamToFloatEx(ai, &ai->processor, params[0]);
        }
        cr->JumpFlag = 1;
        cr->JumpTime = Game.LevelTime + 0.5f;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x441d10
GAMEACT(CapFallSpeed) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init) {
        if (nparams >= 1) {
            cr->FallSpeedCap = AIParamToFloatEx(ai, &ai->processor, params[0]);
            return 1;
        }
        if (nparams == 0) {
            cr->FallSpeedCap = 0.0f;
        }
    }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x441d70
GAMEACT(RequiresHeight) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init) {
            if (nparams >= 1) {
                if (AIParamToFloatEx(ai, &ai->processor, params[0]) == 0.0f) {
                    cr->RequiresHeight = 0;
                    return 1;
                }
                cr->RequiresHeight = 1;
            } else if (nparams == 0) {
                cr->RequiresHeight = 1;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x441df0
GAMEACT(CanWalkOnWalls) {
    Creature *cr;
    TerrainCharacter *tc;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init) {
            tc = CREATURE_TERRCHAR(cr);
            if (nparams >= 1) {
                if (AIParamToFloatEx(ai, &ai->processor, params[0]) == 0.0f) {
                    tc->CanWalkOnWalls = 0;
                } else {
                    tc->CanWalkOnWalls = 1;
                }
            } else if (nparams == 0) {
                tc->CanWalkOnWalls = 1;
            }
            tc->ClimbWallMode = tc->CanWalkOnWalls;
            return 1;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x441e80
GAMEACT(RequiresHiddenNode) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init) {
            if (nparams >= 1) {
                if (AIParamToFloatEx(ai, &ai->processor, params[0]) == 0.0f) {
                    cr->RequiresHiddenNode = 0;
                    return 1;
                }
                cr->RequiresHiddenNode = 1;
            } else if (nparams == 0) {
                cr->RequiresHiddenNode = 1;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4420c0
GAMEACT(SetCruiseHeight) {
    Creature *cr;

    if (ai != NULL && (cr = AI_CREATURE(ai)) != NULL && init) {
        if (nparams == 1) {
            cr->CruisingHeight = AIParamToFloatEx(ai, &ai->processor, params[0]);
        } else {
            cr->CruisingHeight = 0.0f;
        }
        cr->MovementMode = 4;
        cr->Flying = 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442130
GAMEACT(SetMovementMode) {
    Creature *obj;

    if (ai != NULL) {
        obj = AI_CREATURE(ai);
        if (obj != NULL) {
            if (!init) {
                return 1;
            }
            obj->MovementMode = 0;
            if (nparams != 1) {
                return 1;
            }
            // STRING: BIONICLE 0x5cc100
            if (NuStrICmp(params[0], "alwayswalk") == 0) {
                obj->MovementMode = 1;
                return 1;
            // STRING: BIONICLE 0x5cc0f4
            } else if (NuStrICmp(params[0], "alwaysrun") == 0) {
                obj->MovementMode = 2;
                return 1;
            // STRING: BIONICLE 0x5cc0ec
            } else if (NuStrICmp(params[0], "nomove") == 0) {
                obj->MovementMode = 5;
            }
            return 1;
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4421f0
GAMEACT(SetAttackStatus) {
    Creature *obj;
    Creature *opponent;
    unsigned int WantAmAttacking;

    if (ai == NULL) {
        return 1;
    }
    obj = AI_CREATURE(ai);
    if (obj != NULL && init && ai->opponent != NULL && ai->opponent->objptr != NULL &&
        ((Creature *)ai->opponent->objptr)->m_IsPlayer != 0) {
        WantAmAttacking = 0;
        if ((nparams == 1 ? NuStrICmp(params[0], "true") : nparams) == 0) {
            WantAmAttacking = 1;
        }
        if (obj->HasSetAttackMode != WantAmAttacking) {
            theCreatureManager->SetAttackStatus(obj, WantAmAttacking);
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4429c0
GAMEACT(SetInvulnerable) {
    char *pC;
    Creature *cr;
    float invul;
    int i;

    if (ai == NULL) {
        return 1;
    }
    invul = 1.0f;
    /* cr is not initialised when there is no object, in the original as on the PS2 (0x3dc870:
     * movn s3,v0,v0 and nothing else): MSVC reads it from ai's slot there (0x4429e9). */
    if (ai->apiobj != NULL && ai->apiobj->objptr != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            pC = NuStrIStr(params[i], "time=");
            if (pC != NULL) {
                pC += NuStrLen("time=");
                if (cr != NULL) {
                    cr->InvulnerableTime = AIParamToFloatEx(ai, processor, pC);
                    cr->InvulnerableTime = cr->InvulnerableTime + Game.LevelTime;
                }
            } else {
                pC = NuStrIStr(params[i], "creature=");
                if (pC != NULL) {
                    pC += NuStrLen("creature=");
                    cr = theCreatureManager->FindNamedCreature(pC);
                } else {
                    invul = AIParamToFloatEx(ai, processor, params[i]);
                }
            }
        }
    }
    if (cr != NULL) {
        if (invul == 0.0f) {
            cr->Invulnerable = 0;
        } else {
            cr->Invulnerable = 1;
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442b10
GAMEACT(SetTargetable) {
    Creature *cr;

    if (ai != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init) {
            if (nparams > 0) {
                if (AIParamToFloatEx(ai, processor, params[0]) == 0.0f) {
                    cr->Targetable = 0;
                } else {
                    cr->Targetable = 1;
                }
            } else {
                cr->Targetable = 1;
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442b90
GAMEACT(SetLockable) {
    Creature *cr;

    if (ai != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init && nparams > 0) {
            if (AIParamToFloatEx(ai, processor, params[0]) == 0.0f) {
                ((TargetInfo *)cr->Target)->Lockable = 0;
            } else {
                ((TargetInfo *)cr->Target)->Lockable = 1;
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442c00
GAMEACT(SetPushable) {
    Creature *cr;
    int i;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL) {
            if (!init) {
                return 1;
            }
            cr->Pushable = 1;
            for (i = 0; i < nparams; i++) {
                if (NuStrICmp(params[i], "false") == 0) {
                    cr->Pushable = 0;
                }
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442c80
GAMEACT(SetUndead) {
    Creature *cr;
    int i;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL) {
            if (!init) {
                return 1;
            }
            cr->UnDead = 1;
            for (i = 0; i < nparams; i++) {
                if (NuStrICmp(params[i], "false") == 0) {
                    cr->UnDead = 0;
                }
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442d00
GAMEACT(AddLocatorGroup) {
    char *name = NULL;
    char *c;
    int i;

    if (init && aisys != NULL && aisys->nlocators != 0) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                name = c + 5;
            }
        }
        if (name != NULL && ((GameAI *)DAT_0064dc80)->LocatorGroups->GetLocatorGroup(name) == NULL) {
            ((GameAI *)DAT_0064dc80)->LocatorGroups->AddLocatorGroup(((GameAI *)DAT_0064dc80)->aisys, name, 0);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442d90
GAMEACT(ReleaseLocator) {
    Creature *cr;

    if (init && ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        cr->ai_locator = NULL;
        ((GameAI *)DAT_0064dc80)->LocatorGroups->ReleaseLocator(cr);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x443840
GAMEACT(ClearSpline) {
    Creature *cr = NULL;

    if (init) {
        if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
            cr = AI_CREATURE(ai);
        }
        cr->aispline = NULL;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x443880
GAMEACT(CanUseSpline) {
    Creature *cr = NULL;

    if (init) {
        if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
            cr = AI_CREATURE(ai);
        }
        if (nparams > 0) {
            cr->CanUseSpline = (int)AIParamToFloatEx(ai, processor, params[0]);
            return 1;
        }
        cr->CanUseSpline = 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4442f0
GAMEACT(GoToLevelPath) {
    if (ai != NULL && ai->apiobj != NULL) {
        if (init && aisys != NULL && ai->pathinfo.path != NULL && ai->pathinfo.cnx != NULL &&
            ai->pathinfo.path != aisys->aipathsys->levelpath) {
            AISysCharacterSetPath(ai, aisys->aipathsys->levelpath);
            AISysGetCharacterPathPos(aisys, ai->apiobj, ai, 255, 1);
            return 1;
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x446280
GAMEACT(DestroySelf) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        cr->DestroyImmediately = 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4462b0
GAMEACT(DamageSelf) {
    int Damage;
    Creature *cr;
    int i;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (init) {
            Damage = 1;
            for (i = 0; i < nparams; i++) {
                Damage = (int)AIParamToFloatEx(ai, processor, params[i]);
            }
            cr->GenericDamage(Damage, 0, NULL, NULL, 0);
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x446330
GAMEACT(ClampTurnSpeed) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (init && cr != NULL) {
            if (nparams == 1) {
                cr->ClampTurnSpeed = (float)(int)(AIParamToFloatEx(ai, &ai->processor, params[0]) * 182.04445f);
            } else {
                cr->ClampTurnSpeed = 0.0f;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x447590
GAMEACT(AnimSet) {
    Creature *cr;
    char *c;
    int i;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (init) {
            for (i = 0; i < nparams; i++) {
                // STRING: BIONICLE 0x5cc5b4
                c = NuStrIStr(params[i], "set=");
                if (c != NULL) {
                    c += NuStrLen("set=");
                } else {
                    c = params[i];
                }
                cr->AnimSet = (int)(AIParamToFloatEx(ai, &ai->processor, c) + 0.5f);
                if (cr->AnimSet < 0 || cr->AnimSet >= 4) {
                    cr->AnimSet = 0;
                }
            }
            return 1;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x447ea0
GAMEACT(PlayDead) {
    Creature *cr = AI_CREATURE(ai);

    if (cr->DeathAnimState >= 0) {
        cr->AnimQueue.PushState(cr->DeathAnimState, 10, 2, 0.5f, -1);
    } else {
        cr->AnimQueue.PushAnim(cr->AnimSet, 10, 2, 0.5f, -1);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x448200
GAMEACT(FixCritter) {
    int i;
    APIOBJECT *opp;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &ai->speed)) {
                if (NuStrICmp(params[i], "ignore_radius") == 0) {
                    processor->action_data1 |= 2;
                } else if (NuStrICmp(params[i], "can_go_off_path") == 0) {
                    processor->action_data1 |= 1;
                } else {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                }
            }
        }
    }
    opp = ai->opponent;
    if (opp != NULL && opp->ai != NULL) {
        FollowAPIObject(ai->apiobj, opp, processor->action_data1, ai->goalrange);
        if (ai->opponent_rng < ai->goalrange) {
            ((Creature *)ai->opponent->objptr)->Deconstract();
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4485f0
GAMEACT(SetMinHealth) {
    int i;
    int iVal;
    char *pC;
    Creature *pObj;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        pObj = AI_CREATURE(ai);
        iVal = pObj->MaxHealth;
        if (init) {
            for (i = 0; i < nparams; i++) {
                if ((pC = NuStrIStr(params[i], "creature=")) != NULL) {
                    pC += NuStrLen("creature=");
                    pObj = theCreatureManager->FindNamedCreature(pC);
                    if (pObj != NULL) {
                        iVal = pObj->MaxHealth;
                    }
                } else if ((pC = NuStrIStr(params[i], "percent=")) != NULL) {
                    pC += NuStrLen("percent=");
                    float pct = AIParamToFloatEx(ai, &ai->processor, pC);
                    iVal = (int)(pct * (float)pObj->MaxHealth);
                } else if ((pC = NuStrIStr(params[i], "value=")) != NULL) {
                    pC += NuStrLen("value=");
                    iVal = (int)AIParamToFloatEx(ai, &ai->processor, pC);
                } else {
                    iVal = (int)AIParamToFloatEx(ai, processor, params[i]);
                }
            }
        }
        pObj->MinHealth = iVal;
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448750
GAMEACT(OverrideRunSpeed) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        cr->SpeedOverride = AIParamToFloat(processor, params[0]);
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448790
GAMEACT(SetOnHitFrequency) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        cr->MaxOnHitFrequency = AIParamToFloat(processor, params[0]);
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4487d0
GAMEACT(SetEvent) {
    int i;
    char *c;
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && init) {
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc730
            c = NuStrIStr(params[i], "OnHit=");
            if (c != NULL) {
                c += NuStrLen("OnHit=");
                cr->OnHitEnabled = (int)AIParamToFloatEx(ai, &ai->processor, c);
            } else {
                // STRING: BIONICLE 0x5cc728
                c = NuStrIStr(params[i], "OnDead=");
                if (c != NULL) {
                    c += NuStrLen("OnDead=");
                    cr->OnDeadEnabled = (int)AIParamToFloatEx(ai, &ai->processor, c);
                } else {
                    // STRING: BIONICLE 0x5cc718
                    c = NuStrIStr(params[i], "OnResurrected=");
                    if (c != NULL) {
                        c += NuStrLen("OnResurrected=");
                        cr->OnResurrectedEnabled = (int)AIParamToFloatEx(ai, &ai->processor, c);
                    }
                }
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448910
GAMEACT(SetVulnerability) {
    char *c;
    int i;
    int find_shootable;
    int flags;
    SHOOTABLE *shootable;

    if (init) {
        find_shootable = 0;
        shootable = NULL;
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc564
            c = NuStrIStr(params[i], "obj=");
            if (c != NULL) {
                c += NuStrLen("obj=");
                for (; find_shootable < DAT_006517c0->ShootableCount && shootable == NULL; find_shootable++) {
                    if (NuStrIStr(DAT_006517c0->ShootableData[find_shootable].Name, c) != NULL) {
                        shootable = &DAT_006517c0->ShootableData[find_shootable];
                    }
                }
            } else {
                flags = ConvertNameToId(VulnerableList, params[i]);
                if (shootable != NULL && flags != -1) {
                    shootable->Init->Vulnerable |= flags;
                }
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448bd0
GAMEACT(SetCreatureState) {
    int i;
    char *c;
    char *Name;
    char *State;
    Creature *cr;

    if (init) {
        Name = NULL;
        State = NULL;
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                Name = c + NuStrLen("name=");
            } else {
                c = NuStrIStr(params[i], "state=");
                if (c != NULL) {
                    State = c + NuStrLen("state=");
                }
            }
        }
        if (Name != NULL && State != NULL && (cr = theCreatureManager->FindNamedCreature(Name)) != NULL) {
            if (AIScriptSetBaseScriptStateByName(&((AIPACKET *)&cr->ai_base_aiscript)->processor, State) != 0) {
                AIScriptProcess(GAMEAI_AISYS(DAT_0064dc80), (APIOBJECT *)((char *)cr + 0x28),
                                (AIPACKET *)&cr->ai_base_aiscript, &((AIPACKET *)&cr->ai_base_aiscript)->processor,
                                FRAMETIME);
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448cd0
GAMEACT(ResetPuzzle) {
    int i;
    char *c;
    char *Name;
    PUZZLE *puzz;

    if (init) {
        Name = NULL;
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                c += NuStrLen("name=");
                Name = c;
            }
        }
        if (Name != NULL && (puzz = DAT_006517c0->FindPuzzleByName(Name)) != NULL) {
            DAT_006517c0->ResetPuzzle(puzz, -1);
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448d50
GAMEACT(ForcePlayerOpponent) {
    int value;

    if (init) {
        value = 1;
        if (nparams != 0) {
            value = (int)AIParamToFloatEx(ai, processor, params[0]);
        }
        Game.ForcePlayerOpponent = value;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448d90
GAMEACT(SetPickupLocator) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && init && nparams >= 0) {
        cr->PickupLocator = AIPathFindLocator(aisys, params[0]);
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448de0
GAMEACT(DestroyShootable) {
    int i;
    char give_reward = 0;
    char *name = NULL;
    char *c;
    SHOOTABLE *shootable;

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "name=");
        if (c != NULL) {
            c += NuStrLen("name=");
            name = c;
        }
        // STRING: BIONICLE 0x5cc73c
        c = NuStrIStr(params[i], "withreward");
        if (c != NULL) {
            give_reward = 1;
        }
    }
    if (name != NULL) {
        shootable = DAT_006517c0->FindShootableByName(name);
        if (shootable != NULL && shootable->Triggered == 0) {
            if (!give_reward) {
                shootable->Init->MinLegoPickups = 0;
                shootable->Init->MaxLegoPickups = 0;
                shootable->Init->HealthPickupChance = 0.0f;
                shootable->Init->NumZamorspheres[0] = 0;
                shootable->Init->NumZamorspheres[1] = 0;
                shootable->Init->NumZamorspheres[2] = 0;
                shootable->Init->NumCanisters[0] = 0;
                shootable->Init->NumCanisters[1] = 0;
            }
            DAT_006517c0->TriggerShootable(shootable, NULL);
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448f00
GAMEACT(AttachTo) {
    Creature *cr = AI_CREATURE(ai);
    char *name = NULL;
    char *c;
    int i;

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "name=");
        if (c != NULL) {
            name = c + NuStrLen("name=");
        }
        if (name != NULL) {
            cr->AttachedTo = theCreatureManager->FindNamedCreature(name);
        } else {
            cr->AttachedTo = NULL;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448f90
GAMEACT(WaitForMessage) {
    AIMESSAGE *message;
    float value = 0.0f;
    char *name = NULL;
    char *c;
    int i;
    char equal = 1;

    if (nparams > 0) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                c += NuStrLen("name=");
                name = c;
            } else {
                c = NuStrIStr(params[i], "value=");
                if (c != NULL) {
                    c += NuStrLen("value=");
                    value = AIParamToFloatEx(ai, processor, c);
                } else {
                    // STRING: BIONICLE 0x5cc748
                    c = NuStrIStr(params[i], "value!=");
                    if (c != NULL) {
                        c += NuStrLen("value!=");
                        value = AIParamToFloatEx(ai, processor, c);
                        equal = 0;
                    }
                }
            }
        }
        if (name != NULL && (message = CheckAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), name, NULL)) != NULL) {
            if (equal) {
                if (message->val == value) {
                    return 1;
                }
                return 0;
            }
            if (message->val == value) {
                return 0;
            }
            return 1;
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4490c0
GAMEACT(DamageCreature) {
    Creature *cr = NULL;
    int damage = 0;
    char *c;
    int i;

    if (nparams > 0) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                c += NuStrLen("name=");
                cr = theCreatureManager->FindNamedCreature(c);
            } else {
                c = NuStrIStr(params[i], "value=");
                if (c != NULL) {
                    c += NuStrLen("value=");
                    damage = (int)AIParamToFloatEx(ai, processor, c);
                } else {
                    // STRING: BIONICLE 0x5cc750
                    if (NuStrIStr(params[i], "killcreature") != NULL && cr != NULL) {
                        cr->MinHealth = 0;
                        damage = cr->MaxHealth;
                    }
                }
            }
        }
        if (cr != NULL) {
            cr->GenericDamage(damage, 0, NULL, NULL, 0);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4491c0
GAMEACT(SetPosition) {
    int i;
    char *c;
    NUHSPECIAL sph;
    Creature *cr = AI_CREATURE(ai);
    AILOCATOR *loc;
    NUVEC *pos;

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "obj=");
        if (c != NULL) {
            c += NuStrLen("obj=");
            if (NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &sph, c, 0) != 0) {
                pos = NuSpecialGetDrawPos(&sph);
                *(NUVEC *)&cr->GetPos() = *pos;
            }
        } else {
            c = NuStrIStr(params[i], "locator=");
            if (c != NULL) {
                c += NuStrLen("locator=");
                loc = AIPathFindLocator(aisys, c);
                if (loc != NULL) {
                    pos = &loc->pos;
                    *(NUVEC *)&cr->GetPos() = *pos;
                }
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4492c0
GAMEACT(ResetHitTarget) {
    int i;
    int j;
    char *c;
    HITTARGET *hit = NULL;
    Creature *cr = AI_CREATURE(ai);

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "name=");
        if (c != NULL) {
            c += NuStrLen("name=");
            for (j = 0; j < cr->cdata->NumSubTargets; j++) {
                if (NuStrICmp(c, cr->HitTargets[j].Data->Name) == 0) {
                    hit = &cr->HitTargets[j];
                }
            }
        }
        if (hit != NULL) {
            hit->Health = hit->Data->InitialHealth;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4493a0
GAMEACT(SetHitTargetHealth) {
    int i;
    int j;
    int health;
    int previous_health;
    int show_damage = 0;
    char *c;
    HITTARGET *hit = NULL;
    Creature *cr = AI_CREATURE(ai);

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "name=");
        if (c != NULL) {
            c += NuStrLen("name=");
            for (j = 0; j < cr->cdata->NumSubTargets; j++) {
                if (hit != NULL) {
                    break;
                }
                if (NuStrICmp(c, cr->HitTargets[j].Data->Name) == 0) {
                    hit = &cr->HitTargets[j];
                }
            }
        } else {
            c = NuStrIStr(params[i], "value=");
            if (c != NULL) {
                c += NuStrLen("value=");
                health = (int)AIParamToFloatEx(ai, processor, c);
                if (health < 0) {
                    health = 0;
                }
            } else {
                // STRING: BIONICLE 0x5cc76c
                c = NuStrIStr(params[i], "value-=");
                if (c != NULL) {
                    c += NuStrLen("value-=");
                    if (hit != NULL) {
                        health = hit->Health - (int)AIParamToFloatEx(ai, processor, c);
                    }
                    if (health < 0) {
                        health = 0;
                    }
                // STRING: BIONICLE 0x5cc760
                } else if (NuStrIStr(params[i], "ShowDamage") != NULL) {
                    show_damage = 1;
                    previous_health = hit->Health;
                }
            }
        }
        if (hit != NULL) {
            hit->Health = health;
        }
        if (show_damage) {
            TheTargetManager->RegisterTargetDamage((TargetInfo *)hit->Target, (float)previous_health / (float)hit->Data->InitialHealth,
                                                   (float)health / (float)hit->Data->InitialHealth, 0);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4495c0
GAMEACT(SetHitTargetEnabled) {
    int i;
    int j;
    char *c;
    HITTARGET *hit = NULL;
    int enabled = 1;
    Creature *cr = AI_CREATURE(ai);

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "name=");
        if (c != NULL) {
            c += NuStrLen("name=");
            for (j = 0; j < cr->cdata->NumSubTargets; j++) {
                if (hit != NULL) {
                    break;
                }
                if (NuStrICmp(c, cr->HitTargets[j].Data->Name) == 0) {
                    hit = &cr->HitTargets[j];
                }
            }
        } else if (NuStrIStr(params[i], "true") != NULL) {
            enabled = 1;
        } else if (NuStrIStr(params[i], "false") != NULL) {
            enabled = 0;
        }
        if (hit != NULL) {
            hit->Enabled = enabled;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449700
GAMEACT(SetColliderEnabled) {
    int i;
    int j;
    char *c;
    COLLIDER *col = NULL;
    int enabled = 1;
    Creature *cr = AI_CREATURE(ai);

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "name=");
        if (c != NULL) {
            c += NuStrLen("name=");
            for (j = 0; j < cr->cdata->NumColliderData; j++) {
                if (col != NULL) {
                    break;
                }
                if (NuStrICmp(c, cr->Colliders[j].Data->Name) == 0) {
                    col = &cr->Colliders[j];
                }
            }
        } else if (NuStrIStr(params[i], "true") != NULL) {
            enabled = 1;
        } else if (NuStrIStr(params[i], "false") != NULL) {
            enabled = 0;
        }
        if (col != NULL) {
            col->Enabled = enabled;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449830
GAMEACT(SetHaloOnHitTargets) {
    int i;

    for (i = 0; i < nparams; i++) {
        Creature::HitTargetHaloEnabled = NuStrIStr(params[i], "true") != NULL;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449870
GAMEACT(SetPlayerToa) {
    int toa = 0;
    int i;

    for (i = 0; i < nparams; i++) {
        if (NuStrIStr(params[i], "random") != NULL) {
            toa = (int)(NuRandFloat() * 6.0f);
        }
        // STRING: BIONICLE 0x5cc774
        if (NuStrIStr(params[i], "MostPowerful") != NULL) {
            if (TheProfile.TotalCreatureWeaponKills[0] != 0) {
                toa = 0;
            }
            if (TheProfile.TotalCreatureWeaponKills[1] != 0) {
                toa = 1;
            }
            if (TheProfile.TotalCreatureWeaponKills[2] != 0) {
                toa = 2;
            }
            if (TheProfile.TotalCreatureWeaponKills[3] != 0) {
                toa = 3;
            }
            if (TheProfile.TotalCreatureWeaponKills[4] != 0) {
                toa = 4;
            }
            if (TheProfile.TotalCreatureWeaponKills[5] != 0) {
                toa = 5;
            }
        } else {
            toa = (int)AIParamToFloatEx(ai, processor, params[i]);
        }
    }
    DAT_00652cbc->CurrentCharacterSlot = toa;
    return 1;
}

// FUNCTION: BIONICLE 0x449970
GAMEACT(SetContextMovementEnabled) {
    int i;

    for (i = 0; i < nparams; i++) {
        DAT_006517c0->ContextMovementDisabled = NuStrIStr(params[i], "true") == NULL;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4499c0
GAMEACT(SetGlass) {
    Creature *cr = AI_CREATURE(ai);
    int on = 0;
    int i;

    if (init) {
        processor->action_data4 = Game.LevelTime;
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "true") != NULL) {
                on = 1;
            } else if (NuStrIStr(params[i], "false") != NULL) {
                on = 0;
            } else if (NuStrIStr(params[i], "wait") != NULL) {
                processor->action_data4 = cr->cdata->GlassFadeTime + processor->action_data4;
            }
        }
        if (on) {
            cr->ForceGlassOn = 1;
        } else {
            cr->ForceGlassOn = 0;
        }
        cr->ForceGlassOff = 1 - cr->ForceGlassOn;
    }
    if (Game.LevelTime < processor->action_data4) {
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449ad0
GAMEACT(ForceLookAtOpponent) {
    Creature *cr;
    int on;
    int i;

    cr = AI_CREATURE(ai);
    on = 1;
    if (init) {
        processor->action_data4 = Game.LevelTime;
        for (i = 0; nparams > i; i++) {
            if (NuStrIStr(params[i], "true") != NULL) {
                on = 1;
            } else if (NuStrIStr(params[i], "false") != NULL) {
                on = 0;
            }
        }
        if (on) {
            cr->ForceLookAtOpponent = 1;
        } else {
            cr->ForceLookAtOpponent = 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449dc0
GAMEACT(ResetToCheckpoint) {
    /* Not initialised in the original: with no name parameter it passes whatever its slot holds,
     * which MSVC made nparams' (0x449dc5: mov ebx,[esp+0x18]). */
    char *name;
    int keepMasks = 0;
    int i;

    for (i = 0; i < nparams; i++) {
        // STRING: BIONICLE 0x5cc794
        if (NuStrIStr(params[i], "KeepMasks") != NULL) {
            keepMasks = 1;
        } else {
            name = params[i];
        }
    }
    if (DAT_00652cbc != NULL) {
        DAT_00652cbc->ResetToCheckpoint(name, keepMasks);
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449fa0
GAMEACT(SetForceShieldInvisible) {
    Creature *cr;
    Creature *unset;
    int invisible = 0;
    char *c;
    int i;

    cr = (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) ? AI_CREATURE(ai) : unset;
    for (i = 0; i < nparams; i++) {
        if (NuStrIStr(params[i], "true") != NULL) {
            invisible = 1;
        }
        c = NuStrIStr(params[i], "creature=");
        if (c != NULL) {
            c += NuStrLen("creature=");
            cr = theCreatureManager->FindNamedCreature(c);
        }
    }
    if (cr != NULL) {
        cr->ForceShieldInvisible = invisible;
        return 1;
    }
    return 1;
}

/* cr and vfx are left uninitialised as in the original (a script without creature= or vfx= reads garbage there). */
// FUNCTION: BIONICLE 0x44a050
GAMEACT(CreateVisual) {
    Creature *cr;
    char *vfx;
    char *c;
    int i;

    for (i = 0; i < nparams; i++) {
        // STRING: BIONICLE 0x5cc7c8
        c = NuStrIStr(params[i], "vfx=");
        if (c != NULL) {
            c += NuStrLen("vfx=");
            vfx = c;
        }
        c = NuStrIStr(params[i], "creature=");
        if (c != NULL) {
            c += NuStrLen("creature=");
            cr = theCreatureManager->FindNamedCreature(c);
        }
    }
    if (cr == NULL && ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (cr != NULL && vfx != NULL) {
        VFX_TriggerByName(vfx, (NUMTX *)&CREATURE_TERRCHAR(cr)->Mtx);
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a120
GAMEACT(SetShootableActive) {
    SHOOTABLE *shootable;
    char *name = NULL;
    char *c;
    int active = 1;
    int i;

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "name=");
        if (c != NULL) {
            name = c + NuStrLen("name=");
        }
        if (NuStrIStr(params[i], "false")) {
            active = 0;
        }
    }
    if (name != NULL) {
        shootable = DAT_006517c0->FindShootableByName(name);
        if (shootable != NULL) {
            shootable->Active = active;
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a500
GAMEACT(RenameShootableIfTriggered) {
    int i;
    char *c;
    char *from;
    char *to;
    SHOOTABLE *shoot;

    if (init) {
        from = NULL;
        to = NULL;
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "From=");
            if (c != NULL) {
                c += NuStrLen("From=");
                from = c;
            } else {
                c = NuStrIStr(params[i], "To=");
                if (c != NULL) {
                    c += NuStrLen("To=");
                    to = c;
                }
            }
        }
        if (from != NULL && to != NULL) {
            if (NuStrLen(from) == NuStrLen(to) && (shoot = DAT_006517c0->FindShootableByName(from)) != NULL && shoot->Active == 0) {
                NuStrCpy(shoot->Name, to);
            }
            return 1;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a5f0
GAMEACT(SetBossCreature) {
    Creature *cr;
    int i;
    int is_boss;
    int show_health;

    if (init && ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        is_boss = 1;
        show_health = 1;
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "false") != NULL) {
                is_boss = 0;
            // STRING: BIONICLE 0x5cc7d8
            } else if (NuStrIStr(params[i], "noshowhealth") != NULL) {
                show_health = 0;
            }
        }
        if (is_boss) {
            if (!show_health) {
                cr->Boss = 1;
                return 1;
            }
            theCreatureManager->SetBossCreature(cr);
            return 1;
        }
        theCreatureManager->SetBossCreature(NULL);
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a6c0
GAMEACT(SetBossHits) {
    Creature *cr = NULL;
    char *c;
    int is_append;
    int i;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (init) {
        // STRING: BIONICLE 0x5cc7e8
        if (nparams == 0 || NuStrIStr(params[0], "append") == NULL) {
            is_append = 0;
            memset(BossHits, 0, sizeof(BossHits));
            NumBossHits = 0;
            CurrentBossHit = 0;
        } else {
            is_append = 1;
        }
        for (i = is_append; i < nparams; i++) {
            c = NuStrIStr(params[i], "creature=");
            if (c != NULL) {
                c += NuStrLen("creature=");
                cr = theCreatureManager->FindNamedCreature(c);
            } else {
                BossHits[NumBossHits] = (int)AIParamToFloatEx(ai, processor, params[i]);
                NumBossHits++;
            }
        }
        if (cr != NULL && !is_append) {
            cr->Health = BossHits[CurrentBossHit];
            cr->MaxHealth = BossHits[CurrentBossHit++];
            cr->MinHealth = BossHits[CurrentBossHit];
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a820
GAMEACT(BossHit) {
    Creature *cr = NULL;
    char *c;
    int i;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "creature=");
            if (c != NULL) {
                c += NuStrLen("creature=");
                cr = theCreatureManager->FindNamedCreature(c);
            }
        }
        if (cr != NULL) {
            cr->Health = BossHits[CurrentBossHit];
            if (CurrentBossHit < NumBossHits - 1) {
                CurrentBossHit++;
                cr->MinHealth = BossHits[CurrentBossHit];
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a8e0
GAMEACT(SpecialObject) {
    NUHSPECIAL sph;
    char *c;
    int set_visibility = 0;
    int vis = 0;
    int reset = 0;
    int i;

    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                c += NuStrLen("name=");
                NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &sph, c, 1);
            }
            // STRING: BIONICLE 0x5cc7f8
            c = NuStrIStr(params[i], "visiable=");
            if (c != NULL) {
                c += NuStrLen("visiable=");
                vis = (int)AIParamToFloatEx(ai, processor, c);
                set_visibility = 1;
            }
            // STRING: BIONICLE 0x5cc7f0
            c = NuStrIStr(params[i], "reset");
            if (c != NULL) {
                reset = 1;
            }
        }
        if (NuSpecialExistsFn(&sph) != 0) {
            if (set_visibility) {
                NuSpecialSetVisibility(&sph, vis);
            }
            if (reset) {
                NuSpecialSetDrawMtx(&sph, NuSpecialGetMtx(&sph));
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44aa10
GAMEACT(SetCollision) {
    Creature *cr = NULL;
    int i;
    char *c;
    int col;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "creature=");
            if (c != NULL) {
                c += NuStrLen("creature=");
                cr = theCreatureManager->FindNamedCreature(c);
            } else {
                col = (int)AIParamToFloatEx(ai, processor, params[i]);
            }
        }
        if (cr != NULL) {
            cr->NoCollision = col == 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44aaf0
GAMEACT(SetRadarBlip) {
    Creature *cr = NULL;
    int i;
    char *c;
    int blip;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "creature=");
            if (c != NULL) {
                c += NuStrLen("creature=");
                cr = theCreatureManager->FindNamedCreature(c);
            } else {
                blip = (int)AIParamToFloatEx(ai, processor, params[i]);
            }
        }
        if (cr != NULL) {
            cr->NoRadarBlip = blip == 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44abd0
GAMEACT(AllowLockedRotation) {
    Creature *cr = NULL;
    int allow = 1;
    int i;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "false") != NULL) {
                allow = 0;
            }
        }
        if (cr != NULL) {
            cr->AllowedToTurnWhilstAnimLocked = allow;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44ac70
GAMEACT(SetTurnWithoutAnim) {
    Creature *cr = NULL;
    int allow = 1;
    int i;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "false") != NULL) {
                allow = 0;
            }
        }
        if (cr != NULL) {
            cr->TurnWithoutAnim = allow;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44ae60
GAMEACT(SetIgnoreHitAnim) {
    Creature *cr = NULL;
    int ignore = 1;
    int i;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        cr = AI_CREATURE(ai);
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "false") != NULL) {
                ignore = 0;
            }
        }
        if (cr != NULL) {
            cr->IgnoreHitAnim = ignore;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44af00
GAMEACT(SetRadarFriendly) {
    int friendly;
    int i;
    Creature *cr;

    if (!(ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL)) {
        return 1;
    }
    friendly = 1;
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "false") != NULL) {
                friendly = 0;
            }
        }
        cr->cdata->IsFriendly = friendly;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44af80
GAMEACT(CalculateDifficulty) {
    TheProfile.CalcCreatureDifficulty();
    return 1;
}

// FUNCTION: BIONICLE 0x44af90
GAMEACT(SetVezon) {
    int is_vezon;
    int i;
    Creature *cr;

    if (!(ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL)) {
        return 1;
    }
    is_vezon = 1;
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "false") != NULL) {
                is_vezon = 0;
            }
        }
        cr->Vezon = is_vezon;
    }
    return 1;
}

#include "charsys/charbase.h"
#include "gui/guimaker/guimaker.h"
extern GUIMaker *theGuiMaker;
extern CreatureData CData;
int charbaseSetAnim(CHARINST *i, int state, int flags);
#include "support.h"
struct VuVecData;
extern VuVecData v010;
#define V010 (*(VuVec *)&v010)

// FUNCTION: BIONICLE 0x4447b0
GAMEACT(VisorakSpawnRandomNormal) {
    VuVec v;
    TerrainCharacter *tc;

    if (ai != NULL && ai->apiobj != NULL && ai->apiobj->objptr != NULL && init) {
        tc = TERRCHAR(AI_CREATURE(ai));
        v.Set(0.0f, 0.0f, 1.0f);
        NuVecRotateY((NUVEC *)&v, (NUVEC *)&v, NuRandInt());
        tc->Upwards = v;
        TC_ROW(tc, 1) = v;
        TC_ROW(tc, 2) = -V010;
        NuVecCross((NUVEC *)&v, (NUVEC *)&TC_ROW(tc, 1), (NUVEC *)&TC_ROW(tc, 2));
        TC_ROW(tc, 0) = v;
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4448e0
GAMEACT(VisorakSpawnPlayerNormal) {
    Creature *cr;
    VuVec v;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && DAT_00652cbc != NULL && init) {
        TERRCHAR(cr)->Upwards = PLAYER_TERRCHAR(DAT_00652cbc)->Upwards;
        TC_ROW(TERRCHAR(cr), 1) = TERRCHAR(cr)->Upwards;
        TC_ROW(TERRCHAR(cr), 2) = -TC_ROW(PLAYER_TERRCHAR(DAT_00652cbc), 2);
        NuVecCross((NUVEC *)&TC_ROW(TERRCHAR(cr), 0), (NUVEC *)&TC_ROW(TERRCHAR(cr), 1), (NUVEC *)&TC_ROW(TERRCHAR(cr), 2));
    }
    return 1;
}

// FUNCTION: BIONICLE 0x444980
GAMEACT(VisorakWallMove) {
    Creature *cr;
    Creature *opponent;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        if (TERRCHAR(cr)->OnGround != 0 && ai->opponent != NULL && ai->opponent->ai != NULL &&
            (opponent = (Creature *)ai->opponent->objptr) != NULL) {
            AIMoveInstruction(ai, &CREATURE_AI(opponent)->pathpos, 0.0f, &CREATURE_AI(opponent)->pathinfo, 1, 0.0f);
        }
        return 0;
    }
    return 1;
}

extern float ai_moveradius;
extern float AIFloat_6009f4;

// FUNCTION: BIONICLE 0x441290
GAMEACT(VisorakWebGlide) {
    Creature *cr;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        // STRING: BIONICLE 0x5cc054
        processor->action_data1 = charbaseFindAnimStateByDef(cr->cdata->CharDef, "web_glide_dismount");
        processor->action_data2 = 0;
        cr->JumpFlag = 1;
        cr->JumpTime = Game.LevelTime + 0.5f;
    }
    if (TERRCHAR(cr)->OnGround == 0) {
        if (TERRCHAR(cr)->Height > 0.0f) {
            processor->action_data2 = 1;
        }
        if (!(TERRCHAR(cr)->Height > AIFloat_6009f4) && processor->action_data2 != 0) {
            cr->AnimQueue.PushState(processor->action_data1, 13, 0, 0.5f, -1);
            return 0;
        }
        cr->AnimQueue.PushAnim(cr->AnimSet, 13, 0, 0.5f, -1);
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x443750
GAMEACT(GetSpline) {
    Creature *cr = NULL;
    char *c;
    char *name;
    float range;
    int i;

    if (init) {
        if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
            cr = AI_CREATURE(ai);
        }
        name = NULL;
        range = 1.0f;
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                name = c + 5;
            } else {
                // STRING: BIONICLE 0x5cc2b0
                c = NuStrIStr(params[i], "range=");
                if (c != NULL) {
                    range = AIParamToFloatEx(ai, processor, c + 6);
                }
            }
        }
        if (cr != NULL) {
            if (cr->CanUseSpline) {
                ((GameAI *)DAT_0064dc80)->AssignSplinePath(cr, name, range);
                return 1;
            }
            cr->aispline = NULL;
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449cf0
GAMEACT(RestoreAnims) {
    Creature *cr = AI_CREATURE(ai);
    char *from = NULL;
    char *c;
    int i;
    creaturedata_s *from_data;

    for (i = 0; i < nparams; i++) {
        // STRING: BIONICLE 0x5cc78c
        c = NuStrIStr(params[i], "From=");
        if (c != NULL) {
            from = c + NuStrLen("From=");
        }
    }
    if (from != NULL) {
        from_data = CData.GetCData(from);
        if (from_data != NULL) {
            for (i = 0; i < cr->CharInst->cd->anim_group_cnt; i++) {
                cr->CharInst->cd->anim_groups[i] = from_data->CharDef->anim_groups[i];
                cr->CharInst->cd->anim_groups[i].name++;
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a3d0
GAMEACT(ResetCutscene) {
    float frame = 1.0f;
    int i;
    char *c;
    char *name = NULL;
    instNUGCUTSCENE *inst;

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "name=");
        if (c != NULL) {
            c += NuStrLen("name=");
            name = c;
        } else {
            // STRING: BIONICLE 0x5cc7d0
            c = NuStrIStr(params[i], "frame=");
            if (c != NULL) {
                c += NuStrLen("frame=");
                frame = AIParamToFloatEx(ai, processor, c);
            }
        }
    }
    if (name != NULL) {
        inst = theCutSceneManager->FindCutSceneInst(name);
        if (inst != NULL) {
            if (frame > inst->cutscene->nframes) {
                frame = inst->cutscene->nframes - 1.0f;
            }
            theCutSceneManager->Play((CUTSCENE *)inst, NULL, 1, 0, 1, 0, NULL, -1, NULL, 0);
            inst->cframe = 1.0f > frame ? 1.0f : frame;
            inst->is_paused = 1;
        }
        return 1;
    }
    return 1;
}
// GLOBAL: BIONICLE 0x64eea8
float AI_PRINT_TIMER;
// GLOBAL: BIONICLE 0x64f390
int AI_PRINT_INDEX;
// GLOBAL: BIONICLE 0x64ed28
int LastDeadCount;
// GLOBAL: BIONICLE 0x64dd04
static GUIWindow *printWin;

// FUNCTION: BIONICLE 0x444f50
GAMEACT(SidorakHide) {
    char *pC;
    float min_time;
    float max_time;
    int i;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        if (init) {
            min_time = 0.0f;
            max_time = 10.0f;
            for (i = 0; i < nparams; i++) {
                // STRING: BIONICLE 0x5cc37c
                pC = NuStrIStr(params[i], "mintime=");
                if (pC != NULL) {
                    pC += NuStrLen("mintime=");
                    min_time = AIParamToFloatEx(ai, processor, pC);
                } else {
                    // STRING: BIONICLE 0x5cc370
                    pC = NuStrIStr(params[i], "maxtime=");
                    if (pC != NULL) {
                        pC += NuStrLen("maxtime=");
                        max_time = AIParamToFloatEx(ai, processor, pC);
                    }
                }
            }
            processor->action_data4 = (max_time - min_time) * NuRandFloat() + min_time;
        }
        // STRING: BIONICLE 0x5cc364
        AI_CREATURE(ai)->RequestSpecialAnim("cover_idle", "idle", 5.0f, 1.0f);
        processor->action_data4 -= dt;
        if (!(processor->action_data4 <= 0.0f)) {
            return 0;
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44ad00
GAMEACT(PlayerFaceCreature) {
    Creature *cr = NULL;
    char *c;
    int i;
    VuVec dv;

    if (init && 0 < nparams) {
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc17c
            c = NuStrIStr(params[i], "creature=");
            if (c != NULL) {
                c += NuStrLen("creature=");
                cr = theCreatureManager->FindNamedCreature(c);
            }
            // STRING: BIONICLE 0x5cc804
            if (NuStrIStr(params[i], "boss") != NULL) {
                cr = theCreatureManager->BossCreature;
            }
        }
        if (cr != NULL && DAT_00652cbc != NULL) {
            VuVec v;

            dv = cr->GetPos() - DAT_00652cbc->GetPos();
            v = dv;
            v.y = 0.0f;
            NuVecNorm((NUVEC *)&v, (NUVEC *)&v);
            v.w = 1.0f;
            NuMtxAlignZ((NUMTX *)&PLAYER_TERRCHAR(DAT_00652cbc)->Mtx, (NUVEC *)&v);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449b80
GAMEACT(OverrideAnim) {
    Creature *cr = AI_CREATURE(ai);
    char *animname = NULL;
    char *replacement = NULL;
    char *c;
    int i;
    int ane;
    int rne;
    CHARANIMGROUP temp;

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "From=");
        if (c != NULL) {
            animname = c + NuStrLen("From=");
        } else {
            // STRING: BIONICLE 0x5cc788
            c = NuStrIStr(params[i], "To=");
            if (c != NULL) {
                replacement = c + NuStrLen("To=");
            }
        }
    }
    if (animname != NULL && replacement != NULL) {
        ane = -1;
        rne = -1;
        for (i = 0; i < cr->CharInst->cd->anim_group_cnt; i++) {
            if (NuStrICmp(animname, cr->CharInst->cd->anim_groups[i].name + cr->CharInst->cd->text_base) == 0) {
                ane = i;
            }
            if (NuStrICmp(replacement, cr->CharInst->cd->anim_groups[i].name + cr->CharInst->cd->text_base) == 0) {
                rne = i;
            }
        }
        if (rne != -1 && ane != -1) {
            temp = cr->CharInst->cd->anim_groups[ane];
            cr->CharInst->cd->anim_groups[ane] = cr->CharInst->cd->anim_groups[rne];
            cr->CharInst->cd->anim_groups[rne] = temp;
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449e30
GAMEACT(PrintToScreen) {
    char *c;
    int i;

    if (theGuiMaker == NULL) {
        return 1;
    }
    if (init) {
        AI_PRINT_TIMER = 0.0f;
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc7c0
            c = NuStrIStr(params[i], "index");
            if (c != NULL) {
                // STRING: BIONICLE 0x5cc7b8
                c += NuStrLen("index=");
                AI_PRINT_INDEX = (int)AIParamToFloatEx(ai, processor, c);
            } else {
                // STRING: BIONICLE 0x5cc12c
                c = NuStrIStr(params[i], "time=");
                if (c != NULL) {
                    c += NuStrLen("time=");
                    AI_PRINT_TIMER = (float)(int)AIParamToFloatEx(ai, processor, c);
                }
            }
        }
        if (AI_PRINT_INDEX == 2) {
            // STRING: BIONICLE 0x5cc7ac
            LastDeadCount = (int)GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "DeadCount", NULL);
        }
        if (printWin == NULL) {
            // STRING: BIONICLE 0x5cc7a0
            printWin = theGuiMaker->FindWindow("AI_PRINT", 1);
        }
    }
    if (printWin != NULL) {
        printWin->Activate(1);
    }
    if (AI_PRINT_TIMER > 0.0f) {
        AI_PRINT_TIMER -= FRAMETIME;
        return 0;
    }
    return 1;
}
// FUNCTION: BIONICLE 0x4444c0
GAMEACT(NidhikiFlyingAttack) {
    Creature *cr;
    Creature *opponent;
    int i;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        processor->action_data1 = 0;
        processor->action_data4 = 0.0f;
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc314
            if (NuStrICmp(params[i], "mouth") == 0) {
                processor->action_data1 = 1;
                processor->action_data4 = 0.5f;
                processor->action_data5 = 2.0f;
            }
            // STRING: BIONICLE 0x5cc30c
            else if (NuStrICmp(params[i], "cannon") == 0) {
                processor->action_data1 = 2;
                processor->action_data4 = 1.0f;
                processor->action_data5 = 2.0f;
            }
        }
        processor->action_timer = processor->action_data4;
    }
    if (ai->opponent != NULL && ai->opponent->ai != NULL && (opponent = (Creature *)ai->opponent->objptr) != NULL) {
        if (processor->action_timer >= 0.0f && processor->action_timer - dt < 0.0f) {
            switch (processor->action_data1) {
            case 1:
                cr->CPad.attacks = 1;
                break;
            case 2:
                cr->CPad.attacks = 2;
                break;
            }
        }
        ai->facepos = &opponent->ApiPos;
        processor->action_timer -= dt;
        if (processor->action_timer < -processor->action_data5) {
            return 1;
        }
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x444360
GAMEACT(SetPath) {
    char *c;
    int i;
    int j;
    AIPATH *path;

    if (ai != NULL && ai->apiobj != NULL && init) {
        path = NULL;
        i = 0;
        if (nparams > 0) {
            do {
                // STRING: BIONICLE 0x5cc304
                if (NuStrICmp(params[i], "level") == 0) {
                    path = aisys->aipathsys->levelpath;
                }
                // STRING: BIONICLE 0x5cc2f8
                else if (NuStrICmp(params[i], "opponent") == 0) {
                    if (ai->opponent != NULL && ai->opponent->ai->pathinfo.path != NULL) {
                        path = ai->opponent->ai->pathinfo.path;
                    }
                } else {
                    c = NuStrIStr(params[i], "name=");
                    if (c != NULL) {
                        c += NuStrLen("name=");
                        for (j = 0; j < GAMEAI_AISYS(DAT_0064dc80)->aipathsys->npaths; j++) {
                            if (NuStrICmp(c, GAMEAI_AISYS(DAT_0064dc80)->aipathsys->paths[i]->name) == 0) {
                                path = GAMEAI_AISYS(DAT_0064dc80)->aipathsys->paths[i];
                            }
                        }
                    }
                }
                i++;
            } while (i < nparams);
            if (path != NULL && ai->pathinfo.path != path) {
                AISysCharacterSetPath(ai, path);
                AISysGetCharacterPathPos(aisys, ai->apiobj, ai, 255, 1);
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x441890
GAMEACT(StaticSniperAttack) {
    APIOBJECT *opp;
    float mag;
    Creature *cr;
    Creature *opponent;
    char *c;
    int i;
    VuVec vCreatureToOpponent;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        if (init) {
            processor->action_data5 = 0.0f;
            processor->action_data1 = 0;
            processor->action_timer = 0.0f;
            cr->FireCount = 0;
            for (i = 0; i < nparams; i++) {
                // STRING: BIONICLE 0x5cc014
                c = NuStrIStr(params[i], "delaytime");
                if (c != NULL) {
                    processor->action_data5 = AIParamToFloatEx(ai, &ai->processor, c + 10);
                }
                // STRING: BIONICLE 0x5cc040
                c = NuStrIStr(params[i], "firerange");
                if (c != NULL) {
                    processor->action_data4 = AIParamToFloatEx(ai, &ai->processor, c + 10);
                }
            }
        }
        opp = ai->opponent;
        if (opp != NULL && opp->ai != NULL && opp->objptr != NULL) {
            opponent = (Creature *)opp->objptr;
            processor->action_timer -= dt;
            NuVecSub((NUVEC *)&vCreatureToOpponent, &opponent->ApiPos, &cr->ApiPos);
            vCreatureToOpponent.y = 0.0f;
            mag = NuVecMagSqr((NUVEC *)&vCreatureToOpponent);
            if (processor->action_data4 * processor->action_data4 > mag) {
                ai->facepos = &opponent->ApiPos;
                if (processor->action_timer <= 0.0f) {
                    cr->CPad.attacks = 2;
                    processor->action_timer = processor->action_data5;
                }
            }
        }
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442410
static int FindDodgeLocation(AISYS *aisys, AIPATH *aipath, Creature *cr, float range, VuVec &dest) {
    VuVec dir;
    VuVec pos[2];
    AIPATHINFO pathinfo;
    int i;
    int can_dodge = 0;

    if (CREATURE_AI(cr)->pathinfo.onpath) {
        if (cr->LastHitBy != NULL && Game.GlobalTime - cr->TimeLastHit < 0.1f) {
            dir = cr->LastHitVec;
            NuVecNorm((NUVEC *)&dir, (NUVEC *)&dir);
            dir.w = 1.0f;
        } else if (cr->Opponent != NULL) {
            dir = TC_ROW(TERRCHAR(cr->Opponent), 3) - TC_ROW(TERRCHAR(cr), 3);
            NuVecNorm((NUVEC *)&dir, (NUVEC *)&dir);
            dir.w = 1.0f;
        } else {
            dir = TC_ROW(TERRCHAR(cr), 2);
        }
        dir.x = dir.x * range;
        dir.y = dir.y * range;
        dir.z = dir.z * range;
        pos[0].VuVec::VuVec(cr->GetFootPos());
        pos[1] = pos[0];
        pos[0].x = pos[0].x - dir.z;
        pos[0].z = pos[0].z + dir.x;
        pos[1].x = pos[1].x + dir.z;
        pos[1].z = pos[1].z - dir.x;
        for (i = 0; i < 2; i++) {
            pathinfo = CREATURE_AI(cr)->pathinfo;
            pathinfo.nextcheck = 0;
            AISysGetPathPos(aisys, (NUVEC *)&pos[i], &pathinfo, aipath, 0);
            if (pathinfo.onpath) {
                dest = pos[i];
                can_dodge = 1;
                break;
            }
        }
    }
    return can_dodge;
}

// FUNCTION: BIONICLE 0x442620
GAMEACT(Dodge) {
    Creature *cr = AI_CREATURE(ai);
    VuVec dodge_pos;
    float distance;
    char *c;
    int i;

    if (cr == NULL) {
        return 1;
    }
    {
        if (init) {
            processor->action_timer = 0.0f;
            distance = 3.0f;
            for (i = 0; i < nparams; i++) {
                c = NuStrIStr(params[i], "time=");
                if (c != NULL) {
                    processor->action_timer = AIParamToFloatEx(ai, &ai->processor, c + 5);
                }
                // STRING: BIONICLE 0x5cc124
                c = NuStrIStr(params[i], "dist=");
                if (c != NULL) {
                    distance = AIParamToFloatEx(ai, &ai->processor, c + 5);
                }
            }
            if (FindDodgeLocation(aisys, ai->pathinfo.path, cr, distance, dodge_pos) != 0) {
                *(NUVEC *)&processor->action_pos = *(NUVEC *)&dodge_pos;
            } else {
                processor->action_timer = 0.0f;
            }
        }
        AIMoveInstruction(ai, &processor->action_pos, CREATURE_AI(cr)->mover, &CREATURE_AI(cr)->pathinfo, 1, 0.1f);
        if (ai->opponent != NULL) {
            ai->facepos = &ai->opponent->pos;
        }
        cr->CPad.jump = 1;
        processor->action_timer -= dt;
        return processor->action_timer <= 0.0f ? 1 : 0;
    }
}
// FUNCTION: BIONICLE 0x441a10
GAMEACT(SetVelocity) {
    Creature *cr;
    int i;
    char *c;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && init) {
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc0e8
            c = NuStrIStr(params[i], "x=");
            if (c != NULL) {
                c += NuStrLen("x=");
                TERRCHAR(cr)->Velocity.x = AIParamToFloatEx(ai, processor, c);
            }
            // STRING: BIONICLE 0x5cc0e4
            c = NuStrIStr(params[i], "y=");
            if (c != NULL) {
                c += NuStrLen("y=");
                TERRCHAR(cr)->Velocity.y = AIParamToFloatEx(ai, processor, c);
            }
            // STRING: BIONICLE 0x5cc0e0
            c = NuStrIStr(params[i], "z=");
            if (c != NULL) {
                c += NuStrLen("z=");
                TERRCHAR(cr)->Velocity.z = AIParamToFloatEx(ai, processor, c);
            }
            // STRING: BIONICLE 0x5cc0dc
            c = NuStrIStr(params[i], "x+=");
            if (c != NULL) {
                c += NuStrLen("x+=");
                TERRCHAR(cr)->Velocity.x = AIParamToFloatEx(ai, processor, c) + TERRCHAR(cr)->Velocity.x;
            }
            // STRING: BIONICLE 0x5cc0d8
            c = NuStrIStr(params[i], "y+=");
            if (c != NULL) {
                c += NuStrLen("y+=");
                TERRCHAR(cr)->Velocity.y = AIParamToFloatEx(ai, processor, c) + TERRCHAR(cr)->Velocity.y;
            }
            // STRING: BIONICLE 0x5cc0d4
            c = NuStrIStr(params[i], "z+=");
            if (c != NULL) {
                c += NuStrLen("z+=");
                TERRCHAR(cr)->Velocity.z = AIParamToFloatEx(ai, processor, c) + TERRCHAR(cr)->Velocity.z;
            }
            // STRING: BIONICLE 0x5cc0d0
            c = NuStrIStr(params[i], "x-=");
            if (c != NULL) {
                c += NuStrLen("x-=");
                TERRCHAR(cr)->Velocity.x = TERRCHAR(cr)->Velocity.x - AIParamToFloatEx(ai, processor, c);
            }
            // STRING: BIONICLE 0x5cc0cc
            c = NuStrIStr(params[i], "y-=");
            if (c != NULL) {
                c += NuStrLen("y-=");
                TERRCHAR(cr)->Velocity.y = TERRCHAR(cr)->Velocity.y - AIParamToFloatEx(ai, processor, c);
            }
            // STRING: BIONICLE 0x5cc0c8
            c = NuStrIStr(params[i], "z-=");
            if (c != NULL) {
                c += NuStrLen("z-=");
                TERRCHAR(cr)->Velocity.z = TERRCHAR(cr)->Velocity.z - AIParamToFloatEx(ai, processor, c);
            }
            // STRING: BIONICLE 0x5c7e24
            if (NuStrIStr(params[i], "jump") != NULL) {
                cr->JumpFlag = 1;
                cr->JumpTime = Game.LevelTime + 0.5f;
            }
        }
        return 1;
    }
    return 1;
}
// FUNCTION: BIONICLE 0x448300
GAMEACT(SetHealth) {
    int i;
    int iVal;
    int iPrevVal;
    int iNoDisplay;
    char *pC;
    Creature *pObj = NULL;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        pObj = AI_CREATURE(ai);
        iPrevVal = pObj->Health;
        iVal = pObj->MaxHealth;
    }
    iNoDisplay = 0;
    if (init) {
        for (i = 0; i < nparams; i++) {
            pC = NuStrIStr(params[i], "creature=");
            if (pC != NULL) {
                pC += NuStrLen("creature=");
                pObj = theCreatureManager->FindNamedCreature(pC);
                if (pObj != NULL) {
                    iPrevVal = pObj->Health;
                    iVal = pObj->MaxHealth;
                }
            }
            // STRING: BIONICLE 0x5cc70c
            else if ((pC = NuStrIStr(params[i], "percent=")) != NULL) {
                if (pObj != NULL) {
                    float pct = AIParamToFloatEx(ai, &ai->processor, pC += NuStrLen("percent="));
                    iVal = (int)(pct * (float)pObj->MaxHealth);
                }
            }
            // STRING: BIONICLE 0x5cc704
            else if ((pC = NuStrIStr(params[i], "value=")) != NULL) {
                iVal = (int)AIParamToFloatEx(ai, &ai->processor, pC += NuStrLen("value="));
            }
            // STRING: BIONICLE 0x5cc6f8
            else if (NuStrIStr(params[i], "nodisplay") != NULL) {
                iNoDisplay = 1;
            } else if (NuStrIStr(params[i], "NearlyDead") != NULL) {
                iVal = 25;
            }
            // STRING: BIONICLE 0x5cc6ec
            else if ((pC = NuStrIStr(params[i], "if_higher")) != NULL) {
                if (pObj != NULL) {
                    float pct = AIParamToFloatEx(ai, &ai->processor, (pC += 1 + NuStrLen("if_higher")));
                    iVal = (int)(pct * (float)pObj->MaxHealth);
                    if (iVal < pObj->Health) {
                        iVal = pObj->Health;
                    }
                }
            }
            // STRING: BIONICLE 0x5cc6dc
            else if ((pC = NuStrIStr(params[i], "if_higher_value")) != NULL) {
                if (pObj != NULL) {
                    iVal = (int)AIParamToFloatEx(ai, &ai->processor, (pC += 1 + NuStrLen("if_higher_value")));
                    if (iVal < pObj->Health) {
                        iVal = pObj->Health;
                    }
                }
            } else {
                iVal = (int)AIParamToFloatEx(ai, processor, params[i]);
            }
        }
    }
    if (pObj == NULL) {
        return 1;
    }
    pObj->Health = iVal;
    if (iVal > pObj->MaxHealth) {
        pObj->MaxHealth = iVal;
    }
    if (!iNoDisplay && !pObj->Boss) {
        TheTargetManager->RegisterTargetDamage((TargetInfo *)pObj->Target, (float)iPrevVal / (float)pObj->MaxHealth, (float)iVal / (float)pObj->MaxHealth, 0);
    }
    if (pObj->Health == 0) {
        CREATURE_APIOBJ(pObj)->dead = 1;
    }
    return 1;
}
// FUNCTION: BIONICLE 0x442280
GAMEACT(BohrokFlyingAttack) {
    Creature *opponent;
    char *c;
    int i;
    Creature *cr;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        processor->action_data1 = 0;
        processor->action_data5 = 0.0f;
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc114
            if (NuStrICmp(params[i], "trackopponent") == 0) {
                processor->action_data1 |= 1;
            } else {
                c = NuStrIStr(params[i], "delaytime");
                if (c != NULL) {
                    processor->action_data5 = AIParamToFloatEx(ai, &ai->processor, c + 10);
                }
                // STRING: BIONICLE 0x5cc00c
                else if (NuStrICmp(params[i], "once") == 0) {
                    processor->action_data1 |= 2;
                }
            }
        }
        processor->action_timer = 0.0f;
    }
    if (ai->opponent != NULL && ai->opponent->ai != NULL && (opponent = (Creature *)ai->opponent->objptr) != NULL) {
        ai->facepos = &opponent->ApiPos;
        if (processor->action_data1 & 1) {
            cr->CruisingHeight = opponent->GetPos().y;
            cr->MovementMode = 3;
        }
        if (processor->action_timer >= 0.0f && processor->action_timer - dt < 0.0f) {
            cr->CPad.attacks = 1;
        }
        processor->action_timer -= dt;
        if (processor->action_timer < -processor->action_data5) {
            processor->action_timer = 0.0f;
            if (processor->action_data1 & 2) {
                return 1;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x43f860
GAMEACT(JumpToGoalPos) {
    Creature *cr;
    cr = AI_CREATURE(ai);
    NUVEC &target_pos = processor->action_pos;
    unsigned char &pre_jump = processor->action_data1;
    int finished = 0;
    VuVec v;
    float mag;
    AIPATHNODE *tonode;
    int toix;

    if (init) {
        toix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
        tonode = &ai->pathinfo.path->nodes[toix];
        /* The original builds the direction to the node and normalises it inline (SSE
         * length), then never uses it. */
        VuVec np;
        *(NUVEC *)&np = tonode->p;
        v = np - TC_ROW(TERRCHAR(cr), 3);
        mag = VuVecLength(&v);
        if (mag > AIFloat_6009e8) {
            float inv;
            inv = 1.0f / mag;
            v.x *= inv;
            v.y *= inv;
            v.z *= inv;
        }
        target_pos = tonode->p;
        cr->JumpToPos = &target_pos;
        pre_jump = 1;
    }
    if (pre_jump != 0) {
        if (cr->ContextMove == 0) {
            cr->CPad.aijump = 1;
            cr->LastTouched = NULL;
        } else {
            pre_jump = 0;
        }
    } else if (cr->ContextMove == 0) {
        finished = 1;
    }
    if (Game.GenFlags[12] != 0) {
        VuVec pos;
        int col;
        *(NUVEC *)&pos = target_pos;
        col = NuRandInt();
        DrawDebugSphere3(&pos, 1.0f, col, 0, 2, 2500.0f);
    }
    return finished;
}
// FUNCTION: BIONICLE 0x4427a0
GAMEACT(Defend) {
    Creature *cr = AI_CREATURE(ai);
    float MinDelay;
    float MaxDelay;
    float LastTime;
    unsigned char &Mode = processor->action_data1;
    float &LastHitTime = processor->action_data4;
    int i;
    char *c;

    if (init) {
        Mode = 1;
        LastHitTime = 0.5f;
        MaxDelay = 0.1f;
        MinDelay = 0.1f;
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc170
            c = NuStrIStr(params[i], "lasthit=");
            if (c != NULL) {
                LastHitTime = AIParamToFloatEx(ai, &ai->processor, c + 8);
                Mode = 1;
            }
            // STRING: BIONICLE 0x5cc164
            c = NuStrIStr(params[i], "lastshotat=");
            if (c != NULL) {
                LastHitTime = AIParamToFloatEx(ai, &ai->processor, c + 11);
                Mode = 2;
            }
            // STRING: BIONICLE 0x5cc154
            c = NuStrIStr(params[i], "lasttargeted=");
            if (c != NULL) {
                LastHitTime = AIParamToFloatEx(ai, &ai->processor, c + 13);
                Mode = 3;
            } else {
                // STRING: BIONICLE 0x5cc14c
                c = NuStrIStr(params[i], "delay=");
                if (c != NULL) {
                    MaxDelay = AIParamToFloatEx(ai, &ai->processor, c + 6);
                    MinDelay = MaxDelay;
                } else {
                    // STRING: BIONICLE 0x5cc140
                    c = NuStrIStr(params[i], "mindelay=");
                    if (c != NULL) {
                        MinDelay = AIParamToFloatEx(ai, &ai->processor, c + 9);
                    } else {
                        // STRING: BIONICLE 0x5cc134
                        c = NuStrIStr(params[i], "maxdelay=");
                        if (c != NULL) {
                            MaxDelay = AIParamToFloatEx(ai, &ai->processor, c + 9);
                        }
                    }
                }
            }
        }
        processor->action_timer = NuRandFloatRange(MinDelay, MaxDelay);
    }
    if (ai->opponent != NULL) {
        ai->facepos = &ai->opponent->pos;
    }
    if (processor->action_timer >= 0.0f) {
        processor->action_timer -= dt;
        return 0;
    }
    if (Mode == 1) {
        LastTime = Game.LevelTime - cr->TimeLastHit;
    } else if (Mode == 2) {
        LastTime = Game.LevelTime - cr->TimeLastShotAt;
    } else if (Mode == 3) {
        LastTime = Game.LevelTime - cr->TimeLastTargeted;
    }
    if (LastHitTime > LastTime) {
        cr->CPad.defend = 1;
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4408e0
GAMEACT(RequestAnim) {
    int i;
    char *c;
    char *anim;
    char *type;
    float expires;
    float priority;
    int force;
    Creature *cr;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        anim = NULL;
        processor->action_data1 = 0;
        // STRING: BIONICLE 0x5c8468
        type = "attack";
        expires = 5.0f;
        priority = -1.0f;
        force = 0;
        if (0 >= nparams) {
            return 1;
        }
        i = 0;
        while (i < nparams) {
            // STRING: BIONICLE 0x5cc004
            c = NuStrIStr(params[i], "type=");
            if (c != NULL) {
                type = c + 5;
            }
            // STRING: BIONICLE 0x5cbffc
            c = NuStrIStr(params[i], "anim=");
            if (c != NULL) {
                anim = c + 5;
            }
            // STRING: BIONICLE 0x5cbff0
            c = NuStrIStr(params[i], "expires=");
            if (c != NULL) {
                expires = AIParamToFloatEx(ai, &ai->processor, c + 8);
            }
            // STRING: BIONICLE 0x5cbfe4
            c = NuStrIStr(params[i], "priority=");
            if (c != NULL) {
                priority = AIParamToFloatEx(ai, &ai->processor, c + 9);
            }
            c = NuStrIStr(params[i], "priority=");
            if (c != NULL) {
                priority = AIParamToFloatEx(ai, &ai->processor, c + 9);
            }
            c = NuStrIStr(params[i], "wait");
            if (c != NULL) {
                processor->action_data1 = 1;
            }
            // STRING: BIONICLE 0x5cbfd4
            c = NuStrIStr(params[i], "force");
            if (c != NULL) {
                force = 1;
            }
            i++;
        }
        if (anim != NULL && type != NULL) {
            if (force) {
                int st = charbaseFindAnimStateByDef(cr->cdata->CharDef, anim);
                charbaseSetAnim(cr->CharInst, st, 3);
            } else {
                cr->RequestSpecialAnim(anim, type, expires, priority);
            }
            if (processor->action_data1 == 0) {
                return 1;
            }
            processor->action_data2 = charbaseFindAnimStateByDef(cr->cdata->CharDef, anim);
        }
    }
    if (processor->action_data1 == 0) {
        return 1;
    }
    if (!init) {
        if (cr->CharInst->cur_state.state == processor->action_data2) {
            if (cr->CharInst->cur_state.cycle_time > 0.99f) {
                return 1;
            }
        } else {
            if (cr->CharInst->next_state.state != processor->action_data2) {
                if (cr->AnimQueue.Exists(processor->action_data2) == 0) {
                    goto one;
                }
            }
        }
    }
    return 0;
one:
    // The original's Exists arm branches to the first `return 1` epilogue (0x440b15: je 0x440af2)
    // and falls into `return 0`; written as a return, MSVC cross-jumps it onto the cycle arm's jne.
    return 1;
}
// FUNCTION: BIONICLE 0x447d00
GAMEACT(MsgController) {
    int iMode;
    AIAREA *pArea1;
    AIAREA *pArea2;
    char *pC;
    char *pcMessage;
    CreatureMsgCont *pCont;
    int i;

    i = 0;
    if (init) {
        pcMessage = NULL;
        iMode = 0;
        pArea1 = NULL;
        pArea2 = NULL;
        if (0 < nparams) {
            do {
                // STRING: BIONICLE 0x5cc6a8
                pC = NuStrIStr(params[i], "area1=");
                if (pC != NULL) {
                    pC += NuStrLen("area1=");
                    pArea1 = AISysFindArea(aisys, pC);
                } else {
                    // STRING: BIONICLE 0x5cc6a0
                    pC = NuStrIStr(params[i], "area2=");
                    if (pC != NULL) {
                        pC += NuStrLen("area2=");
                        pArea2 = AISysFindArea(aisys, pC);
                    } else {
                        // STRING: BIONICLE 0x5cc698
                        pC = NuStrIStr(params[i], "cond=");
                        if (pC != NULL) {
                            pC += NuStrLen("cond=");
                            if (NuStrICmp(pC, "and") == 0) {
                                iMode = 0;
                            }
                            // STRING: BIONICLE 0x5cc690
                            else if (NuStrICmp(pC, "or") == 0) {
                                iMode = 1;
                            }
                            // STRING: BIONICLE 0x5cc688
                            else if (NuStrICmp(pC, "then") == 0) {
                                iMode = 2;
                            }
                        } else {
                            // STRING: BIONICLE 0x5cc558
                            pC = NuStrIStr(params[i], "message=");
                            if (pC != NULL) {
                                pcMessage = pC + NuStrLen("message=");
                            }
                        }
                    }
                }
                i++;
            } while (i < nparams);
        }
        pCont = theCreatureManager->GetMsgCont();
        if (pCont != NULL) {
            pCont->mpArea1 = pArea1;
            pCont->mpArea2 = pArea2;
            pCont->iMode = iMode;
            if (pcMessage != NULL) {
                NuStrNCpy(pCont->mcMessage, pcMessage, 15);
            }
        }
    }
    return 1;
}
// FUNCTION: BIONICLE 0x447220
GAMEACT(Wait) {
    float mintime;
    float maxtime;
    float time;
    int i;
    int randparams;
    char *c;
    unsigned char &state = processor->action_data1;
    unsigned char &cutscene = processor->action_data2;
    float &initial_health = processor->action_data4;
    float &health_drop = processor->action_data5;
    float &waittime = processor->action_timer;
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        processor->action_data3 = AI_CREATURE(ai);
    }
    cr = (Creature *)processor->action_data3;
    if (init) {
        initial_health = 0.0f;
        health_drop = 0.0f;
        waittime = 0.0f;
        state = 255;
        time = 0.0f;
        maxtime = 0.0f;
        mintime = 0.0f;
        randparams = 0;
        cutscene = 0;
        if (cr != NULL) {
            initial_health = (float)cr->Health;
        }
        if (0 < nparams) {
            for (i = 0; i < nparams; i++) {
                c = NuStrIStr(params[i], "creature=");
                if (c != NULL) {
                    c += NuStrLen("creature=");
                    cr = theCreatureManager->FindNamedCreature(c);
                    if (cr != NULL) {
                        processor->action_data3 = cr;
                        initial_health = (float)cr->Health;
                    }
                } else if ((c = NuStrIStr(params[i], "mintime=")) != NULL) {
                    mintime = AIParamToFloatEx(ai, &ai->processor, c + 8);
                    randparams++;
                } else if ((c = NuStrIStr(params[i], "maxtime=")) != NULL) {
                    maxtime = AIParamToFloatEx(ai, &ai->processor, c + 8);
                    randparams++;
                } else if ((c = NuStrIStr(params[i], "time=")) != NULL) {
                    time = AIParamToFloatEx(ai, &ai->processor, c + 5);
                }
                // STRING: BIONICLE 0x5cc5d8
                else if ((c = NuStrIStr(params[i], "healthdrop=")) != NULL) {
                    if (cr != NULL) {
                        c += 11;
                        health_drop = AIParamToFloatEx(ai, &ai->processor, c) * (float)cr->MaxHealth;
                        if (health_drop == 0.0f) {
                            health_drop = AIParamToFloatEx(ai, processor, c) * (float)cr->MaxHealth;
                        }
                    }
                } else if ((c = NuStrIStr(params[i], "anim=")) != NULL) {
                    if (cr != NULL) {
                        state = charbaseFindAnimState(cr->CharInst, c + 5);
                    }
                } else if (NuStrIStr(params[i], "cutscene") != NULL) {
                    // STRING: BIONICLE 0x5cc5bc
                    theGuiMaker->ActivateWindow("A_Black_Screen", 1);
                    cutscene = 1;
                } else {
                    time = AIParamToFloatEx(ai, &ai->processor, params[i]);
                }
                if (randparams == 2) {
                    time = NuRandFloatRange(mintime, maxtime);
                }
            }
        }
        if (0 < nparams && time != 0.0f) {
            waittime = Game.LevelTime + time;
        } else {
            waittime = 0.0f;
        }
    }
    if ((cr == NULL || state == 255 || cr->CharInst->cur_state.state == state) &&
        ((cutscene != 0 && !CinematicInProgress(theCutSceneManager)) || (waittime > 0.0f && waittime < Game.LevelTime) ||
         (cr != NULL && health_drop > 0.0f && (float)cr->Health < initial_health - health_drop))) {
        return 1;
    }
    return 0;
}
// FUNCTION: BIONICLE 0x4463a0
GAMEACT(MoveToRandomNode) {
    float minrange;
    int i;
    AIPATHNODE *node;
    int j;
    NUVEC dp;
    AIPATH *mypath;
    float maxrange;
    int use_player_range;
    char *c;
    int candidateNodes[256];
    int nCandidateNodes;
    int dodistcheck;
    int currentnodeix;

    if (ai == NULL || ai->apiobj == NULL || ai->pathinfo.path == NULL || ai->pathinfo.cnx == NULL) {
        return 1;
    }
    float dist;
    if (init) {
        if (nparams != 0) {
            minrange = 0.0f;
            maxrange = 3.4028235e38f;
            use_player_range = 0;
            nCandidateNodes = 0;
            for (i = 0; i < nparams; i++) {
                if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &ai->speed)) {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                } else {
                    // STRING: BIONICLE 0x5cc484
                    c = NuStrIStr(params[i], "min_range");
                    if (c != NULL) {
                        c += NuStrLen("min_range") + 1;
                        minrange = AIParamToFloatEx(ai, &ai->processor, c);
                    } else {
                        // STRING: BIONICLE 0x5cc478
                        c = NuStrIStr(params[i], "max_range");
                        if (c != NULL) {
                            c += NuStrLen("max_range") + 1;
                            maxrange = AIParamToFloatEx(ai, &ai->processor, c);
                        } else {
                            // STRING: BIONICLE 0x5cc464
                            c = NuStrIStr(params[i], "max_player_range");
                            if (c != NULL) {
                                c += NuStrLen("max_player_range") + 1;
                                maxrange = AIParamToFloatEx(ai, &ai->processor, c);
                                use_player_range = 1;
                            }
                        }
                    }
                }
            }
            mypath = ai->pathinfo.path;
            if (mypath != NULL) {
                if (minrange > 0.0f || maxrange < 3.4028235e38f) {
                    dodistcheck = 1;
                } else {
                    dodistcheck = 0;
                }
                for (i = 0; i < mypath->nnodes; i++) {
                    if (ai->insidenodeix != i) {
                        if (dodistcheck) {
                            node = &mypath->nodes[i];
                            dist = NuVecXZDistSqr(use_player_range ? &aisys->player->pos : &ai->aipos, &node->p, &dp);
                            if (dist < minrange || dist > maxrange) {
                                continue;
                            }
                        }
                        if (ai->insidenodeix != -1) {
                            currentnodeix = ai->insidenodeix;
                        } else {
                            currentnodeix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
                        }
                        if (ai->pathinfo.path->routes[currentnodeix][i] != 255) {
                            candidateNodes[nCandidateNodes] = i;
                            nCandidateNodes++;
                        }
                    }
                }
                if (nCandidateNodes != 0) {
                    node = &mypath->nodes[candidateNodes[NuRandInt() % nCandidateNodes]];
                    processor->action_data3 = node;
                    if (node == NULL || node->ncnx == 0) {
                        return 0;
                    }
                    j = (int)(node - ai->pathinfo.path->nodes);
                    processor->action_pathinfo.path = ai->pathinfo.path;
                    processor->action_pathinfo.cnx = node->cnxs[0];
                    if (processor->action_pathinfo.cnx->ix[0] == j) {
                        processor->action_pathinfo.dist = 0.0f;
                    } else {
                        processor->action_pathinfo.dist = 1.0f;
                    }
                    processor->action_pathinfo.onpath = 1;
                    processor->action_pathinfo.dir = 0;
                    processor->action_pathinfo.width = 0.0f;
                    AIMoveInstruction(ai, &node->p, 0.0f, &processor->action_pathinfo, 1, ai->goalrange);
                } else {
                    return 1;
                }
            }
        }
    } else {
        node = (AIPATHNODE *)processor->action_data3;
        if (node == NULL) {
            return 1;
        }
        dist = NuVecXZDistSqr(&ai->aipos, &node->p, &dp);
        AIMoveInstruction(ai, &node->p, 0.0f, &processor->action_pathinfo, 1, ai->goalrange);
        if (!(dist < node->r2)) {
            return 0;
        }
        return 1;
    }
    return 0;
}
// FUNCTION: BIONICLE 0x441f00
GAMEACT(HideFromPlayer) {
    int i;
    AIPATHNODE *node;
    NUVEC dp;
    Creature *obj = AI_CREATURE(ai);

    if (ai->apiobj != NULL && ai->pathinfo.path != NULL && ai->pathinfo.cnx != NULL) {
        if (init) {
            processor->action_data3 = NULL;
            ai->goalrange = 50.0f;
            for (i = 0; i < nparams; i++) {
                if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &ai->speed)) {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                }
            }
        
        } else {
            node = (AIPATHNODE *)obj->HiddenNode;
            if (processor->action_data3 != node) {
                processor->action_data3 = node;
                if (obj->HiddenNode != NULL) {
                    AIPATH_s *path = ai->pathinfo.path;
                    int ni = (int)(node - path->nodes);
                    processor->action_pathinfo.path = path;
                    processor->action_pathinfo.cnx = node->cnxs[0];
                    if (processor->action_pathinfo.cnx->ix[0] == ni) {
                        processor->action_pathinfo.dist = 0.0f;
                    } else {
                        processor->action_pathinfo.dist = 1.0f;
                    }
                    processor->action_pathinfo.onpath = 1;
                    processor->action_pathinfo.dir = 0;
                    processor->action_pathinfo.width = 0.0f;
                }
            }
            if (node != NULL) {
                if (NuVecXZDistSqr(&ai->aipos, &node->p, &dp) > node->r2) {
                    AIMoveInstruction(ai, &node->p, 0.0f, &processor->action_pathinfo, 1, 0.0f);
                }
            } else if (aisys->player != NULL) {
                AIMoveInstruction(ai, &aisys->player->ai->pathpos, aisys->player->ai->mover, &aisys->player->ai->pathinfo, 2, ai->goalrange);
            }
        }
        return 0;
    }
    return 1;
}
// GLOBAL: BIONICLE 0x64dd1c
static float preseek_timeout;

// FUNCTION: BIONICLE 0x440220
GAMEACT(PlayCutscene) {
    instNUGCUTSCENE *icut;
    int stop;
    float rate;
    int i;
    char *c;
    char *name;
    char *sfxname;
    unsigned char &iFlags = processor->action_data2;
    int dummycut;
    float &levelend = processor->action_data4;
    int cut_none;

    i = 0;
    stop = 0;
    rate = 30.0f;
    sfxname = NULL;
    dummycut = 0;
    icut = NULL;
    cut_none = 0;
    if (Game.GenFlags[0x77] == 0) {
        if (init) {
            preseek_timeout = 0.0f;
            levelend = -1.0f;
            if (0 < nparams) {
                do {
                    c = NuStrIStr(params[i], "name");
                    if (c != NULL) {
                        c += NuStrLen("name");
                        name = c + 1;
                        if (NuStrICmp(name, "dummy") == 0) {
                            dummycut = 1;
                        } else {
                            icut = theCutSceneManager->FindCutSceneInst(name);
                            processor->action_data3 = icut;
                            if (icut != NULL) {
                                if (icut->cutscene->cameras != NULL) {
                                    iFlags |= 1;
                                }
                                rate = icut->rate;
                            }
                        }
                    } else if ((c = NuStrIStr(params[i], "rate")) != NULL) {
                        c += NuStrLen("rate") + 1;
                        rate = AIParamToFloatEx(ai, &ai->processor, c);
                    }
                    // STRING: BIONICLE 0x5cbfc0
                    else if (NuStrIStr(params[i], "looped") != NULL ||
                             // STRING: BIONICLE 0x5cbfb8
                             NuStrIStr(params[i], "nohold") != NULL) {
                        iFlags |= 8;
                    }
                    // STRING: BIONICLE 0x5cbfa8
                    else if (NuStrIStr(params[i], "LoopCutScene") != NULL) {
                        icut->looping = 1;
                    }
                    // STRING: BIONICLE 0x5cbfa0
                    else if (NuStrIStr(params[i], "reverse") != NULL) {
                        iFlags |= 4;
                    }
                    // STRING: BIONICLE 0x5cbf90
                    else if (NuStrIStr(params[i], "untilfinished") != NULL) {
                        iFlags |= 1;
                    }
                    // STRING: BIONICLE 0x5cbf88
                    else if (NuStrIStr(params[i], "pause") != NULL) {
                        iFlags |= 16;
                    }
                    // STRING: BIONICLE 0x5cbf84
                    else if ((c = NuStrIStr(params[i], "sfx")) != NULL) {
                        sfxname = c + NuStrLen("sfx") + 1;
                    }
                    // STRING: BIONICLE 0x5cbf7c
                    else if (NuStrIStr(params[i], "stop") != NULL) {
                        stop = 1;
                    }
                    // STRING: BIONICLE 0x5cbf6c
                    else if ((c = NuStrIStr(params[i], "levelcomplete=")) != NULL) {
                        cut_none = 1;
                        c += NuStrLen("levelcomplete=");
                        levelend = AIParamToFloatEx(ai, &ai->processor, c);
                    }
                    i++;
                } while (i < nparams);
            }
            icut = (instNUGCUTSCENE *)processor->action_data3;
            if (icut != NULL && !dummycut) {
                if (stop) {
                    instNuGCutSceneReset(icut);
                    instNuGCutSceneEnd((instNUGCUTSCENE *)processor->action_data3);
                    return 1;
                }
                icut->rate = rate;
                if (iFlags & 16) {
                    Game.Pause(1);
                }
                theCutSceneManager->Play((CUTSCENE *)processor->action_data3, NULL, ~(iFlags >> 2) & 1, ~(iFlags >> 3) & 1, 1, 0, sfxname, -1, NULL, cut_none);
            }
        }
        if (iFlags & 2) {
            if (MusicSeeking() == 0) {
                Game.Pause(0);
                iFlags &= 253;
            } else {
                return 0;
            }
        }
        if ((iFlags & 1) && (icut = (instNUGCUTSCENE *)processor->action_data3) != NULL) {
            if (levelend != -1.0f && icut->cutscene->nframes - icut->rate * levelend < icut->cframe) {
                // STRING: BIONICLE 0x5cbf5c
                theGuiMaker->ActivateWindow("LevCompTicker", 1);
                if (DAT_00652cbc != NULL) {
                    PlaySfxById(DAT_00652cbc->SfxIdCheckpoint, 0);
                }
                levelend = -1.0f;
            }
            return instNuGCutSceneIsFinished((instNUGCUTSCENE *)processor->action_data3);
        }
        if (theCutSceneManager->Field0ac != NULL && !theCutSceneManager->Field0ac->is_playing) {
            return 0;
        }
        return 1;
    } else {
        return 1;
    }
}
// FUNCTION: BIONICLE 0x446fb0
GAMEACT(CutsceneController) {
    int i;
    int iSet;
    float fDelay;
    float fMessageVal;
    char *pC;
    char *pcCutscene;
    char *pcCutsceneWait;
    char *pcMessage;
    char *pcUniqueName;
    CutSceneController *pCont;

    i = 0;
    iSet = 0;
    fDelay = 0.0f;
    fMessageVal = 1.0f;
    pcCutscene = NULL;
    pcCutsceneWait = NULL;
    pcMessage = NULL;
    pcUniqueName = NULL;
    if (init && 0 < nparams) {
        do {
            pC = NuStrIStr(params[i], "set=");
            if (pC != NULL) {
                pC += NuStrLen("set=");
                iSet = (int)(AIParamToFloatEx(ai, &ai->processor, pC) + 0.5f);
            } else {
                pC = NuStrIStr(params[i], "delay=");
                if (pC != NULL) {
                    pC += NuStrLen("delay=");
                    fDelay = AIParamToFloatEx(ai, &ai->processor, pC);
                } else {
                    // STRING: BIONICLE 0x5cc54c
                    pC = NuStrIStr(params[i], "cutscene=");
                    if (pC != NULL) {
                        pcCutscene = pC + NuStrLen("cutscene=");
                    } else {
                        // STRING: BIONICLE 0x5cc5a8
                        pC = NuStrIStr(params[i], "waitfinish=");
                        if (pC != NULL) {
                            pcCutsceneWait = pC + NuStrLen("waitfinish=");
                        } else {
                            // STRING: BIONICLE 0x5cc59c
                            pC = NuStrIStr(params[i], "setmessage=");
                            if (pC != NULL) {
                                pcMessage = pC + NuStrLen("setmessage=");
                            } else {
                                // STRING: BIONICLE 0x5cc590
                                pC = NuStrIStr(params[i], "messageval=");
                                if (pC != NULL) {
                                    pC += NuStrLen("messageval=");
                                    fMessageVal = AIParamToFloatEx(ai, &ai->processor, pC);
                                } else {
                                    // STRING: BIONICLE 0x5cc584
                                    pC = NuStrIStr(params[i], "uniquename=");
                                    if (pC != NULL) {
                                        pcUniqueName = pC + NuStrLen("uniquename=");
                                    }
                                }
                            }
                        }
                    }
                }
            }
            i++;
        } while (i < nparams);
        if (fDelay == 0.0f && (iSet != 0 || pcCutsceneWait != NULL)) {
            fDelay = 1.1920929e-07f;
        }
        if (pcCutscene != NULL || pcCutsceneWait != NULL) {
            if (pcUniqueName != NULL) {
                pCont = theCutSceneManager->FindController(pcUniqueName);
            } else {
                pCont = theCutSceneManager->AllocController();
            }
            if (pCont != NULL) {
                if (pcCutscene != NULL) {
                    pCont->SetCutscene(pcCutscene, fDelay);
                }
                if (0 < iSet) {
                    pCont->SetCreatureSet(iSet);
                }
                if (pcCutsceneWait != NULL) {
                    pCont->SetCutsceneWait(pcCutsceneWait);
                }
                if (pcMessage != NULL) {
                    pCont->SetMessage(pcMessage, fMessageVal);
                }
            }
        }
    }
    return 1;
}
// GLOBAL: BIONICLE 0x6009d0
static int PirakaSetA = -1;
// GLOBAL: BIONICLE 0x6009d4
static int PirakaSetB = -1;
// GLOBAL: BIONICLE 0x6009d8
static int PirakaSetC = -1;

// FUNCTION: BIONICLE 0x43dca0
GAMEACT(SetMessage) {
    char aa[1024];
    AIMESSAGE *message;
    int i;
    int j;
    int mode;
    float val;
    char *c;
    char *name;
    bool PickPiraka;
    int pickIndex;
    int chosenSet;
    float closest;
    Creature *PirakaCre;
    char pirakaName[64];
    VuVec distVec;
    float fMag;

    i = 0;
    mode = 0;
    val = 0.0f;
    name = NULL;
    PickPiraka = false;
    chosenSet = 1;
    if (!init) {
        return 1;
    }
    if (GAMEAI_MSGSYS(DAT_0064dc80) == NULL) {
        return 1;
    }
    if (nparams == 0) {
        return 1;
    }
    if (nparams <= 0) {
        return 1;
    }
    do {
        c = NuStrIStr(params[i], "name");
        if (c != NULL) {
            c += NuStrLen("name");
            name = c + 1;
        }
        // STRING: BIONICLE 0x5cbdb0
        else if (NuStrIStr(params[i], "value=timer") != NULL) {
            val = (float)(int)processor->script_timer;
        }
        // STRING: BIONICLE 0x5cbda8
        else if ((c = NuStrIStr(params[i], "value")) != NULL) {
            c += NuStrLen("value") + 1;
            val = AIParamToFloatEx(ai, &ai->processor, c);
        } else if ((c = NuStrIStr(params[i], "param")) != NULL) {
            c += NuStrLen("param");
            c = c + 1;
            for (j = 0; j < 4; j++) {
                if (processor->aiscript->scriptparams[j].name != NULL && NuStrICmp(processor->aiscript->scriptparams[j].name, c) == 0) {
                    val = processor->scriptparams[j];
                    break;
                }
            }
        }
        // STRING: BIONICLE 0x5cbd94
        else if ((c = NuStrIStr(params[i], "increment")) != NULL) {
            c += NuStrLen("increment") + 1;
            val = AIParamToFloatEx(ai, &ai->processor, c);
            mode = 1;
        }
        // STRING: BIONICLE 0x5cbd88
        else if ((c = NuStrIStr(params[i], "decrement")) != NULL) {
            c += NuStrLen("decrement") + 1;
            val = AIParamToFloatEx(ai, &ai->processor, c);
            mode = -1;
        }
        // STRING: BIONICLE 0x5cbd7c
        else if (NuStrIStr(params[i], "PickPiraka") != NULL) {
            PickPiraka = true;
        }
        // STRING: BIONICLE 0x5cbd78
        else if (NuStrIStr(params[i], "A") != NULL) {
            chosenSet = 1;
            PirakaSetA = -1;
        }
        // STRING: BIONICLE 0x5cbd74
        else if (NuStrIStr(params[i], "B") != NULL) {
            chosenSet = 2;
            PirakaSetB = -1;
        }
        // STRING: BIONICLE 0x5cbd70
        else if (NuStrIStr(params[i], "C") != NULL) {
            chosenSet = 3;
            PirakaSetC = -1;
        }
        i++;
    } while (i < nparams);
    if (name == NULL) {
        return 1;
    }
    message = CheckAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), name, NULL);
    if (message == NULL) {
        return 1;
    }
    if (!PickPiraka) {
        switch (mode) {
        case -1:
            val = message->val - val;
            message->val = val;
            break;
        case 0:
            message->val = val;
            break;
        case 1:
            val = val + message->val;
            message->val = val;
            break;
        }
    } else {
        pickIndex = -1;
        closest = 1000.0f;
        for (j = 0; j < 6; j++) {
            if (j != PirakaSetA - 1 && j != PirakaSetB - 1 && j != PirakaSetC - 1) {
                // STRING: BIONICLE 0x5cbd64
                sprintf(pirakaName, "AIPiraka%i", j + 1);
                PirakaCre = theCreatureManager->FindNamedCreature(pirakaName);
                if (PirakaCre != NULL) {
                    distVec = DAT_00652cbc->GetPos() - PirakaCre->GetPos();
                    fMag = distVec.Magnitude();
                    if (fMag < closest) {
                        closest = fMag;
                        pickIndex = j + 1;
                    }
                }
            }
        }
        switch (chosenSet) {
        case 1:
            PirakaSetA = pickIndex;
            break;
        case 2:
            PirakaSetB = pickIndex;
            break;
        case 3:
            PirakaSetC = pickIndex;
            break;
        }
        val = (float)pickIndex;
        message->val = val;
    }
    // STRING: BIONICLE 0x5cbd50
    sprintf(aa, "Message: %s - %.2f", name, (double)message->val);
    return 1;
}
// FUNCTION: BIONICLE 0x44a1c0
GAMEACT(ProcessBoss) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        if (init) {
            processor->action_data6 = 9;
            if (NuStrICmp(params[0], "Brutaka") == 0) {
                processor->action_data6 = 0;
            }
            // STRING: BIONICLE 0x5ca864
            else if (NuStrICmp(params[0], "Turahk") == 0) {
                processor->action_data6 = 1;
            }
            // STRING: BIONICLE 0x5ca85c
            else if (NuStrICmp(params[0], "Guurahk") == 0) {
                processor->action_data6 = 2;
            }
            // STRING: BIONICLE 0x5ca84c
            else if (NuStrICmp(params[0], "Panrahk") == 0) {
                processor->action_data6 = 3;
            }
            // STRING: BIONICLE 0x5ca854
            else if (NuStrICmp(params[0], "Lerahk") == 0) {
                processor->action_data6 = 4;
            }
            // STRING: BIONICLE 0x5ca844
            else if (NuStrICmp(params[0], "Kurahk") == 0) {
                processor->action_data6 = 5;
            }
            // STRING: BIONICLE 0x5ca83c
            else if (NuStrICmp(params[0], "Vorahk") == 0) {
                processor->action_data6 = 6;
            } else if (NuStrICmp(params[0], "Sidorak") == 0) {
                processor->action_data6 = 7;
            } else if (NuStrICmp(params[0], "Nidhiki") == 0) {
                processor->action_data6 = 8;
            }
        }
        if (processor->action_data6 == 9) {
            return 1;
        }
        switch (processor->action_data6) {
        case 0:
            return cr->BrutakaProcess(aisys, ai);
        case 1:
        case 2:
            return cr->LerahkProcess(aisys, ai);
        case 3:
            return cr->PanrahkProcess(aisys, ai);
        case 4:
        case 5:
            return cr->RahkshiProcess(aisys, ai);
        case 6:
            return cr->VorahkProcess(aisys, ai);
        case 7:
            return cr->SidorakProcess(aisys, ai);
        case 8:
            return cr->NidhikiProcess(aisys, ai);
        default:
            return 1;
        }
    }
    return 1;
}
// FUNCTION: BIONICLE 0x447ef0
GAMEACT(FaceDirection) {
    float mintime;
    float maxtime;
    char *c;
    int i;
    NUANG iFacing;
    int at_opponent;
    int immediate;
    VuVec dv;
    VuVec v;
    Creature *cr;

    if (ai == NULL || processor == NULL) {
        return 1;
    }
    if (init) {
        mintime = 0.0f;
        maxtime = 0.0f;
        at_opponent = 0;
        immediate = 0;
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "mintime");
            if (c != NULL) {
                mintime = AIParamToFloatEx(ai, processor, (c += 1 + NuStrLen("mintime")));
            } else {
                c = NuStrIStr(params[i], "maxtime");
                if (c != NULL) {
                    maxtime = AIParamToFloatEx(ai, processor, (c += 1 + NuStrLen("maxtime")));
                } else {
                    c = NuStrIStr(params[i], "time");
                    if (c != NULL) {
                        maxtime = AIParamToFloatEx(ai, processor, (c += 1 + NuStrLen("maxtime")));
                        mintime = maxtime;
                    }
                    // STRING: BIONICLE 0x5cc6b0
                    else if (NuStrIStr(params[i], "immediate") != NULL) {
                        immediate = 1;
                    } else if (NuStrIStr(params[i], "opponent") != NULL) {
                        at_opponent = 1;
                    } else {
                        processor->action_data4 = AIParamToFloatEx(ai, processor, params[i]);
                    }
                }
            }
        }
        if (immediate && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
            if (!at_opponent) {
                return 1;
            }
            if (cr->Opponent == NULL) {
                return 1;
            }
            v = cr->GetPos() - cr->Opponent->GetPos();
            v.y = 0.0f;
            v.Normalise();
            NuMtxAlignZ((NUMTX *)&TC_ROW(TERRCHAR(cr), 0), (NUVEC *)&v);
            return 1;
        }
        if (processor->action_timer == 0.0f && mintime != 0.0f && maxtime != 0.0f) {
            processor->action_timer = (maxtime - mintime) * NuRandFloat() + mintime;
        }
        iFacing = (int)(processor->action_data4 * 182.04445f);
        processor->action_pos.x = NU_SIN_LUT(iFacing) * 5.0f;
        processor->action_pos.z = NU_COS_LUT(iFacing) * 5.0f;
        NuVecAdd(&processor->action_pos, &ai->apiobj->pos, &processor->action_pos);
    }
    ai->facepos = &processor->action_pos;
    if (processor->action_timer > 0.0f) {
        processor->action_timer -= dt;
        if (processor->action_timer <= 0.0f) {
            processor->action_timer = 0.0f;
            return 1;
        }
    }
    return 0;
}
/* PART3 */

















/* PART4 */
/* The AI actions' tuning floats (0x6009dc-0x600a04, in .data right after PirakaSetC). */
// GLOBAL: BIONICLE 0x6009dc
static float AIFloat_6009dc = 5.0f;
// GLOBAL: BIONICLE 0x6009e0
static float AIFloat_6009e0 = 1.5f;
// GLOBAL: BIONICLE 0x6009e4
float AIFloat_6009e4 = 5.0f;
// GLOBAL: BIONICLE 0x6009e8
float AIFloat_6009e8 = 5.0f;
// GLOBAL: BIONICLE 0x6009ec
float AIFloat_6009ec = 3.0f;
// GLOBAL: BIONICLE 0x6009f0
float AIFloat_6009f0 = 2.0f;
// GLOBAL: BIONICLE 0x6009f4
float AIFloat_6009f4 = 1.0f;
// GLOBAL: BIONICLE 0x6009f8
float AIFloat_6009f8 = -10.0f;
// GLOBAL: BIONICLE 0x6009fc
float AIFloat_6009fc = 2.0f;
// GLOBAL: BIONICLE 0x600a00
float AIFloat_600a00 = 0.1f;
// GLOBAL: BIONICLE 0x600a04
float AIFloat_600a04 = 1.0f;

// FUNCTION: BIONICLE 0x444620
GAMEACT(NidhikiGroundedState) {
    Creature *cr;
    Creature *opponent;
    VuVec vToOpponent;
    int q;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    opponent = NULL;
    if (init) {
        q = cr->MaxHealth / 4;
        processor->action_data4 = (float)(((cr->Health - 1 + q) / q - 1) * q);
    }
    if (cr->ApiDead == 0) {
        if (ai->opponent != NULL && ai->opponent->ai != NULL) {
            opponent = (Creature *)ai->opponent->objptr;
        }
        cr->Invulnerable = TERRCHAR(cr)->OnGround == 0;
        if (TERRCHAR(cr)->OnGround == 0) {
            processor->action_timer = 1.0f;
        } else {
            processor->action_timer -= dt;
            ai->facepos = &opponent->ApiPos;
        }
        if (opponent != NULL && processor->action_timer <= 0.0f &&
            NuVecDistSqr(&ai->apiobj->pos, &opponent->ApiPos, (NUVEC *)&vToOpponent) < 9.0f) {
            vToOpponent.Normalise();
            /* MSVC extension: the address of operator-'s temporary, read through the returned
             * pointer as the original does (a reference reads the stack copy). Not portable: the
             * clang build has a named local (below). */
#ifdef __clang__ /* the temporary ends at the ';' in clang, which may reuse its slot; cl's stays put */
            const VuVec negZ = -TC_ROW(TERRCHAR(cr), 2);
            const VuVec *n = &negZ;
#else
            const VuVec *n = &(-TC_ROW(TERRCHAR(cr), 2));
#endif
            if (vToOpponent.x * n->x + vToOpponent.y * n->y + vToOpponent.z * n->z >= NuTrigTable[12288]) {
                processor->action_data1 = 1;
            } else {
                processor->action_data1 = 2;
            }
        }
        if (cr->Health <= (int)processor->action_data4) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x446780
GAMEACT(SpinAround) {
    Creature *cr;
    int i;
    char *c;
    float mintime;
    float maxtime;
    float f;
    float remain;
    short turn;
    VuVec dir;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        processor->action_data4 = 180.0f;
        processor->action_data5 = 1.0f;
        mintime = 0.0f;
        maxtime = 0.0f;
        processor->action_data1 = 0;
        if (nparams != 0) {
            for (i = 0; i < nparams; i++) {
                // STRING: BIONICLE 0x5cc4c0
                if (NuStrICmp(params[i], "clockwise") == 0) {
                    ai->clockwise = 1;
                }
                // STRING: BIONICLE 0x5cc4b0
                else if (NuStrICmp(params[i], "anticlockwise") == 0) {
                    ai->clockwise = 0;
                }
                else if (NuStrICmp(params[i], "reverse") == 0) {
                    ai->clockwise ^= 1;
                }
                else {
                    // STRING: BIONICLE 0x5cc4a8
                    c = NuStrIStr(params[i], "angle");
                    if (c != NULL) {
                        c += NuStrLen("angle") + 1;
                        processor->action_data4 = AIParamToFloatEx(ai, &ai->processor, c);
                    }
                    else {
                        c = NuStrIStr(params[i], "time");
                        if (c != NULL) {
                            c += NuStrLen("time") + 1;
                            processor->action_data5 = AIParamToFloatEx(ai, &ai->processor, c);
                        }
                        else {
                            c = NuStrIStr(params[i], "mintime");
                            if (c != NULL) {
                                c += NuStrLen("mintime") + 1;
                                mintime = AIParamToFloatEx(ai, &ai->processor, c);
                            }
                            else {
                                c = NuStrIStr(params[i], "maxtime");
                                if (c != NULL) {
                                    c += NuStrLen("maxtime") + 1;
                                    maxtime = AIParamToFloatEx(ai, &ai->processor, c);
                                }
                                // STRING: BIONICLE 0x5cc490
                                else if (NuStrIStr(params[i], "faceopponent") != NULL) {
                                    processor->action_data1 |= 1;
                                }
                            }
                        }
                    }
                }
            }
            if (mintime != 0.0f || maxtime != 0.0f) {
                processor->action_data5 = maxtime - mintime;
                processor->action_data5 = NuRandFloat() * processor->action_data5 + mintime;
            }
        }
    }
    remain = processor->action_data5 - dt;
    if (remain <= 0.0f) {
        f = 1.0f;
        processor->action_data5 = 0.0f;
    } else {
        f = dt / processor->action_data5;
        processor->action_data5 = remain;
    }
    turn = (short)(int)(f * processor->action_data4 * 182.04445f);
    processor->action_data4 -= f * processor->action_data4;
    if (!ai->clockwise) {
        turn = -turn;
    }
    cr->Facing += turn;
    dir.x = 0.0f;
    dir.y = 0.0f;
    dir.z = -1.0f;
    dir.w = 1.0f;
    NuVecRotateY((NUVEC *)&dir, (NUVEC *)&dir, cr->Facing);
    VuVec foot2 = cr->GetFootPos();
    foot2.x = foot2.x + dir.x;
    foot2.y = foot2.y + dir.y;
    foot2.z = foot2.z + dir.z;
    processor->action_pos = *(NUVEC *)&foot2;
    ai->facepos = &processor->action_pos;
    if (processor->action_data5 > 0.0f) {
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448a20
GAMEACT(GetBoomerangTarget) {
    Creature *cr;
    BULLETDEF *def;
    VuVec dir;
    float dist;
    int bullet;
    int i;
    NUVEC *pos;

    if (ai != NULL && ai->apiobj != NULL && ai->apiobj->objptr != NULL && ai->opponent != NULL) {
        pos = &processor->action_pos;
        if (init) {
            bullet = -1;
            dist = NuVecDist(&ai->opponent->pos, &ai->apiobj->pos, NULL);
            cr = AI_CREATURE(ai);
            for (i = 0; i < nparams; i++) {
                bullet = cr->cdata->Attacks[(int)AIParamToFloatEx(ai, processor, params[i])].BulletType;
                def = TheWeaponManager->GetBulletDef(bullet);
                def->Range = dist * 1.5f;
                def->Speed = (dist * 1.5f) * 0.35714287f;
            }
            if (bullet != -1) {
                if (cr->Opponent == NULL) {
                    cr->GetAimDirection(TC_ROW(TERRCHAR(cr), 3), bullet, 1.0f, dir);
                    *pos = ai->apiobj->pos;
                    pos->x = dir.x + pos->x;
                    pos->z = dir.z + pos->z;
                } else {
                    *(VuVec *)pos = TC_ROW(TERRCHAR(cr->Opponent), 3);
                }
                ai->facepos = pos;
                return 1;
            }
            return 1;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x444d60
GAMEACT(FollowSpline3d) {
    Creature *obj;
    int i;
    VuVec vMovePos;
    VuVec vSplinePos;
    BIOSPLINE *spline;

    if (ai == NULL || ai->apiobj == NULL || (obj = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    float &splineprogress = processor->action_data4;
    spline = obj->FollowingSpline;
    if (init) {
        if (spline == NULL) {
            return 1;
        }
        for (i = 0; i < nparams; i++) {
            splineprogress = 0.0f;
            if (AIActionParseSpeedFn != NULL) {
                ((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &ai->speed);
            }
        }
    }
    if (spline != NULL) {
        VuVec vCurrentPos = obj->GetFootPos();
        splineprogress = FindBestSplineKVal3d(spline, &vCurrentPos);
        FindBestSplinePoint(spline, splineprogress, &vSplinePos, 0);
        DrawDebugSphere3(&vSplinePos, 1.0f, 0x8000, 1, 2, 2500.0f);
        splineprogress = MoveAlongSpline(spline, splineprogress, AIFloat_600a04);
        FindBestSplinePoint(spline, splineprogress, &vMovePos, 0);
        VuVec &up = TERRCHAR(obj)->Upwards;
        float d = (vMovePos - vCurrentPos).Dot(up);
        vMovePos -= d * up;
        obj->ai_movep.x = vMovePos.x;
        obj->ai_movep.y = vMovePos.y;
        obj->ai_movep.z = vMovePos.z;
        DrawDebugSphere3(&vMovePos, 1.0f, 0x808080, 1, 2, 2500.0f);
        DrawDebugSphere3(&vCurrentPos, 1.0f, 0x800080, 1, 2, 2500.0f);
        return 0;
    }
    return 1;
}

/* The locator at an opponent's position in view (PS2: static SetLocatorInFov). */
int SetLocatorInFov(AISYS *aisys, NUVEC *origin, NUVEC *dir, float minrange, float maxrange, int fov, NUVEC *pathpos, AIPATHINFO *pathinfo);

#define CREATURE_LOCATOR(cr) ((AILOCATOR *)(cr)->AiLocatorMem)
#define CREATURE_LASTSEEN(cr) ((AILOCATOR *)(cr)->OpponentLastSeenLocatorMem)

// FUNCTION: BIONICLE 0x443ff0
GAMEACT(SetLocator) {
    NUVEC pathpos;
    AIPATHINFO pathinfo;
    Creature *cr;
    Creature *opponent = NULL;
    char *c;
    int i;
    int fov;
    float minrange;
    float maxrange;

    if (init && ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        ((GameAI *)DAT_0064dc80)->LocatorGroups->ReleaseLocator(cr);
        pathpos = ai->pathpos;
        pathinfo = ai->pathinfo;
        fov = 0;
        minrange = 0.0f;
        maxrange = 1000.0f;
        for (i = 0; i < nparams; i++) {
            if (NuStrICmp(params[i], "opponent") == 0 && ai->opponent != NULL) {
                opponent = (Creature *)ai->opponent->objptr;
            }
            // STRING: BIONICLE 0x5cc2e4
            if (NuStrICmp(params[i], "opponentlastseen") == 0) {
                if (ai->opponent != NULL) {
                    pathpos = CREATURE_LASTSEEN(cr)->pos;
                    pathinfo = CREATURE_LASTSEEN(cr)->pathinfo;
                }
            } else {
                // STRING: BIONICLE 0x5cc2dc
                c = NuStrIStr(params[i], "fov=");
                if (c != NULL) {
                    fov = (int)(AIParamToFloatEx(ai, processor, c + 4) * 182.04445f);
                } else {
                    // STRING: BIONICLE 0x5cbe68
                    c = NuStrIStr(params[i], "minrange=");
                    if (c != NULL) {
                        minrange = AIParamToFloatEx(ai, processor, c + 9);
                    } else {
                        // STRING: BIONICLE 0x5cc2d0
                        c = NuStrIStr(params[i], "maxrange=");
                        if (c != NULL) {
                            maxrange = AIParamToFloatEx(ai, processor, c + 9);
                        }
                    }
                }
            }
        }
        if (opponent != NULL) {
            if (fov > 0) {
                SetLocatorInFov(aisys, (NUVEC *)&TC_ROW(TERRCHAR(opponent), 3), (NUVEC *)&TC_ROW(TERRCHAR(opponent), 2), minrange, maxrange, fov, &pathpos, &pathinfo);
            } else {
                pathpos = CREATURE_AI(opponent)->pathpos;
                pathinfo = CREATURE_AI(opponent)->pathinfo;
            }
        }
        // STRING: BIONICLE 0x5cc2c4
        NuStrCpy(CREATURE_LOCATOR(cr)->name, "CreaturePos");
        CREATURE_LOCATOR(cr)->pos = pathpos;
        CREATURE_LOCATOR(cr)->pathinfo = pathinfo;
        CREATURE_LOCATOR(cr)->roty = 0;
        CREATURE_LOCATOR(cr)->pathroty = 0;
        ai->locator = CREATURE_LOCATOR(cr);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x43f210
GAMEACT(ChargeAttack) {
    Creature *cr = AI_CREATURE(ai);
    NUVEC &target_pos = processor->action_pos;
    float &charge_time = processor->action_data4;
    float &quit_time = processor->action_data5;
    int finished = 0;
    Creature *opponent;

    if (init) {
        VuVec dv;
        if (ai->opponent != NULL && ai->opponent->ai != NULL && ai->opponent->objptr != NULL) {
            opponent = (Creature *)ai->opponent->objptr;
            dv = TC_ROW(TERRCHAR(opponent), 3) - TC_ROW(TERRCHAR(cr), 3);
            NuVecNorm((NUVEC *)&dv, (NUVEC *)&dv);
            dv.w = 1.0f;
        } else {
            dv = TC_ROW(TERRCHAR(cr), 2);
        }
        VuVec pos;
        pos = dv * cr->cdata->ChargeAttack.Range + TC_ROW(TERRCHAR(cr), 3);
        target_pos = *(NUVEC *)&pos;
        charge_time = Game.LevelTime + cr->cdata->ChargeAttack.PauseTime;
        quit_time = charge_time + 5.0f;
        cr->LastTouched = NULL;
    }
    if (Game.LevelTime < charge_time) {
        cr->AnimQueue.PushState(cr->cdata->ChargeAttack.Anim1, 0xb, 0, 1.0f, 10);
        ai->facepos = &target_pos;
    } else {
        VuVec dv;
        *(NUVEC *)&dv = target_pos;
        dv = dv - TC_ROW(TERRCHAR(cr), 3);
        if (0.0f < dv.x * TC_ROW(TERRCHAR(cr), 2).x + dv.y * TC_ROW(TERRCHAR(cr), 2).y + dv.z * TC_ROW(TERRCHAR(cr), 2).z || Game.LevelTime > quit_time) {
            finished = 1;
        } else {
            cr->AnimQueue.PushState(cr->cdata->ChargeAttack.Anim2, 0xb, 0, 1.0f, 10);
            AIMoveInstruction(CREATURE_AI(cr), &target_pos, 0.25f, &CREATURE_AI(cr)->pathinfo, 7, 0.0f);
            ai->speed = 2;
        }
        ai->facepos = NULL;
    }
    if (cr->LastTouched == cr->Opponent) {
        finished = 1;
    }
    if (Game.GenFlags[12] != 0) {
        VuVec pos;
        *(NUVEC *)&pos = target_pos;
        int colour = NuRandInt();
        DrawDebugSphere3(&pos, 1.0f, colour, 0, 2, 2500.0f);
    }
    return finished;
}

// FUNCTION: BIONICLE 0x43f550
GAMEACT(JumpAttack) {
    Creature *cr = AI_CREATURE(ai);
    NUVEC &target_pos = processor->action_pos;
    unsigned char &pre_jump = processor->action_data1;
    float &charge_time = processor->action_data4;
    float &quit_time = processor->action_data5;
    int finished = 0;
    VuVec pos;
    VuVec dv;
    Creature *opponent;
    float fMag;

    if (init) {
        if (ai->opponent == NULL || ai->opponent->ai == NULL || (opponent = (Creature *)ai->opponent->objptr) == NULL) {
            return 1;
        }
        dv = (opponent->m_IsPlayer ? TheDownloadManager->Face.facePos : TC_ROW(TERRCHAR(opponent), 3)) - TC_ROW(TERRCHAR(cr), 3);
        VUVEC_LENGTH(fMag, &dv)
        NuVecNorm((NUVEC *)&dv, (NUVEC *)&dv);
        dv.w = 1.0f;
        if (!CREATURE_AI(opponent)->pathinfo.onpath) {
            return 1;
        }
        if (fMag < cr->cdata->ChargeAttack.Range) {
            target_pos = *(NUVEC *)&TheDownloadManager->Face.facePos;
        } else {
            pos = TC_ROW(TERRCHAR(cr), 3) + dv * cr->cdata->ChargeAttack.Range;
            target_pos = *(NUVEC *)&pos;
        }
        cr->JumpToPos = &target_pos;
        charge_time = NuRandFloat() + cr->cdata->ChargeAttack.PauseTime + Game.LevelTime;
        quit_time = charge_time + 5.0f;
        cr->LastTouched = NULL;
        pre_jump = 1;
    }
    cr->GlassDisabledTime = Game.LevelTime + 1.0f;
    if (pre_jump != 0) {
        if (Game.LevelTime < charge_time) {
            cr->AnimQueue.PushState(cr->cdata->ChargeAttack.Anim1, 0xb, 0, 1.0f, 10);
            ai->facepos = &target_pos;
        } else if (cr->ContextMove == 0) {
            cr->CPad.aijump = 1;
            cr->LastTouched = NULL;
        } else {
            pre_jump = 0;
        }
    } else {
        if (cr->JumpFlag && cr->Opponent != NULL && cr->Opponent == cr->LastTouched) {
            cr->LastTouched->GenericDamage(cr->cdata->ChargeAttack.Damage, 0, (TargetInfo *)cr->Target, NULL, 0);
            Game.CameraShake = Game.CameraShake + cr->cdata->ChargeAttack.Shake;
            finished = 1;
        }
        if (cr->ContextMove == 0) {
            finished = 1;
        }
    }
    if (Game.LevelTime > quit_time) {
        finished = 1;
    }
    if (Game.GenFlags[12] != 0) {
        *(NUVEC *)&pos = target_pos;
        int colour = NuRandInt();
        DrawDebugSphere3(&pos, 1.0f, colour, 0, 2, 2500.0f);
    }
    return finished;
}

// FUNCTION: BIONICLE 0x440b30
GAMEACT(VisorakAttackLong) {
    Creature *cr;
    Creature *opponent;
    AIPATHINFO pathinfo;
    char *c;
    int i;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    unsigned char &flags = processor->action_data1;
    float &delaytime = processor->action_data4;
    if (init) {
        delaytime = 0.0f;
        flags = 0;
        processor->action_timer = NuRandFloat() * 2.0f;
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &ai->speed)) {
                if (NuStrIStr(params[i], "static") != NULL) {
                    flags |= 1;
                } else {
                    c = NuStrIStr(params[i], "delaytime");
                    if (c != NULL) {
                        delaytime = AIParamToFloatEx(ai, &ai->processor, c + 10);
                    } else if (NuStrIStr(params[i], "once") != NULL) {
                        flags |= 8;
                    }
                }
            }
        }
    }
    if (ai->opponent == NULL || ai->opponent->ai == NULL || (opponent = (Creature *)ai->opponent->objptr) == NULL) {
        return 1;
    }
    ai->facepos = &opponent->ApiPos;
    processor->action_timer -= dt;
    if ((flags & 4) != 0) {
        AIMoveInstruction(ai, &processor->action_pos, 0.1f, &CREATURE_AI(cr)->pathinfo, 1, 0.2f);
    } else if ((flags & 3) == 0) {
        AIMoveInstruction(ai, NULL, 0.0f, NULL, 4, ai->goalrange);
    }
    if (processor->action_timer <= 0.0f) {
        if ((flags & 2) == 0 && opponent->ApiDead == 0) {
            cr->CPad.attacks = 2;
            flags |= 2;
            processor->action_timer = 2.0f;
            return 0;
        }
        if ((flags & 2) != 0) {
            flags ^= 2;
            if ((flags & 8) != 0) {
                return 1;
            }
            processor->action_timer = delaytime;
            if (CREATURE_AI(cr)->pathinfo.onpath) {
                VuVec dir;
                dir.x = 0.0f;
                dir.y = 0.0f;
                dir.z = 1.0f;
                dir.w = 1.0f;
                NuVecRotateY((NUVEC *)&dir, (NUVEC *)&dir, (int)(NuRandFloat() * 65536.0f));
                VuVec pos = cr->GetFootPos();
                pos.x += dir.x;
                pos.z += dir.z;
                pathinfo = CREATURE_AI(cr)->pathinfo;
                pathinfo.nextcheck = 0;
                AISysGetPathPos(aisys, (NUVEC *)&pos, &pathinfo, ai->pathinfo.path, 0);
                if (pathinfo.onpath) {
                    processor->action_pos = *(NUVEC *)&pos;
                    flags |= 4;
                }
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x440e20
GAMEACT(VisorakAttackShort) {
    Creature *opponent;
    Creature *cr;
    char *c;
    int i;
    float dist;
    float lo;
    float hi;
    float range;
    NUVEC delta;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        processor->action_data4 = 1000.0f;
        ai->goalrange = 1.0f;
        processor->action_data2 = 0;
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc04c
            c = NuStrIStr(params[i], "break");
            if (c != NULL) {
                processor->action_data4 = AIParamToFloatEx(ai, &ai->processor, c + 6);
            } else {
                c = NuStrIStr(params[i], "firerange");
                if (c != NULL) {
                    ai->goalrange = AIParamToFloatEx(ai, &ai->processor, c + 10);
                } else {
                    // STRING: BIONICLE 0x5cc038
                    c = NuStrIStr(params[i], "dodge");
                    if (c != NULL) {
                        processor->action_data5 = AIParamToFloatEx(ai, &ai->processor, c + 6);
                    }
                    // STRING: BIONICLE 0x5cc030
                    else if (NuStrICmp(params[i], "canjump") == 0) {
                        processor->action_data2 |= 1;
                    }
                    // STRING: BIONICLE 0x5cc024
                    else if (NuStrICmp(params[i], "alwaysjump") == 0) {
                        processor->action_data2 |= 2;
                    }
                }
            }
        }
    }
    if (ai->opponent != NULL && ai->opponent->ai != NULL && (opponent = (Creature *)ai->opponent->objptr) != NULL) {
        processor->action_timer -= dt;
        dist = NuVecDistSqr(&ai->apiobj->pos, &opponent->ApiPos, &delta);
        if (dist > processor->action_data4 * processor->action_data4) {
            return 1;
        } else {
            if (ai->goalrange < AIFloat_6009e4) {
                lo = 0.0f;
            } else {
                lo = ai->goalrange - AIFloat_6009e4;
                lo = lo * lo;
            }
            hi = AIFloat_6009e4 + ai->goalrange;
            hi = hi * hi;
            range = ai->goalrange * ai->goalrange;
            if (dist > lo && dist < hi && processor->action_data1 == 0 && opponent->ApiDead == 0 && processor->action_timer <= 0.0f) {
                processor->action_data1 = 4;
                processor->action_timer = NuRandFloat() * AIFloat_6009f0 + AIFloat_6009ec;
                cr->CPad.attacks = 1;
            }
            if (dist >= hi) {
                AIMoveInstruction(ai, &CREATURE_AI(opponent)->pathpos, 0.0f, &CREATURE_AI(opponent)->pathinfo, 1, 0.0f);
                ai->speed = 0;
            } else {
                if (dist <= 6.25f && cr->CPad.attacks == 0) {
                    ai->facepos = &opponent->ApiPos;
                    cr->CPad.attacks = 4;
                } else {
                    ai->facepos = &opponent->ApiPos;
                    if ((processor->action_data1 & 3) == 0) {
                        ai->clockwise ^= 1;
                        if (NuRandFloat() < processor->action_data5) {
                            if ((processor->action_data2 & 2) != 0 || ((processor->action_data2 & 1) != 0 && NuRandFloat() < 0.5f)) {
                                cr->CPad.jump = 1;
                            }
                            processor->action_timer = 0.5f;
                            processor->action_data1 = 1;
                        } else {
                            processor->action_timer = 1.0f;
                            processor->action_data1 = 2;
                        }
                    }
                }
                if ((processor->action_data1 & 1) != 0) {
                    AIMoveInstruction(ai, &CREATURE_AI(opponent)->pathpos, 0.0f, &CREATURE_AI(opponent)->pathinfo, 3, ai->goalrange);
                    ai->speed = 0;
                    cr->CPad.strafe = 1;
                } else {
                    AIMoveInstruction(ai, &CREATURE_AI(opponent)->pathpos, 0.0f, &CREATURE_AI(opponent)->pathinfo, 2, ai->goalrange);
                    if (dist * 4.0f < range) {
                        ai->speed = 0;
                    } else {
                        ai->speed = 1;
                    }
                }
            }
            if (processor->action_timer <= 0.0f) {
                processor->action_data1 = 0;
            }
            return 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4416c0
GAMEACT(VisorakLaunch) {
    Creature *cr;
    TerrainCharacter *tc;
    int result;
    NUVEC *facepos;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    facepos = &processor->action_pos;
    tc = TERRCHAR(cr);
    if (init) {
        // STRING: BIONICLE 0x5cc0b4
        processor->action_data1 = charbaseFindAnimStateByDef(cr->cdata->CharDef, "pincer_attack_glide");
        // STRING: BIONICLE 0x5cc0a0
        processor->action_data2 = charbaseFindAnimStateByDef(cr->cdata->CharDef, "pincer_attack_land");
        cr->JumpFlag = 1;
        cr->JumpTime = Game.LevelTime + 0.5f;
        if (ai->locator != NULL) {
            VuVec locpos((float *)&ai->locator->pos);
            tc->Velocity = (locpos - TC_ROW(tc, 3)) * AIFloat_6009fc;
        }
    }
    result = 0;
    if (tc->HitFlags > 0 && tc->HitNormal.x * tc->Velocity.x + tc->HitNormal.y * tc->Velocity.y + tc->HitNormal.z * tc->Velocity.z < 0.0f) {
        tc->Velocity.x = AIFloat_600a00 * tc->Velocity.x;
        result = 1;
        tc->Velocity.z = AIFloat_600a00 * tc->Velocity.z;
        cr->AnimQueue.PushState(processor->action_data2, 0xd, 0, 0.5f, -1);
    } else {
        cr->AnimQueue.PushState(processor->action_data1, 0xd, 0, 0.5f, -1);
    }
    *facepos = *(NUVEC *)&(TC_ROW(tc, 3) + tc->Velocity);
    ai->facepos = facepos;
    return result;
}

// FUNCTION: BIONICLE 0x441390
GAMEACT(BohrokLaunch) {
    Creature *cr;
    TerrainCharacter *tc;
    int i;
    char *c;
    float dot;
    NUVEC *facepos;
    VuVec t;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    tc = TERRCHAR(cr);
    facepos = &processor->action_pos;
    if (init) {
        // STRING: BIONICLE 0x5cc08c
        processor->action_data1 = charbaseFindAnimStateByDef(cr->cdata->CharDef, "pre_charge_attack");
        // STRING: BIONICLE 0x5cc080
        processor->action_data2 = charbaseFindAnimStateByDef(cr->cdata->CharDef, "out_of_ball");
        processor->action_data6 = 2;
        processor->action_data4 = -1.75f;
        processor->action_data7 = 1;
        cr->JumpFlag = 1;
        cr->JumpTime = Game.LevelTime + 0.5f;
        if (ai->locator != NULL) {
            VuVec locpos((float *)&ai->locator->pos);
            tc->Velocity = (locpos - TC_ROW(tc, 3)) * AIFloat_6009fc;
        }
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc078
            c = NuStrIStr(params[i], "bounce=");
            if (c != NULL) {
                processor->action_data6 = (unsigned char)(int)AIParamToFloatEx(ai, processor, c + 7);
            }
            // STRING: BIONICLE 0x5cc068
            c = NuStrIStr(params[i], "bouncescale=");
            if (c == NULL) {
                continue;
            }
            processor->action_data4 = -AIParamToFloatEx(ai, processor, c + 12);
        }
    }
    if (tc->HitFlags > 0) {
        dot = tc->HitNormal.Dot(tc->Velocity);
        if (processor->action_data7 != 0) {
            if (dot < 0.0f) {
                t = tc->HitNormal * dot;
                tc->Velocity += t * processor->action_data4;
                cr->JumpFlag = 1;
                cr->JumpTime = Game.LevelTime + 0.25f;
                if (processor->action_data6 > 0 && tc->OnGround != 0) {
                    processor->action_data6 = processor->action_data6 - 1;
                }
                if (0 == processor->action_data6 && dot > AIFloat_6009f8) {
                    processor->action_data7 = 0;
                }
                PlaySfxById(cr->cdata->BounceSFX.Id, (NUVEC *)&TC_ROW(tc, 3));
            }
        } else {
            ai->facepos = NULL;
            return 1;
        }
    }
    if (processor->action_data7 != 0) {
        cr->AnimQueue.PushState(processor->action_data1, 0xd, 0, 0.5f, -1);
    } else {
        cr->AnimQueue.PushState(processor->action_data2, 0xd, 0, 0.5f, -1);
    }
    *facepos = *(NUVEC *)&(TC_ROW(tc, 3) + tc->Velocity);
    ai->facepos = facepos;
    return 0;
}

// FUNCTION: BIONICLE 0x442dd0
GAMEACT(GetLocatorFromGroup) {
    Creature *cr = NULL;
    int i;
    int randtab_ptr = 0;
    int player_range = 0;
    int los_check = 0;
    int nofallback = 0;
    char *c;
    char *name = NULL;
    char *sub_string = NULL;
    AiLocatorGroup *group;
    float max_range = 0.0f;
    float off_screen_radius = 0.0f;
    float min_range = 0.0f;

    if (init) {
        if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
            cr = AI_CREATURE(ai);
        }
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc224
            c = NuStrIStr(params[i], "sub_string=");
            if (c != NULL) {
                sub_string = c + 11;
            }
            // STRING: BIONICLE 0x5cc218
            c = NuStrIStr(params[i], "min_range=");
            if (c != NULL) {
                min_range = AIParamToFloatEx(ai, processor, c + 10);
            }
            // STRING: BIONICLE 0x5cc20c
            c = NuStrIStr(params[i], "max_range=");
            if (c != NULL) {
                max_range = AIParamToFloatEx(ai, processor, c + 10);
            } else {
                // STRING: BIONICLE 0x5cc1f8
                c = NuStrIStr(params[i], "max_player_range=");
                if (c != NULL) {
                    max_range = AIParamToFloatEx(ai, processor, c + 17);
                    player_range = 1;
                } else {
                    // STRING: BIONICLE 0x5cc1e4
                    c = NuStrIStr(params[i], "off_screen_radius=");
                    if (c != NULL) {
                        off_screen_radius = AIParamToFloatEx(ai, processor, c + 18);
                    } else {
                        c = NuStrIStr(params[i], "name=");
                        if (c != NULL) {
                            name = c + 5;
                        } else if (NuStrICmp(params[i], "random") == 0) {
                            randtab_ptr = 1;
                        } else {
                            // STRING: BIONICLE 0x5cc1cc
                            if (NuStrICmp(params[i], "player_range") == 0) {
                                player_range = 1;
                            } else {
                                // STRING: BIONICLE 0x5cc1bc
                                if (NuStrICmp(params[i], "player_hidden") == 0) {
                                    los_check = 1;
                                } else {
                                    // STRING: BIONICLE 0x5cc1ac
                                    if (NuStrICmp(params[i], "player_visiable") == 0) {
                                        los_check = 2;
                                    } else {
                                        // STRING: BIONICLE 0x5cc19c
                                        if (NuStrICmp(params[i], "player_visible") == 0) {
                                            los_check = 2;
                                        } else {
                                            // STRING: BIONICLE 0x5cc190
                                            if (NuStrICmp(params[i], "nofallback") == 0) {
                                                nofallback = 1;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        if (cr != NULL) {
            cr->ai_locator = NULL;
            if (name != NULL) {
                group = ((GameAI *)DAT_0064dc80)->LocatorGroups->GetLocatorGroup(name);
                if (group != NULL) {
                    if (randtab_ptr != 0 && sub_string == NULL) {
                        group->AssignRandomLocator(aisys, cr, min_range, max_range, player_range, off_screen_radius, los_check);
                        return 1;
                    }
                    group->AssignLocator(aisys, cr, min_range, max_range, player_range, off_screen_radius, los_check, nofallback);
                    return 1;
                }
                ai->locator = AIPathFindLocator(aisys, name);
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4430d0
GAMEACT(MoveToLocator) {
    float dist;
    int i;
    int personal = 0;
    int indexed = 0;
    int numrandom = 0;
    NUVEC dp;
    AILOCATOR *locator;
    char *c;
    char name[64];
    float min = 0.0f;
    float max = 0.0f;
    float goalrange;
    int clear_jump;
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && ai->pathinfo.path != NULL && ai->pathinfo.cnx != NULL) {
        if (init) {
            processor->action_data1 = 0;
            processor->action_data3 = ai->locator;
            processor->action_data4 = Game.LevelTime + 30.0f;
            if (nparams != 0) {
                for (i = 0; i < nparams; i++) {
                    if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &ai->speed)) {
                        if (NuStrIStr(params[i], "name") == NULL && NuStrIStr(params[i], "teleport") == NULL) {
                            if (NuStrIStr(params[i], "personal") != NULL) {
                                personal = 1;
                            } else if (NuStrIStr(params[i], "indexed") != NULL) {
                                indexed = 1;
                            } else if ((c = NuStrIStr(params[i], "random")) != NULL) {
                                numrandom = (int)AIParamToFloatEx(ai, processor, c + 7);
                            } else if ((c = NuStrIStr(params[i], "waittime")) != NULL) {
                                processor->action_timer = AIParamToFloatEx(ai, processor, c + 9);
                            } else if ((c = NuStrIStr(params[i], "mintime")) != NULL) {
                                min = AIParamToFloatEx(ai, processor, c + 8);
                            } else if ((c = NuStrIStr(params[i], "maxtime")) != NULL) {
                                max = AIParamToFloatEx(ai, processor, c + 8);
                            // STRING: BIONICLE 0x5cc26c
                            } else if ((c = NuStrIStr(params[i], "timeout")) != NULL) {
                                dist = AIParamToFloatEx(ai, processor, c + 8);
                                if (dist > 0.0f) {
                                    processor->action_data4 = Game.LevelTime + dist;
                                } else {
                                    processor->action_data4 = -1.0f;
                                }
                            } else if (NuStrICmp(params[i], "on_ground") == 0) {
                                processor->action_data1 |= 1;
                            } else if (NuStrICmp(params[i], "xz_rangecheck") == 0) {
                                processor->action_data1 |= 2;
                            } else if (NuStrICmp(params[i], "face_opponent") == 0) {
                                processor->action_data1 |= 4;
                            } else {
                                ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                            }
                        } else {
                            i++;
                            if (i < nparams) {
                                if (indexed && ai->apiobj->player_id != -1) {
                                    sprintf(name, "%s_%d", params[i], (int)ai->apiobj->player_id);
                                } else if (personal && ai->apiobj->name != NULL) {
                                    sprintf(name, "%s_%s", params[i], ai->apiobj->name);
                                } else if (numrandom != 0) {
                                    sprintf(name, "%s_%d", params[i], NuRandInt() % numrandom);
                                } else {
                                    sprintf(name, params[i]);
                                }
                                processor->action_data3 = AIPathFindLocator(aisys, name);
                            }
                            if (NuStrIStr(params[i - 1], "teleport") != NULL) {
                                locator = (AILOCATOR *)processor->action_data3;
                                if (locator == NULL) {
                                    return 1;
                                }
                                Creature *tcr = AI_CREATURE(ai);
                                if (tcr != NULL) {
                                    VuVec tmp((float *)&locator->pos);
                                    TERRCHAR(tcr)->SetPos(tmp);
                                    return 1;
                                }
                                ai->apiobj->pos = locator->pos;
                                return 1;
                            }
                        }
                    }
                }
            }
            if (processor->action_timer == 0.0f) {
                if (min == 0.0f || max == 0.0f) {
                    processor->action_timer = 0.01f;
                } else {
                    processor->action_timer = (max - min) * NuRandFloat() + min;
                }
            }
            locator = (AILOCATOR *)processor->action_data3;
            if (locator != NULL && (AI_CREATURE(ai)->cdata->BossKamikazee == 0 || locator->pathinfo.onpath)) {
                AIMoveInstruction(ai, &locator->pos, 0.0f, &locator->pathinfo, 1, ai->goalrange);
                processor->action_pos.x = 0.0f;
                processor->action_pos.y = 0.0f;
                processor->action_pos.z = 1.0f;
                NuVecRotateY(&processor->action_pos, &processor->action_pos, locator->roty);
                NuVecAdd(&processor->action_pos, &processor->action_pos, &locator->pos);
                return 0;
            }
        } else {
            cr->CPad.strafe = 1;
            locator = (AILOCATOR *)processor->action_data3;
            if (locator != NULL) {
                AIMoveInstruction(ai, &locator->pos, 0.0f, &locator->pathinfo, 1, ai->goalrange);
                if ((processor->action_data1 & 4) != 0 && ai->opponent != NULL) {
                    ai->facepos = &ai->opponent->pos;
                }
                if ((processor->action_data1 & 1) == 0 || ai->apiobj->ground != 0) {
                    if ((processor->action_data1 & 2) != 0) {
                        dist = NuVecXZDistSqr(&ai->aipos, &locator->pos, &dp);
                    } else {
                        dist = NuVecDistSqr(&ai->aipos, &locator->pos, &dp);
                    }
                    goalrange = ai_moveradius + ai->goalrange;
                    if (dist < goalrange * goalrange) {
                        if ((processor->action_data1 & 4) == 0 || ai->opponent == NULL) {
                            ai->facepos = &processor->action_pos;
                        }
                        if (!(processor->action_timer > 0.0f)) {
                            return 1;
                        }
                        processor->action_timer = processor->action_timer - dt;
                        if (processor->action_timer < 0.0f) {
                            processor->action_timer = 0.0f;
                        }
                    }
                }
                clear_jump = 0;
                if (CREATURE_APIOBJ(cr)->stuck_time > 5.0f) {
                    clear_jump = 1;
                }
                if ((processor->action_data4 > 0.0f && processor->action_data4 < Game.LevelTime) || clear_jump == 1) {
                    cr->ContextMove = 0;
                    cr->ContextStage = 0;
                } else {
                    return 0;
                }
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x443900
GAMEACT(FollowSpline) {
    Creature *cr;
    VuVec pnt;
    VuVec pos;
    char *c;
    char *name;
    int i;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai))->aispline != NULL) {
        unsigned char &splineix = processor->action_data1;
        float &range = processor->action_data4;
        float &search = processor->action_data5;
        if (init) {
            splineix = 0;
            name = NULL;
            range = 3.0f;
            for (i = 0; i < nparams; i++) {
                if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &ai->speed)) {
                    c = NuStrIStr(params[i], "name=");
                    if (c != NULL) {
                        name = c + 5;
                    } else {
                        c = NuStrIStr(params[i], "range=");
                        if (c != NULL) {
                            range = AIParamToFloatEx(ai, processor, c + 6);
                        } else {
                            // STRING: BIONICLE 0x5cc2b8
                            c = NuStrIStr(params[i], "search=");
                            if (c != NULL) {
                                search = AIParamToFloatEx(ai, processor, c + 7);
                            }
                        }
                    }
                }
            }
            processor->action_data3 = name;
        }
        name = (char *)processor->action_data3;
        {
            VuVec dv = cr->GetFootPos();
            pos = dv - ((BIOSPLINE *)cr->aispline)->Points[splineix];
        }
        if (pos.x * pos.x + pos.y * pos.y + pos.z * pos.z < range * range) {
            splineix++;
            if (splineix >= ((BIOSPLINE *)cr->aispline)->NumPoints) {
                ((GameAI *)DAT_0064dc80)->AssignSplinePath(cr, name, search);
                if (cr->aispline == NULL) {
                    return 1;
                }
                splineix = 1;
            }
        }
        if (pnt.y > range || pnt.y < -range) {
            NuVecInvMtxTransform((NUVEC *)&pnt, (NUVEC *)&((BIOSPLINE *)cr->aispline)->Points[splineix], (NUMTX *)&TERRCHAR(cr)->Mtx);
            pnt.z -= range + 1.0f;
            NuVecMtxTransform((NUVEC *)&pnt, (NUVEC *)&pnt, (NUMTX *)&TERRCHAR(cr)->Mtx);
        } else {
            pnt = ((BIOSPLINE *)cr->aispline)->Points[splineix];
        }
        AIMoveInstruction(ai, (NUVEC *)&pnt, range, &ai->pathinfo, 7, range);
        if (Game.GenFlags[12] != 0) {
            c = (char *)(bh_intptr_t)NuRandInt();
            DrawDebugSphere3(&pnt, 1.0f, (int)(bh_intptr_t)c, 0, 2, 2500.0f);
            DrawDebugSphere3(&((BIOSPLINE *)cr->aispline)->Points[splineix], 1.0f, (int)(bh_intptr_t)c, 0, 2, 2500.0f);
        }
        return 0;
    }
    return 1;
}

/* The nearest node of the opponent's path in view, and its nearest connection. */
// FUNCTION: BIONICLE 0x443bf0
int FindNearestNodeConnectionInFOV(NUVEC *origin, NUVEC *dir, float minrange, float maxrange, float fov, AIPATHINFO *pathinfo) {
    AIPATHNODE *node;
    AIPATHNODE *nearest_node;
    AIPATHCNX *cnx;
    AIPATHCNX *nearest_cnx;
    AIPATH *path;
    NUVEC dv;
    float nearest_dist;
    float d2;
    float minrange2;
    float fovdp;
    float inv;
    int i;

    if (fov <= 0.0f && fov > 32768.0f) {
        fov = 32768.0f;
    }
    fovdp = NuTrigTable[((int)(fov + 16384.0f) >> 1) & 0x7fff];
    path = pathinfo->path;
    minrange2 = minrange * minrange;
    nearest_dist = maxrange * maxrange;
    nearest_node = NULL;
    for (i = 0; i < path->nnodes; i++) {
        node = &path->nodes[i];
        NuVecSub(&dv, &node->p, origin);
        d2 = NuVecMagSqr(&dv);
        if (d2 < nearest_dist && d2 > minrange2) {
            inv = 1.0f / NuFsqrt(d2);
            NuVecScale(&dv, &dv, inv);
            if (fovdp < NuVecDot(dir, &dv) && pathinfo->path->routes[pathinfo->cnx->ix[0]][i] != 0xff && (node->appflags & 2) == 0) {
                nearest_node = node;
                nearest_dist = d2;
            }
        }
    }
    if (nearest_node != NULL) {
        nearest_cnx = NULL;
        for (i = 0; i < nearest_node->ncnx; i++) {
            cnx = nearest_node->cnxs[i];
            node = &path->nodes[cnx->ix[0]];
            if (node == nearest_node) {
                node = &path->nodes[cnx->ix[1]];
            }
            NuVecSub(&dv, &node->p, origin);
            d2 = NuVecMagSqr(&dv);
            if (d2 < nearest_dist) {
                nearest_dist = d2;
                nearest_cnx = cnx;
            }
        }
        if (nearest_cnx != NULL) {
            pathinfo->onpath = 1;
            pathinfo->cnx = nearest_cnx;
            pathinfo->dir = 0;
        }
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x443df0
int SetLocatorInFov(AISYS *aisys, NUVEC *origin, NUVEC *dir, float minrange, float maxrange, int fov, NUVEC *pathpos, AIPATHINFO *pathinfo) {
    AIPATH *path;
    AIPATHNODE *a;
    AIPATHNODE *b;
    AIPATHCNX *cnx;
    NUVEC cur;
    NUVEC step;
    NUVEC best;
    NUVEC dv;
    NUVEC pts[10];
    float fovdp;
    float dot;
    unsigned int n;
    int i;

    path = pathinfo->path;
    if (fov <= 0 && fov > 0x8000) {
        fov = 0x8000;
    }
    fovdp = NuTrigTable[((fov + 0x4000) >> 1) & 0x7fff];
    if (FindNearestNodeConnectionInFOV(origin, dir, minrange, maxrange, (float)fov, pathinfo) != 0) {
        cnx = pathinfo->cnx;
        a = &path->nodes[cnx->ix[pathinfo->dir == 0]];
        b = &path->nodes[cnx->ix[pathinfo->dir]];
        n = 0;
        NuVecSub(&step, &b->p, &a->p);
        NuVecScale(&step, &step, 1.0f / 9.0f);
        cur = a->p;
        for (i = 10; i != 0; i--) {
            NuVecSub(&dv, &cur, origin);
            dv.y = origin->y;
            NuVecNorm(&dv, &dv);
            dot = NuVecDot(dir, &dv);
            if (dot > fovdp) {
                pts[n] = cur;
                n++;
            }
            if (dot > -1.0f) {
                best = cur;
            }
            NuVecAdd(&cur, &cur, &step);
        }
        if (n != 0) {
            *pathpos = pts[NuRandInt() % n];
            return 1;
        }
        *pathpos = best;
        return 1;
    }
    return 0;
}

extern "C" LEVELCHARACTERTYPEID *LevelCharacterTypeIDFn;
extern "C" GLOBALCHARACTERTYPEID *GlobalCharacterTypeIDFn;
extern "C" LEVELCHARACTERGLOBALID *LevelCharacterGlobalIDFn;

// FUNCTION: BIONICLE 0x4449e0
GAMEACT(CreateSplineCreatures) {
    int i;
    int groupsize = 1;
    int min = -1;
    int max = -1;
    int ntypes = 0;
    unsigned char types[10];
    unsigned char type;
    char *c;
    char scriptname[64] = "default";
    BIOSPLINE *spline;
    BIOSPLINE *splines[32];
    int nsplines = 0;
    VuVec offset;
    unsigned char id;

    offset.x = 0.0f;
    offset.y = 0.0f;
    offset.z = 0.0f;
    offset.w = 1.0f;
    if (init) {
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cbf34
            c = NuStrIStr(params[i], "mingroupsize");
            if (c != NULL) {
                min = (int)AIParamToFloatEx(ai, &ai->processor, c + 13);
            } else {
                // STRING: BIONICLE 0x5cbf24
                c = NuStrIStr(params[i], "maxgroupsize");
                if (c != NULL) {
                    max = (int)AIParamToFloatEx(ai, &ai->processor, c + 13);
                } else {
                    // STRING: BIONICLE 0x5cbf18
                    c = NuStrIStr(params[i], "groupsize");
                    if (c != NULL) {
                        groupsize = (int)AIParamToFloatEx(ai, &ai->processor, c + 10);
                    } else {
                        // STRING: BIONICLE 0x5cbef8
                        c = NuStrIStr(params[i], "type");
                        if (c != NULL) {
                            if (LevelCharacterTypeIDFn != NULL && LevelCharacterGlobalIDFn != NULL) {
                                id = ((unsigned char (*)(char *))LevelCharacterTypeIDFn)(c + 5);
                                if (id != 0xff) {
                                    id = ((unsigned char (*)(unsigned char))LevelCharacterGlobalIDFn)(id);
                                    if (id != 0xff && ntypes < 10) {
                                        types[ntypes] = id;
                                        ntypes++;
                                    }
                                }
                            }
                        } else {
                            // STRING: BIONICLE 0x5cbef0
                            c = NuStrIStr(params[i], "script");
                            if (c != NULL) {
                                NuStrCpy(scriptname, c + 7);
                            } else {
                                // STRING: BIONICLE 0x5cc358
                                c = NuStrIStr(params[i], "distance");
                                if (c != NULL) {
                                    AIParamToFloatEx(ai, &ai->processor, c + 9);
                                } else {
                                    // STRING: BIONICLE 0x5cc34c
                                    c = NuStrIStr(params[i], "splines=");
                                    if (c != NULL) {
                                        nsplines += ((GameAI *)DAT_0064dc80)->GetAllSplinePaths(c + 8, &splines[nsplines], 32 - nsplines);
                                    } else {
                                        c = NuStrIStr(params[i], "spline=");
                                        if (c == NULL) {
                                            // STRING: BIONICLE 0x5cc338
                                            c = NuStrIStr(params[i], "x_offset=");
                                            if (c != NULL) {
                                                offset.x = AIParamToFloatEx(ai, &ai->processor, c + 9);
                                            } else {
                                                // STRING: BIONICLE 0x5cc32c
                                                c = NuStrIStr(params[i], "y_offset=");
                                                if (c != NULL) {
                                                    offset.y = AIParamToFloatEx(ai, &ai->processor, c + 9);
                                                } else {
                                                    // STRING: BIONICLE 0x5cc320
                                                    c = NuStrIStr(params[i], "z_offset=");
                                                    if (c != NULL) {
                                                        offset.z = AIParamToFloatEx(ai, &ai->processor, c + 9);
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        if (min >= 0 && max > min) {
            groupsize = NuRand(NULL) % (max - min + 1) + min;
        }
        if (nsplines != 0 && ntypes != 0 && groupsize > 0) {
            spline = splines[NuRandInt() % nsplines];
            type = types[NuRand(NULL) % ntypes];
            // The original tests the count again before the loop (0x444d16: test esi,esi; jle) and
            // ends it on `dec esi; jne` (0x444d40): a do-while entered through its own guard.
            i = groupsize;
            if (0 < i) {
                do {
                    theCreatureManager->AddDynamicSplineCreature(type, scriptname, NULL, spline, &offset);
                } while (--i != 0);
            }
        }
        return 1;
    }
    return 1;
}

/* A masked copy of the float's bits (the original's inline absolute value). */
static __inline float FAbsCopy(float f) {
    int i = *(int *)&f & 0x7fffffff;

    return *(float *)&i;
}

/* The AI script parameters EngageOpponent and EngageShootable share (processor state:
 * action_data1 flags, action_data2 shots left, action_data6 hold time, action_data4 fire range,
 * action_data5 fire interval, action_timer the countdown to the next shot). */
// FUNCTION: BIONICLE 0x43e120
GAMEACT(EngageOpponent) {
    Creature *cr;
    Creature *opponent;
    NUVEC dp;
    float dist;
    float mover;
    float goalrange;
    float randstart;
    int i;
    int los;
    int fof;
    int set_fire_interval = 0;
    char *c;
    unsigned char speed;
    unsigned char &flags = processor->action_data1;
    unsigned char &shots = processor->action_data2;
    float &firerange = processor->action_data4;
    float &fireinterval = processor->action_data5;
    unsigned short &holdtime = processor->action_data6;
    VuVec LocalPos;
    float az;
    int num_attacks;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        cr->AttackMode = -1;
        processor->action_data3 = NULL;
        ai->goalrange = AIFloat_6009dc;
        flags = 0;
        shots = 0xff;
        firerange = 9999.9f;
        fireinterval = AIFloat_6009e0;
        holdtime = 0;
        randstart = NuRandFloat();
        speed = 0xff;
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &speed)) {
                // STRING: BIONICLE 0x5cbe80
                c = NuStrIStr(params[i], "firerange=");
                if (c != NULL) {
                    firerange = AIParamToFloatEx(ai, processor, c + 10);
                } else {
                    // STRING: BIONICLE 0x5cbe74
                    c = NuStrIStr(params[i], "goalrange=");
                    if (c != NULL) {
                        ai->goalrange = AIParamToFloatEx(ai, processor, c + 10);
                    } else {
                        c = NuStrIStr(params[i], "minrange=");
                        if (c != NULL) {
                            ai->goalrange = AIParamToFloatEx(ai, processor, c + 9);
                            flags |= 2;
                        } else {
                            // STRING: BIONICLE 0x5cbe60
                            c = NuStrIStr(params[i], "static");
                            if (c != NULL) {
                                ai->goalrange = 0.0f;
                            } else {
                                // STRING: BIONICLE 0x5cbe54
                                if (NuStrIStr(params[i], "offscreen") != NULL) {
                                    flags |= 1;
                                } else {
                                    // STRING: BIONICLE 0x5cbe40
                                    if (NuStrIStr(params[i], "no_fire_in_minicut") != NULL) {
                                        flags |= 4;
                                    } else {
                                        // STRING: BIONICLE 0x5cbe38
                                        if (NuStrIStr(params[i], "circle") != NULL) {
                                            ai->clockwise ^= 1;
                                            flags |= 8;
                                        } else {
                                            // STRING: BIONICLE 0x5cbe30
                                            if (NuStrIStr(params[i], "nolos") != NULL) {
                                                ai->clockwise ^= 1;
                                                flags |= 0x80;
                                            } else {
                                                // STRING: BIONICLE 0x5cbe20
                                                c = NuStrIStr(params[i], "fireinterval=");
                                                if (c != NULL) {
                                                    fireinterval = AIParamToFloatEx(ai, processor, c + 0xd);
                                                    set_fire_interval = 1;
                                                } else {
                                                    // STRING: BIONICLE 0x5cbe14
                                                    c = NuStrIStr(params[i], "opponent=");
                                                    if (c == NULL) {
                                                        // STRING: BIONICLE 0x5cbe0c
                                                        c = NuStrIStr(params[i], "instant");
                                                        if (c != NULL) {
                                                            randstart = 0.0f;
                                                        } else {
                                                            // STRING: BIONICLE 0x5cbe04
                                                            c = NuStrIStr(params[i], "attack=");
                                                            if (c != NULL) {
                                                                cr->AttackMode = (int)AIParamToFloatEx(ai, processor, c + 7);
                                                            } else {
                                                                // STRING: BIONICLE 0x5cbdfc
                                                                c = NuStrIStr(params[i], "shots=");
                                                                if (c != NULL) {
                                                                    shots = (int)AIParamToFloatEx(ai, processor, c + 6);
                                                                } else {
                                                                    // STRING: BIONICLE 0x5cbdf4
                                                                    c = NuStrIStr(params[i], "hold=");
                                                                    if (c != NULL) {
                                                                        holdtime = (unsigned char)(int)AIParamToFloatEx(ai, processor, c + 5);
                                                                    } else {
                                                                        // STRING: BIONICLE 0x5cbde8
                                                                        if (NuStrIStr(params[i], "ignorefof") != NULL) {
                                                                            flags |= 0x20;
                                                                        } else {
                                                                            // STRING: BIONICLE 0x5cbde0
                                                                            if (NuStrIStr(params[i], "sync") != NULL) {
                                                                                flags |= 0x10;
                                                                            } else {
                                                                                // STRING: BIONICLE 0x5cbdd8
                                                                                c = NuStrIStr(params[i], "Attach=");
                                                                                if (c != NULL) {
                                                                                    c += NuStrLen("Attach=");
                                                                                    processor->action_data3 = theCreatureManager->FindNamedCreature(c);
                                                                                } else {
                                                                                    // STRING: BIONICLE 0x5cbdc8
                                                                                    if (NuStrIStr(params[i], "HackDontFace") != NULL) {
                                                                                        flags |= 1;
                                                                                    }
                                                                                }
                                                                            }
                                                                        }
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        if (!set_fire_interval) {
            if (cr->AttackMode != -1) {
                fireinterval = cr->cdata->Attacks[cr->AttackMode].Cycle;
            } else {
                fireinterval = cr->cdata->Attacks[0].Cycle;
            }
        }
        processor->action_timer = randstart * fireinterval;
        if (speed == 1) {
            flags |= 0x10;
        } else if (speed == 0) {
            flags |= 0x20;
        }
    }
    if (ai->opponent == NULL || ai->opponent->ai == NULL || (opponent = (Creature *)ai->opponent->objptr) == NULL) {
        return 1;
    }
    dist = NuVecDistSqr(&ai->apiobj->pos, &opponent->ApiPos, &dp);
    if (flags & 0x80) {
        los = 1;
    } else {
        los = theCreatureManager->GotLOS(cr, opponent);
    }
    NuVecInvMtxTransform((NUVEC *)&LocalPos, (NUVEC *)&TC_ROW(TERRCHAR(opponent), 3), (NUMTX *)&TERRCHAR(cr)->Mtx);
    fof = 1;
    if (LocalPos.z < -0.5f) {
        az = FAbsCopy(LocalPos.z);
        if (LocalPos.x > 0.0f) {
            if (LocalPos.x > az) {
                fof = 0;
            }
        } else if (LocalPos.x < -az) {
            fof = 0;
        }
    } else {
        fof = 0;
    }
    if (flags & 0x20) {
        fof = 1;
    }
    if (ai->goalrange == 0.0f || los) {
        goalrange = ai->goalrange;
        if (goalrange == 0.0f) {
            ai->facepos = &opponent->ApiPos;
            goto timer;
        }
    } else {
        goalrange = 0.1f;
    }
    mover = goalrange < CREATURE_AI(opponent)->mover ? goalrange : CREATURE_AI(opponent)->mover;
    if (dist < (goalrange - AIFloat_6009e4) * (goalrange - AIFloat_6009e4)) {
        AIMoveInstruction(ai, &CREATURE_AI(opponent)->pathpos, mover, &CREATURE_AI(opponent)->pathinfo, 2, goalrange);
        ai->speed = ~(flags >> 5) & 1;
    } else if (dist > (AIFloat_6009e4 + goalrange) * (AIFloat_6009e4 + goalrange) && !(flags & 2)) {
        AIMoveInstruction(ai, &CREATURE_AI(opponent)->pathpos, mover, &CREATURE_AI(opponent)->pathinfo, 1, goalrange);
        ai->speed = (flags >> 4) & 1;
    } else if (flags & 8) {
        AIMoveInstruction(ai, &CREATURE_AI(opponent)->pathpos, mover, &CREATURE_AI(opponent)->pathinfo, 3, goalrange);
        ai->speed = (flags >> 4) & 1;
        cr->CPad.strafe = 1;
    }
timer:
    processor->action_timer = processor->action_timer - dt;
    if (opponent->ApiDead == 0) {
        if (flags & 0x40) {
            cr->GlassDisabledTime = Game.LevelTime + 2.0f;
            if (processor->action_timer <= 0.0f) {
                flags &= 0xbf;
                processor->action_timer = fireinterval;
            } else {
                ai->facepos = &opponent->ApiPos;
                cr->CPad.attacks = 1 << cr->AttackMode;
            }
        } else {
            if (los && dist < firerange * firerange) {
                if (processor->action_timer <= 1.0f) {
                    cr->GlassDisabledTime = Game.LevelTime + 2.0f;
                }
                if (processor->action_timer <= 0.0f && shots != 0) {
                    if (cr->CharInst->cur_state.state != cr->cdata->Attacks[cr->AttackMode].Anim
                        && cr->CharInst->next_state.state != cr->cdata->Attacks[cr->AttackMode].Anim
                        && (ai->facepos = &opponent->ApiPos, fof != 0)) {
                        num_attacks = 0;
                        if (cr->AttackMode == -1) {
                            if (cr->cdata->Attacks[0].Anim != -1) {
                                num_attacks++;
                            }
                            if (cr->cdata->Attacks[1].Anim != -1) {
                                num_attacks++;
                            }
                            if (cr->cdata->Attacks[2].Anim != -1) {
                                num_attacks++;
                            }
                            if (cr->cdata->Attacks[3].Anim != -1) {
                                num_attacks++;
                            }
                            if (cr->cdata->Attacks[4].Anim != -1) {
                                num_attacks++;
                            }
                            if (cr->cdata->Attacks[5].Anim != -1) {
                                num_attacks++;
                            }
                            if (cr->cdata->Attacks[6].Anim != -1) {
                                num_attacks++;
                            }
                            if (cr->cdata->Attacks[7].Anim != -1) {
                                num_attacks++;
                            }
                            cr->AttackMode = NuRandInt() % num_attacks;
                        }
                        if (holdtime > 0) {
                            processor->action_timer = (float)holdtime;
                            flags |= 0x40;
                        } else {
                            processor->action_timer = fireinterval;
                        }
                        cr->CPad.attacks = 1 << cr->AttackMode;
                        if (shots != 0xff) {
                            shots--;
                        }
                        if (num_attacks != 0) {
                            cr->AttackMode = -1;
                        }
                    }
                }
            }
        }
    }
    if (flags & 1) {
        cr->ai_facepos = NULL;
    }
    if (shots == 0 && !(flags & 0x40) && cr->CPad.attacks == 0) {
        cr->GlassDisabledTime = Game.LevelTime + 1.0f;
        return cr->CharInst->cur_state.state != cr->cdata->Attacks[cr->AttackMode].Anim;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x43ea50
GAMEACT(EngageShootable) {
    Creature *cr;
    NUVEC dp;
    float dist;
    float goalrange;
    float randstart;
    int i;
    int set_fire_interval = 0;
    char *c;
    char *name = NULL;
    int fof;
    unsigned char speed;
    SHOOTABLE *shootable;
    unsigned char &flags = processor->action_data1;
    unsigned char &shots = processor->action_data2;
    float &firerange = processor->action_data4;
    float &fireinterval = processor->action_data5;
    unsigned short &holdtime = processor->action_data6;
    VuVec dir;
    VuVec LocalPos;
    VuVec crPos;
    float az;
    int num_attacks;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        cr->AttackMode = -1;
        processor->action_data3 = NULL;
        ai->goalrange = AIFloat_6009dc;
        flags = 0;
        shots = 0xff;
        firerange = 9999.9f;
        fireinterval = AIFloat_6009e0;
        holdtime = 0;
        randstart = NuRandFloat();
        speed = 0xff;
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &speed)) {
                c = NuStrIStr(params[i], "firerange=");
                if (c != NULL) {
                    firerange = AIParamToFloatEx(ai, processor, c + 10);
                } else {
                    c = NuStrIStr(params[i], "goalrange=");
                    if (c != NULL) {
                        ai->goalrange = AIParamToFloatEx(ai, processor, c + 10);
                    } else {
                        c = NuStrIStr(params[i], "minrange=");
                        if (c != NULL) {
                            ai->goalrange = AIParamToFloatEx(ai, processor, c + 9);
                            flags |= 2;
                        } else {
                            c = NuStrIStr(params[i], "static");
                            if (c != NULL) {
                                ai->goalrange = 0.0f;
                            } else {
                                if (NuStrIStr(params[i], "offscreen") != NULL) {
                                    flags |= 1;
                                } else {
                                    if (NuStrIStr(params[i], "no_fire_in_minicut") != NULL) {
                                        flags |= 4;
                                    } else {
                                        if (NuStrIStr(params[i], "circle") != NULL) {
                                            ai->clockwise ^= 1;
                                            flags |= 8;
                                        } else {
                                            c = NuStrIStr(params[i], "fireinterval=");
                                            if (c != NULL) {
                                                fireinterval = AIParamToFloatEx(ai, processor, c + 0xd);
                                                set_fire_interval = 1;
                                            } else {
                                                c = NuStrIStr(params[i], "opponent=");
                                                if (c == NULL) {
                                                    c = NuStrIStr(params[i], "instant");
                                                    if (c != NULL) {
                                                        randstart = 0.0f;
                                                    } else {
                                                        c = NuStrIStr(params[i], "attack=");
                                                        if (c != NULL) {
                                                            cr->AttackMode = (int)AIParamToFloatEx(ai, processor, c + 7);
                                                        } else {
                                                            c = NuStrIStr(params[i], "shots=");
                                                            if (c != NULL) {
                                                                shots = (int)AIParamToFloatEx(ai, processor, c + 6);
                                                            } else {
                                                                c = NuStrIStr(params[i], "hold=");
                                                                if (c != NULL) {
                                                                    holdtime = (unsigned char)(int)AIParamToFloatEx(ai, processor, c + 5);
                                                                } else {
                                                                    c = NuStrIStr(params[i], "name=");
                                                                    if (c != NULL) {
                                                                        c += NuStrLen("name");
                                                                        name = c + 1;
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        if (!set_fire_interval) {
            if (cr->AttackMode != -1) {
                fireinterval = cr->cdata->Attacks[cr->AttackMode].Cycle;
            } else {
                fireinterval = cr->cdata->Attacks[0].Cycle;
            }
        }
        processor->action_timer = randstart * fireinterval;
        if (speed == 1) {
            flags |= 0x10;
        } else if (speed == 0) {
            flags |= 0x20;
        }
        processor->action_data3 = DAT_006517c0->FindShootableByName(name);
    }
    shootable = (SHOOTABLE *)processor->action_data3;
    if (shootable == NULL || shootable->Triggered != 0) {
        return 1;
    }
    dist = NuVecDistSqr(&ai->apiobj->pos, (NUVEC *)&shootable->Mtx.m[3][0], &dp);
    DrawDebugSphere3((VuVec *)&shootable->Mtx.m[3][0], 1.0f, -1, 0, 2, 2500.0f);
    NuVecInvMtxTransform((NUVEC *)&LocalPos, (NUVEC *)&shootable->Mtx.m[3][0], (NUMTX *)&TERRCHAR(cr)->Mtx);
    az = FAbsCopy(LocalPos.z);
    fof = 1;
    if (LocalPos.x > 0.0f && LocalPos.x > az) {
        fof = 0;
    } else if (-az > LocalPos.x) {
        fof = 0;
    }
    goalrange = ai->goalrange;
    if (goalrange == 0.0f) {
        ai->facepos = (NUVEC *)&shootable->Mtx.m[3][0];
    } else if (dist < (goalrange - AIFloat_6009e4) * (goalrange - AIFloat_6009e4)) {
        AIMoveInstruction(ai, (NUVEC *)&shootable->Mtx.m[3][0], goalrange, NULL, 2, goalrange);
        ai->speed = ~(flags >> 5) & 1;
    } else if (dist > (AIFloat_6009e4 + goalrange) * (AIFloat_6009e4 + goalrange) && !(flags & 2)) {
        AIMoveInstruction(ai, (NUVEC *)&shootable->Mtx.m[3][0], goalrange, NULL, 1, goalrange);
        ai->speed = (flags >> 4) & 1;
    } else if (flags & 8) {
        AIMoveInstruction(ai, (NUVEC *)&shootable->Mtx.m[3][0], goalrange, NULL, 3, goalrange);
        ai->speed = (flags >> 4) & 1;
        cr->CPad.strafe = 1;
    }
    dt = processor->action_timer - dt;
    processor->action_timer = dt;
    if (shootable->Triggered == 0) {
        if (flags & 0x40) {
            if (dt <= 0.0f) {
                flags &= 0xbf;
                processor->action_timer = fireinterval;
                return 0;
            }
            ai->facepos = (NUVEC *)&shootable->Mtx.m[3][0];
            crPos.x = ai->apiobj->pos.x;
            crPos.y = ai->apiobj->pos.y;
            crPos.z = ai->apiobj->pos.z;
            dir = *(VuVec *)&shootable->Mtx.m[3][0] - crPos;
            TheWeaponManager->FireBullet(cr->cdata->Attacks[cr->AttackMode].BulletType, crPos, dir, NULL, &shootable->Target, 0.0f, 0.0f, 0);
            return 0;
        }
        if (dist < firerange * firerange && dt <= 0.0f && shots != 0
            && cr->CharInst->cur_state.state != cr->cdata->Attacks[cr->AttackMode].Anim
            && (ai->facepos = (NUVEC *)&shootable->Mtx.m[3][0], fof != 0)) {
            num_attacks = 0;
            if (cr->AttackMode == -1) {
                if (cr->cdata->Attacks[0].Anim != -1) {
                    num_attacks++;
                }
                if (cr->cdata->Attacks[1].Anim != -1) {
                    num_attacks++;
                }
                if (cr->cdata->Attacks[2].Anim != -1) {
                    num_attacks++;
                }
                if (cr->cdata->Attacks[3].Anim != -1) {
                    num_attacks++;
                }
                if (cr->cdata->Attacks[4].Anim != -1) {
                    num_attacks++;
                }
                if (cr->cdata->Attacks[5].Anim != -1) {
                    num_attacks++;
                }
                if (cr->cdata->Attacks[6].Anim != -1) {
                    num_attacks++;
                }
                if (cr->cdata->Attacks[7].Anim != -1) {
                    num_attacks++;
                }
                cr->AttackMode = NuRandInt() % num_attacks;
            }
            if (holdtime > 0) {
                processor->action_timer = (float)holdtime;
                flags |= 0x40;
            } else {
                processor->action_timer = fireinterval;
            }
            cr->CPad.attacks = 1 << cr->AttackMode;
            if (shots != 0xff) {
                shots--;
            }
            if (num_attacks != 0) {
                cr->AttackMode = -1;
                return 0;
            }
        }
    }
    return 0;
}

/* A float rounded down (0x43cb40: the CRT's floor on a widened float). */
// FUNCTION: BIONICLE 0x43cb40
static float FloorF(float x) {
    return (float)floor((double)x);
}

/* A vector scaled by a count (0x43cb60). */
// FUNCTION: BIONICLE 0x43cb60
VuVec ScaleVec(int n, VuVec *v) {
    float s = (float)n;
    VuVec r;

    r.x = s * v->x;
    r.y = s * v->y;
    r.z = s * v->z;
    return r;
}

typedef char OffsetCheck10[BH_LAYOUT32(offsetof(AIPACKET, movep) == 0xf0) ? 1 : -1];

#define SPLINE ((BIOSPLINE *)processor->action_data3)

// FUNCTION: BIONICLE 0x445090
GAMEACT(RoodakaMove) {
    Creature *cr;
    int i;
    char *pC;
    float fSplineSize;
    float fLeftDistSq;
    float fRightDistSq;
    float fCurrentDistSq;
    float t;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    unsigned char &iFlags = processor->action_data2;
    float &fSplinePos = processor->action_data4;
    float &fJumpDelayInit = processor->action_pos.x;
    float &fJumpDelay = processor->action_pos.y;
    float &fJumpTime = processor->action_pos.z;
    if (init) {
        iFlags = 0;
        fJumpDelayInit = 0.0f;
        fJumpDelay = 0.0f;
        fJumpTime = 0.0f;
        processor->action_data3 = NULL;
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc344
            pC = NuStrIStr(params[i], "spline=");
            if (pC != NULL) {
                // STRING: BIONICLE 0x5cc404
                pC += NuStrLen("spline") + 1;
                ((GameAI *)DAT_0064dc80)->GetAllSplinePaths(pC, (BIOSPLINE **)&processor->action_data3, 1);
            } else {
                // STRING: BIONICLE 0x5cc3f8
                pC = NuStrIStr(params[i], "jumpdelay");
                if (pC != NULL) {
                    pC += NuStrLen("jumpdelay") + 1;
                    fJumpDelayInit = fJumpDelay = AIParamToFloatEx(ai, &ai->processor, pC);
                } else {
                    // STRING: BIONICLE 0x5cc3ec
                    pC = NuStrIStr(params[i], "jumptime");
                    if (NULL != pC) {
                        pC += NuStrLen("jumptime") + 1;
                        fJumpTime = AIParamToFloatEx(ai, &ai->processor, pC);
                    } else {
                        // STRING: BIONICLE 0x5cc3e4
                        if (NuStrICmp(params[i], "topjump") == 0) {
                            iFlags |= 0x10;
                        } else {
                            // STRING: BIONICLE 0x5cc3dc
                            if (NuStrICmp(params[i], "topdrop") == 0) {
                                iFlags |= 0x20;
                            } else if (NuStrICmp(params[i], "jump") == 0) {
                                iFlags |= 1;
                            } else {
                                // STRING: BIONICLE 0x5cc3d4
                                if (NuStrICmp(params[i], "hold") == 0) {
                                    iFlags |= 2;
                                } else if (NuStrICmp(params[i], "start") == 0) {
                                    iFlags |= 4;
                                } else if (NuStrICmp(params[i], "end") == 0) {
                                    iFlags |= 8;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    if (NULL == SPLINE) {
        return 0;
    }
    fSplineSize = (float)SPLINE->NumPoints;
    VuVec vCurrentPos = cr->GetFootPos();
    if (fJumpDelay > 0.0f) {
        dt = fJumpDelay - dt;
        if (!(dt > 0.0f)) {
            dt = 0.0f;
        }
        fJumpDelay = dt;
    }
    if (iFlags & 4) {
        if (!init) {
            return 1;
        }
        FindBestSplinePoint(SPLINE, 1.0f, &vCurrentPos, 0);
        TERRCHAR(cr)->SetPos(vCurrentPos);
        return 1;
    }
    if (iFlags & 8) {
        if (!init) {
            return 1;
        }
        FindBestSplinePoint(SPLINE, fSplineSize, &vCurrentPos, 0);
#ifdef __clang__ /* cl binds the temporary to VuVec & (cmake/clang-compat.h) */
        TERRCHAR(cr)->SetPos(bh_lvalue(vCurrentPos + ScaleVec(1, &TERRCHAR(cr)->RadiusOffset)));
#else
        TERRCHAR(cr)->SetPos(vCurrentPos + ScaleVec(1, &TERRCHAR(cr)->RadiusOffset));
#endif
        return 1;
    }
    if (iFlags & 1) {
        if (init) {
            fSplinePos = FindBestSplineKVal3d(SPLINE, &vCurrentPos);
            if (!(iFlags & 2)) {
                fSplinePos = FloorF(fSplinePos + 0.9f);
                FindBestSplinePoint(SPLINE, fSplinePos, &TERRCHAR(cr)->Velocity, 0);
                *(PushVec *)&TERRCHAR(cr)->Velocity -= vCurrentPos;
                /* A ternary, not an if: the original keeps the reciprocal of t on the x87 stack
                 * for all three components (0x445415-0x445444: fdiv st(1), then fld st(0) for x and
                 * y and the last fmul for z). With `if (t == 0.0f) t = 1.0f;` MSVC stored it and
                 * reloaded a rounded copy for y and z. */
                t = fJumpTime - fJumpDelay == 0.0f ? 1.0f : fJumpTime - fJumpDelay;
                TERRCHAR(cr)->Velocity.x = 1.0f / t * TERRCHAR(cr)->Velocity.x;
                TERRCHAR(cr)->Velocity.y = 1.0f / t * TERRCHAR(cr)->Velocity.y - t * cr->AIGravityAccel * 0.5f;
                TERRCHAR(cr)->Velocity.z = 1.0f / t * TERRCHAR(cr)->Velocity.z;
                if (FloorF(fSplinePos + 0.5f) + 0.1f >= SPLINE->NumPoints) {
                    VuVec *pv = &TERRCHAR(cr)->Velocity;
                    pv->x = 0.0f;
                    pv->y = 0.0f;
                    pv->z = 0.0f;
                    pv->w = 1.0f;
                    AIScriptSetStateByName(processor, "GetInPosition");
                    return 1;
                }
            }
        }
        if (iFlags & 2) {
            // STRING: BIONICLE 0x5cc3a8
            cr->RequestSpecialAnim("lighthouse_idle", "attack", 0.5f, -1.0f);
        } else {
            // STRING: BIONICLE 0x5cc398
            cr->RequestSpecialAnim("lighthouse_jump", "attack", 0.5f, 5.0f);
        }
        if (!(iFlags & 2) && TERRCHAR(cr)->Velocity.y < -0.5f) {
            if (FloorF(fSplinePos + 0.5f) >= SPLINE->NumPoints) {
                // STRING: BIONICLE 0x5cc3b8
                AIScriptSetStateByName(processor, "GetInPosition");
            }
            return 1;
        }
        if (fJumpDelay != 0.0f) {
            return 0;
        }
        VuVec vTargetPos;
        FindBestSplinePoint(SPLINE, fSplinePos, &vTargetPos, 0);
        ai->movep = *(NUVEC *)&vTargetPos;
        return 0;
    }
    if (iFlags & 0x10) {
        if (init) {
            FindBestSplinePoint(SPLINE, 1.0f, &TERRCHAR(cr)->Velocity, 0);
            *(PushVec *)&TERRCHAR(cr)->Velocity -= vCurrentPos;
            t = fJumpTime - fJumpDelay;
            if (t == 0.0f) {
                t = 1.0f;
            }
            TERRCHAR(cr)->Velocity.x = 0.0f;
            TERRCHAR(cr)->Velocity.z = 0.0f;
            TERRCHAR(cr)->Velocity.y = TERRCHAR(cr)->Velocity.y / t - t * cr->AIGravityAccel * 0.5f;
        }
        cr->RequestSpecialAnim("lighthouse_jump", "attack", 0.5f, 5.0f);
        fSplinePos = FindBestSplineKVal3d(SPLINE, &vCurrentPos);
        if (fSplinePos >= 0.9f) {
            TERRCHAR(cr)->Velocity.x = 0.0f;
            TERRCHAR(cr)->Velocity.y = 0.0f;
            TERRCHAR(cr)->Velocity.z = 0.0f;
            TERRCHAR(cr)->Velocity.w = 1.0f;
        }
        return 0;
    }
    if (iFlags & 0x20) {
        VuVec vTargetPos;
        if (init) {
            FindBestSplinePoint(SPLINE, fSplineSize, &vTargetPos, 0);
#ifdef __clang__ /* cl binds the temporary to VuVec & (cmake/clang-compat.h) */
            TERRCHAR(cr)->SetPos(bh_lvalue(vTargetPos + ScaleVec(1, &TERRCHAR(cr)->RadiusOffset)));
#else
            TERRCHAR(cr)->SetPos(vTargetPos + ScaleVec(1, &TERRCHAR(cr)->RadiusOffset));
#endif
            TERRCHAR(cr)->Velocity.x = 0.0f;
            TERRCHAR(cr)->Velocity.y = 0.0f;
            TERRCHAR(cr)->Velocity.z = 0.0f;
            TERRCHAR(cr)->Velocity.w = 1.0f;
        }
        cr->RequestSpecialAnim("lighthouse_jump", "attack", 0.5f, 5.0f);
        FindBestSplinePoint(SPLINE, 0.0f, &vTargetPos, 0);
        if (vCurrentPos.y <= vTargetPos.y) {
            // STRING: BIONICLE 0x5cc38c
            cr->RequestSpecialAnim("topdropland", "attack", 0.5f, -1.0f);
            vCurrentPos.y = vTargetPos.y;
#ifdef __clang__ /* cl binds the temporary to VuVec & (cmake/clang-compat.h) */
            TERRCHAR(cr)->SetPos(bh_lvalue(vCurrentPos + ScaleVec(1, &TERRCHAR(cr)->RadiusOffset)));
#else
            TERRCHAR(cr)->SetPos(vCurrentPos + ScaleVec(1, &TERRCHAR(cr)->RadiusOffset));
#endif
            TERRCHAR(cr)->Velocity.x = 0.0f;
            TERRCHAR(cr)->Velocity.y = 0.0f;
            TERRCHAR(cr)->Velocity.z = 0.0f;
            TERRCHAR(cr)->Velocity.w = 1.0f;
            return 1;
        }
        return 0;
    }
    {
        VuVec vLeft;
        VuVec vRight;

        VuVec vPlayerPos = ((Creature *)((char *)DAT_00652cbc + 0x10))->GetFootPos();
        fSplinePos = FindBestSplineKVal3d(SPLINE, &vCurrentPos);
        FindBestSplinePoint(SPLINE, fSplinePos, &vCurrentPos, 0);
        DrawDebugSphere3(&vCurrentPos, 1.0f, 0xff, 0, 2, 2500.0f);
        FindBestSplinePoint(SPLINE, fSplinePos - 0.2f, &vLeft, 0);
        DrawDebugSphere3(&vLeft, 1.0f, 0xff, 0, 2, 2500.0f);
        FindBestSplinePoint(SPLINE, fSplinePos + 0.2f, &vRight, 0);
        DrawDebugSphere3(&vRight, 1.0f, 0xff, 0, 2, 2500.0f);
        fCurrentDistSq = VuVecDistSqr(&vPlayerPos, &vCurrentPos);
        fLeftDistSq = VuVecDistSqr(&vPlayerPos, &vLeft) - fCurrentDistSq;
        fRightDistSq = VuVecDistSqr(&vPlayerPos, &vRight) - fCurrentDistSq;
        cr->CPad.strafe = 0;
        if (fRightDistSq > fLeftDistSq && fRightDistSq > 0.010000001f) {
            AIMoveInstruction(ai, (NUVEC *)&vRight, 0.0f, NULL, 1, 0.0f);
            cr->CPad.strafe = 1;
        } else if (fLeftDistSq > fRightDistSq && fLeftDistSq > 0.010000001f) {
            AIMoveInstruction(ai, (NUVEC *)&vLeft, 0.0f, NULL, 1, 0.0f);
            cr->CPad.strafe = 1;
        }
    }
    ai->facepos = (NUVEC *)((char *)DAT_00652cbc + 0x4c);
    return 0;
}
#undef SPLINE

/* StrafeAttack's state (PC .bss 0x64dd08-0x64dd18). */
// GLOBAL: BIONICLE 0x64dd08
static int StrafeDir;
// GLOBAL: BIONICLE 0x64dd0c
static float StrafeTimer;
// GLOBAL: BIONICLE 0x64dd10
static float StrafeDuration;
// GLOBAL: BIONICLE 0x64dd14
static int StrafeAttackType;
// GLOBAL: BIONICLE 0x64dd18
static float StrafeFirePeriod;

// FUNCTION: BIONICLE 0x445a50
GAMEACT(StrafeAttack) {
    Creature *cr;
    int i;
    char *c;
    int fire;
    VuVec p0;
    VuVec p1;
    float d0;
    float d1;
    char buf[5];

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    BIOSPLINE *&spline = *(BIOSPLINE **)&processor->action_data3;
    if (init) {
        StrafeDir = 1;
        processor->action_data3 = NULL;
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "spline=");
            if (c != NULL) {
                ((GameAI *)DAT_0064dc80)->GetAllSplinePaths((c += 1 + NuStrLen("spline")), &spline, 1);
            } else {
                char *times = NuStrIStr(params[i], "duration=");
                if (times != NULL) {
                    StrafeDuration = AIParamToFloatEx(ai, &ai->processor, (times += 1 + NuStrLen("duration")));
                } else {
                    times = NuStrIStr(params[i], "spline=");
                    if (times != NULL) {
                        // STRING: BIONICLE 0x5cc434
                        AIParamToFloatEx(ai, &ai->processor, (times += 1 + NuStrLen("times")));
                    } else {
                        times = NuStrIStr(params[i], "attack=");
                        if (times != NULL) {
                            StrafeAttackType = (int)AIParamToFloatEx(ai, &ai->processor, (times += 1 + NuStrLen("attack")));
                        } else {
                            // STRING: BIONICLE 0x5cc428
                            c = NuStrIStr(params[i], "firePeriod=");
                            if (c != NULL) {
                                // STRING: BIONICLE 0x5cc41c
                                StrafeFirePeriod = AIParamToFloatEx(ai, &ai->processor, (c += 1 + NuStrLen("firePeriod")));
                            }
                        }
                    }
                }
            }
        }
        StrafeTimer = StrafeDuration;
    }
    fire = 0;
    if (StrafeTimer < StrafeFirePeriod && StrafeTimer > 0.0f) {
        fire = 1;
    }
    if (StrafeTimer <= 0.0f) {
        StrafeTimer = StrafeDuration;
    } else {
        StrafeTimer = StrafeTimer - FRAMETIME;
    }
    if (spline == NULL) {
        return 0;
    }
    VuVec pos = cr->GetFootPos();
    VuVec junk = ((Creature *)((char *)DAT_00652cbc + 0x10))->GetFootPos();
    processor->action_data4 = FindBestSplineKVal3d(spline, &pos);
    FindBestSplinePoint(spline, processor->action_data4, &pos, 0);
    DrawDebugSphere3(&pos, 1.0f, -1, 0, 2, 2500.0f);
    FindBestSplinePoint(spline, 0.0f, &p0, 0);
    FindBestSplinePoint(spline, (float)spline->NumPoints, &p1, 0);
    pos.VuVec::VuVec(cr->GetFootPos());
    d0 = VuVecDistSqr(&pos, &p0);
    d1 = VuVecDistSqr(&pos, &p1);
    if (StrafeDir == -1) {
        if (d0 < 2.0f) {
            StrafeDir = 1;
        }
    }
    if (StrafeDir == 1) {
        if (d1 < 2.0f) {
            StrafeDir = -1;
        }
    }
    cr->CPad.strafe = 0;
    if (StrafeTimer > StrafeFirePeriod && StrafeDir == 1) {
        AIMoveInstruction(ai, (NUVEC *)&p1, 0.0f, NULL, 1, 0.0f);
        cr->CPad.strafe = 1;
        DrawDebugSphere3(&p1, 1.0f, 0xff0000ff, 0, 2, 2500.0f);
    } else if (StrafeTimer > StrafeFirePeriod && StrafeDir == -1) {
        AIMoveInstruction(ai, (NUVEC *)&p0, 0.0f, NULL, 1, 0.0f);
        cr->CPad.strafe = 1;
        DrawDebugSphere3(&p0, 1.0f, 0xff0000ff, 0, 2, 2500.0f);
    }
    ai->facepos = (NUVEC *)((char *)DAT_00652cbc + 0x4c);
    sprintf(buf, "once");
    if (fire) {
        switch (StrafeAttackType) {
        case 0:
            cr->CPad.attacks = 1;
            break;
        case 1:
            cr->CPad.attacks = 2;
            return 0;
        case 2:
            cr->CPad.attacks = 4;
            return 0;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x445950
GAMEACT(RoodakaEngageOpponent) {
    Creature *cr;
    Creature *opponent;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    if (init) {
        processor->action_timer = 0.0f;
    }
    if (ai->opponent != NULL && ai->opponent->ai != NULL) {
        opponent = (Creature *)ai->opponent->objptr;
        if ((!ai->requires_los || theCreatureManager->GotLOS(cr, opponent) != 0) && opponent->ApiDead == 0) {
            ai->facepos = &opponent->ApiPos;
            processor->action_timer -= dt;
            if (processor->action_timer <= 0.0f) {
                if (TERRCHAR(cr)->CanWalkOnWalls) {
                    // STRING: BIONICLE 0x5cc40c
                    cr->RequestSpecialAnim("lighthouse_fire", "attack", 0.5f, -1.0f);
                    return 1;
                }
                // STRING: BIONICLE 0x5c8594
                cr->RequestSpecialAnim("shoot", "attack", 0.5f, -1.0f);
                return 1;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x445ee0
GAMEACT(StrafeAttack2) {
    int i;
    Creature *cr;
    char *c;
    VuVec lpos;
    VuVec delta;
    VuVec foot;
    VuVec cross;
    int right;
    float timeout;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        return 1;
    }
    int finished = 0;
    unsigned char &StrafeLeft = processor->action_data1;
    unsigned char &StrafeRight = processor->action_data2;
    AILOCATOR *&Locator = *(AILOCATOR **)&processor->action_data3;
    float &QuitTime = processor->action_data4;
    if (init) {
        Locator = NULL;
        StrafeLeft = 0xff;
        StrafeRight = 0xff;
        ai->goalrange = 0.25f;
        QuitTime = Game.LevelTime + 30.0f;
        for (i = 0; nparams > i; i++) {
            if (AIActionParseSpeedFn == NULL || !((int (*)(char *, unsigned char *))AIActionParseSpeedFn)(params[i], &ai->speed)) {
                c = NuStrIStr(params[i], "locator=");
                if (c != NULL) {
                    c += NuStrLen("locator=");
                    Locator = (AILOCATOR *)AIPathFindLocator(aisys, c);
                } else {
                    // STRING: BIONICLE 0x5cc44c
                    c = NuStrIStr(params[i], "strafeleft=");
                    if (c != NULL) {
                        c += NuStrLen("strafeleft=");
                        StrafeLeft = charbaseFindAnimStateByDef(cr->cdata->CharDef, c);
                    } else {
                        // STRING: BIONICLE 0x5cc43c
                        c = NuStrIStr(params[i], "straferight=");
                        if (c != NULL) {
                            c += NuStrLen("straferight=");
                            StrafeRight = charbaseFindAnimStateByDef(cr->cdata->CharDef, c);
                        } else {
                            c = NuStrIStr(params[i], "timeout");
                            if (c != NULL) {
                                timeout = AIParamToFloatEx(ai, processor, c + 8);
                                if (timeout > 0.0f) {
                                    QuitTime = Game.LevelTime + timeout;
                                } else {
                                    QuitTime = -1.0f;
                                }
                            } else {
                                ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                            }
                        }
                    }
                }
            }
        }
        if (Locator == NULL) {
            finished = 1;
        }
    }
    if (Locator == NULL) {
        return finished;
    }
    *(NUVEC *)&lpos = Locator->pos;
    foot.VuVec::VuVec(cr->GetFootPos());
    delta.x = lpos.x - foot.x;
    delta.y = lpos.y - foot.y;
    delta.z = lpos.z - foot.z;
    NuVecCross((NUVEC *)&cross, (NUVEC *)&delta, (NUVEC *)&TC_ROW(TERRCHAR(cr), 2));
    if (cross.y < 0.0f) {
        right = 0;
    } else {
        right = 1;
    }
    cr->CPad.strafe = 1;
    AIMoveInstruction(ai, &Locator->pos, 0.0f, &Locator->pathinfo, 1, ai->goalrange);
    if (NULL != ai->opponent) {
        ai->facepos = &ai->opponent->pos;
    }
    timeout = ai_moveradius + ai->goalrange;
    if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z < timeout * timeout) {
        finished = 1;
    }
    if (QuitTime > 0.0f && QuitTime < Game.LevelTime) {
        finished = 1;
    }
    if (right == 0) {
        if (StrafeLeft != 0xff) {
            cr->AnimQueue.PushState(StrafeLeft, 6, 0, 2.0f, 1);
        } else {
            cr->AnimQueue.PushAnim(cr->AnimSet, 6, 0, 2.0f, 1);
        }
    }
    if (right == 1) {
        if (StrafeRight != 0xff) {
            cr->AnimQueue.PushState(StrafeRight, 6, 0, 2.0f, 1);
        } else {
            cr->AnimQueue.PushAnim(cr->AnimSet, 6, 0, 2.0f, 1);
        }
    }
    return finished;
}

// FUNCTION: BIONICLE 0x446b00
GAMEACT(CnxController) {
    char *fromname;
    char *toname;
    char *objname;
    char *cutname;
    int checkvisible;
    char *c;
    int i;
    unsigned int on_flags;
    unsigned int off_flags;
    unsigned int *flags;
    int bothways;
    int fromframe;
    int toframe;
    int on;
    int on_open;
    int off_open;
    AIPATHCNXCONTROLLER *controller;
    char str[64];
    AIPATH *aipath;

    fromname = NULL;
    toname = NULL;
    objname = NULL;
    cutname = NULL;
    checkvisible = 0;
    on_flags = 0;
    off_flags = 0;
    bothways = 0;
    on_open = 0;
    off_open = 0;
    aipath = NULL;
    if (init) {
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc578
            c = NuStrIStr(params[i], "on_frames");
            if (c == NULL) {
                // STRING: BIONICLE 0x5cc570
                c = NuStrIStr(params[i], "from=");
                if (c != NULL) {
                    fromname = c + 5;
                } else {
                    // STRING: BIONICLE 0x5cc56c
                    c = NuStrIStr(params[i], "to=");
                    if (c != NULL) {
                        toname = c + 3;
                    } else {
                        c = NuStrIStr(params[i], "obj=");
                        if (c != NULL) {
                            objname = c + 4;
                        } else {
                            c = NuStrIStr(params[i], "message=");
                            if (c != NULL) {
                                objname = c + 8;
                            } else {
                                c = NuStrIStr(params[i], "cutscene=");
                                if (c != NULL) {
                                    cutname = c + 9;
                                } else {
                                    // STRING: BIONICLE 0x5cc540
                                    c = NuStrIStr(params[i], "pathname=");
                                    if (c != NULL) {
                                        aipath = AISysFindPath(aisys, c + 9);
                                    } else {
                                        // STRING: BIONICLE 0x5cc530
                                        if (NuStrIStr(params[i], "CheckVisible") != NULL) {
                                            checkvisible = 1;
                                        } else if (NuStrIStr(params[i], "bothways") != NULL) {
                                            bothways = 1;
                                        } else {
                                            // STRING: BIONICLE 0x5cc51c
                                            c = NuStrIStr(params[i], "on_flag");
                                            // STRING: BIONICLE 0x5cc510
                                            if (c != NULL || (c = NuStrIStr(params[i], "off_flag")) != NULL) {
                                                if (NuStrIStr(params[i], "on_flag") != NULL) {
                                                    on = 1;
                                                    flags = &on_flags;
                                                    c += 8;
                                                } else {
                                                    on = 0;
                                                    flags = &off_flags;
                                                    c += 9;
                                                }
                                                // STRING: BIONICLE 0x5cc500
                                                if (NuStrIStr(params[i], "OBSTACLE_OPEN") != NULL) {
                                                    if (on) {
                                                        on_open = 1;
                                                    } else {
                                                        off_open = 1;
                                                    }
                                                } else {
                                                    // STRING: BIONICLE 0x5cc4f0
                                                    if (NuStrIStr(params[i], "OBSTACLE_CLOSED") != NULL) {
                                                        if (on) {
                                                            on_open = 0;
                                                        } else {
                                                            off_open = 0;
                                                        }
                                                    } else {
                                                        // STRING: BIONICLE 0x5cc4cc
                                                        *flags |= NuStrICmp(c, "BLOCK") == 0 ? 0x80000000 : 0;
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        controller = AIPathCnxControllerCreate(((GameAI *)DAT_0064dc80)->aipathcnxcontrolsys, ((GameAI *)DAT_0064dc80)->aisys, aipath, fromname, toname, objname, cutname);
        if (controller != NULL) {
            controller->on_flags = on_flags;
            controller->off_flags = off_flags;
            controller->bothways = bothways;
            controller->checkvisible = checkvisible;
            controller->on_open = on_open;
            controller->off_open = off_open;
            for (i = 0; i < nparams; i++) {
                c = NuStrIStr(params[i], "on_frames");
                if (c != NULL) {
                    NuStrCpy(str, c + 10);
                    c = NuStrIStr(str, "to");
                    if (c != NULL) {
                        *c = 0;
                        c += 2;
                        // STRING: BIONICLE 0x5cc4e0
                        if (NuStrICmp(str, "lastframe-1") == 0) {
                            fromframe = -2;
                        } else {
                            // STRING: BIONICLE 0x5cc4d4
                            if (NuStrICmp(str, "lastframe") == 0) {
                                fromframe = -1;
                            } else {
                                fromframe = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, str);
                            }
                        }
                        if (NuStrICmp(c, "lastframe-1") == 0) {
                            toframe = -2;
                        } else if (NuStrICmp(c, "lastframe") == 0) {
                            toframe = -1;
                        } else {
                            toframe = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                        }
                        if (toframe >= fromframe || toframe == -1 || toframe == -2) {
                            AIPathCnxControllerSetOnRange(controller, fromframe, toframe);
                        }
                    }
                }
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x447650
GAMEACT(CreatureSet) {
    int mode;
    CreatureSet *pSet;
    AIMESSAGE *message;
    AIAREA *area;
    SHOOTABLE *shootable;
    PUZZLE *puzzle;
    CONTEXTMOVEDATA *context;
    int i;
    int set;
    int triggerset;
    int val;
    int maxalive;
    int maxrespawn;
    int on_empty;
    int respawnoffscreen;
    int portalcheck;
    int maxaliveadd;
    float respawnoffscreenrangexz;
    float fRange;
    char *c;

    if (init) {
        val = -1;
        on_empty = -1;
        mode = 0;
        CreatureSwitch state;
        message = NULL;
        area = NULL;
        shootable = NULL;
        puzzle = NULL;
        context = NULL;
        set = 0;
        triggerset = 0;
        maxalive = 0;
        maxrespawn = 0;
        respawnoffscreen = 0;
        portalcheck = 1;
        maxaliveadd = 0;
        respawnoffscreenrangexz = -1.0f;
        fRange = -1.0f;
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "set=");
            if (c != NULL) {
                c += NuStrLen("set=");
                set = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
            } else {
                // STRING: BIONICLE 0x5cc680
                c = NuStrIStr(params[i], "state=");
                if (c != NULL) {
                    c += NuStrLen("state=");
                    // STRING: BIONICLE 0x5cc674
                    if (NuStrIStr(params[i], "deactivate") != NULL) {
                        mode = 2;
                    } else {
                        // STRING: BIONICLE 0x5cc668
                        if (NuStrIStr(params[i], "activate") != NULL) {
                            mode = 1;
                        } else {
                            // STRING: BIONICLE 0x5cc660
                            if (NuStrIStr(params[i], "respawn") != NULL) {
                                mode = 3;
                            }
                        }
                    }
                } else {
                    // STRING: BIONICLE 0x5cc654
                    if (NuStrIStr(params[i], "on_empty") != NULL ||
                        // STRING: BIONICLE 0x5cc64c
                        NuStrIStr(params[i], "onempty") != NULL) {
                        c = NuStrRChr(params[i], '=');
                        if (c != NULL) {
                            on_empty = (int)(AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 1) + 0.5f);
                        } else {
                            on_empty = 1;
                        }
                    } else {
                        // STRING: BIONICLE 0x5cc638
                        if (NuStrICmp(params[i], "respawnoffscreen") == 0) {
                            respawnoffscreen = 1;
                        } else {
                            // STRING: BIONICLE 0x5cc620
                            c = NuStrIStr(params[i], "respawnoffscreenrangexz");
                            if (c != NULL) {
                                c += NuStrLen("respawnoffscreenrangexz") + 1;
                                respawnoffscreenrangexz = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                            } else {
                                // STRING: BIONICLE 0x5cc614
                                c = NuStrIStr(params[i], "maxalive=");
                                if (c != NULL) {
                                    c += NuStrLen("maxalive=");
                                    maxalive = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                                } else {
                                    // STRING: BIONICLE 0x5cc608
                                    c = NuStrIStr(params[i], "maxalive+=");
                                    if (c != NULL) {
                                        c += NuStrLen("maxalive+=");
                                        maxalive = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                                        maxaliveadd = 1;
                                    } else {
                                        // STRING: BIONICLE 0x5cc5fc
                                        c = NuStrIStr(params[i], "maxrespawn=");
                                        if (c != NULL) {
                                            c += NuStrLen("maxrespawn=");
                                            maxrespawn = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                                        } else {
                                            c = NuStrIStr(params[i], "range=");
                                            if (c != NULL) {
                                                c += NuStrLen("range=");
                                                fRange = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                                            } else {
                                                // STRING: BIONICLE 0x5cc5ec
                                                c = NuStrIStr(params[i], "portalcheck=");
                                                if (c != NULL) {
                                                    c += NuStrLen("portalcheck=");
                                                    portalcheck = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                                                } else {
                                                    c = NuStrIStr(params[i], "message=");
                                                    if (c != NULL) {
                                                        c += NuStrLen("message=");
                                                        message = CheckAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), c, NULL);
                                                    } else {
                                                        c = NuStrIStr(params[i], "obj=");
                                                        if (c != NULL) {
                                                            c += NuStrLen("obj=");
                                                            context = DAT_006517c0->FindContextMovementByName(c);
                                                            if (context == NULL) {
                                                                shootable = DAT_006517c0->FindShootableByName(c);
                                                                if (shootable == NULL) {
                                                                    puzzle = DAT_006517c0->FindPuzzleByName(c);
                                                                    if (puzzle == NULL) {
                                                                        area = AISysFindArea(aisys, c);
                                                                        if (area == NULL) {
                                                                            triggerset = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                                                                            if (triggerset < 1 || triggerset > 33) {
                                                                                triggerset = 0;
                                                                            }
                                                                        }
                                                                    }
                                                                }
                                                            }
                                                        } else {
                                                            // STRING: BIONICLE 0x5cc5e4
                                                            c = NuStrIStr(params[i], "val=");
                                                            if (c != NULL) {
                                                                c += NuStrLen("val=");
                                                                if (NuStrIStr(params[i], "deactivate") != NULL) {
                                                                    val = 2;
                                                                } else if (NuStrIStr(params[i], "activate") != NULL) {
                                                                    val = 1;
                                                                } else {
                                                                    val = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        if (set > 0 && set < 33 && (pSet = &theCreatureManager->m_CreatureSets[set]) != NULL) {
            if (maxalive > 0) {
                if (maxaliveadd == 0) {
                    pSet->MaxAlive = maxalive;
                } else {
                    pSet->MaxAlive += maxalive;
                }
            }
            if (maxrespawn > 0) {
                pSet->MaxRespawn = maxrespawn;
            }
            if (on_empty >= 0) {
                pSet->RespawnOnEmpty = on_empty != 0;
            }
            if (respawnoffscreen != 0) {
                pSet->bRespawnOffScreen = 1;
            }
            if (respawnoffscreenrangexz >= 0.0f) {
                pSet->fRespawnOffScreenRangeXZ = respawnoffscreenrangexz;
            }
            if (fRange > -1.0f) {
                pSet->fResumeRangeXZ = fRange;
            }
            pSet->PortalCheck = portalcheck;
            if (message != NULL) {
                state.Message = message;
                state.Shootable = NULL;
                state.Context = NULL;
                state.SetId = 0;
                state.Puzzle = NULL;
                state.Area = NULL;
                state.Val = val;
            } else if (area != NULL) {
                state.Message = NULL;
                state.Area = area;
                state.Shootable = NULL;
                state.Puzzle = NULL;
                state.Context = NULL;
                state.SetId = 0;
                state.Val = val;
            } else if (shootable != NULL) {
                state.Message = NULL;
                state.Shootable = shootable;
                state.Area = NULL;
                state.Puzzle = NULL;
                state.Context = NULL;
                state.SetId = 0;
                state.Val = val;
            } else if (puzzle != NULL) {
                state.Message = NULL;
                state.Puzzle = puzzle;
                state.Area = NULL;
                state.Shootable = NULL;
                state.Context = NULL;
                state.SetId = 0;
                state.Val = val;
            } else if (context != NULL) {
                state.Message = NULL;
                state.Context = (contextmovedata_s *)context;
                state.Area = NULL;
                state.Shootable = NULL;
                state.Puzzle = NULL;
                state.SetId = 0;
                state.Val = val;
            } else if (triggerset > 0) {
                state.Message = NULL;
                state.SetId = triggerset;
                state.Area = NULL;
                state.Shootable = NULL;
                state.Puzzle = NULL;
                state.Context = NULL;
                state.Val = val;
            } else {
                state.Message = NULL;
                state.Area = NULL;
                state.Shootable = NULL;
                state.Puzzle = NULL;
                state.Context = NULL;
                state.SetId = 0;
                state.Val = val;
            }
            switch (mode) {
            case 1:
                pSet->ActivationSwitch = state;
                break;
            case 2:
                pSet->DeactivationSwitch = state;
                break;
            case 3:
                pSet->RespawnSwitch = state;
                break;
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x43fa50
GAMEACT(CreateCreatures) {
    int i;
    int j;
    int min = -1;
    int max = -1;
    int ntypes;
    int grouped;
    int num_to_create;
    int set_on_surface;
    unsigned char types[10];
    unsigned char type;
    AILOCATOR *locator;
    AILOCATOR *locators[32] = {0};
    AiLocatorGroup *locator_group;
    int nlocators;
    char *c;
    char scriptname[64] = "default";
    int creature_set;
    AIGROUP *group;
    int nacross;
    float xspacing;
    float zspacing;
    NUVEC startpos;
    int roty;
    NUVEC offset = {0.0f, 0.0f, 0.0f};

    ntypes = 0;
    nlocators = 0;
    *(char *)&creature_set = 0;
    grouped = 1;
    num_to_create = 1;
    set_on_surface = 1;
    nacross = 2;
    xspacing = 0.8f;
    zspacing = 0.8f;
    if (!init) {
        return 1;
    }
    if (ai != NULL && ai->apiobj != NULL) {
        startpos = *(NUVEC *)&ai->apiobj->pos;
    }
    i = 0;
    if (0 < nparams) {
        do {
            c = NuStrIStr(params[i], "mingroupsize");
            if (c != NULL) {
                min = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 13);
            } else {
                c = NuStrIStr(params[i], "maxgroupsize");
                if (c != NULL) {
                    max = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 13);
                } else {
                    c = NuStrIStr(params[i], "groupsize");
                    if (c != NULL) {
                        num_to_create = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 10);
                    } else {
                        // STRING: BIONICLE 0x5cbf08
                        c = NuStrIStr(params[i], "locator_group=");
                        if (c != NULL) {
                            locator_group = ((GameAI *)DAT_0064dc80)->LocatorGroups->GetLocatorGroup(c + 14);
                            if (locator_group != NULL) {
                                for (j = 0; j < locator_group->nlocators; j++) {
                                    if (nlocators >= 32) {
                                        break;
                                    }
                                    if (locator_group->assigned[j] == NULL) {
                                        locators[nlocators] = locator_group->locators[j];
                                        nlocators++;
                                    }
                                }
                            }
                        } else {
                            c = NuStrIStr(params[i], "locator");
                            if (c != NULL) {
                                if (nlocators < 32) {
                                    locator = AIPathFindLocator(aisys, c + 8);
                                    if (locator != NULL) {
                                        locators[nlocators] = locator;
                                        nlocators++;
                                    }
                                }
                            } else {
                                c = NuStrIStr(params[i], "type");
                                if (c != NULL) {
                                    if (LevelCharacterTypeIDFn != NULL && LevelCharacterGlobalIDFn != NULL) {
                                        type = ((unsigned char (*)(char *))GlobalCharacterTypeIDFn)(c + 5);
                                        if (type != 0xff && ntypes < 10) {
                                            types[ntypes] = type;
                                            ntypes++;
                                        }
                                    }
                                } else {
                                    c = NuStrIStr(params[i], "script");
                                    if (c != NULL) {
                                        NuStrCpy(scriptname, c + 7);
                                    } else {
                                        // STRING: BIONICLE 0x5cbee4
                                        c = NuStrIStr(params[i], "xspacing");
                                        if (c != NULL) {
                                            xspacing = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 9);
                                        } else {
                                            // STRING: BIONICLE 0x5cbed8
                                            c = NuStrIStr(params[i], "zspacing");
                                            if (c != NULL) {
                                                zspacing = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 9);
                                            } else {
                                                // STRING: BIONICLE 0x5cbed0
                                                c = NuStrIStr(params[i], "xoffset");
                                                if (c != NULL) {
                                                    offset.x = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 8);
                                                } else {
                                                    // STRING: BIONICLE 0x5cbec8
                                                    c = NuStrIStr(params[i], "yoffset");
                                                    if (c != NULL) {
                                                        offset.y = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 8);
                                                    } else {
                                                        // STRING: BIONICLE 0x5cbec0
                                                        c = NuStrIStr(params[i], "zoffset");
                                                        if (c != NULL) {
                                                            offset.z = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 8);
                                                        } else {
                                                            // STRING: BIONICLE 0x5cbeb8
                                                            c = NuStrIStr(params[i], "nacross");
                                                            if (c != NULL) {
                                                                nacross = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 8);
                                                            } else {
                                                                // STRING: BIONICLE 0x5cbeac
                                                                if (NuStrICmp("not_grouped", params[i]) == 0) {
                                                                    grouped = 0;
                                                                } else {
                                                                    // STRING: BIONICLE 0x5cbe98
                                                                    if (NuStrICmp("dont_set_on_surface", params[i]) == 0) {
                                                                        set_on_surface = 0;
                                                                    } else {
                                                                        c = NuStrIStr(params[i], "set");
                                                                        if (c != NULL) {
                                                                            *(char *)&creature_set = (char)(int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 4);
                                                                        }
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            i++;
        } while (i < nparams);
        if (min >= 0) {
            if (min < max) {
                num_to_create = NuRand(NULL) % (max - min + 1) + min;
            } else if (max == min) {
                num_to_create = min;
            }
        }
        if (num_to_create == 0) {
            return 1;
        }
    }
    do {
        int valid_ix[32];
        int nvalid;
        int n;
        if (nlocators == 0) {
            return 1;
        }
        nvalid = 0;
        n = nlocators;
        if (n > 32) {
            n = 32;
        }
        for (i = 0; i < n; i++) {
            if (locators[i] != NULL) {
                valid_ix[nvalid] = i;
                nvalid++;
            }
        }
        if (nvalid == 0) {
            return 1;
        }
        j = NuRandInt() % (unsigned int)nvalid;
        locator = locators[j];
        locators[j] = NULL;
        if (locator == NULL) {
            return 1;
        }
        startpos = *(NUVEC *)&locator->pos;
        roty = locator->roty;
        if (offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f) {
            NuVecRotateY(&offset, &offset, roty);
            NuVecAdd(&startpos, &startpos, &offset);
        }
        if (ntypes != 0 && num_to_create > 0) {
            VuVec pos;
            Creature *cr;
            group = NULL;
            type = types[NuRand(NULL) % ntypes];
            n = num_to_create;
            if (grouped == 0) {
                n = 1;
            }
            num_to_create -= n;
            for (j = 0; j < n; j++) {
                if (j == 0 && n > 1) {
                    group = CreateAIGroup(aisys, nacross, xspacing, zspacing, CData.GetCData((int)type)->RUNSPEED);
                }
                pos.x = startpos.x;
                pos.y = startpos.y;
                pos.z = startpos.z;
                pos.w = 1.0f;
                cr = theCreatureManager->AddDynamicCreature(type, pos, roty, scriptname, &locator->pathinfo, group, set_on_surface, creature_set);
                if (cr != NULL) {
                    CREATURE_AI(cr)->locator = locator;
                }
            }
        }
    } while (num_to_create != 0);
    return 1;
}

/* Actions not decompiled yet: stubs in src/stubs/ (named Action_<script name>). */
extern "C" int Action_OverrideAnimation(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char **params, int nparams, int init, float dt);

/* The AI conditions registered with the interpreter (RegisterAIScriptConditions). */
// GLOBAL: BIONICLE 0x600a08
AICONDITIONDEF game_conditions[] = {
    {"Message", Condition_Message, Condition_MessageInit},
    // STRING: BIONICLE 0x5cbd3c
    {"BeenHit", Condition_BeenHit, NULL},
    // STRING: BIONICLE 0x5cbd28
    {"NumShotsRemaining", Condition_NumShotsRemaining, Condition_NumShotsRemainingInit},
    // STRING: BIONICLE 0x5cbd18
    {"NumShotsFired", Condition_NumShotsFired, NULL},
    // STRING: BIONICLE 0x5cbd00
    {"AutoTargetedByPlayer", Condition_AutoTargetedByPlayer, NULL},
    // STRING: BIONICLE 0x5cbcec
    {"TargetedByPlayer", Condition_TargetedByPlayer, NULL},
    // STRING: BIONICLE 0x5cbcdc
    {"ShotAtByPlayer", Condition_ShotAtByPlayer, NULL},
    // STRING: BIONICLE 0x5cbccc
    {"GotHiddenNode", Condition_GotHiddenNode, NULL},
    // STRING: BIONICLE 0x5cbcc0
    {"NearlyDead", Condition_NearlyDead, NULL},
    // STRING: BIONICLE 0x5cbcac
    {"SeekingVengeance", Condition_SeekingVengeance, NULL},
    // STRING: BIONICLE 0x5cbc9c
    {"NumAttackers", Condition_NumAttackers, NULL},
    // STRING: BIONICLE 0x5cbc88
    {"PercentageHealth", Condition_PercentageHealth, NULL},
    // STRING: BIONICLE 0x5cbc74
    {"IsCutsceneFinished", Condition_IsCutSceneFinished, Condition_IsCutSceneFinishedInit},
    // STRING: BIONICLE 0x5cbc60
    {"IsCutScenePlaying", Condition_IsCutScenePlaying, Condition_IsCutSceneFinishedInit},
    // STRING: BIONICLE 0x5cbc50
    {"InContextMove", Condition_InContextMove, Condition_InContextMoveInit},
    // STRING: BIONICLE 0x5cbc3c
    {"PlayerIsOpponent", Condition_PlayerIsOpponent, NULL},
    // STRING: BIONICLE 0x5cbc24
    {"MovingBeyondOpponent", Condition_MovingBeyondOpponent, NULL},
    // STRING: BIONICLE 0x5cbc10
    {"DidContactDamage", Condition_DidContactDamage, NULL},
    // STRING: BIONICLE 0x5cbc00
    {"YawToOpponent", Condition_YawToOpponent, NULL},
    // STRING: BIONICLE 0x5cbbf0
    {"CanReachPlayer", Condition_CanReachPlayer, NULL},
    // STRING: BIONICLE 0x5cbbe0
    {"CanGetToPlayer", Condition_CanReachPlayer, NULL},
    // STRING: BIONICLE 0x5cbbd4
    {"IsSetAlive", Condition_IsSetAlive, Condition_IsSetAliveInit},
    // STRING: BIONICLE 0x5cbbc8
    {"IsSetEmpty", Condition_IsSetEmpty, Condition_IsSetAliveInit},
    // STRING: BIONICLE 0x5cbbbc
    {"IsSetFull", Condition_IsSetFull, Condition_IsSetAliveInit},
    // STRING: BIONICLE 0x5cbbac
    {"NumInSetAlive", Condition_NumInSetAlive, Condition_IsSetAliveInit},
    // STRING: BIONICLE 0x5cbb9c
    {"NumInSetActive", Condition_NumInSetActive, Condition_IsSetAliveInit},
    // STRING: BIONICLE 0x5cbb88
    {"NumInSetRespawned", Condition_NumInSetRespawned, Condition_IsSetAliveInit},
    // STRING: BIONICLE 0x5cbb78
    {"CanSetRespawn", Condition_CanSetRespawn, Condition_IsSetAliveInit},
    // STRING: BIONICLE 0x5cbb68
    {"OpponentRangeXZ", Condition_OpponentRangeXZ, NULL},
    // STRING: BIONICLE 0x5cbb58
    {"OpponentRangeY", Condition_OpponentRangeY, NULL},
    // STRING: BIONICLE 0x5cbb4c
    {"GotLocator", Condition_GotLocator, NULL},
    // STRING: BIONICLE 0x5cbb3c
    {"PlayerRangeY", Condition_PlayerRangeY, NULL},
    // STRING: BIONICLE 0x5cbb2c
    {"CanSeeOpponent", Condition_CanSeeOpponent, NULL},
    // STRING: BIONICLE 0x5cbb14
    {"OpponentIsConstracted", Condition_OpponentIsConstracted, NULL},
    // STRING: BIONICLE 0x5cbb08
    {"GotSpline", Condition_GotSpline, NULL},
    // STRING: BIONICLE 0x5cbaf8
    {"CSLocatorDist", Condition_CSLocatorDist, Condition_CSLocatorDistInit},
    // STRING: BIONICLE 0x5cbaec
    {"NumInArea", Condition_NumInArea, Condition_TriggerAreaInit},
    // STRING: BIONICLE 0x5cbadc
    {"PlayerCanGoGold", Condition_PlayerCanGoGold, NULL},
    // STRING: BIONICLE 0x5cbacc
    {"PlayerIsGold", Condition_PlayerIsGold, NULL},
    // STRING: BIONICLE 0x5cbab8
    {"PlayerToShootable", Condition_PlayerToShootable, NULL},
    // STRING: BIONICLE 0x5cbaa8
    {"CreatureExists", Condition_CreatureExists, NULL},
    // STRING: BIONICLE 0x5cba94
    {"ShootableTriggered", Condition_ShootableTriggered, NULL},
    // STRING: BIONICLE 0x5cba7c
    {"NumHitTargetsDestroyed", Condition_NumHitTargetsDestroyed, NULL},
    // STRING: BIONICLE 0x5cba6c
    {"HitTargetHealth", Condition_HitTargetHealth, NULL},
    // STRING: BIONICLE 0x5cba60
    {"IsMinHealth", Condition_IsMinHealth, NULL},
    // STRING: BIONICLE 0x5cba50
    {"PercentComplete", Condition_PercentComplete, NULL},
    // STRING: BIONICLE 0x5cba40
    {"EverPlayedOutro", Condition_EverPlayedOutro, NULL},
    {NULL, NULL, NULL},
};

/* The AI actions registered with the interpreter (RegisterAIScriptActions). */
// GLOBAL: BIONICLE 0x600c48
AIACTIONDEF game_actions[] = {
    // STRING: BIONICLE 0x5cba34
    {"SetMessage", Action_SetMessage},
    // STRING: BIONICLE 0x5cba24
    {"EngageOpponent", Action_EngageOpponent},
    // STRING: BIONICLE 0x5cba14
    {"EngageShootable", Action_EngageShootable},
    // STRING: BIONICLE 0x5cba04
    {"ChargeAttack", Action_ChargeAttack},
    // STRING: BIONICLE 0x5cb9f8
    {"JumpAttack", Action_JumpAttack},
    // STRING: BIONICLE 0x5cb9e8
    {"JumpToGoalPos", Action_JumpToGoalPos},
    // STRING: BIONICLE 0x5cb9d8
    {"CreateCreatures", Action_CreateCreatures},
    // STRING: BIONICLE 0x5cb9c8
    {"PlayCutscene", Action_PlayCutscene},
    // STRING: BIONICLE 0x5cb9c0
    {"PlaySfx", Action_PlaySfx},
    // STRING: BIONICLE 0x5cb9b4
    {"PlayMusic", Action_PlayMusic},
    // STRING: BIONICLE 0x5cb9a4
    {"TriggerDebris", Action_TriggerDebris},
    // STRING: BIONICLE 0x5cb998
    {"CameraShake", Action_CameraShake},
    // STRING: BIONICLE 0x5cb98c
    {"Shockwave", Action_Shockwave},
    // STRING: BIONICLE 0x5cb978
    {"RequestPirCutScene", Action_RequestPirCutScene},
    // STRING: BIONICLE 0x5cb968
    {"ClearLastHitBy", Action_ClearLastHitBy},
    // STRING: BIONICLE 0x5cb958
    {"ClearShotsFired", Action_ClearShotsFired},
    // STRING: BIONICLE 0x5cb944
    {"VisorakAttackShort", Action_VisorakAttackShort},
    // STRING: BIONICLE 0x5cb930
    {"VisorakAttackLong", Action_VisorakAttackLong},
    // STRING: BIONICLE 0x5cb920
    {"VisorakWebGlide", Action_VisorakWebGlide},
    // STRING: BIONICLE 0x5cb1dc
    {"BohrokLaunch", Action_BohrokLaunch},
    // STRING: BIONICLE 0x5cb1cc
    {"VisorakLaunch", Action_VisorakLaunch},
    // STRING: BIONICLE 0x5cb90c
    {"StaticSniperAttack", Action_StaticSniperAttack},
    // STRING: BIONICLE 0x5cb900
    {"RequestAnim", Action_RequestAnim},
    // STRING: BIONICLE 0x5cb8f4
    {"SetGravity", Action_SetGravity},
    // STRING: BIONICLE 0x5cb8e8
    {"SetVelocity", Action_SetVelocity},
    // STRING: BIONICLE 0x5cb8d8
    {"CapFallSpeed", Action_CapFallSpeed},
    // STRING: BIONICLE 0x5cb8c8
    {"RequiresHeight", Action_RequiresHeight},
    // STRING: BIONICLE 0x5cb8b8
    {"CanWalkOnWalls", Action_CanWalkOnWalls},
    // STRING: BIONICLE 0x5cb8a4
    {"RequiresHiddenNode", Action_RequiresHiddenNode},
    // STRING: BIONICLE 0x5cb894
    {"HideFromPlayer", Action_HideFromPlayer},
    // STRING: BIONICLE 0x5cb884
    {"SetCruiseHeight", Action_SetCruiseHeight},
    // STRING: BIONICLE 0x5cb874
    {"SetMovementMode", Action_SetMovementMode},
    // STRING: BIONICLE 0x5cb864
    {"SetAttackStatus", Action_SetAttackStatus},
    // STRING: BIONICLE 0x5cb850
    {"BohrokFlyingAttack", Action_BohrokFlyingAttack},
    // STRING: BIONICLE 0x5cb840
    {"SetInvulnerable", Action_SetInvulnerable},
    // STRING: BIONICLE 0x5cb830
    {"SetTargetable", Action_SetTargetable},
    // STRING: BIONICLE 0x5cb824
    {"SetLockable", Action_SetLockable},
    // STRING: BIONICLE 0x5cb818
    {"SetPushable", Action_SetPushable},
    // STRING: BIONICLE 0x5cb80c
    {"SetUndead", Action_SetUndead},
    // STRING: BIONICLE 0x5cb7fc
    {"AddLocatorGroup", Action_AddLocatorGroup},
    // STRING: BIONICLE 0x5cb7ec
    {"ReleaseLocator", Action_ReleaseLocator},
    // STRING: BIONICLE 0x5cb7d8
    {"GetLocatorFromGroup", Action_GetLocatorFromGroup},
    // STRING: BIONICLE 0x5cb7cc
    {"SetLocator", Action_SetLocator},
    // STRING: BIONICLE 0x5cb7bc
    {"MoveToLocator", Action_MoveToLocator},
    // STRING: BIONICLE 0x5cb7b0
    {"GetSpline", Action_GetSpline},
    // STRING: BIONICLE 0x5cb7a4
    {"ClearSpline", Action_ClearSpline},
    // STRING: BIONICLE 0x5cb794
    {"CanUseSpline", Action_CanUseSpline},
    // STRING: BIONICLE 0x5cb784
    {"FollowSpline", Action_FollowSpline},
    // STRING: BIONICLE 0x5cb774
    {"GoToLevelPath", Action_GoToLevelPath},
    // STRING: BIONICLE 0x5cb76c
    {"SetPath", Action_SetPath},
    // STRING: BIONICLE 0x5cb758
    {"NidhikiFlyingAttack", Action_NidhikiFlyingAttack},
    // STRING: BIONICLE 0x5cb740
    {"NidhikiGroundedState", Action_NidhikiGroundedState},
    // STRING: BIONICLE 0x5cb724
    {"VisorakSpawnRandomNormal", Action_VisorakSpawnRandomNormal},
    // STRING: BIONICLE 0x5cb708
    {"VisorakSpawnPlayerNormal", Action_VisorakSpawnPlayerNormal},
    // STRING: BIONICLE 0x5cb6f8
    {"VisorakWallMove", Action_VisorakWallMove},
    // STRING: BIONICLE 0x5cb6e0
    {"CreateSplineCreatures", Action_CreateSplineCreatures},
    // STRING: BIONICLE 0x5cb6d0
    {"FollowSpline3d", Action_FollowSpline3d},
    // STRING: BIONICLE 0x5c91b4
    {"RoodakaMove", Action_RoodakaMove},
    // STRING: BIONICLE 0x5cb6b8
    {"RoodakaEngageOpponent", Action_RoodakaEngageOpponent},
    // STRING: BIONICLE 0x5cb6a8
    {"StrafeAttack", Action_StrafeAttack},
    // STRING: BIONICLE 0x5cb698
    {"StrafeAttack2", Action_StrafeAttack2},
    // STRING: BIONICLE 0x5cb68c
    {"SidorakHide", Action_SidorakHide},
    // STRING: BIONICLE 0x5cb684
    {"Defend", Action_Defend},
    // STRING: BIONICLE 0x5cb67c
    {"Dodge", Action_Dodge},
    // STRING: BIONICLE 0x5cb670
    {"DestroySelf", Action_DestroySelf},
    // STRING: BIONICLE 0x5cb664
    {"DamageSelf", Action_DamageSelf},
    // STRING: BIONICLE 0x5cb65c
    {"Print", Action_OverrideAnimation},
    // STRING: BIONICLE 0x5cb64c
    {"ClampTurnSpeed", Action_ClampTurnSpeed},
    // STRING: BIONICLE 0x5cb638
    {"MoveToRandomNode", Action_MoveToRandomNode},
    // STRING: BIONICLE 0x5cb62c
    {"SpinAround", Action_SpinAround},
    // STRING: BIONICLE 0x5cb61c
    {"CnxController", Action_CnxController},
    // STRING: BIONICLE 0x5cb608
    {"CutsceneController", Action_CutsceneController},
    // STRING: BIONICLE 0x5cb600
    {"Wait", Action_Wait},
    // STRING: BIONICLE 0x5cb5f8
    {"AnimSet", Action_AnimSet},
    // STRING: BIONICLE 0x5cb5ec
    {"CreatureSet", Action_CreatureSet},
    // STRING: BIONICLE 0x5cb5dc
    {"MsgController", Action_MsgController},
    // STRING: BIONICLE 0x5cb5d0
    {"PlayDead", Action_PlayDead},
    // STRING: BIONICLE 0x5cb5c0
    {"FaceDirection", Action_FaceDirection},
    // STRING: BIONICLE 0x5cb5b4
    {"FixCritter", Action_FixCritter},
    // STRING: BIONICLE 0x5cb5a8
    {"SetHealth", Action_SetHealth},
    // STRING: BIONICLE 0x5cb598
    {"SetMinHealth", Action_SetMinHealth},
    // STRING: BIONICLE 0x5cb58c
    {"SetEvent", Action_SetEvent},
    // STRING: BIONICLE 0x5cb578
    {"OverrideRunSpeed", Action_OverrideRunSpeed},
    // STRING: BIONICLE 0x5cb564
    {"SetOnHitFrequency", Action_SetOnHitFrequency},
    // STRING: BIONICLE 0x5cb550
    {"SetVulnerability", Action_SetVulnerability},
    // STRING: BIONICLE 0x5cb53c
    {"GetBoomerangTarget", Action_GetBoomerangTarget},
    // STRING: BIONICLE 0x5cb528
    {"SetCreatureState", Action_SetCreatureState},
    // STRING: BIONICLE 0x5cb51c
    {"ResetPuzzle", Action_ResetPuzzle},
    // STRING: BIONICLE 0x5cb508
    {"ForcePlayerOpponent", Action_ForcePlayerOpponent},
    // STRING: BIONICLE 0x5cb4f4
    {"SetPickupLocator", Action_SetPickupLocator},
    // STRING: BIONICLE 0x5cb4e0
    {"DestroyShootable", Action_DestroyShootable},
    // STRING: BIONICLE 0x5cb4d4
    {"AttachTo", Action_AttachTo},
    // STRING: BIONICLE 0x5cb4c4
    {"WaitForMessage", Action_WaitForMessage},
    // STRING: BIONICLE 0x5cb4b4
    {"DamageCreature", Action_DamageCreature},
    // STRING: BIONICLE 0x5cb4a8
    {"SetPosition", Action_SetPosition},
    // STRING: BIONICLE 0x5cb498
    {"ResetHitTarget", Action_ResetHitTarget},
    // STRING: BIONICLE 0x5cb484
    {"SetHitTargetHealth", Action_SetHitTargetHealth},
    // STRING: BIONICLE 0x5cb478
    {"SetGlass", Action_SetGlass},
    // STRING: BIONICLE 0x5cb464
    {"ForceLookAtOpponent", Action_ForceLookAtOpponent},
    // STRING: BIONICLE 0x5cb454
    {"OverrideAnim", Action_OverrideAnim},
    // STRING: BIONICLE 0x5cb444
    {"RestoreAnims", Action_RestoreAnims},
    // STRING: BIONICLE 0x5cb430
    {"SetHitTargetEnabled", Action_SetHitTargetEnabled},
    // STRING: BIONICLE 0x5cb41c
    {"ResetToCheckpoint", Action_ResetToCheckpoint},
    // STRING: BIONICLE 0x5cb400
    {"RenameShootableIfTriggered", Action_RenameShootableIfTriggered},
    // STRING: BIONICLE 0x5cb3f0
    {"ResetCutscene", Action_ResetCutscene},
    // STRING: BIONICLE 0x5cb3e0
    {"PrintToScreen", Action_PrintToScreen},
    // STRING: BIONICLE 0x5cb3c8
    {"SetForceShieldInvisible", Action_SetForceShieldInvisible},
    // STRING: BIONICLE 0x5cb3b8
    {"CreateVisual", Action_CreateVisual},
    // STRING: BIONICLE 0x5cb3a4
    {"SetShootableActive", Action_SetShootableActive},
    // STRING: BIONICLE 0x5cb398
    {"ProcessBoss", Action_ProcessBoss},
    // STRING: BIONICLE 0x5cb388
    {"SetBossCreature", Action_SetBossCreature},
    // STRING: BIONICLE 0x5cb37c
    {"SetBossHits", Action_SetBossHits},
    // STRING: BIONICLE 0x5cb374
    {"BossHit", Action_BossHit},
    // STRING: BIONICLE 0x5cb364
    {"SpecialObject", Action_SpecialObject},
    // STRING: BIONICLE 0x5cb354
    {"SetCollision", Action_SetCollision},
    // STRING: BIONICLE 0x5cb344
    {"SetRadarBlip", Action_SetRadarBlip},
    // STRING: BIONICLE 0x5cb330
    {"AllowLockedRotation", Action_AllowLockedRotation},
    // STRING: BIONICLE 0x5cb31c
    {"SetTurnWithoutAnim", Action_SetTurnWithoutAnim},
    // STRING: BIONICLE 0x5cb308
    {"SetColliderEnabled", Action_SetColliderEnabled},
    // STRING: BIONICLE 0x5cb2f4
    {"SetHaloOnHitTargets", Action_SetHaloOnHitTargets},
    // STRING: BIONICLE 0x5cb2e4
    {"SetPlayerToa", Action_SetPlayerToa},
    // STRING: BIONICLE 0x5cb2c8
    {"SetContextMovementEnabled", Action_SetContextMovementEnabled},
    // STRING: BIONICLE 0x5cb2b4
    {"PlayerFaceCreature", Action_PlayerFaceCreature},
    // STRING: BIONICLE 0x5cb2a0
    {"SetIgnoreHitAnim", Action_SetIgnoreHitAnim},
    // STRING: BIONICLE 0x5cb28c
    {"SetRadarFriendly", Action_SetRadarFriendly},
    // STRING: BIONICLE 0x5cb278
    {"CalculateDifficulty", Action_CalculateDifficulty},
    // STRING: BIONICLE 0x5cb26c
    {"SetVezon", Action_SetVezon},
    {NULL, NULL},
};
