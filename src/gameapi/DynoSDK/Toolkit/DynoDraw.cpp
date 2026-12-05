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

/* RenderLine with a transform (PS2 0x298c50), inlined into RenderCapsule. */
static __forceinline void RenderLineMtx(VuVec &A, VuVec &B, int Colour, VuMtx *Mtx) {
    NUVTX_TC1 Vtx[2];
    Vtx[0].pnt = *(NUVEC *)&A;
    Vtx[1].pnt = *(NUVEC *)&B;
    Vtx[0].diffuse = Colour;
    Vtx[1].diffuse = Colour;
    NuRndrLine3d(Vtx, 0, (NUMTX *)Mtx);
}

// FUNCTION: BIONICLE 0x5aea90
void RenderCapsule(VuMtx &T, float HalfLength, float Radius, int Colour) {
    int Lat = 0;
    do {
        float s0;
        if (!(Lat < 4)) {
            s0 = Radius * LUT((8 - Lat) * 0x1000);
        } else {
            s0 = Radius * LUT(Lat << 12);
        }
        float s1;
        if (Lat < 3) {
            s1 = Radius * LUT((Lat + 1) * 0x1000);
        } else {
            s1 = Radius * LUT((7 - Lat) * 0x1000);
        }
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
            VuVec Pa;
            VuVec Pb;
            VuVec Qa;
            VuVec Ra;
            int Next = Ang + 0x2000;
            Pa.x = s0 * LUT(Ang);
            Pa.z = s0 * LUT(Ang - 0x4000);
            Pb.x = s1 * LUT(Ang);
            Pb.z = s1 * LUT(Ang - 0x4000);
            Ra.x = s0 * LUT(Ang);
            Ra.z = s0 * LUT(Ang - 0x4000);
            Qa.x = s0 * LUT(Next);
            Qa.z = s0 * LUT(Ang - 0x2000);
            float y;
            if (Lat < 4) {
                y = h0 + HalfLength;
                Pa.y = y;
                Pb.y = h1 + HalfLength;
            } else {
                y = h0 - HalfLength;
                Pa.y = y;
                Pb.y = h1 - HalfLength;
            }
            Ra.y = y;
            Qa.y = y;
            if (Lat == 4) {
                VuVec Height;
                Height.x = 0.0f;
                Height.y = HalfLength + HalfLength;
                Height.z = 0.0f;
                VuVec Sa = Height + Ra;
                RenderLineMtx(Ra, Sa, Colour, &T);
                VuVec Height2;
                Height2.x = 0.0f;
                Height2.y = HalfLength + HalfLength;
                Height2.z = 0.0f;
                VuVec Sb = Height2 + Qa;
                RenderLineMtx(Sa, Sb, Colour, &T);
            }
            RenderLineMtx(Pa, Pb, Colour, &T);
            RenderLineMtx(Ra, Qa, Colour, &T);
            Last = Next - 0x4000;
            Ang = Next;
        } while (Last < 0x10000);
        Lat++;
    } while (Lat < 8);
}
