#include <math.h>
#include <new>
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Contact/ContactShapes.h"

/* The point of the segment A-B nearest to P (PS2: GeometryFuncs; called only from here). */
// FUNCTION: BIONICLE 0x5af630
void ClosestPointOnLine(VuVec &P, VuVec &A, VuVec &B, VuVec &Out) {
    VuVec AB = B - A;
    VuVec AP = P - A;
    float t = AP.Dot(AB) / AB.Dot(AB);
    if (t < 0.0f) {
        t = 0.0f;
    } else if (t > 1.0f) {
        t = 1.0f;
    }
    VuVec v = AB * t;
    Out = A + v;
}

// FUNCTION: BIONICLE 0x5a5130
ContactPoint2 *GetManifoldSphereCapsule(Geom *sphere, Geom *capsule) {
    VuVec P1;
    VuVec Norm;
    VuVec &Axis = *(VuVec *)&capsule->Transform->m[1][0];
    VuVec ClosestPoint;
    VuVec v;

    v = Axis * ((CapsuleView *)capsule)->HalfLength;
    P1 = capsule->Position() - v;
    v = Axis * ((CapsuleView *)capsule)->HalfLength;
    VuVec P2 = v + capsule->Position();
    ClosestPointOnLine(sphere->Position(), P1, P2, ClosestPoint);
    v = sphere->Position() - ClosestPoint;
    float fMagSqr = v.x * v.x + v.z * v.z + v.y * v.y;
    float RadSum = ((CapsuleView *)capsule)->Radius + ((SphereGeom *)sphere)->Radius;
    float RadSumSqr = RadSum * RadSum;
    if (fMagSqr <= RadSumSqr) {
        float Depth = RadSum - sqrtf(fMagSqr);
        float inv = 1.0f / sqrtf(fMagSqr);
        Norm.x = v.x * inv;
        Norm.y = inv * v.y;
        Norm.z = v.z * inv;
        VuVec r = Norm * ((SphereGeom *)sphere)->Radius;
        VuVec Point;
        Point = sphere->Position() - r;
        void *mem = Memory::Alloc(sizeof(ContactPoint2));
        if (mem) {
            return new (mem) ContactPoint2(Point, Norm, Depth, 0, sphere->MyMaterial, capsule->MyMaterial, 0);
        }
    }
    return 0;
}
