#include "nucamera.h"
#include "nurndr.h"
#include "numem.h"
#include "numtl.h"
#include "nuspecial.h"
#include "nuvport.h"

#include <string.h>

/* The PC renderer front end (PS2: nu3d/ps2/nurndr.c), which drives Direct3D through the
 * PC layer's wrappers. Names and locals from the PS2 prototype. PC moved NuCameraSet here
 * from nucamera_gen.c, to hand the view and projection to Direct3D. */

// GLOBAL: BIONICLE 0x337a2f4
NUVEC curlight;

// GLOBAL: BIONICLE 0x337a300
unsigned int curlightcol;

// GLOBAL: BIONICLE 0x3492e54
float curlightfade;

// GLOBAL: BIONICLE 0x3492e58
float curlightfadefar;

// GLOBAL: BIONICLE 0x337a39c
int nurndr_shadowson;

/* Alpha for the next draw, or -1 for the material's own (name ours). */
// GLOBAL: BIONICLE 0x617118
float nurndr_alpha = -1.0f;

/* Renderer state the PC front end keeps (names ours unless the PS2 has them). */

// GLOBAL: BIONICLE 0x2bb9718
int nurndr_unk_2bb9718[256];

// GLOBAL: BIONICLE 0x616a30
int nurndr_unk_616a30 = 0x1800;

// GLOBAL: BIONICLE 0x616a34
int nurndr_unk_616a34 = 0x4000;

// GLOBAL: BIONICLE 0x616a38
int nurndr_unk_616a38 = 0x2000;

/* Count down from the pool size; both pools are carved from the top. */
// GLOBAL: BIONICLE 0x616a3c
int nurndr_dwa_free = 0xef00;

// GLOBAL: BIONICLE 0x616a40
int nurndr_dwaptr_free = 0x800;

// GLOBAL: BIONICLE 0x616a44
int nurndr_unk_616a44 = 1;

// GLOBAL: BIONICLE 0x616a78
int nurndr_unk_616a78 = 0x2000;

// GLOBAL: BIONICLE 0x616ad4
int nurndr_vtxmax = 0x4b0;

// GLOBAL: BIONICLE 0x337a29c
int nurndr_unk_337a29c;

// GLOBAL: BIONICLE 0x337a2a0
int nurndr_unk_337a2a0;

// GLOBAL: BIONICLE 0x337a2dc
int nurndr_unk_337a2dc;

/* 32 records of 0x28 bytes, whose first short NuRndrInitPC clears. */
typedef struct nurndr_rec_s {
    short first;
    char rest[0x26];
} NURNDR_REC;

// GLOBAL: BIONICLE 0x3606ce0
NURNDR_REC nurndr_unk_3606ce0[32];

// GLOBAL: BIONICLE 0x36071e0
NUMTX nurndr_unk_36071e0;

// GLOBAL: BIONICLE 0x3607220
NUMTX nurndr_unk_3607220;

// GLOBAL: BIONICLE 0x337a294
int nurndr_unk_337a294;

// GLOBAL: BIONICLE 0x337a31c
void *nurndr_streams;

// GLOBAL: BIONICLE 0x337a320
int nurndr_nstreams;

// GLOBAL: BIONICLE 0x337a2e8
int nurndr_fogblack;

// GLOBAL: BIONICLE 0x2cb9fd4
unsigned int nurndr_fogcolour;

// GLOBAL: BIONICLE 0x337a2e4
int nurndr_fogon;

// GLOBAL: BIONICLE 0x348f760
int nurndr_inscene;

// GLOBAL: BIONICLE 0x337a2c4
int nurndr_unk_337a2c4;

// GLOBAL: BIONICLE 0x337a070
int nurndr_rendertarget;

// GLOBAL: BIONICLE 0x337a390
void *nurndr_vb;

// GLOBAL: BIONICLE 0x337a394
int nurndr_vtxcount;

// GLOBAL: BIONICLE 0x9e3058
char nurndr_vtxbuf[0x2000];

