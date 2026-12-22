extern "C" {
#include "nuvec.h"
}
#include "DynoTerrain.h"
#include "Toolkit/GeometryFuncs.h"

/* A terrain triangle's distance and sphere-cast tests (PS2: gameapi/DynoSDK/Geoms/DynoTri.cpp). */

// FUNCTION: BIONICLE 0x5a1980
float DynoTri::SqrDistance(VuVec &P, VuVec &ClosestPoint) {
    float va;
    float vb;
    VuVec &A = Verts[0];
    VuVec &B = Verts[1];
    VuVec &C = Verts[2];
    VuVec ab = SubFwd(B, A);
    VuVec ac = SubFwd(C, A);
    VuVec ap = SubFwd(P, A);
    float d1 = ab.x * ap.x + ab.y * ap.y + ab.z * ap.z;
    float d2 = ac.x * ap.x + (ac.y * ap.y + ac.z * ap.z);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        ClosestPoint.x = A.x;
        ClosestPoint.y = A.y;
        ClosestPoint.z = A.z;
        ClosestPoint.w = A.w;
        return ap.x * ap.x + ap.z * ap.z + ap.y * ap.y;
    }
    VuVec bp = SubFwd(P, B);
    float d3 = bp.x * ab.x + bp.y * ab.y + ab.z * bp.z;
    float d4 = bp.x * ac.x + bp.y * ac.y + bp.z * ac.z;
    if (d3 >= 0.0f && d4 <= d3) {
        ClosestPoint.x = B.x;
        ClosestPoint.y = B.y;
        ClosestPoint.z = B.z;
        ClosestPoint.w = B.w;
        return bp.x * bp.x + bp.z * bp.z + bp.y * bp.y;
    }
    VuVec cp = SubFwd(P, C);
    float d5 = cp.x * ab.x + ab.y * cp.y + cp.z * ab.z;
    float d6 = cp.x * ac.x + cp.y * ac.y + ac.z * cp.z;
    if (d6 >= 0.0f && d5 <= d6) {
        ClosestPoint.x = C.x;
        ClosestPoint.y = C.y;
        ClosestPoint.z = C.z;
        ClosestPoint.w = C.w;
        return cp.x * cp.x + cp.y * cp.y + cp.z * cp.z;
    }
    /* Each edge region returns its own distance, as in ClosestPointOnTriangle (0x5b1ed0, the
     * same code): the original has no shared subtraction after the chain. */
    float vc = d4 * d1 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        float v = d1 / (d1 - d3);
        ClosestPoint = A + ab * v;
        VuVec D = P - ClosestPoint;
        return D.x * D.x + D.y * D.y + D.z * D.z;
    }
    vb = d5 * d2 - d6 * d1;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        float w = d2 / (d2 - d6);
        ClosestPoint = A + ac * w;
        VuVec D = P - ClosestPoint;
        return D.x * D.x + D.y * D.y + D.z * D.z;
    }
    va = d3 * d6 - d4 * d5;
    VuVec bc = SubFwd(C, B);
    if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f) {
        float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        ClosestPoint = B + bc * w;
        VuVec D = P - ClosestPoint;
        return D.x * D.x + D.y * D.y + D.z * D.z;
    }
    float denom = 1.0f / (va + vb + vc);
    float v = vb * denom;
    float w = vc * denom;
    /* The original loads ac * w's component and adds the partial sum's (fld [esp+0x30];
     * fadd [esp+0x50] at 0x5a1f2a, y and z likewise): the sum with AddFwd's operand order. */
    VuVec Q = (A + ab * v).AddFwd(ac * w);
    ClosestPoint = Q;
    VuVec D = P - ClosestPoint;
    return D.y * D.y + D.z * D.z + D.x * D.x;
}

// FUNCTION: BIONICLE 0x5a21e0
bool DynoTri::SphereCast(DynoRay &Ray, RayResult &Result, RayFlags Flags) {
    VuVec P;
    float toi;
    VuVec &A = Verts[0];
    VuVec &B = Verts[1];
    VuVec &Dir = Ray.Normal;
    VuVec ab = SubFwd(B, A);
    VuVec &C = Verts[2];
    VuVec ac = SubFwd(C, A);
    float dn = Dir.z * Normal.z + Dir.y * Normal.y + Dir.x * Normal.x;
    if (dn >= -1e-6f) {
        return false;
    }
    VuVec d;
    d = SubFwd(Ray.Origin, A);
    float dist = (d.x * Normal.x + d.z * Normal.z) + d.y * Normal.y;
    if (dist >= Ray.Radius) {
        float t = (Ray.Radius - dist) / dn;
        Result.Tofi = t;
        P = Ray.Origin + Dir * t;
    } else if (dist >= 0.0f) {
        Result.Tofi = 0.0f;
        P = Ray.Origin;
    } else {
        return false;
    }
    VuVec ap = SubFwd(P, A);
    float d1 = ap.Dot(ab);
    float d2 = ac.Dot(ap);
    if (!(d1 <= 0.0f && d2 <= 0.0f)) {
        VuVec bp = SubFwd(P, B);
        float d3 = bp.Dot(ab);
        float d4 = ac.Dot(bp);
        if (d3 >= 0.0f && d4 <= d3) {
            toi = RayCastSphere(Ray.Origin, Dir, B, Ray.Radius);
        } else {
            float vc = d4 * d1 - d2 * d3;
            if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
                toi = RayCastCapsule(Ray.Origin, Dir, A, B, Ray.Radius);
            } else {
                const VuVec &cp = P - C;
                float d5 = cp.Dot(ab);
                float d6 = cp.Dot(ac);
                if (d6 >= 0.0f && d5 <= d6) {
                    Result.Tofi = RayCastSphere(Ray.Origin, Dir, C, Ray.Radius);
                    return Result.Tofi <= Ray.Length;
                } else if (d5 * d2 - d6 * d1 <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
                    Result.Tofi = RayCastCapsule(Ray.Origin, Dir, A, C, Ray.Radius);
                    return Result.Tofi <= Ray.Length;
                } else {
                    float va = d6 * d3 - d5 * d4;
                    if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f) {
                        toi = RayCastCapsule(Ray.Origin, Dir, B, C, Ray.Radius);
                    } else {
                        return true;
                    }
                }
            }
        }
    } else {
        /* The original passes Verts[1] here, not Verts[0] (the vertex-A region casts at B). */
        toi = RayCastSphere(Ray.Origin, Dir, B, Ray.Radius);
    }
    Result.Tofi = toi;
    return toi <= Ray.Length;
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
            const VuVec *rn = &ray.Normal;
            float v = q.x * rn->x + q.y * rn->y + q.z * rn->z;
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
