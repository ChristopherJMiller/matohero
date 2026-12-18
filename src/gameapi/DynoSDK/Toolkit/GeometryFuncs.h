#ifndef DYNO_GEOMETRYFUNCS_H
#define DYNO_GEOMETRYFUNCS_H

#include "VuVec.h"

/* gameapi/DynoSDK/Toolkit/GeometryFuncs.cpp. */

/* The ray's entry distance into the box, or a negative number for a miss (0x5af520). */
float RayCastAABB(VuVec &Min, VuVec &Max, VuVec &Origin, VuVec &Dir);

/* The ray's distance to the triangle and its normal (0x5af360). */
float RayCastTri(VuVec &A, VuVec &B, VuVec &C, VuVec &Origin, VuVec &Dir, VuVec &Normal);

/* The ray's distance to a sphere (0x5af0c0): Origin and Direction are the ray, the sphere is at
 * SpherePos; a miss is -FLT_MAX. */
float RayCastSphere(VuVec &Origin, VuVec &Direction, VuVec &SpherePos, float Radius);

/* The ray's distance to a capsule from C0 to C1 (0x5af1d0). */
float RayCastCapsule(VuVec &Origin, VuVec &Norm, VuVec &C0, VuVec &C1, float Radius);

/* The point of the segment A-B nearest to P (0x5af630). */
void ClosestPointOnLine(VuVec &P, VuVec &A, VuVec &B, VuVec &Out);

#endif
