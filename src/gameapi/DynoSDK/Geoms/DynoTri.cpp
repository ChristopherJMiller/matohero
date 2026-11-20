#include "DynoTerrain.h"
#include "Toolkit/GeometryFuncs.h"

/* A terrain triangle's distance and sphere-cast tests (PS2: gameapi/DynoSDK/Geoms/DynoTri.cpp). */

// FUNCTION: BIONICLE 0x5a1980
float DynoTri::SqrDistance(VuVec &P, VuVec &ClosestPoint) {
    VuVec &A = Verts[0];
    VuVec &B = Verts[1];
    VuVec &C = Verts[2];
    float abx = B.x - A.x;
    float aby = B.y - A.y;
    float abz = B.z - A.z;
    float acx = C.x - A.x;
    float acy = C.y - A.y;
    float acz = C.z - A.z;
    VuVec d;
    d.x = P.x - A.x;
    d.y = P.y - A.y;
    d.z = P.z - A.z;
    float d1 = d.x * abx + d.y * aby + d.z * abz;
    float d2 = acx * d.x + acy * d.y + acz * d.z;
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
    float d3 = d.x * abx + d.y * aby + d.z * abz;
    float d4 = d.x * acx + d.y * acy + d.z * acz;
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
    float d5 = d.x * abx + d.y * aby + d.z * abz;
    float d6 = d.x * acx + d.y * acy + d.z * acz;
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
        Q.x = A.x + abx * v;
        Q.y = A.y + aby * v;
        Q.z = A.z + abz * v;
    } else if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        float w = d2 / (d2 - d6);
        Q.x = A.x + acx * w;
        Q.y = A.y + acy * w;
        Q.z = A.z + acz * w;
    } else if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f) {
        float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        Q.x = B.x + (C.x - B.x) * w;
        Q.y = B.y + (C.y - B.y) * w;
        Q.z = B.z + (C.z - B.z) * w;
    } else {
        float denom = 1.0f / (va + vb + vc);
        float v = vb * denom;
        float w = vc * denom;
        Q.x = acx * w + abx * v + A.x;
        Q.y = acy * w + aby * v + A.y;
        Q.z = acz * w + abz * v + A.z;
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
    float abx = B.x - A.x;
    float aby = B.y - A.y;
    float abz = B.z - A.z;
    float acx = C.x - A.x;
    float acy = C.y - A.y;
    float acz = C.z - A.z;
    float dn = Ray.Normal.x * Normal.x + Ray.Normal.y * Normal.y + Ray.Normal.z * Normal.z;
    if (dn >= -1e-6f) {
        return false;
    }
    VuVec d;
    d.x = Ray.Origin.x - A.x;
    d.y = Ray.Origin.y - A.y;
    d.z = Ray.Origin.z - A.z;
    float dist = d.y * Normal.y + d.z * Normal.z + d.x * Normal.x;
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
    d.x = P.x - A.x;
    d.y = P.y - A.y;
    d.z = P.z - A.z;
    float d1 = abx * d.x + aby * d.y + abz * d.z;
    float d2 = acx * d.x + acy * d.y + acz * d.z;
    float toi;
    if (d1 <= 0.0f && d2 <= 0.0f) {
        toi = RayCastSphere(Ray.Origin, Ray.Normal, A, Ray.Radius);
    } else {
        d.x = P.x - B.x;
        d.y = P.y - B.y;
        d.z = P.z - B.z;
        float d3 = d.x * abx + d.y * aby + d.z * abz;
        float d4 = d.x * acx + d.y * acy + d.z * acz;
        if (d3 >= 0.0f && d4 <= d3) {
            toi = RayCastSphere(Ray.Origin, Ray.Normal, B, Ray.Radius);
        } else {
            float vc = d4 * d1 - d3 * d2;
            if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
                toi = RayCastCapsule(Ray.Origin, Ray.Normal, A, B, Ray.Radius);
            } else {
                d.x = P.x - C.x;
                d.y = P.y - C.y;
                d.z = P.z - C.z;
                float d5 = d.x * abx + d.y * aby + d.z * abz;
                float d6 = d.x * acx + d.y * acy + d.z * acz;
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
