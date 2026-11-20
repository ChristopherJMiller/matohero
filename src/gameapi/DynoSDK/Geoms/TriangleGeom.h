#ifndef DYNO_TRIANGLEGEOM_H
#define DYNO_TRIANGLEGEOM_H

#include "Geoms/Geom.h"

/* gameapi/DynoSDK/Geoms/TriangleGeom.cpp: one triangle as a GJK shape (PS2 names and layout;
 * the PC's is the same size). Only what the contact code uses so far. */
// VTABLE: BIONICLE 0x5f0f38
struct TriangleGeom : GjkConvex {
    VuVec FaceNorm;
    VuVec VeroniNorms[3];
    VuVec Verts[3];
    VuVec Min;
    VuVec Max;
    int PolyIndex;
    int MaterialIndex;
    int ReferenceCount;
    TriangleGeom **Owner;

    void Initialise(VuVec &A, VuVec &B, VuVec &C);
    virtual VuVec SupportPoint(VuVec &v);
    virtual void SupportFeature(VuVec &Normal, GjkFeature &Feature);
};

#endif
