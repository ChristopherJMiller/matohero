#include <math.h>
#include <new>
extern "C" {
#include "numtx.h"
#include "nuvec.h"
}
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Contact/ContactShapes.h"
#include "Geoms/BoxGeom.h"

/* The point's constructor, expanded in place here (it is out of line for the other builders). */
static __inline void InitContact(ContactPoint2 *C, VuVec &P, VuVec &N, float D, unsigned int H, Material *A, Material *B) {
    C->Point = P;
    C->Normal = N;
    C->Depth = D;
    C->Hash = H;
    C->Next = 0;
    C->MaterialA = A;
    C->MaterialB = B;
    C->TerrainType = 0;
}

/* The ellipse is tested as three spheres of its radius along its axis (at -1, 0 and +1
 * times the distance YScale - Radius), each against the box like GetManifoldBoxSphere. */
// FUNCTION: BIONICLE 0x5a5bf0
ContactPoint2 *GetManifoldBoxEllipse(Geom *Box, Geom *Ellipse) {
    BoxGeom *B = (BoxGeom *)Box;
    ContactPoint2 *Manifold = 0;
    EllipseView *E = (EllipseView *)Ellipse;
    float Offset = E->YScale - E->Radius;
    float t = -1.0f;

    do {
        VuVec S = Ellipse->Position();
        S.y = Offset * t + S.y;
        VuVec D;
        D = SubFwd(S, Box->Position());
        VuVec s = D;
        NuVecInvMtxRotate((NUVEC *)&s, (NUVEC *)&D, (NUMTX *)Box->Transform);
        float *M = &Box->Transform->m[0][0];
        if (-B->Extents.x >= s.x) {
            D += ScaleFwd(B->Extents.x, *(VuVec *)&M[0]);
        } else {
            if (s.x < B->Extents.x) {
                { VuVec t = ScaleFwd(s.x, *(VuVec *)&M[0]); D -= t; }
            } else {
                { VuVec t = ScaleFwd(B->Extents.x, *(VuVec *)&M[0]); D -= t; }
            }
        }
        if (-B->Extents.y >= s.y) {
            D += ScaleFwd(B->Extents.y, *(VuVec *)&M[4]);
        } else {
            if (s.y < B->Extents.y) {
                { VuVec t = ScaleFwd(s.y, *(VuVec *)&M[4]); D -= t; }
            } else {
                { VuVec t = ScaleFwd(B->Extents.y, *(VuVec *)&M[4]); D -= t; }
            }
        }
        if (-B->Extents.z >= s.z) {
            D += ScaleFwd(B->Extents.z, *(VuVec *)&M[8]);
        } else {
            if (s.z < B->Extents.z) {
                { VuVec t = ScaleFwd(s.z, *(VuVec *)&M[8]); D -= t; }
            } else {
                { VuVec t = ScaleFwd(B->Extents.z, *(VuVec *)&M[8]); D -= t; }
            }
        }
        float Depth = D.x * D.x + D.y * D.y + D.z * D.z;
        if (Depth < E->SqrRadius) {
            Depth = sqrtf(Depth);
            float inv = -1.0f / Depth;
            VuVec Norm;
            Norm.x = inv * D.x;
            Norm.y = D.y * inv;
            Norm.z = inv * D.z;
            VuVec Point;
            Point.x = S.x - D.x;
            Point.y = S.y - D.y;
            Point.z = S.z - D.z;
            void *mem = Memory::Alloc(sizeof(ContactPoint2));
            if (mem) {
                ContactPoint2 *Cp = (ContactPoint2 *)mem;
                InitContact(Cp, Point, Norm, E->Radius - Depth, 1, Box->MyMaterial, Ellipse->MyMaterial);
                Cp->Next = Manifold;
                Manifold = Cp;
            }
        }
    } while (!(E->YScale < 1.0f) && (t = t + 1.0f, t < 2.0f));
    return Manifold;
}
