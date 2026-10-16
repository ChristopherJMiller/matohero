#include "nuobject.h"
#include "nucamera.h"
#include "nufloat.h"
#include "nurndr.h"
#include "nutrig.h"

/* The PC version of gamelib/ps2/nuobject.c: fading scenery objects. */

/* Called with each drawn group's first position when its material is unlit. */
// GLOBAL: BIONICLE 0x34b72c8
static nufadeobjsetlights_fn *NuFadeObjSetLightsFn;

/* The size of the FadeInfo pool (PS2 name; it was first written for nuwind.c). */
// GLOBAL: BIONICLE 0x34b72cc
static int maxwindmats;

/* The size of the group table (PS2 name; static there). */
// GLOBAL: BIONICLE 0x34b72d0
static int maxgroups;

// GLOBAL: BIONICLE 0x34b72d4
FadeInfo *NuFadeData;

// GLOBAL: BIONICLE 0x34b72d8
NuFadeObjGType *NuFadeObjGroup;

// GLOBAL: BIONICLE 0x34b72dc
NuFadeObjGType *NuFadeObjCurGrp;

// GLOBAL: BIONICLE 0x61717c
int NuFade_Enabled = 1;

// GLOBAL: BIONICLE 0x3607aa4
int NuFadeObjWave;

// GLOBAL: BIONICLE 0x3607aa8
int NuFadeObjDataIndex;

// GLOBAL: BIONICLE 0x3607aac
int NuFadeObjDir;

// GLOBAL: BIONICLE 0x3607ab0
int NuFadeObjDir2;

/* Empty in the PC build. */
static void NuError(char *msg) {
}

/* Resets the wave and direction counters and frees every group, deleting its platforms
 * from the terrain it was added to. */
// FUNCTION: BIONICLE 0x5631f0
void NuFadeObjInit(void) {
    FadeInfo *data;
    void *curter;
    int i;
    int lp;

    NuFadeObjDir = 0;
    NuFadeObjDir2 = 0;
    NuFadeObjWave = 0;
    NuFadeObjDataIndex = 0;
    curter = TerrainGetCur();
    for (i = 0; i < maxgroups; i++) {
        if (NuFadeObjGroup[i].allocated) {
            TerrainSetCur(NuFadeObjGroup[i].curter);
            data = NuFadeObjGroup[i].data;
            for (lp = 0; lp < NuFadeObjGroup[i].objcount; lp++, data++) {
                if (data->plat != -1) {
                    DeletePlatinst(data->plat);
                }
            }
            NuFadeObjGroup[i].allocated = 0;
        }
    }
    TerrainSetCur(curter);
}

/* Returns the first free group, marked allocated, or NULL. */
// FUNCTION: BIONICLE 0x5632b0
NuFadeObjGType *NuFadeObjAllocateGrp(void) {
    int lp;

    for (lp = 0; lp < maxgroups; lp++) {
        if (NuFadeObjGroup[lp].allocated == 0) {
            NuFadeObjGroup[lp].allocated = 1;
            return &NuFadeObjGroup[lp];
        }
    }
    return NULL;
}

/* The terrain's angles under pos: x and z from the ground normal, y the ground height
 * NewShadow finds. */
// FUNCTION: BIONICLE 0x5632f0
NUVEC NuFadeObjGetAngleTerrainValues(NUVEC *pos) {
    NUVEC result;

    result.y = NewShadow(pos, 0.0f, 5.0f, 0);
    result.x = (float)NuAtan2D(ShadNorm.z, ShadNorm.y);
    result.z = (float)-NuAtan2D(ShadNorm.x, NuFsqrt(ShadNorm.z * ShadNorm.z + ShadNorm.y * ShadNorm.y));
    return result;
}

/* count entries from the FadeInfo pool, or NULL when it's full (inline on PC). */
static __inline FadeInfo *NuFadeObjAllocData(int count) {
    if (NuFadeObjDataIndex + count < maxwindmats) {
        NuFadeObjDataIndex += count;
        return &NuFadeData[NuFadeObjDataIndex - count];
    }
    return NULL;
}

/* Frees a group (inline on PC). */
static __inline void NuFadeObjFreeGrp(NuFadeObjGType *grp) {
    grp->allocated = 0;
}

