#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Contact/ContactShapes.h"

// FUNCTION: BIONICLE 0x5a4a60
ContactPoint2 *GetManifoldEllipseEllipse(Geom *EllipseA, Geom *EllipseB) {
    VuVec Normal = EllipseA->Position() - EllipseB->Position();
    float fMag;
    VU_MAGNITUDE(Normal, fMag)
    if (fMag < 0.001f) {
        return 0;
    }
    float SumRad = ((EllipseView *)EllipseB)->Radius + ((EllipseView *)EllipseA)->Radius;
    if (fMag <= SumRad) {
        Normal *= 1.0f / fMag;
        VuVec v = Normal * ((EllipseView *)EllipseA)->Radius;
        VuVec PointA = EllipseA->Position() - v;
        return new ContactPoint2(PointA, Normal, SumRad - fMag, 0, EllipseA->MyMaterial, EllipseB->MyMaterial, 0);
    }
    return 0;
}
