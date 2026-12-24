/* Force-included into cpuid.cpp's asm build for the made-up CPUs (tools/asmeq/cpuidt.cpp), which
 * also gets -Dcpuid="call bh_fake_cpuid" -Dpopfd="call bh_fake_popfd": the asm names them. */
extern "C" void bh_fake_cpuid(void);
extern "C" void bh_fake_popfd(void);
