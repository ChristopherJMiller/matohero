#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"

static __inline VuVec ScaleBackI(const VuVec &v, float s) {
    VuVec r;
    r.x = v.x * s;
    r.y = v.y * s;
    r.z = v.z * s;
    return r;
}

static __inline float SqrLen(const VuVec &d) {
    return d.z * d.z + d.y * d.y + d.x * d.x;
}

/* The point of triangle ABC nearest to P, written to Out; returns the squared distance
 * (the PC's name for 0x5b1ed0 was GetManifoldTriangleCapsule; it isn't a manifold builder). */
// FUNCTION: BIONICLE 0x5b1ed0
float ClosestPointOnTriangle(VuVec *P, VuVec *Out, VuVec *A, VuVec *B, VuVec *C) {
    VuVec ab = SubFwd(*B, *A);
    VuVec ac = SubFwd(*C, *A);
    VuVec v = SubFwd(*P, *A);
    float d1 = v.x * ab.x + ab.y * v.y + ab.z * v.z;
    float d2 = v.x * ac.x + v.y * ac.y + v.z * ac.z;
    if (d1 <= 0.0f && d2 <= 0.0f) {
        *Out = *A;
        return v.x * v.x + v.y * v.y + v.z * v.z;
    }
    v = SubFwd(*P, *B);
    float d3;
    d3 = v.x * ab.x + v.y * ab.y + v.z * ab.z;
    float d4 = v.x * ac.x + v.y * ac.y + v.z * ac.z;
    if (d3 >= 0.0f && d4 <= d3) {
        *Out = *B;
        return v.x * v.x + v.z * v.z + v.y * v.y;
    }
    v = SubFwd(*P, *C);
    float d5 = v.x * ab.x + v.y * ab.y + v.z * ab.z;
    float d6 = v.x * ac.x + v.y * ac.y + v.z * ac.z;
    if (d6 >= 0.0f && d5 <= d6) {
        *Out = *C;
        return v.x * v.x + v.y * v.y + v.z * v.z;
    }
    float vc = d4 * d1 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        *Out = *A + ab * (d1 / (d1 - d3));
    } else {
        float vb = d5 * d2 - d6 * d1;
        if (!(vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)) {
            float va;
            va = d6 * d3 - d5 * d4;
            VuVec bc;
            bc.x = C->x - B->x;
            bc.z = C->z - B->z;
            bc.y = C->y - B->y;
            if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
                *Out = *B + bc * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
            } else {
                float denom = 1.0f / (va + vb + vc);
                float vv = vb * denom;
                float ww = denom * vc;
                ac = ScaleBackI(ac, ww);
                VuVec Q = ScaleBackI(ab, vv);
                Q = Q.AddFwd(*A);
                Q = ac.AddFwd(Q);
                *Out = Q;
            }
        } else {
            *Out = *A + ac * (d2 / (d2 - d6));
        }
    }
    return SqrLen(*P - *Out);
}
