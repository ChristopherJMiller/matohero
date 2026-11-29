extern "C" {
#include "nuvec.h"
}
#include <float.h>
#include <math.h>
#include "Toolkit/GeometryFuncs.h"

/* Ray tests against simple shapes (PS2: gameapi/DynoSDK/Toolkit/GeometryFuncs.cpp). */

static __inline float AbsF(float f) {
    float r;

    *(int *)&r = *(int *)&f & 0x7fffffff;
    return r;
}

// FUNCTION: BIONICLE 0x5af0c0
float RayCastSphere(VuVec &Origin, VuVec &Direction, VuVec &SpherePos, float Radius) {
    VuVec D = Origin - SpherePos;
    float dx = D.x;
    float dy = D.y;
    float dz = D.z;
    float a = Direction.z * Direction.z + Direction.y * Direction.y + Direction.x * Direction.x;
    float b = dy * Direction.y + dx * Direction.x + dz * Direction.z;
    b = b + b;
    float Disc = b * b - ((dx * dx + dy * dy + dz * dz) - Radius * Radius) * a * 4.0f;
    if (Disc < 0.0f) {
        return -FLT_MAX;
    }
    Disc = (float)sqrt(Disc);
    float t1 = (Disc - b) / (a + a);
    float t2 = (-b - Disc) / (a + a);
    if (t1 < t2) {
        t2 = t1;
    }
    return t2;
}

// FUNCTION: BIONICLE 0x5af1d0
float RayCastCapsule(VuVec &Origin, VuVec &Norm, VuVec &C0, VuVec &C1, float Radius) {
    VuVec m2;
    VuVec m = Origin - C0;
    m2 = m;
    VuVec d = C1 - C0;
    NuVecCross((NUVEC *)&m, (NUVEC *)&d, (NUVEC *)&m2);
    VuVec n;
    NuVecCross((NUVEC *)&n, (NUVEC *)&d, (NUVEC *)&Norm);
    double b = m.x * n.x + m.y * n.y + m.z * n.z;
    float a = n.x * n.x + n.y * n.y + n.z * n.z;
    double Disc = b * b - ((m.x * m.x + m.y * m.y + m.z * m.z) - (d.x * d.x + d.y * d.y + d.z * d.z) * Radius * Radius) * a;
    if (Disc < 0.0) {
        return -FLT_MAX;
    }
    Disc = sqrt(Disc);
    double f;
    f = 1.0f / a;
    float t1 = (float)((Disc - b) * f);
    double t2 = (-b - Disc) * f;
    if (t1 < t2) {
        t2 = t1;
    }
    return (float)t2;
}

// FUNCTION: BIONICLE 0x5af360
float RayCastTri(VuVec &A, VuVec &B, VuVec &C, VuVec &Origin, VuVec &Dir, VuVec &Normal) {
    VuVec e1;
    e1.x = B.x - A.x;
    e1.y = B.y - A.y;
    e1.z = B.z - A.z;
    VuVec e2;
    e2.x = C.x - A.x;
    e2.y = C.y - A.y;
    e2.z = C.z - A.z;
    NuVecCross((NUVEC *)&Normal, (NUVEC *)&e1, (NUVEC *)&e2);
    if (!(Dir.x * Normal.x + Normal.y * Dir.y + Normal.z * Dir.z > 0.0f)) {
        VuVec p;
        NuVecCross((NUVEC *)&p, (NUVEC *)&Dir, (NUVEC *)&e2);
        float det = p.x * e1.x + p.y * e1.y + p.z * e1.z;
        if (!(det < 1e-7f)) {
            VuVec s;
            s.x = Origin.x - A.x;
            s.y = Origin.y - A.y;
            s.z = Origin.z - A.z;
            float u = p.x * s.x + s.y * p.y + s.z * p.z;
            if (!(u < 0.0f) && !(u > det)) {
                VuVec q;
                NuVecCross((NUVEC *)&q, (NUVEC *)&s, (NUVEC *)&e1);
                float v = q.x * Dir.x + q.y * Dir.y + q.z * Dir.z;
                if (!(v < 0.0f) && !(u + v > det)) {
                    return (1.0f / det) * (q.x * e2.x + q.y * e2.y + q.z * e2.z);
                }
            }
        }
    }
    return -1.0f;
}

// FUNCTION: BIONICLE 0x5af520
float RayCastAABB(VuVec &Min, VuVec &Max, VuVec &Origin, VuVec &Dir) {
    float tmin = 0.0f;
    float tmax = FLT_MAX;
    float invDir, t0, t1, t;
    float *lo = &Min.x;
    float *hi = &Max.x;
    float *o = &Origin.x;
    float *d = &Dir.x;
    for (int i = 0; i < 3; i++) {
        if (AbsF(d[i]) < 1e-5f) {
            if (o[i] < lo[i] || o[i] > hi[i]) {
                return -1.0f;
            }
        } else {
            invDir = 1.0f / d[i];
            t0 = (lo[i] - o[i]) * invDir;
            t1 = (hi[i] - o[i]) * invDir;
            if (t1 < t0) {
                t = t0;
                t0 = t1;
                t1 = t;
            }
            if (t0 > tmin) {
                tmin = t0;
            }
            if (t1 < tmax) {
                tmax = t1;
            }
            if (tmin > tmax) {
                return -1.0f;
            }
        }
    }
    return tmin;
}
