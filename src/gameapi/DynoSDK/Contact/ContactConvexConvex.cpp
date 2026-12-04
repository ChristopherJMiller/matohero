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

/* The polygon Poly (NumPoints corners) clipped against each of NumPlanes planes (xyz normal,
 * w offset; the inside is where the signed distance is negative); the result goes to Result
 * and the number of corners is returned. */
// FUNCTION: BIONICLE 0x5a78d0
int ClipPolyToPlanes(int NumPlanes, int NumPoints, VuVec *Poly, VuVec *Planes, VuVec *Result) {
    int InSetSize = NumPoints;
    VuVec *InSet = Poly;
    VuVec *OutSet = Result;
    int OutSetSize = 0;
    char ClipPlane = 0;

    VuVec Buffer[16];
    if (0 < NumPlanes) {
        do {
            VuVec &Plane = Planes[ClipPlane];
            int i = 0;
            VuVec *Out = OutSet;
            if (0 < InSetSize) {
                VuVec *Pp = InSet;
                do {
                    VuVec &P = *Pp;
                    i++;
                    VuVec &Q = (i != InSetSize) ? Pp[1] : InSet[0];
                    float Pz = Plane.z * P.z;
                    float Py = Plane.y * P.y;
                    float Px = Plane.x * P.x;
                    float PDot = Pz + Py + Px;
                    float Qy = Q.y * Plane.y;
                    float Qz = Plane.z * Q.z;
                    float Qx = Plane.x * Q.x;
                    float QDot = Qy + Qz + Qx;
                    float PSign = PDot - Plane.w;
                    float QSign = QDot - Plane.w;
                    if (PSign < 0.0f) {
                        OutSetSize++;
                        *Out = P;
                        Out++;
                    }
                    if ((QSign < 0.0f) != (PSign < 0.0f)) {
                        OutSetSize++;
                        float Lamda = PSign / (PDot - QDot);
                        VuVec Edge = SubFwd(Q, P);
                        VuVec Step;
                        Step = ScaleBack(Edge, Lamda);
                        VuVec Hit = Step.AddFwd(P);
                        *Out = Hit;
                        Out++;
                    }
                    Pp++;
                } while (i < InSetSize);
            }
            if (OutSet == Result) {
                OutSet = Buffer;
                InSet = Result;
            } else {
                InSet = Buffer;
                OutSet = Result;
            }
            ClipPlane++;
            InSetSize = OutSetSize;
            OutSetSize = 0;
        } while (ClipPlane < NumPlanes);
        if (OutSet != Result) {
            return InSetSize;
        }
    }
    memcpy(Result, Buffer, InSetSize * sizeof(VuVec));
    return InSetSize;
}

static __forceinline VuVec NegFwd(const VuVec &v) {
    VuVec r;
    r.x = -v.x;
    r.y = -v.y;
    r.z = -v.z;
    return r;
}

/* Contact points for two features, A's against B's, along Normal (A to B). */
// FUNCTION: BIONICLE 0x5a7b80
void ClipFeatures(ContactPoint2 *&Manifold, GjkFeature *Fa, GjkFeature *Fb, VuVec &Normal, float Depth) {
    VuVec OrigonalNorm = -Normal;

    if (Fb->NumPoints < Fa->NumPoints) {
        GjkFeature *Temp = Fa;
        Fa = Fb;
        Normal = OrigonalNorm;
        Fb = Temp;
    }
    if (Fa->NumPoints == 1) {
        VuVec v = ScaleFwd(Fa->Radius, Normal);
        VuVec Point = v.AddFwd(Fa->Cp);
        ContactPoint2 *Cp = new (0) ContactPoint2(Point, OrigonalNorm, Depth, 0, 0, 0, 0);
        if (Cp) {
            Cp->Next = Manifold;
            Manifold = Cp;
        }
        return;
    }
    if (Fa->NumPoints != 2 || Fb->NumPoints != 2) {
        static VuVec Planes[20];
        for (int i = 0; i < Fb->NumPoints;) {
            i++;
            int j = i % Fb->NumPoints;
            VuVec Edge = SubFwd(Fb->Points[j], Fb->Points[i - 1]);
            NuVecCross((NUVEC *)&Planes[i - 1], (NUVEC *)&Normal, (NUVEC *)&Edge);
            if (!Fb->ReverseWinding) {
                Planes[i - 1] = NegFwd(Planes[i - 1]);
            }
            Planes[i - 1].w = Fb->Points[i - 1].y * Planes[i - 1].y + Planes[i - 1].x * Fb->Points[i - 1].x + Planes[i - 1].z * Fb->Points[i - 1].z;
        }
        static VuVec Contacts[50];
        int NumContacts = ClipPolyToPlanes(Fb->NumPoints, Fa->NumPoints, Fa->Points, Planes, Contacts);
        float RadSum = Fb->Radius + Fa->Radius;
        for (int i = 0; i < NumContacts; i++) {
            float fDot = (Normal.y * Fb->Normal.y + Fb->Normal.x * Normal.x) + Normal.z * Fb->Normal.z;
            if (fDot != 0.0f) {
                float depth = ((Contacts[i].x - Fb->Points[0].x) * Fb->Normal.x + (Contacts[i].y - Fb->Points[0].y) * Fb->Normal.y + (Contacts[i].z - Fb->Points[0].z) * Fb->Normal.z) / fDot + RadSum;
                if (0.0f < depth) {
                    VuVec CPoint;
                    CPoint.x = OrigonalNorm.x * Fa->Radius + Contacts[i].x;
                    CPoint.y = OrigonalNorm.y * Fa->Radius + Contacts[i].y;
                    CPoint.z = OrigonalNorm.z * Fa->Radius + Contacts[i].z;
                    CPoint.w = Contacts[i].w;
                    ContactPoint2 *Cp = new (0) ContactPoint2(CPoint, OrigonalNorm, depth, i + 1, 0, 0, 0);
                    if (Cp) {
                        Cp->Next = Manifold;
                        Manifold = Cp;
                    }
                }
            }
        }
        return;
    }
    VuVec Offset = Normal * Fa->Radius;
    VuVec Point = Offset + Fa->Cp;
    ContactPoint2 *Cp = new ContactPoint2(Point, OrigonalNorm, Depth, 0, 0, 0, 0);
    Cp->Next = Manifold;
    Manifold = Cp;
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
