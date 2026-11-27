extern "C" {
#include <math.h>
#include "numtx.h"
#include "nuquat.h"
#include "nuvec.h"
}
#include "Engine/RigidMass.h"
#include "Geoms/CompoundGeom.h"

/* A body's mass and motion state (PS2: gameapi/DynoSDK/Engine/RigidMass.cpp). The rotation
 * is a quaternion in a VuVec. The static helpers below are the PS2's inline VuMtx/VuQuat
 * methods (names ours). */

/* The inverse of a rigid transform: the 3x3 part transposed, the translation turned
 * about. */
// FUNCTION: BIONICLE 0x5a06f0
static void MtxInvertRigid(VuMtx *M, VuMtx *Out) {
    float tx = -M->m[3][0];
    float ty = -M->m[3][1];
    float tz = -M->m[3][2];
    float t = M->m[0][1];
    Out->m[0][1] = M->m[1][0];
    Out->m[1][0] = t;
    t = M->m[0][2];
    Out->m[0][2] = M->m[2][0];
    Out->m[2][0] = t;
    t = M->m[1][2];
    Out->m[1][2] = M->m[2][1];
    Out->m[2][1] = t;
    Out->m[0][0] = M->m[0][0];
    Out->m[1][1] = M->m[1][1];
    Out->m[2][2] = M->m[2][2];
    Out->m[2][3] = 0.0f;
    Out->m[1][3] = 0.0f;
    Out->m[0][3] = 0.0f;
    Out->m[3][3] = 1.0f;
    Out->m[3][0] = ty * Out->m[1][0] + tx * Out->m[0][0] + tz * Out->m[2][0];
    Out->m[3][1] = tx * Out->m[0][1] + t * tz + ty * Out->m[1][1];
    Out->m[3][2] = ty * Out->m[1][2] + tx * Out->m[0][2] + tz * Out->m[2][2];
}

/* The product of the quaternion w (a pure vector) and q, in Out. */
// FUNCTION: BIONICLE 0x5a0790
__inline void QuatMulPure(VuVec *Out, VuVec *w, VuVec *q) {
    VuVec t;
    t.x = w->x;
    t.y = w->y;
    t.z = w->z;
    t.w = w->w;
    NuVecCross((NUVEC *)Out, (NUVEC *)&t, (NUVEC *)q);
    VuVec u = *w * q->w;
    Out->x = u.x + Out->x;
    Out->y = u.y + Out->y;
    Out->z = u.z + Out->z;
    Out->w = -(w->x * q->x + q->y * w->y + q->z * w->z);
}

/* A += s * B, all four components. */
// FUNCTION: BIONICLE 0x5a0850
__inline void VecAddScaled(VuVec *A, VuVec *B, float s) {
    VuVec t = *B * s;
    A->x = t.x + A->x;
    A->y = t.y + A->y;
    A->z = t.z + A->z;
    A->w = s * B->w + A->w;
}

/* A unit quaternion to a rotation matrix. */
// FUNCTION: BIONICLE 0x5a08d0
__inline void QuatToMtx(VuVec *q, VuMtx *M) {
    float x2 = q->x + q->x;
    float y2 = q->y + q->y;
    float z2 = q->z + q->z;
    float xx = x2 * q->x;
    float xy = y2 * q->x;
    float xz = z2 * q->x;
    float yy = y2 * q->y;
    float yz = z2 * q->y;
    float zz = z2 * q->z;
    float wx = x2 * q->w;
    float wy = y2 * q->w;
    float wz = z2 * q->w;
    M->m[0][3] = 0.0f;
    M->m[0][0] = 1.0f - (yy + zz);
    M->m[0][1] = xy + wz;
    M->m[0][2] = xz - wy;
    M->m[1][3] = 0.0f;
    M->m[1][0] = xy - wz;
    M->m[1][1] = 1.0f - (xx + zz);
    M->m[1][2] = yz + wx;
    M->m[2][3] = 0.0f;
    M->m[2][0] = xz + wy;
    M->m[2][1] = yz - wx;
    M->m[2][2] = 1.0f - (xx + yy);
}

