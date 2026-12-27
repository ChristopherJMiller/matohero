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
    /* The original joins the z and x terms first, then y (0x5af130-0x5af146). */
    float b = (dz * Direction.z + dx * Direction.x) + dy * Direction.y;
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
    VuVec d = C1 - C0;
    VuVec m2 = Origin - C0;
    VuVec m;
    NuVecCross((NUVEC *)&m, (NUVEC *)&d, (NUVEC *)&m2);
    VuVec n;
    NuVecCross((NUVEC *)&n, (NUVEC *)&d, (NUVEC *)&Norm);
    float a = n.x * n.x + n.y * n.y + n.z * n.z;
    double b = m.x * n.x + m.y * n.y + m.z * n.z;
    double Disc = b * b - ((m.x * m.x + m.y * m.y + m.z * m.z) - (d.x * d.x + d.y * d.y + d.z * d.z) * Radius * Radius) * a;
    if ((float)Disc < 0.0f) {
        return -FLT_MAX;
    }
#ifdef __clang__
    /* The square root is the instruction (sqrtsd) in every port build. sqrt() with errno is sqrtsd only where
     * clang inlines it (the Linux build at -O2, for a root of a non-negative number); elsewhere (an ASan build,
     * -O0) it is glibc's i386 sqrt, the x87's fsqrt under the control word D3D9 sets, 24-bit precision, and the
     * capsule's times differ in their last bits (docs/linux.md 1.30) */
    Disc = __builtin_elementwise_sqrt(Disc);
#else
    Disc = sqrt(Disc);
#endif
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
    for (int i = 0; i < 3; i++) {
        if (AbsF((&Dir.x)[i]) < 1e-5f) {
            if ((&Origin.x)[i] < (&Min.x)[i] || (&Origin.x)[i] > (&Max.x)[i]) {
                return -1.0f;
            }
        } else {
            invDir = 1.0f / (&Dir.x)[i];
            t0 = ((&Min.x)[i] - (&Origin.x)[i]) * invDir;
            t1 = ((&Max.x)[i] - (&Origin.x)[i]) * invDir;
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

/* The point of the segment A-B nearest to P (called only from GetManifoldSphereCapsule; the
 * original has it here, after RayCastAABB and before EndPointList.cpp's functions). */
// FUNCTION: BIONICLE 0x5af630
void ClosestPointOnLine(VuVec &P, VuVec &A, VuVec &B, VuVec &Out) {
    VuVec AB = B - A;
    VuVec AP = P - A;
    float t = AP.Dot(AB) / AB.Dot(AB);
    if (t < 0.0f) {
        t = 0.0f;
    } else if (t > 1.0f) {
        t = 1.0f;
    }
    VuVec v = AB * t;
    Out = A + v;
}
