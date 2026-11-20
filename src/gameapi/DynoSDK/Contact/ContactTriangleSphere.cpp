#include <new>
extern "C" {
#include "nuvec.h"
}
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/SphereGeom.h"
#include "DynoTerrain.h"

// FUNCTION: BIONICLE 0x5b1170
void GetManifoldTriangleSphere(ContactPoint2 *&Manifold, VuVec &A, VuVec &B, VuVec &C, Geom *Sphere, int Index, int Terrain) {
    DynoTri Tri;
    VuVec ClosestPoint;

    Tri.Init(A, B, C);
    float SqrDist = Tri.SqrDistance(Sphere->Position(), ClosestPoint);
    if (SqrDist <= ((SphereGeom *)Sphere)->SqrRadius) {
        VuVec Norm = ClosestPoint - Sphere->Position();
        NuVecNorm((NUVEC *)&Norm, (NUVEC *)&Norm);
        Norm.w = 1.0f;
        float Depth = ((SphereGeom *)Sphere)->SqrRadius - SqrDist;
        void *mem = Memory::Alloc(sizeof(ContactPoint2));
        if (mem) {
            ContactPoint2 *Cp = new (mem) ContactPoint2(ClosestPoint, Norm, Depth, Index, Sphere->MyMaterial, 0, Terrain);
            if (Cp) {
                Cp->Next = Manifold;
                Manifold = Cp;
            }
        }
    }
}
