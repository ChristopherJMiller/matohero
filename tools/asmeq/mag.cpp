/* VuVec::Magnitude (src/gameapi/DynoSDK/VuVec.cpp): the SSE asm against bh_vu_magnitude (VuVec.h),
 * the C every VU_MAGNITUDE macro and VuVecLength-style inline of the clang builds uses. Linked with
 * VuVec.cpp built one way or the other (tools/asmeq.py). Record: x, y, z, w, MXCSR, result (bits). */
#include "asmeq.h"
#include "VuVec.h"

/* VuVec::Normalise's callee (not tested). */
extern "C" void NuVecNorm(void *, void *) {
}

static VuVec vecs[1024];

int main(int argc, char **argv) {
    unsigned int rounds = argc > 1 ? (unsigned int)atoi(argv[1]) : 256;
    unsigned int r, m, i;

    for (r = 0; r < rounds; r++) {
        asmeq_set_mxcsr(0x1f80u);
        for (i = 0; i < 1024; i++) {
            vecs[i].x = asmeq_float();
            vecs[i].y = asmeq_float();
            vecs[i].z = asmeq_float();
            vecs[i].w = asmeq_float();
        }
        for (m = 0; m < ASMEQ_NMODES; m++) {
            for (i = 0; i < 1024; i++) {
                unsigned int rec[6];
                float f;
                asmeq_set_mxcsr(asmeq_mxcsr_modes[m]);
                f = vecs[i].Magnitude();
                asmeq_set_mxcsr(0x1f80u);
                memcpy(rec, &vecs[i], 16);
                rec[4] = asmeq_mxcsr_modes[m];
                memcpy(&rec[5], &f, 4);
                asmeq_write(rec, sizeof(rec));
            }
        }
    }
    return 0;
}
