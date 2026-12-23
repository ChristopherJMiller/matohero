/* loader.c: the plugin host (docs/plugins.md 3, 4.5): finds plugins, reads their manifests, orders them,
 * loads their libraries, gives them the core table and the bh.game and bh.render2d tables, and
 * dispatches the three v0 events, with the panic and FPU guards. Port builds only (BH_PLUGINS=ON).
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
 * to stderr. */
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
#include <sys/stat.h>
#include <unistd.h>
#endif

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
};

struct bh_ctx {
    uint32_t event;
    int live;
    struct bh_host *host;
};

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
static struct bh_ctx ctx_ready, ctx_frame, ctx_render;
static FILE *logf;
static char notice[200];
static float notice_left;

static const char *event_name(uint32_t ev) {
    switch (ev) {
    case BH_EV_GAME_READY: return "game_ready";
    case BH_EV_FRAME: return "frame";
    case BH_EV_RENDER_2D: return "render_2d";
    default: return "?";
    }
}

/* ---- plugins.log ---- */

static void log_line(const char *line) {
    if (logf != NULL) {
        fprintf(logf, "%s\n", line);
        fflush(logf);
    }
    fprintf(stderr, "plugins: %s\n", line);
    fflush(stderr);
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
    if (event < BH_EV_GAME_READY || event > BH_EV_RENDER_2D) return BH_ERR_UNSUPPORTED;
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

/* ---- bh.game v0 ---- */

static int live_ctx(bh_ctx *c) {
    return c == &ctx_ready || c == &ctx_frame || c == &ctx_render ? c->live : 0;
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
    if (c != &ctx_render || !c->live) return BH_ERR_CONTEXT;
    if (text.ptr == NULL && text.len != 0) return BH_ERR_BAD_ARG;
    to_font_text(text, buf, sizeof buf);
    bhg_text(x, y, rgba, buf);
    return BH_OK;
}

static int32_t BH_CALL r2d_rect(bh_ctx *c, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba) {
    if (c != &ctx_render || !c->live) return BH_ERR_CONTEXT;
    if (w < 0 || h < 0) return BH_ERR_BAD_ARG;
    bhg_rect(x, y, w, h, rgba);
    return BH_OK;
}

static const bh_render2d_v0 render2d_v0 = {sizeof(bh_render2d_v0), r2d_text, r2d_rect};

static const void *BH_CALL core_get_interface(bh_host *h, const char *name, uint32_t version) {
    if (!valid_host(h) || name == NULL) return NULL;
    if (version == 0 && strcmp(name, BH_IFACE_GAME) == 0) return &game_v0;
    if (version == 0 && strcmp(name, BH_IFACE_RENDER2D) == 0) return &render2d_v0;
    bh_host_logf("host: %s asked for %s version %u: not in this host", h->mf.id, name, (unsigned)version);
    return NULL;
}

static const bh_core core = {sizeof(bh_core), BH_ABI_MAJOR, BH_ABI_MINOR, core_log, core_subscribe,
                             core_plugin_dir, core_get_interface};

/* ---- dispatch ---- */

static void update_live(void) {
    int i, any = 0;
    unsigned char live[BH_HP_COUNT] = {0, 0, 0};
    for (i = 0; i < norder; i++) {
        if (hosts[order[i]].state == ST_ENABLED) any = 1;
    }
    for (i = 0; i < nsubs; i++) {
        if (hosts[subs[i].host].state != ST_ENABLED) continue;
        if (subs[i].event == BH_EV_GAME_READY) live[BH_HP_GAME_READY] = 1;
        if (subs[i].event == BH_EV_RENDER_2D) live[BH_HP_RENDER_2D] = 1;
    }
    live[BH_HP_FRAME] = (unsigned char)any; /* the host counts frames for bh.game */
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

static void dispatch(uint32_t event, struct bh_ctx *c) {
    int i, changed = 0;
    for (i = 0; i < nsubs; i++) {
        struct bh_host *h = &hosts[subs[i].host];
        fpstate fp;
        int32_t r;
        if (subs[i].event != event || h->state != ST_ENABLED) continue;
        c->event = event;
        c->host = h;
        c->live = 1;
        fp_save(&fp);
        r = subs[i].fn(c, NULL, subs[i].user);
        fp_restore(&fp, h, event_name(event));
        c->live = 0;
        if (r != BH_OK) {
            char why[96], brief[48];
            snprintf(why, sizeof why, "its %s callback returned %d%s", event_name(event), (int)r,
                     r == BH_ERR_PANIC ? " (a panic)" : "");
            if (r == BH_ERR_PANIC) {
                snprintf(brief, sizeof brief, "panic in %s", event_name(event));
            } else {
                snprintf(brief, sizeof brief, "%s returned %d", event_name(event), (int)r);
            }
            disable(h, why, brief);
            changed = 1;
        }
    }
    if (changed) update_live();
}

/* Also the host's own set-up, once, when some plugin is loaded. */
BH_REALIGN void bh_fire_game_ready(void) {
    bhg_game_ready();
    dispatch(BH_EV_GAME_READY, &ctx_ready);
    update_live();
}

BH_REALIGN void bh_fire_frame(void) {
    frame_count++;
    dispatch(BH_EV_FRAME, &ctx_frame);
    /* The safe point: v0 has no deferred writes. */
}

BH_REALIGN void bh_fire_render_2d(void) {
    bhg_render_begin();
    dispatch(BH_EV_RENDER_2D, &ctx_render);
    if (notice_left > 0.0f) {
        bhg_text(16, 448, 0xff6060ffu, notice);
        notice_left -= bhg_frame_time() > 0.0f ? bhg_frame_time() : 1.0f / 30.0f;
        if (notice_left <= 0.0f) update_live();
    }
    bhg_render_end();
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
        bh_host_logf("host: skipped %s: id \"%s\" is already %s", dir, mf.id, hosts[find_id(mf.id)].dir);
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

/* ---- loading ---- */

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
    char path[PATHCAP + 160];
    void *m;
    snprintf(path, sizeof path, "%slib%s.so", h->dir, h->mf.library);
    m = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (m == NULL) snprintf(err, errcap, "can't load %s: %s", path, dlerror());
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
    void *lib;
    bh_plugin_entry_fn entry;
    const bh_plugin_desc *d;
    fpstate fp;
    int32_t r;

    if (!h->mf.has_library) {
        h->state = ST_ENABLED;
        bh_host_logf("host: %s %s: data only (data overlays come in v2: nothing to load)", h->mf.id, h->mf.version);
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
    bh_manifest mfs[MAX_PLUGINS];
    int sorted[MAX_PLUGINS];

    for (i = 1; i < argc; i++) {
        if (argv[i] != NULL && strcmp(argv[i], "-noplugins") == 0) {
            fprintf(stderr, "plugins: -noplugins: none loaded\n");
            return;
        }
    }
    if (env_set("BH_NO_PLUGINS")) {
        fprintf(stderr, "plugins: BH_NO_PLUGINS: none loaded\n");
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
        for (i = 0; i < nroots; i++) fprintf(stderr, "plugins: none in %s\n", roots[i]);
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

    /* Refusals that need no code: the ABI the manifest declares, and incompatible pairs. */
    for (i = 0; i < nhosts; i++) {
        bh_manifest *m = &hosts[i].mf;
        if (m->abi_major != BH_ABI_MAJOR || m->abi_minor > BH_ABI_MINOR) {
            hosts[i].state = ST_REFUSED;
            bh_host_logf("host: refused %s: its manifest says ABI %u.%u, this host is %u.%u", m->id, m->abi_major,
                         m->abi_minor, BH_ABI_MAJOR, BH_ABI_MINOR);
        }
    }
    for (i = 0; i < nhosts; i++) {
        for (j = 0; j < hosts[i].mf.n_incompatible; j++) {
            int k = find_id(hosts[i].mf.incompatible[j]);
            if (k >= 0 && k != i && hosts[i].state == ST_FOUND && hosts[k].state != ST_REFUSED) {
                bh_host_logf("host: refused %s and %s: %s declares them incompatible", hosts[i].mf.id, hosts[k].mf.id,
                             hosts[i].mf.id);
                hosts[i].state = ST_REFUSED;
                hosts[k].state = ST_REFUSED;
            }
        }
    }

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
                bh_host_logf("host: refused %s: in or after a load-order cycle (%s)", hosts[idx[i]].mf.id, cycle);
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
    update_live();
    if (bh_live[BH_HP_FRAME]) { /* some plugin is enabled */
        bh_live[BH_HP_GAME_READY] = 1; /* the host's own set-up (bhg_game_ready) runs then */
        atexit(at_exit);
    }
}
