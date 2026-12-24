extern "C" {
#include "nuvec.h"
}
#include "DynoSDK/VuVec.h"

/* The vector's length (SSE inline assembly on PC; the PS2 uses the VU). */
// FUNCTION: BIONICLE 0x401000
float VuVec::Magnitude() {
#ifdef __clang__
    /* The asm below in C (VuVec.h). */
    return bh_vu_magnitude(this);
#else
    float result;

    __asm {
        mov eax, this
        movaps xmm0, [eax]
        mulps xmm0, xmm0
        movaps xmm1, xmm0
        shufps xmm1, xmm1, 0x55
        addss xmm0, xmm1
        movhlps xmm1, xmm0
        addss xmm0, xmm1
        sqrtss xmm0, xmm0
        movss result, xmm0
    }
    return result;
#endif
}

// FUNCTION: BIONICLE 0x4055d0
void VuVec::Normalise() {
    NuVecNorm((NUVEC *)this, (NUVEC *)this);
    w = 1.0f;
}
