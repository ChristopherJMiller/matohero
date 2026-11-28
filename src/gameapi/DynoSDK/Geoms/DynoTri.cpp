extern "C" {
#include "nuvec.h"
}
#include "DynoTerrain.h"
#include "Toolkit/GeometryFuncs.h"

/* A terrain triangle's distance and sphere-cast tests (PS2: gameapi/DynoSDK/Geoms/DynoTri.cpp). */

static __forceinline VuVec SubFwd(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

// FUNCTION: BIONICLE 0x5a1980
float DynoTri::SqrDistance(VuVec &P, VuVec &ClosestPoint) {
    VuVec &A = Verts[0];
    VuVec &B = Verts[1];
    VuVec &C = Verts[2];
    VuVec ab = SubFwd(B, A);
    VuVec ac = SubFwd(C, A);
    VuVec d = SubFwd(P, A);
    float d1 = d.x * ab.x + d.y * ab.y + d.z * ab.z;
    float d2 = ac.x * d.x + ac.y * d.y + ac.z * d.z;
    if (d1 <= 0.0f && d2 <= 0.0f) {
        ClosestPoint.x = A.x;
        ClosestPoint.y = A.y;
        ClosestPoint.z = A.z;
        ClosestPoint.w = A.w;
        return d.x * d.x + d.y * d.y + d.z * d.z;
    }
    d.x = P.x - B.x;
    d.y = P.y - B.y;
    d.z = P.z - B.z;
    float d3 = d.x * ab.x + d.y * ab.y + d.z * ab.z;
    float d4 = d.x * ac.x + d.y * ac.y + d.z * ac.z;
    if (d3 >= 0.0f && d4 <= d3) {
        ClosestPoint.x = B.x;
        ClosestPoint.y = B.y;
        ClosestPoint.z = B.z;
        ClosestPoint.w = B.w;
        return d.x * d.x + d.y * d.y + d.z * d.z;
    }
    d.x = P.x - C.x;
    d.y = P.y - C.y;
    d.z = P.z - C.z;
    float d5 = d.x * ab.x + d.y * ab.y + d.z * ab.z;
    float d6 = d.x * ac.x + d.y * ac.y + d.z * ac.z;
    if (d6 >= 0.0f && d5 <= d6) {
        ClosestPoint.x = C.x;
        ClosestPoint.y = C.y;
        ClosestPoint.z = C.z;
        ClosestPoint.w = C.w;
        return d.x * d.x + d.y * d.y + d.z * d.z;
    }
    float vc = d4 * d1 - d3 * d2;
    float vb = d5 * d2 - d1 * d6;
    float va = d3 * d6 - d5 * d4;
    VuVec Q;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        float v = d1 / (d1 - d3);
        Q.x = A.x + ab.x * v;
        Q.y = A.y + ab.y * v;
        Q.z = A.z + ab.z * v;
    } else if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        float w = d2 / (d2 - d6);
        Q.x = A.x + ac.x * w;
        Q.y = A.y + ac.y * w;
        Q.z = A.z + ac.z * w;
    } else if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f) {
        float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        Q.x = B.x + (C.x - B.x) * w;
        Q.y = B.y + (C.y - B.y) * w;
        Q.z = B.z + (C.z - B.z) * w;
    } else {
        float denom = 1.0f / (va + vb + vc);
        float v = vb * denom;
        float w = vc * denom;
        Q.x = ac.x * w + ab.x * v + A.x;
        Q.y = ac.y * w + ab.y * v + A.y;
        Q.z = ac.z * w + ab.z * v + A.z;
    }
    ClosestPoint.x = Q.x;
    ClosestPoint.y = Q.y;
    ClosestPoint.z = Q.z;
    float dx = P.x - Q.x;
    float dy = P.y - Q.y;
    float dz = P.z - Q.z;
    return dx * dx + dy * dy + dz * dz;
}