/* Makes a group of count copies of the special's object at mtxin's matrices, fading
 * out from nearfade to farfade; its bounds come from the positions (heights over
 * 2000000 are ignored for the top). Returns NULL when out of groups or pool space. */
// FUNCTION: BIONICLE 0x563390
NuFadeObjGType *NuFadeObjCreateMtx(NUHSPECIAL *special, NUMTX *mtxin, short count, float nearfade, float farfade, int collide) {
    NuFadeObjGType *grp;
    NUMTX *mtx;
    FadeInfo *data;
    int lp;
    float minx;
    float maxx;
    float miny;
    float maxy;
    float minz;
    float maxz;

    grp = NuFadeObjAllocateGrp();
    mtx = mtxin;
    data = NuFadeObjAllocData(count);
    if (grp != NULL && mtx != NULL && data != NULL) {
        grp->mtx = mtx;
        grp->data = data;
        grp->ginstance = special->scene->gobjs[special->special->instance->objid];
        grp->terinst = NuBridgeLookupInstanceIndex(special->special->instance, special->scene);
        grp->curter = TerrainGetCur();
        grp->collide = collide;
        grp->fadenear = nearfade;
        grp->fadefar = farfade;
        grp->fadefarrad2 = farfade * farfade;
        grp->fadedist = farfade - nearfade;
        grp->objcount = count;
        minx = miny = minz = 10000000.0f;
        maxx = maxy = maxz = -10000000.0f;
        for (lp = 0; lp < count; lp++, mtx++, data++) {
            data->plat = -1;
            if (mtx->_30 < minx) {
                minx = mtx->_30;
            }
            if (mtx->_31 < miny) {
                miny = mtx->_31;
            }
            if (mtx->_32 < minz) {
                minz = mtx->_32;
            }
            if (mtx->_30 > maxx) {
                maxx = mtx->_30;
            }
            if (mtx->_31 > maxy && mtx->_31 < 2000000.0f) {
                maxy = mtx->_31;
            }
            if (mtx->_32 > maxz) {
                maxz = mtx->_32;
            }
        }
        grp->center.x = (maxx + minx) * 0.5f;
        grp->center.y = (maxy + miny) * 0.5f;
        grp->center.z = (maxz + minz) * 0.5f;
        grp->radius = ((maxx - minx) * 0.5f) * ((maxx - minx) * 0.5f) +
                      ((maxy - miny) * 0.5f) * ((maxy - miny) * 0.5f) +
                      ((maxz - minz) * 0.5f) * ((maxz - minz) * 0.5f) + 1.0f;
        grp->fadefarrad2 += grp->radius;
        return grp;
    }
    NuFadeObjFreeGrp(grp);
    return NULL;
}

/* Advances the sway counters and, for each group near the camera that collides, adds a
 * terrain platform for every object within 2 units of one of the 8 positions and
 * removes the rest. */
// FUNCTION: BIONICLE 0x563830
void NuFadeObjUpdateArray(NUVEC **pos) {
    void *curter;
    int lp;
    int i;
    int j;
    int collider;
    NUMTX *mtx;
    FadeInfo *data;
    NuFadeObjGType *grp;

    NuFadeObjWave += 0x1f5;
    NuFadeObjDir += 0x85;
    NuFadeObjDir2 += 0x179;
    grp = NuFadeObjGroup;
    if (!NuFade_Enabled) {
        return;
    }
    curter = TerrainGetCur();
    for (i = 0; i < maxgroups; i++, grp++) {
        if (grp->allocated) {
            if ((grp->center.x - global_camera.mtx._30) * (grp->center.x - global_camera.mtx._30) +
                (grp->center.y - global_camera.mtx._31) * (grp->center.y - global_camera.mtx._31) +
                (grp->center.z - global_camera.mtx._32) * (grp->center.z - global_camera.mtx._32) < grp->fadefarrad2) {
                grp->inrange = 1;
                if (grp->collide) {
                    TerrainSetCur(grp->curter);
                    mtx = grp->mtx;
                    data = grp->data;
                    for (lp = 0; lp < grp->objcount; lp++, mtx++, data++) {
                        collider = 0;
                        for (j = 0; j < 8; j++) {
                            if (pos[j] != NULL &&
                                (mtx->_30 - pos[j]->x) * (mtx->_30 - pos[j]->x) +
                                ((mtx->_31 - pos[j]->y) * (mtx->_31 - pos[j]->y) +
                                (mtx->_32 - pos[j]->z) * (mtx->_32 - pos[j]->z)) < 4.0f) {
                                collider = 1;
                                break;
                            }
                        }
                        if (collider) {
                            if (data->plat == -1) {
                                data->plat = NewPlatInst(mtx, grp->terinst);
                                PlatInstRotate(data->plat, 1);
                            }
                        } else if (data->plat != -1) {
                            DeletePlatinst(data->plat);
                            data->plat = -1;
                        }
                    }
                }
            } else {
                grp->inrange = 0;
            }
        }
    }
    TerrainSetCur(curter);
}

