#ifndef DYNO_CONTACTPOINT_H
#define DYNO_CONTACTPOINT_H

#include "VuVec.h"
#include "Toolkit/Memory.h"

struct Material;

/* VuVec::Magnitude expanded in place: the exe's manifold builders have the SSE code inline
 * with a pointer local (MSVC 7.1 won't inline an __asm function), where NewTerrain.cpp
 * calls 0x401000. Use inside a block; `result` is a float. */
#ifdef __clang__
#define VU_MAGNITUDE(vec, result) { (result) = bh_vu_magnitude(&(vec)); } /* the asm below in C (VuVec.h) */
#else
#define VU_MAGNITUDE(vec, result) \
    { \
        VuVec *vp_ = &(vec); \
        __asm mov eax, vp_ \
        __asm movaps xmm0, [eax] \
        __asm mulps xmm0, xmm0 \
        __asm movaps xmm1, xmm0 \
        __asm shufps xmm1, xmm1, 0x55 \
        __asm addss xmm0, xmm1 \
        __asm movhlps xmm1, xmm0 \
        __asm addss xmm0, xmm1 \
        __asm sqrtss xmm0, xmm0 \
        __asm movss result, xmm0 \
    }
#endif

/* A contact point, a node in a manifold's list (PS2: gameapi/DynoSDK/Engine; the PC has no
 * vtable, so Next is at 0). */
struct ContactPoint2 : DynoMem<ContactPoint2> {
    /* Placement new, for the builders that have the pool's allocation inline. */
    static void *operator new(size_t, void *p) {
        return p;
    }
    using DynoMemBase::operator new;

    ContactPoint2 *Next;
    VuVec Point;
    VuVec Normal;
    VuVec Lamda;
    float Depth;
    unsigned int Hash;
    Material *MaterialA;
    Material *MaterialB;
    int TerrainType;

    /* The constructor (also out of line at 0x5a4090; the last argument is unused). Its body is
     * visible, so callers know it can't throw and need no unwinding; GetManifoldBoxBox has it
     * expanded in place. */
    ContactPoint2(VuVec &P, VuVec &N, float D, unsigned int H, Material *A, Material *B, int Unused);
};
DYNO_SIZE32(ContactPoint2, 0x60);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
/* The contact builders carve it with Memory::Alloc(sizeof(ContactPoint2)), which counts that as its i686 size too
 * (Memory.h): the same 0x60 bytes in both layouts. */
typedef char DynoSize64Check_ContactPoint2[sizeof(ContactPoint2) == DynoSize32<ContactPoint2>::value ? 1 : -1];
#endif

// FUNCTION: BIONICLE 0x5a4090
inline ContactPoint2::ContactPoint2(VuVec &P, VuVec &N, float D, unsigned int H, Material *A, Material *B, int Unused) {
    Point = P;
    Normal = N;
    Depth = D;
    Hash = H;
    Next = 0;
    MaterialA = A;
    MaterialB = B;
    TerrainType = 0;
}

#endif
