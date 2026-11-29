#include <math.h>
#include <new>
extern "C" {
#include "nuvec.h"
}
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Contact/ContactShapes.h"

float ClosestPointOnTriangle(VuVec *P, VuVec *Out, VuVec *A, VuVec *B, VuVec *C);

// FUNCTION: BIONICLE 0x5afed0
void GetManifoldTriangleEllipse(ContactPoint2 *&Manifold, VuVec &A, VuVec &B, VuVec &C, Geom *Ellipse, int Index, int Terrain) {
    VuVec A2;
    VuVec AC;
    VuVec FaceNorm;
    VuVec ToCentre = SubFwd(Ellipse->Position(), A);
    VuVec AB;
    AB = SubFwd(B, A);
    AC = SubFwd(C, A);
    NuVecCross((NUVEC *)&FaceNorm, (NUVEC *)&AB, (NUVEC *)&AC);
    if (!(0.0f <= FaceNorm.x * ToCentre.x + ToCentre.y * FaceNorm.y + ToCentre.z * FaceNorm.z)) {
        return;
    }
    VuVec Centre;
    VuVec B2;
    VuVec C2;
    float InvY = 1.0f / ((EllipseView *)Ellipse)->YScale;
    A2.x = A.x;
    A2.w = A.w;
    A2.y = A.y * InvY;
    A2.z = A.z;
    B2.y = InvY * B.y;
    B2.x = B.x;
    B2.w = B.w;
    B2.z = B.z;
    C2.y = InvY * C.y;
    C2.x = C.x;
    C2.z = C.z;
    C2.w = C.w;
    Centre.x = Ellipse->Position().x;
    Centre.y = Ellipse->Position().y * InvY;
    Centre.z = Ellipse->Position().z;
    Centre.w = Ellipse->Position().w;
    VuVec Closest;
    float Sqr = ClosestPointOnTriangle(&Centre, &Closest, &A2, &B2, &C2);
    if (!(Sqr <= ((EllipseView *)Ellipse)->SqrRadius)) {
        return;
    }
    VuVec Norm;
    Norm.x = Closest.x - Centre.x;
    Norm.z = Closest.z - Centre.z;
    Norm.y = (Closest.y - Centre.y) / ((EllipseView *)Ellipse)->YScale;
    NuVecNorm((NUVEC *)&Norm, (NUVEC *)&Norm);
    Closest.y = Closest.y * ((EllipseView *)Ellipse)->YScale;
    Norm.w = 1.0f;
    float Depth;
    Depth = ((EllipseView *)Ellipse)->Radius - sqrtf(Sqr);
    ContactPoint2 *Cp = new ContactPoint2(Closest, Norm, Depth, Index, Ellipse->MyMaterial, 0, Terrain);
    if (!Cp) {
        return;
    }
    Cp->Next = Manifold;
    Manifold = Cp;
    
}
