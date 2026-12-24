#ifndef VUVEC_H
#define VUVEC_H

/* The Dyno SDK's vector and matrix (gameapi/DynoSDK on the PS2): the VU's 128-bit
 * registers, so 16-byte aligned. PS2 names and layouts, C++ only; the PS2 has many more
 * inline methods, added here as they're needed. This header's name is ours. */

/* 16 bytes copied as four ints: the PS2's 128-bit type V128 (typedef long128 V128). */
struct V128 {
    int v[4];
};

struct __declspec(align(16)) VuVec {
    float x;
    float y;
    float z;
    float w;

    VuVec();
    VuVec(float vx, float vy, float vz) {
        x = vx;
        y = vy;
        z = vz;
        w = 1.0f;
    }

    /* All four components; a temporary built from it and copied into a vector keeps only its
     * w store in the code (the original's DayNightStuff::CheckSplines and ::Process). */
    VuVec(float vx, float vy, float vz, float vw) {
        x = vx;
        y = vy;
        z = vz;
        w = vw;
    }

    /* From a three-float vector (an NUVEC), w = 1; out-of-line copy at 0x4055b0. */
    VuVec(float *v);

    void Set(float vx, float vy, float vz) {
        x = vx;
        y = vy;
        z = vz;
        w = 1.0f;
    }

    VuVec &operator=(const VuVec &v);

    /* The component by index (the PS2's float &operator[]). */
    float &operator[](int i) {
        return (&x)[i];
    }

    /* Not equal (an out-of-line copy at 0x46df30, in game/levelmgr.cpp). */
    int operator!=(const VuVec &v) const;

    /* The scaled vector; w is left unset. */
    VuVec operator*(float s);

    /* The sum and difference; w is left unset. */
    VuVec operator+(const VuVec &v) const;

    /* The same sum with the operands the other way round (`x + v.x`): some of the
     * original's inlined sums (GjkFacet) compile with this operand order, while the
     * out-of-line operator+ at 0x405740 is `v.x + x`. Name ours. */
    __forceinline VuVec AddFwd(const VuVec &v) const {
        VuVec r;
        r.x = x + v.x;
        r.y = y + v.y;
        r.z = z + v.z;
        return r;
    }

    VuVec operator-(const VuVec &v) const;

    /* In place; the addend is a temporary (a copy of it shows in
     * GjkSimplex::ComputeVector). The original's out-of-line copies return this. */
    VuVec &operator+=(const VuVec &b);
    void operator-=(const VuVec &b) {
        x = x - b.x;
        y = y - b.y;
        z = z - b.z;
    }
    VuVec &operator*=(float s);

    /* The negated vector; w is left unset. */
    VuVec operator-() const;

    bool operator==(const VuVec &v) const {
        return v.x == x && v.y == y && v.z == z;
    }

    float Dot(const VuVec &v) const {
        return x * v.x + y * v.y + z * v.z;
    }

    float Magnitude();

    /* Normalise in place (NuVecNorm), w = 1; out of line, in VuVec.cpp. */
    void Normalise();
};

#ifdef __clang__
/* VuVec::Magnitude's SSE asm in C, for the clang builds (docs/64bit.md 3.1); cl keeps the asm,
 * here (VuVec.cpp) and where the original has it inline (the VU_MAGNITUDE macros, the VuVecLength
 * inlines). The asm squares the four lanes (mulps), adds y*y to x*x, then z*z to that (addss), and
 * takes the square root (sqrtss); w is not summed. Each step here is the same single-precision
 * operation in the same order: both clang builds do float math in SSE2 scalar, under the same MXCSR
 * as the asm, and nothing is fused (contract off). The square root is the instruction itself
 * (__builtin_elementwise_sqrt: sqrtf would be a call into 7.1's CRT on clang-cl, through a double).
 * The asm's movaps needed a 16-byte aligned vector; this doesn't. tools/asmeq.py compares the two
 * over many inputs. */
inline float bh_vu_magnitude(const VuVec *v) {
#pragma clang fp contract(off)
    float x2 = v->x * v->x;
    float y2 = v->y * v->y;
    float z2 = v->z * v->z;
    float sum = x2 + y2;
    sum = sum + z2;
    return __builtin_elementwise_sqrt(sum);
}
#endif

