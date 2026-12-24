#include "aisys.h"
#include "nustring.h"
#include "nuspecial.h"
#include "edtools/edfile.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nuvu0.h"
#include "nufloat.h"
#include "nuplane.h"
#include "nufilepak.h"
#include "nurand.h"
#include <stdlib.h>
#include <float.h>
#include <string.h>
#include <stdio.h>

/* The AI system (PS2: gameapi/ai/aisys/aisys.c). */

// GLOBAL: BIONICLE 0x6087f0
float default_path_heighttol = 0.2f;

// GLOBAL: BIONICLE 0x608800
int ai_usepackfile = 1;

// GLOBAL: BIONICLE 0x608804
float ai_moveradius = 0.1f;

// GLOBAL: BIONICLE 0x60880c
float antinode_time = 1.0f;

// GLOBAL: BIONICLE 0x608810
float antinode_reverse_time = 1.0f;

static void AISysCheckAntinode_Circle(APIOBJECT *apiobj, AIANTINODE *antinode, NUVEC *dp, float min_dist_apart);
static void AISysCheckAntinode_Ellipse(APIOBJECT *apiobj, AIANTINODE *antinode, NUVEC *dp, float min_dist_apart);
static void AISysCheckAntinode_Rectangle(APIOBJECT *apiobj, AIANTINODE *antinode, NUVEC *dp, float min_dist_apart);

// GLOBAL: BIONICLE 0x608814
CHECKANTINODEFN *checkantinodefns[3] = {AISysCheckAntinode_Circle, AISysCheckAntinode_Ellipse, AISysCheckAntinode_Rectangle};

// GLOBAL: BIONICLE 0x6c6968
AIANTINODE dynamic_antinodes[16];

// GLOBAL: BIONICLE 0x6087f4
unsigned char default_activate_difficulty = 1;

// GLOBAL: BIONICLE 0x6c6ee8
char default_min_n_respawns;

// GLOBAL: BIONICLE 0x6c6ee9
char default_max_n_respawns;

// GLOBAL: BIONICLE 0x6c6eec
float default_min_t_respawn;

// GLOBAL: BIONICLE 0x6c6ef0
float default_max_t_respawn;

// GLOBAL: BIONICLE 0x6c6ef4
float default_stagger_start;

// GLOBAL: BIONICLE 0x6c6ef8
int ai_onlyusepackfile;

// GLOBAL: BIONICLE 0x6c6efc
AISCRIPTPROCESS *pSetStateDebugee;

// GLOBAL: BIONICLE 0x6c6f08
LEVELCHARACTERTYPEID *LevelCharacterTypeIDFn;

// GLOBAL: BIONICLE 0x6c6f0c
LEVELCHARACTERNAME *LevelCharacterNameFn;

// GLOBAL: BIONICLE 0x6c6f10
LEVELCHARACTERGLOBALID *LevelCharacterGlobalIDFn;

// GLOBAL: BIONICLE 0x6c6f14
GLOBALCHARACTERTYPEID *GlobalCharacterTypeIDFn;

// GLOBAL: BIONICLE 0x6c6f18
GLOBALCHARACTERNAME *GlobalCharacterNameFn;

// GLOBAL: BIONICLE 0x6c6f1c
GLOBALCHARACTERRENDER *GlobalCharacterRenderFn;

// GLOBAL: BIONICLE 0x6c6f20
GLOBALCHARACTERHGOBJ *GlobalCharacterHGobjFn;

// GLOBAL: BIONICLE 0x6c6f28
SCRIPTPROCESSFIRSTTIMEACTION *ScriptProcessFirstTimeActionFn;

// GLOBAL: BIONICLE 0x6c6f2c
AIACTIONPARSESPEED *AIActionParseSpeedFn;

// GLOBAL: BIONICLE 0x6c6f30
AIRESPAWNONPATH *AIRespawnOnPathFn;

// GLOBAL: BIONICLE 0x6c6f34
AIBIGJUMPTODESTINATION *AIBigJumpToDestinationFn;

// GLOBAL: BIONICLE 0x6c6f38
GAMEAILOAD *GameAILoadFn;

// GLOBAL: BIONICLE 0x6c6f3c
GAMEPARAMTOFLOAT *GameParamToFloatFn;

// GLOBAL: BIONICLE 0x6c6f40
GETCHARACTERGOALSPEED *GetCharacterGoalSpeedFn;

// GLOBAL: BIONICLE 0x6c6f44
GETVIEWRANGEFN *GetViewRangeFn;

// GLOBAL: BIONICLE 0x6c6f48
GETHEARDISTANCEFN *GetHearDistanceFn;

// GLOBAL: BIONICLE 0x6c6f4c
GETMAXVIEWHEIGHTFN *GetMaxViewHeightFn;

// GLOBAL: BIONICLE 0x6c6f50
GETMINVIEWHEIGHTFN *GetMinViewHeightFn;

// GLOBAL: BIONICLE 0x6c6f54
FINDALTERNATIVESPECIALOBJECT *FindAlternativeSpecialObjectFn;

// FUNCTION: BIONICLE 0x4d8f20
void AiSysUsePackFile(int b) { ai_usepackfile = b; }

// FUNCTION: BIONICLE 0x4d8f30
void AiSysOnlyUsePakFile(int b) { ai_onlyusepackfile = b; }

// FUNCTION: BIONICLE 0x4d8f40
void AiSysSetStateDebugee(AISCRIPTPROCESS *pProc) { pSetStateDebugee = pProc; }

// FUNCTION: BIONICLE 0x4d8f50
void InitFn_LevelCharacterTypeID(LEVELCHARACTERTYPEID *fn) { LevelCharacterTypeIDFn = fn; }

// FUNCTION: BIONICLE 0x4d8f60
void InitFn_LevelCharacterName(LEVELCHARACTERNAME *fn) { LevelCharacterNameFn = fn; }

// FUNCTION: BIONICLE 0x4d8f70
void InitFn_LevelCharacterGlobalID(LEVELCHARACTERGLOBALID *fn) { LevelCharacterGlobalIDFn = fn; }

// FUNCTION: BIONICLE 0x4d8f80
void InitFn_GlobalCharacterTypeID(GLOBALCHARACTERTYPEID *fn) { GlobalCharacterTypeIDFn = fn; }

// FUNCTION: BIONICLE 0x4d8f90
void InitFn_GlobalCharacterName(GLOBALCHARACTERNAME *fn) { GlobalCharacterNameFn = fn; }

// FUNCTION: BIONICLE 0x4d8fa0
void InitFn_GlobalCharacterRender(GLOBALCHARACTERRENDER *fn) { GlobalCharacterRenderFn = fn; }

// FUNCTION: BIONICLE 0x4d8fb0
void InitFn_GlobalCharacterHGobj(GLOBALCHARACTERHGOBJ *fn) { GlobalCharacterHGobjFn = fn; }

// FUNCTION: BIONICLE 0x4d8fc0
void InitFn_GetCharacterGoalSpeedFn(GETCHARACTERGOALSPEED *fn) { GetCharacterGoalSpeedFn = fn; }

// FUNCTION: BIONICLE 0x4d8fd0
void InitFn_FindAlternativeSpecialObjectFn(FINDALTERNATIVESPECIALOBJECT *fn) { FindAlternativeSpecialObjectFn = fn; }

// FUNCTION: BIONICLE 0x4d8fe0
void InitFn_GameAILoad(GAMEAILOAD *fn) { GameAILoadFn = fn; }

// FUNCTION: BIONICLE 0x4d8ff0
void InitFn_GameParamToFloat(GAMEPARAMTOFLOAT *fn) { GameParamToFloatFn = fn; }

// FUNCTION: BIONICLE 0x4d9000
void InitFn_AIActionParseSpeed(AIACTIONPARSESPEED *fn) { AIActionParseSpeedFn = fn; }

// FUNCTION: BIONICLE 0x4d9010
void InitFn_AIRespawnOnPath(AIRESPAWNONPATH *fn) { AIRespawnOnPathFn = fn; }

// FUNCTION: BIONICLE 0x4d9020
void InitFn_GetViewRange(GETVIEWRANGEFN *fn) { GetViewRangeFn = fn; }

// FUNCTION: BIONICLE 0x4d9030
void InitFn_GetHearDistance(GETHEARDISTANCEFN *fn) { GetHearDistanceFn = fn; }

// FUNCTION: BIONICLE 0x4d9040
void InitFn_GlobalGetMaxViewHeight(GETMAXVIEWHEIGHTFN *fn) { GetMaxViewHeightFn = fn; }

// FUNCTION: BIONICLE 0x4d9050
void InitFn_GlobalGetMinViewHeight(GETMINVIEWHEIGHTFN *fn) { GetMinViewHeightFn = fn; }

// FUNCTION: BIONICLE 0x4d9060
void AISetPathHeightTol(float height) { default_path_heighttol = height; }

/* Switch to interrupt state pcStateName if uPriority is at least the current interrupt's. */
// FUNCTION: BIONICLE 0x4d9070
int AIScriptSetInterrupt(AISCRIPTPROCESS *pProcessor, unsigned char uPriority, unsigned char uID, char *pcStateName, float fTime) {
    AISTATE *pState;

    if (uPriority >= pProcessor->interrupt_priority) {
        pState = AIStateFind(pcStateName, pProcessor->aiscript);
        if (pState != NULL) {
            pProcessor->interrupt_priority = uPriority;
            pProcessor->interrupt_id = uID;
            pProcessor->interrupt_timer = fTime;
            pProcessor->interrupt_state = pState;
            return 1;
        }
    }
    return 0;
}

/* Cancel the interrupt if it is the one named. */
// FUNCTION: BIONICLE 0x4d90d0
void AIScriptClearInterrupt(AISCRIPTPROCESS *pProcessor, char *pcStateName) {
    if (pProcessor->interrupt_state != NULL) {
        if (NuStrCmp(pcStateName, pProcessor->interrupt_state->name) == 0) {
            pProcessor->interrupt_priority = 0;
            pProcessor->interrupt_id = 0;
            pProcessor->interrupt_timer = 0.0f;
            pProcessor->interrupt_state = NULL;
        }
    }
}

/* Carve size bytes (16-aligned) off the buffer, or NULL if it doesn't fit. */
// FUNCTION: BIONICLE 0x4d9120
__inline void *AISysBufferAlloc(VARIPTR *buff, VARIPTR *endbuff, int size) {
    void *ret = NULL;

    if (buff != NULL && endbuff != NULL) {
        if (buff->intaddr + size < endbuff->intaddr) {
            ret = (void *)((buff->intaddr + 0xf) & ~0xf);
            buff->intaddr = ((buff->intaddr + 0xf) & ~0xf) + size;
        }
    }
    return ret;
}

/* Make the path called pathname (or the first, if NULL) the level path; 1 if it changed. */
// FUNCTION: BIONICLE 0x4d9160
int AISysSetLevelPath(AISYS *aisys, char *pathname) {
    AIPATH *newpath;
    int i;

    if (aisys != NULL && aisys->aipathsys != NULL) {
        if (pathname != NULL) {
            for (i = 0; i < aisys->aipathsys->npaths; i++) {
                if (NuStrICmp(aisys->aipathsys->paths[i]->name, pathname) == 0) {
                    newpath = aisys->aipathsys->paths[i];
                    goto found;
                }
            }
            return 0;
        }
        newpath = aisys->aipathsys->paths[0];
    found:
        if (newpath != NULL && newpath != aisys->aipathsys->levelpath) {
            aisys->aipathsys->levelpath = newpath;
            return 1;
        }
    }
    return 0;
}

/* Read the path network from the editor data: paths of nodes and connections, the route
 * tables between nodes, and the special routes with the character types that may use them. */
