/* CpuDetectFeatures (src/nu2api/nuwin32/cpuid.cpp): the asm against the C of the clang builds.
 * Linked with cpuid.cpp built four ways (tools/asmeq.py): the C or the asm, on this CPU or on made-up
 * ones. Made up: the asm's `cpuid` is `call bh_fake_cpuid` and its `popfd` `call bh_fake_popfd`
 * (-D), the C's __cpuid and __get_cpuid_max are fake_c.h's; both answer from bh_fake_tab. Record per
 * run: every global CpuDetectFeatures writes, and the vendor string. */
#include "asmeq.h"

extern int cpu_vendor, cpu_amd_3dnow, cpu_sse, cpu_sse2, cpu_has_cpuid, cpu_max_level, cpu_type,
    cpu_family, cpu_model, cpu_stepping, cpu_fpu, cpu_vme, cpu_de, cpu_pse, cpu_tsc, cpu_msr, cpu_pae,
    cpu_mce, cpu_cx8, cpu_apic, cpu_mtrr, cpu_pge, cpu_mca, cpu_cmov, cpu_mmx, cpu_detected;
extern unsigned int cpu_ext_max, cpu_ext_features;
extern char cpu_brand_id;
extern char cpu_vendor_string[16];
extern "C" void CpuDetectFeatures(void);

static int *const ints[] = {
    &cpu_vendor, &cpu_amd_3dnow, &cpu_sse, &cpu_sse2, &cpu_has_cpuid, &cpu_max_level, &cpu_type,
    &cpu_family, &cpu_model, &cpu_stepping, &cpu_fpu, &cpu_vme, &cpu_de, &cpu_pse, &cpu_tsc, &cpu_msr,
    &cpu_pae, &cpu_mce, &cpu_cx8, &cpu_apic, &cpu_mtrr, &cpu_pge, &cpu_mca, &cpu_cmov, &cpu_mmx,
    &cpu_detected, (int *)&cpu_ext_max, (int *)&cpu_ext_features,
};
#define NINTS (sizeof(ints) / sizeof(ints[0]))

/* The made-up CPU: {leaf, eax, ebx, ecx, edx}; a leaf not listed answers zeros. */
extern "C" {
unsigned int bh_fake_tab[8][5];
unsigned int bh_fake_n;
unsigned int bh_fake_nocpuid;

void bh_fake_cpuid_c(unsigned int leaf, unsigned int *a, unsigned int *b, unsigned int *c, unsigned int *d) {
    unsigned int i;
    for (i = 0; i < bh_fake_n; i++) {
        if (bh_fake_tab[i][0] == leaf) {
            *a = bh_fake_tab[i][1];
            *b = bh_fake_tab[i][2];
            *c = bh_fake_tab[i][3];
            *d = bh_fake_tab[i][4];
            return;
        }
    }
    *a = *b = *c = *d = 0;
}

/* As <cpuid.h>'s: 0 without CPUID (the signature untouched), else leaf 0's eax, ebx in *sig. */
unsigned int bh_fake_get_cpuid_max(unsigned int leaf, unsigned int *sig) {
    unsigned int a, b, c, d;
    if (bh_fake_nocpuid) {
        return 0;
    }
    bh_fake_cpuid_c(leaf, &a, &b, &c, &d);
    if (sig) {
        *sig = b;
    }
    return a;
}
}

/* The asm's stand-ins: cpuid (leaf in eax; eax..edx out, nothing else changed but the flags, which
 * the asm sets again before it tests them) and popfd (without CPUID the ID bit doesn't stick, so the
 * flags come back as they were before the asm toggled it). */
