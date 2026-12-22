#include "nulight.h"

#include "nucamera.h"
#include "nufloat.h"
#include "nurndr.h"
#include "nuvec.h"
#include "nuvec4.h"
#include "nutrig.h"
#include "nuvu0.h"

#include <string.h>

/* PC nulight.o (0x54c450-0x54dc75). Most of the PS2 file is GS packet code; the PC keeps
 * the add materials and fog, has its own light slots, and starts with three water
 * helpers (PS2: nuwater.c; the PC's NuWaterSpeed and BuildWaterTable sit elsewhere). */

// GLOBAL: BIONICLE 0x348d758
static int water_use_ref_tables;

// GLOBAL: BIONICLE 0x348d760
static int nwater_tables;

/* A COM object's Release, through its vtable. */
typedef struct nulightcomvtbl_s {
    void *QueryInterface;
    void *AddRef;
    unsigned long(__stdcall *Release)(void *self);
} NULIGHTCOMVTBL;

typedef struct nulightcomobj_s {
    NULIGHTCOMVTBL *lpVtbl;
} NULIGHTCOMOBJ;

/* The water's copy of the screen (PS2: a render target handle). */
// GLOBAL: BIONICLE 0x348d76c
static NULIGHTCOMOBJ *nuwater_rt;

// GLOBAL: BIONICLE 0x348d770
static NULIGHTSLOT lights[8];

/* The slot lists (names ours): free count, free head, used head. */
// GLOBAL: BIONICLE 0x616c90
int nulight_nfree = 8;

// GLOBAL: BIONICLE 0x616c94
int nulight_free = -1;

// GLOBAL: BIONICLE 0x616c98
int nulight_used = -1;

// GLOBAL: BIONICLE 0x348dc64
int nulight_unknown_348dc64;

// GLOBAL: BIONICLE 0x348dc68
int nulight_unknown_348dc68;

// GLOBAL: BIONICLE 0x35bc430
NUMTL *NuLightAddMat;

// GLOBAL: BIONICLE 0x35bd240
NUMTL *NuLightAddMat2;

// GLOBAL: BIONICLE 0x616ca4
int NuLgtSeed = 12345;

// GLOBAL: BIONICLE 0x35bc440
NuLgtLaserDataType NuLgtLaserData[64];

// GLOBAL: BIONICLE 0x35bc3c0
int NuLgtLaserCnt;

// GLOBAL: BIONICLE 0x35bbf60
int NuLgtLaserOldCnt;

// GLOBAL: BIONICLE 0x35bc3e0
NULGTARCMTL NuLgtArcMtl[4];

// GLOBAL: BIONICLE 0x35bbf80
NuLgtArcLaserDataType NuLgtArcLaserData[16];

// GLOBAL: BIONICLE 0x35bd244
int NuLgtArcLaserFrame;

// GLOBAL: BIONICLE 0x35bc434
int NuLgtArcLaserCnt;

// GLOBAL: BIONICLE 0x35bbf64
int NuLgtArcLaserOldCnt;

// FUNCTION: BIONICLE 0x54c450
void NuWaterReset(void) {
    water_use_ref_tables = 1;
    nwater_tables = 0;
}

/* Releases the water's screen copy before the device is reset (name ours). */
// FUNCTION: BIONICLE 0x54c470
void NuWaterReleaseForReset(void) {
    if (nuwater_rt != NULL) {
        nuwater_rt->lpVtbl->Release(nuwater_rt);
        nuwater_rt = NULL;
    }
}

/* The water at half the game speed (ProcessScreenDump passes 0 while paused; name ours). */
// FUNCTION: BIONICLE 0x54c490
void NuWaterTimeScale(float scale) {
    NuWaterSpeed(scale * 0.5f);
}

/* PC: blur and haze are ignored; the last argument is the fog density. */
// FUNCTION: BIONICLE 0x54c4b0
void NuLightFogG(float fognear, float fogfar, unsigned int colour, int blur, int haze, int unknown, float density) {
    NuRndrFogMode(1);
    NuRndrFogSet(fognear, fogfar, colour, density);
}

