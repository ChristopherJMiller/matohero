#ifndef DYNO_CAPSULEGEOM_H
#define DYNO_CAPSULEGEOM_H

#include "Geoms/Geom.h"

#ifndef DYNO_CTOR_ATTR
#define DYNO_CTOR_ATTR
#endif

/* gameapi/DynoSDK/Geoms/CapsuleGeom.cpp: a capsule along the transform's Y axis. HalfLength
 * is the distance from the centre to each end sphere's centre. PS2 names; the PC layout is
 * 0x4 shorter than the PS2's (no padding word before HalfLength). */
// VTABLE: BIONICLE 0x5f1048
struct CapsuleGeom : GjkConvex, DynoMem<CapsuleGeom> {
    float HalfLength;
    float Radius;
    float SqrRadius;
    float radius;
    float sqrradius;

    // FUNCTION: BIONICLE 0x5aa7b0
    DYNO_CTOR_ATTR CapsuleGeom(float SphereRadius, float Length) {
        Radius = SphereRadius;
        SqrRadius = SphereRadius * SphereRadius;
        Type = CAPSULE;
        HalfLength = Length * 0.5f;
    }
    virtual void UpdateMinMax();
    virtual void GetMinMax(VuVec &min, VuVec &max);
    virtual void Render();
    virtual bool RayCast(DynoRay &R, RayResult &Result, RayFlags Flags);
    virtual Geom *Clone();
    virtual float Volume();
    virtual void GetInertiaTensor(float Mass, VuMtx &I);
    virtual float GetRadius();
    virtual VuVec SupportPoint(VuVec &v);
    virtual void SupportFeature(VuVec &Normal, GjkFeature &Feature);
};
DYNO_SIZE32(CapsuleGeom, 0x34);

#endif
