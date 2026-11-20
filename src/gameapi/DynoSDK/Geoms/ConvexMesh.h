#ifndef DYNO_CONVEXMESH_H
#define DYNO_CONVEXMESH_H

#include "Geoms/Geom.h"
#include "Engine/DynoSetData.h"

/* gameapi/DynoSDK/Geoms/ConvexMesh.cpp: a convex hull from the level's physics data. Not
 * decompiled yet: only the size, for CreateShape. */
struct ConvexMesh : DynoMem<ConvexMesh> {
    char Layout[0x60];

    ConvexMesh(dynoConvexMesh &Mesh);
};

#endif
