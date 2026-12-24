#include "debris.h"
#include "numath.h"
#include "nutrig.h"
#include "nucamera.h"

#include <string.h>

/* The PC version of gamelib/ps2/debris_ps.c (the PS2's draws through the VU1 and DMA):
 * the emitter's particle batch builder, in pieces. Names ours. */

/* A box the particles repeat in: its corner and its size. */
// GLOBAL: BIONICLE 0x35bbb20
NUVEC debris_box_origin;

// GLOBAL: BIONICLE 0x35bbb40
NUVEC debris_box_size;

/* The matrix the batch's particles are placed with. */
// GLOBAL: BIONICLE 0x9239b0
NUMTX debris_mtx;

/* Set once the box has its own view of the camera: until then NuPartSetRepeatBox takes the
 * camera's matrix (name ours). */
// GLOBAL: BIONICLE 0x35bbb2c
int debris_box_fixed;

/* The reciprocal of the box's size. */
// GLOBAL: BIONICLE 0x35bbb30
NUVEC debris_box_invsize;

/* The camera's matrix as the box was last set up with it. */
// GLOBAL: BIONICLE 0x348f700
NUMTX debris_cam_mtx;

/* The corners of the volume in front of the camera that the box has to cover (a small
 * rectangle near it, a larger one far off). */
// GLOBAL: BIONICLE 0x616d70
NUVEC debris_view_corners[8] = {
    {-0.2f, -0.2f, -0.05f}, {0.2f, -0.2f, -0.05f}, {-0.2f, 0.2f, -0.05f}, {0.2f, 0.2f, -0.05f},
    {-0.5f, -0.5f, 0.8f},   {0.5f, -0.5f, 0.8f},   {-0.5f, 0.5f, 0.8f},   {0.5f, 0.5f, 0.8f},
};

/* Wraps a position into the box, so particles loop around the camera. */
#pragma optimize("p", on)
// FUNCTION: BIONICLE 0x5335c0
void DebrisWrapPosition(NUVEC *pos) {
    float fx, fy, fz;

    pos->x = (pos->x - debris_box_origin.x) / debris_box_size.x;
    pos->y = (pos->y - debris_box_origin.y) / debris_box_size.y;
    pos->z = (pos->z - debris_box_origin.z) / debris_box_size.z;
    fx = pos->x - (float)((int)(pos->x + 65536.0f) - 0x10000);
    pos->x = fx;
    fy = pos->y - (float)((int)(pos->y + 65536.0f) - 0x10000);
    pos->y = fy;
    fz = pos->z - (float)((int)(pos->z + 65536.0f) - 0x10000);
    pos->z = fz;
    pos->x = fx * debris_box_size.x + debris_box_origin.x;
    pos->y = fy * debris_box_size.y + debris_box_origin.y;
    pos->z = fz * debris_box_size.z + debris_box_origin.z;
}
#pragma optimize("p", off)

/* Transforms a point by the batch's matrix. */
// FUNCTION: BIONICLE 0x533fd0
void DebrisTransformPoint(NUVEC *out, NUVEC *in) {
    /* Each row joins the y and x terms first, then z, then the translation, as the original
     * (0x533fd4-0x533ff6, 0x533ffe-0x53401c, 0x534025-0x534043). */
    out->x = ((debris_mtx._10 * in->y + debris_mtx._00 * in->x) + debris_mtx._20 * in->z) + debris_mtx._30;
    out->y = ((debris_mtx._11 * in->y + debris_mtx._01 * in->x) + debris_mtx._21 * in->z) + debris_mtx._31;
    out->z = ((debris_mtx._12 * in->y + debris_mtx._02 * in->x) + debris_mtx._22 * in->z) + debris_mtx._32;
}

/* Builds an empty chunk of 32 particles at addr (the PS2's CreateDmaParticleSet): its
 * DMA tag, GIF tag and the particles' initial values; returns the chunk's size in *size. */
