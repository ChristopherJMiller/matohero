/* bh_hooks.h: the hook points the game calls (docs/plugins.md 2.6). Fixed arity: MSVC 7.1 has no
 * __VA_ARGS__, and the matching build (tools/build.py) compiles the files that hold hook points too.
 * There BH_PLUGINS is undefined, so every macro is an empty statement and the preprocessor removes it
 * before cl sees anything: the matching build's code doesn't change. The port builds' CMake option
 * BH_PLUGINS=ON defines BH_PLUGINS=1 and links the host (src/plugin/, which tools/build.py skips).
 *
 * With no plugin loaded each hook point is a byte load and an untaken branch, with no argument
 * evaluated: bh_live[] is written only at load and when the plugin set changes, between hook calls.
 *
 * The points (docs/plugins.md 2.4):
 *   BH_PLUGINS_LOAD      NuMain, after SetOverrides                                   (main.cpp)
 *   BH_HOOK_GAME_READY   StartGame, before the PlayLevel loop                         (main.cpp)
 *   BH_HOOK_FRAME        MainProcessFrame, before UpdatePauseFlagAtEndOfFrame         (main.cpp)
 *   BH_HOOK_RENDER_2D    MainRender2d, before its NuRndrEndScene                      (main.cpp)
 *   BH_HOOK_LEVEL_START  PlayLevel, after LoadingScreenLoop_New and Game.Reset        (main.cpp)
 *   BH_HOOK_LEVEL_EXIT   PlayLevel, after MainLevelLoop, before Game.ExitLevel        (main.cpp)
 *   BH_FILTER_INPUT      ProcessInputs, after the NuPs2ReadPad loop                   (main.cpp)
 *   BH_HOOK_CREATURE_SPAWNED  CreatureManager::NewCreature, after m_Creatures.Add     (creaturemgr.cpp)
 *   BH_HOOK_CREATURE_REMOVED  CreatureManager::RemoveCreature, before m_Creatures.Unlink
 *   BH_FILTER_DAMAGE     Creature::GenericDamage, at its entry                        (creature.cpp)
 *   BH_HOOK_DAMAGE_APPLIED    Creature::GenericDamage, at its end (the done: label)
 *   BH_HOOK_GUI_REGISTER StartGame, after GUI_AddGameSpecificActions/Queries         (main.cpp)
 *   BH_FILTER_SHOOTABLE_DAMAGE  LevelManager::ShootableDamage, at its entry          (levelmgr.cpp)
 *   the file overlay     NuFileOpen, NuFileSize, NuFileLoadBuffer: #if BH_PLUGINS blocks that call
 *                        bh_file_overlay while bh_live[BH_HP_FILE] is set             (nufile.c)
 * Each sits next to a call or between statements whose float results are stored (2.2). */
#ifndef BH_HOOKS_H
#define BH_HOOKS_H

#if BH_PLUGINS
#ifdef __cplusplus
extern "C" {
#endif

enum {
    BH_HP_GAME_READY,
    BH_HP_FRAME,
    BH_HP_RENDER_2D,
    BH_HP_LEVEL,    /* level_start and level_exit: live whenever a plugin is enabled (the handles) */
    BH_HP_CREATURE, /* creature_spawned and creature_removed: likewise */
    BH_HP_INPUT,
    BH_HP_DAMAGE,         /* GenericDamage's entry: the damage filter, and damage_applied's health before */
    BH_HP_DAMAGE_APPLIED, /* GenericDamage's end */
    BH_HP_GUI,              /* some plugin registered a GUI action or query */
    BH_HP_SHOOTABLE_DAMAGE, /* the shootable damage filter */
    BH_HP_FILE,             /* the overlay has files (any thread: set before the game reads a file) */
    BH_HP_COUNT
};
extern unsigned char bh_live[BH_HP_COUNT]; /* nonzero while something listens at that point */

void bh_plugins_load(int argc, char **argv); /* NuMain, after SetOverrides */
void bh_fire_game_ready(void);
void bh_fire_frame(void);
void bh_fire_render_2d(void);
void bh_fire_level_start(void);
void bh_fire_level_exit(void);
/* pads: the game's NUPAD *jpad[2]; counts: ProcessInputs' NumPadInputs[2] */
void bh_filter_input(void *pads, int *counts);
/* creature: a Creature * */
void bh_fire_creature_spawned(void *creature);
void bh_fire_creature_removed(void *creature);
/* victim: the Creature * (this); aggressor: the TargetInfo * or NULL. Nonzero: cancelled. */
int bh_filter_damage(void *victim, int *damage, int *type, void *aggressor);
void bh_fire_damage_applied(void *victim, int damage, int type, void *aggressor, int killed);
void bh_fire_gui_register(void); /* theGuiMaker exists; its data isn't loaded yet */
/* shootable: the SHOOTABLE *; aggressor: the TargetInfo * or NULL. Nonzero: cancelled. */
int bh_filter_shootable_damage(void *shootable, int *damage, int *type, void *aggressor);
/* The file overlay (docs/plugins.md 6): if a plugin's data/ folder has the game's relative path, writes the
 * file's native path into out (cap bytes) and returns nonzero. Any thread; reads a table made at load. */
int bh_file_overlay(const char *path, char *out, int cap);

#ifdef __cplusplus
}
#endif

