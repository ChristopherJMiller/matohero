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

/* The ellipse is tested as three spheres of its radius along its axis (at -1, 0 and +1
 * times the distance YScale - Radius), each against the box like GetManifoldBoxSphere. */
// FUNCTION: BIONICLE 0x5a5bf0
ContactPoint2 *GetManifoldBoxEllipse(Geom *Box, Geom *Ellipse) {
    BoxGeom *B = (BoxGeom *)Box;
    EllipseView *E = (EllipseView *)Ellipse;
    float *M = &Box->Transform->m[0][0];
    ContactPoint2 *Manifold = 0;
    float Offset = E->YScale - E->Radius;
    float t = -1.0f;

    do {
        VuVec S;
        VuVec s;
        S.x = Ellipse->Position().x;
        S.y = t * Offset + Ellipse->Position().y;
        S.z = Ellipse->Position().z;
        S.w = Ellipse->Position().w;
        VuVec D = SubFwd(S, Box->Position());
        s = D;
        NuVecInvMtxRotate((NUVEC *)&s, (NUVEC *)&D, (NUMTX *)Box->Transform);
        if (-B->Extents.x < s.x) {
            D -= *(VuVec *)&M[0] * (s.x < B->Extents.x ? s.x : B->Extents.x);
        } else {
            D += ScaleFwd(B->Extents.x, *(VuVec *)&M[0]);
        }
        if (-B->Extents.y < s.y) {
            D -= *(VuVec *)&M[4] * (s.y < B->Extents.y ? s.y : B->Extents.y);
        } else {
            D += ScaleFwd(B->Extents.y, *(VuVec *)&M[4]);
        }
        if (-B->Extents.z < s.z) {
            D -= *(VuVec *)&M[8] * (s.z < B->Extents.z ? s.z : B->Extents.z);
        } else {
            D += ScaleFwd(B->Extents.z, *(VuVec *)&M[8]);
        }
        float Depth = D.x * D.x + D.y * D.y + D.z * D.z;
        if (Depth < E->SqrRadius) {
            Depth = sqrtf(Depth);
            VuVec Norm;
            float inv = -1.0f / Depth;
            Norm.x = D.x * inv;
            Norm.y = D.y * inv;
            Norm.z = D.z * inv;
            VuVec Point;
            Point.x = S.x - D.x;
            Point.y = S.y - D.y;
            Point.z = S.z - D.z;
            void *mem = Memory::Alloc(sizeof(ContactPoint2));
            if (mem) {
                ContactPoint2 *Cp = new (mem) ContactPoint2(Point, Norm, E->Radius - Depth, 1, Box->MyMaterial, Ellipse->MyMaterial, 0);
                Cp->Next = Manifold;
                Manifold = Cp;
            }
        }
    } while (1.0f <= E->YScale && (t = t + 1.0f, t < 2.0f));
    return Manifold;
}
