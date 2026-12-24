/* loader.c: a tiny plugin host for Windows, so sdk/check.sh can run a plugin DLL under Wine without the
 * game. It loads the DLL as the game's loader will (LoadLibraryExA with LOAD_WITH_ALTERED_SEARCH_PATH,
 * then bh_plugin_entry), checks the descriptor, drives game_ready and <frames> frames, disables the plugin
 * if a callback fails, checks that no call changed the x87 control word or MXCSR (plugins.md 3.9), and
 * prints the plugin's log lines and draws. ABI 0.2: one level starts after game_ready, with one creature,
 * the player (100 health); from frame 2 the player takes a hit of 10 every other frame, through the
 * damage filter (the result is printed) and damage_applied; the level ends after the last frame.
 * config_get has no keys.
 *
 * usage: loader.exe <plugin.dll> <id> <frames> */
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <xmmintrin.h>

#include "bh_plugin.h"

struct bh_host {
    const char *id;
};
struct bh_ctx {
    uint32_t event;
    int live;
};

#define MAX_SUBS 16
static struct {
    uint32_t event;
    int32_t order;
    bh_event_fn fn;
    void *user;
} subs[MAX_SUBS];
static int nsubs, initializing, disabled, fpu_changes;
static uint32_t frame_count;
static struct bh_host the_host;

static void BH_CALL h_log(bh_host *host, uint32_t level, bh_str m) {
    printf("[%s] %u: %.*s\n", host->id, (unsigned)level, (int)m.len, m.ptr);
}

static int32_t BH_CALL h_subscribe(bh_host *host, uint32_t event, int32_t order, bh_event_fn fn, void *user) {
    int i;
    (void)host;
    if (!initializing) return BH_ERR_CONTEXT;
    if ((event < BH_EV_GAME_READY || event > BH_EV_DAMAGE_APPLIED) && event != BH_FL_DAMAGE && event != BH_FL_INPUT)
        return BH_ERR_UNSUPPORTED;
    if (fn == NULL || nsubs == MAX_SUBS) return BH_ERR_BAD_ARG;
    /* Keep subs sorted by order; equal orders keep subscription order. */
    for (i = nsubs; i > 0 && subs[i - 1].order > order; i--) subs[i] = subs[i - 1];
    subs[i].event = event;
    subs[i].order = order;
    subs[i].fn = fn;
    subs[i].user = user;
    nsubs++;
    return BH_OK;
}

static char dir[300];

static int32_t BH_CALL h_plugin_dir(bh_host *host, bh_str *out) {
    snprintf(dir, sizeof dir, "plugins/%s/", host->id);
    out->ptr = dir;
    out->len = (uint32_t)strlen(dir);
    return BH_OK;
}

static uint32_t BH_CALL g_frame_count(bh_ctx *ctx) {
    (void)ctx;
    return frame_count;
}

static float BH_CALL g_frame_time(bh_ctx *ctx) {
    (void)ctx;
    return 1.0f / 60.0f;
}

static int32_t BH_CALL g_paused(bh_ctx *ctx) {
    (void)ctx;
    return 0;
}

static uint32_t BH_CALL g_level_name(bh_ctx *ctx, char *buf, uint32_t cap) {
    static const char name[] = "FrontEnd";
    uint32_t n = (uint32_t)sizeof name - 1;
    (void)ctx;
    memcpy(buf, name, n < cap ? n : cap);
    return n;
}

static int32_t BH_CALL r_text(bh_ctx *ctx, int32_t x, int32_t y, uint32_t rgba, bh_str text) {
    if (!ctx->live || ctx->event != BH_EV_RENDER_2D) return BH_ERR_CONTEXT;
    printf("text %u (%d,%d) %08x: %.*s\n", (unsigned)frame_count, (int)x, (int)y, (unsigned)rgba, (int)text.len,
           text.ptr);
    return BH_OK;
}

static int32_t BH_CALL r_rect(bh_ctx *ctx, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba) {
    if (!ctx->live || ctx->event != BH_EV_RENDER_2D) return BH_ERR_CONTEXT;
    printf("rect %u (%d,%d %dx%d) %08x\n", (unsigned)frame_count, (int)x, (int)y, (int)w, (int)h, (unsigned)rgba);
    return BH_OK;
}

