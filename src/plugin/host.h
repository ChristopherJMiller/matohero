/* host.h: the plugin host's two halves (docs/plugins.md 3, 4.5).
 *
 * loader.c and manifest.c are the host proper: manifests, load order, the libraries, the core table,
 * dispatch, the guards and plugins.log. They include no game header, so on Linux they are compiled
 * like the port layer (without -malign-double -mms-bitfields; they call glibc). game.cpp is the half
 * that touches the game (bh.game and bh.render2d), compiled with the game's flags and include path.
 * Only C types without layout questions cross between them: ints, floats, char pointers. */
#ifndef BH_PLUGIN_HOST_H
#define BH_PLUGIN_HOST_H

/* MSVC 7.1's CRT (the clang-cl build links it) has only _snprintf and _vsnprintf, which don't
 * terminate a truncated string and return -1 for it: C99's behaviour on top, for the C files. */
#if !defined(__cplusplus) && defined(_MSC_VER) && _MSC_VER < 1900
#include <stdarg.h>
#include <stdio.h>
static int bh_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap) {
    int n = _vsnprintf(buf, cap, fmt, ap);
    if (cap > 0) buf[cap - 1] = '\0';
    return n < 0 ? (int)cap : n;
}
static int bh_snprintf(char *buf, size_t cap, const char *fmt, ...) {
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = bh_vsnprintf(buf, cap, fmt, ap);
    va_end(ap);
    return n;
}
#define vsnprintf bh_vsnprintf
#define snprintf bh_snprintf
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* game.cpp: what the tables read and draw. Main thread only. */
float bhg_frame_time(void);                           /* FRAMETIME */
int bhg_paused(void);                                 /* Game.Paused() */
unsigned int bhg_level_name(char *buf, unsigned int cap); /* CURLEV->Name; full length, 0 if none */
void bhg_render_begin(void);                          /* before a render_2d dispatch: font state saved */
void bhg_render_end(void);                            /* after it: font state restored */
void bhg_text(int x, int y, unsigned int rgba, const char *text); /* 640x480; text: ASCII, NUL-ended */
void bhg_rect(int x, int y, int w, int h, unsigned int rgba);
void bhg_game_ready(void);                            /* once, when some plugin is loaded */

/* manifest.c */
#define BH_MF_IDLEN 64
#define BH_MF_MAXLIST 16
typedef struct bh_manifest {
    char id[BH_MF_IDLEN];
    char name[128];
    char version[64];
    char library[128]; /* empty: a data-only plugin */
    int has_library;
    unsigned int abi_major, abi_minor;
    int priority;
    int n_after, n_before, n_incompatible;
    char after[BH_MF_MAXLIST][BH_MF_IDLEN];
    char before[BH_MF_MAXLIST][BH_MF_IDLEN];
    char incompatible[BH_MF_MAXLIST][BH_MF_IDLEN];
} bh_manifest;

/* Parses plugin.toml's text (a TOML subset: key = "string" | integer | ["string", ...], comments,
 * blank lines). Returns 0 on success; otherwise writes the reason to err. warn(ctx, line) gets
 * each line about a key it ignores. */
int bh_manifest_parse(const char *text, bh_manifest *m, char *err, unsigned int errcap,
                      void (*warn)(void *ctx, const char *line), void *ctx);

/* Sorts n manifests (docs/plugins.md 2.5): after/before are hard edges (an id not present is no edge),
 * ties by priority (lower first) and then id in byte order. order[] gets indices; a manifest in a
 * cycle gets refused[i] = 1 and is left out, and cycle (if not NULL) names one cycle. Returns how
 * many were placed. */
int bh_manifest_sort(const bh_manifest *m, int n, int *order, int *refused, char *cycle, unsigned int cyclecap);

/* loader.c, for game.cpp */
void bh_host_logf(const char *fmt, ...);

#ifdef __cplusplus
}
#endif
#endif