/* By-value vector helpers the original inlined at many sites (DynoSDK and game code): each
 * component goes through a stack temporary, `fstp [t]; mov eax, [t]; mov [dst], eax`, which
 * the operators in place don't reproduce (docs/matching.md). Operand order matters:
 * ScaleFwd loads the scalar first, ScaleBack the vector. */
static __forceinline VuVec SubFwd(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

static __forceinline VuVec ScaleFwd(float s, const VuVec &v) {
    VuVec r;
    r.x = s * v.x;
    r.y = s * v.y;
    r.z = s * v.z;
    return r;
}

static __forceinline VuVec ScaleBack(const VuVec &v, float s) {
    VuVec r;
    r.x = v.x * s;
    r.y = v.y * s;
    r.z = v.z * s;
    return r;
}

/* The empty constructor: an out-of-line copy at 0x48b330, which the vector constructor
 * iterators call (WaterWeaponArc's). */
// FUNCTION: BIONICLE 0x48b330
inline VuVec::VuVec() {
}

// FUNCTION: BIONICLE 0x41d8d0
inline VuVec &VuVec::operator=(const VuVec &v) {
    x = v.x;
    y = v.y;
    z = v.z;
    w = v.w;
    return *this;
}

// FUNCTION: BIONICLE 0x4056e0
inline VuVec &VuVec::operator+=(const VuVec &b) {
    x += b.x;
    y += b.y;
    z += b.z;
    return *this;
}

// FUNCTION: BIONICLE 0x405660
inline VuVec &VuVec::operator*=(float s) {
    x = s * x;
    y = s * y;
    z = s * z;
    return *this;
}

// FUNCTION: BIONICLE 0x4055b0
inline VuVec::VuVec(float *v) {
    float vz = v[2];
    float vy = v[1];
    float vx = v[0];
    x = vx;
    y = vy;
    z = vz;
    w = 1.0f;
}

// FUNCTION: BIONICLE 0x405690
inline VuVec VuVec::operator*(float s) {
    VuVec r;
    r.x = x * s;
    r.y = y * s;
    r.z = z * s;
    return r;
}

// FUNCTION: BIONICLE 0x405740
inline VuVec VuVec::operator+(const VuVec &v) const {
    VuVec r;
    r.x = v.x + x;
    r.y = v.y + y;
    r.z = v.z + z;
    return r;
}

// FUNCTION: BIONICLE 0x401040
inline VuVec VuVec::operator-(const VuVec &v) const {
    VuVec r;
    r.x = x - v.x;
    r.y = y - v.y;
    r.z = z - v.z;
    return r;
}

// FUNCTION: BIONICLE 0x405610
inline VuVec VuVec::operator-() const {
    VuVec r;
    r.x = -x;
    r.y = -y;
    r.z = -z;
    return r;
}


struct __declspec(align(16)) VuMtx {
    float m[4][4];

    /* Sets the translation row (all four words copied, then w forced to 1; defined inline in
     * game/camera.cpp, where the out-of-line copy at 0x402950 is). */
    void SetTrans(VuVec &v);

    /* An element-by-element copy from a matrix that may not be aligned (the PS2's inline
     * VuMtx::NonAlignedCopy; defined inline in game/pickup.cpp, its one user so far, with
     * the static NuMtxCopy). */
    void NonAlignedCopy(VuMtx &mIn);

    /* A row as a vector (the PS2's VuVec &operator[]). */
    VuVec &operator[](int i);

    /* All sixteen floats zero (the PS2's inline VuMtx::Zero). */
    void Zero();
};

inline void VuMtx::Zero() {
    m[0][0] = 0.0f;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[0][3] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = 0.0f;
    m[1][2] = 0.0f;
    m[1][3] = 0.0f;
    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = 0.0f;
    m[2][3] = 0.0f;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
    m[3][3] = 0.0f;
}

inline VuVec &VuMtx::operator[](int i) {
    return *(VuVec *)m[i];
}

#endif
