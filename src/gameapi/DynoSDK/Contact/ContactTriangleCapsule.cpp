#include "Contact/Manifold.h"
#include "Contact/ContactPoint.h"

/* The point of triangle ABC nearest to P, written to Out; returns the squared distance
 * (the PC's name for 0x5b1ed0 was GetManifoldTriangleCapsule; it isn't a manifold builder). */
// FUNCTION: BIONICLE 0x5b1ed0
float ClosestPointOnTriangle(VuVec *P, VuVec *Out, VuVec *A, VuVec *B, VuVec *C) {
    float abx = B->x - A->x;
    float aby = B->y - A->y;
    float abz = B->z - A->z;
    float acx = C->x - A->x;
    float acy = C->y - A->y;
    float acz = C->z - A->z;
    VuVec v;
    v.x = P->x - A->x;
    v.y = P->y - A->y;
    v.z = P->z - A->z;
    float d1 = abx * v.x + v.y * aby + v.z * abz;
    float d2 = acx * v.x + acy * v.y + acz * v.z;
    if (d1 <= 0.0f && d2 <= 0.0f) {
        *Out = *A;
        return v.x * v.x + v.y * v.y + v.z * v.z;
    }
    v.x = P->x - B->x;
    v.y = P->y - B->y;
    v.z = P->z - B->z;
    float d3 = v.x * abx + v.y * aby + v.z * abz;
    float d4 = v.x * acx + v.y * acy + v.z * acz;
    if (d3 >= 0.0f && d4 <= d3) {
        *Out = *B;
        return v.x * v.x + v.y * v.y + v.z * v.z;
    }
    v.x = P->x - C->x;
    v.y = P->y - C->y;
    v.z = P->z - C->z;
    float d5 = v.x * abx + v.y * aby + v.z * abz;
    float d6 = v.x * acx + v.y * acy + v.z * acz;
    if (d6 >= 0.0f && d5 <= d6) {
        *Out = *C;
        return v.x * v.x + v.y * v.y + v.z * v.z;
    }
    float vc = d4 * d1 - d3 * d2;
    if (vc > 0.0f || d1 < 0.0f || d3 > 0.0f) {
        float vb = d5 * d2 - d6 * d1;
        if (vb > 0.0f || d2 < 0.0f || d6 > 0.0f) {
            float va = d6 * d3 - d5 * d4;
            VuVec bc;
            bc.x = C->x - B->x;
            bc.y = C->y - B->y;
            bc.z = C->z - B->z;
            if (va > 0.0f || (d4 - d3) < 0.0f || (d5 - d6) < 0.0f) {
                float denom = 1.0f / (va + vb + vc);
                float s = vb * denom;
                float t = denom * vc;
                v.x = acx * t + abx * s + A->x;
                v.y = acy * t + aby * s + A->y;
                v.z = acz * t + abz * s + A->z;
                *Out = v;
            } else {
                *Out = *B + bc * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
            }
        } else {
            VuVec ac;
            ac.x = acx;
            ac.y = acy;
            ac.z = acz;
            *Out = *A + ac * (d2 / (d2 - d6));
        }
    } else {
        VuVec ab;
        ab.x = abx;
        ab.y = aby;
        ab.z = abz;
        *Out = *A + ab * (d1 / (d1 - d3));
    }
    VuVec d = *P - *Out;
    return d.x * d.x + d.y * d.y + d.z * d.z;
}