// FUNCTION: BIONICLE 0x54c4e0
void NuLightMatInit(void) {
    NuLightAddMat = NuMtlCreate(1);
    NuLightAddMat->diffuse.r = 1.0f;
    NuLightAddMat->diffuse.g = 1.0f;
    NuLightAddMat->diffuse.b = 1.0f;
    NuLightAddMat->attrib.cull = 2;
    NuLightAddMat->attrib.zmode = 1;
    NuLightAddMat->alpha = 0.999f;
    NuLightAddMat->attrib.alpha = 1;
    NuLightAddMat->attrib.afail = 1;
    NuLightAddMat->attrib.utc = 1;
    NuLightAddMat->attrib.vtc = 1;
    NuLightAddMat->attrib.lighting = 2;
    NuLightAddMat->tid = 0;
    NuLightAddMat->sort_pri = 0x100;
    NuMtlUpdate(NuLightAddMat);
    NuLightAddMat2 = NuMtlCreate(1);
    NuLightAddMat2->diffuse.r = 1.0f;
    NuLightAddMat2->diffuse.g = 1.0f;
    NuLightAddMat2->diffuse.b = 1.0f;
    NuLightAddMat2->attrib.cull = 2;
    NuLightAddMat2->attrib.zmode = 1;
    NuLightAddMat2->alpha = 0.999f;
    NuLightAddMat2->attrib.alpha = 2;
    NuLightAddMat2->attrib.afail = 1;
    NuLightAddMat2->attrib.utc = 1;
    NuLightAddMat2->attrib.vtc = 1;
    NuLightAddMat2->attrib.lighting = 2;
    NuLightAddMat2->tid = 0;
    NuLightAddMat2->sort_pri = 0x100;
    NuMtlUpdate(NuLightAddMat2);
}

/* Draws the arcing lasers added this frame (NuLgtArcLaser): each beam is cut into
 * segments bent along lasdir by a half sine, with random wobble, and drawn as triangle
 * pairs with NuLgtArcMtl[0]. */
