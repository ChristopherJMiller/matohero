extern "C" {
#include "nuvec.h"
}
#include <float.h>
#include "Joints/BallJoint.h"
#include "Entities/RigidBody.h"
#include "Engine/RigidMass.h"
#include "Toolkit/DynoDraw.h"

/* A point joint: the two anchors are kept together (PS2: gameapi/DynoSDK/Joints/
 * BallJoint.cpp). */

// FUNCTION: BIONICLE 0x5ad670
BallJoint::BallJoint(RigidBody *A, RigidBody *B, VuVec &Point) {
    Enabled = false;
    Body1 = 0;
    Body2 = 0;
    Erp = 0.5f;
    Lamdas.Set(0.0f, 0.0f, 0.0f);
    ConnectBodies(A, B, Point);
}

// FUNCTION: BIONICLE 0x5ad0e0
void BallJoint::ConnectBodies(RigidBody *A, RigidBody *B, VuVec &Point) {
    Body1 = A;
    Body2 = B;
    if (A) {
        A->SleepCounter = -1;
    }
    if (B) {
        B->SleepCounter = -1;
    }
    Wp2 = Point;
    Wp1 = Wp2;
    r1.Set(0.0f, 0.0f, 0.0f);
    r2.Set(0.0f, 0.0f, 0.0f);
    if (Body1) {
        r1 = Point - *(VuVec *)Body1->MyRigidMass;
        NuVecInvMtxRotate((NUVEC *)&r1, (NUVEC *)&r1, (NUMTX *)&Body1->GetTransform());
    }
    if (Body2) {
        r2 = Point - *(VuVec *)Body2->MyRigidMass;
        NuVecInvMtxRotate((NUVEC *)&r2, (NUVEC *)&r2, (NUMTX *)&Body2->GetTransform());
    }
    Enabled = true;
}

// FUNCTION: BIONICLE 0x5ad0a0
void BallJoint::GetLamdas(Constraint *C) {
    float *L = &Lamdas.x;
    L[0] = C[ConstraintIndex].Lamda;
    L[1] = C[ConstraintIndex + 1].Lamda;
    L[2] = C[ConstraintIndex + 2].Lamda;
}

// FUNCTION: BIONICLE 0x5ad260
void BallJoint::Render() {
    RenderPoint(Wp1, 0.2f, 0xff0000ff);
    RenderPoint(Wp2, 0.2f, 0xff0000ff);
    RenderLine(Wp1, Wp2, 0xff0000ff);
    if (Body1) {
        RenderLine(Wp1, *(VuVec *)Body1->MyRigidMass, 0xffffffff);
    }
    if (Body2) {
        RenderLine(Wp2, *(VuVec *)Body2->MyRigidMass, 0xffffffff);
    }
}

static __forceinline VuVec SubFwd(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

// FUNCTION: BIONICLE 0x5ad2d0
void BallJoint::AddConstraints(Constraint *C) {
    VuVec R1;
    VuVec R2;
    if (Body1) {
        VuMtx &T = Body1->GetTransform();
        R1.z = T.m[0][2] * r1.x + T.m[2][2] * r1.z + T.m[1][2] * r1.y;
        R1.x = T.m[2][0] * r1.z + T.m[1][0] * r1.y + r1.x * T.m[0][0];
        R1.y = T.m[0][1] * r1.x + T.m[2][1] * r1.z + T.m[1][1] * r1.y;
        Wp1 = R1 + Body1->MyRigidMass->WorldCom;
    }
    if (Body2) {
        VuMtx &T = Body2->GetTransform();
        R2.z = T.m[0][2] * r2.x + T.m[2][2] * r2.z + T.m[1][2] * r2.y;
        R2.x = T.m[2][0] * r2.z + T.m[1][0] * r2.y + T.m[0][0] * r2.x;
        R2.y = T.m[0][1] * r2.x + T.m[2][1] * r2.z + T.m[1][1] * r2.y;
        Wp2 = R2 + Body2->MyRigidMass->WorldCom;
    }
    VuVec d = SubFwd(Wp2, Wp1);
    RigidMass *M1 = Body1 ? Body1->MyRigidMass : 0;
    RigidMass *M2 = Body2 ? Body2->MyRigidMass : 0;

    C[0].J1l.Set(1.0f, 0.0f, 0.0f);
    C[0].J1a.Set(0.0f, -R1.z, R1.y);
    C[0].J2l.Set(-1.0f, 0.0f, 0.0f);
    C[0].J2a.Set(0.0f, R2.z, -R2.y);
    C[0].Body1 = M1;
    C[0].Body2 = M2;
    C[0].c = d.x * Erp;
    C[0].Lamda = Lamdas.x;
    C[0].Dependency = 0;
    C[0].hi() = FLT_MAX;
    C[0].lo() = -FLT_MAX;

    C[1].J1l.Set(0.0f, 1.0f, 0.0f);
    C[1].J1a.Set(R1.z, 0.0f, -R1.x);
    C[1].J2l.Set(0.0f, -1.0f, 0.0f);
    C[1].J2a.Set(-R2.z, 0.0f, R2.x);
    C[1].Body1 = M1;
    C[1].Body2 = M2;
    C[1].c = d.y * Erp;
    C[1].Lamda = Lamdas.y;
    C[1].Dependency = 0;
    C[1].hi() = FLT_MAX;
    C[1].lo() = -FLT_MAX;

    C[2].J1l.Set(0.0f, 0.0f, 1.0f);
    C[2].J1a.Set(-R1.y, R1.x, 0.0f);
    C[2].J2l.Set(0.0f, 0.0f, -1.0f);
    C[2].J2a.Set(R2.y, -R2.x, 0.0f);
    C[2].Body1 = M1;
    C[2].Body2 = M2;
    C[2].c = d.z * Erp;
    C[2].Lamda = Lamdas.z;
    C[2].Dependency = 0;
    C[2].hi() = FLT_MAX;
    C[2].lo() = -FLT_MAX;
    NumConstraints = 3;
}
