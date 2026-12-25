/* bh_levlog.h: the port's level-change lines in its log (docs/linux.md 1.24; lvlog1, 2026-12-25). Seams in the
 * game (`#if BH_LEVLOG`: player.cpp, lev.cpp, frontend.cpp) write a line when a vortex jump starts, when
 * ChangeLevel accepts or refuses a level change (and which of its checks refused it), when a jump ends (the level
 * change freeing the player, or FPSPlayer::Initialise), when a shot at a level's portal does nothing (the Toa not
 * in its select spline facing its door) and when LoadLevel loads a level: a few lines per level change, none per
 * frame. They only read the game's state.
 *
 * Both port builds (__clang__) have them: the Linux build's go through bh_port_log (port/shim/log.c: "bh-port: "
 * on stderr, which playgame's game.log gets), the clang-cl exe's through bh_diag_printf (bh_diag.h) to its stderr
 * with the same prefix and to BH_LOG_FILE (a playgame Wine session doesn't capture the exe's stderr: the game runs
 * under `explorer /desktop`, without std handles; it sets BH_LOG_FILE to the session folder's port.log instead).
 * The Linux build's bh_port_log appends them to BH_LOG_FILE too.
 *
 * The matching build (cl) doesn't include this header (each include is under `#ifdef __clang__`: including it,
 * empty as it is for cl, changed cl's registers in a function of frontend.cpp), so BH_LEVLOG is undefined there,
 * the preprocessor removes every seam and cl's code doesn't change. -DBH_LEVLOG=0 turns them off in a port build. */
#ifndef BH_LEVLOG_H
#define BH_LEVLOG_H

#if defined(__clang__) && !defined(BH_LEVLOG)
#define BH_LEVLOG 1
#endif

#if BH_LEVLOG
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

#include "bh_diag.h"

#ifndef _WIN32
#ifdef __cplusplus
extern "C"
#endif
void bh_port_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
#endif

/* vsnprintf for both CRTs: MSVC 7.1's has only _vsnprintf, which leaves a full buffer unterminated. */
static inline void bh_levlog_vformat(char *out, size_t size, const char *format, va_list args) {
#ifdef _WIN32
    _vsnprintf(out, size - 1, format, args);
    out[size - 1] = 0;
#else
    vsnprintf(out, size, format, args);
#endif
}

static inline void bh_levlog_format(char *out, size_t size, const char *format, ...) __attribute__((format(printf, 3, 4)));
static inline void bh_levlog_format(char *out, size_t size, const char *format, ...) {
    va_list args;

    va_start(args, format);
    bh_levlog_vformat(out, size, format, args);
    va_end(args);
}

/* One line: "bh-port: level: " and the text (at most 319 characters of it). */
static inline void bh_levlog(const char *format, ...) __attribute__((format(printf, 1, 2)));
static inline void bh_levlog(const char *format, ...) {
    char line[320];
    va_list args;

    va_start(args, format);
    bh_levlog_vformat(line, sizeof line, format, args);
    va_end(args);
#ifdef _WIN32
    bh_diag_printf("bh-port: level: %s\n", line);
#else
    bh_port_log("level: %s", line);
#endif
}

/* lev.cpp: a level slot's name ("?" outside the table or for a slot without a level). */
const char *bh_levlog_name(int slot);
#endif

#endif
