/* loader.c: the plugin host (docs/plugins.md 3, 4.5): finds plugins, reads their manifests and config
 * files, orders them, reports conflicts, loads their libraries, gives them the core table and the
 * bh.game, bh.render2d and bh.creature tables, keeps the creature handles' generations, and dispatches
 * the events and filters, with the panic and FPU guards. Port builds only (BH_PLUGINS=ON).
 *
 * Where plugins come from: each folder holding <id>/plugin.toml.
 *   BH_PLUGIN_DIR set (tests): that folder only.
 *   Otherwise the user folder's plugins/ (Windows: %LOCALAPPDATA%\EIDOS\BIONICLE Heroes\plugins\;
 *   Linux: the same folder under the port's SHGetFolderPathA, $BH_USER_DIR or $XDG_DATA_HOME,
 *   default ~/.local/share/EIDOS/BIONICLE Heroes/plugins/), then plugins/ beside the exe.
 *   A second folder with an id already found is reported and skipped.
 * BH_NO_PLUGINS=1 or -noplugins on the command line loads none. (Any argument at all makes biomain.cpp's main
 * drop its 16 default arguments, so the variable is the switch that changes nothing else.)
 * plugins.log goes to the user folder (the game folder may be read-only), or into BH_PLUGIN_DIR when that
 * is set, so a test writes nothing elsewhere; only when some plugin folder was found. Every line also goes
 * to stderr (and BH_LOG_FILE: port/diag/bh_diag.h). A plugin's configuration is its folder's config.toml with the
 * user's plugin-config/<id>.toml (beside plugins.log) on top. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "../../port/diag/bh_diag.h"
#include "bh_plugin.h"
#include "bh_hooks.h"
#include "host.h"

/* The game's user folder (pcapi.cpp; on Linux through the port's SHGetFolderPathA), and the names
 * the game puts under it (biomain.cpp passes them to NuInitHardware, after the loader runs). */
char *PcGetUserFolder(void);
#define BH_USER_SUBDIR "EIDOS/BIONICLE Heroes"

#if defined(_WIN32)
#define BH_REALIGN
#define SEP '\\'
#else
/* Linux i686 code may assume a 16-byte aligned stack, which the game's code need not keep
 * (docs/plugins.md 3.9): every way into a plugin realigns. */
#define BH_REALIGN __attribute__((force_align_arg_pointer))
#define SEP '/'
#endif

#define MAX_PLUGINS 64
#define MAX_SUBS 256
#define PATHCAP 1024

unsigned char bh_live[BH_HP_COUNT];

enum { ST_FOUND, ST_REFUSED, ST_INIT, ST_ENABLED, ST_DISABLED };

struct bh_host {
    bh_manifest mf;
    char dir[PATHCAP]; /* UTF-8, with a trailing separator */
#ifdef _WIN32
    wchar_t dirw[PATHCAP];
#endif
    const bh_plugin_desc *desc;
    int state;
    int fpu_reported;
    bh_config *cfg; /* NULL: no config file */
};

struct bh_ctx {
    uint32_t event;
    int live;
    struct bh_host *host;
};

/* Every event and filter, by kind: its id, its name, and the context its callbacks get (one per kind,
 * live only during a callback, so a kept context gets BH_ERR_CONTEXT). */
enum {
    K_GAME_READY,
    K_FRAME,
    K_RENDER_2D,
    K_LEVEL_START,
    K_LEVEL_EXIT,
    K_CREATURE_SPAWNED,
    K_CREATURE_REMOVED,
    K_DAMAGE_APPLIED,
    K_FL_DAMAGE,
    K_FL_INPUT,
    K_FL_SHOOTABLE_DAMAGE,
    K_GUI_ACTION, /* from here on: callbacks registered through bh.gui, not subscriptions */
    K_GUI_QUERY,
    K_COUNT
};
static const struct {
    uint32_t id;
    const char *name;
    int filter;
} kinds[K_COUNT] = {
    {BH_EV_GAME_READY, "game_ready", 0},
    {BH_EV_FRAME, "frame", 0},
    {BH_EV_RENDER_2D, "render_2d", 0},
    {BH_EV_LEVEL_START, "level_start", 0},
    {BH_EV_LEVEL_EXIT, "level_exit", 0},
    {BH_EV_CREATURE_SPAWNED, "creature_spawned", 0},
    {BH_EV_CREATURE_REMOVED, "creature_removed", 0},
    {BH_EV_DAMAGE_APPLIED, "damage_applied", 0},
    {BH_FL_DAMAGE, "damage filter", 1},
    {BH_FL_INPUT, "input filter", 1},
    {BH_FL_SHOOTABLE_DAMAGE, "shootable damage filter", 1},
    {0xffff0001u, "GUI action", 0},
    {0xffff0002u, "GUI query", 0},
};
static struct bh_ctx ctxs[K_COUNT];

static int kind_of(uint32_t id) {
    int k;
    for (k = 0; k < K_GUI_ACTION; k++) {
        if (kinds[k].id == id) return k;
    }
    return -1;
}

static struct bh_host hosts[MAX_PLUGINS];
static int nhosts;
static int order[MAX_PLUGINS], norder; /* load order: indices into hosts */

static struct sub {
    uint32_t event;
    int32_t order;
    int host;
    bh_event_fn fn;
    void *user;
} subs[MAX_SUBS];
static int nsubs;

static struct bh_host *initializing;
static uint32_t frame_count;
static FILE *logf;
static char notice[200];
static float notice_left;
static char cfgdir[PATHCAP]; /* the users' plugin-config folder, beside plugins.log */

/* ABI 0.3: the level's things, the GUI registry and the file overlay (below). */
static int level_live;     /* between level_start and level_exit */
static uint32_t level_gen; /* the shootable handles' generation: bumped at each level exit */
static struct gui_entry {
    char name[48]; /* lower case */
    int host;
    bh_event_fn fn;
    void *user;
    int added; /* in the game's list (only the winner of a name is) */
} gui_ent[2][BHG_GUI_MAX]; /* [0] actions, [1] queries */
static int ngui[2];
static int noverlay, file_trace;
static int conflict_errors, conflict_reports; /* plugins.log's conflict summary (docs/plugins.md 2.5) */


/* ---- the main thread: plugin code runs only there ---- */

#ifdef _WIN32
static DWORD main_thread;
static int on_main(void) {
    return GetCurrentThreadId() == main_thread;
}
static CRITICAL_SECTION queue_lock;
#define LOCK() EnterCriticalSection(&queue_lock)
#define UNLOCK() LeaveCriticalSection(&queue_lock)
#else
static pthread_t main_thread;
static int on_main(void) {
    return pthread_equal(pthread_self(), main_thread);
}
static pthread_mutex_t queue_lock = PTHREAD_MUTEX_INITIALIZER;
#define LOCK() pthread_mutex_lock(&queue_lock)
#define UNLOCK() pthread_mutex_unlock(&queue_lock)
#endif

/* ---- plugins.log ---- */

static void log_line(const char *line) {
    if (logf != NULL) {
        fprintf(logf, "%s\n", line);
        fflush(logf);
    }
    bh_diag_printf("plugins: %s\n", line);
}

