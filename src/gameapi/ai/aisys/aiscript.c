#include "aisys.h"
#include "nustring.h"
#include "nufpar.h"
#include "nulist.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nurand.h"
#include "nurdp.h"
#include "nufilepak.h"
#include "nufile.h"
#include "numem.h"
#include <string.h>
#include <stdio.h>
#include <float.h>

/* The AI script interpreter (PS2: gameapi/ai/aisys/aiscript.c): parses the .scp script
 * files into states of conditions and actions, and runs them for each creature. */

typedef struct AISCRIPTCONST_s AISCRIPTCONST;

// GLOBAL: BIONICLE 0x6c67f8
static AICONSTPARAMS aiscript_const[8];

// GLOBAL: BIONICLE 0x6c6918
static VARIPTR *load_buff;

// GLOBAL: BIONICLE 0x6c691c
static VARIPTR *load_endbuff;

// GLOBAL: BIONICLE 0x6c6920
static AISCRIPT *load_aiscript;

// GLOBAL: BIONICLE 0x6c6924
static AISTATE *load_aistate;

// GLOBAL: BIONICLE 0x6c6928
static AICONDITIONDEF *game_aiconditiondefs;

// GLOBAL: BIONICLE 0x6c692c
static AIACTIONDEF *game_aiactiondefs;

// GLOBAL: BIONICLE 0x6c6930
static NULISTHDR *load_refscripthdr;

// GLOBAL: BIONICLE 0x6c6934
static NULISTHDR *load_conditionshdr;

// GLOBAL: BIONICLE 0x6c6938
static NULISTHDR *load_actionshdr;

// GLOBAL: BIONICLE 0x6c693c
static int condition_has_no_goto;

// GLOBAL: BIONICLE 0x6c6940
static char *load_path;

// GLOBAL: BIONICLE 0x6c6944
static void *load_pakfile;

// GLOBAL: BIONICLE 0x6c6948
static int aiscript_const_curr;

// GLOBAL: BIONICLE 0x6c694c
static int ScriptErrorLevel;

// GLOBAL: BIONICLE 0x6c6950
static int ExpressionRequiredNameLookup;

// GLOBAL: BIONICLE 0x6c6954
static int ExpressionNameLookupFailed;

// GLOBAL: BIONICLE 0x6c6958
int AiParseExpressionFailed;

// GLOBAL: BIONICLE 0x6c695c
int AiEvalExpressionFailed;

// GLOBAL: BIONICLE 0x6c6960
static AIPACKET *AiEvalExpressionPacket;

// GLOBAL: BIONICLE 0x6c6964
static AISCRIPTPROCESS *AiEvalExpressionProcessor;

// GLOBAL: BIONICLE 0x3556b88
NULISTHDR global_aiscripts;

static void xState(NUFPAR *fp);
static void xParam(NUFPAR *fp);
static void xConst(NUFPAR *fp);
static void xConditionMacro(NUFPAR *fp);
static void xActionMacro(NUFPAR *fp);
static void xDeriveFromScript(NUFPAR *fp);
static void xInclude(NUFPAR *fp);
static void xConditions(NUFPAR *fp);
static void xActions(NUFPAR *fp);
static void xRefScript(NUFPAR *fp);
static void xEndState(NUFPAR *fp);

