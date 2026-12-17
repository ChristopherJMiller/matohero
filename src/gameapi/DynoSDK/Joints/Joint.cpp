#include <math.h>
#include "Engine/Island.h"

/* PS2: gameapi/DynoSDK/Joints/Joint.cpp. */

static __forceinline float Abs(float f) {
    *(int *)&f = *(int *)&f & 0x7fffffff;
    return f;
}

/* P and Q: two unit vectors perpendicular to N and to each other. */
// FUNCTION: BIONICLE 0x5ad6c0
void Joint::PlaneSpace(VuVec &N, VuVec &P, VuVec &Q) {
    if (Abs(N.z) > 0.70710677f) {
        float a = N.y * N.y + N.z * N.z;
        float k = 1.0f / (float)sqrt(a);
        P.x = 0.0f;
        P.y = -(k * N.z);
        P.z = k * N.y;
        P.w = 1.0f;
        Q.Set(k * a, -(N.x * P.z), P.y * N.x);
    } else {
        float a = N.x * N.x + N.y * N.y;
        float k = 1.0f / (float)sqrt(a);
        P.x = -(k * N.y);
        P.y = N.x * k;
        P.z = 0.0f;
        P.w = 1.0f;
        Q.Set(-(N.z * P.y), P.x * N.z, a * k);
    }
}
