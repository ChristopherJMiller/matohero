#include <math.h>
#include "Geoms/EllipseGeom.h"
#include "Engine/Collider.h"
#include "Toolkit/DynoDraw.h"

/* An ellipsoid shape, a sphere squashed along Y (PS2: gameapi/DynoSDK/Geoms/EllipseGeom.cpp). */

/* UpdateMinMax is CapsuleGeom's (0x5aa2f0, folded: the same code), and the scalar deleting
 * destructor is SphereGeom's (0x59f120); the vtable takes both from there. */

// FUNCTION: BIONICLE 0x5aae20
EllipseGeom::EllipseGeom(float SphereRadius, float Yscale) {
    Transform = 0;
    SqrRadius = SphereRadius * SphereRadius;
    Smoothing = 0;
    Type = ELLIPSE;
    Radius = SphereRadius;
    YScale = Yscale;
    MyMaterial = 0;
}

// FUNCTION: BIONICLE 0x5aa880
void EllipseGeom::GetMinMax(VuVec &min, VuVec &max) {
    if (Transform) {
        VuVec Rad;
        Rad.x = Radius;
        Rad.y = Radius * YScale;
        Rad.z = Radius;
        min = Position() - Rad;
        max = Position() + Rad;
    }
}

// FUNCTION: BIONICLE 0x5aa960
void EllipseGeom::Render() {
    RenderEllipse(Position(), Radius, YScale, 0xffff0000);
}

/* VuVec::operator= expanded: the original inlines it for RayCast's first result and calls the
 * out-of-line copy (0x41d8d0) for the second (0x5aab62). The inlined copy goes through a
 * vector temporary: the original keeps its x and y on the x87 stack (fld at 0x5aab25 and
 * 0x5aab2a) and stores its z and w to the stack (0x5aab32, 0x5aab4f), in the slot the
 * subtraction's result then reuses. */
static __forceinline void CopyVec(VuVec &d, const VuVec &v) {
    VuVec t;
    t.x = v.x;
    t.y = v.y;
    t.z = v.z;
    t.w = v.w;
    d.x = t.x;
    d.y = t.y;
    d.z = t.z;
    d.w = t.w;
}

// FUNCTION: BIONICLE 0x5aa980
bool EllipseGeom::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec PminusC;
    VuVec Origin = R.Origin;
    VuVec Normal = R.Normal;
    VuVec SpherePos = Position();
    Origin.y *= 1.0f / YScale;
    Normal[1] *= 1.0f / YScale;
    SpherePos.y *= 1.0f / YScale;
    PminusC = Origin - SpherePos;
    /* The ray normal's y and z by index (and its y scaled by index above): the original loads
     * them first in their products (fld [esp+0x28]; fmul [esp+0x18] at 0x5aaa44, and
     * 0x5aaa54), the difference's x first in the third (0x5aaa62). */
    float c = PminusC.x * Normal.x + Normal[2] * PminusC.z + Normal[1] * PminusC.y;
    float d = c * c - (PminusC.z * PminusC.z + PminusC.y * PminusC.y + PminusC.x * PminusC.x - SqrRadius);
    if (d < 0.0f) {
        return false;
    }
    d = (float)sqrt(d);
    float maxt = d - c;
    float mint = -c - d;
    if (maxt < 0.0f) {
        return false;
    }
    if (mint > R.Length) {
        return false;
    }
    if (Flags & RAY_NOEMBED) {
        if (mint < 0.0f) {
            return false;
        }
    }
    Result.Tofi = mint;
    if (Flags & RAY_NOEMBED) {
        if (mint < 0.0f) {
            return false;
        }
    }
    if (Flags & RAY_NORMAL) {
        CopyVec(Result.HitPoint, R.Normal * mint);
        Result.HitNormal = Result.HitPoint - Position();
    }
    return true;
}

// FUNCTION: BIONICLE 0x5aab80
bool EllipseGeom::SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec Direction = R.Normal * R.Length;
    float oldRadius = Radius;
    float oldSqrRadius = SqrRadius;
    float r = R.Radius + Radius;
    Radius = r;
    SqrRadius = r * r;
    bool hit = RayCast(R, Result, Flags);
    Radius = oldRadius;
    SqrRadius = oldSqrRadius;
    if (!hit) {
        return false;
    }
    Direction = Direction * Result.Tofi;
    Result.HitPoint = Direction + R.Origin;
    Result.HitNormal = Result.HitPoint - Position();
    return true;
}

// FUNCTION: BIONICLE 0x5aad30
VuVec EllipseGeom::SupportPoint(VuVec &v) {
    float f = Radius / v.Magnitude();
    VuVec Pos;
    Pos = v * f;
    Pos.y = Pos.y * YScale;
    Pos += Position();
    return Pos;
}

// FUNCTION: BIONICLE 0x5aade0
void EllipseGeom::SupportFeature(VuVec &Normal, GjkFeature &Feature) {
    Feature.Points[0] = Feature.Cp;
    Feature.Radius = 0.0f;
    Feature.NumPoints = 1;
}

/* Folded with CapsuleGeom::UpdateMinMax (0x5aa2f0, defined in CapsuleGeom.cpp). */
void EllipseGeom::UpdateMinMax() {
    if (Proxy) {
        VuVec Min;
        VuVec Max;
        GetMinMax(Min, Max);
        Proxy->SetMinMax(Min, Max);
    }
}