void bh_host_logf(const char *fmt, ...) {
    char line[1200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    log_line(line);
}

static void manifest_warn(void *ctx, const char *line) {
    bh_host_logf("%s: %s", (const char *)ctx, line);
}

/* ---- the FPU guard (docs/plugins.md 3.9): the x87 control word and MXCSR around every plugin call ---- */

typedef struct {
    unsigned short cw;
    unsigned int mxcsr;
} fpstate;

static void fp_save(fpstate *s) {
    __asm__ __volatile__("fnstcw %0" : "=m"(s->cw));
    __asm__ __volatile__("stmxcsr %0" : "=m"(s->mxcsr));
}

/* Restores the state; logs (once per plugin) if the call changed a control bit. MXCSR's low six bits
 * are sticky exception flags that any SSE arithmetic sets, so they don't count as a change. */
static void fp_restore(const fpstate *s, struct bh_host *h, const char *what) {
    fpstate now;
    fp_save(&now);
    if (now.cw != s->cw || (now.mxcsr & ~0x3fu) != (s->mxcsr & ~0x3fu)) {
        if (h != NULL && !h->fpu_reported) {
            h->fpu_reported = 1;
            bh_host_logf("host: %s's %s changed the FPU state (x87 %04x -> %04x, MXCSR %08x -> %08x): restored",
                         h->mf.id, what, s->cw, now.cw, s->mxcsr, now.mxcsr);
        }
    }
    __asm__ __volatile__("fldcw %0" : : "m"(s->cw));
    __asm__ __volatile__("ldmxcsr %0" : : "m"(s->mxcsr));
}

/* ---- the core table ---- */

static const char *level_label(uint32_t level) {
    switch (level) {
    case BH_LOG_ERROR: return "error";
    case BH_LOG_WARN: return "warn";
    case BH_LOG_INFO: return "info";
    case BH_LOG_DEBUG: return "debug";
    default: return "log";
    }
}

static int valid_host(bh_host *h) {
    return h >= hosts && h < hosts + nhosts;
}

static void BH_CALL core_log(bh_host *h, uint32_t level, bh_str m) {
    if (!valid_host(h) || (m.ptr == NULL && m.len != 0)) return;
    bh_host_logf("[%s] %s: %.*s", h->mf.id, level_label(level), (int)(m.len > 1000 ? 1000 : m.len),
                 m.ptr != NULL ? m.ptr : "");
}

static int32_t BH_CALL core_subscribe(bh_host *h, uint32_t event, int32_t ord, bh_event_fn fn, void *user) {
    int i;
    if (!valid_host(h) || h != initializing) return BH_ERR_CONTEXT;
    if (kind_of(event) < 0) return BH_ERR_UNSUPPORTED;
    if (fn == NULL || nsubs == MAX_SUBS) return BH_ERR_BAD_ARG;
    /* Dispatch order: order, then load order, then subscription order. Plugins initialise in load
     * order, so inserting after every subscription with an order not greater keeps all three. */
    for (i = nsubs; i > 0 && subs[i - 1].order > ord; i--) subs[i] = subs[i - 1];
    subs[i].event = event;
    subs[i].order = ord;
    subs[i].host = (int)(h - hosts);
    subs[i].fn = fn;
    subs[i].user = user;
    nsubs++;
    return BH_OK;
}

static int32_t BH_CALL core_plugin_dir(bh_host *h, bh_str *out) {
    if (!valid_host(h) || out == NULL) return BH_ERR_BAD_ARG;
    out->ptr = h->dir;
    out->len = (uint32_t)strlen(h->dir);
    return BH_OK;
}

static int32_t BH_CALL core_config_get(bh_host *h, bh_str key, uint32_t *type, bh_str *value) {
    const bh_config_entry *e;
    if (!valid_host(h) || (key.ptr == NULL && key.len != 0)) return BH_ERR_BAD_ARG;
    if (h->cfg == NULL || (e = bh_config_find(h->cfg, key.ptr, key.len)) == NULL) return BH_ERR_NOT_FOUND;
    if (type != NULL) *type = e->type;
    if (value != NULL) {
        value->ptr = e->value;
        value->len = e->len;
    }
    return BH_OK;
}

/* ---- bh.game v0 ---- */

static int live_ctx(bh_ctx *c) {
    return c >= ctxs && c < ctxs + K_COUNT ? c->live : 0;
}

static uint32_t BH_CALL game_frame_count(bh_ctx *c) {
    return live_ctx(c) ? frame_count : 0;
}

static float BH_CALL game_frame_time(bh_ctx *c) {
    return live_ctx(c) ? bhg_frame_time() : 0.0f;
}

static int32_t BH_CALL game_paused(bh_ctx *c) {
    return live_ctx(c) ? bhg_paused() : 0;
}

static uint32_t BH_CALL game_level_name(bh_ctx *c, char *buf, uint32_t cap) {
    if (!live_ctx(c) || (buf == NULL && cap != 0)) return 0;
    return bhg_level_name(buf, cap);
}

static const bh_game_v0 game_v0 = {sizeof(bh_game_v0), game_frame_count, game_frame_time, game_paused,
                                   game_level_name};

/* ---- bh.render2d v0 ---- */

/* UTF-8 into the system font's characters: printable ASCII as it is, any other code point '?'. */
static void to_font_text(bh_str s, char *out, unsigned int cap) {
    unsigned int i = 0, n = 0;
    while (i < s.len && n + 1 < cap) {
        unsigned char c = (unsigned char)s.ptr[i++];
        if (c >= 0x20 && c < 0x7f) {
            out[n++] = (char)c;
        } else if (c < 0x80 || c >= 0xc0) {
            out[n++] = '?'; /* a control character, or the lead byte of a code point the font lacks */
        } /* continuation bytes: part of the '?' already written */
    }
    out[n] = '\0';
}

static int32_t BH_CALL r2d_text(bh_ctx *c, int32_t x, int32_t y, uint32_t rgba, bh_str text) {
    char buf[1000];
    if (c != &ctxs[K_RENDER_2D] || !c->live) return BH_ERR_CONTEXT;
    if (text.ptr == NULL && text.len != 0) return BH_ERR_BAD_ARG;
    to_font_text(text, buf, sizeof buf);
    bhg_text(x, y, rgba, buf);
    return BH_OK;
}

static int32_t BH_CALL r2d_rect(bh_ctx *c, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba) {
    if (c != &ctxs[K_RENDER_2D] || !c->live) return BH_ERR_CONTEXT;
    if (w < 0 || h < 0) return BH_ERR_BAD_ARG;
    bhg_rect(x, y, w, h, rgba);
    return BH_OK;
}

static const bh_render2d_v0 render2d_v0 = {sizeof(bh_render2d_v0), r2d_text, r2d_rect};

/* ---- bh.creature v0: the handles (docs/plugins.md 3.5) ----
 *
 * One slot per creature block (Creature::m_id; the player is 47), outside the game's structs. A slot's
 * generation is bumped when a creature arrives in it and when it leaves, and every slot's at level exit,
 * so a handle names one creature's stay in one slot. Written on the main thread, or under the lock when
 * the game makes or removes a creature on another thread (then the event waits for the main thread). */

#define GEN_MASK ((1u << (32 - BH_HANDLE_SLOT_BITS)) - 1)
static struct {
    void *cr; /* the live Creature, or NULL */
    uint32_t gen;
} slots[BHG_CREATURE_SLOTS];

static uint32_t bump(uint32_t gen) {
    gen = (gen + 1) & GEN_MASK;
    return gen != 0 ? gen : 1;
}

static bh_creature handle_of_slot(int slot) {
    return slots[slot].cr != NULL ? (bh_creature)slot | slots[slot].gen << BH_HANDLE_SLOT_BITS : 0;
}

/* The player's Creature takes slot 47 when the host first sees it (level_start, or a call that asks). */
static void track_player(void) {
    void *p = bhg_player();
    if (slots[BHG_PLAYER_SLOT].cr != p) {
        slots[BHG_PLAYER_SLOT].cr = p;
        slots[BHG_PLAYER_SLOT].gen = bump(slots[BHG_PLAYER_SLOT].gen);
    }
}

/* The handle of a Creature the game passes to a hook point; 0 if the host doesn't know it. */
static bh_creature handle_of(void *cr) {
    int slot = bhg_creature_slot(cr);
    if (slot < 0) return 0;
    if (slot == BHG_PLAYER_SLOT) track_player();
    return slots[slot].cr == cr ? handle_of_slot(slot) : 0;
}

/* The live Creature a handle names, or NULL: 0, out of range or stale. */
static void *creature_of(bh_creature h) {
    uint32_t slot = h & ((1u << BH_HANDLE_SLOT_BITS) - 1);
    if (h == 0 || slot >= BHG_CREATURE_SLOTS) return NULL;
    if (slot == BHG_PLAYER_SLOT) track_player();
    if (slots[slot].cr == NULL || slots[slot].gen != h >> BH_HANDLE_SLOT_BITS) return NULL;
    return slots[slot].cr;
}

/* Deferred writes (3.8): applied at the safe point after the frame event. */
#define MAX_DEFERRED 256
static struct {
    bh_creature c;
    int32_t health;
} deferred[MAX_DEFERRED];
static int ndeferred, deferred_dropped;

static void apply_deferred(void) {
    int i;
    for (i = 0; i < ndeferred; i++) {
        void *cr = creature_of(deferred[i].c);
        if (cr != NULL) bhg_creature_set_health(cr, deferred[i].health);
    }
    ndeferred = 0;
    if (deferred_dropped) {
        bh_host_logf("host: %d deferred writes dropped this frame (more than %d)", deferred_dropped, MAX_DEFERRED);
        deferred_dropped = 0;
    }
}

static bh_creature BH_CALL cr_player(bh_ctx *c) {
    if (!live_ctx(c)) return 0;
    track_player();
    return handle_of_slot(BHG_PLAYER_SLOT);
}

static bh_creature BH_CALL cr_next(bh_ctx *c, bh_creature prev) {
    uint32_t slot;
    if (!live_ctx(c)) return 0;
    track_player();
    slot = prev == 0 ? 0 : (prev & ((1u << BH_HANDLE_SLOT_BITS) - 1)) + 1;
    for (; slot < BHG_CREATURE_SLOTS; slot++) {
        if (slots[slot].cr != NULL) return handle_of_slot((int)slot);
    }
    return 0;
}

#define CREATURE_OR_FAIL(c, h, cr) \
    do { \
        if (!live_ctx(c)) return BH_ERR_CONTEXT; \
        if (((cr) = creature_of(h)) == NULL) return BH_ERR_STALE; \
    } while (0)

static int32_t BH_CALL cr_position(bh_ctx *c, bh_creature h, bh_vec3 *out) {
    void *cr;
    float xyz[3];
    CREATURE_OR_FAIL(c, h, cr);
    if (out == NULL) return BH_ERR_BAD_ARG;
    bhg_creature_position(cr, xyz);
    out->x = xyz[0];
    out->y = xyz[1];
    out->z = xyz[2];
    return BH_OK;
}

static int32_t BH_CALL cr_health(bh_ctx *c, bh_creature h, int32_t *out) {
    void *cr;
    CREATURE_OR_FAIL(c, h, cr);
    if (out == NULL) return BH_ERR_BAD_ARG;
    *out = bhg_creature_health(cr);
    return BH_OK;
}

static int32_t BH_CALL cr_max_health(bh_ctx *c, bh_creature h, int32_t *out) {
    void *cr;
    CREATURE_OR_FAIL(c, h, cr);
    if (out == NULL) return BH_ERR_BAD_ARG;
    *out = bhg_creature_max_health(cr);
    return BH_OK;
}

static int32_t BH_CALL cr_set_health(bh_ctx *c, bh_creature h, int32_t health) {
    void *cr;
    CREATURE_OR_FAIL(c, h, cr);
    (void)cr;
    if (ndeferred == MAX_DEFERRED) {
        deferred_dropped++;
        return BH_ERR_BAD_ARG;
    }
    deferred[ndeferred].c = h;
    deferred[ndeferred].health = health;
    ndeferred++;
    return BH_OK;
}

static uint32_t BH_CALL cr_name(bh_ctx *c, bh_creature h, char *buf, uint32_t cap) {
    void *cr;
    const char *name;
    uint32_t len;
    if (!live_ctx(c) || (buf == NULL && cap != 0) || (cr = creature_of(h)) == NULL) return 0;
    name = bhg_creature_name(cr);
    if (name == NULL) name = "";
    len = (uint32_t)strlen(name);
    memcpy(buf, name, len < cap ? len : cap);
    return len;
}

static const bh_creature_v0 creature_v0 = {sizeof(bh_creature_v0), cr_player, cr_next, cr_position, cr_health,
                                           cr_set_health, cr_max_health, cr_name};

/* ---- bh.level v0 (ABI 0.3): the level's named things ---- */

/* A bh_str as a NUL-terminated name; 0 if it is too long or invalid. */
static int c_name(bh_str s, char *out, unsigned int cap) {
    if ((s.ptr == NULL && s.len != 0) || s.len + 1 > cap) return 0;
    if (s.len) memcpy(out, s.ptr, s.len);
    out[s.len] = '\0';
    return 1;
}

static bh_shootable shootable_handle(int i) {
    return i >= 0 && i < (1 << BH_HANDLE_SLOT_BITS) ? (bh_shootable)i | level_gen << BH_HANDLE_SLOT_BITS : 0;
}

/* The table index a handle names, or -1: 0, between levels, from an earlier level, or out of range. */
static int shootable_of(bh_shootable h) {
    uint32_t slot = h & ((1u << BH_HANDLE_SLOT_BITS) - 1);
    if (h == 0 || !level_live || h >> BH_HANDLE_SLOT_BITS != level_gen) return -1;
    return (int)slot < bhg_shootable_count() ? (int)slot : -1;
}

static bh_creature BH_CALL lv_find_creature(bh_ctx *c, bh_str name) {
    char buf[256];
    if (!live_ctx(c) || !level_live || !c_name(name, buf, sizeof buf)) return 0;
    return handle_of(bhg_find_named_creature(buf));
}

static bh_shootable BH_CALL lv_find_shootable(bh_ctx *c, bh_str name) {
    char buf[256];
    if (!live_ctx(c) || !level_live || !c_name(name, buf, sizeof buf)) return 0;
    return shootable_handle(bhg_find_shootable(buf));
}

static bh_shootable BH_CALL lv_next_shootable(bh_ctx *c, bh_shootable prev) {
    int i;
    if (!live_ctx(c) || !level_live) return 0;
    if (prev == 0) {
        i = 0;
    } else if ((i = shootable_of(prev)) < 0) {
        return 0;
    } else {
        i++;
    }
    return i < bhg_shootable_count() ? shootable_handle(i) : 0;
}

static uint32_t BH_CALL lv_shootable_name(bh_ctx *c, bh_shootable s, char *buf, uint32_t cap) {
    const char *name;
    uint32_t len;
    int i;
    if (!live_ctx(c) || (buf == NULL && cap != 0) || (i = shootable_of(s)) < 0) return 0;
    name = bhg_shootable_name(i);
    if (name == NULL) name = "";
    len = (uint32_t)strlen(name);
    memcpy(buf, name, len < cap ? len : cap);
    return len;
}

static int32_t BH_CALL lv_shootable_position(bh_ctx *c, bh_shootable s, bh_vec3 *out) {
    float xyz[3];
    int i;
    if (!live_ctx(c)) return BH_ERR_CONTEXT;
    if ((i = shootable_of(s)) < 0) return BH_ERR_STALE;
    if (out == NULL) return BH_ERR_BAD_ARG;
    bhg_shootable_position(i, xyz);
    out->x = xyz[0];
    out->y = xyz[1];
    out->z = xyz[2];
    return BH_OK;
}

static int32_t BH_CALL lv_shootable_state(bh_ctx *c, bh_shootable s, bh_shootable_state *out) {
    int i, v[4];
    bh_shootable_state st;
    if (!live_ctx(c)) return BH_ERR_CONTEXT;
    if ((i = shootable_of(s)) < 0) return BH_ERR_STALE;
    if (out == NULL || out->size < sizeof(uint32_t)) return BH_ERR_BAD_ARG;
    bhg_shootable_state(i, &v[0], &v[1], &v[2], &v[3]);
    st.size = out->size < sizeof st ? out->size : (uint32_t)sizeof st;
    st.hits = v[0];
    st.active = v[1];
    st.triggered = v[2];
    st.room = v[3];
    memcpy(out, &st, st.size);
    return BH_OK;
}

static int32_t BH_CALL lv_puzzle_state(bh_ctx *c, bh_str name, bh_puzzle_state *out) {
    char buf[256];
    int v[4];
    bh_puzzle_state st;
    if (!live_ctx(c)) return BH_ERR_CONTEXT;
    if (out == NULL || out->size < sizeof(uint32_t) || !c_name(name, buf, sizeof buf)) return BH_ERR_BAD_ARG;
    if (!level_live || !bhg_puzzle_state(buf, &v[0], &v[1], &v[2], &v[3])) return BH_ERR_NOT_FOUND;
    st.size = out->size < sizeof st ? out->size : (uint32_t)sizeof st;
    st.progress = v[0];
    st.segments = v[1];
    st.complete = v[2];
    st.room = v[3];
    memcpy(out, &st, st.size);
    return BH_OK;
}

static const bh_level_v0 level_v0 = {sizeof(bh_level_v0), lv_find_creature, lv_find_shootable, lv_next_shootable,
                                     lv_shootable_name, lv_shootable_position, lv_shootable_state, lv_puzzle_state};

/* ---- bh.gui v0 (ABI 0.3): registration during init; the game's lists get them at bh_fire_gui_register ---- */

static int32_t gui_register(int query, bh_host *h, bh_str name, bh_event_fn fn, void *user) {
    char lname[48];
    unsigned int i;
    int k;
    if (!valid_host(h) || h != initializing) return BH_ERR_CONTEXT;
    if (fn == NULL || name.ptr == NULL || name.len == 0 || name.len >= sizeof lname) return BH_ERR_BAD_ARG;
    for (i = 0; i < name.len; i++) {
        char ch = name.ptr[i];
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
        if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_')) return BH_ERR_BAD_ARG;
        lname[i] = ch;
    }
    lname[name.len] = '\0';
    for (k = 0; k < ngui[query]; k++) {
        if (gui_ent[query][k].host == (int)(h - hosts) && strcmp(gui_ent[query][k].name, lname) == 0) {
            return BH_ERR_BAD_ARG;
        }
    }
    if (ngui[query] == BHG_GUI_MAX) return BH_ERR_UNSUPPORTED;
    k = ngui[query]++;
    memcpy(gui_ent[query][k].name, lname, sizeof lname);
    gui_ent[query][k].host = (int)(h - hosts);
    gui_ent[query][k].fn = fn;
    gui_ent[query][k].user = user;
    gui_ent[query][k].added = 0;
    return BH_OK;
}

static int32_t BH_CALL gui_register_action(bh_host *h, bh_str name, bh_event_fn fn, void *user) {
    return gui_register(0, h, name, fn, user);
}

static int32_t BH_CALL gui_register_query(bh_host *h, bh_str name, bh_event_fn fn, void *user) {
    return gui_register(1, h, name, fn, user);
}

static const bh_gui_v0 gui_v0 = {sizeof(bh_gui_v0), gui_register_action, gui_register_query};

static const void *BH_CALL core_get_interface(bh_host *h, const char *name, uint32_t version) {
    if (!valid_host(h) || name == NULL) return NULL;
    if (version == 0 && strcmp(name, BH_IFACE_GAME) == 0) return &game_v0;
    if (version == 0 && strcmp(name, BH_IFACE_RENDER2D) == 0) return &render2d_v0;
    if (version == 0 && strcmp(name, BH_IFACE_CREATURE) == 0) return &creature_v0;
    if (version == 0 && strcmp(name, BH_IFACE_LEVEL) == 0) return &level_v0;
    if (version == 0 && strcmp(name, BH_IFACE_GUI) == 0) return &gui_v0;
    bh_host_logf("host: %s asked for %s version %u: not in this host", h->mf.id, name, (unsigned)version);
    return NULL;
}

static const bh_core core = {sizeof(bh_core), BH_ABI_MAJOR, BH_ABI_MINOR, core_log, core_subscribe,
                             core_plugin_dir, core_get_interface, core_config_get};

/* ---- dispatch ---- */

static int subscribed(int kind) {
    int i;
    for (i = 0; i < nsubs; i++) {
        if (subs[i].event == kinds[kind].id && hosts[subs[i].host].state == ST_ENABLED) return 1;
    }
    return 0;
}

static void update_live(void) {
    int i, any = 0;
    unsigned char live[BH_HP_COUNT];
    memset(live, 0, sizeof live);
    for (i = 0; i < norder; i++) {
        if (hosts[order[i]].state == ST_ENABLED) any = 1;
    }
    live[BH_HP_GAME_READY] = (unsigned char)subscribed(K_GAME_READY);
    live[BH_HP_RENDER_2D] = (unsigned char)subscribed(K_RENDER_2D);
    /* Whenever a plugin is enabled: the host counts frames for bh.game, applies deferred writes after the
     * frame event, and keeps the creature handles (which need every spawn, removal and level change). */
    live[BH_HP_FRAME] = (unsigned char)any;
    live[BH_HP_LEVEL] = (unsigned char)any;
    live[BH_HP_CREATURE] = (unsigned char)any;
    live[BH_HP_INPUT] = (unsigned char)subscribed(K_FL_INPUT);
    live[BH_HP_DAMAGE_APPLIED] = (unsigned char)subscribed(K_DAMAGE_APPLIED);
    live[BH_HP_DAMAGE] = (unsigned char)(subscribed(K_FL_DAMAGE) || live[BH_HP_DAMAGE_APPLIED]);
    live[BH_HP_SHOOTABLE_DAMAGE] = (unsigned char)subscribed(K_FL_SHOOTABLE_DAMAGE);
    live[BH_HP_GUI] = (unsigned char)(ngui[0] + ngui[1] > 0);
    live[BH_HP_FILE] = (unsigned char)(noverlay > 0 || file_trace); /* data stays whatever its plugin does */
    if (notice_left > 0.0f) live[BH_HP_RENDER_2D] = 1;
    for (i = 0; i < BH_HP_COUNT; i++) bh_live[i] = live[i];
}

/* Disables a plugin whose callback failed (docs/plugins.md 3.10): it gets no more callbacks, its library stays
 * loaded, and a line at the bottom of the screen says so for 8 seconds of game time. */
static void disable(struct bh_host *h, const char *why, const char *brief) {
    h->state = ST_DISABLED;
    bh_host_logf("host: disabled %s: %s; the game goes on without it", h->mf.id, why);
    snprintf(notice, sizeof notice, "Plugin %s disabled (%s): see plugins.log", h->mf.id, brief);
    notice_left = 8.0f;
}

/* Calls one plugin callback with the kind's context and the guards; a failure disables the plugin. Returns
 * nonzero if it did. */
static int call_one(int kind, struct bh_host *h, bh_event_fn fn, void *user, void *payload) {
    struct bh_ctx *c = &ctxs[kind];
    fpstate fp;
    int32_t r;
    c->event = kinds[kind].id;
    c->host = h;
    c->live = 1;
    fp_save(&fp);
    r = fn(c, payload, user);
    fp_restore(&fp, h, kinds[kind].name);
    c->live = 0;
    if (r != BH_OK) {
        char why[96], brief[48];
        snprintf(why, sizeof why, "its %s callback returned %d%s", kinds[kind].name, (int)r,
                 r == BH_ERR_PANIC ? " (a panic)" : "");
        if (r == BH_ERR_PANIC) {
            snprintf(brief, sizeof brief, "panic in %s", kinds[kind].name);
        } else {
            snprintf(brief, sizeof brief, "%s returned %d", kinds[kind].name, (int)r);
        }
        disable(h, why, brief);
        return 1;
    }
    return 0;
}

/* Runs every enabled subscriber of a kind, in order, with the payload (an event's, or a filter's, which
 * each subscriber may change for the next). */
static void dispatch(int kind, void *payload) {
    uint32_t event = kinds[kind].id;
    int i, changed = 0;
    for (i = 0; i < nsubs; i++) {
        struct bh_host *h = &hosts[subs[i].host];
        if (subs[i].event != event || h->state != ST_ENABLED) continue;
        changed |= call_one(kind, h, subs[i].fn, subs[i].user, payload);
    }
    if (changed) update_live();
}

/* Creature events the game raised on another thread (a level load), for the main thread's next event. */
#define MAX_QUEUED 128
static struct {
    int kind;
    bh_creature c;
} queued[MAX_QUEUED];
static int nqueued, queued_dropped, offmain_reported;

static void fire_creature(int kind, bh_creature c) {
    bh_creature_event ev;
    ev.size = sizeof ev;
    ev.creature = c;
    if (subscribed(kind)) dispatch(kind, &ev);
}

static void flush_queued(void) {
    int i, n, dropped;
    if (nqueued == 0 && queued_dropped == 0) return;
    LOCK();
    n = nqueued;
    dropped = queued_dropped;
    nqueued = 0;
    queued_dropped = 0;
    UNLOCK();
    for (i = 0; i < n; i++) fire_creature(queued[i].kind, queued[i].c);
    if (dropped) bh_host_logf("host: %d creature events from another thread dropped (more than %d)", dropped, MAX_QUEUED);
}

static int nhits; /* damage records: below, at bh_filter_damage */

/* Also the host's own set-up, once, when some plugin is loaded. */
BH_REALIGN void bh_fire_game_ready(void) {
    bhg_game_ready();
    dispatch(K_GAME_READY, NULL);
    update_live();
}

BH_REALIGN void bh_fire_frame(void) {
    frame_count++;
    flush_queued();
    dispatch(K_FRAME, NULL);
    apply_deferred(); /* the safe point (3.8) */
    nhits = 0;
}

BH_REALIGN void bh_fire_render_2d(void) {
    bhg_render_begin();
    dispatch(K_RENDER_2D, NULL);
    if (notice_left > 0.0f) {
        bhg_text(16, 448, 0xff6060ffu, notice);
        notice_left -= bhg_frame_time() > 0.0f ? bhg_frame_time() : 1.0f / 30.0f;
        if (notice_left <= 0.0f) update_live();
    }
    bhg_render_end();
}

BH_REALIGN void bh_fire_level_start(void) {
    level_live = 1;
    track_player();
    flush_queued();
    dispatch(K_LEVEL_START, NULL);
}

/* After it every handle is stale: the level's creatures and its player go with it (most without a
 * RemoveCreature: ~CreatureManager frees what is left). */
BH_REALIGN void bh_fire_level_exit(void) {
    int i;
    flush_queued();
    dispatch(K_LEVEL_EXIT, NULL);
    ndeferred = 0;
    level_live = 0;
    level_gen = (level_gen + 1) & GEN_MASK;
    if (level_gen == 0) level_gen = 1;
    for (i = 0; i < BHG_CREATURE_SLOTS; i++) {
        if (slots[i].cr != NULL) slots[i].gen = bump(slots[i].gen);
        slots[i].cr = NULL;
    }
}

static void creature_point(int kind, void *cr) {
    int slot = bhg_creature_slot(cr);
    bh_creature h;
    if (slot < 0 || slot == BHG_PLAYER_SLOT) return; /* not from the pool */
    if (!on_main()) {
        LOCK();
    }
    if (kind == K_CREATURE_SPAWNED) {
        slots[slot].cr = cr;
        slots[slot].gen = bump(slots[slot].gen);
        h = handle_of_slot(slot);
    } else {
        h = slots[slot].cr == cr ? handle_of_slot(slot) : 0;
    }
    if (!on_main()) {
        if (kind == K_CREATURE_REMOVED && h != 0) {
            slots[slot].cr = NULL;
            slots[slot].gen = bump(slots[slot].gen);
        }
        if (h != 0 && nqueued < MAX_QUEUED) {
            queued[nqueued].kind = kind;
            queued[nqueued].c = h;
            nqueued++;
        } else if (h != 0) {
            queued_dropped++;
        }
        UNLOCK();
        if (!offmain_reported) {
            offmain_reported = 1;
            bh_host_logf("host: a creature was %s on another thread: its events wait for the main thread",
                         kind == K_CREATURE_SPAWNED ? "made" : "removed");
        }
        return;
    }
    if (h == 0) return;
    fire_creature(kind, h);
    if (kind == K_CREATURE_REMOVED) {
        slots[slot].cr = NULL;
        slots[slot].gen = bump(slots[slot].gen);
    }
}

BH_REALIGN void bh_fire_creature_spawned(void *cr) {
    creature_point(K_CREATURE_SPAWNED, cr);
}

BH_REALIGN void bh_fire_creature_removed(void *cr) {
    creature_point(K_CREATURE_REMOVED, cr);
}

/* GenericDamage's entry records each hit's health before, for damage_applied at its end. Calls nest (a hit's
 * script can hit something else) and some return early without reaching the end, so the end takes the
 * latest record of its victim and drops what was above it; the frame event clears what is left. */
#define MAX_HITS 16
static struct {
    void *victim;
    int health;
} hits[MAX_HITS];

BH_REALIGN int bh_filter_damage(void *victim, int *damage, int *type, void *aggressor) {
    bh_creature v;
    if (!on_main()) return 0;
    v = handle_of(victim);
    if (bh_live[BH_HP_DAMAGE_APPLIED] && v != 0) {
        if (nhits == MAX_HITS) {
            memmove(&hits[0], &hits[1], sizeof hits[0] * (MAX_HITS - 1));
            nhits--;
        }
        hits[nhits].victim = victim;
        hits[nhits].health = bhg_creature_health(victim);
        nhits++;
    }
    if (subscribed(K_FL_DAMAGE)) {
        bh_damage d;
        d.size = sizeof d;
        d.victim = v;
        d.aggressor = handle_of(bhg_target_owner(aggressor));
        d.amount = *damage;
        d.type = (uint32_t)*type;
        d.cancel = 0;
        dispatch(K_FL_DAMAGE, &d);
        *damage = d.amount;
        *type = (int)d.type;
        if (d.cancel) {
            if (bh_live[BH_HP_DAMAGE_APPLIED] && nhits > 0 && hits[nhits - 1].victim == victim) nhits--;
            return 1;
        }
    }
    return 0;
}

BH_REALIGN void bh_fire_damage_applied(void *victim, int damage, int type, void *aggressor, int killed) {
    bh_damage_applied d;
    int i, before;
    if (!on_main()) return;
    for (i = nhits - 1; i >= 0 && hits[i].victim != victim; i--) {
    }
    before = i >= 0 ? hits[i].health : bhg_creature_health(victim);
    if (i >= 0) nhits = i;
    if (damage <= 0) return; /* nothing got through: invulnerable, or a multiplier of 0 */
    d.size = sizeof d;
    d.victim = handle_of(victim);
    d.aggressor = handle_of(bhg_target_owner(aggressor));
    d.amount = damage;
    d.type = (uint32_t)type;
    d.health_before = before;
    d.health_after = bhg_creature_health(victim);
    d.killed = killed != 0;
    if (d.victim != 0) dispatch(K_DAMAGE_APPLIED, &d);
}

/* The shootable damage filter (ABI 0.3): LevelManager::ShootableDamage's entry. */
BH_REALIGN int bh_filter_shootable_damage(void *shootable, int *damage, int *type, void *aggressor) {
    bh_shootable_damage d;
    if (!on_main() || !subscribed(K_FL_SHOOTABLE_DAMAGE)) return 0;
    d.size = sizeof d;
    d.shootable = level_live ? shootable_handle(bhg_shootable_index(shootable)) : 0;
    d.aggressor = handle_of(bhg_target_owner(aggressor));
    d.amount = *damage;
    d.type = (uint32_t)*type;
    d.cancel = 0;
    dispatch(K_FL_SHOOTABLE_DAMAGE, &d);
    *damage = d.amount;
    *type = (int)d.type;
    return d.cancel != 0;
}

/* ---- GUI actions and queries (ABI 0.3) ---- */

/* theGuiMaker exists and has the game's own actions and queries; its script hasn't loaded. Each name goes
 * to the last plugin in load order that registered it, unless the game has it. */
BH_REALIGN void bh_fire_gui_register(void) {
    static const char *what[2] = {"GUI action", "GUI query"};
    int q, i, j;
    for (q = 0; q < 2; q++) {
        for (i = 0; i < ngui[q]; i++) {
            struct gui_entry *e = &gui_ent[q][i];
            int r, later = -1;
            if (e->added || hosts[e->host].state != ST_ENABLED) continue; /* added: a second call adds nothing */
            for (j = i + 1; j < ngui[q]; j++) {
                if (hosts[gui_ent[q][j].host].state == ST_ENABLED && strcmp(gui_ent[q][j].name, e->name) == 0) {
                    later = j;
                }
            }
            if (later >= 0) {
                bh_host_logf("host: conflict: %s %s: %s and %s register it; %s's wins (later in load order)", what[q],
                             e->name, hosts[e->host].mf.id, hosts[gui_ent[q][later].host].mf.id,
                             hosts[gui_ent[q][later].host].mf.id);
                conflict_reports++;
                continue;
            }
            r = bhg_gui_add(q, i, e->name);
            if (r == 1) {
                e->added = 1;
                bh_host_logf("host: %s %s: %s", what[q], e->name, hosts[e->host].mf.id);
            } else if (r == 0) {
                bh_host_logf("host: conflict: refused %s's %s %s: the game has one of that name", hosts[e->host].mf.id,
                             what[q], e->name);
                conflict_reports++;
            }
        }
    }
}

static bh_str str_of(const char *s) {
    bh_str r;
    r.ptr = s != NULL ? s : "";
    r.len = (uint32_t)strlen(r.ptr);
    return r;
}

BH_REALIGN void bh_gui_call_action(int index, const char *caller, int kind, int ival, const char *text) {
    struct gui_entry *e;
    bh_gui_action a;
    if (index < 0 || index >= ngui[0] || !on_main()) return;
    e = &gui_ent[0][index];
    if (!e->added || hosts[e->host].state != ST_ENABLED) return; /* a disabled plugin's action does nothing */
    a.size = sizeof a;
    a.name = str_of(e->name);
    a.caller = str_of(caller);
    a.param_kind = (uint32_t)kind;
    a.param_int = ival;
    a.param_text = str_of(text);
    if (call_one(K_GUI_ACTION, &hosts[e->host], e->fn, e->user, &a)) update_live();
}

BH_REALIGN int bh_gui_call_query(int index, const char *caller, int type, int param, int *ival, float *fval,
                                 char *text, unsigned int cap, unsigned int *len) {
    struct gui_entry *e;
    bh_gui_query q;
    char buf[BHG_GUI_TEXT];
    unsigned int i, n = 0;
    if (index < 0 || index >= ngui[1] || !on_main()) return 0;
    e = &gui_ent[1][index];
    if (!e->added || hosts[e->host].state != ST_ENABLED) return 0;
    memset(&q, 0, sizeof q);
    q.size = sizeof q;
    q.name = str_of(e->name);
    q.caller = str_of(caller);
    q.type = (uint32_t)type;
    q.param = param;
    q.text = buf;
    q.text_cap = sizeof buf;
    if (call_one(K_GUI_QUERY, &hosts[e->host], e->fn, e->user, &q)) {
        update_live();
        return 0;
    }
    if (!q.answered) return 0;
    *ival = q.int_value;
    *fval = q.float_value;
    /* The text as the GUI's font draws it: printable ASCII, '?' for the rest; a newline becomes the
     * two characters \ n, which the GUI breaks the line at. */
    if (q.text_len > sizeof buf) q.text_len = sizeof buf;
    for (i = 0; i < q.text_len && n + 2 < cap; i++) {
        unsigned char ch = (unsigned char)buf[i];
        if (ch == '\n') {
            text[n++] = '\\';
            text[n++] = 'n';
        } else if (ch >= 0x20 && ch < 0x7f) {
            text[n++] = (char)ch;
        } else if (ch < 0x80 || ch >= 0xc0) {
            text[n++] = '?';
        }
    }
    text[n] = '\0';
    *len = n;
    return 1;
}

/* The input filter (after the pad reads, before the game uses them; docs/plugins.md 7.3: a replay's
 * injection is earlier, at NuPadRead). The game gets back exactly what it read unless a subscriber
 * changed something. */
static uint32_t pad_prev[2]; /* the buttons the game got last frame, after the filter */
static int pad_forced[2];    /* the filter changed the buttons last frame */

BH_REALIGN void bh_filter_input(void *pads, int *counts) {
    bh_input in, orig;
    int i;
    if (!on_main()) return;
    in.size = sizeof in;
    in.count = 2;
    for (i = 0; i < 2; i++) {
        bhg_pad_get(pads, i, &in.pads[i]);
        if (counts[i] == 0) in.pads[i].valid = 0;
    }
    orig = in;
    dispatch(K_FL_INPUT, &in);
    for (i = 0; i < 2; i++) {
        bh_pad *p = &in.pads[i];
        const bh_pad *o = &orig.pads[i];
        int forced = p->buttons != o->buttons;
        if (forced || pad_forced[i]) {
            /* The edges from the buttons the game got, so a press the filter adds or holds is seen once,
             * and so is its release. */
            if (p->pressed == o->pressed) p->pressed = (p->buttons ^ pad_prev[i]) & p->buttons;
            if (p->released == o->released) p->released = (p->buttons ^ pad_prev[i]) & pad_prev[i];
        }
        p->valid = o->valid;
        if (memcmp(p, o, sizeof *p) != 0) bhg_pad_set(pads, i, p);
        pad_forced[i] = forced;
        pad_prev[i] = p->buttons;
    }
}

/* ---- finding plugins ---- */

#ifdef _WIN32
static int utf8_of(const wchar_t *w, char *out, int cap) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, NULL, NULL);
    if (n <= 0) {
        out[0] = '\0';
        return -1;
    }
    return 0;
}
#endif

