/* bh_plugin.h: the BIONICLE Heroes plugin ABI, version 0.1 (docs/plugins.md, section 3).
 *
 * The one file a plugin needs. C99 or C++, for modern compilers only: plugins (any C or C++ compiler;
 * Rust through bh-sys, generated from this file by tools/bindgen-sdk.sh) and the port builds' plugin host
 * (clang-cl, clang). The MSVC 7.1 matching build never includes it: that compiler has no <stdint.h>, and
 * the game's hook points are compiled out of that build. It includes no game header.
 *
 * Rules for everything below (plugins.md 3.3), so that clang-cl (the game), mingw-w64 or rustc's -gnu
 * targets (plugins) and Linux i686 agree on every layout:
 * - only int32_t, uint32_t, uint8_t, float, data pointers and BH_CALL function pointers, and structs
 *   of those; no bool, enum, double, 64-bit integer, long double or wchar_t;
 * - no struct is returned by value (results go through out-pointers); bh_str is passed by value, which
 *   both i686 ABIs do on the stack;
 * - every table and payload starts with uint32_t size and only grows at the end within a major version.
 *   Check size before calling a field added in a later minor version (BH_HAS);
 * - whoever allocates frees: nothing here returns memory for the caller to free.
 * sdk/tests/abi_layout.c asserts every struct's size and field offsets on each i686 target.
 *
 * Threads: a bh_ctx is valid only during the callback it was passed to, on the main thread. Everything
 * that takes a bh_ctx is main-thread only. bh_core's functions may be called from any thread. */
#ifndef BH_PLUGIN_H
#define BH_PLUGIN_H

#include <stddef.h>
#include <stdint.h>

/* ABI version. The host loads a plugin whose major equals its own and whose minor is not newer. Before
 * 1.0 any minor may break, and plugins are rebuilt with the game. */
#define BH_ABI_MAJOR 0u
#define BH_ABI_MINOR 1u

#if defined(_WIN32)
#define BH_CALL __cdecl
#define BH_EXPORT __declspec(dllexport)
#else
#define BH_CALL
#define BH_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque. bh_host: one per plugin, valid from init until shutdown returns. bh_ctx: one per callback,
 * valid until that callback returns, main thread only. */
typedef struct bh_host bh_host;
typedef struct bh_ctx bh_ctx;

/* A string: UTF-8, not NUL-terminated. A bh_str the host returns is borrowed: valid until the callback
 * returns (or, for bh_core.plugin_dir, until shutdown). The host never keeps a plugin's pointer. */
typedef struct bh_str {
    const char *ptr;
    uint32_t len;
} bh_str;

/* The game's NUVEC layout. */
typedef struct bh_vec3 {
    float x;
    float y;
    float z;
} bh_vec3;

/* Status codes: every API function returns one (or documents a value with a "none" case), and every
 * callback returns BH_OK or an error. A callback that returns an error disables its plugin. */
#define BH_OK 0
#define BH_ERR_PANIC (-1)       /* the plugin's code failed (the Rust SDK's panic guard returns this) */
#define BH_ERR_STALE (-2)       /* the handle names an object that is gone; it never names another */
#define BH_ERR_BAD_ARG (-3)     /* an argument is invalid */
#define BH_ERR_UNSUPPORTED (-4) /* this host lacks the ABI version, event, table or function */
#define BH_ERR_CONTEXT (-5)     /* not valid here: ctx outside its callback, or the wrong callback */

/* Log levels for bh_core.log. */
#define BH_LOG_ERROR 1u
#define BH_LOG_WARN 2u
#define BH_LOG_INFO 3u
#define BH_LOG_DEBUG 4u

/* Events (ABI 0.1). Payload: none (NULL) for all three. */
#define BH_EV_GAME_READY 1u /* once, after the GUI data and the title screen load (StartGame) */
#define BH_EV_FRAME 2u      /* each frame, after the game's logic (MainProcessFrame); the safe point,
                             * where the host applies deferred writes, follows it */
#define BH_EV_RENDER_2D 3u  /* each frame, in the 2D scene after the GUI (MainRender2d); bh.render2d
                             * works only here */

/* An event subscriber. payload: the event's payload struct, or NULL; user: what subscribe was given.
 * Return BH_OK, or an error to have the plugin disabled. */
typedef int32_t(BH_CALL *bh_event_fn)(bh_ctx *ctx, const void *payload, void *user);

/* The core table, passed to init. */
typedef struct bh_core {
    uint32_t size; /* bytes the host filled in */
    uint32_t abi_major;
    uint32_t abi_minor;
    /* Writes a line to plugins.log, prefixed with the plugin's id. Any thread. */
    void(BH_CALL *log)(bh_host *host, uint32_t level, bh_str message);
    /* Calls fn for each event of that kind until the plugin is disabled or shut down. order: lower runs
     * first; ties go by load order. Only during init. BH_ERR_UNSUPPORTED for an event this host lacks. */
    int32_t(BH_CALL *subscribe)(bh_host *host, uint32_t event, int32_t order, bh_event_fn fn, void *user);
    /* The plugin's folder (plugins/<id>/), UTF-8, valid until shutdown. */
    int32_t(BH_CALL *plugin_dir)(bh_host *host, bh_str *out);
    /* A subsystem table by name (BH_IFACE_*) and version, or NULL if this host has no such table. The
     * table lives until shutdown. */
    const void *(BH_CALL *get_interface)(bh_host *host, const char *name, uint32_t version);
} bh_core;