/* A rotation matrix to a quaternion. */
// FUNCTION: BIONICLE 0x5a09c0
__inline void MtxToQuat(VuMtx *M, VuVec *q) {
    float *m = &M->m[0][0];
    float *Q = &q->x;
    int next[3] = {1, 2, 0};
    float tr = m[10] + (m[0] + m[5]);
    if (tr > 0.0f) {
        float s = (float)sqrt(tr + 1.0f);
        q->w = 0.5f * s;
        s = 0.5f / s;
        q->x = (m[6] - m[9]) * s;
        q->y = (m[8] - m[2]) * s;
        q->z = (m[1] - m[4]) * s;
        return;
    }
    int i = 0;
    if (m[5] > m[0]) {
        i = 1;
    }
    if (m[10] > m[i * 5]) {
        i = 2;
    }
    int j = next[i];
    int k = next[j];
    float s = (float)sqrt((m[i * 5] - (m[k * 5] + m[j * 5])) + 1.0f);
    Q[i] = 0.5f * s;
    if (s != 0.0f) {
        s = 0.5f / s;
    }
    q->w = (m[k + j * 4] - m[j + k * 4]) * s;
    Q[j] = (m[i + j * 4] + m[j + i * 4]) * s;
    Q[k] = (m[i + k * 4] + m[k + i * 4]) * s;
}

// FUNCTION: BIONICLE 0x5a0af0
float RigidMass::GetMass() {
    return Mass;
}

// FUNCTION: BIONICLE 0x5a0b00
void RigidMass::SetMass(float kgmass) {
    Mass = kgmass;
    if (kgmass == 0.0f) {
        InverseMass = 0.0f;
    } else {
        InverseMass = 1.0f / kgmass;
    }
}

/* D += S in x, y and z. */
static __inline void Add3(VuVec &D, const VuVec &S) {
    D.x = S.x + D.x;
    D.y = S.y + D.y;
    D.z = S.z + D.z;
}

/* V *= s in x, y and z. */
static __inline void Scale3(VuVec *V, float s) {
    V->x = s * V->x;
    V->y = s * V->y;
    V->z = s * V->z;
}

/* D += T times the matrix W (as a row vector), in x, y and z. */
static __inline void AddRotated(VuVec *D, VuMtx *W, VuVec *T) {
    float z = W->m[2][2] * T->z + W->m[1][2] * T->y + W->m[0][2] * T->x;
    float x = W->m[2][0] * T->z + W->m[1][0] * T->y + W->m[0][0] * T->x;
    float y = W->m[2][1] * T->z + W->m[1][1] * T->y + W->m[0][1] * T->x;
    D->x = x + D->x;
    D->y = y + D->y;
    D->z = z + D->z;
}

/* The x, y and z of a vector. */
static __inline void Copy3(VuVec *To, VuVec &From) {
    To->x = From.x;
    To->y = From.y;
    To->z = From.z;
}

// FUNCTION: BIONICLE 0x5a0b40
void RigidMass::SetCentreOfMass(VuVec &Com) {
    Copy3(&LocalCom, Com);
}

/* 1/x, or 0 for 0. */
static __inline float SafeInverse(float x) {
    return x == 0.0f ? 0.0f : 1.0f / x;
}

// FUNCTION: BIONICLE 0x5a0b60
void RigidMass::SetInertia(float iXX, float iYY, float iZZ) {
    InverseInertia[0] = SafeInverse(iXX);
    InverseInertia[1] = SafeInverse(iYY);
    InverseInertia[2] = SafeInverse(iZZ);
    InverseInertia[3] = 0.0f;
    InverseInertia[4] = 0.0f;
    InverseInertia[5] = 0.0f;
}

// FUNCTION: BIONICLE 0x5a0c00
void RigidMass::SetBoxInertia(float mass, VuVec &Extents) {
    Mass = mass;
    InverseMass = SafeInverse(mass);
    float a = Extents.x + Extents.x;
    float b = Extents.y + Extents.y;
    float c = Extents.z + Extents.z;
    b = b * b;
    a = a * a;
    float k = mass * (1.0f / 12.0f);
    c = c * c;
    SetInertia((b + c) * k, (a + c) * k, (a + b) * k);
}

// FUNCTION: BIONICLE 0x5a0ca0
void RigidMass::SetSphereInertia(float mass, float Radius) {
    Mass = mass;
    InverseMass = SafeInverse(mass);
    float i = mass * Radius * Radius * 0.4f;
    SetInertia(i, i, i);
}

