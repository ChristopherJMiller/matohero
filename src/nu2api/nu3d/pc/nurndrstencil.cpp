#include <math.h>
#include <string.h>

#include "d3dCalls.h"
extern "C" {
#include "nucamera.h"
#include "numtx.h"
#include "nutrig.h"
#include "nuvec.h"
#include "nuvec4.h"
#include "nuvu0.h"
}
#include "nurndrstencil.h"
#include "pcdisplay.h"

/* The PC's stencil shadow volumes, drawn after the frame's materials (PC only; the file
 * name and every name in it are ours): the extruded quads are collected in a vertex array
 * (0x357dd40, 4 vertices of 16 bytes a quad), then drawn twice into the stencil buffer (the
 * front and back faces count up and down), and a screen-sized quad darkens what the stencil
 * marks. */

/* A vertex of a shadow volume. */
typedef struct pcstencilvtx_s {
    float x, y, z;
    unsigned int diffuse;
} PCSTENCILVTX;

/* A vertex of the screen quad (the PC's pre-transformed lit vertex plus two floats). */
typedef struct pcquadvtx_s {
    float x, y, z, rhw;
    unsigned int diffuse;
    float u, v;
} PCQUADVTX;

extern int pc_hw_feature_8; /* pcapi.cpp */

extern "C" {
extern unsigned int curlightcol;
void PCSetVertexDeclaration(int type);
void PCStencilQuadCreate(void);
void NuDlistReleaseVertexBuffer(void);
void NuDlistCreateVertexBuffer(void);
void PCStencilDrawVolumes(void);
void PCStencilDrawQuad(void);
void PCStencilVolumePasses(void);
void PCStencilBuild(unsigned int mask, unsigned int state);
void PCSetWorldIdentity(void);
void PCStencilCylinder(NUCYLINDER *cylinder, NUMTX *mtx, NUVEC *ext);
void PCStencilEllipsoid(NUELLIPSOID *e, NUMTX *mtx, NUVEC *ext, float y, float y2);
void PCStencilPols(NUMTX *mtx, NUVEC4 *norms, NUVEC4 *verts, NUVEC *ext);
void PCStencilSetup(NUVEC *dir);
}

/* The screen quad's vertex buffer (4 vertices), the volumes' vertex and index buffers, and
 * whether the vertex buffer holds the volumes already (set after the first, small, upload). */
// GLOBAL: BIONICLE 0x3493720
IDirect3DVertexBuffer9 *pc_stencil_quad_vb;

// GLOBAL: BIONICLE 0x3493724
IDirect3DVertexBuffer9 *pc_stencil_vb;

// GLOBAL: BIONICLE 0x3493728
void *pc_stencil_ib;

// GLOBAL: BIONICLE 0x349372c
int pc_stencil_uploaded;

/* The number of vertices collected. */
// GLOBAL: BIONICLE 0x3492e64
int pc_stencil_vertex_count;

// GLOBAL: BIONICLE 0x357dd40
PCSTENCILVTX pc_stencil_vertices[14000]; /* up to the queued casters at 0x35b4840 */

/* The stencil test the screen quad is drawn with: the function, the pass operation and the
 * reference value. */
// GLOBAL: BIONICLE 0x616f54
int pc_stencil_func = 2;

// GLOBAL: BIONICLE 0x616f58
int pc_stencil_pass = 1;

// GLOBAL: BIONICLE 0x616f5c
int pc_stencil_ref = 0x60;

/* The queued casters, the numbers of vertices where each volume starts (up to 250), the
 * ring of 8 unit vectors the volumes are cut with, and a count of what was built (names
 * ours). */
extern "C" {
// GLOBAL: BIONICLE 0x35b4840
shadstoretype pc_shadstore[0x118];

// GLOBAL: BIONICLE 0x3492e60
int pc_nshadstore;
}

// GLOBAL: BIONICLE 0x3492e68
unsigned int pc_stencil_nstarts;

// GLOBAL: BIONICLE 0x357d940
int pc_stencil_starts[250];

// GLOBAL: BIONICLE 0x35bba00
NUVEC pc_stencil_ring[8];

// GLOBAL: BIONICLE 0x35bba6c
int pc_stencil_stat;

/* Stores the quad (p, p + ext * 5, q + ext * 5, q) of a volume for the corners p = v0 and
 * q = v1 (both already moved to the caster's place), and counts it.
 * The extruded corners go through vq[2] and vq[3] and are copied as words, as the original
 * (0x556c81-0x556d26, 0x5571d8-0x55727d). p's sums add the product ext * 5 as computed and q's
 * read it back from e0..e2 (rounded to float), as the original's `fst e; fadd st, st(6)` and
 * `fld e` (0x556c6c-0x556cc5, 0x5571c3-0x55721c). The original reads ext->z before it stores
 * pc_stencil_vertex_count (0x556c8f, 0x556c92); ours reads it after (ext is the caller's local). */
#define PC_CYL_QUAD(v0, v1)                                            \
    do {                                                               \
        float e0, e1, e2;                                              \
        int w = vc;                                                    \
        vc += 4;                                                       \
        vq[2].x = ext->x * 5.0f + (v0).x;                              \
        e0 = ext->x * 5.0f;                                            \
        vq[2].y = ext->y * 5.0f + (v0).y;                              \
        e1 = ext->y * 5.0f;                                            \
        pc_stencil_vertex_count = vc;                                  \
        vq[2].z = ext->z * 5.0f + (v0).z;                              \
        e2 = ext->z * 5.0f;                                            \
        vq[3].x = e0 + (v1).x;                                         \
        vq[3].y = e1 + (v1).y;                                         \
        vq[3].z = e2 + (v1).z;                                         \
        pc_stencil_vertices[w].x = (v0).x;                             \
        pc_stencil_vertices[w].y = (v0).y;                             \
        pc_stencil_vertices[w].z = (v0).z;                             \
        pc_stencil_vertices[w + 1].x = vq[2].x;                        \
        pc_stencil_vertices[w + 1].y = vq[2].y;                        \
        pc_stencil_vertices[w + 1].z = vq[2].z;                        \
        pc_stencil_vertices[w + 2].x = vq[3].x;                        \
        pc_stencil_vertices[w + 2].y = vq[3].y;                        \
        pc_stencil_vertices[w + 2].z = vq[3].z;                        \
        pc_stencil_vertices[w + 3].x = (v1).x;                         \
        pc_stencil_vertices[w + 3].y = (v1).y;                         \
        pc_stencil_vertices[w + 3].z = (v1).z;                         \
        pc_stencil_vertices[w].diffuse = 0xffffffff;                   \
        pc_stencil_vertices[w + 1].diffuse = 0xffffffff;               \
        pc_stencil_vertices[w + 2].diffuse = 0xffffffff;               \
        pc_stencil_vertices[w + 3].diffuse = 0xffffffff;               \
    } while (0)

