#ifndef DYNO_COLLIDER_H
#define DYNO_COLLIDER_H

#include "VuVec.h"
#include "Toolkit/Memory.h"

/* gameapi/DynoSDK/Engine/Collider.cpp: a geom's entry in the broad phase. Only what the
 * geoms call so far. */
struct Collider {
    void SetMinMax(VuVec &Min, VuVec &Max);
};

#endif
