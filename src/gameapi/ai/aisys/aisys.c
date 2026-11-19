#include "aisys.h"
#include "nustring.h"
#include "nuspecial.h"
#include "edtools/edfile.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nuvu0.h"
#include "nufloat.h"
#include <stdlib.h>
#include <float.h>
#include <string.h>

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

// GLOBAL: BIONICLE 0x6c6f2c
AIACTIONPARSESPEED *AIActionParseSpeedFn;

// GLOBAL: BIONICLE 0x6c6f30
AIRESPAWNONPATH *AIRespawnOnPathFn;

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
    float fval;
    int j;
    int k;
    int len;
    int nusers;
    char specialname[255];
    AIPATHCNX *cnx;
    AIROUTE *sroute;
    float r;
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
                        fval = EdFileReadFloat();
                        cnx->xzdist = fval;
                        if (fval == 0.0f) {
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
                        r = EdFileReadFloat();
                        pathnode->r = r;
                        pathnode->r2 = r * r;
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
                locator->roty = NuAngAdd((int)(NuAtan2(nrm.x, nrm.z) * 10430.378f), locator->pathroty);
            }
        }
        group = aisys->groups;
        for (i = 0; i < 16; i++, group++) {
            if (group->used) {
                if (aisys->groups[i].alive) {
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
                        NuVecScale(&dp, &dp, SlowButSafeDiv(f, dist));
                        NuVecSub(&apiobj2->ai->movep, &apiobj2->ai->movep, &dp);
                        apiobj2->priority_pushed_by = apiobj->push_priority;
                    }
                } else if (dontpush2) {
                    if (apiobj2->push_priority > apiobj->priority_pushed_by) {
                        NuVecScale(&dp, &dp, SlowButSafeDiv(f, dist));
                        NuVecAdd(&apiobj->ai->movep, &apiobj->ai->movep, &dp);
                        apiobj->priority_pushed_by = apiobj2->push_priority;
                    }
                } else {
                    NuVecScale(&dp, &dp, SlowButSafeDiv(f, dist));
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
    AIPATHCNX *cnx;
    AIPATHCNX *prev_cnx = NULL;
    int cnxix;
    int nodeix;
    int i;
    AIPATHNODE *node;
    AIPATHNODE *fromnode;
    AIPATHNODE *tonode;
    AIROUTE *sroute = NULL;
    float *pdist = NULL;
    float dist = 0.0f;
    float d1;
    float d2;
    float best;
    float total;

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
    nodeix = fromnode - path->nodes;
    if (sroute_ix != 255) {
        sroute = &path->specialroutes[sroute_ix];
        if (!(fromnode->routes & (1LL << sroute_ix))) {
            return FLT_MAX;
        }
    }
    node = fromnode;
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
                    if (sroute->exitnodes[i] == toix) {
                        d2 = 0.0f;
                    } else {
                        d2 = AIPathNodeDistanceToPathNode(path, sroute->exitnodes[i], toix, 255, 1LL << sroute_ix);
                    }
                    if (d1 != FLT_MAX && d2 != FLT_MAX) {
                        total = d1 + d2;
                    } else {
                        total = FLT_MAX;
                    }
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
            if (sroute->remap_full2reduced[nodeix] >= sroute->nnodes || sroute->remap_full2reduced[toix] >= sroute->nnodes) {
                if (pdist != NULL) {
                    *pdist = FLT_MAX;
                }
                return FLT_MAX;
            }
            cnxix = sroute->routes[sroute->remap_full2reduced[nodeix]][sroute->remap_full2reduced[toix]];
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
        if (cnx == prev_cnx) {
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
