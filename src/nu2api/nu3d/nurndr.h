#ifndef NURNDR_H
#define NURNDR_H

#include "nugscn.h"
#include "numtl.h"

/* nurndr_gen.c, not decompiled yet (globals defined in nu3d_stubs.c). */
extern NUMTL *nurndr_forced_mtl;
extern NUMTL **nurndr_forced_mtl_table;
extern int nurndr_nforced_mtls;

typedef struct nuhgobj_s NUHGOBJ;
typedef struct nujointanim_s NUJOINTANIM;
typedef struct deformerweightsarray_s DEFORMERWEIGHTSARRAY;

/* Blend shape weights per layer. The PS2 layout starts with a 16-byte DMA tag, which
 * the PC build doesn't have. */
struct deformerweightsarray_s {
    int vt;
    int cnt;
    float blend_factors[1];
};

/* pc/nurndr.c */
extern NUVEC curlight;
extern unsigned int curlightcol;
extern float curlightfade;
extern float curlightfadefar;
extern int nurndr_shadowson;
extern float nurndr_alpha;
void NuRndrShadowDirCol(NUVEC *lightdir, unsigned int col, float fadedist, float fadefar);
int NuSpecialDrawAtAlpha(NUHSPECIAL *Gfx, NUMTX *Mtx, float AlphaF);
void NuRndrShadowOnOff(int flag);
int NuRndrGScnObj(NUGOBJ *gobj, NUMTX *wm);
int NuRndrGScnObjClipFlag(NUGOBJ *gobj, NUMTX *wm, int outcode);
int NuHGobjRndr(NUHGOBJ *hgobj, NUMTX *wm, int nlayers, short *layers);
int NuHGobjRndrMtxDwa(NUHGOBJ *hgobj, NUMTX *wm, int nlayers, short *layers, NUMTX *mtx_array,
                      DEFORMERWEIGHTSARRAY **array_dwa, int forceshadow);

/* pc/nurndr.c, not decompiled yet. */
DEFORMERWEIGHTSARRAY *NuRndrCreateBlendShapeDeformerWeightsArray(int nweights);
DEFORMERWEIGHTSARRAY **NuRndrCreateBlendShapeDWAPointers(int nlayers);

/* NuHGobjEval.c */
void NuHGobjEval(NUHGOBJ *hgobj, int njanims, NUJOINTANIM *janim, NUMTX *mtx_array);

/* The PC layer's Direct3D wrapper (named after its error-check string). */
void d3dSetTransform(int state, NUMTX *m);
void d3dSetRenderState(int state, int value);
void d3dGetRenderState(int state, int *value);
void d3dEndScene(void);
void d3dRelease(void **obj);
void d3dCreateVertexBuffer(unsigned int length, unsigned long usage, unsigned long fvf, unsigned long pool, void **vb);
void d3dVBLock(unsigned int offset, unsigned int size, void **data, unsigned long flags, void *vb);
void d3dVBUnlock(void *vb);
int PCBeginScene(int target);

/* pc/nurndritem.cpp: the bloom's render targets (texture ids) and its drawing (names ours). */
extern int pc_bloom_rt[5];
extern int pc_intel_extreme_graphics; /* nuwin32/pcapi.cpp */
void PCRndrBloom(float threshold);
void *PCGetGpuRecord(void);

/* The PC renderer (pc/nurndr.c, and stubs for its callees; names ours where the PS2 has
 * none). */
int NuRndrSwapScreen(int hRT);
void NuRndrStreamInit(int streambuffersize, VARIPTR *buff);
void NuRndrInitPC(void);
void NuRndrInitUnknown558e30(void);
int PCReturnTrue();
void NuRndrResetStreams(void);
void NuRndrInitDefaults(void);
void NuRndrInitBuffers(void);
void NuRndrInitEx(int streambuffersize, VARIPTR *buff, VARIPTR buffend);
void NuRndrCreateVertexBuffer(void);
void NuRndrReleaseVertexBuffer(void);
void NuRndrEndScene(void);
int NuRndrBeginScene(int hRT);
int NuRndrSwapScreenEx(int hRT, void (*fn)(void));
void d3dSetSamplerState(int stage, int type, int value);

typedef struct nuvtx_tltc1_s {
    NUVEC pnt;
    float rhw;
    unsigned int diffuse;
    float tc[2];
} NUVTX_TLTC1;

typedef struct nuvtx_tlctc1_s {
    NUVEC pnt;
    unsigned int diffuse;
    float tc[2];
} NUVTX_TLCTC1;

typedef int NUCOLOUR32; /* PS2 order: ABGR */

typedef struct nuvtx_tc1_s {
    NUVEC pnt;
    NUVEC nrm;
    NUCOLOUR32 diffuse;
    float tc[2];
} NUVTX_TC1;

