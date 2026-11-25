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
#undef AIMESSAGE
#undef AIAREA

#include <stddef.h>
#include <string.h>

/* Placeholder globals of other game files. */
extern char *DAT_0064dc80;
extern FPSPlayer *DAT_00652cbc;
extern LevelManager *DAT_006517c0;
extern float DAT_0064ebb4;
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

typedef char OffsetCheck1[offsetof(LevelManager, NumContextMove) == 0x92c ? 1 : -1];
typedef char OffsetCheck2[offsetof(LevelManager, CurrentContextMoveArea) == 0x934 ? 1 : -1];
typedef char OffsetCheck3[offsetof(FPSPlayer, UseTargetId) == 0x1414 ? 1 : -1];
typedef char OffsetCheck5[offsetof(AISYS, nlocators) == 0x20 ? 1 : -1];
typedef char OffsetCheck6[offsetof(Creature, ai_locator) == 0x1dc ? 1 : -1];
typedef char OffsetCheck4[offsetof(AIPACKET, apiobj) == 0xb0 ? 1 : -1];

/* VuVec::Magnitude, inlined (SSE inline assembly on PC). */
__inline float VuVecLength(VuVec *v) {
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
}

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
    return (void *)NuAToI(arg);
}

// FUNCTION: BIONICLE 0x43cc50
static float Condition_NumShotsRemaining(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr = AI_CREATURE(ai);
    int attack = (int)varg;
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
        if (DAT_00652cbc->UseTargetId == (int)AI_CREATURE(ai)->Target) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cd10
static float Condition_TargetedByPlayer(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && DAT_00652cbc != NULL) {
        if (DAT_00652cbc->CurrentTargetId == (int)AI_CREATURE(ai)->Target) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cd50
static float Condition_ShotAtByPlayer(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && DAT_00652cbc != NULL) {
        if (DAT_00652cbc->UseTargetId == (int)AI_CREATURE(ai)->Target && DAT_00652cbc->Attack != 0) {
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
    if (((instNUGCUTSCENE *)varg)->is_playing) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43cf40
static void *Condition_InContextMoveInit(AISYS *aisys, char *arg) {
    int i;
    CONTEXTMOVEDATA *cm;

    if (DAT_006517c0 != NULL && DAT_006517c0->NumContextMove != 0 && arg != NULL) {
        cm = DAT_006517c0->ContextMoveData;
        for (i = 0; i < DAT_006517c0->NumContextMove; i++) {
            if (NuStrICmp(DAT_006517c0->ContextMoveData[i].Name, arg) == 0) {
                return cm;
            }
            cm++;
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
    Creature *cr;
    VuVec dp;
    VuVec dir;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && cr->Opponent != NULL) {
        NuVecSub((NUVEC *)&dp, (NUVEC *)((char *)cr->Opponent + 0x3c), &ai->apiobj->pos);
        dir = -*(VuVec *)((char *)cr + 0x6c0);
        if (dp.Dot(dir) < 0.0f) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d0c0
static float Condition_DidContactDamage(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL) {
        if (AI_CREATURE(ai)->ContactDamageTime + 1.0f > DAT_0064ebb4) {
            return 1.0f;
        }
        return 0.0f;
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
        d.x = shootable->Mtx.m[3][0] - DAT_00652cbc->Pos.x;
        d.y = shootable->Mtx.m[3][1] - DAT_00652cbc->Pos.y;
        d.z = shootable->Mtx.m[3][2] - DAT_00652cbc->Pos.z;
        pd = &d;
        return VuVecLength(pd);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x43d2a0
static float Condition_CreatureExists(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;

    if (arg != NULL && (cr = theCreatureManager->FindNamedCreature(arg)) != NULL && (float)cr->Health > 0.0f) {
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
    AIPATHINFO pathinfo;
    AIPACKET *pai;

    if (ai != NULL && ai->apiobj != NULL && aisys != NULL && aisys->player != NULL && (pai = aisys->player->ai) != NULL) {
        pathinfo = ai->pathinfo;
        if (pai->pathinfo.path == NULL || pathinfo.path == NULL || pathinfo.path != pai->pathinfo.path) {
            memset(&pathinfo, 0, sizeof(pathinfo));
            pathinfo.path = pai->pathinfo.path;
            AISysGetPathPos(aisys, &ai->apiobj->pos, &pathinfo, pai->pathinfo.path, 256);
            if (!pathinfo.onpath) {
                return 0.0f;
            }
        }
        if (pathinfo.cnx->ix[0] == pai->pathinfo.cnx->ix[0] ||
            pathinfo.path->routes[pathinfo.cnx->ix[0]][pai->pathinfo.cnx->ix[0]] != 0xff) {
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
        if (cr->Opponent != NULL && theCreatureManager->GotLOS(cr, cr->Opponent)) {
            return 1.0f;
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
        return (void *)set;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x43d6a0
static float Condition_IsSetAlive(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    int set = (int)AIParamToFloatEx(ai, processor, arg);
    int state;

    if (set > 0 && set < 33 && (state = theCreatureManager->m_CreatureSets[set].State) == 1) {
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

    if (ai != NULL && ai->apiobj != NULL && aisys != NULL && aisys->player != NULL) {
        dy = aisys->player->pos.y - ai->apiobj->pos.y;
        *(int *)&dy &= 0x7fffffff;
        return dy;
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
    VuVec Pos;
    VuVec Pos2;

    if (ctrl != NULL && ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && ctrl->AIQueryLocIx != -1) {
        Pos = VuVec(&ctrl->AIQueryMtx.m[3][0]);
        Pos2 = VuVec(&cr->ApiPos.x);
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
    TheProfile.LevelCompletePendingState = DAT_00652cbc->Func_4947d0(Game.LevelsAvailable->CurrentLevelSlot);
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
                SfxId = GetSfxId(c + NuStrLen("name") + 1);
                processor->action_data4 = (float)SfxId;
            } else {
                // STRING: BIONICLE 0x5cbf50
                c = NuStrIStr(params[i], "duration=");
                if (c != NULL) {
                    processor->action_data5 = AIParamToFloatEx(ai, &ai->processor, c + NuStrLen("duration") + 1);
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
    int id = init;
    int i;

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
    char *c;
    int i;

    if (theSoundManager != NULL) {
        if (init) {
            processor->action_data4 = -1.0f;
            for (i = 0; i < nparams; i++) {
                c = NuStrIStr(params[i], "name");
                if (c != NULL) {
                    processor->action_data4 = (float)theSoundManager->FindStreamByName(c + NuStrLen("name") + 1);
                }
            }
        }
        theSoundManager->SetMusicOverride((short)(int)processor->action_data4);
    }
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
        cr->JumpTime = DAT_0064ebb4 + 0.5f;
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
            tc = (TerrainCharacter *)cr->TerrCharMem;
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

    if (ai != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init) {
            if (nparams == 1) {
                cr->CruisingHeight = AIParamToFloatEx(ai, &ai->processor, params[0]);
            } else {
                cr->CruisingHeight = 0.0f;
            }
            cr->Flying = 1;
            cr->MovementMode = 4;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442130
GAMEACT(SetMovementMode) {
    Creature *cr;

    if (ai != NULL && (cr = AI_CREATURE(ai)) != NULL && init) {
        cr->MovementMode = 0;
        if (nparams == 1) {
            if (NuStrICmp(params[0], "alwayswalk") == 0) {
                cr->MovementMode = 1;
            } else if (NuStrICmp(params[0], "alwaysrun") == 0) {
                cr->MovementMode = 2;
            } else if (NuStrICmp(params[0], "nomove") == 0) {
                cr->MovementMode = 5;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4421f0
GAMEACT(SetAttackStatus) {
    Creature *obj;
    Creature *opponent;
    unsigned int WantAmAttacking;

    if (ai != NULL && (obj = AI_CREATURE(ai)) != NULL && init && ai->opponent != NULL && ai->opponent->objptr != NULL &&
        ((Creature *)ai->opponent->objptr)->m_IsPlayer != 0) {
        WantAmAttacking = 0;
        if (nparams == 1) {
            if (NuStrICmp(params[0], "true") == 0) {
                WantAmAttacking = 1;
            }
        }
        if (obj->HasSetAttackMode != WantAmAttacking) {
            theCreatureManager->SetAttackStatus(obj, WantAmAttacking);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4429c0
GAMEACT(SetInvulnerable) {
    char *pC;
    Creature *cr;
    float invul;
    int i;

    if (ai != NULL) {
        invul = 1.0f;
        if (ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
            cr = (Creature *)ai;
        }
        if (init && nparams > 0) {
            for (i = 0; i < nparams; i++) {
                pC = NuStrIStr(params[i], "time=");
                if (pC == NULL) {
                    pC = NuStrIStr(params[i], "creature=");
                    if (pC == NULL) {
                        invul = AIParamToFloatEx(ai, processor, params[i]);
                    } else {
                        cr = theCreatureManager->FindNamedCreature(pC + NuStrLen("creature="));
                    }
                } else if (cr != NULL) {
                    cr->InvulnerableTime = AIParamToFloatEx(ai, processor, pC + NuStrLen("time="));
                    cr->InvulnerableTime = cr->InvulnerableTime + DAT_0064ebb4;
                }
            }
        }
        if (cr != NULL) {
            if (invul == 0.0f) {
                cr->Invulnerable = 0;
                return 1;
            }
            cr->Invulnerable = 1;
        }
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
                    return 1;
                }
            }
            cr->Targetable = 1;
        }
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
                return 1;
            }
            ((TargetInfo *)cr->Target)->Lockable = 1;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442c00
GAMEACT(SetPushable) {
    Creature *cr;
    int i;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init) {
            cr->Pushable = 1;
            for (i = 0; i < nparams; i++) {
                if (NuStrICmp(params[i], "false") == 0) {
                    cr->Pushable = 0;
                }
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x442c80
GAMEACT(SetUndead) {
    Creature *cr;
    int i;

    if (ai != NULL && ai->apiobj != NULL) {
        cr = AI_CREATURE(ai);
        if (cr != NULL && init) {
            cr->UnDead = 1;
            for (i = 0; i < nparams; i++) {
                if (NuStrICmp(params[i], "false") == 0) {
                    cr->UnDead = 0;
                }
            }
        }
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
        }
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
                Damage = (int)AIParamToFloatEx(ai, &ai->processor, params[i]);
            }
            cr->GenericDamage(Damage, 0, NULL, NULL, 0);
        }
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

    if (ai != NULL && ai->apiobj != NULL && (pObj = AI_CREATURE(ai)) != NULL) {
        iVal = pObj->MaxHealth;
        if (init) {
            for (i = 0; i < nparams; i++) {
                pC = NuStrIStr(params[i], "creature=");
                if (pC == NULL) {
                    pC = NuStrIStr(params[i], "percent=");
                    if (pC == NULL) {
                        pC = NuStrIStr(params[i], "value=");
                        if (pC == NULL) {
                            iVal = (int)AIParamToFloatEx(ai, processor, params[i]);
                        } else {
                            iVal = (int)AIParamToFloatEx(ai, &ai->processor, pC + NuStrLen("value="));
                        }
                    } else {
                        iVal = (int)AIParamToFloatEx(ai, &ai->processor, pC + NuStrLen("percent="));
                    }
                } else {
                    pObj = theCreatureManager->FindNamedCreature(pC + NuStrLen("creature="));
                    if (pObj != NULL) {
                        iVal = pObj->MaxHealth;
                    }
                }
            }
        }
        pObj->MinHealth = iVal;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448750
GAMEACT(OverrideRunSpeed) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        cr->SpeedOverride = AIParamToFloat(processor, params[0]);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448790
GAMEACT(SetOnHitFrequency) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL) {
        cr->MaxOnHitFrequency = AIParamToFloat(processor, params[0]);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4487d0
GAMEACT(SetEvent) {
    int i;
    char *c;

    if (ai != NULL && ai->apiobj != NULL && AI_CREATURE(ai) != NULL && init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "OnHit=");
            if (c != NULL) {
                AI_CREATURE(ai)->OnHitEnabled = (int)AIParamToFloatEx(ai, &ai->processor, c + NuStrLen("OnHit="));
            } else {
                c = NuStrIStr(params[i], "OnDead=");
                if (c != NULL) {
                    AI_CREATURE(ai)->OnDeadEnabled = (int)AIParamToFloatEx(ai, &ai->processor, c + NuStrLen("OnDead="));
                } else {
                    c = NuStrIStr(params[i], "OnResurrected=");
                    if (c != NULL) {
                        AI_CREATURE(ai)->OnResurrectedEnabled = (int)AIParamToFloatEx(ai, &ai->processor, c + NuStrLen("OnResurrected="));
                    }
                }
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448910
GAMEACT(SetVulnerability) {
    char *c;
    int i;
    int find_shootable = 0;
    int flags;
    SHOOTABLE *shootable = NULL;

    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "obj=");
            if (c != NULL) {
                c += NuStrLen("obj=");
                for (; find_shootable < DAT_006517c0->NumShootable && shootable == NULL; find_shootable++) {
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
    char *Name = NULL;
    char *State = NULL;
    Creature *cr;
    AIPACKET *cai;

    if (init) {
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
            cai = (AIPACKET *)&cr->ai_base_aiscript;
            if (AIScriptSetBaseScriptStateByName(&cai->processor, State) != 0) {
                AIScriptProcess(GAMEAI_AISYS(DAT_0064dc80), (APIOBJECT *)((char *)cr + 0x28), cai, &cai->processor, FRAMETIME);
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448cd0
GAMEACT(ResetPuzzle) {
    int i;
    char *c;
    char *Name = NULL;
    PUZZLE *puzz;

    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                Name = c + NuStrLen("name=");
            }
        }
        if (nparams > 0 && Name != NULL && (puzz = DAT_006517c0->FindPuzzleByName(Name)) != NULL) {
            DAT_006517c0->ResetPuzzle(puzz, -1);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448d50
GAMEACT(ForcePlayerOpponent) {
    int value = Game.ForcePlayerOpponent;

    if (init) {
        value = 1;
        if (nparams != 0) {
            value = (int)AIParamToFloatEx(ai, processor, params[0]);
        }
    }
    Game.ForcePlayerOpponent = value;
    return 1;
}

// FUNCTION: BIONICLE 0x448d90
GAMEACT(SetPickupLocator) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && init && nparams >= 0) {
        cr->PickupLocator = AIPathFindLocator(aisys, params[0]);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x448de0
GAMEACT(DestroyShootable) {
    int i;
    int give_reward = 0;
    char *name = NULL;
    char *c;
    SHOOTABLE *shootable;

    if (nparams > 0) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                name = c + NuStrLen("name=");
            }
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
        }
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
        if (name == NULL) {
            cr->AttachedTo = NULL;
        } else {
            cr->AttachedTo = theCreatureManager->FindNamedCreature(name);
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
    int equal = 1;

    if (nparams > 0) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "name=");
            if (c != NULL) {
                name = c + NuStrLen("name=");
            } else {
                c = NuStrIStr(params[i], "value=");
                if (c != NULL) {
                    value = AIParamToFloatEx(ai, processor, c + NuStrLen("value="));
                } else {
                    c = NuStrIStr(params[i], "value!=");
                    if (c != NULL) {
                        value = AIParamToFloatEx(ai, processor, c + NuStrLen("value!="));
                        equal = 0;
                    }
                }
            }
        }
        if (name != NULL && (message = CheckAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), name, NULL)) != NULL) {
            int match = message->val == value;
            if (equal) {
                if (match) {
                    return 1;
                }
            } else if (!match) {
                return 1;
            }
            return 0;
        }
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
                cr = theCreatureManager->FindNamedCreature(c + NuStrLen("name="));
            } else {
                c = NuStrIStr(params[i], "value=");
                if (c != NULL) {
                    damage = (int)AIParamToFloatEx(ai, processor, c + NuStrLen("value="));
                } else if (NuStrIStr(params[i], "killcreature") != NULL && cr != NULL) {
                    damage = cr->MaxHealth;
                    cr->MinHealth = 0;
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
            if (NuSpecialFind(*(NUGSCN **)(DAT_006509e8 + 0xc), &sph, c + NuStrLen("obj="), 0) != 0) {
                pos = NuSpecialGetDrawPos(&sph);
                cr->GetPos().x = pos->x;
                cr->GetPos().y = pos->y;
                cr->GetPos().z = pos->z;
            }
        } else {
            c = NuStrIStr(params[i], "locator=");
            if (c != NULL) {
                loc = AIPathFindLocator(aisys, c + NuStrLen("locator="));
                if (loc != NULL) {
                    pos = &loc->pos;
                    cr->GetPos().x = pos->x;
                    cr->GetPos().y = pos->y;
                    cr->GetPos().z = pos->z;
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
    float max;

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
                health = (int)AIParamToFloatEx(ai, processor, c + NuStrLen("value="));
                if (health < 0) {
                    health = 0;
                }
            } else {
                c = NuStrIStr(params[i], "value-=");
                if (c != NULL) {
                    if (hit != NULL) {
                        health = hit->Health - (int)AIParamToFloatEx(ai, processor, c + NuStrLen("value-="));
                    }
                    if (health < 0) {
                        health = 0;
                    }
                } else if (NuStrIStr(params[i], "ShowDamage") != NULL) {
                    previous_health = hit->Health;
                    show_damage = 1;
                }
            }
        }
        if (hit != NULL) {
            hit->Health = health;
        }
        if (show_damage) {
            max = (float)hit->Data->InitialHealth;
            TheTargetManager->RegisterTargetDamage((TargetInfo *)hit->Target, (float)previous_health / max, (float)health / max, 0);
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
        processor->action_data4 = DAT_0064ebb4;
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "true") != NULL) {
                on = 1;
            } else if (NuStrIStr(params[i], "false") != NULL) {
                on = 0;
            } else if (NuStrIStr(params[i], "wait") != NULL) {
                processor->action_data4 = cr->cdata->GlassFadeTime + processor->action_data4;
            }
        }
        if (nparams < 1 || !on) {
            cr->ForceGlassOn = 0;
        } else {
            cr->ForceGlassOn = 1;
        }
        cr->ForceGlassOff = !cr->ForceGlassOn;
    }
    if (processor->action_data4 <= DAT_0064ebb4) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x449ad0
GAMEACT(ForceLookAtOpponent) {
    Creature *cr = AI_CREATURE(ai);
    int on = 1;
    int i;

    if (!init) {
        return 1;
    }
    processor->action_data4 = DAT_0064ebb4;
    if (nparams > 0) {
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "true") != NULL) {
                on = 1;
            } else if (NuStrIStr(params[i], "false") != NULL) {
                on = 0;
            }
        }
        if (!on) {
            cr->ForceLookAtOpponent = 0;
            return 1;
        }
    }
    cr->ForceLookAtOpponent = 1;
    return 1;
}

// FUNCTION: BIONICLE 0x449dc0
GAMEACT(ResetToCheckpoint) {
    char *name = (char *)nparams;
    int keepMasks = 0;
    int i;

    for (i = 0; i < nparams; i++) {
        if (NuStrIStr(params[i], "KeepMasks") != NULL) {
            keepMasks = 1;
        } else {
            name = params[i];
        }
    }
    if (DAT_00652cbc != NULL) {
        DAT_00652cbc->ResetToCheckpoint(name, keepMasks);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x449fa0
GAMEACT(SetForceShieldInvisible) {
    Creature *cr = NULL;
    int invisible = 0;
    char *c;
    int i;

    if (ai == NULL || ai->apiobj == NULL || (cr = AI_CREATURE(ai)) == NULL) {
        cr = NULL;
    }
    for (i = 0; i < nparams; i++) {
        if (NuStrIStr(params[i], "true") != NULL) {
            invisible = 1;
        }
        c = NuStrIStr(params[i], "creature=");
        if (c != NULL) {
            cr = theCreatureManager->FindNamedCreature(c + NuStrLen("creature="));
        }
    }
    if (cr != NULL) {
        cr->ForceShieldInvisible = invisible;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a050
GAMEACT(CreateVisual) {
    Creature *cr = NULL;
    char *vfx = NULL;
    char *c;
    int i;

    for (i = 0; i < nparams; i++) {
        c = NuStrIStr(params[i], "vfx=");
        if (c != NULL) {
            vfx = c + NuStrLen("vfx=");
        }
        c = NuStrIStr(params[i], "creature=");
        if (c != NULL) {
            cr = theCreatureManager->FindNamedCreature(c + NuStrLen("creature="));
        }
    }
    if ((cr != NULL || (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL)) && vfx != NULL) {
        VFX_TriggerByName(vfx, (NUMTX *)((char *)cr + 0x6a0));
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
    }
    return 1;
}

// FUNCTION: BIONICLE 0x44a500
GAMEACT(RenameShootableIfTriggered) {
    int i;
    char *c;
    char *from = NULL;
    char *to = NULL;
    SHOOTABLE *shoot;

    if (init) {
        for (i = 0; i < nparams; i++) {
            c = NuStrIStr(params[i], "From=");
            if (c != NULL) {
                from = c + NuStrLen("From=");
            } else {
                c = NuStrIStr(params[i], "To=");
                if (c != NULL) {
                    to = c + NuStrLen("To=");
                }
            }
        }
        if (from != NULL && to != NULL) {
            if (NuStrLen(from) == NuStrLen(to) && (shoot = DAT_006517c0->FindShootableByName(from)) != NULL && shoot->Active == 0) {
                NuStrCpy(shoot->Name, to);
            }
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
            } else if (NuStrIStr(params[i], "noshowhealth") != NULL) {
                show_health = 0;
            }
        }
        if (!is_boss) {
            theCreatureManager->SetBossCreature(NULL);
            return 1;
        }
        if (!show_health) {
            cr->Boss = 1;
            return 1;
        }
        theCreatureManager->SetBossCreature(cr);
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
        if (nparams == 0 || NuStrIStr(params[0], "append") == NULL) {
            is_append = 0;
            memset(BossHits, 0, sizeof(BossHits));
            i = 0;
            NumBossHits = 0;
            CurrentBossHit = 0;
        } else {
            i = 1;
            is_append = 1;
        }
        for (; i < nparams; i++) {
            c = NuStrIStr(params[i], "creature=");
            if (c == NULL) {
                BossHits[NumBossHits] = (int)AIParamToFloatEx(ai, processor, params[i]);
                NumBossHits++;
            } else {
                cr = theCreatureManager->FindNamedCreature(c + NuStrLen("creature="));
            }
        }
        if (cr != NULL && !is_append) {
            cr->Health = BossHits[CurrentBossHit];
            cr->MaxHealth = BossHits[CurrentBossHit++];
            cr->MinHealth = BossHits[CurrentBossHit];
        }
        return 1;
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
                cr = theCreatureManager->FindNamedCreature(c + NuStrLen("creature="));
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
                NuSpecialFind(*(NUGSCN **)(DAT_006509e8 + 0xc), &sph, c + NuStrLen("name="), 1);
            }
            c = NuStrIStr(params[i], "visiable=");
            if (c != NULL) {
                vis = (int)AIParamToFloatEx(ai, processor, c + NuStrLen("visiable="));
                set_visibility = 1;
            }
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
                cr = theCreatureManager->FindNamedCreature(c + NuStrLen("creature="));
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
                cr = theCreatureManager->FindNamedCreature(c + NuStrLen("creature="));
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

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && init) {
        friendly = 1;
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "false") != NULL) {
                friendly = 0;
            }
        }
        cr->cdata->IsBossMask = friendly;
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

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && init) {
        is_vezon = 1;
        for (i = 0; i < nparams; i++) {
            if (NuStrIStr(params[i], "false") != NULL) {
                is_vezon = 0;
            }
        }
        cr->Vezon = is_vezon;
    }
    return 1;
}

/* Actions not decompiled yet: stubs in src/stubs/ (named Action_<script name>). */
#define GAMEACT_EXT(n) int Action_##n(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char **params, int nparams, int init, float dt)
GAMEACT_EXT(SetMessage);
GAMEACT_EXT(EngageOpponent);
GAMEACT_EXT(EngageShootable);
GAMEACT_EXT(ChargeAttack);
GAMEACT_EXT(JumpAttack);
GAMEACT_EXT(JumpToGoalPos);
GAMEACT_EXT(CreateCreatures);
GAMEACT_EXT(PlayCutscene);
GAMEACT_EXT(RequestAnim);
GAMEACT_EXT(VisorakAttackLong);
GAMEACT_EXT(VisorakAttackShort);
GAMEACT_EXT(VisorakWebGlide);
GAMEACT_EXT(BohrokLaunch);
GAMEACT_EXT(VisorakLaunch);
GAMEACT_EXT(StaticSniperAttack);
GAMEACT_EXT(SetVelocity);
GAMEACT_EXT(HideFromPlayer);
GAMEACT_EXT(BohrokFlyingAttack);
GAMEACT_EXT(Dodge);
GAMEACT_EXT(Defend);
GAMEACT_EXT(GetLocatorFromGroup);
GAMEACT_EXT(MoveToLocator);
GAMEACT_EXT(GetSpline);
GAMEACT_EXT(FollowSpline);
GAMEACT_EXT(SetLocator);
GAMEACT_EXT(SetPath);
GAMEACT_EXT(NidhikiFlyingAttack);
GAMEACT_EXT(NidhikiGroundedState);
GAMEACT_EXT(VisorakSpawnRandomNormal);
GAMEACT_EXT(VisorakSpawnPlayerNormal);
GAMEACT_EXT(VisorakWallMove);
GAMEACT_EXT(CreateSplineCreatures);
GAMEACT_EXT(FollowSpline3d);
GAMEACT_EXT(SidorakHide);
GAMEACT_EXT(RoodakaMove);
GAMEACT_EXT(RoodakaEngageOpponent);
GAMEACT_EXT(StrafeAttack);
GAMEACT_EXT(StrafeAttack2);
GAMEACT_EXT(MoveToRandomNode);
GAMEACT_EXT(SpinAround);
GAMEACT_EXT(CnxController);
GAMEACT_EXT(CutsceneController);
GAMEACT_EXT(Wait);
GAMEACT_EXT(CreatureSet);
GAMEACT_EXT(MsgController);
GAMEACT_EXT(FaceDirection);
GAMEACT_EXT(SetHealth);
GAMEACT_EXT(GetBoomerangTarget);
GAMEACT_EXT(OverrideAnim);
GAMEACT_EXT(RestoreAnims);
GAMEACT_EXT(PrintToScreen);
GAMEACT_EXT(ProcessBoss);
GAMEACT_EXT(ResetCutscene);
GAMEACT_EXT(PlayerFaceCreature);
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
