#ifndef DYNO_GJKCONVEX_H
#define DYNO_GJKCONVEX_H

#include "Geoms/Geom.h"

#ifndef DYNO_CTOR_ATTR
#define DYNO_CTOR_ATTR
#endif

/* gameapi/DynoSDK/Gjk/GjkConvex.cpp: the Minkowski difference A - B of two convex shapes,
 * a shape in its own right (TimeOfImpact builds one on the stack). */
// VTABLE: BIONICLE 0x5f0ff0
struct MinkowskiDiff : GjkConvex {
    GjkConvex *ConvexA;
    GjkConvex *ConvexB;

    MinkowskiDiff(GjkConvex *a, GjkConvex *b) {
        ConvexA = a;
        ConvexB = b;
    }
    virtual VuVec SupportPoint(VuVec &v);
};

#endif
