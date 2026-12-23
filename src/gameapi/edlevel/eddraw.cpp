#include "edlevel/edcontrol.h"

extern "C" {
#include "nurndr.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nufloat.h"
#include "nuvu0.h"
#include "folded.h"
}

/* Debug drawing for the level editor (PS2: edlevel/eddraw.cpp): lines, crosses, circles and
 * spheres in world space. The PS2's EdDrawArrow/EdDrawCube are not here yet. */

// FUNCTION: BIONICLE 0x502970
__inline void EdDrawLine(VuVec &P0, VuVec &P1, int Colour) {
    NuRndr3dLine(P0.x, P0.y, P0.z, P1.x, P1.y, P1.z, Colour);
}

// FUNCTION: BIONICLE 0x5029a0
void EdDrawCross(VuVec &pos, float radius, int colour) {
    VuVec p0, p1;

    p0.x = pos.x - radius;
    p0.y = p1.y = pos.y;
    p0.z = p1.z = pos.z;
    p1.x = radius + pos.x;
    EdDrawLine(p0, p1, colour);
    p0.x = p1.x = pos.x;
    p0.y = pos.y - radius;
    p1.y = radius + pos.y;
    EdDrawLine(p0, p1, colour);
    p0.y = p1.y = pos.y;
    p0.z = pos.z - radius;
    p1.z = radius + pos.z;
    EdDrawLine(p0, p1, colour);
}

// FUNCTION: BIONICLE 0x502a50
void EdDrawCircle(VuVec &Pos, float Radius, int Colour) {
    int i;
    VuVec p0, p1, p2, v;

    v.x = 0.0f;
    v.y = 0.0f;
    v.z = Radius;
    p2 = v.AddFwd(Pos);
    for (i = 0x2000; i <= 0x10000; i += 0x2000) {
        p0 = p2;
        NuVecRotateY((NUVEC *)&p2, (NUVEC *)&v, i);
        p2 = p2.AddFwd(Pos);
        p1 = p2;
        NuRndr3dLine(p0.x, p0.y, p0.z, p1.x, p1.y, p1.z, Colour);
    }
}

/* A box (and a forward marker) about the matrix: half-size Radius, eight corners and the
 * point ahead of the +Z face, transformed and joined with lines. */
// FUNCTION: BIONICLE 0x502b60
void EdDrawCube(VuMtx &Mtx, float Radius, int Colour) {
    VuVec Points[9];
    int i;

    Points[0] = VuVec(Radius, Radius, -Radius, 0.0f);
    Points[1] = VuVec(Radius, Radius, Radius, 0.0f);
    Points[2] = VuVec(-Radius, Radius, Radius, 0.0f);
    Points[3] = VuVec(-Radius, Radius, -Radius, 0.0f);
    Points[4] = VuVec(Radius, -Radius, -Radius, 0.0f);
    Points[5] = VuVec(Radius, -Radius, Radius, 0.0f);
    Points[6] = VuVec(-Radius, -Radius, Radius, 0.0f);
    Points[7] = VuVec(-Radius, -Radius, -Radius, 0.0f);
    Points[8] = VuVec(0.0f, 0.0f, Radius, 0.0f);
    for (i = 0; i < 9; i++) {
        NuVecMtxTransform((NUVEC *)&Points[i], (NUVEC *)&Points[i], (NUMTX *)&Mtx);
    }
    NuRndr3dLine(Points[0].x, Points[0].y, Points[0].z, Points[1].x, Points[1].y, Points[1].z, Colour);
    NuRndr3dLine(Points[1].x, Points[1].y, Points[1].z, Points[2].x, Points[2].y, Points[2].z, Colour);
    NuRndr3dLine(Points[2].x, Points[2].y, Points[2].z, Points[3].x, Points[3].y, Points[3].z, Colour);
    NuRndr3dLine(Points[3].x, Points[3].y, Points[3].z, Points[0].x, Points[0].y, Points[0].z, Colour);
    NuRndr3dLine(Points[0].x, Points[0].y, Points[0].z, Points[2].x, Points[2].y, Points[2].z, Colour);
    NuRndr3dLine(Points[1].x, Points[1].y, Points[1].z, Points[3].x, Points[3].y, Points[3].z, Colour);
    NuRndr3dLine(Points[4].x, Points[4].y, Points[4].z, Points[5].x, Points[5].y, Points[5].z, Colour);
    NuRndr3dLine(Points[5].x, Points[5].y, Points[5].z, Points[6].x, Points[6].y, Points[6].z, Colour);
    NuRndr3dLine(Points[6].x, Points[6].y, Points[6].z, Points[7].x, Points[7].y, Points[7].z, Colour);
    NuRndr3dLine(Points[7].x, Points[7].y, Points[7].z, Points[4].x, Points[4].y, Points[4].z, Colour);
    NuRndr3dLine(Points[0].x, Points[0].y, Points[0].z, Points[4].x, Points[4].y, Points[4].z, Colour);
    NuRndr3dLine(Points[1].x, Points[1].y, Points[1].z, Points[5].x, Points[5].y, Points[5].z, Colour);
    NuRndr3dLine(Points[2].x, Points[2].y, Points[2].z, Points[6].x, Points[6].y, Points[6].z, Colour);
    NuRndr3dLine(Points[3].x, Points[3].y, Points[3].z, Points[7].x, Points[7].y, Points[7].z, Colour);
    NuRndr3dLine(Points[5].x, Points[5].y, Points[5].z, Points[8].x, Points[8].y, Points[8].z, Colour);
    NuRndr3dLine(Points[6].x, Points[6].y, Points[6].z, Points[8].x, Points[8].y, Points[8].z, Colour);
}

