/* diag.c: the port's diagnostic lines on stderr and in BH_LOG_FILE (bh_diag.h; docs/running.md, "The port's log
 * file"). Both port builds compile it (the clang-cl exe against MSVC 7.1's CRT, the Linux build against glibc); it
 * uses only the C library. */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "bh_diag.h"

#ifdef _WIN32
#define BH_DIAG_BUILD "the clang-cl exe"
#else
#define BH_DIAG_BUILD "the Linux build"
#endif

static FILE *log_file;
static int log_state; /* 0: not opened yet; 1: being opened; 2: opened, or nothing to open (log_file NULL) */

FILE *bh_diag_file(void) {
    int expected = 0;
    const char *path;

    if (__atomic_load_n(&log_state, __ATOMIC_ACQUIRE) == 2) {
        return log_file;
    }
    /* The first call opens it; a line another thread writes meanwhile goes to stderr only (no waiting: the first
     * line comes from the main thread at start in both builds, before the game's other threads). */
    if (!__atomic_compare_exchange_n(&log_state, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        return NULL;
    }
    path = getenv("BH_LOG_FILE");
    if (path != NULL && *path != '\0') {
        log_file = fopen(path, "ab"); /* binary: LF line ends from both builds */
        if (log_file == NULL) {
            fprintf(stderr, "bh-port: BH_LOG_FILE=%s: can't append to it (%s): the port's lines go to stderr only\n",
                    path, strerror(errno));
            fflush(stderr);
        } else {
            time_t now = time(NULL);
            struct tm *t = localtime(&now);
            char when[32];

            if (t == NULL || strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", t) == 0) {
                strcpy(when, "?");
            }
            /* The file only (appended to: where a run's lines begin). */
            fprintf(log_file, "bh-log: %s at %s: its lines from here\n", BH_DIAG_BUILD, when);
            fflush(log_file);
        }
    }
    __atomic_store_n(&log_state, 2, __ATOMIC_RELEASE);
    return log_file;
}

void bh_diag_printf(const char *format, ...) {
    va_list args;
    FILE *f = bh_diag_file();

    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fflush(stderr);
    if (f != NULL) {
        va_start(args, format);
        vfprintf(f, format, args);
        va_end(args);
        fflush(f);
    }
}