/* NuFadeObjUpdateArray with one position. */
// FUNCTION: BIONICLE 0x563a00
void NuFadeObjUpdate(NUVEC *pos) {
    NUVEC *tpos[8];
    int i;

    for (i = 1; i < 8; i++) {
        tpos[i] = NULL;
    }
    tpos[0] = pos;
    NuFadeObjUpdateArray(tpos);
}

/* Draws each group in range as one burst, the objects nearer than fadefar; those past
 * fadenear get a tiny _23, which the renderer takes as "fading". The PC's burst
 * callback for lit materials is empty, so it was folded (folded.h). */
// FUNCTION: BIONICLE 0x563a40
void NuFadeObjDraw(void) {
    int lp;
    int i;
    NUMTX *mtx;
    NuFadeObjGType *grp;
    float d2;
    float n2;
    float f2;
    nurndrburst_fn *cbfn;

    if (!NuFade_Enabled) {
        return;
    }
    grp = NuFadeObjGroup;
    for (lp = 0; lp < maxgroups; lp++, grp++) {
        if (grp->allocated && grp->inrange) {
            NuFadeObjCurGrp = grp;
            grp->onscreen = 0;
            n2 = grp->fadenear * grp->fadenear;
            f2 = grp->fadefar * grp->fadefar;
            mtx = grp->mtx;
            if (!grp->ginstance->geom->mtl->attrib.lighting) {
                if (NuFadeObjSetLightsFn != NULL) {
                    NuFadeObjSetLightsFn((NUVEC *)&mtx->_30);
                }
                cbfn = NULL;
            } else {
                cbfn = (nurndrburst_fn *)NuEmptyFolded;
            }
            if (NuRndrBurstObjBegin(grp->ginstance, cbfn)) {
                for (i = 0; i < grp->objcount; i++, mtx++) {
                    d2 = (mtx->_30 - global_camera.mtx._30) * (mtx->_30 - global_camera.mtx._30) +
                         (mtx->_31 - global_camera.mtx._31) * (mtx->_31 - global_camera.mtx._31) +
                         (mtx->_32 - global_camera.mtx._32) * (mtx->_32 - global_camera.mtx._32);
                    if (d2 < f2) {
                        if (d2 < n2) {
                            mtx->_23 = 0.0f;
                        } else {
                            mtx->_23 = 1e-11f;
                        }
                        if (NuRndrBurstObjAdd(mtx)) {
                            grp->onscreen = 1;
                        }
                    }
                }
                NuRndrBurstObjEnd();
            }
        }
    }
}

/* Takes the group table and the FadeInfo pool from buffer. */
// FUNCTION: BIONICLE 0x563b90
void NuFadeObjSetup(VARIPTR *buffer, VARIPTR buffer_end, int mats, int groups) {
    maxwindmats = mats;
    maxgroups = groups;
    buffer->intaddr = (buffer->intaddr + 15) & ~15;
    NuFadeObjGroup = buffer->voidptr;
    buffer->intaddr = (buffer->intaddr + groups * sizeof(NuFadeObjGType) + 15) & ~15;
    NuFadeData = buffer->voidptr;
    buffer->intaddr += mats * sizeof(FadeInfo);
    if (buffer->intaddr > buffer_end.intaddr) {
        NuError("NuWindSetup - Buffer is too small by %d bytes");
    }
}