// FUNCTION: BIONICLE 0x4d91d0
static AIPATHSYS *AIPathSysLoad(int version, NUGSCN *scene, VARIPTR *buff, VARIPTR *endbuff) {
    int i;
    AIPATHSYS *aipathsys = NULL;
    AIPATH *path;
    AIPATHNODE *pathnode;
    int npaths;
    int j;
    int k;
    int len;
    int nusers;
    char specialname[255];
    AIPATHCNX *cnx;
    AIROUTE *sroute;
    int id;

    npaths = EdFileReadInt();
    if (npaths != 0) {
        aipathsys = AISysBufferAlloc(buff, endbuff, sizeof(AIPATHSYS));
        if (aipathsys != NULL) {
            aipathsys->npaths = npaths;
            aipathsys->paths = AISysBufferAlloc(buff, endbuff, aipathsys->npaths * sizeof(AIPATH *));
            for (i = 0; i < aipathsys->npaths; i++) {
                path = AISysBufferAlloc(buff, endbuff, sizeof(AIPATH));
                aipathsys->paths[i] = path;
                path = aipathsys->paths[i];
                EdFileRead(path, 16);
                path->nnodes = EdFileReadChar();
                path->flags = EdFileReadChar();
                if (version == 1) {
                    path->ncnxs = EdFileReadChar();
                } else {
                    path->ncnxs = EdFileReadShort();
                }
                if (path->ncnxs != 0) {
                    path->cnxs = AISysBufferAlloc(buff, endbuff, path->ncnxs * sizeof(AIPATHCNX));
                    for (j = 0; j < path->ncnxs; j++) {
                        cnx = &path->cnxs[j];
                        cnx->ix[0] = EdFileReadChar();
                        cnx->ix[1] = EdFileReadChar();
                        if (version > 11) {
                            cnx->flags[0] = EdFileReadInt();
                            cnx->flags[1] = EdFileReadInt();
                        } else if (version > 8) {
                            cnx->flags[0] = EdFileReadShort();
                            cnx->flags[1] = EdFileReadShort();
                        } else {
                            cnx->flags[0] = EdFileReadChar();
                            cnx->flags[1] = EdFileReadChar();
                        }
                        cnx->orig_flags[0] = cnx->flags[0];
                        cnx->orig_flags[1] = cnx->flags[1];
                        cnx->roty = EdFileReadShort();
                        cnx->routes = EdFileReadShort();
                        cnx->dist = EdFileReadFloat();
                        cnx->xzdist = EdFileReadFloat();
                        if (cnx->xzdist == 0.0f) {
                            cnx->xzdist = 0.00001f;
                        }
                    }
                }
                if (version == 1) {
                    EdFileReadChar();
                }
                if (path->nnodes != 0) {
                    path->nodes = AISysBufferAlloc(buff, endbuff, path->nnodes * sizeof(AIPATHNODE));
                    for (k = 0; k < path->nnodes; k++) {
                        pathnode = &path->nodes[k];
                        len = EdFileReadInt();
                        if (len != 0) {
                            pathnode->name = AISysBufferAlloc(buff, endbuff, len + 1);
                            EdFileRead(pathnode->name, len);
                        }
                        pathnode->p.x = EdFileReadFloat();
                        pathnode->p.y = EdFileReadFloat();
                        pathnode->p.z = EdFileReadFloat();
                        pathnode->r = EdFileReadFloat();
                        pathnode->r2 = pathnode->r * pathnode->r;
                        if (version > 7) {
                            pathnode->miny = EdFileReadFloat();
                            pathnode->maxy = EdFileReadFloat();
                        } else {
                            pathnode->miny = pathnode->p.y - default_path_heighttol;
                            pathnode->maxy = default_path_heighttol + pathnode->p.y;
                        }
                        pathnode->dminy = pathnode->miny - pathnode->p.y;
                        pathnode->dmaxy = pathnode->maxy - pathnode->p.y;
                        pathnode->ncnx = EdFileReadChar();
                        pathnode->appflags = EdFileReadChar();
                        EdFileReadChar();
                        pathnode->flags = EdFileReadChar();
                        pathnode->levelcnx = EdFileReadShort();
                        EdFileReadChar();
                        len = EdFileReadChar();
                        if (len != 0) {
                            EdFileRead(specialname, len);
                            pathnode->on_platform = NuSpecialFind(scene, &pathnode->platform, specialname, 1) != 0;
                            pathnode->spos.x = EdFileReadFloat();
                            pathnode->spos.y = EdFileReadFloat();
                            pathnode->spos.z = EdFileReadFloat();
                        }
                        if (path->cnxs != NULL && pathnode->ncnx != 0) {
                            pathnode->cnxs = AISysBufferAlloc(buff, endbuff, pathnode->ncnx * sizeof(AIPATHCNX *));
                            for (j = 0; j < pathnode->ncnx; j++) {
                                pathnode->cnxs[j] = &path->cnxs[EdFileReadShort()];
                            }
                            if (pathnode->ncnx & 1) {
                                EdFileReadShort();
                            }
                        }
                        if (version >= 5) {
                            pathnode->routes = EdFileReadShort();
                            pathnode->routeaccess = EdFileReadShort();
                        }
                        pathnode->distance_ixs[0] = -1;
                        pathnode->distance_ixs[1] = -1;
                    }
                }
                path->routes = AISysBufferAlloc(buff, endbuff, path->nnodes * sizeof(unsigned char *));
                for (j = 0; j < path->nnodes; j++) {
                    path->routes[j] = AISysBufferAlloc(buff, endbuff, path->nnodes);
                    EdFileRead(path->routes[j], path->nnodes);
                }
                if (version >= 5) {
                    path->nspecialroutes = EdFileReadChar();
                    if (path->nspecialroutes != 0) {
                        path->specialroutes = AISysBufferAlloc(buff, endbuff, path->nspecialroutes * sizeof(AIROUTE));
                        for (j = 0; j < path->nspecialroutes; j++) {
                            sroute = &path->specialroutes[j];
                            len = EdFileReadChar();
                            if (len != 0) {
                                sroute->name = AISysBufferAlloc(buff, endbuff, len);
                                EdFileRead(sroute->name, len);
                                sroute->nnodes = EdFileReadChar();
                                sroute->nexits = EdFileReadChar();
                                EdFileReadChar();
                                EdFileReadChar();
                                if (path->nnodes != 0 && sroute->nnodes != 0) {
                                    sroute->remap_full2reduced = AISysBufferAlloc(buff, endbuff, path->nnodes);
                                    EdFileRead(sroute->remap_full2reduced, path->nnodes);
                                    sroute->remap_reduced2full = AISysBufferAlloc(buff, endbuff, sroute->nnodes);
                                    EdFileRead(sroute->remap_reduced2full, sroute->nnodes);
                                    sroute->routes = AISysBufferAlloc(buff, endbuff, sroute->nnodes * sizeof(unsigned char *));
                                    for (k = 0; k < sroute->nnodes; k++) {
                                        sroute->routes[k] = AISysBufferAlloc(buff, endbuff, sroute->nnodes);
                                        EdFileRead(sroute->routes[k], sroute->nnodes);
                                    }
                                    if (sroute->nexits != 0) {
                                        sroute->exitnodes = AISysBufferAlloc(buff, endbuff, sroute->nexits);
                                        EdFileRead(sroute->exitnodes, sroute->nexits);
                                    }
                                }
                            }
                            nusers = EdFileReadChar();
                            for (k = nusers; k > 0; k--) {
                                len = EdFileReadChar();
                                EdFileRead(specialname, len);
                                if (LevelCharacterTypeIDFn != NULL) {
                                    id = LevelCharacterTypeIDFn(specialname);
                                    if (id >= 0) {
                                        if (id < 64) {
                                            sroute->users |= 1LL << id;
                                            sroute->original_users |= 1LL << id;
                                        } else {
                                            sroute->users = -1;
                                            sroute->original_users |= 0x8000000000000000;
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
    return aipathsys;
}

/* Claim a free formation group. */
// FUNCTION: BIONICLE 0x4d9ab0
AIGROUP *CreateAIGroup(AISYS *aisys, int nacross, float xspacing, float zspacing, float maxspeed) {
    AIGROUP *group;
    int i;

    if (aisys != NULL && nacross != 0) {
        group = aisys->groups;
        for (i = 0; i < 16; i++, group++) {
            if (!group->used) {
                aisys->groups[i].used = 1;
                group->xspacing = xspacing;
                group->zspacing = zspacing;
                group->maxspeed = maxspeed;
                group->nacross = nacross;
                group->in_formation = 0;
                return group;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4d9b20
void DestroyAIGroup(AIGROUP *group) {
    if (group != NULL) {
        memset(group, 0, sizeof(AIGROUP));
    }
}

/* Per-frame update of the AI system: move the antinodes and locators that ride moving
 * platforms, and let finished groups respawn. */
// FUNCTION: BIONICLE 0x4d9b40
void AISysProcess(AISYS *aisys, APIOBJECT *player, APIOBJECT *player2) {
    AIGROUP *group;
    AIANTINODE *antinode;
    AILOCATOR *locator;
    AIPATHNODE *node1;
    AIPATHNODE *node2;
    int i;
    NUMTX *mtx;
    NUVEC dir;
    NUVEC dir_001;
    NUVEC v = {0.0f, 0.0f, 1.0f};
    NUVEC nrm;
    NUVEC dp;
    float f;
    float temp;
    int ang;

    if (aisys != NULL) {
        aisys->player = player;
        aisys->player2 = player2;
        for (i = 0; i < aisys->nantinodes + 16; i++) {
            if (i < aisys->nantinodes) {
                antinode = &aisys->antinodes[i];
            } else {
                antinode = &dynamic_antinodes[i - aisys->nantinodes];
            }
            if (antinode->on_platform) {
                if (FindAlternativeSpecialObjectFn != NULL && !NuSpecialGetVisibilityFn(&antinode->platform)) {
                    FindAlternativeSpecialObjectFn(aisys, &antinode->platform);
                }
                if (NuSpecialGetVisibilityFn(&antinode->platform)) {
                    mtx = NuSpecialGetDrawMtx(&antinode->platform);
                    NuVecMtxTransform(&antinode->p, &antinode->spos, mtx);
                    antinode->miny = antinode->dminy + antinode->p.y;
                    antinode->maxy = antinode->dmaxy + antinode->p.y;
                    if (antinode->type != AIANTINODE_CIRCLE) {
                        NuVecMtxRotate(&dir, &v, mtx);
                        antinode->roty = NuAtan2D(dir.x, dir.z);
                        antinode->roty = NuAngAdd(antinode->roty, antinode->sroty);
                    }
                }
            }
        }
        locator = aisys->locators;
        for (i = 0; i < aisys->nlocators; i++, locator++) {
            if ((locator->pathinfo.path->nodes[locator->pathinfo.cnx->ix[0]].flags & 2) ||
                (locator->pathinfo.path->nodes[locator->pathinfo.cnx->ix[1]].flags & 2)) {
                node1 = &locator->pathinfo.path->nodes[locator->pathinfo.cnx->ix[0]];
                node2 = &locator->pathinfo.path->nodes[locator->pathinfo.cnx->ix[1]];
                NuVecSub(&nrm, &node2->p, &node1->p);
                NuVecNorm(&dp, &nrm);
                if (locator->pathinfo.dist > 1.0f) {
                    f = node2->r;
                } else if (locator->pathinfo.dist < 0.0f) {
                    f = node1->r;
                } else {
                    f = (1.0f - locator->pathinfo.dist) * node1->r + node2->r * locator->pathinfo.dist;
                }
                temp = dp.x;
                dp.x = dp.z * f;
                dp.z = -(temp * f);
                locator->pos = node1->p;
                NuVecScale(&dir_001, &nrm, locator->pathinfo.dist);
                NuVecAdd(&locator->pos, &locator->pos, &dir_001);
                NuVecScale(&dir_001, &dp, locator->pathinfo.width);
                NuVecAdd(&locator->pos, &locator->pos, &dir_001);
                ang = (int)(NuAtan2(nrm.x, nrm.z) * 10430.378f);
                locator->roty = NuAngAdd(ang, locator->pathroty);
            }
        }
        group = aisys->groups;
        for (i = 0; i < 16; i++, group++) {
            if (group->used) {
                if (group->alive) {
                    group->can_respawn = 0;
                } else {
                    group->can_respawn = 1;
                }
            }
        }
    }
}

/* Push an object that is inside a circular antinode round the circle toward its goal. */
// FUNCTION: BIONICLE 0x4d9eb0
static void AISysCheckAntinode_Circle(APIOBJECT *apiobj, AIANTINODE *antinode, NUVEC *dp, float min_dist_apart) {
    float dist;
    NUANG ang_obj;
    NUANG angdiff;
    NUANG max_delta_ang;

    dist = dp->x * dp->x + dp->z * dp->z;
    if (dist < min_dist_apart * min_dist_apart) {
        dp->x = apiobj->pos.x - antinode->p.x;
        dp->z = apiobj->pos.z - antinode->p.z;
        ang_obj = NuAtan2D(dp->x, dp->z);
        dp->x = apiobj->ai->goalp.x - antinode->p.x;
        dp->z = apiobj->ai->goalp.z - antinode->p.z;
        angdiff = NuAtan2D(dp->x, dp->z);
        angdiff = NuAngSub(angdiff, ang_obj);
        if (apiobj->ai->antinode_timer > 0.0f) {
            if ((!apiobj->ai->pathinfo.onpath && apiobj->ai->pathinfo.onpathlast) || apiobj->stuck_time > 1.0f) {
                if (apiobj->ai->antinode_timer < antinode_time) {
                    apiobj->ai->antinode_clockwise = !apiobj->ai->antinode_clockwise;
                    apiobj->ai->antinode_timer = antinode_reverse_time + antinode_time;
                }
            }
            if (apiobj->ai->antinode_clockwise) {
                if (angdiff < 0) {
                    angdiff += 0x10000;
                }
            } else {
                if (angdiff > 0) {
                    angdiff -= 0x10000;
                }
            }
        } else {
            if (angdiff > 0) {
                apiobj->ai->antinode_clockwise = 1;
            } else {
                apiobj->ai->antinode_clockwise = 0;
            }
        }
        if (!(antinode->flags & 2)) {
            if (apiobj->ai->antinode_timer < antinode_time) {
                apiobj->ai->antinode_timer = antinode_time;
            }
        }
        max_delta_ang = (int)(ai_moveradius / min_dist_apart * 10430.378f);
        if (angdiff > max_delta_ang) {
            angdiff = max_delta_ang;
        } else if (angdiff < -max_delta_ang) {
            angdiff = -max_delta_ang;
        }
        angdiff = NuAngAdd(ang_obj, angdiff);
        dp->x = 0.0f;
        dp->y = 0.0f;
        dp->z = min_dist_apart;
        NuVecRotateY(dp, dp, angdiff);
        apiobj->ai->movep.x = antinode->p.x + dp->x;
        apiobj->ai->movep.y = apiobj->ai->goalp.y;
        apiobj->ai->movep.z = antinode->p.z + dp->z;
        apiobj->interacting_with_antinode = 1;
    }
}

/* |f| through a separate result (name ours). */
static __inline float AIFabs(float f) {
    float result;

    *(int *)&result = *(int *)&f & 0x7fffffff;
    return result;
}

/* Push an object that is inside an elliptical antinode round the ellipse toward its goal. */
// FUNCTION: BIONICLE 0x4da0d0
static void AISysCheckAntinode_Ellipse(APIOBJECT *apiobj, AIANTINODE *antinode, NUVEC *dp, float min_dist_apart) {
    NUVEC outer;
    NUVEC gradient;
    NUVEC move_outer;
    NUVEC movep_as;
    NUVEC objpos_as;
    NUVEC goalp_as;
    float dist;
    float f;
    float ratio;
    float outer_move_dist;
    NUANG angdiff;
    NUANG ang;

    dist = dp->x * dp->x + dp->z * dp->z;
    if (dist < min_dist_apart * min_dist_apart) {
        ratio = antinode->rz / antinode->rx;
        dp->y = 0.0f;
        NuVecRotateY(&objpos_as, dp, -antinode->roty);
        ang = NuAtan2D(objpos_as.x * ratio, objpos_as.z);
        outer.x = NU_SIN_LUT(ang) * antinode->rx;
        outer.y = 0.0f;
        outer.z = NU_COS_LUT(ang) * antinode->rz;
        NuVecNorm(dp, &outer);
        NuVecScale(dp, dp, apiobj->ai->mover);
        NuVecAdd(&outer, &outer, dp);
        outer_move_dist = outer.x * outer.x + outer.z * outer.z;
        if (dist < outer_move_dist) {
            dp->x = apiobj->pos.x - antinode->p.x;
            dp->y = 0.0f;
            dp->z = apiobj->pos.z - antinode->p.z;
            NuVecRotateY(&movep_as, dp, -antinode->roty);
            ang = NuAtan2D(movep_as.x * ratio, movep_as.z);
            move_outer.x = NU_SIN_LUT(ang) * antinode->rx;
            move_outer.y = 0.0f;
            move_outer.z = NU_COS_LUT(ang) * antinode->rz;
            NuVecNorm(dp, &move_outer);
            NuVecScale(dp, dp, apiobj->ai->mover);
            NuVecAdd(&move_outer, &move_outer, dp);
            dp->x = apiobj->ai->goalp.x - antinode->p.x;
            dp->y = 0.0f;
            dp->z = apiobj->ai->goalp.z - antinode->p.z;
            NuVecRotateY(&goalp_as, dp, -antinode->roty);
            angdiff = NuAtan2D(goalp_as.x * ratio, goalp_as.z);
            angdiff = NuAngSub(angdiff, ang);
            if (apiobj->ai->antinode_timer > 0.0f) {
                if ((!apiobj->ai->pathinfo.onpath && apiobj->ai->pathinfo.onpathlast) || apiobj->stuck_time > 1.0f) {
                    if (apiobj->ai->antinode_timer < antinode_time) {
                        apiobj->ai->antinode_clockwise = !apiobj->ai->antinode_clockwise;
                        apiobj->ai->antinode_timer = antinode_reverse_time + antinode_time;
                    }
                }
                if (apiobj->ai->antinode_clockwise) {
                    if (angdiff < 0) {
                        angdiff += 0x10000;
                    }
                } else {
                    if (angdiff > 0) {
                        angdiff -= 0x10000;
                    }
                }
            } else {
                if (angdiff > 0) {
                    apiobj->ai->antinode_clockwise = 1;
                } else {
                    apiobj->ai->antinode_clockwise = 0;
                }
            }
            if (!(antinode->flags & 2)) {
                if (apiobj->ai->antinode_timer < antinode_time) {
                    apiobj->ai->antinode_timer = antinode_time;
                }
            }
            gradient.x = NU_COS_LUT(ang) * antinode->rx;
            gradient.z = -(NU_SIN_LUT(ang) * antinode->rz);
            if (angdiff < 0) {
                gradient.x = -gradient.x;
                gradient.z = -gradient.z;
            }
            if (abs(angdiff) < 1820) {
                f = (float)abs(angdiff) / 1820.0f;
                gradient.x *= f;
                gradient.z *= f;
            }
            apiobj->ai->movep.x = gradient.x + move_outer.x;
            apiobj->ai->movep.y = 0.0f;
            apiobj->ai->movep.z = gradient.z + move_outer.z;
            NuVecRotateY(&apiobj->ai->movep, &apiobj->ai->movep, antinode->roty);
            NuVecAdd(&apiobj->ai->movep, &apiobj->ai->movep, &antinode->p);
            apiobj->interacting_with_antinode = 1;
        }
    }
}

/* Push an object that is inside a rectangular antinode along its edge toward its goal. */
// FUNCTION: BIONICLE 0x4da4d0
static void AISysCheckAntinode_Rectangle(APIOBJECT *apiobj, AIANTINODE *antinode, NUVEC *dp, float min_dist_apart) {
    NUVEC gradient;
    NUVEC objpos_as;
    NUVEC goalp_as;
    float f;
    NUANG angdiff;
    NUANG ang;
    NUANG objang;

    dp->x = apiobj->ai->movep.x - antinode->p.x;
    if (dp->x > min_dist_apart || dp->x < -min_dist_apart) {
        return;
    }
    dp->z = apiobj->ai->movep.z - antinode->p.z;
    if (dp->z > min_dist_apart || dp->z < -min_dist_apart) {
        return;
    }
    if (apiobj->min.y > antinode->maxy || antinode->miny > apiobj->max.y) {
        return;
    }
    NuVecRotateY(dp, dp, -antinode->roty);
    if (AIFabs(dp->x) < antinode->rx + apiobj->ai->mover && AIFabs(dp->z) < antinode->rz + apiobj->ai->mover) {
        dp->x = apiobj->pos.x - antinode->p.x;
        dp->y = 0.0f;
        dp->z = apiobj->pos.z - antinode->p.z;
        NuVecRotateY(&objpos_as, dp, -antinode->roty);
        objang = NuAtan2D(objpos_as.x, objpos_as.z);
        dp->x = apiobj->ai->goalp.x - antinode->p.x;
        dp->y = 0.0f;
        dp->z = apiobj->ai->goalp.z - antinode->p.z;
        NuVecRotateY(&goalp_as, dp, -antinode->roty);
        angdiff = NuAtan2D(goalp_as.x, goalp_as.z);
        angdiff = NuAngSub(angdiff, objang);
        if (apiobj->ai->antinode_timer > 0.0f) {
            if ((!apiobj->ai->pathinfo.onpath && apiobj->ai->pathinfo.onpathlast) || apiobj->stuck_time > 1.0f) {
                if (apiobj->ai->antinode_timer < antinode_time) {
                    apiobj->ai->antinode_clockwise = !apiobj->ai->antinode_clockwise;
                    apiobj->ai->antinode_timer = antinode_reverse_time + antinode_time;
                }
            }
            if (apiobj->ai->antinode_clockwise) {
                if (angdiff < 0) {
                    angdiff += 0x10000;
                }
            } else {
                if (angdiff > 0) {
                    angdiff -= 0x10000;
                }
            }
        } else {
            if (angdiff > 0) {
                apiobj->ai->antinode_clockwise = 1;
            } else {
                apiobj->ai->antinode_clockwise = 0;
            }
        }
        if (!(antinode->flags & 2)) {
            if (apiobj->ai->antinode_timer < antinode_time) {
                apiobj->ai->antinode_timer = antinode_time;
            }
        }
        ang = NuAtan2D(antinode->rx, antinode->rz);
        objang = NuAngAdd(objang, 0);
        if (objang > 0x8000 - ang) {
            apiobj->ai->movep.x = (apiobj->ai->mover + antinode->rx) * NU_SIN_LUT(objang);
            gradient.x = -1.0f;
            apiobj->ai->movep.z = -(apiobj->ai->mover + antinode->rz);
            gradient.z = 0.0f;
        } else if (objang > ang) {
            apiobj->ai->movep.x = apiobj->ai->mover + antinode->rx;
            gradient.z = -1.0f;
            apiobj->ai->movep.z = (apiobj->ai->mover + antinode->rz) * NU_COS_LUT(objang);
            gradient.x = 0.0f;
        } else if (objang > -ang) {
            apiobj->ai->movep.x = (apiobj->ai->mover + antinode->rx) * NU_SIN_LUT(objang);
            gradient.x = 1.0f;
            apiobj->ai->movep.z = apiobj->ai->mover + antinode->rz;
            gradient.z = 0.0f;
        } else if (objang > ang - 0x8000) {
            apiobj->ai->movep.x = -(apiobj->ai->mover + antinode->rx);
            gradient.z = 1.0f;
            apiobj->ai->movep.z = (apiobj->ai->mover + antinode->rz) * NU_COS_LUT(objang);
            gradient.x = 0.0f;
        } else {
            apiobj->ai->movep.x = (apiobj->ai->mover + antinode->rx) * NU_SIN_LUT(objang);
            gradient.x = -1.0f;
            apiobj->ai->movep.z = -(apiobj->ai->mover + antinode->rz);
            gradient.z = 0.0f;
        }
        if (angdiff < 0) {
            gradient.x = -gradient.x;
            gradient.z = -gradient.z;
        }
        if (abs(angdiff) < 1820) {
            f = (float)abs(angdiff) / 1820.0f;
            gradient.x *= f;
            gradient.z *= f;
        }
        apiobj->ai->movep.x = gradient.x + apiobj->ai->movep.x;
        apiobj->ai->movep.y = 0.0f;
        apiobj->ai->movep.z = gradient.z + apiobj->ai->movep.z;
        NuVecRotateY(&apiobj->ai->movep, &apiobj->ai->movep, antinode->roty);
        NuVecAdd(&apiobj->ai->movep, &apiobj->ai->movep, &antinode->p);
        apiobj->interacting_with_antinode = 1;
    }
}

/* Free the dynamic antinodes made for one frame (inline here; 0x4e0870 is its own copy). */
__inline void AIAntinodeCullSingleFrame(void) {
    int i;

    for (i = 0; i < 16; i++) {
        if (dynamic_antinodes[i].used && (dynamic_antinodes[i].flags & 4)) {
            memset(&dynamic_antinodes[i], 0, sizeof(AIANTINODE));
        }
    }
}

/* Push each character that overlaps an active antinode round it. */
// FUNCTION: BIONICLE 0x4da940
void AISysCreatureAntinodeInteraction(AISYS *aisys, int nobjs, APIOBJECT **apiobjs, int *dontpush) {
    APIOBJECT *apiobj;
    int i;
    int j;
    AIANTINODE *antinode;
    AIANTINODE *active_antinodes[144];
    int nantinodes;
    NUVEC dp;
    float min_dist_apart;

    if (aisys != NULL) {
        nantinodes = 0;
        antinode = aisys->antinodes;
        for (i = 0; i < aisys->nantinodes; i++, antinode++) {
            if (nantinodes >= 144) {
                break;
            }
            if (antinode->used && (!antinode->on_platform || NuSpecialGetVisibilityFn(&antinode->platform))) {
                active_antinodes[nantinodes++] = antinode;
            }
        }
        antinode = dynamic_antinodes;
        for (i = 0; i < 16; i++, antinode++) {
            if (nantinodes >= 144) {
                break;
            }
            if (antinode->used && (!antinode->on_platform || NuSpecialGetVisibilityFn(&antinode->platform))) {
                active_antinodes[nantinodes++] = antinode;
            }
        }
        if (nantinodes != 0) {
            for (i = 0; i < nobjs; i++) {
                apiobj = apiobjs[i];
                if (!apiobj->ignore_antinodes && !apiobj->player_control) {
                    for (j = 0; j < nantinodes; j++) {
                        antinode = active_antinodes[j];
                        if (NuSpecialExistsFn(&apiobj->ignore_platforms_antinodes) &&
                            NuSpecialCompare(&apiobj->ignore_platforms_antinodes, &antinode->platform)) {
                            continue;
                        }
                        if ((1LL << apiobj->objid) & antinode->ignore_mask) {
                            continue;
                        }
                        min_dist_apart = apiobj->ai->mover + antinode->r;
                        dp.x = apiobj->ai->movep.x - antinode->p.x;
                        if (dp.x > min_dist_apart || dp.x < -min_dist_apart) {
                            continue;
                        }
                        dp.z = apiobj->ai->movep.z - antinode->p.z;
                        if (dp.z > min_dist_apart || dp.z < -min_dist_apart) {
                            continue;
                        }
                        if (apiobj->min.y > antinode->maxy || antinode->miny > apiobj->max.y) {
                            continue;
                        }
                        checkantinodefns[antinode->type](apiobj, antinode, &dp, min_dist_apart);
                    }
                }
            }
        }
    }
    AIAntinodeCullSingleFrame();
}

/* Keep characters from overlapping: push the one that matters less away from the other,
 * and share the antinode steering direction between characters that meet. */
// FUNCTION: BIONICLE 0x4dab90
void AISysCreatureInteraction2D(AISYS *aisys, int nobjs, APIOBJECT **apiobjs, int *dontpush, float _FRAMETIME) {
    APIOBJECT *apiobj;
    APIOBJECT *apiobj2;
    int i;
    int j;
    NUVEC dp;
    float f;
    float min_dist_apart;
    float dist;
    int dontpush1;
    int dontpush2;

    for (i = 0; i < nobjs; i++) {
        apiobj = apiobjs[i];
        apiobj->ai->antinode_timer -= _FRAMETIME;
        if (apiobj->ai->antinode_timer < 0.0f) {
            apiobj->ai->antinode_timer = 0.0f;
        }
    }
    for (i = 0; i < nobjs - 1; i++) {
        apiobj = apiobjs[i];
        for (j = i + 1; j < nobjs; j++) {
            apiobj2 = apiobjs[j];
            min_dist_apart = apiobj->ai->mover + apiobj2->ai->mover;
            dp.x = apiobj->ai->movep.x - apiobj2->ai->movep.x;
            if (dp.x > min_dist_apart || dp.x < -min_dist_apart) {
                continue;
            }
            dp.z = apiobj->ai->movep.z - apiobj2->ai->movep.z;
            if (dp.z > min_dist_apart || dp.z < -min_dist_apart) {
                continue;
            }
            if (apiobj->min.y > apiobj2->max.y || apiobj2->min.y > apiobj->max.y) {
                continue;
            }
            if (apiobj->no_collision_obj == apiobj2 || apiobj2->no_collision_obj == apiobj) {
                continue;
            }
            if ((1LL << apiobj2->objid) & apiobj->ai->dont_avoid_mask) {
                dontpush1 = 1;
            } else {
                dontpush1 = dontpush[i];
            }
            if ((1LL << apiobj->objid) & apiobj2->ai->dont_avoid_mask) {
                dontpush2 = 1;
            } else {
                dontpush2 = dontpush[j];
            }
            if (apiobj->player_control) {
                dontpush1 = 1;
            }
            if (apiobj2->player_control) {
                dontpush2 = 1;
            }
            if (apiobj2->push_priority < apiobj->push_priority) {
                dontpush1 = 1;
                if (dontpush2) {
                    continue;
                }
            } else if (apiobj2->push_priority > apiobj->push_priority) {
                dontpush2 = 1;
                if (dontpush1) {
                    continue;
                }
            } else {
                continue;
            }
            dist = NuFsqrt(dp.x * dp.x + dp.z * dp.z);
            if (dist < min_dist_apart) {
                f = min_dist_apart - dist;
                dp.y = 0.0f;
                if (dontpush1) {
                    if (apiobj->push_priority > apiobj2->priority_pushed_by) {
                        f = SlowButSafeDiv(f, dist);
                        NuVecScale(&dp, &dp, f);
                        NuVecSub(&apiobj2->ai->movep, &apiobj2->ai->movep, &dp);
                        apiobj2->priority_pushed_by = apiobj->push_priority;
                    }
                } else if (dontpush2) {
                    if (apiobj2->push_priority > apiobj->priority_pushed_by) {
                        f = SlowButSafeDiv(f, dist);
                        NuVecScale(&dp, &dp, f);
                        NuVecAdd(&apiobj->ai->movep, &apiobj->ai->movep, &dp);
                        apiobj->priority_pushed_by = apiobj2->push_priority;
                    }
                } else {
                    f = SlowButSafeDiv(f, dist);
                        NuVecScale(&dp, &dp, f);
                    NuVecSub(&apiobj2->ai->movep, &apiobj2->ai->movep, &dp);
                }
            }
            if (apiobj->ai->antinode_timer > antinode_time && apiobj2->ai->antinode_timer > antinode_time) {
                if (apiobj->ai->antinode_timer > apiobj2->ai->antinode_timer) {
                    apiobj2->ai->antinode_timer = apiobj->ai->antinode_timer;
                    apiobj2->ai->antinode_clockwise = apiobj->ai->antinode_clockwise;
                } else {
                    apiobj->ai->antinode_timer = apiobj2->ai->antinode_timer;
                    apiobj->ai->antinode_clockwise = apiobj2->ai->antinode_clockwise;
                }
            } else if (apiobj2->ai->antinode_timer > antinode_time) {
                apiobj->ai->antinode_timer = apiobj2->ai->antinode_timer;
                apiobj->ai->antinode_clockwise = apiobj2->ai->antinode_clockwise;
            } else if (apiobj->ai->antinode_timer > 0.0f) {
                apiobj2->ai->antinode_timer = apiobj->ai->antinode_timer;
                apiobj2->ai->antinode_clockwise = apiobj->ai->antinode_clockwise;
            }
            if ((apiobj2->flags ^ apiobj->flags) & 1) {
                apiobj->ai->been_spotted = 1;
                apiobj2->ai->been_spotted = 1;
            }
        }
    }
    AISysCreatureAntinodeInteraction(aisys, nobjs, apiobjs, dontpush);
}

/* Advance the path's search checksum and clear the checksums of the connections of the
 * next node in turn (name ours). */
// FUNCTION: BIONICLE 0x4db120
static void AIPathResetSearch(AIPATH *path) {
    AIPATHNODE *node;
    int i;

    if (path != NULL && path->nodes != NULL && path->nnodes != 0) {
        path->search_checksum++;
        if (path->search_checksum == 0) {
            path->search_checksum = 1;
        }
        path->search_resetnode++;
        if (path->search_resetnode >= path->nnodes) {
            path->search_resetnode = 0;
        }
        node = &path->nodes[path->search_resetnode];
        for (i = 0; i < node->ncnx; i++) {
            node->cnxs[i]->last_checksum = 0;
        }
    }
}

/* Work out whether a locator sits on its path connection. */
// FUNCTION: BIONICLE 0x4db180
void AISysGetLocatorPathPos(AISYS *aisys, AILOCATOR *locator, int numchecks, int ground) {
    NUVEC vec;
    float rng1;
    float rng2;
    AIPATHCNX *cnx;

    locator->pathinfo.onpathlast = locator->pathinfo.onpath;
    locator->pathinfo.onpath = 0;
    if (aisys != NULL && aisys->aipathsys != NULL && aisys->aipathsys->npaths != 0) {
        if (locator->pathinfo.path == NULL) {
            locator->pathinfo.nextcheck = 0;
        }
        AIPathResetSearch(locator->pathinfo.path);
        cnx = locator->pathinfo.cnx;
        if (cnx != NULL) {
            rng1 = NuVecXZDist(&locator->pos, &locator->pathinfo.path->nodes[cnx->ix[0]].p, &vec);
            rng2 = NuVecXZDist(&locator->pos, &locator->pathinfo.path->nodes[cnx->ix[1]].p, &vec);
            if (rng1 < locator->pathinfo.path->nodes[cnx->ix[0]].r || rng2 < locator->pathinfo.path->nodes[cnx->ix[1]].r) {
                locator->pathinfo.onpath = 1;
            }
        }
    }
}

/* Put a character on a path, working out which special routes it may use. */
// FUNCTION: BIONICLE 0x4db270
void AISysCharacterSetPath(AIPACKET *ai, AIPATH *path) {
    int i;
    AIROUTE *sroute;

    if (ai->pathinfo.path != path) {
        memset(&ai->pathinfo, 0, sizeof(AIPATHINFO));
        ai->pathinfo.path = path;
        ai->routesavailable = 0;
        ai->insidenodeix = -1;
        ai->current_route = 255;
        ai->next_route = 0;
        if (path != NULL) {
            for (i = 0; i < path->nspecialroutes; i++) {
                sroute = &path->specialroutes[i];
                if (sroute->users & ai->typemask) {
                    ai->routesavailable |= 1LL << i;
                }
            }
        }
    }
}

/* Shortest distance between two nodes of a path along the route tables (cached for the
 * unrestricted case); FLT_MAX if there is none. */
// FUNCTION: BIONICLE 0x4db330
float AIPathNodeDistanceToPathNode(AIPATH *path, int fromix, int toix, int sroute_ix, int forbidden_mask) {
    float d1;
    AIPATHCNX *cnx;
    AIPATHCNX *prev_cnx;
    int cnxix;
    int i;
    int nodeix;
    AIPATHNODE *node;
    AIPATHNODE *fromnode;
    AIPATHNODE *tonode;
    AIROUTE *sroute;
    float *pdist;
    float dist;
    float d2;
    float best;
    float total;
    prev_cnx = NULL;
    sroute = NULL;
    pdist = NULL;
    dist = 0.0f;

    if (path->routes == NULL) {
        return FLT_MAX;
    }
    if (fromix == toix) {
        return 0.0f;
    }
    fromnode = &path->nodes[fromix];
    tonode = &path->nodes[toix];
    if (forbidden_mask == 0 && sroute_ix == 255) {
        if (fromnode->distance_ixs[0] == toix) {
            return fromnode->distances[0];
        }
        if (fromnode->distance_ixs[1] == toix) {
            return fromnode->distances[1];
        }
        fromnode->distance_ixs[1] = fromnode->distance_ixs[0];
        fromnode->distances[1] = fromnode->distances[0];
        fromnode->distance_ixs[0] = toix;
        fromnode->distances[0] = 0.0f;
        pdist = &fromnode->distances[0];
    }
    nodeix = (int)(fromnode - path->nodes);
    node = fromnode;
    if (sroute_ix != 255) {
        sroute = &path->specialroutes[sroute_ix];
        if (!(fromnode->routes & (1LL << sroute_ix))) {
            return FLT_MAX;
        }
    }
    while (node != tonode) {
        if (sroute != NULL) {
            if (!(tonode->routes & (1LL << sroute_ix))) {
                best = FLT_MAX;
                for (i = 0; i < sroute->nexits; i++) {
                    if (sroute->exitnodes[i] == fromix) {
                        d1 = 0.0f;
                    } else {
                        d1 = AIPathNodeDistanceToPathNode(path, fromix, sroute->exitnodes[i], sroute_ix, 0);
                    }
                    d2 = sroute->exitnodes[i] == toix ? 0.0f : AIPathNodeDistanceToPathNode(path, sroute->exitnodes[i], toix, 255, 1LL << sroute_ix);
                    total = !(d1 != FLT_MAX && d2 != FLT_MAX) ? FLT_MAX : d1 + d2;
                    if (total < best) {
                        best = total;
                    }
                }
                if (best != FLT_MAX) {
                    dist += best;
                    break;
                }
                if (pdist != NULL) {
                    *pdist = FLT_MAX;
                }
                return FLT_MAX;
            }
            /* The PS2 build warns here (NuWarning at 0x2af9f8), sets cnxix to 255 and joins the test below
             * (0x2afb18), so this failure has no result-pointer block of its own; the original's slot order
             * (dist below pdist, 0x4db353/0x4db357) counts one block fewer than a separate return gives. */
            if (sroute->remap_full2reduced[nodeix] < sroute->nnodes && sroute->remap_full2reduced[toix] < sroute->nnodes) {
                cnxix = sroute->routes[sroute->remap_full2reduced[nodeix]][sroute->remap_full2reduced[toix]];
            } else {
                cnxix = 255;
            }
        } else {
            cnxix = path->routes[nodeix][toix];
        }
        if (cnxix == 255) {
            if (pdist != NULL) {
                *pdist = FLT_MAX;
            }
            return FLT_MAX;
        }
        cnx = node->cnxs[cnxix];
        if (cnx == NULL) {
            return FLT_MAX;
        }
        if (forbidden_mask & cnx->routes) {
            if (pdist != NULL) {
                *pdist = FLT_MAX;
            }
            return FLT_MAX;
        }
        if (prev_cnx == cnx) {
            break;
        }
        prev_cnx = cnx;
        if (nodeix == cnx->ix[0]) {
            nodeix = cnx->ix[1];
        } else {
            nodeix = cnx->ix[0];
        }
        dist += cnx->dist;
        node = &path->nodes[nodeix];
    }
    if (pdist != NULL) {
        *pdist = dist;
    }
    return dist;
}

// FUNCTION: BIONICLE 0x4db690
AILOCATOR *AIPathFindLocator(AISYS *aisys, char *name) {
    int i;

    if (aisys != NULL) {
        for (i = 0; i < aisys->nlocators; i++) {
            if (NuStrICmp(aisys->locators[i].name, name) == 0) {
                return &aisys->locators[i];
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4db6f0
AIAREA *AISysFindArea(AISYS *aisys, char *name) {
    AIAREA *aiarea;
    int i;

    if (aisys != NULL) {
        for (i = 0; i < aisys->nareas; i++) {
            aiarea = &aisys->areas[i];
            if (NuStrICmp(name, aiarea->name) == 0) {
                return aiarea;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4db740
AIPATH *AISysFindPath(AISYS *aisys, char *name) {
    int i;

    if (aisys != NULL && aisys->aipathsys != NULL) {
        for (i = 0; i < aisys->aipathsys->npaths; i++) {
            if (NuStrICmp(aisys->aipathsys->paths[i]->name, name) == 0) {
                return aisys->aipathsys->paths[i];
            }
        }
    }
    return NULL;
}

// GLOBAL: BIONICLE 0x608820
static float pathtol = 0.05f;

// GLOBAL: BIONICLE 0x608824
static float maxmoveheight = 0.5f;

// GLOBAL: BIONICLE 0x608828
static float minmoveheight = -0.5f;

// GLOBAL: BIONICLE 0x60882c
int new_retreat = 1;

// GLOBAL: BIONICLE 0x6c6f70
PREPARINGFORSPECIALMOVE *PreparingForSpecialMoveFn;

// GLOBAL: BIONICLE 0x6c6f74
MIDSPECIALMOVE *MidSpecialMoveFn;

// GLOBAL: BIONICLE 0x6c6f78
GETNAMEDAPIOBJECT *GetNamedAPIObjectFn;

/* Find a node of a path (the level path by default) by name. */
// FUNCTION: BIONICLE 0x4db790
AIPATHNODE *AIPathFindNode(AISYS *aisys, AIPATH *path, char *name) {
    int i;

    if (path == NULL) {
        if (aisys != NULL && aisys->aipathsys != NULL && aisys->aipathsys->npaths != 0) {
            path = aisys->aipathsys->levelpath;
        }
    }
    if (path != NULL) {
        for (i = 0; i < path->nnodes; i++) {
            if (path->nodes[i].name != NULL && NuStrICmp(path->nodes[i].name, name) == 0) {
                return &path->nodes[i];
            }
        }
    }
    return NULL;
}

/* Find the connection joining two named nodes, and whether it runs from the first to the
 * second (*dir = 1). */
// FUNCTION: BIONICLE 0x4db800
AIPATHCNX *AIPAthFindPathCnx(AISYS *aisys, AIPATH *path, char *from, char *to, int *dir) {
    AIPATHNODE *nodefrom;
    AIPATHNODE *nodeto;
    int i;
    int toix;

    if (path == NULL) {
        if (aisys != NULL && aisys->aipathsys != NULL && aisys->aipathsys->npaths != 0) {
            path = aisys->aipathsys->levelpath;
        }
    }
    if (path != NULL) {
        nodefrom = AIPathFindNode(aisys, path, from);
        nodeto = AIPathFindNode(aisys, path, to);
        if (nodefrom != NULL && nodeto != NULL && nodefrom != nodeto) {
            toix = (int)(nodeto - path->nodes);
            for (i = 0; i < nodefrom->ncnx; i++) {
                if (nodefrom->cnxs[i]->ix[0] == toix) {
                    *dir = 1;
                    return nodefrom->cnxs[i];
                }
                if (nodefrom->cnxs[i]->ix[1] == toix) {
                    *dir = 0;
                    return nodefrom->cnxs[i];
                }
            }
        }
    }
    return NULL;
}

/* Refresh a node that sits on a moving platform: its position, the connections it ends
 * and whether it is currently usable. */
// FUNCTION: BIONICLE 0x4db8c0
void AIPathNodeUpdatePos(AISYS *aisys, AIPATH *path, AIPATHNODE *node1) {
    int i;
    int ix;
    AIPATHNODE *node2;
    AIPATHCNX *cnx_2;
    NUVEC dp;
    NUVEC lastp;
    NUINSTANIM *instanim;

    if (node1->on_platform) {
        ix = (int)(node1 - path->nodes);
        if (!(path->updatedpos[ix / 8] & (1 << (ix % 8)))) {
            path->updatedpos[ix / 8] |= 1 << (ix % 8);
            if (node1->flags & 4) {
                if (!NuSpecialGetVisibilityFn(&node1->platform)) {
                    return;
                }
                node1->flags &= ~4;
                for (i = 0; i < node1->ncnx; i++) {
                    cnx_2 = node1->cnxs[i];
                    if (cnx_2->ix[0] == ix) {
                        node2 = &path->nodes[cnx_2->ix[1]];
                    } else {
                        node2 = &path->nodes[cnx_2->ix[0]];
                    }
                    if (!(node2->flags & 4)) {
                        cnx_2->flags[0] &= ~0x10000000;
                        cnx_2->flags[1] &= ~0x10000000;
                    }
                }
            } else {
                if (!NuSpecialGetVisibilityFn(&node1->platform) && (FindAlternativeSpecialObjectFn == NULL || !FindAlternativeSpecialObjectFn(aisys, &node1->platform))) {
                    node1->flags |= 4;
                    for (i = 0; i < node1->ncnx; i++) {
                        cnx_2 = node1->cnxs[i];
                        cnx_2->flags[0] |= 0x10000000;
                        cnx_2->flags[1] |= 0x10000000;
                    }
                    return;
                }
            }
            lastp = node1->p;
            NuVecMtxTransform(&node1->p, &node1->spos, NuSpecialGetDrawMtx(&node1->platform));
            node1->miny = node1->dminy + node1->p.y;
            node1->maxy = node1->dmaxy + node1->p.y;
            for (i = 0; i < node1->ncnx; i++) {
                cnx_2 = node1->cnxs[i];
                if (cnx_2->ix[0] == ix) {
                    node2 = &path->nodes[cnx_2->ix[1]];
                    cnx_2->xzdist = NuVecXZDist(&node2->p, &node1->p, &dp);
                    cnx_2->roty = (int)(NuAtan2(dp.x, dp.z) * 10430.378f);
                } else {
                    node2 = &path->nodes[cnx_2->ix[0]];
                    cnx_2->xzdist = NuVecXZDist(&node1->p, &node2->p, &dp);
                    cnx_2->roty = (int)(NuAtan2(dp.x, dp.z) * 10430.378f);
                }
                if (cnx_2->max_xzdist != 0.0f) {
                    if (node2->r + node1->r + cnx_2->max_xzdist < cnx_2->xzdist) {
                        cnx_2->flags[0] |= 0x08000000;
                        cnx_2->flags[1] |= 0x08000000;
                    } else {
                        cnx_2->flags[0] &= ~0x08000000;
                        cnx_2->flags[1] &= ~0x08000000;
                    }
                }
            }
            if (node1->p.x == lastp.x && node1->p.y == lastp.y && node1->p.z == lastp.z &&
                ((instanim = NuSpecialGetInstAnim(&node1->platform)) == NULL || !instanim->playing || instanim->tfactor == 0.0f)) {
                node1->flags &= ~2;
            } else {
                node1->flags |= 2;
            }
        }
    }
}

#define WC_FOUND() \
    do { \
        if (pathinfo != NULL) { \
            pathinfo->dir = 0; \
            pathinfo->cnx = cnx; \
            pathinfo->onpath = 1; \
            pathinfo->narrow_path = narrow_path; \
            pathinfo->dist = rotdp.z / cnx->xzdist; \
            pathinfo->width = rotdp.x; \
        } \
        return 1; \
    } while (0)

/* Test whether a point (with radius r) lies inside a connection, working in the
 * connection's own frame: the swept-circle between its two nodes. Fills in pathinfo. */
// FUNCTION: BIONICLE 0x4dbbb0
__inline int WithinConnection(AISYS *aisys, NUVEC *p, AIPATH *path, AIPATHCNX *cnx, int ground, AIPATHCNX *current_cnx, int current_route, int objid, AIPATHINFO *pathinfo, float r, int check_checksum) {
    AIPATHNODE *node1;
    AIPATHNODE *node2;
    float miny;
    float maxy;
    NUVEC rotdp;
    NUVEC vec;
    NUVEC rotdp2;
    NUANG theta;
    NUVEC dp;
    float r1;
    float r2;
    int narrow_path;
    float result;
    float rng;
    float cosdist;

    if (check_checksum) {
        if (cnx->last_checksum == path->search_checksum) {
            return 0;
        }
        cnx->last_checksum = path->search_checksum;
    }
    if (255 != current_route && current_cnx != NULL && !(cnx->routes & (1LL << current_route))) {
        if (current_cnx->ix[0] == cnx->ix[0] || current_cnx->ix[0] == cnx->ix[1]) {
            node1 = &path->nodes[current_cnx->ix[0]];
        } else if (current_cnx->ix[1] == cnx->ix[0] || current_cnx->ix[1] == cnx->ix[1]) {
            node1 = &path->nodes[current_cnx->ix[1]];
        } else {
            return 0;
        }
        if (node1 == NULL) {
            return 0;
        }
        if (!(node1->routeaccess & (1LL << current_route))) {
            return 0;
        }
    }
    node1 = &path->nodes[cnx->ix[0]];
    node2 = &path->nodes[cnx->ix[1]];
    narrow_path = 0;
    if (node1->r > pathtol + r) {
        r1 = node1->r - r;
    } else {
        narrow_path = 1;
        r1 = node1->r;
    }
    if (node2->r > pathtol + r) {
        r2 = node2->r - r;
    } else {
        narrow_path = 1;
        r2 = node2->r;
    }
    if (node1->on_platform && !(path->updatedpos[cnx->ix[0] / 8] & (1 << (cnx->ix[0] % 8)))) {
        AIPathNodeUpdatePos(aisys, path, node1);
    }
    if (node2->on_platform && !(path->updatedpos[cnx->ix[1] / 8] & (1 << (cnx->ix[1] % 8)))) {
        AIPathNodeUpdatePos(aisys, path, node2);
    }
    vec.x = p->x - node1->p.x;
    vec.z = p->z - node1->p.z;
    NuVecRotateY(&rotdp, &vec, -cnx->roty);
    rng = r2 - r1;
    if (cnx->xzdist < AIFabs(rng)) {
        if (r2 > r1) {
            node1 = node2;
            r1 = r2;
        }
        if (p->y < node1->miny) {
            return 0;
        }
        if (p->y > node1->maxy) {
            return 0;
        }
        vec.x = p->x - node1->p.x;
        vec.z = p->z - node1->p.z;
        result = vec.x * vec.x + vec.z * vec.z;
        /* Each arm compares the squared radius as it comes off the x87 stack, never
         * stored (0x4dbe20-0x4dbe2e; 0x4dbfc3 and 0x4dc02c-0x4dc037 jump into it). */
        if (!(r1 * r1 >= result)) {
            return 0;
        }
        WC_FOUND();
    } else {
        if (rotdp.x < 0.0f) {
            if (-rotdp.x > r1 && -rotdp.x > r2) {
                return 0;
            }
        } else if (rotdp.x > r1 && rotdp.x > r2) {
            return 0;
        }
        if (rotdp.z < -r1) {
            return 0;
        }
        if (r2 + cnx->xzdist < rotdp.z) {
            return 0;
        }
        theta = NuASin(rng / cnx->xzdist);
        rotdp2 = rotdp;
        if (rotdp2.x < 0.0f) {
            rotdp2.x = -rotdp2.x;
        }
        NuVecRotateY(&rotdp2, &rotdp2, -theta);
        if (rotdp2.z < 0.0f) {
            if (p->y < node1->miny) {
                return 0;
            }
            if (p->y > node1->maxy) {
                return 0;
            }
            result = NuVecXZDistSqr(p, &node1->p, &dp);
            if (r1 * r1 >= result) {
                WC_FOUND();
            }
            return 0;
        } else if (cosdist = NU_COS_LUT(theta) * cnx->xzdist, rotdp2.z > cosdist) {
            if (p->y < node2->miny) {
                return 0;
            }
            if (p->y > node2->maxy) {
                return 0;
            }
            result = NuVecXZDistSqr(p, &node2->p, &dp);
            if (r2 * r2 >= result) {
                WC_FOUND();
            }
            return 0;
        } else {
            if (rotdp.z < r1) {
                miny = node1->miny;
                maxy = node1->maxy;
            } else if (cnx->xzdist - r2 < rotdp.z) {
                miny = node2->miny;
                maxy = node2->maxy;
            } else {
                float t = (rotdp.z - r1) / (cnx->xzdist - (r2 + r1));

                miny = (1.0f - t) * node1->miny + t * node2->miny;
                maxy = (1.0f - t) * node1->maxy + t * node2->maxy;
            }
            if (p->y < miny) {
                return 0;
            }
            if (p->y > maxy) {
                return 0;
            }
            if (rotdp2.x < r1) {
                WC_FOUND();
            }
            return 0;
        }
    }
}

/* The copy the original inlines into AISysGetPathPos (it also has the out-of-line one above). */
static __forceinline int WithinConnectionInl(AISYS *aisys, NUVEC *p, AIPATH *path, AIPATHCNX *cnx, int ground, AIPATHCNX *current_cnx, int current_route, int objid, AIPATHINFO *pathinfo, float r, int check_checksum) {
    AIPATHNODE *node1;
    AIPATHNODE *node2;
    float miny;
    float maxy;
    NUVEC rotdp;
    NUVEC vec;
    NUVEC rotdp2;
    NUANG theta;
    NUVEC dp;
    float r1;
    float r2;
    int narrow_path;
    float result;
    float rng;
    float maxz;

    if (check_checksum) {
        if (cnx->last_checksum == path->search_checksum) {
            return 0;
        }
        cnx->last_checksum = path->search_checksum;
    }
    if (255 != current_route && current_cnx != NULL && !(cnx->routes & (1LL << current_route))) {
        unsigned char shared = current_cnx->ix[0];

        if (shared != cnx->ix[0] && shared != cnx->ix[1]) {
            shared = current_cnx->ix[1];
            if (shared != cnx->ix[0] && shared != cnx->ix[1]) {
                return 0;
            }
        }
        node1 = &path->nodes[shared];
        if (node1 == NULL) {
            return 0;
        }
        if (!(node1->routeaccess & (1LL << current_route))) {
            return 0;
        }
    }
    node1 = &path->nodes[cnx->ix[0]];
    node2 = &path->nodes[cnx->ix[1]];
    narrow_path = 0;
    if (node1->r > pathtol + r) {
        r1 = node1->r - r;
    } else {
        narrow_path = 1;
        r1 = node1->r;
    }
    if (node2->r > pathtol + r) {
        r2 = node2->r - r;
    } else {
        narrow_path = 1;
        r2 = node2->r;
    }
    if (node1->on_platform && !(path->updatedpos[cnx->ix[0] / 8] & (1 << (cnx->ix[0] % 8)))) {
        AIPathNodeUpdatePos(aisys, path, node1);
    }
    if (node2->on_platform && !(path->updatedpos[cnx->ix[1] / 8] & (1 << (cnx->ix[1] % 8)))) {
        AIPathNodeUpdatePos(aisys, path, node2);
    }
    vec.x = p->x - node1->p.x;
    vec.z = p->z - node1->p.z;
    NuVecRotateY(&rotdp, &vec, -cnx->roty);
    rng = r2 - r1;
    if (cnx->xzdist < AIFabs(rng)) {
        if (r2 > r1) {
            node1 = node2;
            r1 = r2;
        }
        if (p->y < node1->miny) {
            return 0;
        }
        if (p->y > node1->maxy) {
            return 0;
        }
        vec.x = p->x - node1->p.x;
        vec.z = p->z - node1->p.z;
        result = vec.x * vec.x + vec.z * vec.z;
        if (r1 * r1 >= result) {
            WC_FOUND();
        }
        return 0;
    } else {
        if (rotdp.x < 0.0f) {
            float negx = -rotdp.x;

            if (negx > r1 && negx > r2) {
                return 0;
            }
        } else if (rotdp.x > r1 && rotdp.x > r2) {
            return 0;
        }
        if (rotdp.z < -r1) {
            return 0;
        }
        if (r2 + cnx->xzdist < rotdp.z) {
            return 0;
        }
        theta = NuASin(rng / cnx->xzdist);
        rotdp2 = rotdp;
        if (rotdp2.x < 0.0f) {
            rotdp2.x = -rotdp2.x;
        }
        NuVecRotateY(&rotdp2, &rotdp2, -theta);
        if (rotdp2.z < 0.0f) {
            if (p->y < node1->miny) {
                return 0;
            }
            if (p->y > node1->maxy) {
                return 0;
            }
            result = NuVecXZDistSqr(p, &node1->p, &dp);
            if (r1 * r1 >= result) {
                WC_FOUND();
            }
            return 0;
        } else if (maxz = NU_COS_LUT(theta) * cnx->xzdist, rotdp2.z > maxz) {
            if (p->y < node2->miny) {
                return 0;
            }
            if (p->y > node2->maxy) {
                return 0;
            }
            result = NuVecXZDistSqr(p, &node2->p, &dp);
            if (r2 * r2 >= result) {
                WC_FOUND();
            }
            return 0;
        } else {
            if (rotdp.z < r1) {
                miny = node1->miny;
                maxy = node1->maxy;
            } else if (cnx->xzdist - r2 < rotdp.z) {
                miny = node2->miny;
                maxy = node2->maxy;
            } else {
                float t = (rotdp.z - r1) / (cnx->xzdist - (r2 + r1));

                miny = (1.0f - t) * node1->miny + t * node2->miny;
                maxy = (1.0f - t) * node1->maxy + t * node2->maxy;
            }
            if (p->y < miny) {
                return 0;
            }
            if (p->y > maxy) {
                return 0;
            }
            if (rotdp2.x < r1) {
                WC_FOUND();
            }
            return 0;
        }
    }
    return 0;
}

/* Pick the next special route that both the connection and the character allow
 * (name ours). */
// FUNCTION: BIONICLE 0x4dc120
static void AIPacketSelectRoute(AIPACKET *ai) {
    unsigned char nroutes;
    int route;
    int start_route;
    unsigned short avail;

    nroutes = ai->pathinfo.path->nspecialroutes;
    if (nroutes != 0 && ai->pathinfo.cnx != NULL && (ai->pathinfo.cnx->routes & ai->routesavailable) != 0) {
        avail = ai->pathinfo.cnx->routes & ai->routesavailable;
        start_route = ai->next_route;
        if (start_route < 0 || start_route >= nroutes) {
            start_route = 0;
        }
        route = start_route;
        do {
            if (avail & (1LL << route)) {
                ai->current_route = route;
                ai->next_route = route + 1;
                return;
            }
            route++;
            if (route >= nroutes) {
                route = 0;
            }
        } while (route != start_route);
    }
}

/* Put a character on a connection, going in direction dir, if it may use it. */
// FUNCTION: BIONICLE 0x4dc1c0
void AISysCharacterSetPathCnx(AIPACKET *ai, NUVEC *pos, AIPATHCNX *cnx, int dir) {
    AIPATHNODE *node1;
    NUVEC rotdp;
    NUVEC dp;

    if (cnx == NULL || ai->apiobj == NULL) {
        ai->pathinfo.cnx = cnx;
        ai->current_route = 255;
        ai->next_route = 0;
    } else if (ai->pathinfo.cnx != cnx || ai->pathinfo.dir != dir || (ai->pathinfo.onpath && !ai->pathinfo.checkedroute)) {
        if (cnx->flags[dir] != 0) {
            if (cnx->flags[dir] & 0x98000000) {
                AIPacketSelectRoute(ai);
                return;
            }
            if (!(ai->capabilities & cnx->flags[dir])) {
                return;
            }
        }
        if (ai->pathinfo.cnx != cnx || ai->pathinfo.dir != dir) {
            ai->pathinfo.dir = dir;
            ai->pathinfo.cnx = cnx;
            ai->jumpmode = 0;
            node1 = &ai->pathinfo.path->nodes[cnx->ix[0]];
            dp.x = pos->x - node1->p.x;
            dp.z = pos->z - node1->p.z;
            NuVecRotateY(&rotdp, &dp, -cnx->roty);
            ai->pathinfo.dist = rotdp.z / cnx->xzdist;
            ai->pathinfo.checkedroute = 0;
            ai->pathinfo.width = rotdp.x;
        }
        if (ai->pathinfo.onpath && !ai->pathinfo.checkedroute) {
            if (ai->current_route != 255 && !(ai->pathinfo.cnx->routes & (1LL << ai->current_route))) {
                ai->current_route = 255;
            }
            if (ai->current_route == 255) {
                AIPacketSelectRoute(ai);
            }
            ai->pathinfo.checkedroute = 1;
        }
    }
}

/* Work out which connection of a path a position is on, trying the current one, its
 * neighbours, then numchecks more nodes in turn. */
// FUNCTION: BIONICLE 0x4dc340
void AISysGetPathPos(AISYS *aisys, NUVEC *pos, AIPATHINFO *pathinfo, AIPATH *aipath, int numchecks) {
    int j;
    int checks;
    AIPATHNODE *node;
    AIPATHCNX *cnx;

    pathinfo->onpath = 0;
    if (aisys == NULL) {
        return;
    }
    if (aisys->aipathsys == NULL) {
        return;
    }
    if (aisys->aipathsys->npaths == 0) {
        return;
    }
    if (aipath == NULL) {
        aipath = aisys->aipathsys->levelpath;
    }
    if (pathinfo->path != aipath) {
        pathinfo->path = aipath;
        pathinfo->cnx = NULL;
        pathinfo->nextcheck = 0;
    }
    AIPathResetSearch(pathinfo->path);
    cnx = pathinfo->cnx;
    if (cnx != NULL) {
        if (WithinConnectionInl(aisys, pos, aipath, cnx, 0, NULL, 255, 0, pathinfo, 0.0f, 1)) {
            return;
        }
        node = &pathinfo->path->nodes[cnx->ix[pathinfo->dir]];
        for (j = 0; j < node->ncnx; j++) {
            if (node->cnxs[j] != cnx && WithinConnectionInl(aisys, pos, aipath, node->cnxs[j], 0, NULL, 255, 0, pathinfo, 0.0f, 1)) {
                return;
            }
        }
        node = &pathinfo->path->nodes[cnx->ix[pathinfo->dir == 0]];
        for (j = 0; j < node->ncnx; j++) {
            if (node->cnxs[j] != cnx && WithinConnectionInl(aisys, pos, aipath, node->cnxs[j], 0, NULL, 255, 0, pathinfo, 0.0f, 1)) {
                return;
            }
        }
    }
    checks = numchecks;
    if (numchecks > pathinfo->path->nnodes) {
        checks = pathinfo->path->nnodes;
    }
    while (checks != 0) {
        node = &pathinfo->path->nodes[pathinfo->nextcheck];
        for (j = 0; j < node->ncnx; j++) {
            if (WithinConnectionInl(aisys, pos, aipath, node->cnxs[j], 0, NULL, 255, 0, pathinfo, 0.0f, 1)) {
                return;
            }
        }
        pathinfo->nextcheck = (pathinfo->nextcheck + 1) % pathinfo->path->nnodes;
        checks--;
    }
}

/* The next connection to take from the end of the current one towards the goal node,
 * through the special route if the character is on one (name from the PS2). */
// FUNCTION: BIONICLE 0x4dd7e0
static AIPATHCNX *GetNextConnection(AIPACKET *ai, int *dir) {
    AIPATHCNX *nextcnx = NULL;
    int fromix;
    int goalix;
    int cnxix;
    int i;
    int nearestix = 0;
    AIPATHNODE *fromnode;
    AIROUTE *sroute;
    float nearest;
    float dist1;
    float dist2;
    float dist;

    if (ai->goalnode == NULL) {
        return NULL;
    }
    fromix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
    fromnode = &ai->pathinfo.path->nodes[fromix];
    goalix = (int)(ai->goalnode - ai->pathinfo.path->nodes);
    cnxix = ai->pathinfo.path->routes[fromix][goalix];
    if (cnxix < fromnode->ncnx) {
        nextcnx = fromnode->cnxs[cnxix];
        *dir = nextcnx->ix[0] != fromix;
    }
    if (ai->current_route != 255) {
        if (!(fromnode->routes & (1LL << ai->current_route))) {
            return NULL;
        }
        if (fromnode->routeaccess & (1LL << ai->current_route)) {
            if (nextcnx == NULL) {
                goto done;
            }
            if (!(nextcnx->routes & (1LL << ai->current_route))) {
                goto done;
            }
        }
        sroute = &ai->pathinfo.path->specialroutes[ai->current_route];
        nextcnx = NULL;
        if (ai->pathinfo.path->nodes[goalix].routes & (1LL << ai->current_route)) {
            cnxix = sroute->routes[sroute->remap_full2reduced[fromix]][sroute->remap_full2reduced[goalix]];
        } else {
            nearest = FLT_MAX;
            for (i = 0; i < sroute->nexits; i++) {
                dist1 = AIPathNodeDistanceToPathNode(ai->pathinfo.path, fromix, sroute->exitnodes[i], ai->current_route, 0);
                dist2 = AIPathNodeDistanceToPathNode(ai->pathinfo.path, sroute->exitnodes[i], goalix, 255, 1LL << ai->current_route);
                if (dist1 == FLT_MAX || dist2 == FLT_MAX) {
                    dist = FLT_MAX;
                } else {
                    dist = dist1 + dist2;
                }
                if (dist < nearest) {
                    nearest = dist;
                    nearestix = sroute->exitnodes[i];
                }
            }
            if (nearest == FLT_MAX) {
                return NULL;
            }
            cnxix = sroute->routes[sroute->remap_full2reduced[fromix]][sroute->remap_full2reduced[nearestix]];
        }
        if (cnxix < fromnode->ncnx) {
            nextcnx = fromnode->cnxs[cnxix];
            *dir = nextcnx->ix[0] != fromix;
        }
    }
done:
    return nextcnx;
}

/* Where the right-hand edges of two connections meeting at node2 cross, rounding the
 * corner for a character of apiobj's size; 1 and *intersection if they do. */
/* cnx3to2 is declared after node1 (the PS2 declares it third): the original passes it in ebx, and the
 * later-declared of two tied parameters takes the register (docs/matching.md, register parameters of a
 * static function). The stack parameters keep the original's order; no dead store of t is needed. */
// FUNCTION: BIONICLE 0x4ddaa0
static int CalculateRightIntersection(APIOBJECT *apiobj, AIPATHCNX *cnx1to2, NUANG ang1to2, NUANG ang3to2, AIPATHNODE *node1, AIPATHCNX *cnx3to2, AIPATHNODE *node2, AIPATHNODE *node3, NUVEC *intersection) {
    NUANG tempang;
    float s;
    float r1;
    float r2;
    NUVEC start1to2;
    float r3;
    NUVEC end1to2;
    NUVEC start3to2;
    NUVEC p0;
    NUVEC end3to2;
    NUVEC v0;
    NUVEC p1;
    NUVEC v1;
    float t;

    r1 = node1->r - (pathtol + apiobj->RADIUS);
    if (r1 < 0.0f) {
        r1 = 0.0f;
    }
    r2 = node2->r - (pathtol + apiobj->RADIUS);
    if (r2 < 0.0f) {
        r2 = 0.0f;
    }
    r3 = node3->r - (pathtol + apiobj->RADIUS);
    if (r3 < 0.0f) {
        r3 = 0.0f;
    }
    start1to2.x = r1;
    end1to2.x = r1;
    start1to2.y = 0.0f;
    start1to2.z = 0.0f;
    end1to2.y = 0.0f;
    end1to2.z = cnx1to2->xzdist;
    tempang = NuAngAdd(ang1to2, NuASin((r2 - r1) / cnx1to2->xzdist));
    NuVecRotateY(&start1to2, &start1to2, tempang);
    NuVecRotateY(&end1to2, &end1to2, tempang);
    NuVecAdd(&start1to2, &start1to2, &node1->p);
    NuVecAdd(&end1to2, &end1to2, &node1->p);
    start3to2.x = -r3;
    start3to2.y = 0.0f;
    start3to2.z = 0.0f;
    end3to2.z = cnx3to2->xzdist;
    end3to2.x = -r3;
    end3to2.y = 0.0f;
    tempang = NuAngSub(ang3to2, NuASin((r2 - r3) / cnx3to2->xzdist));
    NuVecRotateY(&start3to2, &start3to2, tempang);
    NuVecRotateY(&end3to2, &end3to2, tempang);
    NuVecAdd(&start3to2, &start3to2, &node3->p);
    NuVecAdd(&end3to2, &end3to2, &node3->p);
    p0 = start1to2;
    NuVecSub(&v0, &end1to2, &p0);
    p1 = start3to2;
    NuVecSub(&v1, &end3to2, &p1);
    if (NuLineLineIntersect(&p0, &v0, &p1, &v1, &s, &t) && s >= 0.0f && t >= 0.0f && s <= 1.0f && t <= 1.0f) {
        p0.y = s * node2->p.y + (1.0f - s) * node1->p.y;
        NuVecScale(&v0, &v0, s);
        NuVecAdd(intersection, &p0, &v0);
        return 1;
    }
    return 0;
}

/* Work out the points where a character cutting the corner between two connections
 * would cross over, caching them in the packet; 1 if either side has one. */
// FUNCTION: BIONICLE 0x4ddd90
static int CalculateIntersection(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, AIPATHCNX *cnx1to2, AIPATHCNX *cnx3to2) {
    AIPATHNODE *node1;
    AIPATHNODE *node2;
    AIPATHNODE *node3;
    NUANG ang1to2;
    NUANG ang3to2;
    AIPATH *path;

    if (cnx1to2 == ai->icnx_from && cnx3to2 == ai->icnx_to) {
        return ai->intersection_left_valid | ai->intersection_right_valid;
    }
    path = ai->pathinfo.path;
    ai->intersection_left_valid = 0;
    ai->intersection_right_valid = 0;
    ai->icnx_from = cnx1to2;
    ai->icnx_to = cnx3to2;
    if (cnx1to2->ix[0] == cnx3to2->ix[0]) {
        node1 = &path->nodes[cnx1to2->ix[1]];
        node2 = &path->nodes[cnx1to2->ix[0]];
        node3 = &path->nodes[cnx3to2->ix[1]];
        ang1to2 = NuAngAdd(cnx1to2->roty, 0x8000);
        ang3to2 = NuAngAdd(cnx3to2->roty, 0x8000);
    } else if (cnx1to2->ix[0] == cnx3to2->ix[1]) {
        node1 = &path->nodes[cnx1to2->ix[1]];
        node2 = &path->nodes[cnx1to2->ix[0]];
        node3 = &path->nodes[cnx3to2->ix[0]];
        ang1to2 = NuAngAdd(cnx1to2->roty, 0x8000);
        ang3to2 = cnx3to2->roty;
    } else if (cnx1to2->ix[1] == cnx3to2->ix[0]) {
        node1 = &path->nodes[cnx1to2->ix[0]];
        node2 = &path->nodes[cnx1to2->ix[1]];
        node3 = &path->nodes[cnx3to2->ix[1]];
        ang1to2 = cnx1to2->roty;
        ang3to2 = NuAngAdd(cnx3to2->roty, 0x8000);
    } else if (cnx1to2->ix[1] == cnx3to2->ix[1]) {
        node1 = &path->nodes[cnx1to2->ix[0]];
        node2 = &path->nodes[cnx1to2->ix[1]];
        node3 = &path->nodes[cnx3to2->ix[0]];
        ang1to2 = cnx1to2->roty;
        ang3to2 = cnx3to2->roty;
    } else {
        return 0;
    }
    if (WithinConnection(aisys, &node3->p, path, cnx1to2, 1, cnx1to2, ai->current_route, apiobj->objid, NULL, 0.0f, 1)) {
        return 0;
    }
    ai->intersection_left_valid = CalculateRightIntersection(apiobj, cnx1to2, ang1to2, ang3to2, node1, cnx3to2, node2, node3, &ai->intersection_left);
    ai->intersection_right_valid = CalculateRightIntersection(apiobj, cnx3to2, ang3to2, ang1to2, node3, cnx1to2, node2, node1, &ai->intersection_right);
    return ai->intersection_left_valid | ai->intersection_right_valid;
}

typedef int AIFORMATIONMOVEFN(AIGROUP *group, AIROW *row, AIROW *leadrow, APIOBJECT *leader);

/* Turn the group around at the end of a connection: every row about-faces and the
 * leader becomes the first living member from the other end (name ours). */
static __forceinline void AIGroupReverse(AIGROUP *group) {
    int i;
    APIOBJECT *member;

    for (i = 0; i < group->nrows; i++) {
        group->rows[i].nextcnx = NULL;
        group->rows[i].roty = NuAngAdd(group->rows[i].roty, 0x8000);
        group->rows[i].pathinfo.dir = !group->rows[i].pathinfo.dir;
    }
    group->reversed = !group->reversed;
    group->leader = NULL;
    if (group->reversed) {
        for (i = group->nmembers - 1; i >= 0; i--) {
            member = group->members[i];
            if (member != NULL && member->used && member->on && !member->dead) {
                group->leader = group->members[i];
                break;
            }
        }
    } else {
        for (i = 0; i < group->nmembers; i++) {
            member = group->members[i];
            if (member->objptr != NULL && member->used && member->on && !member->dead) {
                group->leader = group->members[i];
                break;
            }
        }
    }
}

/* Swing a row's heading towards the way it is going and step it forward at the
 * leader's speed, in the caller's dp (name ours). */
static __forceinline void AIRowStep(AIGROUP *group, AIROW *row, APIOBJECT *leader, NUVEC *dp) {
    NUANG angto;
    NUANG angdiff;

    angto = row->pathinfo.cnx->roty;
    if (row->pathinfo.dir != 0) {
        angto = NuAngAdd(angto, 0x8000);
    }
    angdiff = NuAngSub(angto, row->roty);
    if (angdiff > group->rotspeed) {
        angdiff = group->rotspeed;
    } else if (angdiff < -group->rotspeed) {
        angdiff = -group->rotspeed;
    }
    row->roty = NuAngAdd(angdiff, row->roty);
    dp->x = 0.0f;
    dp->y = 0.0f;
    dp->z = 0.0f;
    if (GetCharacterGoalSpeedFn != NULL) {
        dp->z = GetCharacterGoalSpeedFn(leader);
    }
    NuVecRotateY(dp, dp, row->roty);
    NuVecAdd(&row->p, &row->p, dp);
    row->p.y = leader->pos.y;
}

/* Work out which way a row turns from its connection onto the next one (name ours). */
static __forceinline void AIRowSetTurn(AIROW *row) {
    NUANG angfrom;
    NUANG angto;
    NUANG angdiff;

    if (row->pathinfo.dir != 0) {
        angfrom = NuAngAdd(0x8000, row->pathinfo.cnx->roty);
    } else {
        angfrom = row->pathinfo.cnx->roty;
    }
    if (row->pathinfo.cnx->ix[row->pathinfo.dir == 0] == row->nextcnx->ix[0]) {
        row->nextdir = 0;
        angto = row->nextcnx->roty;
    } else {
        row->nextdir = 1;
        angto = NuAngAdd(0x8000, row->nextcnx->roty);
    }
    angdiff = NuAngSub(angto, angfrom);
    if (angdiff < 0) {
        row->clockwise = 1;
    } else {
        row->clockwise = 0;
    }
}

/* Move a row of a wandering group along its path, choosing a random way on at each
 * node. 1 if the group turned round. */
// FUNCTION: BIONICLE 0x4de010
static int RowMoveWander(AIGROUP *group, AIROW *row, AIROW *leadrow, APIOBJECT *leader) {
    int start;
    int i;
    int tonodeix;
    int dir;
    AIPATHNODE *tonode;
    AIPATHNODE *n2;
    AIPATHNODE *na;
    AIPATHNODE *nb;
    NUVEC dp;
    NUVEC offset;
    NUVEC pivot;
    NUANG goalang;
    NUANG angdiff;
    float distsq;
    float gr;

    if (row->pathinfo.cnx == NULL) {
        return 0;
    }
    tonodeix = row->pathinfo.cnx->ix[row->pathinfo.dir == 0];
    tonode = &row->pathinfo.path->nodes[tonodeix];
    if (row->nextcnx == NULL) {
        if (leadrow != NULL) {
            if (row->pathinfo.cnx == leadrow->pathinfo.cnx) {
                row->nextcnx = leadrow->nextcnx;
            } else {
                row->nextcnx = leadrow->pathinfo.cnx;
            }
        } else {
            start = NuRandInt() % tonode->ncnx;
            for (i = 0; i < tonode->ncnx; i++) {
                row->nextcnx = tonode->cnxs[(i + start) % tonode->ncnx];
                if (row->nextcnx != row->pathinfo.cnx &&
                    (leader->ai->current_route == 255 || (row->nextcnx->routes & (1LL << leader->ai->current_route)) || (tonode->routeaccess & (1LL << leader->ai->current_route))) &&
                    (dir = row->nextcnx->ix[0] != tonodeix, row->pathinfo.path->nodes[row->nextcnx->ix[dir == 0]].r > group->r && row->nextcnx->flags[dir] == 0)) {
                    break;
                }
                row->nextcnx = NULL;
            }
            if (row->nextcnx == NULL) {
                row->nextcnx = row->pathinfo.cnx;
            }
        }
        if (row->nextcnx != NULL && (dir = row->nextcnx->ix[0] != tonodeix, row->nextcnx->flags[dir] == 0)) {
            AIRowSetTurn(row);
        }
    }
    if (row->nextcnx == NULL) {
        return 0;
    }
    offset.y = 0.0f;
    offset.z = 0.0f;
    offset.x = row->clockwise ? -group->r : group->r;
    NuVecRotateY(&dp, &offset, row->roty);
    NuVecAdd(&pivot, &dp, &row->p);
    if (!row->turning) {
        if (row->pathinfo.cnx == row->nextcnx) {
            n2 = &row->pathinfo.path->nodes[row->pathinfo.cnx->ix[row->pathinfo.dir == 0]];
            distsq = NuVecXZDistSqr(&row->p, &n2->p, &dp);
            if (distsq < n2->r2) {
                AIGroupReverse(group);
                return 1;
            }
        } else {
            na = &row->pathinfo.path->nodes[row->nextcnx->ix[0]];
            nb = &row->pathinfo.path->nodes[row->nextcnx->ix[1]];
            distsq = NuInfiniteLineToPointDistSqr(&na->p, &nb->p, &pivot);
            gr = group->r;
            if (distsq <= gr * gr) {
                row->turning = 1;
            }
        }
    }
    if (row->turning) {
        goalang = row->nextcnx->roty;
        if (row->nextdir) {
            goalang = NuAngAdd(goalang, 0x8000);
        }
        angdiff = NuAngSub(goalang, row->roty);
        if (angdiff > group->rotspeed) {
            angdiff = group->rotspeed;
        } else if (angdiff < -group->rotspeed) {
            angdiff = -group->rotspeed;
        } else {
            row->turning = 0;
            row->pathinfo.cnx = row->nextcnx;
            row->pathinfo.dir = row->nextdir;
            row->nextcnx = NULL;
        }
        row->roty = NuAngAdd(angdiff, row->roty);
        NuVecRotateY(&dp, &offset, row->roty);
        NuVecSub(&row->p, &pivot, &dp);
        return 0;
    }
    if (group->row_turning) {
        return 0;
    }
    AIRowStep(group, row, leader, &dp);
    return 0;
}

/* Move a row of a group towards its leader along the path network. 1 if the group
 * turned round. */
// FUNCTION: BIONICLE 0x4de550
static int RowMoveTowards(AIGROUP *group, AIROW *row, AIROW *leadrow, APIOBJECT *leader) {
    NUANG goalang;
    int tonodeix;
    NUVEC dp;
    int fromnodeix;
    int cnxix;
    int dir;
    AIPATHNODE *n2;
    AIPATHNODE *na;
    AIPATHNODE *nb;
    float distsq;
    float gr;
    NUVEC pivot;
    NUVEC offset;
    NUANG angdiff;

    if (row->pathinfo.cnx == NULL) {
        return 0;
    }
    tonodeix = row->pathinfo.cnx->ix[row->pathinfo.dir == 0];
    fromnodeix = tonodeix;
    if (row->nextcnx == NULL) {
        if (leadrow != NULL) {
            row->nextcnx = row->pathinfo.cnx == leadrow->pathinfo.cnx ? leadrow->nextcnx : leadrow->pathinfo.cnx;
        } else {
            if (group->leader != NULL) {
                if (group->leader->ai->processor.action_pathinfo.path == row->pathinfo.path) {
                    if (group->leader->ai->processor.action_pathinfo.dist > 0.5f) {
                        fromnodeix = group->leader->ai->processor.action_pathinfo.cnx->ix[1];
                    } else {
                        fromnodeix = group->leader->ai->processor.action_pathinfo.cnx->ix[0];
                    }
                    cnxix = row->pathinfo.path->routes[tonodeix][fromnodeix];
                    if (cnxix != 255) {
                        row->nextcnx = row->pathinfo.path->nodes[tonodeix].cnxs[cnxix];
                        dir = row->nextcnx->ix[0] != tonodeix;
                        if (row->nextcnx->flags[dir] != 0) {
                            row->nextcnx = NULL;
                        }
                    }
                }
            }
        }
        if (row->nextcnx != NULL && (dir = row->nextcnx->ix[0] != fromnodeix, row->nextcnx->flags[dir] == 0)) {
            AIRowSetTurn(row);
        }
    }
    if (row->nextcnx != NULL) {
        offset.y = 0.0f;
        offset.z = 0.0f;
        offset.x = row->clockwise ? -group->r : group->r;
        NuVecRotateY(&dp, &offset, row->roty);
        NuVecAdd(&pivot, &dp, &row->p);
        if (!row->turning) {
            if (row->pathinfo.cnx == row->nextcnx) {
                n2 = &row->pathinfo.path->nodes[row->pathinfo.cnx->ix[row->pathinfo.dir == 0]];
                distsq = NuVecXZDistSqr(&row->p, &n2->p, &dp);
                if (distsq < n2->r2) {
                    AIGroupReverse(group);
                    return 1;
                }
            } else {
                na = &row->pathinfo.path->nodes[row->nextcnx->ix[0]];
                nb = &row->pathinfo.path->nodes[row->nextcnx->ix[1]];
                distsq = NuInfiniteLineToPointDistSqr(&na->p, &nb->p, &pivot);
                gr = group->r;
                if (distsq <= gr * gr) {
                    row->turning = 1;
                }
            }
        }
        if (row->turning) {
            goalang = row->nextcnx->roty;
            if (row->nextdir) {
                goalang = NuAngAdd(goalang, 0x8000);
            }
            angdiff = NuAngSub(goalang, row->roty);
            if (angdiff > group->rotspeed) {
                angdiff = group->rotspeed;
            } else if (angdiff < -group->rotspeed) {
                angdiff = -group->rotspeed;
            } else {
                row->turning = 0;
                row->pathinfo.cnx = row->nextcnx;
                row->pathinfo.dir = row->nextdir;
                row->nextcnx = NULL;
            }
            row->roty = NuAngAdd(angdiff, row->roty);
            NuVecRotateY(&dp, &offset, row->roty);
            NuVecSub(&row->p, &pivot, &dp);
            return 0;
        }
        if (group->row_turning) {
            return 0;
        }
        AIRowStep(group, row, leader, &dp);
        return 0;
    }
    if (row->pathinfo.dir != 0) {
        if (row->pathinfo.dist < 0.0f) {
            return 1;
        }
    } else if (row->pathinfo.dist > 1.0f) {
        return 1;
    }
    AIRowStep(group, row, leader, &dp);
    return 0;
}

/* Run a movement function over each living row of a group in formation, from the front
 * (or the back, when reversed), noting whether any row is mid-turn. */
// FUNCTION: BIONICLE 0x4deaf0
static void FormationMove(AIGROUP *group, AIFORMATIONMOVEFN *movefn) {
    AIROW *row;
    AIROW *prevrow = NULL;
    int i;
    int row_turning = 0;

    if (movefn != NULL && group->in_formation) {
        if (group->reversed) {
            for (i = group->nrows - 1; i >= 0; i--) {
                row = &group->rows[i];
                if (row->alive) {
                    if (movefn(group, row, prevrow, group->leader)) {
                        break;
                    }
                    if (row->turning) {
                        row_turning = 1;
                    }
                    prevrow = row;
                }
            }
        } else {
            for (i = 0; i < group->nrows; i++) {
                row = &group->rows[i];
                if (row->alive) {
                    if (movefn(group, row, prevrow, group->leader)) {
                        break;
                    }
                    if (row->turning) {
                        row_turning = 1;
                    }
                    prevrow = row;
                }
            }
        }
    }
    group->row_turning = row_turning;
}

/* Walk a character along the path network towards its destination (dest_pos on
 * dest_pathinfo): pick the connection to head for, the node to aim at (cutting
 * corners through the intersections), and set the goal position. */
// FUNCTION: BIONICLE 0x4debb0
void AIMoveToDestination(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    AIPATHCNX *obj_cnx;
    float nearest;
    float obj_to[2];
    AIPATHCNX *dest_cnx;
    int dir;
    int used_intersection;
    int routes_tried;
    int flags;
    AIPATHCNX *nextcnx;
    AIPATHCNX *prev_cnx;
    float dist;
    float dest_to1;
    float dest_to2;
    float dist_to_dest;
    AIPATH *path;
    NUVEC dp;
    NUVEC tgtp;
    NUVEC dp_dest;
    NUANG ang1;
    NUANG ang2;
    AIPATHNODE *node;
    NUVEC *objpos;
    NUVEC *ip;
    int nodeix;

    dir = 0;
    routes_tried = 0;
    path = ai->pathinfo.path;
    obj_cnx = ai->pathinfo.cnx;
    dest_cnx = ai->dest_pathinfo.cnx;
    objpos = &apiobj->pos;
    dist_to_dest = NuVecDistSqr(&ai->dest_pos, objpos, &dp);
    if ((apiobj->platform == -1 || (path->nodes[obj_cnx->ix[0]].on_platform && path->nodes[obj_cnx->ix[1]].on_platform)) && ai->dest_goalrange != 0.0f &&
        (dp.y < maxmoveheight && dp.y > minmoveheight) && dist_to_dest < ai->dest_goalrange * ai->dest_goalrange) {
        ai->goalp = apiobj->pos;
        ai->goalr = 0.0f;
        return;
    }
    if (ai->pathinfo.path != ai->dest_pathinfo.path || ai->dest_pathinfo.cnx == NULL) {
        ai->goalr = 0.0f;
        ai->goalp = ai->dest_pos;
        return;
    }
    if (ai->pathinfo.cnx != ai->dest_pathinfo.cnx) {
        if (WithinConnection(aisys, &ai->aipos, ai->pathinfo.path, ai->dest_pathinfo.cnx, ground, ai->pathinfo.cnx, ai->current_route, apiobj->objid, NULL, apiobj->RADIUS, 0)) {
            dir = ai->dest_pathinfo.cnx->ix[0] == ai->pathinfo.cnx->ix[0] || ai->dest_pathinfo.cnx->ix[0] == ai->pathinfo.cnx->ix[1] ? 0 : 1;
            AISysCharacterSetPathCnx(ai, objpos, ai->dest_pathinfo.cnx, dir);
        }
        if (ai->pathinfo.cnx != ai->dest_pathinfo.cnx) {
            nearest = FLT_MAX;
            dir = ai->pathinfo.dir;
            nodeix = dest_cnx->ix[0];
            dist = ai->pathinfo.dist;
            if (dist > 1.0f) {
                dist = 1.0f;
            } else if (dist < 0.0f) {
                dist = 0.0f;
            }
            obj_to[0] = AIFabs(obj_cnx->dist * dist);
            obj_to[1] = AIFabs((1.0f - dist) * obj_cnx->dist);
            dest_to1 = AIFabs(ai->dest_pathinfo.dist * dest_cnx->dist);
            dest_to2 = AIFabs((1.0f - ai->dest_pathinfo.dist) * dest_cnx->dist);
            if (255 != ai->current_route) {
                ai->special_route_cannot_reach_destination = 1;
            }
            if (1) {
                do {
                    if (ai->current_route != 255 && !(dest_cnx->routes & (1LL << ai->current_route))) {
                        node = &path->nodes[dest_cnx->ix[0]];
                        if (~node->routeaccess & node->routes & (1LL << ai->current_route)) {
                            dest_to1 = FLT_MAX;
                        }
                        node = &path->nodes[dest_cnx->ix[1]];
                        if (~node->routeaccess & node->routes & (1LL << ai->current_route)) {
                            dest_to2 = FLT_MAX;
                        }
                    }
                    if (!(obj_cnx->flags[ai->pathinfo.dir] & 0x40000000)) {
                        if (dest_to1 == FLT_MAX || obj_to[ai->pathinfo.dir == 0] == FLT_MAX) {
                            dist = FLT_MAX;
                        } else {
                            dist = AIPathNodeDistanceToPathNode(ai->pathinfo.path, obj_cnx->ix[ai->pathinfo.dir == 0], dest_cnx->ix[0], ai->current_route, 0);
                            if (dist != FLT_MAX) {
                                dist = dest_to1 + obj_to[ai->pathinfo.dir == 0] + dist;
                            }
                        }
                        if (dist < nearest) {
                            nodeix = dest_cnx->ix[0];
                            nearest = dist;
                            dir = ai->pathinfo.dir;
                            ai->special_route_cannot_reach_destination = 0;
                        }
                        if (dest_to2 == FLT_MAX || obj_to[ai->pathinfo.dir == 0] == FLT_MAX) {
                            dist = FLT_MAX;
                        } else {
                            dist = AIPathNodeDistanceToPathNode(ai->pathinfo.path, obj_cnx->ix[ai->pathinfo.dir == 0], dest_cnx->ix[1], ai->current_route, 0);
                            if (dist != FLT_MAX) {
                                dist = dest_to2 + obj_to[ai->pathinfo.dir == 0] + dist;
                            }
                        }
                        if (dist < nearest) {
                            nodeix = dest_cnx->ix[1];
                            nearest = dist;
                            dir = ai->pathinfo.dir;
                            ai->special_route_cannot_reach_destination = 0;
                        }
                    }
                    if (!(obj_cnx->flags[ai->pathinfo.dir == 0] & 0x40000000)) {
                        if (dest_to1 == FLT_MAX || obj_to[ai->pathinfo.dir] == FLT_MAX) {
                            dist = FLT_MAX;
                        } else {
                            dist = AIPathNodeDistanceToPathNode(ai->pathinfo.path, obj_cnx->ix[ai->pathinfo.dir], dest_cnx->ix[0], ai->current_route, 0);
                            if (dist != FLT_MAX) {
                                dist = dest_to1 + obj_to[ai->pathinfo.dir] + dist;
                            }
                        }
                        if (dist < nearest) {
                            nodeix = dest_cnx->ix[0];
                            nearest = dist;
                            dir = ai->pathinfo.dir == 0;
                            ai->special_route_cannot_reach_destination = 0;
                        }
                        if (!(dest_to2 == FLT_MAX || obj_to[ai->pathinfo.dir] == FLT_MAX)) {
                            dist = AIPathNodeDistanceToPathNode(ai->pathinfo.path, obj_cnx->ix[ai->pathinfo.dir], dest_cnx->ix[1], ai->current_route, 0);
                            if (dist != FLT_MAX) {
                                dist = dest_to2 + obj_to[ai->pathinfo.dir] + dist;
                            }
                        } else {
                            dist = FLT_MAX;
                        }
                        if (dist < nearest) {
                            nodeix = dest_cnx->ix[1];
                            nearest = dist;
                            dir = ai->pathinfo.dir == 0;
                            ai->special_route_cannot_reach_destination = 0;
                        }
                    }
                    if (!ai->special_route_cannot_reach_destination) {
                        break;
                    }
                    if (ai->current_route != 255) {
                        routes_tried |= 1 << ai->current_route;
                    }
                    AIPacketSelectRoute(ai);
                    if (routes_tried & (1 << ai->current_route)) {
                        return;
                    }
                    dest_to1 = AIFabs(dest_cnx->dist * ai->dest_pathinfo.dist);
                    dest_to2 = AIFabs((1.0f - ai->dest_pathinfo.dist) * dest_cnx->dist);
                } while (1);
            }
            ai->goalnode = &path->nodes[nodeix];
            AISysCharacterSetPathCnx(ai, objpos, obj_cnx, dir);
            prev_cnx = NULL;
            nextcnx = GetNextConnection(ai, &dir);
            if (nextcnx != NULL) {
                do {
                    if (nextcnx == prev_cnx ||
                        !WithinConnection(aisys, &ai->aipos, ai->pathinfo.path, nextcnx, ground, ai->pathinfo.cnx, ai->current_route, apiobj->objid, NULL, apiobj->RADIUS, 0) ||
                        obj_cnx == dest_cnx) {
                        break;
                    }
                    obj_cnx = nextcnx;
                    prev_cnx = nextcnx;
                    AISysCharacterSetPathCnx(ai, objpos, nextcnx, dir);
                    if (ai->pathinfo.cnx != nextcnx || ai->pathinfo.dir != dir) {
                        break;
                    }
                    nextcnx = GetNextConnection(ai, &dir);
                } while (nextcnx != NULL);
            } else {
                flags = (dest_cnx->flags[1] | dest_cnx->flags[0]) & ~0x20000000;
                if (!(flags & 0xd8000000) && (flags == 0 || (ai->capabilities & flags)) &&
                    WithinConnection(aisys, &ai->aipos, ai->pathinfo.path, dest_cnx, ground, ai->pathinfo.cnx, ai->current_route, apiobj->objid, NULL, apiobj->RADIUS, 0)) {
                    AISysCharacterSetPathCnx(ai, objpos, dest_cnx, 0);
                }
            }
        }
    }
    if (NULL != PreparingForSpecialMoveFn) {
        if (obj_cnx != dest_cnx) {
            ai->can_teleport = 1;
        }
        if (PreparingForSpecialMoveFn(ai, apiobj, ground)) {
            ai->pre_special_move = 1;
            ai->no_min_speed = 1;
            return;
        }
    }
    obj_cnx = ai->pathinfo.cnx;
    if (obj_cnx->flags[ai->pathinfo.dir] & 0xd8000000) {
        ai->goalp = path->nodes[obj_cnx->ix[ai->pathinfo.dir]].p;
        ai->goalr = 0.0f;
        ai->stuck_path_cnx_blocked = 1;
        ai->stuck_cnx_flags = obj_cnx->flags[ai->pathinfo.dir];
        return;
    }
    if (obj_cnx == dest_cnx && (ai->current_route == 255 || (dest_cnx->routes & (1LL << ai->current_route)))) {
        if (!(!ai->pathinfo.onpath || ai->dest_goalrange == 0.0f)) {
            if (dist_to_dest < ai->dest_goalrange * ai->dest_goalrange) {
                ai->goalp = apiobj->pos;
                ai->goalr = 0.0f;
                return;
            }
            dist_to_dest = NuFsqrt(dist_to_dest);
            NuVecScale(&dp, &dp, ai->dest_goalrange / dist_to_dest);
            ai->goalp.y = ai->dest_pos.y;
            ai->goalp.x = ai->dest_pos.x - dp.x;
            ai->goalp.z = ai->dest_pos.z - dp.z;
            if (ai->dest_goalrange > ai->dest_radius) {
                ai->goalr = 0.0f;
                return;
            }
        } else {
            ai->goalp = ai->dest_pos;
            ai->goalr = ai->dest_radius;
            return;
        }
        ai->goalr = ai->dest_radius;
        return;
    }
    if (obj_cnx->ix[0] == dest_cnx->ix[0]) {
        node = path->nodes + obj_cnx->ix[0];
        dir = 0;
    } else if (obj_cnx->ix[0] == dest_cnx->ix[1]) {
        node = &path->nodes[obj_cnx->ix[0]];
        dir = 1;
    } else if (obj_cnx->ix[1] == dest_cnx->ix[0]) {
        node = &path->nodes[obj_cnx->ix[1]];
        dir = 0;
    } else if (obj_cnx->ix[1] == dest_cnx->ix[1]) {
        node = &path->nodes[obj_cnx->ix[1]];
        dir = 1;
    } else {
        node = NULL;
    }
    nextcnx = node != NULL && (ai->current_route == 255 || (dest_cnx->routes & (1LL << ai->current_route)) || (node->routeaccess & (1LL << ai->current_route))) ? dest_cnx : GetNextConnection(ai, &dir);
    if (nextcnx == NULL) {
    blocked:
        ai->goalp = path->nodes[ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0]].p;
        ai->goalr = 0.0f;
        dist = NuVecDistSqr(&ai->goalp, objpos, &dp_dest);
        if (dist < 1.0f) {
            ai->goalp = apiobj->pos;
        }
        ai->stuck_path_cnx_blocked = 1;
        return;
    }
    flags = nextcnx->flags[dir];
    if ((unsigned int)flags & ~0x20000000LL) {
        if (flags & 0xd8000000) {
            ai->goalp = apiobj->pos;
            ai->goalr = 0.0f;
            ai->stuck_path_cnx_blocked = 1;
            ai->stuck_cnx_flags = nextcnx->flags[dir];
            return;
        }
        if (!(ai->capabilities & flags)) {
            ai->stuck_not_got_capability = 1;
            ai->stuck_path_cnx_blocked = 1;
            ai->stuck_cnx_flags = nextcnx->flags[dir];
            goto blocked;
        }
        ai->going_to_special_move_cnx = 1;
    }
    if (nextcnx == dest_cnx) {
        tgtp = ai->dest_pos;
    } else {
        ip = &path->nodes[nextcnx->ix[dir]].p;
        tgtp = *ip;
        ai->no_min_speed = 1;
    }
    if (WithinConnection(aisys, &tgtp, ai->pathinfo.path, obj_cnx, ground, ai->pathinfo.cnx, ai->current_route, apiobj->objid, NULL, apiobj->RADIUS, 0)) {
        ai->goalp = tgtp;
        ai->goalr = 0.0f;
        return;
    }
    used_intersection = CalculateIntersection(aisys, ai, apiobj, obj_cnx, nextcnx);
    if (used_intersection) {
        used_intersection = 0;
        if (ai->intersection_right_valid) {
            NuVecSub(&dp_dest, &ai->intersection_right, objpos);
            ang1 = NuAtan2D(dp_dest.x, dp_dest.z);
            NuVecSub(&dp_dest, &tgtp, objpos);
            ang2 = NuAtan2D(dp_dest.x, dp_dest.z);
            if (NuAngSub(ang2, ang1) < 0) {
                tgtp = ai->intersection_right;
                used_intersection = 1;
                ai->no_min_speed = 1;
            }
        }
        if (!used_intersection && ai->intersection_left_valid) {
            NuVecSub(&dp_dest, &ai->intersection_left, objpos);
            ang1 = NuAtan2D(dp_dest.x, dp_dest.z);
            NuVecSub(&dp_dest, &tgtp, objpos);
            ang2 = NuAtan2D(dp_dest.x, dp_dest.z);
            if (NuAngSub(ang2, ang1) > 0) {
                tgtp = ai->intersection_left;
                ai->no_min_speed = 1;
            }
        }
    } else {
        tgtp = path->nodes[nextcnx->ix[dir]].p;
    }
    ai->goalp = tgtp;
    ai->goalr = 0.0f;
}

/* AIMoveToDestination, leaving the destination as it found it (name from the PS2). */
// FUNCTION: BIONICLE 0x4dfab0
void AIMoveToDestinationAvoidingCamera(AISYS *sys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    NUVEC pos;

    pos = ai->dest_pos;
    AIMoveToDestination(sys, ai, apiobj, ground);
    ai->dest_pos = pos;
}

/* Pick the way on from the character's connection that leads furthest from the
 * destination, and head for the node at its end. */
// FUNCTION: BIONICLE 0x4dfaf0
static void AIFollowPathAwayFromDestination(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    int i;
    int goalix;
    int ix;
    int tonodeix;
    float furthest;
    int used_intersection;
    int dir;
    float dist;
    float obj_to1;
    float obj_to2;
    float dest_to1;
    float dest_to2;
    NUVEC dp;
    AIPATHNODE *tonode;
    AIPATHNODE *node;
    NUANG ang1;
    AIPATH *path;
    int start;

    if (ai->pathinfo.cnx != NULL && ai->dest_pathinfo.cnx != NULL && ai->pathinfo.path == ai->dest_pathinfo.path) {
        path = ai->pathinfo.path;
        if (ai->pathinfo.cnx == ai->dest_pathinfo.cnx) {
            AISysCharacterSetPathCnx(ai, &apiobj->pos, ai->pathinfo.cnx, ai->pathinfo.dist < ai->dest_pathinfo.dist);
        } else {
            dist = ai->pathinfo.dist;
            furthest = 0.0f;
            dir = 0;
            if (dist > 1.0f) {
                dist = 1.0f;
            } else if (dist < 0.0f) {
                dist = 0.0f;
            }
            obj_to1 = AIFabs(dist * ai->pathinfo.cnx->dist);
            obj_to2 = AIFabs((1.0f - dist) * ai->pathinfo.cnx->dist);
            dest_to1 = AIFabs(ai->dest_pathinfo.cnx->dist * ai->dest_pathinfo.dist);
            dest_to2 = AIFabs((1.0f - ai->dest_pathinfo.dist) * ai->dest_pathinfo.cnx->dist);
            if (ai->current_route != 255) {
                if (!(ai->dest_pathinfo.cnx->routes & (1LL << ai->current_route))) {
                    node = &ai->pathinfo.path->nodes[ai->dest_pathinfo.cnx->ix[0]];
                    if (~node->routeaccess & node->routes & (1LL << ai->current_route)) {
                        dest_to1 = FLT_MAX;
                    }
                    node = &ai->pathinfo.path->nodes[ai->dest_pathinfo.cnx->ix[1]];
                    if (~node->routeaccess & node->routes & (1LL << ai->current_route)) {
                        dest_to2 = FLT_MAX;
                    }
                }
            }
            if (!(ai->pathinfo.cnx->flags[1] & 0x40000000)) {
                dist = AIPathNodeDistanceToPathNode(ai->pathinfo.path, ai->pathinfo.cnx->ix[0], ai->dest_pathinfo.cnx->ix[0], ai->current_route, 0) + dest_to1 + obj_to1;
                if (dist > furthest) {
                    furthest = dist;
                    dir = 1;
                }
                dist = AIPathNodeDistanceToPathNode(ai->pathinfo.path, ai->pathinfo.cnx->ix[0], ai->dest_pathinfo.cnx->ix[1], ai->current_route, 0) + dest_to2 + obj_to1;
                if (dist > furthest) {
                    furthest = dist;
                    dir = 1;
                }
            }
            if (!(ai->pathinfo.cnx->flags[0] & 0x40000000)) {
                dist = AIPathNodeDistanceToPathNode(ai->pathinfo.path, ai->pathinfo.cnx->ix[1], ai->dest_pathinfo.cnx->ix[0], ai->current_route, 0) + dest_to1 + obj_to2;
                if (dist > furthest) {
                    furthest = dist;
                    dir = 0;
                }
                dist = AIPathNodeDistanceToPathNode(ai->pathinfo.path, ai->pathinfo.cnx->ix[1], ai->dest_pathinfo.cnx->ix[1], ai->current_route, 0) + dest_to2 + obj_to2;
                if (dist > furthest) {
                    dir = 0;
                }
            }
            AISysCharacterSetPathCnx(ai, &apiobj->pos, ai->pathinfo.cnx, dir);
        }
        /* goalix (the PS2's) keeps the goal node's index for the test after
         * WithinConnection (0x4e0074); the next-connection test and the search
         * re-read it into tonodeix (0x4dfe6a, 0x4dfe8f). */
        goalix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
        ai->goalnode = &path->nodes[goalix];
        if (ai->nextcnx != NULL) {
            tonodeix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
            if (ai->nextcnx->ix[0] != tonodeix && ai->nextcnx->ix[1] != tonodeix) {
                ai->nextcnx = NULL;
            }
        }
        if (ai->nextcnx == NULL) {
            tonodeix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
            tonode = &ai->pathinfo.path->nodes[tonodeix];
            start = NuRandInt() % tonode->ncnx;
            for (i = 0; i < tonode->ncnx; i++) {
                ai->nextcnx = tonode->cnxs[(i + start) % tonode->ncnx];
                if (ai->nextcnx != ai->pathinfo.cnx &&
                    (ai->current_route == 255 || (ai->nextcnx->routes & (1LL << ai->current_route)) || (tonode->routeaccess & (1LL << ai->current_route))) &&
                    ai->nextcnx->flags[ai->nextcnx->ix[0] != tonodeix] == 0) {
                    break;
                }
                ai->nextcnx = NULL;
            }
            if (ai->nextcnx == NULL) {
                ix = ai->pathinfo.cnx->ix[ai->pathinfo.dir];
                tonode = &path->nodes[ix];
                i = 0;
                while (i < tonode->ncnx) {
                    ai->nextcnx = tonode->cnxs[i];
                    if (ai->nextcnx != ai->pathinfo.cnx && ai->nextcnx->flags[ai->nextcnx->ix[0] != ix] == 0) {
                        AISysCharacterSetPathCnx(ai, &apiobj->pos, ai->pathinfo.cnx, ai->pathinfo.dir == 0);
                        goalix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
                        ai->goalnode = &path->nodes[goalix];
                        break;
                    }
                    ai->nextcnx = NULL;
                    i++;
                }
            }
        }
        if (NULL != ai->nextcnx) {
            if (WithinConnection(aisys, &ai->aipos, ai->pathinfo.path, ai->nextcnx, ground, ai->pathinfo.cnx, ai->current_route, apiobj->objid, NULL, apiobj->RADIUS, 0)) {
                if (ai->nextcnx->ix[0] == goalix) {
                    AISysCharacterSetPathCnx(ai, &apiobj->pos, ai->nextcnx, 0);
                } else {
                    AISysCharacterSetPathCnx(ai, &apiobj->pos, ai->nextcnx, 1);
                }
                ai->goalnode = &path->nodes[ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0]];
                ai->goalp = ai->goalnode->p;
                ai->nextcnx = NULL;
                ai->goalr = 0.0f;
                return;
            }
            /* goalp, then goalr (0x4e00fe-0x4e012e, 0x4e0140). */
            ai->goalp = ai->pathinfo.path->nodes[ai->nextcnx->ix[ai->nextdir == 0]].p;
            ai->goalr = 0.0f;
            used_intersection = CalculateIntersection(aisys, ai, apiobj, ai->pathinfo.cnx, ai->nextcnx);
            if (used_intersection) {
                if (ai->intersection_right_valid) {
                    NuVecSub(&dp, &ai->intersection_right, &apiobj->pos);
                    ang1 = NuAtan2D(dp.x, dp.z);
                    NuVecSub(&dp, &ai->goalp, &apiobj->pos);
                    if (NuAngSub(NuAtan2D(dp.x, dp.z), ang1) < 0) {
                        ai->goalp = ai->intersection_right;
                        return;
                    }
                }
                if (ai->intersection_left_valid) {
                    NuVecSub(&dp, &ai->intersection_left, &apiobj->pos);
                    ang1 = NuAtan2D(dp.x, dp.z);
                    NuVecSub(&dp, &ai->goalp, &apiobj->pos);
                    if (NuAngSub(NuAtan2D(dp.x, dp.z), ang1) > 0) {
                        ai->goalp = ai->intersection_left;
                        return;
                    }
                }
            }
        } else {
            /* No way on (0x4e001d jumps here, 0x4e0241): head for the goal node. A
             * CalculateIntersection of 0 returns with the next node's goal (0x4e0150). */
            ai->goalp = ai->goalnode->p;
            ai->goalr = 0.0f;
        }
    }
}

/* Circle the destination at its radius, a half-unit ahead round the ring. */
// FUNCTION: BIONICLE 0x4e0270
void AICircle(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    NUVEC dp;
    NUVEC goalp;
    NUANG ang;
    float circle_radius;

    if (ai->dest_goalrange < ai->dest_radius) {
        circle_radius = ai->dest_radius;
    } else {
        circle_radius = ai->dest_goalrange;
    }
    NuVecSub(&dp, &apiobj->pos, &ai->dest_pos);
    ang = NuAtan2D(dp.x, dp.z);
    dp.x = 0.0f;
    dp.z = circle_radius;
    NuVecRotateY(&dp, &dp, ang);
    NuVecAdd(&goalp, &ai->dest_pos, &dp);
    if (ai->clockwise) {
        ang = NuAngSub(ang, 0x4000);
    } else {
        ang = NuAngAdd(ang, 0x4000);
    }
    dp.x = 0.0f;
    dp.y = 0.0f;
    dp.z = 0.5f;
    NuVecRotateY(&dp, &dp, ang);
    NuVecAdd(&ai->goalp, &goalp, &dp);
    ai->goalr = 0.0f;
    ai->circling = 1;
}

/* Wander along the path network, choosing a random way on at each node. */
// FUNCTION: BIONICLE 0x4e0370
void AIWander(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    int i;
    int tonodeix;
    int used_intersection;
    AIPATHNODE *tonode;
    NUVEC dp;
    NUANG ang1;
    float dist;
    NUANG ang2;
    int start;

    if (ai->nextcnx != NULL) {
        tonodeix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
        if (ai->nextcnx->ix[0] != tonodeix && ai->nextcnx->ix[1] != tonodeix) {
            ai->nextcnx = NULL;
        }
    }
    if (ai->nextcnx == NULL) {
        tonodeix = ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0];
        tonode = &ai->pathinfo.path->nodes[tonodeix];
        start = NuRandInt() % tonode->ncnx;
        for (i = 0; i < tonode->ncnx; i++) {
            ai->nextcnx = tonode->cnxs[(i + start) % tonode->ncnx];
            if (ai->nextcnx != ai->pathinfo.cnx &&
                (ai->current_route == 255 || (ai->nextcnx->routes & (1LL << ai->current_route)) || (tonode->routeaccess & (1LL << ai->current_route)))) {
                if (ai->nextcnx->ix[0] == tonodeix) {
                    ai->nextdir = 0;
                } else {
                    ai->nextdir = 1;
                }
                if (ai->nextcnx->flags[ai->nextdir] == 0) {
                    break;
                }
            }
            ai->nextcnx = NULL;
        }
    }
    if (ai->nextcnx != NULL) {
        ai->no_min_speed = 1;
        if (WithinConnection(aisys, &ai->aipos, ai->pathinfo.path, ai->nextcnx, ground, ai->pathinfo.cnx, ai->current_route, apiobj->objid, NULL, apiobj->RADIUS, 0)) {
            AISysCharacterSetPathCnx(ai, &apiobj->pos, ai->nextcnx, ai->nextdir);
            ai->goalnode = &ai->pathinfo.path->nodes[ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0]];
            ai->goalp = ai->goalnode->p;
            ai->goalr = 0.0f;
            ai->nextcnx = NULL;
            return;
        }
        ai->goalp = ai->pathinfo.path->nodes[ai->nextcnx->ix[ai->nextdir == 0]].p;
        ai->goalr = 0.0f;
        used_intersection = CalculateIntersection(aisys, ai, apiobj, ai->pathinfo.cnx, ai->nextcnx);
        if (used_intersection) {
            if (ai->intersection_right_valid) {
                NuVecSub(&dp, &ai->intersection_right, &apiobj->pos);
                ang1 = NuAtan2D(dp.x, dp.z);
                NuVecSub(&dp, &ai->goalp, &apiobj->pos);
                ang2 = NuAtan2D(dp.x, dp.z);
                if (NuAngSub(ang2, ang1) < 0) {
                    ai->goalp = ai->intersection_right;
                    return;
                }
            }
            if (ai->intersection_left_valid) {
                NuVecSub(&dp, &ai->intersection_left, &apiobj->pos);
                ang1 = NuAtan2D(dp.x, dp.z);
                NuVecSub(&dp, &ai->goalp, &apiobj->pos);
                ang2 = NuAtan2D(dp.x, dp.z);
                if (NuAngSub(ang2, ang1) > 0) {
                    ai->goalp = ai->intersection_left;
                    return;
                }
            }
        }
        return;
    }
    tonode = &ai->pathinfo.path->nodes[ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0]];
    dist = NuVecXZDistSqr(&apiobj->pos, &tonode->p, &dp);
    if (dist < tonode->r2) {
        AISysCharacterSetPathCnx(ai, &apiobj->pos, ai->pathinfo.cnx, ai->pathinfo.dir == 0);
        tonode = &ai->pathinfo.path->nodes[ai->pathinfo.cnx->ix[ai->pathinfo.dir == 0]];
        ai->goalnode = tonode;
    }
    ai->goalp = tonode->p;
    ai->goalr = 0.0f;
}

/* Head straight for the destination, or stop on the spot once inside its goal range. */
// FUNCTION: BIONICLE 0x4e07c0
void AIMoveDirectlyToDestination(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    NUVEC dp;
    float dist;
    float rng;

    if (ai->dest_goalrange > 0.0f) {
        dist = NuVecDistSqr(&ai->dest_pos, &apiobj->pos, &dp);
        rng = ai->dest_goalrange;
        if (rng * rng > dist) {
            ai->goalp = apiobj->pos;
            ai->goalr = 0.0f;
            return;
        }
    }
    ai->goalp = ai->dest_pos;
    ai->goalr = 0.0f;
}

/* Empty the message system's pool and put every message back on the free list. */
// FUNCTION: BIONICLE 0x4e0870
void ResetAIMessageSys(AIMESSAGESYS *sys) {
    int i;

    if (sys != NULL) {
        memset(&sys->free_messages, 0, sizeof(NULISTHDR));
        memset(&sys->used_messages, 0, sizeof(NULISTHDR));
        memset(sys->message_array, 0, sys->nmessages * sizeof(AIMESSAGE));
        for (i = 0; i < sys->nmessages; i++) {
            NuListAppend(&sys->free_messages, &sys->message_array[i].lnk);
        }
    }
}

/* Zero the value of every message in use. */
// FUNCTION: BIONICLE 0x4e08e0
void ClearAIMessageSys(AIMESSAGESYS *sys) {
    AIMESSAGE *msg;

    if (sys != NULL) {
        for (msg = (AIMESSAGE *)NuListGetHead(&sys->used_messages); msg != NULL; msg = (AIMESSAGE *)NuListGetNext(&sys->used_messages, &msg->lnk)) {
            msg->val = 0.0f;
        }
    }
}

/* Find the message called name (or take message as given); if there is none, claim a
 * free one and name it. NULL if the pool is empty. */
// FUNCTION: BIONICLE 0x4e0920
AIMESSAGE *CheckAIMessage(AIMESSAGESYS *sys, char *name, AIMESSAGE *message) {
    AIMESSAGE *lmessage;

    lmessage = NULL;
    if (sys != NULL) {
        if (message != NULL) {
            lmessage = message;
        } else if (name != NULL) {
            for (message = (AIMESSAGE *)NuListGetHead(&sys->used_messages); message != NULL; message = (AIMESSAGE *)NuListGetNext(&sys->used_messages, &message->lnk)) {
                if (NuStrNICmp(name, message->name, 32) == 0) {
                    lmessage = message;
                    break;
                }
            }
        }
        if (lmessage == NULL) {
            lmessage = (AIMESSAGE *)NuListGetHead(&sys->free_messages);
            if (lmessage != NULL) {
                NuListRemove(&sys->free_messages, &lmessage->lnk);
                NuListAppend(&sys->used_messages, &lmessage->lnk);
                NuStrNCpy(lmessage->name, name, 32);
            }
        }
    }
    return lmessage;
}

/* The first message in use, or the one after message. */
// FUNCTION: BIONICLE 0x4e09c0
AIMESSAGE *QueryAIMessage(AIMESSAGESYS *sys, AIMESSAGE *message) {
    if (message == NULL) {
        return (AIMESSAGE *)NuListGetHead(&sys->used_messages);
    }
    return (AIMESSAGE *)NuListGetNext(&sys->used_messages, &message->lnk);
}

// FUNCTION: BIONICLE 0x4e09f0
void InitFn_PreparingForSpecialMove(PREPARINGFORSPECIALMOVE *fn) { PreparingForSpecialMoveFn = fn; }

// FUNCTION: BIONICLE 0x4e0a00
void InitFn_MidSpecialMove(MIDSPECIALMOVE *fn) { MidSpecialMoveFn = fn; }

// FUNCTION: BIONICLE 0x4e0a10
void InitFn_GetNamedAPIObject(GETNAMEDAPIOBJECT *fn) { GetNamedAPIObjectFn = fn; }

/* Read a level's AI data (paths, areas, locators, creatures, antinodes) from its .ai2
 * file, in the pak if there is one, into a fresh AISYS carved from the buffer; then
 * load the AI scripts. */
// FUNCTION: BIONICLE 0x4e0a20
AISYS *AISysLoadPakFile(void *pakfile, VARIPTR *buff, VARIPTR *endbuff, int buffsize, NUGSCN *scene, char *levpath, char *levname, char *foldername) {
    AISYS *aisys;
    VARIPTR buf;
    int version;
    int i;
    int j;
    int len;
    int found;
    AIAREA *area;
    AILOCATOR *locator;
    AICREATURE *creat;
    AIANTINODE *antinode;
    char pakname[32];
    char fullpath[128];
    char scriptpath[128];
    char typename[32];
    char nodename[16];
    char specname[256];

    // STRING: BIONICLE 0x5dadbc
    sprintf(fullpath, "levels\\%s\\%s\\%s.ai2", levpath, foldername, levname);
    aisys = AISysBufferAlloc(buff, endbuff, sizeof(AISYS));
    if (aisys != NULL) {
        memset(aisys, 0, sizeof(AISYS));
        aisys->buffsize = buffsize;
        aisys->buff.voidptr = AISysBufferAlloc(buff, endbuff, buffsize);
        aisys->endbuff = *buff;
        memset(aisys->buff.voidptr, 0, buffsize);
        buf = aisys->buff;
        EdFileSetMedia(1);
        if (pakfile != NULL) {
            // STRING: BIONICLE 0x5dadec
            sprintf(pakname, "%s.ai2", levname);
            EdFileSetPakFile(pakfile);
            if (EdFileOpen(pakname, 0) == 0) {
                goto try_file;
            }
        } else {
    try_file:
            EdFileSetPakFile(NULL);
            if (EdFileOpen(fullpath, 0) == 0) {
                goto load_scripts;
            }
        }
        version = EdFileReadInt();
        aisys->scene = scene;
        aisys->aipathsys = AIPathSysLoad(version, scene, &buf, &aisys->endbuff);
        if (version >= 4) {
            aisys->nareas = EdFileReadInt();
            if (aisys->nareas != 0) {
                aisys->areas = AISysBufferAlloc(&buf, &aisys->endbuff, aisys->nareas * sizeof(AIAREA));
                for (i = 0; i < aisys->nareas; i++) {
                    area = &aisys->areas[i];
                    EdFileRead(area->name, 16);
                    area->pos.x = EdFileReadFloat();
                    area->pos.y = EdFileReadFloat();
                    area->pos.z = EdFileReadFloat();
                    area->size.x = EdFileReadFloat();
                    area->size.y = EdFileReadFloat();
                    area->size.z = EdFileReadFloat();
                    area->roty = EdFileReadShort();
                    EdFileReadChar();
                    EdFileReadChar();
                }
            }
        }
        if (aisys->aipathsys != NULL) {
            if (version >= 6) {
                aisys->nlocators = EdFileReadInt();
                if (aisys->nlocators != 0) {
                    aisys->locators = AISysBufferAlloc(&buf, &aisys->endbuff, aisys->nlocators * sizeof(AILOCATOR));
                    for (i = 0; i < aisys->nlocators; i++) {
                        locator = &aisys->locators[i];
                        EdFileRead(locator->name, 16);
                        locator->pos.x = EdFileReadFloat();
                        locator->pos.y = EdFileReadFloat();
                        locator->pos.z = EdFileReadFloat();
                        locator->roty = EdFileReadShort();
                        locator->pathinfo.path = aisys->aipathsys->paths[(unsigned char)EdFileReadChar()];
                        locator->pathinfo.dir = EdFileReadChar();
                        locator->pathinfo.cnx = locator->pathinfo.path->cnxs + (unsigned short)EdFileReadShort();
                        locator->pathinfo.dist = EdFileReadFloat();
                        locator->pathinfo.width = EdFileReadFloat();
                        if (version > 14) {
                            locator->pathroty = EdFileReadInt();
                        }
                        AISysGetLocatorPathPos(aisys, locator, 255, 0);
                    }
                }
            }
            aisys->ncreatures = EdFileReadInt();
            if (aisys->ncreatures != 0) {
                aisys->creatures = AISysBufferAlloc(&buf, &aisys->endbuff, aisys->ncreatures * sizeof(AICREATURE));
                for (i = 0; i < aisys->ncreatures; i++) {
                    creat = &aisys->creatures[i];
                    EdFileRead(creat->name, 16);
                    EdFileRead(creat->scriptname, 16);
                    if (strlen(creat->scriptname) == 0) {
                        strcpy(creat->scriptname, "default");
                    }
                    if (version > 13) {
                        EdFileRead(typename, 32);
                    } else {
                        EdFileRead(typename, 16);
                    }
                    if (GlobalCharacterTypeIDFn != NULL) {
                        creat->aitype = GlobalCharacterTypeIDFn(typename);
                    }
                    creat->pos.x = EdFileReadFloat();
                    creat->pos.y = EdFileReadFloat();
                    creat->pos.z = EdFileReadFloat();
                    creat->roty = EdFileReadShort();
                    if (version > 15) {
                        creat->set = EdFileReadChar();
                    }
                    creat->ngroup = EdFileReadChar();
                    creat->nacross = EdFileReadChar();
                    creat->validpos = EdFileReadInt();
                    creat->xspacing = EdFileReadFloat();
                    creat->zspacing = EdFileReadFloat();
                    creat->flags = EdFileReadInt();
                    creat->pathinfo.path = aisys->aipathsys->paths[(unsigned char)EdFileReadChar()];
                    creat->pathinfo.dir = EdFileReadChar();
                    creat->pathinfo.cnx = creat->pathinfo.path->cnxs + (unsigned short)EdFileReadShort();
                    if (version > 2) {
                        creat->scriptparams[0] = EdFileReadFloat();
                        creat->scriptparams[1] = EdFileReadFloat();
                        creat->scriptparams[2] = EdFileReadFloat();
                        creat->scriptparams[3] = EdFileReadFloat();
                    }
                    if (version >= 4 && EdFileReadInt() != 0) {
                        EdFileRead(nodename, 16);
                        for (j = 0; j < aisys->nareas; j++) {
                            area = &aisys->areas[j];
                            if (NuStrICmp(nodename, area->name) == 0) {
                                creat->area = area;
                                break;
                            }
                        }
                    }
                    if (version >= 6 && EdFileReadInt() != 0) {
                        EdFileRead(nodename, 16);
                        for (j = 0; j < aisys->nlocators; j++) {
                            locator = &aisys->locators[j];
                            if (NuStrICmp(nodename, locator->name) == 0) {
                                creat->locator = locator;
                                break;
                            }
                        }
                    }
                    if (version > 16 && EdFileReadInt() != 0) {
                        EdFileRead(nodename, 16);
                        for (j = 0; j < aisys->nlocators; j++) {
                            locator = &aisys->locators[j];
                            if (NuStrICmp(nodename, locator->name) == 0) {
                                creat->respawn_locator = locator;
                                break;
                            }
                        }
                    }
                    if (version > 7) {
                        creat->activate_difficulty = EdFileReadChar();
                        creat->min_n_respawns = EdFileReadChar();
                        creat->max_n_respawns = EdFileReadChar();
                        creat->activate_type = EdFileReadChar();
                        creat->min_t_respawn = EdFileReadFloat();
                        creat->max_t_respawn = EdFileReadFloat();
                    } else {
                        creat->activate_difficulty = default_activate_difficulty;
                        creat->min_n_respawns = default_min_n_respawns;
                        creat->max_n_respawns = default_max_n_respawns;
                        creat->min_t_respawn = default_min_t_respawn;
                        creat->max_t_respawn = default_max_t_respawn;
                    }
                    if (version > 9) {
                        creat->stagger_start = EdFileReadFloat();
                    } else {
                        creat->stagger_start = default_stagger_start;
                    }
                    switch (creat->activate_type) {
                    case 1:
                        EdFileRead(nodename, 16);
                        for (j = 0; j < aisys->nareas; j++) {
                            area = &aisys->areas[j];
                            if (NuStrICmp(nodename, area->name) == 0) {
                                creat->activate_area = area;
                                break;
                            }
                        }
                        break;
                    }
                    if (version > 10) {
                        creat->viewdistance = EdFileReadFloat();
                        creat->heardistance = EdFileReadFloat();
                        creat->maxviewheight = EdFileReadFloat();
                        creat->minviewheight = EdFileReadFloat();
                        EdFileReadInt();
                        if (GetViewRangeFn != NULL && creat->viewdistance == 0.0f) {
                            creat->viewdistance = GetViewRangeFn(creat->aitype);
                        }
                        if (GetHearDistanceFn != NULL && creat->heardistance == 0.0f) {
                            creat->heardistance = GetHearDistanceFn(creat->aitype);
                        }
                        if (GetMaxViewHeightFn != NULL && creat->maxviewheight == 0.0f) {
                            creat->maxviewheight = GetMaxViewHeightFn(creat->aitype);
                        }
                        if (GetMinViewHeightFn != NULL && creat->minviewheight == 0.0f) {
                            creat->minviewheight = GetMinViewHeightFn(creat->aitype);
                        }
                    } else {
                        if (GetViewRangeFn != NULL) {
                            creat->viewdistance = GetViewRangeFn(creat->aitype);
                        } else {
                            creat->viewdistance = 1.0f;
                        }
                        if (GetHearDistanceFn != NULL) {
                            creat->heardistance = GetHearDistanceFn(creat->aitype);
                        } else {
                            creat->heardistance = 1.0f;
                        }
                        if (GetMaxViewHeightFn != NULL) {
                            creat->maxviewheight = GetMaxViewHeightFn(creat->aitype);
                        } else {
                            creat->maxviewheight = 1.0f;
                        }
                        if (GetMinViewHeightFn != NULL) {
                            creat->minviewheight = GetMinViewHeightFn(creat->aitype);
                        } else {
                            creat->minviewheight = 1.0f;
                        }
                    }
                }
            }
            if (version > 12) {
                aisys->nantinodes = EdFileReadInt();
                if (aisys->nantinodes != 0) {
                    aisys->antinodes = AISysBufferAlloc(&buf, &aisys->endbuff, aisys->nantinodes * sizeof(AIANTINODE));
                    for (i = 0; i < aisys->nantinodes; i++) {
                        antinode = &aisys->antinodes[i];
                        antinode->used = 1;
                        antinode->p.x = EdFileReadFloat();
                        antinode->p.y = EdFileReadFloat();
                        antinode->p.z = EdFileReadFloat();
                        antinode->r = EdFileReadFloat();
                        antinode->rx = antinode->r;
                        antinode->rz = antinode->r;
                        antinode->miny = EdFileReadFloat();
                        antinode->maxy = EdFileReadFloat();
                        antinode->dminy = antinode->miny - antinode->p.y;
                        antinode->dmaxy = antinode->maxy - antinode->p.y;
                        if (version > 14) {
                            antinode->roty = EdFileReadInt();
                            antinode->rx = EdFileReadFloat();
                            antinode->rz = EdFileReadFloat();
                            antinode->type = EdFileReadChar();
                        } else {
                            EdFileReadChar();
                        }
                        EdFileReadChar();
                        EdFileReadChar();
                        antinode->flags = EdFileReadChar();
                        len = EdFileReadChar();
                        if (len != 0) {
                            EdFileRead(specname, len);
                            antinode->on_platform = NuSpecialFind(scene, &antinode->platform, specname, 1) != 0;
                            antinode->spos.x = EdFileReadFloat();
                            antinode->spos.y = EdFileReadFloat();
                            antinode->spos.z = EdFileReadFloat();
                            if (version > 14) {
                                antinode->sroty = EdFileReadInt();
                            }
                        }
                    }
                }
            }
            if (version > 6 && GameAILoadFn != NULL) {
                GameAILoadFn(aisys, version, scene, buff, endbuff);
            }
        }
        EdFileClose();
    load_scripts:
        // STRING: BIONICLE 0x5daddc
        sprintf(scriptpath, "levels\\%s\\%s", levpath, foldername);
        AIScriptLoadAllPakFile(pakfile, scriptpath, buff, endbuff, aisys);
        if (aisys->aipathsys != NULL && aisys->aipathsys->paths[0] != NULL && aisys->aipathsys->paths[0] != aisys->aipathsys->levelpath) {
            aisys->aipathsys->levelpath = aisys->aipathsys->paths[0];
        }
    }
    return aisys;
}

/* Load a level's AI: its ai.pak into the end of the buffer if there is one, then the AI
 * data from the pak or the loose files. */
// FUNCTION: BIONICLE 0x4e1510
AISYS *AISysLoad(VARIPTR *buff, VARIPTR *endbuff, int buffsize, NUGSCN *scene, char *levpath, char *levname, char *foldername) {
    char path[128];
    VARIPTR pakbuff;
    void *pakfile;
    int size;

    pakbuff = *endbuff;
    pakfile = NULL;
    if (ai_usepackfile) {
        // STRING: BIONICLE 0x5dadf4
        sprintf(path, "levels\\%s\\%s\\ai.pak", levpath, foldername);
        size = NuFileSize(path);
        if (size > 0) {
            pakbuff.intaddr = endbuff->intaddr - ((size + 0x10) & ~0xf);
            pakfile = NuFilePakLoad(path, &pakbuff, *endbuff, 0x10);
        }
    }
    return AISysLoadPakFile(pakfile, buff, endbuff, buffsize, scene, levpath, levname, foldername);
}

/* Test whether the character is on a connection (in direction dir, or -1 for either);
 * if it is, set it as the character's connection and return 1, otherwise note how near
 * it came in *nearest and the closest point on the path. */
// FUNCTION: BIONICLE 0x4e1600
static int AISysCharacterTestPathCnx(AISYS *aisys, APIOBJECT *apiobj, AIPACKET *ai, AIPATHCNX *cnx, int dir, float *nearest) {
    float dist;
    AIPATHNODE *node2;
    float t;
    float omt;
    int ix;
    AIPATHNODE *node1;
    AIPATH *path;
    AIPATHCNX *cur;
    unsigned char shared;
    unsigned int flags;
    NUVEC vec;
    NUVEC rotdp;
    NUVEC dp;
    NUVEC rotdp2;
    NUANG theta;
    float r2;
    float r1;
    float dh;
    float d;
    float rng;
    float result;
    float cosd;
    float miny;
    float height;
    float maxy;
    int narrow_path;

    path = ai->pathinfo.path;
    if (!(cnx->last_checksum == path->search_checksum || path->nodes == NULL)) {
        cnx->last_checksum = path->search_checksum;
        flags = cnx->flags[1] | cnx->flags[0];
        if (flags != 0 && (dir == -1 || (flags = cnx->flags[dir]) != 0)) {
            if (!(ai->capabilities & flags)) {
                return 0;
            }
            if (flags & 0x98000000) {
                return 0;
            }
        }
        if (!apiobj->player_control && ai->current_route != 255 && !(cnx->routes & (1LL << ai->current_route))) {
            cur = ai->pathinfo.cnx;
            if (cur == NULL) {
                return 0;
            }
            if (cur == cnx) {
                return 0;
            }
            shared = cur->ix[0];
            if (shared != cnx->ix[0] && shared != cnx->ix[1]) {
                shared = cur->ix[1];
                if (shared != cnx->ix[0] && shared != cnx->ix[1]) {
                    return 0;
                }
            }
            node1 = &path->nodes[shared];
            if (node1 == NULL) {
                return 0;
            }
            if (!(node1->routeaccess & (1LL << ai->current_route))) {
                return 0;
            }
        }
        if (dir == -1) {
            dir = 0;
        }
        node1 = &path->nodes[cnx->ix[0]];
        node2 = &path->nodes[cnx->ix[1]];
        narrow_path = 0;
        if (node1->r > pathtol + apiobj->RADIUS) {
            r1 = node1->r - apiobj->RADIUS;
        } else {
            narrow_path = 1;
            r1 = node1->r;
        }
        if (node2->r > pathtol + apiobj->RADIUS) {
            r2 = node2->r - apiobj->RADIUS;
        } else {
            narrow_path = 1;
            r2 = node2->r;
        }
        if (node1->on_platform && !(path->updatedpos[cnx->ix[0] / 8] & (1 << (cnx->ix[0] % 8)))) {
            AIPathNodeUpdatePos(aisys, path, node1);
        }
        if (node2->on_platform && !(path->updatedpos[cnx->ix[1] / 8] & (1 << (cnx->ix[1] % 8)))) {
            AIPathNodeUpdatePos(aisys, path, node2);
        }
        vec.x = apiobj->pos.x - node1->p.x;
        vec.z = apiobj->pos.z - node1->p.z;
        NuVecRotateY(&rotdp, &vec, -cnx->roty);
        rng = r2 - r1;
        if (cnx->xzdist < AIFabs(rng)) {
            if (r2 > r1) {
                r1 = r2;
                node1 = node2;
            }
            dh = AIFabs(node1->p.y - ai->aipos.y);
            dist = NuVecXZDist(&apiobj->pos, &node1->p, &dp);
            if (ai->aipos.y < node1->miny || ai->aipos.y > node1->maxy) {
                d = dist - r1;
                if (dh > d) {
                    d = dh;
                }
            } else {
                if (dist <= r1) {
                    ai->pathinfo.narrow_path = narrow_path;
                    ai->pathinfo.onpath = 1;
                    AISysCharacterSetPathCnx(ai, &apiobj->pos, cnx, dir);
                    ai->pathinfo.dist = rotdp.z / cnx->xzdist;
                    ai->pathinfo.width = rotdp.x;
                    ai->pathpos = apiobj->pos;
                    ix = (int)(node1 - path->nodes);
                    path->current_occupied[ix / 8] |= 1 << (ix % 8);
                    ai->insidenodeix = ix;
                    result = NuVecXZDistSqr(&apiobj->pos, &node2->p, &dp);
                    if (r2 * r2 >= result) {
                        ix = (int)(node2 - path->nodes);
                        path->current_occupied[ix / 8] |= 1 << (ix % 8);
                        ai->insidenodeix = ix;
                    }
                    return 1;
                }
                d = dist - r1;
            }
            if (!(d < *nearest)) {
                return 0;
            }
            *nearest = d;
            AISysCharacterSetPathCnx(ai, &apiobj->pos, cnx, dir);
            ai->pathinfo.dist = rotdp.z / cnx->xzdist;
            ai->pathinfo.width = rotdp.x;
            if (dist <= r1) {
                ai->pathpos.x = apiobj->pos.x;
                ai->pathpos.z = apiobj->pos.z;
            } else {
                ai->pathpos.x = dp.x * r1 / dist;
                ai->pathpos.x = ai->pathpos.x + node1->p.x;
                ai->pathpos.z = dp.z * r1 / dist;
                ai->pathpos.z = ai->pathpos.z + node1->p.z;
            }
            ai->pathpos.y = node1->p.y;
            ai->insidenodeix = -1;
            return 0;
        }
        theta = NuASin(rng / cnx->xzdist);
        rotdp2 = rotdp;
        if (rotdp2.x < 0.0f) {
            rotdp2.x = -rotdp2.x;
        }
        NuVecRotateY(&rotdp2, &rotdp2, -theta);
        cosd = NU_COS_LUT(theta) * cnx->xzdist;
        if (rotdp2.z < 0.0f) {
            dh = AIFabs(node1->p.y - ai->aipos.y);
            dist = NuVecXZDist(&apiobj->pos, &node1->p, &dp);
            if (ai->aipos.y < node1->miny || ai->aipos.y > node1->maxy) {
                d = dist - r1;
                if (dh > d) {
                    d = dh;
                }
            } else {
                if (dist <= r1) {
                    ai->pathinfo.narrow_path = narrow_path;
                    ai->pathinfo.onpath = 1;
                    AISysCharacterSetPathCnx(ai, &apiobj->pos, cnx, dir);
                    ai->pathinfo.dist = rotdp.z / cnx->xzdist;
                    ai->pathinfo.width = rotdp.x;
                    ai->pathpos = apiobj->pos;
                    path->current_occupied[cnx->ix[0] / 8] |= 1 << (cnx->ix[0] % 8);
                    ai->insidenodeix = cnx->ix[0];
                    return 1;
                }
                d = dist - r1;
            }
            if (d < *nearest) {
                *nearest = d;
                AISysCharacterSetPathCnx(ai, &apiobj->pos, cnx, dir);
                ai->pathinfo.dist = rotdp.z / cnx->xzdist;
                ai->pathinfo.width = rotdp.x;
                if (dist <= r1) {
                    ai->pathpos.x = apiobj->pos.x;
                    ai->pathpos.z = apiobj->pos.z;
                } else {
                    ai->pathpos.x = r1 * dp.x / dist;
                    ai->pathpos.x = ai->pathpos.x + node1->p.x;
                    ai->pathpos.z = dp.z * r1 / dist;
                    ai->pathpos.z = ai->pathpos.z + node1->p.z;
                }
                ai->pathpos.y = node1->p.y;
                ai->insidenodeix = -1;
            }
            if (!(rotdp2.z > cosd)) {
                return 0;
            }
        }
        if (rotdp2.z > cosd) {
            dh = AIFabs(node2->p.y - ai->aipos.y);
            dist = NuVecXZDist(&apiobj->pos, &node2->p, &dp);
            if (ai->aipos.y < node2->miny || ai->aipos.y > node2->maxy) {
                d = dist - r2;
                if (dh > d) {
                    d = dh;
                }
            } else {
                if (dist <= r2) {
                    ai->pathinfo.narrow_path = narrow_path;
                    ai->pathinfo.onpath = 1;
                    AISysCharacterSetPathCnx(ai, &apiobj->pos, cnx, dir);
                    ai->pathinfo.dist = rotdp.z / cnx->xzdist;
                    ai->pathinfo.width = rotdp.x;
                    ai->pathpos = apiobj->pos;
                    path->current_occupied[cnx->ix[1] / 8] |= 1 << (cnx->ix[1] % 8);
                    ai->insidenodeix = cnx->ix[1];
                    return 1;
                }
                d = dist - r2;
            }
            if (!(d < *nearest)) {
                return 0;
            }
            *nearest = d;
            AISysCharacterSetPathCnx(ai, &apiobj->pos, cnx, dir);
            ai->pathinfo.dist = rotdp.z / cnx->xzdist;
            ai->pathinfo.width = rotdp.x;
            /* pathpos x, z, then y, then insidenodeix, as for node1
             * (0x4e1f91-0x4e1fb5; 0x4e1fc5-0x4e202b). */
            if (dist <= r2) {
                ai->pathpos.x = apiobj->pos.x;
                ai->pathpos.z = apiobj->pos.z;
                ai->pathpos.y = node2->p.y;
                ai->insidenodeix = -1;
                return 0;
            }
            ai->pathpos.x = dp.x * r2 / dist;
            ai->pathpos.x = ai->pathpos.x + node2->p.x;
            ai->pathpos.z = dp.z * r2 / dist;
            ai->pathpos.z = ai->pathpos.z + node2->p.z;
            ai->pathpos.y = node2->p.y;
            ai->insidenodeix = -1;
            return 0;
        }
        if (rotdp.z < r1) {
            maxy = node1->maxy;
            height = node1->p.y;
            miny = node1->miny;
            if (cnx->xzdist - r2 < rotdp.z) {
                if (node2->miny < miny) {
                    miny = node2->miny;
                }
                if (node2->maxy > maxy) {
                    maxy = node2->maxy;
                }
            }
        } else {
            if (cnx->xzdist - r2 < rotdp.z) {
                miny = node2->miny;
                height = node2->p.y;
                maxy = node2->maxy;
            } else {
                t = SlowButSafeDiv(rotdp.z - r1, cnx->xzdist - (r2 + r1));
                omt = 1.0f - t;
                height = node1->p.y * omt + t * node2->p.y;
                miny = omt * node1->miny + t * node2->miny;
                maxy = node2->maxy * t + omt * node1->maxy;
            }
        }
        dh = AIFabs(height - ai->aipos.y);
        if (!(dh > 0.0f && (ai->aipos.y < miny || ai->aipos.y > maxy))) {
            if (rotdp2.x < r1) {
                ai->pathinfo.narrow_path = narrow_path;
                ai->pathinfo.onpath = 1;
                AISysCharacterSetPathCnx(ai, &apiobj->pos, cnx, dir);
                ai->pathinfo.dist = rotdp.z / cnx->xzdist;
                ai->pathinfo.width = rotdp.x;
                ai->pathpos = apiobj->pos;
                ai->insidenodeix = -1;
                if (rotdp.z < r1) {
                    result = NuVecXZDistSqr(&apiobj->pos, &node1->p, &dp);
                    if (!(r1 * r1 >= result)) {
                        return 1;
                    }
                    path->current_occupied[cnx->ix[0] / 8] |= 1 << (cnx->ix[0] % 8);
                    ai->insidenodeix = cnx->ix[0];
                    return 1;
                }
                if (!(cosd - r2 < rotdp.z)) {
                    return 1;
                }
                result = NuVecXZDistSqr(&apiobj->pos, &node2->p, &dp);
                if (!(r2 * r2 >= result)) {
                    return 1;
                }
                path->current_occupied[cnx->ix[1] / 8] |= 1 << (cnx->ix[1] % 8);
                ai->insidenodeix = cnx->ix[1];
                return 1;
            }
            d = rotdp2.x - r1;
        } else {
            d = rotdp2.x - r1;
            if (dh > d) {
                d = dh;
            }
        }
        if (!(d < *nearest)) {
            return 0;
        }
        *nearest = d;
        AISysCharacterSetPathCnx(ai, &apiobj->pos, cnx, dir);
        ai->pathinfo.dist = rotdp.z / cnx->xzdist;
        ai->pathinfo.width = rotdp.x;
        if (rotdp2.x < r1) {
            ai->pathpos.x = apiobj->pos.x;
            ai->pathpos.z = apiobj->pos.z;
        } else {
            rotdp2.x = r1;
            NuVecRotateY(&rotdp2, &rotdp2, theta);
            if (rotdp.x < 0.0f) {
                rotdp2.x = -rotdp2.x;
            }
            NuVecRotateY(&rotdp2, &rotdp2, cnx->roty);
            ai->pathpos.x = rotdp2.x + node1->p.x;
            ai->pathpos.z = rotdp2.z + node1->p.z;
        }
        ai->pathpos.y = node1->p.y;
        ai->insidenodeix = -1;
    }
    return 0;
}

/* Find which connection of its path a character is on: the one it was on, those at the
 * ends of it, then a few more nodes each time; else drop it off the network. */
// FUNCTION: BIONICLE 0x4e2400
void AISysGetCharacterPathPos(AISYS *aisys, APIOBJECT *apiobj, AIPACKET *ai, int numchecks, int ground) {
    int d;
    float nearest;
    AIPATHCNX *cnx;
    AIPATHNODE *node;
    AIPATHCNX *cnx2;
    int dir;
    int checks;
    int j;

    nearest = FLT_MAX;
    ai->pathinfo.onpathlast = ai->pathinfo.onpath;
    ai->pathinfo.onpath = 0;
    ai->pathinfo.narrow_path = 0;
    if (aisys == NULL || aisys->aipathsys == NULL || aisys->aipathsys->npaths == 0) {
        ai->pathinfo.onpath = 0;
        AISysCharacterSetPath(ai, NULL);
        ai->pathinfo.cnx = NULL;
        ai->current_route = 255;
        ai->next_route = 0;
        return;
    }
    if (ai->pathinfo.path == NULL) {
        AISysCharacterSetPath(ai, aisys->aipathsys->levelpath);
        ai->pathinfo.cnx = NULL;
        ai->current_route = 255;
        ai->next_route = 0;
        ai->pathinfo.nextcheck = 0;
    }
    AIPathResetSearch(ai->pathinfo.path);
    cnx = ai->pathinfo.cnx;
    if (cnx != NULL) {
        dir = ai->pathinfo.dir;
        if (AISysCharacterTestPathCnx(aisys, apiobj, ai, cnx, dir, &nearest)) {
            return;
        }
        if (!apiobj->player_control) {
            if (ai->jumptonode != NULL) {
                return;
            }
            if (ai->jumpmode != 0) {
                return;
            }
            if (ground == 0) {
                return;
            }
        }
        node = &ai->pathinfo.path->nodes[cnx->ix[dir]];
        for (j = 0; j < node->ncnx; j++) {
            cnx2 = node->cnxs[j];
            if (cnx2 != cnx) {
                d = cnx2->ix[0] != cnx->ix[dir];
                if (AISysCharacterTestPathCnx(aisys, apiobj, ai, cnx2, d, &nearest)) {
                    return;
                }
            }
        }
        node = &ai->pathinfo.path->nodes[cnx->ix[dir == 0]];
        for (j = 0; j < node->ncnx; j++) {
            cnx2 = node->cnxs[j];
            if (cnx2 != cnx) {
                d = cnx2->ix[0] != cnx->ix[dir == 0];
                if (AISysCharacterTestPathCnx(aisys, apiobj, ai, cnx2, d, &nearest)) {
                    return;
                }
            }
        }
    }
    checks = numchecks;
    if (checks > ai->pathinfo.path->nnodes) {
        checks = ai->pathinfo.path->nnodes;
    }
    while (checks != 0) {
        node = &ai->pathinfo.path->nodes[ai->pathinfo.nextcheck];
        for (j = 0; j < node->ncnx; j++) {
            cnx2 = node->cnxs[j];
            if (AISysCharacterTestPathCnx(aisys, apiobj, ai, cnx2, -1, &nearest)) {
                return;
            }
        }
        ai->pathinfo.nextcheck = (ai->pathinfo.nextcheck + 1) % ai->pathinfo.path->nnodes;
        checks--;
    }
}

/* Give a character a movement instruction: head for p (with the given radius and goal
 * range), in mode; a group in formation follows its row instead. */
// FUNCTION: BIONICLE 0x4e26b0
void AIMoveInstruction(AIPACKET *ai, NUVEC *p, float r, AIPATHINFO *pathinfo, int mode, float goalrange) {
    AIGROUP *group;

    group = ai->group;
    if (group != NULL && group->in_formation) {
        switch (mode) {
        case 1:
            if (group->leader == ai->apiobj) {
                FormationMove(group, RowMoveTowards);
            }
            AIFormationFollow(ai);
            return;
        case 4:
            if (group->leader == ai->apiobj) {
                FormationMove(group, RowMoveWander);
            }
            AIFormationFollow(ai);
            return;
        case 5:
            mode = 1;
            break;
        }
    }
    if (p != NULL) {
        ai->dest_pos = *p;
    }
    if (pathinfo != NULL) {
        ai->dest_pathinfo = *pathinfo;
    }
    ai->dest_radius = r;
    ai->dest_goalrange = goalrange;
    ai->movemode = mode;
}

/* Put a character at its place in the formation's row. */
// FUNCTION: BIONICLE 0x4e27b0
void AIFormationFollow(AIPACKET *ai) {
    AIROW *row;
    NUVEC p;
    NUVEC offset;
    int mode;
    int half;

    if (ai->row >= ai->group->nrows) {
        return;
    }
    row = &ai->group->rows[ai->row];
    half = (ai->column + 1) / 2;
    if (ai->commander) {
        if (ai->group->nacross & 1) {
            offset.x = 0.0f;
        } else {
            offset.x = -(ai->group->xspacing * 0.5f);
        }
    } else {
        offset.x = (float)half * ai->group->xspacing;
        if (ai->column & 1) {
            offset.x = -offset.x;
        }
    }
    if (ai->group->reversed) {
        offset.x = -offset.x;
    }
    offset.y = 0.0f;
    offset.z = 0.0f;
    NuVecRotateY(&offset, &offset, row->roty);
    NuVecAdd(&p, &offset, &row->p);
    ai->ignore_speed = 1;
    mode = 5;
    if (ai->group != NULL && ai->group->in_formation) {
        mode = 1;
    }
    ai->dest_pos = p;
    ai->dest_pathinfo = row->pathinfo;
    ai->dest_radius = 0.0f;
    ai->dest_goalrange = 0.0f;
    ai->movemode = mode;
    ai->processor.action_pos.x = 0.0f;
    ai->processor.action_pos.y = 0.0f;
    ai->processor.action_pos.z = 100.0f;
    NuVecRotateY(&ai->processor.action_pos, &ai->processor.action_pos, row->roty);
    NuVecAdd(&ai->processor.action_pos, &ai->processor.action_pos, &row->p);
    ai->facepos = &ai->processor.action_pos;
}

/* Move away from the destination without the path network: aim goal_range beyond the
 * destination on the far side of the character, no further than ai_moveradius away. */
// FUNCTION: BIONICLE 0x4e2950
void AIRetreatFromDestination2(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    float dist;
    NUVEC dp;
    AIPATHINFO copy_pathinfo;
    NUVEC copy_pos;
    NUVEC copy_pathpos;

    dist = NuVecXZDist(&apiobj->pos, &ai->dest_pos, &dp);
    if (dist == 0.0f) {
        dp.x = ai->dest_goalrange;
        dp.y = 0.0f;
        dp.z = 0.0f;
    } else {
        NuVecScale(&dp, &dp, ai->dest_goalrange / dist);
    }
    NuVecAdd(&ai->goalp, &ai->dest_pos, &dp);
    ai->goalr = 0.0f;
    dist = NuVecXZDist(&ai->goalp, &apiobj->pos, &dp);
    if (dist > ai_moveradius) {
        NuVecScale(&dp, &dp, ai_moveradius / dist);
        NuVecAdd(&ai->goalp, &apiobj->pos, &dp);
    }
    copy_pathinfo = ai->pathinfo;
    copy_pos = apiobj->pos;
    copy_pathpos = ai->pathpos;
    apiobj->pos = ai->goalp;
    AISysGetCharacterPathPos(aisys, apiobj, ai, 0, 1);
    ai->goalp = ai->pathpos;
    ai->pathinfo = copy_pathinfo;
    apiobj->pos = copy_pos;
    ai->pathpos = copy_pathpos;
}

/* Move away from the destination: by the better retreat, or along the path network. */
// FUNCTION: BIONICLE 0x4e2b30
void AIRetreatFromDestination(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    float dist;
    NUVEC dp;

    if (new_retreat) {
        AIRetreatFromDestination2(aisys, ai, apiobj, ground);
        return;
    }
    if (ai->pathinfo.onpath) {
        dist = NuVecXZDist(&apiobj->pos, &ai->dest_pos, &dp);
        if (dist == 0.0f) {
            dp.x = ai->dest_goalrange;
            dp.y = 0.0f;
            dp.z = 0.0f;
        } else {
            NuVecScale(&dp, &dp, ai->dest_goalrange / dist);
        }
        NuVecAdd(&ai->goalp, &apiobj->pos, &dp);
        ai->goalr = 0.0f;
        return;
    }
    AIFollowPathAwayFromDestination(aisys, ai, apiobj, ground);
}

/* Work out where a character is going this frame, from its movement mode. */
// FUNCTION: BIONICLE 0x4e2c20
void AISysCharacterMovement(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground) {
    ai->can_teleport = 0;
    if (MidSpecialMoveFn != NULL && MidSpecialMoveFn(aisys, ai, apiobj)) {
        ai->mid_special_move = 1;
        ai->no_min_speed = 1;
        return;
    }
    if (ai->pathinfo.path != NULL && ai->pathinfo.cnx != NULL) {
        ai->goalp = apiobj->pos;
        ai->goalr = 0.0f;
        switch (ai->movemode) {
        case 1:
            AIMoveToDestination(aisys, ai, apiobj, ground);
            break;
        case 6:
            AIMoveToDestinationAvoidingCamera(aisys, ai, apiobj, ground);
            break;
        case 2:
            AIRetreatFromDestination(aisys, ai, apiobj, ground);
            break;
        case 3:
            AICircle(aisys, ai, apiobj, ground);
            break;
        case 4:
            AIWander(aisys, ai, apiobj, ground);
            break;
        case 7:
            AIMoveDirectlyToDestination(aisys, ai, apiobj, ground);
            break;
        }
        ai->movemode = 0;
        return;
    }
    ai->goalp = apiobj->pos;
    ai->goalr = 0.0f;
    if (ai->movemode == 1) {
        ai->goalp = ai->dest_pos;
        ai->goalr = ai->dest_radius;
    }
}

/* Make a message system with room for nmessages, out of the buffer. */
// FUNCTION: BIONICLE 0x4e2da0
AIMESSAGESYS *CreateAIMessageSys(VARIPTR *buff, VARIPTR *endbuff, int nmessages) {
    AIMESSAGESYS *sys;

    sys = AISysBufferAlloc(buff, endbuff, sizeof(AIMESSAGESYS));
    if (sys != NULL) {
        memset(sys, 0, sizeof(AIMESSAGESYS));
        sys->message_array = AISysBufferAlloc(buff, endbuff, nmessages * sizeof(AIMESSAGE));
        if (sys->message_array != NULL) {
            sys->nmessages = nmessages;
            ResetAIMessageSys(sys);
        }
    }
    return sys;
}

/* Set the value of the message called name (making it if need be). */
// FUNCTION: BIONICLE 0x4e2e30
AIMESSAGE *SetAIMessage(AIMESSAGESYS *sys, char *name, float val, AIMESSAGE *message) {
    AIMESSAGE *lmessage;

    lmessage = CheckAIMessage(sys, name, message);
    if (lmessage != NULL) {
        lmessage->val = val;
    }
    return lmessage;
}

/* The value of the message called name, 0 if there is none. */
// FUNCTION: BIONICLE 0x4e2e60
float GetAIMessage(AIMESSAGESYS *sys, char *name, AIMESSAGE *message) {
    AIMESSAGE *lmessage;

    lmessage = CheckAIMessage(sys, name, message);
    if (lmessage != NULL) {
        return lmessage->val;
    }
    return 0.0f;
}

/* Run a character's AI for a frame: find where it is on the path network, run its script
 * (unless it is player controlled), carry out the movement the script asked for, and
 * work out the position to move towards (movep). */
// FUNCTION: BIONICLE 0x4e2e90
void AISysProcessCharacter(AISYS *aisys, APIOBJECT *apiobj, AIPACKET *ai, int ground, float _FRAMETIME, int move_3d, int full_process) {
    // GLOBAL: BIONICLE 0x608808
    static int checkstep = 1;
    AISTATE *aistate;
    AIPATHNODE *node1;
    AIPATHNODE *node2;
    AICREATURE *aicreat;
    NUVEC *p;
    NUVEC dp;
    NUVEC vec;
    float dist;
    float range;
    float scale;
    float extra;
    int type;

    if (!ai->started_processing) {
        aistate = ai->processor.aistate;
        // STRING: BIONICLE 0x5dae08
        if (AIScriptSetStateByName(&ai->processor, "Initialise")) {
            AIScriptProcess(aisys, apiobj, ai, &ai->processor, 0.0f);
            AIScriptSetState(&ai->processor, aistate);
        }
        ai->started_processing = 1;
    }
    if (full_process) {
        if (!ai->dont_do_path_check && (!apiobj->stopped || !ai->pathinfo.onpath || apiobj->platform != -1)) {
            if (ai->pathinfo.path != NULL) {
                if (apiobj->full_path_search_off) {
                    AISysGetCharacterPathPos(aisys, apiobj, ai, 0, ground);
                } else {
                    AISysGetCharacterPathPos(aisys, apiobj, ai, checkstep, ground);
                }
            } else {
                ai->pathpos = apiobj->pos;
            }
            if (!ai->pathinfo.onpath) {
                ai->time_off_path = _FRAMETIME + ai->time_off_path;
            } else {
                ai->time_off_path = 0.0f;
            }
        } else {
            if (ai->pathinfo.path != NULL && ai->pathinfo.cnx != NULL) {
                node1 = &ai->pathinfo.path->nodes[ai->pathinfo.cnx->ix[0]];
                node2 = &ai->pathinfo.path->nodes[ai->pathinfo.cnx->ix[1]];
                if (node1->on_platform && !(ai->pathinfo.path->updatedpos[ai->pathinfo.cnx->ix[0] / 8] & (1 << (ai->pathinfo.cnx->ix[0] % 8)))) {
                    AIPathNodeUpdatePos(aisys, ai->pathinfo.path, node1);
                }
                if (node2->on_platform && !(ai->pathinfo.path->updatedpos[ai->pathinfo.cnx->ix[1] / 8] & (1 << (ai->pathinfo.cnx->ix[1] % 8)))) {
                    AIPathNodeUpdatePos(aisys, ai->pathinfo.path, node2);
                }
            }
            if (ai->insidenodeix != -1 && ai->pathinfo.path != NULL) {
                ai->pathinfo.path->current_occupied[ai->insidenodeix / 8] |= 1 << (ai->insidenodeix % 8);
            }
            ai->time_off_path = 0.0f;
        }
        ai->facepos = NULL;
        ai->ignore_speed = 0;
        ai->circling = 0;
        ai->no_min_speed = 0;
        ai->dont_do_path_check = 0;
        if (apiobj->player_control && !apiobj->ai_override_control) {
            ai->jumpmode = 0;
            ai->jumptonode = NULL;
            ai->goalp = apiobj->pos;
            ai->special_route_cannot_reach_destination = 0;
            ai->stuck_not_got_capability = 0;
            ai->stuck_path_cnx_blocked = 0;
            ai->stuck_dont_jump_now = 0;
            ai->pre_special_move = 0;
            ai->mid_special_move = 0;
            ai->going_to_special_move_cnx = 0;
            goto movep;
        }
        if (AIRespawnOnPathFn != NULL && AIRespawnOnPathFn(apiobj)) {
            return;
        }
        NuSpecialClear(&apiobj->ignore_platforms_antinodes);
        apiobj->interacting_with_antinode = 0;
        if (aisys != NULL && ai->processor.aiscript != NULL) {
            AIScriptProcess(aisys, apiobj, ai, &ai->processor, _FRAMETIME);
        }
        ai->stuck_cnx_flags = 0;
        ai->special_route_cannot_reach_destination = 0;
        ai->stuck_not_got_capability = 0;
        ai->stuck_path_cnx_blocked = 0;
        ai->stuck_dont_jump_now = 0;
        ai->pre_special_move = 0;
        ai->mid_special_move = 0;
        ai->going_to_special_move_cnx = 0;
        if (ai->move_range_returning) {
            switch (ai->move_range_type) {
            case 1:
                if (ai->creatdataix != 255) {
                    aicreat = &aisys->creatures[ai->creatdataix];
                    AIMoveInstruction(ai, &aicreat->pos, 0.0f, &aicreat->pathinfo, 1, 0.0f);
                }
                break;
            case 2:
                if (ai->locator != NULL) {
                    AIMoveInstruction(ai, &ai->locator->pos, 0.0f, &ai->locator->pathinfo, 1, 0.0f);
                }
                break;
            default:
                ai->move_range_returning = 0;
                break;
            }
        }
        AISysCharacterMovement(aisys, ai, apiobj, ground);
        type = ai->move_range_type;
        if (type != 0 && ai->jumptonode == NULL && ai->move_range > 0.0f && (apiobj->flags & 0x400)) {
            switch (type) {
            case 1:
                if (ai->creatdataix == 255) {
                    goto movep;
                }
                p = &aisys->creatures[ai->creatdataix].pos;
                break;
            case 2:
                if (ai->locator == NULL) {
                    goto movep;
                }
                p = &ai->locator->pos;
                break;
            default:
                goto movep;
            }
            if (p != NULL) {
                dist = NuVecXZDistSqr(p, &apiobj->pos, &dp);
                if (ai->move_range_returning) {
                    if (dist < ai->move_range * ai->move_range) {
                        ai->move_range_returning = 0;
                    }
                } else if (ai->move_range * ai->move_range < dist) {
                    range = ai->move_range + 0.5f;
                    if (range * range < dist) {
                        ai->move_range_returning = 1;
                    } else {
                        vec.x = ai->goalp.x - apiobj->pos.x;
                        vec.y = 0.0f;
                        vec.z = ai->goalp.z - apiobj->pos.z;
                        if (NuVecDot(&vec, &dp) < 0.0f) {
                            ai->goalp = apiobj->pos;
                            ai->goalr = 0.0f;
                        }
                    }
                }
            }
        }
    }
movep:
    if (ai->goalr == 0.0f) {
        extra = 0.0f;
    } else {
        extra = ai->mover;
    }
    if (move_3d) {
        dist = NuVecDist(&ai->goalp, &apiobj->pos, &dp);
        if (extra + (ai->goalr + ai->mover) < dist) {
            scale = ai->mover;
            if (scale == 0.0f || dist == 0.0f) {
                dist = 0.0f;
            } else {
                dist = scale / dist;
            }
            NuVecScale(&dp, &dp, dist);
            NuVecAdd(&ai->movep, &apiobj->pos, &dp);
            return;
        }
        extra = extra + ai->goalr;
        if (extra == 0.0f || dist == 0.0f) {
            dist = 0.0f;
        } else {
            dist = extra / dist;
        }
        NuVecScale(&dp, &dp, dist);
        NuVecSub(&ai->movep, &ai->goalp, &dp);
    } else {
        dist = NuVecXZDist(&ai->goalp, &apiobj->pos, &dp);
        if (extra + (ai->goalr + ai->mover) < dist) {
            scale = ai->mover;
            if (scale == 0.0f || dist == 0.0f) {
                dist = 0.0f;
            } else {
                dist = scale / dist;
            }
            NuVecScale(&dp, &dp, dist);
            NuVecAdd(&ai->movep, &apiobj->pos, &dp);
            return;
        }
        extra = extra + ai->goalr;
        if (extra == 0.0f || dist == 0.0f) {
            dist = 0.0f;
        } else {
            dist = extra / dist;
        }
        NuVecScale(&dp, &dp, dist);
        NuVecSub(&ai->movep, &ai->goalp, &dp);
    }
}
