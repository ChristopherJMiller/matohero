#include "soundmgr.h"
#include "gamesys.h"
#include "levelmgr.h"
#include "player.h"
#include "profile.h"
#include "credits.h"
#include "support.h"
#include "creature.h"
#include "cutscn.h"
#include "lev.h"
#include "nuvec.h"
#include <string.h>

extern "C" {
#include "gamelib/audio.h"
#include "nusound.h"
#include "folded.h"
#include "nustring.h"
#include "numem.h"
#include "nulang.h"
#include "gui/gamemenu/apimenu.h"
}
extern VARIPTR *DAT_0064ecd0;
extern unsigned int DAT_0064eccc;

extern FPSPlayer *DAT_00652cbc;
extern char *DAT_006509e8;
extern int *DAT_0064dc44;
extern float FRAMETIME;
extern RadarManager *theRadar;
extern CutSceneManager *theCutSceneManager;
extern LevelManager *DAT_006517c0;
extern int DAT_00648c40; /* the Credits (an int placeholder) */
extern float DAT_0065173c;
extern float DAT_0069a9e8;
extern float CALCPOW_0_3f;
extern NUPAD *jpad[2];
extern "C" int PCSoundSetOptionD14(int mode);

#define CURLEV ((leveldata_s *)DAT_006509e8)

/* game/soundmgr.cpp (PS2: Bionicle.ps2/soundmgr.cpp, PC 0x4a0a30-0x4a1600): the manager's
 * members; the SFX table builders (0x4a10b0-0x4a1480) are not decompiled yet. */

/* The streams the CFG's MUSIC lines name (0x14-byte entries, ended by a null name). */
// GLOBAL: BIONICLE 0x69a84c
NUSOUND_FILENAME_INFO *SoundStreamTable;

/* The streams the game starts with (a left/right pair per piece; InitHardwareSFX copies them
 * into SoundStreamTable). */
