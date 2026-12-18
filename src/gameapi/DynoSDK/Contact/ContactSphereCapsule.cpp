#include <math.h>
#include <new>
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Contact/ContactShapes.h"
#include "Toolkit/GeometryFuncs.h"

/* ClosestPointOnLine is in Toolkit/GeometryFuncs.cpp, as in the original (0x5af630): with it in
 * this file MSVC kept the sphere's position pointer across the call, where the original reloads
 * the transform after it (mov ecx, [esi+8] at 0x5a5259). The normal is scaled in place and the
 * contact point written back to ClosestPoint (the original passes [esp+0x20], the slot
 * ClosestPointOnLine filled, to the constructor at 0x5a53f4). */
// FUNCTION: BIONICLE 0x5a5130
ContactPoint2 *GetManifoldSphereCapsule(Geom *sphere, Geom *capsule) {
    VuVec &Axis = *(VuVec *)&capsule->Transform->m[1][0];
    VuVec P1 = SubFwd(capsule->Position(), ScaleFwd(((CapsuleView *)capsule)->HalfLength, Axis));
    VuVec P2 = ScaleFwd(((CapsuleView *)capsule)->HalfLength, Axis).AddFwd(capsule->Position());
    VuVec ClosestPoint;
    ClosestPointOnLine(sphere->Position(), P1, P2, ClosestPoint);
    VuVec Norm = SubFwd(sphere->Position(), ClosestPoint);
    float fMagSqr = Norm.x * Norm.x + Norm.y * Norm.y + Norm[2] * Norm[2];
    float RadSum = ((CapsuleView *)capsule)->Radius + ((SphereGeom *)sphere)->Radius;
    float RadSumSqr = RadSum * RadSum;
    if (fMagSqr <= RadSumSqr) {
        float fMag = sqrtf(fMagSqr);
        float Depth = RadSum - fMag;
        float inv = 1.0f / fMag;
        Norm[0] = Norm[0] * inv;
        Norm[1] = Norm[1] * inv;
        Norm[2] = Norm[2] * inv;
        VuVec r = Norm * ((SphereGeom *)sphere)->Radius;
        ClosestPoint = sphere->Position() - r;
        void *mem = Memory::Alloc(sizeof(ContactPoint2));
        if (mem) {
            return new (mem) ContactPoint2(ClosestPoint, Norm, Depth, 0, sphere->MyMaterial, capsule->MyMaterial, 0);
        }
    }
    return 0;
}