/* pc/nurndrq.c: the PC immediate-mode renderer (names ours). */
/* One of the two vertex streams: the vertices are built in memory and copied into a
 * dynamic Direct3D vertex buffer when drawn. */
typedef struct nurndrqvb_s {
    int count;
    int format; /* passed to the PC layer's vertex format setter */
    int stride;
    int start; /* where this frame's vertices begin in the Direct3D buffer */
    void *vb[2]; /* IDirect3DVertexBuffer9, one per frame */
    unsigned char *ptr;
    unsigned char *base;
    unsigned char *end;
} NURNDRQVB;

/* A queued command; the queues are linked lists from a head node. */
typedef struct nurndrqcmd_s {
    int type; /* 2: world matrix, 3: identity world matrix, 4: primitive */
    struct nurndrqcmd_s *next;
} NURNDRQCMD;

typedef struct nurndrqcmdprim_s {
    NURNDRQCMD hdr;
    int primtype; /* 0 triangles, 1 strip, 2 lines, 3 line strip, 4 rectangles (two corners each) */
    int nverts;
    int first;
    NUMTL *mtl;
} NURNDRQCMDPRIM;

extern NURNDRQVB nurndrq_vb[2];
extern NURNDRQCMD *nurndrq_tail2d;
extern NURNDRQCMD *nurndrq_tail3d;
extern unsigned char nurndrq_full2d;
extern unsigned char nurndrq_skip2d;
extern unsigned char nurndrq_full3d;
extern unsigned char nurndrq_skip3d;
extern int nurndr_coord_mode[16];
extern int nurndr_coord_sp;
extern float nurndr_coord_scale_x;
extern float nurndr_coord_scale_y;
extern float nurndr_coord_offset_x;
extern float nurndr_coord_offset_y;
void NuRndrQueueMtx(NUMTX *mtx);
void NuRndrQueueMtxIdentity(void);
void NuRndrBegin2d(int primtype, int format, NUMTL *mtl);
void NuRndrBegin3d(int primtype, int format, NUMTL *mtl, NUMTX *mtx);
void NuRndrQueueCreateBuffers(void);
void NuRndrQueueReleaseBuffers(void);
void NuRndrSetCoordMode(int mode);
void NuRndrQueueReset(void);
void NuRndrQueueInit(VARIPTR *buff, VARIPTR buffend);
void NuRndrEnd2d(void);

/* A PS2 colour (ABGR) as Direct3D's ARGB. */
#define NURNDR_D3DCOLOUR(c) ((((c) & 0xff) << 16) + (((c) >> 16) & 0xff) + ((c) & 0xff00) + ((c) & 0xff000000))

/* The next vertex's colour and UVs, set before NuRndrAddVtx2d/3d adds it (names ours). */
static __inline void NuRndrVtxCol2d(NUCOLOUR32 col) {
    if (!nurndrq_skip2d) {
        ((NUVTX_TLTC1 *)nurndrq_vb[0].ptr)->diffuse = NURNDR_D3DCOLOUR(col);
    }
}

static __inline void NuRndrVtxUV2d(float u, float v) {
    NUVTX_TLTC1 *vtx;

    if (!nurndrq_skip2d) {
        vtx = (NUVTX_TLTC1 *)nurndrq_vb[0].ptr;
        vtx->tc[0] = u;
        vtx->tc[1] = v;
    }
}

static __inline void NuRndrVtxCol3d(NUCOLOUR32 col) {
    if (!nurndrq_skip3d) {
        ((NUVTX_TLCTC1 *)nurndrq_vb[1].ptr)->diffuse = NURNDR_D3DCOLOUR(col);
    }
}

static __inline void NuRndrVtxUV3d(float u, float v) {
    NUVTX_TLCTC1 *vtx;

    if (!nurndrq_skip3d) {
        vtx = (NUVTX_TLCTC1 *)nurndrq_vb[1].ptr;
        vtx->tc[0] = u;
        vtx->tc[1] = v;
    }
}

/* NuRndrAddVtx3d (nuqfnt.c) as an inline copy: pc/nurndr2d.c's sphere loops and pc/nustream.c's triangle strips have it written out,
 * while the other 3D functions call the real one (name ours). */
static __inline void NuRndrAddVtx3dInline(float x, float y, float z) {
    NUVTX_TLCTC1 *v;

    v = (NUVTX_TLCTC1 *)nurndrq_vb[1].ptr;
    if (nurndrq_full3d || nurndrq_skip3d) {
        return;
    }
    if ((unsigned char *)(v + nurndrq_vb[1].start) >= nurndrq_vb[1].end) {
        nurndrq_skip3d = 1;
        return;
    }
    v->pnt.x = x;
    v->pnt.y = y;
    v->pnt.z = z;
    v++;
    nurndrq_vb[1].ptr = (unsigned char *)v;
    ((NURNDRQCMDPRIM *)nurndrq_tail3d)->nverts++;
}

