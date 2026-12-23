/* Force-included into every translation unit of the clang build (CMakeLists.txt); cl 7.1 and
 * tools/build.py never see it. What cl accepts and clang does not, kept with cl's meaning
 * (docs/clang.md). */
#pragma once

#ifdef __cplusplus
/* cl binds a temporary to a non-const reference (`void SetPos(VuVec &); SetPos(a + b);`), an
 * extension clang does not have. bh_lvalue(a + b) is that temporary as an lvalue: it lives to the
 * end of the full expression, as in cl. Used at those calls under __clang__. */
template <class T> inline T &bh_lvalue(const T &t) {
    return const_cast<T &>(t);
}
#endif

/* cl 7.1 emits an inline function out of line (a COMDAT) wherever it doesn't inline a call, and
 * other files call that copy: C __inline functions (nustring.c's NuStrCpy), C++ ones defined in a
 * .cpp (Profile::SetPrefSFXVolume) and /alternatename targets (VuVec's operators, from vfx_ed.c).
 * The source relies on it. clang inlines every call and keeps no copy, so those calls would have
 * nothing to link to. `used` keeps each as a COMDAT of selection any, as cl's; it also keeps
 * unused static inlines, which cl drops (code size only). */
#define __inline __inline __attribute__((used))
#define __forceinline __forceinline __attribute__((used))
#if defined(__cplusplus) && defined(_MSC_VER)
/* Only against 7.1's C++98 headers: a newer library's `inline namespace` can't take it. */
#define inline inline __attribute__((used))
#endif
