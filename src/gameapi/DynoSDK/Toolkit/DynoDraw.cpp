extern "C" {
#include "nurndr.h"
#include "nutrig.h"
#include "nufloat.h"
}
#include "Toolkit/DynoDraw.h"

/* Debug drawing for the physics (PS2: gameapi/DynoSDK/Toolkit/DynoDraw.cpp). */

// FUNCTION: BIONICLE 0x5ae540
void RenderLine(VuVec &A, VuVec &B, int Colour) {
    NUVTX_TC1 Vtx[2];
    Vtx[0].pnt = *(NUVEC *)&A;
    Vtx[1].pnt = *(NUVEC *)&B;
    Vtx[0].diffuse = Colour;
    Vtx[1].diffuse = Colour;
    NuRndrLine3d(Vtx, 0, 0);
}

// FUNCTION: BIONICLE 0x5ae590
void RenderTri(VuVec &A, VuVec &B, VuVec &C, int Colour) {
    NuRndrTriLines3d((NUVEC *)&A, (NUVEC *)&B, (NUVEC *)&C, Colour);
}

// FUNCTION: BIONICLE 0x5ae5a0
void RenderPoint(VuVec &P, float Size, int Colour) {
    VuVec Rad(Size, Size, Size);
    VuVec Min = P - Rad;
    VuVec Max = P + Rad;
    NuRndrWireBox((NUVEC *)&Min, (NUVEC *)&Max, 0, Colour);
}

// FUNCTION: BIONICLE 0x5ae640
void RenderBox(VuVec &Min, VuVec &Max, int Colour) {
    NuRndrWireBox((NUVEC *)&Min, (NUVEC *)&Max, 0, Colour);
}

// FUNCTION: BIONICLE 0x5ae660
void RenderBox(VuMtx &T, VuVec &Extents, int Colour) {
    VuVec Min = Extents * -1.0f;
    VuVec Max;
    Max = Extents;
    NuRndrWireBox((NUVEC *)&Min, (NUVEC *)&Max, (NUMTX *)&T, Colour);
}

// FUNCTION: BIONICLE 0x5ae6f0
void RenderSphere(VuMtx &T, float Radius, int Colour) {
    if (&T) {
        NUMTX M = *(NUMTX *)&T;
        M._00 = M._00 * Radius;
        M._01 = M._01 * Radius;
        M._02 = M._02 * Radius;
        M._03 = 0.0f;
        M._10 = M._10 * Radius;
        M._11 = M._11 * Radius;
        M._12 = M._12 * Radius;
        M._13 = 0.0f;
        M._20 = M._20 * Radius;
        M._21 = M._21 * Radius;
        M._22 = M._22 * Radius;
        M._23 = 0.0f;
        M._33 = 1.0f;
        NuRndrSphereMtx(&M, Colour, 12, 0);
    }
}

#define LUT(a) NuTrigTable[((a) >> 1) & 0x7fff]

/* A line from (x0, y0, z0) to (x1, y1, z1). */
static __inline void Line(float x0, float y0, float z0, float x1, float y1, float z1, int Colour, VuMtx *Mtx) {
    NUVTX_TC1 Vtx[2];
    Vtx[0].pnt.x = x0;
    Vtx[0].pnt.y = y0;
    Vtx[0].pnt.z = z0;
    Vtx[0].diffuse = Colour;
    Vtx[1].pnt.x = x1;
    Vtx[1].pnt.y = y1;
    Vtx[1].pnt.z = z1;
    Vtx[1].diffuse = Colour;
    NuRndrLine3d(Vtx, 0, (NUMTX *)Mtx);
}

/* RenderLine, inlined into the ellipse and capsule loops. */
static __forceinline void RenderLineInl(VuVec &A, VuVec &B, int Colour) {
    NUVTX_TC1 Vtx[2];
    Vtx[0].pnt = *(NUVEC *)&A;
    Vtx[1].pnt = *(NUVEC *)&B;
    Vtx[0].diffuse = Colour;
    Vtx[1].diffuse = Colour;
    NuRndrLine3d(Vtx, 0, 0);
}

