#include "nurndr.h"

#include "numtx.h"
#include "nutrig.h"

/* PC 2D drawing (PS2: nu3d/ps2/nurndr2d.c). The PS2 builds GS packets; the PC queues
 * primitives in the immediate-mode renderer (pc/nurndrq.c): a primitive is begun, each
 * vertex gets its colour and UVs (NuRndrVtxCol2d/NuRndrVtxUV2d) and is then added at
 * its position, and the primitive is ended. Integer coordinates are PS2 screen units
 * (12.4 fixed point), so they are scaled by 1/16 and then by the coordinate mode. */

/* Adds the screen-space vertex at the stream's write position at (x, y), at depth 0.01;
 * for a rectangle's second corner it also reserves the four vertices NuRndrEnd2d adds.
 * A full stream drops the primitive (name ours). */
// FUNCTION: BIONICLE 0x542780
void NuRndrAddVtx2d(float x, float y) {
    NUVTX_TLTC1 *v;
    NURNDRQCMDPRIM *cmd;

    v = (NUVTX_TLTC1 *)nurndrq_vb[0].ptr;
    if (nurndrq_full2d || nurndrq_skip2d) {
        return;
    }
    if ((unsigned char *)(v + nurndrq_vb[0].start) >= nurndrq_vb[0].end) {
        nurndrq_skip2d = 1;
        return;
    }
    v->pnt.x = nurndr_coord_scale_x * x + nurndr_coord_offset_x;
    v->pnt.y = nurndr_coord_scale_y * y + nurndr_coord_offset_y;
    v->pnt.z = 0.01f;
    v->rhw = 1.0f;
    v++;
    cmd = (NURNDRQCMDPRIM *)nurndrq_tail2d;
    if (cmd->primtype == 4 && (cmd->nverts & 1)) {
        if ((unsigned char *)(v + (nurndrq_vb[0].start + 4)) >= nurndrq_vb[0].end) {
            nurndrq_skip2d = 1;
            return;
        }
        v += 4;
    }
    nurndrq_vb[0].ptr = (unsigned char *)v;
    cmd->nverts++;
}

/* NuRndrAddVtx2d at depth z (name ours). */
// FUNCTION: BIONICLE 0x542840
void NuRndrAddVtx2dZ(float x, float y, float z) {
    NUVTX_TLTC1 *v;
    NURNDRQCMDPRIM *cmd;

    v = (NUVTX_TLTC1 *)nurndrq_vb[0].ptr;
    if (nurndrq_full2d || nurndrq_skip2d) {
        return;
    }
    if ((unsigned char *)(v + nurndrq_vb[0].start) >= nurndrq_vb[0].end) {
        nurndrq_skip2d = 1;
        return;
    }
    v->pnt.x = nurndr_coord_scale_x * x + nurndr_coord_offset_x;
    v->pnt.y = nurndr_coord_scale_y * y + nurndr_coord_offset_y;
    v->pnt.z = z;
    v->rhw = 1.0f;
    v++;
    cmd = (NURNDRQCMDPRIM *)nurndrq_tail2d;
    if (cmd->primtype == 4 && (cmd->nverts & 1)) {
        if ((unsigned char *)(v + (nurndrq_vb[0].start + 4)) >= nurndrq_vb[0].end) {
            nurndrq_skip2d = 1;
            return;
        }
        v += 4;
    }
    nurndrq_vb[0].ptr = (unsigned char *)v;
    cmd->nverts++;
}