/* Pushes and pops the coordinate mode for screen-space vertices; the stack holds 16
 * (names ours). */
static __inline void NuRndrPushCoordMode(int mode) {
    if (nurndr_coord_sp < 15) {
        nurndr_coord_sp++;
        NuRndrSetCoordMode(mode);
    }
}

static __inline void NuRndrPopCoordMode(void) {
    if (nurndr_coord_sp > 0) {
        nurndr_coord_sp--;
        NuRndrSetCoordMode(nurndr_coord_mode[nurndr_coord_sp]);
    }
}

/* Ends a 3D primitive: a dropped one gets no vertices. */
static __inline void NuRndrEnd3d(void) {
    if (!nurndrq_full3d && nurndrq_skip3d) {
        ((NURNDRQCMDPRIM *)nurndrq_tail3d)->nverts = 0;
    }
}

/* pc/nurndr2d.c (names ours unless PS2). */
void NuRndrAddVtx2d(float x, float y);
void NuRndrAddVtx2dZ(float x, float y, float z);
void NuRndrTriLines3d(NUVEC *a, NUVEC *b, NUVEC *c, NUCOLOUR32 col);
void NuRndrLine2di(int x1, int y1, int x2, int y2, NUCOLOUR32 col, NUMTL *mtl);
void NuRndrRect2di(int x, int y, int w, int h, NUCOLOUR32 col, NUMTL *mtl);
void NuRndrRectUV2di(int x, int y, int w, int h, float u0, float v0, float u1, float v1, NUCOLOUR32 col, NUMTL *mtl);
void NuRndrLineRect2di(int x, int y, int w, int h, NUCOLOUR32 col, NUMTL *mtl);
void NuRndrGradRect2di(int x, int y, int w, int h, NUCOLOUR32 *col, NUMTL *mtl);
void NuRndrLineStrip2di(int *pts, float *uvs, int cnt, NUCOLOUR32 col, NUMTL *mtl);
void NuRndrTriStrip2di(int *pts, float *uvs, int cnt, NUCOLOUR32 col, NUMTL *mtl);
int NuRndrLine3d(NUVTX_TC1 *vtx, NUMTL *mtl, NUMTX *wm);
int NuRndrTriStrip3dClip(NUVTX_TC1 *vtx, int cnt, NUMTX *wm, NUMTL *mtl);
void NuRndr3dLine(float x0, float y0, float z0, float x1, float y1, float z1, unsigned int colour);
void NuRndrSphereMtx(NUMTX *mtx, NUCOLOUR32 col, int segs, NUMTL *mtl);
void NuRndrWireBox(NUVEC *min, NUVEC *max, NUMTX *mtx, NUCOLOUR32 col);

/* nurndr_gen.c */
void NuRndrSphere(NUVEC *pos, float radius, unsigned int col, float yscale);
void NuRndrSphereEx(NUVEC *pos, float radius, unsigned int col, float yscale, int step);

/* nuqfnt.c (name ours). */
void NuRndrAddVtx3d(float x, float y, float z);

/* PC renderer pieces, not decompiled yet (nu3d_stubs.c; names ours). */
int NuRndrFogEnable(int enable);
/* Takes the environment mapping matrix (0x53aee0, a stub; the name is ours): copies it to the
 * renderer's and flips the sign of its _11. Returns -1. */
int NuRndrSetEnvMapMtx(NUMTX *mtx);
void NuRndrItem(NURNDRITEM *item);
void NuRndrFlushVerts(void);
void NuRndrUpdateEnvRotation(void);
void NuRndrQueueDraw(void);
void NuRndrQueueDrawScreen(void);
void NuRndrStencilShadows(void);
void NuRndrFlushPrims(void);
void NuRndrFlush(int endflags);

/* Render target size in pixels (nurndr_gen.c). */
extern int nurndr_pixel_width;
extern int nurndr_pixel_height;

/* Virtual screen centre and size, and scissor resolution (PS2: nups2/ps2video.c; PC file
 * unknown). */
extern int PS2_VCNTR_X;
extern int PS2_VCNTR_Y;
extern int PS2_VREZ_W;
extern int PS2_VREZ_H;
extern int PS2_SREZ_W;
extern int PS2_SREZ_H;

typedef struct nucolour4_s {
    float r;
    float g;
    float b;
    float a;
} NUCOLOUR4;

/* Transformed, lit vertex with one texture coordinate (screen space). */