/* Nonzero if the table at ptr (of type type, possibly from an older host) has a non-NULL field. */
#define BH_HAS(ptr, type, field) \
    ((ptr) != NULL && (ptr)->size >= offsetof(type, field) + sizeof((ptr)->field) && (ptr)->field != NULL)

/* "bh.game" version 0 */
#define BH_IFACE_GAME "bh.game"
typedef struct bh_game_v0 {
    uint32_t size;
    uint32_t(BH_CALL *frame_count)(bh_ctx *ctx); /* frames since start-up */
    float(BH_CALL *frame_time)(bh_ctx *ctx);     /* FRAMETIME, seconds */
    int32_t(BH_CALL *paused)(bh_ctx *ctx);       /* nonzero if Game.Paused() */
    /* The current level's name (CURLEV->Name), UTF-8, into buf: writes min(length, cap) bytes, no NUL.
     * Returns the full length, or 0 if no level is loaded. */
    uint32_t(BH_CALL *level_name)(bh_ctx *ctx, char *buf, uint32_t cap);
} bh_game_v0;

/* "bh.render2d" version 0: only inside BH_EV_RENDER_2D (otherwise BH_ERR_CONTEXT). Coordinates are a
 * 640x480 virtual screen, origin top left; the host scales them to the engine's 2D units. */
#define BH_IFACE_RENDER2D "bh.render2d"
typedef struct bh_render2d_v0 {
    uint32_t size;
    /* NuQFntPrintEx with system_qfont after NuQFntSetColour; rgba is 0xRRGGBBAA. Characters the font
     * lacks draw as '?'. */
    int32_t(BH_CALL *text)(bh_ctx *ctx, int32_t x, int32_t y, uint32_t rgba, bh_str text);
    int32_t(BH_CALL *rect)(bh_ctx *ctx, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba);
} bh_render2d_v0;

/* "bh.creature" version 0: a preview of v1 (plugins.md 2.4, 3.5). The game host returns NULL for it
 * until creature handles land there; the SDK's mock host has it.
 * A handle is a slot in bits 0-11 and a generation in bits 12-31, 0 meaning none. The host bumps a
 * slot's generation when its creature goes, so a kept handle goes stale (BH_ERR_STALE) and never names
 * the slot's next creature. */
#define BH_IFACE_CREATURE "bh.creature"
typedef uint32_t bh_creature;
#define BH_HANDLE_SLOT_BITS 12u
typedef struct bh_creature_v0 {
    uint32_t size;
    bh_creature(BH_CALL *player)(bh_ctx *ctx); /* 0 if none */
    /* Iterates the live creatures: the next after prev (0 starts), 0 at the end. */
    bh_creature(BH_CALL *next)(bh_ctx *ctx, bh_creature prev);
    int32_t(BH_CALL *position)(bh_ctx *ctx, bh_creature c, bh_vec3 *out);
    int32_t(BH_CALL *health)(bh_ctx *ctx, bh_creature c, int32_t *out);
    /* Deferred: checked now, applied at the safe point after BH_EV_FRAME, so reads return the old
     * value until then. */
    int32_t(BH_CALL *set_health)(bh_ctx *ctx, bh_creature c, int32_t health);
} bh_creature_v0;

/* What a plugin describes itself with. */
typedef struct bh_plugin_desc {
    uint32_t size;      /* sizeof(bh_plugin_desc) as the plugin was built */
    uint32_t abi_major; /* BH_ABI_MAJOR and BH_ABI_MINOR as the plugin was built */
    uint32_t abi_minor;
    const char *id;      /* NUL-terminated, [a-z0-9_-]; must equal the manifest's id */
    const char *version; /* NUL-terminated SemVer, informational */
    /* BH_OK, or an error: then the plugin is not loaded, its subscriptions are dropped and shutdown is
     * not called. */
    int32_t(BH_CALL *init)(bh_host *host, const bh_core *core);
    void(BH_CALL *shutdown)(bh_host *host); /* at exit; the library is never unloaded */
} bh_plugin_desc;

/* The one symbol a plugin exports: returns a descriptor that lives as long as the library. */
typedef const bh_plugin_desc *(BH_CALL *bh_plugin_entry_fn)(void);
#define BH_PLUGIN_ENTRY_NAME "bh_plugin_entry"
BH_EXPORT const bh_plugin_desc *BH_CALL bh_plugin_entry(void);

#ifdef __cplusplus
}
#endif
#endif
