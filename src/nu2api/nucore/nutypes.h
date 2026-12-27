#ifndef NUTYPES_H
#define NUTYPES_H

typedef signed char i8;
typedef unsigned char u8;
typedef signed short i16;
typedef unsigned short u16;
typedef signed int i32;
typedef unsigned int u32;

/* For the 64-bit port (docs/64bit.md 3.4, 3.5): integers that hold a pointer, and the 32-bit
 * results and parameters of Win32 and COM methods that the source declares as long. Under
 * _MSC_VER (cl, clang-cl) they are the types cl compiled (7.1 has no <stdint.h>); elsewhere
 * pointer-sized and 32-bit. On i686 all of them have the same size either way. */
#ifdef _MSC_VER
typedef int bh_intptr_t;
typedef unsigned int bh_uintptr_t;
typedef long bh_long32_t;
typedef unsigned long bh_ulong32_t;
#else
#include <stddef.h> /* offsetof, size_t */
#include <stdint.h>
typedef intptr_t bh_intptr_t;
typedef uintptr_t bh_uintptr_t;
typedef int bh_long32_t;
typedef unsigned int bh_ulong32_t;
#endif

/* The layout checks of cl's 32-bit layout (typedef char x[BH_LAYOUT32(offset == 0x..) ? 1 : -1]; docs/64bit.md
 * 3.3): the condition where pointers are 4 bytes (cl, clang-cl, the i686 Linux build), 1 where they are 8 (the
 * x86_64 build attempt, BH_TRY_X86_64), where cl's offsets and sizes can't hold. */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
#define BH_LAYOUT32(cond) 1
#else
#define BH_LAYOUT32(cond) (cond)
#endif

/* Pointer into a buffer being carved up (PS2 names; the PS2 union also has members for
 * engine types and PS2 hardware registers). */
typedef union variptr_u {
    void *voidptr;
    unsigned char *u8;
    char *s8;
    unsigned short *u16;
    short *s16;
    unsigned int *u32;
    int *s32;
    float *f32;
    struct numtx_s *mtx44;
    struct numtl_s *mtl;
    struct nudisplaylistitem_s *item;
    bh_uintptr_t intaddr;
} VARIPTR;

#ifndef NULL
#define NULL 0
#endif

#endif
