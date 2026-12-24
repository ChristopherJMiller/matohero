/* bh_plugin.h: the BIONICLE Heroes plugin ABI, version 0.3 (docs/plugins.md, section 3).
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
#define BH_ABI_MINOR 3u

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
#define BH_ERR_NOT_FOUND (-6)   /* ABI 0.2: no such key (bh_core.config_get) */

/* Log levels for bh_core.log. */
#define BH_LOG_ERROR 1u
#define BH_LOG_WARN 2u
#define BH_LOG_INFO 3u
#define BH_LOG_DEBUG 4u

/* Events. Every subscriber runs, in order (lower order first, then load order, then subscription
 * order); an event's payload is read only. */
#define BH_EV_GAME_READY 1u /* once, after the GUI data and the title screen load (StartGame). Payload NULL */
#define BH_EV_FRAME 2u      /* each frame, after the game's logic (MainProcessFrame); the safe point,
                             * where the host applies deferred writes, follows it. Payload NULL */
#define BH_EV_RENDER_2D 3u  /* each frame, in the 2D scene after the GUI (MainRender2d); bh.render2d
                             * works only here. Payload NULL */
/* ABI 0.2 */
#define BH_EV_LEVEL_START 4u /* a level has loaded and reset, before its first frame (PlayLevel); the front
                              * end (title and hub) is a level too. Payload NULL; level_name names it */
#define BH_EV_LEVEL_EXIT 5u  /* after a level's last frame, before it unloads (PlayLevel). Payload NULL.
                              * Every creature and shootable handle goes stale when it returns */
#define BH_EV_CREATURE_SPAWNED 6u /* a creature joined the level (CreatureManager::NewCreature). Payload
                                   * bh_creature_event. The game sets its position and script just after,
                                   * so read those on the next frame */
#define BH_EV_CREATURE_REMOVED 7u /* a creature is leaving the level (CreatureManager::RemoveCreature): it
                                   * is still readable during the event and stale after it. Payload
                                   * bh_creature_event. Creatures still there at level exit get no event:
                                   * level_exit ends them all */
#define BH_EV_DAMAGE_APPLIED 8u /* a creature or the player lost health to a hit (Creature::GenericDamage,
                                 * at its end). Payload bh_damage_applied */

/* Filters (ABI 0.2): subscribed with bh_core.subscribe like events, but the payload is a struct the host
 * owns for the call and the subscriber may change (cast the const away). Subscribers run in order, each
 * seeing the previous one's changes, and every one runs, even after a cancel; the game then acts on the
 * final payload. */
#define BH_FL_DAMAGE 0x101u /* a hit, before the game applies it (Creature::GenericDamage, at its entry).
                             * Payload bh_damage */
#define BH_FL_INPUT 0x102u  /* the pads, after the game reads them and before it uses them
                             * (ProcessInputs, after the NuPs2ReadPad loop). Payload bh_input */
/* ABI 0.3 */
#define BH_FL_SHOOTABLE_DAMAGE 0x103u /* a hit on a shootable (a breakable or switchable level object),
                                       * before the game applies it (LevelManager::ShootableDamage, at its
                                       * entry). Payload bh_shootable_damage */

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
    /* ABI 0.2. A value from the plugin's configuration: the keys of plugins/<id>/config.toml (the
     * plugin's defaults), overridden by those of the user's plugin-config/<id>.toml (next to
     * plugins.log). key: a TOML key, dotted for a table's ("display.colour"). On BH_OK, *type (if not
     * NULL) is a BH_CFG_* constant and *value the value's text: a string's contents, or an integer's,
     * float's or boolean's literal as written. Valid until shutdown. BH_ERR_NOT_FOUND if no file sets
     * the key. Any thread. */
    int32_t(BH_CALL *config_get)(bh_host *host, bh_str key, uint32_t *type, bh_str *value);
} bh_core;

/* bh_core.config_get's value types. */
#define BH_CFG_STRING 1u
#define BH_CFG_INTEGER 2u
#define BH_CFG_FLOAT 3u
#define BH_CFG_BOOLEAN 4u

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

/* "bh.creature" version 0 (ABI 0.2; 0.1's host had none). Creatures are the game's pool (47 slots) and
 * the player (slot 47), all main thread only. A handle is a slot in bits 0-11 and a generation in bits
 * 12-31, 0 meaning none. The host bumps a slot's generation when a creature arrives in it and when it
 * goes, and every slot's at level exit, so a kept handle goes stale (BH_ERR_STALE) and never names the
 * slot's next creature. Health is the game's: 0 to max_health (the player's is its PlayerHealth). */
