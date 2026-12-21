#define DYNO_INLINE_NEW
#include <string.h>
#include <new>
extern "C" {
#include "nuvec.h"
}
#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"
#include "Geoms/Geom.h"

/* gameapi/DynoSDK/Contact/ContactConvexConvex.cpp: the GJK manifold for any pair of convex
 * shapes: penetration depth and normal from GJK/EPA, then the two shapes' support features
 * (point, edge or face) are clipped against each other. */

// GLOBAL: BIONICLE 0x3543770
GjkFeature FeatureA;

// GLOBAL: BIONICLE 0x3543600
GjkFeature FeatureB;

/* The plane's dot product with a corner (PS2: an inlined dot, fDot); the y and z products are
 * summed first (0x5a7950-0x5a7976). */
static __forceinline float ClipDot(const VuVec &a, const VuVec &b) {
    return a.x * b.x + (a.y * b.y + a.z * b.z);
}

/* The polygon Poly (NumPoints corners) clipped against each of NumPlanes planes (xyz normal,
 * w offset; the inside is where the signed distance is negative); the result goes to Result
 * and the number of corners is returned. */
// FUNCTION: BIONICLE 0x5a78d0
int ClipPolyToPlanes(int NumPlanes, int NumPoints, VuVec *Poly, VuVec *Planes, VuVec *Result) {
    int InSetSize = NumPoints;
    VuVec *InSet = Poly;
    int OutSetSize = 0;
    VuVec *OutSet = Result;

    VuVec Buffer[16];
    /* As ClipQuadToBoxFace: indexed, each output through OutSet[OutSetSize++] and the crossing
     * point through the operators (the PS2's QminusP and Lamda). The original keeps the count
     * in memory (inc [esp+0x14] at 0x5a7991) and copies the buffer back after the loop
     * (0x5a7b45). The two dot products go through ClipDot (the PS2 lists an inlined dot for
     * each), whose parentheses keep the original's grouping, x + (y + z), under the original's
     * xor of the two tests (0x5a79cf); an unparenthesised sum is regrouped there. */
    for (char ClipPlane = 0; ClipPlane < NumPlanes; ClipPlane++) {
        VuVec &Plane = Planes[ClipPlane];
        for (int i = 0; i < InSetSize; i++) {
            VuVec &P = InSet[i];
            VuVec &Q = (i + 1 == InSetSize) ? InSet[0] : InSet[i + 1];
            float PDot = ClipDot(Plane, P);
            float QDot = ClipDot(Plane, Q);
            float PSign = PDot - Plane.w;
            float QSign = QDot - Plane.w;
            if (PSign < 0.0f) {
                OutSet[OutSetSize++] = P;
            }
            if ((PSign < 0.0f) ^ (QSign < 0.0f)) {
                VuVec QminusP = Q - P;
                float Lamda = PSign / (PDot - QDot);
                OutSet[OutSetSize++] = P + QminusP * Lamda;
            }
        }
        if (OutSet == Result) {
            OutSet = Buffer;
            InSet = Result;
        } else {
            InSet = Buffer;
            OutSet = Result;
        }
        InSetSize = OutSetSize;
        OutSetSize = 0;
    }
    if (OutSet == Result) {
        memcpy(Result, Buffer, InSetSize * sizeof(VuVec));
    }
    return InSetSize;
}

static __forceinline VuVec NegFwd(const VuVec &v) {
    VuVec r;
    r.x = -v.x;
    r.y = -v.y;
    r.z = -v.z;
    return r;
}

/* The point's constructor, expanded in place here (it is out of line for the other sites). */
static __forceinline void InitContact(ContactPoint2 *C, VuVec &P, VuVec &N, float D, unsigned int H, Material *A, Material *B) {
    C->Point = P;
    C->Normal = N;
    C->Depth = D;
    C->Hash = H;
    C->Next = 0;
    C->MaterialA = A;
    C->MaterialB = B;
    C->TerrainType = 0;
}

/* The clipped corners' store: the original's guard for it has no constructor loop, so its
 * type's constructor is empty. */
struct __declspec(align(16)) ContactsHolder {
    float v[50 * 4];
    ContactsHolder() {
    }
    operator VuVec *() {
        return (VuVec *)v;
    }
};