/* The one creature: the player, slot 47, generation 1 (the game host's numbering). */
#define PLAYER ((bh_creature)(47u | 1u << 12))
static int32_t player_health = 100;

static bh_creature BH_CALL c_player(bh_ctx *ctx) {
    (void)ctx;
    return PLAYER;
}

static bh_creature BH_CALL c_next(bh_ctx *ctx, bh_creature prev) {
    (void)ctx;
    return prev == 0 ? PLAYER : 0;
}

static int32_t BH_CALL c_position(bh_ctx *ctx, bh_creature c, bh_vec3 *out) {
    if (!ctx->live) return BH_ERR_CONTEXT;
    if (c != PLAYER) return BH_ERR_STALE;
    out->x = out->y = out->z = 0.0f;
    return BH_OK;
}

static int32_t BH_CALL c_health(bh_ctx *ctx, bh_creature c, int32_t *out) {
    if (!ctx->live) return BH_ERR_CONTEXT;
    if (c != PLAYER) return BH_ERR_STALE;
    *out = player_health;
    return BH_OK;
}

static int32_t BH_CALL c_set_health(bh_ctx *ctx, bh_creature c, int32_t health) {
    if (!ctx->live) return BH_ERR_CONTEXT;
    if (c != PLAYER) return BH_ERR_STALE;
    player_health = health < 1 ? 1 : health > 100 ? 100 : health;
    return BH_OK;
}

static int32_t BH_CALL c_max_health(bh_ctx *ctx, bh_creature c, int32_t *out) {
    if (!ctx->live) return BH_ERR_CONTEXT;
    if (c != PLAYER) return BH_ERR_STALE;
    *out = 100;
    return BH_OK;
}

static uint32_t BH_CALL c_name(bh_ctx *ctx, bh_creature c, char *buf, uint32_t cap) {
    static const char name[] = "player";
    uint32_t n = (uint32_t)sizeof name - 1;
    if (!ctx->live || c != PLAYER) return 0;
    memcpy(buf, name, n < cap ? n : cap);
    return n;
}

static int32_t BH_CALL h_config_get(bh_host *host, bh_str key, uint32_t *type, bh_str *value) {
    (void)host;
    (void)key;
    (void)type;
    (void)value;
    return BH_ERR_NOT_FOUND;
}

static const bh_game_v0 game = {sizeof game, g_frame_count, g_frame_time, g_paused, g_level_name};
static const bh_render2d_v0 render2d = {sizeof render2d, r_text, r_rect};
static const bh_creature_v0 creature = {sizeof creature, c_player, c_next, c_position, c_health,
                                        c_set_health, c_max_health, c_name};

static const void *BH_CALL h_get_interface(bh_host *host, const char *name, uint32_t version) {
    (void)host;
    if (version != 0) return NULL;
    if (strcmp(name, BH_IFACE_GAME) == 0) return &game;
    if (strcmp(name, BH_IFACE_RENDER2D) == 0) return &render2d;
    if (strcmp(name, BH_IFACE_CREATURE) == 0) return &creature;
    return NULL;
}

static const bh_core core = {
    sizeof core, BH_ABI_MAJOR, BH_ABI_MINOR, h_log, h_subscribe, h_plugin_dir, h_get_interface, h_config_get,
};

/* The guard the real host puts around every plugin call: the game's float results depend on them. */
static unsigned int fpu_before, sse_before;

static void fpu_save(void) {
    fpu_before = _control87(0, 0);
    sse_before = _mm_getcsr();
}

static void fpu_check(const char *what) {
    if (_control87(0, 0) != fpu_before || _mm_getcsr() != sse_before) {
        printf("host: %s changed the FPU state\n", what);
        fpu_changes++;
        _control87(fpu_before, 0xffffffffu);
        _mm_setcsr(sse_before);
    }
}