// FUNCTION: BIONICLE 0x502f40
void EdDrawSphere(VuVec &pos, float radius, float f, int colour) {
    VuVec P0;
    typedef void (*linefn)(float, float, float, float, float, float, int);
    int a;
    int b;
    int k;
    float r0;
    int sa;
    float r1;
    float y0;
    float y1;
    float CosXRot;
    float SinXRot;
    VuVec P1;

    a = 0;
    for (sa = 0x7000; sa > -0x1000; sa -= 0x1000) {
        if (sa > 0x3000) {
            r0 = radius * NuTrigTable[(a >> 1) & 0x7fff];
        } else {
            r0 = radius * NuTrigTable[(sa + 0x1000 >> 1) & 0x7fff];
        }
        if (sa > 0x4000) {
            b = a + 0x1000;
        } else {
            b = sa;
        }
        r1 = radius * NuTrigTable[(b >> 1) & 0x7fff];
        y0 = NuFsqrt(radius * radius - r0 * r0) * f;
        y1 = NuFsqrt(radius * radius - r1 * r1) * f;
        if (sa < 0x3000) {
            y0 = -y0;
        }
        if (sa < 0x4000) {
            y1 = -y1;
        }
        y0 += pos.y;
        float py = pos.y;
        for (k = 0; k < 0x10000; k += 0x2000) {
            CosXRot = NuTrigTable[(k + 0x4000 >> 1) & 0x7fff];
            SinXRot = NuTrigTable[(k >> 1) & 0x7fff];
            P0.z = SinXRot * r0 + pos.z;
            P0.x = CosXRot * r0 + pos.x;
            P1.z = SinXRot * r1 + pos.z;
            P1.x = CosXRot * r1 + pos.x;
            ((linefn)NuEmptyFolded)(P0.x, y0, P0.z, P1.x, y1 + py, P1.z, colour);
            if (sa != 0x7000) {
                CosXRot = NuTrigTable[(k + 0x6000 >> 1) & 0x7fff];
                SinXRot = NuTrigTable[(k + 0x2000 >> 1) & 0x7fff];
                P1.z = SinXRot * r0 + pos.z;
                P1.x = CosXRot * r0 + pos.x;
                ((linefn)NuEmptyFolded)(P0.x, y0, P0.z, P1.x, y0, P1.z, colour);
            }
        }
        a += 0x1000;
    }
}

#ifndef _MSC_VER
/* Linux: cl emits an inline function out of line wherever it doesn't inline a call, and other
 * files call that copy (the declarations they see aren't inline); clang keeps a copy only when
 * asked. These are the ones other files call (docs/linux.md 1.11). */
static void (*const bh_keep_EdDrawLine)(VuVec &, VuVec &, int) __attribute__((used)) = &EdDrawLine;
#endif