/* Contact points for two features, A's against B's, along Normal (A to B). */
// FUNCTION: BIONICLE 0x5a7b80
void ClipFeatures(ContactPoint2 *&Manifold, GjkFeature *Fa, GjkFeature *Fb, VuVec &Normal, float Depth) {
    VuVec OrigonalNorm = -Normal;

    if (Fa->NumPoints > Fb->NumPoints) {
        GjkFeature *Temp = Fa;
        Fa = Fb;
        Fb = Temp;
        Normal = -Normal;
    }
    if (Fa->NumPoints == 1) {
        VuVec v = ScaleFwd(Fa->Radius, Normal);
        VuVec Point = v.AddFwd(Fa->Cp);
        ContactPoint2 *Cp = new (0) ContactPoint2(Point, OrigonalNorm, Depth, 0, 0, 0, 0);
        Cp->Next = Manifold;
        Manifold = Cp;
        return;
    }
    if (Fa->NumPoints == 2 && 2 == Fb->NumPoints) {
        VuVec Point = Fa->Cp + Normal * Fa->Radius;
        ContactPoint2 *Cp = new ContactPoint2(Point, OrigonalNorm, Depth, 0, 0, 0, 0);
        Cp->Next = Manifold;
        Manifold = Cp;
    } else {
        static VuVec Planes[20];
        for (int i = 0; i < Fb->NumPoints;) {
            i++;
            int j = i % Fb->NumPoints;
            VuVec Edge = SubFwd(Fb->Points[j], Fb->Points[i - 1]);
            NuVecCross((NUVEC *)&Planes[i - 1], (NUVEC *)&Normal, (NUVEC *)&Edge);
            if (!Fb->ReverseWinding) {
                Planes[i - 1] = NegFwd(Planes[i - 1]);
            }
            float wzx = Planes[i - 1].z * Fb->Points[i - 1].z + Planes[i - 1].x * Fb->Points[i - 1].x;
            Planes[i - 1].w = wzx + Fb->Points[i - 1].y * Planes[i - 1].y;
        }
        static ContactsHolder Contacts;
        int NumContacts = ClipPolyToPlanes(Fb->NumPoints, Fa->NumPoints, Fa->Points, Planes, Contacts);
        float RadSum = Fb->Radius + Fa->Radius;
        for (int i = 0; i < NumContacts; i++) {
            VuVec d = SubFwd(Contacts[i], Fb->Points[0]);
            float fDot = (Normal.y * Fb->Normal.y + Fb->Normal.x * Normal.x) + Fb->Normal.z * Normal.z;
            if (fDot != 0.0f) {
                float dzy = d.z * Fb->Normal.z + d.y * Fb->Normal.y;
                float depth = (dzy + d.x * Fb->Normal.x) / fDot + RadSum;
                if (depth > 0.0f) {
                    VuVec Point = Contacts[i];
                    Point += ScaleFwd(Fa->Radius, OrigonalNorm);
                    ContactPoint2 *Cq = (ContactPoint2 *)DynoMemBase::operator new(sizeof(ContactPoint2), 0);
                    if (Cq) {
                        InitContact(Cq, Point, OrigonalNorm, depth, i + 1, 0, 0);
                    }
                    Cq->Next = Manifold;
                    Manifold = Cq;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x5a81a0
void GetManifoldConvex(ContactPoint2 *&Manifold, GjkConvex &A, GjkConvex &B) {
    VuVec Normal;
    float PenDepth = GjkConvex::PenDepth(A, B, FeatureA.Cp, FeatureB.Cp, Normal) - 0.001f;
    if (!(PenDepth <= 0.0f)) {
        VuVec MinusNorm = -Normal;
        Normal.w = FeatureB.Cp.x * Normal.x + FeatureB.Cp.y * Normal.y + FeatureB.Cp.z * Normal.z;
        MinusNorm.w = FeatureA.Cp.x * MinusNorm.x + FeatureA.Cp.y * MinusNorm.y + FeatureA.Cp.z * MinusNorm.z;
        A.SupportFeature(Normal, FeatureA);
        B.SupportFeature(MinusNorm, FeatureB);
        ClipFeatures(Manifold, &FeatureA, &FeatureB, Normal, PenDepth);
    }
}

// FUNCTION: BIONICLE 0x5a82c0
ContactPoint2 *GetManifoldConvexConvex(Geom *convex0, Geom *convex1) {
    ContactPoint2 *Manifold = 0;
    GetManifoldConvex(Manifold, *(GjkConvex *)convex0, *(GjkConvex *)convex1);
    return Manifold;
}
