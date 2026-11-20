#include <float.h>
#include <math.h>
#include <string.h>
#include <new>
extern "C" {
#include "numtx.h"
#include "nuvec.h"
}
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/BoxGeom.h"

/* gameapi/DynoSDK/Contact/ContactBoxBox.cpp: box against box by the separating axis test;
 * the face of least penetration is the reference, the other box's most opposed face is
 * clipped to it. */

/* The 15 separating axes of two boxes (Gottschalk's OBB test). MinAxis is the face axis of
 * least penetration: 0-2 are A's, 3-5 are B's. Returns whether the boxes overlap. */
// FUNCTION: BIONICLE 0x5a63f0
bool IntersectBoxBox(BoxGeom &A, BoxGeom &B, int &MinAxis) {
    VuVec T;
    VuMtx R;
    VuMtx AbsR;
    float Depths[15];
    VuVec V;
    float *r = &R.m[0][0];
    float *a = &AbsR.m[0][0];

    T.x = B.Transform->m[3][0] - A.Transform->m[3][0];
    T.y = B.Transform->m[3][1] - A.Transform->m[3][1];
    T.z = B.Transform->m[3][2] - A.Transform->m[3][2];
    V = T;
    NuVecInvMtxRotate((NUVEC *)&T, (NUVEC *)&V, (NUMTX *)A.Transform);
    float fMagSqr = V.x * V.x + V.y * V.y + V.z * V.z;
    if (fMagSqr >= 0.0f && fMagSqr != 0.0f) {
        for (int i = 0; i < 3; i++) {
            NuVecInvMtxRotate((NUVEC *)&r[i * 4], (NUVEC *)&A.Transform->m[i][0], (NUMTX *)B.Transform);
            a[i * 4] = fabsf(r[i * 4]) + 0.1f;
            a[i * 4 + 1] = fabsf(r[i * 4 + 1]) + 0.1f;
            a[i * 4 + 2] = fabsf(r[i * 4 + 2]) + 0.1f;
            float *Ext = &A.Extents.x;
            Depths[i] = (a[i * 4] * B.Extents.x + a[i * 4 + 1] * B.Extents.y + a[i * 4 + 2] * B.Extents.z + Ext[i]) - fabsf((&T.x)[i]);
            if (Depths[i] < 0.0f) {
                return false;
            }
        }
        for (int i = 0; i < 3; i++) {
            float t = fabsf(T.z * r[8 + i] + T.y * r[4 + i] + T.x * r[i]);
            Depths[3 + i] = (a[8 + i] * A.Extents.z + a[i] * A.Extents.x + a[4 + i] * A.Extents.y + (&B.Extents.x)[i]) - t;
            if (Depths[3 + i] < 0.0f) {
                return false;
            }
        }
        float f;
        f = (a[4] * A.Extents.z + a[8] * A.Extents.y + a[2] * B.Extents.y + a[1] * B.Extents.z) - fabsf(r[4] * T.z - r[8] * T.y);
        if (f < 0.0f) return false;
        f = (a[5] * A.Extents.z + a[9] * A.Extents.y + a[2] * B.Extents.x + a[0] * B.Extents.z) - fabsf(r[5] * T.z - r[9] * T.y);
        if (f < 0.0f) return false;
        f = (a[0] * B.Extents.y + a[1] * B.Extents.x + a[6] * A.Extents.z + a[10] * A.Extents.y) - fabsf(r[6] * T.z - r[10] * T.y);
        if (f < 0.0f) return false;
        f = (a[0] * A.Extents.z + a[8] * A.Extents.x + a[6] * B.Extents.y + a[5] * B.Extents.z) - fabsf(r[8] * T.x - r[0] * T.z);
        if (f < 0.0f) return false;
        f = (a[1] * A.Extents.z + a[9] * A.Extents.x + a[6] * B.Extents.x + a[4] * B.Extents.z) - fabsf(r[9] * T.x - r[1] * T.z);
        if (f < 0.0f) return false;
        f = (a[4] * B.Extents.y + a[5] * B.Extents.x + a[2] * A.Extents.z + a[10] * A.Extents.x) - fabsf(r[10] * T.x - r[2] * T.z);
        if (f < 0.0f) return false;
        f = (a[4] * A.Extents.x + a[0] * A.Extents.y + a[10] * B.Extents.y + a[9] * B.Extents.z) - fabsf(r[0] * T.y - r[4] * T.x);
        if (f < 0.0f) return false;
        f = (a[1] * A.Extents.y + a[5] * A.Extents.x + a[10] * B.Extents.x + a[8] * B.Extents.z) - fabsf(r[1] * T.y - r[5] * T.x);
        if (f < 0.0f) return false;
        f = (a[8] * B.Extents.y + a[9] * B.Extents.x + a[2] * A.Extents.y + a[6] * A.Extents.x) - fabsf(r[2] * T.y - r[6] * T.x);
        if (f < 0.0f) return false;

        float MinDepth = FLT_MAX;
        int Axis = 0;
        if (Depths[0] < MinDepth) {
            MinDepth = Depths[0];
        }
        if (Depths[1] < MinDepth) {
            MinDepth = Depths[1];
            Axis = 1;
        }
        if (Depths[2] < MinDepth) {
            MinDepth = Depths[2];
            Axis = 2;
        }
        if (Depths[3] < MinDepth) {
            MinDepth = Depths[3];
            Axis = 3;
        }
        if (Depths[4] < MinDepth) {
            MinDepth = Depths[4];
            Axis = 4;
        }
        if (Depths[5] < MinDepth) {
            Axis = 5;
        }
        MinAxis = Axis;
        return true;
    }
    return false;
}