// FUNCTION: BIONICLE 0x533e90
void *DebrisInitChunk(void *buffer, int *size) {
    VARIPTR buff;
    uv1deb *deb;
    union {
        unsigned int u32[4];
        unsigned short u16[8];
    } giftag[2];
    int lp;

    buff.voidptr = buffer;
    buff = vpDmaTag_EndEx(buff, 0, 0x60418000);
    giftag[0].u32[0] = 0x8020;
    giftag[0].u32[1] = 0;
    giftag[0].u32[2] = 0x35353531;
    giftag[0].u32[3] = 5;
    *buff.u32++ = giftag[0].u32[0];
    *buff.u32++ = giftag[0].u32[1];
    *buff.u32++ = giftag[0].u32[2];
    *buff.u32++ = giftag[0].u32[3];
    deb = (uv1deb *)buff.voidptr;
    for (lp = 0; lp < 32; lp++) {
        deb->x = 1.0f;
        deb->y = 2.0f;
        deb->z = 3.0f;
        deb->mx = 4.0f;
        deb->my = 5.0f;
        deb->mz = 6.0f;
        deb->time = -1.0f;
        deb->etime = 128.0f;
        deb++;
    }
    buff.voidptr = deb;
    *buff.u32++ = 0x17000000;
    buff = vpDmaTag_End(buff);
    *size = (int)(buff.intaddr - (bh_uintptr_t)buffer);
    return buffer;
}

/* Sets up a particle type's DMA header at addr (the PS2's CreateDmaPartEffectList). */
// FUNCTION: BIONICLE 0x533f60
void *DebrisInitDmaDebType(void *buffer, int *size) {
    PartHeader *hdr;
    PartList *PartData;
    VARIPTR buff;
    int lp;

    hdr = (PartHeader *)buffer;
    buff.voidptr = buffer;
    vpDmaTag_EndEx(buff, 0, 0);
    buff.intaddr = (bh_uintptr_t)&hdr->DmaBody[0];
    vpDmaTag_End(buff);
    buff.intaddr = (bh_uintptr_t)&hdr->DmaBody[0];
    vpDmaTag_EndEx(buff, 0, 0);
    hdr->v0 = 72.0f;
    hdr->v1 = 72.0f;
    hdr->ZClip = 0.0f;
    hdr->u0 = 56.0f;
    hdr->u1 = 200.0f;
    PartData = hdr->Data;
    for (lp = 0; lp < 64; lp++) {
        PartData++;
    }
    buff.voidptr = PartData;
    buff = vpDmaTag_End(buff);
    *size = (int)(buff.intaddr - (bh_uintptr_t)buffer);
    return hdr;
}

static __inline float DebrisUvBits(float v) {
    float r;

    r = (float)((unsigned int)(int)v & 0x1ff);
    return r;
}

/* Fills a DMA particle type's 64 quads from its effect type: for each quad, the size,
 * rotation, jitter and colour at that point of the effect's life. Takes a DMA type from
 * the pool the first time. */
