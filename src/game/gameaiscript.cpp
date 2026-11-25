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
}
#define AIMESSAGE AIMESSAGE_s
#define AIAREA AIAREA_s
#include "creature.h"
#include "creaturemgr.h"
#include "lev.h"
#include "cutscn.h"
#include "gamesys.h"
#include "levelmgr.h"
#include "player.h"
#undef AIMESSAGE
#undef AIAREA

#include <stddef.h>
#include <string.h>

/* Placeholder globals of other game files. */
extern char *DAT_0064dc80;
extern FPSPlayer *DAT_00652cbc;
extern LevelManager *DAT_006517c0;
extern float DAT_0064ebb4;

/* The game's AI object (the owner of the AISYS and the message system). */
#define GAMEAI_AISYS(g) (*(AISYS **)((g) + 0x10))
#define GAMEAI_MSGSYS(g) (*(AIMESSAGESYS **)((g) + 0x1564))

typedef char OffsetCheck1[offsetof(LevelManager, NumContextMove) == 0x92c ? 1 : -1];
typedef char OffsetCheck2[offsetof(LevelManager, CurrentContextMoveArea) == 0x934 ? 1 : -1];
typedef char OffsetCheck3[offsetof(FPSPlayer, UseTargetId) == 0x1414 ? 1 : -1];
typedef char OffsetCheck4[offsetof(AIPACKET, apiobj) == 0xb0 ? 1 : -1];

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

// FUNCTION: BIONICLE 0x43dbe0
static float Condition_IsMinHealth(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg) {
    Creature *cr;

    if (ai != NULL && ai->apiobj != NULL && (cr = AI_CREATURE(ai)) != NULL && cr->MinHealth >= cr->Health) {
        return 1.0f;
    }
    return 0.0f;
}

#define GAMEACT(n) static int Action_##n(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char **params, int nparams, int init, float dt)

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

// FUNCTION: BIONICLE 0x44a120
GAMEACT(SetShootableActive) {
    SHOOTABLE *shootable;
    char *name = NULL;
    char *c;
    int active = 1;
    int i;

    for (i = 0; i < nparams; i++) {
        // STRING: BIONICLE 0x5cbe8c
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

/* Keeps the actions above alive until the registered table is decompiled. */
AIACTIONDEF game_actions_part1[] = {
    {"GoToLevelPath", Action_GoToLevelPath},
    {"AnimSet", Action_AnimSet},
    {"SetShootableActive", Action_SetShootableActive},
    {NULL, NULL},
};

/* Keeps the conditions above alive until the registered table is decompiled. */
AICONDITIONDEF game_conditions_part1[] = {
    {"Message", Condition_Message, Condition_MessageInit},
    {"BeenHit", Condition_BeenHit, NULL},
    {"NumShotsRemaining", Condition_NumShotsRemaining, Condition_NumShotsRemainingInit},
    {"NumShotsFired", Condition_NumShotsFired, NULL},
    {"AutoTargetedByPlayer", Condition_AutoTargetedByPlayer, NULL},
    {"TargetedByPlayer", Condition_TargetedByPlayer, NULL},
    {"ShotAtByPlayer", Condition_ShotAtByPlayer, NULL},
    {"GotHiddenNode", Condition_GotHiddenNode, NULL},
    {"NearlyDead", Condition_NearlyDead, NULL},
    {"SeekingVengeance", Condition_SeekingVengeance, NULL},
    {"NumAttackers", Condition_NumAttackers, NULL},
    {"PercentageHealth", Condition_PercentageHealth, NULL},
    {"IsCutsceneFinished", Condition_IsCutSceneFinished, Condition_IsCutSceneFinishedInit},
    {"IsCutScenePlaying", Condition_IsCutScenePlaying, Condition_IsCutSceneFinishedInit},
    {"InContextMove", Condition_InContextMove, Condition_InContextMoveInit},
    {"PlayerIsOpponent", Condition_PlayerIsOpponent, NULL},
    {"MovingBeyondOpponent", Condition_MovingBeyondOpponent, NULL},
    {"DidContactDamage", Condition_DidContactDamage, NULL},
    {"YawToOpponent", Condition_YawToOpponent, NULL},
    {"IsSetAlive", Condition_IsSetAlive, Condition_IsSetAliveInit},
    {"IsSetEmpty", Condition_IsSetEmpty, Condition_IsSetAliveInit},
    {"IsSetFull", Condition_IsSetFull, Condition_IsSetAliveInit},
    {"NumInSetAlive", Condition_NumInSetAlive, Condition_IsSetAliveInit},
    {"NumInSetActive", Condition_NumInSetActive, Condition_IsSetAliveInit},
    {"NumInSetRespawned", Condition_NumInSetRespawned, Condition_IsSetAliveInit},
    {"CanSetRespawn", Condition_CanSetRespawn, Condition_IsSetAliveInit},
    {"OpponentRangeXZ", Condition_OpponentRangeXZ, NULL},
    {"OpponentRangeY", Condition_OpponentRangeY, NULL},
    {"GotLocator", Condition_GotLocator, NULL},
    {"PlayerRangeY", Condition_PlayerRangeY, NULL},
    {"CanReachPlayer", Condition_CanReachPlayer, NULL},
    {"CanSeeOpponent", Condition_CanSeeOpponent, NULL},
    {"OpponentIsConstracted", Condition_OpponentIsConstracted, NULL},
    {"GotSpline", Condition_GotSpline, NULL},
    {"NumInArea", Condition_NumInArea, NULL},
    {"PlayerCanGoGold", Condition_PlayerCanGoGold, NULL},
    {"PlayerIsGold", Condition_PlayerIsGold, NULL},
    {"CreatureExists", Condition_CreatureExists, NULL},
    {"ShootableTriggered", Condition_ShootableTriggered, NULL},
    {"NumHitTargetsDestroyed", Condition_NumHitTargetsDestroyed, NULL},
    {"HitTargetHealth", Condition_HitTargetHealth, NULL},
    {"IsMinHealth", Condition_IsMinHealth, NULL},
    {NULL, NULL, NULL},
};
