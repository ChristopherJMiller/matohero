extern "C" {
#include "nuvec.h"
}
#include "Geoms/BoxGeom.h"
#include "Engine/Collider.h"
#include "Toolkit/DynoDraw.h"

/* A box shape (PS2: gameapi/DynoSDK/Geoms/BoxGeom.cpp). */

// SYNTHETIC: BIONICLE 0x59fde0
// BoxGeom::`scalar deleting destructor'

static __inline float AbsF(float f) {
    float r;

    *(int *)&r = *(int *)&f & 0x7fffffff;
    return r;
}

/* position + radius: the compiler flips the y and z lanes' operands, so the source has them
 * the other way round from x (the original's three lanes all load the position first). */
static __forceinline VuVec AddPosRadius(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x + b.x;
    r.y = b.y + a.y;
    r.z = b.z + a.z;
    return r;
}

// FUNCTION: BIONICLE 0x59fe10
BoxGeom::~BoxGeom() {
}

/* SphereGeom::EllipseCast's code (0x59f110, folded): a box casts an ellipse as a sphere. */
bool BoxGeom::EllipseCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    return SphereCast(R, Result, Flags);
}

// FUNCTION: BIONICLE 0x59f240
void BoxGeom::InitBox(const VuVec &e) {
    Extents.x = e.x;
    Extents.y = e.y;
    Extents.z = e.z;
}

// FUNCTION: BIONICLE 0x59f260
void BoxGeom::GetMinMax(VuVec &min, VuVec &max) {
    min = Position() - Radius;
    max = Position() + Radius;
}

// FUNCTION: BIONICLE 0x59f7d0
void BoxGeom::Render() {
    Transform->m[0][3] = 0.0f;
    Transform->m[1][3] = 0.0f;
    Transform->m[2][3] = 0.0f;
    Transform->m[3][3] = 1.0f;
    VuVec e(Extents.x, Extents.y, Extents.z);
    RenderBox(*Transform, e, 0xff00ffff);
}

// FUNCTION: BIONICLE 0x59fd40
float BoxGeom::Volume() {
    return Extents.z * Extents.y * Extents.x * 8.0f;
}

// FUNCTION: BIONICLE 0x59fd50
void BoxGeom::GetInertiaTensor(float Mass, VuMtx &I) {
    float a = Extents.x + Extents.x;
    float b = Extents.y + Extents.y;
    float c = Extents.z + Extents.z;
    I.Zero();
    float c2 = c * c;
    float b2 = b * b;
    float k = Mass * (1.0f / 12.0f);
    I[0].x = (b2 + c2) * k;
    float a2 = a * a;
    I[1].y = (c2 + a2) * k;
    I[2].z = (a2 + b2) * k;
}

// FUNCTION: BIONICLE 0x5a0630
Geom *BoxGeom::Clone() {
    VuVec MyExtents(Extents.x, Extents.y, Extents.z);
    return new BoxGeom(MyExtents);
}

// FUNCTION: BIONICLE 0x59f330
void BoxGeom::UpdateMinMax() {
    VuMtx F;
    float a01;
    float a02;
    float a11;
    float a12;
    float a21;
    float a22;
    F.m[0][0] = AbsF(Transform->m[0][0]);
    a01 = AbsF(Transform->m[0][1]);
    a02 = AbsF(Transform->m[0][2]);
    F.m[1][0] = AbsF(Transform->m[1][0]);
    a11 = AbsF(Transform->m[1][1]);
    a12 = AbsF(Transform->m[1][2]);
    F.m[2][0] = AbsF(Transform->m[2][0]);
    a21 = AbsF(Transform->m[2][1]);
    a22 = AbsF(Transform->m[2][2]);
    /* The original holds x and y on the x87 stack and stores z first (fstp [ecx+0x38] at
     * 0x59f42a, then fxch; fstp [ecx+0x30]; fstp [ecx+0x34]), and reloads Transform after the
     * stores (mov eax, [ecx+8] at 0x59f435), which stores through the index operator give. */
    float x = (F.m[2][0] * Extents[2] + F.m[1][0] * Extents[1]) + F.m[0][0] * Extents[0];
    float y = (a21 * Extents[2] + a11 * Extents[1]) + a01 * Extents[0];
    float z = (a22 * Extents[2] + a12 * Extents[1]) + a02 * Extents[0];
    Radius[2] = z;
    Radius[0] = x;
    Radius[1] = y;
    VuVec Min = Position() - Radius;
    VuVec Max = AddPosRadius(Position(), Radius);
    if (Proxy) {
        Proxy->SetMinMax(Min, Max);
    }
}