/* Draws the outline of a 3D triangle (name ours; DynoSDK debug drawing). */
// FUNCTION: BIONICLE 0x542900
void NuRndrTriLines3d(NUVEC *a, NUVEC *b, NUVEC *c, NUCOLOUR32 col) {
    NuRndrBegin3d(3, 5, NULL, NULL);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(a->x, a->y, a->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(b->x, b->y, b->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(c->x, c->y, c->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(a->x, a->y, a->z);
    NuRndrEnd3d();
}

// FUNCTION: BIONICLE 0x542a70
void NuRndrLine2di(int x1, int y1, int x2, int y2, NUCOLOUR32 col, NUMTL *mtl) {
    float fx1;
    float fy1;
    float fx2;
    float fy2;

    fx1 = x1 * 0.0625f;
    fy1 = y1 * 0.0625f;
    fx2 = x2 * 0.0625f;
    fy2 = y2 * 0.0625f;
    NuRndrBegin2d(2, 7, mtl);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(0.0f, 0.0f);
    NuRndrAddVtx2d(fx1, fy1);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(1.0f, 1.0f);
    NuRndrAddVtx2d(fx2, fy2);
    NuRndrEnd2d();
}

// FUNCTION: BIONICLE 0x542b90
void NuRndrRect2di(int x, int y, int w, int h, NUCOLOUR32 col, NUMTL *mtl) {
    float fx;
    float fy;
    float fw;
    float fh;

    fx = x * 0.0625f;
    fy = y * 0.0625f;
    fw = w * 0.0625f;
    fh = h * 0.0625f;
    NuRndrBegin2d(4, 7, mtl);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(0.0f, 0.0f);
    NuRndrAddVtx2d(fx, fy);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(1.0f, 1.0f);
    NuRndrAddVtx2d(fx + fw, fy + fh);
    NuRndrEnd2d();
}

// FUNCTION: BIONICLE 0x542cc0
void NuRndrRectUV2di(int x, int y, int w, int h, float u0, float v0, float u1, float v1, NUCOLOUR32 col, NUMTL *mtl) {
    float fx;
    float fy;
    float fw;
    float fh;

    fx = x * 0.0625f;
    fy = y * 0.0625f;
    fw = w * 0.0625f;
    fh = h * 0.0625f;
    NuRndrBegin2d(4, 7, mtl);
    NuRndrVtxUV2d(u0, v0);
    NuRndrVtxCol2d(col);
    NuRndrAddVtx2d(fx, fy);
    NuRndrVtxUV2d(u1, v1);
    NuRndrVtxCol2d(col);
    NuRndrAddVtx2d(fx + fw, fy + fh);
    NuRndrEnd2d();
}

/* Draws cnt vertices as a line list, in white (the PC ignores their colours and UVs). */
// FUNCTION: BIONICLE 0x542e00
int NuRndrLineStrip2d(NUVTX_TLTC1 *vtx, NUMTL *mtl, int cnt) {
    int i;

    NuRndrBegin2d(2, 7, mtl);
    for (i = 0; i < cnt; i++) {
        NuRndrVtxCol2d(0xffffffff);
        NuRndrVtxUV2d(0.0f, 0.0f);
        NuRndrAddVtx2d(vtx->pnt.x * 0.0625f, vtx->pnt.y * 0.0625f);
        vtx++;
    }
    NuRndrEnd2d();
    return 1;
}

// FUNCTION: BIONICLE 0x542e90
void NuRndrLineRect2di(int x, int y, int w, int h, NUCOLOUR32 col, NUMTL *mtl) {
    float fx;
    float fy;
    float fw;
    float fh;

    fx = x * 0.0625f;
    fy = y * 0.0625f;
    fw = w * 0.0625f;
    fh = h * 0.0625f;
    NuRndrBegin2d(3, 7, mtl);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(0.0f, 0.0f);
    NuRndrAddVtx2d(fx, fy);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(1.0f, 0.0f);
    NuRndrAddVtx2d(fx + fw, fy);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(1.0f, 1.0f);
    NuRndrAddVtx2d(fx + fw, fy + fh);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(0.0f, 1.0f);
    NuRndrAddVtx2d(fx, fy + fh);
    NuRndrVtxCol2d(col);
    NuRndrVtxUV2d(0.0f, 0.0f);
    NuRndrAddVtx2d(fx, fy);
    NuRndrEnd2d();
}

/* A four-colour rectangle, colours in the order top left, top right, bottom left, bottom
 * right, as a triangle strip. */
// FUNCTION: BIONICLE 0x5430e0
void NuRndrGradRect2di(int x, int y, int w, int h, NUCOLOUR32 *col, NUMTL *mtl) {
    float fx;
    float fy;
    float fw;
    float fh;

    fx = x * 0.0625f;
    fy = y * 0.0625f;
    fw = w * 0.0625f;
    fh = h * 0.0625f;
    NuRndrBegin2d(1, 7, mtl);
    NuRndrVtxCol2d(col[0]);
    NuRndrVtxUV2d(0.0f, 0.0f);
    NuRndrAddVtx2d(fx, fy);
    NuRndrVtxCol2d(col[1]);
    NuRndrVtxUV2d(1.0f, 0.0f);
    NuRndrAddVtx2d(fx + fw, fy);
    NuRndrVtxCol2d(col[2]);
    NuRndrVtxUV2d(0.0f, 1.0f);
    NuRndrAddVtx2d(fx, fy + fh);
    NuRndrVtxCol2d(col[3]);
    NuRndrVtxUV2d(1.0f, 1.0f);
    NuRndrAddVtx2d(fx + fw, fy + fh);
    NuRndrEnd2d();
}

/* cnt points (x, y pairs) as a line list, with UV pairs if uvs isn't NULL. */
// FUNCTION: BIONICLE 0x543530
void NuRndrLineStrip2di(int *pts, float *uvs, int cnt, NUCOLOUR32 col, NUMTL *mtl) {
    int i;
    int j;

    NuRndrBegin2d(2, 7, mtl);
    for (i = 0; i < cnt; i++) {
        j = i * 2;
        NuRndrVtxCol2d(col);
        if (uvs != NULL) {
            NuRndrVtxUV2d(uvs[j], uvs[j + 1]);
        }
        NuRndrAddVtx2dZ(pts[j] * 0.0625f, pts[j + 1] * 0.0625f, 0.0f);
    }
    NuRndrEnd2d();
}

/* cnt points (x, y pairs) as a triangle strip, with UV pairs if uvs isn't NULL. */
// FUNCTION: BIONICLE 0x543610
void NuRndrTriStrip2di(int *pts, float *uvs, int cnt, NUCOLOUR32 col, NUMTL *mtl) {
    int i;
    int j;

    NuRndrBegin2d(1, 7, mtl);
    for (i = 0; i < cnt; i++) {
        j = i * 2;
        NuRndrVtxCol2d(col);
        if (uvs != NULL) {
            NuRndrVtxUV2d(uvs[j], uvs[j + 1]);
        }
        NuRndrAddVtx2dZ(pts[j] * 0.0625f, pts[j + 1] * 0.0625f, 0.0f);
    }
    NuRndrEnd2d();
}

/* A 3D line between two vertices, drawn with mtl at world matrix wm. */
// FUNCTION: BIONICLE 0x5432f0
int NuRndrLine3d(NUVTX_TC1 *vtx, NUMTL *mtl, NUMTX *wm) {
    NuRndrBegin3d(2, 7, mtl, wm);
    NuRndrVtxCol3d(vtx[0].diffuse);
    NuRndrVtxUV3d(vtx[0].tc[0], vtx[0].tc[1]);
    NuRndrAddVtx3d(vtx[0].pnt.x, vtx[0].pnt.y, vtx[0].pnt.z);
    NuRndrVtxCol3d(vtx[1].diffuse);
    NuRndrVtxUV3d(vtx[1].tc[0], vtx[1].tc[1]);
    NuRndrAddVtx3d(vtx[1].pnt.x, vtx[1].pnt.y, vtx[1].pnt.z);
    NuRndrEnd3d();
    return 1;
}

/* A 3D debug line in world space with the default material. */
// FUNCTION: BIONICLE 0x543420
void NuRndr3dLine(float x0, float y0, float z0, float x1, float y1, float z1, unsigned int colour) {
    NuRndrBegin3d(2, 5, NULL, &numtx_identity);
    NuRndrVtxCol3d(colour);
    NuRndrVtxUV3d(0.0f, 0.0f);
    NuRndrAddVtx3d(x0, y0, z0);
    NuRndrVtxCol3d(colour);
    NuRndrVtxUV3d(1.0f, 1.0f);
    NuRndrAddVtx3d(x1, y1, z1);
    NuRndrEnd3d();
}

/* Sine through NuTrigTable of an angle held as a float (65536 units a turn). */
#define SPHERE_SIN(a) NuTrigTable[((int)(a) >> 1) & 0x7fff]

/* A unit wireframe sphere at mtx with segs segments a turn: the meridians as one line
 * strip, then each parallel as its own (PS2 name; DynoSDK debug drawing). */
// FUNCTION: BIONICLE 0x5436f0
void NuRndrSphereMtx(NUMTX *mtx, NUCOLOUR32 col, int segs, NUMTL *mtl) {
    float step;
    float a;
    float b;
    float sa;
    float ca;
    float sb;
    float cb;
    int i;
    int j;

    step = 65536.0f / segs;
    a = 0.0f;
    NuRndrBegin3d(3, 5, mtl, mtx);
    for (i = 0; i < segs / 2; i++) {
        sa = SPHERE_SIN(a);
        ca = SPHERE_SIN(a + 16384.0f);
        b = 0.0f;
        for (j = 0; j <= segs; j++) {
            sb = SPHERE_SIN(b);
            NuRndrVtxCol3d(col);
            cb = SPHERE_SIN(b + 16384.0f);
            NuRndrAddVtx3dInline(sb * sa, cb, sb * ca);
            b += step;
        }
        a += step;
    }
    NuRndrEnd3d();
    a = step;
    for (i = 1; i < segs / 2; i++) {
        sb = SPHERE_SIN(a);
        cb = SPHERE_SIN(a + 16384.0f);
        b = 0.0f;
        NuRndrBegin3d(3, 5, mtl, mtx);
        for (j = 0; j <= segs; j++) {
            NuRndrVtxCol3d(col);
            NuRndrAddVtx3dInline(sb * SPHERE_SIN(b), cb, sb * SPHERE_SIN(b + 16384.0f));
            b += step;
        }
        NuRndrEnd3d();
        a += step;
    }
}

/* A wireframe box from min to max at mtx: the two faces at min.z and max.z as a line
 * strip, then the other edges as a line list (name ours; DynoSDK debug drawing). */
// FUNCTION: BIONICLE 0x543a50
void NuRndrWireBox(NUVEC *min, NUVEC *max, NUMTX *mtx, NUCOLOUR32 col) {
    NuRndrBegin3d(3, 5, NULL, mtx);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(min->x, min->y, min->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(min->x, max->y, min->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(max->x, max->y, min->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(max->x, min->y, min->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(min->x, min->y, min->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(min->x, min->y, max->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(min->x, max->y, max->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(max->x, max->y, max->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(max->x, min->y, max->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(min->x, min->y, max->z);
    NuRndrEnd3d();
    NuRndrBegin3d(2, 5, NULL, mtx);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(min->x, max->y, min->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(min->x, max->y, max->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(max->x, max->y, min->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(max->x, max->y, max->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(max->x, min->y, min->z);
    NuRndrVtxCol3d(col);
    NuRndrAddVtx3d(max->x, min->y, max->z);
    NuRndrEnd3d();
}

/* Draws a matrix's axes as arrows: a line for each axis (red x, green y, blue z) and an
 * arrowhead on its end, drawn through mtx. */
// FUNCTION: BIONICLE 0x543f50
void NuRndrAxisArrowsMtx(NUMTX *mtx, float size, NUMTL *mtl) {
    float l2;
    float w;

    l2 = size * 0.8f;
    w = size * 0.1f;
    NuRndrBegin3d(2, 5, mtl, mtx);
    NuRndrVtxCol3d(0xff0000ff);
    NuRndrAddVtx3d(0.0f, 0.0f, 0.0f);
    NuRndrVtxCol3d(0xff0000ff);
    NuRndrAddVtx3d(size, 0.0f, 0.0f);
    NuRndrVtxCol3d(0xff00ff00);
    NuRndrAddVtx3d(0.0f, 0.0f, 0.0f);
    NuRndrVtxCol3d(0xff00ff00);
    NuRndrAddVtx3d(0.0f, size, 0.0f);
    NuRndrVtxCol3d(0xffff0000);
    NuRndrAddVtx3d(0.0f, 0.0f, 0.0f);
    NuRndrVtxCol3d(0xffff0000);
    NuRndrAddVtx3d(0.0f, 0.0f, size);
    NuRndrEnd3d();
    NuRndrBegin3d(3, 5, mtl, mtx);
    NuRndrVtxCol3d(0xff0000ff);
    NuRndrAddVtx3d(l2, -w, 0.0f);
    NuRndrVtxCol3d(0xff0000ff);
    NuRndrAddVtx3d(size, 0.0f, 0.0f);
    NuRndrVtxCol3d(0xff0000ff);
    NuRndrAddVtx3d(l2, w, 0.0f);
    NuRndrEnd3d();
    NuRndrBegin3d(3, 5, mtl, mtx);
    NuRndrVtxCol3d(0xff00ff00);
    NuRndrAddVtx3d(0.0f, l2, w);
    NuRndrVtxCol3d(0xff00ff00);
    NuRndrAddVtx3d(0.0f, size, 0.0f);
    NuRndrVtxCol3d(0xff00ff00);
    NuRndrAddVtx3d(0.0f, l2, -w);
    NuRndrEnd3d();
    NuRndrBegin3d(3, 5, mtl, mtx);
    NuRndrVtxCol3d(0xffff0000);
    NuRndrAddVtx3d(0.0f, w, l2);
    NuRndrVtxCol3d(0xffff0000);
    NuRndrAddVtx3d(0.0f, 0.0f, size);
    NuRndrVtxCol3d(0xffff0000);
    NuRndrAddVtx3d(0.0f, -w, l2);
    NuRndrEnd3d();
}
