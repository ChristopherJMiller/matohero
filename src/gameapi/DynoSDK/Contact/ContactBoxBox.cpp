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

/* The PS2's inline fabs: the sign bit masked off through a result local. Name ours. */
static __forceinline float FabsBits(float f) {
    float result;
    *(int *)&result = *(int *)&f & 0x7fffffff;
    return result;
}

/* The 15 separating axes of two boxes (Gottschalk's OBB test). MinAxis is the face axis of
 * least penetration: 0-2 are A's, 3-5 are B's. Returns whether the boxes overlap. */
// FUNCTION: BIONICLE 0x5a63f0
bool IntersectBoxBox(BoxGeom &A, BoxGeom &B, int &MinAxis) {
    VuMtx R;
    VuMtx AbsR;
    float Depths[15];

    VuVec V = SubFwd(*(VuVec *)&B.Transform->m[3][0], *(VuVec *)&A.Transform->m[3][0]);
    VuVec T;
    NuVecInvMtxRotate((NUVEC *)&T, (NUVEC *)&V, (NUMTX *)A.Transform);
    float fMagSqr = V.x * V.x + (V.y * V.y + V.z * V.z);
    if (!(fMagSqr > 0.0f)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        NuVecInvMtxRotate((NUVEC *)&(&R.m[0][0])[i * 4], (NUVEC *)&A.Transform->m[i][0], (NUMTX *)B.Transform);
        (&AbsR.m[0][0])[i * 4] = FabsBits((&R.m[0][0])[i * 4]) + 0.1f;
        (&AbsR.m[0][0])[i * 4 + 1] = FabsBits((&R.m[0][0])[i * 4 + 1]) + 0.1f;
        (&AbsR.m[0][0])[i * 4 + 2] = FabsBits((&R.m[0][0])[i * 4 + 2]) + 0.1f;
        Depths[i] = (((&AbsR.m[0][0])[i * 4 + 2] * B.Extents.z + AbsR.m[i][1] * B.Extents.y) + AbsR.m[i][0] * B.Extents.x + (&A.Extents.x)[i]) - FabsBits((&T.x)[i]);
        if (Depths[i] < 0.0f) {
            return false;
        }
    }
    for (int i = 0; i < 3; i++) {
        float t = FabsBits(T.z * (&R.m[0][0])[8 + i] + T.y * (&R.m[0][0])[4 + i] + T.x * (&R.m[0][0])[i]);
        Depths[3 + i] = ((((&AbsR.m[0][0])[4 + i] * A.Extents.y + (&AbsR.m[0][0])[i] * A.Extents.x) + (&AbsR.m[0][0])[8 + i] * A.Extents.z) + (&B.Extents.x)[i]) - t;
        if (Depths[3 + i] < 0.0f) {
            return false;
        }
    }
    float f;
    f = (((&AbsR.m[0][0])[4] * A.Extents.z + (&AbsR.m[0][0])[8] * A.Extents.y) + ((&AbsR.m[0][0])[2] * B.Extents.y + (&AbsR.m[0][0])[1] * B.Extents.z)) - FabsBits((&R.m[0][0])[4] * T.z - (&R.m[0][0])[8] * T.y);
    if (f < 0.0f) return false;
    f = (((&AbsR.m[0][0])[5] * A.Extents.z + (&AbsR.m[0][0])[9] * A.Extents.y) + ((&AbsR.m[0][0])[2] * B.Extents.x + (&AbsR.m[0][0])[0] * B.Extents.z)) - FabsBits((&R.m[0][0])[5] * T.z - (&R.m[0][0])[9] * T.y);
    if (f < 0.0f) return false;
    f = (((&AbsR.m[0][0])[0] * B.Extents.y + (&AbsR.m[0][0])[1] * B.Extents.x) + ((&AbsR.m[0][0])[6] * A.Extents.z + (&AbsR.m[0][0])[10] * A.Extents.y)) - FabsBits((&R.m[0][0])[6] * T.z - (&R.m[0][0])[10] * T.y);
    if (f < 0.0f) return false;
    f = (((&AbsR.m[0][0])[0] * A.Extents.z + (&AbsR.m[0][0])[8] * A.Extents.x) + ((&AbsR.m[0][0])[6] * B.Extents.y + B.Extents.z * (&AbsR.m[0][0])[5])) - FabsBits((&R.m[0][0])[8] * T.x - (&R.m[0][0])[0] * T.z);
    if (f < 0.0f) return false;
    f = (((&AbsR.m[0][0])[1] * A.Extents.z + (&AbsR.m[0][0])[9] * A.Extents.x) + ((&AbsR.m[0][0])[4] * B.Extents.z + (&AbsR.m[0][0])[6] * B.Extents.x)) - FabsBits((&R.m[0][0])[9] * T.x - (&R.m[0][0])[1] * T.z);
    if (f < 0.0f) return false;
    f = (((&AbsR.m[0][0])[4] * B.Extents.y + (&AbsR.m[0][0])[5] * B.Extents.x) + ((&AbsR.m[0][0])[2] * A.Extents.z + (&AbsR.m[0][0])[10] * A.Extents.x)) - FabsBits((&R.m[0][0])[10] * T.x - (&R.m[0][0])[2] * T.z);
    if (f < 0.0f) return false;
    f = (((&AbsR.m[0][0])[4] * A.Extents.x + (&AbsR.m[0][0])[0] * A.Extents.y) + ((&AbsR.m[0][0])[10] * B.Extents.y + (&AbsR.m[0][0])[9] * B.Extents.z)) - FabsBits((&R.m[0][0])[0] * T.y - (&R.m[0][0])[4] * T.x);
    if (f < 0.0f) return false;
    f = (((&AbsR.m[0][0])[1] * A.Extents.y + (&AbsR.m[0][0])[5] * A.Extents.x) + ((&AbsR.m[0][0])[10] * B.Extents.x + (&AbsR.m[0][0])[8] * B.Extents.z)) - FabsBits((&R.m[0][0])[1] * T.y - (&R.m[0][0])[5] * T.x);
    if (0.0f > f) return false;
    f = (((&AbsR.m[0][0])[8] * B.Extents.y + (&AbsR.m[0][0])[9] * B.Extents.x) + ((&AbsR.m[0][0])[2] * A.Extents.y + (&AbsR.m[0][0])[6] * A.Extents.x)) - FabsBits((&R.m[0][0])[2] * T.y - (&R.m[0][0])[6] * T.x);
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
    char *AxisP = AxisUV;
    for (int n = 2; n != 0; n--, AxisP++) {
        int A = *AxisP;
        float E;
        E = Box.Extents[A];
        for (float sign = 1.0f; sign >= -1.0f; sign -= 2.0f) {
            /* Indexed, as the PS2's locals have it (i and P, no output pointer): the original
             * keeps the count in memory and steps the output slot beside it (0x5a6b2a-0x5a6b37),
             * and addresses P's fields off the P[A] pointer (lea ecx, [edx+esi]; neg edx at
             * 0x5a6b01). The sum is the operators' (six vector slots, sub esp, 0x194). */
            for (int i = 0; i < InSetSize; i++) {
                VuVec &P = InSet[i];
                VuVec &Q = (i + 1 != InSetSize) ? InSet[i + 1] : InSet[0];
                if (sign * P[A] < E) {
                    OutSet[OutSetSize++] = P;
                }
                if ((sign * P[A] < E) ^ (sign * Q[A] < E)) {
                    float lamda = (E * sign - P[A]) / (Q[A] - P[A]);
                    OutSet[OutSetSize++] = P + (Q - P) * lamda;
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
            OutSetSize = 0;
        }
    }
    if (OutSet == Result) {
        memcpy(Result, Buffer, InSetSize * sizeof(VuVec));
    }
    return InSetSize;
}

static __forceinline VuVec NegFwd(const VuVec &v) {
    VuVec r;
    r.x = -v.x;
    r.y = -v.y;
    r.z = -v.z;
    return r;
}

// FUNCTION: BIONICLE 0x5a6d70
ContactPoint2 *GetManifoldBoxBox(Geom *Box0, Geom *Box1) {
    ContactPoint2 *Manifold = 0;
    int SepAxis;

    if (IntersectBoxBox(*(BoxGeom *)Box0, *(BoxGeom *)Box1, SepAxis) && SepAxis < 6) {
        BoxGeom *BoxB;
        int Face;
        BoxGeom *BoxA;
        if (SepAxis < 3) {
            Face = SepAxis;
            BoxA = (BoxGeom *)Box0;
            BoxB = (BoxGeom *)Box1;
        } else {
            Face = SepAxis - 3;
            BoxA = (BoxGeom *)Box1;
            BoxB = (BoxGeom *)Box0;
        }
        VuMtx *&MA = BoxA->Transform;
        VuMtx *MB;
        MB = BoxB->Transform;
        VuVec NormalA = *(VuVec *)&MA->m[Face][0];
        float *mb = &MB->m[0][0];
        int FaceB = 0;
        float MaxCosTheta = -FLT_MAX;
        for (int i = 0; i < 3; i++) {
            float FabsCosTheta = fabsf(NormalA.x * mb[i * 4] + NormalA.z * mb[i * 4 + 2] + NormalA.y * mb[i * 4 + 1]);
            if (FabsCosTheta > MaxCosTheta) {
                FaceB = i;
                MaxCosTheta = FabsCosTheta;
            }
        }
        VuVec QuadB[4];
        VuVec Buffer[16];
        {
            VuVec NormalB;
            {
                VuVec T = SubFwd(*(VuVec *)&mb[12], *(VuVec *)&MA->m[3][0]);
                NormalB.y = mb[FaceB * 4 + 1];
                NormalB.x = mb[FaceB * 4];
                NormalB.z = mb[FaceB * 4 + 2];
                float TN = T.x * NormalA.x + T.y * NormalA.y;
                if (TN + T.z * NormalA.z < 0.0f) {
                    NormalA = NegFwd(NormalA);
                }
            }
            if (0.0f < (NormalA.x * NormalB.x + NormalB.y * NormalA.y) + NormalB.z * NormalA.z) {
                NormalB = NegFwd(NormalB);
            }
            int U = (FaceB + 1) % 3;
            int Vi = (FaceB + 2) % 3;
            float ExtV = (&BoxB->Extents.x)[Vi];
            float ExtU = (&BoxB->Extents.x)[U];
            VuVec UV = ScaleFwd(ExtU, *(VuVec *)&mb[4 * U]);
            VuVec VV = ScaleFwd(ExtV, *(VuVec *)&mb[Vi * 4]);
            VuVec Offs = ScaleFwd((&BoxB->Extents.x)[FaceB], NormalB);
            VuVec FaceBCentre = Offs.AddFwd(*(VuVec *)&mb[12]);
            VuVec UpF = UV.AddFwd(FaceBCentre);
            QuadB[0] = VV.AddFwd(UpF);
            QuadB[1] = SubFwd(UpF, VV);
            VuVec FmU = SubFwd(FaceBCentre, UV);
            QuadB[2] = SubFwd(FmU, VV);
            QuadB[3] = VV.AddFwd(FmU);
            for (int i = 0; i < 4; i++) {
                QuadB[i].x = QuadB[i].x - MA->m[3][0];
                QuadB[i].y = QuadB[i].y - MA->m[3][1];
                QuadB[i].z = QuadB[i].z - MA->m[3][2];
                NuVecInvMtxRotate((NUVEC *)&QuadB[i], (NUVEC *)&QuadB[i], (NUMTX *)MA);
            }
        }
        int Axis = SepAxis % 3;
        int NumPoints = ClipQuadToBoxFace(*BoxA, (char)Axis, QuadB, Buffer);
        for (int i = 0; i < NumPoints; i++) {
            float Depth = (&BoxA->Extents.x)[Axis] - FabsBits((&Buffer[i].x)[Axis]);
            if (Depth >= 0.0f) {
                VuVec P;
                P.z = (MA->m[2][2] * Buffer[i].z + MA->m[1][2] * Buffer[i].y) + MA->m[0][2] * Buffer[i].x;
                P.x = (MA->m[2][0] * Buffer[i].z + MA->m[1][0] * Buffer[i].y) + MA->m[0][0] * Buffer[i].x;
                P.y = (MA->m[2][1] * Buffer[i].z + MA->m[1][1] * Buffer[i].y) + MA->m[0][1] * Buffer[i].x;
                P += *(VuVec *)MA->m[3];
                VuVec Norm = NormalA;
                if (SepAxis < 3) {
                    Norm = -NormalA;
                    P -= Norm * Depth;
                }
                void *mem = Memory::Alloc(sizeof(ContactPoint2));
                ContactPoint2 *Cp = mem ? new (mem) ContactPoint2(P, Norm, Depth, i, Box0->MyMaterial, Box1->MyMaterial, 0) : 0;
                if (Cp) {
                    Cp->Next = Manifold;
                    Manifold = Cp;
                }
            }
        }
        return Manifold;
    }
    return 0;
}
