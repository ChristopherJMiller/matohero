/* Logging of the stubbed calls (shim.h). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <execinfo.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../diag/bh_diag.h"
#include "shim.h"

#define BH_MAX_FUNCTIONS 256

static struct {
    const char *name;
    unsigned long count;
} counts[BH_MAX_FUNCTIONS];
static int count_used;
static int limit = -1;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static void print_counts(void) {
    int i;

    pthread_mutex_lock(&lock);
    fprintf(stderr, "bh-stub: calls by function at exit:");
    for (i = 0; i < count_used; i++) {
        fprintf(stderr, "%s %s %lu", i % 6 == 0 ? "\nbh-stub:  " : ",", counts[i].name, counts[i].count);
    }
    fprintf(stderr, "\n");
    pthread_mutex_unlock(&lock);
}

/* The game ends a fatal error with raise(SIGABRT) (PCGraphicsFatalDiagnostic), which skips atexit:
 * the counts first, then the default action. The game raises it from its own thread, so stdio here
 * is no worse than in the game's call before it. */
static void abort_counts(int sig) {
    print_counts();
    signal(sig, SIG_DFL);
    raise(sig);
}

/* The exe's load address and extent. The build is position-independent (cmake/linux.cmake), so the
 * exe loads at a different address each run: the crash report gives code addresses in the exe
 * relative to its load address, which is what llvm-symbolizer --obj=build-linux/bionicle wants (the
 * file's own addresses; with exe_base 0 the same numbers a non-PIE build prints), and the others as
 * library+offset. dl_iterate_phdr's first object is the program. */
static uintptr_t exe_base, exe_lo, exe_hi;

static int find_exe(struct dl_phdr_info *info, size_t size, void *data) {
    int i;

    (void)size;
    (void)data;
    exe_base = info->dlpi_addr;
    exe_lo = UINTPTR_MAX;
    exe_hi = 0;
    for (i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type == PT_LOAD) {
            uintptr_t lo = info->dlpi_addr + info->dlpi_phdr[i].p_vaddr, hi = lo + info->dlpi_phdr[i].p_memsz;
            if (lo < exe_lo) exe_lo = lo;
            if (hi > exe_hi) exe_hi = hi;
        }
    }
    return 1;
}

static int format_code_address(char *out, size_t size, const char *prefix, uintptr_t a) {
    Dl_info di;

    if (a >= exe_lo && a < exe_hi) {
        return snprintf(out, size, "%s%#lx", prefix, (unsigned long)(a - exe_base));
    }
    if (dladdr((void *)a, &di) && di.dli_fname != NULL && di.dli_fname[0] != '\0') {
        const char *name = strrchr(di.dli_fname, '/');
        return snprintf(out, size, "%s%s+%#lx", prefix, name != NULL ? name + 1 : di.dli_fname,
                        (unsigned long)(a - (uintptr_t)di.dli_fbase));
    }
    return snprintf(out, size, "%s?%#lx", prefix, (unsigned long)a);
}

/* A crash: the signal, the faulting address, the instruction pointer and the return addresses on
 * stderr (llvm-symbolizer --obj=build-linux/bionicle turns the exe's into lines: tools/playgame's
 * crash.txt), then the default action (a core dump). On its own stack, so an overflow reports too. */
/* The program counter's and the stack pointer's slots in the signal's context (x86_64: the 64-bit attempt). */
#ifdef __x86_64__
#define BH_REG_PC REG_RIP
#define BH_REG_SP REG_RSP
#else
#define BH_REG_PC REG_EIP
#define BH_REG_SP REG_ESP
#endif

static void crash_report(int sig, siginfo_t *info, void *context) {
    ucontext_t *uc = context;
    void *frames[48];
    int n = backtrace(frames, 48), i;
    char line[224], eip[96];
    int len;

    format_code_address(eip, sizeof(eip), "", (uintptr_t)uc->uc_mcontext.gregs[BH_REG_PC]);
    len = snprintf(line, sizeof(line),
                   "bh-port: signal %d at address %p, eip %s esp %#lx\nbh-port: the exe at %#lx (its code addresses "
                   "relative to it)\nbh-port: backtrace:",
                   sig, info->si_addr, eip, (unsigned long)uc->uc_mcontext.gregs[BH_REG_SP], (unsigned long)exe_base);
    write(2, line, len < (int)sizeof(line) ? (size_t)len : sizeof(line) - 1);
    for (i = 0; i < n; i++) {
        len = format_code_address(line, sizeof(line), " ", (uintptr_t)frames[i]);
        write(2, line, len < (int)sizeof(line) ? (size_t)len : sizeof(line) - 1);
    }
    write(2, "\n", 1);
    signal(sig, SIG_DFL);
    raise(sig);
}

static void install_crash_report(void) {
    static char stack[64 * 1024];
    stack_t ss;
    struct sigaction sa;
    int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE}, i;

    dl_iterate_phdr(find_exe, NULL);
    ss.ss_sp = stack;
    ss.ss_size = sizeof(stack);
    ss.ss_flags = 0;
    sigaltstack(&ss, NULL);
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = crash_report;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    for (i = 0; i < 4; i++) {
        sigaction(sigs[i], &sa, NULL);
    }
}

void bh_stub_log_init(void) {
    pthread_mutex_lock(&lock);
    if (limit < 0) {
        const char *env = getenv("BH_STUB_LOG_LIMIT");
        limit = env != NULL ? atoi(env) : 16;
        atexit(print_counts);
        signal(SIGABRT, abort_counts);
        install_crash_report();
    }
    pthread_mutex_unlock(&lock);
}

void bh_stub_log(const char *function, const char *format, ...) {
    unsigned long n = 0;
    va_list args;
    int i;

    if (limit < 0) {
        bh_stub_log_init();
    }
    pthread_mutex_lock(&lock);
    for (i = 0; i < count_used && counts[i].name != function; i++) {
    }
    if (i == count_used && count_used < BH_MAX_FUNCTIONS) {
        counts[count_used++].name = function;
    }
    if (i < BH_MAX_FUNCTIONS) {
        n = ++counts[i].count;
    }
    if (n <= (unsigned long)limit) {
        fprintf(stderr, "bh-stub: %s", function);
        va_start(args, format);
        vfprintf(stderr, format, args);
        va_end(args);
        fprintf(stderr, n == (unsigned long)limit ? " (no more calls of it logged)\n" : "\n");
    }
    pthread_mutex_unlock(&lock);
}

/* "bh-port: " lines on stderr, and appended to BH_LOG_FILE too when it is set (port/diag/bh_diag.h: the level-change
 * lines among them, so the file has the same lines from both port builds). The file's three writes are one under its
 * stdio lock, so the other writers' lines (bh_diag_printf, any thread) don't land inside one. */
void bh_port_log(const char *format, ...) {
    va_list args;
    FILE *f = bh_diag_file();

    pthread_mutex_lock(&lock);
    fprintf(stderr, "bh-port: ");
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fprintf(stderr, "\n");
    if (f != NULL) {
        flockfile(f);
        fprintf(f, "bh-port: ");
        va_start(args, format);
        vfprintf(f, format, args);
        va_end(args);
        fprintf(f, "\n");
        fflush(f);
        funlockfile(f);
    }
    pthread_mutex_unlock(&lock);
}
