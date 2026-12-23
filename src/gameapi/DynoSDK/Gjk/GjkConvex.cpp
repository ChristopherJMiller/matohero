#include <math.h>
#define DYNO_GJKCTOR_ATTR
#include "Gjk/GjkSimplex.h"
#include "Gjk/GjkConvex.h"

/* gameapi/DynoSDK/Gjk/GjkConvex.cpp: the GJK driver and the simplex's small methods (the
 * PS2 file holds them too; PC addresses 0x5a82f0-0x5a9a10). GjkConvex::GetRadius and
 * SupportFeature live in Geoms/Geom.cpp. */

#define FLT_MAX_ 3.402823466e+38f
#define EPS_ 1.1920929e-7f

// SYNTHETIC: BIONICLE 0x5a8e90
// GjkConvex::`scalar deleting destructor'

/* The implicit destructor: no vptr store, which an explicit one would have (the class is
 * abstract). */
// SYNTHETIC: BIONICLE 0x5a82f0
// GjkConvex::~GjkConvex



// GLOBAL: BIONICLE 0x35438e0
GjkSimplex Simplex;

// FUNCTION: BIONICLE 0x5a8f70
void GjkSimplex::AddVertex(VuVec &v) {
    LastPointIndex = 0;
    LastPoint = 1;
    while (SimplexMap & LastPoint) {
        LastPointIndex++;
        LastPoint <<= 1;
    }
    Simplex[LastPointIndex] = v;
    Simplex[LastPointIndex].w = v.Dot(v);
    PointMap = SimplexMap | LastPoint;
    UpdateEdgeCache();
    ComputeDeterminants();
}

// FUNCTION: BIONICLE 0x5a8300
bool GjkSimplex::ContainsPoint(VuVec &v) {
    char i;
    char bit;

    for (i = 0, bit = 1; i < 4; i++, bit <<= 1) {
        if (PointMap & bit) {
            if (Simplex[i] == v) {
                return true;
            }
        }
    }
    return false;
}

// FUNCTION: BIONICLE 0x5a84f0
bool GjkSimplex::ValidSet(char s) {
    char i;
    char bit;

    for (i = 0, bit = 1; i < 4; i++, bit <<= 1) {
        if (PointMap & bit) {
            if (s & bit) {
                if (DetCache[s][i] <= 0.0f) {
                    return false;
                }
            } else {
                if (DetCache[bit | s][i] > 0.0f) {
                    return false;
                }
            }
        }
    }
    return true;
}

// FUNCTION: BIONICLE 0x5a8560
void GjkSimplex::ComputeVector(char s, VuVec &v) {
    char i;
    char bit;
    float sum;

    sum = 0.0f;
    v.Set(0.0f, 0.0f, 0.0f);
    MaxLengthSqr = 0.0f;
    for (i = 0, bit = 1; i < 4; i++, bit <<= 1) {
        if (s & bit) {
            sum += DetCache[s][i];
            MaxLengthSqr = MaxLengthSqr > Simplex[i].w ? MaxLengthSqr : Simplex[i].w;
            v += Simplex[i] * DetCache[s][i];
        }
    }
    v *= 1.0f / sum;
}

// FUNCTION: BIONICLE 0x5a8370
void GjkSimplex::GetClosestPoints(VuVec &Pa, VuVec &Pb) {
    char i;
    char bit;
    float sum;

    sum = 0.0f;
    Pa.Set(0.0f, 0.0f, 0.0f);
    Pb.Set(0.0f, 0.0f, 0.0f);
    for (i = 0, bit = 1; i < 4; i++, bit <<= 1) {
        if (SimplexMap & bit) {
            sum += DetCache[SimplexMap][i];
            Pa += SupportA[i] * DetCache[SimplexMap][i];
            Pb += SupportB[i] * DetCache[SimplexMap][i];
        }
    }
    sum = 1.0f / sum;
    Pa *= sum;
    Pb *= sum;
}

/* Johnson's distance subalgorithm: the determinants DetCache[set][i] of every subset of the
 * simplex that contains the newest vertex, from the edge and norm caches. */
