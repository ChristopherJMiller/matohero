/* testaids.cpp: BH_TEST_CHEATS, the test aids (docs/running.md, "Test aids"; bh_testaids.h). Port builds only
 * (CMake option BH_TEST_AIDS; tools/build.py never compiles port/), with the game's flags and include path.
 *
 * Each aid is one of the original's own debug flags (GenFlagLists, src/stubs/0x601660.cpp), set once at start the
 * way the original's command line sets them (SetOverrides: an argument SetFlag_NAME, or a bare NAME, calls
 * GameSystem::SetGenFlag(NAME, 1)); the game's own code then does the rest, HUD included. The original's other ways
 * to set them: its debug menu (EdGameFlagsCreate's "Game Flags", with GameDebug on), the pause GUI's
 * ToggleGodMode/GiveAllToa actions (no shipped GUI script uses them), and for some the loading screen's pad
 * combination (ProcessBuildInfoStage, which needs DAT_006518f4: a save whose preferences carry the cheat bits).
 *
 * Refused while recording or replaying (BH_REPLAY_RECORD, BH_REPLAY_PLAY): a recording is of the game as it plays.
 * While the aids are on, saves go to the null device (BH_TEST_AIDS_SAVE_PATH in saveloadASSave): the flags are not
 * in a save, but what they let a tester do (a level finished in god mode, the hub's unlock cutscenes marked as
 * played under UnlockLevels) would be. The word `saves`, not an aid itself, lets the saves be written as normal
 * with the aids on: for a test of the saves themselves (a level's end, then Load Game), in a private save folder
 * only (playgame --saves DIR).
 *
 * finish (AutoComplete) is the way to test that save: the original's own debug flag that finishes each level 2 s
 * into it through the same code as the level's end trigger (LevelManager::LevelComplete returns 1 for the flag
 * LevelComplete, which GameSystem::Process sets while AutoComplete is on), so the level-complete screen, the stats
 * and the autosave run as in a real finish; only the end cutscene a level's script may play is left out. */
extern "C" {
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
}

#include "gamesys.h"
#include "bh_testaids.h"
#include "../diag/bh_diag.h"

extern "C" {
int bh_test_cheats;
int bh_test_saves_null;
#if defined(_WIN32)
const char bh_test_null_file[] = "NUL";
#else
const char bh_test_null_file[] = "/dev/null";
#endif
}

struct TestAid {
    const char *name; /* BH_TEST_CHEATS's word */
    const char *flag; /* the game's flag (GenFlagLists' name) */
    const char *what;
};

static const TestAid aids[] = {
    {"invincible", "NoPlayerDeath",
     "no Toa dies: a hit that would take the health to 0 fills it again (FPSPlayer::SetHealth; the debug "
     "GUI's GOD MODE); hits still take health"},
    {"hero", "PermGoldMode",
     "hero mode all the time, in the hub too: no hit takes health (ProcessGoldMode keeps the invulnerability "
     "time up), the Toa is gold and builds the gold constructions"},
    {"unlock", "UnlockLevels",
     "every level counts as unlocked (Profile::GetLevelUnlocked): the hub's zones open, their unlock cutscenes play"},
    {"alltoa", "AllToa", "all six Toa from a level's start (FPSPlayer::Process), and the Piraka unlocked"},
    {"finish", "AutoComplete",
     "every level finishes by itself 2 s into it (GameSystem::Process sets the LevelComplete flag, as the debug "
     "menu's does; after a cinematic that is playing): the game's own finish runs (FPSPlayer::ProcessCheckpoints: "
     "the ranking, the level-complete screen and stats, the autosave); not in the hub"},
};
#define NUM_AIDS ((int)(sizeof(aids) / sizeof(aids[0])))

static int same_word(const char *a, const char *b, size_t n) {
    size_t i;

    for (i = 0; i < n; i++) {
        char x = a[i], y = b[i];

        if (x >= 'A' && x <= 'Z') {
            x = (char)(x - 'A' + 'a');
        }
        if (y >= 'A' && y <= 'Z') {
            y = (char)(y - 'A' + 'a');
        }
        if (x != y || y == '\0') {
            return 0;
        }
    }
    return b[n] == '\0';
}

/* The word that lets the saves be written while the aids are on; not an aid (it sets no flag). */
static const char saves_word[] = "saves";

static const char *set_env(const char *name) {
    const char *v = getenv(name);

    return v != NULL && *v != '\0' ? v : NULL;
}

extern "C" void bh_test_aids_start(void) {
    const char *list = set_env("BH_TEST_CHEATS");
    const char *p;
    int on[NUM_AIDS];
    int i, any = 0, saves = 0;

    if (list == NULL || strcmp(list, "0") == 0) {
        return;
    }
    if (set_env("BH_REPLAY_RECORD") != NULL || set_env("BH_REPLAY_PLAY") != NULL) {
        bh_diag_printf("bh-test-cheats: BH_TEST_CHEATS=%s refused: %s is set, and recordings and replays run without "
                "test aids (the game runs as without it)\n", list,
                set_env("BH_REPLAY_RECORD") != NULL ? "BH_REPLAY_RECORD" : "BH_REPLAY_PLAY");
        return;
    }
    memset(on, 0, sizeof(on));
    for (p = list; *p != '\0';) {
        size_t n = strcspn(p, ", \t");

        if (n != 0) {
            for (i = 0; i < NUM_AIDS && !same_word(p, aids[i].name, n); i++) {
            }
            if (i < NUM_AIDS) {
                on[i] = 1;
            } else if (same_word(p, saves_word, n)) {
                saves = 1;
            } else {
                bh_diag_printf("bh-test-cheats: unknown test aid \"%.*s\" in BH_TEST_CHEATS, left out (the aids: ",
                        (int)n, p);
                for (i = 0; i < NUM_AIDS; i++) {
                    bh_diag_printf("%s, ", aids[i].name);
                }
                bh_diag_printf("and %s to write the saves)\n", saves_word);
            }
        }
        p += n;
        if (*p != '\0') {
            p++;
        }
    }
    for (i = 0; i < NUM_AIDS; i++) {
        if (on[i] && Game.SetGenFlag((char *)aids[i].flag, 1)) {
            if (!any) {
                bh_diag_printf("bh-test-cheats: test aids on, for testing only (BH_TEST_CHEATS=%s):\n", list);
            }
            any = 1;
            bh_diag_printf("bh-test-cheats:   %s: the game's %s flag: %s\n", aids[i].name, aids[i].flag, aids[i].what);
        }
    }
    if (any) {
        bh_test_cheats = 1;
        if (saves) {
            bh_diag_printf("bh-test-cheats: saves: the game writes its saves as normal, with progress made with the "
                    "aids: use a private save folder only (playgame --saves DIR)\n");
        } else {
            bh_test_saves_null = 1;
            bh_diag_printf("bh-test-cheats: saves go to the null device while the aids are on (saves are read, never "
                    "written; the word %s writes them)\n", saves_word);
        }
    } else if (saves) {
        bh_diag_printf("bh-test-cheats: %s in BH_TEST_CHEATS=%s without an aid changes nothing\n", saves_word, list);
    }
}