static void fire_with(uint32_t event, const char *name, void *payload) {
    int i;
    for (i = 0; i < nsubs && !disabled; i++) {
        struct bh_ctx ctx;
        int32_t r;
        if (subs[i].event != event) continue;
        ctx.event = event;
        ctx.live = 1;
        fpu_save();
        r = subs[i].fn(&ctx, payload, subs[i].user);
        fpu_check(name);
        ctx.live = 0;
        if (r != BH_OK) {
            printf("host: disabled %s: its %s callback returned %d\n", the_host.id, name, (int)r);
            disabled = 1;
        }
    }
}

static void fire(uint32_t event, const char *name) {
    fire_with(event, name, NULL);
}

/* A hit on the player, as the game host runs it: the filter, then (if it isn't cancelled) the hit, then
 * damage_applied. */
static void hit_player(int32_t amount) {
    bh_damage d = {sizeof d, PLAYER, 0, 0, 0x20040, 0};
    bh_damage_applied a = {sizeof a, PLAYER, 0, 0, 0, 0, 0, 0};
    d.amount = amount;
    fire_with(BH_FL_DAMAGE, "damage filter", &d);
    printf("damage %u: %d -> %d%s\n", (unsigned)frame_count, (int)amount, (int)d.amount, d.cancel ? ", cancelled" : "");
    if (d.cancel || d.amount <= 0) return;
    a.amount = d.amount;
    a.type = d.type;
    a.health_before = player_health;
    player_health = player_health > d.amount ? player_health - d.amount : 0;
    a.health_after = player_health;
    a.killed = player_health == 0;
    fire_with(BH_EV_DAMAGE_APPLIED, "damage_applied", &a);
}

int main(int argc, char **argv) {
    HMODULE lib;
    bh_plugin_entry_fn entry;
    const bh_plugin_desc *desc;
    int32_t r;
    int frames, i;
    if (argc != 4) {
        fprintf(stderr, "usage: loader.exe <plugin.dll> <id> <frames>\n");
        return 2;
    }
    the_host.id = argv[2];
    frames = atoi(argv[3]);
    lib = LoadLibraryExA(argv[1], NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (lib == NULL) {
        printf("host: can't load %s (error %lu)\n", argv[1], (unsigned long)GetLastError());
        return 3;
    }
    entry = (bh_plugin_entry_fn)(void (*)(void))GetProcAddress(lib, BH_PLUGIN_ENTRY_NAME);
    if (entry == NULL) {
        printf("host: %s has no %s\n", argv[1], BH_PLUGIN_ENTRY_NAME);
        return 3;
    }
    desc = entry();
    if (desc == NULL || desc->size < sizeof *desc || desc->abi_major != BH_ABI_MAJOR ||
        desc->abi_minor > BH_ABI_MINOR || desc->id == NULL || strcmp(desc->id, argv[2]) != 0 || desc->init == NULL) {
        printf("host: refused %s: bad descriptor or ABI version\n", argv[1]);
        return 3;
    }
    printf("host: %s %s, ABI %u.%u\n", desc->id, desc->version, (unsigned)desc->abi_major, (unsigned)desc->abi_minor);
    initializing = 1;
    fpu_save();
    r = desc->init(&the_host, &core);
    fpu_check("init");
    initializing = 0;
    if (r != BH_OK) {
        printf("host: init failed: %d\n", (int)r);
        return 4;
    }
    fire(BH_EV_GAME_READY, "game_ready");
    fire(BH_EV_LEVEL_START, "level_start");
    for (i = 0; i < frames; i++) {
        frame_count++;
        if (frame_count % 2 == 0 && player_health > 0) hit_player(10);
        fire(BH_EV_FRAME, "frame");
        fire(BH_EV_RENDER_2D, "render_2d");
    }
    fire(BH_EV_LEVEL_EXIT, "level_exit");
    if (!disabled && desc->shutdown != NULL) {
        fpu_save();
        desc->shutdown(&the_host);
        fpu_check("shutdown");
    }
    printf("host: done after %u frames, plugin %s, FPU state changed %d times\n", (unsigned)frame_count,
           disabled ? "disabled" : "enabled", fpu_changes);
    return 0;
}
