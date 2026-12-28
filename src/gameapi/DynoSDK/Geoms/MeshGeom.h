#ifndef DYNO_MESHGEOM_H
#define DYNO_MESHGEOM_H

#include "Geoms/Geom.h"

/* gameapi/DynoSDK/Geoms/MeshGeom.cpp: a triangle mesh in the transform's space. PS2 names;
 * the PC layout is 0x10 shorter than the PS2's (Extents at 0x20; the PS2's 0x30). Extents
 * are the largest absolute vertex coordinates. */
// VTABLE: BIONICLE 0x5f1200
struct MeshGeom : Geom, DynoMem<MeshGeom> {
    VuVec Extents;
    unsigned short NumTris;
    unsigned short NumVerts;
    VuVec *Verts;
    unsigned short *Indeces;

    MeshGeom(int numVerts, VuVec *verts, int numTris, unsigned short *indeces);
    void CalculateExtents();
    void GetWorldTri(int Index, VuVec &A, VuVec &B, VuVec &C);
    virtual void UpdateMinMax();
    virtual void GetMinMax(VuVec &min, VuVec &max);
    virtual void Render();
    virtual bool RayCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool BionicleCast(DynoRay &R, RayResult &Result, RayFlags Flags);
};
DYNO_SIZE32(MeshGeom, 0x40);

#endif