/* Adds the volume of a cylinder: the caster's matrix moves its centre and its three axes;
 * the volume is the extrusion of the outline seen from the light, a ring of 4 quads (when
 * the low bit of the centre's x is clear) or 10 (the PS2 has NuRndrShadowCylinderCap). */
// FUNCTION: BIONICLE 0x556230
extern "C" void PCStencilCylinder(NUCYLINDER *cylinder, NUMTX *mtx, NUVEC *ext) {
    /* The original keeps c4, ax, ay and az in one 0x200-byte block of its frame (+0x40, +0, +0x10, +0x20; the
     * rest is never touched), kept whole because its members are passed by address. The block's real type is
     * unknown: an int array viewed as NUVEC4s, like PCStencilPols' VU0 scratch, is a reconstruction from the
     * frame. About 0x34 bytes of scalars above c are still missing.
     * The ring corners p and q of each step live in the ax and ay slots (+0, +0x10: the original's ring loops
     * load them from there, 0x556570-0x55659b and 0x557047-0x55706a), and the extruded corners in the az slot
     * and the one after it (+0x20, +0x30; the original stores them at 0xdc-0xf0 in the 0x556c88 copies once az
     * has been used for d). */
    int buf[0x80];
    NUVEC4 *vq = (NUVEC4 *)buf;
    NUVEC4 c;
    NUVEC a, b, d, n, o;
    float m, la, k, s;
    float t0, t1;
    float ux, uy, uz;
    int i, vc;

    if (*(unsigned char *)&cylinder->centre.x & 1) {
        vq[4].x = cylinder->centre.x;
        vq[4].y = cylinder->centre.y;
        vq[4].z = cylinder->centre.z;
        vq[4].w = 1.0f;

        NuVec4MtxTransformH(&c, &vq[4], mtx);
        vq[0].x = cylinder->y_axis.x + cylinder->centre.x;
        vq[0].y = cylinder->y_axis.y + cylinder->centre.y;
        vq[0].w = 1.0f;
        vq[0].z = cylinder->y_axis.z + cylinder->centre.z;
        NuVec4MtxTransformH(&vq[0], &vq[0], mtx);
        a.x = vq[0].x - c.x;
        vq[1].w = 1.0f;
        a.y = vq[0].y - c.y;
        a.z = vq[0].z - c.z;
        vq[1].x = cylinder->x_axis.x + cylinder->centre.x;
        vq[1].y = cylinder->x_axis.y + cylinder->centre.y;
        vq[1].z = cylinder->x_axis.z + cylinder->centre.z;
        NuVec4MtxTransformH(&vq[1], &vq[1], mtx);
        b.x = vq[1].x - c.x;
        vq[2].w = 1.0f;
        b.y = vq[1].y - c.y;
        b.z = vq[1].z - c.z;
        vq[2].x = cylinder->z_axis.x + cylinder->centre.x;
        vq[2].y = cylinder->z_axis.y + cylinder->centre.y;
        vq[2].z = cylinder->z_axis.z + cylinder->centre.z;
        NuVec4MtxTransformH(&vq[2], &vq[2], mtx);
        d.x = vq[2].x - c.x;
        d.y = vq[2].y - c.y;
        d.z = vq[2].z - c.z;
        ux = a.x;
        uy = a.y;
        uz = a.z;
        NuVecCross(&n, &a, ext);
        m = n.x * n.x + n.y * n.y + n.z * n.z;
        if (m > 0.0f) {
            m = NuFsqrt(m);
            if (m != 0.0f) {
                m = 1.0f / m;
            } else {
                m = 0.0f;
            }
        }
        n.x = n.x * m;
        n.y = n.y * m;
        n.z = n.z * m;
        la = ux * ux + uy * uy + uz * uz;
        la = (la > 0.0f && (s = NuFsqrt(la)) != 0.0f) ? 1.0f / s : 0.0f;
        t0 = n.x * b.x + n.y * b.y + n.z * b.z;
        t1 = n.x * d.x + n.y * d.y + n.z * d.z;
        k = NuFsqrt(t0 * t0 + t1 * t1);
        vc = pc_stencil_vertex_count;
        /* Every case computes p.x first, as the original (0x5565cd, 0x5566cd, 0x556922): then p and q stay
         * on the x87 stack across the switch (loaded at 0x556570-0x55659b), where p.y computed first went
         * through its slot (rounded) in every case. */
        for (i = 0; i < 10; i++) {
            NUVEC &p = *(NUVEC *)&vq[0], &q = *(NUVEC *)&vq[1];

            pc_stencil_stat += 2;
            switch (i) {
            case 0:
                p.x = n.x * k + ux;
                p.y = n.y * k + uy;
                p.z = n.z * k + uz;
                q.x = n.x * k - ux;
                q.y = n.y * k - uy;
                q.z = n.z * k - uz;
                break;
            case 1:
                p.x = n.x * k - ux;
                p.y = n.y * k - uy;
                p.z = n.z * k - uz;
                s = la * k;
                q.x = (n.x * k * 0.707107 - ux) - s * ux * 0.707107;
                q.y = (n.y * k * 0.707107 - uy) - s * uy * 0.707107;
                q.z = (n.z * k * 0.707107 - uz) - s * uz * 0.707107;
                break;
            case 2:
                s = la * k;
                p.x = (n.x * k * 0.707107 - ux) - s * ux * 0.707107;
                p.y = (n.y * k * 0.707107 - uy) - s * uy * 0.707107;
                p.z = (n.z * k * 0.707107 - uz) - s * uz * 0.707107;
                q.x = -ux - k * ux;
                q.y = -uy - k * uy;
                q.z = -uz - k * uz;
                break;
            case 3:
                p.x = -ux - k * ux;
                p.y = -uy - k * uy;
                p.z = -uz - k * uz;
                s = la * k;
                q.x = (-ux - n.x * k * 0.707107) - s * ux * 0.707107;
                q.y = (-uy - n.y * k * 0.707107) - s * uy * 0.707107;
                q.z = (-uz - n.z * k * 0.707107) - s * uz * 0.707107;
                break;
            case 4:
                s = la * k;
                p.x = (-ux - n.x * k * 0.707107) - s * ux * 0.707107;
                p.y = (-uy - n.y * k * 0.707107) - s * uy * 0.707107;
                p.z = (-uz - n.z * k * 0.707107) - s * uz * 0.707107;
                q.x = -ux - n.x * k;
                q.y = -uy - n.y * k;
                q.z = -uz - n.z * k;
                break;
            case 5:
                p.x = -ux - n.x * k;
                p.y = -uy - n.y * k;
                p.z = -uz - n.z * k;
                q.x = ux - n.x * k;
                q.y = uy - n.y * k;
                q.z = uz - n.z * k;
                break;
            case 6:
                p.x = ux - n.x * k;
                p.y = uy - n.y * k;
                p.z = uz - n.z * k;
                q.x = la * k * ux * 0.707107 + (ux - n.x * k * 0.707107);
                q.y = la * k * uy * 0.707107 + (uy - n.y * k * 0.707107);
                s = n.z * k * 0.707107;
                q.z = la * k * uz * 0.707107 + (uz - s);
                break;
            case 7:
                s = la * k;
                p.x = s * ux * 0.707107 + (ux - n.x * k * 0.707107);
                p.y = s * uy * 0.707107 + (uy - n.y * k * 0.707107);
                p.z = s * uz * 0.707107 + (uz - n.z * k * 0.707107);
                q.z = k + 1.0f;
                q.x = q.z * ux;
                q.y = q.z * uy;
                q.z = q.z * uz;
                break;
            case 8:
                p.z = k + 1.0f;
                p.x = p.z * ux;
                p.y = p.z * uy;
                p.z = p.z * uz;
                q.x = la * k * ux * 0.707107 + (ux - n.x * k * -0.707107);
                q.y = la * k * uy * 0.707107 + (uy - n.y * k * -0.707107);
                s = k * n.z * -0.707107;
                q.z = la * k * uz * 0.707107 + (uz - s);
                break;
            case 9:
                s = la * k;
                p.x = s * ux * 0.707107 + (ux - n.x * k * -0.707107);
                p.y = s * uy * 0.707107 + (uy - n.y * k * -0.707107);
                p.z = s * uz * 0.707107 + (uz - n.z * k * -0.707107);
                q.x = n.x * k + ux;
                q.y = n.y * k + uy;
                q.z = n.z * k + uz;
                break;
            }
            p.x = c.x + p.x;
            p.y = c.y + p.y;
            p.z = c.z + p.z;
            q.x = q.x + c.x;
            q.y = q.y + c.y;
            q.z = q.z + c.z;
            PC_CYL_QUAD(p, q);
        }
    } else {
        vq[4].x = cylinder->centre.x;
        vq[4].y = cylinder->centre.y;
        vq[4].z = cylinder->centre.z;
        vq[4].w = 1.0f;
        NuVec4MtxTransformH(&c, &vq[4], mtx);
        vq[0].x = cylinder->y_axis.x + cylinder->centre.x;
        vq[0].y = cylinder->y_axis.y + cylinder->centre.y;
        vq[0].w = 1.0f;
        vq[0].z = cylinder->y_axis.z + cylinder->centre.z;
        NuVec4MtxTransformH(&vq[0], &vq[0], mtx);
        a.x = vq[0].x - c.x;
        vq[1].w = 1.0f;
        a.y = vq[0].y - c.y;
        a.z = vq[0].z - c.z;
        vq[1].x = cylinder->x_axis.x + cylinder->centre.x;
        vq[1].y = cylinder->x_axis.y + cylinder->centre.y;
        vq[1].z = cylinder->x_axis.z + cylinder->centre.z;
        NuVec4MtxTransformH(&vq[1], &vq[1], mtx);
        b.x = vq[1].x - c.x;
        vq[2].w = 1.0f;
        b.y = vq[1].y - c.y;
        b.z = vq[1].z - c.z;
        vq[2].x = cylinder->z_axis.x + cylinder->centre.x;
        vq[2].y = cylinder->z_axis.y + cylinder->centre.y;
        vq[2].z = cylinder->z_axis.z + cylinder->centre.z;
        NuVec4MtxTransformH(&vq[2], &vq[2], mtx);
        d.x = vq[2].x - c.x;
        d.y = vq[2].y - c.y;
        d.z = vq[2].z - c.z;
        ux = a.x;
        uy = a.y;
        uz = a.z;
        NuVecCross(&n, &a, ext);
        m = n.x * n.x + n.y * n.y + n.z * n.z;
        if (m > 0.0f) {
            m = NuFsqrt(m);
            if (m != 0.0f) {
                m = 1.0f / m;
            } else {
                m = 0.0f;
            }
        }
        n.x = n.x * m;
        n.y = n.y * m;
        n.z = n.z * m;
        la = ux * ux + uy * uy + uz * uz;
        if (la > 0.0f) {
            NuFsqrt(la);
        }
        t0 = n.y * b.y + n.x * b.x + n.z * b.z;
        t1 = n.x * d.x + n.y * d.y + n.z * d.z;
        k = NuFsqrt(t0 * t0 + t1 * t1);
        o.x = n.x * k;
        o.y = n.y * k;
        o.z = n.z * k;
        vc = pc_stencil_vertex_count;
        for (i = 0; i < 4; i++) {
            NUVEC &p = *(NUVEC *)&vq[0], &q = *(NUVEC *)&vq[1];

            switch (i) {
            case 0:
                p.x = o.x + ux;
                p.y = o.y + uy;
                p.z = o.z + uz;
                q.x = o.x - ux;
                q.y = o.y - uy;
                q.z = o.z - uz;
                break;
            case 1:
                p.x = o.x - ux;
                p.y = o.y - uy;
                p.z = o.z - uz;
                q.x = -ux - o.x;
                q.y = -uy - o.y;
                q.z = -uz - o.z;
                break;
            case 2:
                p.x = -ux - o.x;
                p.y = -uy - o.y;
                p.z = -uz - o.z;
                q.x = ux - o.x;
                q.y = uy - o.y;
                q.z = uz - o.z;
                break;
            case 3:
                p.x = ux - o.x;
                p.y = uy - o.y;
                p.z = uz - o.z;
                q.x = o.x + ux;
                q.y = o.y + uy;
                q.z = o.z + uz;
                break;
            }
            p.x = c.x + p.x;
            p.y = c.y + p.y;
            p.z = c.z + p.z;
            q.x = q.x + c.x;
            q.y = q.y + c.y;
            q.z = q.z + c.z;
            PC_CYL_QUAD(p, q);
        }
    }
}


