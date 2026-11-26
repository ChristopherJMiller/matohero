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
    p0.y = pos.y;
    p0.z = pos.z;
    p1.x = radius + pos.x;
    p1.y = pos.y;
    p1.z = pos.z;
    EdDrawLine(p0, p1, colour);
    p0.x = pos.x;
    p0.y = pos.y - radius;
    p0.z = pos.z;
    p1.x = pos.x;
    p1.y = radius + pos.y;
    p1.z = pos.z;
    EdDrawLine(p0, p1, colour);
    p0.x = pos.x;
    p0.y = pos.y;
    p0.z = pos.z - radius;
    p1.x = pos.x;
    p1.y = pos.y;
    p1.z = radius + pos.z;
    EdDrawLine(p0, p1, colour);
}

// FUNCTION: BIONICLE 0x502a50
void EdDrawCircle(VuVec &Pos, float Radius, int Colour) {
    VuVec p0, p1, p2, v;
    int i;

    v.x = 0.0f;
    v.y = 0.0f;
    v.z = Radius;
    p2.x = Pos.x + 0.0f;
    p2.y = Pos.y + 0.0f;
    p2.z = Radius + Pos.z;
    for (i = 0x2000; i <= 0x10000; i += 0x2000) {
        p0 = p2;
        NuVecRotateY((NUVEC *)&p2, (NUVEC *)&v, i);
        p2.x = p2.x + Pos.x;
        p2.y = p2.y + Pos.y;
        p2.z = p2.z + Pos.z;
        p1 = p2;
        NuRndr3dLine(p0.x, p0.y, p0.z, p1.x, p1.y, p1.z, Colour);
    }
}

// FUNCTION: BIONICLE 0x502f40
void EdDrawSphere(VuVec &pos, float radius, float f, int colour) {
    typedef void (*linefn)(float, float, float, float, float, float, int);
    int a;
    int b;
    int k;
    int sa;
    float r0;
    float r1;
    float y0;
    float y1;
    float x0;
    float z0;

    a = 0;
    for (sa = 0x7000; sa > -0x1000; sa -= 0x1000) {
        if (sa <= 0x3000) {
            r0 = radius * NuTrigTable[(sa + 0x1000 >> 1) & 0x7fff];
        } else {
            r0 = radius * NuTrigTable[(a >> 1) & 0x7fff];
        }
        b = sa;
        if (sa > 0x4000) {
            b = a + 0x1000;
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
        y0 = y0 + pos.y;
        for (k = 0x6000; k - 0x6000 < 0x10000; k += 0x2000) {
            z0 = NuTrigTable[(k - 0x6000 >> 1) & 0x7fff] * r0 + pos.z;
            x0 = NuTrigTable[(k - 0x2000 >> 1) & 0x7fff] * r0 + pos.x;
            ((linefn)NuEmptyFolded)(x0, y0, z0, NuTrigTable[(k - 0x2000 >> 1) & 0x7fff] * r1 + pos.x, y1 + pos.y,
                                    NuTrigTable[(k - 0x6000 >> 1) & 0x7fff] * r1 + pos.z, colour);
            if (sa != 0x7000) {
                ((linefn)NuEmptyFolded)(x0, y0, z0, NuTrigTable[(k >> 1) & 0x7fff] * r0 + pos.x, y0,
                                        NuTrigTable[(k - 0x4000 >> 1) & 0x7fff] * r0 + pos.z, colour);
            }
        }
        a += 0x1000;
    }
}