/* Reads a whole small file; NULL if it isn't there or is over 64 KB. The caller frees. */
static char *read_text(const char *path_utf8, const void *native) {
    FILE *f;
    char *buf;
    long n;
#ifdef _WIN32
    (void)path_utf8;
    f = _wfopen((const wchar_t *)native, L"rb");
#else
    (void)native;
    f = fopen(path_utf8, "rb");
#endif
    if (f == NULL) return NULL;
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || n > 65536 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    buf = (char *)malloc((size_t)n + 1);
    if (buf != NULL) {
        if (fread(buf, 1, (size_t)n, f) != (size_t)n) {
            free(buf);
            buf = NULL;
        } else {
            buf[n] = '\0';
        }
    }
    fclose(f);
    return buf;
}


static int find_id(const char *id) {
    int i;
    for (i = 0; i < nhosts; i++) {
        if (strcmp(hosts[i].mf.id, id) == 0) return i;
    }
    return -1;
}

/* One candidate folder: dir (UTF-8, trailing separator) holds plugin.toml. */
static void consider(const char *dir, const void *dirw) {
    char path[PATHCAP + 16], err[200];
    char *text;
    bh_manifest mf;
#ifdef _WIN32
    wchar_t pathw[PATHCAP + 16];
    _snwprintf(pathw, PATHCAP + 16, L"%splugin.toml", (const wchar_t *)dirw);
    pathw[PATHCAP + 15] = 0;
#endif
    snprintf(path, sizeof path, "%splugin.toml", dir);
#ifdef _WIN32
    text = read_text(path, pathw);
#else
    text = read_text(path, NULL);
#endif
    if (text == NULL) return; /* not a plugin folder */
    if (bh_manifest_parse(text, &mf, err, sizeof err, manifest_warn, (void *)path) != 0) {
        bh_host_logf("host: refused %s: %s", dir, err);
        free(text);
        return;
    }
    free(text);
    if (find_id(mf.id) >= 0) {
        bh_host_logf("host: conflict: skipped %s: id \"%s\" is already %s", dir, mf.id, hosts[find_id(mf.id)].dir);
        conflict_reports++;
        return;
    }
    if (nhosts == MAX_PLUGINS) {
        bh_host_logf("host: skipped %s: more than %d plugins", dir, MAX_PLUGINS);
        return;
    }
    memset(&hosts[nhosts], 0, sizeof hosts[nhosts]);
    hosts[nhosts].mf = mf;
    snprintf(hosts[nhosts].dir, PATHCAP, "%s", dir);
#ifdef _WIN32
    wcsncpy(hosts[nhosts].dirw, (const wchar_t *)dirw, PATHCAP - 1);
#endif
    hosts[nhosts].state = ST_FOUND;
    nhosts++;
}