/* The pool is 0xef00 elements of 0x208 bytes (31 MB). Only the first is declared: reccmp
 * takes any large immediate that falls inside a declared array for an offset into it
 * (0x7f7f7f in NuRndrShadowDirCol), and no section placement avoids that. */
// GLOBAL: BIONICLE 0xd61f18
char nurndr_dwa_pool[0x208];

// GLOBAL: BIONICLE 0x97ee48
DEFORMERWEIGHTSARRAY *nurndr_dwaptr_pool[0x800];

// GLOBAL: BIONICLE 0x337a388
NUGOBJ *nurndr_burst_gobj;

// GLOBAL: BIONICLE 0x337a38c
nurndrburst_fn *nurndr_burst_fn;

// GLOBAL: BIONICLE 0x2cb9fd0
NUMTX *nurndr_burst_mtx;

// GLOBAL: BIONICLE 0x9e0e50
NUMTX *nurndr_burst_mtx_base;

// GLOBAL: BIONICLE 0x97ee44
float *nurndr_burst_alpha;

// GLOBAL: BIONICLE 0x980e48
float *nurndr_burst_alpha_base;

// GLOBAL: BIONICLE 0x97ee40
int nurndr_burst_count;

// GLOBAL: BIONICLE 0x9e1058
NUMTX nurndr_burst_mtxs[128];

// GLOBAL: BIONICLE 0x337a078
float nurndr_burst_alphas[128];

// GLOBAL: BIONICLE 0x9e0e58
int nurndr_burst_clips[128];

// GLOBAL: BIONICLE 0x616ac4
int nurndr_burst_max = 128;

// GLOBAL: BIONICLE 0x337a290
int *nurndr_burst_clip;


/* Resets the renderer's per-frame pools (name ours). */
// FUNCTION: BIONICLE 0x53aab0
void NuRndrInitDefaults(void) {
    memset(nurndr_unk_2bb9718, 0, sizeof(nurndr_unk_2bb9718));
    nurndr_unk_616a30 = 0x1800;
    nurndr_unk_616a34 = 0x4000;
    nurndr_unk_616a38 = 0x2000;
    nurndr_unk_616a44 = 1;
    nurndr_unk_337a294 = 0;
    nurndr_dwa_free = 0xef00;
    nurndr_dwaptr_free = 0x800;
    nurndr_unk_616a78 = 0x2000;
}

/* Allocates the render streams (name ours). */
// FUNCTION: BIONICLE 0x53ab10
void NuRndrInitBuffers(void) {
    // STRING: BIONICLE 0x5e00dc
    nurndr_streams = NuMemAllocFn(0xed4e0, ".\\pc\\nurndr.c", 672);
    nurndr_nstreams = 0;
}

/* Eight stream slots, each a 0x144-byte record in the pool above: a count, then up to
 * nine (slot, value) pairs. A slot's tag says which draw it belongs to (names ours). */
typedef struct nurndr_streamrec_s {
    int count;
    char pad[0x20];
    struct {
        int slot;
        int value;
    } ent[10];
    char pad2[0x144 - 0x24 - 0x50];
} NURNDR_STREAMREC;

// GLOBAL: BIONICLE 0x337a324
int nurndr_slot_tags[8];

// GLOBAL: BIONICLE 0x337a344
NURNDR_STREAMREC *nurndr_slot_recs[8];

// FUNCTION: BIONICLE 0x53ab40
void NuRndrStreamSlotNew(int slot) {
    NURNDR_STREAMREC *rec = (NURNDR_STREAMREC *)((char *)nurndr_streams + nurndr_nstreams * 0x144);

    nurndr_nstreams++;
    if (slot < 8) {
        nurndr_slot_recs[slot] = rec;
        rec->count = 0;
        nurndr_slot_tags[slot] = 0;
    }
}

