/* bh_hooks.h: the hook points the game calls (docs/plugins.md 2.6). Fixed arity: MSVC 7.1 has no
 * __VA_ARGS__, and the matching build (tools/build.py) compiles the files that hold hook points too.
 * There BH_PLUGINS is undefined, so every macro is an empty statement and the preprocessor removes it
 * before cl sees anything: the matching build's code doesn't change. The port builds' CMake option
 * BH_PLUGINS=ON defines BH_PLUGINS=1 and links the host (src/plugin/, which tools/build.py skips).
 *
 * With no plugin loaded each hook point is a byte load and an untaken branch, with no argument
 * evaluated: bh_live[] is written only at load and when the plugin set changes, between hook calls. */
#ifndef BH_HOOKS_H
#define BH_HOOKS_H

#if BH_PLUGINS
#ifdef __cplusplus
extern "C" {
#endif

enum { BH_HP_GAME_READY, BH_HP_FRAME, BH_HP_RENDER_2D, BH_HP_COUNT };
extern unsigned char bh_live[BH_HP_COUNT]; /* nonzero while something listens at that point */

void bh_plugins_load(int argc, char **argv); /* NuMain, after SetOverrides */
void bh_fire_game_ready(void);
void bh_fire_frame(void);
void bh_fire_render_2d(void);

#ifdef __cplusplus
}
#endif

#define BH_PLUGINS_LOAD(argc, argv) bh_plugins_load((argc), (argv))
#define BH_HOOK_GAME_READY() do { if (bh_live[BH_HP_GAME_READY]) bh_fire_game_ready(); } while (0)
#define BH_HOOK_FRAME() do { if (bh_live[BH_HP_FRAME]) bh_fire_frame(); } while (0)
#define BH_HOOK_RENDER_2D() do { if (bh_live[BH_HP_RENDER_2D]) bh_fire_render_2d(); } while (0)
#else
#define BH_PLUGINS_LOAD(argc, argv) ((void)0)
#define BH_HOOK_GAME_READY() ((void)0)
#define BH_HOOK_FRAME() ((void)0)
#define BH_HOOK_RENDER_2D() ((void)0)
#endif

#endif
