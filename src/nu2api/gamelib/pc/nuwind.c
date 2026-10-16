#include "nuwind.h"
#include "nucamera.h"
#include "nufloat.h"
#include "nurndr.h"

/* The PC version of gamelib/ps2/nuwind.c. */

extern float nurndr_alpha;

/* The PS2 sizes a pool by this; the PC only stores it (PS2 name; static there). */
// GLOBAL: BIONICLE 0x34b72e0
static int maxwindmats;

// GLOBAL: BIONICLE 0x34b72e4
static int maxgroups;

// GLOBAL: BIONICLE 0x34b72e8
NuWindGType *NuWindGroup;

// GLOBAL: BIONICLE 0x34b72ec
NuWindGType *NuWindCurGrp;

// GLOBAL: BIONICLE 0x3607a98
int NuWindWave;

// GLOBAL: BIONICLE 0x3607a9c
int NuWindDir2;

// GLOBAL: BIONICLE 0x3607aa0
int NuWindDir;

/* Empty in the PC build. */
static void NuError(char *msg) {
}

/* Resets the sway counters and frees every group. */
// FUNCTION: BIONICLE 0x563be0
void NuWindInit(void) {
    int lp;

    NuWindDir = 0;
    NuWindDir2 = 0;
    NuWindWave = 0;
    for (lp = 0; lp < maxgroups; lp++) {
        NuWindGroup[lp].allocated = 0;
    }
}

/* Returns the first free group, marked allocated, or NULL. */
// FUNCTION: BIONICLE 0x563c20
NuWindGType *NuWindAllocateGrp(void) {
    int lp;

    for (lp = 0; lp < maxgroups; lp++) {
        if (NuWindGroup[lp].allocated == 0) {
            NuWindGroup[lp].allocated = 1;
            return &NuWindGroup[lp];
        }
    }
    return NULL;
}

/* Makes a group of count copies of the special's object at mtxin's matrices, swaying
 * by wind and bending over height, fading out from nearfade to farfade. Its bounds
 * come from the positions (heights over 2000000 are ignored for the top). */
// FUNCTION: BIONICLE 0x563c60
NuWindGType *NuWindCreateMtx(NUHSPECIAL *special, NUMTX *mtxin, short count, float wind, float height, int collide, float nearfade, float farfade) {
    NuWindGType *grp;
    NUMTX *mtx;
    int lp;
    float minx;
    float maxx;
    float miny;
    float maxy;
    float minz;
    float maxz;

    grp = NuWindAllocateGrp();
    mtx = mtxin;
    if (grp != NULL) {
        if (mtx != NULL) {
            grp->mtx = mtx;
            grp->ginstance = special->scene->gobjs[special->special->instance->objid];
            grp->objcount = count;
            grp->wind = wind;
            grp->height = height;
            grp->collide = collide;
            grp->fadefarrad2 = farfade * farfade;
            grp->fadedist = farfade - nearfade;
            grp->give = 0.2f;
            grp->movespeed = 0.025f;
            grp->movespeed2 = 0.025f * 0.025f;
            grp->fadenear = nearfade;
            grp->fadefar = farfade;
            minx = miny = minz = 10000000.0f;
            maxx = maxy = maxz = -10000000.0f;
            for (lp = 0; lp < count; lp++, mtx++) {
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
                          ((maxz - minz) * 0.5f) * ((maxz - minz) * 0.5f) + 1.5f;
            grp->fadefarrad2 = grp->radius + farfade * farfade;
            grp->radiusroot = NuFsqrt(grp->radius);
            return grp;
        }
        grp->allocated = 0;
    }
    return NULL;
}

/* NuWindUpdateArray with one position. */
// FUNCTION: BIONICLE 0x5649e0
void NuWindUpdate(NUVEC *pos) {
    NUVEC *tpos[8];
    int i;

    for (i = 1; i < 8; i++) {
        tpos[i] = NULL;
    }
    tpos[0] = pos;
    NuWindUpdateArray(tpos);
}

/* Burst callback: full alpha up close (_23 is 0), else fading with the distance past
 * fadenear. */
// FUNCTION: BIONICLE 0x564a20
void NuWindCallBack(RNDRSTREAM *rs, NUMTX *mtx, int outcode) {
    float result;

    if (mtx->_23 == 0.0f) {
        nurndr_alpha = 1.0f;
        return;
    }
    result = NuFsqrt((mtx->_30 - global_camera.mtx._30) * (mtx->_30 - global_camera.mtx._30) +
                     (mtx->_31 - global_camera.mtx._31) * (mtx->_31 - global_camera.mtx._31) +
                     (mtx->_32 - global_camera.mtx._32) * (mtx->_32 - global_camera.mtx._32));
    nurndr_alpha = (NuWindCurGrp->fadefar - result) / NuWindCurGrp->fadedist;
}

/* Draws each group in range as one burst. While an object is drawn its _33 is 1 and
 * its _23 flags fading (see NuWindCallBack); both are put back afterwards. */
// FUNCTION: BIONICLE 0x564aa0
void NuWindDraw(void) {
    int lp;
    int i;
    float t2;
    float t3;
    NUMTX *mtx;
    NuWindGType *grp;
    float d2;
    float n2;
    float f2;
    float oldalpha;

    oldalpha = nurndr_alpha;
    nurndr_alpha = 1.0f;
    grp = NuWindGroup;
    for (lp = 0; lp < maxgroups; lp++, grp++) {
        if (grp->allocated && grp->inrange) {
            NuWindCurGrp = grp;
            n2 = grp->fadenear * grp->fadenear;
            mtx = grp->mtx;
            grp->onscreen = 0;
            f2 = grp->fadefar * grp->fadefar;
            if (NuRndrBurstObjBegin(grp->ginstance, NuWindCallBack)) {
                for (i = 0; i < grp->objcount; i++, mtx++) {
                    t3 = mtx->_23;
                    t2 = mtx->_33;
                    mtx->_33 = 1.0f;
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
                    mtx->_23 = t3;
                    mtx->_33 = t2;
                }
                NuRndrBurstObjEnd();
            }
        }
    }
    nurndr_alpha = oldalpha;
}

/* Takes the group table from buffer. */
// FUNCTION: BIONICLE 0x564c10
void NuWindSetup(VARIPTR *buffer, VARIPTR buffer_end, int mats, int groups) {
    maxwindmats = mats;
    maxgroups = groups;
    buffer->intaddr = (buffer->intaddr + 15) & ~15;
    NuWindGroup = buffer->voidptr;
    buffer->intaddr += groups * sizeof(NuWindGType);
    if (buffer->intaddr > buffer_end.intaddr) {
        NuError("NuWindSetup - Buffer is too small by %d bytes");
    }
}
