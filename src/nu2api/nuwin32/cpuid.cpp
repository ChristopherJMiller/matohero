#include <windows.h>

/* The CPU feature detection (Intel's CPUID sample, with its names after the sample's fields:
 * ours). The globals are the PC layer's, kept at the addresses the exe has them. */

// GLOBAL: BIONICLE 0x351a560
int cpu_vendor;
// GLOBAL: BIONICLE 0x351a564
int cpu_amd_3dnow;
// GLOBAL: BIONICLE 0x351a568
int cpu_sse;
// GLOBAL: BIONICLE 0x351a56c
int cpu_sse2;
// GLOBAL: BIONICLE 0x351a570
unsigned int cpu_ext_max;
// GLOBAL: BIONICLE 0x351a574
unsigned int cpu_ext_features;
// GLOBAL: BIONICLE 0x351a57c
int cpu_has_cpuid;
// GLOBAL: BIONICLE 0x351a580
int cpu_max_level;
// GLOBAL: BIONICLE 0x351a584
int cpu_type;
// GLOBAL: BIONICLE 0x351a588
int cpu_family;
// GLOBAL: BIONICLE 0x351a58c
int cpu_model;
// GLOBAL: BIONICLE 0x351a590
int cpu_stepping;
// GLOBAL: BIONICLE 0x351a594
char cpu_brand_id;
// GLOBAL: BIONICLE 0x351a59c
int cpu_fpu;
// GLOBAL: BIONICLE 0x351a5a0
int cpu_vme;
// GLOBAL: BIONICLE 0x351a5a4
int cpu_de;
// GLOBAL: BIONICLE 0x351a5a8
int cpu_pse;
// GLOBAL: BIONICLE 0x351a5ac
int cpu_tsc;
// GLOBAL: BIONICLE 0x351a5b0
int cpu_msr;
// GLOBAL: BIONICLE 0x351a5b4
int cpu_pae;
// GLOBAL: BIONICLE 0x351a5b8
int cpu_mce;
// GLOBAL: BIONICLE 0x351a5bc
int cpu_cx8;
// GLOBAL: BIONICLE 0x351a5c0
int cpu_apic;
// GLOBAL: BIONICLE 0x351a5c4
int cpu_mtrr;
// GLOBAL: BIONICLE 0x351a5c8
int cpu_pge;
// GLOBAL: BIONICLE 0x351a5cc
int cpu_mca;
// GLOBAL: BIONICLE 0x351a5d0
int cpu_cmov;
// GLOBAL: BIONICLE 0x351a5d4
int cpu_mmx;
// GLOBAL: BIONICLE 0x351a608
int cpu_detected;
// GLOBAL: BIONICLE 0x619da0
char cpu_amd_string[16] = "AuthenticAMD";
// GLOBAL: BIONICLE 0x619db0
char cpu_cyrix_string[16] = "CyrixInstead";
// GLOBAL: BIONICLE 0x619dc0
char cpu_vendor_string[16] = "????????????";
// GLOBAL: BIONICLE 0x619dd0
char cpu_no_cpuid_string[16] = "__No_CPUID__";
// GLOBAL: BIONICLE 0x619de0
char cpu_intel_string[16] = "GenuineIntel";

#ifdef __clang__
#include <cpuid.h>

/* Whether CPUID leaf 0's ebx, edx, ecx spell one of the vendor strings (compared as the asm does,
 * four bytes at a time). */
static int bh_cpu_vendor_is(const char *s, unsigned int b, unsigned int d, unsigned int c) {
    const unsigned int *w = (const unsigned int *)s;
    return b == w[0] && d == w[1] && c == w[2];
}

/* CpuDetectFeatures' asm in C, for the clang builds (docs/64bit.md 3.1); cl keeps the asm. The
 * same leaves into the same globals, in the same cases, quirks kept: only Intel gets cpu_sse2,
 * Cyrix gets no cpu_sse, AMD reads leaf 0x80000001 whenever leaf 0x80000000 returns anything but
 * 0, and leaf 1's type, family, model and stepping are the raw fields. <cpuid.h> is the compiler's:
 * on i686 __get_cpuid_max does the asm's EFLAGS.ID test and returns 0 without CPUID, leaving the
 * signature (leaf 0's ebx, the vendor's first four letters, never 0) as it was; x86_64 always has
 * CPUID. tools/asmeq.py compares the two on this CPU and on made-up vendors. */
