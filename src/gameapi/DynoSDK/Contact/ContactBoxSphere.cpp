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

    VuVec D = SubFwd(Sphere->Position(), Box->Position());
    NuVecInvMtxRotate((NUVEC *)&s, (NUVEC *)&D, (NUMTX *)Box->Transform);
    VuVec (VuVec::*Mul)(float) = &VuVec::operator*;
    float *M = &Box->Transform->m[0][0];
    BoxGeom *B;
    B = (BoxGeom *)Box;
    if (-B->Extents.x >= s.x) {
        D += ScaleFwd(B->Extents.x, *(VuVec *)&M[0]);
    } else {
        if (s.x < B->Extents.x) {
            D -= (((VuVec *)&M[0])->*Mul)(s.x);
        } else {
            D -= (((VuVec *)&M[0])->*Mul)(B->Extents.x);
        }
    }
    if (-B->Extents.y >= s.y) {
        D += ScaleFwd(B->Extents.y, *(VuVec *)&M[4]);
    } else {
        if (s.y < B->Extents.y) {
            D -= (((VuVec *)&M[4])->*Mul)(s.y);
        } else {
            D -= (((VuVec *)&M[4])->*Mul)(B->Extents.y);
        }
    }
    if (-B->Extents.z >= s.z) {
        D += ScaleFwd(B->Extents.z, *(VuVec *)&M[8]);
    } else {
        if (s.z < B->Extents.z) {
            D -= (((VuVec *)&M[8])->*Mul)(s.z);
        } else {
            D -= (((VuVec *)&M[8])->*Mul)(B->Extents.z);
        }
    }
    /* D's z through the index operator keeps the normal's scale live, as in
     * GetManifoldBoxEllipse (fld [esp+0x18]; fmul st(1) at 0x5a5b14, fstp st(0) at 0x5a5b30). */
    float Depth = D.x * D.x + D.y * D.y + D[2] * D[2];
    if (Depth < ((SphereGeom *)Sphere)->SqrRadius) {
        Depth = sqrtf(Depth);
        float inv = -1.0f / Depth;
        VuVec Norm = ScaleFwd(inv, D);
        VuVec Point = SubFwd(Sphere->Position(), D);
        float Radius = ((SphereGeom *)Sphere)->Radius - Depth;
        void *mem = Memory::Alloc(sizeof(ContactPoint2));
        if (mem) {
            return new (mem) ContactPoint2(Point, Norm, Radius, 1, Box->MyMaterial, Sphere->MyMaterial, 0);
        }
    }
    return 0;
}
