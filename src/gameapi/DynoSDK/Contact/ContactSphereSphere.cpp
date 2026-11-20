#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/SphereGeom.h"

// FUNCTION: BIONICLE 0x5a56a0
ContactPoint2 *GetManifoldSphereSphere(Geom *SphereA, Geom *SphereB) {
    VuVec Normal = SphereA->Position() - SphereB->Position();
    float fMag;
    VU_MAGNITUDE(Normal, fMag)
    float SumRad = ((SphereGeom *)SphereB)->Radius + ((SphereGeom *)SphereA)->Radius;
    if (fMag > 0.0f && fMag <= SumRad) {
        Normal *= 1.0f / fMag;
        VuVec v = Normal * ((SphereGeom *)SphereA)->Radius;
        VuVec PointA = SphereA->Position() - v;
        return new ContactPoint2(PointA, Normal, SumRad - fMag, 1, 0, 0, 0);
    }
    return 0;
}
