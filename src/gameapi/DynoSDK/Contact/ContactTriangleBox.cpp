#include <float.h>
#include <math.h>
extern "C" {
#include "numtx.h"
#include "nuvec.h"
}
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/BoxGeom.h"

void ClipFeatures(ContactPoint2 *&Manifold, GjkFeature *Fa, GjkFeature *Fb, VuVec &Normal, float Depth);

/* The PS2's inline fabs: the sign bit masked off through a result local. */
static __forceinline float FabsBits(float f) {
    float result;
    *(int *)&result = *(int *)&f & 0x7fffffff;
    return result;
}

/* -(x, y, z) with w left unset, as VuVec::operator- inlined. */
static __forceinline VuVec NegXYZ(float x, float y, float z) {
    VuVec r;
    r.x = -x;
    r.y = -y;
    r.z = -z;
    return r;
}

/* The PS2's min and max of three, as macros: the inner ternary is written out twice. */
#define MAX2GT(a, b) ((a) > (b) ? (a) : (b))
#define MAX3GT(a, b, c) (MAX2GT(a, b) > (c) ? MAX2GT(a, b) : (c))
#define MIN2LT(a, b) ((a) < (b) ? (a) : (b))
#define MIN3LT(a, b, c) (MIN2LT(a, b) < (c) ? MIN2LT(a, b) : (c))

/* A triangle against a box: separating axis test in the box's space (its face normals, the
 * triangle's face normal and the nine edge crossings) for the axis of least penetration,
 * then the box's and the triangle's features along it are clipped (ClipFeatures). */
#define XF ((float *)Box->Transform)