/* Every subfolder of root (UTF-8, no trailing separator). Returns 1 if root exists. */
static int scan(const char *root) {
#ifdef _WIN32
    wchar_t rootw[PATHCAP], pattern[PATHCAP + 4], dirw[PATHCAP];
    char dir[PATHCAP];
    WIN32_FIND_DATAW fd;
    HANDLE hf;
    if (MultiByteToWideChar(CP_UTF8, 0, root, -1, rootw, PATHCAP) <= 0) return 0;
    _snwprintf(pattern, PATHCAP + 4, L"%s\\*", rootw);
    pattern[PATHCAP + 3] = 0;
    hf = FindFirstFileW(pattern, &fd);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.') continue;
        _snwprintf(dirw, PATHCAP, L"%s\\%s\\", rootw, fd.cFileName);
        dirw[PATHCAP - 1] = 0;
        if (utf8_of(dirw, dir, PATHCAP) == 0) consider(dir, dirw);
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
    return 1;
#else
    DIR *d = opendir(root);
    struct dirent *e;
    char dir[PATHCAP];
    if (d == NULL) return 0;
    while ((e = readdir(d)) != NULL) {
        struct stat st;
        if (e->d_name[0] == '.') continue;
        snprintf(dir, sizeof dir, "%s/%s", root, e->d_name);
        if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        snprintf(dir, sizeof dir, "%s/%s/", root, e->d_name);
        consider(dir, NULL);
    }
    closedir(d);
    return 1;
#endif
}