// FUNCTION: BIONICLE 0x5a8810
inline void GjkSimplex::ComputeDeterminants() {
    DetCache[LastPoint][LastPointIndex] = 1.0f;
    char i;
    char b;
    for (i = 0, b = 1; i < 4; i++, b <<= 1) {
        if (SimplexMap & b) {
            char si = LastPoint | b;
            DetCache[si][i] = Simplex[LastPointIndex].Dot(EdgeCache[LastPointIndex][i]);
            DetCache[si][LastPointIndex] = Simplex[i].Dot(EdgeCache[i][LastPointIndex]);
            char j;
            char bj;
            for (j = 0, bj = 1; j < i; j++, bj <<= 1) {
                if (SimplexMap & bj) {
                    char k = i;
                    char s2 = bj | si;
                    if (!(NormCache[i][j] < NormCache[LastPointIndex][j])) {
                        k = LastPointIndex;
                    }
                    DetCache[s2][j] = Simplex[i].Dot(EdgeCache[k][j]) * DetCache[si][i] +
                                      Simplex[LastPointIndex].Dot(EdgeCache[k][j]) * DetCache[si][LastPointIndex];
                    char s3 = LastPoint | bj;
                    char k2 = LastPointIndex;
                    if (NormCache[j][i] < NormCache[LastPointIndex][i]) {
                        k2 = j;
                    }
                    DetCache[s2][i] = Simplex[j].Dot(EdgeCache[k2][i]) * DetCache[s3][j] +
                                      Simplex[LastPointIndex].Dot(EdgeCache[k2][i]) * DetCache[s3][LastPointIndex];
                    char sj = b | bj;
                    char k3 = i;
                    if (!(NormCache[i][LastPointIndex] < NormCache[j][LastPointIndex])) {
                        k3 = j;
                    }
                    DetCache[s2][LastPointIndex] =
                        Simplex[j].Dot(EdgeCache[k3][LastPointIndex]) * DetCache[sj][j] +
                        EdgeCache[k3][LastPointIndex].Dot(Simplex[i]) * DetCache[sj][i];
                }
            }
        }
    }
    if (PointMap == 0xf) {
        char k;
        if (NormCache[1][0] < NormCache[2][0]) {
            if (NormCache[1][0] < NormCache[3][0]) {
                k = 1;
            } else {
                k = 3;
            }
        } else {
            k = 2;
            if (!(NormCache[2][0] < NormCache[3][0])) {
                k = 3;
            }
        }
        DetCache[15][0] = (Simplex[3].Dot(EdgeCache[k][0]) * DetCache[14][3] +
                           Simplex[2].Dot(EdgeCache[k][0]) * DetCache[14][2]) +
                          Simplex[1].Dot(EdgeCache[k][0]) * DetCache[14][1];
        if (NormCache[0][1] < NormCache[2][1]) {
            if (NormCache[0][1] < NormCache[3][1]) {
                k = 0;
            } else {
                k = 3;
            }
        } else {
            k = 2;
            if (!(NormCache[2][1] < NormCache[3][1])) {
                k = 3;
            }
        }
        DetCache[15][1] = Simplex[0].Dot(EdgeCache[k][1]) * DetCache[13][0] +
                          Simplex[2].Dot(EdgeCache[k][1]) * DetCache[13][2] +
                          Simplex[3].Dot(EdgeCache[k][1]) * DetCache[13][3];
        if (NormCache[0][2] < NormCache[1][2]) {
            if (NormCache[0][2] < NormCache[3][2]) {
                k = 0;
            } else {
                k = 3;
            }
        } else {
            k = 1;
            if (!(NormCache[1][2] < NormCache[3][2])) {
                k = 3;
            }
        }
        DetCache[15][2] = (Simplex[1].Dot(EdgeCache[k][2]) * DetCache[11][1] +
                           Simplex[3].Dot(EdgeCache[k][2]) * DetCache[11][3]) +
                          Simplex[0].Dot(EdgeCache[k][2]) * DetCache[11][0];
        if (NormCache[0][3] < NormCache[1][3]) {
            if (NormCache[0][3] < NormCache[2][3]) {
                k = 0;
            } else {
                k = 2;
            }
        } else {
            k = 1;
            if (!(NormCache[1][3] < NormCache[2][3])) {
                k = 2;
            }
        }
        DetCache[15][3] = Simplex[0].Dot(EdgeCache[k][3]) * DetCache[7][0] +
                          Simplex[1].Dot(EdgeCache[k][3]) * DetCache[7][1] +
                          Simplex[2].Dot(EdgeCache[k][3]) * DetCache[7][2];
    }
}

