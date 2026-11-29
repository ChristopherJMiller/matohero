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
    VuVec T;
    VuMtx R;
    VuMtx AbsR;
    float Depths[15];
    float *r = &R.m[0][0];
    float *a = &AbsR.m[0][0];

    VuVec V;
    V = *(VuVec *)&B.Transform->m[3][0] - *(VuVec *)&A.Transform->m[3][0];
    NuVecInvMtxRotate((NUVEC *)&T, (NUVEC *)&V, (NUMTX *)A.Transform);
    float fMagSqr = V.x * V.x + V.y * V.y + V.z * V.z;
    if (fMagSqr > 0.0f) {
        for (int i = 0; i < 3; i++) {
            NuVecInvMtxRotate((NUVEC *)&r[i * 4], (NUVEC *)&A.Transform->m[i][0], (NUMTX *)B.Transform);
            a[i * 4] = FabsBits(r[i * 4]) + 0.1f;
            a[i * 4 + 1] = FabsBits(r[i * 4 + 1]) + 0.1f;
            a[i * 4 + 2] = FabsBits(r[i * 4 + 2]) + 0.1f;
            float *Ext = &A.Extents.x;
            Depths[i] = (a[i * 4] * B.Extents.x + a[i * 4 + 1] * B.Extents.y + a[i * 4 + 2] * B.Extents.z + Ext[i]) - FabsBits((&T.x)[i]);
            if (Depths[i] < 0.0f) {
                return false;
            }
        }
        for (int i = 0; i < 3; i++) {
            float t = FabsBits(T.z * r[8 + i] + T.y * r[4 + i] + T.x * r[i]);
            Depths[3 + i] = (a[8 + i] * A.Extents.z + a[i] * A.Extents.x + a[4 + i] * A.Extents.y + (&B.Extents.x)[i]) - t;
            if (Depths[3 + i] < 0.0f) {
                return false;
            }
        }
        float f;
        f = (a[4] * A.Extents.z + a[8] * A.Extents.y + a[2] * B.Extents.y + a[1] * B.Extents.z) - FabsBits(r[4] * T.z - r[8] * T.y);
        if (f < 0.0f) return false;
        f = (a[5] * A.Extents.z + a[9] * A.Extents.y + a[2] * B.Extents.x + a[0] * B.Extents.z) - FabsBits(r[5] * T.z - r[9] * T.y);
        if (f < 0.0f) return false;
        f = (a[0] * B.Extents.y + a[1] * B.Extents.x + a[6] * A.Extents.z + a[10] * A.Extents.y) - FabsBits(r[6] * T.z - r[10] * T.y);
        if (f < 0.0f) return false;
        f = (a[0] * A.Extents.z + a[8] * A.Extents.x + a[6] * B.Extents.y + B.Extents.z * a[5]) - FabsBits(r[8] * T.x - r[0] * T.z);
        if (f < 0.0f) return false;
        f = (a[1] * A.Extents.z + a[9] * A.Extents.x + a[4] * B.Extents.z + a[6] * B.Extents.x) - FabsBits(r[9] * T.x - r[1] * T.z);
        if (f < 0.0f) return false;
        f = (a[4] * B.Extents.y + a[5] * B.Extents.x + a[2] * A.Extents.z + a[10] * A.Extents.x) - FabsBits(r[10] * T.x - r[2] * T.z);
        if (f < 0.0f) return false;
        f = (a[4] * A.Extents.x + a[0] * A.Extents.y + a[10] * B.Extents.y + a[9] * B.Extents.z) - FabsBits(r[0] * T.y - r[4] * T.x);
        if (f < 0.0f) return false;
        f = (a[1] * A.Extents.y + a[5] * A.Extents.x + a[10] * B.Extents.x + a[8] * B.Extents.z) - FabsBits(r[1] * T.y - r[5] * T.x);
        if (0.0f > f) return false;
        f = (a[8] * B.Extents.y + a[9] * B.Extents.x + a[2] * A.Extents.y + a[6] * A.Extents.x) - FabsBits(r[2] * T.y - r[6] * T.x);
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
        float E;
        E = (&Box.Extents.x)[A];
        for (float sign = 1.0f; sign >= -1.0f; sign -= 2.0f) {
            OutSetSize = 0;
            VuVec *Out;
            Out = OutSet;
            for (int i = 0; i < InSetSize;) {
                VuVec &P = InSet[i];
                i++;
                VuVec &Q = (i != InSetSize) ? InSet[i] : InSet[0];
                bool Inside;
                Inside = sign * (&P.x)[A] < E;
                if (Inside) {
                    OutSetSize++;
                    *Out = P;
                    Out++;
                }
                if ((sign * (&Q.x)[A] < E) != Inside) {
                    VuVec Delta;
                    OutSetSize++;
                    float lamda = (E * sign - (&P.x)[A]) / ((&Q.x)[A] - (&P.x)[A]);
                    Delta.y = Q.y - P.y;
                    Delta.x = Q.x - P.x;
                    Delta.z = Q.z - P.z;
                    Out->z = Delta.z * lamda + P.z;
                    Out->x = lamda * Delta.x + P.x;
                    Out->y = P.y + Delta.y * lamda;
                    Out++;
                }
            }
            if (OutSet != Result) {
                InSet = Buffer;
                OutSet = Result;
            } else {
                OutSet = Buffer;
                InSet = Result;
            }
            InSetSize = OutSetSize;
        }
    }
    if (OutSet == Result) {
        memcpy(Result, Buffer, OutSetSize * sizeof(VuVec));
    }
    return OutSetSize;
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
        VuMtx *MA = BoxA->Transform;
        VuMtx *MB;
        MB = BoxB->Transform;
        VuVec NormalA = *(VuVec *)&MA->m[Face][0];
        float *mb = &MB->m[0][0];
        int FaceB = 0;
        float MaxCosTheta = -FLT_MAX;
        for (int i = 0; i < 3; i++) {
            float FabsCosTheta = fabsf(NormalA.x * mb[i * 4] + NormalA.z * mb[i * 4 + 2] + NormalA.y * mb[i * 4 + 1]);
            if (MaxCosTheta < FabsCosTheta) {
                FaceB = i;
                MaxCosTheta = FabsCosTheta;
            }
        }
        VuVec NormalB;
        NormalB.y = mb[FaceB * 4 + 1];
        NormalB.x = mb[FaceB * 4];
        NormalB.z = mb[FaceB * 4 + 2];
        VuVec T = SubFwd(*(VuVec *)&mb[12], *(VuVec *)&MA->m[3][0]);
        if (T.x * NormalA.x + T.y * NormalA.y + T.z * NormalA.z < 0.0f) {
            NormalA = NegFwd(NormalA);
        }
        if (0.0f < NormalB.z * NormalA.z + NormalB.y * NormalA.y + NormalB.x * NormalA.x) {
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
        VuVec QuadB[4];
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
        VuVec Buffer[16];
        int Axis = SepAxis % 3;
        int NumPoints = ClipQuadToBoxFace(*BoxA, (char)Axis, QuadB, Buffer);
        for (int i = 0; i < NumPoints; i++) {
            float Depth = (&BoxA->Extents.x)[Axis] - fabsf((&Buffer[i].x)[Axis]);
            if (Depth >= 0.0f) {
                float *m = &MA->m[0][0];
                VuVec P;
                P.x = Buffer[i].y * m[4] + Buffer[i].x * m[0] + m[8] * Buffer[i].z + m[12];
                P.y = m[1] * Buffer[i].x + Buffer[i].y * m[5] + m[13] + Buffer[i].z * m[9];
                P.z = m[2] * Buffer[i].x + m[6] * Buffer[i].y + m[10] * Buffer[i].z + m[14];
                VuVec Norm = NormalA;
                if (SepAxis < 3) {
                    Norm.x = -NormalA.x;
                    P.x = P.x - Depth * Norm.x;
                    Norm.z = -NormalA.z;
                    Norm.y = -NormalA.y;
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
