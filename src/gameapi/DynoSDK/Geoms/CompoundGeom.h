#ifndef DYNO_COMPOUNDGEOM_H
#define DYNO_COMPOUNDGEOM_H

#include "Geoms/Geom.h"

/* gameapi/DynoSDK/Geoms/CompoundGeom.cpp: several shapes acting as one. Not decompiled
 * yet: only the size and the calls CreateShape makes. */
struct CompoundGeom : DynoMem<CompoundGeom> {
    char Layout[0x40];

    CompoundGeom(int MaxChildren);
    void AddChild(Geom *Child);
    void AddChild(Geom *Child, VuMtx &Offset);
};

#endif