#define BH_IFACE_CREATURE "bh.creature"
typedef uint32_t bh_creature;
#define BH_HANDLE_SLOT_BITS 12u
typedef struct bh_creature_v0 {
    uint32_t size;
    bh_creature(BH_CALL *player)(bh_ctx *ctx); /* 0 if none */
    /* Iterates the live creatures in slot order, the player last: the next after prev (0 starts), 0 at
     * the end. */
    bh_creature(BH_CALL *next)(bh_ctx *ctx, bh_creature prev);
    int32_t(BH_CALL *position)(bh_ctx *ctx, bh_creature c, bh_vec3 *out);
    int32_t(BH_CALL *health)(bh_ctx *ctx, bh_creature c, int32_t *out);
    /* Deferred: checked now, applied at the safe point after BH_EV_FRAME, so reads return the old
     * value until then. The game clamps it to 1..max_health: setting health never kills. */
    int32_t(BH_CALL *set_health)(bh_ctx *ctx, bh_creature c, int32_t health);
    /* ABI 0.2 */
    int32_t(BH_CALL *max_health)(bh_ctx *ctx, bh_creature c, int32_t *out);
    /* The creature type's name (its creature data's), UTF-8, into buf: writes
     * min(length, cap) bytes, no NUL. Returns the full length, or 0 if the handle is stale. */
    uint32_t(BH_CALL *name)(bh_ctx *ctx, bh_creature c, char *buf, uint32_t cap);
} bh_creature_v0;

/* BH_EV_CREATURE_SPAWNED and BH_EV_CREATURE_REMOVED. */
typedef struct bh_creature_event {
    uint32_t size;
    bh_creature creature;
} bh_creature_event;

/* BH_FL_DAMAGE: a hit as Creature::GenericDamage gets it, after the x4 damage cheat and before the
 * game's multipliers (elemental, sub-target and, for the player, the Toa's strength) and its
 * invulnerability check. Only creature damage passes here: the player's falls, traps and shootables'
 * contact damage set its health directly and don't. */
typedef struct bh_damage {
    uint32_t size;
    bh_creature victim;
    bh_creature aggressor; /* the creature behind the hit; 0 if none, or not a creature */
    int32_t amount;        /* in/out */
    uint32_t type;         /* in/out: the game's damage-type bits (BH_DMG_*) */
    int32_t cancel;        /* in/out: nonzero after the chain, the game skips the hit entirely */
} bh_damage;

/* Some of bh_damage.type's bits (GenericDamage): bits 0-6 are elements, each with a multiplier per
 * creature type. */
#define BH_DMG_ELEMENTS 0x7fu
#define BH_DMG_GOLD 0x80u           /* passes invulnerability; only hurts what gold can */
#define BH_DMG_PLAYER_ONLY 0x20000u /* skipped unless the victim is the player */
#define BH_DMG_NOT_PLAYER 0x40000u  /* skipped if the victim is the player */

/* BH_EV_DAMAGE_APPLIED: a hit that got through (amount > 0). */
typedef struct bh_damage_applied {
    uint32_t size;
    bh_creature victim;
    bh_creature aggressor; /* as in bh_damage */
    int32_t amount;        /* after the game's multipliers; for the player, before the Toa's strength */
    uint32_t type;
    int32_t health_before;
    int32_t health_after;
    int32_t killed; /* nonzero if this hit killed the victim */
} bh_damage_applied;

/* BH_FL_INPUT: one pad as the game read it this frame. */
typedef struct bh_pad {
    int32_t valid;     /* nonzero if a pad is there (read only) */
    uint32_t buttons;  /* in/out: held, as BH_PAD_* bits */
    uint32_t pressed;  /* in/out: went down this frame */
    uint32_t released; /* in/out: went up this frame */
    /* in/out: the sticks, 0-255 with 128 the centre; x to the right, y down. */
    uint8_t lx;
    uint8_t ly;
    uint8_t rx;
    uint8_t ry;
} bh_pad;

/* The pads: buttons are the PS2's bits, whatever the device (the PC's input runtime maps keys and
 * pads onto them); the mouse's look and aim don't pass here. If a subscriber changes buttons, the
 * host works out pressed and released from them and the buttons the game got the frame before;
 * otherwise it keeps theirs. */
