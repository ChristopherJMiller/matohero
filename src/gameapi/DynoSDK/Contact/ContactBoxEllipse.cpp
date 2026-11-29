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
    EllipseView *E = (EllipseView *)Ellipse;
    ContactPoint2 *Manifold = 0;
    float Offset = E->YScale - E->Radius;
    float t = -1.0f;

    do {
        VuVec S;
        VuVec s;
        S.x = Ellipse->Position().x;
        S.y = Offset * t + Ellipse->Position().y;
        S.z = Ellipse->Position().z;
        S.w = Ellipse->Position().w;
        VuVec D;
        D = SubFwd(S, Box->Position());
        s = D;
        NuVecInvMtxRotate((NUVEC *)&s, (NUVEC *)&D, (NUMTX *)Box->Transform);
        if (s.x <= -B->Extents.x) {
            D += ScaleFwd(B->Extents.x, *(VuVec *)&Box->Transform->m[0][0]);
        } else {
            D -= *(VuVec *)&Box->Transform->m[0][0] * (s.x < B->Extents.x ? s.x : B->Extents.x);
        }
        if (s.y <= -B->Extents.y) {
            D += ScaleFwd(B->Extents.y, *(VuVec *)&Box->Transform->m[1][0]);
        } else {
            D -= *(VuVec *)&Box->Transform->m[1][0] * (s.y < B->Extents.y ? s.y : B->Extents.y);
        }
        if (s.z <= -B->Extents.z) {
            D += ScaleFwd(B->Extents.z, *(VuVec *)&Box->Transform->m[2][0]);
        } else {
            D -= *(VuVec *)&Box->Transform->m[2][0] * (s.z < B->Extents.z ? s.z : B->Extents.z);
        }
        float Depth = D.x * D.x + D.y * D.y + D.z * D.z;
        if (Depth < E->SqrRadius) {
            Depth = sqrtf(Depth);
            VuVec Norm;
            float inv;
            inv = -1.0f / Depth;
            Norm.x = D.x * inv;
            Norm.y = inv * D.y;
            Norm.z = inv * D.z;
            VuVec Point;
            Point.x = S.x - D.x;
            Point.y = S.y - D.y;
            Point.z = S.z - D.z;
            void *mem;
            mem = Memory::Alloc(sizeof(ContactPoint2));
            if (mem) {
                ContactPoint2 *Cp = (ContactPoint2 *)mem;
                InitContact(Cp, Point, Norm, E->Radius - Depth, 1, Box->MyMaterial, Ellipse->MyMaterial);
                Cp->Next = Manifold;
                Manifold = Cp;
            }
        }
    } while (1.0f <= E->YScale && (t = t + 1.0f, 2.0f > t));
    return Manifold;
}