/* The user folder (UTF-8, no trailing separator), made if missing when make is set. */
static void user_folder(char *out, size_t cap, int make) {
    const char *base = PcGetUserFolder();
    char *p;
#ifdef _WIN32
    wchar_t w[PATHCAP];
    char tmp[PATHCAP];
    /* The game's ANSI path into UTF-8. */
    if (base == NULL || MultiByteToWideChar(CP_ACP, 0, base, -1, w, PATHCAP) <= 0 || utf8_of(w, tmp, PATHCAP) != 0) {
        out[0] = '\0';
        return;
    }
    snprintf(out, cap, "%s/%s", tmp, BH_USER_SUBDIR);
#else
    if (base == NULL) {
        out[0] = '\0';
        return;
    }
    snprintf(out, cap, "%s/%s", base, BH_USER_SUBDIR);
#endif
    for (p = out; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') *p = SEP;
    }
    if (make) {
        /* Each component in turn, as SHCreateDirectoryEx and mkdir -p do. */
        for (p = out + 1; ; p++) {
            if (*p == SEP || *p == '\0') {
                char c = *p;
                *p = '\0';
#ifdef _WIN32
                if (MultiByteToWideChar(CP_UTF8, 0, out, -1, w, PATHCAP) > 0) CreateDirectoryW(w, NULL);
#else
                mkdir(out, 0777);
#endif
                *p = c;
                if (c == '\0') break;
            }
        }
    }
}