static void bh_cpu_detect(void) {
    unsigned int a, b, c, d;
    unsigned int sig = 0;
    unsigned int *vs = (unsigned int *)cpu_vendor_string;
    const unsigned int *none = (const unsigned int *)cpu_no_cpuid_string;

    if (__get_cpuid_max(0, &sig) == 0 && sig == 0) {
        cpu_has_cpuid = 0;
        cpu_max_level = 0;
        vs[0] = none[0];
        vs[1] = none[1];
        vs[2] = none[2];
        return;
    }
    cpu_has_cpuid = 1;
    __cpuid(0, a, b, c, d);
    cpu_max_level = (int)a;
    vs[0] = b;
    vs[1] = d;
    vs[2] = c;
    if (bh_cpu_vendor_is(cpu_intel_string, b, d, c)) {
        cpu_vendor = 1;
    } else if (bh_cpu_vendor_is(cpu_amd_string, b, d, c)) {
        cpu_vendor = 2;
    } else if (bh_cpu_vendor_is(cpu_cyrix_string, b, d, c)) {
        cpu_vendor = 3;
    } else {
        cpu_vendor = 0;
    }
    if (a == 0) {
        return;
    }
    __cpuid(1, a, b, c, d);
    cpu_type = (a & 0x3000) >> 12;
    cpu_family = (a & 0xf00) >> 8;
    cpu_model = (a & 0xf0) >> 4;
    cpu_stepping = a & 0xf;
    cpu_brand_id = (char)b;
    cpu_fpu = d & 0x1;
    cpu_vme = (d & 0x2) >> 1;
    cpu_de = (d & 0x4) >> 2;
    cpu_pse = (d & 0x8) >> 3;
    cpu_tsc = (d & 0x10) >> 4;
    cpu_msr = (d & 0x20) >> 5;
    cpu_pae = (d & 0x40) >> 6;
    cpu_mce = (d & 0x80) >> 7;
    cpu_cx8 = (d & 0x100) >> 8;
    cpu_apic = (d & 0x200) >> 9;
    cpu_mtrr = (d & 0x1000) >> 12;
    cpu_pge = (d & 0x2000) >> 13;
    cpu_mca = (d & 0x4000) >> 14;
    cpu_cmov = (d & 0x8000) >> 15;
    cpu_mmx = (d & 0x800000) >> 23;
    if (cpu_vendor == 1) {
        cpu_sse = (d & 0x2000000) >> 25;
        cpu_sse2 = (d & 0x4000000) >> 26;
    } else if (cpu_vendor == 2) {
        cpu_sse = (d & 0x2000000) >> 25;
        __cpuid(0x80000000, a, b, c, d);
        cpu_ext_max = a;
        if (a != 0) {
            __cpuid(0x80000001, a, b, c, d);
            cpu_ext_features = d;
            cpu_amd_3dnow = d >> 31;
        }
    } else if (cpu_vendor == 3) {
        /* (The asm's signed `jl` against 0x80000000 that comes first never jumps.) */
        __cpuid(0x80000000, a, b, c, d);
        cpu_ext_max = a;
        if (0x80000001u <= cpu_ext_max) {
            __cpuid(0x80000001, a, b, c, d);
            cpu_ext_features = d;
        }
    }
}
#endif