#pragma optimize("p", on)
// FUNCTION: BIONICLE 0x533720
void GenericDebinfoDmaTypeUpdate(debinftype *debinfo) {
    PartHeader *Header;
    PartList *PartData;
    int i;
    int j;
    float time;
    float dt;
    float tt;
    float vr;
    float vg;
    float vb;
    float va;
    float vw;
    float vh;
    float vrot;
    float vjx;
    float vjy;
    float *sinv;
    float *cosv;
    float f;
    float wq, hq, hh, ca, sb, cc, cd, se, ce, x0, y0, x1, y1;

    if (freeDmaDebType == EDPP_MAX_DMADEBTYPES) {
        return;
    }
    if (debinfo->DmaDebTypePointer == NULL) {
        debinfo->DmaDebTypePointer = DmaDebTypes[freeDmaDebType];
        freeDmaDebType++;
    }
    Header = (PartHeader *)debinfo->DmaDebTypePointer;
    Header->ZClip = debinfo->grav;
    Header->u0 = DebrisUvBits(debinfo->u1) * 0.003921569f;
    Header->v0 = DebrisUvBits(debinfo->v1) * 0.003921569f;
    Header->u1 = DebrisUvBits(debinfo->u2) * 0.003921569f;
    Header->v1 = DebrisUvBits(debinfo->v2) * 0.003921569f;
    for (i = 0; i < 64; i++) {
        vh = 0.0f;
        vw = 0.0f;
        vrot = 0.0f;
        va = 0.0f;
        vb = 0.0f;
        vg = 0.0f;
        vr = 0.0f;
        time = (float)i / 64.0f;
        for (j = 0; j < 7; j++) {
            if (debinfo->wslot[j].t <= time && debinfo->wslot[j + 1].t >= time) {
                dt = debinfo->wslot[j + 1].t - debinfo->wslot[j].t;
                tt = time - debinfo->wslot[j].t;
                if (tt == 0.0f) {
                    vw = debinfo->wslot[j].w;
                } else {
                    vw = (debinfo->wslot[j + 1].w - debinfo->wslot[j].w) * (tt / dt) + debinfo->wslot[j].w;
                }
                break;
            }
        }
        for (j = 0; j < 7; j++) {
            if (debinfo->hslot[j].t <= time && debinfo->hslot[j + 1].t >= time) {
                dt = debinfo->hslot[j + 1].t - debinfo->hslot[j].t;
                tt = time - debinfo->hslot[j].t;
                if (tt == 0.0f) {
                    vh = debinfo->hslot[j].h;
                } else {
                    vh = (debinfo->hslot[j + 1].h - debinfo->hslot[j].h) * (tt / dt) + debinfo->hslot[j].h;
                }
                break;
            }
        }
        for (j = 0; j < 7; j++) {
            if (debinfo->rotslot[j].t <= time && debinfo->rotslot[j + 1].t >= time) {
                dt = debinfo->rotslot[j + 1].t - debinfo->rotslot[j].t;
                tt = time - debinfo->rotslot[j].t;
                if (tt == 0.0f) {
                    vrot = debinfo->rotslot[j].r;
                } else {
                    vrot = (debinfo->rotslot[j + 1].r - debinfo->rotslot[j].r) * (tt / dt) + debinfo->rotslot[j].r;
                }
                break;
            }
        }
        vjx = NU_SIN_LUT((int)(time * debinfo->jibxfreq * 65536.0f)) * debinfo->jibxamp;
        vjy = NU_SIN_LUT((int)(time * debinfo->jibyfreq * 65536.0f)) * debinfo->jibyamp;
        PartData = &((PartHeader *)debinfo->DmaDebTypePointer)->Data[i];
        vw = vw * 0.8f;
        vh = vh * 0.8f;
        cosv = &NuTrigTable[((int)(vrot + 16384.0f) >> 1) & 0x7fff];
        wq = vw / 4.0f;
        ca = wq * *cosv;
        sinv = &NuTrigTable[((int)vrot >> 1) & 0x7fff];
        hq = vh / 4.0f;
        sb = hq * *sinv;
        x0 = vjx - (sb + ca);
        cc = wq * *sinv;
        cd = hq * *cosv;
        y0 = (cc - cd) + vjy;
        x1 = (ca - sb) + vjx;
        y1 = vjy - (cd + cc);
        hh = vh / 2.0f;
        se = hh * *sinv;
        ce = hh * *cosv;
        PartData->p0.x = x0 / 2048.0f;
        PartData->p0.y = y0 / 2048.0f;
        PartData->p0.z = 0.0f;
        PartData->p1.x = x1 / 2048.0f;
        PartData->p1.y = y1 / 2048.0f;
        PartData->p1.z = 0.0f;
        PartData->p2.x = (se + x1) / 2048.0f;
        PartData->p2.y = (ce + y1) / 2048.0f;
        PartData->p2.z = 0.0f;
        for (j = 0; j < 7; j++) {
            if (debinfo->colslot[j].t <= time && debinfo->colslot[j + 1].t >= time) {
                dt = debinfo->colslot[j + 1].t - debinfo->colslot[j].t;
                tt = time - debinfo->colslot[j].t;
                if (tt == 0.0f) {
                    vr = debinfo->colslot[j].r;
                    vg = debinfo->colslot[j].g;
                    vb = debinfo->colslot[j].b;
                } else {
                    vr = (float)(debinfo->colslot[j + 1].r - debinfo->colslot[j].r) * (tt / dt) + debinfo->colslot[j].r;
                    vg = (float)(debinfo->colslot[j + 1].g - debinfo->colslot[j].g) * (tt / dt) + debinfo->colslot[j].g;
                    vb = (float)(debinfo->colslot[j + 1].b - debinfo->colslot[j].b) * (tt / dt) + debinfo->colslot[j].b;
                }
                break;
            }
        }
        vr = vr * 2.0f;
        if (vr > 255.0) {
            vr = 255.0f;
        }
        vg = vg * 2.0f;
        if (vg > 255.0) {
            vg = 255.0f;
        }
        vb = vb * 2.0f;
        if (vb > 255.0) {
            vb = 255.0f;
        }
        for (j = 0; j < 7; j++) {
            if (debinfo->alpslot[j].t <= time && debinfo->alpslot[j + 1].t >= time) {
                dt = debinfo->alpslot[j + 1].t - debinfo->alpslot[j].t;
                tt = time - debinfo->alpslot[j].t;
                if (tt == 0.0f) {
                    va = debinfo->alpslot[j].a;
                } else {
                    va = (debinfo->alpslot[j + 1].a - debinfo->alpslot[j].a) * (tt / dt) + debinfo->alpslot[j].a;
                }
                break;
            }
        }
        PartData->colour = ((((int)va << 8 | (int)vr) << 8 | (int)vg) << 8) | (int)vb;
    }
}

