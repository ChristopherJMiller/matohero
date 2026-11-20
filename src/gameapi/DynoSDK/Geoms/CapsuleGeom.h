#ifndef DYNO_CAPSULEGEOM_H
#define DYNO_CAPSULEGEOM_H

#include "Geoms/Geom.h"

/* gameapi/DynoSDK/Geoms/CapsuleGeom.cpp: a capsule. Not decompiled yet: only the size, for
 * CreateShape. */
struct CapsuleGeom : DynoMem<CapsuleGeom> {
    char Layout[0x40];

    CapsuleGeom(float Radius, float Length);
};

#endif