/* Asks the processor what it is (CPUID, if it has it) and whether its SSE works. */
// FUNCTION: BIONICLE 0x5840e0
extern "C" void CpuDetectFeatures(void) {
#ifdef __clang__
    bh_cpu_detect();
#else
    __asm {
        pushfd
        pop eax
        mov ecx, eax
        xor eax, 0x200000
        push eax
        popfd
        pushfd
        pop eax
        xor eax, ecx
        jne L584154
        mov dword ptr [cpu_has_cpuid], 0x0
        mov dword ptr [cpu_max_level], 0x0
        mov ebx, dword ptr [cpu_no_cpuid_string]
        mov edx, dword ptr [cpu_no_cpuid_string+4]
        mov ecx, dword ptr [cpu_no_cpuid_string+8]
        mov dword ptr [cpu_vendor_string], ebx
        mov dword ptr [cpu_vendor_string+4], edx
        mov dword ptr [cpu_vendor_string+8], ecx
        jmp done
    L584154:
        mov dword ptr [cpu_has_cpuid], 0x1
        mov eax, 0x0
        cpuid
        mov dword ptr [cpu_max_level], eax
        mov dword ptr [cpu_vendor_string], ebx
        mov dword ptr [cpu_vendor_string+4], edx
        mov dword ptr [cpu_vendor_string+8], ecx
        cmp ebx, dword ptr [cpu_intel_string]
        jne L5841a0
        cmp edx, dword ptr [cpu_intel_string+4]
        jne L5841a0
        cmp ecx, dword ptr [cpu_intel_string+8]
        jne L5841a0
        mov dword ptr [cpu_vendor], 0x1
        jmp L5841f2
    L5841a0:
        cmp ebx, dword ptr [cpu_amd_string]
        jne L5841c4
        cmp edx, dword ptr [cpu_amd_string+4]
        jne L5841c4
        cmp ecx, dword ptr [cpu_amd_string+8]
        jne L5841c4
        mov dword ptr [cpu_vendor], 0x2
        jmp L5841f2
    L5841c4:
        cmp ebx, dword ptr [cpu_cyrix_string]
        jne L5841e8
        cmp edx, dword ptr [cpu_cyrix_string+4]
        jne L5841e8
        cmp ecx, dword ptr [cpu_cyrix_string+8]
        jne L5841e8
        mov dword ptr [cpu_vendor], 0x3
        jmp L5841f2
    L5841e8:
        mov dword ptr [cpu_vendor], 0x0
    L5841f2:
        cmp eax, 0x0
        je done
        mov eax, 0x1
        cpuid
        mov edi, eax
        and edi, 0x3000
        shr edi, 0xc
        mov dword ptr [cpu_type], edi
        mov edi, eax
        and edi, 0xf00
        shr edi, 0x8
        mov dword ptr [cpu_family], edi
        mov edi, eax
        and edi, 0xf0
        shr edi, 0x4
        mov dword ptr [cpu_model], edi
        mov edi, eax
        and edi, 0xf
        shr edi, 0x0
        mov dword ptr [cpu_stepping], edi
        mov byte ptr [cpu_brand_id], bl
        mov edi, edx
        and edi, 0x1
        shr edi, 0x0
        mov dword ptr [cpu_fpu], edi
        mov edi, edx
        and edi, 0x2
        shr edi, 1
        mov dword ptr [cpu_vme], edi
        mov edi, edx
        and edi, 0x1
        shr edi, 0x0
        mov dword ptr [cpu_fpu], edi
        mov edi, edx
        and edi, 0x4
        shr edi, 0x2
        mov dword ptr [cpu_de], edi
        mov edi, edx
        and edi, 0x8
        shr edi, 0x3
        mov dword ptr [cpu_pse], edi
        mov edi, edx
        and edi, 0x10
        shr edi, 0x4
        mov dword ptr [cpu_tsc], edi
        mov edi, edx
        and edi, 0x20
        shr edi, 0x5
        mov dword ptr [cpu_msr], edi
        mov edi, edx
        and edi, 0x40
        shr edi, 0x6
        mov dword ptr [cpu_pae], edi
        mov edi, edx
        and edi, 0x80
        shr edi, 0x7
        mov dword ptr [cpu_mce], edi
        mov edi, edx
        and edi, 0x100
        shr edi, 0x8
        mov dword ptr [cpu_cx8], edi
        mov edi, edx
        and edi, 0x200
        shr edi, 0x9
        mov dword ptr [cpu_apic], edi
        mov edi, edx
        and edi, 0x1000
        shr edi, 0xc
        mov dword ptr [cpu_mtrr], edi
        mov edi, edx
        and edi, 0x2000
        shr edi, 0xd
        mov dword ptr [cpu_pge], edi
        mov edi, edx
        and edi, 0x4000
        shr edi, 0xe
        mov dword ptr [cpu_mca], edi
        mov edi, edx
        and edi, 0x8000
        shr edi, 0xf
        mov dword ptr [cpu_cmov], edi
        mov edi, edx
        and edi, 0x800000
        shr edi, 0x17
        mov dword ptr [cpu_mmx], edi
        mov eax, dword ptr [cpu_vendor]
        cmp eax, 0x1
        je L584359
        cmp eax, 0x2
        je L58437d
        cmp eax, 0x3
        je L5843be
        jmp done
    L584359:
        mov edi, edx
        and edi, 0x2000000
        shr edi, 0x19
        mov dword ptr [cpu_sse], edi
        mov edi, edx
        and edi, 0x4000000
        shr edi, 0x1a
        mov dword ptr [cpu_sse2], edi
        jmp done
    L58437d:
        mov edi, edx
        and edi, 0x2000000
        shr edi, 0x19
        mov dword ptr [cpu_sse], edi
        mov eax, 0x80000000
        cpuid
        mov dword ptr [cpu_ext_max], eax
        test eax, eax
        je done
        mov eax, 0x80000001
        cpuid
        mov dword ptr [cpu_ext_features], edx
        mov edi, edx
        and edi, 0x80000000
        shr edi, 0x1f
        mov dword ptr [cpu_amd_3dnow], edi
        jmp done
    L5843be:
        mov eax, 0x80000000
        cpuid
        mov dword ptr [cpu_ext_max], eax
        cmp eax, 0x80000000
        jl done
        mov eax, 0x80000001
        cmp eax, dword ptr [cpu_ext_max]
        ja done
        cpuid
        mov dword ptr [cpu_ext_features], edx
        jmp done
    done:
    }
#endif
    if (cpu_vendor == 2 && cpu_sse != 0) {
#if defined(_MSC_VER) && !defined(__clang__)
        __try {
            __asm orps xmm0, xmm0
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            cpu_sse = 0;
        }
#else
        /* Not in the clang builds. SEH is Windows-only, and clang-cl dropped the __try around a
         * body it thought couldn't fault (docs/clang.md), so its exe ran the orps unguarded. Every
         * system these builds run on saves the SSE state (Windows since 98, Linux since 2.4), and
         * their own float code is SSE2 throughout: the instruction can't fault, so cpu_sse stays. */
#endif
    }
    cpu_detected = 1;
}
