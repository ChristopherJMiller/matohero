#ifndef DYNO_CONTACTSHAPES_H
#define DYNO_CONTACTSHAPES_H

#include "Geoms/SphereGeom.h"

/* An ellipsoid squashed along Y, seen as the contact code reads it (EllipseGeom.cpp is the
 * Geoms unit's): the sphere's radius, then the Y scale at 0x2c. */
struct EllipseView : SphereGeom {
    float Unknown28;
    float YScale;
};

/* A capsule along its Y axis, seen as the contact code reads it (CapsuleGeom.cpp is the
 * Geoms unit's): the half-length at 0x20, then the radius. */
struct CapsuleView : GjkConvex {
    float HalfLength;
    float Radius;
};

#endif
