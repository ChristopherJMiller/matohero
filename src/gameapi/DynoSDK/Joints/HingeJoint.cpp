extern "C" {
#include "nuvec.h"
}
#include <float.h>
#include "Joints/HingeJoint.h"
#include "Entities/RigidBody.h"
#include "Engine/RigidMass.h"

static __forceinline VuVec SubFwd(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

/* An axis joint: a ball joint at the anchor that also keeps the two bodies' axes together
 * (PS2: gameapi/DynoSDK/Joints/HingeJoint.cpp). */

// FUNCTION: BIONICLE 0x5ae1a0
HingeJoint::HingeJoint(RigidBody *A, RigidBody *B, VuVec &Point, VuVec &Axis) {
    LinearErp = 1.5f;
    AngularErp = 0.8f;
    NumConstraints = 5;
    Lamdas[0] = 0.0f;
    Lamdas[1] = 0.0f;
    Lamdas[2] = 0.0f;
    Lamdas[3] = 0.0f;
    Lamdas[4] = 0.0f;
    ConnectBodies(A, B, Point, Axis);
}

// FUNCTION: BIONICLE 0x5ad800
void HingeJoint::ConnectBodies(RigidBody *A, RigidBody *B, VuVec &Point, VuVec &Axis) {
    Body1 = A;
    Body2 = B;
    VuVec N = Axis;
    NuVecNorm((NUVEC *)&N, (NUVEC *)&N);
    HingeAxisA.x = N.x;
    HingeAxisA.y = N.y;
    HingeAxisA.z = N.z;
    HingeAxisA.w = 1.0f;
    HingeAxisB.x = N.x;
    HingeAxisB.y = N.y;
    HingeAxisB.z = N.z;
    HingeAxisB.w = 1.0f;
    HingeLeverA = Point;
    HingeLeverB = Point;
    N.w = 1.0f;
    if (A) {
        NuVecInvMtxRotate((NUVEC *)&HingeAxisA, (NUVEC *)&N, (NUMTX *)&A->GetTransform());
        HingeLeverA = Point - *(VuVec *)A->MyRigidMass;
        NuVecInvMtxRotate((NUVEC *)&HingeLeverA, (NUVEC *)&HingeLeverA, (NUMTX *)&A->GetTransform());
    }
    if (B) {
        NuVecInvMtxRotate((NUVEC *)&HingeAxisB, (NUVEC *)&N, (NUMTX *)&B->GetTransform());
        HingeLeverB = Point - *(VuVec *)B->MyRigidMass;
        NuVecInvMtxRotate((NUVEC *)&HingeLeverB, (NUVEC *)&HingeLeverB, (NUMTX *)&B->GetTransform());
    }
    Lamdas[0] = 0.0f;
    Lamdas[1] = 0.0f;
    Lamdas[2] = 0.0f;
    Lamdas[3] = 0.0f;
    Lamdas[4] = 0.0f;
    Enabled = true;
}

/* Empty: folded into 0x5af030 (NuEmptyFolded). */
void HingeJoint::Render() {
}

// FUNCTION: BIONICLE 0x5ad7b0
void HingeJoint::GetLamdas(Constraint *C) {
    Constraint *Base = &C[ConstraintIndex];
    Lamdas[0] = Base[0].Lamda;
    Lamdas[1] = Base[1].Lamda;
    Lamdas[2] = Base[2].Lamda;
    Lamdas[3] = Base[3].Lamda * 0.5f;
    Lamdas[4] = Base[4].Lamda * 0.5f;
}

// FUNCTION: BIONICLE 0x5ada00
void HingeJoint::AddConstraints(Constraint *C) {
    VuVec AxisA = HingeAxisA;
    VuVec AxisB = HingeAxisB;
    VuVec LeverA = HingeLeverA;
    VuVec LeverB = HingeLeverB;
    VuVec R1;
    VuVec R2;
    VuVec Diff;
    if (Body1) {
        VuMtx *T = &Body1->GetTransform();
        R1.z = T->m[2][2] * HingeLeverA.z + T->m[1][2] * HingeLeverA.y + T->m[0][2] * HingeLeverA.x;
        R1.x = T->m[2][0] * HingeLeverA.z + T->m[1][0] * HingeLeverA.y + HingeLeverA.x * T->m[0][0];
        R1.y = T->m[2][1] * HingeLeverA.z + T->m[1][1] * HingeLeverA.y + T->m[0][1] * HingeLeverA.x;
        T = &Body1->GetTransform();
        AxisA.x = T->m[2][0] * HingeAxisA.z + T->m[1][0] * HingeAxisA.y + T->m[0][0] * HingeAxisA.x;
        AxisA.y = T->m[0][1] * HingeAxisA.x + T->m[2][1] * HingeAxisA.z + T->m[1][1] * HingeAxisA.y;
        AxisA.z = T->m[0][2] * HingeAxisA.x + T->m[2][2] * HingeAxisA.z + T->m[1][2] * HingeAxisA.y;
        VuVec *Com = &Body1->MyRigidMass->WorldCom;
        VuVec W1 = R1.AddFwd(*Com);
        LeverA = W1;
        Diff = W1;
    }
    float Bz = LeverB.z;
    if (Body2) {
        VuMtx *T = &Body2->GetTransform();
        R2.z = T->m[0][2] * HingeLeverB.x + T->m[2][2] * HingeLeverB.z + T->m[1][2] * HingeLeverB.y;
        R2.x = T->m[2][0] * HingeLeverB.z + T->m[1][0] * HingeLeverB.y + T->m[0][0] * HingeLeverB.x;
        R2.y = T->m[0][1] * HingeLeverB.x + T->m[2][1] * HingeLeverB.z + T->m[1][1] * HingeLeverB.y;
        T = &Body2->GetTransform();
        AxisB.x = T->m[2][0] * HingeAxisB.z + T->m[1][0] * HingeAxisB.y + T->m[0][0] * HingeAxisB.x;
        AxisB.y = T->m[0][1] * HingeAxisB.x + T->m[2][1] * HingeAxisB.z + T->m[1][1] * HingeAxisB.y;
        AxisB.z = T->m[0][2] * HingeAxisB.x + T->m[2][2] * HingeAxisB.z + T->m[1][2] * HingeAxisB.y;
        VuVec *Com = &Body2->MyRigidMass->WorldCom;
        VuVec W2 = R2.AddFwd(*Com);
        LeverB = W2;
        Bz = W2.z;
    }
    Diff = SubFwd(LeverB, LeverA);
    VuVec Cross;
    NuVecCross((NUVEC *)&Cross, (NUVEC *)&AxisA, (NUVEC *)&AxisB);
    LinearErp = 0.3f;
    AngularErp = 0.5f;
    Joint::PlaneSpace(AxisA, LeverB, LeverA);
    RigidMass *M1 = Body1 ? Body1->MyRigidMass : 0;
    RigidMass *M2 = Body2 ? Body2->MyRigidMass : 0;

    C[0].J1l.Set(1.0f, 0.0f, 0.0f);
    C[0].J1a.Set(0.0f, -R1.z, R1.y);
    C[0].J2l.Set(-1.0f, 0.0f, 0.0f);
    C[0].J2a.Set(0.0f, R2.z, -R2.y);
    C[0].c = Diff.x * LinearErp;

    C[1].J1l.Set(0.0f, 1.0f, 0.0f);
    C[1].J1a.Set(R1.z, 0.0f, -R1.x);
    C[1].J2l.Set(0.0f, -1.0f, 0.0f);
    C[1].J2a.Set(-R2.z, 0.0f, R2.x);
    C[1].c = Diff.y * LinearErp;

    C[2].J1l.Set(0.0f, 0.0f, 1.0f);
    C[2].J1a.Set(-R1.y, R1.x, 0.0f);
    C[2].J2l.Set(0.0f, 0.0f, -1.0f);
    C[2].J2a.Set(R2.y, -R2.x, 0.0f);
    C[2].c = Diff.z * LinearErp;

    C[3].J1l.Set(0.0f, 0.0f, 0.0f);
    C[3].J1a = LeverB;
    C[3].J2l.Set(0.0f, 0.0f, 0.0f);
    C[3].J2a = -LeverB;
    C[3].c = -((Cross.y * LeverB.y + Cross.z * LeverB.z + Cross.x * LeverB.x) * AngularErp);

    C[4].J1l.Set(0.0f, 0.0f, 0.0f);
    C[4].J1a = LeverA;
    C[4].J2l.Set(0.0f, 0.0f, 0.0f);
    C[4].J2a = -LeverA;
    C[4].c = -((LeverA.y * Cross.y + LeverA.z * Cross.z + LeverA.x * Cross.x) * AngularErp);

    for (int i = 0; i < 5; i++) {
        C[i].Body1 = M1;
        C[i].Body2 = M2;
        C[i].hi() = FLT_MAX;
        C[i].lo() = -FLT_MAX;
        C[i].Dependency = 0;
        C[i].Lamda = Lamdas[i];
    }
    NumConstraints = 5;
}
