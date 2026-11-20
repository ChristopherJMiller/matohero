#ifndef DYNO_HINGEJOINT_H
#define DYNO_HINGEJOINT_H

#include "Entities/RigidBody.h"

/* gameapi/DynoSDK/Joints/HingeJoint.cpp: an axis joint. Not decompiled yet: only the size,
 * for LoadFromDynoBlock2. Callers cast it to a Joint. */
struct HingeJoint : DynoMem<HingeJoint> {
    char Layout[0x80];

    HingeJoint(RigidBody *A, RigidBody *B, VuVec &Point, VuVec &Axis);
};

#endif
