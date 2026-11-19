#include "nuanimbuffer.h"
#include "nucamera.h"
#include "nuhgobj.h"
#include "nudlist.h"
#include "nulight.h"
#include "numtl.h"
#include "nuportal.h"
#include "nuqfnt.h"
#include "nurndr.h"
#include "nutex.h"
#include "nuvport.h"

/* nu3d functions and globals the decompiled code uses, not decompiled yet. */

// GLOBAL: BIONICLE 0x348f748
NUDYNAMICLIGHT *NuRndr_shadowLight;

// GLOBAL: BIONICLE 0x348f750
int nurndr_force_lod;

// GLOBAL: BIONICLE 0x348f754
NUMTL *nurndr_forced_mtl;

// GLOBAL: BIONICLE 0x348f758
NUMTL **nurndr_forced_mtl_table;

// GLOBAL: BIONICLE 0x348f75c
int nurndr_nforced_mtls;

// GLOBAL: BIONICLE 0x348f764
int nurndr_pixel_width;

// GLOBAL: BIONICLE 0x348f768
int nurndr_pixel_height;

/* nurndr state the scene renderer uses (names ours): flags (bit 0: skip scene
 * instances), the instance count and a counter it resets. */
// GLOBAL: BIONICLE 0x3513d58
unsigned char nurndr_unknown_3513d58;

// GLOBAL: BIONICLE 0x3513d5c
int nurndr_unknown_3513d5c;

// GLOBAL: BIONICLE 0x3513d60
int nurndr_unknown_3513d60;

// GLOBAL: BIONICLE 0x617110
int PS2_VCNTR_X = 320;

// GLOBAL: BIONICLE 0x617114
int PS2_VCNTR_Y = 240;

// GLOBAL: BIONICLE 0x616bd8
int PS2_VREZ_W = 640;

// GLOBAL: BIONICLE 0x616bdc
int PS2_VREZ_H = 224;

// GLOBAL: BIONICLE 0x616be0
int PS2_SREZ_W = 4096;

// GLOBAL: BIONICLE 0x616be4
int PS2_SREZ_H = 4096;

/* PC scratch memory (pcapi; built without optimisation). */
// STUB: BIONICLE 0x5807f0
void *NuScratchAlloc32(int size) {
    return NULL;
}

// STUB: BIONICLE 0x580890
void NuScratchRelease(void) {
}

/* pc/nurndr: start and finish a render scene for 2D effects (names as saga-pc's). */
// STUB: BIONICLE 0x53aca0
int NuRndrBeginScene(int hRT) {
    return 0;
}

// STUB: BIONICLE 0x53d230
void NuRndrEndScene(void) {
}

// STUB: BIONICLE 0x53acd0
int NuRndrBeginSceneEx(int id, int layer, int mode) {
    return 0;
}

// STUB: BIONICLE 0x53d2b0
void NuRndrEndSceneEx(int id) {
}

/* nuwater.c (PC): theta_step = speed * 0.1. */
// STUB: BIONICLE 0x58baf0
void NuWaterSpeed(float speed) {
}



// STUB: BIONICLE 0x53ae40
int NuRndrSwapScreenEx(int hRT, void (*fn)()) {
    return 0;
}

// STUB: BIONICLE 0x53b5a0
int NuRndrGScnObjClipFlag(NUGOBJ *gobj, NUMTX *wm, int outcode) {
    return 0;
}

// STUB: BIONICLE 0x53af10
DEFORMERWEIGHTSARRAY *NuRndrCreateBlendShapeDeformerWeightsArray(int nweights) {
    return 0;
}

// STUB: BIONICLE 0x53af60
DEFORMERWEIGHTSARRAY **NuRndrCreateBlendShapeDWAPointers(int nlayers) {
    return 0;
}

// STUB: BIONICLE 0x53cdc0
int NuHGobjRndrMtxDwa(NUHGOBJ *hgobj, NUMTX *wm, int nlayers, short *layers, NUMTX *mtx_array, DEFORMERWEIGHTSARRAY **array_dwa, int forceshadow) {
    return 0;
}

// STUB: BIONICLE 0x53da80
int NuCameraClipTestExtents(NUVEC *min, NUVEC *max, NUMTX *wm, float farclip, int clip_to_screen) {
    return 0;
}

/* A PC camera-dependent helper NuRndrStateUpdateCameraState calls: stores the camera
 * position and its distance along the view direction (name ours). */
// STUB: BIONICLE 0x533560
void NuRndrUpdateCameraPlane(void) {
}

/* Sets a shader description to its defaults (name ours). */
// STUB: BIONICLE 0x544760
void NuShaderMtlDescInit(NUSHADERMTLDESC *desc) {
}