/* Adds the volume of an ellipsoid: for the 8 steps round a ring, the quad from the edge of
 * the transformed ellipsoid's silhouette, extruded by the vector (PS2: NuRndrShadowEllipse;
 * the PC takes one ellipsoid at a time, and ignores its last two arguments). */
// FUNCTION: BIONICLE 0x557310
extern "C" void PCStencilEllipsoid(NUELLIPSOID *e, NUMTX *mtx, NUVEC *ext, float y, float y2) {
    NUVEC4 c4, ax4, ay4, az4;
    NUVEC4 c, a, b, d;
    float la, lb, lc;
    unsigned int col;
    int i, k;
    float *p;

    c4.x = e->centre.x;
    c4.y = e->centre.y;
    c4.z = e->centre.z;
    c4.w = 1.0f;
    NuVec4MtxTransformH(&c, &c4, mtx);
    ax4.x = e->x_axis.x + e->centre.x;
    ax4.y = e->x_axis.y + e->centre.y;
    ax4.w = 1.0f;
    ax4.z = e->x_axis.z + e->centre.z;
    NuVec4MtxTransformH(&ax4, &ax4, mtx);
    a.x = ax4.x - c.x;
    a.y = ax4.y - c.y;
    a.z = ax4.z - c.z;
    /* Every point is transformed with w = 1, as the original sets each w before its transform (ay4.w at
     * 0x5573c7, before the call at 0x55740f; az4.w at 0x55741b, before the call at 0x55747e); ours set
     * ay4.w after its transform and az4.w never, so the two axes were transformed with whatever w the
     * stack held (their translation scaled by it). */
    ay4.x = e->y_axis.x + e->centre.x;
    ay4.y = e->y_axis.y + e->centre.y;
    ay4.z = e->y_axis.z + e->centre.z;
    ay4.w = 1.0f;
    NuVec4MtxTransformH(&ay4, &ay4, mtx);
    b.x = ay4.x - c.x;
    b.y = ay4.y - c.y;
    b.z = ay4.z - c.z;
    az4.x = e->z_axis.x + e->centre.x;
    az4.y = e->z_axis.y + e->centre.y;
    az4.z = e->z_axis.z + e->centre.z;
    az4.w = 1.0f;
    NuVec4MtxTransformH(&az4, &az4, mtx);
    d.x = az4.x - c.x;
    d.y = az4.y - c.y;
    d.z = az4.z - c.z;
    la = NuFsqrt(a.x * a.x + a.y * a.y + a.z * a.z);
    la = la != 0.0f ? 1.0f / la : 0.0f;
    lb = NuFsqrt(b.x * b.x + b.y * b.y + b.z * b.z);
    lb = lb != 0.0f ? 1.0f / lb : 0.0f;
    lc = NuFsqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    lc = lc != 0.0f ? 1.0f / lc : 0.0f;
    if (pc_stencil_nstarts < 250) {
        pc_stencil_starts[pc_stencil_nstarts] = pc_stencil_vertex_count;
        pc_stencil_nstarts++;
    }
    col = curlightcol;
    p = &pc_stencil_ring[0].y;
    for (i = 1, k = 8; k != 0; k--, i++, p += 3) {
        float pa, pb, pc, qa, qb, qc;
        float px, py;
        /* The original builds the step's four corners in a stack array of 16-byte vertices (the corner, the
         * second corner, each plus the extrusion; 0x557660-0x55781c), stepwise, then writes them to the vertex
         * array one by one with the count incremented after each (0x55781c-0x5578db). The first corner's z is
         * stored once, with the centre added to the unrounded sum (0x5576f0-0x5576f9: fadd st(3); fstp [esp+0x8c]).
         * (That add and store are at 0x557779-0x55777f; the extruded corner's z reads the stored value back,
         * fld [esp+0x8c] at 0x5577da. The second corner's z sum is stored (0x55775c) and reloaded before the
         * centre is added (0x5577b1-0x5577bc), as its x and y are. Written as c.z + sum in one statement, MSVC
         * kept both z values on the x87 stack: the extruded z added to the unrounded first-corner z, and the
         * second corner's z sum not rounded before the centre was added.) */
        NUVEC4 t[4];
        int n = i & 7;

        pc_stencil_stat += 2;
        pa = ((a.z * p[1] + a.x * p[-1]) + a.y * p[0]) * la;
        pb = ((b.z * p[1] + b.x * p[-1]) + b.y * p[0]) * lb;
        pc = ((d.z * p[1] + d.x * p[-1]) + d.y * p[0]) * lc;
        t[0].x = pa * a.x + pb * b.x + d.x * pc;
        t[0].y = pa * a.y + pb * b.y + d.y * pc;
        t[0].z = pa * a.z + pb * b.z + pc * d.z;
        qa = ((a.z * pc_stencil_ring[n].z + a.x * pc_stencil_ring[n].x) + a.y * pc_stencil_ring[n].y) * la;
        qb = ((b.z * pc_stencil_ring[n].z + b.x * pc_stencil_ring[n].x) + b.y * pc_stencil_ring[n].y) * lb;
        qc = ((d.z * pc_stencil_ring[n].z + d.x * pc_stencil_ring[n].x) + d.y * pc_stencil_ring[n].y) * lc;
        t[1].x = qa * a.x + qb * b.x + d.x * qc;
        t[1].y = qa * a.y + qb * b.y + d.y * qc;
        t[1].z = qa * a.z + qb * b.z + qc * d.z;
        px = c.x + t[0].x;
        py = c.y + t[0].y;
        t[0].z = c.z + t[0].z;
        t[1].x = t[1].x + c.x;
        t[1].y = t[1].y + c.y;
        t[1].z = t[1].z + c.z;
        t[2].x = px + ext->x;
        t[2].y = py + ext->y;
        t[2].z = t[0].z + ext->z;
        t[3].x = t[1].x + ext->x;
        t[3].y = t[1].y + ext->y;
        t[3].z = t[1].z + ext->z;
        pc_stencil_vertices[pc_stencil_vertex_count].diffuse = col;
        pc_stencil_vertices[pc_stencil_vertex_count].x = px;
        pc_stencil_vertices[pc_stencil_vertex_count].y = py;
        pc_stencil_vertices[pc_stencil_vertex_count].z = t[0].z;
        pc_stencil_vertex_count++;
        pc_stencil_vertices[pc_stencil_vertex_count].diffuse = col;
        pc_stencil_vertices[pc_stencil_vertex_count].x = t[2].x;
        pc_stencil_vertices[pc_stencil_vertex_count].y = t[2].y;
        pc_stencil_vertices[pc_stencil_vertex_count].z = t[2].z;
        pc_stencil_vertex_count++;
        pc_stencil_vertices[pc_stencil_vertex_count].diffuse = col;
        pc_stencil_vertices[pc_stencil_vertex_count].x = t[3].x;
        pc_stencil_vertices[pc_stencil_vertex_count].y = t[3].y;
        pc_stencil_vertices[pc_stencil_vertex_count].z = t[3].z;
        pc_stencil_vertex_count++;
        pc_stencil_vertices[pc_stencil_vertex_count].diffuse = col;
        pc_stencil_vertices[pc_stencil_vertex_count].x = t[1].x;
        pc_stencil_vertices[pc_stencil_vertex_count].y = t[1].y;
        pc_stencil_vertices[pc_stencil_vertex_count].z = t[1].z;
        pc_stencil_vertex_count++;
    }
}

