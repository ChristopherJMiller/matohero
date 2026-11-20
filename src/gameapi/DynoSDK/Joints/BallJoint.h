#ifndef DYNO_BALLJOINT_H
#define DYNO_BALLJOINT_H

#include "Entities/RigidBody.h"

/* gameapi/DynoSDK/Joints/BallJoint.cpp: a point joint. Not decompiled yet: only the size
 * (a Joint, 0x20 bytes, and more), for LoadFromDynoBlock2. Callers cast it to a Joint. */
struct BallJoint : DynoMem<BallJoint> {
    char Layout[0x80];

    BallJoint(RigidBody *A, RigidBody *B, VuVec &Point);
};

#endif
