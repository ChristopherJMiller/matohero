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
    /* The zeroing stores stay even though the diagonal is stored after them. */
    volatile float *z = &I.m[0][0];
    z[0] = 0.0f;
    z[1] = 0.0f;
    z[2] = 0.0f;
    z[3] = 0.0f;
    z[4] = 0.0f;
    z[5] = 0.0f;
    z[6] = 0.0f;
    z[7] = 0.0f;
    z[8] = 0.0f;
    z[9] = 0.0f;
    z[10] = 0.0f;
    z[11] = 0.0f;
    z[12] = 0.0f;
    z[13] = 0.0f;
    z[14] = 0.0f;
    z[15] = 0.0f;
    float c2 = c * c;
    float b2 = b * b;
    float k = Mass * (1.0f / 12.0f);
    I.m[0][0] = (b2 + c2) * k;
    float a2 = a * a;
    I.m[1][1] = (c2 + a2) * k;
    I.m[2][2] = (a2 + b2) * k;
}

// FUNCTION: BIONICLE 0x5a0630
Geom *BoxGeom::Clone() {
    VuVec e;
    GetExtents(e);
    return new BoxGeom(e);
}

// FUNCTION: BIONICLE 0x59f330
void BoxGeom::UpdateMinMax() {
    VuMtx *T = Transform;
    float a00 = AbsF(T->m[0][0]);
    float a01 = AbsF(T->m[0][1]);
    float a02 = AbsF(T->m[0][2]);
    float a10 = AbsF(T->m[1][0]);
    float a11 = AbsF(T->m[1][1]);
    float a12 = AbsF(T->m[1][2]);
    float a20 = AbsF(T->m[2][0]);
    float a21 = AbsF(T->m[2][1]);
    float a22 = AbsF(T->m[2][2]);
    Radius.x = a20 * Extents.z + a10 * Extents.y + a00 * Extents.x;
    Radius.y = a21 * Extents.z + a11 * Extents.y + a01 * Extents.x;
    Radius.z = a22 * Extents.z + a12 * Extents.y + a02 * Extents.x;
    VuVec Min = Position() - Radius;
    VuVec Max = Position() + Radius;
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
    float pz = ex * T->m[0][2] + ey * T->m[1][2] + ez * T->m[2][2];
    VuVec P;
    P.x = px;
    P.y = py;
    P.z = pz;
    return *(VuVec *)&T->m[3][0] + P;
}

// FUNCTION: BIONICLE 0x59f4d0
float BoxGeom::SqrDistance(VuVec &Point, VuVec &ClosestPoint, float MaxSqrDist) {
    VuMtx *T = Transform;
    VuVec s;
    s.x = Point.x - T->m[3][0];
    s.y = Point.y - T->m[3][1];
    s.z = Point.z - T->m[3][2];
    VuVec D = s;
    NuVecInvMtxRotate((NUVEC *)&D, (NUVEC *)&s, (NUMTX *)T);
    VuVec *Axis = (VuVec *)T;
    if (-Extents.x < D.x) {
        float t = D.x;
        if (Extents.x <= D.x) {
            t = Extents.x;
        }
        VuVec o = Axis[0] * t;
        s.x = s.x - o.x;
        s.y = s.y - o.y;
        s.z = s.z - o.z;
    } else {
        float e = Extents.x;
        VuVec o;
        o.x = e * Axis[0].x;
        o.y = e * Axis[0].y;
        o.z = e * Axis[0].z;
        s.x = o.x + s.x;
        s.y = o.y + s.y;
        s.z = o.z + s.z;
    }
    if (-Extents.y < D.y) {
        float t = D.y;
        if (Extents.y <= D.y) {
            t = Extents.y;
        }
        VuVec o = Axis[1] * t;
        s.x = s.x - o.x;
        s.y = s.y - o.y;
        s.z = s.z - o.z;
    } else {
        float e = Extents.y;
        VuVec o;
        o.x = e * Axis[1].x;
        o.y = e * Axis[1].y;
        o.z = e * Axis[1].z;
        s.x = o.x + s.x;
        s.y = o.y + s.y;
        s.z = o.z + s.z;
    }
    if (-Extents.z < D.z) {
        float t = D.z;
        if (Extents.z <= D.z) {
            t = Extents.z;
        }
        VuVec o = Axis[2] * t;
        s.x = s.x - o.x;
        s.y = s.y - o.y;
        s.z = s.z - o.z;
    } else {
        float e = Extents.z;
        s.x = e * Axis[2].x + s.x;
        s.y = e * Axis[2].y + s.y;
        s.z = e * Axis[2].z + s.z;
    }
    ClosestPoint.x = Point.x - s.x;
    ClosestPoint.y = Point.y - s.y;
    ClosestPoint.z = Point.z - s.z;
    ClosestPoint.w = D.w;
    return s.x * s.x + s.y * s.y + s.z * s.z;
}