typedef struct bh_input {
    uint32_t size;
    uint32_t count; /* pads in use: 2 */
    bh_pad pads[2];
} bh_input;

#define BH_PAD_L2 0x0001u
#define BH_PAD_R2 0x0002u
#define BH_PAD_L1 0x0004u
#define BH_PAD_R1 0x0008u
#define BH_PAD_TRIANGLE 0x0010u
#define BH_PAD_CIRCLE 0x0020u
#define BH_PAD_CROSS 0x0040u
#define BH_PAD_SQUARE 0x0080u
#define BH_PAD_SELECT 0x0100u
#define BH_PAD_L3 0x0200u
#define BH_PAD_R3 0x0400u
#define BH_PAD_START 0x0800u
#define BH_PAD_UP 0x1000u
#define BH_PAD_RIGHT 0x2000u
#define BH_PAD_DOWN 0x4000u
#define BH_PAD_LEFT 0x8000u

/* ---- ABI 0.3: the game's registries and level things ---- */

/* A shootable: one of the level's breakable or switchable objects (crates, walls, switches, the hub's
 * portals), as LevelManager's table holds them. A handle like bh_creature's: slot (the table index) in bits
 * 0-11, generation in bits 12-31, 0 meaning none. Every shootable handle goes stale at level exit. */
typedef uint32_t bh_shootable;

/* BH_FL_SHOOTABLE_DAMAGE: a hit on a shootable as LevelManager::ShootableDamage gets it, before the game
 * checks the shootable's vulnerabilities. A cancel makes the game ignore the hit. */
typedef struct bh_shootable_damage {
    uint32_t size;
    bh_shootable shootable;
    bh_creature aggressor; /* the creature behind the hit; 0 if none, or not a creature */
    int32_t amount;        /* in/out */
    uint32_t type;         /* in/out: the damage-type bits (BH_DMG_*) */
    int32_t cancel;        /* in/out */
} bh_shootable_damage;

/* bh_level_v0.shootable_state */
typedef struct bh_shootable_state {
    uint32_t size;
    int32_t hits;      /* hits left before it breaks or switches */
    int32_t active;    /* nonzero while it can be hit */
    int32_t triggered; /* nonzero once it has gone off */
    int32_t room;      /* its room id, or -1 */
} bh_shootable_state;

/* bh_level_v0.puzzle_state: a puzzle is one of the level's named sequences of steps (what switches,
 * rebuilds and doors drive), by name. */
typedef struct bh_puzzle_state {
    uint32_t size;
    int32_t progress; /* steps done */
    int32_t segments; /* steps in all */
    int32_t complete; /* nonzero once complete */
    int32_t room;     /* its room id, or -1 */
} bh_puzzle_state;

/* "bh.level" version 0 (ABI 0.3): the current level's named things. Names are matched as the game matches
 * them (ASCII, without regard to case). Main thread only, from level_start to level_exit; between levels
 * the finds return 0 and the rest BH_ERR_STALE or BH_ERR_NOT_FOUND. */
#define BH_IFACE_LEVEL "bh.level"
typedef struct bh_level_v0 {
    uint32_t size;
    /* A creature the level's AI names (CreatureManager::FindNamedCreature), or 0. */
    bh_creature(BH_CALL *find_creature)(bh_ctx *ctx, bh_str name);
    /* A shootable by its name (LevelManager::FindShootableByName), or 0. */
    bh_shootable(BH_CALL *find_shootable)(bh_ctx *ctx, bh_str name);
    /* Iterates the level's shootables in table order: the next after prev (0 starts), 0 at the end. */
    bh_shootable(BH_CALL *next_shootable)(bh_ctx *ctx, bh_shootable prev);
    /* Its name into buf: writes min(length, cap) bytes, no NUL. Returns the full length, 0 if stale. */
    uint32_t(BH_CALL *shootable_name)(bh_ctx *ctx, bh_shootable s, char *buf, uint32_t cap);
    int32_t(BH_CALL *shootable_position)(bh_ctx *ctx, bh_shootable s, bh_vec3 *out);
    /* out->size must be set by the caller (the host fills in what both know). */
    int32_t(BH_CALL *shootable_state)(bh_ctx *ctx, bh_shootable s, bh_shootable_state *out);
    /* A puzzle by name (LevelManager::FindPuzzleByName). BH_ERR_NOT_FOUND if the level has none of that
     * name. out->size as for shootable_state. */
    int32_t(BH_CALL *puzzle_state)(bh_ctx *ctx, bh_str name, bh_puzzle_state *out);
} bh_level_v0;