// FUNCTION: BIONICLE 0x5a9040
bool GjkSimplex::GetClosestPoint(VuVec &v) {
    char s;

    s = SimplexMap;
    while (s != 0) {
        if ((s & SimplexMap) == s && ValidSet(LastPoint | s)) {
            SimplexMap = LastPoint | s;
            ComputeVector(SimplexMap, v);
            return true;
        }
        s--;
    }
    if (ValidSet(LastPoint)) {
        SimplexMap = LastPoint;
        MaxLengthSqr = Simplex[LastPointIndex].w;
        v = Simplex[LastPointIndex];
        return true;
    }
    return false;
}

// FUNCTION: BIONICLE 0x5a8eb0
VuVec MinkowskiDiff::SupportPoint(VuVec &v) {
#ifdef __clang__ /* cl binds the temporary to VuVec & (cmake/clang-compat.h) */
    return ConvexA->SupportPoint(v) - ConvexB->SupportPoint(bh_lvalue(-v));
#else
    return ConvexA->SupportPoint(v) - ConvexB->SupportPoint(-v);
#endif
}

// FUNCTION: BIONICLE 0x5a94c0
float GjkConvex::SqrDistance(VuVec &P, VuVec &v) {
    float SqrDistance;
    float fDot;

    Simplex.SimplexMap = 0;
    Simplex.PointMap = 0;
    SqrDistance = FLT_MAX_;
    do {
        VuVec w = P - SupportPoint(v);
        fDot = w.Dot(v);
        if (fDot > 0.0f && fDot * fDot > SqrDistance * FLT_MAX_) {
            return FLT_MAX_;
        }
        if (Simplex.ContainsPoint(w) || SqrDistance - fDot <= SqrDistance * 1.0000001e-6f) {
            break;
        }
        Simplex.AddVertex(w);
        if (!Simplex.GetClosestPoint(v)) {
            break;
        }
        SqrDistance = v.Dot(v);
    } while (Simplex.SimplexMap != 0xf && Simplex.MaxLengthSqr * EPS_ < SqrDistance);
    return SqrDistance;
}

// FUNCTION: BIONICLE 0x5a8670
inline void GjkSimplex::UpdateEdgeCache() {
    char i;
    char bit;

    for (i = 0, bit = 1; i < 4; i++, bit <<= 1) {
        if (SimplexMap & bit) {
            EdgeCache[i][LastPointIndex] = Simplex[i] - Simplex[LastPointIndex];
            EdgeCache[LastPointIndex][i] = -EdgeCache[i][LastPointIndex];
            VuVec &e = EdgeCache[i][LastPointIndex];
            NormCache[LastPointIndex][i] = e.x * e.x + e.y * e.y + e.z * e.z;
            NormCache[i][LastPointIndex] = NormCache[LastPointIndex][i];
        }
    }
}

// FUNCTION: BIONICLE 0x5a9100
float GjkConvex::Distance(GjkConvex &A, GjkConvex &B, VuVec &Pa, VuVec &Pb, float SqrMaxDist) {
    VuVec v;
    float SqrDist;
    float fDot;

    v.Set(1.0f, 0.0f, 0.0f);
    SqrDist = FLT_MAX_;
    do {
#ifdef __clang__ /* cl binds the temporary to VuVec & (cmake/clang-compat.h) */
        VuVec p = A.SupportPoint(bh_lvalue(-v));
#else
        VuVec p = A.SupportPoint(-v);
#endif
        VuVec q = B.SupportPoint(v);
        VuVec w = p - q;
        fDot = w.x * v.x + v.y * w.y + v.z * w.z;
        if (fDot > 0.0f && fDot * fDot > SqrDist * SqrMaxDist) {
            return FLT_MAX_;
        }
        if (Simplex.ContainsPoint(w) || SqrDist - fDot <= SqrDist * 1.0000001e-6f) {
            break;
        }
        Simplex.AddVertex(w);
        Simplex.SupportA[Simplex.LastPointIndex] = p;
        Simplex.SupportB[Simplex.LastPointIndex] = q;
        if (!Simplex.GetClosestPoint(v)) {
            break;
        }
        SqrDist = (v.z * v.z + v.y * v.y) + v.x * v.x;
    } while (Simplex.SimplexMap != 0xf && Simplex.MaxLengthSqr * EPS_ < SqrDist);
    if (SqrDist <= SqrMaxDist) {
        Simplex.GetClosestPoints(Pa, Pb);
    }
    return SqrDist;
}

