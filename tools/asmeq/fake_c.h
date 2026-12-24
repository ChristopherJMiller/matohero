/* Force-included into cpuid.cpp's C build for the made-up CPUs (tools/asmeq/cpuidt.cpp): the
 * compiler's <cpuid.h> first (so cpuid.cpp's own include of it does nothing), then its __cpuid and
 * __get_cpuid_max answered from cpuidt.cpp's table. */
#include <cpuid.h>
#undef __cpuid
#define __cpuid(l, a, b, c, d) bh_fake_cpuid_c((l), &(a), &(b), &(c), &(d))
#define __get_cpuid_max(l, s) bh_fake_get_cpuid_max((l), (s))
extern "C" void bh_fake_cpuid_c(unsigned int, unsigned int *, unsigned int *, unsigned int *, unsigned int *);
extern "C" unsigned int bh_fake_get_cpuid_max(unsigned int, unsigned int *);