/* Quad (four corners in the box's space) clipped to the box face's slab along the other
 * two axes; returns the number of corners left, in Result. */
// FUNCTION: BIONICLE 0x5a6a70
int ClipQuadToBoxFace(BoxGeom &Box, char BoxFace, VuVec *Quad, VuVec *Result) {
    VuVec Buffer[16];
    int InSetSize = 4;
    VuVec *InSet = Quad;
    int OutSetSize = 0;
    VuVec *OutSet = Result;
    char AxisUV[2];

    AxisUV[0] = (BoxFace + 1) % 3;
    AxisUV[1] = (BoxFace + 2) % 3;
    for (int n = 0; n < 2; n++) {
        int A = AxisUV[n];
        float E = (&Box.Extents.x)[A];
        for (float sign = 1.0f; sign >= -1.0f; sign -= 2.0f) {
            OutSetSize = 0;
            VuVec *Out = OutSet;
            for (int i = 0; i < InSetSize;) {
                VuVec &P = InSet[i];
                i++;
                VuVec &Q = (i != InSetSize) ? InSet[i] : InSet[0];
                bool Inside = sign * (&P.x)[A] < E;
                if (Inside) {
                    OutSetSize++;
                    *Out = P;
                    Out++;
                }
                if ((sign * (&Q.x)[A] < E) != Inside) {
                    OutSetSize++;
                    float lamda = (sign * E - (&P.x)[A]) / ((&Q.x)[A] - (&P.x)[A]);
                    VuVec Delta;
                    Delta.x = Q.x - P.x;
                    Delta.y = Q.y - P.y;
                    Delta.z = Q.z - P.z;
                    Out->x = Delta.x * lamda + P.x;
                    Out->y = Delta.y * lamda + P.y;
                    Out->z = Delta.z * lamda + P.z;
                    Out++;
                }
            }
            if (OutSet == Result) {
                OutSet = Buffer;
                InSet = Result;
            } else {
                InSet = Buffer;
                OutSet = Result;
            }
            InSetSize = OutSetSize;
        }
    }
    if (OutSet == Result) {
        memcpy(Result, Buffer, OutSetSize * sizeof(VuVec));
    }
    return OutSetSize;
}