// FUNCTION: BIONICLE 0x5a0d00
void RigidMass::ApplyImpulseForce(VuVec &Force) {
    Add3(LinearVelocity, Force * InverseMass);
}

// FUNCTION: BIONICLE 0x5a0d70
void RigidMass::IntegrateVelocity(float dt) {
    Add3(LinearVelocity, NetForce * (dt * InverseMass));
    Scale3(&NetTorque, dt);
    AddRotated(&AngularVelocity, WorldInertia, &NetTorque);
    if (Damped) {
        AngularVelocity.x = AngularVelocity.x * 0.99f;
        AngularVelocity.y = AngularVelocity.y * 0.99f;
        AngularVelocity.z = AngularVelocity.z * 0.99f;
    }
    NetForce.x = 0.0f;
    NetForce.y = 0.0f;
    NetForce.z = 0.0f;
    NetForce.w = 1.0f;
    NetTorque.x = 0.0f;
    NetTorque.y = 0.0f;
    NetTorque.z = 0.0f;
    NetTorque.w = 1.0f;
}

// FUNCTION: BIONICLE 0x5a0ea0
void RigidMass::IntegratePosition(float dt) {
    Add3(LinearVelocity, NetForce * dt);
    Add3(AngularVelocity, NetTorque * dt);
    Add3(WorldCom, LinearVelocity * dt);
    VuVec dq;
    QuatMulPure(&dq, &AngularVelocity, &Rotation);
    VecAddScaled(&Rotation, &dq, dt * -0.5f);
    float inv = 1.0f / (float)sqrt(Rotation.w * Rotation.w + Rotation.z * Rotation.z + Rotation.y * Rotation.y +
                                   Rotation.x * Rotation.x);
    Rotation.x = inv * Rotation.x;
    Rotation.y = inv * Rotation.y;
    Rotation.z = inv * Rotation.z;
    Rotation.w = inv * Rotation.w;
    WorldInertia = 0;
    NetForce.x = 0.0f;
    NetForce.y = 0.0f;
    NetForce.z = 0.0f;
    NetForce.w = 1.0f;
    NetTorque.x = 0.0f;
    NetTorque.y = 0.0f;
    NetTorque.z = 0.0f;
    NetTorque.w = 1.0f;
}

// FUNCTION: BIONICLE 0x5a1070
void RigidMass::SetTransform(VuMtx *T) {
    MtxToQuat(T, &Rotation);
    float x = T->m[2][0] * LocalCom.z + T->m[1][0] * LocalCom.y + LocalCom.x * T->m[0][0];
    float y = T->m[2][1] * LocalCom.z + T->m[1][1] * LocalCom.y + T->m[0][1] * LocalCom.x;
    WorldCom.z = T->m[2][2] * LocalCom.z + T->m[1][2] * LocalCom.y + T->m[0][2] * LocalCom.x;
    WorldCom.x = x;
    WorldCom.y = y;
    WorldCom.x = x + T->m[3][0];
    WorldCom.y = y + T->m[3][1];
    WorldCom.z = T->m[3][2] + WorldCom.z;
}

// FUNCTION: BIONICLE 0x5a10f0
void RigidMass::GetTransform(VuMtx *T) {
    VuVec v;
    QuatToMtx(&Rotation, T);
    float x = T->m[0][0] * LocalCom.x + T->m[1][0] * LocalCom.y + T->m[2][0] * LocalCom.z;
    float y = T->m[0][1] * LocalCom.x + T->m[1][1] * LocalCom.y + T->m[2][1] * LocalCom.z;
    float z = T->m[0][2] * LocalCom.x + T->m[1][2] * LocalCom.y + T->m[2][2] * LocalCom.z;
    v.x = WorldCom.x - x;
    v.y = WorldCom.y - y;
    v.z = WorldCom.z - z;
    T->m[3][0] = v.x;
    T->m[3][1] = v.y;
    T->m[3][2] = v.z;
    T->m[3][3] = v.w;
}

// FUNCTION: BIONICLE 0x5a11c0
void RigidMass::Reset() {
    LinearVelocity.Set(0.0f, 0.0f, 0.0f);
    AngularVelocity.Set(0.0f, 0.0f, 0.0f);
    NetForce.Set(0.0f, 0.0f, 0.0f);
    NetTorque.Set(0.0f, 0.0f, 0.0f);
}

