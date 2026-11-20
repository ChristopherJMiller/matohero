#include <new>
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Contact/ContactShapes.h"

// FUNCTION: BIONICLE 0x5a5420
ContactPoint2 *GetManifoldSphereEllipse(Geom *sphere, Geom *ellipse) {
    VuVec EP = ellipse->Position();
    VuVec Norm = sphere->Position();
    float InvYScale = 1.0f / ((EllipseView *)ellipse)->YScale;
    Norm.y *= InvYScale;
    EP.y *= InvYScale;
    Norm = EP - Norm;
    Norm.y /= ((EllipseView *)ellipse)->YScale;
    float fMag;
    VU_MAGNITUDE(Norm, fMag)
    float RadSum = ((EllipseView *)ellipse)->Radius + ((SphereGeom *)sphere)->Radius;
    if (RadSum <= fMag) {
        return 0;
    }
    Norm *= 1.0f / fMag;
    VuVec v = Norm * ((SphereGeom *)sphere)->Radius;
    VuVec Point = v + sphere->Position();
    Norm = -Norm;
    void *mem = Memory::Alloc(sizeof(ContactPoint2));
    if (mem) {
        return new (mem) ContactPoint2(Point, Norm, RadSum - fMag, 1, sphere->MyMaterial, ellipse->MyMaterial, 0);
    }
    return 0;
}