/* Adds the volume of a mesh (PS2: NuRndrShadowPols): for each face (a normal and a vertex
 * count at 0x0c, vertices four floats apart) facing away from the light, the quads from its
 * edges extruded by the vector. */
// FUNCTION: BIONICLE 0x557900
extern "C" void PCStencilPols(NUMTX *mtx, NUVEC4 *norms, NUVEC4 *verts, NUVEC *ext) {
    int buf[0x100];
    _VUMTX *m;
    _VUVEC *p;
    int nfaces, nv;
    NUVEC4 *vp;

    p = (_VUVEC *)(((INT_PTR)buf + 15) & ~15);
    m = (_VUMTX *)p;
    p += 4;
    NuCameraGetVPCSMtx();
    nfaces = *(int *)&verts->w;
    m->m = *mtx;
    for (; nfaces > 0; nfaces--) {
        p[0].v4 = *norms;
        p[0].w = 1.0f;
        NuVec4MtxRotateVU0(&p[0].v4, &p[0].v4, &m->m);
        if (!(p[0].x * ext->x + p[0].y * ext->y + p[0].z * ext->z > 0.0f)) {
            nv = *(int *)&norms->w;
            vp = verts;
            if (nv > 0) {
                do {
                    pc_stencil_stat += 6;
                    p[0].v4 = *vp;
                    p[0].w = 1.0f;
                    NuVec4MtxTransformH(&p[0].v4, &p[0].v4, &m->m);
                    if (nv == 1) {
                        p[1].v4 = *verts;
                    } else {
                        p[1].v4 = vp[1];
                    }
                    p[1].w = 1.0f;
                    NuVec4MtxTransformH(&p[1].v4, &p[1].v4, &m->m);
                    p[2].x = p[0].x + ext->x;
                    p[2].w = 1.0f;
                    p[3].w = 1.0f;
                    p[2].y = p[0].y + ext->y;
                    p[2].z = ext->z + p[0].z;
                    p[3].x = p[1].x + ext->x;
                    p[3].y = p[1].y + ext->y;
                    p[3].z = p[1].z + ext->z;
                    pc_stencil_vertices[pc_stencil_vertex_count].diffuse = 0xffffffff;
                    pc_stencil_vertices[pc_stencil_vertex_count].x = p[0].x;
                    pc_stencil_vertices[pc_stencil_vertex_count].y = p[0].y;
                    pc_stencil_vertices[pc_stencil_vertex_count].z = p[0].z;
                    pc_stencil_vertex_count++;
                    pc_stencil_vertices[pc_stencil_vertex_count].diffuse = 0xffffffff;
                    pc_stencil_vertices[pc_stencil_vertex_count].x = p[2].x;
                    pc_stencil_vertices[pc_stencil_vertex_count].y = p[2].y;
                    pc_stencil_vertices[pc_stencil_vertex_count].z = p[2].z;
                    pc_stencil_vertex_count++;
                    pc_stencil_vertices[pc_stencil_vertex_count].diffuse = 0xffffffff;
                    pc_stencil_vertices[pc_stencil_vertex_count].x = p[3].x;
                    pc_stencil_vertices[pc_stencil_vertex_count].y = p[3].y;
                    pc_stencil_vertices[pc_stencil_vertex_count].z = p[3].z;
                    pc_stencil_vertex_count++;
                    pc_stencil_vertices[pc_stencil_vertex_count].diffuse = 0xffffffff;
                    pc_stencil_vertices[pc_stencil_vertex_count].x = p[1].x;
                    pc_stencil_vertices[pc_stencil_vertex_count].y = p[1].y;
                    pc_stencil_vertices[pc_stencil_vertex_count].z = p[1].z;
                    pc_stencil_vertex_count++;
                    nv--;
                    vp += 1;
                } while (nv > 0);
            }
            p[8].v4 = p[1].v4;
        }
        verts += *(int *)&norms->w;
        norms += 1;
    }
}

