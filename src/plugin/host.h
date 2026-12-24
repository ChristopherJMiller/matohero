/* host.h: the plugin host's two halves (docs/plugins.md 3, 4.5).
 *
 * loader.c and manifest.c are the host proper: manifests, load order, the libraries, the core table,
 * dispatch, the guards and plugins.log. They include no game header, so on Linux they are compiled
 * like the port layer (without -malign-double -mms-bitfields; they call glibc). game.cpp is the half
 * that touches the game (bh.game and bh.render2d), compiled with the game's flags and include path.
 * Only C types without layout questions cross between them: ints, floats, char pointers, opaque game
 * pointers (void *), and bh_pad, whose fields are 32- and 8-bit integers only (the same layout with
 * the game's -malign-double -mms-bitfields as without). */
#ifndef BH_PLUGIN_HOST_H
#define BH_PLUGIN_HOST_H

/* By path: game.cpp is compiled with the game's include path, which lacks sdk/include. */
#include "../../sdk/include/bh_plugin.h"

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

/* bh.creature: creatures as opaque Creature pointers. */
#define BHG_CREATURE_SLOTS 48 /* CreatureList::memblk's 48 blocks; 0x2f is the player's m_id */
#define BHG_PLAYER_SLOT 47
int bhg_creature_slot(void *cr);                      /* m_id, or -1 */
void *bhg_player(void);                               /* the player's Creature, or NULL */
void bhg_creature_position(void *cr, float *xyz);
int bhg_creature_health(void *cr);
int bhg_creature_max_health(void *cr);
void bhg_creature_set_health(void *cr, int health);   /* clamped to 1..MaxHealth */
const char *bhg_creature_name(void *cr);              /* the creature data's name, or NULL */
void *bhg_target_owner(void *target);                 /* a TargetInfo's DamageFnDataParent */

/* bh.level (ABI 0.3): the level's named things. A shootable is its index in LevelManager's table. */
void *bhg_find_named_creature(const char *name);     /* a Creature, or NULL */
int bhg_shootable_count(void);
int bhg_shootable_index(void *shootable);             /* -1 if it isn't one */
int bhg_find_shootable(const char *name);             /* -1 if none */
const char *bhg_shootable_name(int i);
void bhg_shootable_position(int i, float *xyz);
void bhg_shootable_state(int i, int *hits, int *active, int *triggered, int *room);
int bhg_puzzle_state(const char *name, int *progress, int *segments, int *complete, int *room); /* 0: none */

/* bh.gui (ABI 0.3): each plugin action or query has a trampoline and an object of its own here. */
#define BHG_GUI_MAX 64
#define BHG_GUI_TEXT 256
int bhg_gui_add(int query, int index, char *lname); /* 1 added, 0 the game has the name, -1 no GUI */

/* The input filter: pads is the game's NUPAD *jpad[2]. */
void bhg_pad_get(void *pads, int i, bh_pad *out);
void bhg_pad_set(void *pads, int i, const bh_pad *in);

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
    int n_after, n_before, n_incompatible, n_requires;
    char after[BH_MF_MAXLIST][BH_MF_IDLEN];
    char before[BH_MF_MAXLIST][BH_MF_IDLEN];
    char incompatible[BH_MF_MAXLIST][BH_MF_IDLEN];
    char requires[BH_MF_MAXLIST][BH_MF_IDLEN]; /* ABI 0.2: must be there and load first */
} bh_manifest;

/* Parses plugin.toml's text (a TOML subset: key = "string" | integer | ["string", ...], comments,
 * blank lines). Returns 0 on success; otherwise writes the reason to err. warn(ctx, line) gets
 * each line about a key it ignores. */
int bh_manifest_parse(const char *text, bh_manifest *m, char *err, unsigned int errcap,
                      void (*warn)(void *ctx, const char *line), void *ctx);

/* Sorts n manifests (docs/plugins.md 2.5): after/before/requires are hard edges (an id not present is no
 * edge: the loader refuses a plugin whose requires are missing before it sorts),
 * ties by priority (lower first) and then id in byte order. order[] gets indices; a manifest in a
 * cycle gets refused[i] = 1 and is left out, and cycle (if not NULL) names one cycle. Returns how
 * many were placed. */
int bh_manifest_sort(const bh_manifest *m, int n, int *order, int *refused, char *cycle, unsigned int cyclecap);

/* A plugin's configuration: its config.toml's keys, then the user's file's on top. */
#define BH_CFG_MAX 256
#define BH_CFG_KEYLEN 128
typedef struct bh_config_entry {
    char key[BH_CFG_KEYLEN]; /* dotted: "table.key" */
    unsigned int type;       /* BH_CFG_* */
    char *value;             /* malloc'd, NUL-terminated; len bytes */
    unsigned int len;
} bh_config_entry;
typedef struct bh_config {
    int n;
    bh_config_entry e[BH_CFG_MAX];
} bh_config;

/* Adds a config file's keys to cfg (a key already there is replaced, counted in *overrides). file names
 * it in messages. Returns 0, or -1 with the reason in err (cfg keeps the keys before the error). */
int bh_config_parse(const char *text, const char *file, bh_config *cfg, int *keys, int *overrides, char *err,
                    unsigned int errcap);
const bh_config_entry *bh_config_find(const bh_config *cfg, const char *key, unsigned int keylen);

/* loader.c, for game.cpp */
void bh_host_logf(const char *fmt, ...);
/* A plugin's GUI action or query, called by its trampoline. caller: the window's name or NULL; kind:
 * BH_GUIP_*; text: the parameter's text or a window's or icon's name. The query returns nonzero if
 * answered, with the answer in *ival, *fval or text[0..*len). */
void bh_gui_call_action(int index, const char *caller, int kind, int ival, const char *text);
int bh_gui_call_query(int index, const char *caller, int type, int param, int *ival, float *fval, char *text,
                      unsigned int cap, unsigned int *len);

#ifdef __cplusplus
}
#endif
#endif
