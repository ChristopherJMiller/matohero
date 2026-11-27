#include "nucamera.h"
#include "nufloat.h"
#include "nuvec.h"
#include "nurndr.h"
#include "numem.h"
#include "numtl.h"
#include "nuspecial.h"
#include "nuvport.h"
#include "nudlist.h"
#include "nulight.h"

#include <string.h>

extern int pc_shadow_map_supported;
extern int pc_render_flags;
extern int numtl_fx_nitems;
extern int pc_unknown_3513db0;
int NuRndrFxItemsDisabled(void);
int PCPresentFrame();
void d3dBeginScene(void);
void d3dClear(unsigned long count, const void *rects, unsigned long flags, unsigned long colour, float z, unsigned long stencil);
void d3dSetRenderTarget(unsigned long index, void *surface);
void *PCGetBackBuffer(void);
void d3dSetRenderState(unsigned long state, unsigned long value);
void PCFrameLock(void);
void PCFrameUnlock(void);
void PCCopyBackBuffer(void *surface);
void PCRndrDrawItem(NURNDRITEM *item);
void PCRndrDrawItemSimple(NURNDRITEM *item);
void PCRndrDrawItemInstanced(NURNDRITEM *item);
void PCRndrDrawItemMorph(NURNDRITEM *item);
void PCRndrDrawItemFaceOn(NURNDRITEM *item);
extern int shader_model;
extern void *pc_target_half_surface;
extern int numtl_rndr_once_hi;
extern int numtl_rndr_once_lo;
extern unsigned char nurndr_unknown_3513d58;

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

