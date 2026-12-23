/* abi_layout.c: the plugin ABI's layout on i686, stated once by hand (docs/plugins.md 3.2).
 *
 * sdk/check.sh compiles this for i686-unknown-linux-gnu, i686-w64-windows-gnu (clang and mingw-w64 gcc)
 * and i686-pc-windows-msvc (clang-cl's ABI, the game's), and tools/bindgen-sdk.sh --check compares the
 * numbers with bindgen's layout asserts, which rustc checks for each Rust target. A layout change that
 * isn't meant (a major ABI bump) fails all of them. C11 for _Static_assert and _Alignof. */
#include <stddef.h>

#include "bh_plugin.h"

#if !defined(__i386__) && !defined(_M_IX86)
#error "abi_layout.c states the i686 layout"
#endif

#define BH_CHECK_SIZE(type, size, align) \
    _Static_assert(sizeof(type) == (size) && _Alignof(type) == (align), #type ": size or alignment")
#define BH_CHECK_FIELD(type, field, offset) _Static_assert(offsetof(type, field) == (offset), #type "." #field)

BH_CHECK_SIZE(bh_str, 8, 4);
BH_CHECK_FIELD(bh_str, ptr, 0);
BH_CHECK_FIELD(bh_str, len, 4);

BH_CHECK_SIZE(bh_vec3, 12, 4);
BH_CHECK_FIELD(bh_vec3, x, 0);
BH_CHECK_FIELD(bh_vec3, y, 4);
BH_CHECK_FIELD(bh_vec3, z, 8);

BH_CHECK_SIZE(bh_core, 28, 4);
BH_CHECK_FIELD(bh_core, size, 0);
BH_CHECK_FIELD(bh_core, abi_major, 4);
BH_CHECK_FIELD(bh_core, abi_minor, 8);
BH_CHECK_FIELD(bh_core, log, 12);
BH_CHECK_FIELD(bh_core, subscribe, 16);
BH_CHECK_FIELD(bh_core, plugin_dir, 20);
BH_CHECK_FIELD(bh_core, get_interface, 24);

BH_CHECK_SIZE(bh_game_v0, 20, 4);
BH_CHECK_FIELD(bh_game_v0, size, 0);
BH_CHECK_FIELD(bh_game_v0, frame_count, 4);
BH_CHECK_FIELD(bh_game_v0, frame_time, 8);
BH_CHECK_FIELD(bh_game_v0, paused, 12);
BH_CHECK_FIELD(bh_game_v0, level_name, 16);

BH_CHECK_SIZE(bh_render2d_v0, 12, 4);
BH_CHECK_FIELD(bh_render2d_v0, size, 0);
BH_CHECK_FIELD(bh_render2d_v0, text, 4);
BH_CHECK_FIELD(bh_render2d_v0, rect, 8);

BH_CHECK_SIZE(bh_creature_v0, 24, 4);
BH_CHECK_FIELD(bh_creature_v0, size, 0);
BH_CHECK_FIELD(bh_creature_v0, player, 4);
BH_CHECK_FIELD(bh_creature_v0, next, 8);
BH_CHECK_FIELD(bh_creature_v0, position, 12);
BH_CHECK_FIELD(bh_creature_v0, health, 16);
BH_CHECK_FIELD(bh_creature_v0, set_health, 20);

BH_CHECK_SIZE(bh_plugin_desc, 28, 4);
BH_CHECK_FIELD(bh_plugin_desc, size, 0);
BH_CHECK_FIELD(bh_plugin_desc, abi_major, 4);
BH_CHECK_FIELD(bh_plugin_desc, abi_minor, 8);
BH_CHECK_FIELD(bh_plugin_desc, id, 12);
BH_CHECK_FIELD(bh_plugin_desc, version, 16);
BH_CHECK_FIELD(bh_plugin_desc, init, 20);
BH_CHECK_FIELD(bh_plugin_desc, shutdown, 24);

/* Scalars that cross the ABI by value. */
_Static_assert(sizeof(bh_creature) == 4, "bh_creature");
_Static_assert(sizeof(bh_event_fn) == 4 && sizeof(bh_plugin_entry_fn) == 4, "function pointers");
_Static_assert(sizeof(float) == 4, "float");

/* Something to compile into, for compilers that warn on an empty translation unit. */
typedef int bh_abi_layout_checked;