// FUNCTION: BIONICLE 0x5a6d70
ContactPoint2 *GetManifoldBoxBox(Geom *Box0, Geom *Box1) {
    ContactPoint2 *Manifold = 0;
    int SepAxis;

    if (IntersectBoxBox(*(BoxGeom *)Box0, *(BoxGeom *)Box1, SepAxis) && SepAxis < 6) {
        int Face = SepAxis;
        BoxGeom *BoxB = (BoxGeom *)Box1;
        BoxGeom *BoxA = (BoxGeom *)Box0;
        if (2 < SepAxis) {
            Face = SepAxis - 3;
            BoxB = (BoxGeom *)Box0;
            BoxA = (BoxGeom *)Box1;
        }
        VuMtx *MA = BoxA->Transform;
        VuMtx *MB = BoxB->Transform;
        float *mb = &MB->m[0][0];
        VuVec NormalA = *(VuVec *)&MA->m[Face][0];
        float f0 = fabsf(NormalA.x * mb[0] + NormalA.z * mb[2] + NormalA.y * mb[1]);
        float MaxCosTheta = (-FLT_MAX < f0) ? f0 : -FLT_MAX;
        float f1 = fabsf(NormalA.x * mb[4] + NormalA.z * mb[6] + NormalA.y * mb[5]);
        float Max2 = MaxCosTheta;
        if (MaxCosTheta < f1) {
            Max2 = f1;
        }
        int FaceB = (MaxCosTheta < f1) ? 1 : 0;
        if (Max2 < fabsf(NormalA.x * mb[8] + NormalA.z * mb[10] + NormalA.y * mb[9])) {
            FaceB = 2;
        }
        VuVec NormalB;
        NormalB.x = mb[FaceB * 4];
        NormalB.y = mb[FaceB * 4 + 1];
        NormalB.z = mb[FaceB * 4 + 2];
        if ((mb[14] - MA->m[3][2]) * NormalA.z + (mb[13] - MA->m[3][1]) * NormalA.y + (mb[12] - MA->m[3][0]) * NormalA.x < 0.0f) {
            NormalA.x = -NormalA.x;
            NormalA.y = -NormalA.y;
            NormalA.z = -NormalA.z;
        }
        if (0.0f < NormalB.z * NormalA.z + NormalB.y * NormalA.y + NormalB.x * NormalA.x) {
            NormalB.x = -NormalB.x;
            NormalB.y = -NormalB.y;
            NormalB.z = -NormalB.z;
        }
        int U = (FaceB + 1) % 3;
        float ExtU = (&BoxB->Extents.x)[U];
        int Vi = (FaceB + 2) % 3;
        float ExtV = (&BoxB->Extents.x)[Vi];
        float *RowU = &mb[U * 4];
        float *RowV = &mb[Vi * 4];
        float Vx = ExtV * RowV[0];
        float Vy = ExtV * RowV[1];
        float Vz = ExtV * RowV[2];
        float Cx = (&BoxB->Extents.x)[FaceB] * NormalB.x + mb[12];
        float Cy = (&BoxB->Extents.x)[FaceB] * NormalB.y + mb[13];
        float Cz = (&BoxB->Extents.x)[FaceB] * NormalB.z + mb[14];
        float Ux = ExtU * RowU[0] + Cx;
        float Uy = ExtU * RowU[1] + Cy;
        float Uz = ExtU * RowU[2] + Cz;
        VuVec QuadB[4];
        QuadB[0].x = Vx + Ux;
        QuadB[0].y = Vy + Uy;
        QuadB[0].z = Vz + Uz;
        QuadB[1].x = Ux - Vx;
        QuadB[1].y = Uy - Vy;
        QuadB[1].z = Uz - Vz;
        Cx = Cx - ExtU * RowU[0];
        Cy = Cy - ExtU * RowU[1];
        Cz = Cz - ExtU * RowU[2];
        QuadB[2].x = Cx - Vx;
        QuadB[2].y = Cy - Vy;
        QuadB[2].z = Cz - Vz;
        QuadB[3].x = Vx + Cx;
        QuadB[3].y = Vy + Cy;
        QuadB[3].z = Vz + Cz;
        for (int i = 0; i < 4; i++) {
            QuadB[i].x = QuadB[i].x - MA->m[3][0];
            QuadB[i].y = QuadB[i].y - MA->m[3][1];
            QuadB[i].z = QuadB[i].z - MA->m[3][2];
            NuVecInvMtxRotate((NUVEC *)&QuadB[i], (NUVEC *)&QuadB[i], (NUMTX *)MA);
        }
        VuVec Buffer[16];
        int Axis = SepAxis % 3;
        int NumPoints = ClipQuadToBoxFace(*BoxA, (char)Axis, QuadB, Buffer);
        for (int i = 0; i < NumPoints; i++) {
            float Depth = (&BoxA->Extents.x)[Axis] - fabsf((&Buffer[i].x)[Axis]);
            if (0.0f <= Depth) {
                float *m = &MA->m[0][0];
                VuVec P;
                P.x = m[0] * Buffer[i].x + m[4] * Buffer[i].y + m[8] * Buffer[i].z + m[12];
                P.y = m[1] * Buffer[i].x + m[5] * Buffer[i].y + m[9] * Buffer[i].z + m[13];
                P.z = m[2] * Buffer[i].x + m[6] * Buffer[i].y + m[10] * Buffer[i].z + m[14];
                VuVec Norm = NormalA;
                if (SepAxis < 3) {
                    Norm.x = -NormalA.x;
                    Norm.y = -NormalA.y;
                    Norm.z = -NormalA.z;
                    P.x = P.x - Norm.x * Depth;
                    P.y = P.y - Norm.y * Depth;
                    P.z = P.z - Norm.z * Depth;
                }
                void *mem = Memory::Alloc(sizeof(ContactPoint2));
                if (mem) {
                    ContactPoint2 *Cp = new (mem) ContactPoint2(P, Norm, Depth, i, Box0->MyMaterial, Box1->MyMaterial, 0);
                    Cp->Next = Manifold;
                    Manifold = Cp;
                }
            }
        }
        return Manifold;
    }
    return 0;
}