static void exe_folder(char *out, size_t cap) {
    char *slash;
#ifdef _WIN32
    wchar_t w[PATHCAP];
    DWORD n = GetModuleFileNameW(NULL, w, PATHCAP);
    if (n == 0 || n >= PATHCAP || utf8_of(w, out, (int)cap) != 0) {
        out[0] = '\0';
        return;
    }
    slash = strrchr(out, '\\');
#else
    ssize_t n = readlink("/proc/self/exe", out, cap - 1);
    if (n <= 0) {
        out[0] = '\0';
        return;
    }
    out[n] = '\0';
    slash = strrchr(out, '/');
#endif
    if (slash != NULL) *slash = '\0';
}

/* An absolute form of a path from the environment, so that LoadLibraryEx's altered search path and
 * plugin_dir don't depend on the current directory. */
static void absolute(const char *in, char *out, size_t cap) {
#ifdef _WIN32
    wchar_t w[PATHCAP], full[PATHCAP];
    if (MultiByteToWideChar(CP_UTF8, 0, in, -1, w, PATHCAP) <= 0 || GetFullPathNameW(w, PATHCAP, full, NULL) == 0 ||
        utf8_of(full, out, (int)cap) != 0) {
        snprintf(out, cap, "%s", in);
    }
#else
    char buf[PATH_MAX];
    if (realpath(in, buf) != NULL) {
        snprintf(out, cap, "%s", buf);
    } else {
        snprintf(out, cap, "%s", in);
    }
#endif
    /* No trailing separator. */
    {
        size_t n = strlen(out);
        while (n > 1 && (out[n - 1] == '/' || out[n - 1] == '\\')) out[--n] = '\0';
    }
}

/* A small file by its UTF-8 path; NULL if it isn't there. The caller frees. */
static char *read_text_path(const char *path) {
#ifdef _WIN32
    wchar_t w[PATHCAP + 300];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, w, PATHCAP + 300) <= 0) return NULL;
    return read_text(path, w);
#else
    return read_text(path, NULL);
#endif
}

/* ---- config files: the plugin's config.toml, then the user's plugin-config/<id>.toml on top ---- */

static void load_config(struct bh_host *h) {
    char path[PATHCAP + 200], err[300], *text;
    int keys = 0, ukeys = 0, over = 0, have = 0, uhave = 0;
    bh_config *cfg = (bh_config *)calloc(1, sizeof *cfg);
    if (cfg == NULL) return;
    snprintf(path, sizeof path, "%sconfig.toml", h->dir);
    if ((text = read_text_path(path)) != NULL) {
        have = 1;
        if (bh_config_parse(text, "config.toml", cfg, &keys, NULL, err, sizeof err) != 0) {
            bh_host_logf("host: %s: %s; the keys before it are kept", h->mf.id, err);
        }
        free(text);
    }
    if (cfgdir[0] != '\0') {
        char file[BH_MF_IDLEN + 8];
        snprintf(path, sizeof path, "%s%c%s.toml", cfgdir, SEP, h->mf.id);
        snprintf(file, sizeof file, "%s.toml", h->mf.id);
        if ((text = read_text_path(path)) != NULL) {
            uhave = 1;
            if (bh_config_parse(text, file, cfg, &ukeys, &over, err, sizeof err) != 0) {
                bh_host_logf("host: %s: %s; the keys before it are kept", h->mf.id, err);
            }
            free(text);
        }
    }
    if (!have && !uhave) {
        free(cfg);
        return;
    }
    h->cfg = cfg;
    if (uhave) {
        bh_host_logf("host: %s's config: %d keys from %s, %d from %s (%d overriding)", h->mf.id, keys,
                     have ? "its config.toml" : "(no config.toml)", ukeys, path, over);
    } else {
        bh_host_logf("host: %s's config: %d keys from its config.toml", h->mf.id, keys);
    }
}

/* ---- the data overlay (docs/plugins.md 6): each enabled plugin's data/ files replace or add the game's files
 * by their path inside bionicle.dat, the later in load order winning. A sorted table, made once before the
 * game reads any file and only read afterwards, so the loader thread needs no lock. ---- */

typedef struct {
    char *path;   /* relative to data/, lower case, '/' separators: the key */
    char *native; /* the file's path for the game's fopen (the system code page on Windows) */
    int ord;      /* the provider's place in the load order */
} datafile;
static datafile *dfiles;
static int ndfiles, capdfiles;

/* A game path as a key: what NuDatFileFindTree skips ("@xyz" prefixes), no leading ".\" or separators, '/'
 * separators, lower case. */
static void overlay_key(const char *in, char *out, size_t cap) {
    size_t n = 0;
    if (in[0] == '@') {
        size_t k;
        for (k = 0; k < 4 && in[0] != '\0'; k++) in++;
    }
    for (;;) {
        if (in[0] == '.' && (in[1] == '\\' || in[1] == '/')) {
            in += 2;
        } else if (in[0] == '\\' || in[0] == '/') {
            in++;
        } else {
            break;
        }
    }
    for (; *in != '\0' && n + 1 < cap; in++) {
        char c = *in;
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        out[n++] = c;
    }
    out[n] = '\0';
}

static void add_datafile(const char *rel, const char *native, int ord) {
    char key[PATHCAP];
    char *p, *q;
    size_t n, m;
    overlay_key(rel, key, sizeof key);
    if (ndfiles == capdfiles) {
        int cap = capdfiles ? capdfiles * 2 : 256;
        datafile *d = (datafile *)realloc(dfiles, sizeof *d * (size_t)cap);
        if (d == NULL) return;
        dfiles = d;
        capdfiles = cap;
    }
    n = strlen(key);
    m = strlen(native);
    p = (char *)malloc(n + 1);
    q = (char *)malloc(m + 1);
    if (p == NULL || q == NULL) {
        free(p);
        free(q);
        return;
    }
    memcpy(p, key, n + 1);
    memcpy(q, native, m + 1);
    dfiles[ndfiles].path = p;
    dfiles[ndfiles].native = q;
    dfiles[ndfiles].ord = ord;
    ndfiles++;
}

#ifdef _WIN32
static void scan_data(const wchar_t *dirw, const char *rel, int ord, int depth) {
    wchar_t pattern[PATHCAP + 4], subw[PATHCAP];
    char name[400], sub[PATHCAP], native[PATHCAP];
    WIN32_FIND_DATAW fd;
    HANDLE hf;
    _snwprintf(pattern, PATHCAP + 4, L"%s*", dirw);
    pattern[PATHCAP + 3] = 0;
    hf = FindFirstFileW(pattern, &fd);
    if (hf == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == L'.' || utf8_of(fd.cFileName, name, sizeof name) != 0) continue;
        snprintf(sub, sizeof sub, "%s%s%s", rel, rel[0] ? "/" : "", name);
        _snwprintf(subw, PATHCAP, L"%s%s", dirw, fd.cFileName);
        subw[PATHCAP - 1] = 0;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            size_t n = wcslen(subw);
            if (n + 1 < PATHCAP) {
                subw[n] = L'\\';
                subw[n + 1] = 0;
            }
            if (depth < 16) scan_data(subw, sub, ord, depth + 1);
        } else {
            /* The game opens files with its CRT's fopen, which takes the system code page. */
            BOOL lossy = FALSE;
            int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, subw, -1, native, sizeof native, NULL, &lossy);
            if (n <= 0 || lossy || n > 250) {
                bh_host_logf("host: data/%s: its path doesn't fit the game's file names (the code page, 250 bytes): "
                             "left out", sub);
                continue;
            }
            add_datafile(sub, native, ord);
        }
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
}
#else
static void scan_data(const char *dir, const char *rel, int ord, int depth) {
    DIR *d = opendir(dir);
    struct dirent *e;
    char full[PATHCAP], sub[PATHCAP];
    if (d == NULL) return;
    while ((e = readdir(d)) != NULL) {
        struct stat st;
        if (e->d_name[0] == '.') continue;
        snprintf(full, sizeof full, "%s/%s", dir, e->d_name);
        snprintf(sub, sizeof sub, "%s%s%s", rel, rel[0] ? "/" : "", e->d_name);
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 16) scan_data(full, sub, ord, depth + 1);
        } else if (strlen(full) > 250) {
            bh_host_logf("host: data/%s: its path is longer than the game's file names (250 bytes): left out", sub);
        } else {
            add_datafile(sub, full, ord);
        }
    }
    closedir(d);
}
#endif

static int cmp_datafile(const void *a, const void *b) {
    const datafile *x = (const datafile *)a, *y = (const datafile *)b;
    int c = strcmp(x->path, y->path);
    return c != 0 ? c : x->ord - y->ord;
}

