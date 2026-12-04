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
    VuVec MyExtents(Extents.x, Extents.y, Extents.z);
    return new BoxGeom(MyExtents);
}

// FUNCTION: BIONICLE 0x59f330
void BoxGeom::UpdateMinMax() {
    VuMtx *T = Transform;
    VuMtx F;
    F.m[0][0] = AbsF(T->m[0][0]);
    F.m[0][1] = AbsF(T->m[0][1]);
    F.m[0][2] = AbsF(T->m[0][2]);
    F.m[1][0] = AbsF(T->m[1][0]);
    F.m[1][1] = AbsF(T->m[1][1]);
    F.m[1][2] = AbsF(T->m[1][2]);
    F.m[2][0] = AbsF(T->m[2][0]);
    F.m[2][1] = AbsF(T->m[2][1]);
    F.m[2][2] = AbsF(T->m[2][2]);
    Radius.x = (F.m[2][0] * Extents.z + F.m[1][0] * Extents.y) + F.m[0][0] * Extents.x;
    Radius.y = (F.m[2][1] * Extents.z + F.m[1][1] * Extents.y) + F.m[0][1] * Extents.x;
    Radius.z = (F.m[2][2] * Extents.z + F.m[1][2] * Extents.y) + F.m[0][2] * Extents.x;
    VuVec Min = Position() - Radius;
    VuVec Max = AddPosRadius(Position(), Radius);
    if (Proxy) {
        Proxy->SetMinMax(Min, Max);
    }
}

// FUNCTION: BIONICLE 0x59fc40
VuVec BoxGeom::SupportPoint(VuVec &v) {
    VuMtx *T = Transform;
    float px, py, pz;
    {
        VuVec V;
        NuVecInvMtxRotate((NUVEC *)&V, (NUVEC *)&v, (NUMTX *)T);
        float ez = V.z < 0.0f ? -Extents.z : Extents.z;
        float ey = V.y < 0.0f ? -Extents.y : Extents.y;
        float ex = V.x < 0.0f ? -Extents.x : Extents.x;
        px = ey * T->m[1][0] + ez * T->m[2][0] + ex * T->m[0][0];
        py = ex * T->m[0][1] + ey * T->m[1][1] + ez * T->m[2][1];
        pz = ex * T->m[0][2] + ey * T->m[1][2] + ez * T->m[2][2];
    }
    VuVec P;
    P.x = px;
    P.y = py;
    P.z = pz;
    return P.AddFwd(*(VuVec *)&T->m[3][0]);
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
    VuVec *Axis = (VuVec *)Transform;
    /* the original calls the scaling out of line (0x405690) */
    VuVec (VuVec::*Mul)(float) = &VuVec::operator*;
    if (D.x <= -Extents.x) {
        s += Axis[0] * Extents.x;
    } else {
        s -= (Axis[0].*Mul)(D.x < Extents.x ? D.x : Extents.x);
    }
    if (D.y <= -Extents.y) {
        s += Axis[1] * Extents.y;
    } else {
        s -= (Axis[1].*Mul)(D.y < Extents.y ? D.y : Extents.y);
    }
    if (D.z <= -Extents.z) {
        s += Axis[2] * Extents.z;
    } else {
        s -= (Axis[2].*Mul)(D.z < Extents.z ? D.z : Extents.z);
    }
    ClosestPoint.x = Point.x - s.x;
    ClosestPoint.y = Point.y - s.y;
    ClosestPoint.z = Point.z - s.z;
    ClosestPoint.w = D.w;
    return s.x * s.x + s.y * s.y + s.z * s.z;
}

// FUNCTION: BIONICLE 0x59f830
bool BoxGeom::RayCast(DynoRay &R, RayResult &Result, RayFlags Flags) {
    VuVec O;
    float tmax = R.Length;
    VuMtx *T = Transform;
    O.x = R.Origin.x - T->m[3][0];
    O.y = R.Origin.y - T->m[3][1];
    O.z = R.Origin.z - T->m[3][2];
    VuVec D = O;
    int axis = 0;
    float tmin = -3.4028235e38f;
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
            float tn = t1;
            float t2 = (e[i] - o[i]) * (1.0f / d[i]);
            if (t1 > t2) {
                tn = t2;
                t2 = t1;
            }
            if (t2 < tmax) {
                tmax = t2;
            }
            if (tn > tmin) {
                axis = i;
                tmin = tn;
            }
            if (!(tmin <= tmax)) {
                return false;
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
        VuVec *Row = (VuVec *)((char *)Transform + axis * 16);
        Result.HitNormal = *Row;
        if (Result.HitNormal.x * R.Normal.x + Result.HitNormal.y * R.Normal.y + Result.HitNormal.z * R.Normal.z >
            0.0f) {
            Result.HitNormal.x = Result.HitNormal.x * -1.0f;
            Result.HitNormal.y = Result.HitNormal.y * -1.0f;
            Result.HitNormal.z = Result.HitNormal.z * -1.0f;
        }
        Result.HitPoint = (R.Normal * tmin).AddFwd(R.Origin);
        Result.HitPoint.w = D.w;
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
    VuVec Ea;
    int Face = 0;
    float Sign = 1.0f;
    float MaxCosAngle = -3.4028235e38f;
    VuVec *Axis = (VuVec *)Transform;
    float *E = &Extents.x;
    Feature.ReverseWinding = false;
    for (int i = 0; i < 3; i++) {
        float Cos = Axis[i].x * Normal.x + Normal.y * Axis[i].y + Axis[i].z * Normal.z;
        float FabsCos = AbsF(Cos);
        if (FabsCos > MaxCosAngle) {
            Face = i;
            Sign = Cos < 0.0f ? -1.0f : 1.0f;
            VuVec Norm = Axis[i] * Sign;
            Feature.Normal = Norm;
            Feature.ReverseWinding = Sign < 0.0f;
            MaxCosAngle = FabsCos;
        }
    }
    int a = (Face + 1) % 3;
    VuVec FaceNormal;
    FaceNormal = Axis[Face] * Sign;
    int b = (Face + 2) % 3;
    Ea = Axis[a] * E[a];
    VuVec Eb = Axis[b] * E[b];
    FaceNormal = FaceNormal * E[Face];
    float Eax = Ea.x, Eay = Ea.y, Eaz = Ea.z;
    float Ebx = Eb.x, Eby = Eb.y, Ebz = Eb.z;
    float Fx = FaceNormal.x, Fy = FaceNormal.y, Fz = FaceNormal.z;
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
