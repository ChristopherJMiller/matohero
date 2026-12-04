extern "C" {
#include "nuvec.h"
}
#include "Geoms/TriangleGeom.h"
#include "Toolkit/DynoDraw.h"

/* A triangle shape (PS2: gameapi/DynoSDK/Geoms/TriangleGeom.cpp). */

// FUNCTION: BIONICLE 0x5a4e20
VuVec TriangleGeom::SupportPoint(VuVec &v) {
    VuVec Dots;
    Dots.x = (Verts[0].z * v.z + Verts[0].y * v.y) + Verts[0].x * v.x;
    Dots.y = (Verts[1].z * v.z + Verts[1].y * v.y) + v.x * Verts[1].x;
    Dots.z = Verts[2].x * v.x + (Verts[2].y * v.y + Verts[2].z * v.z);
    int MaxAxis;
    MaxAxis = 0;
    if (Dots.y > Dots.x) {
        MaxAxis = 1;
    }
    if (Dots.z > (&Dots.x)[MaxAxis]) {
        MaxAxis = 2;
    }
    return Verts[MaxAxis];
}

// FUNCTION: BIONICLE 0x5a4ee0
void TriangleGeom::SupportFeature(VuVec &Normal, GjkFeature &Feature) {
    Feature.Radius = 0.0f;
    Feature.NumPoints = 3;
    Feature.Normal = FaceNorm;
    Feature.ReverseWinding = true;
    Feature.Points[0] = Verts[0];
    Feature.Points[1] = Verts[1];
    Feature.Points[2] = Verts[2];
}

// FUNCTION: BIONICLE 0x5b1db0
void TriangleGeom::UpdateMinMax() {
    Min.x = 3.4028235e38f;
    Min.y = 3.4028235e38f;
    Min.z = 3.4028235e38f;
    Min.w = 1.0f;
    Max.x = -3.4028235e38f;
    Max.y = -3.4028235e38f;
    Max.z = -3.4028235e38f;
    Max.w = 1.0f;
    for (int i = 0; i < 3; i++) {
        Min.x = Min.x < Verts[i].x ? Min.x : Verts[i].x;
        Max.x = Max.x > Verts[i].x ? Max.x : Verts[i].x;
        Min.y = Min.y < Verts[i].y ? Min.y : Verts[i].y;
        Max.y = Max.y > Verts[i].y ? Max.y : Verts[i].y;
        Min.z = Min.z < Verts[i].z ? Min.z : Verts[i].z;
        Max.z = Max.z > Verts[i].z ? Max.z : Verts[i].z;
    }
}

// FUNCTION: BIONICLE 0x5b24e0
void TriangleGeom::Render() {
    RenderLine(Verts[0], Verts[1], -1);
    RenderLine(Verts[1], Verts[2], -1);
    RenderLine(Verts[2], Verts[0], -1);
}

// FUNCTION: BIONICLE 0x5b2520
void TriangleGeom::Initialise(VuVec &A, VuVec &B, VuVec &C) {
    Verts[0] = A;
    Verts[1] = B;
    Verts[2] = C;
    VuVec Edges[3];
    Edges[0].x = Verts[1].x - Verts[0].x;
    Edges[0].y = Verts[1].y - Verts[0].y;
    Edges[0].z = Verts[1].z - Verts[0].z;
    Edges[1].x = Verts[2].x - Verts[0].x;
    Edges[1].y = Verts[2].y - Verts[0].y;
    Edges[1].z = Verts[2].z - Verts[0].z;
    Edges[2].x = Verts[2].x - Verts[1].x;
    Edges[2].y = Verts[2].y - Verts[1].y;
    Edges[2].z = Verts[2].z - Verts[1].z;
    VuVec *N = &FaceNorm;
    NuVecCross((NUVEC *)N, (NUVEC *)&Edges[1], (NUVEC *)&Edges[0]);
    NuVecNorm((NUVEC *)N, (NUVEC *)N);
    N->w = 1.0f;
}