/* The angles of a direction: the heading about Y (written to the third argument) and the
 * pitch (written to the second). */
// FUNCTION: BIONICLE 0x557bc0
extern "C" void PCStencilDirAngles(NUVEC *dir, float *pitch, float *yaw) {
    *yaw = (float)NuAtan2D(dir->x, dir->z);
    *pitch = (float)NuAtan2D(-dir->y, NuFsqrt(dir->x * dir->x + dir->z * dir->z));
}

/* Rotates a vector by the angle about X, then about Y (angles in NUANG units). */
// FUNCTION: BIONICLE 0x557c30
extern "C" void PCStencilRotate(NUVEC *v, float pitch, float yaw) {
    float sx = NU_SIN_LUT((int)pitch);
    float cx = NU_SIN_LUT((int)(pitch + 16384.0f));
    float sy = NU_SIN_LUT((int)yaw);
    float cy = NU_SIN_LUT((int)(yaw + 16384.0f));
    float t = cx * v->z + sx * v->y;

    v->y = cx * v->y - sx * v->z;
    v->z = t * cy - sy * v->x;
    v->x = t * sy + cy * v->x;
}

/* Turns the light direction into the extrusion vector (in place: (0, 0, its length), turned
 * back by the angles) and fills the ring of 8 unit vectors turned the same way. */
