#include <math.h>
#include <new>
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Contact/ContactShapes.h"

/* x clamped to 0..1. */
// FUNCTION: BIONICLE 0x5a4100
float Clamp01(float x) {
    if (x > 1.0f) {
        return 1.0f;
    }
    if (x < 0.0f) {
        return 0.0f;
    }
    return x;
}

/* The closest points of two segments P1 + D1 s and P2 + D2 t (PS2: GeometryFuncs
 * ClosestPointsLineLine). Returns how many closest pairs there are, 2 when the segments
 * are parallel and overlap along their length (the second pair is s2, t2). */
static __forceinline VuVec SubFwd(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

// FUNCTION: BIONICLE 0x5a4140
int ClosestPointsLineLine(VuVec *P1, VuVec *D1, VuVec *P2, VuVec *D2, float *s, float *t, float *s2, float *t2) {
    VuVec BminusA = SubFwd(*P1, *P2);
    float a = D1->z * D1->z + D1->y * D1->y + D1->x * D1->x;
    float e = D2->z * D2->z + D2->y * D2->y + D2->x * D2->x;
    float f = BminusA.y * D2->y + BminusA.x * D2->x + BminusA.z * D2->z;
    if (a <= 0.0001f) {
        if (e <= 0.0001f) {
            *t = 0.0f;
            *s = 0.0f;
            return 1;
        }
        f = f / e;
        *s = 0.0f;
        if (f <= 1.0f) {
            if (f < 0.0f) {
                f = 0.0f;
            }
            *t = f;
            return 1;
        }
        *t = 1.0f;
        return 1;
    }
    float c = BminusA.y * D1->y + BminusA.z * D1->z + BminusA.x * D1->x;
    if (e <= 0.0001f) {
        *t = 0.0f;
        *s = Clamp01(-(c / a));
        return 1;
    }
    float b = D1->y * D2->y + D1->x * D2->x + D1->z * D2->z;
    float denom = e * a - b * b;
    if (denom == 0.0f) {
        *s = 0.0f;
    } else {
        *s = Clamp01((b * f - c * e) / denom);
    }
    e = 1.0f / e;
    float tt = (b * *s + f) * e;
    *t = tt;
    if (0.0f <= tt) {
        if (tt > 1.0f) {
            *t = 1.0f;
            *s = Clamp01((b - c) / a);
        }
    } else {
        *t = 0.0f;
        *s = Clamp01(-(c / a));
    }
    if (fabsf(denom) <= 0.0001f) {
        return 1;
    }
    *s2 = 1.0f;
    tt = (b + f) * e;
    *t2 = tt;
    if (0.0f <= tt) {
        if (tt <= 1.0f) {
            return 2;
        }
        *t2 = 1.0f;
        a = (b - c) / a;
    } else {
        *t2 = 0.0f;
        a = -(c / a);
    }
    *s2 = Clamp01(a);
    return 2;
}

// FUNCTION: BIONICLE 0x5a4460
ContactPoint2 *GetManifoldCapsuleCapsule(Geom *CapsuleA, Geom *CapsuleB) {
    CapsuleView *A = (CapsuleView *)CapsuleA;
    CapsuleView *B = (CapsuleView *)CapsuleB;
    VuVec &AxisA = *(VuVec *)&CapsuleA->Transform->m[1][0];
    VuVec &AxisB = *(VuVec *)&CapsuleB->Transform->m[1][0];
    VuVec StartA;
    VuVec StartB;
    VuVec EndB;
    VuVec DirA;
    VuVec DirB;
    VuVec PointA;
    VuVec PointB;
    VuVec Norm;
    float s;
    float t;
    float s2;
    int NumPoints;

    StartA.x = CapsuleA->Position().x - A->HalfLength * AxisA.x;
    StartA.y = CapsuleA->Position().y - A->HalfLength * AxisA.y;
    StartA.z = CapsuleA->Position().z - A->HalfLength * AxisA.z;
    StartB.x = CapsuleB->Position().x - B->HalfLength * AxisB.x;
    StartB.y = CapsuleB->Position().y - B->HalfLength * AxisB.y;
    StartB.z = CapsuleB->Position().z - B->HalfLength * AxisB.z;
    EndB.x = B->HalfLength * AxisB.x + CapsuleB->Position().x;
    EndB.y = B->HalfLength * AxisB.y + CapsuleB->Position().y;
    EndB.z = B->HalfLength * AxisB.z + CapsuleB->Position().z;
    DirA.x = (A->HalfLength * AxisA.x + CapsuleA->Position().x) - StartA.x;
    DirA.y = (A->HalfLength * AxisA.y + CapsuleA->Position().y) - StartA.y;
    DirA.z = (A->HalfLength * AxisA.z + CapsuleA->Position().z) - StartA.z;
    DirB.x = EndB.x - StartB.x;
    DirB.y = EndB.y - StartB.y;
    DirB.z = EndB.z - StartB.z;
    ContactPoint2 *Manifold = 0;
    NumPoints = ClosestPointsLineLine(&StartA, &DirA, &StartB, &DirB, &s, &t, &s2, (float *)&NumPoints);
    PointA.x = DirA.x * s + StartA.x;
    PointA.y = DirA.y * s + StartA.y;
    PointA.z = DirA.z * s + StartA.z;
    PointB.x = DirB.x * t + StartB.x;
    PointB.y = DirB.y * t + StartB.y;
    PointB.z = DirB.z * t + StartB.z;
    Norm.x = PointA.x - PointB.x;
    Norm.y = PointA.y - PointB.y;
    Norm.z = PointA.z - PointB.z;
    float RadSum = B->Radius + A->Radius;
    float Sqr = Norm.x * Norm.x + Norm.y * Norm.y + Norm.z * Norm.z;
    if (Sqr != 0.0f && Sqr <= RadSum * RadSum) {
        float Depth = RadSum - sqrtf(Sqr);
        float inv = 1.0f / sqrtf(Sqr);
        Norm.x = Norm.x * inv;
        Norm.y = Norm.y * inv;
        Norm.z = Norm.z * inv;
        VuVec Point;
        Point.x = PointA.x - Norm.x * A->Radius;
        Point.y = PointA.y - Norm.y * A->Radius;
        Point.z = PointA.z - Norm.z * A->Radius;
        ContactPoint2 *Cp = new ContactPoint2(Point, Norm, Depth, 0, CapsuleA->MyMaterial, CapsuleB->MyMaterial, 0);
        if (Cp) {
            Cp->Next = 0;
            Manifold = Cp;
        }
        if (NumPoints == 2) {
            VuVec Step = DirB * s2;
            VuVec Point2 = Point + Step;
            Cp = new ContactPoint2(Point2, Norm, Depth, 0, CapsuleA->MyMaterial, CapsuleB->MyMaterial, 0);
            if (Cp) {
                Cp->Next = Manifold;
                Manifold = Cp;
            }
        }
        return Manifold;
    }
    return 0;
}
