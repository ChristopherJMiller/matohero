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
    VuVec D;
    VuVec s;
    VuVec v;
    float *M = &Box->Transform->m[0][0];

    D.x = Sphere->Position().x - Box->Position().x;
    D.y = Sphere->Position().y - Box->Position().y;
    D.z = Sphere->Position().z - Box->Position().z;
    s = D;
    NuVecInvMtxRotate((NUVEC *)&s, (NUVEC *)&D, (NUMTX *)Box->Transform);
    BoxGeom *B = (BoxGeom *)Box;
    if (-B->Extents.x < s.x) {
        float c = s.x;
        if (B->Extents.x <= s.x) {
            c = B->Extents.x;
        }
        VuVec t = *(VuVec *)&M[0] * c;
        D.x = D.x - t.x;
        D.y = D.y - t.y;
        D.z = D.z - t.z;
    } else {
        float e = B->Extents.x;
        VuVec t;
        t.x = e * M[0];
        t.y = e * M[1];
        t.z = e * M[2];
        D.x = t.x + D.x;
        D.y = t.y + D.y;
        D.z = t.z + D.z;
    }
    if (-B->Extents.y < s.y) {
        float c = s.y;
        if (B->Extents.y <= s.y) {
            c = B->Extents.y;
        }
        VuVec t = *(VuVec *)&M[4] * c;
        D.x = D.x - t.x;
        D.y = D.y - t.y;
        D.z = D.z - t.z;
    } else {
        float e = B->Extents.y;
        VuVec t;
        t.x = e * M[4];
        t.y = e * M[5];
        t.z = e * M[6];
        D.x = t.x + D.x;
        D.y = t.y + D.y;
        D.z = t.z + D.z;
    }
    if (-B->Extents.z < s.z) {
        float c = s.z;
        if (B->Extents.z <= s.z) {
            c = B->Extents.z;
        }
        VuVec t = *(VuVec *)&M[8] * c;
        D.x = D.x - t.x;
        D.y = D.y - t.y;
        D.z = D.z - t.z;
    } else {
        float e = B->Extents.z;
        D.x = e * M[8] + D.x;
        D.y = e * M[9] + D.y;
        D.z = e * M[10] + D.z;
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