/* The product of two rotation matrices (a static helper of the PS2's VuMtx; the linker folded
 * this copy with the identical ones elsewhere, so the exe has it at 0x5aafe0). */
// FUNCTION: BIONICLE 0x5aafe0
static void MtxMul3(VuMtx *A, VuMtx *B, VuMtx *Out) {
    VuMtx R;
    R.m[0][0] = B->m[1][0] * A->m[0][1] + (A->m[0][2] * B->m[2][0] + A->m[0][0] * B->m[0][0]);
    R.m[0][1] = B->m[0][1] * A->m[0][0] + (B->m[1][1] * A->m[0][1] + A->m[0][2] * B->m[2][1]);
    R.m[0][2] = A->m[0][0] * B->m[0][2] + (B->m[1][2] * A->m[0][1] + B->m[2][2] * A->m[0][2]);
    R.m[1][0] = A->m[1][1] * B->m[1][0] + (A->m[1][0] * B->m[0][0] + A->m[1][2] * B->m[2][0]);
    R.m[1][1] = B->m[0][1] * A->m[1][0] + (A->m[1][1] * B->m[1][1] + A->m[1][2] * B->m[2][1]);
    R.m[1][2] = A->m[1][2] * B->m[2][2] + (A->m[1][0] * B->m[0][2] + A->m[1][1] * B->m[1][2]);
    R.m[2][0] = B->m[1][0] * A->m[2][1] + (A->m[2][0] * B->m[0][0] + A->m[2][2] * B->m[2][0]);
    R.m[2][1] = B->m[1][1] * A->m[2][1] + (B->m[0][1] * A->m[2][0] + A->m[2][2] * B->m[2][1]);
    R.m[2][2] = A->m[2][2] * B->m[2][2] + (A->m[2][0] * B->m[0][2] + B->m[1][2] * A->m[2][1]);
    R.m[0][3] = 0.0f;
    R.m[1][3] = 0.0f;
    R.m[2][3] = 0.0f;
    R.m[3][0] = 0.0f;
    R.m[3][1] = 0.0f;
    R.m[3][2] = 0.0f;
    R.m[3][3] = 1.0f;
    *Out = R;
}

// FUNCTION: BIONICLE 0x5a1200
void RigidMass::CalculateWorldInertia(VuMtx &WorldInertia) {
    VuMtx R;
    VuMtx Rt;
    VuMtx I;
    VuMtx Tmp;
    NuQuatToMtx((NUQUAT *)&Rotation, (NUMTX *)&R);
    I.m[0][0] = InverseInertia[0];
    I.m[0][1] = I.m[1][0] = InverseInertia[3];
    I.m[0][2] = I.m[2][0] = InverseInertia[4];
    I.m[1][1] = InverseInertia[1];
    I.m[1][2] = I.m[2][1] = InverseInertia[5];
    I.m[2][2] = InverseInertia[2];
    MtxInvertRigid(&R, &Rt);
    MtxMul3(&Rt, &I, &Tmp);
    MtxMul3(&Tmp, &R, &WorldInertia);
}

// FUNCTION: BIONICLE 0x5a12a0
void RigidMass::BodgeVelocities(VuMtx &OldT, VuMtx &NewT, float invdt) {
    VuVec *w = &AngularVelocity;
    LinearVelocity = (*(VuVec *)&NewT.m[3][0] - *(VuVec *)&OldT.m[3][0]) * invdt;
    NuVecCross((NUVEC *)w, (NUVEC *)&NewT, (NUVEC *)&OldT);
    if (0.0f == w->z * w->z + w->y * w->y + w->x * w->x) {
        NuVecCross((NUVEC *)w, (NUVEC *)&NewT.m[1][0], (NUVEC *)&OldT.m[1][0]);
        if (0.0f == w->z * w->z + w->y * w->y + w->x * w->x) {
            w->x = 0.0f;
            w->y = 0.0f;
            w->z = 0.0f;
            w->w = 1.0f;
        }
    }
    w->x = invdt * w->x;
    w->y = invdt * w->y;
    w->z = invdt * w->z;
}

