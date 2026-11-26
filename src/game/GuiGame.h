#ifndef GUIGAME_H
#define GUIGAME_H

#include "gui/guimaker/guimaker.h"

/* game/GuiGame.cpp (PS2: Bionicle.ps2/GuiGame.cpp): the game's GUI glue. The actions and
 * queries are plain functions (GUIACTIONFN / GUIQUERYFN, registered by name in
 * GUI_AddGameSpecificActions/Queries); the PS2's other classes live elsewhere. */

/* The icons and styles InitGuiGame looks up (named by their script names). */
void InitGuiGame();
extern GUIIcon *Icon_frame_end;
extern GUIStyle *Style_TINTBLACK1;
extern GUIIcon *Icon_disc_blue;
extern GUIIcon *Icon_radar_blob_boss;
extern GUIIcon *Icon_CharIconBlue;
extern GUIIcon *MaskSaveIcon[6];
extern GUIIcon *MaskIcon[6];
extern GUIIcon *Icon_UpgradeBlock;
extern GUIIcon *Icon_CharIconWhite;
extern GUIIcon *Icon_frame_middle;
extern GUIIcon *Icon_heart_gold;
extern GUIIcon *Icon_spinner_2;
extern GUIIcon *Icon_CharIconBrown;
extern GUIIcon *Icon_legoCog;
extern GUIIcon *Icon_pir_red;
extern GUIIcon *Icon_pir_blue;
extern GUIIcon *Icon_pir_green;
extern GUIIcon *Icon_pir_white;
extern GUIIcon *Icon_zamor_sphere_gold;
extern GUIIcon *Icon_disc_gold;
extern GUIIcon *Icon_can_gold_bg;
extern GUIStyle *Style_TINTBLUE1;
extern GUIIcon *Icon_can_sil_bg;
extern GUIIcon *Icon_disc_silver;
extern GUIIcon *Icon_disc_bronze;
extern GUIIcon *Icon_EnemyHealthBar_red;
extern GUIIcon *Icon_radar_blob_filled;
extern GUIIcon *Icon_radar_blob_arrow;
extern GUIStyle *Style_TINTGREEN1;
extern GUIIcon *Icon_EnemyHealthSur;
extern GUIIcon *Icon_canister_null;
extern GUIIcon *Icon_radar_blob_hollow;
extern GUIIcon *Icon_Spinner;
extern GUIIcon *Icon_Canister_Silver;
extern GUIIcon *Icon_acheiveStarNull;
extern GUIStyle *Style_TINTBROWN1;
extern GUIIcon *Icon_CharIconGold;
extern GUIIcon *Icon_pir_red_2;
extern GUIIcon *Icon_pir_blue_2;
extern GUIIcon *Icon_pir_green_2;
extern GUIIcon *Icon_pir_white_2;
extern GUIIcon *Icon_pir_brown;
extern GUIIcon *Icon_pir_black;
extern GUIIcon *Icon_pir_ven;
extern GUIIcon *Icon_can_null_sil;
extern GUIIcon *Icon_spinner;
extern GUIIcon *Icon_CharIconRed;
extern GUIIcon *Icon_canister_silver;
extern GUIIcon *Icon_CharIconBlack;
extern GUIIcon *Icon_CharIconGreen;
extern GUIIcon *Icon_Spinner_2;
extern GUIIcon *Icon_upgrade_cross;
extern GUIIcon *Icon_EnemyHealthBar_green;
extern GUIStyle *Style_TINTWHITE1;
extern GUIStyle *Style_TINTRED1;
extern GUIIcon *Icon_acheiveStar;
extern GUIIcon *Icon_radar_blob_canister;
extern GUIIcon *Icon_canister_gold;
extern GUIIcon *Icon_heart_silver;
extern GUIIcon *Icon_radar_blob_enemy;

/* One heart of the boss health display (PS2: BOSSHEART). */
struct BOSSHEART {
    float PrevScale;
    float TargetScale;
    float CurrentScale;
    float PulseTime;
    float HealthMin;
    float HealthMax;
};

/* One animated icon of the unlock screens (PS2: MASKCANDATA, 0x2c): the status screen's masks
 * and characters. */
struct MASKCANDATA {
    int state;
    float x;
    float y;
    float scale;
    float timer;
    float alpha;
    float Jiggy[2];
    float JiggySpin[2];
    GUIIcon *icon;
};

#endif
