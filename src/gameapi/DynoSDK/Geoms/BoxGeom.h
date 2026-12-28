#ifndef DYNO_BOXGEOM_H
#define DYNO_BOXGEOM_H

#include "Geoms/Geom.h"

#ifndef DYNO_CTOR_ATTR
#define DYNO_CTOR_ATTR
#endif

/* gameapi/DynoSDK/Geoms/BoxGeom.cpp: a box about the transform's position. Extents are the
 * half-sizes; Radius is the world-space half-size (the extents rotated and made positive)
 * that UpdateMinMax keeps. PS2 names; the PC layout is 0x10 shorter. */
// VTABLE: BIONICLE 0x5f0ed0
struct BoxGeom : GjkConvex, DynoMem<BoxGeom> {
    VuVec Extents;
    VuVec Radius;
    float extents[3];

    // FUNCTION: BIONICLE 0x59fe20
    DYNO_CTOR_ATTR BoxGeom(const VuVec &e) {
        Type = BOX;
        Extents.x = e.x;
        Extents.y = e.y;
        Extents.z = e.z;
    }
    void InitBox(const VuVec &e);
    void GetExtents(VuVec &e) {
        e.x = Extents.x;
        e.y = Extents.y;
        e.z = Extents.z;
    }
    virtual ~BoxGeom();
    virtual void UpdateMinMax();
    virtual void GetMinMax(VuVec &min, VuVec &max);
    virtual void Render();
    virtual float SqrDistance(VuVec &Point, VuVec &ClosestPoint, float MaxSqrDist);
    virtual bool RayCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual bool EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual Geom *Clone();
    virtual float Volume();
    virtual void GetInertiaTensor(float Mass, VuMtx &I);
    virtual VuVec SupportPoint(VuVec &v);
    virtual void SupportFeature(VuVec &Normal, GjkFeature &Feature);
};
DYNO_SIZE32(BoxGeom, 0x50);

#endif
