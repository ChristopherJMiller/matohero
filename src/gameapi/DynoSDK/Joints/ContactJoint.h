#ifndef DYNO_CONTACTJOINT_H
#define DYNO_CONTACTJOINT_H

#include "VuVec.h"
#include "Toolkit/ListNode.h"
#include "Toolkit/Memory.h"

struct RigidBody;
struct RigidMass;
struct Constraint;

/* gameapi/DynoSDK/Joints/ContactJoint.cpp: one contact point between two bodies, kept from
 * frame to frame by its hash (PS2 names). Point's w holds the penetration depth and
 * Normal's w the friction coefficient. */
struct ContactJoint : ListNode<ContactJoint>, DynoMem<ContactJoint> {
    RigidMass *BodyA;
    RigidMass *BodyB;
    VuVec Point;
    VuVec Normal;
    float Lamda[3];
    unsigned int Hash;

    ContactJoint(RigidBody *A, RigidBody *B, float Friction, unsigned int hash);
    void Update(VuVec &P, VuVec &N, float Depth);
    int AddConstraints(Constraint *C);
};
DYNO_SIZE32(ContactJoint, 0x40);

#endif
