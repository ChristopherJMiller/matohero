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
    out->x = debris_mtx._10 * in->y + debris_mtx._00 * in->x + debris_mtx._20 * in->z + debris_mtx._30;
    out->y = debris_mtx._11 * in->y + debris_mtx._01 * in->x + debris_mtx._21 * in->z + debris_mtx._31;
    out->z = debris_mtx._12 * in->y + debris_mtx._02 * in->x + debris_mtx._22 * in->z + debris_mtx._32;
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
    *size = buff.intaddr - (unsigned int)buffer;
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
    buff.intaddr = (unsigned int)&hdr->DmaBody[0];
    vpDmaTag_End(buff);
    buff.intaddr = (unsigned int)&hdr->DmaBody[0];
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
    *size = buff.intaddr - (unsigned int)buffer;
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
        PartData = &Header->Data[i];
        vr = 0.0f;
        vg = 0.0f;
        vb = 0.0f;
        vh = 0.0f;
        vw = 0.0f;
        vrot = 0.0f;
        va = 0.0f;
        time = (float)i / 64.0f;
        for (j = 0; j < 7; j++) {
            if (debinfo->wslot[j].t <= time && time <= debinfo->wslot[j + 1].t) {
                dt = debinfo->wslot[j + 1].t - debinfo->wslot[j].t;
                tt = time - debinfo->wslot[j].t;
                if (0.0f == tt) {
                    vw = debinfo->wslot[j].w;
                } else {
                    vw = tt / dt * (debinfo->wslot[j + 1].w - debinfo->wslot[j].w) + debinfo->wslot[j].w;
                }
                break;
            }
        }
        for (j = 0; j < 7; j++) {
            if (debinfo->hslot[j].t <= time && time <= debinfo->hslot[j + 1].t) {
                dt = debinfo->hslot[j + 1].t - debinfo->hslot[j].t;
                tt = time - debinfo->hslot[j].t;
                if (0.0f == tt) {
                    vh = debinfo->hslot[j].h;
                } else {
                    vh = tt / dt * (debinfo->hslot[j + 1].h - debinfo->hslot[j].h) + debinfo->hslot[j].h;
                }
                break;
            }
        }
        for (j = 0; j < 7; j++) {
            if (debinfo->rotslot[j].t <= time && time <= debinfo->rotslot[j + 1].t) {
                dt = debinfo->rotslot[j + 1].t - debinfo->rotslot[j].t;
                tt = time - debinfo->rotslot[j].t;
                if (0.0f == tt) {
                    vrot = debinfo->rotslot[j].r;
                } else {
                    vrot = tt / dt * (debinfo->rotslot[j + 1].r - debinfo->rotslot[j].r) + debinfo->rotslot[j].r;
                }
                break;
            }
        }
        vjx = NU_SIN_LUT((int)(time * debinfo->jibxfreq * 65536.0f)) * debinfo->jibxamp;
        vjy = NU_SIN_LUT((int)(time * debinfo->jibyfreq * 65536.0f)) * debinfo->jibyamp;
        vw = vw * 0.8f;
        vh = vh * 0.8f;
        cosv = &NuTrigTable[((int)(vrot + 16384.0f) >> 1) & 0x7fff];
        sinv = &NuTrigTable[((int)vrot >> 1) & 0x7fff];
        PartData->p0.x = (vjx - (vh / 4.0f * *sinv + vw / 4.0f * *cosv)) / 2048.0f;
        PartData->p0.y = ((vw / 4.0f * *sinv - vh / 4.0f * *cosv) + vjy) / 2048.0f;
        PartData->p0.z = 0.0f;
        PartData->p1.x = ((vw / 4.0f * *cosv - vh / 4.0f * *sinv) + vjx) / 2048.0f;
        PartData->p1.y = (vjy - (vh / 4.0f * *cosv + vw / 4.0f * *sinv)) / 2048.0f;
        PartData->p1.z = 0.0f;
        PartData->p2.x = (vh / 2.0f * *sinv + ((vw / 4.0f * *cosv - vh / 4.0f * *sinv) + vjx)) / 2048.0f;
        PartData->p2.y = (vh / 2.0f * *cosv + (vjy - (vh / 4.0f * *cosv + vw / 4.0f * *sinv))) / 2048.0f;
        PartData->p2.z = 0.0f;
        for (j = 0; j < 7; j++) {
            if (debinfo->colslot[j].t <= time && time <= debinfo->colslot[j + 1].t) {
                dt = debinfo->colslot[j + 1].t - debinfo->colslot[j].t;
                tt = time - debinfo->colslot[j].t;
                if (0.0f == tt) {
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
            if (debinfo->alpslot[j].t <= time && time <= debinfo->alpslot[j + 1].t) {
                dt = debinfo->alpslot[j + 1].t - debinfo->alpslot[j].t;
                tt = time - debinfo->alpslot[j].t;
                if (0.0f == tt) {
                    va = debinfo->alpslot[j].a;
                } else {
                    va = tt / dt * (debinfo->alpslot[j + 1].a - debinfo->alpslot[j].a) + debinfo->alpslot[j].a;
                }
                break;
            }
        }
        PartData->colour = ((((int)va << 8 | (int)vr) << 8 | (int)vg) << 8) | (int)vb;
    }
}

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
    NUVEC pts[7];
    NUVEC size;
    float minx, miny, minz;
    float maxx, maxy, maxz;
    float x, y, z;
    NUVEC *c;
    NUVEC *p;

    if (debris_box_fixed == 0) {
        debris_cam_mtx = global_camera.mtx;
    }
    size = *box;
    minx = debris_view_corners[0].x * debris_cam_mtx._00 * size.x + debris_view_corners[0].y * debris_cam_mtx._10 * size.y +
           debris_view_corners[0].z * debris_cam_mtx._20 * size.z + debris_cam_mtx._30;
    miny = debris_cam_mtx._01 * debris_view_corners[0].x * size.x + debris_cam_mtx._11 * debris_view_corners[0].y * size.y +
           debris_cam_mtx._21 * debris_view_corners[0].z * size.z + debris_cam_mtx._31;
    minz = debris_cam_mtx._02 * debris_view_corners[0].x * size.x + debris_cam_mtx._12 * debris_view_corners[0].y * size.y +
           debris_cam_mtx._22 * debris_view_corners[0].z * size.z + debris_cam_mtx._32;
    maxx = minx;
    maxy = miny;
    maxz = minz;
    for (p = pts, c = &debris_view_corners[1]; p < &pts[7]; p++, c++) {
        x = debris_cam_mtx._20 * (*c).z * size.z + debris_cam_mtx._10 * (*c).y * size.y + debris_cam_mtx._00 * (*c).x * size.x + debris_cam_mtx._30;
        p->x = x;
        y = debris_cam_mtx._21 * (*c).z * size.z + debris_cam_mtx._11 * (*c).y * size.y + debris_cam_mtx._01 * (*c).x * size.x + debris_cam_mtx._31;
        p->y = y;
        z = debris_cam_mtx._22 * (*c).z * size.z + debris_cam_mtx._12 * (*c).y * size.y + debris_cam_mtx._02 * (*c).x * size.x + debris_cam_mtx._32;
        p->z = z;
        if (x < minx) {
            minx = x;
        }
        if (y < miny) {
            miny = y;
        }
        if (z < minz) {
            minz = z;
        }
        if (maxx < x) {
            maxx = x;
        }
        if (maxy < y) {
            maxy = y;
        }
        if (maxz < z) {
            maxz = z;
        }
    }
    debris_box_size = size;
    debris_box_origin.x = (maxx + minx) * 0.5f - size.x * 0.5f;
    debris_box_origin.y = (maxy + miny) * 0.5f - size.y * 0.5f;
    debris_box_origin.z = (maxz + minz) * 0.5f - size.z * 0.5f;
    debris_box_invsize.x = 1.0f / debris_box_size.x;
    debris_box_invsize.y = 1.0f / debris_box_size.y;
    debris_box_invsize.z = 1.0f / debris_box_size.z;
}