// FUNCTION: BIONICLE 0x5b1290
void GetManifoldTriangleBox(ContactPoint2 *&Manifold, VuVec &vA, VuVec &vB, VuVec &vC, Geom *Box, int TriMat, int PolyIndex) {
    VuVec Tri[3];
    VuVec FaceNorm;
    VuVec Axis[3];
    GjkFeature BoxF;
    VuVec FabsFaceNorm;
    GjkFeature TriF;
    BoxGeom *Db;
    Db = (BoxGeom *)Box;
    float MinDepth;

    NuVecInvMtxTransform((NUVEC *)&Tri[0], (NUVEC *)&vA, (NUMTX *)Box->Transform);
    NuVecInvMtxTransform((NUVEC *)&Tri[1], (NUVEC *)&vB, (NUMTX *)Box->Transform);
    NuVecInvMtxTransform((NUVEC *)&Tri[2], (NUVEC *)&vC, (NUMTX *)Box->Transform);
    MinDepth = FLT_MAX;
    VuVec TriEdge[3];
    TriEdge[0] = SubFwd(Tri[1], Tri[0]);
    TriEdge[1] = SubFwd(Tri[2], Tri[1]);
    TriEdge[2] = SubFwd(Tri[0], Tri[2]);
    NuVecCross((NUVEC *)&FaceNorm, (NUVEC *)&TriEdge[0], (NUVEC *)&TriEdge[1]);
    NuVecNorm((NUVEC *)&FaceNorm, (NUVEC *)&FaceNorm);
    FaceNorm.w = 1.0f;

    /* The box's face normals. */
    VuVec Normal;
    for (int i = 0; i < 3; i++) {
        float NegExt = -(&Db->Extents.x)[i];
        float PosExt = (&Db->Extents.x)[i];
        float TriMin;
        TriMin = MIN3LT((&Tri[0].x)[i], (&Tri[1].x)[i], (&Tri[2].x)[i]);
        float TriMax = MAX3GT((&Tri[0].x)[i], (&Tri[1].x)[i], (&Tri[2].x)[i]);
        float BoxMin;
        BoxMin = PosExt - TriMin;
        if (BoxMin <= 0.0f) {
            return;
        }
        if (BoxMin < MinDepth) {
            Normal = *(VuVec *)&XF[i * 4];
            MinDepth = BoxMin;
        }
        float DepthMax;
        DepthMax = TriMax - NegExt;
        if (DepthMax < 0.0f) {
            return;
        }
        if (!(DepthMax <= MinDepth)) {
            continue;
        }
        MinDepth = DepthMax;
        Normal = -*(VuVec *)&XF[i * 4];
    }

    /* The triangle's face normal. */
    FabsFaceNorm.x = FabsBits(FaceNorm.x);
    FabsFaceNorm.y = FabsBits(FaceNorm.y);
    FabsFaceNorm.z = FabsBits(FaceNorm.z);
    float BoxRad;
    float BoxRadPart = FabsFaceNorm.z * (&Db->Extents.x)[2] + FabsFaceNorm.y * (&Db->Extents.x)[1];
    BoxRad = BoxRadPart + FabsFaceNorm.x * (&Db->Extents.x)[0];
    float TriDPart = FaceNorm.z * Tri[0].z + FaceNorm.x * Tri[0].x;
    float TriD = TriDPart + FaceNorm.y * Tri[0].y;
    if (TriD < -BoxRad || TriD > BoxRad) {
        return;
    }
    if (TriD + BoxRad < MinDepth) {
        Normal = NegXYZ(XF[4] * FaceNorm.y + FaceNorm.x * XF[0] + FaceNorm.z * XF[8],
                        (FaceNorm.x * XF[1] + FaceNorm.z * XF[9]) + FaceNorm.y * XF[5],
                        (FaceNorm.x * XF[2] + FaceNorm.z * XF[10]) + FaceNorm.y * XF[6]);
        MinDepth = TriD + BoxRad;
    }
    if (BoxRad - TriD < MinDepth) {
        Normal = NegXYZ(FaceNorm.x * XF[0] + XF[4] * FaceNorm.y + FaceNorm.z * XF[8],
                        (FaceNorm.x * XF[1] + FaceNorm.z * XF[9]) + FaceNorm.y * XF[5],
                        (FaceNorm.x * XF[2] + FaceNorm.z * XF[10]) + FaceNorm.y * XF[6]);
        MinDepth = BoxRad - TriD;
    }

    /* The edge crossings. */
    Axis[0].x = 1.0f; Axis[0].y = 0.0f; Axis[0].z = 0.0f; Axis[0].w = 1.0f;
    Axis[1].x = 0.0f; Axis[1].y = 1.0f; Axis[1].z = 0.0f; Axis[1].w = 1.0f;
    Axis[2].x = 0.0f; Axis[2].y = 0.0f; Axis[2].z = 1.0f; Axis[2].w = 1.0f;
    for (int te = 0; te < 3; te++) {
        for (int be = 0; be < 3; be++) {
            VuVec TestAxis;
            NuVecCross((NUVEC *)&TestAxis, (NUVEC *)&TriEdge[te], (NUVEC *)&Axis[be]);
            float fMagSqr = TestAxis.y * TestAxis.y + TestAxis.z * TestAxis.z + TestAxis.x * TestAxis.x;
            if (!(fMagSqr < 0.00001f)) {
                NuVecNorm((NUVEC *)&TestAxis, (NUVEC *)&TestAxis);
                /* The original stores w = 1.0 after the normalise (0x5b19bc). */
                TestAxis.w = 1.0f;
                VuVec FabsTestAxis;
                FabsTestAxis.y = FabsBits(TestAxis.y);
                FabsTestAxis.x = FabsBits(TestAxis.x);
                FabsTestAxis.z = FabsBits(TestAxis.z);
                float d0p = TestAxis.x * Tri[0].x + TestAxis.z * Tri[0].z;
                float d0 = d0p + TestAxis.y * Tri[0].y;
                float d1 = TestAxis.y * Tri[1].y + TestAxis.z * Tri[1].z + TestAxis.x * Tri[1].x;
                float d2 = TestAxis.y * Tri[2].y + TestAxis.z * Tri[2].z + TestAxis.x * Tri[2].x;
                float TriMin = MIN3LT(d0, d1, d2);
                float TriMax = MAX3GT(d0, d1, d2);
                float BoxRPart = FabsTestAxis.z * (&Db->Extents.x)[2] + FabsTestAxis.y * (&Db->Extents.x)[1];
                float BoxR = BoxRPart + FabsTestAxis.x * (&Db->Extents.x)[0];
                float DepthFront = BoxR - TriMin;
                if (DepthFront <= 0.0f) {
                    return;
                }
                if (DepthFront < MinDepth) {
                    MinDepth = DepthFront;
                    Normal.x = TestAxis.x * XF[0] + TestAxis.y * XF[4] + TestAxis.z * XF[8];
                    Normal.y = (TestAxis.x * XF[1] + TestAxis.z * XF[9]) + TestAxis.y * XF[5];
                    Normal.z = (TestAxis.x * XF[2] + TestAxis.z * XF[10]) + TestAxis.y * XF[6];
                }
                float DepthBack = BoxR + TriMax;
                if (DepthBack < 0.0f) {
                    return;
                }
                if (DepthBack < MinDepth) {
                    MinDepth = DepthBack;
                    Normal = NegXYZ(TestAxis.x * XF[0] + TestAxis.y * XF[4] + TestAxis.z * XF[8],
                                    (TestAxis.z * XF[9] + TestAxis.y * XF[5]) + TestAxis.x * XF[1],
                                    (TestAxis.z * XF[10] + TestAxis.y * XF[6]) + TestAxis.x * XF[2]);
                }
            }
        }
    }

    ((BoxGeom *)Box)->SupportFeature(Normal, BoxF);
    BoxF.Radius = 0.0f;
    TriF.Points[0] = vA;
    VuVec MinusNormal = -Normal;
    TriF.Points[1] = vB;
    TriF.Points[2] = vC;
    TriF.Radius = 0.0f;
    TriF.NumPoints = 3;
    TriF.ReverseWinding = true;
    ClipFeatures(Manifold, &TriF, &BoxF, MinusNormal, MinDepth);
    
}
#undef XF
