#ifndef DYNO_ELLIPSEGEOM_H
#define DYNO_ELLIPSEGEOM_H

#include "Geoms/Geom.h"
#include "Geoms/SphereGeom.h"

/* gameapi/DynoSDK/Geoms/EllipseGeom.cpp: an ellipsoid squashed along Y. Not decompiled yet:
 * only the size, for DynoScene::CreateEllipseY. */
/* (Its pool `operator delete` is SphereGeom's: same size class, folded by the linker.) */
struct EllipseGeom : DynoMem<SphereGeom> {
    char Layout[0x30];

    EllipseGeom(float Radius, float YScale);
};

#endif
