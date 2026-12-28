#ifndef DYNO_HINGEJOINT_H
#define DYNO_HINGEJOINT_H

#include "Entities/RigidBody.h"
#include "Engine/Island.h"
#include "Joints/Constraint.h"

/* gameapi/DynoSDK/Joints/HingeJoint.cpp: an axis joint (PS2 names). The axes are in each
 * body's space, the levers are the anchor's offsets from each body. */
// VTABLE: BIONICLE 0x5f11ac
struct HingeJoint : Joint, DynoMem<HingeJoint> {
    VuVec HingeAxisA;
    VuVec HingeAxisB;
    VuVec HingeLeverA;
    VuVec HingeLeverB;
    float Lamdas[5];
    float LinearErp;
    float AngularErp;

    HingeJoint(RigidBody *A, RigidBody *B, VuVec &Point, VuVec &Axis);
    void ConnectBodies(RigidBody *A, RigidBody *B, VuVec &Point, VuVec &Axis);
    virtual void Render();
    virtual void AddConstraints(Constraint *C);
    virtual void GetLamdas(Constraint *C);
};
DYNO_SIZE32(HingeJoint, 0x80);

#endif
