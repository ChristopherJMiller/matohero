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
static __forceinline VuVec SubFwd(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

static __forceinline VuVec ScaleBack(const VuVec &v, float s) {
    VuVec r;
    r.x = v.x * s;
    r.y = v.y * s;
    r.z = v.z * s;
    return r;
}

// FUNCTION: BIONICLE 0x5a78d0
int ClipPolyToPlanes(int NumPlanes, int NumPoints, VuVec *Poly, VuVec *Planes, VuVec *Result) {
    VuVec Buffer[16];
    VuVec *InSet = Poly;
    VuVec *OutSet = Result;
    int OutSetSize;
    char ClipPlane = 0;

    if (0 < NumPlanes) {
        do {
            OutSetSize = 0;
            VuVec &Plane = Planes[ClipPlane];
            int i = 0;
            if (0 < NumPoints) {
                VuVec *Out = OutSet;
                VuVec *Pp = InSet;
                do {
                    VuVec &P = *Pp;
                    i++;
                    VuVec &Q = (i != NumPoints) ? Pp[1] : InSet[0];
                    float PDot = Plane.x * P.x + Plane.y * P.y + Plane.z * P.z;
                    float QDot = Plane.x * Q.x + Plane.z * Q.z + Q.y * Plane.y;
                    float PSign = PDot - Plane.w;
                    bool Inside = PSign < 0.0f;
                    if (Inside) {
                        OutSetSize++;
                        *Out = P;
                        Out++;
                    }
                    if ((QDot - Plane.w < 0.0f) != Inside) {
                        OutSetSize++;
                        float Lamda = PSign / (PDot - QDot);
                        VuVec Edge = SubFwd(Q, P);
                        VuVec Step = ScaleBack(Edge, Lamda);
                        VuVec Hit = Step.AddFwd(P);
                        *Out = Hit;
                        Out++;
                    }
                    Pp++;
                } while (i < NumPoints);
            }
            if (OutSet == Result) {
                OutSet = Buffer;
                InSet = Result;
            } else {
                InSet = Buffer;
                OutSet = Result;
            }
            ClipPlane++;
            NumPoints = OutSetSize;
        } while (ClipPlane < NumPlanes);
        if (OutSet != Result) {
            return OutSetSize;
        }
    }
    memcpy(Result, Buffer, NumPoints * sizeof(VuVec));
    return NumPoints;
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
        VuVec v = Normal * Fa->Radius;
        VuVec Point = v + Fa->Cp;
        ContactPoint2 *Cp = new (0) ContactPoint2(Point, OrigonalNorm, Depth, 0, 0, 0, 0);
        if (Cp) {
            Cp->Next = Manifold;
            Manifold = Cp;
        }
        return;
    }
    VuVec v = OrigonalNorm;
    if (Fa->NumPoints != 2 || Fb->NumPoints != 2) {
        static VuVec Planes[20];
        for (int i = 0; i < Fb->NumPoints;) {
            i++;
            int j = i % Fb->NumPoints;
            VuVec Edge;
            Edge.x = Fb->Points[j].x - Fb->Points[i - 1].x;
            Edge.y = Fb->Points[j].y - Fb->Points[i - 1].y;
            Edge.z = Fb->Points[j].z - Fb->Points[i - 1].z;
            NuVecCross((NUVEC *)&Planes[i - 1], (NUVEC *)&Normal, (NUVEC *)&Edge);
            if (!Fb->ReverseWinding) {
                Planes[i - 1].x = -Planes[i - 1].x;
                Planes[i - 1].y = -Planes[i - 1].y;
                Planes[i - 1].z = -Planes[i - 1].z;
            }
            Planes[i - 1].w = Fb->Points[i - 1].y * Planes[i - 1].y + Planes[i - 1].x * Fb->Points[i - 1].x + Planes[i - 1].z * Fb->Points[i - 1].z;
        }
        static VuVec Contacts[50];
        int NumContacts = ClipPolyToPlanes(Fb->NumPoints, Fa->NumPoints, Fa->Points, Planes, Contacts);
        float RadSum = Fb->Radius + Fa->Radius;
        for (int i = 0; i < NumContacts; i++) {
            float fDot = Normal.z * Fb->Normal.z + Fb->Normal.x * Normal.x + Normal.y * Fb->Normal.y;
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
    VuVec Offset = v * Fa->Radius;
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
