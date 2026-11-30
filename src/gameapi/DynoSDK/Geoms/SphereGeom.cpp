#include <math.h>
#include "Geoms/SphereGeom.h"
#include "Engine/Collider.h"
#include "Toolkit/DynoDraw.h"

/* A sphere shape (PS2: gameapi/DynoSDK/Geoms/SphereGeom.cpp). */

// SYNTHETIC: BIONICLE 0x59f120
// SphereGeom::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x59ecb0
void SphereGeom::InitSphere(float SphereRadius) {
    Radius = SphereRadius;
    SqrRadius = SphereRadius * SphereRadius;
}

// FUNCTION: BIONICLE 0x59ecd0
float SphereGeom::GetRadius() {
    return Radius;
}

// FUNCTION: BIONICLE 0x59ebc0
VuVec SphereGeom::SupportPoint(VuVec &v) {
    return Position();
}

// FUNCTION: BIONICLE 0x59f110
bool SphereGeom::EllipseCast(DynoRay &MyRay, RayResult &Result, RayFlags Flags) {
    return SphereCast(MyRay, Result, Flags);
}

// FUNCTION: BIONICLE 0x59ebf0
void SphereGeom::SupportFeature(VuVec &Normal, GjkFeature &Feature) {
    Feature.Radius = Radius;
    Feature.NumPoints = 1;
    Feature.Points[0] = Position() + Normal * Radius;
}

// FUNCTION: BIONICLE 0x59f180
Geom *SphereGeom::Clone() {
    return new SphereGeom(Radius);
}

// FUNCTION: BIONICLE 0x59ee70
void SphereGeom::Render() {
    Transform->m[3][3] = 1.0f;
    Transform->m[0][3] = 0.0f;
    Transform->m[1][3] = 0.0f;
    Transform->m[2][3] = 0.0f;
    RenderSphere(*Transform, Radius, 0xffff0000);
}

// FUNCTION: BIONICLE 0x59ece0
void SphereGeom::GetMinMax(VuVec &min, VuVec &max) {
    if (Transform) {
        VuVec Rad;
        Rad.x = Radius;
        Rad.y = Radius;
        Rad.z = Radius;
        min = Position() - Rad;
        max = Position() + Rad;
    }
}

// FUNCTION: BIONICLE 0x59edc0
void SphereGeom::UpdateMinMax() {
    if (Proxy) {
        VuVec Rad;
        Rad.x = Radius;
        Rad.y = Radius;
        Rad.z = Radius;
        VuVec Min = Position() - Rad;
        VuVec Max = Position() + Rad;
        Proxy->SetMinMax(Min, Max);
    }
}

// FUNCTION: BIONICLE 0x59eeb0
bool SphereGeom::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec PminusC = R.Origin - Position();
    VuVec *N = &R.Normal;
    float b = PminusC.x * N->x + PminusC.y * N->y + PminusC.z * R.Normal.z;
    float d = b * b - (PminusC.z * PminusC.z + PminusC.y * PminusC.y + PminusC.x * PminusC.x - SqrRadius);
    if (d < 0.0f) {
        return false;
    }
    float s = (float)sqrt(d);
    float maxt;
    float mint = -b - s;
    maxt = s - b;
    if (Flags & RAY_NOEMBED) {
        if (mint < 0.0f) {
            return false;
        }
    }
    if (maxt < 0.0f) {
        return false;
    }
    if (mint > R.Length) {
        return false;
    }
    Result.Tofi = mint;
    if (Flags & RAY_NORMAL) {
        VuVec Hp;
        Result.HitPoint = Hp = N->operator*(mint);
        Result.HitNormal = Result.HitPoint - Position();
    }
    return true;
}

// FUNCTION: BIONICLE 0x59f020
bool SphereGeom::SphereCast(DynoRay &Ray, RayResult &Result, RayFlags Flags) {
    float oldRadius = Radius;
    float oldSqrRadius = SqrRadius;
    Radius += Ray.Radius;
    SqrRadius = Radius * Radius;
    bool hit = RayCast(Ray, Result, Flags);
    Radius = oldRadius;
    SqrRadius = oldSqrRadius;
    if (hit && !(-Ray.Radius > Result.Tofi) && !(Result.Tofi > Ray.Length)) {
        Result.HitPoint = Ray.Origin + Ray.Normal * Result.Tofi;
        Result.HitNormal = Result.HitPoint - Position();
        return true;
    }
    return false;
}