/* Scans the enabled plugins' data/ folders, reports the files more than one has, and keeps one entry per
 * path: the last in load order's. */
static void build_overlay(void) {
    int i, j, out = 0, nplugins = 0;
    for (i = 0; i < norder; i++) {
        struct bh_host *h = &hosts[order[i]];
        int before = ndfiles;
        if (h->state != ST_ENABLED) continue;
#ifdef _WIN32
        {
            wchar_t w[PATHCAP + 8];
            _snwprintf(w, PATHCAP + 8, L"%sdata\\", h->dirw);
            w[PATHCAP + 7] = 0;
            scan_data(w, "", i, 0);
        }
#else
        {
            char d[PATHCAP + 8];
            snprintf(d, sizeof d, "%sdata", h->dir);
            scan_data(d, "", i, 0);
        }
#endif
        if (ndfiles > before) {
            nplugins++;
            bh_host_logf("host: %s's data: %d files", h->mf.id, ndfiles - before);
        }
    }
    if (ndfiles == 0) return;
    qsort(dfiles, (size_t)ndfiles, sizeof *dfiles, cmp_datafile);
    for (i = 0; i < ndfiles; i = j) {
        for (j = i + 1; j < ndfiles && strcmp(dfiles[j].path, dfiles[i].path) == 0; j++) {
        }
        if (j - i > 1) {
            char line[600];
            size_t used = 0;
            int k;
            line[0] = '\0';
            for (k = i; k < j; k++) {
                int w = snprintf(line + used, sizeof line - used, "%s%s", k > i ? ", " : "",
                                 hosts[order[dfiles[k].ord]].mf.id);
                if (w < 0 || (size_t)w >= sizeof line - used) break;
                used += (size_t)w;
            }
            bh_host_logf("host: conflict: data/%s is in %s: %s's wins (the last in load order)", dfiles[i].path, line,
                         hosts[order[dfiles[j - 1].ord]].mf.id);
            conflict_reports++;
            for (k = i; k < j - 1; k++) {
                free(dfiles[k].path);
                free(dfiles[k].native);
            }
        }
        dfiles[out++] = dfiles[j - 1];
    }
    noverlay = ndfiles = out;
    bh_host_logf("host: data overlay: %d files from %d plugins replace or add the game's", noverlay, nplugins);
}

/* BH_FILE_TRACE: each file the game asks for (NuFileOpen, NuFileSize, NuFileLoadBuffer), once for the
 * calls one load makes in a row on the main thread. */
static void trace_file(const char *path, const char *native) {
    static char last[PATHCAP];
    if (on_main()) {
        if (strncmp(last, path, sizeof last - 1) == 0) return;
        strncpy(last, path, sizeof last - 1);
    }
    if (native != NULL) {
        bh_host_logf("host: file %s: %s", path, native);
    } else {
        bh_host_logf("host: file %s", path);
    }
}

BH_REALIGN int bh_file_overlay(const char *path, char *out, int cap) {
    char key[PATHCAP];
    int lo = 0, hi = noverlay - 1;
    if (path == NULL) return 0;
    overlay_key(path, key, sizeof key);
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcmp(key, dfiles[mid].path);
        if (c == 0) {
            if (file_trace) trace_file(path, dfiles[mid].native);
            if (out != NULL) {
                size_t n = strlen(dfiles[mid].native);
                if (n + 1 > (size_t)cap) return 0;
                memcpy(out, dfiles[mid].native, n + 1);
            }
            return 1;
        }
        if (c < 0) {
            hi = mid - 1;
        } else {
            lo = mid + 1;
        }
    }
    if (file_trace) trace_file(path, NULL);
    return 0;
}

/* After the plugins' init: who listens where, in dispatch order, and the filters more than one plugin
 * changes (a report: they compose, each seeing the one before). */
static void report_hooks(void) {
    int k, i;
    for (k = 0; k < K_COUNT; k++) {
        char line[700];
        size_t used = 0;
        int n = 0, plugins = 0, last = -1;
        line[0] = '\0';
        for (i = 0; i < nsubs; i++) {
            int w;
            if (subs[i].event != kinds[k].id || hosts[subs[i].host].state != ST_ENABLED) continue;
            w = snprintf(line + used, sizeof line - used, "%s%s (order %d)", n ? ", " : "",
                         hosts[subs[i].host].mf.id, (int)subs[i].order);
            n++;
            if (subs[i].host != last) plugins++; /* close enough: one plugin's subscriptions are adjacent */
            last = subs[i].host;
            if (w < 0 || (size_t)w >= sizeof line - used) break;
            used += (size_t)w;
        }
        if (n == 0) continue;
        bh_host_logf("host: %s: %s", kinds[k].name, line);
        if (kinds[k].filter && plugins > 1) {
            bh_host_logf("host: conflict: %d plugins change the %s's payload: they run in the order above, each "
                         "seeing the one before's changes",
                         plugins, kinds[k].name);
            conflict_reports++;
        }
    }
}

/* ---- loading ---- */

#ifndef _WIN32
/* The game's own architecture, and the Rust target its plugins are built for (sdk/stage.sh TARGET). */
#if defined(__x86_64__)
#define BH_GAME_ARCH "64-bit (x86_64)"
#define BH_PLUGIN_TARGET "x86_64-unknown-linux-gnu"
#define BH_ELF_CLASS 2   /* ELFCLASS64 */
#define BH_ELF_MACHINE 62 /* EM_X86_64 */
#else
#define BH_GAME_ARCH "32-bit (i686)"
#define BH_PLUGIN_TARGET "i686-unknown-linux-gnu"
#define BH_ELF_CLASS 1   /* ELFCLASS32 */
#define BH_ELF_MACHINE 3 /* EM_386 */
#endif

/* After a failed dlopen: what PATH is if it is an ELF file for another architecture than the game's (a
 * 32-bit plugin offered to the 64-bit game, or the other way round), else NULL (not ELF, unreadable, or
 * the game's own: dlerror's reason stands). */
static const char *elf_other_arch(const char *path) {
    static char what[80];
    unsigned char hd[20];
    unsigned int machine;
    FILE *f = fopen(path, "rb");
    size_t n;
    if (f == NULL) return NULL;
    n = fread(hd, 1, sizeof hd, f);
    fclose(f);
    if (n < sizeof hd || memcmp(hd, "\177ELF", 4) != 0) return NULL;
    machine = hd[5] == 2 ? (unsigned int)hd[18] << 8 | hd[19] : (unsigned int)hd[19] << 8 | hd[18]; /* EI_DATA */
    if (hd[4] == BH_ELF_CLASS && machine == BH_ELF_MACHINE) return NULL;
    if (hd[4] == 1 && machine == 3) return "a 32-bit library (i686)";
    if (hd[4] == 2 && machine == 62) return "a 64-bit library (x86_64)";
    snprintf(what, sizeof what, "a library for another machine (ELF class %u, machine %u)", (unsigned int)hd[4],
             machine);
    return what;
}
#endif

static void *open_library(struct bh_host *h, char *err, size_t errcap) {
#ifdef _WIN32
    wchar_t path[PATHCAP + 160], lib[160];
    HMODULE m;
    MultiByteToWideChar(CP_UTF8, 0, h->mf.library, -1, lib, 160);
    _snwprintf(path, PATHCAP + 160, L"%s%s.dll", h->dirw, lib);
    path[PATHCAP + 159] = 0;
    m = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (m == NULL) snprintf(err, errcap, "can't load %s%s.dll (error %lu)", h->dir, h->mf.library, GetLastError());
    return (void *)m;
#else
    char path[PATHCAP + 160], why[PATHCAP + 300];
    const char *e, *lib;
    void *m;
    snprintf(path, sizeof path, "%slib%s.so", h->dir, h->mf.library);
    m = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (m == NULL) {
        e = dlerror();
        snprintf(why, sizeof why, "%s", e != NULL ? e : "unknown error");
        lib = elf_other_arch(path);
        if (lib != NULL) {
            /* A plugin built for the other architecture (docs/plugins.md 4.4): glibc says only "wrong ELF
             * class", so say what it is and what to build. */
            snprintf(err, errcap, "%s is %s, and this game is %s: build the plugin for %s (sdk/stage.sh %s DIR)",
                     path, lib, BH_GAME_ARCH, BH_PLUGIN_TARGET, BH_PLUGIN_TARGET);
        } else {
            snprintf(err, errcap, "can't load %s: %s", path, why);
        }
    }
    return m;
#endif
}

static bh_plugin_entry_fn find_entry(void *lib) {
#ifdef _WIN32
    return (bh_plugin_entry_fn)(void (*)(void))GetProcAddress((HMODULE)lib, BH_PLUGIN_ENTRY_NAME);
#else
    bh_plugin_entry_fn f;
    void *sym = dlsym(lib, BH_PLUGIN_ENTRY_NAME);
    memcpy(&f, &sym, sizeof f);
    return f;
#endif
}

