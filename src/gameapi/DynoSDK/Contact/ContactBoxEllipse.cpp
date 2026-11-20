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
        VuVec D;
        VuVec s;
        S.x = Ellipse->Position().x;
        S.y = t * Offset + Ellipse->Position().y;
        S.z = Ellipse->Position().z;
        S.w = Ellipse->Position().w;
        D.x = S.x - Box->Position().x;
        D.y = S.y - Box->Position().y;
        D.z = S.z - Box->Position().z;
        s = D;
        NuVecInvMtxRotate((NUVEC *)&s, (NUVEC *)&D, (NUMTX *)Box->Transform);
        if (-B->Extents.x < s.x) {
            float c = s.x;
            if (B->Extents.x <= s.x) {
                c = B->Extents.x;
            }
            D.x = D.x - c * M[0];
            D.y = D.y - c * M[1];
            D.z = D.z - c * M[2];
        } else {
            D.x = B->Extents.x * M[0] + D.x;
            D.y = B->Extents.x * M[1] + D.y;
            D.z = B->Extents.x * M[2] + D.z;
        }
        if (-B->Extents.y < s.y) {
            float c = s.y;
            if (B->Extents.y <= s.y) {
                c = B->Extents.y;
            }
            D.x = D.x - c * M[4];
            D.y = D.y - c * M[5];
            D.z = D.z - c * M[6];
        } else {
            D.x = B->Extents.y * M[4] + D.x;
            D.y = B->Extents.y * M[5] + D.y;
            D.z = B->Extents.y * M[6] + D.z;
        }
        if (-B->Extents.z < s.z) {
            float c = s.z;
            if (B->Extents.z <= s.z) {
                c = B->Extents.z;
            }
            D.x = D.x - c * M[8];
            D.y = D.y - c * M[9];
            D.z = D.z - c * M[10];
        } else {
            D.x = B->Extents.z * M[8] + D.x;
            D.y = B->Extents.z * M[9] + D.y;
            D.z = B->Extents.z * M[10] + D.z;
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
