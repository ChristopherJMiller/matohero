#ifndef DYNO_ELLIPSEGEOM_H
#define DYNO_ELLIPSEGEOM_H

#include "Geoms/Geom.h"
#include "Geoms/SphereGeom.h"

/* gameapi/DynoSDK/Geoms/EllipseGeom.cpp: an ellipsoid squashed along Y. PS2 names; the PC
 * layout is 0x10 shorter than the PS2's. */
/* (Its pool `operator delete` is SphereGeom's: same size class, folded by the linker, and
 * so is its scalar deleting destructor, 0x59f120.) */
// VTABLE: BIONICLE 0x5f10a8
struct EllipseGeom : GjkConvex, DynoMem<SphereGeom> {
    float Radius;
    float SqrRadius;
    int Smoothing;
    float YScale;

    EllipseGeom(float SphereRadius, float Yscale);
    virtual void UpdateMinMax();
    virtual void GetMinMax(VuVec &min, VuVec &max);
    virtual void Render();
    virtual bool RayCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual VuVec SupportPoint(VuVec &v);
    virtual void SupportFeature(VuVec &Normal, GjkFeature &Feature);
};
DYNO_SIZE32(EllipseGeom, 0x30);
/* Its pool `new` and `delete` are SphereGeom's, so where pointers are 8 bytes they count SphereGeom's i686 size
 * (Memory.h): the same 16-byte class as its own. */
typedef char
    DynoClass32Check_EllipseGeom[(DynoSize32<EllipseGeom>::value - 1) / 16 == (DynoSize32<SphereGeom>::value - 1) / 16
                                     ? 1
                                     : -1];

#endif