// FUNCTION: BIONICLE 0x557cf0
extern "C" void PCStencilSetup(NUVEC *dir) {
    float ang[3];
    int i;
    NUVEC *r;

    PCStencilDirAngles(dir, &ang[0], &ang[1]);
    if (ang[0] < 8192.0f) {
        ang[0] = 8192.0f;
    }
    dir->z = NuFsqrt(dir->z * dir->z + dir->y * dir->y + dir->x * dir->x);
    dir->x = 0.0f;
    dir->y = 0.0f;
    PCStencilRotate(dir, ang[0], ang[1]);
    r = pc_stencil_ring;
    i = 0;
    do {
        r->x = NU_COS_LUT(i / 8);
        r->y = -NU_SIN_LUT(i / 8);
        r->z = 0.0f;
        PCStencilRotate(r, ang[0], ang[1]);
        r++;
        i += 0x10000;
    } while ((INT_PTR)r < (INT_PTR)&pc_stencil_ring[8]);
}

/* Builds the volumes of the queued casters whose flags under the mask equal the state, and
 * only of the ones near enough to count (PS2: NuRndrShadowStack): each caster is turned
 * into its extrusion vector, then its cylinders, ellipsoids and mesh get volumes. */
// FUNCTION: BIONICLE 0x557dd0
extern "C" void PCStencilBuild(unsigned int mask, unsigned int state) {
    NUVEC ext;
    int i;
    float y, y2, d2, fade;
    int last;
    int active;
    int type;
    int j;
    unsigned int id;
    shadstoretype *e;
    float far_;

    id = 0xffffffff;
    active = 0;
    pc_stencil_stat = 0;
    e = pc_shadstore;
    for (i = pc_nshadstore; i > 0; i--) {
        if (e->shadowid != id) {
            id = e->shadowid;
        }
        e++;
    }
    last = -1;
    type = 1;
    for (i = 0; i < pc_nshadstore; i++) {
        if (pc_shadstore[i].shadowid != last) {
            last = pc_shadstore[i].shadowid;
            if ((pc_shadstore[i].shade & mask) != state) {
                goto inactive;
            }
            fade = pc_shadstore[i].fade;
            far_ = pc_shadstore[i].fadefar;
            y = 1e7f;
            y2 = -1e7f;
            /* The original joins the x and y squares first, then z (0x557e59-0x557e98); MSVC
             * gives that grouping, with the original's loads, to this order unbracketed. */
            d2 = (pc_shadstore[i].mtx._30 - global_camera.mtx._30) * (pc_shadstore[i].mtx._30 - global_camera.mtx._30) +
                 (pc_shadstore[i].mtx._31 - global_camera.mtx._31) * (pc_shadstore[i].mtx._31 - global_camera.mtx._31) +
                 (pc_shadstore[i].mtx._32 - global_camera.mtx._32) * (pc_shadstore[i].mtx._32 - global_camera.mtx._32);
            if (d2 >= far_ * far_) {
            inactive:
                active = 0;
                continue;
            }
            active = 1;
            if (pc_shadstore[i].ldir.x >= 65536.0f) {
                ext.x = 0.0f;
                ext.y = -1.0f;
                ext.z = 0.0f;
                PCStencilSetup(&ext);
                ext.y = -4.0f;
                if (type != 5 && pc_shadstore[i].ldir.z == 0.0f) {
                    type = 5;
                }
                y = pc_shadstore[i].ldir.y;
                y2 = pc_shadstore[i].ldir.z;
            } else {
                ext.x = pc_shadstore[i].ldir.x;
                ext.y = pc_shadstore[i].ldir.y;
                ext.z = pc_shadstore[i].ldir.z;
                if (type != 1) {
                    type = 1;
                }
                PCStencilSetup(&ext);
                ext.x = ext.x * 4.0f;
                ext.y = ext.y * 4.0f;
                ext.z = ext.z * 4.0f;
            }
            if (fade * fade < d2) {
                NuFsqrt(d2);
            }
        } else {
            if (!active) {
                continue;
            }
        }
        if (pc_shadstore[i].cylinders != NULL) {
            for (j = 0; j < pc_shadstore[i].ncylinders; j++) {
                PCStencilCylinder(pc_shadstore[i].cylinders + j, &pc_shadstore[i].mtx, &ext);
            }
        }
        if (pc_shadstore[i].ellipsoids != NULL) {
            for (j = 0; j < pc_shadstore[i].nellipsoids; j++) {
                PCStencilEllipsoid(pc_shadstore[i].ellipsoids + j, &pc_shadstore[i].mtx, &ext, y, y2);
            }
        }
        if (pc_shadstore[i].shadow_meshes != NULL) {
            for (j = 0; j < pc_shadstore[i].nshadow_meshes; j++) {
                PCStencilPols(&pc_shadstore[i].mtx, pc_shadstore[i].shadow_meshes->normals, pc_shadstore[i].shadow_meshes->verts, &ext);
            }
        }
    }
}