/* A GUI action's call (bh_gui_v0.register_action): a .gui script names the action in a button's Action
 * or a window's OnActivate, OnProcess, OnSelected (...) line, and the game calls it. Payload for the
 * callback, read only. */
#define BH_GUIP_NONE 0u   /* no parameter */
#define BH_GUIP_INT 1u    /* a number, -65536 to 65535 but not 0 (param_int). The game keeps a number where
                           * it keeps a pointer, so a script must not pass a bigger one */
#define BH_GUIP_TEXT 2u   /* a word that names no window or icon (param_text): a button's Action's word, or
                           * the string-table text an OnActivate (...) line's name looks up */
#define BH_GUIP_WINDOW 3u /* a window of the GUI (param_text: its name) */
#define BH_GUIP_ICON 4u   /* an icon of the GUI (param_text: its name) */
typedef struct bh_gui_action {
    uint32_t size;
    bh_str name;         /* the action's name, in lower case */
    bh_str caller;       /* the calling window's name; empty if it has none */
    uint32_t param_kind; /* BH_GUIP_* */
    int32_t param_int;
    bh_str param_text;
} bh_gui_action;

/* What a GUI query is asked for: the script's line that names it (Text ? name, State ? name, ...), the
 * game's QUERYTYPE. BH_GUIQ_OTHER: a use the host can't answer (a list's, an icon's, a style's). */
#define BH_GUIQ_TEXT 0u
#define BH_GUIQ_POSX 2u
#define BH_GUIQ_POSY 3u
#define BH_GUIQ_WIDTH 4u
#define BH_GUIQ_HEIGHT 5u
#define BH_GUIQ_Z 6u
#define BH_GUIQ_ALPHA 7u
#define BH_GUIQ_ANGLE 8u
#define BH_GUIQ_STATE 9u
#define BH_GUIQ_OTHER 0xffffffffu
/* A GUI query's call (bh_gui_v0.register_query): the game asks for a value each time it draws or updates
 * the window. The callback answers by setting answered and the field for type; if it doesn't, the game
 * gets nothing and the window keeps what it had. */
typedef struct bh_gui_query {
    uint32_t size;
    bh_str name;    /* the query's name, in lower case */
    bh_str caller;  /* the window that asks; empty if it has none */
    uint32_t type;  /* BH_GUIQ_* */
    int32_t param;  /* the number after the query's name in the script, or 0 */
    int32_t answered;  /* out: nonzero if the callback answered */
    int32_t int_value; /* out, BH_GUIQ_STATE: nonzero for enabled (or selected), 0 for disabled */
    float float_value; /* out, BH_GUIQ_POSX ... BH_GUIQ_ANGLE: in the GUI's units (640x480) */
    char *text;        /* BH_GUIQ_TEXT: the host's buffer for the answer, UTF-8, no NUL needed */
    uint32_t text_cap; /* its size in bytes */
    uint32_t text_len; /* out: the bytes written (more than text_cap counts as text_cap) */
} bh_gui_query;

/* "bh.gui" version 0 (ABI 0.3): GUI actions and queries a plugin adds for .gui scripts (the data a mod
 * replaces, docs/plugins.md 6). Names are ASCII ([a-z0-9_], matched without regard to case, as the
 * game's). The host adds them to the game's lists when it makes its GUI, after every plugin's init and
 * before the GUI data loads (the script finds actions and queries by name as it loads): a name the game
 * already has is refused then (plugins.log says so; overriding the game's is for later), and when two
 * plugins register one name the later in load order has it (a conflict line). The callbacks are
 * bh_event_fn's, main thread, with payload bh_gui_action or bh_gui_query; a failing one disables its
 * plugin, and its actions and queries then do nothing. */
#define BH_IFACE_GUI "bh.gui"
typedef struct bh_gui_v0 {
    uint32_t size;
    /* Only during init (else BH_ERR_CONTEXT). BH_ERR_BAD_ARG for a NULL fn or a name that isn't [a-z0-9_]
     * (upper case is folded) or is already this plugin's, BH_ERR_UNSUPPORTED past the host's limit (64
     * actions and 64 queries, over all plugins). */
    int32_t(BH_CALL *register_action)(bh_host *host, bh_str name, bh_event_fn fn, void *user);
    int32_t(BH_CALL *register_query)(bh_host *host, bh_str name, bh_event_fn fn, void *user);
} bh_gui_v0;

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
