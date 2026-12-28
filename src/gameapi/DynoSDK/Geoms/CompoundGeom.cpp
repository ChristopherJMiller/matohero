extern "C" {
#include "numtx.h"
}
#include "Geoms/CompoundGeom.h"
#include "Engine/DynoScene.h"
#include "Engine/RigidMass.h"

/* A compound shape (PS2: gameapi/DynoSDK/Geoms/CompoundGeom.cpp). */

/* The product of two rigid transforms (a rotation and a translation each). */
// FUNCTION: BIONICLE 0x5aae60
static void MtxMul4(VuMtx *A, VuMtx *B, VuMtx *Out) {
    VuMtx R;
    R.m[0][0] = B->m[1][0] * A->m[0][1] + (A->m[0][2] * B->m[2][0] + A->m[0][0] * B->m[0][0]);
    R.m[0][1] = B->m[0][1] * A->m[0][0] + (B->m[1][1] * A->m[0][1] + A->m[0][2] * B->m[2][1]);
    R.m[0][2] = A->m[0][0] * B->m[0][2] + (B->m[1][2] * A->m[0][1] + B->m[2][2] * A->m[0][2]);
    R.m[1][0] = A->m[1][1] * B->m[1][0] + (A->m[1][0] * B->m[0][0] + A->m[1][2] * B->m[2][0]);
    R.m[1][1] = B->m[0][1] * A->m[1][0] + (A->m[1][1] * B->m[1][1] + B->m[2][1] * A->m[1][2]);
    R.m[1][2] = A->m[1][2] * B->m[2][2] + (A->m[1][0] * B->m[0][2] + A->m[1][1] * B->m[1][2]);
    R.m[2][0] = B->m[1][0] * A->m[2][1] + (A->m[2][0] * B->m[0][0] + A->m[2][2] * B->m[2][0]);
    R.m[0][3] = 0.0f;
    R.m[1][3] = 0.0f;
    R.m[2][1] = B->m[1][1] * A->m[2][1] + (A->m[2][2] * B->m[2][1] + B->m[0][1] * A->m[2][0]);
    R.m[2][2] = A->m[2][2] * B->m[2][2] + (A->m[2][0] * B->m[0][2] + B->m[1][2] * A->m[2][1]);
    R.m[2][3] = 0.0f;
    R.m[3][3] = 1.0f;
    R.m[3][0] = A->m[3][2] * B->m[2][0] + A->m[3][0] * B->m[0][0] + A->m[3][1] * B->m[1][0] + B->m[3][0];
    R.m[3][1] = (A->m[3][1] * B->m[1][1] + A->m[3][0] * B->m[0][1]) + A->m[3][2] * B->m[2][1] + B->m[3][1];
    R.m[3][2] = B->m[2][2] * A->m[3][2] + B->m[1][2] * A->m[3][1] + B->m[3][2] + A->m[3][0] * B->m[0][2];
    *Out = R;
}

// SYNTHETIC: BIONICLE 0x5aba50
// CompoundGeom::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x5ab940
CompoundGeom::CompoundGeom(int maxchildren) {
    MaxChildren = maxchildren;
    NumChildren = 0;
    Type = COMPOUND;
    LocalTransforms = (VuMtx *)Memory::Alloc(MaxChildren * sizeof(VuMtx));
    WorldTransforms = (VuMtx *)Memory::Alloc(MaxChildren * sizeof(VuMtx));
    Children =
        (Geom **)Memory::Alloc(MaxChildren * sizeof(Geom *) DYNO_SIZE32_OF(MaxChildren * DynoSize32<Geom *>::value));
}

// FUNCTION: BIONICLE 0x5ab1b0
CompoundGeom::~CompoundGeom() {
    for (int i = 0; i < NumChildren; i++) {
        if (Children[i]) {
            delete Children[i];
        }
    }
    if (Children) {
        Memory::Free(Children, MaxChildren * sizeof(Geom *) DYNO_SIZE32_OF(MaxChildren * DynoSize32<Geom *>::value));
    }
    if (LocalTransforms) {
        Memory::Free(LocalTransforms, MaxChildren * sizeof(VuMtx));
    }
    if (WorldTransforms) {
        Memory::Free(WorldTransforms, MaxChildren * sizeof(VuMtx));
    }
}

// FUNCTION: BIONICLE 0x5ab2a0
void CompoundGeom::UpdateMinMax() {
    for (int i = 0; i < NumChildren; i++) {
        MtxMul4(&LocalTransforms[i], Transform, &WorldTransforms[i]);
        Children[i]->UpdateMinMax();
    }
}

// FUNCTION: BIONICLE 0x5ab2e0
bool CompoundGeom::AddToScene(DynoScene *Scene) {
    for (int i = 0; i < NumChildren; i++) {
        Scene->AddShape(Children[i]);
    }
    return true;
}

// FUNCTION: BIONICLE 0x5ab310
void CompoundGeom::RemoveFromScene(DynoScene *Scene) {
    for (int i = 0; i < NumChildren; i++) {
        Scene->RemoveShape(Children[i]);
    }
}

// FUNCTION: BIONICLE 0x5ab340
void CompoundGeom::SetBody(RigidBody *b) {
    Body = b;
    for (int i = 0; i < NumChildren; i++) {
        Children[i]->SetBody(Body);
    }
}

