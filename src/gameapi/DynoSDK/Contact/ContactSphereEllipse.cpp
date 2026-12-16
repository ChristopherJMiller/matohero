#include <new>
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Contact/ContactShapes.h"

// FUNCTION: BIONICLE 0x5a5420
ContactPoint2 *GetManifoldSphereEllipse(Geom *sphere, Geom *ellipse) {
    VuVec SP = sphere->Position();
    VuVec EP = ellipse->Position();
    SP.y *= 1.0f / ((EllipseView *)ellipse)->YScale;
    EP.y = 1.0f / ((EllipseView *)ellipse)->YScale * EP.y;
    VuVec Norm = EP - SP;
    ContactPoint2 *Manifold = 0;
    Norm.y = Norm.y / ((EllipseView *)ellipse)->YScale;
    float fMag;
    VU_MAGNITUDE(Norm, fMag)
    float RadSum = ((EllipseView *)ellipse)->Radius + ((SphereGeom *)sphere)->Radius;
    if (fMag < RadSum) {
        Norm *= 1.0f / fMag;
        VuVec v = Norm * ((SphereGeom *)sphere)->Radius;
        VuVec Point = v + sphere->Position();
        float Depth = RadSum - fMag;
        Norm = -Norm;
        Manifold = (ContactPoint2 *)Memory::Alloc(sizeof(ContactPoint2));
        if (Manifold) {
            Manifold = new (Manifold) ContactPoint2(Point, Norm, Depth, 1, sphere->MyMaterial, ellipse->MyMaterial, 0);
        }
    }
    return Manifold;
}
