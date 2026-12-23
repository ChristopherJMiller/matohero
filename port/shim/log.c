/* Logging of the stubbed calls (shim.h). */
#define _GNU_SOURCE
#include <execinfo.h>
#include <pthread.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/* A crash: the signal, the faulting address, the instruction pointer and the return addresses on
 * stderr (llvm-symbolizer --obj=build-linux/bionicle turns them into lines), then the default
 * action (a core dump). On its own stack, so an overflow reports too. */
static void crash_report(int sig, siginfo_t *info, void *context) {
    ucontext_t *uc = context;
    void *frames[48];
    int n = backtrace(frames, 48), i;
    char line[160];
    int len;

    len = snprintf(line, sizeof(line), "bh-port: signal %d at address %p, eip %#lx esp %#lx\nbh-port: backtrace:", sig,
                   info->si_addr, (unsigned long)uc->uc_mcontext.gregs[REG_EIP],
                   (unsigned long)uc->uc_mcontext.gregs[REG_ESP]);
    write(2, line, (size_t)len);
    for (i = 0; i < n; i++) {
        len = snprintf(line, sizeof(line), " %p", frames[i]);
        write(2, line, (size_t)len);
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

void bh_port_log(const char *format, ...) {
    va_list args;

    pthread_mutex_lock(&lock);
    fprintf(stderr, "bh-port: ");
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fprintf(stderr, "\n");
    pthread_mutex_unlock(&lock);
}