#pragma optimize("p", off)

/* Draws a chunk of particles by walking its DMA chain: each tag's batch goes to
 * NuPartDrawBatch, the chain's end tag draws a full batch of 32 and stops. */
// FUNCTION: BIONICLE 0x534c80
void NuPartDrawChunk(void *chunk, PartHeader *hdr, NUMTL *mtl, float ltime, NUMTX *mtx, int mode, float distortx, float distorty, float cutoff, float camcutoff) {
    unsigned short *tag;
    unsigned short *start;
    unsigned short *next;
    int done;
    int n;

    *(int *)&hdr->grav = *(int *)&ltime;
    tag = (unsigned short *)chunk;
    start = tag;
    done = 0;
    n = 0;
    do {
        next = *(unsigned short **)(tag + 2);
        switch (*((unsigned char *)tag + 3) >> 4) {
        case 0:
        case 3:
        case 4:
        case 5:
            break;
        case 2:
            if (next != 0) {
                NuPartDrawBatch(*tag, start, hdr, mtl, ltime, mtx, distortx, distorty, mode, camcutoff);
                start = next;
                tag = next;
            }
            break;
        case 6:
            NuPartDrawBatch(0x20, start, hdr, mtl, ltime, mtx, distortx, distorty, mode, camcutoff);
        case 7:
            done = 1;
            break;
        default:
            done = 1;
        }
        n++;
    } while (n <= 0x100 && !done);
}

/* Sets the box particles repeat within, the size given: the box is placed so it covers the
 * volume in front of the camera. */
