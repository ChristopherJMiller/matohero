#ifndef DYNO_MESHGEOM_H
#define DYNO_MESHGEOM_H

#include "Geoms/Geom.h"

/* gameapi/DynoSDK/Geoms/MeshGeom.cpp: a triangle mesh. Only what the *Mesh manifold
 * builders use so far; the PC layout is the PS2's, 0x10 shorter. */
struct MeshGeom : Geom, DynoMem<MeshGeom> {
    VuVec Extents;
    unsigned short NumTris;
    unsigned short NumVerts;
    VuVec *Verts;
    unsigned short *Indeces;

    void GetWorldTri(int Index, VuVec &A, VuVec &B, VuVec &C);
};

#endif
