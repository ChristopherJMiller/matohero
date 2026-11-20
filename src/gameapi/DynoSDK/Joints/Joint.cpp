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
        float a = N.z * N.z + N.y * N.y;
        float k = 1.0f / (float)sqrt(a);
        P.x = 0.0f;
        P.w = 1.0f;
        P.y = -(k * N.z);
        P.z = k * N.y;
        Q.w = 1.0f;
        Q.x = k * a;
        Q.y = -(P.z * N.x);
        Q.z = N.x * P.y;
    } else {
        float a = N.y * N.y + N.x * N.x;
        float k = 1.0f / (float)sqrt(a);
        P.z = 0.0f;
        P.w = 1.0f;
        P.x = -(k * N.y);
        P.y = k * N.x;
        Q.w = 1.0f;
        Q.x = -(N.z * P.y);
        Q.y = P.x * N.z;
        Q.z = k * a;
    }
}