// GLOBAL: BIONICLE 0x608370
static NUFPCOMJMP cfgtab_State[] = {
    {"CONDITIONS", xConditions},
    {"ACTIONS", xActions},
    {"REFERENCESCRIPT", xRefScript},
    {"}", xEndState},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x608398
static NUFPCOMJMP cfgtab_Script[] = {
    {"STATE", xState},
    {"PARAM", xParam},
    {"CONST", xConst},
    {"CONDITIONMACRO", xConditionMacro},
    {"ACTIONMACRO", xActionMacro},
    {"REFERENCESCRIPT", xRefScript},
    {"DERIVEFROMSCRIPT", xDeriveFromScript},
    {"INCLUDE", xInclude},
    {NULL, NULL},
};

#define COND(n) static float Condition_##n(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg)
#define CONDINIT(n) static void *Condition_##n(AISYS *aisys, char *arg)
#define ACT(n) static int Action_##n(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char **params, int nparams, int init, float dt)

COND(Timer);
COND(Random);
CONDINIT(AlwaysTrueInit);
COND(AlwaysTrue);
CONDINIT(LocatorInit);
COND(LocatorRange);
COND(LocatorRangeXZ);
COND(LocatorRangeY);
COND(GotLocator);
COND(OnPath);
COND(PlayerOnPath);
COND(OpponentOnPath);
COND(TimeOffPath);
COND(CurrentLocatorIs);
void *Condition_TriggerAreaInit(AISYS *aisys, char *arg);
COND(InTriggerArea);
COND(PlayerRange);
COND(NearestPlayerRange);
COND(NearestPlayerXZRange);
CONDINIT(InLevelNodeInit);
COND(InLevelNode);
COND(PlayerInLevelNode);
COND(EitherPlayerInLevelNode);
COND(NodeRange);
COND(GotTriggerArea);
COND(PlayerInTriggerArea);
COND(Player2InTriggerArea);
COND(EitherPlayerInTriggerArea);
COND(BaddyInTriggerArea);
COND(GoodyInTriggerArea);
COND(OpponentInTriggerArea);
COND(GotOpponent);
COND(OpponentIsAThreat);
COND(OpponentOnSamePath);
COND(OpponentRange);
COND(NearestOpponentRange);
COND(YawToOpponent);
COND(OpponentBelow);
COND(OriginRange);
COND(OpponentToOrigin);
COND(PlayerToOrigin);
COND(OpponentToLocator);
COND(OpponentToLocatorXZ);
COND(OpponentToLocatorY);
COND(PlayerToLocator);
COND(NearestPlayerToLocator);
COND(PathBlocked);
COND(InterruptID);
CONDINIT(IAmInit);
COND(IAm);
COND(StuckTime);
COND(Param);

ACT(Idle);
ACT(SetState);
ACT(ResetTimer);
ACT(RetreatFromNearestOpponent);
ACT(RetreatFromOpponent);
ACT(MoveAwayFromPlayer);
ACT(MoveAwayFromPlayer2);
ACT(SetCircleDirection);
ACT(Circle);
ACT(CircleOpponent);
ACT(CirclePlayer);
ACT(FollowPlayer);
ACT(MoveAwayFromOpponent);
ACT(FollowOpponent);
ACT(FacePlayer);
ACT(FaceOpponent);
ACT(FaceLocator);
ACT(IgnoreWallSplines);
ACT(CheckWallSplines);
ACT(NoTerrain);
ACT(FlatTerrain);
ACT(ShadowTerrain);
ACT(DontUseShadowTerrain);
ACT(DontPush);
ACT(CanSeeBehind);
ACT(RequiresLOS);
ACT(SetFullPathSearch);
ACT(SetViewDistance);
ACT(SetMaxViewHeight);
ACT(SetMinViewHeight);
ACT(SetHearDistance);
ACT(SetMoveRadius);
ACT(GoToNode);
ACT(GoToNodeRandom);
ACT(GoToOrigin);
ACT(GoToLocator);
ACT(SetLocator);
ACT(SetRespawnLocator);
ACT(FollowPath);
ACT(MoveAwayFromNode);
ACT(BlockPath);
ACT(PathConnectionObstacle);
ACT(PathConnectionMaxLength);
ACT(NoLosCheck);
ACT(ResetToOrigin);
ACT(SetInterrupt);
ACT(ClearInterrupt);
ACT(SetIgnoreAntinodes);
ACT(NoShadows);
ACT(SetParam);
ACT(SetReturnToState);
ACT(ReturnToState);
ACT(NotifyStateChange);
/* Bionicle.ps2/gameaiscript.cpp: the game's own action. */
int Action_OverrideAnimation(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char **params, int nparams, int init, float dt);

// GLOBAL: BIONICLE 0x6083e0
AICONDITIONDEF api_aiconditiondefs[] = {
    {"PreviousResult", NULL, NULL},
    {"AlwaysTrue", Condition_AlwaysTrue, Condition_AlwaysTrueInit},
    {"LocatorRange", Condition_LocatorRange, Condition_LocatorInit},
    {"LocatorRangeXZ", Condition_LocatorRangeXZ, Condition_LocatorInit},
    {"LocatorRangeY", Condition_LocatorRangeY, Condition_LocatorInit},
    {"Timer", Condition_Timer, NULL},
    {"Random", Condition_Random, NULL},
    {"GotLocator", Condition_GotLocator, NULL},
    {"CurrentLocatorIs", Condition_CurrentLocatorIs, Condition_LocatorInit},
    {"InTriggerArea", Condition_InTriggerArea, Condition_TriggerAreaInit},
    {"PlayerRange", Condition_PlayerRange, NULL},
    {"NearestPlayerRange", Condition_NearestPlayerRange, NULL},
    {"NearestPlayerXZRange", Condition_NearestPlayerXZRange, NULL},
    {"InLevelNode", Condition_InLevelNode, Condition_InLevelNodeInit},
    {"PlayerInLevelNode", Condition_PlayerInLevelNode, Condition_InLevelNodeInit},
    {"EitherPlayerInLevelNode", Condition_EitherPlayerInLevelNode, Condition_InLevelNodeInit},
    {"NodeRange", Condition_NodeRange, Condition_InLevelNodeInit},
    {"GotTriggerArea", Condition_GotTriggerArea, NULL},
    {"PlayerInTriggerArea", Condition_PlayerInTriggerArea, Condition_TriggerAreaInit},
    {"Player2InTriggerArea", Condition_Player2InTriggerArea, Condition_TriggerAreaInit},
    {"EitherPlayerInTriggerArea", Condition_EitherPlayerInTriggerArea, Condition_TriggerAreaInit},
    {"BaddyInTriggerArea", Condition_BaddyInTriggerArea, Condition_TriggerAreaInit},
    {"GoodyInTriggerArea", Condition_GoodyInTriggerArea, Condition_TriggerAreaInit},
    {"OpponentInTriggerArea", Condition_OpponentInTriggerArea, Condition_TriggerAreaInit},
    {"GotOpponent", Condition_GotOpponent, NULL},
    {"OpponentIsAThreat", Condition_OpponentIsAThreat, NULL},
    {"OpponentOnSamePath", Condition_OpponentOnSamePath, NULL},
    {"OpponentRange", Condition_OpponentRange, NULL},
    {"NearestOpponentRange", Condition_NearestOpponentRange, NULL},
    {"YawToOpponent", Condition_YawToOpponent, NULL},
    {"OpponentBelow", Condition_OpponentBelow, NULL},
    {"OriginRange", Condition_OriginRange, NULL},
    {"OpponentToOrigin", Condition_OpponentToOrigin, NULL},
    {"PlayerToOrigin", Condition_PlayerToOrigin, NULL},
    {"OpponentToLocator", Condition_OpponentToLocator, Condition_LocatorInit},
    {"OpponentToLocatorXZ", Condition_OpponentToLocatorXZ, Condition_LocatorInit},
    {"OpponentToLocatorY", Condition_OpponentToLocatorY, Condition_LocatorInit},
    {"PlayerToLocator", Condition_PlayerToLocator, Condition_LocatorInit},
    {"NearestPlayerToLocator", Condition_NearestPlayerToLocator, Condition_LocatorInit},
    {"OnPath", Condition_OnPath, NULL},
    {"PlayerOnPath", Condition_PlayerOnPath, NULL},
    {"OpponentOnPath", Condition_OpponentOnPath, NULL},
    {"TimeOffPath", Condition_TimeOffPath, NULL},
    {"PathBlocked", Condition_PathBlocked, NULL},
    {"InterruptID", Condition_InterruptID, NULL},
    {"IAm", Condition_IAm, Condition_IAmInit},
    {"StuckTime", Condition_StuckTime, NULL},
    {"Param", Condition_Param, NULL},
    {NULL, NULL, NULL},
};

// GLOBAL: BIONICLE 0x608630
AIACTIONDEF api_aiactiondefs[] = {
    {"Idle", Action_Idle},
    {"SetState", Action_SetState},
    {"ResetTimer", Action_ResetTimer},
    {"RetreatFromNearestOpponent", Action_RetreatFromNearestOpponent},
    {"RetreatFromOpponent", Action_RetreatFromOpponent},
    {"MoveAwayFromPlayer", Action_MoveAwayFromPlayer},
    {"MoveAwayFromPlayer2", Action_MoveAwayFromPlayer2},
    {"SetCircleDirection", Action_SetCircleDirection},
    {"Circle", Action_Circle},
    {"CircleOpponent", Action_CircleOpponent},
    {"CirclePlayer", Action_CirclePlayer},
    {"FollowPlayer", Action_FollowPlayer},
    {"MoveAwayFromOpponent", Action_MoveAwayFromOpponent},
    {"FollowOpponent", Action_FollowOpponent},
    {"FacePlayer", Action_FacePlayer},
    {"FaceOpponent", Action_FaceOpponent},
    {"FaceLocator", Action_FaceLocator},
    {"IgnoreWallSplines", Action_IgnoreWallSplines},
    {"CheckWallSplines", Action_CheckWallSplines},
    {"NoTerrain", Action_NoTerrain},
    {"FlatTerrain", Action_FlatTerrain},
    {"ShadowTerrain", Action_ShadowTerrain},
    {"DontUseShadowTerrain", Action_DontUseShadowTerrain},
    {"DontPush", Action_DontPush},
    {"CanSeeBehind", Action_CanSeeBehind},
    {"RequiresLOS", Action_RequiresLOS},
    {"SetFullPathSearch", Action_SetFullPathSearch},
    {"SetViewDistance", Action_SetViewDistance},
    {"SetMaxViewHeight", Action_SetMaxViewHeight},
    {"SetMinViewHeight", Action_SetMinViewHeight},
    {"SetHearDistance", Action_SetHearDistance},
    {"SetMoveRadius", Action_SetMoveRadius},
    {"GoToNode", Action_GoToNode},
    {"GoToNodeRandom", Action_GoToNodeRandom},
    {"GoToOrigin", Action_GoToOrigin},
    {"GoToLocator", Action_GoToLocator},
    {"SetLocator", Action_SetLocator},
    {"SetRespawnLocator", Action_SetRespawnLocator},
    {"FollowPath", Action_FollowPath},
    {"MoveAwayFromNode", Action_MoveAwayFromNode},
    {"OverrideAnimation", Action_OverrideAnimation},
    {"BlockPath", Action_BlockPath},
    {"PathConnectionObstacle", Action_PathConnectionObstacle},
    {"PathConnectionMaxLength", Action_PathConnectionMaxLength},
    {"NoLosCheck", Action_NoLosCheck},
    {"ResetToOrigin", Action_ResetToOrigin},
    {"SetInterrupt", Action_SetInterrupt},
    {"ClearInterrupt", Action_ClearInterrupt},
    {"SetIgnoreAntinodes", Action_SetIgnoreAntinodes},
    {"NoShadows", Action_NoShadows},
    {"SetParam", Action_SetParam},
    {"SetReturnToState", Action_SetReturnToState},
    {"ReturnToState", Action_ReturnToState},
    {"NotifyStateChange", Action_NotifyStateChange},
    {NULL, NULL},
};

/* Carve size zeroed bytes off the load buffer; NULL if it doesn't fit (the PS2 inlines it). */
// FUNCTION: BIONICLE 0x4d11a0
static __inline void *AIScriptAlloc(VARIPTR *buff, VARIPTR *endbuff, int size) {
    void *ret = NULL;

    if (buff != NULL && endbuff != NULL) {
        if (buff->intaddr + size < endbuff->intaddr) {
            ret = (void *)((buff->intaddr + 0xf) & ~0xf);
            buff->intaddr = ((buff->intaddr + 0xf) & ~0xf) + size;
            memset(ret, 0, size);
        }
    }
    return ret;
}

/* The registered game conditions (RegisterAIScriptConditions) before the built-in ones. */
// FUNCTION: BIONICLE 0x4d11f0
static AICONDITIONDEF *AIConditionDefFind(char *name) {
    AICONDITIONDEF *def;

    if (game_aiconditiondefs != NULL) {
        for (def = game_aiconditiondefs; def->name != NULL; def++) {
            if (NuStrICmp(name, def->name) == 0) {
                return def;
            }
        }
    }
    for (def = api_aiconditiondefs; def->name != NULL; def++) {
        if (NuStrICmp(name, def->name) == 0) {
            return def;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d1250
static AIACTIONDEF *AIActionDefFind(char *name) {
    AIACTIONDEF *def;

    if (game_aiactiondefs != NULL) {
        for (def = game_aiactiondefs; def->name != NULL; def++) {
            if (NuStrICmp(name, def->name) == 0) {
                return def;
            }
        }
    }
    for (def = api_aiactiondefs; def->name != NULL; def++) {
        if (NuStrICmp(name, def->name) == 0) {
            return def;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d12b0
void RegisterAIScriptActions(AIACTIONDEF *def) {
    game_aiactiondefs = def;
}

// FUNCTION: BIONICLE 0x4d12c0
void RegisterAIScriptConditions(AICONDITIONDEF *def) {
    game_aiconditiondefs = def;
}

// FUNCTION: BIONICLE 0x4d12d0
AISTATE *AIStateFind(char *name, AISCRIPT *aiscript) {
    AISTATE *aistate = (AISTATE *)NuListGetHead(&aiscript->states);

    if (name != NULL) {
        for (; aistate != NULL; aistate = (AISTATE *)NuListGetNext(&aiscript->states, &aistate->lnk)) {
            if (NuStrICmp(name, aistate->name) == 0) {
                return aistate;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d1320
AISCRIPT *AIScriptFind(AISYS *aisys, char *name, int can_use_default, int look_on_level_list, int look_on_global_list) {
    AISCRIPT *aiscript;

    if (name != NULL) {
        if (look_on_level_list && aisys != NULL) {
            for (aiscript = (AISCRIPT *)NuListGetHead(&aisys->aiscripts); aiscript != NULL;
                 aiscript = (AISCRIPT *)NuListGetNext(&aisys->aiscripts, &aiscript->lnk)) {
                if (NuStrICmp(name, aiscript->name) == 0) {
                    return aiscript;
                }
            }
        }
        if (look_on_global_list) {
            for (aiscript = (AISCRIPT *)NuListGetHead(&global_aiscripts); aiscript != NULL;
                 aiscript = (AISCRIPT *)NuListGetNext(&global_aiscripts, &aiscript->lnk)) {
                if (NuStrICmp(name, aiscript->name) == 0) {
                    return aiscript;
                }
            }
        }
    }
    if (can_use_default) {
        for (aiscript = (AISCRIPT *)NuListGetHead(&global_aiscripts); aiscript != NULL;
             aiscript = (AISCRIPT *)NuListGetNext(&global_aiscripts, &aiscript->lnk)) {
            if (NuStrICmp("default", aiscript->name) == 0) {
                return aiscript;
            }
        }
    }
    return NULL;
}

/* The same copy, forced inline where the original inlines it (xConditions). */
static __forceinline char *AIScriptStrDupInl(VARIPTR *buff, VARIPTR *endbuff, char *str) {
    char *copystr = NULL;
    int size;

    if (str != NULL) {
        size = NuStrLen(str);
        if (size != 0) {
            copystr = AIScriptAlloc(buff, endbuff, size + 1);
            NuStrCpy(copystr, str);
        }
    }
    return copystr;
}

/* AIScriptAlloc forced inline, for the call sites where the original expands it. */
static __forceinline void *AIScriptAllocInl(VARIPTR *buff, VARIPTR *endbuff, int size) {
    void *ret = NULL;

    if (buff != NULL && endbuff != NULL) {
        if (buff->intaddr + size < endbuff->intaddr) {
            ret = (void *)((buff->intaddr + 0xf) & ~0xf);
            buff->intaddr = ((buff->intaddr + 0xf) & ~0xf) + size;
            memset(ret, 0, size);
        }
    }
    return ret;
}

/* The copy with the allocation expanded too (AIScriptCopyState's refscript names). */
static __forceinline char *AIScriptStrDupInl2(VARIPTR *buff, VARIPTR *endbuff, char *str) {
    char *copystr = NULL;
    int size;

    if (str != NULL) {
        size = NuStrLen(str);
        if (size != 0) {
            copystr = AIScriptAllocInl(buff, endbuff, size + 1);
            NuStrCpy(copystr, str);
        }
    }
    return copystr;
}

/* Copy str into the load buffer; NULL for an empty string (the PS2 inlines it). */
// FUNCTION: BIONICLE 0x4d1410
static __inline char *AIScriptStrDup(VARIPTR *buff, VARIPTR *endbuff, char *str) {
    char *copystr = NULL;
    int size;

    if (str != NULL) {
        size = NuStrLen(str);
        if (size != 0) {
            copystr = AIScriptAlloc(buff, endbuff, size + 1);
            NuStrCpy(copystr, str);
        }
    }
    return copystr;
}

// FUNCTION: BIONICLE 0x4d1450
static int AiParseExpressionNameLoopup(char *varname, float *f, int *i) {
    float param;

    ExpressionRequiredNameLookup = 1;
    ExpressionNameLookupFailed = 1;
    param = 0.0f;
    if (GameParamToFloatFn != NULL) {
        if (GameParamToFloatFn(NULL, NULL, varname, &param)) {
            ExpressionNameLookupFailed = 0;
        }
    }
    if (f != NULL) {
        *f = param;
    }
    if (i != NULL) {
        *i = (int)param;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d14c0
float AiParseExpression(char *arg) {
    float val;

    ExpressionRequiredNameLookup = 0;
    ExpressionNameLookupFailed = 0;
    AiParseExpressionFailed = 0;
    val = NuRDPFVar(arg, AiParseExpressionNameLoopup);
    if (ExpressionNameLookupFailed) {
        AiParseExpressionFailed = 1;
    }
    return val;
}

// FUNCTION: BIONICLE 0x4d1510
static void ConditionsParseFinalise(AICONDITION *aicondition, NUFPAR *fp) {
    NuFParGetWord(fp);
    if (NuStrICmp(fp->wbuff, "goto") == 0) {
        NuFParGetWord(fp);
        aicondition->nextstatename = AIScriptStrDup(load_buff, load_endbuff, fp->wbuff);
    // STRING: BIONICLE 0x5cc694
    } else if (NuStrICmp(fp->wbuff, "and") == 0) {
        aicondition->_and = 1;
    }
}

/* Open the script name (in the pak file when there is one) for parsing. */
// FUNCTION: BIONICLE 0x4d15b0
static NUFPAR *AIScriptOpenFile(void *pakfile, char *name, char *path) {
    char scriptname[64];
    char tbuf[128];
    char *c;
    int hndl;
    int fh;
    void *addr;
    int size;
    NUFPAR *fp;

    NuStrCpy(scriptname, name);
    // STRING: BIONICLE 0x5dac18
    c = NuStrIStr(scriptname, ".scp");
    if (c == NULL) {
        return NULL;
    }
    *c = 0;
    // STRING: BIONICLE 0x5dac10
    sprintf(tbuf, "%s\\%s", path, name);
    if (pakfile != NULL) {
        hndl = NuFilePakGetItem(pakfile, name);
        if (hndl != 0) {
            NuFilePakGetItemInfo(pakfile, hndl, &addr, &size);
            fh = NuMemFileOpen(addr, size, 0);
            if (fh != 0) {
                fp = NuFParOpen(fh);
                return fp;
            }
        }
    }
    return NuFParCreate(tbuf);
}

// FUNCTION: BIONICLE 0x4d16a0
static void xState(NUFPAR *fp) {
    if (load_aiscript != NULL) {
        if (NuFParGetWord(fp)) {
            load_aistate = AIScriptAlloc(load_buff, load_endbuff, sizeof(AISTATE));
            load_refscripthdr = &load_aistate->refscripts;
            if (load_aistate != NULL) {
                memset(load_aistate, 0, sizeof(AISTATE));
                load_aistate->name = AIScriptStrDup(load_buff, load_endbuff, fp->wbuff);
                // STRING: BIONICLE 0x5dac20
                if (NuStrICmp(load_aistate->name, "Base") == 0) {
                    NuListInsert(&load_aiscript->states, &load_aistate->lnk);
                } else {
                    NuListAppend(&load_aiscript->states, &load_aistate->lnk);
                }
                NuFParPushCom(fp, cfgtab_State);
                while (NuFParGetLine(fp)) {
                    NuFParGetWord(fp);
                    load_conditionshdr = &load_aistate->conditions;
                    load_actionshdr = &load_aistate->actions;
                    NuFParInterpretWord(fp);
                }
                NuFParPopCom(fp);
                load_refscripthdr = NULL;
                load_aistate = NULL;
                load_conditionshdr = NULL;
                load_actionshdr = NULL;
            }
        }
    }
}

/* The "}" of a state: the exe folded this with an identical function elsewhere (0x434670). */
static void xEndState(NUFPAR *fp) {
    NuFParPopCom(fp);
}

// FUNCTION: BIONICLE 0x4d17e0
static void xParam(NUFPAR *fp) {
    int i;

    if (load_aiscript != NULL) {
        i = NuFParGetInt(fp);
        if (i >= 0 && i < 4) {
            if (NuFParGetWord(fp)) {
                load_aiscript->scriptparams[i].name = AIScriptStrDup(load_buff, load_endbuff, fp->wbuff);
                load_aiscript->scriptparams[i].default_value = NuFParGetFloat(fp);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4d1850
static void xConst(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrNCpy(aiscript_const[aiscript_const_curr].name, fp->wbuff, 32);
    aiscript_const[aiscript_const_curr].default_value = NuFParGetFloat(fp);
    aiscript_const_curr++;
}

// FUNCTION: BIONICLE 0x4d18a0
static void AIScriptParse(NUFPAR *fp, AISCRIPT *aiscript, VARIPTR *buff, VARIPTR *endbuff) {
    if (aiscript != NULL) {
        load_buff = buff;
        load_endbuff = endbuff;
        load_aiscript = aiscript;
        aiscript_const_curr = 0;
        NuFParPushCom(fp, cfgtab_Script);
        while (NuFParGetLine(fp)) {
            NuFParGetWord(fp);
            load_refscripthdr = &aiscript->refscripts;
            NuFParInterpretWord(fp);
        }
        load_buff = NULL;
        load_endbuff = NULL;
        load_aiscript = NULL;
        load_refscripthdr = NULL;
    }
}

// FUNCTION: BIONICLE 0x4d1920
static void xDeriveFromScript(NUFPAR *fp) {
    char *c;
    int finished;

    if (load_aiscript != NULL && load_aiscript->derived_from == NULL) {
        load_aiscript->derived_from_level_script = 0;
        finished = 0;
        while (!finished && NuFParGetLine(fp)) {
            while (NuFParGetWord(fp)) {
                // STRING: BIONICLE 0x5dabe0
                if (NuStrICmp(fp->wbuff, "}") == 0) {
                    finished = 1;
                    break;
                }
                // STRING: BIONICLE 0x5dac38
                c = NuStrIStr(fp->wbuff, "Script");
                if (c != NULL) {
                    c += 7;
                    load_aiscript->derived_from = AIScriptStrDup(load_buff, load_endbuff, c);
                // STRING: BIONICLE 0x5dac30
                } else if (NuStrIStr(fp->wbuff, "Source")) {
                    // STRING: BIONICLE 0x5dac28
                    if (NuStrIStr(fp->wbuff, "Global")) {
                        load_aiscript->derived_from_level_script = 0;
                    } else if (NuStrIStr(fp->wbuff, "Level")) {
                        load_aiscript->derived_from_level_script = 1;
                    }
                }
            }
        }
        if (load_aiscript->derived_from != NULL) {
            load_aiscript->needs_deriving = 1;
        }
    }
}

/* Copy a condition list into the load buffer (the PS2 does it with inline strings). */
// FUNCTION: BIONICLE 0x4d1aa0
static void AIScriptCopyConditions(NULISTHDR *source_conditions, NULISTHDR *dest_conditions, VARIPTR *buff, VARIPTR *endbuff) {
    AICONDITION *source_condition;
    AICONDITION *aicondition;

    for (source_condition = (AICONDITION *)NuListGetHead(source_conditions); source_condition != NULL;
         source_condition = (AICONDITION *)NuListGetNext(source_conditions, &source_condition->lnk)) {
        aicondition = AIScriptAlloc(buff, endbuff, sizeof(AICONDITION));
        if (aicondition != NULL) {
            memset(aicondition, 0, sizeof(AICONDITION));
            NuMemMove(aicondition, source_condition, sizeof(AICONDITION));
            memset(&aicondition->lnk, 0, sizeof(NULISTLNK));
            aicondition->arg = AIScriptStrDup(buff, endbuff, source_condition->arg);
            aicondition->nextstatename = AIScriptStrDup(buff, endbuff, source_condition->nextstatename);
            NuListAppend(dest_conditions, &aicondition->lnk);
        }
    }
}

// FUNCTION: BIONICLE 0x4d1c20
static void AIScriptCopyActions(NULISTHDR *source_actions, NULISTHDR *dest_actions, VARIPTR *buff, VARIPTR *endbuff) {
    AIACTION *source_action;
    AIACTION *aiaction;
    int i;

    for (source_action = (AIACTION *)NuListGetHead(source_actions); source_action != NULL;
         source_action = (AIACTION *)NuListGetNext(source_actions, &source_action->lnk)) {
        aiaction = AIScriptAlloc(buff, endbuff, sizeof(AIACTION));
        if (aiaction != NULL) {
            aiaction->params = AIScriptAlloc(buff, endbuff, source_action->nparams * sizeof(char *));
            aiaction->nparams = source_action->nparams;
            for (i = 0; i < aiaction->nparams; i++) {
                aiaction->params[i] = AIScriptStrDup(buff, endbuff, source_action->params[i]);
            }
            aiaction->actiondef = source_action->actiondef;
            NuListAppend(dest_actions, &aiaction->lnk);
        }
    }
}

// FUNCTION: BIONICLE 0x4d1db0
static AISTATE *AIScriptCopyState(AISTATE *source_state, VARIPTR *buff, VARIPTR *endbuff) {
    AISTATE *aistate;
    AIREFSCRIPT *source_ref;
    AIREFSCRIPT *refscript;

    aistate = AIScriptAllocInl(buff, endbuff, sizeof(AISTATE));
    if (aistate != NULL) {
        aistate->name = AIScriptStrDupInl(buff, endbuff, source_state->name);
        AIScriptCopyConditions(&source_state->conditions, &aistate->conditions, buff, endbuff);
        AIScriptCopyActions(&source_state->actions, &aistate->actions, buff, endbuff);
        for (source_ref = (AIREFSCRIPT *)NuListGetHead(&source_state->refscripts); source_ref != NULL;
             source_ref = (AIREFSCRIPT *)NuListGetNext(&source_state->refscripts, &source_ref->lnk)) {
            refscript = AIScriptAllocInl(buff, endbuff, sizeof(AIREFSCRIPT));
            if (refscript != NULL) {
                refscript->name = AIScriptStrDupInl2(buff, endbuff, source_ref->name);
                refscript->returnstatename = AIScriptStrDupInl2(buff, endbuff, source_ref->returnstatename);
                refscript->checkglobalscripts = source_ref->checkglobalscripts;
                refscript->checklevelscripts = source_ref->checklevelscripts;
                AIScriptCopyConditions(&source_ref->conditions, &refscript->conditions, buff, endbuff);
                NuListAppend(&aistate->refscripts, &refscript->lnk);
            }
        }
    }
    return aistate;
}

/* Fill in a script that derives from another one: the states and parameters it doesn't
 * have itself. 0 when the script it derives from still has to be built first. */
// FUNCTION: BIONICLE 0x4d2050
static int AIScriptBuildDerivedScript(AISCRIPT *script, VARIPTR *buff, VARIPTR *endbuff, AISYS *aisys) {
    AISCRIPT *derived;
    AISTATE *source_state;
    AISTATE *aistate;
    AISTATE *newstate;
    AICONDITION *aicondition;
    int i;

    if (script != NULL && script->derived_from != NULL && script->needs_deriving) {
        derived = AIScriptFind(aisys, script->derived_from, 0, script->derived_from_level_script,
                               !script->derived_from_level_script);
        if (derived != NULL && derived != script) {
            if (derived->needs_deriving) {
                return 0;
            }
            for (source_state = (AISTATE *)NuListGetHead(&derived->states); source_state != NULL;
                 source_state = (AISTATE *)NuListGetNext(&derived->states, &source_state->lnk)) {
                for (aistate = (AISTATE *)NuListGetHead(&script->states); aistate != NULL;
                     aistate = (AISTATE *)NuListGetNext(&script->states, &aistate->lnk)) {
                    if (NuStrICmp(source_state->name, aistate->name) == 0) {
                        break;
                    }
                }
                if (aistate == NULL) {
                    newstate = AIScriptCopyState(source_state, buff, endbuff);
                    if (newstate != NULL) {
                        NuListAppend(&script->states, &newstate->lnk);
                    }
                }
            }
            for (i = 0; i < 4; i++) {
                if (derived->scriptparams[i].name != NULL && script->scriptparams[i].name == NULL) {
                    script->scriptparams[i].name = AIScriptStrDup(buff, endbuff, derived->scriptparams[i].name);
                    script->scriptparams[i].default_value = derived->scriptparams[i].default_value;
                }
            }
            for (aistate = (AISTATE *)NuListGetHead(&script->states); aistate != NULL;
                 aistate = (AISTATE *)NuListGetNext(&script->states, &aistate->lnk)) {
                for (aicondition = (AICONDITION *)NuListGetHead(&aistate->conditions); aicondition != NULL;
                     aicondition = (AICONDITION *)NuListGetNext(&aistate->conditions, &aicondition->lnk)) {
                    aicondition->nextstate = AIStateFind(aicondition->nextstatename, script);
                }
            }
        }
        script->needs_deriving = 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d2200
void AIScriptFindRefScripts(AISYS *aisys, AISCRIPT *aiscript) {
    AIREFSCRIPT *refscript;
    AIREFSCRIPT *next;
    AISTATE *aistate;
    AICONDITION *aicondition;

    if (aisys != NULL && aiscript != NULL) {
        refscript = (AIREFSCRIPT *)NuListGetHead(&aiscript->refscripts);
        while (refscript != NULL) {
            next = (AIREFSCRIPT *)NuListGetNext(&aiscript->refscripts, &refscript->lnk);
            refscript->script = AIScriptFind(aisys, refscript->name, 1, refscript->checklevelscripts,
                                             refscript->checkglobalscripts);
            if (refscript->script != NULL && refscript->script != aiscript) {
                refscript->returnstate = AIStateFind(refscript->returnstatename, aiscript);
                for (aicondition = (AICONDITION *)NuListGetHead(&refscript->conditions); aicondition != NULL;
                     aicondition = (AICONDITION *)NuListGetNext(&refscript->conditions, &aicondition->lnk)) {
                    if (aicondition->conditiondef->init != NULL) {
                        aicondition->varg = aicondition->conditiondef->init(aisys, aicondition->arg);
                    }
                }
                refscript = next;
            } else {
                NuListRemove(&aiscript->refscripts, &refscript->lnk);
                refscript = next;
            }
        }
        for (aistate = (AISTATE *)NuListGetHead(&aiscript->states); aistate != NULL;
             aistate = (AISTATE *)NuListGetNext(&aiscript->states, &aistate->lnk)) {
            for (refscript = (AIREFSCRIPT *)NuListGetHead(&aistate->refscripts); refscript != NULL; refscript = next) {
                next = (AIREFSCRIPT *)NuListGetNext(&aistate->refscripts, &refscript->lnk);
                refscript->script = AIScriptFind(aisys, refscript->name, 1, refscript->checklevelscripts,
                                                 refscript->checkglobalscripts);
                if (refscript->script == NULL || refscript->script == aiscript) {
                    NuListRemove(&aiscript->refscripts, &refscript->lnk);
                }
                refscript->returnstate = AIStateFind(refscript->returnstatename, aiscript);
                for (aicondition = (AICONDITION *)NuListGetHead(&refscript->conditions); aicondition != NULL;
                     aicondition = (AICONDITION *)NuListGetNext(&refscript->conditions, &aicondition->lnk)) {
                    if (aicondition->conditiondef->init != NULL) {
                        aicondition->varg = aicondition->conditiondef->init(aisys, aicondition->arg);
                    }
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4d23c0
void AIScriptInitConditions(AISYS *aisys) {
    AISCRIPT *aiscript;
    AISTATE *aistate;
    AICONDITION *aicondition;

    NuListGetHead(&global_aiscripts);
    if (aisys != NULL) {
        for (aiscript = (AISCRIPT *)NuListGetHead(&aisys->aiscripts); aiscript != NULL;
             aiscript = (AISCRIPT *)NuListGetNext(&aisys->aiscripts, &aiscript->lnk)) {
            for (aistate = (AISTATE *)NuListGetHead(&aiscript->states); aistate != NULL;
                 aistate = (AISTATE *)NuListGetNext(&aiscript->states, &aistate->lnk)) {
                for (aicondition = (AICONDITION *)NuListGetHead(&aistate->conditions); aicondition != NULL;
                     aicondition = (AICONDITION *)NuListGetNext(&aistate->conditions, &aicondition->lnk)) {
                    if (aicondition->conditiondef->init != NULL) {
                        aicondition->varg = aicondition->conditiondef->init(aisys, aicondition->arg);
                    }
                    if (aicondition->paramCondition != NULL && aicondition->paramCondition->conditiondef != NULL &&
                        aicondition->paramCondition->conditiondef->init != NULL) {
                        aicondition->paramCondition->varg = aicondition->paramCondition->conditiondef->init(
                            aisys, aicondition->paramCondition->arg);
                    }
                }
            }
            aiscript->base = AIStateFind("Base", aiscript);
            AIScriptFindRefScripts(aisys, aiscript);
        }
    }
    for (aiscript = (AISCRIPT *)NuListGetHead(&global_aiscripts); aiscript != NULL;
         aiscript = (AISCRIPT *)NuListGetNext(&global_aiscripts, &aiscript->lnk)) {
        for (aistate = (AISTATE *)NuListGetHead(&aiscript->states); aistate != NULL;
             aistate = (AISTATE *)NuListGetNext(&aiscript->states, &aistate->lnk)) {
            for (aicondition = (AICONDITION *)NuListGetHead(&aistate->conditions); aicondition != NULL;
                 aicondition = (AICONDITION *)NuListGetNext(&aistate->conditions, &aicondition->lnk)) {
                if (aicondition->conditiondef->init != NULL) {
                    aicondition->varg = aicondition->conditiondef->init(aisys, aicondition->arg);
                }
            }
        }
        aiscript->base = AIStateFind("Base", aiscript);
        AIScriptFindRefScripts(aisys, aiscript);
    }
}

/* Step to the next action of the current state; 1 unless there's no processor. */
// FUNCTION: BIONICLE 0x4d2570
static int AIScriptNextAction(AISCRIPTPROCESS *processor) {
    NULISTLNK *lnk;

    if (processor != NULL) {
        if (processor->aiactionlnk != NULL) {
            lnk = NuListGetNext(&processor->aistate->actions, processor->aiactionlnk);
        } else {
            lnk = NuListGetHead(&processor->aistate->actions);
        }
        if (lnk != NULL) {
            processor->aiactionlnk = lnk;
            processor->firsttimeaction |= 1;
        } else {
            processor->aiactionlnk = NULL;
        }
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d25c0
void AIScriptSetState(AISCRIPTPROCESS *processor, AISTATE *aistate) {
    if (processor != NULL && aistate != NULL) {
        processor->aistate = aistate;
        processor->aiactionlnk = NULL;
        processor->new_aistate = NULL;
        processor->paramstack[0].firsttimestate = 1;
        AIScriptNextAction(processor);
    }
}

// FUNCTION: BIONICLE 0x4d25f0
int AIScriptSetStateByName(AISCRIPTPROCESS *processor, char *name) {
    AISTATE *aistate;

    if (name != NULL && processor != NULL && processor->aiscript != NULL) {
        aistate = AIStateFind(name, processor->aiscript);
        if (aistate != NULL) {
            AIScriptSetState(processor, aistate);
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d2630
void AIScriptProcessorInit(AISYS *aisys, AIPACKET *ai, AISCRIPTPROCESS *processor, AICREATURE *aicreat, char *scriptname, char *startstatename, int can_use_default_script, AISCRIPT *aiscript, AISTATE *startstate) {
    int i;

    if (processor != NULL) {
        if (aiscript != NULL || (aiscript = AIScriptFind(aisys, scriptname, can_use_default_script, 1, 1)) != NULL) {
            processor->aiscript = aiscript;
            processor->new_aistate = NULL;
            if (processor->base_aiscript == NULL) {
                processor->base_aiscript = aiscript;
            }
            if (aicreat != NULL) {
                for (i = 0; i != 4; i++) {
                    processor->scriptparams[i] = aicreat->scriptparams[i];
                }
                i = 0;
                do {
                    if ((((u64)2 << i) & aicreat->flags) == 0) {
                        processor->scriptparams[i] = aiscript->scriptparams[i].default_value;
                    }
                    i++;
                } while (i < 4);
            } else {
                for (i = 0; i != 4; i++) {
                    processor->scriptparams[i] = aiscript->scriptparams[i].default_value;
                }
            }
            if (startstate != NULL ||
                (startstatename != NULL && (startstate = AIStateFind(startstatename, aiscript)) != NULL) ||
                (processor->aiscript != NULL && (startstate = AIStateFind("Base", processor->aiscript)) != NULL)) {
                processor->paramstack[0].firsttimestate = 1;
                processor->new_aistate = NULL;
                processor->aiactionlnk = NULL;
                processor->aistate = startstate;
                AIScriptNextAction(processor);
            }
        }
        processor->interrupt_priority = 0;
        processor->interrupt_id = 0;
        processor->interrupt_timer = 0.0f;
        processor->interrupt_state = NULL;
        processor->returnToState = NULL;
    }
}

// FUNCTION: BIONICLE 0x4d2780
float AIParamToFloat(AISCRIPTPROCESS *processor, char *param) {
    char *c;
    int ix;

    if (param != NULL) {
        if (processor != NULL) {
            // STRING: BIONICLE 0x5cbda0
            c = NuStrIStr(param, "param");
            if (c != NULL) {
                ix = NuAToI(c);
                if (ix >= 0 && ix < 4) {
                    return processor->scriptparams[ix];
                }
            } else if (processor->aiscript != NULL) {
                for (ix = 0; ix < 4; ix++) {
                    if (processor->aiscript->scriptparams[ix].name != NULL &&
                        NuStrICmp(processor->aiscript->scriptparams[ix].name, param) == 0) {
                        return processor->scriptparams[ix];
                    }
                }
            }
        }
        return NuAToF(param);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2810
static int AiEvalExpressionNameLoopup(char *varname, float *f, int *i) {
    float param = 0.0f;

    // STRING: BIONICLE 0x5dac40
    if (NuStrICmp(varname, "Rand") == 0) {
        param = NuRandFloat();
    // STRING: BIONICLE 0x5cc188
    } else if (NuStrICmp(varname, "false") == 0) {
        param = 0.0f;
    // STRING: BIONICLE 0x5cc10c
    } else if (NuStrICmp(varname, "true") == 0) {
        param = 1.0f;
    } else if (GameParamToFloatFn == NULL ||
               !GameParamToFloatFn(AiEvalExpressionPacket, AiEvalExpressionProcessor, varname, &param)) {
        param = AIParamToFloat(AiEvalExpressionProcessor, varname);
    }
    if (f != NULL) {
        *f = param;
    }
    if (i != NULL) {
        *i = (int)param;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d28d0
float AIParamToFloatEx(AIPACKET *ai, AISCRIPTPROCESS *processor, char *param) {
    char *c;
    float val;

    for (c = param; *c != 0; c++) {
        if (*c < -0x2d || *c > '9' || *c == '/') {
            AiEvalExpressionProcessor = processor;
            AiEvalExpressionPacket = ai;
            val = NuRDPFVar(param, AiEvalExpressionNameLoopup);
            AiEvalExpressionProcessor = NULL;
            return val;
        }
    }
    return NuAToF(param);
}

typedef union uAlwaysTrue_u {
    float f;
    void *v;
} uAlwaysTrue;

/* True when the area (a bit per object id in its checks mask) contains the object. */
#define AREA_HAS(area, obj) ((((u64)1 << (obj)->objid) & (area)->checks) != 0)

// FUNCTION: BIONICLE 0x4d2940
COND(Timer) {
    return processor->script_timer;
}

// FUNCTION: BIONICLE 0x4d2950
COND(Random) {
    float result = NuRandFloat();

    return result;
}

// FUNCTION: BIONICLE 0x4d2960
CONDINIT(AlwaysTrueInit) {
    uAlwaysTrue res;

    res.f = 1.0f;
    if (arg != NULL && NuStrLen(arg) != 0) {
        res.f = NuAToF(arg);
    }
    return res.v;
}

// FUNCTION: BIONICLE 0x4d29a0
COND(AlwaysTrue) {
    uAlwaysTrue res;

    res.v = varg;
    return res.f;
}

// FUNCTION: BIONICLE 0x4d29b0
COND(LocatorRange) {
    NUVEC dp;
    AILOCATOR *locator;

    if (ai != NULL && ai->apiobj != NULL) {
        locator = (AILOCATOR *)varg;
        if (locator != NULL || (locator = ai->locator) != NULL) {
            return NuVecDist(&ai->aipos, &locator->pos, &dp);
        }
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d2a00
COND(LocatorRangeXZ) {
    NUVEC dp;
    AILOCATOR *locator;

    if (ai != NULL && ai->apiobj != NULL) {
        locator = (AILOCATOR *)varg;
        if (locator != NULL || (locator = ai->locator) != NULL) {
            return NuVecXZDist(&ai->aipos, &locator->pos, &dp);
        }
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d2a50
COND(LocatorRangeY) {
    AILOCATOR *locator;

    if (ai != NULL && ai->apiobj != NULL) {
        locator = (AILOCATOR *)varg;
        if (locator != NULL || (locator = ai->locator) != NULL) {
            return ai->apiobj->pos.y - locator->pos.y;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2a90
COND(GotLocator) {
    if (ai != NULL && ai->locator != NULL) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2ab0
COND(OnPath) {
    if (ai != NULL && ai->pathinfo.onpath) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2ad0
COND(PlayerOnPath) {
    if (aisys->player != NULL && aisys->player->ai->pathinfo.onpath) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2b00
COND(OpponentOnPath) {
    if (ai != NULL && ai->opponent != NULL && ai->opponent->ai->pathinfo.onpath) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2b30
COND(TimeOffPath) {
    if (ai != NULL) {
        return ai->time_off_path;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2b50
COND(CurrentLocatorIs) {
    if (varg != NULL && ai != NULL && ai->locator == varg) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2b80
COND(InTriggerArea) {
    AIAREA *area;

    if (ai != NULL && ai->apiobj != NULL) {
        area = (AIAREA *)varg;
        if (area != NULL || (area = ai->area) != NULL) {
            if (AREA_HAS(area, ai->apiobj)) {
                return 1.0f;
            }
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2bd0
COND(PlayerRange) {
    NUVEC dp;

    if (ai != NULL && ai->apiobj != NULL && aisys != NULL && aisys->player != NULL) {
        return NuVecDist(&aisys->player->pos, &ai->apiobj->pos, &dp);
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d2c20
COND(NearestPlayerRange) {
    float range = FLT_MAX;
    NUVEC dp;

    if (ai != NULL && ai->apiobj != NULL) {
        if (aisys != NULL) {
            if (aisys->player != NULL) {
                range = NuVecDistSqr(&aisys->player->pos, &ai->apiobj->pos, &dp);
            }
            if (aisys->player2 != NULL) {
                float r2 = NuVecDistSqr(&aisys->player2->pos, &ai->apiobj->pos, &dp);
                if (r2 < range) {
                    range = r2;
                }
            }
            if (range != FLT_MAX) {
                range = NuFsqrt(range);
            }
        }
    }
    return range;
}

// FUNCTION: BIONICLE 0x4d2cf0
COND(NearestPlayerXZRange) {
    float range = FLT_MAX;
    NUVEC dp;

    if (ai != NULL && ai->apiobj != NULL) {
        if (aisys != NULL) {
            if (aisys->player != NULL) {
                range = NuVecXZDistSqr(&aisys->player->pos, &ai->apiobj->pos, &dp);
            }
            if (aisys->player2 != NULL) {
                float r2 = NuVecXZDistSqr(&aisys->player2->pos, &ai->apiobj->pos, &dp);
                if (r2 < range) {
                    range = r2;
                }
            }
            if (range != FLT_MAX) {
                range = NuFsqrt(range);
            }
        }
    }
    return range;
}

// FUNCTION: BIONICLE 0x4d2dc0
CONDINIT(InLevelNodeInit) {
    if (aisys != NULL && aisys->aipathsys != NULL && aisys->aipathsys->npaths != 0) {
        return AIPathFindNode(aisys, aisys->aipathsys->levelpath, arg);
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d2df0
COND(InLevelNode) {
    if (ai != NULL && varg != NULL && aisys != NULL) {
        if (ai->insidenodeix == ((AIPATHNODE *)varg - aisys->aipathsys->levelpath->nodes)) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2e40
COND(PlayerInLevelNode) {
    if (aisys != NULL && aisys->player != NULL && varg != NULL) {
        if (aisys->player->ai->insidenodeix == ((AIPATHNODE *)varg - aisys->aipathsys->levelpath->nodes)) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2ea0
COND(EitherPlayerInLevelNode) {
    if (aisys != NULL && varg != NULL) {
        if ((aisys->player != NULL &&
             aisys->player->ai->insidenodeix == ((AIPATHNODE *)varg - aisys->aipathsys->levelpath->nodes)) ||
            (aisys->player2 != NULL &&
             aisys->player2->ai->insidenodeix == ((AIPATHNODE *)varg - aisys->aipathsys->levelpath->nodes))) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2f40
COND(NodeRange) {
    NUVEC dp;

    if (ai != NULL && ai->apiobj != NULL && varg != NULL) {
        return NuVecDist(&((AIPATHNODE *)varg)->p, &ai->apiobj->pos, &dp);
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d2f80
COND(GotTriggerArea) {
    if (ai != NULL && ai->area != NULL) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d2fa0
void *Condition_TriggerAreaInit(AISYS *aisys, char *arg) {
    if (arg != NULL) {
        return AISysFindArea(aisys, arg);
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d2fc0
COND(PlayerInTriggerArea) {
    AIAREA *area;

    if (aisys != NULL && aisys->player != NULL) {
        area = (AIAREA *)varg;
        if (area != NULL || (ai != NULL && (area = ai->area) != NULL)) {
            if (AREA_HAS(area, aisys->player)) {
                return 1.0f;
            }
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3020
COND(Player2InTriggerArea) {
    AIAREA *area;

    if (aisys != NULL && aisys->player2 != NULL) {
        area = (AIAREA *)varg;
        if (area != NULL || (ai != NULL && (area = ai->area) != NULL)) {
            if (AREA_HAS(area, aisys->player2)) {
                return 1.0f;
            }
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3080
COND(EitherPlayerInTriggerArea) {
    AIAREA *area;

    if (aisys != NULL) {
        area = (AIAREA *)varg;
        if (area != NULL || (ai != NULL && (area = ai->area) != NULL)) {
            if ((aisys->player != NULL && AREA_HAS(area, aisys->player)) ||
                (aisys->player2 != NULL && AREA_HAS(area, aisys->player2))) {
                return 1.0f;
            }
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3110
COND(BaddyInTriggerArea) {
    AIAREA *area = (AIAREA *)varg;

    if (area != NULL || (ai != NULL && (area = ai->area) != NULL)) {
        if (area->flags & 4) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3140
COND(GoodyInTriggerArea) {
    AIAREA *area = (AIAREA *)varg;

    if (area != NULL || (ai != NULL && (area = ai->area) != NULL)) {
        if (area->flags & 2) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3170
COND(OpponentInTriggerArea) {
    AIAREA *area;

    if (ai != NULL && ai->opponent != NULL && ai->apiobj != NULL) {
        area = (AIAREA *)varg;
        if (area != NULL || (area = ai->area) != NULL) {
            if (AREA_HAS(area, ai->opponent)) {
                return 1.0f;
            }
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d31d0
COND(GotOpponent) {
    if (ai != NULL && ai->opponent != NULL) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d31f0
COND(OpponentIsAThreat) {
    if (ai != NULL && ai->opponent != NULL && ai->opponent_is_threat) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3220
COND(OpponentOnSamePath) {
    if (ai != NULL && ai->opponent != NULL && ai->pathinfo.path != NULL && ai->opponent->ai != NULL &&
        ai->pathinfo.path == ai->opponent->ai->pathinfo.path) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3260
COND(OpponentRange) {
    if (ai != NULL && ai->opponent != NULL) {
        return ai->opponent_rng;
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d3280
COND(NearestOpponentRange) {
    if (ai != NULL && ai->nearest_opponent != NULL) {
        return ai->nearest_opponent_range;
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d32a0
COND(YawToOpponent) {
    NUVEC dp;

    if (ai != NULL && ai->opponent != NULL) {
        dp.x = ai->opponent->pos.x - ai->apiobj->pos.x;
        dp.z = ai->opponent->pos.z - ai->apiobj->pos.z;
        NuVecRotateY(&dp, &dp, -ai->apiobj->yrot);
        return (float)NuAtan2D(dp.x, dp.z) * (360.0f / 65536.0f);
    }
    return -180.0f;
}

// FUNCTION: BIONICLE 0x4d3320
COND(OpponentBelow) {
    if (ai != NULL && ai->opponent != NULL && ai->apiobj->pos.y - 0.1f > ai->opponent->pos.y) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3360
COND(OriginRange) {
    NUVEC dp;
    AICREATURE *aicreat;

    if (ai != NULL && ai->apiobj != NULL && ai->creatdataix != 0xff && aisys != NULL) {
        aicreat = &aisys->creatures[ai->creatdataix];
        return NuVecDist(&ai->aipos, &aicreat->pos, &dp);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d33c0
COND(OpponentToOrigin) {
    NUVEC dp;
    AICREATURE *aicreat;

    if (aisys != NULL && ai != NULL && ai->opponent != NULL && ai->creatdataix != 0xff) {
        aicreat = &aisys->creatures[ai->creatdataix];
        return NuVecDist(&ai->opponent->pos, &aicreat->pos, &dp);
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d3420
COND(PlayerToOrigin) {
    NUVEC dp;
    AICREATURE *aicreat;

    if (aisys != NULL && ai != NULL && aisys->player != NULL && ai->creatdataix != 0xff) {
        aicreat = &aisys->creatures[ai->creatdataix];
        return NuVecDist(&aisys->player->pos, &aicreat->pos, &dp);
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d3480
CONDINIT(LocatorInit) {
    if (arg != NULL) {
        return AIPathFindLocator(aisys, arg);
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d34a0
COND(OpponentToLocator) {
    NUVEC dp;
    AILOCATOR *locator;

    if (ai != NULL && ai->opponent != NULL) {
        locator = (AILOCATOR *)varg;
        if (locator != NULL || (locator = ai->locator) != NULL) {
            return NuVecDist(&ai->opponent->pos, &locator->pos, &dp);
        }
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d34f0
COND(OpponentToLocatorXZ) {
    NUVEC dp;
    AILOCATOR *locator;

    if (ai != NULL && ai->opponent != NULL) {
        locator = (AILOCATOR *)varg;
        if (locator != NULL || (locator = ai->locator) != NULL) {
            return NuVecXZDist(&ai->opponent->pos, &locator->pos, &dp);
        }
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d3540
COND(OpponentToLocatorY) {
    AILOCATOR *locator;

    if (ai != NULL && ai->opponent != NULL) {
        locator = (AILOCATOR *)varg;
        if (locator != NULL || (locator = ai->locator) != NULL) {
            return ai->opponent->pos.y - locator->pos.y;
        }
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d3580
COND(PlayerToLocator) {
    NUVEC dp;
    AILOCATOR *locator;

    if (ai != NULL && aisys != NULL && aisys->player != NULL) {
        locator = (AILOCATOR *)varg;
        if (locator != NULL || (locator = ai->locator) != NULL) {
            return NuVecDist(&aisys->player->pos, &locator->pos, &dp);
        }
    }
    return FLT_MAX;
}

// FUNCTION: BIONICLE 0x4d35e0
COND(NearestPlayerToLocator) {
    float nearest = FLT_MAX;
    NUVEC dp;
    AILOCATOR *locator;

    if (ai != NULL) {
        if (aisys != NULL) {
            locator = (AILOCATOR *)varg;
            if (locator != NULL || (locator = ai->locator) != NULL) {
                if (aisys->player != NULL) {
                    nearest = NuVecDistSqr(&aisys->player->pos, &locator->pos, &dp);
                }
                if (aisys->player2 != NULL) {
                    float nearest2 = NuVecDistSqr(&aisys->player2->pos, &locator->pos, &dp);
                    if (nearest2 < nearest) {
                        nearest = nearest2;
                    }
                }
                if (nearest != FLT_MAX) {
                    nearest = NuFsqrt(nearest);
                }
            }
        }
    }
    return nearest;
}

// FUNCTION: BIONICLE 0x4d36b0
COND(PathBlocked) {
    if (ai != NULL && ai->stuck_path_cnx_blocked) {
        return 1.0f;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d36e0
COND(InterruptID) {
    if (processor != NULL) {
        return (float)processor->interrupt_id;
    }
    return -1.0f;
}

// FUNCTION: BIONICLE 0x4d3710
CONDINIT(IAmInit) {
    if (arg != NULL && GetNamedAPIObjectFn != NULL) {
        return GetNamedAPIObjectFn(aisys, arg);
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d3730
COND(IAm) {
    APIOBJECT *apiobj;

    if (ai != NULL && (apiobj = ai->apiobj) != NULL) {
        if (apiobj == varg || (apiobj->name != NULL && NuStrICmp(apiobj->name, arg) == 0)) {
            return 1.0f;
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3770
COND(StuckTime) {
    if (ai != NULL && ai->apiobj != NULL) {
        return ai->apiobj->stuck_time;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x4d3790
COND(Param) {
    return AIParamToFloatEx(ai, processor, arg);
}

// FUNCTION: BIONICLE 0x4d37b0
ACT(SetState) {
    if (init) {
        if (nparams != 0) {
            processor->new_aistate = AIStateFind(params[0], processor->aiscript);
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d37e0
ACT(ResetTimer) {
    float mintime = 0.0f;
    float maxtime = 0.0f;
    float time = 0.0f;
    char *c;
    int i;

    if (init) {
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cc27c
            if ((c = NuStrIStr(params[i], "mintime")) != NULL) {
                mintime = AIParamToFloatEx(ai, processor, c + 8);
            // STRING: BIONICLE 0x5cc274
            } else if ((c = NuStrIStr(params[i], "maxtime")) != NULL) {
                maxtime = AIParamToFloatEx(ai, processor, c + 8);
            // STRING: BIONICLE 0x5cc4a0
            } else if ((c = NuStrIStr(params[i], "time")) != NULL) {
                time = AIParamToFloatEx(ai, processor, c + 5);
            }
        }
        if (mintime == 0.0f && maxtime == 0.0f) {
            processor->script_timer = time;
        } else {
            processor->script_timer = (1.0f - NuRandFloat()) * mintime + NuRandFloat() * maxtime;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d3900
ACT(Idle) {
    int i = 0;
    int frames = 0;
    float mintime = 0.0f;
    float maxtime = 0.0f;
    char *c;

    if (init) {
        if (nparams > 0) {
            do {
                if ((c = NuStrIStr(params[i], "mintime")) != NULL) {
                    mintime = AIParamToFloatEx(ai, processor, c + NuStrLen("mintime") + 1);
                } else if ((c = NuStrIStr(params[i], "maxtime")) != NULL) {
                    maxtime = AIParamToFloatEx(ai, processor, c + NuStrLen("maxtime") + 1);
                // STRING: BIONICLE 0x5dac48
                } else if ((c = NuStrIStr(params[i], "frames")) != NULL) {
                    frames = (int)AIParamToFloatEx(ai, processor, c + NuStrLen("frames") + 1);
                } else {
                    processor->action_timer = AIParamToFloatEx(ai, processor, params[i]);
                }
                i++;
            } while (i < nparams);
            if (frames != 0) {
                if (frames >= 0) {
                    if (frames > 0xff) {
                        frames = 0xff;
                    }
                    processor->action_data1 = (unsigned char)frames;
                    return 0;
                }
                processor->action_data1 = 0;
                return 0;
            }
        }
        if (processor->action_timer == 0.0f && maxtime > mintime) {
            processor->action_timer = (maxtime - mintime) * NuRandFloat() + mintime;
            return 0;
        }
    } else {
        if (processor->action_data1 != 0) {
            processor->action_data1--;
            if (processor->action_data1 == 0) {
                return 1;
            }
        } else if (processor->action_timer > 0.0f) {
            dt = processor->action_timer - dt;
            processor->action_timer = dt;
            if (dt <= 0.0f) {
                processor->action_timer = 0.0f;
                return 1;
            }
        }
    }
    return 0;
}

/* Move apiobj towards tgtobj (flags: 1 follow along the path, 2 ignore the radius). */
// FUNCTION: BIONICLE 0x4d3af0
void FollowAPIObject(APIOBJECT *apiobj, APIOBJECT *tgtobj, unsigned char flags, float goalrange) {
    AIPACKET *ai;
    AIPACKET *tai;
    NUVEC *p;
    int mode;

    if ((flags & 1) != 0) {
        ai = apiobj->ai;
        if (ai->pathinfo.path == NULL || ai->pathinfo.path != (tai = tgtobj->ai)->pathinfo.path) {
            tai = tgtobj->ai;
            mode = AIMOVE_DIRECTLYTOWARDS;
            p = &tai->aipos;
            goto move;
        }
        if (((!tai->pathinfo.onpath && ai->pathinfo.cnx == tai->pathinfo.cnx) || ai->pathinfo.cnx == NULL) ||
            (tai->pathinfo.cnx == NULL || ai->special_route_cannot_reach_destination ||
             (ai->pathinfo.path->routes[ai->pathinfo.cnx->ix[0]][tai->pathinfo.cnx->ix[0]] == 0xff &&
              ai->pathinfo.cnx->ix[0] != tai->pathinfo.cnx->ix[0]))) {
            mode = AIMOVE_DIRECTLYTOWARDS;
            p = &tai->aipos;
            goto move;
        }
    } else {
        tai = tgtobj->ai;
    }
    mode = AIMOVE_TOWARDS;
    p = &tai->pathpos;
move:
    AIMoveInstruction(apiobj->ai, p, (flags & 2) ? 0.0f : tai->mover, &tai->pathinfo, mode, goalrange);
}

// FUNCTION: BIONICLE 0x4d3bf0
ACT(FollowOpponent) {
    int i;
    APIOBJECT *opp;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                // STRING: BIONICLE 0x5cc6cc
                if (NuStrICmp(params[i], "ignore_radius") == 0) {
                    processor->action_data1 |= 2;
                // STRING: BIONICLE 0x5cc6bc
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
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d3cd0
ACT(FollowPlayer) {
    int i;
    APIOBJECT *player;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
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
    player = aisys->player;
    if (player != NULL && player->ai != NULL) {
        FollowAPIObject(ai->apiobj, player, processor->action_data1, ai->goalrange);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d3db0
ACT(SetCircleDirection) {
    int i;

    if (ai != NULL && ai->apiobj != NULL && init && nparams != 0) {
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5dac68
            if (NuStrICmp(params[i], "Clockwise") == 0) {
                ai->clockwise = 1;
            // STRING: BIONICLE 0x5dac58
            } else if (NuStrICmp(params[i], "AntiClockwise") == 0) {
                ai->clockwise = 0;
            // STRING: BIONICLE 0x5dac50
            } else if (NuStrICmp(params[i], "Reverse") == 0) {
                ai->clockwise ^= 1;
            } else if (NuStrICmp(params[i], "Random") == 0) {
                if (NuRandFloat() > 0.5f) {
                    ai->clockwise = 1;
                } else {
                    ai->clockwise = 0;
                }
            }
        }
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d3ec0
ACT(Circle) {
    int i;
    char *c;
    NUVEC dp;
    NUVEC *p;
    AIPATHINFO *pathinfo;
    AICREATURE *aicreat;
    AILOCATOR *locator;

    if (ai != NULL && aisys != NULL && aisys->player != NULL) {
        if (init) {
            for (i = 0; i < nparams; i++) {
                if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                    // STRING: BIONICLE 0x5dacb8
                    if (NuStrICmp(params[i], "ANTICLOCKWISE") == 0) {
                        ai->clockwise = 0;
                    // STRING: BIONICLE 0x5dacac
                    } else if (NuStrICmp(params[i], "CLOCKWISE") == 0) {
                        ai->clockwise = 1;
                    // STRING: BIONICLE 0x5daca4
                    } else if (NuStrICmp(params[i], "REVERSE") == 0) {
                        ai->clockwise ^= 1;
                    // STRING: BIONICLE 0x5dac9c
                    } else if (NuStrICmp(params[i], "facing") == 0) {
                        processor->action_data1 |= 1;
                    // STRING: BIONICLE 0x5dac90
                    } else if (NuStrICmp(params[i], "currentdist") == 0) {
                        processor->action_data1 |= 4;
                    // STRING: BIONICLE 0x5cc458
                    } else if ((c = NuStrIStr(params[i], "locator=")) != NULL) {
                        processor->action_data3 = AIPathFindLocator(aisys, c + 8);
                        if (processor->action_data3 != NULL) {
                            processor->action_data1 |= 0x10;
                        }
                    // STRING: BIONICLE 0x5dac7c
                    } else if (NuStrIStr(params[i], "current_position") != NULL) {
                        processor->action_data1 |= 8;
                        processor->action_pos = ai->aipos;
                    // STRING: BIONICLE 0x5dac74
                    } else if (NuStrICmp(params[i], "origin") == 0) {
                        if (ai->creatdataix != 0xff) {
                            processor->action_data1 |= 0x20;
                        }
                    } else {
                        ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                    }
                }
            }
            if ((processor->action_data1 & 0x38) == 0) {
                processor->action_data1 |= 8;
                processor->action_pos = ai->aipos;
            }
        }
        if (processor->action_data1 & 8) {
            pathinfo = &ai->pathinfo;
            p = &processor->action_pos;
        } else if (processor->action_data1 & 0x10) {
            locator = (AILOCATOR *)processor->action_data3;
            pathinfo = &locator->pathinfo;
            p = &locator->pos;
        } else if (processor->action_data1 & 0x20) {
            aicreat = &aisys->creatures[ai->creatdataix];
            pathinfo = &aicreat->pathinfo;
            p = &aicreat->pos;
        } else {
            return 0;
        }
        if (pathinfo != NULL && p != NULL) {
            if (processor->action_data1 & 4) {
                ai->goalrange = NuVecXZDist(&ai->aipos, p, &dp);
            }
            AIMoveInstruction(ai, p, 0.0f, pathinfo, AIMOVE_CIRCLE, ai->goalrange);
            if (processor->action_data1 & 1) {
                ai->facepos = p;
            }
        }
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d4160
ACT(CirclePlayer) {
    int i;
    NUVEC dp;
    NUVEC *p;

    if (ai != NULL && aisys != NULL && aisys->player != NULL) {
        if (init) {
            for (i = 0; i < nparams; i++) {
                if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                    if (NuStrICmp(params[i], "ANTICLOCKWISE") == 0) {
                        ai->clockwise = 0;
                    } else if (NuStrICmp(params[i], "CLOCKWISE") == 0) {
                        ai->clockwise = 1;
                    } else if (NuStrICmp(params[i], "REVERSE") == 0) {
                        ai->clockwise ^= 1;
                    } else if (NuStrICmp(params[i], "facing") == 0) {
                        processor->action_data1 |= 1;
                    } else if (NuStrICmp(params[i], "can_go_off_path") == 0) {
                        processor->action_data1 |= 2;
                    } else if (NuStrICmp(params[i], "currentdist") == 0) {
                        processor->action_data1 |= 4;
                    } else {
                        ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                    }
                }
            }
        }
        if (aisys->player != NULL) {
            if (processor->action_data1 & 4) {
                ai->goalrange = NuVecXZDist(&ai->aipos, &aisys->player->ai->pathpos, &dp);
            }
            if (processor->action_data1 & 2) {
                p = &aisys->player->ai->aipos;
            } else {
                p = &aisys->player->ai->pathpos;
            }
            AIMoveInstruction(ai, p, aisys->player->ai->mover, &aisys->player->ai->pathinfo, AIMOVE_CIRCLE, ai->goalrange);
            if (processor->action_data1 & 1) {
                ai->facepos = p;
            }
        }
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d4370
ACT(CircleOpponent) {
    int i;
    NUVEC dp;
    NUVEC *p;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                if (NuStrICmp(params[i], "ANTICLOCKWISE") == 0) {
                    ai->clockwise = 0;
                } else if (NuStrICmp(params[i], "CLOCKWISE") == 0) {
                    ai->clockwise = 1;
                } else if (NuStrICmp(params[i], "REVERSE") == 0) {
                    ai->clockwise ^= 1;
                // STRING: BIONICLE 0x5dacc8
                } else if (NuStrICmp(params[i], "RANDOM") == 0) {
                    if (NuRandFloat() < 0.5f) {
                        ai->clockwise = 0;
                    } else {
                        ai->clockwise = 1;
                    }
                } else if (NuStrICmp(params[i], "facing") == 0) {
                    processor->action_data1 |= 1;
                } else if (NuStrICmp(params[i], "can_go_off_path") == 0) {
                    processor->action_data1 |= 2;
                } else if (NuStrICmp(params[i], "currentdist") == 0) {
                    processor->action_data1 |= 4;
                } else {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                }
            }
        }
    }
    if (ai->opponent != NULL && ai->opponent->ai != NULL) {
        if (processor->action_data1 & 4) {
            ai->goalrange = NuVecXZDist(&ai->aipos, &ai->opponent->ai->pathpos, &dp);
        }
        if (processor->action_data1 & 2) {
            p = &ai->opponent->ai->aipos;
        } else {
            p = &ai->opponent->ai->pathpos;
        }
        AIMoveInstruction(ai, p, ai->opponent->ai->mover, &ai->opponent->ai->pathinfo, AIMOVE_CIRCLE, ai->goalrange);
        if (processor->action_data1 & 1) {
            ai->facepos = p;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d45b0
ACT(MoveAwayFromOpponent) {
    int i;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                // STRING: BIONICLE 0x5dacd0
                if (NuStrICmp(params[i], "face") == 0) {
                    processor->action_data1 = 1;
                } else {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                }
            }
        }
    }
    if (ai->opponent != NULL && ai->opponent->ai != NULL) {
        AIMoveInstruction(ai, &ai->opponent->ai->pathpos, ai->opponent->ai->mover, &ai->opponent->ai->pathinfo, AIMOVE_RETREAT, ai->goalrange);
        if (processor->action_data1 != 0) {
            ai->facepos = &ai->opponent->pos;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d4690
ACT(MoveAwayFromPlayer) {
    int i;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                if (NuStrICmp(params[i], "face") == 0) {
                    processor->action_data1 = 1;
                } else {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                }
            }
        }
    }
    if (aisys->player != NULL) {
        AIMoveInstruction(ai, &aisys->player->ai->pathpos, aisys->player->ai->mover, &aisys->player->ai->pathinfo, AIMOVE_RETREAT, ai->goalrange);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d4760
ACT(MoveAwayFromPlayer2) {
    int i;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        for (i = 0; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                if (NuStrICmp(params[i], "face") == 0) {
                    processor->action_data1 = 1;
                } else {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                }
            }
        }
    }
    if (aisys->player2 != NULL) {
        AIMoveInstruction(ai, &aisys->player2->ai->pathpos, aisys->player2->ai->mover, &aisys->player2->ai->pathinfo, AIMOVE_RETREAT, ai->goalrange);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d4830
ACT(RetreatFromOpponent) {
    int i;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        i = 0;
        ai->goalrange = 1.0f;
        if (nparams > 0) {
            do {
                if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                }
                i++;
            } while (i < nparams);
        }
    }
    if (ai->opponent != NULL && ai->opponent->ai != NULL) {
        AIMoveInstruction(ai, &ai->opponent->ai->pathpos, ai->opponent->ai->mover, &ai->opponent->ai->pathinfo, AIMOVE_RETREAT, ai->goalrange);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d48f0
ACT(RetreatFromNearestOpponent) {
    int i;
    AIPACKET *oai;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        i = 0;
        ai->goalrange = 1.0f;
        if (nparams > 0) {
            do {
                if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                    ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                }
                i++;
            } while (i < nparams);
        }
    }
    if (ai->nearest_opponent != NULL) {
        oai = ai->nearest_opponent->ai;
        AIMoveInstruction(ai, &oai->pathpos, oai->mover, &oai->pathinfo, AIMOVE_RETREAT, ai->goalrange);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d49a0
ACT(FacePlayer) {
    float mintime = 0.0f;
    float maxtime = 0.0f;
    char *c;
    int i = 0;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        if (nparams > 0) {
            do {
                if ((c = NuStrIStr(params[i], "mintime")) != NULL) {
                    mintime = AIParamToFloatEx(ai, processor, c + 8);
                } else if ((c = NuStrIStr(params[i], "maxtime")) != NULL) {
                    maxtime = AIParamToFloatEx(ai, processor, c + 8);
                } else {
                    processor->action_timer = AIParamToFloatEx(ai, processor, params[i]);
                }
                i++;
            } while (i < nparams);
        }
        if (processor->action_timer == 0.0f && maxtime > mintime) {
            processor->action_timer = (maxtime - mintime) * NuRandFloat() + mintime;
        }
    }
    if (aisys->player != NULL) {
        ai->facepos = &aisys->player->pos;
    }
    if (processor->action_timer > 0.0f) {
        processor->action_timer -= dt;
        if (processor->action_timer <= 0.0f) {
            processor->action_timer = 0.0f;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d4b00
ACT(FaceOpponent) {
    float mintime = 0.0f;
    float maxtime = 0.0f;
    NUVEC dp;
    char *c;
    int i;
    APIOBJECT *opp;

    if (ai == NULL) {
        return 1;
    }
    if (init) {
        processor->action_data1 = 0;
        i = 0;
        if (nparams > 0) {
            do {
                if ((c = NuStrIStr(params[i], "mintime")) != NULL) {
                    mintime = AIParamToFloatEx(ai, processor, c + 8);
                } else if ((c = NuStrIStr(params[i], "maxtime")) != NULL) {
                    maxtime = AIParamToFloatEx(ai, processor, c + 8);
                // STRING: BIONICLE 0x5dacd8
                } else if ((c = NuStrIStr(params[i], "faceoffset")) != NULL) {
                    processor->action_data4 = AIParamToFloatEx(ai, processor, c + 11);
                } else {
                    processor->action_timer = AIParamToFloatEx(ai, processor, params[i]);
                }
                i++;
            } while (i < nparams);
        }
        if (processor->action_timer == 0.0f && maxtime > mintime) {
            processor->action_timer = (maxtime - mintime) * NuRandFloat() + mintime;
        }
    }
    opp = ai->opponent;
    if (opp != NULL && opp->ai != NULL) {
        if (processor->action_data4 == 0.0f) {
            ai->facepos = &opp->pos;
        } else {
            dp.x = opp->pos.z - ai->apiobj->pos.z;
            dp.z = ai->apiobj->pos.x - opp->pos.x;
            dp.y = 0.0f;
            NuVecNorm(&dp, &dp);
            processor->action_pos.x = dp.x * processor->action_data4 + ai->opponent->pos.x;
            processor->action_pos.y = ai->opponent->pos.y;
            processor->action_pos.z = dp.z * processor->action_data4 + ai->opponent->pos.z;
            ai->facepos = &processor->action_pos;
        }
    }
    if (processor->action_timer > 0.0f) {
        processor->action_timer -= dt;
        if (processor->action_timer <= 0.0f) {
            processor->action_timer = 0.0f;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d4d20
ACT(FaceLocator) {
    int i;
    char *c;

    if (ai != NULL && ai->apiobj != NULL && ai->apiobj->objptr != NULL && ai->pathinfo.path != NULL &&
        ai->pathinfo.cnx != NULL) {
        if (init) {
            processor->action_data1 = 0;
            processor->action_data3 = ai->locator;
            if (nparams != 0) {
                i = 0;
                if (nparams > 0) {
                    do {
                        if ((AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) &&
                            (c = NuStrIStr(params[i], "name")) != NULL) {
                            i++;
                            processor->action_data3 = AIPathFindLocator(aisys, c + 5);
                        }
                        i++;
                    } while (i < nparams);
                }
            }
        }
        if (processor->action_data3 != NULL) {
            ai->facepos = &((AILOCATOR *)processor->action_data3)->pos;
        } else {
            return 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d4e00
ACT(IgnoreWallSplines) {
    int i;

    if (ai == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->ignore_wallsplines |= 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->ignore_wallsplines = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d4e70
ACT(CheckWallSplines) {
    int i;

    if (ai == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->check_wallsplines |= 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->check_wallsplines = 0;
            }
            i++;
        } while (i < nparams);
    }
    if (ai->check_wallsplines) {
        ai->ignore_wallsplines |= 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d4ef0
ACT(NoTerrain) {
    int i;

    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->apiobj->no_terrain = 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->no_terrain = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d4f60
ACT(NoLosCheck) {
    int i;

    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->apiobj->dont_check_los = 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->dont_check_los = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d4fe0
ACT(FlatTerrain) {
    int i;

    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->apiobj->flat_terrain = 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->flat_terrain = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5050
ACT(ShadowTerrain) {
    int i;

    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->apiobj->shadow_terrain = 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->shadow_terrain = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d50c0
ACT(DontUseShadowTerrain) {
    int i;

    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->apiobj->dont_use_shadow_terrain = 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->dont_use_shadow_terrain = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5130
ACT(DontPush) {
    int i;

    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->apiobj->dontpush = 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->dontpush = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d51a0
ACT(CanSeeBehind) {
    int i;

    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->apiobj->can_see_behind = 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->can_see_behind = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5220
ACT(RequiresLOS) {
    int i;

    if (ai == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->requires_los = 1;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->requires_los = 0;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5290
ACT(SetFullPathSearch) {
    int i;

    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    i = 0;
    ai->apiobj->full_path_search_off = 0;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->full_path_search_off = 1;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5310
ACT(SetViewDistance) {
    APIOBJECT *apiobj;

    if (ai == NULL || (apiobj = ai->apiobj) == NULL || !init) {
        return 1;
    }
    if (ai->creatdataix != 0xff) {
        apiobj->viewdistance = aisys->creatures[ai->creatdataix].viewdistance;
    } else if (GetViewRangeFn != NULL) {
        ai->apiobj->viewdistance = GetViewRangeFn(apiobj->id);
    } else {
        apiobj->viewdistance = 1.0f;
    }
    if (nparams != 0 && NuStrICmp(params[0], "default") != 0) {
        ai->apiobj->viewdistance = AIParamToFloatEx(ai, processor, params[0]);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d53d0
ACT(SetMinViewHeight) {
    APIOBJECT *apiobj;

    if (ai == NULL || (apiobj = ai->apiobj) == NULL || !init) {
        return 1;
    }
    if (ai->creatdataix != 0xff) {
        apiobj->minviewheight = aisys->creatures[ai->creatdataix].minviewheight;
    } else if (GetMinViewHeightFn != NULL) {
        ai->apiobj->minviewheight = GetMinViewHeightFn(apiobj->id);
    } else {
        apiobj->minviewheight = 1.0f;
    }
    if (nparams != 0 && NuStrICmp(params[0], "default") != 0) {
        ai->apiobj->minviewheight = AIParamToFloatEx(ai, processor, params[0]);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5490
ACT(SetMaxViewHeight) {
    APIOBJECT *apiobj;

    if (ai == NULL || (apiobj = ai->apiobj) == NULL || !init) {
        return 1;
    }
    if (ai->creatdataix != 0xff) {
        apiobj->maxviewheight = aisys->creatures[ai->creatdataix].maxviewheight;
    } else if (GetMaxViewHeightFn != NULL) {
        ai->apiobj->maxviewheight = GetMaxViewHeightFn(apiobj->id);
    } else {
        apiobj->maxviewheight = 1.0f;
    }
    if (nparams != 0 && NuStrICmp(params[0], "default") != 0) {
        ai->apiobj->maxviewheight = AIParamToFloatEx(ai, processor, params[0]);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5550
ACT(SetHearDistance) {
    APIOBJECT *apiobj;

    if (ai == NULL || (apiobj = ai->apiobj) == NULL || !init) {
        return 1;
    }
    if (ai->creatdataix != 0xff) {
        apiobj->heardistance = aisys->creatures[ai->creatdataix].heardistance;
    } else if (GetHearDistanceFn != NULL) {
        ai->apiobj->heardistance = GetHearDistanceFn(apiobj->id);
    } else {
        apiobj->heardistance = 1.0f;
    }
    if (nparams != 0 && NuStrICmp(params[0], "default") != 0) {
        ai->apiobj->heardistance = AIParamToFloatEx(ai, processor, params[0]);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5610
ACT(SetMoveRadius) {
    if (ai == NULL || ai->apiobj == NULL || !init) {
        return 1;
    }
    ai->mover = ai->apiobj->RADIUS + ai->apiobj->RADIUS;
    if (nparams != 0 && NuStrICmp(params[0], "default") != 0) {
        ai->mover = AIParamToFloatEx(ai, processor, params[0]);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5680
ACT(GoToNode) {
    AIPATHNODE *node;
    AIPATH *path;
    AIPATHNODE *nodes;
    int i;
    float dist;
    NUVEC dp;

    if (ai == NULL || ai->apiobj == NULL || ai->pathinfo.path == NULL || ai->pathinfo.cnx == NULL) {
        return 1;
    }
    if (init) {
        if (nparams == 0) {
            return 0;
        }
        for (i = 1; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
            }
        }
        node = AIPathFindNode(aisys, ai->pathinfo.path, params[0]);
        processor->action_data3 = node;
        if (node != NULL && node->ncnx != 0) {
            path = ai->pathinfo.path;
            nodes = path->nodes;
            processor->action_pathinfo.path = path;
            processor->action_pathinfo.cnx = node->cnxs[0];
            if (processor->action_pathinfo.cnx->ix[0] == node - nodes) {
                processor->action_pathinfo.dist = 0.0f;
            } else {
                processor->action_pathinfo.dist = 1.0f;
            }
            processor->action_pathinfo.onpath |= 1;
            processor->action_pathinfo.dir = 0;
            processor->action_pathinfo.width = 0.0f;
            AIMoveInstruction(ai, &node->p, 0.0f, &processor->action_pathinfo, AIMOVE_TOWARDS, ai->goalrange);
            return 0;
        }
    } else {
        node = (AIPATHNODE *)processor->action_data3;
        if (node == NULL) {
            return 1;
        }
        dist = NuVecXZDistSqr(&ai->aipos, &node->p, &dp);
        AIMoveInstruction(ai, &node->p, 0.0f, &processor->action_pathinfo, AIMOVE_TOWARDS, ai->goalrange);
        if (!(dist < node->r2)) {
            return 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5850
ACT(GoToNodeRandom) {
    AIPATHNODE *node;
    AIPATH *path;
    AIPATHNODE *nodes;
    int i;
    float dist;
    NUVEC dp;

    if (ai == NULL || ai->apiobj == NULL || ai->pathinfo.path == NULL || ai->pathinfo.cnx == NULL) {
        return 1;
    }
    if (init) {
        if (nparams == 0) {
            return 0;
        }
        i = (int)(NuRandFloat() * (float)nparams);
        if (i >= nparams) {
            i = nparams - 1;
        }
        node = AIPathFindNode(aisys, ai->pathinfo.path, params[i]);
        processor->action_data3 = node;
        if (node != NULL && node->ncnx != 0) {
            path = ai->pathinfo.path;
            nodes = path->nodes;
            processor->action_pathinfo.path = path;
            processor->action_pathinfo.cnx = node->cnxs[0];
            if (processor->action_pathinfo.cnx->ix[0] == node - nodes) {
                processor->action_pathinfo.dist = 0.0f;
            } else {
                processor->action_pathinfo.dist = 1.0f;
            }
            processor->action_pathinfo.onpath |= 1;
            processor->action_pathinfo.dir = 0;
            processor->action_pathinfo.width = 0.0f;
            AIMoveInstruction(ai, &node->p, 0.0f, &processor->action_pathinfo, AIMOVE_TOWARDS, ai->goalrange);
            return 0;
        }
    } else {
        node = (AIPATHNODE *)processor->action_data3;
        if (node == NULL) {
            return 1;
        }
        dist = NuVecXZDistSqr(&ai->aipos, &node->p, &dp);
        AIMoveInstruction(ai, &node->p, 0.0f, &processor->action_pathinfo, AIMOVE_TOWARDS, ai->goalrange);
        if (!(dist < node->r2)) {
            return 0;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5a00
ACT(GoToOrigin) {
    int i = 0;
    float mintime = 0.0f;
    float maxtime = 0.0f;
    char *c;
    AICREATURE *aicreat;
    NUVEC dp;
    float dist;
    float r;
    NUVEC *v;

    if (ai == NULL || ai->apiobj == NULL || ai->pathinfo.path == NULL || ai->pathinfo.cnx == NULL ||
        (ai->apiobj->flags & 0x400) == 0 || ai->creatdataix == 0xff) {
        return 1;
    }
    aicreat = &aisys->creatures[ai->creatdataix];
    if (init) {
        ai->goalrange = 0.2f;
        if (nparams != 0 && nparams > 0) {
            do {
                if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                    // STRING: BIONICLE 0x5cc284
                    if ((c = NuStrIStr(params[i], "waittime")) != NULL) {
                        processor->action_timer = AIParamToFloatEx(ai, processor, c + NuStrLen("waittime") + 1);
                    } else if ((c = NuStrIStr(params[i], "mintime")) != NULL) {
                        mintime = AIParamToFloatEx(ai, processor, c + NuStrLen("mintime") + 1);
                    } else if ((c = NuStrIStr(params[i], "maxtime")) != NULL) {
                        maxtime = AIParamToFloatEx(ai, processor, c + NuStrLen("maxtime") + 1);
                    // STRING: BIONICLE 0x5cc250
                    } else if (NuStrICmp(params[i], "xz_rangecheck") == 0) {
                        processor->action_data2 = 1;
                    } else {
                        // STRING: BIONICLE 0x5dace4
                        if ((c = NuStrIStr(params[i], "goalrange")) != NULL) {
                            ai->goalrange = AIParamToFloatEx(ai, processor, c + NuStrLen("goalrange") + 1);
                        } else {
                            ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                        }
                    }
                }
                i++;
            } while (i < nparams);
        }
        if (processor->action_timer == 0.0f) {
            if (maxtime > mintime) {
                processor->action_timer = (maxtime - mintime) * NuRandFloat() + mintime;
            } else {
                processor->action_timer = 0.01f;
            }
        }
        AIMoveInstruction(ai, &aicreat->pos, 0.0f, &aicreat->pathinfo, AIMOVE_TOWARDS, ai->goalrange);
        v = &processor->action_pos;
        v->x = 0.0f;
        v->y = 0.0f;
        v->z = 1.0f;
        NuVecRotateY(v, v, aicreat->roty);
        NuVecAdd(v, v, &aicreat->pos);
    } else {
        v = &aicreat->pos;
        AIMoveInstruction(ai, v, 0.0f, &aicreat->pathinfo, AIMOVE_TOWARDS, ai->goalrange);
        if (processor->action_data2 != 0) {
            dist = NuVecXZDistSqr(&ai->aipos, v, &dp);
        } else {
            dist = NuVecDistSqr(&ai->aipos, v, &dp);
        }
        r = ai_moveradius + ai->goalrange;
        r = dt * ai->apiobj->xz_vel + r;
        if (dist < r * r) {
            ai->facepos = &processor->action_pos;
            if (processor->action_timer > 0.0f) {
                processor->action_timer -= dt;
                if (processor->action_timer < 0.0f) {
                    processor->action_timer = 0.0f;
                }
                return 0;
            }
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4d5da0
ACT(SetLocator) {
    char buf[64];
    int personal = 0;
    int indexed = 0;
    int random = 0;
    char *name = NULL;
    char *c;
    int i = 0;
    signed char id;

    if (ai != NULL && ai->apiobj != NULL && ai->apiobj->objptr != NULL && ai->pathinfo.path != NULL &&
        ai->pathinfo.cnx != NULL && init && (ai->locator = NULL, 0 < nparams)) {
        do {
            if ((c = NuStrIStr(params[i], "name")) != NULL) {
                name = c + 5;
            // STRING: BIONICLE 0x5cc298
            } else if (NuStrIStr(params[i], "personal") != NULL) {
                personal = 1;
            // STRING: BIONICLE 0x5cc290
            } else if (NuStrIStr(params[i], "indexed") != NULL) {
                indexed = 1;
            // STRING: BIONICLE 0x5cc1dc
            } else if ((c = NuStrIStr(params[i], "random")) != NULL) {
                random = (int)AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c + 7);
            }
            i++;
        } while (i < nparams);
        if (name != NULL) {
            if (indexed == 0 || (id = ai->apiobj->player_id) == -1) {
                if (personal == 0 || ai->apiobj->name == NULL) {
                    if (random == 0) {
                        sprintf(buf, name);
                    } else {
                        // STRING: BIONICLE 0x5cc238
                        sprintf(buf, "%s_%d", name, NuRand(NULL) % random);
                    }
                } else {
                    // STRING: BIONICLE 0x5cc230
                    sprintf(buf, "%s_%s", name, ai->apiobj->name);
                }
            } else {
                sprintf(buf, "%s_%d", name, (int)id);
            }
            ai->locator = AIPathFindLocator(aisys, buf);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d5f90
ACT(SetRespawnLocator) {
    AILOCATOR *locators[32];
    int n;
    int i;
    char *c;

    if (ai != NULL && ai->apiobj != NULL && ai->apiobj->objptr != NULL && init) {
        ai->respawn_locator = ai->locator;
        n = 0;
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5cbf00
            if ((c = NuStrIStr(params[i], "locator")) != NULL && n < 32) {
                locators[n] = AIPathFindLocator(aisys, c + 8);
                if (locators[n] != NULL) {
                    n++;
                }
            }
        }
        if (n != 0) {
            ai->respawn_locator = locators[NuRand(NULL) % n];
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d6070
ACT(GoToLocator) {
    char buf[64];
    int personal = 0;
    int indexed = 0;
    int random = 0;
    float mintime = 0.0f;
    float maxtime = 0.0f;
    float dist;
    float r;
    int i;
    char *c;
    signed char id;
    AILOCATOR *locator;
    NUVEC *p;
    NUVEC *v;
    NUVEC dp;
    int mode;

    if (ai == NULL || ai->apiobj == NULL || ai->apiobj->objptr == NULL || ai->pathinfo.path == NULL ||
        ai->pathinfo.cnx == NULL) {
        return 1;
    }
    if (init) {
        processor->action_data1 = 0;
        processor->action_data3 = ai->locator;
        if (nparams != 0 && 0 < nparams) {
            i = 0;
            do {
                if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                    if (NuStrIStr(params[i], "name") == NULL && NuStrIStr(params[i], "teleport") == NULL) {
                        if (NuStrIStr(params[i], "personal") != NULL) {
                            personal = 1;
                        } else if (NuStrIStr(params[i], "indexed") != NULL) {
                            indexed = 1;
                        } else if ((c = NuStrIStr(params[i], "random")) != NULL) {
                            random = (int)AIParamToFloatEx(ai, processor, c + NuStrLen("random") + 1);
                        } else if ((c = NuStrIStr(params[i], "waittime")) != NULL) {
                            processor->action_timer = AIParamToFloatEx(ai, processor, c + NuStrLen("waittime") + 1);
                        } else if ((c = NuStrIStr(params[i], "mintime")) != NULL) {
                            mintime = AIParamToFloatEx(ai, processor, c + NuStrLen("mintime") + 1);
                        } else if ((c = NuStrIStr(params[i], "maxtime")) != NULL) {
                            maxtime = AIParamToFloatEx(ai, processor, c + NuStrLen("maxtime") + 1);
                        } else if ((c = NuStrIStr(params[i], "goalrange")) != NULL) {
                            ai->goalrange = AIParamToFloatEx(ai, processor, c + NuStrLen("goalrange") + 1);
                        // STRING: BIONICLE 0x5cc260
                        } else if (NuStrICmp(params[i], "on_ground") == 0) {
                            processor->action_data1 |= 1;
                        } else if (NuStrICmp(params[i], "xz_rangecheck") == 0) {
                            processor->action_data1 |= 2;
                        // STRING: BIONICLE 0x5cc240
                        } else if (NuStrICmp(params[i], "face_opponent") == 0) {
                            processor->action_data1 |= 4;
                        // STRING: BIONICLE 0x5dad08
                        } else if (NuStrICmp(params[i], "ignore_path") == 0) {
                            processor->action_data1 |= 8;
                        // STRING: BIONICLE 0x5dacf0
                        } else if (NuStrICmp(params[i], "must_reach_destination") == 0) {
                            processor->action_data1 |= 0x10;
                        } else {
                            ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
                        }
                    } else {
                        i++;
                        if (i < nparams) {
                            if (indexed == 0 || (id = ai->apiobj->player_id) == -1) {
                                if (personal == 0 || ai->apiobj->name == NULL) {
                                    if (random == 0) {
                                        sprintf(buf, params[i]);
                                    } else {
                                        sprintf(buf, "%s_%d", params[i], NuRand(NULL) % random);
                                    }
                                } else {
                                    sprintf(buf, "%s_%s", params[i], ai->apiobj->name);
                                }
                            } else {
                                sprintf(buf, "%s_%d", params[i], (int)id);
                            }
                            processor->action_data3 = AIPathFindLocator(aisys, buf);
                        }
                        // STRING: BIONICLE 0x5cc2a4
                        if (NuStrIStr(params[i - 1], "teleport") != NULL) {
                            locator = (AILOCATOR *)processor->action_data3;
                            if (locator == NULL) {
                                return 1;
                            }
                            ai->apiobj->pos = locator->pos;
                            return 1;
                        }
                    }
                }
                i++;
            } while (i < nparams);
        }
        if (processor->action_timer == 0.0f) {
            if (maxtime > mintime) {
                processor->action_timer = (maxtime - mintime) * NuRandFloat() + mintime;
            } else {
                processor->action_timer = 0.01f;
            }
        }
        locator = (AILOCATOR *)processor->action_data3;
        if (locator != NULL) {
            p = &locator->pos;
            if ((processor->action_data1 & 8) == 0) {
                mode = AIMOVE_TOWARDS;
            } else {
                mode = AIMOVE_DIRECTLYTOWARDS;
            }
            AIMoveInstruction(ai, p, 0.0f, &locator->pathinfo, mode, ai->goalrange);
            v = &processor->action_pos;
            v->x = 0.0f;
            v->y = 0.0f;
            v->z = 1.0f;
            NuVecRotateY(v, v, locator->roty);
            NuVecAdd(v, v, p);
            return 0;
        }
    } else {
        locator = (AILOCATOR *)processor->action_data3;
        if (locator != NULL) {
            p = &locator->pos;
            if ((processor->action_data1 & 8) == 0) {
                mode = AIMOVE_TOWARDS;
            } else {
                mode = AIMOVE_DIRECTLYTOWARDS;
            }
            AIMoveInstruction(ai, p, 0.0f, &locator->pathinfo, mode, ai->goalrange);
            if ((processor->action_data1 & 4) && ai->opponent != NULL) {
                ai->facepos = &ai->opponent->pos;
            }
            if ((processor->action_data1 & 1) && ai->apiobj->ground == 0) {
                return 0;
            }
            if ((processor->action_data1 & 2) != 0) {
                dist = NuVecXZDistSqr(&ai->aipos, p, &dp);
            } else {
                dist = NuVecDistSqr(&ai->aipos, p, &dp);
            }
            r = dt * ai->apiobj->xz_vel + ai_moveradius + ai->goalrange;
            if (r * r <= dist) {
                if (!ai->stuck_path_cnx_blocked) {
                    return 0;
                }
                if ((processor->action_data1 & 0x10) == 0) {
                    return 0;
                }
                if (AIBigJumpToDestinationFn == NULL) {
                    return 0;
                }
                if (AIBigJumpToDestinationFn(ai->apiobj, p) == 0) {
                    return 0;
                }
            } else {
                if ((processor->action_data1 & 4) == 0 || ai->opponent == NULL) {
                    ai->facepos = &processor->action_pos;
                }
                if (processor->action_timer > 0.0f) {
                    processor->action_timer -= dt;
                    if (processor->action_timer >= 0.0f) {
                        return 0;
                    }
                    processor->action_timer = 0.0f;
                    return 0;
                }
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d6740
ACT(FollowPath) {
    float mintime = 0.0f;
    float maxtime = 0.0f;
    int i = 0;
    char *c;

    if (ai != NULL && ai->apiobj != NULL && ai->apiobj->objptr != NULL) {
        if (ai->pathinfo.path != NULL && ai->pathinfo.cnx != NULL) {
            if (init && (ai->nextcnx = NULL, 0 < nparams)) {
                do {
                    if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                        if ((c = NuStrIStr(params[i], "mintime")) != NULL) {
                            mintime = AIParamToFloatEx(ai, processor, c + 8);
                        } else if ((c = NuStrIStr(params[i], "maxtime")) != NULL) {
                            maxtime = AIParamToFloatEx(ai, processor, c + 8);
                        } else {
                            processor->action_timer = AIParamToFloatEx(ai, processor, params[i]);
                        }
                    }
                    i++;
                } while (i < nparams);
                if (maxtime > mintime) {
                    processor->action_timer = (1.0f - NuRandFloat()) * mintime + NuRandFloat() * maxtime;
                }
            }
            AIMoveInstruction(ai, NULL, 0.0f, NULL, AIMOVE_WANDER, ai->goalrange);
            if (processor->action_timer > 0.0f) {
                processor->action_timer -= dt;
                if (processor->action_timer <= 0.0f) {
                    return 1;
                }
            }
            return 0;
        }
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d68f0
ACT(MoveAwayFromNode) {
    AIPATHNODE *node;
    AIPATHNODE *nodes;
    NUVEC *p;
    NUVEC dp;
    float dist;
    int ix;
    int i;

    if (ai == NULL || ai->apiobj == NULL || ai->pathinfo.path == NULL || ai->pathinfo.cnx == NULL) {
        return 1;
    }
    if (init) {
        if (nparams == 0) {
            return 0;
        }
        for (i = 1; i < nparams; i++) {
            if (AIActionParseSpeedFn == NULL || !AIActionParseSpeedFn(params[i], &ai->speed)) {
                ai->goalrange = AIParamToFloatEx(ai, processor, params[i]);
            }
        }
        node = AIPathFindNode(aisys, ai->pathinfo.path, params[0]);
        processor->action_data3 = node;
        if (node != NULL && node->ncnx != 0) {
            nodes = ai->pathinfo.path->nodes;
            ix = node - nodes;
            AISysCharacterSetPath(ai, ai->pathinfo.path);
            processor->action_pathinfo.cnx = node->cnxs[0];
            if (processor->action_pathinfo.cnx->ix[0] == ix) {
                processor->action_pathinfo.dist = 0.0f;
            } else {
                processor->action_pathinfo.dist = 1.0f;
            }
            processor->action_pathinfo.onpath |= 1;
            processor->action_pathinfo.dir = 0;
            processor->action_pathinfo.width = 0.0f;
            p = &node->p;
        } else {
            return 1;
        }
    } else {
        node = (AIPATHNODE *)processor->action_data3;
        if (node == NULL) {
            return 1;
        }
        p = &node->p;
        dist = NuVecXZDistSqr(&ai->aipos, p, &dp);
        if (dist < node->r2) {
            return 1;
        }
    }
    AIMoveInstruction(ai, p, 0.0f, &processor->action_pathinfo, AIMOVE_RETREAT, ai->goalrange);
    return 0;
}

/* Block (or unblock) the connection from the node called from to the one called to. */
// FUNCTION: BIONICLE 0x4d6aa0
void AIPathBlockConnection(AIPATH *path, char *from, char *to, int block) {
    AIPATHNODE *fromnode;
    AIPATHNODE *tonode;
    AIPATHCNX *cnx;
    unsigned int tix;
    int dir;
    int i;

    if (path != NULL && from != NULL && to != NULL) {
        fromnode = AIPathFindNode(NULL, path, from);
        tonode = AIPathFindNode(NULL, path, to);
        if (fromnode != NULL && tonode != NULL) {
            tix = tonode - path->nodes;
            for (i = 0; i < fromnode->ncnx; i++) {
                if (fromnode->cnxs[i]->ix[0] == tix) {
                    dir = 1;
                    goto found;
                }
                if (fromnode->cnxs[i]->ix[1] == tix) {
                    dir = 0;
                    goto found;
                }
            }
            return;
        found:
            cnx = fromnode->cnxs[i];
            if (cnx != NULL) {
                if (block) {
                    cnx->flags[dir] |= 0x80000000;
                    return;
                }
                cnx->flags[dir] &= 0x7fffffff;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4d6b70
ACT(BlockPath) {
    char *from = NULL;
    char *to = NULL;
    int i = 0;
    int block = 1;
    int bothways = 0;
    char *c;

    if (aisys != NULL && aisys->aipathsys != NULL && aisys->aipathsys->npaths != 0 && init && 0 < nparams) {
        do {
            // STRING: BIONICLE 0x5dad1c
            if ((c = NuStrIStr(params[i], "from")) != NULL) {
                from = c + 5;
            // STRING: BIONICLE 0x5cc4ec
            } else if ((c = NuStrIStr(params[i], "to")) != NULL) {
                to = c + 3;
            // STRING: BIONICLE 0x5cc524
            } else if (NuStrICmp(params[i], "bothways") == 0) {
                bothways = 1;
            // STRING: BIONICLE 0x5dad14
            } else if (NuStrICmp(params[i], "FALSE") == 0) {
                block = 0;
            }
            i++;
        } while (i < nparams);
        if (from != NULL && to != NULL) {
            AIPathBlockConnection(aisys->aipathsys->levelpath, from, to, block);
            if (bothways) {
                AIPathBlockConnection(aisys->aipathsys->levelpath, to, from, block);
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d6c80
ACT(PathConnectionMaxLength) {
    int i = 0;
    char *from = NULL;
    char *to = NULL;
    float length = 0.0f;
    int dir = 0;
    char *c;
    AIPATHCNX *cnx;

    if (aisys != NULL && init && 0 < nparams) {
        do {
            if ((c = NuStrIStr(params[i], "from")) != NULL) {
                from = c + 5;
            } else if ((c = NuStrIStr(params[i], "to")) != NULL) {
                to = c + 3;
            // STRING: BIONICLE 0x5dad24
            } else if ((c = NuStrIStr(params[i], "length")) != NULL) {
                length = AIParamToFloatEx(ai, processor, c + 7);
            }
            i++;
        } while (i < nparams);
        if (from != NULL && to != NULL) {
            cnx = AIPAthFindPathCnx(aisys, aisys->aipathsys->levelpath, from, to, &dir);
            if (cnx != NULL) {
                cnx->max_xzdist = length;
                if (length != 0.0f && aisys->aipathsys->levelpath->nodes[0].r + aisys->aipathsys->levelpath->nodes[0].r + length < cnx->xzdist) {
                    cnx->flags[0] |= 0x8000000;
                    cnx->flags[1] |= 0x8000000;
                    return 1;
                }
                cnx->flags[0] &= ~0x8000000;
                cnx->flags[1] &= ~0x8000000;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d6de0
ACT(PathConnectionObstacle) {
    int i = 0;
    char *to = NULL;
    char *from = NULL;
    int st[2];
    char *c;
    AIPATHCNX *cnx;

    st[0] = 0;
    st[1] = 0;
    if (aisys != NULL && init && 0 < nparams) {
        do {
            if ((c = NuStrIStr(params[i], "from")) != NULL) {
                from = c + 5;
            } else if ((c = NuStrIStr(params[i], "to")) != NULL) {
                to = c + 3;
            } else if (NuStrICmp(params[i], "open") == 0) {
                st[1] = 1;
            }
            i++;
        } while (i < nparams);
        if (from != NULL && to != NULL && (cnx = AIPAthFindPathCnx(aisys, NULL, from, to, &st[1])) != NULL &&
            (cnx->flags[0] & 0x20000000) != 0) {
            cnx->open = (char)st[0];
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d6ec0
ACT(ResetToOrigin) {
    APIOBJECT *apiobj = ai->apiobj;

    if ((apiobj->flags & 0x400) != 0 && ai->creatdataix != 0xff) {
        apiobj->pos = aisys->creatures[ai->creatdataix].pos;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d6f10
ACT(SetInterrupt) {
    int i = 0;
    unsigned char priority = 0;
    unsigned char id = 0;
    char *statename = NULL;
    float time = 0.0f;
    char *c;

    if (init && processor != NULL && 0 < nparams) {
        do {
            // STRING: BIONICLE 0x5dad34
            if ((c = NuStrIStr(params[i], "priority")) != NULL) {
                priority = (unsigned char)(int)AIParamToFloatEx(ai, processor, c + 9);
            // STRING: BIONICLE 0x5cbfd0
            } else if ((c = NuStrIStr(params[i], "id")) != NULL) {
                id = (unsigned char)(int)AIParamToFloatEx(ai, processor, c + 3);
            // STRING: BIONICLE 0x5dad2c
            } else if ((c = NuStrIStr(params[i], "state")) != NULL) {
                statename = c + 6;
            } else if ((c = NuStrIStr(params[i], "time")) != NULL) {
                time = AIParamToFloatEx(ai, processor, c + 5);
            }
            i++;
        } while (i < nparams);
    }
    if (statename != NULL) {
        AIScriptSetInterrupt(processor, priority, id, statename, time);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d7040
ACT(ClearInterrupt) {
    char *statename = NULL;
    char *c;
    int i;

    if (init && processor != NULL) {
        for (i = 0; i < nparams; i++) {
            if ((c = NuStrIStr(params[i], "state")) != NULL) {
                statename = c + 6;
            }
        }
        if (statename != NULL) {
            AIScriptClearInterrupt(processor, statename);
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d70a0
ACT(SetIgnoreAntinodes) {
    APIOBJECT *apiobj = NULL;
    int value = 1;
    int i;
    char *c;

    if (init) {
        if (ai != NULL && ai->apiobj != NULL) {
            apiobj = ai->apiobj;
        }
        for (i = 0; i < nparams; i++) {
            // STRING: BIONICLE 0x5dad40
            if ((c = NuStrIStr(params[i], "character")) != NULL) {
                if (GetNamedAPIObjectFn != NULL) {
                    apiobj = GetNamedAPIObjectFn(aisys, c + 10);
                }
            } else if (NuStrICmp(params[0], "FALSE") == 0) {
                value = 0;
            }
        }
        if (apiobj != NULL) {
            apiobj->ignore_antinodes = value;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d7160
ACT(NoShadows) {
    int i;

    if (ai == NULL || !init || ai->apiobj == NULL) {
        return 1;
    }
    i = 0;
    ai->apiobj->flags |= 0x2000;
    if (nparams > 0) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                ai->apiobj->flags &= ~0x2000;
            }
            i++;
        } while (i < nparams);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d71e0
ACT(SetParam) {
    AICREATURE *aicreat;
    char **p;
    char *c;
    int i;
    int ix;
    int n;

    if (ai == NULL || processor == NULL || processor->aiscript == NULL) {
        return 1;
    }
    if (ai->creatdataix == 0xff) {
        aicreat = NULL;
    } else {
        aicreat = &aisys->creatures[ai->creatdataix];
    }
    n = nparams - 1;
    p = params;
    for (i = 0; i < n; i++, p++) {
        for (ix = 0; ix < 4; ix++) {
            if (NuStrICmp(p[0], processor->aiscript->scriptparams[ix].name) == 0) {
                if (NuStrICmp(p[1], "default") == 0) {
                    if (aicreat != NULL && (((u64)2 << ix) & aicreat->flags) != 0) {
                        processor->scriptparams[ix] = aicreat->scriptparams[ix];
                    } else {
                        processor->scriptparams[ix] = processor->aiscript->scriptparams[ix].default_value;
                    }
                // STRING: BIONICLE 0x5dad54
                } else if ((c = NuStrIStr(p[1], "inc=")) != NULL) {
                    c += NuStrLen("inc=");
                    processor->scriptparams[ix] = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c) + processor->scriptparams[ix];
                // STRING: BIONICLE 0x5dad4c
                } else if ((c = NuStrIStr(p[1], "dec=")) != NULL) {
                    c += NuStrLen("dec=");
                    processor->scriptparams[ix] = processor->scriptparams[ix] - AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, c);
                } else {
                    processor->scriptparams[ix] = AIParamToFloatEx(ai, (AISCRIPTPROCESS *)ai, p[1]);
                }
                i++;
                p++;
                break;
            }
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d73a0
ACT(SetReturnToState) {
    AISTATE *state = NULL;
    char *c;
    int i;

    if (init && processor != NULL) {
        if (processor->aistate != NULL) {
            state = processor->aistate;
        }
        for (i = 0; i < nparams; i++) {
            if ((c = NuStrIStr(params[i], "state")) != NULL) {
                state = AIStateFind(c + 6, processor->aiscript);
            }
        }
        processor->returnToState = state;
        return 1;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d7410
ACT(ReturnToState) {
    if (processor != NULL && processor->returnToState != NULL) {
        processor->new_aistate = processor->returnToState;
        processor->returnToState = NULL;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d7440
ACT(NotifyStateChange) {
    int i = 0;
    int notify = 1;

    if (0 < nparams) {
        do {
            if (NuStrICmp(params[i], "false") == 0) {
                notify = 0;
            }
            i++;
        } while (i < nparams);
    }
    if (notify) {
        AiSysSetStateDebugee(processor);
    } else {
        AiSysSetStateDebugee(NULL);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4d74b0
static void xConditions(NUFPAR *fp) {
    int complexparamix = 0;
    AICONDITIONDEF *aiconditiondef;
    AICONDITIONMACRO *macro;
    AICONDITION *aicondition;
    char *c;
    int i;
    int ix;

    while (NuFParGetLine(fp)) {
        NuFParGetWord(fp);
        if (NuStrICmp(fp->wbuff, "}") == 0) {
            return;
        }
        // STRING: BIONICLE 0x5dad78
        if (NuStrICmp(fp->wbuff, "IF") == 0) {
            NuFParGetWord(fp);
            aiconditiondef = AIConditionDefFind(fp->wbuff);
            if (aiconditiondef != NULL) {
                aicondition = AIScriptAlloc(load_buff, load_endbuff, sizeof(AICONDITION));
                if (aicondition != NULL) {
                    memset(aicondition, 0, sizeof(AICONDITION));
                    NuListAppend(load_conditionshdr, &aicondition->lnk);
                    aicondition->conditiondef = aiconditiondef;
                    NuFParGetWord(fp);
                    // STRING: BIONICLE 0x5ce238
                    if (NuStrICmp(fp->wbuff, "=") == 0 || NuStrICmp(fp->wbuff, "==") == 0) {
                        aicondition->type = 0;
                    } else if (NuStrICmp(fp->wbuff, "<") == 0) {
                        aicondition->type = 1;
                    } else if (NuStrICmp(fp->wbuff, ">") == 0) {
                        aicondition->type = 2;
                    // STRING: BIONICLE 0x5dad6c
                    } else if (NuStrICmp(fp->wbuff, "<=") == 0) {
                        aicondition->type = 3;
                    // STRING: BIONICLE 0x5dad68
                    } else if (NuStrICmp(fp->wbuff, ">=") == 0) {
                        aicondition->type = 4;
                    // STRING: BIONICLE 0x5dad64
                    } else if (NuStrICmp(fp->wbuff, "!=") == 0) {
                        aicondition->type = 5;
                    } else {
                        aicondition->arg = AIScriptStrDup(load_buff, load_endbuff, fp->wbuff);
                        NuFParGetWord(fp);
                        if (NuStrICmp(fp->wbuff, "=") == 0 || NuStrICmp(fp->wbuff, "==") == 0) {
                            aicondition->type = 0;
                        } else if (NuStrICmp(fp->wbuff, "<") == 0) {
                            aicondition->type = 1;
                        } else if (NuStrICmp(fp->wbuff, ">") == 0) {
                            aicondition->type = 2;
                        } else if (NuStrICmp(fp->wbuff, "<=") == 0) {
                            aicondition->type = 3;
                        } else if (NuStrICmp(fp->wbuff, ">=") == 0) {
                            aicondition->type = 4;
                        } else if (NuStrICmp(fp->wbuff, "!=") == 0) {
                            aicondition->type = 5;
                        }
                    }
                    NuFParGetWord(fp);
                    if (aicondition->paramCondition == NULL) {
                        c = NuStrIStr(fp->wbuff, "param");
                        if (c != NULL) {
                            aicondition->paramix = NuAToI(c);
                            if (aicondition->paramix >= 0 && aicondition->paramix < 4) {
                                aicondition->useparamix = 1;
                            }
                        } else {
                            for (ix = 0; ix < 4; ix++) {
                                if (load_aiscript->scriptparams[ix].name != NULL &&
                                    NuStrICmp(load_aiscript->scriptparams[ix].name, fp->wbuff) == 0) {
                                    aicondition->paramix = ix;
                                    aicondition->useparamix = 1;
                                    break;
                                }
                            }
                        }
                        if (!aicondition->useparamix) {
                            i = 0;
                            if (0 < aiscript_const_curr) {
                                do {
                                    if (aiscript_const[i].name != NULL && NuStrICmp(aiscript_const[i].name, fp->wbuff) == 0) {
                                        aicondition->param = aiscript_const[i].default_value;
                                        break;
                                    }
                                    i++;
                                } while (i < aiscript_const_curr);
                            }
                            if (i == aiscript_const_curr) {
                                aicondition->param = AiParseExpression(fp->wbuff);
                                if (AiParseExpressionFailed) {
                                    aicondition->complexparam = 1;
                                    aicondition->paramix = complexparamix;
                                    complexparamix++;
                                    aicondition->paramarg = AIScriptStrDupInl(load_buff, load_endbuff, fp->wbuff);
                                }
                            }
                        }
                    }
                    ConditionsParseFinalise(aicondition, fp);
                }
            }
        // STRING: BIONICLE 0x5dad5c
        } else if (NuStrICmp(fp->wbuff, "OnMacro") == 0) {
            NuFParGetWord(fp);
            for (macro = (AICONDITIONMACRO *)NuListGetHead(&load_aiscript->conditionmacros); macro != NULL;
                 macro = (AICONDITIONMACRO *)NuListGetNext(&load_aiscript->conditionmacros, &macro->lnk)) {
                if (NuStrICmp(macro->name, fp->wbuff) == 0) {
                    AIScriptCopyConditions(&macro->conditions, load_conditionshdr, load_buff, load_endbuff);
                    ConditionsParseFinalise((AICONDITION *)NuListGetTail(load_conditionshdr), fp);
                    break;
                }
            }
        } else {
            NuStrChr(fp->wbuff, '{');
        }
    }
}

// FUNCTION: BIONICLE 0x4d79a0
static void xActions(NUFPAR *fp) {
    char params[16][64];
    int nparams;
    int i;
    AIACTIONDEF *aiactiondef;
    AIACTIONMACRO *macro;
    AIACTION *aiaction;

    while (NuFParGetLine(fp)) {
        NuFParGetWord(fp);
        if (NuStrICmp(fp->wbuff, "}") == 0) {
            return;
        }
        // STRING: BIONICLE 0x5dad7c
        if (NuStrICmp(fp->wbuff, "DoMacro") == 0) {
            NuFParGetWord(fp);
            for (macro = (AIACTIONMACRO *)NuListGetHead(&load_aiscript->actionmacros); macro != NULL;
                 macro = (AIACTIONMACRO *)NuListGetNext(&load_aiscript->actionmacros, &macro->lnk)) {
                if (NuStrICmp(macro->name, fp->wbuff) == 0) {
                    AIScriptCopyActions(&macro->actions, load_actionshdr, load_buff, load_endbuff);
                    break;
                }
            }
        } else {
            aiactiondef = AIActionDefFind(fp->wbuff);
            if (aiactiondef == NULL) {
                NuStrChr(fp->wbuff, '{');
            } else {
                aiaction = AIScriptAlloc(load_buff, load_endbuff, sizeof(AIACTION));
                if (aiaction != NULL) {
                    memset(aiaction, 0, sizeof(AIACTION));
                    NuListAppend(load_actionshdr, &aiaction->lnk);
                    aiaction->actiondef = aiactiondef;
                    nparams = 0;
                    if (NuFParGetWord(fp)) {
                        do {
                            if (NuStrCmp(fp->wbuff, "\\") == 0) {
                                NuFParGetLine(fp);
                            } else {
                                NuStrCpy(params[nparams], fp->wbuff);
                                nparams++;
                            }
                        } while (NuFParGetWord(fp));
                        if (nparams != 0) {
                            aiaction->params = AIScriptAlloc(load_buff, load_endbuff, nparams * sizeof(char *));
                            if (aiaction->params != NULL) {
                                aiaction->nparams = nparams;
                                for (i = 0; i < nparams; i++) {
                                    aiaction->params[i] = AIScriptStrDup(load_buff, load_endbuff, params[i]);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4d7c60
void AIScriptOpenPakFileParse(AISCRIPT **aiscript, void *pakfile, char *name, char *path, VARIPTR *buff, VARIPTR *endbuff) {
    NUFPAR *fp;
    char scriptname[64];
    char *c;

    fp = AIScriptOpenFile(pakfile, name, path);
    if (fp != NULL) {
        if (*aiscript == NULL) {
            *aiscript = AIScriptAlloc(buff, endbuff, sizeof(AISCRIPT));
            if (*aiscript != NULL) {
                memset(*aiscript, 0, sizeof(AISCRIPT));
                NuStrCpy(scriptname, name);
                c = NuStrIStr(scriptname, ".scp");
                if (c != NULL) {
                    *c = 0;
                }
                (*aiscript)->name = AIScriptStrDup(buff, endbuff, scriptname);
            }
        }
        AIScriptParse(fp, *aiscript, buff, endbuff);
        NuFParDestroy(fp);
    }
}

// FUNCTION: BIONICLE 0x4d7d40
static void xConditionMacro(NUFPAR *fp) {
    AICONDITIONMACRO *macro;

    if (NuFParGetWord(fp)) {
        macro = AIScriptAlloc(load_buff, load_endbuff, sizeof(AICONDITIONMACRO));
        if (macro != NULL) {
            memset(macro, 0, sizeof(AICONDITIONMACRO));
            macro->name = AIScriptStrDup(load_buff, load_endbuff, fp->wbuff);
            NuListAppend(&load_aiscript->conditionmacros, &macro->lnk);
            load_conditionshdr = &macro->conditions;
            condition_has_no_goto = 1;
            xConditions(fp);
            load_conditionshdr = NULL;
            condition_has_no_goto = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x4d7e40
static void xActionMacro(NUFPAR *fp) {
    AIACTIONMACRO *macro;

    if (NuFParGetWord(fp)) {
        macro = AIScriptAlloc(load_buff, load_endbuff, sizeof(AIACTIONMACRO));
        if (macro != NULL) {
            memset(macro, 0, sizeof(AIACTIONMACRO));
            macro->name = AIScriptStrDup(load_buff, load_endbuff, fp->wbuff);
            NuListAppend(&load_aiscript->actionmacros, &macro->lnk);
            load_actionshdr = &macro->actions;
            xActions(fp);
            load_actionshdr = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x4d7f30
static void xInclude(NUFPAR *fp) {
    VARIPTR *local_load_buff = load_buff;
    VARIPTR *local_load_endbuff = load_endbuff;
    AISCRIPT *local_load_aiscript = load_aiscript;

    NuFParGetWord(fp);
    NuFParSuspend(fp);
    AIScriptOpenPakFileParse(&load_aiscript, load_pakfile, fp->wbuff, load_path, load_buff, load_endbuff);
    NuFParResume(fp);
    load_buff = local_load_buff;
    load_aiscript = local_load_aiscript;
    load_endbuff = local_load_endbuff;
}

// FUNCTION: BIONICLE 0x4d7fb0
static void xRefScript(NUFPAR *fp) {
    VARIPTR buff;
    AIREFSCRIPT *refscript;
    char *c;
    int finished;

    if (load_refscripthdr != NULL) {
        buff = *load_buff;
        if (load_endbuff != NULL) {
            refscript = AIScriptAllocInl(load_buff, load_endbuff, sizeof(AIREFSCRIPT));
            if (refscript != NULL) {
                memset(refscript, 0, sizeof(AIREFSCRIPT));
                finished = 0;
                while (!finished && NuFParGetLine(fp)) {
                    while (NuFParGetWord(fp)) {
                        if (NuStrICmp(fp->wbuff, "}") == 0) {
                            finished = 1;
                            break;
                        }
                        c = NuStrIStr(fp->wbuff, "Script");
                        if (c != NULL) {
                            c += 7;
                            refscript->name = AIScriptStrDup(load_buff, load_endbuff, c);
                        // STRING: BIONICLE 0x5dad84
                        } else if ((c = NuStrIStr(fp->wbuff, "ReturnState")) != NULL) {
                            c += 12;
                            refscript->returnstatename = AIScriptStrDup(load_buff, load_endbuff, c);
                        // STRING: BIONICLE 0x5dabfc
                        } else if (NuStrICmp(fp->wbuff, "CONDITIONS") == 0) {
                            load_conditionshdr = &refscript->conditions;
                            condition_has_no_goto = 1;
                            xConditions(fp);
                            load_conditionshdr = NULL;
                            condition_has_no_goto = 0;
                        } else if (NuStrIStr(fp->wbuff, "Source")) {
                            if (NuStrIStr(fp->wbuff, "Global")) {
                                refscript->checkglobalscripts |= 1;
                            } else if (NuStrIStr(fp->wbuff, "Level")) {
                                refscript->checklevelscripts |= 1;
                            }
                        }
                    }
                }
                if (refscript->name != NULL) {
                    if (!refscript->checkglobalscripts && !refscript->checklevelscripts) {
                        refscript->checkglobalscripts = 1;
                        refscript->checklevelscripts = 1;
                    }
                    NuListAppend(load_refscripthdr, &refscript->lnk);
                } else {
                    *load_buff = buff;
                }
            }
        }
    }
}

/* Parse the script called name; the states' goto targets are resolved afterwards. */
// FUNCTION: BIONICLE 0x4d8290
static AISCRIPT *AIScriptLoadPakFile(void *pakfile, char *name, char *path, VARIPTR *buff, VARIPTR *endbuff) {
    AISCRIPT *aiscript = NULL;
    AISTATE *aistate;
    AISTATE *aistate2;
    AICONDITION *aicondition;

    load_path = path;
    load_pakfile = pakfile;
    AIScriptOpenPakFileParse(&aiscript, pakfile, name, path, buff, endbuff);
    load_path = NULL;
    load_pakfile = NULL;
    if (aiscript != NULL) {
        for (aistate = (AISTATE *)NuListGetHead(&aiscript->states); aistate != NULL;
             aistate = (AISTATE *)NuListGetNext(&aiscript->states, &aistate->lnk)) {
            for (aicondition = (AICONDITION *)NuListGetHead(&aistate->conditions); aicondition != NULL;
                 aicondition = (AICONDITION *)NuListGetNext(&aistate->conditions, &aicondition->lnk)) {
                aicondition->nextstate = AIStateFind(aicondition->nextstatename, aiscript);
            }
            for (aistate2 = (AISTATE *)NuListGetNext(&aiscript->states, &aistate->lnk); aistate2 != NULL;
                 aistate2 = (AISTATE *)NuListGetNext(&aiscript->states, &aistate2->lnk)) {
                NuStrICmp(aistate->name, aistate2->name);
            }
        }
    }
    return aiscript;
}

// FUNCTION: BIONICLE 0x4d8380
void AIScriptLoadAllPakFile(void *pakfile, char *path, VARIPTR *buff, VARIPTR *endbuff, AISYS *aisys) {
    NULISTHDR *scriptlist;
    char tbuf[128];
    char scriptnames[128][24];
    int nscripts = 0;
    NUFILE fh;
    NUFPAR *fp;
    int hndl;
    void *addr;
    int size;
    int i;
    AISCRIPT *aiscript;
    int finished;

    if (aisys != NULL) {
        scriptlist = &aisys->aiscripts;
    } else {
        scriptlist = &global_aiscripts;
    }
    // STRING: BIONICLE 0x5dada0
    if (pakfile == NULL || (hndl = NuFilePakGetItem(pakfile, "script.txt")) == 0) {
    open_file:
        // STRING: BIONICLE 0x5dad90
        sprintf(tbuf, "%s\\script.txt", path);
        fh = NuFileOpen(tbuf, 0);
        if (fh == 0) {
            goto parsed;
        }
    } else {
        NuFilePakGetItemInfo(pakfile, hndl, &addr, &size);
        fh = NuMemFileOpen(addr, size, 0);
        if (fh == 0) {
            goto open_file;
        }
    }
    fp = NuFParOpen(fh);
    if (fp != NULL) {
        if (NuFParGetLine(fp)) {
            do {
                NuFParGetWord(fp);
                NuStrLen(fp->wbuff);
                NuStrCpy(scriptnames[nscripts], fp->wbuff);
                NuStrCat(scriptnames[nscripts], ".scp");
                nscripts++;
            } while (NuFParGetLine(fp));
        }
        NuFParClose(fp);
    }
    NuFileClose(fh);
parsed:
    for (i = 0; i < nscripts; i++) {
        aiscript = AIScriptLoadPakFile(pakfile, scriptnames[i], path, buff, endbuff);
        if (aiscript != NULL) {
            NuListAppend(scriptlist, &aiscript->lnk);
            if (aisys != NULL) {
                aiscript->levelscript |= 1;
            }
        }
    }
    if (aisys != NULL) {
        do {
            finished = 1;
            for (aiscript = (AISCRIPT *)NuListGetHead(&aisys->aiscripts); aiscript != NULL;
                 aiscript = (AISCRIPT *)NuListGetNext(&aisys->aiscripts, &aiscript->lnk)) {
                if (!AIScriptBuildDerivedScript(aiscript, buff, endbuff, aisys)) {
                    finished = 0;
                }
            }
        } while (!finished);
    }
}

// FUNCTION: BIONICLE 0x4d8580
void AIScriptLoadAll(char *path, VARIPTR *endbuff, VARIPTR *buff, AISYS *aisys) {
    VARIPTR ptr;
    void *pakfile = NULL;
    char tbuf[128];
    int size;

    ptr = *buff;
    if (ai_usepackfile) {
        // STRING: BIONICLE 0x5dadac
        sprintf(tbuf, "%s\\ai.pak", path);
        size = NuFileSize(tbuf);
        if (size > 0) {
            ptr.intaddr = buff->intaddr - ((size + 0x10) & ~0xf);
            pakfile = NuFilePakLoad(tbuf, &ptr, *buff, 0x10);
        }
    }
    AIScriptLoadAllPakFile(pakfile, path, endbuff, &ptr, aisys);
}

// FUNCTION: BIONICLE 0x4d8640
int AIScriptSetBaseScriptStateByName(AISCRIPTPROCESS *processor, char *name) {
    AISTATE *aistate;

    if (name != NULL && processor != NULL && processor->aiscript != NULL) {
        aistate = AIStateFind(name, processor->base_aiscript);
        if (aistate != NULL) {
            if (processor->aiscript == processor->base_aiscript) {
                AIScriptSetState(processor, aistate);
                return 1;
            }
            AIScriptProcessorInit(NULL, NULL, processor, NULL, NULL, NULL, 0, processor->base_aiscript, aistate);
            processor->nactive_refscripts = 0;
            return 1;
        }
    }
    return 0;
}

/* Once the conditions of a state are done: work out the "complex" parameters (expressions
 * on the packet) of those after aicondition, for this level of the processor's stack. */
// FUNCTION: BIONICLE 0x4d86b0
static void AIScriptEvalComplexParams(AICONDITION *aicondition, NULISTHDR *conditions_hdr, AIPACKET *ai, AISCRIPTPROCESS *processor, int stacklevel) {
    AICONDITION *c;

    if (processor->paramstack[stacklevel].forcecomplexeval) {
        if (processor->paramstack[stacklevel].firsttimestate) {
            for (c = (AICONDITION *)NuListGetNext(conditions_hdr, &aicondition->lnk); c != NULL;
                 c = (AICONDITION *)NuListGetNext(conditions_hdr, &c->lnk)) {
                if (c->complexparam) {
                    processor->paramstack[stacklevel].complexparams[c->paramix] =
                        AIParamToFloatEx(ai, processor, c->paramarg);
                }
            }
        }
        processor->paramstack[stacklevel].forcecomplexeval = 0;
    }
}

/* The first condition of the list that is satisfied (those joined by "and" count as one),
 * or NULL. */
// FUNCTION: BIONICLE 0x4d8730
static AICONDITION *AIScriptProcessStateConditions(AISYS *aisys, NULISTHDR *conditions_hdr, APIOBJECT *apiobj, AIPACKET *ai, AISCRIPTPROCESS *processor, float dt, int stacklevel) {
    AICONDITION *aicondition;
    float result = 0.0f;
    float param;
    AICONDITION *pc;

    if (processor != NULL && conditions_hdr != NULL) {
        for (aicondition = (AICONDITION *)NuListGetHead(conditions_hdr); aicondition != NULL;
             aicondition = (AICONDITION *)NuListGetNext(conditions_hdr, &aicondition->lnk)) {
            if (aicondition->conditiondef != NULL) {
                if (aicondition->conditiondef->fn != NULL) {
                    result = aicondition->conditiondef->fn(aisys, processor, ai, aicondition->arg, aicondition->varg);
                }
                pc = aicondition->paramCondition;
                if (pc != NULL && pc->conditiondef != NULL) {
                    if (pc->conditiondef->fn != NULL) {
                        param = pc->conditiondef->fn(aisys, processor, ai, aicondition->arg, aicondition->varg);
                    } else {
                        param = result;
                    }
                } else if (aicondition->complexparam) {
                    if (processor->paramstack[stacklevel].firsttimestate) {
                        processor->paramstack[stacklevel].complexparams[aicondition->paramix] =
                            AIParamToFloatEx(ai, processor, aicondition->paramarg);
                    }
                    param = processor->paramstack[stacklevel].complexparams[aicondition->paramix];
                } else if (aicondition->useparamix) {
                    param = processor->scriptparams[aicondition->paramix];
                } else {
                    param = aicondition->param;
                }
                switch (aicondition->type) {
                case 0:
                    if (result != param) {
                        goto next;
                    }
                    break;
                case 1:
                    if (!(result < param)) {
                        goto next;
                    }
                    break;
                case 2:
                    if (!(result > param)) {
                        goto next;
                    }
                    break;
                case 3:
                    if (!(result <= param)) {
                        goto next;
                    }
                    break;
                case 4:
                    if (!(result >= param)) {
                        goto next;
                    }
                    break;
                case 5:
                    if (result == param) {
                        goto next;
                    }
                    break;
                default:
                    goto next;
                }
                if (!aicondition->_and) {
                    AIScriptEvalComplexParams(aicondition, conditions_hdr, ai, processor, stacklevel);
                    processor->paramstack[stacklevel].firsttimestate = 0;
                    return aicondition;
                }
                continue;
            }
        next:
            while (aicondition->_and) {
                aicondition = (AICONDITION *)NuListGetNext(conditions_hdr, &aicondition->lnk);
                if (aicondition == NULL) {
                    goto done;
                }
                if (processor->paramstack[stacklevel].firsttimestate && aicondition->complexparam) {
                    processor->paramstack[stacklevel].complexparams[aicondition->paramix] =
                        AIParamToFloatEx(ai, processor, aicondition->paramarg);
                    aicondition->param = processor->paramstack[stacklevel].complexparams[aicondition->paramix];
                }
                goto next;
            }
        }
    done:
        AIScriptEvalComplexParams(aicondition, conditions_hdr, ai, processor, stacklevel);
        processor->paramstack[stacklevel].firsttimestate = 0;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d89b0
static int AIScriptCheckReferenceScripts(AISYS *aisys, APIOBJECT *apiobj, AIPACKET *ai, AISCRIPTPROCESS *processor, float dt) {
    AIREFSCRIPT *refscript;
    AICONDITION *aicondition;
    NULISTHDR *hdr;

    if (aisys != NULL && processor != NULL && processor->aiscript != NULL && processor->nactive_refscripts < 4) {
        for (refscript = (AIREFSCRIPT *)NuListGetHead(&processor->aiscript->refscripts); refscript != NULL;
             refscript = (AIREFSCRIPT *)NuListGetNext(&processor->aiscript->refscripts, &refscript->lnk)) {
            processor->paramstack[1].firsttimestate = 1;
            processor->paramstack[1].forcecomplexeval = 1;
            if ((NuListGetHead(&refscript->conditions) == NULL ||
                 AIScriptProcessStateConditions(aisys, &refscript->conditions, apiobj, ai, processor, dt, 1) != NULL) &&
                refscript->script != NULL) {
                processor->paramstack[0].firsttimestate = 1;
                processor->paramstack[0].forcecomplexeval = 1;
                aicondition = AIScriptProcessStateConditions(aisys, &refscript->script->base->conditions, apiobj, ai,
                                                             processor, dt, 0);
                if (aicondition != NULL && aicondition->nextstate != refscript->script->base) {
                    goto activate;
                }
            }
        }
        if (processor->aistate != NULL) {
            hdr = &processor->aistate->refscripts;
            for (refscript = (AIREFSCRIPT *)NuListGetHead(hdr); refscript != NULL;
                 refscript = (AIREFSCRIPT *)NuListGetNext(hdr, &refscript->lnk)) {
                processor->paramstack[1].firsttimestate = 1;
                processor->paramstack[1].forcecomplexeval = 1;
                if ((NuListGetHead(&refscript->conditions) == NULL ||
                     AIScriptProcessStateConditions(aisys, &refscript->conditions, apiobj, ai, processor, dt, 1) != NULL) &&
                    refscript->script != NULL) {
                    processor->paramstack[0].firsttimestate = 1;
                    processor->paramstack[0].forcecomplexeval = 1;
                    aicondition = AIScriptProcessStateConditions(aisys, &refscript->script->base->conditions, apiobj, ai,
                                                                 processor, dt, 0);
                    if (aicondition != NULL && aicondition->nextstate != refscript->script->base) {
                        goto activate;
                    }
                }
            }
        }
    }
    return 0;
activate:
    processor->active_refscripts[processor->nactive_refscripts] = refscript;
    processor->nactive_refscripts++;
    AIScriptProcessorInit(aisys, ai, processor, NULL, NULL, NULL, 0, refscript->script, NULL);
    return 1;
}

// FUNCTION: BIONICLE 0x4d8b40
void AIScriptProcess(AISYS *aisys, APIOBJECT *apiobj, AIPACKET *ai, AISCRIPTPROCESS *processor, float dt) {
    int i;
    AIREFSCRIPT *refscript;
    AICONDITION *aicondition;
    AICREATURE *aicreat;
    AISTATE *aistate;
    AIACTION *aiaction;
    NULISTLNK *newlink;
    int firsttimeaction;
    float fOldTime;

    if (processor == NULL) {
        return;
    }
    processor->script_timer += dt;
    if (0 < processor->nactive_refscripts) {
        for (i = 0; i < processor->nactive_refscripts; i++) {
            refscript = processor->active_refscripts[i];
            if (NuListGetHead(&refscript->conditions) != NULL &&
                AIScriptProcessStateConditions(aisys, &refscript->conditions, apiobj, ai, processor, dt, 1) == NULL) {
                processor->nactive_refscripts = i;
                if (i == 0) {
                    if (ai->creatdataix == 0xff) {
                        aicreat = NULL;
                    } else {
                        aicreat = &aisys->creatures[ai->creatdataix];
                    }
                    AIScriptProcessorInit(aisys, ai, processor, aicreat, NULL, NULL, 0, processor->base_aiscript,
                                          refscript->returnstate);
                } else {
                    AIScriptProcessorInit(aisys, ai, processor, NULL, NULL, NULL, 0,
                                          processor->active_refscripts[i - 1]->script, refscript->returnstate);
                }
                break;
            }
        }
    }
    /* The original repeats this pop (its jmp back to the count reload at 0x4d8bbd): every
     * finished reference script whose base state is current returns in the same frame. */
    for (;;) {
        i = processor->nactive_refscripts;
        if (!(i != 0 && processor->new_aistate == NULL && processor->aiscript->base == processor->aistate)) {
            break;
        }
        refscript = processor->active_refscripts[i - 1];
        processor->nactive_refscripts = i - 1;
        if (i - 1 == 0) {
            if (ai->creatdataix == 0xff) {
                aicreat = NULL;
            } else {
                aicreat = &aisys->creatures[ai->creatdataix];
            }
            AIScriptProcessorInit(aisys, ai, processor, aicreat, NULL, NULL, 0, processor->base_aiscript,
                                  refscript->returnstate);
        } else {
            AIScriptProcessorInit(aisys, ai, processor, NULL, NULL, NULL, 0,
                                  processor->active_refscripts[i - 2]->script, refscript->returnstate);
        }
    }
    if (processor->new_aistate == NULL) {
        if (processor->aistate == NULL) {
            aistate = (AISTATE *)NuListGetHead(&processor->aiscript->states);
            if (aistate != NULL) {
                processor->aistate = aistate;
                processor->aiactionlnk = NULL;
                processor->new_aistate = NULL;
                processor->paramstack[0].firsttimestate = 1;
                AIScriptNextAction(processor);
            }
            goto have_state;
        }
    } else {
        processor->aistate = processor->new_aistate;
        processor->aiactionlnk = NULL;
        processor->new_aistate = NULL;
        processor->paramstack[0].firsttimestate = 1;
        AIScriptNextAction(processor);
        processor->new_aistate = NULL;
    have_state:
        if (processor->aistate == NULL) {
            goto check_refs;
        }
    }
    while (processor->aiactionlnk != NULL) {
        aiaction = (AIACTION *)processor->aiactionlnk;
        if (aiaction->actiondef == NULL || aiaction->actiondef->fn == NULL) {
            processor->firsttimeaction = 0;
        } else {
            if (!processor->firsttimeaction) {
                firsttimeaction = 0;
            } else {
                processor->action_data1 = 0;
                processor->action_data2 = 0;
                processor->action_data3 = NULL;
                processor->action_data4 = 0.0f;
                processor->action_data5 = 0.0f;
                processor->action_data6 = 0;
                processor->action_data7 = 0;
                processor->action_timer = 0.0f;
                processor->action_pos.z = 0.0f;
                processor->action_pos.y = 0.0f;
                processor->action_pos.x = 0.0f;
                processor->action_pathinfo.path = NULL;
                processor->action_pathinfo.cnx = NULL;
                *(unsigned int *)&processor->action_pathinfo.dir = 0;
                *(unsigned int *)&processor->action_pathinfo.nextcheck = 0;
                processor->action_pathinfo.dist = 0.0f;
                processor->action_pathinfo.width = 0.0f;
                if (ai != NULL) {
                    ai->speed = 0;
                    ai->goalnode = NULL;
                    ai->goalrange = 0.0f;
                    ai->facepos = NULL;
                    if (ScriptProcessFirstTimeActionFn != NULL) {
                        ScriptProcessFirstTimeActionFn(aisys, ai, processor);
                    }
                }
                firsttimeaction = 1;
                processor->firsttimeaction = 0;
            }
            if (!aiaction->actiondef->fn(aisys, processor, ai, aiaction->params, aiaction->nparams, firsttimeaction, dt)) {
                break;
            }
        }
        if (!processor->firsttimeaction) {
            if (processor->aiactionlnk == NULL) {
                newlink = NuListGetHead(&processor->aistate->actions);
            } else {
                newlink = NuListGetNext(&processor->aistate->actions, processor->aiactionlnk);
            }
            if (newlink == NULL) {
                processor->aiactionlnk = NULL;
            } else {
                processor->aiactionlnk = newlink;
                processor->firsttimeaction |= 1;
            }
        }
    }
check_refs:
    if (!AIScriptCheckReferenceScripts(aisys, apiobj, ai, processor, dt)) {
        fOldTime = processor->interrupt_timer;
        if (processor->interrupt_timer > 0.0f) {
            processor->interrupt_timer -= dt;
        }
        if (fOldTime > 0.0f && processor->interrupt_timer <= 0.0f && processor->interrupt_state != NULL) {
            processor->aistate = processor->interrupt_state;
            processor->aiactionlnk = NULL;
            processor->new_aistate = NULL;
            processor->paramstack[0].firsttimestate = 1;
            AIScriptNextAction(processor);
            processor->interrupt_priority = 0;
            processor->interrupt_state = NULL;
            return;
        }
        if (processor->aistate != NULL &&
            (aicondition = AIScriptProcessStateConditions(aisys, &processor->aistate->conditions, apiobj, ai, processor, dt, 0)) != NULL &&
            aicondition->nextstate != NULL) {
            processor->aistate = aicondition->nextstate;
            processor->aiactionlnk = NULL;
            processor->new_aistate = NULL;
            processor->paramstack[0].firsttimestate = 1;
            AIScriptNextAction(processor);
        }
    }
}
