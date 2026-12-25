/* bh_testaids.h: the test aids' seams in the game (docs/running.md, "Test aids"). BH_TEST_CHEATS in the environment
 * turns on some of the original's own debug flags (GenFlagLists' NoPlayerDeath, PermGoldMode, UnlockLevels, AllToa,
 * AutoComplete), for play-testing only: testaids.cpp, in the port builds only (the CMake option BH_TEST_AIDS, on by
 * default, which also defines BH_TEST_AIDS=1 for the game). The matching build (tools/build.py) compiles the files
 * that hold seams too: there BH_TEST_AIDS is undefined, every seam is an empty statement (or, for BH_TEST_AIDS_LIVE,
 * the statement itself) and the preprocessor removes it before cl sees anything, so the matching build's code doesn't
 * change. Fixed arity: MSVC 7.1 has no __VA_ARGS__.
 *
 * Without BH_TEST_CHEATS, or while recording or replaying (BH_REPLAY_RECORD, BH_REPLAY_PLAY: refused), bh_test_cheats
 * and bh_test_saves_null are 0 and the game runs as without the aids. */
#ifndef BH_TESTAIDS_H
#define BH_TESTAIDS_H

#if BH_TEST_AIDS
#ifdef __cplusplus
extern "C" {
#endif

/* Nonzero while BH_TEST_CHEATS's aids are on. Set once, in NuMain (bh_test_aids_start). */
extern int bh_test_cheats;
/* Nonzero while the aids are on without the word `saves`: the saves go to the null device. */
extern int bh_test_saves_null;
extern const char bh_test_null_file[];
void bh_test_aids_start(void);

#ifdef __cplusplus
}
#endif

/* NuMain, after SetOverrides (the command line's flags): reads BH_TEST_CHEATS once and sets the game's flags it
 * names, through GameSystem::SetGenFlag as the command line's SetFlag_NAME does. */
#define BH_TEST_AIDS_START() bh_test_aids_start()
/* saveloadASSave: while the aids are on, the slot's files go to the null device (NUL, /dev/null), as in a replay:
 * nothing a test aid made possible reaches a save. Not with the aid word `saves` (for a private save folder). */
#define BH_TEST_AIDS_SAVE_PATH(path) do { if (bh_test_saves_null) (path) = (char *)bh_test_null_file; } while (0)
/* A statement only while the saves are written (saveloadASSave's new slot folder). */
#define BH_TEST_AIDS_LIVE(stmt) do { if (!bh_test_saves_null) { stmt; } } while (0)
#else
#define BH_TEST_AIDS_START() ((void)0)
#define BH_TEST_AIDS_SAVE_PATH(path) ((void)0)
#define BH_TEST_AIDS_LIVE(stmt) stmt
#endif

#endif