// FUNCTION: BIONICLE 0x54c6c0
void NuLgtArcLaserDraw(int paused) {
    NUVEC4 *pnts;
    NUMTX *vpcsmtx;
    int n;
    float rhw;
    float lp;
    float nlp;
    float lpmax;
    float step;
    float f;
    float rx;
    float ry;
    float wx;
    float wy;
    float wob;
    float us[4];
    float vs[4];
    NUVEC norm;
    NUVEC norm2;

    vs[0] = NuLgtArcMtl[0].V0;
    vs[1] = NuLgtArcMtl[0].V0;
    vs[2] = NuLgtArcMtl[0].V1;
    vs[3] = NuLgtArcMtl[0].V1;
    if (paused) {
        NuLgtArcLaserCnt = NuLgtArcLaserOldCnt;
    }
    if (NuLgtArcMtl[0].Mtl == NULL || NuLgtArcLaserCnt == 0) {
        NuLgtArcLaserOldCnt = 0;
        return;
    }
    pnts = NuScratchAlloc32(0xc0);
    vpcsmtx = NuCameraGetVPCSMtx();
    if (NuRndrBeginSceneEx(1, 2, 0)) {
        NuRndrPushCoordMode(0);
        NuRndrBegin2d(0, 5, NuLgtArcMtl[0].Mtl);
        for (n = 0; n < NuLgtArcLaserCnt; n++) {
            pnts[4].x = NuLgtArcLaserData[n].start.x;
            pnts[4].y = NuLgtArcLaserData[n].start.y;
            pnts[4].z = NuLgtArcLaserData[n].start.z;
            pnts[4].w = 1.0f;
            NuVec4MtxTransformH(&pnts[4], &pnts[4], vpcsmtx);
            pnts[5].x = NuLgtArcLaserData[n].target.x;
            pnts[5].y = NuLgtArcLaserData[n].target.y;
            pnts[5].z = NuLgtArcLaserData[n].target.z;
            pnts[5].w = 1.0f;
            NuVec4MtxTransformH(&pnts[5], &pnts[5], vpcsmtx);
            if (!(pnts[4].w >= 0.5f) && !(pnts[5].w >= 0.5f)) {
                continue;
            }
            if (pnts[4].w < 0.5f) {
                pnts[6].x = (NuLgtArcLaserData[n].start.x - NuLgtArcLaserData[n].target.x) * (pnts[5].w - 0.5f) /
                                (pnts[5].w - pnts[4].w) +
                            NuLgtArcLaserData[n].target.x;
                pnts[6].y = (NuLgtArcLaserData[n].start.y - NuLgtArcLaserData[n].target.y) * (pnts[5].w - 0.5f) /
                                (pnts[5].w - pnts[4].w) +
                            NuLgtArcLaserData[n].target.y;
                pnts[6].z = (NuLgtArcLaserData[n].start.z - NuLgtArcLaserData[n].target.z) * (pnts[5].w - 0.5f) /
                                (pnts[5].w - pnts[4].w) +
                            NuLgtArcLaserData[n].target.z;
                pnts[6].w = 1.0f;
            } else {
                pnts[6].x = NuLgtArcLaserData[n].start.x;
                pnts[6].y = NuLgtArcLaserData[n].start.y;
                pnts[6].z = NuLgtArcLaserData[n].start.z;
                pnts[6].w = 1.0f;
            }
            if (pnts[5].w < 0.5f) {
                pnts[7].x = (NuLgtArcLaserData[n].target.x - NuLgtArcLaserData[n].start.x) * (pnts[4].w - 0.5f) /
                                (pnts[4].w - pnts[5].w) +
                            NuLgtArcLaserData[n].start.x;
                pnts[7].y = (NuLgtArcLaserData[n].target.y - NuLgtArcLaserData[n].start.y) * (pnts[4].w - 0.5f) /
                                (pnts[4].w - pnts[5].w) +
                            NuLgtArcLaserData[n].start.y;
                pnts[7].z = (NuLgtArcLaserData[n].target.z - NuLgtArcLaserData[n].start.z) * (pnts[4].w - 0.5f) /
                                (pnts[4].w - pnts[5].w) +
                            NuLgtArcLaserData[n].start.z;
                pnts[7].w = 1.0f;
            } else {
                pnts[7].x = NuLgtArcLaserData[n].target.x;
                pnts[7].y = NuLgtArcLaserData[n].target.y;
                pnts[7].z = NuLgtArcLaserData[n].target.z;
                pnts[7].w = 1.0f;
            }
            NuVec4MtxTransformH(&pnts[4], &pnts[6], vpcsmtx);
            NuVec4ScaleXYZVU0(&pnts[4], &pnts[4], 1.0f / pnts[4].w);
            NuVec4MtxTransformH(&pnts[5], &pnts[7], vpcsmtx);
            NuVec4ScaleXYZVU0(&pnts[5], &pnts[5], 1.0f / pnts[5].w);
            norm.x = (pnts[5].y - pnts[4].y) * ((float)nurndr_pixel_width * (1.0f / 240.0f));
            norm.y = pnts[4].x - pnts[5].x;
            norm.z = 0.0f;
            NuVecNorm(&norm, &norm);
            norm.x = norm.x * (((float)nurndr_pixel_width * (150.0f / 240.0f)) * NuLgtArcLaserData[n].sizew);
            norm.y = norm.y * NuLgtArcLaserData[n].sizew * 150.0f;
            pnts[7].x -= pnts[6].x;
            pnts[7].y -= pnts[6].y;
            pnts[7].z -= pnts[6].z;
            pnts[7].w -= pnts[6].w;
            step = NuFsqrt(pnts[7].x * pnts[7].x + pnts[7].y * pnts[7].y + pnts[7].z * pnts[7].z);
            if (!(step > 0.0f)) {
                continue;
            }
            pnts[10].x = NuLgtArcLaserData[n].lasdir.x;
            pnts[10].y = NuLgtArcLaserData[n].lasdir.y;
            pnts[10].z = NuLgtArcLaserData[n].lasdir.z;
            f = pnts[10].x * pnts[10].x + pnts[10].y * pnts[10].y + pnts[10].z * pnts[10].z;
            if (f > 0.0f) {
                f = NuLgtArcLaserData[n].arcsize / NuFsqrt(f);
            }
            pnts[10].x *= f;
            pnts[10].y *= f;
            pnts[10].z *= f;
            NuLgtSeed = NuLgtArcLaserData[n].seed;
            step = NuLgtArcLaserData[n].sizel / step;
            if (step > 1.0f) {
                step = 1.0f;
            }
            us[2] = NuLgtArcMtl[0].U0;
            us[3] = NuLgtArcMtl[0].U1;
            pnts[4].x = pnts[6].x;
            pnts[4].y = pnts[6].y;
            pnts[4].z = pnts[6].z;
            pnts[4].w = 1.0f;
            NuVec4MtxTransformH(&pnts[4], &pnts[4], vpcsmtx);
            NuVec4ScaleXYZVU0(&pnts[4], &pnts[4], 1.0f / pnts[4].w);
            pnts[1].x = pnts[4].x;
            pnts[1].y = pnts[4].y;
            pnts[1].z = pnts[4].z;
            pnts[3].x = pnts[4].x;
            pnts[3].y = pnts[4].y;
            pnts[3].z = pnts[4].z;
            lpmax = 1.0f - step * 1.5f;
            lp = 0.0f;
            do {
                nlp = lp + step;
                if (nlp >= 1.0f) {
                    pnts[5].x = pnts[7].x + pnts[6].x;
                    pnts[5].y = pnts[6].y + pnts[7].y;
                    pnts[5].z = pnts[6].z + pnts[7].z;
                    us[2] = (1.0f - lp) / step * (NuLgtArcMtl[0].U0 - NuLgtArcMtl[0].U1) + NuLgtArcMtl[0].U1;
                } else {
                    pnts[5].x = NU_SIN_LUT((int)(nlp * 32768.0f)) * pnts[10].x + nlp * pnts[7].x + pnts[6].x;
                    pnts[5].y = pnts[10].y * NU_SIN_LUT((int)(nlp * 32768.0f)) + nlp * pnts[7].y + pnts[6].y;
                    pnts[5].z = nlp * pnts[7].z + NU_SIN_LUT((int)(nlp * 32768.0f)) * pnts[10].z + pnts[6].z;
                }
                pnts[5].w = 1.0f;
                NuVec4MtxTransformH(&pnts[5], &pnts[5], vpcsmtx);
                rhw = 1.0f / pnts[5].w;
                NuVec4ScaleXYZVU0(&pnts[5], &pnts[5], rhw);
                if (lp < lpmax && NuLgtSeed != 0) {
                    NuLgtSeed = (NuLgtSeed * 0x24cd + 1) & 0xffff;
                    wob = (float)((NuLgtSeed & 0xff) - 0x80) * NuLgtArcLaserData[n].sizewob * rhw;
                    wx = wob * norm.x;
                    wy = wob * norm.y;
                } else {
                    wx = 0.0f;
                    wy = 0.0f;
                }
                norm2.x = rhw * norm.x;
                norm2.y = rhw * norm.y;
                pnts[2].z = pnts[5].z;
                pnts[0].z = pnts[5].z;
                pnts[0].x = rx = pnts[5].x - norm2.x + wx;
                pnts[0].y = ry = pnts[5].y - norm2.y + wy;
                pnts[2].x = (pnts[5].x + wx) + norm2.x;
                pnts[2].y = (pnts[5].y + wy) + norm2.y;
                if (!(rx < -50.0f && pnts[1].x < 50.0f) && !(rx > 700.0f && pnts[1].x > 700.0f) &&
                    !(ry < -50.0f && pnts[1].y < -50.0f) && !(ry > 530.0f && pnts[1].y > 530.0f)) {
                    NuRndrVtxCol2d(NuLgtArcLaserData[n].col);
                    NuRndrVtxUV2d(us[2], vs[0]);
                    NuRndrAddVtx2dZ(pnts[0].x, pnts[0].y, pnts[0].z);
                    NuRndrVtxCol2d(NuLgtArcLaserData[n].col);
                    NuRndrVtxUV2d(us[3], vs[1]);
                    NuRndrAddVtx2dZ(pnts[1].x, pnts[1].y, pnts[1].z);
                    NuRndrVtxCol2d(NuLgtArcLaserData[n].col);
                    NuRndrVtxUV2d(us[2], vs[2]);
                    NuRndrAddVtx2dZ(pnts[2].x, pnts[2].y, pnts[2].z);
                    NuRndrVtxCol2d(NuLgtArcLaserData[n].col);
                    NuRndrVtxUV2d(us[3], vs[1]);
                    NuRndrAddVtx2dZ(pnts[1].x, pnts[1].y, pnts[1].z);
                    NuRndrVtxCol2d(NuLgtArcLaserData[n].col);
                    NuRndrVtxUV2d(us[3], vs[3]);
                    NuRndrAddVtx2dZ(pnts[3].x, pnts[3].y, pnts[3].z);
                    NuRndrVtxCol2d(NuLgtArcLaserData[n].col);
                    NuRndrVtxUV2d(us[2], vs[2]);
                    NuRndrAddVtx2dZ(pnts[2].x, pnts[2].y, pnts[2].z);
                }
                pnts[1].x = pnts[0].x;
                pnts[1].y = pnts[0].y;
                pnts[1].z = pnts[0].z;
                pnts[3].x = pnts[2].x;
                pnts[3].y = pnts[2].y;
                pnts[3].z = pnts[2].z;
                lp = nlp;
            } while (lp < 1.0f);
        }
        NuRndrEnd2d();
        NuRndrPopCoordMode();
        NuRndrEndSceneEx(0);
        NuLgtArcLaserOldCnt = NuLgtArcLaserCnt;
        NuLgtArcLaserCnt = 0;
        if (!paused) {
            NuLgtArcLaserFrame++;
        }
    }
    NuScratchRelease();
}