// FUNCTION: BIONICLE 0x59fc40
VuVec BoxGeom::SupportPoint(VuVec &v) {
    VuMtx *T = Transform;
    VuVec V;
    NuVecInvMtxRotate((NUVEC *)&V, (NUVEC *)&v, (NUMTX *)T);
    float ez = V.z < 0.0f ? -Extents.z : Extents.z;
    float ey = V.y < 0.0f ? -Extents.y : Extents.y;
    float ex = V.x < 0.0f ? -Extents.x : Extents.x;
    float px = ey * T->m[1][0] + ez * T->m[2][0] + ex * T->m[0][0];
    float py = ex * T->m[0][1] + ey * T->m[1][1] + ez * T->m[2][1];
    V.z = ex * T->m[0][2] + ey * T->m[1][2] + ez * T->m[2][2];
    V.x = px;
    V.y = py;
    return V.AddFwd(*(VuVec *)&T->m[3][0]);
}

// FUNCTION: BIONICLE 0x59f4d0
float BoxGeom::SqrDistance(VuVec &Point, VuVec &ClosestPoint, float MaxSqrDist) {
    VuMtx *T = Transform;
    VuVec s = SubFwd(Point, *(VuVec *)&T->m[3][0]);
    VuVec D;
    NuVecInvMtxRotate((NUVEC *)&D, (NUVEC *)&s, (NUMTX *)T);
    VuVec *Axis = (VuVec *)Transform;
    /* the original calls the scaling out of line (0x405690) */
    VuVec (VuVec::*Mul)(float) = &VuVec::operator*;
    if (D.x <= -Extents.x) {
        s += Axis[0] * Extents.x;
    } else {
        if (D.x < Extents.x) {
            s -= (Axis[0].*Mul)(D.x);
        } else {
            s -= (Axis[0].*Mul)(Extents.x);
        }
    }
    if (D.y <= -Extents.y) {
        s += Axis[1] * Extents.y;
    } else {
        if (D.y < Extents.y) {
            s -= (Axis[1].*Mul)(D.y);
        } else {
            s -= (Axis[1].*Mul)(Extents.y);
        }
    }
    if (D.z <= -Extents.z) {
        s += Axis[2] * Extents.z;
    } else {
        if (D.z < Extents.z) {
            s -= (Axis[2].*Mul)(D.z);
        } else {
            s -= (Axis[2].*Mul)(Extents.z);
        }
    }
    D = SubFwd(Point, s);
    ClosestPoint = D;
    return s.x * s.x + s.y * s.y + s.z * s.z;
}