static void load_one(struct bh_host *h) {
    char err[PATHCAP + 300];
    int i;
    void *lib;
    bh_plugin_entry_fn entry;
    const bh_plugin_desc *d;
    fpstate fp;
    int32_t r;

    for (i = 0; i < h->mf.n_requires; i++) {
        int k = find_id(h->mf.requires[i]);
        if (k < 0 || hosts[k].state != ST_ENABLED) {
            h->state = ST_REFUSED;
            bh_host_logf("host: conflict: refused %s: it requires %s, which %s", h->mf.id, h->mf.requires[i],
                         k < 0 ? "isn't installed" : "didn't load");
            conflict_errors++;
            return;
        }
    }
    load_config(h);
    if (!h->mf.has_library) {
        h->state = ST_ENABLED;
        bh_host_logf("host: %s %s: data only", h->mf.id, h->mf.version);
        return;
    }
    lib = open_library(h, err, sizeof err);
    if (lib == NULL) {
        h->state = ST_REFUSED;
        bh_host_logf("host: refused %s: %s", h->mf.id, err);
        return;
    }
    entry = find_entry(lib);
    if (entry == NULL) {
        h->state = ST_REFUSED;
        bh_host_logf("host: refused %s: its library has no %s", h->mf.id, BH_PLUGIN_ENTRY_NAME);
        return;
    }
    fp_save(&fp);
    d = entry();
    fp_restore(&fp, h, BH_PLUGIN_ENTRY_NAME);
    if (d == NULL || d->size < sizeof(bh_plugin_desc)) {
        h->state = ST_REFUSED;
        bh_host_logf("host: refused %s: no descriptor, or one smaller than ABI %u.%u's", h->mf.id, BH_ABI_MAJOR,
                     BH_ABI_MINOR);
        return;
    }
    if (d->abi_major != BH_ABI_MAJOR || d->abi_minor > BH_ABI_MINOR) {
        h->state = ST_REFUSED;
        bh_host_logf("host: refused %s: built for ABI %u.%u, this host is %u.%u", h->mf.id, (unsigned)d->abi_major,
                     (unsigned)d->abi_minor, BH_ABI_MAJOR, BH_ABI_MINOR);
        return;
    }
    if (d->id == NULL || strcmp(d->id, h->mf.id) != 0) {
        h->state = ST_REFUSED;
        bh_host_logf("host: refused %s: its library says it is \"%s\"", h->mf.id, d->id != NULL ? d->id : "(null)");
        return;
    }
    if (d->init == NULL) {
        h->state = ST_REFUSED;
        bh_host_logf("host: refused %s: no init", h->mf.id);
        return;
    }
    h->desc = d;
    h->state = ST_INIT;
    initializing = h;
    fp_save(&fp);
    r = d->init(h, &core);
    fp_restore(&fp, h, "init");
    initializing = NULL;
    if (r != BH_OK) {
        h->state = ST_REFUSED; /* its subscriptions are skipped from now on; shutdown isn't called */
        bh_host_logf("host: refused %s: init returned %d%s", h->mf.id, (int)r, r == BH_ERR_PANIC ? " (a panic)" : "");
        return;
    }
    h->state = ST_ENABLED;
    bh_host_logf("host: loaded %s %s (ABI %u.%u) from %s", h->mf.id, d->version != NULL ? d->version : "?",
                 (unsigned)d->abi_major, (unsigned)d->abi_minor, h->dir);
}

static void shutdown_all(void) {
    int i;
    for (i = norder - 1; i >= 0; i--) {
        struct bh_host *h = &hosts[order[i]];
        fpstate fp;
        if (h->state != ST_ENABLED || h->desc == NULL || h->desc->shutdown == NULL) continue;
        fp_save(&fp);
        h->desc->shutdown(h);
        fp_restore(&fp, h, "shutdown");
        h->state = ST_DISABLED;
    }
    bh_host_logf("host: shut down");
    if (logf != NULL) {
        fclose(logf);
        logf = NULL;
    }
}

static BH_REALIGN void at_exit(void) {
    shutdown_all();
}

static int env_set(const char *name) {
    const char *v = getenv(name);
    return v != NULL && *v != '\0' && strcmp(v, "0") != 0;
}

BH_REALIGN void bh_plugins_load(int argc, char **argv) {
    char roots[2][PATHCAP], user[PATHCAP], logpath[PATHCAP + 16];
    const char *env = getenv("BH_PLUGIN_DIR");
    int nroots = 0, i, j, refused[MAX_PLUGINS], placed;
    char cycle[400];
    static bh_manifest mfs[MAX_PLUGINS];
    int sorted[MAX_PLUGINS], again;

#ifdef _WIN32
    main_thread = GetCurrentThreadId();
    InitializeCriticalSection(&queue_lock);
#else
    main_thread = pthread_self();
#endif
    for (i = 1; i < argc; i++) {
        if (argv[i] != NULL && strcmp(argv[i], "-noplugins") == 0) {
            bh_diag_printf("plugins: -noplugins: none loaded\n");
            return;
        }
    }
    if (env_set("BH_NO_PLUGINS")) {
        bh_diag_printf("plugins: BH_NO_PLUGINS: none loaded\n");
        return;
    }
    user_folder(user, sizeof user, 0);
    if (env != NULL && *env != '\0') {
        absolute(env, roots[nroots++], PATHCAP);
    } else {
        if (user[0] != '\0') snprintf(roots[nroots++], PATHCAP, "%s%cplugins", user, SEP);
        exe_folder(roots[nroots], PATHCAP);
        if (roots[nroots][0] != '\0') {
            size_t n = strlen(roots[nroots]);
            snprintf(roots[nroots] + n, PATHCAP - n, "%cplugins", SEP);
            nroots++;
        }
    }
    for (i = 0; i < nroots; i++) scan(roots[i]);
    if (nhosts == 0) {
        for (i = 0; i < nroots; i++) bh_diag_printf("plugins: none in %s\n", roots[i]);
        return;
    }

    /* Something to report: plugins.log in the user folder, or in BH_PLUGIN_DIR. */
    if (env != NULL && *env != '\0') {
        snprintf(logpath, sizeof logpath, "%s%cplugins.log", roots[0], SEP);
    } else {
        user_folder(user, sizeof user, 1);
        snprintf(logpath, sizeof logpath, "%s%cplugins.log", user, SEP);
    }
#ifdef _WIN32
    {
        wchar_t w[PATHCAP + 16];
        if (MultiByteToWideChar(CP_UTF8, 0, logpath, -1, w, PATHCAP + 16) > 0) logf = _wfopen(w, L"w");
    }
#else
    logf = fopen(logpath, "w");
#endif
    bh_host_logf("host: plugin ABI %u.%u; log %s", BH_ABI_MAJOR, BH_ABI_MINOR, logf != NULL ? logpath : "(stderr only)");
    for (i = 0; i < nroots; i++) bh_host_logf("host: searched %s", roots[i]);
    /* The users' config files: plugin-config/<id>.toml beside plugins.log. */
    {
        char *slash = strrchr(logpath, SEP);
        if (slash != NULL) {
            snprintf(cfgdir, sizeof cfgdir, "%.*s%cplugin-config", (int)(slash - logpath), logpath, SEP);
            bh_host_logf("host: user config files: %s%c<id>.toml", cfgdir, SEP);
        }
    }

    /* Refusals that need no code: the ABI the manifest declares, and incompatible pairs. */
    for (i = 0; i < nhosts; i++) {
        bh_manifest *m = &hosts[i].mf;
        if (m->abi_major != BH_ABI_MAJOR || m->abi_minor > BH_ABI_MINOR) {
            hosts[i].state = ST_REFUSED;
            bh_host_logf("host: conflict: refused %s: its manifest says ABI %u.%u, this host is %u.%u", m->id,
                         m->abi_major, m->abi_minor, BH_ABI_MAJOR, BH_ABI_MINOR);
            conflict_errors++;
        }
    }
    for (i = 0; i < nhosts; i++) {
        for (j = 0; j < hosts[i].mf.n_incompatible; j++) {
            int k = find_id(hosts[i].mf.incompatible[j]);
            if (k >= 0 && k != i && hosts[i].state == ST_FOUND && hosts[k].state != ST_REFUSED) {
                bh_host_logf("host: conflict: refused %s and %s: %s declares them incompatible", hosts[i].mf.id,
                             hosts[k].mf.id, hosts[i].mf.id);
                hosts[i].state = ST_REFUSED;
                hosts[k].state = ST_REFUSED;
                conflict_errors++;
            }
        }
    }

    /* Required plugins that are missing or refused refuse their dependents, transitively. */
    do {
        again = 0;
        for (i = 0; i < nhosts; i++) {
            if (hosts[i].state != ST_FOUND) continue;
            for (j = 0; j < hosts[i].mf.n_requires; j++) {
                int k = find_id(hosts[i].mf.requires[j]);
                if (k < 0 || hosts[k].state == ST_REFUSED) {
                    bh_host_logf("host: conflict: refused %s: it requires %s, which %s", hosts[i].mf.id,
                                 hosts[i].mf.requires[j], k < 0 ? "isn't installed" : "is refused");
                    hosts[i].state = ST_REFUSED;
                    conflict_errors++;
                    again = 1;
                    break;
                }
            }
        }
    } while (again);

    /* The load order, over the plugins still in. */
    {
        int idx[MAX_PLUGINS], n = 0;
        for (i = 0; i < nhosts; i++) {
            if (hosts[i].state == ST_FOUND) {
                idx[n] = i;
                mfs[n++] = hosts[i].mf;
            }
        }
        placed = bh_manifest_sort(mfs, n, sorted, refused, cycle, sizeof cycle);
        for (i = 0; i < n; i++) {
            if (refused[i]) {
                hosts[idx[i]].state = ST_REFUSED;
                bh_host_logf("host: conflict: refused %s: in or after a load-order cycle (%s)", hosts[idx[i]].mf.id,
                             cycle);
                conflict_errors++;
            }
        }
        norder = 0;
        for (i = 0; i < placed; i++) order[norder++] = idx[sorted[i]];
    }
    {
        char line[600];
        size_t used = 0;
        line[0] = '\0';
        for (i = 0; i < norder; i++) {
            int w = snprintf(line + used, sizeof line - used, "%s%s", i ? ", " : "", hosts[order[i]].mf.id);
            if (w < 0 || (size_t)w >= sizeof line - used) break;
            used += (size_t)w;
        }
        bh_host_logf("host: load order: %s", norder ? line : "(none)");
    }
    for (i = 0; i < norder; i++) load_one(&hosts[order[i]]);
    file_trace = env_set("BH_FILE_TRACE");
    build_overlay();
    report_hooks();
    bh_host_logf("host: conflicts: %d refused, %d reported%s", conflict_errors, conflict_reports,
                 conflict_errors + conflict_reports ? " (the lines with \"conflict:\" above)" : "");
    update_live();
    if (bh_live[BH_HP_FRAME]) { /* some plugin is enabled */
        bh_live[BH_HP_GAME_READY] = 1; /* the host's own set-up (bhg_game_ready) runs then */
        atexit(at_exit);
    }
}