// FUNCTION: BIONICLE 0x5ae7c0
void RenderEllipse(VuVec &Pos, float Radius, float YScale, int Colour) {
    int Fold = 0;
    int Lat;
    Lat = 0x7000;
    do {
        float s0;
        int Next;
        s0 = Lat > 0x3000 ? Radius * LUT(Fold) : Radius * LUT(Lat + 0x1000);
        if (Lat > 0x4000) {
            Next = Fold + 0x1000;
        } else {
            Next = Lat;
        }
        float s1 = Radius * LUT(Next);
        float h0 = (float)(NuFsqrt(Radius * Radius - s0 * s0) * YScale);
        float h1 = (float)(NuFsqrt(Radius * Radius - s1 * s1) * YScale);
        if (Lat < 0x3000) {
            h0 = -h0;
        }
        if (Lat < 0x4000) {
            h1 = -h1;
        }
        float y0 = h0 + Pos.y;
        float y1 = h1 + Pos.y;
        int Ang = 0x4000;
        int Last;
        do {
            VuVec Pb;
            VuVec Qb;
            VuVec Pa;
            VuVec Qa;
            unsigned int Sin = ((unsigned int)Ang >> 1) & 0x7fff;
            float cs = NuTrigTable[Sin];
            float sn = NuTrigTable[((Ang - 0x4000) >> 1) & 0x7fff];
            Pa.x = Pos.x + s0 * cs;
            Pa.y = y0;
            Pb.x = s1 * cs + Pos.x;
            Pa.z = s0 * sn + Pos.z;
            Pb.y = y1;
            Pb.z = s1 * sn + Pos.z;
            RenderLineInl(Pa, Pb, Colour);
            Qa.x = Pos.x + s1 * cs;
            Qa.y = y1;
            Qa.z = s1 * sn + Pos.z;
            Qb.x = s1 * NuTrigTable[((Ang + 0x1000) >> 1) & 0x7fff] + Pos.x;
            Qb.y = y1;
            Qb.z = s1 * NuTrigTable[((Ang - 0x3000) >> 1) & 0x7fff] + Pos.z;
            RenderLineInl(Qa, Qb, Colour);
            Last = Ang - 0x3000;
            Ang += 0x1000;
        } while (Last < 0x10000);
        Fold = Fold + 0x1000;
        Lat -= 0x1000;
    } while (Lat > -0x1000);
}

// FUNCTION: BIONICLE 0x5aea90
void RenderCapsule(VuMtx &T, float HalfLength, float Radius, int Colour) {
    for (int Lat = 0; 8 > Lat; Lat++) {
        float s0;
        if (!(Lat < 4)) {
            s0 = LUT((8 - Lat) * 0x1000);
        } else {
            s0 = LUT(Lat << 12);
        }
        s0 = Radius * s0;
        float s1;
        if (Lat < 3) {
            s1 = LUT((Lat + 1) * 0x1000);
        } else {
            s1 = LUT((7 - Lat) * 0x1000);
        }
        s1 = Radius * s1;
        float h0 = (float)NuFsqrt(Radius * Radius - s0 * s0);
        float h1 = (float)NuFsqrt(Radius * Radius - s1 * s1);
        if (Lat > 4) {
            h0 = -h0;
        }
        if (Lat > 3) {
            h1 = -h1;
        }
        int Ang = 0x4000;
        int Last;
        do {
            float y1;
            unsigned int Sin = ((unsigned int)Ang >> 1) & 0x7fff;
            float x = s0 * NuTrigTable[Sin];
            float sn = NuTrigTable[((Ang - 0x4000) >> 1) & 0x7fff];
            float z = s0 * NuTrigTable[((Ang - 0x4000) >> 1) & 0x7fff];
            float cs = NuTrigTable[Sin];
            float sn2 = NuTrigTable[((Ang - 0x2000) >> 1) & 0x7fff];
            float cs2 = NuTrigTable[((Ang + 0x2000) >> 1) & 0x7fff];
            float y0;
            if (Lat < 4) {
                y0 = h0 + HalfLength;
                y1 = h1 + HalfLength;
            } else {
                y0 = h0 - HalfLength;
                y1 = h1 - HalfLength;
            }
            if (Lat == 4) {
                float yy = HalfLength + HalfLength + y0;
                Line(x, y0, z, x + 0.0f, yy, z + 0.0f, Colour, &T);
                Line(x + 0.0f, yy, z + 0.0f, s0 * cs2 + 0.0f, HalfLength + HalfLength + y0, s0 * sn2 + 0.0f, Colour, &T);
            }
            Line(x, y0, z, s1 * cs, y1, s1 * sn, Colour, &T);
            Line(x, y0, z, s0 * cs2, y0, s0 * sn2, Colour, &T);
            Last = Ang - 0x2000;
            Ang += 0x2000;
        } while (Last < 0x10000);
    }
}