// FUNCTION: BIONICLE 0x59f830
bool BoxGeom::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    float tmax = R.Length;
    VuMtx *T = Transform;
    int axis = 0;
    float tmin = -3.4028235e38f;
    VuVec *N;
    {
        VuVec O = R.Origin - Position();
        VuVec D;
        NuVecInvMtxRotate((NUVEC *)&O, (NUVEC *)&O, (NUMTX *)T);
        N = &R.Normal;
        NuVecInvMtxRotate((NUVEC *)&D, (NUVEC *)N, (NUMTX *)Transform);
        for (int i = 0; i < 3; i++) {
            if (AbsF(D[i]) < 0.001f) {
                if (O[i] < -Extents[i]) {
                    return false;
                }
                if (O[i] > Extents[i]) {
                    return false;
                }
            } else {
                float invDir = 1.0f / D[i];
                float t0 = (-Extents[i] - O[i]) * invDir;
                float t1 = (Extents[i] - O[i]) * invDir;
                if (t0 > t1) {
                    float t = t0;
                    t0 = t1;
                    t1 = t;
                }
                if (t1 < tmax) {
                    tmax = t1;
                }
                if (t0 > tmin) {
                    axis = i;
                    tmin = t0;
                }
                if (tmin > tmax) {
                    return false;
                }
            }
        }
    }
    if (tmax < 0.0f) {
        return false;
    }
    if (Flags & RAY_NOEMBED) {
        if (tmin < 0.0f) {
            return false;
        }
    }
    if (Flags != 0) {
        VuVec *Row = (VuVec *)Transform->m[axis]; /* the box's axis: the matrix's row */
        Result.HitNormal = *Row;
        if (R.Normal.Dot(Result.HitNormal) > 0.0f) {
            Result.HitNormal.x = Result.HitNormal.x * -1.0f;
            Result.HitNormal.y = Result.HitNormal.y * -1.0f;
            Result.HitNormal.z = Result.HitNormal.z * -1.0f;
        }
        Result.HitPoint = (*N * tmin).AddFwd(R.Origin);
    }
    Result.Tofi = tmin;
    return true;
}

// FUNCTION: BIONICLE 0x59faf0
bool BoxGeom::SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec Rel = R.Origin - Position();
    if (Rel.x * R.Normal.x + Rel.y * R.Normal.y + Rel.z * R.Normal.z > 0.0f) {
        return false;
    }
    /* The components through the index operator: the original loads the radius first for
     * each sum (fld [edi+0x2c]; fadd [esi+0x20] at 0x59fb69). */
    Extents[0] += R.Radius;
    Extents[1] += R.Radius;
    Extents[2] += R.Radius;
    bool hit = RayCast(R, Result, Flags);
    Extents[0] -= R.Radius;
    Extents[1] -= R.Radius;
    Extents[2] -= R.Radius;
    if (!hit) {
        return false;
    }
    Result.HitPoint = R.Origin + R.Normal * Result.Tofi;
    VuVec Closest;
    SqrDistance(Result.HitPoint, Closest, 3.4028235e38f);
    Result.HitNormal = Result.HitPoint - Closest;
    return true;
}

// FUNCTION: BIONICLE 0x59fe50
void BoxGeom::SupportFeature(VuVec &Normal, GjkFeature &Feature) {
    VuVec Ea;
    float Sign = 1.0f;
    float MaxCosAngle = -3.4028235e38f;
    float *E = &Extents.x;
    Feature.ReverseWinding = false;
    int Face = 0;
    for (int i = 0; i < 3; i++) {
        float Cos = ((VuVec *)Transform)[i].Dot(Normal);
        float FabsCos = AbsF(Cos);
        if (FabsCos > MaxCosAngle) {
            Face = i;
            Sign = Cos < 0.0f ? -1.0f : 1.0f;
            MaxCosAngle = FabsCos;
            VuVec Norm = ((VuVec *)Transform)[i] * Sign;
            Feature.Normal = Norm;
            Feature.ReverseWinding = Sign < 0.0f;
        }
    }
    int a = (Face + 1) % 3;
    int b = (Face + 2) % 3;
    VuVec FaceNormal;
    FaceNormal = ((VuVec *)Transform)[Face] * Sign;
    Ea = ((VuVec *)Transform)[a] * E[a];
    VuVec Eb;
    Eb = ((VuVec *)Transform)[b] * E[b];
    FaceNormal = FaceNormal * E[Face];
    Feature.Radius = 0.0f;
    Feature.NumPoints = 4;
    Feature.Points[0] = (FaceNormal.AddFwd(*(VuVec *)Transform->m[3]) + Ea) + Eb;
    Feature.Points[1] = (FaceNormal.AddFwd(*(VuVec *)Transform->m[3]) + Ea) - Eb;
    Feature.Points[2] = (FaceNormal.AddFwd(*(VuVec *)Transform->m[3]) - Ea) - Eb;
    Feature.Points[3] = (FaceNormal.AddFwd(*(VuVec *)Transform->m[3]) - Ea) + Eb;
}