/* Placed in the exe's .bss in this order: the queue of vertices (100000 of them), the
 * matrix the batch's quads are placed with (above), the batches (up to 0x200), and the
 * counts. */
// GLOBAL: BIONICLE 0x6cb9b0
DEBRISVTX debris_verts[1];

// GLOBAL: BIONICLE 0x9239f0
DEBRISBATCH debris_batches[1];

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
// FUNCTION: BIONICLE 0x534570
uv1deb *NuPartDrawBatch(int qwc, void *start, PartHeader *hdr, NUMTL *mtl, float ltime, NUMTX *mtx, float distortx, float distorty, int mode, float camcutoff) {
    float scale[16];
    uv1deb *deb;
    DEBRISBATCH *rec;
    DEBRISVTX *vtx;
    PartList *quad;
    NUVEC pa;
    NUVEC pb;
    NUVEC pc;
    NUVEC pos;
    float g;
    float dt;
    float dist;
    float u0;
    float v0;
    float u1;
    float v1;
    int idx;
    int cur;
    int nverts;
    int i;
    int glass;
    char same;
    char used;

    if (nurndr_unknown_3513d58 & 2) {
        return NULL;
    }
    deb = (uv1deb *)((char *)start + 0x20);
    g = hdr->ZClip / debris_zclip_div;
    D3DXMatrixScaling(scale, distortx * 25.0f, distorty * 25.0f, 1.0f);
    NuMtxCalcDebrisFaceOn(&debris_mtx);
    u0 = hdr->u0;
    v0 = hdr->v0;
    u1 = hdr->u1;
    v1 = hdr->v1;
    nverts = debris_nverts;
    used = 0;
    same = 0;
    if (debris_nbatches > 0) {
        rec = &debris_batches[debris_nbatches - 1];
        same = 1;
        if (rec->mtl.tid != mtl->tid) {
            same = 0;
        }
        if (rec->mtl.fxid != mtl->fxid) {
            same = 0;
        }
        if (rec->mtl.sort_pri != mtl->sort_pri) {
            same = 0;
        }
        if ((((unsigned int *)mtl)[0x10] ^ ((unsigned int *)rec)[0x10]) & 0xf) {
            same = 0;
        }
        if ((((unsigned int *)mtl)[0x10] ^ ((unsigned int *)rec)[0x10]) & 0xc000) {
            same = 0;
        }
        if ((((unsigned int *)mtl)[0x11] ^ ((unsigned int *)rec)[0x11]) & 4) {
            same = 0;
        }
        if ((((unsigned int *)mtl)[0x10] ^ ((unsigned int *)rec)[0x10]) & 0x3000) {
            same = 0;
        }
        if ((((unsigned int *)mtl)[0x11] ^ ((unsigned int *)rec)[0x11]) & 3) {
            same = 0;
        }
        if ((((unsigned int *)mtl)[0x10] ^ ((unsigned int *)rec)[0x10]) & 0x700000) {
            same = 0;
        }
        if (rec->glass != (mtl->fxid == 0x82)) {
            same = 0;
        }
        if (rec->distortx != distortx) {
            same = 0;
        }
        if (rec->distorty != distorty) {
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
        rec = &debris_batches[cur];
        rec->start = debris_nverts;
        memcpy(&rec->mtl, mtl, sizeof(NUMTL));
        rec->nverts = 0;
        if (mtl->fxid == 0x82) {
            debris_glass_used = 1;
            rec->glass = 1;
        } else {
            rec->glass = 0;
        }
        rec->distortx = distortx;
        rec->distorty = distorty;
    }
    vtx = &debris_verts[nverts];
    glass = mtl->fxid == 0x82;
    for (i = 0x20; i != 0; i--) {
        dt = ltime - deb->time;
        idx = (int)(dt * deb->etime);
        if ((idx & 0xffffffc0) == 0) {
            used = 1;
            pos.x = dt * deb->mx + deb->x;
            pos.y = debris_gravity_scale * dt * dt * g + dt * deb->my + deb->y;
            pos.z = dt * deb->mz + deb->z;
            debris_mtx._30 = pos.x * mtx->_00 + pos.y * mtx->_10 + pos.z * mtx->_20 + mtx->_30;
            debris_mtx._31 = pos.x * mtx->_01 + pos.y * mtx->_11 + pos.z * mtx->_21 + mtx->_31;
            debris_mtx._32 = pos.x * mtx->_02 + pos.y * mtx->_12 + pos.z * mtx->_22 + mtx->_32;
            if (mode == 6) {
                DebrisWrapPosition((NUVEC *)&debris_mtx._30);
            }
            dist = ed_camera_plane[0] * debris_mtx._30 + ed_camera_plane[1] * debris_mtx._31 + ed_camera_plane[2] * debris_mtx._32 + ed_camera_plane[3];
            if (camcutoff <= dist) {
                quad = &hdr->Data[idx];
                DebrisTransformPoint(&pa, &quad->p0);
                vtx[0].x = pa.x;
                vtx[0].y = pa.y;
                vtx[0].z = pa.z;
                vtx[0].diffuse = quad->colour;
                vtx[0].u = glass ? 0.0f : u1;
                vtx[0].v = glass ? 1.0f : v1;
                debris_nverts++;
                DebrisTransformPoint(&pb, &quad->p1);
                vtx[1].x = pb.x;
                vtx[1].y = pb.y;
                vtx[1].z = pb.z;
                vtx[1].diffuse = quad->colour;
                vtx[1].u = glass ? 0.0f : u1;
                vtx[1].v = glass ? 0.0f : v0;
                debris_nverts++;
                DebrisTransformPoint(&pc, &quad->p2);
                vtx[2].x = pc.x;
                vtx[2].y = pc.y;
                vtx[2].z = pc.z;
                vtx[2].diffuse = quad->colour;
                vtx[2].u = glass ? 1.0f : u0;
                vtx[2].v = glass ? 0.0f : v0;
                debris_nverts++;
                vtx[3].x = pa.x;
                vtx[3].y = pa.y;
                vtx[3].z = pa.z;
                vtx[3].diffuse = quad->colour;
                vtx[3].u = glass ? 0.0f : u1;
                vtx[3].v = glass ? 1.0f : v1;
                debris_nverts++;
                vtx[4].x = pc.x;
                vtx[4].y = pc.y;
                vtx[4].z = pc.z;
                vtx[4].diffuse = quad->colour;
                vtx[4].u = glass ? 1.0f : u0;
                vtx[4].v = glass ? 0.0f : v0;
                debris_nverts++;
                vtx[5].x = pc.x - pb.x + pa.x;
                vtx[5].y = pc.y - pb.y + pa.y;
                vtx[5].z = pc.z - pb.z + pa.z;
                vtx[5].diffuse = quad->colour;
                vtx[5].u = glass ? 1.0f : u0;
                vtx[5].v = glass ? 1.0f : v1;
                debris_nverts++;
                vtx += 6;
                debris_batches[cur].nverts += 6;
            }
        }
        deb++;
    }
    if (used && !same) {
        debris_nbatches++;
    }
    return deb;
}