// FUNCTION: BIONICLE 0x59f830
bool BoxGeom::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    float tmax = R.Length;
    VuMtx *T = Transform;
    VuVec O;
    O.x = R.Origin.x - T->m[3][0];
    O.y = R.Origin.y - T->m[3][1];
    O.z = R.Origin.z - T->m[3][2];
    VuVec D = O;
    float tmin = -3.4028235e38f;
    int axis = 0;
    NuVecInvMtxRotate((NUVEC *)&O, (NUVEC *)&O, (NUMTX *)T);
    NuVecInvMtxRotate((NUVEC *)&D, (NUVEC *)&R.Normal, (NUMTX *)Transform);
    float *o = &O.x;
    float *d = &D.x;
    float *e = &Extents.x;
    for (int i = 0; i < 3; i++) {
        if (AbsF(d[i]) < 0.001f) {
            if (o[i] < -e[i]) {
                return false;
            }
            if (!(o[i] <= e[i])) {
                return false;
            }
        } else {
            float t1 = (-e[i] - o[i]) * (1.0f / d[i]);
            float t2 = (e[i] - o[i]) * (1.0f / d[i]);
            float tn = t1;
            if (t2 < t1) {
                tn = t2;
                t2 = t1;
            }
            if (t2 < tmax) {
                tmax = t2;
            }
            if (tmin < tn) {
                axis = i;
                tmin = tn;
            }
            if (!(tmin <= tmax)) {
                return false;
            }
        }
    }
    if (tmax >= 0.0f && (!(Flags & RAY_NOEMBED) || tmin >= 0.0f)) {
        if (Flags != 0) {
            VuVec *Row = (VuVec *)((char *)Transform + axis * 16);
            Result.HitNormal = *Row;
            if (Result.HitNormal.x * R.Normal.x + Result.HitNormal.y * R.Normal.y + Result.HitNormal.z * R.Normal.z >
                0.0f) {
                Result.HitNormal.x = Result.HitNormal.x * -1.0f;
                Result.HitNormal.y = Result.HitNormal.y * -1.0f;
                Result.HitNormal.z = Result.HitNormal.z * -1.0f;
            }
            Result.HitPoint.x = tmin * R.Normal.x + R.Origin.x;
            Result.HitPoint.y = tmin * R.Normal.y + R.Origin.y;
            Result.HitPoint.z = tmin * R.Normal.z + R.Origin.z;
            Result.HitPoint.w = D.w;
        }
        Result.Tofi = tmin;
        return true;
    }
    return false;
}

// FUNCTION: BIONICLE 0x59faf0
bool BoxGeom::SphereCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec Rel = R.Origin - Position();
    if (Rel.z * R.Normal.z + Rel.y * R.Normal.y + Rel.x * R.Normal.x > 0.0f) {
        return false;
    }
    Extents.x += R.Radius;
    Extents.y += R.Radius;
    Extents.z += R.Radius;
    bool hit = RayCast(R, Result, Flags);
    Extents.x -= R.Radius;
    Extents.y -= R.Radius;
    Extents.z -= R.Radius;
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
    float MaxCosAngle = 1.0f / 12.0f;
    float Sign = 1.0f;
    int Face = 0;
    VuVec *Axis = (VuVec *)Transform;
    float *E = &Extents.x;
    Feature.ReverseWinding = false;
    for (int i = 0; i < 3; i++) {
        float Cos = Axis[i].x * Normal.x + Axis[i].y * Normal.y + Axis[i].z * Normal.z;
        float FabsCos = AbsF(Cos);
        if (MaxCosAngle < FabsCos) {
            Face = i;
            Sign = 1.0f;
            if (Cos < 0.0f) {
                Sign = -1.0f;
            }
            Feature.Normal.x = Sign * Axis[i].x;
            Feature.Normal.y = Sign * Axis[i].y;
            Feature.Normal.z = Sign * Axis[i].z;
            Feature.ReverseWinding = Sign < 0.0f;
            MaxCosAngle = FabsCos;
        }
    }
    int a = (Face + 1) % 3;
    int b = (Face + 2) % 3;
    float Eax = E[a] * Axis[a].x;
    float Eay = E[a] * Axis[a].y;
    float Eaz = E[a] * Axis[a].z;
    float Ebx = E[b] * Axis[b].x;
    float Eby = E[b] * Axis[b].y;
    float Ebz = E[b] * Axis[b].z;
    float Fx = Sign * Axis[Face].x * E[Face];
    float Fy = Sign * Axis[Face].y * E[Face];
    float Fz = Sign * Axis[Face].z * E[Face];
    Feature.Radius = 0.0f;
    Feature.NumPoints = 4;
    Feature.Points[0].x = Ebx + Eax + Fx + Transform->m[3][0];
    Feature.Points[0].y = Eby + Eay + Fy + Transform->m[3][1];
    Feature.Points[0].z = Ebz + Eaz + Fz + Transform->m[3][2];
    Feature.Points[1].x = (Fx + Transform->m[3][0] + Eax) - Ebx;
    Feature.Points[1].y = (Fy + Transform->m[3][1] + Eay) - Eby;
    Feature.Points[1].z = (Fz + Transform->m[3][2] + Eaz) - Ebz;
    Feature.Points[2].x = ((Fx + Transform->m[3][0]) - Eax) - Ebx;
    Feature.Points[2].y = ((Fy + Transform->m[3][1]) - Eay) - Eby;
    Feature.Points[2].z = ((Fz + Transform->m[3][2]) - Eaz) - Ebz;
    Feature.Points[3].x = ((Fx + Transform->m[3][0]) - Eax) + Ebx;
    Feature.Points[3].y = ((Fy + Transform->m[3][1]) - Eay) + Eby;
    Feature.Points[3].z = ((Fz + Transform->m[3][2]) - Eaz) + Ebz;
}