// FUNCTION: BIONICLE 0x5a1400
void RigidMass::Initialise() {
    LinearVelocity.Set(0.0f, 0.0f, 0.0f);
    AngularVelocity.Set(0.0f, 0.0f, 0.0f);
    LocalCom.Set(0.0f, 0.0f, 0.0f);
    Damped = 1;
    WorldCom.Set(0.0f, 0.0f, 0.0f);
    Rotation.Set(0.0f, 0.0f, 0.0f);
    Mass = 0.0f;
    InverseMass = 0.0f;
    SetInertia(0.0f, 0.0f, 0.0f);
    WorldInertia = 0;
    NetForce.Set(0.0f, 0.0f, 0.0f);
    NetTorque.Set(0.0f, 0.0f, 0.0f);
}

// FUNCTION: BIONICLE 0x5a1480
void RigidMass::SetInertia(VuMtx &LocalInertia) {
    VuMtx Inv;
    NuMtxInvRSS((NUMTX *)&Inv, (NUMTX *)&LocalInertia);
    InverseInertia[0] = Inv.m[0][0];
    InverseInertia[1] = Inv.m[1][1];
    InverseInertia[2] = Inv.m[2][2];
    InverseInertia[3] = Inv.m[0][1];
    InverseInertia[4] = Inv.m[0][2];
    InverseInertia[5] = Inv.m[1][2];
    WorldInertia = 0;
}

// FUNCTION: BIONICLE 0x5a14f0
void RigidMass::ApplyImpulseForce(VuVec &Force, VuVec &WorldPoint) {
    VuVec Imp;
    VuVec r;
    VuMtx WI;

    Add3(LinearVelocity, Force * InverseMass);
    r.x = WorldPoint.x - WorldCom.x;
    r.y = WorldPoint.y - WorldCom.y;
    r.z = WorldPoint.z - WorldCom.z;
    NuVecCross((NUVEC *)&Imp, (NUVEC *)&Force, (NUVEC *)&r);
    CalculateWorldInertia(WI);
    VuVec a;
    a.z = Imp.x * WI.m[0][2] + Imp.y * WI.m[1][2] + Imp.z * WI.m[2][2];
    a.x = Imp.x * WI.m[0][0] + Imp.y * WI.m[1][0] + Imp.z * WI.m[2][0];
    a.y = Imp.x * WI.m[0][1] + Imp.y * WI.m[1][1] + Imp.z * WI.m[2][1];
    Add3(AngularVelocity, a);
}

// FUNCTION: BIONICLE 0x5a1610
void RigidMass::ApplyContactImpulse(VuVec &WorldPoint, VuVec &Normal, VuVec &Velocity, float PMass, float Restitution) {
    if (Mass != 0.0f) {
        float InvPMass;
        if (PMass == 0.0f) {
            InvPMass = 0.0f;
        } else {
            InvPMass = 1.0f / PMass;
        }
        float vn = -(Normal.x * Velocity.x + Velocity.y * Normal.y + Velocity.z * Normal.z);
        if (vn <= 0.0f) {
            VuMtx WI;
            VuVec r = WorldPoint - WorldCom;
            CalculateWorldInertia(WI);
            VuVec rn;
            NuVecCross((NUVEC *)&rn, (NUVEC *)&r, (NUVEC *)&Normal);
            VuVec t;
            t.z = WI.m[0][2] * rn.x + WI.m[1][2] * rn.y + WI.m[2][2] * rn.z;
            t.x = WI.m[0][0] * rn.x + rn.y * WI.m[1][0] + WI.m[2][0] * rn.z;
            t.y = WI.m[0][1] * rn.x + WI.m[1][1] * rn.y + WI.m[2][1] * rn.z;
            VuVec c;
            NuVecCross((NUVEC *)&c, (NUVEC *)&t, (NUVEC *)&r);
            VuVec Impulse =
                Normal * ((-1.0f - Restitution) * vn *
                          (1.0f / (c.x * Normal.x + c.y * Normal.y + c.z * Normal.z + InvPMass + InverseMass)));
            float im = InverseMass;
            VuVec dv;
            dv.x = Impulse.x * im;
            dv.y = Impulse.y * im;
            dv.w = Impulse.w;
            dv.z = Impulse.z * im;
            LinearVelocity.x = dv.x + LinearVelocity.x;
            LinearVelocity.y = dv.y + LinearVelocity.y;
            LinearVelocity.z = dv.z + LinearVelocity.z;
            VuVec e;
            NuVecCross((NUVEC *)&e, (NUVEC *)&Impulse, (NUVEC *)&r);
            AngularVelocity.x = e.x * WI.m[0][0] + e.y * WI.m[1][0] + e.z * WI.m[2][0] + AngularVelocity.x;
            AngularVelocity.y = WI.m[0][1] * e.x + e.y * WI.m[1][1] + e.z * WI.m[2][1] + AngularVelocity.y;
            AngularVelocity.z = WI.m[0][2] * e.x + e.y * WI.m[1][2] + e.z * WI.m[2][2] + AngularVelocity.z;
        }
    }
}