// FUNCTION: BIONICLE 0x5a9370
float GjkConvex::PenDepth(GjkConvex &A, GjkConvex &B, VuVec &Pa, VuVec &Pb, VuVec &Norm) {
    float SqrDist;
    float rsum = A.GetRadius() + B.GetRadius();
    float mag;

    Simplex.SimplexMap = 0;
    Simplex.PointMap = 0;
    SqrDist = Distance(A, B, Pa, Pb, FLT_MAX_);
    if (SqrDist != FLT_MAX_) {
        if (SqrDist > 0.001f) {
            Norm = Pb - Pa;
            Norm *= 1.0f / (float)sqrt(SqrDist);
            return rsum - (float)sqrt(SqrDist);
        }
        if (Simplex.penDepth(A, B, Norm, Pa, Pb)) {
            mag = Norm.x * Norm.x + Norm.y * Norm.y + Norm.z * Norm.z;
            if (mag == 0.0f) {
                return -FLT_MAX_;
            }
            mag = (float)sqrt(mag);
            Norm *= 1.0f / mag;
            return mag + rsum;
        }
    }
    return -FLT_MAX_;
}

// FUNCTION: BIONICLE 0x5a9630
bool GjkConvex::GjkRayCast(VuVec &Origin, VuVec &Direction, float &Tofi) {

    float vd;
    VuVec a;
    VuVec w;
    float d;

    Tofi = 0.0f;
    VuVec x = Origin;
    VuVec v = Direction;
    float r = Direction.Dot(Direction);
    /* A while loop (the entry test folds: Tofi is 0): its condition reads Tofi back from memory,
     * as the original does (0x5a9880 fld [ebx]; a do/while compares the unrounded quotient kept
     * on the x87 stack). */
    while (Tofi < 1.0f) {
        d = SqrDistance(x, v);
        if (d <= 9.9999997e-05f) {
            return true;
        }
        if (d > r) {
            return false;
        }
        vd = (v.y * Direction.y + v.x * Direction.x) + v.z * Direction.z;
        if (vd > 0.0f) {
            return false;
        }
        a = x - v;
        w = a - Origin;
        Tofi = ((w.y * v.y + w.z * v.z) + w.x * v.x) / vd;
        x = Origin + Direction * Tofi;
    }
    return false;
}

// FUNCTION: BIONICLE 0x5a98e0
bool GjkConvex::TimeOfImpact(GjkConvex &A, GjkConvex &B, VuVec &VelA, VuVec &VelB, float &Tofi) {
    VuVec Direction;
    Direction = VelA - VelB;
    MinkowskiDiff MDiff(&A, &B);

#ifdef __clang__ /* cl binds the temporary to VuVec & (cmake/clang-compat.h) */
    return MDiff.GjkRayCast(bh_lvalue(VuVec(0.0f, 0.0f, 0.0f)), bh_lvalue(-Direction), Tofi);
#else
    return MDiff.GjkRayCast(VuVec(0.0f, 0.0f, 0.0f), -Direction, Tofi);
#endif
}

// FUNCTION: BIONICLE 0x5a9a10
bool GjkConvex::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec Direction = R.Normal * R.Length;
    bool Hit = GjkRayCast(R.Origin, Direction, Result.Tofi);

    if (Hit) {
        Result.Tofi = Result.Tofi * R.Length;
        Result.HitPoint = R.Origin + R.Normal * Result.Tofi;
    }
    return Hit;
}
