/* bh_diag.h: the port's diagnostic lines, on stderr and in BH_LOG_FILE (docs/running.md, "The port's log file";
 * winlog1, 2026-12-25). The port's own lines (the level-change lines, bh_levlog.h; the replay harness's `replay:`
 * lines; the test aids' `bh-test-cheats:` lines; the plugin host's `plugins:` lines) go to stderr as before and,
 * with BH_LOG_FILE=PATH in the environment, are appended to PATH too, flushed at each call, so a crash keeps them.
 * Written for the clang-cl exe: a playgame Wine session starts it through `explorer /desktop`, which gives it no
 * standard handles, so its stderr reaches nothing (playgame's Wine sessions set BH_LOG_FILE to the session folder's
 * port.log). The Linux build honours it too (its bh_port_log lines as well: port/shim/log.c); its stderr is as
 * before.
 *
 * Port code only (diag.c, compiled by both port builds; tools/build.py never compiles port/): the matching build
 * never includes this header. */
#ifndef BH_DIAG_H
#define BH_DIAG_H

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* As fprintf(stderr, FORMAT, ...), then flushed; and the same text appended to BH_LOG_FILE when it is set. A call
 * is one write to each (a whole line, or a part of one as fprintf's). */
void bh_diag_printf(const char *format, ...) __attribute__((format(printf, 1, 2)));

/* BH_LOG_FILE, open for appending (opened at the first call: the first diagnostic line), or NULL when it is unset
 * or can't be opened. For a writer that writes stderr itself (the Linux build's bh_port_log): it writes the file
 * too and flushes it. */
FILE *bh_diag_file(void);

#ifdef __cplusplus
}
#endif

#endif
