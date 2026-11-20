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
    VuVec ToCentre;
    VuVec AB;
    VuVec AC;
    VuVec FaceNorm;

    ToCentre.x = Ellipse->Position().x - A.x;
    ToCentre.y = Ellipse->Position().y - A.y;
    ToCentre.z = Ellipse->Position().z - A.z;
    AB.x = B.x - A.x;
    AB.y = B.y - A.y;
    AB.z = B.z - A.z;
    AC.x = C.x - A.x;
    AC.y = C.y - A.y;
    AC.z = C.z - A.z;
    NuVecCross((NUVEC *)&FaceNorm, (NUVEC *)&AB, (NUVEC *)&AC);
    if (0.0f <= ToCentre.x * FaceNorm.x + FaceNorm.y * ToCentre.y + FaceNorm.z * ToCentre.z) {
        VuVec Centre;
        VuVec Closest;
        VuVec A2;
        VuVec B2;
        VuVec C2;
        float InvY = 1.0f / ((EllipseView *)Ellipse)->YScale;
        A2.x = A.x;
        A2.y = A.y * InvY;
        A2.z = A.z;
        A2.w = A.w;
        B2.x = B.x;
        B2.y = B.y * InvY;
        B2.z = B.z;
        B2.w = B.w;
        C2.x = C.x;
        C2.y = InvY * C.y;
        C2.z = C.z;
        C2.w = C.w;
        Centre.x = Ellipse->Position().x;
        Centre.y = Ellipse->Position().y * InvY;
        Centre.z = Ellipse->Position().z;
        Centre.w = Ellipse->Position().w;
        float Sqr = ClosestPointOnTriangle(&Centre, &Closest, &A2, &B2, &C2);
        if (Sqr <= ((EllipseView *)Ellipse)->SqrRadius) {
            VuVec Norm;
            Norm.x = Closest.x - Centre.x;
            Norm.y = (Closest.y - Centre.y) / ((EllipseView *)Ellipse)->YScale;
            Norm.z = Closest.z - Centre.z;
            NuVecNorm((NUVEC *)&Norm, (NUVEC *)&Norm);
            Closest.y = Closest.y * ((EllipseView *)Ellipse)->YScale;
            Norm.w = 1.0f;
            float Depth = ((EllipseView *)Ellipse)->Radius - sqrtf(Sqr);
            void *mem = Memory::Alloc(sizeof(ContactPoint2));
            if (mem) {
                ContactPoint2 *Cp = new (mem) ContactPoint2(Closest, Norm, Depth, Index, Ellipse->MyMaterial, 0, Terrain);
                if (Cp) {
                    Cp->Next = Manifold;
                    Manifold = Cp;
                }
            }
        }
    }
}