// FUNCTION: BIONICLE 0x54f480
void NuPartSetRepeatBox(NUVEC *box) {
    NUVEC size;
    NUVEC origin;
    NUVEC pts[7];
    float minx, miny, minz;
    float maxx, maxy, maxz;
    float x, y, z;
    float sx, sy, sz;
    int i;

    if (debris_box_fixed == 0) {
        debris_cam_mtx = global_camera.mtx;
    }
    size = *box;
    sx = size.x;
    sy = size.y;
    sz = size.z;
    minx = debris_cam_mtx._00 * debris_view_corners[0].x * size.x + debris_cam_mtx._10 * debris_view_corners[0].y * size.y +
           debris_cam_mtx._20 * debris_view_corners[0].z * size.z + debris_cam_mtx._30;
    maxx = minx;
    miny = debris_cam_mtx._01 * debris_view_corners[0].x * size.x + debris_cam_mtx._11 * debris_view_corners[0].y * size.y +
           debris_view_corners[0].z * debris_cam_mtx._21 * size.z + debris_cam_mtx._31;
    maxy = miny;
    minz = debris_view_corners[0].x * debris_cam_mtx._02 * size.x + debris_cam_mtx._12 * debris_view_corners[0].y * size.y +
           debris_cam_mtx._22 * debris_view_corners[0].z * size.z + debris_cam_mtx._32;
    maxz = minz;
    i = 0;
    do {
        x = debris_cam_mtx._20 * debris_view_corners[i + 1].z * sz + debris_cam_mtx._10 * debris_view_corners[i + 1].y * sy + debris_cam_mtx._00 * debris_view_corners[i + 1].x * sx + debris_cam_mtx._30;
        pts[i].x = x;
        y = debris_cam_mtx._21 * debris_view_corners[i + 1].z * sz + debris_cam_mtx._11 * debris_view_corners[i + 1].y * sy + debris_cam_mtx._01 * debris_view_corners[i + 1].x * sx + debris_cam_mtx._31;
        pts[i].y = y;
        z = debris_view_corners[i + 1].z * debris_cam_mtx._22 * sz + debris_cam_mtx._12 * debris_view_corners[i + 1].y * sy + debris_cam_mtx._02 * debris_view_corners[i + 1].x * sx + debris_cam_mtx._32;
        pts[i].z = z;
        if (x < minx) {
            minx = x;
        }
        if (y < miny) {
            miny = y;
        }
        if (z < minz) {
            minz = z;
        }
        if (x > maxx) {
            maxx = x;
        }
        if (y > maxy) {
            maxy = y;
        }
        if (z > maxz) {
            maxz = z;
        }
        i++;
    } while (i < 7);
    debris_box_size = size;
    origin.x = (maxx + minx) * 0.5f - sx * 0.5f;
    origin.y = (maxy + miny) * 0.5f - 0.5f * sy;
    origin.z = (maxz + minz) * 0.5f - sz * 0.5f;
    debris_box_origin = origin;
    debris_box_invsize.x = 1.0f / debris_box_size.x;
    debris_box_invsize.y = 1.0f / debris_box_size.y;
    debris_box_invsize.z = 1.0f / debris_box_size.z;
}

/* Placed in the exe's .bss in this order: the queue of vertices (100000 of them), the
 * matrix the batch's quads are placed with (above), the batches (up to 0x200), and the
 * counts. */
/* 100000 vertices: the rest of the pool is reserved right after this head (.bhp$06b, tools/pools.py). */
#ifdef __clang__
/* Whole, the original's extent (tools/pools.py --header, force-included by the clang builds):
 * clang can't put a rest after a head (tools/pools.py, docs/clang.md). */
DEBRISVTX debris_verts[BH_POOL_BYTES_debris_verts / sizeof(DEBRISVTX)];
#else
#pragma bss_seg(".bhp$06a")
// GLOBAL: BIONICLE 0x6cb9b0
DEBRISVTX debris_verts[1];
#pragma bss_seg()
#endif

/* Up to 0x200 batches: the rest of the pool is reserved right after this head (.bhp$07b, tools/pools.py). */
#ifdef __clang__
/* Whole, the original's extent (tools/pools.py --header, force-included by the clang builds):
 * clang can't put a rest after a head (tools/pools.py, docs/clang.md). */
DEBRISBATCH debris_batches[BH_POOL_BYTES_debris_batches / sizeof(DEBRISBATCH)];
#else
#pragma bss_seg(".bhp$07a")
// GLOBAL: BIONICLE 0x9239f0
DEBRISBATCH debris_batches[1];
#pragma bss_seg()
#endif

// GLOBAL: BIONICLE 0x9689f8
int debris_nverts;

// GLOBAL: BIONICLE 0x9689fc
int debris_nbatches;

/* Set when a glass batch has been queued: the back buffer is then copied for them to
 * distort. */
// GLOBAL: BIONICLE 0x968a00
char debris_glass_used;

extern unsigned char nurndr_unknown_3513d58;
void NuMtxCalcDebrisFaceOn(NUMTX *mtx);
float *__stdcall D3DXMatrixScaling(float *pOut, float sx, float sy, float sz);

/* Writable-data constants of NuPartDrawBatch: the chunk's Z clip is halved, and the particles'
 * gravity is scaled. */
// GLOBAL: BIONICLE 0x611d60
static float debris_zclip_div = 2.0f;

// GLOBAL: BIONICLE 0x611d70
static float debris_gravity_scale = 1.89f;

