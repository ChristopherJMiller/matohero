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

#endif