/* Releases and builds the PC shader of a material's description (names ours). */
// STUB: BIONICLE 0x58b980
void NuPCShaderRelease(int shader) {
}

// STUB: BIONICLE 0x58ba70
int NuPCShaderCreate(NUSHADERMTLDESC *desc, NUMTL *mtl) {
    return 0;
}

/* pc/nugobj.c: releases a geometry's buffers (name ours). */
// STUB: BIONICLE 0x558670
void NuPCGeomRelease(void *geom) {
}

/* The PC shader data for a vertex shader id (name ours). */
// STUB: BIONICLE 0x58b470
void *NuPCShaderLookup(unsigned int flags) {
    return NULL;
}

// STUB: BIONICLE 0x53b090
int NuRndrSetSpecularLight(NUVEC *dir, NUCOLOUR4 *intensity) {
    return 0;
}











/* Turns Direct3D fog on or off; returns the old setting (name ours). */
// STUB: BIONICLE 0x53aeb0
int NuRndrFogEnable(int enable) {
    return 0;
}

/* Draws a material's render item (name ours). */
// STUB: BIONICLE 0x53c4b0
void NuRndrItem(NURNDRITEM *item) {
}

/* PC end-of-scene passes NuMtlRender calls (names ours): flushing the buffered
 * vertices, the environment rotation from the camera's heading, the queued draws
 * (in world space, then on screen), the stencil shadows and the buffered primitives. */
// STUB: BIONICLE 0x53b400
void NuRndrFlushVerts(void) {
}

// STUB: BIONICLE 0x558e60
void NuRndrUpdateEnvRotation(void) {
}


// STUB: BIONICLE 0x558c30
void NuRndrStencilShadows(void) {
}

// STUB: BIONICLE 0x5340b0
void NuRndrFlushPrims(void) {
}

/* The camera of a shadow-casting light, or -1 if there isn't one (name ours). */
// STUB: BIONICLE 0x558240
int NuRndrGetShadowCamera(int index, NUCAMERA *camera) {
    return -1;
}

/* Whether stencil shadows are on: a check of PC device and option flags (name ours). */
// STUB: BIONICLE 0x558140
int NuRndrShadowsEnabled(void) {
    return 0;
}

/* Whether the fx item pass is off: a check of PC device and option flags (name ours). */
// STUB: BIONICLE 0x558180
int NuRndrFxItemsDisabled(void) {
    return 0;
}

/* A render item's distance for the render lists: always 0.0f, from a constant (name
 * ours). */
// STUB: BIONICLE 0x59f230
float NuRndrItemDistance(NURNDRITEM *item) {
    return 0.0f;
}

/* Fog colour black (for additive blending), and back (names ours). */
// STUB: BIONICLE 0x53ae60
void NuRndrFogBlack(void) {
}

// STUB: BIONICLE 0x53ae80
void NuRndrFogRestore(void) {
}

// STUB: BIONICLE 0x551ab0
int ANI_SimpleAni3PlayerV4Joint(ANI3_ANIMHEADER *AHdr, float Frame, NUANIMBUFF *AnimBuf, int NumJoints, int StartJoint) {
    return 0;
}

// STUB: BIONICLE 0x552180
int ANI_SimpleAni3PlayerV4Joint_Blend(ANI3_ANIMHEADER *AHdr, float Frame, NUANIMBUFF *AnimBuf, float ABlend, int NumJoints, int StartJoint, NUVEC *Trans1) {
    return 0;
}

/* pcapi: a texture's surface for a level, and a texture created (as a render target if
 * rendertarget) (names ours). */
// STUB: BIONICLE 0x57b9d0
void PCGetSurfaceLevel(void *tex, int level, void **surface) {
}

// STUB: BIONICLE 0x57bda0
void PCCreateTexture(int format, int width, int height, int levels, int rendertarget, void **tex) {
}

/* pcapi: a texture's surface description for a level (name ours). */
// STUB: BIONICLE 0x57ba10
void *PCGetTextureDesc(void *tex, int level) {
    return NULL;
}




/* pc/nugobj.c */
// STUB: BIONICLE 0x5586d0
void NuGobjDestroy(NUGOBJ *gobj) {
}

/* nurndr_gen.c: draws a matrix's axes as arrows (debug) */
// STUB: BIONICLE 0x543f50
void NuRndrAxisArrowsMtx(NUMTX *mtx, float size, NUMTL *mtl) {
}

// STUB: BIONICLE 0x53b040
int NuRndrBurstObjBegin(NUGOBJ *gobj, nurndrburst_fn *fn) {
    return 0;
}

// STUB: BIONICLE 0x53ccb0
int NuRndrBurstObjAdd(NUMTX *wm) {
    return 0;
}

// STUB: BIONICLE 0x53c6b0
void NuRndrBurstObjEnd(void) {
}