/* Builds the vertices of one batch of a chunk's particles (up to 32; two triangles each,
 * placed in front of the camera by the batch's matrix) and queues them, with the batch's
 * material copied to a new record unless the previous batch's matches. Returns where the
 * batch's particles end (PC; PS2: the VU1 renderer). */
#pragma optimize("p", on)
// FUNCTION: BIONICLE 0x534570
uv1deb *NuPartDrawBatch(int qwc, void *start, PartHeader *hdr, NUMTL *mtl, float ltime, NUMTX *mtx, float distortx, float distorty, int mode, float camcutoff) {
    float scale[16];
    uv1deb *deb;
    PartList *quad;
    NUVEC *pp;
    NUVEC pa;
    NUVEC pb;
    NUVEC pc;
    NUVEC pd;
    NUVEC pos;
    float g;
    float zclip;
    unsigned int colour;
    float dt;
    float dist;
    float tx;
    float ty;
    float tz;
    float u0;
    float v0;
    float u1;
    float v1;
    int idx;
    int cur;
    int nverts;
    int i;
    char same = 0;
    char used;

    if (nurndr_unknown_3513d58 & 2) {
        return NULL;
    }
    deb = (uv1deb *)((char *)start + 0x20);
    zclip = hdr->ZClip;
    g = zclip / debris_zclip_div;
    D3DXMatrixScaling(scale, distortx * 25.0f, distorty * 25.0f, 1.0f);
    NuMtxCalcDebrisFaceOn(&debris_mtx);
    u0 = hdr->u0;
    v0 = hdr->v0;
    u1 = hdr->u1;
    v1 = hdr->v1;
    if (debris_nbatches > 0) {
        same = 1;
        if (debris_batches[debris_nbatches - 1].mtl.tid != mtl->tid) {
            same = 0;
        }
        if (debris_batches[debris_nbatches - 1].mtl.fxid != mtl->fxid) {
            same = 0;
        }
        if (debris_batches[debris_nbatches - 1].mtl.sort_pri != mtl->sort_pri) {
            same = 0;
        }
        if (mtl->attrib.alpha != debris_batches[debris_nbatches - 1].mtl.attrib.alpha) {
            same = 0;
        }
        if (mtl->attrib.zmode != debris_batches[debris_nbatches - 1].mtl.attrib.zmode) {
            same = 0;
        }
        if (mtl->attrib.uvmode != debris_batches[debris_nbatches - 1].mtl.attrib.uvmode) {
            same = 0;
        }
        if (mtl->attrib.cull != debris_batches[debris_nbatches - 1].mtl.attrib.cull) {
            same = 0;
        }
        if (mtl->attrib.afail != debris_batches[debris_nbatches - 1].mtl.attrib.afail) {
            same = 0;
        }
        if (mtl->attrib.atst != debris_batches[debris_nbatches - 1].mtl.attrib.atst) {
            same = 0;
        }
        if (debris_batches[debris_nbatches - 1].glass != (char)(mtl->fxid == 0x82)) {
            same = 0;
        }
        if (debris_batches[debris_nbatches - 1].distortx != distortx) {
            same = 0;
        }
        if (debris_batches[debris_nbatches - 1].distorty != distorty) {
            same = 0;
        }
        if (same) {
            cur = debris_nbatches - 1;
            if (cur >= 0x200) {
                return deb;
            }
        }
    }
    if (!same) {
        cur = debris_nbatches;
        if (cur >= 0x200) {
            return deb;
        }
        debris_batches[cur].start = debris_nverts;
        memcpy(&debris_batches[cur].mtl, mtl, sizeof(NUMTL));
        debris_batches[cur].nverts = 0;
        if (mtl->fxid == 0x82) {
            debris_glass_used = 1;
            debris_batches[cur].glass = 1;
        } else {
            debris_batches[cur].glass = 0;
        }
        debris_batches[cur].distortx = distortx;
        debris_batches[cur].distorty = distorty;
    }
    nverts = debris_nverts;
    used = 0;
    for (i = 0x20; i != 0; i--) {
        dt = ltime - deb->time;
        idx = (int)(dt * deb->etime);
        if ((idx & 0xffffffc0) == 0) {
            used = 1;
            pos.x = dt * deb->mx + deb->x;
            pos.y = ((debris_gravity_scale * dt) * dt * g + (deb->my * dt)) + deb->y;
            pos.z = dt * deb->mz + deb->z;
            tx = pos.x * mtx->_00 + pos.y * mtx->_10 + pos.z * mtx->_20;
            ty = pos.x * mtx->_01 + pos.y * mtx->_11 + pos.z * mtx->_21;
            tz = pos.x * mtx->_02 + pos.y * mtx->_12 + pos.z * mtx->_22;
            debris_mtx._30 = tx + mtx->_30;
            debris_mtx._31 = ty + mtx->_31;
            debris_mtx._32 = tz + mtx->_32;
            if (mode == 6) {
                DebrisWrapPosition((NUVEC *)&debris_mtx._30);
            }
            dist = ed_camera_plane[0] * debris_mtx._30 + ed_camera_plane[1] * debris_mtx._31 + ed_camera_plane[2] * debris_mtx._32 + ed_camera_plane[3];
            if (dist < camcutoff) {
                deb++;
                continue;
            }
            quad = &hdr->Data[idx];
            colour = quad->colour;
            pp = &quad->p0;
            DebrisTransformPoint(&pa, pp);
            pp++;
            debris_verts[nverts].pos = pa;
            debris_verts[nverts].diffuse = colour;
            if (mtl->fxid == 0x82) {
                debris_verts[nverts].u = 0.0f;
                debris_verts[nverts].v = 1.0f;
            } else {
                debris_verts[nverts].u = u1;
                debris_verts[nverts].v = v1;
            }
            debris_nverts++;
            nverts++;
            DebrisTransformPoint(&pb, pp);
            pp++;
            debris_verts[nverts].pos = pb;
            debris_verts[nverts].diffuse = colour;
            if (mtl->fxid == 0x82) {
                debris_verts[nverts].u = 0.0f;
                debris_verts[nverts].v = 0.0f;
            } else {
                debris_verts[nverts].u = u1;
                debris_verts[nverts].v = v0;
            }
            debris_nverts++;
            nverts++;
            DebrisTransformPoint(&pc, pp);
            pp++;
            debris_verts[nverts].pos = pc;
            debris_verts[nverts].diffuse = colour;
            if (mtl->fxid == 0x82) {
                debris_verts[nverts].u = 1.0f;
                debris_verts[nverts].v = 0.0f;
            } else {
                debris_verts[nverts].u = u0;
                debris_verts[nverts].v = v0;
            }
            debris_nverts++;
            nverts++;
            debris_verts[nverts].pos = pa;
            debris_verts[nverts].diffuse = colour;
            if (mtl->fxid == 0x82) {
                debris_verts[nverts].u = 0.0f;
                debris_verts[nverts].v = 1.0f;
            } else {
                debris_verts[nverts].u = u1;
                debris_verts[nverts].v = v1;
            }
            debris_nverts++;
            nverts++;
            debris_verts[nverts].pos = pc;
            debris_verts[nverts].diffuse = colour;
            if (mtl->fxid == 0x82) {
                debris_verts[nverts].u = 1.0f;
                debris_verts[nverts].v = 0.0f;
            } else {
                debris_verts[nverts].u = u0;
                debris_verts[nverts].v = v0;
            }
            debris_nverts++;
            nverts++;
            pd.x = pc.x - pb.x + pa.x;
            pd.y = pc.y - pb.y + pa.y;
            pd.z = pc.z - pb.z + pa.z;
            debris_verts[nverts].pos = pd;
            debris_verts[nverts].diffuse = colour;
            if (mtl->fxid == 0x82) {
                debris_verts[nverts].u = 1.0f;
                debris_verts[nverts].v = 1.0f;
            } else {
                debris_verts[nverts].u = u0;
                debris_verts[nverts].v = v1;
            }
            debris_nverts++;
            nverts++;
            debris_batches[cur].nverts += 6;
        }
        deb++;
    }
    if (used && !same) {
        debris_nbatches++;
    }
    return deb;
}
#pragma optimize("p", off)