// FUNCTION: BIONICLE 0x5a18b0
RigidMass::RigidMass() {
    Initialise();
}

// FUNCTION: BIONICLE 0x5a18c0
RigidMass::RigidMass(float mass, VuMtx &Inertia) {
    Initialise();
    Mass = mass;
    if (mass == 0.0f) {
        InverseMass = 0.0f;
    } else {
        InverseMass = 1.0f / mass;
    }
    SetInertia(Inertia);
}

// FUNCTION: BIONICLE 0x5a1920
RigidMass::RigidMass(float mass, float Radius) {
    Initialise();
    SetSphereInertia(mass, Radius);
}

// FUNCTION: BIONICLE 0x5a1940
RigidMass::RigidMass(float mass, VuVec &Extents) {
    Initialise();
    SetBoxInertia(mass, Extents);
}


/* The sum of two matrices. */
// FUNCTION: BIONICLE 0x5ab120
__declspec(noinline) static void MtxAdd(VuMtx *Out, VuMtx *A, VuMtx *B) {
    Out->m[0][0] = A->m[0][0] + B->m[0][0];
    Out->m[0][1] = A->m[0][1] + B->m[0][1];
    Out->m[0][2] = A->m[0][2] + B->m[0][2];
    Out->m[0][3] = A->m[0][3] + B->m[0][3];
    Out->m[1][0] = A->m[1][0] + B->m[1][0];
    Out->m[1][1] = A->m[1][1] + B->m[1][1];
    Out->m[1][2] = A->m[1][2] + B->m[1][2];
    Out->m[1][3] = A->m[1][3] + B->m[1][3];
    Out->m[2][0] = A->m[2][0] + B->m[2][0];
    Out->m[2][1] = A->m[2][1] + B->m[2][1];
    Out->m[2][2] = A->m[2][2] + B->m[2][2];
    Out->m[2][3] = A->m[2][3] + B->m[2][3];
    Out->m[3][0] = A->m[3][0] + B->m[3][0];
    Out->m[3][1] = A->m[3][1] + B->m[3][1];
    Out->m[3][2] = A->m[3][2] + B->m[3][2];
    Out->m[3][3] = A->m[3][3] + B->m[3][3];
}

/* CompoundGeom::GetInertiaTensor lives here because it calls this object's static helpers
 * (MtxMul3, MtxInvertRigid: register-argument copies the linker folded exe-wide). */
// FUNCTION: BIONICLE 0x5ab6f0
void CompoundGeom::GetInertiaTensor(float Mass, VuMtx &I) {
    volatile float *z = &I.m[0][0];
    z[0] = 0.0f;
    z[1] = 0.0f;
    z[2] = 0.0f;
    z[3] = 0.0f;
    z[4] = 0.0f;
    z[5] = 0.0f;
    z[6] = 0.0f;
    z[7] = 0.0f;
    z[8] = 0.0f;
    z[9] = 0.0f;
    z[10] = 0.0f;
    z[11] = 0.0f;
    z[12] = 0.0f;
    z[13] = 0.0f;
    z[14] = 0.0f;
    z[15] = 0.0f;
    float invVol = Mass / Volume();
    for (int i = 0; i < NumChildren; i++) {
        float m = Children[i]->Volume() * invVol;
        VuMtx Ic;
        VuMtx Tinv;
        VuMtx Tmp;
        Children[i]->GetInertiaTensor(m, Ic);
        VuMtx *T = &LocalTransforms[i];
        MtxInvertRigid(T, &Tinv);
        MtxMul3(&Tinv, &Ic, &Tmp);
        MtxMul3(&Tmp, T, &Ic);
        InertiaParallelAxis(Ic, m, *(VuVec *)&T->m[3][0]);
        MtxAdd(&I, &I, &Ic);
    }
}

