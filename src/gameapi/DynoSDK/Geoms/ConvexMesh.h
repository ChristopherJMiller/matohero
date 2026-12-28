#ifndef DYNO_CONVEXMESH_H
#define DYNO_CONVEXMESH_H

#include "Geoms/Geom.h"
#include "Engine/DynoSetData.h"

/* gameapi/DynoSDK/Geoms/ConvexMesh.cpp: a convex hull from the level's physics data. PS2
 * names; the PC layout is 0x10 shorter than the PS2's. The polygons index the vertices
 * through Indeces; each has a normal. */
// VTABLE: BIONICLE 0x5f1148
struct ConvexMesh : GjkConvex, DynoMem<ConvexMesh> {
    VuVec Extents;
    float Radius;
    unsigned short NumTris;
    unsigned short NumVerts;
    unsigned short NumPolys;
    unsigned short NumIndecies;
    VuVec *Verts;
    VuVec *Normals;
    dynoPolygon *Polys;
    unsigned short *Indeces;
    unsigned short *PolyIndeces;
    bool Convex;

    ConvexMesh(dynoConvexMesh &Mesh);
    ConvexMesh(ConvexMesh &Other);
    void CalculateExtents();
    void ComputeNormals();
    void Initialise();
    virtual void UpdateMinMax();
    virtual void GetMinMax(VuVec &min, VuVec &max);
    virtual void Render();
    virtual bool EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual Geom *Clone();
    virtual VuVec SupportPoint(VuVec &v);
    virtual void SupportFeature(VuVec &Normal, GjkFeature &Feature);
    virtual void GetPosition(VuVec &Pos);
};
DYNO_SIZE32(ConvexMesh, 0x60);

#endif