// FUNCTION: BIONICLE 0x53ab80
NURNDR_STREAMREC *NuRndrStreamSlotFind(int tag, int slot, int value) {
    NURNDR_STREAMREC *rec;
    int n;

    if (!PCGetGpuRecord()) {
        return NULL;
    }
    if (slot >= 8) {
        return NULL;
    }
    rec = nurndr_slot_recs[slot];
    if (rec == NULL) {
        return NULL;
    }
    if (tag == nurndr_slot_tags[slot]) {
        n = rec->count;
        if (n == 0 || n >= 10) {
            nurndr_slot_recs[slot] = NULL;
        } else if (rec->ent[n].slot == slot) {
            return rec->ent[n].value != value ? NULL : rec;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x53ac50
__inline void NuRndrShadowDirCol(NUVEC *lightdir, unsigned int col, float fadedist, float fadefar) {
    curlight = *lightdir;
    curlightcol = ((col >> 1) & 0x7f7f7f) + ((col >> 24) << 25);
    curlightfade = fadedist;
    curlightfadefar = fadefar;
}

// FUNCTION: BIONICLE 0x53aca0
int NuRndrBeginScene(int hRT) {
    nurndr_inscene = 1;
    nurndr_unk_337a2c4 = 0;
    return PCBeginScene(hRT) >= 0;
}

// FUNCTION: BIONICLE 0x53acd0
int NuRndrBeginSceneEx(int hRT, int hZB, int use_ho) {
    nurndr_rendertarget = hRT - 1;
    nurndr_inscene = 1;
    nurndr_unk_337a2c4 = 0;
    return PCBeginScene(hRT) >= 0;
}

// FUNCTION: BIONICLE 0x53ae40
int NuRndrSwapScreenEx(int hRT, void (*fn)(void)) {
    if (fn != NULL) {
        fn();
    }
    return NuRndrSwapScreen(hRT);
}

/* Fog colour black (for additive blending), and back (names ours). */
// FUNCTION: BIONICLE 0x53ae60
void NuRndrFogBlack(void) {
    if (!nurndr_fogblack) {
        d3dSetRenderState(0x22, 0); /* D3DRS_FOGCOLOR */
    }
    nurndr_fogblack = 1;
}

// FUNCTION: BIONICLE 0x53ae80
void NuRndrFogRestore(void) {
    if (nurndr_fogblack) {
        d3dSetRenderState(0x22, nurndr_fogcolour);
        nurndr_fogblack = 0;
    }
}

/* Turns Direct3D fog on or off; returns the old setting (name ours). */
// FUNCTION: BIONICLE 0x53aeb0
int NuRndrFogEnable(int enable) {
    int old = nurndr_fogon;

    nurndr_fogon = enable != 0;
    d3dSetRenderState(0x1c, nurndr_fogon); /* D3DRS_FOGENABLE */
    return old;
}

/* PC pools (the first indexes by a byte count, the second tests the other pool's counter;
 * both apparently original bugs). */
// FUNCTION: BIONICLE 0x53af10
DEFORMERWEIGHTSARRAY *NuRndrCreateBlendShapeDeformerWeightsArray(int nweights) {
    int size = 0x204 + nweights * 4;
    char *dwa;

    nurndr_dwa_free -= size;
    if (nurndr_dwa_free < 0) {
        return NULL;
    }
    dwa = &nurndr_dwa_pool[nurndr_dwa_free * 0x208];
    memset(dwa, 0, size);
    return (DEFORMERWEIGHTSARRAY *)dwa;
}

// FUNCTION: BIONICLE 0x53af60
DEFORMERWEIGHTSARRAY **NuRndrCreateBlendShapeDWAPointers(int nlayers) {
    nurndr_dwaptr_free -= nlayers;
    if (nurndr_dwa_free < 0) {
        return NULL;
    }
    return &nurndr_dwaptr_pool[nurndr_dwaptr_free];
}

/* Effect state NuRndrFx's laser pass calls (names ours): the value in force, the one saved
 * for the next pass, an enable flag and a colour constant. */
// GLOBAL: BIONICLE 0x337a384
float nurndr_fx_value;

// GLOBAL: BIONICLE 0x616ab8
float nurndr_fx_cur = -10000.0f;

// GLOBAL: BIONICLE 0x616abc
float nurndr_fx_saved = -10000.0f;

// GLOBAL: BIONICLE 0x616ac0
int nurndr_fx_enabled = 1;

// GLOBAL: BIONICLE 0x36071c0
unsigned int nurndr_unk_36071c0;

/* The empty function folded into 0x5af030. */
void NuEmptyFolded();

// FUNCTION: BIONICLE 0x53af90
void NuRndrFxUpdate(int restore) {
    if (nurndr_fx_value != 0.0f) {
        nurndr_fx_cur = nurndr_fx_value;
        nurndr_unk_36071c0 = 0xc04080c0;
    }
    if (restore) {
        nurndr_fx_cur = nurndr_fx_saved;
    } else {
        nurndr_fx_saved = nurndr_fx_cur;
    }
    if (nurndr_fx_cur > -10000.0f && global_camera.mtx._31 /* 0x36074b4: the camera height */ - 0.5f < nurndr_fx_cur && nurndr_fx_enabled) {
        NuEmptyFolded();
    }
}

// FUNCTION: BIONICLE 0x53b040
int NuRndrBurstObjBegin(NUGOBJ *gobj, nurndrburst_fn *fn) {
    nurndr_burst_gobj = gobj;
    nurndr_burst_mtx_base = nurndr_burst_mtx = nurndr_burst_mtxs;
    nurndr_burst_alpha_base = nurndr_burst_alpha = nurndr_burst_alphas;
    nurndr_burst_fn = fn;
    nurndr_burst_count = 0;
    nurndr_burst_clip = nurndr_burst_clips;
    return 1;
}

/* Creates the renderer's vertex buffer (360000 bytes; name ours). */
// FUNCTION: BIONICLE 0x53b3c0
__inline void NuRndrCreateVertexBuffer(void) {
    d3dRelease(&nurndr_vb);
    d3dCreateVertexBuffer(360000, 0x208, 0, 0, &nurndr_vb);
}

// FUNCTION: BIONICLE 0x53b3f0
void NuRndrReleaseVertexBuffer(void) {
    d3dRelease(&nurndr_vb);
}

// FUNCTION: BIONICLE 0x53b400
void NuRndrFlushVerts(void) {
    void *data;

    if (nurndr_vtxcount > 0) {
        d3dVBLock(0, nurndr_vtxcount * 36, &data, 0x2000, nurndr_vb);
        memcpy(data, nurndr_vtxbuf, nurndr_vtxcount * 36);
        d3dVBUnlock(nurndr_vb);
    }
    nurndr_vtxmax = 0x4b0;
    nurndr_vtxcount = 0;
}

// FUNCTION: BIONICLE 0x53b480
int NuSpecialDrawAtAlpha(NUHSPECIAL *Gfx, NUMTX *Mtx, float AlphaF) {
    nurndr_alpha = AlphaF;
    NuSpecialDrawAt(Gfx, Mtx);
    nurndr_alpha = -1.0f;
    return 0;
}

// FUNCTION: BIONICLE 0x53b4b0
void NuRndrShadowOnOff(int flag) {
    nurndr_shadowson = flag;
}

// FUNCTION: BIONICLE 0x53b4c0
void NuRndrInitPC(void) {
    NUVEC dir;
    NURNDR_REC *rec;

    nurndr_unk_337a29c = PCReturnTrue();
    nurndr_unk_337a2a0 = PCReturnTrue();
    NuMtxSetIdentity(&nurndr_unk_3607220);
    NuRndrCreateVertexBuffer();
    NuRndrInitUnknown558e30();
    dir.x = 0.0f;
    dir.y = -0.75f;
    dir.z = -0.75f;
    NuRndrShadowDirCol(&dir, 0x202020, 4.0f, 6.0f);
    nurndr_unk_337a2dc = 0;
    rec = nurndr_unk_3606ce0;
    do {
        rec->first = 0;
        rec++;
    } while ((int)rec < (int)&nurndr_unk_36071e0);
    nurndr_alpha = -1.0f;
}

/* PS2 NuRndrFlush(endflags): the PC ignores the flags. */
// FUNCTION: BIONICLE 0x53b590
void NuRndrFlush(int endflags) {
    NuMtlRender();
}

// FUNCTION: BIONICLE 0x53ccb0
int NuRndrBurstObjAdd(NUMTX *wm) {
    NUGOBJ *gobj;
    int outcode;
    float *ap;
    NUMTX *mp;
    int *cp;

    if (nurndr_burst_gobj != NULL) {
        outcode = NuCameraClipTestExtents(&nurndr_burst_gobj->min, &nurndr_burst_gobj->max, wm, 0.0f, 0);
        if (outcode != 0) {
            if (nurndr_burst_fn != NULL) {
                nurndr_burst_fn(NULL, wm, outcode);
                ap = nurndr_burst_alpha;
                *ap = nurndr_alpha;
            } else {
                ap = nurndr_burst_alpha;
                *ap = 1.0f;
            }
            nurndr_burst_alpha = ap + 1;
            cp = nurndr_burst_clip;
            *cp = outcode;
            nurndr_burst_clip = cp + 1;
            mp = nurndr_burst_mtx;
            nurndr_burst_mtx = mp + 1;
            *mp = *wm;
            nurndr_burst_count++;
            if (nurndr_burst_count >= nurndr_burst_max) {
                gobj = nurndr_burst_gobj;
                NuRndrBurstObjEnd();
                NuRndrBurstObjBegin(gobj, nurndr_burst_fn);
            }
            return outcode;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x53cd80
int NuRndrGScnObj(NUGOBJ *gobj, NUMTX *wm) {
    int rv = NuRndrGScnObjClipFlag(gobj, wm, 0);

    if (rv > 1) {
        rv = 1;
    }
    return rv;
}

// FUNCTION: BIONICLE 0x53cda0
void NuRndrInitEx(int streambuffersize, VARIPTR *buff, VARIPTR buffend) {
    NuRndrStreamInit(streambuffersize, buff);
    NuRndrInitPC();
}

// FUNCTION: BIONICLE 0x53d230
void NuRndrEndScene(void) {
    nurndr_inscene = 0;
    NuMtlRender();
    d3dEndScene();
    NuRndrInitDefaults();
    NuRndrResetStreams();
}

// FUNCTION: BIONICLE 0x53d2b0
void NuRndrEndSceneEx(int endflags) {
    NuRndrEndScene();
}

// FUNCTION: BIONICLE 0x53d2c0
int NuHGobjRndr(NUHGOBJ *hgobj, NUMTX *wm, int nlayers, short *layers) {
    // GLOBAL: BIONICLE 0xd5ded8
    static NUMTX mtx_array[256];

    NuHGobjEval(hgobj, 0, NULL, mtx_array);
    return NuHGobjRndrMtxDwa(hgobj, wm, nlayers, layers, mtx_array, NULL, 0);
}

// FUNCTION: BIONICLE 0x53d640
void NuCameraSet(NUCAMERA *camera) {
    NuCameraSetEx(camera, 0);
    NuVpGetClippingMtx(&cmtx);
    NuMtxMulH(&vpc_vport_mtx, &vpmtx, &cmtx);
    vpc_sci_mtx = vpc_vport_mtx;
    d3dSetTransform(2, &vmtx); /* D3DTS_VIEW */
    d3dSetTransform(3, &pmtx); /* D3DTS_PROJECTION */
}

/* Copies the view matrix out (PC; name ours). */
// FUNCTION: BIONICLE 0x53d6a0
NUMTX *NuCameraGetViewMtxPC(NUMTX *mtx) {
    *mtx = vmtx;
    return mtx;
}
