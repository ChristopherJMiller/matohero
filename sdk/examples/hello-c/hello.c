/* hello.c: the hello-world plugin in C, built from bh_plugin.h alone (docs/plugins.md 5). It uses no C
 * library either, so it links the same way for every target. */
#include "bh_plugin.h"

static const bh_core *core;
static const bh_game_v0 *game;
static const bh_render2d_v0 *r2d;
static uint32_t frames;
static char level[64];
static uint32_t level_len;

static bh_str str(const char *s) {
    bh_str r;
    r.ptr = s;
    r.len = 0;
    while (s[r.len] != '\0') r.len++;
    return r;
}

/* Appends s to buf (cap bytes, *len used) and returns buf. */
static char *append(char *buf, uint32_t cap, uint32_t *len, const char *s, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n && *len < cap; i++) buf[(*len)++] = s[i];
    return buf;
}

static char *append_u32(char *buf, uint32_t cap, uint32_t *len, uint32_t v) {
    char digits[10];
    uint32_t n = 0;
    do {
        digits[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v != 0);
    while (n > 0 && *len < cap) buf[(*len)++] = digits[--n];
    return buf;
}

static int32_t BH_CALL on_frame(bh_ctx *ctx, const void *payload, void *user) {
    uint32_t n;
    (void)payload;
    (void)user;
    frames++;
    n = game->level_name(ctx, level, (uint32_t)sizeof level);
    level_len = n < sizeof level ? n : (uint32_t)sizeof level;
    return BH_OK;
}

static int32_t BH_CALL on_render_2d(bh_ctx *ctx, const void *payload, void *user) {
    static const char hello[] = "Hello from C: frame ";
    static const char in[] = " in ";
    char line[128];
    uint32_t len = 0;
    bh_str s;
    (void)payload;
    (void)user;
    append(line, sizeof line, &len, hello, sizeof hello - 1);
    append_u32(line, sizeof line, &len, frames);
    append(line, sizeof line, &len, in, sizeof in - 1);
    append(line, sizeof line, &len, level, level_len);
    s.ptr = line;
    s.len = len;
    return r2d->text(ctx, 16, 64, 0x80ff80ffu, s);
}

static int32_t BH_CALL init(bh_host *host, const bh_core *c) {
    if (c->size < sizeof(bh_core) || c->abi_major != BH_ABI_MAJOR || c->abi_minor < BH_ABI_MINOR) return BH_ERR_UNSUPPORTED;
    core = c;
    game = (const bh_game_v0 *)c->get_interface(host, BH_IFACE_GAME, 0);
    r2d = (const bh_render2d_v0 *)c->get_interface(host, BH_IFACE_RENDER2D, 0);
    if (!BH_HAS(game, bh_game_v0, level_name) || !BH_HAS(r2d, bh_render2d_v0, text)) {
        c->log(host, BH_LOG_ERROR, str("the host lacks bh.game or bh.render2d"));
        return BH_ERR_UNSUPPORTED;
    }
    if (c->subscribe(host, BH_EV_FRAME, 0, on_frame, NULL) != BH_OK) return BH_ERR_UNSUPPORTED;
    if (c->subscribe(host, BH_EV_RENDER_2D, 0, on_render_2d, NULL) != BH_OK) return BH_ERR_UNSUPPORTED;
    c->log(host, BH_LOG_INFO, str("hello from C: loaded"));
    return BH_OK;
}

static void BH_CALL shutdown(bh_host *host) {
    core->log(host, BH_LOG_INFO, str("hello from C: shut down"));
}

static const bh_plugin_desc desc = {
    sizeof(bh_plugin_desc), BH_ABI_MAJOR, BH_ABI_MINOR, "hello-c", "0.1.0", init, shutdown,
};

BH_EXPORT const bh_plugin_desc *BH_CALL bh_plugin_entry(void) {
    return &desc;
}
