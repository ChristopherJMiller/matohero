#ifndef DYNO_BALLJOINT_H
#define DYNO_BALLJOINT_H

#include "Entities/RigidBody.h"
#include "Engine/Island.h"
#include "Joints/Constraint.h"

/* gameapi/DynoSDK/Joints/BallJoint.cpp: a point joint (PS2 names). r1 and r2 are the
 * anchor in each body's space, Wp1 and Wp2 the same points in the world. */
// VTABLE: BIONICLE 0x5f11a0
struct BallJoint : Joint, DynoMem<BallJoint> {
    VuVec r1;
    VuVec r2;
    VuVec Wp1;
    VuVec Wp2;
    float Erp;
    VuVec Lamdas;

    BallJoint(RigidBody *A, RigidBody *B, VuVec &Point);
    void ConnectBodies(RigidBody *A, RigidBody *B, VuVec &Point);
    virtual void Render();
    virtual void AddConstraints(Constraint *C);
    virtual void GetLamdas(Constraint *C);
};
DYNO_SIZE32(BallJoint, 0x80);

#endif