/* PS2: nu3d/ps2/nurndr.c, not decompiled yet. */
int NuRndrLineStrip2d(NUVTX_TLTC1 *vtx, NUMTL *mtl, int cnt);

/* PS2: nu3d/ps2/nustream.c, not decompiled yet. */
int NuRndrSetSpecularLight(NUVEC *dir, NUCOLOUR4 *intensity);

/* pc/nurndrstat.c (PS2: nu3d/ps2/nurndrstat.c and nustream.c's light setters). */
extern NUGLOBALRNDRSTATE render_state;
void RndrStateClear(NURNDRSTATE *state);
int NuRndrSetAmbientLight(NUVEC *c0);
int NuRndrSetDirectionalLights(NUVEC *d0, NUCOLOUR3 *c0, NUVEC *d1, NUCOLOUR3 *c1, NUVEC *d2, NUCOLOUR3 *c2);
int NuRndrStateUpdateCameraState(void);
void NuRndrFogMode(int enable);
void NuRndrFogSet(float fognear, float fogfar, unsigned int colour, float density);
void RndrStateResetGlobalState(NUGLOBALRNDRSTATE *state);
void RndrStateResetSharedGlobalState(void);
NUGLOBALRNDRSTATE *RndrStateGetSharedGlobalState(void);
void RndrStateSetConstAlphaTint(unsigned int const_alpha_enabled, unsigned int const_tint_enabled, float const_alpha, NUCOLOUR3 *const_tint, NUMTL *mtl);
void NuRndrUpdateCameraPlane(void);
void NuRndrGetSpecularMtx(NUMTX *out, NUMTL *mtl);
void NuRndrSetSpecularMtx(NUMTX *m);
void NuRndrAxisArrowsMtx(NUMTX *mtx, float size, NUMTL *mtl);

/* Bursts: one graphics object drawn at many matrices (PS2: nu3d/ps2/nurndr.c). */
typedef void nurndrburst_fn(RNDRSTREAM *rs, NUMTX *mtx, int outcode);
int NuRndrBurstObjBegin(NUGOBJ *gobj, nurndrburst_fn *fn);
int NuRndrBurstObjAdd(NUMTX *wm);
void NuRndrBurstObjEnd(void);

/* Post-effect parameters (PS2 layouts). */
typedef struct nudofparameters {
    int hasDepthOfField;
    float aperture;
    float focalLength;
    float focalPlane;
} NUDOFPARAMETERS;

typedef struct nucameramotionblurparameters {
    int hasMotion;
    int applyMotion;
    NUMTX viewProj;
    NUMTX preViewProj;
    float timeElapsed;
    float shutterSpeed;
    float threshold;
} NUCAMERAMOTIONBLURPARAMETERS;

/* nurndr_gen.c */
extern int NuRndr_ShadowScene;
extern int global_GobjIsReflectedGeometry;
extern int global_GobjIsShadowReceive;
extern NUCAMERAMOTIONBLURPARAMETERS NuRndr_cameraMotionBlur;
extern NUDOFPARAMETERS NuRndr_depthOfField;
int NuRndIsReflectionGobj(void);
void NuRndrStartShadowReceiveRender(void);
void NuRndrEndShadowReceiveRender(void);
void NuDepthOfFieldEffect(float aperture, float focalLength, float planeInFocus);
void NuCameraMotionBlurEffect(NUMTX *viewProj, NUMTX *preViewProj, float timeElapsed, float shutterSpeed, float threshold);
void NuDynamicLightingRenderShadows(void);
extern float global_windscale;
extern float global_windspeed;
extern unsigned int global_frame_count;
void WindShear(NUMTX *windmtx, NUMTX *instmtx, int wind_scale, int wind_speed);

/* nudlist.c */
void NuDisplayListUpdateSpecial(NUHSPECIAL *hspec);
int NuDisplayListRndrSpecial(NUHSPECIAL *special, NUMTX *mtx, int skinned, NUMTX *skin_mtx, DEFORMERWEIGHTSARRAY *blend_vals);

/* A light that casts shadows: its matrices, then the list its shadow casters are drawn
 * into (PS2 layout up to there; the rest isn't placed). */
typedef struct nudynamiclight_s {
    NUMTX view;
    NUMTX projection;
    NUMTX warpTransform;
    NUMTX warpTransformInverse;
    NUMTX shadowTransform;
    NUVEC4 projectionParams;
    NUDISPLAYLIST geometryDList;
} NUDYNAMICLIGHT;

/* nurndr_gen.c globals and PS2 nurndr/nustream functions, not decompiled yet
 * (nu3d_stubs.c). */
extern NUDYNAMICLIGHT *NuRndr_shadowLight;
extern int nurndr_force_lod;

#endif