/* Draws the lasers added this frame (NuLgtLaser) as strips of quads with
 * NuLgtArcMtl[0], each segment wobbled by the laser's seed. Paused, it redraws last
 * frame's. */
// FUNCTION: BIONICLE 0x54d150
void NuLgtLaserDraw(int paused) {
    float wob;
    int cb[2];
    NUVEC4 *pnts;
    NUMTX vpcsmtx;
    float aspect;
    int n;
    int id;
    int keepseed;
    int r;
    int g;
    int b;
    int a;
    int cr[2];
    int cg[2];
    int ca[2];
    float us[4];
    float vs[4];
    float dx;
    float dy;
    float dz;
    float len;
    float veclen;
    float step;
    float rhw;
    float lp;
    float nlp;
    float lpmax;
    float wx;
    float wy;
    NUVEC norm;
    NUVEC norm2;

    if (paused) {
        NuLgtLaserCnt = NuLgtLaserOldCnt;
    }
    if (NuLgtArcMtl[0].Mtl == NULL || 0 == NuLgtLaserCnt) {
        NuLgtLaserOldCnt = 0;
        return;
    }
    keepseed = NuLgtSeed;
    vs[0] = NuLgtArcMtl[0].V0;
    vs[1] = NuLgtArcMtl[0].V0;
    vs[2] = NuLgtArcMtl[0].V1;
    vs[3] = NuLgtArcMtl[0].V1;
    pnts = NuScratchAlloc32(0x80);
    NuCameraGetClipMtx(&vpcsmtx, NULL);
    aspect = (float)nurndr_pixel_width / nurndr_pixel_height;
    for (n = 0; n < NuLgtLaserCnt; n++) {
        pnts[4].x = NuLgtLaserData[n].start.x;
        pnts[4].y = NuLgtLaserData[n].start.y;
        pnts[4].z = NuLgtLaserData[n].start.z;
        pnts[4].w = 1.0f;
        NuVec4MtxTransformH(&pnts[4], &pnts[4], &vpcsmtx);
        pnts[5].x = NuLgtLaserData[n].end.x;
        pnts[5].y = NuLgtLaserData[n].end.y;
        pnts[5].z = NuLgtLaserData[n].end.z;
        pnts[5].w = 1.0f;
        NuVec4MtxTransformH(&pnts[5], &pnts[5], &vpcsmtx);
        if (!(pnts[4].w >= 0.5f) && !(pnts[5].w >= 0.5f)) {
            continue;
        }
        if (pnts[4].w < 0.5f) {
            if (NuLgtLaserData[n].fade == 0) {
                int col = NuLgtLaserData[n].col;
                r = col & 0xff;
                g = (col >> 8) & 0xff;
                b = (col >> 16) & 0xff;
                a = (col >> 24) & 0xff;
            } else {
                int col = NuLgtLaserData[n].col;
                r = (int)((float)(col & 0xff) * (pnts[5].w - 0.5f) / (pnts[5].w - pnts[4].w));
                g = (int)((float)((col >> 8) & 0xff) * (pnts[5].w - 0.5f) / (pnts[5].w - pnts[4].w));
                b = (int)((float)((col >> 16) & 0xff) * (pnts[5].w - 0.5f) / (pnts[5].w - pnts[4].w));
                a = (int)((float)((col >> 24) & 0xff) * (pnts[5].w - 0.5f) / (pnts[5].w - pnts[4].w));
            }
            pnts[6].x = (NuLgtLaserData[n].start.x - NuLgtLaserData[n].end.x) * (pnts[5].w - 0.5f) / (pnts[5].w - pnts[4].w) + NuLgtLaserData[n].end.x;
            pnts[6].y = (NuLgtLaserData[n].start.y - NuLgtLaserData[n].end.y) * (pnts[5].w - 0.5f) / (pnts[5].w - pnts[4].w) + NuLgtLaserData[n].end.y;
            pnts[6].z = (NuLgtLaserData[n].start.z - NuLgtLaserData[n].end.z) * (pnts[5].w - 0.5f) / (pnts[5].w - pnts[4].w) + NuLgtLaserData[n].end.z;
        } else {
            int col = NuLgtLaserData[n].col;
            r = col & 0xff;
            g = (col >> 8) & 0xff;
            b = (col >> 16) & 0xff;
            a = (col >> 24) & 0xff;
            pnts[6].x = NuLgtLaserData[n].start.x;
            pnts[6].y = NuLgtLaserData[n].start.y;
            pnts[6].z = NuLgtLaserData[n].start.z;
        }
        pnts[6].w = 1.0f;
        dz = pnts[6].z - NuLgtLaserData[n].end.z;
        dy = pnts[6].y - NuLgtLaserData[n].end.y;
        dx = pnts[6].x - NuLgtLaserData[n].end.x;
        len = NuFsqrt(dy * dy + dx * dx + dz * dz);
        if (pnts[5].w < 0.5f) {
            pnts[7].x = (NuLgtLaserData[n].end.x - NuLgtLaserData[n].start.x) * (pnts[4].w - 0.5f) / (pnts[4].w - pnts[5].w) + NuLgtLaserData[n].start.x;
            pnts[7].y = (NuLgtLaserData[n].end.y - NuLgtLaserData[n].start.y) * (pnts[4].w - 0.5f) / (pnts[4].w - pnts[5].w) + NuLgtLaserData[n].start.y;
            pnts[7].z = (NuLgtLaserData[n].end.z - NuLgtLaserData[n].start.z) * (pnts[4].w - 0.5f) / (pnts[4].w - pnts[5].w) + NuLgtLaserData[n].start.z;
        } else {
            pnts[7].x = NuLgtLaserData[n].end.x;
            pnts[7].y = NuLgtLaserData[n].end.y;
            pnts[7].z = NuLgtLaserData[n].end.z;
        }
        pnts[7].w = 1.0f;
        NuVec4MtxTransformH(&pnts[4], &pnts[6], &vpcsmtx);
        NuVec4ScaleXYZVU0(&pnts[4], &pnts[4], 1.0f / pnts[4].w);
        NuVec4MtxTransformH(&pnts[5], &pnts[7], &vpcsmtx);
        NuVec4ScaleXYZVU0(&pnts[5], &pnts[5], 1.0f / pnts[5].w);
        if (pnts[4].x < -1.0f && pnts[5].x < -1.0f) {
            continue;
        }
        if (pnts[4].x > 1.0f && pnts[5].x > 1.0f) {
            continue;
        }
        if (pnts[4].y < -1.0f && pnts[5].y < -1.0f) {
            continue;
        }
        if (pnts[4].y > 1.0f && pnts[5].y > 1.0f) {
            continue;
        }
        norm.x = (pnts[5].y - pnts[4].y) * aspect;
        norm.y = pnts[4].x - pnts[5].x;
        norm.z = 0.0f;
        NuVecNorm(&norm, &norm);
        norm.x = norm.x * NuLgtLaserData[n].sizew * aspect;
        norm.y = norm.y * NuLgtLaserData[n].sizew;
        pnts[7].x -= pnts[6].x;
        pnts[7].y -= pnts[6].y;
        pnts[7].z -= pnts[6].z;
        pnts[7].w -= pnts[6].w;
        /* The squares use the x87 copies of the differences just stored, not locals
         * rounded through memory, grouped (y*y + x*x) + z*z (0x54d656-0x54d666). */
        veclen = NuFsqrt((pnts[7].y * pnts[7].y + pnts[7].x * pnts[7].x) + pnts[7].z * pnts[7].z);
        if (!(veclen > 0.0f)) {
            continue;
        }
        step = NuLgtLaserData[n].sizel / veclen;
        NuLgtSeed = NuLgtLaserData[n].seed;
        if (step > 1.0f) {
            step = 1.0f;
        }
        us[0] = us[2] = NuLgtArcMtl[0].U0;
        us[1] = us[3] = NuLgtArcMtl[0].U1;
        pnts[4].x = pnts[6].x;
        pnts[4].y = pnts[6].y;
        pnts[4].z = pnts[6].z;
        pnts[4].w = 1.0f;
        NuVec4MtxTransformH(&pnts[4], &pnts[4], &vpcsmtx);
        rhw = 1.0f / pnts[4].w;
        NuVec4ScaleXYZVU0(&pnts[4], &pnts[4], rhw);
        if (len < NuLgtLaserData[n].enddist) {
            if (len < 0.0f) {
                rhw = rhw * NuLgtLaserData[n].endw;
            } else {
                rhw = (rhw * NuLgtLaserData[n].endw - rhw) * ((NuLgtLaserData[n].enddist - len) / NuLgtLaserData[n].enddist) + rhw;
            }
        }
        norm2.x = norm.x * rhw;
        norm2.y = norm.y * rhw;
        pnts[1].z = pnts[4].z;
        pnts[3].z = pnts[4].z;
        pnts[1].x = pnts[4].x - norm2.x;
        pnts[1].y = pnts[4].y - norm2.y;
        pnts[3].x = pnts[4].x + norm2.x;
        pnts[3].y = pnts[4].y + norm2.y;
        cg[0] = cg[1] = g;
        cb[0] = cb[1] = b;
        cr[0] = cr[1] = r;
        ca[0] = ca[1] = a;
        len -= NuLgtLaserData[n].sizel;
        lp = 0.0f;
        lpmax = 1.0f - step * 1.5f;
        do {
            nlp = lp + step;
            if (nlp >= 1.0f) {
                if (NuLgtLaserData[n].fade) {
                    ca[1] = 0;
                }
                pnts[5].x = pnts[7].x + pnts[6].x;
                pnts[5].y = pnts[6].y + pnts[7].y;
                pnts[5].z = pnts[7].z + pnts[6].z;
                us[0] = us[2] = (1.0f - lp) / step * (NuLgtArcMtl[0].U0 - NuLgtArcMtl[0].U1) + NuLgtArcMtl[0].U1;
            } else {
                if (NuLgtLaserData[n].fade) {
                    ca[1] = (int)((1.0f - lp - step) * a);
                }
                pnts[5].x = nlp * pnts[7].x + pnts[6].x;
                pnts[5].y = nlp * pnts[7].y + pnts[6].y;
                pnts[5].z = pnts[7].z * nlp + pnts[6].z;
            }
            pnts[5].w = 1.0f;
            NuVec4MtxTransformH(&pnts[5], &pnts[5], &vpcsmtx);
            rhw = 1.0f / pnts[5].w;
            NuVec4ScaleXYZVU0(&pnts[5], &pnts[5], rhw);
            if (len < NuLgtLaserData[n].enddist) {
                if (!(len < 0.0f)) {
                    rhw = (rhw * NuLgtLaserData[n].endw - rhw) * ((NuLgtLaserData[n].enddist - len) / NuLgtLaserData[n].enddist) + rhw;
                } else {
                    rhw = rhw * NuLgtLaserData[n].endw;
                }
            }
            if (lp < lpmax && NuLgtLaserData[n].seed != 0) {
                NuLgtSeed = (NuLgtSeed * 0x24cd + 1) & 0xffff;
                wob = (float)((NuLgtSeed & 0xff) - 0x80) * NuLgtLaserData[n].sizewab * rhw;
                wx = wob * norm.x;
                wy = wob * norm.y;
            } else {
                wx = 0.0f;
                wy = 0.0f;
            }
            norm2.x = norm.x * rhw;
            norm2.y = norm.y * rhw;
            pnts[0].z = pnts[5].z;
            pnts[2].z = pnts[5].z;
            pnts[0].x = pnts[5].x - norm2.x + wx;
            pnts[0].y = pnts[5].y - norm2.y + wy;
            pnts[2].x = wx + pnts[5].x + norm2.x;
            pnts[2].y = wy + pnts[5].y + norm2.y;
            NuRndrPushCoordMode(1);
            NuRndrBegin2d(1, 7, NuLgtArcMtl[0].Mtl);
            for (id = 0; 4 > id; id++) {
                NuRndrVtxCol2d((((((ca[1 - (id & 1)] << 8) | (cb[1 - (id & 1)] & 0xff)) << 8) |
                                 (cg[1 - (id & 1)] & 0xff))
                                << 8) |
                               (cr[1 - (id & 1)] & 0xff));
                NuRndrVtxUV2d(us[id], vs[id]);
                NuRndrAddVtx2dZ(pnts[id].x, pnts[id].y * -1.0f, pnts[id].z);
            }
            NuRndrEnd2d();
            NuRndrPopCoordMode();
            pnts[1].x = pnts[0].x;
            pnts[1].y = pnts[0].y;
            pnts[1].z = pnts[0].z;
            pnts[3].x = pnts[2].x;
            pnts[3].y = pnts[2].y;
            pnts[3].z = pnts[2].z;
            ca[0] = ca[1];
            lp = nlp;
            len -= NuLgtLaserData[n].sizel;
        } while (lp < 1.0f);
    }
    NuLgtSeed = keepseed;
    NuLgtLaserOldCnt = NuLgtLaserCnt;
    NuLgtLaserCnt = 0;
    NuScratchRelease();
}

/* Links the eight light slots into the free list. */
// FUNCTION: BIONICLE 0x54dbb0
void NuLightInit(void) {
    int i;

    nulight_unknown_348dc68 = 0;
    nulight_nfree = 8;
    memset(lights, 0, sizeof(lights));
    for (i = 0; i < 8; i++) {
        lights[i].last = i - 1;
        lights[i].next = i + 1;
    }
    lights[7].next = -1;
    nulight_free = 0;
    nulight_used = -1;
    nulight_unknown_348dc64 = 1;
    NuLgtArcLaserCnt = 0;
    NuLgtArcLaserOldCnt = 0;
}
