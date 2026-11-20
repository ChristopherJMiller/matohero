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

static __inline float Min3(float a, float b, float c) {
    float m = (a <= b) ? a : b;
    return (c <= m) ? c : m;
}

static __inline float Max3(float a, float b, float c) {
    float m = (b <= a) ? a : b;
    return (m <= c) ? c : m;
}

/* A triangle against a box: separating axis test in the box's space (its face normals, the
 * triangle's face normal and the nine edge crossings) for the axis of least penetration,
 * then the box's and the triangle's features along it are clipped (ClipFeatures). */
// FUNCTION: BIONICLE 0x5b1290
void GetManifoldTriangleBox(ContactPoint2 *&Manifold, VuVec &vA, VuVec &vB, VuVec &vC, Geom *Box, int TriMat, int PolyIndex) {
    VuVec Tri[3];
    VuVec Normal;
    VuVec TriEdge[3];
    VuVec FaceNorm;
    VuVec FabsFaceNorm;
    VuVec Axis[3];
    GjkFeature BoxF;
    GjkFeature TriF;
    VuVec MinusNormal;
    BoxGeom *Db = (BoxGeom *)Box;
    float *M = &Box->Transform->m[0][0];
    float *Ext = &Db->Extents.x;
    float MinDepth;

    NuVecInvMtxTransform((NUVEC *)&Tri[0], (NUVEC *)&vA, (NUMTX *)Box->Transform);
    NuVecInvMtxTransform((NUVEC *)&Tri[1], (NUVEC *)&vB, (NUMTX *)Box->Transform);
    NuVecInvMtxTransform((NUVEC *)&Tri[2], (NUVEC *)&vC, (NUMTX *)Box->Transform);
    TriEdge[0].x = Tri[1].x - Tri[0].x;
    TriEdge[0].y = Tri[1].y - Tri[0].y;
    TriEdge[0].z = Tri[1].z - Tri[0].z;
    TriEdge[1].x = Tri[2].x - Tri[1].x;
    TriEdge[1].y = Tri[2].y - Tri[1].y;
    TriEdge[1].z = Tri[2].z - Tri[1].z;
    TriEdge[2].x = Tri[0].x - Tri[2].x;
    TriEdge[2].y = Tri[0].y - Tri[2].y;
    TriEdge[2].z = Tri[0].z - Tri[2].z;
    MinDepth = FLT_MAX;
    NuVecCross((NUVEC *)&FaceNorm, (NUVEC *)&TriEdge[0], (NUVEC *)&TriEdge[1]);
    NuVecNorm((NUVEC *)&FaceNorm, (NUVEC *)&FaceNorm);
    FaceNorm.w = 1.0f;

    /* The box's face normals. */
    for (int i = 0; i < 3; i++) {
        float TriMin = Min3((&Tri[0].x)[i], (&Tri[1].x)[i], (&Tri[2].x)[i]);
        float TriMax = Max3((&Tri[0].x)[i], (&Tri[1].x)[i], (&Tri[2].x)[i]);
        float BoxMin = Ext[i] - TriMin;
        if (BoxMin <= 0.0f) {
            return;
        }
        if (BoxMin < MinDepth) {
            Normal = *(VuVec *)&M[i * 4];
            MinDepth = BoxMin;
        }
        float DepthMax = TriMax - -Ext[i];
        if (DepthMax < 0.0f) {
            return;
        }
        if (DepthMax <= MinDepth) {
            Normal.x = -M[i * 4];
            Normal.y = -M[i * 4 + 1];
            Normal.z = -M[i * 4 + 2];
            MinDepth = DepthMax;
        }
    }

    /* The triangle's face normal. */
    FabsFaceNorm.x = fabsf(FaceNorm.x);
    FabsFaceNorm.y = fabsf(FaceNorm.y);
    FabsFaceNorm.z = fabsf(FaceNorm.z);
    float BoxRad = FabsFaceNorm.x * Ext[0] + FabsFaceNorm.y * Ext[1] + FabsFaceNorm.z * Ext[2];
    float TriD = FaceNorm.y * Tri[0].y + FaceNorm.z * Tri[0].z + FaceNorm.x * Tri[0].x;
    if (TriD < -BoxRad || BoxRad < TriD) {
        return;
    }
    VuVec WorldFace;
    WorldFace.x = FaceNorm.x * M[0] + FaceNorm.y * M[4] + FaceNorm.z * M[8];
    WorldFace.y = FaceNorm.y * M[5] + FaceNorm.z * M[9] + FaceNorm.x * M[1];
    WorldFace.z = FaceNorm.y * M[6] + FaceNorm.z * M[10] + FaceNorm.x * M[2];
    if (TriD + BoxRad < MinDepth) {
        Normal.x = -WorldFace.x;
        Normal.y = -WorldFace.y;
        Normal.z = -WorldFace.z;
        MinDepth = TriD + BoxRad;
    }
    if (BoxRad - TriD < MinDepth) {
        Normal.x = -WorldFace.x;
        Normal.y = -WorldFace.y;
        Normal.z = -WorldFace.z;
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
            if (fMagSqr >= 0.00001f) {
                NuVecNorm((NUVEC *)&TestAxis, (NUVEC *)&TestAxis);
                VuVec FabsTestAxis;
                FabsTestAxis.x = fabsf(TestAxis.x);
                FabsTestAxis.y = fabsf(TestAxis.y);
                FabsTestAxis.z = fabsf(TestAxis.z);
                float d0 = TestAxis.y * Tri[0].y + TestAxis.z * Tri[0].z + TestAxis.x * Tri[0].x;
                float d1 = TestAxis.y * Tri[1].y + TestAxis.z * Tri[1].z + TestAxis.x * Tri[1].x;
                float d2 = TestAxis.y * Tri[2].y + TestAxis.z * Tri[2].z + TestAxis.x * Tri[2].x;
                float TriMin = Min3(d0, d1, d2);
                float TriMax = Max3(d0, d1, d2);
                float BoxR = FabsTestAxis.x * Ext[0] + FabsTestAxis.y * Ext[1] + FabsTestAxis.z * Ext[2];
                float DepthFront = BoxR - TriMin;
                if (DepthFront <= 0.0f) {
                    return;
                }
                float wx = TestAxis.x * M[0] + TestAxis.y * M[4] + TestAxis.z * M[8];
                float wy = TestAxis.y * M[5] + TestAxis.z * M[9] + TestAxis.x * M[1];
                float wz = TestAxis.y * M[6] + TestAxis.z * M[10] + TestAxis.x * M[2];
                if (DepthFront < MinDepth) {
                    Normal.x = wx;
                    Normal.y = wy;
                    Normal.z = wz;
                    MinDepth = DepthFront;
                }
                float DepthBack = BoxR + TriMax;
                if (DepthBack < 0.0f) {
                    return;
                }
                if (DepthBack < MinDepth) {
                    Normal.x = -wx;
                    Normal.y = -wy;
                    Normal.z = -wz;
                    MinDepth = DepthBack;
                }
            }
        }
    }

    ((BoxGeom *)Box)->SupportFeature(Normal, BoxF);
    MinusNormal.x = -Normal.x;
    MinusNormal.y = -Normal.y;
    MinusNormal.z = -Normal.z;
    TriF.Points[0] = vA;
    TriF.Points[1] = vB;
    TriF.Points[2] = vC;
    TriF.Normal = WorldFace;
    TriF.Radius = 0.0f;
    TriF.NumPoints = 3;
    TriF.ReverseWinding = true;
    ClipFeatures(Manifold, &TriF, &BoxF, MinusNormal, MinDepth);
}