#define BH_PLUGINS_LOAD(argc, argv) bh_plugins_load((argc), (argv))
#define BH_HOOK_GAME_READY() do { if (bh_live[BH_HP_GAME_READY]) bh_fire_game_ready(); } while (0)
#define BH_HOOK_FRAME() do { if (bh_live[BH_HP_FRAME]) bh_fire_frame(); } while (0)
#define BH_HOOK_RENDER_2D() do { if (bh_live[BH_HP_RENDER_2D]) bh_fire_render_2d(); } while (0)
#define BH_HOOK_LEVEL_START() do { if (bh_live[BH_HP_LEVEL]) bh_fire_level_start(); } while (0)
#define BH_HOOK_LEVEL_EXIT() do { if (bh_live[BH_HP_LEVEL]) bh_fire_level_exit(); } while (0)
#define BH_FILTER_INPUT(pads, counts) \
    do { if (bh_live[BH_HP_INPUT]) bh_filter_input((void *)(pads), (counts)); } while (0)
#define BH_HOOK_CREATURE_SPAWNED(cr) \
    do { if (bh_live[BH_HP_CREATURE]) bh_fire_creature_spawned((void *)(cr)); } while (0)
#define BH_HOOK_CREATURE_REMOVED(cr) \
    do { if (bh_live[BH_HP_CREATURE]) bh_fire_creature_removed((void *)(cr)); } while (0)
#define BH_FILTER_DAMAGE(victim, damage, type, aggressor, on_cancel) \
    do { \
        if (bh_live[BH_HP_DAMAGE] && bh_filter_damage((void *)(victim), (damage), (type), (void *)(aggressor))) { \
            on_cancel; \
        } \
    } while (0)
#define BH_HOOK_DAMAGE_APPLIED(victim, damage, type, aggressor, killed) \
    do { \
        if (bh_live[BH_HP_DAMAGE_APPLIED]) \
            bh_fire_damage_applied((void *)(victim), (damage), (type), (void *)(aggressor), (killed)); \
    } while (0)
#define BH_HOOK_GUI_REGISTER() do { if (bh_live[BH_HP_GUI]) bh_fire_gui_register(); } while (0)
#define BH_FILTER_SHOOTABLE_DAMAGE(shootable, damage, type, aggressor, on_cancel) \
    do { \
        if (bh_live[BH_HP_SHOOTABLE_DAMAGE] && \
            bh_filter_shootable_damage((void *)(shootable), (damage), (type), (void *)(aggressor))) { \
            on_cancel; \
        } \
    } while (0)
#else
#define BH_PLUGINS_LOAD(argc, argv) ((void)0)
#define BH_HOOK_GAME_READY() ((void)0)
#define BH_HOOK_FRAME() ((void)0)
#define BH_HOOK_RENDER_2D() ((void)0)
#define BH_HOOK_LEVEL_START() ((void)0)
#define BH_HOOK_LEVEL_EXIT() ((void)0)
#define BH_FILTER_INPUT(pads, counts) ((void)0)
#define BH_HOOK_CREATURE_SPAWNED(cr) ((void)0)
#define BH_HOOK_CREATURE_REMOVED(cr) ((void)0)
#define BH_FILTER_DAMAGE(victim, damage, type, aggressor, on_cancel) ((void)0)
#define BH_HOOK_DAMAGE_APPLIED(victim, damage, type, aggressor, killed) ((void)0)
#define BH_HOOK_GUI_REGISTER() ((void)0)
#define BH_FILTER_SHOOTABLE_DAMAGE(shootable, damage, type, aggressor, on_cancel) ((void)0)
#endif

#endif
