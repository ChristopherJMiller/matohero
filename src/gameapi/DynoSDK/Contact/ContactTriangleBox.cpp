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
    VuVec FaceNorm;
    VuVec Axis[3];
    VuVec FabsFaceNorm;
    GjkFeature BoxF;
    GjkFeature TriF;
    VuVec MinusNormal;
    BoxGeom *Db;
    Db = (BoxGeom *)Box;
    float *M = &Box->Transform->m[0][0];
    float MinDepth;
    float *Ext = &Db->Extents.x;

    NuVecInvMtxTransform((NUVEC *)&Tri[0], (NUVEC *)&vA, (NUMTX *)Box->Transform);
    NuVecInvMtxTransform((NUVEC *)&Tri[1], (NUVEC *)&vB, (NUMTX *)Box->Transform);
    NuVecInvMtxTransform((NUVEC *)&Tri[2], (NUVEC *)&vC, (NUMTX *)Box->Transform);
    VuVec TriEdge[3];
    TriEdge[0] = SubFwd(Tri[1], Tri[0]);
    TriEdge[1] = SubFwd(Tri[2], Tri[1]);
    TriEdge[2] = SubFwd(Tri[0], Tri[2]);
    MinDepth = FLT_MAX;
    NuVecCross((NUVEC *)&FaceNorm, (NUVEC *)&TriEdge[0], (NUVEC *)&TriEdge[1]);
    NuVecNorm((NUVEC *)&FaceNorm, (NUVEC *)&FaceNorm);
    FaceNorm.w = 1.0f;

    /* The box's face normals. */
    VuVec Normal;
    for (int i = 0; i < 3; i++) {
        float TriMin;
        TriMin = Min3((&Tri[0].x)[i], (&Tri[1].x)[i], (&Tri[2].x)[i]);
        float TriMax = Max3((&Tri[0].x)[i], (&Tri[1].x)[i], (&Tri[2].x)[i]);
        float BoxMin = Ext[i] - TriMin;
        if (0.0f >= BoxMin) {
            return;
        }
        if (MinDepth > BoxMin) {
            Normal = *(VuVec *)&M[i * 4];
            MinDepth = BoxMin;
        }
        float DepthMax;
        DepthMax = TriMax - -Ext[i];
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
    FabsFaceNorm.y = FabsBits(FaceNorm.y);
    FabsFaceNorm.x = FabsBits(FaceNorm.x);
    FabsFaceNorm.z = FabsBits(FaceNorm.z);
    float BoxRad;
    BoxRad = FabsFaceNorm.y * Ext[1] + FabsFaceNorm.x * Ext[0] + FabsFaceNorm.z * Ext[2];
    float TriD = FaceNorm.y * Tri[0].y + FaceNorm.x * Tri[0].x + FaceNorm.z * Tri[0].z;
    if (TriD < -BoxRad || BoxRad < TriD) {
        return;
    }
    VuVec WorldFace;
    WorldFace.x = FaceNorm.x * M[0] + M[4] * FaceNorm.y + FaceNorm.z * M[8];
    WorldFace.y = (FaceNorm.x * M[1] + FaceNorm.z * M[9]) + FaceNorm.y * M[5];
    WorldFace.z = (FaceNorm.x * M[2] + FaceNorm.z * M[10]) + FaceNorm.y * M[6];
    if (TriD + BoxRad < MinDepth) {
        Normal.x = -WorldFace.x;
        Normal.y = -WorldFace.y;
        Normal.z = -WorldFace.z;
        MinDepth = TriD + BoxRad;
    }
    if (BoxRad - TriD < MinDepth) {
        Normal.x = -WorldFace.x;
        Normal.y = -WorldFace.y;
        MinDepth = BoxRad - TriD;
        Normal.z = -WorldFace.z;
    }

    /* The edge crossings. */
    Axis[0].x = 1.0f; Axis[0].y = 0.0f; Axis[0].z = 0.0f; Axis[0].w = 1.0f;
    Axis[1].x = 0.0f; Axis[1].y = 1.0f; Axis[1].z = 0.0f; Axis[1].w = 1.0f;
    Axis[2].x = 0.0f; Axis[2].y = 0.0f; Axis[2].z = 1.0f; Axis[2].w = 1.0f;
    for (int te = 0; te < 3; te++) {
        for (int be = 0; be < 3; be++) {
            VuVec TestAxis;
            NuVecCross((NUVEC *)&TestAxis, (NUVEC *)&TriEdge[te], (NUVEC *)&Axis[be]);
            float fMagSqr;
            fMagSqr = TestAxis.y * TestAxis.y + TestAxis.z * TestAxis.z + TestAxis.x * TestAxis.x;
            if (fMagSqr >= 0.00001f) {
                NuVecNorm((NUVEC *)&TestAxis, (NUVEC *)&TestAxis);
                VuVec FabsTestAxis;
                FabsTestAxis.y = FabsBits(TestAxis.y);
                FabsTestAxis.x = FabsBits(TestAxis.x);
                FabsTestAxis.z = FabsBits(TestAxis.z);
                float d0 = TestAxis.y * Tri[0].y + TestAxis.z * Tri[0].z + TestAxis.x * Tri[0].x;
                float d1 = TestAxis.y * Tri[1].y + TestAxis.z * Tri[1].z + TestAxis.x * Tri[1].x;
                float d2 = TestAxis.y * Tri[2].y + TestAxis.z * Tri[2].z + TestAxis.x * Tri[2].x;
                float TriMin = Min3(d0, d1, d2);
                float TriMax = Max3(d0, d1, d2);
                float BoxR = FabsTestAxis.x * Ext[0] + Ext[1] * FabsTestAxis.y + FabsTestAxis.z * Ext[2];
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
    TriF.Points[1] = vB;
    TriF.Points[0] = vA;
    TriF.Points[2] = vC;
    TriF.Normal = WorldFace;
    TriF.Radius = 0.0f;
    TriF.NumPoints = 3;
    TriF.ReverseWinding = true;
    ClipFeatures(Manifold, &TriF, &BoxF, MinusNormal, MinDepth);
    
}
