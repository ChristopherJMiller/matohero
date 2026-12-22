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

/* The e-small arm's clamp is a real call in the original (0x5a42ce-0x5a42d9) and only the
 * a-small arm's is inlined (0x5a4245): a separate inline copy for that one site. */
static inline float Clamp01In(float x) {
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
// FUNCTION: BIONICLE 0x5a4140
int ClosestPointsLineLine(VuVec *P1, VuVec *D1, VuVec *P2, VuVec *D2, float *s, float *t, float *s2, float *t2) {
    VuVec BminusA = SubFwd(*P1, *P2);
    float a = D1->z * D1->z + D1->y * D1->y + D1->x * D1->x;
    float e = D2->y * D2->y + D2->z * D2->z + D2->x * D2->x;
    float f = BminusA.y * D2->y + BminusA.x * D2->x + BminusA.z * D2->z;
    if (a <= 0.0001f) {
        if (e <= 0.0001f) {
            *t = 0.0f;
            *s = 0.0f;
            return 1;
        }
        f = f / e;
        *s = 0.0f;
        *t = Clamp01In(f);
        return 1;
    }
    float c = BminusA.y * D1->y + BminusA.z * D1->z + BminusA.x * D1->x;
    if (e <= 0.0001f) {
        *t = 0.0f;
        *s = Clamp01(-(c / a));
        return 1;
    }
    float b = (D1->z * D2->z + D2->x * D1->x) + D1->y * D2->y;
    float denom = e * a - b * b;
    if (denom != 0.0f) {
        *s = Clamp01((b * f - c * e) / denom);
    } else {
        *s = 0.0f;
    }
    e = 1.0f / e;
    float tt = (b * *s + f) * e;
    *t = tt;
    if (tt < 0.0f) {
        *t = 0.0f;
        *s = Clamp01(-(c / a));
    } else {
        if (tt > 1.0f) {
            *t = 1.0f;
            *s = Clamp01((b - c) / a);
        }
    }
    if (fabsf(denom) <= 0.0001f) {
        *s2 = 1.0f;
        tt = (b + f) * e;
        *t2 = tt;
        if (tt < 0.0f) {
            *t2 = 0.0f;
            a = -(c / a);
            *s2 = Clamp01(a);
        } else if (tt > 1.0f) {
            *t2 = 1.0f;
            a = (b - c) / a;
            *s2 = Clamp01(a);
        }
        return 2;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x5a4460
ContactPoint2 *GetManifoldCapsuleCapsule(Geom *CapsuleA, Geom *CapsuleB) {
    CapsuleView *A = (CapsuleView *)CapsuleA;
    CapsuleView *B = (CapsuleView *)CapsuleB;
    VuVec &AxisA = *(VuVec *)&CapsuleA->Transform->m[1][0];
    VuVec &PosA = *(VuVec *)&CapsuleA->Transform->m[3][0];
    float Alpha;
    float Beta;
    float Alpha2;

    VuVec P0 = SubFwd(PosA, ScaleFwd(A->HalfLength, AxisA));
    VuVec P1 = ScaleFwd(A->HalfLength, AxisA).AddFwd(PosA);
    VuVec &AxisB = *(VuVec *)&CapsuleB->Transform->m[1][0];
    VuVec &PosB = *(VuVec *)&CapsuleB->Transform->m[3][0];
    VuVec Q0 = SubFwd(PosB, ScaleFwd(B->HalfLength, AxisB));
    VuVec Q1 = ScaleFwd(B->HalfLength, AxisB).AddFwd(PosB);
    VuVec Pn = SubFwd(P1, P0);
    VuVec Qn = SubFwd(Q1, Q0);
    ContactPoint2 *Manifold = 0;
    int NumPoints;
    NumPoints = ClosestPointsLineLine(&P0, &Pn, &Q0, &Qn, &Alpha, &Beta, &Alpha2, (float *)&NumPoints);
    VuVec PointA = ScaleBack(Pn, Alpha);
    PointA = PointA.AddFwd(P0);
    VuVec &PointB = Qn;
    PointB = ScaleBack(Qn, Beta);
    PointB = PointB.AddFwd(Q0);
    VuVec Normal = SubFwd(PointA, PointB);
    float RadSum = B->Radius + A->Radius;
    /* z by index here and in the scaling below: the original keeps 1/length on the FPU stack
     * for the third product (fld [esp+0x2c]; fmul st(1) at 0x5a4908, and again at 0x5a4942). */
    float SqrZY = Normal.y * Normal.y + Normal[2] * Normal[2];
    float Sqr = SqrZY + Normal.x * Normal.x;
    if (Sqr != 0.0f && !(RadSum * RadSum < Sqr)) {
        float Depth = RadSum - sqrtf(Sqr);
        float inv = 1.0f / sqrtf(Sqr);
        Normal[0] = Normal[0] * inv;
        Normal[1] = Normal[1] * inv;
        Normal[2] = Normal[2] * inv;
        VuVec Point = ScaleFwd(A->Radius, Normal);
        VuVec Point1 = SubFwd(PointA, Point);
        ContactPoint2 *Cp = new ContactPoint2(Point1, Normal, Depth, 0, CapsuleA->MyMaterial, CapsuleB->MyMaterial, 0);
        if (Cp) {
            Cp->Next = 0;
            Manifold = Cp;
        }
        if (NumPoints == 2) {
            VuVec (VuVec::*Mul)(float) = &VuVec::operator*;
            VuVec Point2 = P0 + (Pn.*Mul)(Alpha2);
            Cp = new ContactPoint2(Point2, Normal, Depth, 0, CapsuleA->MyMaterial, CapsuleB->MyMaterial, 0);
            if (Cp) {
                Cp->Next = Manifold;
                Manifold = Cp;
            }
        }
        return Manifold;
    }
    return 0;
}
