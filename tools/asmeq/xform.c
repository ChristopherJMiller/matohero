/* NuVecMtxTransformOutcodePC (src/nu2api/nu3d/pc/nurndr.c): the SSE asm against the C of the clang
 * builds. tools/asmeq.py cuts the outcode tables and the function out of nurndr.c into
 * nurndr_xform.inc and builds this twice (ASMEQ_ASM: __clang__ undefined, so the asm). Record: MXCSR,
 * n, in place or not, nearclip, zx, zy, the four "one" lanes (farclip), the matrix, the points, then
 * the transformed points and the outcodes. */
#include "asmeq.h"
#include "nucamera.h"

NUCAMERA global_camera;
float zx;
float zy;

#ifdef ASMEQ_ASM
#undef __clang__
#endif
#include "nurndr_xform.inc"

static __declspec(align(16)) float mtx[16];
static __declspec(align(16)) float src[24];
static __declspec(align(16)) float dst[24];
static __declspec(align(16)) unsigned int oc[8];

/* Matrix entries: mostly a rotation-and-scale part and a translation of game size, sometimes any
 * float. */
static float entry(int i) {
    if (asmeq_rand() % 8 == 0) {
        return asmeq_float();
    }
    return i >= 12 ? asmeq_uniform(-2000.0f, 2000.0f) : asmeq_uniform(-3.0f, 3.0f);
}

int main(int argc, char **argv) {
    unsigned int cases = argc > 1 ? (unsigned int)atoi(argv[1]) : 8192;
    unsigned int c, m, i;

    for (c = 0; c < cases; c++) {
        float in_mtx[16], in_src[24], one[4], nearc, fx, fy;
        int n = 1 + (int)(asmeq_rand() % 8);
        int inplace = asmeq_rand() % 8 == 0;
        float farc;

        asmeq_set_mxcsr(0x1f80u);
        for (i = 0; i < 16; i++) {
            in_mtx[i] = entry((int)i);
        }
        for (i = 0; i < 24; i++) {
            in_src[i] = asmeq_rand() % 4 ? asmeq_uniform(-3000.0f, 3000.0f) : asmeq_float();
        }
        farc = asmeq_rand() % 4 ? asmeq_uniform(1.0f, 5000.0f) : asmeq_float();
        for (i = 0; i < 4; i++) {
            /* NuCameraClipTestExtents sets all four lanes to farclip; any values here */
            one[i] = asmeq_rand() % 8 ? farc : asmeq_float();
        }
        nearc = asmeq_rand() % 4 ? asmeq_uniform(0.01f, 10.0f) : asmeq_float();
        fx = asmeq_rand() % 4 ? asmeq_uniform(0.1f, 3.0f) : asmeq_float();
        fy = asmeq_rand() % 4 ? asmeq_uniform(0.1f, 3.0f) : asmeq_float();

        for (m = 0; m < ASMEQ_NMODES; m++) {
            unsigned int rec[4 + 3 + 4 + 16 + 24 + 24 + 8];
            float *d = inplace ? src : dst;
            unsigned int *r = rec;

            memcpy(mtx, in_mtx, sizeof(mtx));
            memcpy(src, in_src, sizeof(src));
            for (i = 0; i < 24; i++) {
                dst[i] = asmeq_bits(0xdeadbeefu);
            }
            memset(oc, 0xa5, sizeof(oc));
            memcpy(pcvu_one.f, one, sizeof(one));
            global_camera.nearclip = nearc;
            zx = fx;
            zy = fy;

            asmeq_set_mxcsr(asmeq_mxcsr_modes[m]);
            NuVecMtxTransformOutcodePC(d, src, mtx, n, oc);
            asmeq_set_mxcsr(0x1f80u);

            *r++ = asmeq_mxcsr_modes[m];
            *r++ = (unsigned int)n;
            *r++ = (unsigned int)inplace;
            *r++ = 0;
            memcpy(r, &nearc, 4);
            memcpy(r + 1, &fx, 4);
            memcpy(r + 2, &fy, 4);
            r += 3;
            memcpy(r, one, 16);
            r += 4;
            memcpy(r, in_mtx, 64);
            r += 16;
            memcpy(r, in_src, 96);
            r += 24;
            memcpy(r, d, 96);
            r += 24;
            memcpy(r, oc, 32);
            asmeq_write(rec, sizeof(rec));
        }
    }
    return 0;
}
