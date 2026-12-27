/* Force-included into every translation unit of the decompiled source in the Linux build
 * (cmake/linux.cmake); cl 7.1, tools/build.py and the clang-cl build never see it. What cl and
 * Windows give the source and Linux does not, kept with cl's meaning (docs/linux.md 4.1). The
 * port layer (port/shim, port/sdl) is compiled without it. */
#pragma once

#if !(defined(__i386__) || (defined(__x86_64__) && defined(BH_TRY_X86_64))) || !defined(__linux__)
#error "bh-linux.h: the Linux build is i686 only (docs/linux.md 6; BH_TRY_X86_64: the 64-bit attempt)"
#endif

/* The calling conventions are cdecl on Linux: DXVK native's COM methods are cdecl, and the
 * source's __fastcall declarations stand for MSVC's thiscall (vfx_ed.c, levelmgr.cpp), which the
 * Itanium C++ ABI also passes on the stack (port/shim/alternatename.cpp). */
#define __stdcall
#define __fastcall
#define __thiscall
#define _stdcall
#define _fastcall

/* cl's spelling of strdup (shadercompiler.h). */
#define _strdup strdup

/* cl's <stdlib.h> declares _exit (nudebug_pc.cpp); glibc's <unistd.h> does, which the <signal.h> of glibc 2.34
 * and later includes (bits/sigstksz.h) and 2.31's, the release build's (docs/linux.md 4.5), doesn't. The same
 * declaration as glibc's. */
#ifdef __cplusplus
extern "C"
#endif
void _exit(int __status) __attribute__((__noreturn__));

#ifdef __cplusplus
/* cl binds a temporary to a non-const reference (`void SetPos(VuVec &); SetPos(a + b);`), an
 * extension clang does not have: the calls take bh_lvalue(a + b) under __clang__, as in the
 * clang-cl build (cmake/clang-compat.h, which the Linux build doesn't include: its `inline`
 * keeper is for 7.1's headers only). */
template <class T> inline T &bh_lvalue(const T &t) {
    return const_cast<T &>(t);
}
#endif

/* rand() is MSVC 7.1's in this build too (port/shim/crt.c: 15 bits, per thread), so RAND_MAX is cl's,
 * not glibc's 2^31-1. (No source names it today: RandomInt and RandomFloat take rand() % 0x4000, and
 * debris.c's GenCodeImplode has its own constant.) <stdlib.h>'s guard keeps later includes from
 * redefining it. */
#include <stdlib.h>
#undef RAND_MAX
#define RAND_MAX 0x7fff

/* The game names its files Windows-style (`\\` separators, any case) and opens them with the
 * CRT: fopen goes through the port's path translation (port/shim/path.c), which also keeps every
 * write out of the game's own folder. */
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif
FILE *bh_fopen(const char *path, const char *mode);
#ifdef __cplusplus
}
#endif
#define fopen bh_fopen
