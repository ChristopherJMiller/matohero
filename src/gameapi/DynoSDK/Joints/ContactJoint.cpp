extern "C" {
#include "nuvec.h"
}
#include <float.h>
#include "Joints/ContactJoint.h"
#include "Joints/Constraint.h"
#include "Engine/Island.h"
#include "Entities/RigidBody.h"
#include "Engine/RigidMass.h"

/* A contact point as a constraint: a non-penetration row and two friction rows (PS2:
 * gameapi/DynoSDK/Joints/ContactJoint.cpp). */

// FUNCTION: BIONICLE 0x5b45a0
ContactJoint::ContactJoint(RigidBody *A, RigidBody *B, float Friction, unsigned int hash) {
    BodyA = A ? A->MyRigidMass : 0;
    BodyB = B ? B->MyRigidMass : 0;
    Normal.w = Friction;
    Hash = hash;
    Lamda[0] = 0.0f;
    Lamda[1] = 0.0f;
    Lamda[2] = 0.0f;
}

// FUNCTION: BIONICLE 0x5b40b0
void ContactJoint::Update(VuVec &P, VuVec &N, float Depth) {
    Point = P;
    Normal.x = N.x;
    Normal.y = N.y;
    Normal.z = N.z;
    Point.w = Depth;
    if (Depth < 0.0f) {
        Point.w = 0.0f;
    }
    if (Point.w > 0.1f) {
        Point.w = 0.1f;
    }
}

// FUNCTION: BIONICLE 0x5b4120
int ContactJoint::AddConstraints(Constraint *C) {
    VuVec Pt;
    Pt = Point;
    float Depth = Point.w;
    VuVec P2 = Pt + Normal * Depth;
    VuVec RA;
    VuVec R = P2;
    if (BodyA) {
        R = Pt - BodyA->WorldCom;
        RA = R;
    }
    VuVec RB;
    if (BodyB) {
        R = P2 - BodyB->WorldCom;
        RB = R;
    }
    Joint::PlaneSpace(Normal, P2, R);
    float Slop = Point.w - 0.02f;
    if (Slop < 0.0f) {
        Slop = 0.0f;
    }
    C[0].Body1 = BodyA;
    C[0].Body2 = BodyB;
    C[0].J1l = Normal;
    C[0].J2l = -Normal;
    NuVecCross((NUVEC *)&C[0].J1a, (NUVEC *)&Normal, (NUVEC *)&RA);
    NuVecCross((NUVEC *)&C[0].J2a, (NUVEC *)&RB, (NUVEC *)&Normal);
    C[0].c = 0.5f * Slop;
    C[0].friction() = Normal.w;
    C[0].lo() = 0.0f;
    C[0].hi() = FLT_MAX;
    C[0].Dependency = 0;
    C[0].Lamda = Lamda[0];

    C[1].Body1 = BodyA;
    C[1].Body2 = BodyB;
    C[1].J1l = P2;
    NuVecCross((NUVEC *)&C[1].J1a, (NUVEC *)&C[1].J1l, (NUVEC *)&RA);
    C[1].J2l = -P2;
    NuVecCross((NUVEC *)&C[1].J2a, (NUVEC *)&C[1].J2l, (NUVEC *)&RB);
    C[1].Dependency = &C[0];
    C[1].Lamda = Lamda[1];
    C[1].c = 0.0f;
    C[1].friction() = Normal.w;
    C[1].hi() = FLT_MAX;
    C[1].lo() = -FLT_MAX;

    C[2].Body1 = BodyA;
    C[2].Body2 = BodyB;
    C[2].J1l = R;
    NuVecCross((NUVEC *)&C[2].J1a, (NUVEC *)&C[2].J1l, (NUVEC *)&RA);
    C[2].J2l = -R;
    NuVecCross((NUVEC *)&C[2].J2a, (NUVEC *)&C[2].J2l, (NUVEC *)&RB);
    C[2].Dependency = &C[0];
    C[2].Lamda = Lamda[2];
    C[2].c = 0.0f;
    C[2].friction() = Normal.w;
    C[2].hi() = FLT_MAX;
    C[2].lo() = -FLT_MAX;
    return 3;
}