// FUNCTION: BIONICLE 0x5a21e0
bool DynoTri::SphereCast(DynoRay &Ray, RayResult &Result, RayFlags Flags) {
    VuVec &A = Verts[0];
    VuVec &B = Verts[1];
    VuVec &C = Verts[2];
    VuVec ab = SubFwd(B, A);
    VuVec ac = SubFwd(C, A);
    float abx = ab.x, aby = ab.y, abz = ab.z;
    float acx = ac.x, acy = ac.y, acz = ac.z;
    float dn = Ray.Normal.z * Normal.z + Ray.Normal.y * Normal.y + Ray.Normal.x * Normal.x;
    if (dn >= -1e-6f) {
        return false;
    }
    VuVec ap;
    VuVec bp;
    VuVec cp;
    VuVec d = SubFwd(Ray.Origin, A);
    float dist = d.x * Normal.x + d.z * Normal.z + d.y * Normal.y;
    VuVec P;
    if (dist < Ray.Radius) {
        if (dist < 0.0f) {
            return false;
        }
        Result.Tofi = 0.0f;
        P.x = Ray.Origin.x;
        P.y = Ray.Origin.y;
        P.z = Ray.Origin.z;
    } else {
        float t = (Ray.Radius - dist) / dn;
        Result.Tofi = t;
        VuVec s = Ray.Normal * t;
        VuVec p = Ray.Origin + s;
        P.x = p.x;
        P.y = p.y;
        P.z = p.z;
    }
    ap.x = P.x - A.x;
    ap.y = P.y - A.y;
    ap.z = P.z - A.z;
    float d1 = abx * ap.x + aby * ap.y + abz * ap.z;
    float d2 = acx * ap.x + acy * ap.y + acz * ap.z;
    float toi;
    if (d1 <= 0.0f && d2 <= 0.0f) {
        /* The original passes Verts[1] here, not Verts[0] (the vertex-A region casts at B). */
        toi = RayCastSphere(Ray.Origin, Ray.Normal, B, Ray.Radius);
    } else {
        bp.x = P.x - B.x;
        bp.y = P.y - B.y;
        bp.z = P.z - B.z;
        float d3 = bp.x * abx + bp.y * aby + bp.z * abz;
        float d4 = bp.x * acx + bp.y * acy + bp.z * acz;
        if (d3 >= 0.0f && d4 <= d3) {
            toi = RayCastSphere(Ray.Origin, Ray.Normal, B, Ray.Radius);
        } else {
            float vc = d4 * d1 - d3 * d2;
            if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
                toi = RayCastCapsule(Ray.Origin, Ray.Normal, A, B, Ray.Radius);
            } else {
                cp = P - C;
                float d5 = cp.x * abx + cp.y * aby + cp.z * abz;
                float d6 = cp.x * acx + cp.y * acy + cp.z * acz;
                if (d6 >= 0.0f && d5 <= d6) {
                    toi = RayCastSphere(Ray.Origin, Ray.Normal, C, Ray.Radius);
                } else if (d5 * d2 - d6 * d1 <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
                    toi = RayCastCapsule(Ray.Origin, Ray.Normal, A, C, Ray.Radius);
                } else {
                    float va = d6 * d3 - d5 * d4;
                    if (va > 0.0f) {
                        return true;
                    }
                    if (d4 - d3 < 0.0f) {
                        return true;
                    }
                    if (d5 - d6 < 0.0f) {
                        return true;
                    }
                    toi = RayCastCapsule(Ray.Origin, Ray.Normal, B, C, Ray.Radius);
                }
            }
        }
    }
    Result.Tofi = toi;
    return toi < Ray.Length;
}

// FUNCTION: BIONICLE 0x5a1fd0
bool DynoTri::RayCast(DynoRay &ray, RayResult &result, RayFlags flags) {
    VuVec e1;
    e1.x = Verts[1].x - Verts[0].x;
    e1.z = Verts[1].z - Verts[0].z;
    e1.y = Verts[1].y - Verts[0].y;
    VuVec e2;
    e2.x = Verts[2].x - Verts[0].x;
    e2.y = Verts[2].y - Verts[0].y;
    e2.z = Verts[2].z - Verts[0].z;
    if ((flags & RAY_NOBACKFACE) && 0.0f < ray.Normal.x * Normal.x + ray.Normal.y * Normal.y + Normal.z * ray.Normal.z) {
        return false;
    }
    VuVec p;
    NuVecCross((NUVEC *)&p, (NUVEC *)&ray.Normal, (NUVEC *)&e2);
    float det = p.x * e1.x + p.z * e1.z + p.y * e1.y;
    if (!(det < 1e-7f)) {
        VuVec s;
        s.x = ray.Origin.x - Verts[0].x;
        s.y = ray.Origin.y - Verts[0].y;
        s.z = ray.Origin.z - Verts[0].z;
        float u = p.x * s.x + s.y * p.y + s.z * p.z;
        if (!(u < 0.0f) && !(u > det)) {
            VuVec q;
            NuVecCross((NUVEC *)&q, (NUVEC *)&s, (NUVEC *)&e1);
            float v = q.x * ray.Normal.x + q.y * ray.Normal.y + q.z * ray.Normal.z;
            if (!(v < 0.0f)) {
                if (u + v > det) {
                    return false;
                }
                float t = (1.0f / det) * (q.x * e2.x + q.y * e2.y + q.z * e2.z);
                result.Tofi = t;
                if (!(t > ray.MaxTime)) {
                    if (!(ray.MinTime > t)) {
                        result.HitNormal = Normal;
                        result.HitPoint = ray.Origin + ray.Normal * result.Tofi;
                        return true;
                    }
                    return false;
                }
            }
        }
    }
    return false;
}
