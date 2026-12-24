/* Shared by tools/asmeq.py's test programs: a reproducible stream of inputs, MXCSR modes and the
 * output. Each program is built twice from the same source, once with the game's C (as the clang
 * builds compile it) and once with its MSVC asm (__clang__ undefined after the system headers), and
 * writes the same records; tools/asmeq.py compares the two outputs. i686 only. */
#ifndef ASMEQ_H
#define ASMEQ_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* xorshift64*: the same sequence in both builds of a program. */
static unsigned long long asmeq_state = 0x9e3779b97f4a7c15ull;

static unsigned int asmeq_rand(void) {
    asmeq_state ^= asmeq_state >> 12;
    asmeq_state ^= asmeq_state << 25;
    asmeq_state ^= asmeq_state >> 27;
    return (unsigned int)((asmeq_state * 0x2545f4914f6cdd1dull) >> 32);
}

static float asmeq_bits(unsigned int u) {
    float f;
    memcpy(&f, &u, 4);
    return f;
}

static float asmeq_uniform(float lo, float hi) {
    return lo + (hi - lo) * (float)(asmeq_rand() >> 8) * (1.0f / 16777216.0f);
}

/* A float of one of several kinds: game-sized values, any bit pattern (NaNs, infinities, denormals
 * among them), tiny and huge magnitudes, and the special values. */
static float asmeq_float(void) {
    static const unsigned int specials[] = {
        0x00000000u, 0x80000000u, 0x3f800000u, 0xbf800000u, 0x7f800000u, 0xff800000u, 0x7fc00000u,
        0xffc00000u, 0x7fa00001u, 0xff812345u, 0x7fbfffffu, 0x00000001u, 0x807fffffu, 0x00800000u,
        0x7f7fffffu, 0xff7fffffu, 0x1f800000u, 0x5f800000u,
    };
    unsigned int k = asmeq_rand() % 16;
    if (k < 8) {
        return asmeq_uniform(-1000.0f, 1000.0f);
    }
    if (k < 10) {
        return asmeq_uniform(-2.0f, 2.0f);
    }
    if (k < 12) {
        return asmeq_bits(asmeq_rand());
    }
    if (k < 13) {
        /* tiny: exponent near the denormal range, so squares underflow */
        return asmeq_bits((asmeq_rand() & 0x807fffffu) | ((asmeq_rand() % 48) << 23));
    }
    if (k < 14) {
        /* huge: squares and sums overflow */
        return asmeq_bits((asmeq_rand() & 0x807fffffu) | ((200 + asmeq_rand() % 55) << 23));
    }
    return asmeq_bits(specials[asmeq_rand() % (sizeof(specials) / sizeof(specials[0]))]);
}

/* MXCSR settings: the default, the three other rounding modes, flush-to-zero, denormals-are-zero
 * and both. All exceptions stay masked. */
static const unsigned int asmeq_mxcsr_modes[] = {
    0x1f80u, 0x3f80u, 0x5f80u, 0x7f80u, 0x9f80u, 0x1fc0u, 0x9fc0u,
};
#define ASMEQ_NMODES (sizeof(asmeq_mxcsr_modes) / sizeof(asmeq_mxcsr_modes[0]))

static void asmeq_set_mxcsr(unsigned int m) {
    __asm__ __volatile__("ldmxcsr %0" : : "m"(m));
}

static void asmeq_write(const void *p, size_t n) {
    if (fwrite(p, 1, n, stdout) != n) {
        perror("asmeq: write");
        exit(2);
    }
}

#endif