/* Builds and draws the stencil shadows at the end of the scene, if the device does them and
 * any casters were queued (flags 0x80 = state 0), then empties the queue. */
// FUNCTION: BIONICLE 0x558c30
extern "C" void NuRndrStencilShadows(void) {
    if (pc_hw_feature_8 != 0 && pc_nshadstore != 0) {
        d3dSetVertexShader(NULL);
        d3dSetPixelShader(NULL);
        d3dSetRenderState(0xf, 0);
        d3dSetRenderState(0x17, 4);
        d3dSetTexture(0, NULL);
        PCSetWorldIdentity();
        PCStencilBuild(0x80, 0);
        PCStencilVolumePasses();
        PCStencilDrawQuad();
        d3dSetRenderState(7, 1);
        d3dSetRenderState(0x34, 0);
        d3dSetRenderState(0xe, 1);
        d3dSetRenderState(0x1b, 0);
        d3dSetRenderState(0x16, 3);
        pc_stencil_vertex_count = 0;
        pc_nshadstore = 0;
        return;
    }
    pc_nshadstore = 0;
}

// FUNCTION: BIONICLE 0x558ce0
extern "C" void NuDlistReleaseVertexBuffer(void) {
    d3dRelease((IUnknown **)&pc_stencil_vb);
}

// FUNCTION: BIONICLE 0x558cf0
extern "C" void NuDlistCreateVertexBuffer(void) {
    d3dRelease((IUnknown **)&pc_stencil_vb);
    d3dCreateVertexBuffer(0x40000, 0x208, 0, 0, (void **)&pc_stencil_vb);
    PCStencilQuadCreate();
}

/* Makes the screen-sized quad (the back buffer's size, in the screen's pre-transformed
 * coordinates, black with alpha 0x4b). */
// FUNCTION: BIONICLE 0x558930
extern "C" void PCStencilQuadCreate(void) {
    PCQUADVTX *v;

    if (pc_stencil_quad_vb != NULL) {
        pc_stencil_quad_vb->Release();
        pc_stencil_quad_vb = NULL;
    }
    d3dCreateVertexBuffer(0x70, 0, 0, 1, (void **)&pc_stencil_quad_vb);
    if (pc_stencil_quad_vb->Lock(0, 0, (void **)&v, 0) >= 0) {
        v[0].x = 0.0f;
        v[0].y = 0.0f;
        v[0].z = 0.5f;
        v[1].x = (float)pc_display.pp.BackBufferWidth;
        v[1].y = 0.0f;
        v[1].z = 0.5f;
        v[2].x = (float)pc_display.pp.BackBufferWidth;
        v[2].y = (float)pc_display.pp.BackBufferHeight;
        v[2].z = 0.5f;
        v[3].x = 0.0f;
        v[3].y = (float)pc_display.pp.BackBufferHeight;
        v[3].z = 0.5f;
        v[3].diffuse = 0x4b000000;
        v[2].diffuse = 0x4b000000;
        v[1].diffuse = 0x4b000000;
        v[0].diffuse = 0x4b000000;
        v[3].rhw = 1.0f;
        v[2].rhw = 1.0f;
        v[1].rhw = 1.0f;
        v[0].rhw = 1.0f;
        pc_stencil_quad_vb->Unlock();
    }
}

/* Makes the volumes' vertex buffer and index buffer (4 vertices a quad, 0x1000 quads: the
 * indices of two triangles each), after releasing the old ones (name ours). */
// FUNCTION: BIONICLE 0x558d20
extern "C" void PCStencilBuffersCreate(void) {
    unsigned short *indices;
    int base;
    int n;

    if (pc_stencil_vb != NULL) {
        pc_stencil_vb->Release();
        pc_stencil_vb = NULL;
    }
    if (pc_stencil_ib != NULL) {
        ((IDirect3DVertexBuffer9 *)pc_stencil_ib)->Release();
        pc_stencil_ib = NULL;
    }
    d3dRelease((IUnknown **)&pc_stencil_vb);
    d3dCreateVertexBuffer(0x40000, 0x208, 0, 0, (void **)&pc_stencil_vb);
    PCStencilQuadCreate();
    d3dCreateIndexBuffer(0xc000, 0, 0x65, 1, &pc_stencil_ib, NULL);
    if (((IDirect3DVertexBuffer9 *)pc_stencil_ib)->Lock(0, 0, (void **)&indices, 0) >= 0) {
        base = 0;
        for (n = 0x1000; n > 0; n--) {
            *indices++ = base;
            *indices++ = base + 1;
            *indices++ = base + 2;
            *indices++ = base;
            *indices++ = base + 2;
            *indices++ = base + 3;
            base += 4;
        }
        ((IDirect3DVertexBuffer9 *)pc_stencil_ib)->Unlock();
    }
}

/* A PC renderer init step: the screen quad and the volume buffers (name ours). */
// FUNCTION: BIONICLE 0x558e30
extern "C" void NuRndrInitUnknown558e30(void) {
    PCStencilQuadCreate();
    PCStencilBuffersCreate();
}

