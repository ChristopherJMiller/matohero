#ifndef DYNO_GEOMETRYFUNCS_H
#define DYNO_GEOMETRYFUNCS_H

#include "VuVec.h"

/* gameapi/DynoSDK/Toolkit/GeometryFuncs.cpp. */

/* The ray's entry distance into the box, or a negative number for a miss (0x5af520). */
float RayCastAABB(VuVec &Min, VuVec &Max, VuVec &Origin, VuVec &Dir);

/* The ray's distance to the triangle and its normal (0x5af360). */
float RayCastTri(VuVec &A, VuVec &B, VuVec &C, VuVec &Origin, VuVec &Dir, VuVec &Normal);

#endif
