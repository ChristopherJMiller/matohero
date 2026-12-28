#ifndef DYNO_COLLIDER_H
#define DYNO_COLLIDER_H

#include "VuVec.h"
#include "Toolkit/Memory.h"

/* gameapi/DynoSDK/Engine/Collider.cpp: a geom's entry in the broad phase. */
struct Geom;

struct Collider : DynoMem<Collider> {
    Geom *Shape;
    struct BroadPhase *Scene;
    short PointIndex[3][2];
    short Counter;

    Collider(Geom *Shape);
    void SetMinMax(VuVec &Min, VuVec &Max);
    void GetMinMax(VuVec &Min, VuVec &Max);
    void Render();
};
DYNO_SIZE32(Collider, 0x18);

#endif