/* The environment map's rotation about the vertical from the camera's heading: the matrix
 * (initialised with the y and z axes swapped), the transposed environment matrix, the last
 * heading, the turns counted so far (half a turn each time the heading wraps) and a flag
 * (bit 0: the last heading is valid); names ours. */
extern "C" {
// GLOBAL: BIONICLE 0x616f60
NUMTX nurndr_envrot = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

// GLOBAL: BIONICLE 0x34b69b0
NUMTX nurndr_envrot_t;

// GLOBAL: BIONICLE 0x34b69f0
float nurndr_envrot_turns;

// GLOBAL: BIONICLE 0x34b69f4
float nurndr_envrot_last;

// GLOBAL: BIONICLE 0x34b69f8
unsigned int nurndr_envrot_flags;

extern NUMTX nurndr_unk_36071e0;
}

/* PC end-of-scene pass NuMtlRender calls: updates the environment rotation. */
// FUNCTION: BIONICLE 0x558e60
extern "C" void NuRndrUpdateEnvRotation(void) {
    NUMTX *vm;
    float angle;
    float last;
    float t;
    float s;
    float c;

    vm = NuCameraGetViewMtx();
    angle = atan2(vm->_02, vm->_22) * 0.5f;
    if (!(nurndr_envrot_flags & 1)) {
        nurndr_envrot_flags |= 1;
        last = angle;
    } else {
        last = nurndr_envrot_last;
    }
    if (last > 1.2566371f && angle < -1.2566371f) {
        nurndr_envrot_turns += 3.1415927f;
    }
    if (last < -1.2566371f && angle > 1.2566371f) {
        nurndr_envrot_turns -= 3.1415927f;
    }
    nurndr_envrot_last = angle;
    t = nurndr_envrot_turns + angle;
    s = sin(t);
    c = cos(t);
    nurndr_envrot._00 = c;
    nurndr_envrot._01 = -s;
    nurndr_envrot._20 = s;
    nurndr_envrot._21 = c;
    NuMtxTranspose(&nurndr_envrot_t, &nurndr_unk_36071e0);
}

/* Draws the collected quads, a chunk of up to 0x1000 at a time (uploading each into the
 * vertex buffer unless it was uploaded already). */
// FUNCTION: BIONICLE 0x5587e0
extern "C" void PCStencilDrawVolumes(void) {
    int quads;
    int chunk;
    int start;
    int multi;
    int size;
    int nverts;
    void *data;

    quads = pc_stencil_vertex_count / 4;
    multi = quads > 0x1000;
    start = 0;
    for (; quads > 0; quads -= chunk, start += chunk) {
        chunk = quads;
        if (chunk >= 0x1000) {
            chunk = 0x1000;
        }
        if (multi != 0 || pc_stencil_uploaded == 0) {
            nverts = chunk * 4;
            data = NULL;
            if (pc_stencil_vb != NULL && nverts != 0) {
                size = nverts * 16;
                d3dVBLock(0, size, &data, 0x2000, pc_stencil_vb);
                if (data != NULL) {
                    memcpy(data, (char *)pc_stencil_vertices + start * 64, size);
                    d3dVBUnlock(pc_stencil_vb);
                }
            }
            if (multi == 0) {
                pc_stencil_uploaded = 1;
            }
        }
        if (pc_stencil_vb != NULL && pc_stencil_ib != NULL) {
            d3dSetStreamSource(0, pc_stencil_vb, 0, 0x10);
            d3dSetIndices(pc_stencil_ib);
            d3dDrawIndexedPrimitive(4, 0, 0, chunk * 6, 0, chunk * 6 / 3);
        }
    }
}

/* Draws the screen quad with the stencil test, to darken the shadowed parts. */
// FUNCTION: BIONICLE 0x558a80
extern "C" void PCStencilDrawQuad(void) {
    d3dSetVertexShader(NULL);
    d3dSetPixelShader(NULL);
    d3dSetRenderState(0x1b, 1);
    d3dSetRenderState(0xe, 0);
    d3dSetRenderState(0x89, 0);
    d3dSetRenderState(0x1d, 0);
    d3dSetTexture(0, NULL);
    d3dSetTextureStageState(0, 1, 2);
    d3dSetTextureStageState(0, 2, 0);
    d3dSetTextureStageState(0, 4, 2);
    d3dSetTextureStageState(0, 5, 0);
    d3dSetTextureStageState(1, 1, 1);
    d3dSetTextureStageState(1, 4, 1);
    d3dSetRenderState(0x38, pc_stencil_func);
    d3dSetRenderState(0x37, pc_stencil_pass);
    d3dSetRenderState(0x39, pc_stencil_ref);
    d3dSetRenderState(7, 0);
    d3dSetRenderState(0x16, 1);
    d3dSetRenderState(0xab, 1);
    d3dSetRenderState(0x13, 5);
    d3dSetRenderState(0x14, 6);
    PCSetVertexDeclaration(0x13);
    d3dSetStreamSource(0, pc_stencil_quad_vb, 0, 0x1c);
    d3dDrawPrimitive(6, 0, 2);
}

/* Draws the volumes into the stencil buffer in two passes: one counting up where a front
 * face is behind the scene's depth, one counting down for the back faces. */
// FUNCTION: BIONICLE 0x558b90
extern "C" void PCStencilVolumePasses(void) {
    PCSetVertexDeclaration(0x15);
    d3dSetRenderState(0xe, 0);
    d3dSetRenderState(0x1b, 1);
    d3dSetRenderState(0x13, 1);
    d3dSetRenderState(0x14, 2);
    d3dSetRenderState(7, 1);
    d3dSetRenderState(0x36, 1);
    d3dSetRenderState(0x34, 1);
    d3dSetRenderState(0x38, 8);
    d3dSetRenderState(0x37, 4);
    d3dSetRenderState(0x39, 1);
    d3dSetRenderState(0x16, 3);
    pc_stencil_uploaded = 0;
    PCStencilDrawVolumes();
    d3dSetRenderState(0x16, 2);
    d3dSetRenderState(0x37, 5);
    PCStencilDrawVolumes();
}
