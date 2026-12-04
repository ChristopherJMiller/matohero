extern "C" {
#include "nuvec.h"
}
#include <math.h>
/* Clone calls the pool's `operator new` out of line. */
#define DYNO_NEW_ATTR __declspec(noinline)
#include "Geoms/CapsuleGeom.h"
#include "Engine/Collider.h"
#include "Toolkit/DynoDraw.h"
#include "Contact/ContactPoint.h"

/* A capsule shape (PS2: gameapi/DynoSDK/Geoms/CapsuleGeom.cpp). */

/* The segment's direction: the transform's Y axis. */
#define YAXIS (*(VuVec *)&Transform->m[1][0])

static __inline float AbsF(float f) {
    float r;

    *(int *)&r = *(int *)&f & 0x7fffffff;
    return r;
}

// SYNTHETIC: BIONICLE 0x5aa780
// CapsuleGeom::`scalar deleting destructor'

/* The radius getter is DynoScene::GetTimeStep's code (0x5973f0, folded: `fld [ecx+0x24]`). */
float CapsuleGeom::GetRadius() {
    return Radius;
}

// FUNCTION: BIONICLE 0x5a9f10
VuVec CapsuleGeom::SupportPoint(VuVec &v) {
    VuVec Norm;
    NuVecNorm((NUVEC *)&Norm, (NUVEC *)&v);
    Norm.w = 1.0f;
    float Sign;
    if (YAXIS.Dot(v) > 0.0f) {
        Sign = 1.0f;
    } else {
        Sign = -1.0f;
    }
    VuVec EndPoint = YAXIS * HalfLength * Sign;
    return Position() + EndPoint;
}

// FUNCTION: BIONICLE 0x5aa030
void CapsuleGeom::SupportFeature(VuVec &Normal, GjkFeature &Feature) {
    Feature.Radius = Radius;
    Feature.NumPoints = 2;
    Feature.Points[0] = Position() - YAXIS * HalfLength;
    Feature.Points[1] = Position() + YAXIS * HalfLength;
}

// FUNCTION: BIONICLE 0x5aa190
void CapsuleGeom::GetMinMax(VuVec &min, VuVec &max) {
    VuVec Rad;
    Rad.x = Radius;
    Rad.y = Radius;
    Rad.z = Radius;
    VuVec Axis = YAXIS * HalfLength;
    VuVec Delta;
    Delta.x = AbsF(Axis.x) + Rad.x;
    Delta.y = AbsF(Axis.y) + Rad.y;
    Delta.z = AbsF(Axis.z) + Rad.z;
    min = Position() - Delta;
    max = Position() + Delta;
}

// FUNCTION: BIONICLE 0x5aa2f0
void CapsuleGeom::UpdateMinMax() {
    if (Proxy) {
        VuVec Min;
        VuVec Max;
        GetMinMax(Min, Max);
        Proxy->SetMinMax(Min, Max);
    }
}

// FUNCTION: BIONICLE 0x5aa330
void CapsuleGeom::Render() {
    Transform->m[3][3] = 1.0f;
    Transform->m[2][3] = 0.0f;
    Transform->m[1][3] = 0.0f;
    Transform->m[0][3] = 0.0f;
    RenderCapsule(*Transform, HalfLength, Radius, 0xffff0000);
}

// FUNCTION: BIONICLE 0x5aa370
bool CapsuleGeom::RayCast(DynoRay &Ray, RayResult &Result, RayFlags Flags) {
    VuMtx *T = Transform;
    VuVec C0 = *(VuVec *)&T->m[3][0] - *(VuVec *)&T->m[1][0] * HalfLength;
    VuVec C1 = *(VuVec *)&T->m[1][0] * HalfLength + *(VuVec *)&T->m[3][0];
    VuVec OminusC0 = Ray.Origin - C0;
    VuVec OminusC1;
    OminusC1 = Ray.Origin - C1;
    VuVec Diff = C1 - C0;
    float D;
    VU_MAGNITUDE(Diff, D);
    float a = Ray.Length * Ray.Length;
    a = a + a;
    VuVec Sum;
    Sum = OminusC1 + OminusC0;
    float b = (Sum.z * Ray.Normal.z + Sum.y * Ray.Normal.y + Sum.x * Ray.Normal.x) * Ray.Length;
    b = b + b;
    float E = D + Radius;
    float c = (((((OminusC1.z * OminusC1.z + OminusC0.z * OminusC0.z) + OminusC1.y * OminusC1.y) +
              OminusC0.y * OminusC0.y) + OminusC1.x * OminusC1.x) + OminusC0.x * OminusC0.x);
    float Bsqr4ac = b * b - (c - E * E) * a * 4.0f;
    if (Bsqr4ac < 0.0f) {
        return false;
    }
    float Lamda1;
    float s = (float)sqrt(Bsqr4ac);
    Lamda1 = (s - b) / (a + a);
    float Lamda2 = (-b - s) / (a + a);
    if (Lamda1 < Lamda2) {
        Lamda2 = Lamda1;
    }
    Result.Tofi = Lamda2;
    return Lamda2 > 0.0f && Lamda2 < Ray.Length;
}

// FUNCTION: BIONICLE 0x5aa6b0
float CapsuleGeom::Volume() {
    return (HalfLength * 3.0f - Radius) * (SqrRadius * 3.141579f) * (2.0f / 3.0f);
}

// FUNCTION: BIONICLE 0x5aa6d0
void CapsuleGeom::GetInertiaTensor(float Mass, VuMtx &I) {
    float Density = Mass / Volume();
    float CylLength = (HalfLength - Radius) * 2.0f;
    float CylinderMass;
    CylinderMass = CylLength * Density * SqrRadius * 3.141579f;
    float CapMass = (SqrRadius * Radius) * Density * 4.188772f;
    float SphereIxx = CapMass * SqrRadius * 0.4f;
    float CylinderIxx = CylinderMass * CylLength * CylLength * (1.0f / 12.0f);
    CylinderIxx = CylinderIxx + CylinderMass * SqrRadius * 0.25f;
    float CapsuleIxx = CylinderIxx + SphereIxx;
    float CapsuleIyy = SqrRadius * Mass * 0.5f;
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
    I.m[0][0] = CapsuleIxx;
    I.m[2][2] = CapsuleIxx;
    I.m[1][1] = CapsuleIyy;
}

// FUNCTION: BIONICLE 0x5aa7f0
Geom *CapsuleGeom::Clone() {
    return new CapsuleGeom(Radius, HalfLength + HalfLength);
}
