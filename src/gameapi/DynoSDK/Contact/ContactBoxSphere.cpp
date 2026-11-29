#include <math.h>
#include <new>
extern "C" {
#include "numtx.h"
#include "nuvec.h"
}
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/BoxGeom.h"
#include "Geoms/SphereGeom.h"

// FUNCTION: BIONICLE 0x5a5820
ContactPoint2 *GetManifoldBoxSphere(Geom *Box, Geom *Sphere) {
    VuVec s;
    float *M = &Box->Transform->m[0][0];

    VuVec D = SubFwd(Sphere->Position(), Box->Position());
    s = D;
    NuVecInvMtxRotate((NUVEC *)&s, (NUVEC *)&D, (NUMTX *)Box->Transform);
    BoxGeom *B;
    B = (BoxGeom *)Box;
    if (!(-B->Extents.x < s.x)) {
        D += ScaleFwd(B->Extents.x, *(VuVec *)&M[0]);
    } else {
        D -= *(VuVec *)&M[0] * (s.x < B->Extents.x ? s.x : B->Extents.x);
    }
    if (!(-B->Extents.y < s.y)) {
        D += ScaleFwd(B->Extents.y, *(VuVec *)&M[4]);
    } else {
        D -= *(VuVec *)&M[4] * (s.y < B->Extents.y ? s.y : B->Extents.y);
    }
    if (!(-B->Extents.z < s.z)) {
        D += ScaleFwd(B->Extents.z, *(VuVec *)&M[8]);
    } else {
        D -= *(VuVec *)&M[8] * (s.z < B->Extents.z ? s.z : B->Extents.z);
    }
    float Depth = D.x * D.x + D.y * D.y + D.z * D.z;
    if (Depth < ((SphereGeom *)Sphere)->SqrRadius) {
        Depth = sqrtf(Depth);
        VuVec Norm;
        float inv = -1.0f / Depth;
        Norm.x = D.x * inv;
        Norm.y = D.y * inv;
        Norm.z = D.z * inv;
        VuVec Point;
        Point.x = Sphere->Position().x - D.x;
        Point.y = Sphere->Position().y - D.y;
        Point.z = Sphere->Position().z - D.z;
        float Radius = ((SphereGeom *)Sphere)->Radius;
        void *mem = Memory::Alloc(sizeof(ContactPoint2));
        if (mem) {
            return new (mem) ContactPoint2(Point, Norm, Radius - Depth, 1, Box->MyMaterial, Sphere->MyMaterial, 0);
        }
    }
    return 0;
}