__asm__(".text\n"
        ".globl bh_fake_cpuid\n"
        "bh_fake_cpuid:\n"
        "  push %esi\n"
        "  push %edi\n"
        "  mov $bh_fake_tab, %esi\n"
        "  mov bh_fake_n, %edi\n"
        "1:\n"
        "  test %edi, %edi\n"
        "  jz 3f\n"
        "  cmp (%esi), %eax\n"
        "  je 2f\n"
        "  add $20, %esi\n"
        "  dec %edi\n"
        "  jmp 1b\n"
        "2:\n"
        "  mov 4(%esi), %eax\n"
        "  mov 8(%esi), %ebx\n"
        "  mov 12(%esi), %ecx\n"
        "  mov 16(%esi), %edx\n"
        "  pop %edi\n"
        "  pop %esi\n"
        "  ret\n"
        "3:\n"
        "  xor %eax, %eax\n"
        "  xor %ebx, %ebx\n"
        "  xor %ecx, %ecx\n"
        "  xor %edx, %edx\n"
        "  pop %edi\n"
        "  pop %esi\n"
        "  ret\n"
        ".globl bh_fake_popfd\n"
        "bh_fake_popfd:\n"
        "  cmpl $0, bh_fake_nocpuid\n"
        "  je 4f\n"
        "  xorl $0x200000, 4(%esp)\n"
        "4:\n"
        "  pushl 4(%esp)\n"
        "  popfl\n"
        "  ret $4\n");

static void reset(void) {
    unsigned int i;
    for (i = 0; i < NINTS; i++) {
        *ints[i] = 0;
    }
    cpu_brand_id = 0;
    memcpy(cpu_vendor_string, "????????????\0\0\0", 16);
}

static void record(void) {
    unsigned int rec[NINTS + 1 + 4];
    unsigned int i;
    for (i = 0; i < NINTS; i++) {
        rec[i] = (unsigned int)*ints[i];
    }
    rec[NINTS] = (unsigned char)cpu_brand_id;
    memcpy(&rec[NINTS + 1], cpu_vendor_string, 16);
    asmeq_write(rec, sizeof(rec));
}

static void vendor(const char *s, unsigned int max) {
    bh_fake_tab[0][0] = 0;
    bh_fake_tab[0][1] = max;
    memcpy(&bh_fake_tab[0][2], s, 4);
    memcpy(&bh_fake_tab[0][4], s + 4, 4);
    memcpy(&bh_fake_tab[0][3], s + 8, 4);
}

static void leaf(unsigned int slot, unsigned int l, unsigned int a, unsigned int b, unsigned int c, unsigned int d) {
    bh_fake_tab[slot][0] = l;
    bh_fake_tab[slot][1] = a;
    bh_fake_tab[slot][2] = b;
    bh_fake_tab[slot][3] = c;
    bh_fake_tab[slot][4] = d;
}

int main(int argc, char **argv) {
    static const char *const vendors[] = {"GenuineIntel", "AuthenticAMD", "CyrixInstead", "CentaurHauls",
                                          "GenuineIntek", "AuthenticAMd", "Cyrix_nstead", "????????????"};
    static const unsigned int maxes[] = {0, 1, 2, 0xd, 0x16, 0x7fffffffu, 0x80000000u, 0xffffffffu};
    static const unsigned int extmaxes[] = {0, 1, 0x7fffffffu, 0x80000000u, 0x80000001u, 0x80000008u, 0xffffffffu};
    unsigned int rounds = argc > 2 ? (unsigned int)atoi(argv[2]) : 64;
    unsigned int v, mx, e, r;

    if (argc > 1 && strcmp(argv[1], "real") == 0) {
        reset();
        CpuDetectFeatures();
        record();
        return 0;
    }
    /* No CPUID. */
    bh_fake_nocpuid = 1;
    bh_fake_n = 0;
    reset();
    CpuDetectFeatures();
    record();
    bh_fake_nocpuid = 0;
    for (v = 0; v < sizeof(vendors) / sizeof(vendors[0]); v++) {
        for (mx = 0; mx < sizeof(maxes) / sizeof(maxes[0]); mx++) {
            for (e = 0; e < sizeof(extmaxes) / sizeof(extmaxes[0]); e++) {
                for (r = 0; r < rounds; r++) {
                    vendor(vendors[v], maxes[mx]);
                    leaf(1, 1, asmeq_rand(), asmeq_rand(), asmeq_rand(), asmeq_rand());
                    leaf(2, 0x80000000u, extmaxes[e], asmeq_rand(), asmeq_rand(), asmeq_rand());
                    leaf(3, 0x80000001u, asmeq_rand(), asmeq_rand(), asmeq_rand(), asmeq_rand());
                    bh_fake_n = asmeq_rand() % 4 ? 4 : 3; /* sometimes no leaf 0x80000001 */
                    reset();
                    CpuDetectFeatures();
                    record();
                }
            }
        }
    }
    return 0;
}
