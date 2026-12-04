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
    VuVec A2, B2, C2;
    VuVec ToCentre = SubFwd(Ellipse->Position(), A);
    VuVec AB = SubFwd(B, A);
    VuVec ABc;
    VuVec AC = SubFwd(C, A);
    ABc = AB;
    VuVec FaceNorm;
    NuVecCross((NUVEC *)&FaceNorm, (NUVEC *)&ABc, (NUVEC *)&AC);
    if (!(FaceNorm.x * ToCentre.x + ToCentre.y * FaceNorm.y + ToCentre.z * FaceNorm.z < 0.0f)) {
        A2 = A;
        B2 = B;
        C2 = C;
        VuVec Centre = Ellipse->Position();
        Centre.y *= 1.0f / ((EllipseView *)Ellipse)->YScale;
        A2.y *= 1.0f / ((EllipseView *)Ellipse)->YScale;
        B2.y *= 1.0f / ((EllipseView *)Ellipse)->YScale;
        C2.y = (1.0f / ((EllipseView *)Ellipse)->YScale) * C2.y;
        VuVec Closest;
        float Sqr = ClosestPointOnTriangle(&Centre, &Closest, &A2, &B2, &C2);
        if (Sqr <= ((EllipseView *)Ellipse)->SqrRadius) {
            VuVec Norm = SubFwd(Closest, Centre);
            Norm.y = Norm.y / ((EllipseView *)Ellipse)->YScale;
            NuVecNorm((NUVEC *)&Norm, (NUVEC *)&Norm);
            Closest.y = Closest.y * ((EllipseView *)Ellipse)->YScale;
            Norm.w = 1.0f;
            Sqr = ((EllipseView *)Ellipse)->Radius - sqrtf(Sqr);
            void *Mem = DynoMemBase::operator new(sizeof(ContactPoint2));
            if (Mem) {
                Material *M = Ellipse->MyMaterial;
                ContactPoint2 *Cp = new (Mem) ContactPoint2(Closest, Norm, Sqr, Index, M, 0, Terrain);
                if (Cp) {
                    Cp->Next = Manifold;
                    Manifold = Cp;
                }
            }
        }
    }
}