// FUNCTION: BIONICLE 0x53abf0
void NuRndrResetStreams(void) {
    int i;

    nurndr_nstreams = 0;
    for (i = 0; i < 8; i++) {
        nurndr_slot_recs[i] = NULL;
        nurndr_slot_tags[i] = 0;
    }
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

/* When the last frame's render target was reset (the frame counter, name ours). */
// GLOBAL: BIONICLE 0x337a368
int nurndr_unk_337a368;

/* Clears the target (flags 0x100), depth (0x200) and stencil (0x1800) buffers; the colour is
 * ABGR, Direct3D's ARGB. Leaves depth and stencil writes on. */
// FUNCTION: BIONICLE 0x53ad10
void NuRndrClear(int flags, unsigned int colour, float depth) {
    unsigned int d3dflags;
    int col;

    int a;
    int r;
    int g;
    int b;

    a = (int)colour >> 24;
    r = colour & 0xff;
    g = (colour >> 8) & 0xff;
    b = (colour >> 16) & 0xff;
    d3dflags = 0;
    col = (((((a << 8) + r) << 8) + g) << 8) + b;
    d3dSetRenderState(7, 1);
    d3dSetRenderState(14, 1);
    d3dSetRenderState(0x34, 1);
    if (flags & 0x100) {
        d3dflags = 1;
    }
    if (flags & 0x200) {
        d3dflags |= 2;
    }
    if (flags & 0x1800) {
        d3dflags |= 4;
    }
    if (pc_shadow_map_supported && !NuRndrFxItemsDisabled() && nurndr_unk_337a368 != pc_render_flags) {
        d3dSetRenderTarget(0, PCGetBackBuffer());
        nurndr_unk_337a368 = pc_render_flags;
    }
    d3dClear(0, NULL, d3dflags, col, depth, 0x60);
    d3dSetRenderState(0x34, 0);
}

/* Draws what was queued and shows the frame. */
// GLOBAL: BIONICLE 0x3607668
int nurndr_unk_3607668;

// FUNCTION: BIONICLE 0x53ade0
int NuRndrSwapScreen(int hRT) {
    nurndr_unk_3607668 = 0;
    numtl_fx_nitems = 0;
    d3dBeginScene();
    NuDisplayListSwapBuffersEndFrame();
    RenderBufferSwap();
    NuDisplayListDrawAll();
    NuDisplayListSwapBuffersBeginFrame();
    display_list_buffer = &render_buffer;
    display_list_buffer_end = render_buffer_end;
    NuRndrQueueReset();
    d3dEndScene();
    PCPresentFrame(hRT, 1);
    return 1;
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

/* Sets the environment map's matrix (the y axis flipped). */
// FUNCTION: BIONICLE 0x53aee0
int NuRndrSetEnvMapMtx(NUMTX *mtx) {
    nurndr_unk_36071e0 = *mtx;
    nurndr_unk_36071e0._11 *= -1.0f;
    return -1;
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

/* Draws the scene's light effects (the lasers, and the fx update); the original ignores its
 * second argument. */
// FUNCTION: BIONICLE 0x53b020
void NuLgtRenderAll(int paused, NUVEC *pos) {
    NuLgtLaserDraw(paused);
    NuLgtArcLaserDraw(paused);
    NuRndrFxUpdate(paused);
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

/* The bloom's material (a full-screen additive quad of the blurred frame; made on first use). */
// GLOBAL: BIONICLE 0x337a364
NUMTL *nurndr_bloom_mtl;

/* The screen rectangle the bloom quad covers: x, y, width, height (names ours). */
// GLOBAL: BIONICLE 0x616a7c
float nurndr_bloom_rect[4] = {0.0f, 0.0f, 640.0f, 224.0f};

void NuEmptyFolded();

/* Draws the frame's bloom: blurs the frame down through the bloom targets (PCRndrBloom,
 * whose high-pass level is threshold), then adds the last target back over the screen with
 * a strength between 0 and 1 (name ours). */
// FUNCTION: BIONICLE 0x53d300
void NuRndrBloom(float threshold, float strength) {
    int alpha;
    unsigned int col;
    float fa;
    float s;
    unsigned int state_zwrite;
    unsigned int state_zenable;
    unsigned int state_stencil;
    NUMTL *mtl;

    s = strength * 0.6f;
    if (threshold > 0.0f) {
        if (threshold >= 1.0f) {
            threshold = 1.0f;
        }
    } else {
        threshold = 0.0f;
    }
    fa = 0.0f;
    if (s > 0.0f) {
        fa = s;
        if (s >= 1.0f) {
            fa = 1.0f;
        }
    }
    fa = fa * 255.0f;
    alpha = (int)fa;
    d3dGetRenderState(14, &state_zwrite);
    d3dGetRenderState(7, &state_zenable);
    d3dGetRenderState(0x34, &state_stencil);
    PCRndrBloom(threshold);
    if (nurndr_bloom_mtl == NULL) {
        mtl = NuMtlCreate(1);
        mtl->attrib.utc = 1;
        mtl->attrib.vtc = 1;
        nurndr_bloom_mtl = mtl;
        if (pc_intel_extreme_graphics == 0) {
            mtl->attrib.alpha = 2;
            mtl->tid = (short)pc_bloom_rt[3];
        } else {
            fa = fa * (1.0f / 127.5f);
            mtl->attrib.alpha = 13;
            mtl->diffuse.b = 1.0f;
            mtl->diffuse.g = 1.0f;
            mtl->diffuse.r = 1.0f;
            if (fa >= 1.0f) {
                fa = 1.0f;
            }
            mtl->alpha = fa;
            mtl->tid = (short)pc_bloom_rt[4];
        }
        mtl->attrib.zmode = 3;
        mtl->attrib.atst = 1;
        mtl->attrib.sortpri = 0;
        NuMtlUpdate(mtl);
    }
    nurndr_inscene = 1;
    nurndr_unk_337a2c4 = 0;
    PCBeginScene(1);
    NuRndrBegin2d(4, 7, nurndr_bloom_mtl);
    col = (alpha << 24) | 0xffffff;
    NuRndrVtxCol2d(col);
    if (pc_intel_extreme_graphics != 0) {
        if (!nurndrq_skip2d) {
            ((NUVTX_TLTC1 *)nurndrq_vb[0].ptr)->tc[0] = 0.0f;
            ((NUVTX_TLTC1 *)nurndrq_vb[0].ptr)->tc[1] = 0.0f;
        }
    } else {
        if (!nurndrq_skip2d) {
            ((NUVTX_TLTC1 *)nurndrq_vb[0].ptr)->tc[0] = 0.03125f;
            ((NUVTX_TLTC1 *)nurndrq_vb[0].ptr)->tc[1] = 0.03125f;
        }
    }
    NuRndrAddVtx2d(nurndr_bloom_rect[0], nurndr_bloom_rect[1]);
    NuRndrVtxCol2d(col);
    if (!nurndrq_skip2d) {
        ((NUVTX_TLTC1 *)nurndrq_vb[0].ptr)->tc[0] = 1.0f;
        ((NUVTX_TLTC1 *)nurndrq_vb[0].ptr)->tc[1] = 1.0f;
    }
    NuRndrAddVtx2d(nurndr_bloom_rect[2] + nurndr_bloom_rect[0], nurndr_bloom_rect[3] + nurndr_bloom_rect[1]);
    NuRndrEnd2d();
    NuEmptyFolded();
    NuRndrEndScene();
    d3dSetRenderState(7, state_zenable);
    d3dSetRenderState(14, state_zwrite);
    d3dSetRenderState(0x34, state_stencil);
}

/* Draws the burnout (bloom) effect when it is on and has some intensity; the original
 * ignores the flare. */
// FUNCTION: BIONICLE 0x53d5e0
void NuBurnoutRender(int paused, float threshold, float intensity, float flare) {
    if (pc_unknown_3513db0 && intensity > 0.0f) {
        NuRndrEndScene();
        NuRndrBloom(threshold, intensity * 0.25f);
        nurndr_inscene = 1;
        nurndr_unk_337a2c4 = 0;
        PCBeginScene(1);
    }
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

/* Transforms a run of points by a matrix, four at a time, then the rest (PC; the PS2's
 * VU0 array transform; name ours). */
// FUNCTION: BIONICLE 0x53d6c0
void NuVecMtxTransformArrayPC(float *dst, float *src, float *m, int n) {
    int i = 0;
    unsigned int blocks;

    if (n >= 4) {
        blocks = ((unsigned int)(n - 4) >> 2) + 1;
        i = blocks * 4;
        do {
            dst[0] = src[1] * m[4] + m[8] * src[2] + src[0] * m[0] + m[0xc];
            dst[1] = m[5] * src[1] + m[9] * src[2] + src[0] * m[1] + m[0xd];
            dst[2] = m[6] * src[1] + m[10] * src[2] + src[0] * m[2] + m[0xe];
            dst[3] = src[3] * m[0] + src[4] * m[4] + m[8] * src[5] + m[0xc];
            dst[4] = src[3] * m[1] + m[5] * src[4] + m[9] * src[5] + m[0xd];
            dst[5] = m[6] * src[4] + m[10] * src[5] + src[3] * m[2] + m[0xe];
            dst[6] = src[8] * m[8] + src[6] * m[0] + src[7] * m[4] + m[0xc];
            dst[7] = src[7] * m[5] + src[8] * m[9] + src[6] * m[1] + m[0xd];
            dst[8] = src[8] * m[10] + src[6] * m[2] + src[7] * m[6] + m[0xe];
            dst[9] = src[9] * m[0] + src[10] * m[4] + m[8] * src[11] + m[0xc];
            dst[10] = src[9] * m[1] + m[5] * src[10] + m[9] * src[11] + m[0xd];
            dst[11] = m[6] * src[10] + m[10] * src[11] + src[9] * m[2] + m[0xe];
            src += 12;
            dst += 12;
            blocks--;
        } while (blocks != 0);
    }
    if (i < n) {
        n -= i;
        do {
            n--;
            dst[0] = src[1] * m[4] + m[8] * src[2] + src[0] * m[0] + m[0xc];
            dst[1] = m[5] * src[1] + m[9] * src[2] + src[0] * m[1] + m[0xd];
            dst[2] = m[6] * src[1] + m[10] * src[2] + src[0] * m[2] + m[0xe];
            src += 3;
            dst += 3;
        } while (n != 0);
    }
}

/* The PC's frustum test tables: masks for the outcode bits (near 0x20, far 0x10, left 1,
 * right 2, top 8, bottom 4; each four times over), minus one and one, for the SSE code
 * below (PS2 VU0 tables; names ours). */
typedef __declspec(align(16)) struct pcvu4_s {
    unsigned int u[4];
} PCVU4;

// GLOBAL: BIONICLE 0x616af0
PCVU4 pcvu_out_near = {{0x20, 0x20, 0x20, 0x20}};

// GLOBAL: BIONICLE 0x616b00
PCVU4 pcvu_out_far = {{0x10, 0x10, 0x10, 0x10}};

// GLOBAL: BIONICLE 0x616b10
PCVU4 pcvu_out_left = {{1, 1, 1, 1}};

// GLOBAL: BIONICLE 0x616b20
PCVU4 pcvu_out_right = {{2, 2, 2, 2}};

// GLOBAL: BIONICLE 0x616b30
PCVU4 pcvu_out_top = {{8, 8, 8, 8}};

// GLOBAL: BIONICLE 0x616b40
PCVU4 pcvu_out_bottom = {{4, 4, 4, 4}};

// GLOBAL: BIONICLE 0x616b50
PCVU4 pcvu_minus_one = {{0xbf800000, 0xbf800000, 0xbf800000, 0xbf800000}};

// GLOBAL: BIONICLE 0x616b70
PCVU4 pcvu_one = {{0x3f800000, 0x3f800000, 0x3f800000, 0x3f800000}};

/* Transforms points by a matrix four at a time (the matrix transposed per component, as
 * four vectors of 4 x, 4 y and 4 z in, 4 x, 4 y and 4 z out) and builds their frustum
 * outcodes (PC; the PS2's VU0 transform and clip test; name ours). */
// FUNCTION: BIONICLE 0x53d8b0
void NuVecMtxTransformOutcodePC(float *dst, float *src, float *mtx, int n, unsigned int *oc) {
    n = (n + 3) >> 2;
    if (n > 0) {
        __asm {
            push esi
            push edi
            push ebx
            push ecx
            push edx
            mov edi, dst
            mov esi, src
            mov ebx, oc
            mov ecx, mtx
            mov edx, n
            movaps xmm4, [ecx]
            movaps xmm5, [ecx + 0x10]
            movaps xmm6, [ecx + 0x20]
            movaps xmm7, [ecx + 0x30]
        top:
            movaps xmm0, [esi]
            movaps xmm1, xmm4
            shufps xmm1, xmm1, 0x0
            mulps xmm1, xmm0
            movaps xmm0, [esi + 0x10]
            movaps xmm2, xmm5
            shufps xmm2, xmm2, 0x0
            mulps xmm2, xmm0
            movaps xmm0, [esi + 0x20]
            movaps xmm3, xmm6
            shufps xmm3, xmm3, 0x0
            mulps xmm3, xmm0
            movaps xmm0, xmm7
            shufps xmm0, xmm0, 0x0
            addps xmm0, xmm1
            addps xmm0, xmm2
            addps xmm0, xmm3
            movaps [edi], xmm0
            add edi, 0x10
            movaps xmm0, [esi]
            movaps xmm1, xmm4
            shufps xmm1, xmm1, 0x55
            mulps xmm1, xmm0
            movaps xmm0, [esi + 0x10]
            movaps xmm2, xmm5
            shufps xmm2, xmm2, 0x55
            mulps xmm2, xmm0
            movaps xmm0, [esi + 0x20]
            movaps xmm3, xmm6
            shufps xmm3, xmm3, 0x55
            mulps xmm3, xmm0
            movaps xmm0, xmm7
            shufps xmm0, xmm0, 0x55
            addps xmm0, xmm1
            addps xmm0, xmm2
            addps xmm0, xmm3
            movaps [edi], xmm0
            add edi, 0x10
            movaps xmm0, [esi]
            movaps xmm1, xmm4
            shufps xmm1, xmm1, 0xaa
            mulps xmm1, xmm0
            movaps xmm0, [esi + 0x10]
            movaps xmm2, xmm5
            shufps xmm2, xmm2, 0xaa
            mulps xmm2, xmm0
            movaps xmm0, [esi + 0x20]
            movaps xmm3, xmm6
            shufps xmm3, xmm3, 0xaa
            mulps xmm3, xmm0
            movaps xmm0, xmm7
            shufps xmm0, xmm0, 0xaa
            addps xmm0, xmm1
            addps xmm0, xmm2
            addps xmm0, xmm3
            movaps [edi], xmm0
            add edi, 0x10
            movaps xmm3, xmm0
            movss xmm1, global_camera.nearclip
            shufps xmm1, xmm1, 0x0
            cmpltps xmm0, xmm1
            andps xmm0, pcvu_out_near
            movaps xmm2, xmm0
            movaps xmm0, xmm3
            cmpnleps xmm0, pcvu_one
            andps xmm0, pcvu_out_far
            orps xmm2, xmm0
            movss xmm1, zx
            shufps xmm1, xmm1, 0x0
            mulps xmm1, xmm3
            mulps xmm1, pcvu_minus_one
            movaps xmm0, [edi - 0x30]
            cmpltps xmm0, xmm1
            andps xmm0, pcvu_out_left
            orps xmm2, xmm0
            mulps xmm1, pcvu_minus_one
            movaps xmm0, [edi - 0x30]
            cmpnleps xmm0, xmm1
            andps xmm0, pcvu_out_right
            orps xmm2, xmm0
            movss xmm1, zy
            shufps xmm1, xmm1, 0x0
            mulps xmm1, xmm3
            mulps xmm1, pcvu_minus_one
            movaps xmm0, [edi - 0x20]
            cmpltps xmm0, xmm1
            andps xmm0, pcvu_out_top
            orps xmm2, xmm0
            mulps xmm1, pcvu_minus_one
            movaps xmm0, [edi - 0x20]
            cmpnleps xmm0, xmm1
            andps xmm0, pcvu_out_bottom
            orps xmm2, xmm0
            movaps [ebx], xmm2
            add ebx, 0x10
            add esi, 0x30
            dec edx
            jne top
            pop edx
            pop ecx
            pop ebx
            pop edi
            pop esi
        }
    }
}

/* The item pool (0x4000 entries, taken from the top), each with 0x1b0 bytes of data (the
 * matrices, lights and so on at the time), and the state items are queued with (names
 * ours). Only the first of each is declared (as for nurndr_dwa_pool: reccmp reads any
 * immediate inside a declared array as an offset into it, and these span 14 MB). */
// GLOBAL: BIONICLE 0x2bd9f18
NURNDRITEM nurndr_items[1];

// GLOBAL: BIONICLE 0x2cb9fe0
NURNDRITEMGEOM nurndr_itemdata[1];

// GLOBAL: BIONICLE 0x337a288
int nurndr_unk_337a288;

// GLOBAL: BIONICLE 0x2cb9f18
int nurndr_unk_2cb9f18;

/* A material that draws everything with itself, if set. */
// GLOBAL: BIONICLE 0x337a28c
NUMTL *nurndr_override_mtl;

/* Queues one item (type 2) per geometry of a graphics object (the right level of detail
 * for its distance) with its matrix, to draw in the order of the render lists. Returns the
 * flag (PC; names ours). */
// FUNCTION: BIONICLE 0x53bf10
int NuRndrQueueGobj(NUGOBJ *gobj, void *unused, NUMTX *wm, void *mtxarg, int flag) {
    NUGEOM *geom;
    NURNDRITEM *item;
    NUMTL *mtl;
    float dist;

    if (gobj->flags & 2) {
        dist = NuCameraDistSqr((NUVEC *)&wm->_30);
        if (nurndr_force_lod == 0) {
            while ((gobj->flags & 2) && dist < gobj->exdata.lod.dist2) {
                gobj = gobj->next_gobj;
            }
        }
    }
    for (geom = gobj->geom; geom != NULL; geom = geom->next) {
        if (nurndr_unk_616a34 != 0) {
            nurndr_unk_616a34--;
            item = &nurndr_items[nurndr_unk_616a34];
            item->type = 2;
            item->flags = nurndr_unk_337a294;
            if (flag == 1) {
                item->flags = nurndr_unk_337a294 | 1;
            }
            item->unknown_0c = nurndr_unk_337a288;
            item->unknown_10 = nurndr_unk_2cb9f18;
            item->unknown_14 = 1;
            item->unknown_1c = mtxarg;
            item->unknown_20 = geom;
            item->unknown_24 = NULL;
            item->effect = PCSelectEffect(item);
            item->unknown_34 = &nurndr_itemdata[nurndr_unk_616a34];
            item->unknown_34->alpha = nurndr_alpha;
            item->unknown_34->viewproj = *NuCameraGetVPMtx();
            item->unknown_34->view = *NuCameraGetViewMtx();
            item->unknown_34->projection = *NuCameraGetProjectionMtx();
            item->unknown_34->light_dir[0] = render_state.light_direction[0];
            item->unknown_34->light_dir[1] = render_state.light_direction[1];
            item->unknown_34->light_dir[2] = render_state.light_direction[2];
            item->unknown_34->light_col[0].col = render_state.light_intensity[0];
            item->unknown_34->light_col[0].one = 1.0f;
            item->unknown_34->light_col[1].col = render_state.light_intensity[1];
            item->unknown_34->light_col[1].one = 1.0f;
            item->unknown_34->light_col[2].col = render_state.light_intensity[2];
            item->unknown_34->light_col[2].one = 1.0f;
            item->unknown_34->ambient.col = render_state.ambient_intensity;
            item->unknown_34->ambient.one = 1.0f;
            NuRndrGetSpecularMtx(&item->unknown_34->specular, geom->mtl);
            item->unknown_34->unknown_1a8 = NuRndIsReflectionGobj();
            mtl = nurndr_override_mtl;
            if (mtl == NULL
                && (nurndr_forced_mtl_table == NULL || geom->mtl->special_id == 0
                    || (mtl = nurndr_forced_mtl_table[geom->mtl->special_id]) == NULL)
                && (mtl = nurndr_forced_mtl) == NULL) {
                mtl = geom->mtl;
            }
            NuMtlAddRndrItem(mtl, item);
        }
    }
    return flag;
}

/* Queues one item (type 3, with a second argument at 0x28) per geometry of a graphics object (the right level of detail
 * for its distance) with its matrix, to draw in the order of the render lists. Returns the
 * flag (PC; names ours). */
// FUNCTION: BIONICLE 0x53c1e0
int NuRndrQueueGobjEx(NUGOBJ *gobj, void *unused, NUMTX *wm, void *arg28, void *mtxarg, int flag) {
    NUGEOM *geom;
    NURNDRITEM *item;
    NUMTL *mtl;
    float dist;

    if (gobj->flags & 2) {
        dist = NuCameraDistSqr((NUVEC *)&wm->_30);
        if (nurndr_force_lod == 0) {
            while ((gobj->flags & 2) && dist < gobj->exdata.lod.dist2) {
                gobj = gobj->next_gobj;
            }
        }
    }
    for (geom = gobj->geom; geom != NULL; geom = geom->next) {
        if (nurndr_unk_616a34 != 0) {
            nurndr_unk_616a34--;
            item = &nurndr_items[nurndr_unk_616a34];
            item->type = 3;
            item->flags = nurndr_unk_337a294;
            if (flag == 1) {
                item->flags = nurndr_unk_337a294 | 1;
            }
            item->unknown_0c = nurndr_unk_337a288;
            item->unknown_10 = nurndr_unk_2cb9f18;
            item->unknown_14 = 1;
            item->unknown_28 = arg28;
            item->unknown_1c = mtxarg;
            item->unknown_20 = geom;
            item->unknown_24 = NULL;
            item->effect = PCSelectEffect(item);
            item->unknown_34 = &nurndr_itemdata[nurndr_unk_616a34];
            item->unknown_34->alpha = nurndr_alpha;
            item->unknown_34->viewproj = *NuCameraGetVPMtx();
            item->unknown_34->view = *NuCameraGetViewMtx();
            item->unknown_34->projection = *NuCameraGetProjectionMtx();
            item->unknown_34->light_dir[0] = render_state.light_direction[0];
            item->unknown_34->light_dir[1] = render_state.light_direction[1];
            item->unknown_34->light_dir[2] = render_state.light_direction[2];
            item->unknown_34->light_col[0].col = render_state.light_intensity[0];
            item->unknown_34->light_col[0].one = 1.0f;
            item->unknown_34->light_col[1].col = render_state.light_intensity[1];
            item->unknown_34->light_col[1].one = 1.0f;
            item->unknown_34->light_col[2].col = render_state.light_intensity[2];
            item->unknown_34->light_col[2].one = 1.0f;
            item->unknown_34->ambient.col = render_state.ambient_intensity;
            item->unknown_34->ambient.one = 1.0f;
            NuRndrGetSpecularMtx(&item->unknown_34->specular, geom->mtl);
            item->unknown_34->unknown_1a8 = NuRndIsReflectionGobj();
            mtl = nurndr_override_mtl;
            if (mtl == NULL) {
                if (nurndr_forced_mtl_table == NULL || geom->mtl->special_id == 0) {
                    mtl = nurndr_forced_mtl;
                    if (mtl == NULL) {
                        mtl = geom->mtl;
                    }
                } else {
                    mtl = nurndr_forced_mtl_table[geom->mtl->special_id];
                    if (mtl == NULL) {
                        continue;
                    }
                }
            }
            NuMtlAddRndrItem(mtl, item);
        }
    }
    return flag;
}

/* How many items of each kind were drawn this frame (names ours): all of types 0, 2 and 3,
 * the faceon, instanced, simple and morph ones, and those of types 0, 2 and 3 without and with
 * a stencil mode. */
// GLOBAL: BIONICLE 0x3513d68
int nurndr_stat_items;

// GLOBAL: BIONICLE 0x3513d6c
int nurndr_stat_instanced;

// GLOBAL: BIONICLE 0x3513d70
int nurndr_stat_faceon;

// GLOBAL: BIONICLE 0x3513d74
int nurndr_stat_simple;

// GLOBAL: BIONICLE 0x3513d78
int nurndr_stat_morph;

// GLOBAL: BIONICLE 0x3513d7c
int nurndr_stat_plain;

// GLOBAL: BIONICLE 0x3513d80
int nurndr_stat_stencil;

/* Draws a render item with the handler for its type, under the frame lock; sets the fog
 * the shader model 1 effects take. */
// FUNCTION: BIONICLE 0x53c4b0
void NuRndrItem(NURNDRITEM *item) {
    NUGLOBALRNDRSTATE *state;
    NUMTL *mtl;

    if ((item->flags & 1) != 0) {
        if (nurndr_unk_616a44 != 0) {
            nurndr_unk_616a44 = 0;
        }
    } else if (nurndr_unk_616a44 == 0) {
        nurndr_unk_616a44 = 1;
    }
    if (shader_model == 1) {
        state = RndrStateGetSharedGlobalState();
        d3dSetRenderState(0x1c, 1);
        d3dSetRenderState(0x8c, 0);
        d3dSetRenderState(0x23, 2);
        d3dSetRenderState(0x22, state->fog_rgba);
        d3dSetRenderState(0x26, *(unsigned int *)&state->fog_density);
    }
    PCFrameLock();
    if (item->effect == 9) {
        mtl = item->unknown_34->mtl;
        if (mtl == NULL) {
            mtl = item->unknown_20->mtl;
        }
        if ((mtl->desc[0] & 0x400) != 0) {
            if (mtl->sort_pri <= 0) {
                if (numtl_rndr_once_lo == 0) {
                    PCCopyBackBuffer(pc_target_half_surface);
                    numtl_rndr_once_lo = 1;
                }
            } else if (numtl_rndr_once_hi == 0) {
                PCCopyBackBuffer(pc_target_half_surface);
                numtl_rndr_once_hi++;
            }
        }
    }
    switch (item->type) {
    case 0:
    case 2:
    case 3:
        if (item->unknown_20 == NULL || (mtl = item->unknown_20->mtl) == NULL || (*(unsigned char *)&mtl->attrib & 0xf) == 0) {
            nurndr_stat_plain++;
        } else {
            if ((nurndr_unknown_3513d58 & 8) != 0) {
                PCFrameUnlock();
                return;
            }
            nurndr_stat_stencil++;
        }
        nurndr_stat_items++;
        PCRndrDrawItem(item);
        break;
    case 5:
        nurndr_stat_instanced++;
        PCRndrDrawItemInstanced(item);
        break;
    case 4:
        nurndr_stat_faceon++;
        PCRndrDrawItemFaceOn(item);
        break;
    case 7:
        nurndr_stat_simple++;
        PCRndrDrawItemSimple(item);
        break;
    case 8:
        nurndr_stat_morph++;
        PCRndrDrawItemMorph(item);
        break;
    }
    PCFrameUnlock();
    if (shader_model == 1) {
        nurndr_fogon = 0;
        d3dSetRenderState(0x1c, 0);
        d3dSetRenderState(0x23, 0);
    }
}

/* The specular light the last call set: its direction and intensity. */
// GLOBAL: BIONICLE 0x616a48
NUVEC specular_dir = {0.0f, 0.0f, 1.0f};

// GLOBAL: BIONICLE 0x616a54
NUCOLOUR4 specular_intensity = {1.0f, 1.0f, 1.0f, 1.0f};

// GLOBAL: BIONICLE 0x616ac8
NUVEC camvec = {0.0f, 0.0f, -1.0f};

/* Sets the specular light (either part may be NULL, to keep the last) and builds the
 * specular matrix for the camera: the half vector between the light and the view, as a
 * basis whose spread follows how much the light faces the camera. */
// FUNCTION: BIONICLE 0x53b090
int NuRndrSetSpecularLight(NUVEC *dir, NUCOLOUR4 *intensity) {
    NUVEC sldir;
    NUMTX md;
    NUVEC cv;
    NUVEC lv;
    NUVEC hv;
    float dp;
    float result;
    float u;
    float v;

    if (dir != NULL) {
        specular_dir.x = dir->x;
        specular_dir.y = dir->y;
        specular_dir.z = dir->z;
    }
    if (intensity != NULL) {
        specular_intensity = *intensity;
    }
    NuVecInvMtxRotate(&sldir, &specular_dir, &global_camera.mtx);
    NuVecLerp(&sldir, &sldir, &camvec, 0.5f);
    NuVecMtxRotate(&sldir, &sldir, &global_camera.mtx);
    NuVecNorm(&sldir, &sldir);
    NuVecNorm(&lv, &specular_dir);
    cv.x = -global_camera.mtx._20;
    cv.y = -global_camera.mtx._21;
    cv.z = -global_camera.mtx._22;
    dp = NuVecDot(&cv, &lv);
    md = numtx_identity;
    result = NuFsqrt(sldir.x * sldir.x + sldir.z * sldir.z);
    if (result <= 1.17549435e-38f) {
        result = sldir.y;
        md._22 = 0.0f;
        md._11 = 0.0f;
    } else {
        u = 1.0f / result;
        md._01 = 0.0f;
        md._22 = sldir.z;
        md._00 = sldir.z * u;
        md._10 = sldir.y * u * sldir.x;
        md._20 = -sldir.x;
        md._11 = result;
        md._02 = sldir.x * u;
        result = u * sldir.y * sldir.z;
    }
    md._21 = sldir.y;
    md._30 = 0.5f;
    md._12 = -result;
    md._31 = 0.5f;
    if (dp < 0.0f) {
        v = dp * dp * dp * dp;
        v = v * v;
        v = v * v;
        v = v * v;
        u = 1.0f - v;
        result = lv.x * v;
        if (lv.x * md._00 + lv.y * md._10 + lv.z * md._20 < 0.0f) {
            md._00 = u * md._00 - result;
            md._10 = u * md._10 - lv.y * v;
            md._20 = u * md._20 - lv.z * v;
        } else {
            md._00 = u * md._00 + result;
            md._10 = u * md._10 + lv.y * v;
            md._20 = u * md._20 + lv.z * v;
        }
        hv.x = lv.y * v;
        v = lv.z * v;
        if (lv.z * sldir.y + lv.x * md._01 + lv.y * md._11 < 0.0f) {
            md._01 = u * md._01 - result;
            md._11 = md._11 * u - hv.x;
            md._21 = u * sldir.y - v;
        } else {
            md._01 = u * md._01 + result;
            md._11 = md._11 * u + hv.x;
            md._21 = u * sldir.y + v;
        }
    }
    NuRndrSetSpecularMtx(&md);
    return 1;
}