// FUNCTION: BIONICLE 0x5ab370
void CompoundGeom::SetGroup(char g) {
    Geom::SetGroup(g);
    for (int i = 0; i < NumChildren; i++) {
        Children[i]->SetGroup(g);
    }
}

// FUNCTION: BIONICLE 0x5ab3b0
void CompoundGeom::Render() {
    for (int i = 0; i < NumChildren; i++) {
        Children[i]->Render();
    }
}

// FUNCTION: BIONICLE 0x5ab3e0
void CompoundGeom::GetMinMax(VuVec &min, VuVec &max) {
    VuVec cmax;
    VuVec cmin;
    min.x = 3.4028235e38f;
    min.y = 3.4028235e38f;
    min.z = 3.4028235e38f;
    VuVec t;
    t.x = -3.4028235e38f;
    t.y = -3.4028235e38f;
    t.z = -3.4028235e38f;
    VuVec Low = t;
    min.w = 1.0f;
    max = Low;
    for (int i = 0; i < NumChildren; i++) {
        Children[i]->GetMinMax(cmin, cmax);
        min.x = cmin.x < min.x ? cmin.x : min.x;
        max.x = cmax.x > max.x ? cmax.x : max.x;
        min.y = cmin.y < min.y ? cmin.y : min.y;
        max.y = cmax.y > max.y ? cmax.y : max.y;
        min.z = cmin.z < min.z ? cmin.z : min.z;
        max.z = cmax.z > max.z ? cmax.z : max.z;
    }
}

/* Shifts an inertia tensor to a centre of mass offset (the parallel axis theorem). */
// FUNCTION: BIONICLE 0x5ab540
void InertiaParallelAxis(VuMtx &I, float Mass, VuVec &Offset) {
    I.m[0][0] += (Offset.y * Offset.y + Offset.z * Offset.z) * Mass;
    I.m[1][1] += (Offset.x * Offset.x + Offset.z * Offset.z) * Mass;
    I.m[2][2] += (Offset.x * Offset.x + Offset.y * Offset.y) * Mass;
    I.m[0][1] += (Offset.y * Offset.x) * Mass;
    I.m[0][2] += (Offset.x * Offset.z) * Mass;
    I.m[1][2] += (Offset.y * Offset.z) * Mass;
    I.m[1][0] = I.m[0][1];
    I.m[2][0] = I.m[0][2];
    I.m[2][1] = I.m[1][2];
}

// FUNCTION: BIONICLE 0x5ab5e0
float CompoundGeom::Volume() {
    float v = 0.0f;
    for (int i = 0; i < NumChildren; i++) {
        v = Children[i]->Volume() + v;
    }
    return v;
}

// FUNCTION: BIONICLE 0x5ab620
void CompoundGeom::GetCentreOfMass(VuVec &com) {
    com.x = 0.0f;
    com.y = 0.0f;
    com.z = 0.0f;
    com.w = 1.0f;
    float invVol = 1.0f / Volume();
    for (int i = 0; i < NumChildren; i++) {
        float s = Children[i]->Volume() * invVol;
        VuVec t = *(VuVec *)&LocalTransforms[i].m[3][0] * s;
        com += t;
    }
}

/* CompoundGeom::GetInertiaTensor (0x5ab6f0) is in Engine/RigidMass.cpp: it calls that
 * object's static matrix helpers. */

// FUNCTION: BIONICLE 0x5ab820
float CompoundGeom::SqrDistance(VuVec &Point, VuVec &ClosestPoint, float MaxSqrDist) {
    float best = MaxSqrDist + 0.001f;
    for (int i = 0; i < NumChildren; i++) {
        VuVec Closest;
        float d = Children[i]->SqrDistance(Point, Closest, best);
        if (d < best) {
            best = d;
            ClosestPoint = Closest;
        }
    }
    return best;
}

// FUNCTION: BIONICLE 0x5ab8b0
bool CompoundGeom::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    Result.Tofi = R.Length;
    RayResult Temp;
    Temp.Tofi = R.Length;
    for (int i = 0; i < NumChildren; i++) {
        Children[i]->RayCast(R, Temp, Flags);
        if (Temp.Tofi < Result.Tofi) {
            Result = Temp;
        }
    }
    return Result.Tofi < R.Length;
}

// FUNCTION: BIONICLE 0x5aba80
void CompoundGeom::AddChild(Geom *Child) {
    if (Child) {
        Children[NumChildren] = Child;
        LocalTransforms[NumChildren] = *(VuMtx *)&numtx_identity;
        WorldTransforms[NumChildren] = *(VuMtx *)&numtx_identity;
        Child->SetTransform(&WorldTransforms[NumChildren]);
        NumChildren++;
    }
}

// FUNCTION: BIONICLE 0x5abb30
Geom *CompoundGeom::Clone() {
    CompoundGeom *c = new CompoundGeom(NumChildren);
    if (c == 0) {
        return 0;
    }
    for (int i = 0; i < NumChildren; i++) {
        Geom *g = Children[i]->Clone();
        c->AddChild(g, LocalTransforms[i]);
    }
    return c;
}