// GLOBAL: BIONICLE 0x605c50
static NUSOUND_FILENAME_INFO DefaultSoundStreams[327] = {
    // STRING: BIONICLE 0x5d864c
    {"Audio\\_Music\\Titles_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8634
    {"Audio\\_Music\\Titles_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d861c
    {"Audio\\_Music\\Hub_day_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8604
    {"Audio\\_Music\\Hub_day_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d85e8
    {"Audio\\_Music\\Hub_night_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d85cc
    {"Audio\\_Music\\Hub_night_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d85b0
    {"Audio\\_Music\\Gold_mode_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8594
    {"Audio\\_Music\\Gold_mode_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8578
    {"Audio\\_Music\\Water1_hi_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d855c
    {"Audio\\_Music\\Water1_hi_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8540
    {"Audio\\_Music\\Desert_hi_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8524
    {"Audio\\_Music\\Desert_hi_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8504
    {"Audio\\_Music\\Stronghold_hi_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d84e4
    {"Audio\\_Music\\Stronghold_hi_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d84c8
    {"Audio\\_Music\\Jungle_hi_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d84ac
    {"Audio\\_Music\\Jungle_hi_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8490
    {"Audio\\_Music\\Volcano_hi_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8474
    {"Audio\\_Music\\Volcano_hi_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8458
    {"Audio\\_Music\\Mountain_hi_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d843c
    {"Audio\\_Music\\Mountain_hi_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8420
    {"Audio\\_Music\\Water1_lo_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8404
    {"Audio\\_Music\\Water1_lo_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d83e8
    {"Audio\\_Music\\Desert_lo_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d83cc
    {"Audio\\_Music\\Desert_lo_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d83ac
    {"Audio\\_Music\\Stronghold_lo_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d838c
    {"Audio\\_Music\\Stronghold_lo_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8370
    {"Audio\\_Music\\Jungle_lo_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8354
    {"Audio\\_Music\\Jungle_lo_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8338
    {"Audio\\_Music\\Volcano_lo_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d831c
    {"Audio\\_Music\\Volcano_lo_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8300
    {"Audio\\_Music\\Mountain_lo_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d82e4
    {"Audio\\_Music\\Mountain_lo_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d82c8
    {"Audio\\_Music\\Water2_me_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d82ac
    {"Audio\\_Music\\Water2_me_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d828c
    {"Audio\\_Music\\Stronghold_me_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d826c
    {"Audio\\_Music\\Stronghold_me_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8250
    {"Audio\\_Music\\Mountain_me_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8234
    {"Audio\\_Music\\Mountain_me_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8210
    {"Audio\\_Music\\Water_Piraka_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d81ec
    {"Audio\\_Music\\Water_Piraka_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d81c8
    {"Audio\\_Music\\Desert_Piraka_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d81a4
    {"Audio\\_Music\\Desert_Piraka_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d817c
    {"Audio\\_Music\\Stronghold_Piraka_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8154
    {"Audio\\_Music\\Stronghold_Piraka_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d8130
    {"Audio\\_Music\\Jungle_Piraka_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d810c
    {"Audio\\_Music\\Jungle_Piraka_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d80e8
    {"Audio\\_Music\\Volcano_Piraka_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d80c4
    {"Audio\\_Music\\Volcano_Piraka_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d80a0
    {"Audio\\_Music\\Mountain_Piraka_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d807c
    {"Audio\\_Music\\Mountain_Piraka_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d805c
    {"Audio\\_Music\\7th_Piraka_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d803c
    {"Audio\\_Music\\7th_Piraka_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d801c
    {"Audio\\_Music\\Dark_Hunter_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7ffc
    {"Audio\\_Music\\Dark_Hunter_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7fe0
    {"Audio\\_Music\\Rahkshi_Boss_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7fc4
    {"Audio\\_Music\\Rahkshi_Boss_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7fa0
    {"Audio\\_Music\\Piraka_Playground_1_l", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7f7c
    {"Audio\\_Music\\Piraka_Playground_1_r", 3763, 0, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7f54
    {"Audio\\_CutScenes\\W1\\W1_level_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7f2c
    {"Audio\\_CutScenes\\W1\\W1_level_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7f04
    {"Audio\\_CutScenes\\W1\\W1_level_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7edc
    {"Audio\\_CutScenes\\W1\\W1_level_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7eb4
    {"Audio\\_CutScenes\\W1\\W1_guurakh_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7e8c
    {"Audio\\_CutScenes\\W1\\W1_guurakh_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7e60
    {"Audio\\_CutScenes\\W1\\W1_guurakh_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7e34
    {"Audio\\_CutScenes\\W1\\W1_guurakh_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7e14
    {"Audio\\_CutScenes\\W2\\W2_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7df4
    {"Audio\\_CutScenes\\W2\\W2_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7dd4
    {"Audio\\_CutScenes\\W2\\W2_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7db4
    {"Audio\\_CutScenes\\W2\\W2_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7d8c
    {"Audio\\_CutScenes\\W2\\W2_vezok_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7d64
    {"Audio\\_CutScenes\\W2\\W2_vezok_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7d3c
    {"Audio\\_CutScenes\\W3\\W3_level_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7d14
    {"Audio\\_CutScenes\\W3\\W3_level_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7cec
    {"Audio\\_CutScenes\\W3\\W3_roodaka_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7cc4
    {"Audio\\_CutScenes\\W3\\W3_roodaka_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7ca0
    {"Audio\\_CutScenes\\W3\\W3_damage1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7c7c
    {"Audio\\_CutScenes\\W3\\W3_damage1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7c58
    {"Audio\\_CutScenes\\W3\\W3_damage2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7c34
    {"Audio\\_CutScenes\\W3\\W3_damage2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7c10
    {"Audio\\_CutScenes\\W3\\W3_damage3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7bec
    {"Audio\\_CutScenes\\W3\\W3_damage3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7bc8
    {"Audio\\_CutScenes\\W3\\W3_damage4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7ba4
    {"Audio\\_CutScenes\\W3\\W3_damage4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7b84
    {"Audio\\_CutScenes\\W3\\W3_death_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7b64
    {"Audio\\_CutScenes\\W3\\W3_death_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7b3c
    {"Audio\\_CutScenes\\W4\\W4_vezok_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7b14
    {"Audio\\_CutScenes\\W4\\W4_vezok_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7af0
    {"Audio\\_CutScenes\\W4\\W4_vezok_KO1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7acc
    {"Audio\\_CutScenes\\W4\\W4_vezok_KO1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7aa8
    {"Audio\\_CutScenes\\W4\\W4_vezok_KO2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7a84
    {"Audio\\_CutScenes\\W4\\W4_vezok_KO2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7a60
    {"Audio\\_CutScenes\\W4\\W4_vezok_KO3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7a3c
    {"Audio\\_CutScenes\\W4\\W4_vezok_KO3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7a18
    {"Audio\\_CutScenes\\W4\\W4_vezok_KO4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d79f4
    {"Audio\\_CutScenes\\W4\\W4_vezok_KO4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d79d0
    {"Audio\\_CutScenes\\W4\\W4_finishhim_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d79ac
    {"Audio\\_CutScenes\\W4\\W4_finishhim_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7984
    {"Audio\\_CutScenes\\M1\\M1_level_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d795c
    {"Audio\\_CutScenes\\M1\\M1_level_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7934
    {"Audio\\_CutScenes\\M1\\M1_level_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d790c
    {"Audio\\_CutScenes\\M1\\M1_level_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d78e4
    {"Audio\\_CutScenes\\M1\\M1_rahkshi_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d78bc
    {"Audio\\_CutScenes\\M1\\M1_rahkshi_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7890
    {"Audio\\_CutScenes\\M1\\M1_rahkshi_defeated_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7864
    {"Audio\\_CutScenes\\M1\\M1_rahkshi_defeated_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7844
    {"Audio\\_CutScenes\\M2\\M2_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7824
    {"Audio\\_CutScenes\\M2\\M2_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7804
    {"Audio\\_CutScenes\\M2\\M2_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d77e4
    {"Audio\\_CutScenes\\M2\\M2_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d77c4
    {"Audio\\_CutScenes\\M3\\M3_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d77a4
    {"Audio\\_CutScenes\\M3\\M3_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d777c
    {"Audio\\_CutScenes\\M3\\M3_intro_nidhiki1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7754
    {"Audio\\_CutScenes\\M3\\M3_intro_nidhiki1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d772c
    {"Audio\\_CutScenes\\M3\\M3_nidhiki_ko1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7704
    {"Audio\\_CutScenes\\M3\\M3_nidhiki_ko1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d76dc
    {"Audio\\_CutScenes\\M3\\M3_nidhiki_ko2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d76b4
    {"Audio\\_CutScenes\\M3\\M3_nidhiki_ko2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d768c
    {"Audio\\_CutScenes\\M3\\M3_nidhiki_ko3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7664
    {"Audio\\_CutScenes\\M3\\M3_nidhiki_ko3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7640
    {"Audio\\_CutScenes\\M3\\M3_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d761c
    {"Audio\\_CutScenes\\M3\\M3_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d75f8
    {"Audio\\_CutScenes\\M4\\M4_thok_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d75d4
    {"Audio\\_CutScenes\\M4\\M4_thok_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d75b0
    {"Audio\\_CutScenes\\M4\\M4_thok_KO1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d758c
    {"Audio\\_CutScenes\\M4\\M4_thok_KO1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7568
    {"Audio\\_CutScenes\\M4\\M4_thok_KO2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7544
    {"Audio\\_CutScenes\\M4\\M4_thok_KO2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7520
    {"Audio\\_CutScenes\\M4\\M4_thok_KO3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d74fc
    {"Audio\\_CutScenes\\M4\\M4_thok_KO3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d74d8
    {"Audio\\_CutScenes\\M4\\M4_thok_KO4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d74b4
    {"Audio\\_CutScenes\\M4\\M4_thok_KO4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d748c
    {"Audio\\_CutScenes\\M4\\M4_thok_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7464
    {"Audio\\_CutScenes\\M4\\M4_thok_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d743c
    {"Audio\\_CutScenes\\S1\\S1_Level_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7414
    {"Audio\\_CutScenes\\S1\\S1_Level_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d73ec
    {"Audio\\_CutScenes\\S1\\S1_Level_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d73c4
    {"Audio\\_CutScenes\\S1\\S1_Level_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d739c
    {"Audio\\_CutScenes\\S1\\S1_Panrahk_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7374
    {"Audio\\_CutScenes\\S1\\S1_Panrahk_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7348
    {"Audio\\_CutScenes\\S1\\S1_Panrahk_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d731c
    {"Audio\\_CutScenes\\S1\\S1_Panrahk_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d72fc
    {"Audio\\_CutScenes\\S2\\S2_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d72dc
    {"Audio\\_CutScenes\\S2\\S2_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d72b4
    {"Audio\\_CutScenes\\S2\\S2_cliffhanger_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d728c
    {"Audio\\_CutScenes\\S2\\S2_cliffhanger_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d726c
    {"Audio\\_CutScenes\\S3\\S3_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d724c
    {"Audio\\_CutScenes\\S3\\S3_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7224
    {"Audio\\_CutScenes\\S3\\S3_krekka_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d71fc
    {"Audio\\_CutScenes\\S3\\S3_krekka_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d71d8
    {"Audio\\_CutScenes\\S3\\S3_krekka_KO1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d71b4
    {"Audio\\_CutScenes\\S3\\S3_krekka_KO1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d718c
    {"Audio\\_CutScenes\\S3\\S3_krekka_damage2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7164
    {"Audio\\_CutScenes\\S3\\S3_krekka_damage2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d713c
    {"Audio\\_CutScenes\\S3\\S3_krekka_damage3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7114
    {"Audio\\_CutScenes\\S3\\S3_krekka_damage3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d70e8
    {"Audio\\_CutScenes\\S3\\S3_krekka_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d70bc
    {"Audio\\_CutScenes\\S3\\S3_krekka_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7098
    {"Audio\\_CutScenes\\S4\\S4_avak_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7074
    {"Audio\\_CutScenes\\S4\\S4_avak_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7050
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d702c
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d7008
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6fe4
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6fc0
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6f9c
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6f78
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6f54
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6f28
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6efc
    {"Audio\\_CutScenes\\S4\\S4_avak_KO_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6edc
    {"Audio\\_CutScenes\\V1\\V1_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6ebc
    {"Audio\\_CutScenes\\V1\\V1_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6e9c
    {"Audio\\_CutScenes\\V1\\V1_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6e7c
    {"Audio\\_CutScenes\\V1\\V1_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6e54
    {"Audio\\_CutScenes\\V1\\V1_Turakh_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6e2c
    {"Audio\\_CutScenes\\V1\\V1_Turakh_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6e00
    {"Audio\\_CutScenes\\V1\\V1_Turakh_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6dd4
    {"Audio\\_CutScenes\\V1\\V1_Turakh_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6db4
    {"Audio\\_CutScenes\\V2\\V2_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6d94
    {"Audio\\_CutScenes\\V2\\V2_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6d68
    {"Audio\\_CutScenes\\V2\\V2_hakann_cliffhanger_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6d3c
    {"Audio\\_CutScenes\\V2\\V2_hakann_cliffhanger_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6d14
    {"Audio\\_CutScenes\\V3\\V3_level_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6cec
    {"Audio\\_CutScenes\\V3\\V3_level_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6cc4
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6c9c
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6c70
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_damage1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6c44
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_damage1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6c18
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_damage2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6bec
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_damage2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6bc0
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_damage3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6b94
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_damage3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6b64
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_finishing_move_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6b34
    {"Audio\\_CutScenes\\V3\\V3_Brutaka_finishing_move_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6b0c
    {"Audio\\_CutScenes\\V4\\V4_hakann_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6ae4
    {"Audio\\_CutScenes\\V4\\V4_hakann_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6ac4
    {"Audio\\_CutScenes\\V4\\V4_ko1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6aa4
    {"Audio\\_CutScenes\\V4\\V4_ko1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6a84
    {"Audio\\_CutScenes\\V4\\V4_ko2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6a64
    {"Audio\\_CutScenes\\V4\\V4_ko2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6a44
    {"Audio\\_CutScenes\\V4\\V4_ko3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6a24
    {"Audio\\_CutScenes\\V4\\V4_ko3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6a04
    {"Audio\\_CutScenes\\V4\\V4_ko4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d69e4
    {"Audio\\_CutScenes\\V4\\V4_ko4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d69b8
    {"Audio\\_CutScenes\\V4\\V4_hakann_finishing_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d698c
    {"Audio\\_CutScenes\\V4\\V4_hakann_finishing_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d696c
    {"Audio\\_CutScenes\\J1\\J1_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d694c
    {"Audio\\_CutScenes\\J1\\J1_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6924
    {"Audio\\_CutScenes\\J1\\J1_Lerahk_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d68fc
    {"Audio\\_CutScenes\\J1\\J1_Lerahk_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d68d0
    {"Audio\\_CutScenes\\J1\\J1_Lerahk_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d68a4
    {"Audio\\_CutScenes\\J1\\J1_Lerahk_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6884
    {"Audio\\_CutScenes\\J1\\J1_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6864
    {"Audio\\_CutScenes\\J1\\J1_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6844
    {"Audio\\_CutScenes\\J2\\J2_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6824
    {"Audio\\_CutScenes\\J2\\J2_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6804
    {"Audio\\_CutScenes\\J2\\J2_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d67e4
    {"Audio\\_CutScenes\\J2\\J2_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d67bc
    {"Audio\\_CutScenes\\J3\\J3_level_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6794
    {"Audio\\_CutScenes\\J3\\J3_level_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d676c
    {"Audio\\_CutScenes\\J3\\J3_sidorak_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6744
    {"Audio\\_CutScenes\\J3\\J3_sidorak_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6718
    {"Audio\\_CutScenes\\J3\\J3_sidorak_damage1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d66ec
    {"Audio\\_CutScenes\\J3\\J3_sidorak_damage1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d66c0
    {"Audio\\_CutScenes\\J3\\J3_sidorak_damage2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6694
    {"Audio\\_CutScenes\\J3\\J3_sidorak_damage2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6668
    {"Audio\\_CutScenes\\J3\\J3_sidorak_damage3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d663c
    {"Audio\\_CutScenes\\J3\\J3_sidorak_damage3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6610
    {"Audio\\_CutScenes\\J3\\J3_sidorak_damage4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d65e4
    {"Audio\\_CutScenes\\J3\\J3_sidorak_damage4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d65b4
    {"Audio\\_CutScenes\\J3\\J3_sidorak_finishing_move_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6584
    {"Audio\\_CutScenes\\J3\\J3_sidorak_finishing_move_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d655c
    {"Audio\\_CutScenes\\J4\\J4_ZaktanIntro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6534
    {"Audio\\_CutScenes\\J4\\J4_ZaktanIntro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6510
    {"Audio\\_CutScenes\\J4\\J4_ZaktanKO1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d64ec
    {"Audio\\_CutScenes\\J4\\J4_ZaktanKO1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d64c8
    {"Audio\\_CutScenes\\J4\\J4_ZaktanKO2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d64a4
    {"Audio\\_CutScenes\\J4\\J4_ZaktanKO2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6480
    {"Audio\\_CutScenes\\J4\\J4_ZaktanKO3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d645c
    {"Audio\\_CutScenes\\J4\\J4_ZaktanKO3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6438
    {"Audio\\_CutScenes\\J4\\J4_ZaktanKO4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6414
    {"Audio\\_CutScenes\\J4\\J4_ZaktanKO4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d63ec
    {"Audio\\_CutScenes\\J4\\J4_Zaktan_Finish_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d63c4
    {"Audio\\_CutScenes\\J4\\J4_Zaktan_Finish_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d639c
    {"Audio\\_CutScenes\\D1\\D1_introdesert_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6374
    {"Audio\\_CutScenes\\D1\\D1_introdesert_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d634c
    {"Audio\\_CutScenes\\D1\\D1_vorahk_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6324
    {"Audio\\_CutScenes\\D1\\D1_vorahk_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6304
    {"Audio\\_CutScenes\\D1\\D1_finish_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d62e4
    {"Audio\\_CutScenes\\D1\\D1_finish_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d62c4
    {"Audio\\_CutScenes\\D1\\D1_outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d62a4
    {"Audio\\_CutScenes\\D1\\D1_outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d627c
    {"Audio\\_CutScenes\\D2\\D2_level_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6254
    {"Audio\\_CutScenes\\D2\\D2_level_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d622c
    {"Audio\\_CutScenes\\D2\\D2_cliffhanger_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6204
    {"Audio\\_CutScenes\\D2\\D2_cliffhanger_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d61dc
    {"Audio\\_CutScenes\\D3\\D3_level_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d61b4
    {"Audio\\_CutScenes\\D3\\D3_level_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d618c
    {"Audio\\_CutScenes\\D3\\D3_axonn_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6164
    {"Audio\\_CutScenes\\D3\\D3_axonn_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d613c
    {"Audio\\_CutScenes\\D3\\D3_axonn_finisher_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6114
    {"Audio\\_CutScenes\\D3\\D3_axonn_finisher_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d60f0
    {"Audio\\_CutScenes\\D3\\D3_axonn_KO1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d60cc
    {"Audio\\_CutScenes\\D3\\D3_axonn_KO1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d60a8
    {"Audio\\_CutScenes\\D3\\D3_axonn_KO2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6084
    {"Audio\\_CutScenes\\D3\\D3_axonn_KO2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6060
    {"Audio\\_CutScenes\\D3\\D3_axonn_KO3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d603c
    {"Audio\\_CutScenes\\D3\\D3_axonn_KO3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d6018
    {"Audio\\_CutScenes\\D3\\D3_axonn_KO4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5ff4
    {"Audio\\_CutScenes\\D3\\D3_axonn_KO4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5fcc
    {"Audio\\_CutScenes\\D4\\D4_reidak_intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5fa4
    {"Audio\\_CutScenes\\D4\\D4_reidak_intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5f74
    {"Audio\\_CutScenes\\D4\\D4_reidak_finishing_move_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5f44
    {"Audio\\_CutScenes\\D4\\D4_reidak_finishing_move_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5f1c
    {"Audio\\_CutScenes\\D4\\D4_reidak_damage1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5ef4
    {"Audio\\_CutScenes\\D4\\D4_reidak_damage1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5ecc
    {"Audio\\_CutScenes\\D4\\D4_reidak_damage2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5ea4
    {"Audio\\_CutScenes\\D4\\D4_reidak_damage2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5e7c
    {"Audio\\_CutScenes\\D4\\D4_reidak_damage3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5e54
    {"Audio\\_CutScenes\\D4\\D4_reidak_damage3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5e2c
    {"Audio\\_CutScenes\\D4\\D4_reidak_damage4_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5e04
    {"Audio\\_CutScenes\\D4\\D4_reidak_damage4_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5dd8
    {"Audio\\_CutScenes\\BigBad\\BB_FenrahkArrival_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5dac
    {"Audio\\_CutScenes\\BigBad\\BB_FenrahkArrival_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5d80
    {"Audio\\_CutScenes\\BigBad\\BB_FenrahkDepart_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5d54
    {"Audio\\_CutScenes\\BigBad\\BB_FenrahkDepart_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5d28
    {"Audio\\_CutScenes\\BigBad\\BB_Level_Intro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5cfc
    {"Audio\\_CutScenes\\BigBad\\BB_Level_Intro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5cd8
    {"Audio\\_CutScenes\\BigBad\\BB_KO1_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5cb4
    {"Audio\\_CutScenes\\BigBad\\BB_KO1_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5c90
    {"Audio\\_CutScenes\\BigBad\\BB_KO2_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5c6c
    {"Audio\\_CutScenes\\BigBad\\BB_KO2_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5c48
    {"Audio\\_CutScenes\\BigBad\\BB_KO3_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5c24
    {"Audio\\_CutScenes\\BigBad\\BB_KO3_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5bf8
    {"Audio\\_CutScenes\\BigBad\\BB_Level_Outro_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5bcc
    {"Audio\\_CutScenes\\BigBad\\BB_Level_Outro_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5b9c
    {"Audio\\_CutScenes\\BigBad\\BB_Level_Outro_ALT_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5b6c
    {"Audio\\_CutScenes\\BigBad\\BB_Level_Outro_ALT_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5b3c
    {"Audio\\_CutScenes\\EndOfLevelZS\\EndOfLevelZS_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5b0c
    {"Audio\\_CutScenes\\EndOfLevelZS\\EndOfLevelZS_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5ae4
    {"Audio\\_CutScenes\\Outro\\Final_Outro_EN_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5abc
    {"Audio\\_CutScenes\\Outro\\Final_Outro_EN_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5a98
    {"Audio\\_CutScenes\\Hub\\PB_Bronco_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5a74
    {"Audio\\_CutScenes\\Hub\\PB_Bronco_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5a4c
    {"Audio\\_CutScenes\\Hub\\PB_DivingBoard_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5a24
    {"Audio\\_CutScenes\\Hub\\PB_DivingBoard_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5a00
    {"Audio\\_CutScenes\\Hub\\PB_Fitness_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d59dc
    {"Audio\\_CutScenes\\Hub\\PB_Fitness_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d59b8
    {"Audio\\_CutScenes\\Hub\\PB_Pedalo_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5994
    {"Audio\\_CutScenes\\Hub\\PB_Pedalo_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d596c
    {"Audio\\_CutScenes\\Hub\\PB_Piraka_Dance_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5944
    {"Audio\\_CutScenes\\Hub\\PB_Piraka_Dance_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d591c
    {"Audio\\_CutScenes\\Hub\\PB_Piraka_Mix_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d58f4
    {"Audio\\_CutScenes\\Hub\\PB_Piraka_Mix_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d58cc
    {"Audio\\_CutScenes\\Hub\\PB_SandCastle_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d58a4
    {"Audio\\_CutScenes\\Hub\\PB_SandCastle_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5880
    {"Audio\\_CutScenes\\Hub\\PB_SeeSaw_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d585c
    {"Audio\\_CutScenes\\Hub\\PB_SeeSaw_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5830
    {"Audio\\_CutScenes\\Hub\\PB_ShootingGallery_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5804
    {"Audio\\_CutScenes\\Hub\\PB_ShootingGallery_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d57dc
    {"Audio\\_CutScenes\\Hub\\PB_SunLounger_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d57b4
    {"Audio\\_CutScenes\\Hub\\PB_SunLounger_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5790
    {"Audio\\_CutScenes\\Hub\\PB_VIP_Bar_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d576c
    {"Audio\\_CutScenes\\Hub\\PB_VIP_Bar_r", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d5744
    {"Audio\\_CutScenes\\Hub\\PB_WindSurfer_l", 3763, 1, 0x3fff, 0},
    // STRING: BIONICLE 0x5d571c
    {"Audio\\_CutScenes\\Hub\\PB_WindSurfer_r", 3763, 1, 0x3fff, 0},
    {NULL, 0, 0, 0, 0},
};

/* How long a music change blocks the next one. */
// GLOBAL: BIONICLE 0x6075dc
static float suppress_duration = 6.0f;

// FUNCTION: BIONICLE 0x4a0a60
void SoundManager::SFXAddSoundByID(int iSoundID) {
    int i;

    if (iSoundID != -1 && g_iLevelSoundBufferCount < 0x3f) {
        for (i = 0; i < g_iLevelSoundBufferCount; i++) {
            if (g_iLevelSoundBuffer[i] == iSoundID) {
                return;
            }
        }
        g_iLevelSoundBuffer[g_iLevelSoundBufferCount] = iSoundID;
        g_iLevelSoundBufferCount++;
    }
}

// FUNCTION: BIONICLE 0x4a0ab0
int SoundManager::FindStreamByName(char *name) {
    int i;

    for (i = 0; SoundStreamTable[i].Filename != NULL; i++) {
        if (NuStrIStr(SoundStreamTable[i].Filename, name) != NULL) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4a0b00
void SoundManager::PlayGoldMusic() {
    m_CurrentMusic = m_GoldMusic;
    PlayMusic(m_GoldMusic, 1);
}

// FUNCTION: BIONICLE 0x4a0b20
void SoundManager::SetMusicOverride(short music) {
    m_MusicOverride = music;
    if (music != -1) {
        m_MusicState = 2;
        m_PreSeekMusic = -1;
    }
}

// FUNCTION: BIONICLE 0x4a0b50
void SoundManager::ResetLevelMusic() {
    m_CurrentMusic = -1;
    m_PreSeekMusic = -1;
    m_MusicState = 2;
}

static __forceinline int CinematicInProgress(CutSceneManager *m) {
    if ((m->Field0ac != NULL && m->Field0ac->cutscene->cameras != NULL) || m->Field0a0 != 0 || m->Field0a4 != NULL) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a0b70
int SoundManager::MusicChangeAllowed() {
    int allowed;

    if (post_cutscene_timer != 0) {
        post_cutscene_timer--;
    }
    allowed = 1;
    if (DAT_00652cbc != NULL && DAT_00652cbc->LevelCompleteTimer != 0.0f) {
        allowed = 0;
    }
    if (Game.Field438 != 0) {
        m_SuppressMusicChange = 0.2f;
        allowed = 0;
    } else if (m_SuppressMusicChange > 0.0f) {
        allowed = 0;
    } else {
        if (CinematicInProgress(theCutSceneManager)) {
            post_cutscene_timer = post_cutscene_delay;
            allowed = 0;
            return allowed;
        }
        if (post_cutscene_timer != 0 || MusicSeeking() != 0 || MusicState() == 7 || MusicState() == 8 ||
            MusicState() == 9 || MusicState() == 10 || MusicState() == 5 || MusicState() == 6) {
            allowed = 0;
        } else if (DAT_00652cbc != NULL && DAT_00652cbc->GoldMode != 0) {
            m_MusicState = 0;
            if (m_CurrentMusic != m_GoldMusic) {
                PlayGoldMusic();
            }
            allowed = 0;
        } else if (m_CurrentMusic == m_GoldMusic && m_MusicState < 2) {
            m_PreSeekMusic = -1;
            m_MusicState = 2;
            m_CurrentMusic = m_GoldMusic;
            m_SuppressMusicChange = 0.2f;
            allowed = 0;
        }
    }
    return allowed;
}

// FUNCTION: BIONICLE 0x4a0d00
__inline int SoundManager::MusicTempo() {
    if (DAT_0064dc44 != NULL) {
        if (DAT_006517c0 != NULL && DAT_006517c0->DayNight.IsNightTime() != 0) {
            return 1;
        }
    } else if (theRadar != NULL && theRadar->hostiles_nearby) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a0d40
int SoundManager::MusicChangeRequired() {
    int target_state;

    if (m_MusicOverride > -1) {
        return m_CurrentMusic != m_MusicOverride;
    }
    target_state = MusicTempo();
    if (DAT_006509e8 != NULL) {
        return m_CurrentMusic != CURLEV->LevelMusic[target_state].Track;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4a0dd0
void SoundManager::ProcessLevelMusic() {
    int new_music;
    float seek_pos;

    m_SuppressMusicChange -= FRAMETIME;
    if (m_SuppressMusicChange < 0.0f) {
        m_SuppressMusicChange = 0.0f;
    }
    if (Game.GenFlags[0x39] != 0 && DAT_006509e8 != NULL && MusicSeeking() == 0 && MusicChangeAllowed() != 0) {
        if (MusicChangeRequired() != 0) {
            new_music = m_MusicOverride;
            if (new_music > -1) {
                m_MusicState = 0;
            } else {
                if (m_MusicState > 1) {
                    m_MusicState = MusicTempo();
                } else {
                    m_MusicState = 1 - m_MusicState;
                }
                new_music = CURLEV->LevelMusic[m_MusicState].Track;
            }
            if (new_music == m_PreSeekMusic || (new_music == m_LastMusic && MusicState() != 4)) {
                SwapMusic((m_MusicState != 0) + 2);
                m_PreSeekMusic = -1;
            } else if (m_CurrentMusic == -1) {
                SoundStopMusic();
                PlayMusic(new_music, 1);
            } else {
                PlayMusic(new_music, 3);
            }
            m_LastMusic = m_CurrentMusic;
            m_CurrentMusic = new_music;
            m_SuppressMusicChange = suppress_duration;
        }
        if (CURLEV->LevelMusic[0].Track != CURLEV->LevelMusic[1].Track && m_PreSeekMusic == -1 && MusicState() == 4 &&
            m_CurrentMusic != m_MusicOverride) {
            seek_pos = 0.0f;
            if (m_MusicOverride > -1) {
                m_PreSeekMusic = m_MusicOverride;
            } else {
                if (CURLEV->LevelMusic[1 - m_MusicState].NumSeek > 0) {
                    seek_pos = CURLEV->LevelMusic[1 - m_MusicState].Seek[CURLEV->LevelMusic[1 - m_MusicState].SeekCurrent];
                    CURLEV->LevelMusic[1 - m_MusicState].SeekCurrent =
                        (CURLEV->LevelMusic[1 - m_MusicState].SeekCurrent + 1) % CURLEV->LevelMusic[1 - m_MusicState].NumSeek;
                }
                m_PreSeekMusic = CURLEV->LevelMusic[1 - m_MusicState].Track;
            }
            ResetPreSeek();
            SetPreSeekStartPoint(seek_pos);
            MusicPreSeek(m_PreSeekMusic);
        }
    }
}

// FUNCTION: BIONICLE 0x4a14b0
SoundManager::SoundManager() {
    Type = TT_SOUNDMANAGER;
    theSoundManager = this;
    m_LastMusic = -1;
    m_CurrentMusic = -1;
    m_GoldMusic = -1;
    SoundPaused = 0;
    g_pCurrentTable = &g_levelSounds;
    g_iLevelSoundBufferCount = 0;
    g_iLevelSoundBuffer[0] = -1;
    m_VibrationOn = -2;
    ReverbEnabled = -2;
    PCSoundSetOptionD14(0);
    ReverbEnabled = 0;
    post_cutscene_delay = 10;
    post_cutscene_timer = 0;
}

// FUNCTION: BIONICLE 0x4a1540
int SoundManager::PlayCutAudio(int Sfx, int Mode, instNUGCUTSCENE_s *inst) {
    if (Game.GenFlags[0xab] == 0) {
        Mode = 12;
    } else if (Mode != 12) {
        goto skip;
    }
    m_CurrentMusic = -1;
    m_PreSeekMusic = -1;
    m_MusicState = 2;
skip:
    m_CutsceneMusic = Sfx;
    return PlayCutMusic(Sfx, Mode, inst);
}

// FUNCTION: BIONICLE 0x4a15a0
void SoundManager::PreSeekMusicForAfterCutscene() {
    int music;

    if (Game.GenFlags[0xab] != 0) {
        music = -1;
        if (DAT_006509e8 != NULL) {
            music = CURLEV->LevelMusic[MusicTempo()].Track;
        }
        if (m_MusicOverride != 0) {
            music = m_MusicOverride;
        }
        MusicPreSeek(music);
        m_CurrentMusic = music;
    }
}

/* The sound set-up: the stream table (with the language's letters in the outro's file names),
 * the SFX CFG and the menu sounds. */
// FUNCTION: BIONICLE 0x4a1250
void InitHardwareSFX() {
    int ix;
    int lang;
    char *left;
    char *right;
    char *copy;

    if (SoundStreamTable == NULL) {
        // STRING: BIONICLE 0x5d86a0
        SoundStreamTable = (NUSOUND_FILENAME_INFO *)NuMemAllocFn(0x198c, ".\\soundmgr.cpp", 0x301);
        NuMemMove(SoundStreamTable, DefaultSoundStreams, 0x198c);
    }
    nusound_fade_start = 10.0f;
    nusound_fade_end = 100.0f;
    if (NuLanguageGet() != 1 && NuLanguageGet() != 0x12) {
        // STRING: BIONICLE 0x5d8694
        ix = theSoundManager->FindStreamByName("Final_outro");
        if (ix >= 0) {
            copy = (char *)NuMemAllocFn(NuStrLen(SoundStreamTable[ix].Filename) + 1, ".\\soundmgr.cpp", 0x313);
            NuStrCpy(copy, SoundStreamTable[ix].Filename);
            SoundStreamTable[ix].Filename = copy;
            copy = (char *)NuMemAllocFn(NuStrLen(SoundStreamTable[ix + 1].Filename) + 1, ".\\soundmgr.cpp", 0x317);
            NuStrCpy(copy, SoundStreamTable[ix + 1].Filename);
            SoundStreamTable[ix + 1].Filename = copy;
            // STRING: BIONICLE 0x5d8690
            left = strstr(SoundStreamTable[ix].Filename, "_EN");
            right = strstr(SoundStreamTable[ix + 1].Filename, "_EN");
            if (left != NULL && right != NULL) {
                lang = NuLanguageGet();
                switch (lang) {
                case 2:
                    left[1] = 'F';
                    left[2] = 'R';
                    right[1] = 'F';
                    right[2] = 'R';
                    break;
                case 5:
                    left[1] = 'I';
                    left[2] = 'T';
                    right[1] = 'I';
                    right[2] = 'T';
                    break;
                case 4:
                    left[1] = 'G';
                    left[2] = 'E';
                    right[1] = 'G';
                    right[2] = 'E';
                    break;
                case 3:
                    left[1] = 'S';
                    left[2] = 'P';
                    right[1] = 'S';
                    right[2] = 'P';
                    break;
                case 8:
                    left[1] = 'D';
                    left[2] = 'A';
                    right[1] = 'D';
                    right[2] = 'A';
                    break;
                case 0xb:
                    left[1] = 'P';
                    left[2] = 'L';
                    right[1] = 'P';
                    right[2] = 'L';
                    break;
                case 0xc:
                    left[1] = 'R';
                    left[2] = 'U';
                    right[1] = 'R';
                    right[2] = 'U';
                    break;
                }
            }
        }
    }
    RegisterMusic(SoundStreamTable);
    // STRING: BIONICLE 0x5d8680
    InitSfx(DAT_0064ecd0, *(VARIPTR *)&DAT_0064eccc, "Audio\\Audio.cfg");
    MenuRegisterSoundFX(GetSfxId("SFX_MENUMOVE"), GetSfxId("SFX_MENUSELECT"), GetSfxId("SFX_MENUBACK"), GetSfxId("SFX_MENUNOENTRY"));
}

// FUNCTION: BIONICLE 0x4a1600
void SoundManager::ClearCutAudio() {
    if (m_CutsceneMusic == m_CurrentMusic) {
        SoundStopMusic();
        m_CurrentMusic = -1;
        m_PreSeekMusic = -1;
        m_MusicState = 2;
    }
    m_CutsceneMusic = -1;
}


// FUNCTION: BIONICLE 0x4a1000
void SoundManager::BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    Reset();
    if (m_GoldMusic == -1) {
        // STRING: BIONICLE 0x5d8664
        m_GoldMusic = FindStreamByName("gold_mode");
    }
}

// FUNCTION: BIONICLE 0x4a1030
void SoundManager::Reset() {
    m_CurrentMusic = -1;
    m_PreSeekMusic = -1;
    m_MusicState = 1;
    m_MusicOverride = -1;
    m_CutsceneMusic = -1;
    m_SuppressMusicChange = 0.2f;
}

// FUNCTION: BIONICLE 0x4a1230
void SoundManager::ExitLevel(leveldata_s *Lev, int Completed) {
    ResetSounds();
    NuSoundStopSFX();
    NuEmptyFolded();
}

// FUNCTION: BIONICLE 0x4a1060
void SoundManager::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    int quiet;
    int silent;
    float target;
    unsigned char vibration;

    quiet = 0;
    silent = 0;
    if (Game.GenFlags[0x39] != 0) {
        if ((DAT_00652cbc != NULL && (DAT_00652cbc->VortexJumping != 0 || DAT_00652cbc->LevelCompleteTimer != 0.0f)) ||
            (DAT_006517c0 != NULL && DAT_006517c0->FadeOutLevelNow != 0) || Game.Field438 != 0 ||
            (DAT_00648c40 != 0 && ((Credits *)DAT_00648c40)->m_FadingOut != 0)) {
            quiet = 1;
            silent = 1;
        }
        if (Game.Field3c0 != 0 && Game.DemoPan == 0) {
            quiet = 1;
        }
        if (Game.IsOnStatusScreen != 0 && DAT_006517c0 == NULL) {
            silent = 0;
        }
        target = 0.0f;
        if (quiet == 0) {
            target = 1.0f;
        }
        NewSeekHalfLife(&m_MusicFader, target, CALCPOW_0_3f);
        target = 0.0f;
        if (silent == 0) {
            target = 1.0f;
        }
        NewSeekHalfLife(&m_SoundFader, target, CALCPOW_0_3f);
        m_MusicFader = (1.0f - DAT_0065173c) * m_MusicFader;
        m_SoundFader = (1.0f - DAT_0065173c) * m_SoundFader;
        if (m_MusicFader != 1.0f) {
            SetMusicVolume(TheProfile.Preferences.MusicVol * m_MusicFader);
        }
        if (m_SoundFader != 1.0f) {
            SetSoundVolume(TheProfile.Preferences.SFXVol * m_SoundFader);
        }
        ProcessLevelMusic();
    }
    vibration = TheProfile.Preferences.Vibration != 0;
    m_VibrationOn = vibration;
    ((void (*)(int, NUPAD *))NuEmptyFolded)(0, m_VibrationOn ? jpad[0] : NULL);
    SoundUpdate(DAT_0069a9e8);
    NuSoundUpdate();
    if (Game.Field3c0 == 0 && silent == 0 && Game.Field438 == 0) {
        ResetSounds();
    }
}
