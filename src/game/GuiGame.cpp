#include "GuiGame.h"
#include "help.h"
#include "gamesys.h"
#include "lev.h"
#include "profile.h"
#include "player.h"
#include "pickup.h"
#include "frontend.h"
#include "levelmgr.h"
#include "creaturemgr.h"
#include "target.h"
#include "LoadingScreen.h"
#include "support.h"
#include "soundmgr.h"
#include "gui/guimaker/guimaker.h"

extern "C" {
#include <stdio.h>
#include <stdlib.h>
#include "nulang.h"
#include "nustring.h"
#include "gamelib/audio.h"
#include "nutrig.h"
#include "pcapi.h"
}

/* game/GuiGame.cpp (PS2: Bionicle.ps2/GuiGame.cpp), part 1: PC 0x455030 on. The game's GUI
 * glue: the actions and queries the GUI scripts call (GUI_*), the HUD drawing, and the
 * tables that register them (GUI_AddGameSpecificActions/Queries). The PC order differs
 * from the PS2's; PC-only additions (resolution, shader, keys) are mixed in. */

void FUN_00526490(int a);

/* Placeholder globals of other game files. */
extern int *DAT_0064dc44;
extern int DAT_00648c40;
extern char *DAT_0064dc80;
extern FPSPlayer *DAT_00652cbc;
extern int DAT_00652510;
extern float FRAMETIME;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
extern int DAT_006c9578;
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)

extern "C" int PCGetConfigValue(int index);
extern "C" void PCSetConfigValue(int index, int value);

/* The nameid tables the debug flags live in (gamesys.cpp has the same declaration). */
struct NAMEIDLIST {
    NAMEID *list;
    char *Name;
};
extern NAMEIDLIST GenFlagLists[];
#define TheLevelManager DAT_006517c0

typedef char LevelManagerCheck_CollCannisters[(int)&((LevelManager *)0)->CollCannisters == 0x21e8 ? 1 : -1];
typedef char LevelManagerCheck_NumCheckpoints[(int)&((LevelManager *)0)->NumCheckpoints == 0xaa4 ? 1 : -1];

/* The text the dialog windows show (set by the code that opens them). */
// GLOBAL: BIONICLE 0x650644
static NUWCHAR *DialogText;

// GLOBAL: BIONICLE 0x650648
static NUWCHAR *DialogText2;

// GLOBAL: BIONICLE 0x65064c
static NUWCHAR *DialogText3;

// GLOBAL: BIONICLE 0x650650
static NUWCHAR *DialogText4;

// GLOBAL: BIONICLE 0x650654
static NUWCHAR *ButtonText;

/* The level name a cheat button starts (its text, as ASCII). */
// GLOBAL: BIONICLE 0x6508c0
static char CheatLevelName[64];

/* The heart pulse timers (PS2 PulseTimers). */
// GLOBAL: BIONICLE 0x650680
static float PulseTimers[6];

/* The health bar's two icons. */
// GLOBAL: BIONICLE 0x650674
static GUIIcon *PowerBarBack;

// GLOBAL: BIONICLE 0x650678
static GUIIcon *PowerBarColour;

/* The options screen's screen position (adjusted by the arrows). */
// GLOBAL: BIONICLE 0x6506dc
static int ScreenX;

// GLOBAL: BIONICLE 0x6506e0
static int ScreenY;

/* The Piraka's names, indexed by Piraka id (PS2 PirakaName). */
// GLOBAL: BIONICLE 0x603cac
char *PirakaName[7] = {
    // STRING: BIONICLE 0x5ca804
    "Hakann",
    // STRING: BIONICLE 0x5ca7fc
    "Vezok",
    // STRING: BIONICLE 0x5ca7f4
    "Zaktan",
    // STRING: BIONICLE 0x5ca7e4
    "Thok",
    // STRING: BIONICLE 0x5ca7ec
    "Avak",
    // STRING: BIONICLE 0x5ca7dc
    "Reidak",
    "Vezon",
};

/* The ring of scratch strings the text queries hand out (PS2 GUIMaker::GetTempTextBuffer,
 * inlined at most call sites). */
// FUNCTION: BIONICLE 0x454fe0
__inline NUWCHAR *GUIMaker::GetTempTextBuffer() {
    m_TextBuffer[m_TextBufferFree % 42][0] = 0;
    return m_TextBuffer[m_TextBufferFree++ % 42];
}

/* A DrawBox over the whole texture. */
// FUNCTION: BIONICLE 0x455030
void GUIMaker::DrawBox(float x, float y, float w, float h, float angle, float px, float py, NUCOLOUR32 c, void *mtl) {
    DrawBox(x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, angle, px, py, c, mtl);
}

// FUNCTION: BIONICLE 0x455660
void GUI_GetDialogText(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *buf;

    if (theGuiMaker != NULL) {
        buf = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = buf;
        if (DialogText != NULL) {
            NuStrCpyW(buf, DialogText);
        } else {
            *(NUWCHAR **)destination = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x4556d0
void GUI_GetDialogText2(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *buf;

    if (theGuiMaker != NULL) {
        buf = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = buf;
        if (DialogText2 != NULL) {
            NuStrCpyW(buf, DialogText2);
        } else {
            *(NUWCHAR **)destination = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x455740
void GUI_GetDialogText3(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *buf;

    if (theGuiMaker != NULL) {
        buf = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = buf;
        if (DialogText3 != NULL) {
            NuStrCpyW(buf, DialogText3);
        } else {
            *(NUWCHAR **)destination = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x4557b0
void GUI_GetDialogText4(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *buf;

    if (theGuiMaker != NULL) {
        buf = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = buf;
        if (DialogText4 != NULL) {
            NuStrCpyW(buf, DialogText4);
        } else {
            *(NUWCHAR **)destination = NULL;
        }
    }
}

/* The PS2 tests DialogText here but copies ButtonText (the PC does the same). */
// FUNCTION: BIONICLE 0x455820
void GUI_GetDialogButton(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *buf;

    if (theGuiMaker != NULL) {
        buf = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = buf;
        if (DialogText != NULL) {
            NuStrCpyW(buf, ButtonText);
        } else {
            *(NUWCHAR **)destination = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x455890
void GUI_ResumeGame(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL) {
        Game.Pause(0);
        theGuiMaker->GetTopmostParent(caller)->Activate(0);
    }
}

// FUNCTION: BIONICLE 0x455ad0
void GUI_StartLevel(GUIWindow *caller, GUINamed *param) {
    Game.QuitLevelNow = 1;
}

// FUNCTION: BIONICLE 0x455ae0
void GUI_StartCheatLevel(GUIWindow *caller, GUINamed *param) {
    if (caller != NULL && caller->bolt_on_text != NULL) {
        NuUnicodeToAscii(CheatLevelName, caller->bolt_on_text->wtext);
        Game.LevelName = CheatLevelName;
        if (Game.GenFlags[0x2c] != 0) {
            Game.DemoPan = 2;
            Game.SoftReset = 1;
            Game.Pause(0);
            theGuiMaker->GetTopmostParent(caller)->Activate(0);
            return;
        }
        Game.LevelSlotToLoad = FindLevelByName(CheatLevelName);
        Game.QuitLevelNow = 1;
    }
}

// FUNCTION: BIONICLE 0x455b80
void GUI_CallSystemOptions(GUIWindow *caller, GUINamed *param) {
    DAT_00652510 = 1;
    FUN_00526490(0);
}

// FUNCTION: BIONICLE 0x455ba0
void GUI_CallLoadProfile(GUIWindow *caller, GUINamed *param) {
    TheProfile.PleaseLoadGame = 1;
    TheProfile.SaveLoadInProgress = 1;
}

// FUNCTION: BIONICLE 0x455bb0
void GUI_QuitGamePC(GUIWindow *caller, GUINamed *param) {
    if (Game.GenFlags[0x2c] != 0) {
        Game.Field3d8 = 1;
        Game.Field3d4 = 20.0f;
    } else {
        Game.ExitGame(0);
    }
}

// FUNCTION: BIONICLE 0x455be0
void GUI_NewGame(GUIWindow *caller, GUINamed *param) {
    Game.WasFromNewGameMainMenu = 1;
    Game.ReturnToNewGameMainMenu = 0;
    TheProfile.PleaseNewGame = 1;
    TheProfile.SaveLoadInProgress = 1;
    Game.Pause(0);
    theGuiMaker->GetTopmostParent(caller)->Activate(0);
}

// FUNCTION: BIONICLE 0x455c30
void GUI_LoadGame(GUIWindow *caller, GUINamed *param) {
    Game.WasFromNewGameMainMenu = 1;
    Game.ReturnToNewGameMainMenu = 0;
    TheProfile.PleaseLoadGame = 1;
    TheProfile.SaveLoadInProgress = 1;
    Game.Pause(0);
    theGuiMaker->GetTopmostParent(caller)->Activate(0);
}

// FUNCTION: BIONICLE 0x455c80
void GUI_PlayCredits(GUIWindow *caller, GUINamed *param) {
    // STRING: BIONICLE 0x5d0a74
    ChangeLevel("credits", 0);
}

// FUNCTION: BIONICLE 0x455ca0
void GUI_PlayTrailer(GUIWindow *caller, GUINamed *param) {
    Game.Field5d0 = 0;
    Game.AttractFadeOut = 2.0f;
}

// FUNCTION: BIONICLE 0x455e80
void GUI_ChangeLevVortex(GUIWindow *caller, GUINamed *param) {
    if (TheFrontEnd != NULL) {
        if (TheFrontEnd->MapRoom.vortexChosen > -1) {
            ChangeLevel(TheFrontEnd->MapRoom.vortexChosen, 0);
        } else {
            ChangeLevel("FrontEnd_Hub", 2);
        }
    }
}

// FUNCTION: BIONICLE 0x455ec0
void GUI_QuitGame(GUIWindow *caller, GUINamed *param) {
    Game.GameQuitted();
    SoundStopMusic();
    theSoundManager->ResetLevelMusic();
    theSoundManager->SetMusicOverride(TheFrontEnd != NULL ? TheFrontEnd->TitleMusic : -1);
    if (TheFrontEnd != NULL && TheFrontEnd->MapRoom.NewLevelSelectWindowA != NULL &&
        TheFrontEnd->MapRoom.NewLevelSelectWindowA->active) {
        TheFrontEnd->MapRoom.NewLevelSelectWindowA->Activate(0);
    }
    TheProfile.PleaseAutoSaveGame = 0;
    TheProfile.SaveLoadInProgress = 0;
}

// FUNCTION: BIONICLE 0x455f30
void GUI_PickupBossMask(GUIWindow *caller, GUINamed *param) {
    ThePickupManager->PickupBossMask = 2;
}

// FUNCTION: BIONICLE 0x455f40
void GUI_RestartLevel(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL) {
        Game.SoftReset = 1;
        Game.Pause(0);
        theGuiMaker->GetTopmostParent(caller)->Activate(0);
    }
}

// FUNCTION: BIONICLE 0x455f80
void GUI_ResetToCheckPoint(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL) {
        if (DAT_00652cbc != NULL) {
            DAT_00652cbc->ResetToCheckpoint(-1, 0);
        }
        Game.Pause(0);
        theGuiMaker->GetTopmostParent(caller)->Activate(0);
    }
}

// FUNCTION: BIONICLE 0x455fd0
void GUI_HighlightCurrentToa(GUIWindow *caller, GUINamed *param) {
    if (DAT_00652cbc != NULL && caller != NULL && caller->bolt_on_list != NULL) {
        caller->bolt_on_list->SetSelected(DAT_00652cbc->CurrentCharacterSlot);
    }
}

// FUNCTION: BIONICLE 0x456000
void PulseHeart(int Indx, float Val) {
    if (Indx >= 0) {
        PulseTimers[Indx] = Val;
    }
}

// FUNCTION: BIONICLE 0x456020
void ProcessHeartPulse(int Indx) {
    if (PulseTimers[Indx] > 0.0f) {
        PulseTimers[Indx] -= FRAMETIME * 2.0f;
    } else {
        PulseTimers[Indx] = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x456060
void DrawPowerBar(GUIWindow *caller, float Range, float val, float timer, float width, float height, float x, float y) {
    float currentLevel;
    float barScale;

    if (theGuiMaker != NULL && caller != NULL) {
        if (PowerBarBack == NULL) {
            // STRING: BIONICLE 0x5d0aac
            PowerBarBack = theGuiMaker->FindIcon("power_bar_back");
        }
        if (PowerBarColour == NULL) {
            // STRING: BIONICLE 0x5d0a9c
            PowerBarColour = theGuiMaker->FindIcon("power_bar_front");
        }
        currentLevel = val / Range;
        if (currentLevel > 1.0f) {
            currentLevel = 1.0f;
        } else if (currentLevel < 0.0f) {
            currentLevel = 0.0f;
        }
        barScale = currentLevel * timer * width;
        if (PowerBarBack != NULL) {
            theGuiMaker->DrawBox(x, y, width, height, PowerBarBack->u, PowerBarBack->v, PowerBarBack->u + PowerBarBack->w,
                                 PowerBarBack->v + PowerBarBack->h, 0.0f, 0.0f, 0.0f, 0x80808080,
                                 PowerBarBack->image->mtl);
        }
        if (PowerBarColour != NULL) {
            theGuiMaker->DrawBox(x, y, barScale, height, PowerBarColour->u, PowerBarColour->v,
                                 PowerBarColour->u + currentLevel * PowerBarColour->w * timer,
                                 PowerBarColour->v + PowerBarColour->h, 0.0f, 0.0f, 0.0f, 0x80808080,
                                 PowerBarColour->image->mtl);
        }
    }
}

/* A number as text with a separator every three digits (at most 99,999,999). */
// FUNCTION: BIONICLE 0x456260
void GUI_SPrintInt(NUWCHAR *txt, int num) {
    int c;
    int d7;
    int d6;
    int d5;
    int d4;
    int d3;
    int d2;
    int d1;
    NUWCHAR num_space;

    c = 0;
    if (num < 0) {
        txt[0] = '-';
        c = 1;
        num = abs(num);
    }
    if (num > 99999999) {
        num = 99999999;
    }
    d7 = num / 10000000;
    num -= d7 * 10000000;
    d6 = num / 1000000;
    num -= d6 * 1000000;
    d5 = num / 100000;
    num -= d5 * 100000;
    d4 = num / 10000;
    num -= d4 * 10000;
    d3 = num / 1000;
    num -= d3 * 1000;
    d2 = num / 100;
    num -= d2 * 100;
    d1 = num / 10;
    num -= d1 * 10;
    num_space = 0xac;
    if (NuLanguageGet() == 1 || NuLanguageGet() == 0x12) {
        num_space = ',';
    }
    if (d7 > 0) {
        txt[c++] = '0' + d7;
    }
    if (d6 > 0 || d7 > 0) {
        txt[c++] = '0' + d6;
        txt[c++] = num_space;
    }
    if (d5 > 0 || d6 > 0 || d7 > 0) {
        txt[c++] = '0' + d5;
    }
    if (d4 > 0 || d5 > 0 || d6 > 0 || d7 > 0) {
        txt[c++] = '0' + d4;
    }
    if (d3 > 0 || d4 > 0 || d5 > 0 || d6 > 0 || d7 > 0) {
        txt[c++] = '0' + d3;
        txt[c++] = num_space;
    }
    if (d2 > 0 || d3 > 0 || d4 > 0 || d5 > 0 || d6 > 0 || d7 > 0) {
        txt[c++] = '0' + d2;
    }
    if (d1 > 0 || d2 > 0 || d3 > 0 || d4 > 0 || d5 > 0 || d6 > 0 || d7 > 0) {
        txt[c++] = '0' + d1;
    }
    txt[c++] = '0' + num;
    txt[c] = 0;
}

#pragma inline_depth(0)
// FUNCTION: BIONICLE 0x4561d0
void GUI_GetStatusLevel(GUIWindow *caller, void *destination, int param) {
    char tableString[64];
    char *name;

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = NULL;
        if (Game.LevelsAvailable != NULL) {
            name = Game.LevelsAvailable->LevelName[Game.LastLevelPlayed];
            if (name != NULL && *name != 0) {
                // STRING: BIONICLE 0x5d0ac8
                sprintf(tableString, "Level_%s", name);
                *(NUWCHAR **)destination = NuStringTableGetByName(tableString);
                if (*(NUWCHAR **)destination != NULL) {
                    return;
                }
            }
        }
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0abc
        NuAsciiToUnicode(*(NUWCHAR **)destination, "Not Known");
    }
}

#pragma inline_depth()

// FUNCTION: BIONICLE 0x456820
void GUI_GetStatusUnlockedMask(GUIWindow *caller, void *destination, int param) {
    char Name[32];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        sprintf(Name, "MASK_%i_NAME", Game.LastMaskUnlocked);
        if (Game.LastMaskUnlocked > -1) {
            *(NUWCHAR **)destination = NuStringTableGetByName(Name);
        }
    }
}

/* Level names in the string table are LEVEL_<name>. */
// FUNCTION: BIONICLE 0x4568c0
__inline void RemapLevelName(char *Name) {
    char temp[64];

    // STRING: BIONICLE 0x5d0ad4
    sprintf(temp, "LEVEL_%s", Name);
    NuStrCpy(Name, temp);
}

// FUNCTION: BIONICLE 0x456910
void GUI_GetStatusUnlockedLevel(GUIWindow *caller, void *destination, int param) {
    char Name[32];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (Game.LastLevelUnlocked > 0) {
            NuStrCpy(Name, Game.LevelsAvailable->LevelName[Game.LastLevelUnlocked]);
        } else {
            // STRING: BIONICLE 0x5d0ae0
            sprintf(Name, "No Level Unlocked");
        }
        RemapLevelName(Name);
        *(NUWCHAR **)destination = NuStringTableGetByName(Name);
    }
}

// FUNCTION: BIONICLE 0x4569f0
void GUI_GetStatusUnlockedAchievment(GUIWindow *caller, void *destination, int param) {
    char Name[32];

    if (theGuiMaker != NULL) {
        if (Game.LastAchievmentUnlocked >= 0) {
            // STRING: BIONICLE 0x5d0b0c
            sprintf(Name, "Achievement_%d", Game.LastAchievmentUnlocked);
        } else {
            // STRING: BIONICLE 0x5d0af4
            sprintf(Name, "No Achievement Unlocked");
        }
        *(NUWCHAR **)destination = NuStringTableGetByName(Name);
    }
}

// FUNCTION: BIONICLE 0x456a60
void GUI_GetStatusUnlockedPiraka(GUIWindow *caller, void *destination, int param) {
    char Name[32];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (Game.LastPirakaUnlocked > 0) {
            *(NUWCHAR **)destination = NuStringTableGetByName(PirakaName[Game.LastPirakaUnlocked]);
            return;
        }
        // STRING: BIONICLE 0x5d0b1c
        sprintf(Name, "No Piraka Unlocked");
        NuAsciiToUnicode(*(NUWCHAR **)destination, Name);
    }
}

// FUNCTION: BIONICLE 0x456b20
void GUI_GetStatusComplete(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL) {
        switch (Game.LastLevelCompleted) {
        case 1:
            // STRING: BIONICLE 0x5d0b6c
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Standard");
            break;
        case 2:
            // STRING: BIONICLE 0x5d0b5c
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Bronze");
            break;
        case 3:
            // STRING: BIONICLE 0x5d0b4c
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Silver");
            break;
        case 4:
            // STRING: BIONICLE 0x5d0b40
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Gold");
            break;
        default:
            // STRING: BIONICLE 0x5d0b30
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Failed");
            break;
        }
    }
}

/* The lego counters' shared state (GUI_GetTotalLegoCount / GUI_GetStatusLegoCount / GUI_GetLegoCount). */
// GLOBAL: BIONICLE 0x6506a4
static float LegoLastScore;

// GLOBAL: BIONICLE 0x6506a0
static float LegoDelta;

// GLOBAL: BIONICLE 0x6506ac
static float LegoSeekA;

// GLOBAL: BIONICLE 0x6506a8
static float LegoSeekB;

// GLOBAL: BIONICLE 0x650900
static int LegoLastCount;

// GLOBAL: BIONICLE 0x603d1c
static int LegoCountVal = 0;

// GLOBAL: BIONICLE 0x603d20
static int LegoFontW = 14;

// GLOBAL: BIONICLE 0x603d24
static int LegoFontH = 12;

extern int DAT_0065069c;
extern int LegoCountGot;
extern float CALCPOW_0_75f;
extern float CALCPOW_0_03f;
extern float CALCPOW_0_1f;

// FUNCTION: BIONICLE 0x456490
void GUI_GetTotalLegoCount(GUIWindow *caller, void *destination, int param) {
    float lastScore = LegoLastScore;
    int score;

    *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
    LegoLastScore = (float)(TheProfile.TotalLegoCollected - TheProfile.TotalLegoSpent);
    LegoDelta = LegoLastScore - lastScore;
    if (Game.Paused() == 0) {
        LegoFontW = 8;
        LegoFontH = 8;
        caller->style[0] = caller->style[1];
        score = TheProfile.TotalLegoCollected - TheProfile.TotalLegoSpent;
        if ((int)LegoLastScore > score) {
            LegoCountVal = (int)LegoLastScore;
            caller->style[0] = caller->style[2];
            NewSeekHalfLife(&LegoSeekA, 11.0f, CALCPOW_0_75f);
            NewSeekHalfLife(&LegoSeekB, 11.0f, CALCPOW_0_75f);
            DAT_0065069c = 1;
        } else if (LegoLastScore + 0.5f < (float)score) {
            LegoCountVal = (int)LegoLastScore;
            caller->style[0] = caller->style[3];
            NewSeekHalfLife(&LegoSeekA, 11.0f, CALCPOW_0_75f);
            NewSeekHalfLife(&LegoSeekB, 11.0f, CALCPOW_0_75f);
            DAT_0065069c = -1;
        } else {
            DAT_0065069c = 0;
            NewSeekHalfLife(&LegoSeekA, 7.0f, CALCPOW_0_75f);
            NewSeekHalfLife(&LegoSeekB, 7.0f, CALCPOW_0_75f);
        }
    }
    if (TheFrontEnd != NULL && TheFrontEnd->ShopRoom.bActive) {
        caller->style[0]->fontScale[0] = 8.0f;
        caller->style[0]->fontScale[1] = 8.0f;
    }
    GUI_SPrintInt(*(NUWCHAR **)destination, (int)LegoLastScore * 10);
}

// FUNCTION: BIONICLE 0x456670
void GUI_GetNewStatusLegoGot(GUIWindow *caller, void *destination, int param) {
    *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
    GUI_SPrintInt(*(NUWCHAR **)destination, LegoCountGot * 10);
}

// FUNCTION: BIONICLE 0x4566d0
void GUI_GetStatusLegoCount(GUIWindow *caller, void *destination, int param) {
    int Delta;

    *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
    LegoDelta = (float)Game.LevelLegoCollected - LegoLastScore;
    LegoLastScore = (float)Game.LevelLegoCollected;
    Delta = Game.LevelLegoCollected - LegoLastCount;
    LegoLastCount = Game.LevelLegoCollected;
    if (Game.Paused() == 0) {
        LegoFontW = 8;
        LegoFontH = 8;
        caller->style[0] = caller->style[1];
        if (Delta != 0) {
            LegoCountVal = Game.LevelLegoCollected * 10;
            caller->style[0] = caller->style[3];
            NewSeekHalfLife(&LegoSeekA, 11.0f, CALCPOW_0_75f);
            NewSeekHalfLife(&LegoSeekB, 11.0f, CALCPOW_0_75f);
            DAT_0065069c = -1;
        } else {
            DAT_0065069c = 0;
            NewSeekHalfLife(&LegoSeekA, 7.0f, CALCPOW_0_75f);
            NewSeekHalfLife(&LegoSeekB, 7.0f, CALCPOW_0_75f);
        }
    }
    GUI_SPrintInt(*(NUWCHAR **)destination, Game.LevelLegoCollected * 10);
}

/* The icons and styles the HUD draws with, looked up once by InitGuiGame. */
// GLOBAL: BIONICLE 0x650498
GUIIcon *Icon_EnemyHealthBar_green;

// GLOBAL: BIONICLE 0x64ee54
GUIIcon *Icon_EnemyHealthBar_red;

// GLOBAL: BIONICLE 0x64eeac
GUIIcon *Icon_EnemyHealthSur;

// GLOBAL: BIONICLE 0x650640
GUIIcon *Icon_radar_blob_enemy;

// GLOBAL: BIONICLE 0x64ece4
GUIIcon *Icon_radar_blob_boss;

// GLOBAL: BIONICLE 0x6505bc
GUIIcon *Icon_radar_blob_mask;

// GLOBAL: BIONICLE 0x64ee58
GUIIcon *Icon_radar_blob_filled;

// GLOBAL: BIONICLE 0x64eeb4
GUIIcon *Icon_radar_blob_hollow;

// GLOBAL: BIONICLE 0x64eea0
GUIIcon *Icon_radar_blob_arrow;

// GLOBAL: BIONICLE 0x6505ac
GUIIcon *Icon_radar_blob_canister;

// GLOBAL: BIONICLE 0x64eda4
GUIIcon *Icon_zamor_sphere_gold;

// GLOBAL: BIONICLE 0x64ed80
GUIIcon *Icon_heart_gold;

// GLOBAL: BIONICLE 0x6505b8
GUIIcon *Icon_heart_silver;

// GLOBAL: BIONICLE 0x64ed30
GUIIcon *Icon_UpgradeBlock;

// GLOBAL: BIONICLE 0x64ef1c
GUIIcon *Icon_CharIconRed;

// GLOBAL: BIONICLE 0x64ed2c
GUIIcon *Icon_CharIconBlue;

// GLOBAL: BIONICLE 0x64ef34
GUIIcon *Icon_CharIconGreen;

// GLOBAL: BIONICLE 0x64ed78
GUIIcon *Icon_CharIconWhite;

// GLOBAL: BIONICLE 0x64ed88
GUIIcon *Icon_CharIconBrown;

// GLOBAL: BIONICLE 0x64ef30
GUIIcon *Icon_CharIconBlack;

// GLOBAL: BIONICLE 0x64f388
GUIIcon *Icon_upgrade_cross;

// GLOBAL: BIONICLE 0x64ed94
GUIIcon *Icon_pir_red;

// GLOBAL: BIONICLE 0x64ed98
GUIIcon *Icon_pir_blue;

// GLOBAL: BIONICLE 0x64ed9c
GUIIcon *Icon_pir_green;

// GLOBAL: BIONICLE 0x64eda0
GUIIcon *Icon_pir_white;

// GLOBAL: BIONICLE 0x64eebc
GUIIcon *Icon_Spinner;

// GLOBAL: BIONICLE 0x64f384
GUIIcon *Icon_Spinner_2;

// GLOBAL: BIONICLE 0x64eec0
GUIIcon *Icon_Canister_Silver;

// GLOBAL: BIONICLE 0x64eed0
GUIIcon *MaskIcon[6];

// GLOBAL: BIONICLE 0x64eeec
GUIIcon *Icon_CharIconGold;

// GLOBAL: BIONICLE 0x64eef0
GUIIcon *Icon_pir_red_2;

// GLOBAL: BIONICLE 0x64eef4
GUIIcon *Icon_pir_blue_2;

// GLOBAL: BIONICLE 0x64eef8
GUIIcon *Icon_pir_green_2;

// GLOBAL: BIONICLE 0x64eefc
GUIIcon *Icon_pir_white_2;

// GLOBAL: BIONICLE 0x64ef00
GUIIcon *Icon_pir_brown;

// GLOBAL: BIONICLE 0x64ef04
GUIIcon *Icon_pir_black;

// GLOBAL: BIONICLE 0x64ef08
GUIIcon *Icon_pir_ven;

// GLOBAL: BIONICLE 0x64ece8
GUIIcon *MaskSaveIcon[6];

// GLOBAL: BIONICLE 0x6505a4
GUIStyle *Style_TINTRED1;

// GLOBAL: BIONICLE 0x64edd8
GUIStyle *Style_TINTBLUE1;

// GLOBAL: BIONICLE 0x64eea4
GUIStyle *Style_TINTGREEN1;

// GLOBAL: BIONICLE 0x6505a0
GUIStyle *Style_TINTWHITE1;

// GLOBAL: BIONICLE 0x64eec8
GUIStyle *Style_TINTBROWN1;

// GLOBAL: BIONICLE 0x64ecdc
GUIStyle *Style_TINTBLACK1;

// GLOBAL: BIONICLE 0x64ecd8
GUIIcon *Icon_frame_end;

// GLOBAL: BIONICLE 0x64ed7c
GUIIcon *Icon_frame_middle;

// GLOBAL: BIONICLE 0x64ef2c
GUIIcon *Icon_canister_silver;

// GLOBAL: BIONICLE 0x6505b0
GUIIcon *Icon_canister_gold;

// GLOBAL: BIONICLE 0x64eddc
GUIIcon *Icon_can_sil_bg;

// GLOBAL: BIONICLE 0x64edd4
GUIIcon *Icon_can_gold_bg;

// GLOBAL: BIONICLE 0x64eeb0
GUIIcon *Icon_canister_null;

// GLOBAL: BIONICLE 0x64ef10
GUIIcon *Icon_can_null_sil;

// GLOBAL: BIONICLE 0x64ede4
GUIIcon *Icon_disc_bronze;

// GLOBAL: BIONICLE 0x64ede0
GUIIcon *Icon_disc_silver;

// GLOBAL: BIONICLE 0x64edd0
GUIIcon *Icon_disc_gold;

// GLOBAL: BIONICLE 0x64ece0
GUIIcon *Icon_disc_blue;

// GLOBAL: BIONICLE 0x64ed8c
GUIIcon *Icon_legoCog;

// GLOBAL: BIONICLE 0x6505a8
GUIIcon *Icon_acheiveStar;

// GLOBAL: BIONICLE 0x64eec4
GUIIcon *Icon_acheiveStarNull;

// GLOBAL: BIONICLE 0x64ef18
GUIIcon *Icon_spinner;

// GLOBAL: BIONICLE 0x64ed84
GUIIcon *Icon_spinner_2;

// FUNCTION: BIONICLE 0x455080
void InitGuiGame() {
    if (theGuiMaker != NULL) {
        // STRING: BIONICLE 0x5d0a48
        Icon_EnemyHealthBar_green = theGuiMaker->FindIcon("EnemyHealthBar_green");
        // STRING: BIONICLE 0x5d0a34
        Icon_EnemyHealthBar_red = theGuiMaker->FindIcon("EnemyHealthBar_red");
        // STRING: BIONICLE 0x5d0a24
        Icon_EnemyHealthSur = theGuiMaker->FindIcon("EnemyHealthSur");
        // STRING: BIONICLE 0x5d0a10
        Icon_radar_blob_enemy = theGuiMaker->FindIcon("radar_blob_enemy");
        // STRING: BIONICLE 0x5d0a00
        Icon_radar_blob_boss = theGuiMaker->FindIcon("radar_blob_boss");
        // STRING: BIONICLE 0x5d09f0
        Icon_radar_blob_mask = theGuiMaker->FindIcon("radar_blob_mask");
        // STRING: BIONICLE 0x5d09dc
        Icon_radar_blob_filled = theGuiMaker->FindIcon("radar_blob_filled");
        // STRING: BIONICLE 0x5d09c8
        Icon_radar_blob_hollow = theGuiMaker->FindIcon("radar_blob_hollow");
        // STRING: BIONICLE 0x5d09b4
        Icon_radar_blob_arrow = theGuiMaker->FindIcon("radar_blob_arrow");
        // STRING: BIONICLE 0x5d09a0
        Icon_radar_blob_canister = theGuiMaker->FindIcon("radar_blob_canister");
        // STRING: BIONICLE 0x5d098c
        Icon_zamor_sphere_gold = theGuiMaker->FindIcon("zamor_sphere_gold");
        // STRING: BIONICLE 0x5d0980
        Icon_heart_gold = theGuiMaker->FindIcon("heart_gold");
        // STRING: BIONICLE 0x5d0970
        Icon_heart_silver = theGuiMaker->FindIcon("heart_silver");
        // STRING: BIONICLE 0x5d0960
        Icon_UpgradeBlock = theGuiMaker->FindIcon("UpgradeBlock");
        // STRING: BIONICLE 0x5d0954
        Icon_CharIconRed = theGuiMaker->FindIcon("CharIconRed");
        // STRING: BIONICLE 0x5d0944
        Icon_CharIconBlue = theGuiMaker->FindIcon("CharIconBlue");
        // STRING: BIONICLE 0x5d0934
        Icon_CharIconGreen = theGuiMaker->FindIcon("CharIconGreen");
        // STRING: BIONICLE 0x5d0924
        Icon_CharIconWhite = theGuiMaker->FindIcon("CharIconWhite");
        // STRING: BIONICLE 0x5d0914
        Icon_CharIconBrown = theGuiMaker->FindIcon("CharIconBrown");
        // STRING: BIONICLE 0x5d0904
        Icon_CharIconBlack = theGuiMaker->FindIcon("CharIconBlack");
        // STRING: BIONICLE 0x5d08f4
        Icon_upgrade_cross = theGuiMaker->FindIcon("upgrade_cross");
        // STRING: BIONICLE 0x5d08ec
        Icon_pir_red = theGuiMaker->FindIcon("pir_red");
        // STRING: BIONICLE 0x5d08e0
        Icon_pir_blue = theGuiMaker->FindIcon("pir_blue");
        // STRING: BIONICLE 0x5d08d4
        Icon_pir_green = theGuiMaker->FindIcon("pir_green");
        // STRING: BIONICLE 0x5d08c8
        Icon_pir_white = theGuiMaker->FindIcon("pir_white");
        // STRING: BIONICLE 0x5d08c0
        Icon_Spinner = theGuiMaker->FindIcon("Spinner");
        Icon_Spinner_2 = theGuiMaker->FindIcon("Spinner");
        // STRING: BIONICLE 0x5d08b0
        Icon_Canister_Silver = theGuiMaker->FindIcon("Canister_Silver");
        // STRING: BIONICLE 0x5d08a4
        MaskIcon[0] = theGuiMaker->FindIcon("red_mask");
        // STRING: BIONICLE 0x5d0898
        MaskIcon[1] = theGuiMaker->FindIcon("blue_mask");
        // STRING: BIONICLE 0x5d088c
        MaskIcon[2] = theGuiMaker->FindIcon("green_mask");
        // STRING: BIONICLE 0x5d0880
        MaskIcon[3] = theGuiMaker->FindIcon("white_mask");
        // STRING: BIONICLE 0x5d0874
        MaskIcon[4] = theGuiMaker->FindIcon("brown_mask");
        // STRING: BIONICLE 0x5d0868
        MaskIcon[5] = theGuiMaker->FindIcon("black_mask");
        // STRING: BIONICLE 0x5d0858
        Icon_CharIconGold = theGuiMaker->FindIcon("CharIconGold");
        Icon_pir_red_2 = theGuiMaker->FindIcon("pir_red");
        Icon_pir_blue_2 = theGuiMaker->FindIcon("pir_blue");
        Icon_pir_green_2 = theGuiMaker->FindIcon("pir_green");
        Icon_pir_white_2 = theGuiMaker->FindIcon("pir_white");
        // STRING: BIONICLE 0x5d084c
        Icon_pir_brown = theGuiMaker->FindIcon("pir_brown");
        // STRING: BIONICLE 0x5d0840
        Icon_pir_black = theGuiMaker->FindIcon("pir_black");
        // STRING: BIONICLE 0x5d0838
        Icon_pir_ven = theGuiMaker->FindIcon("pir_ven");
        // STRING: BIONICLE 0x5d0828
        MaskSaveIcon[0] = theGuiMaker->FindIcon("red_mask_save");
        // STRING: BIONICLE 0x5d0818
        MaskSaveIcon[1] = theGuiMaker->FindIcon("blue_mask_save");
        // STRING: BIONICLE 0x5d0808
        MaskSaveIcon[2] = theGuiMaker->FindIcon("green_mask_save");
        // STRING: BIONICLE 0x5d07f8
        MaskSaveIcon[3] = theGuiMaker->FindIcon("white_mask_save");
        // STRING: BIONICLE 0x5d07e8
        MaskSaveIcon[4] = theGuiMaker->FindIcon("brown_mask_save");
        // STRING: BIONICLE 0x5d07d8
        MaskSaveIcon[5] = theGuiMaker->FindIcon("black_mask_save");
        // STRING: BIONICLE 0x5d07cc
        Style_TINTRED1 = theGuiMaker->FindStyle("TINTRED1");
        // STRING: BIONICLE 0x5d07c0
        Style_TINTBLUE1 = theGuiMaker->FindStyle("TINTBLUE1");
        // STRING: BIONICLE 0x5d07b4
        Style_TINTGREEN1 = theGuiMaker->FindStyle("TINTGREEN1");
        // STRING: BIONICLE 0x5d07a8
        Style_TINTWHITE1 = theGuiMaker->FindStyle("TINTWHITE1");
        // STRING: BIONICLE 0x5d079c
        Style_TINTBROWN1 = theGuiMaker->FindStyle("TINTBROWN1");
        // STRING: BIONICLE 0x5d0790
        Style_TINTBLACK1 = theGuiMaker->FindStyle("TINTBLACK1");
        // STRING: BIONICLE 0x5d0784
        Icon_frame_end = theGuiMaker->FindIcon("frame_end");
        // STRING: BIONICLE 0x5d0774
        Icon_frame_middle = theGuiMaker->FindIcon("frame_middle");
        // STRING: BIONICLE 0x5d0764
        Icon_canister_silver = theGuiMaker->FindIcon("canister_silver");
        // STRING: BIONICLE 0x5d0754
        Icon_canister_gold = theGuiMaker->FindIcon("canister_gold");
        // STRING: BIONICLE 0x5d0748
        Icon_can_sil_bg = theGuiMaker->FindIcon("can_sil_bg");
        // STRING: BIONICLE 0x5d073c
        Icon_can_gold_bg = theGuiMaker->FindIcon("can_gold_bg");
        // STRING: BIONICLE 0x5d072c
        Icon_canister_null = theGuiMaker->FindIcon("canister_null");
        // STRING: BIONICLE 0x5d071c
        Icon_can_null_sil = theGuiMaker->FindIcon("can_null_sil");
        // STRING: BIONICLE 0x5d0710
        Icon_disc_bronze = theGuiMaker->FindIcon("disc_bronze");
        // STRING: BIONICLE 0x5d0704
        Icon_disc_silver = theGuiMaker->FindIcon("disc_silver");
        // STRING: BIONICLE 0x5d06f8
        Icon_disc_gold = theGuiMaker->FindIcon("disc_gold");
        // STRING: BIONICLE 0x5d06ec
        Icon_disc_blue = theGuiMaker->FindIcon("disc_blue");
        // STRING: BIONICLE 0x5d06e4
        Icon_legoCog = theGuiMaker->FindIcon("legoCog");
        // STRING: BIONICLE 0x5d06d8
        Icon_acheiveStar = theGuiMaker->FindIcon("acheiveStar");
        // STRING: BIONICLE 0x5d06c8
        Icon_acheiveStarNull = theGuiMaker->FindIcon("acheiveStarNull");
        // STRING: BIONICLE 0x5d06c0
        Icon_spinner = theGuiMaker->FindIcon("spinner");
        Icon_spinner_2 = theGuiMaker->FindIcon("spinner");
    }
}

/* The status screen's completion medal for the level just played (the pending completion state). */
// FUNCTION: BIONICLE 0x456bb0
void GUI_GetStatusCompleteIcon(GUIWindow *caller, void *destination, int param) {
    int c;

    if (theGuiMaker != NULL && Game.LevelsAvailable != NULL) {
        c = 0;
        if (Game.LevelsAvailable->CompletionId[Game.LastLevelPlayed] > 0) {
            c = TheProfile.LevelCompletePendingState;
        }
        switch (c) {
        case 1:
            *(GUIIcon **)destination = Icon_disc_blue;
            break;
        case 2:
            *(GUIIcon **)destination = Icon_disc_bronze;
            break;
        case 3:
            *(GUIIcon **)destination = Icon_disc_silver;
            break;
        case 4:
            *(GUIIcon **)destination = Icon_disc_gold;
            break;
        default:
            *(GUIIcon **)destination = Icon_disc_blue;
            break;
        }
    }
}

/* The medal the status screen shows for the level before (-1: none). */
// GLOBAL: BIONICLE 0x603d28
static int StatusLastComplete = -1;

// FUNCTION: BIONICLE 0x456c40
void GUI_GetStatusLastCompleteIcon(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && Game.LevelsAvailable != NULL && StatusLastComplete >= 0) {
        switch (StatusLastComplete) {
        case 1:
            *(GUIIcon **)destination = Icon_disc_blue;
            break;
        case 2:
            *(GUIIcon **)destination = Icon_disc_bronze;
            break;
        case 3:
            *(GUIIcon **)destination = Icon_disc_silver;
            break;
        case 4:
            *(GUIIcon **)destination = Icon_disc_gold;
            break;
        default:
            *(GUIIcon **)destination = NULL;
            break;
        }
    }
}

/* The memory card slot picker's flash timer. */
// GLOBAL: BIONICLE 0x64f380
float MemFlash;

/* The save slot icon of the memory card slot the window belongs to (its mask), pulsing while it is selected. */
// FUNCTION: BIONICLE 0x456cc0
void GUI_MemActiveSlot(GUIWindow *caller, void *destination, int param) {
    int slot;
    MemCardInfoStuff *info;

    if (caller->parent != NULL) {
        slot = TheProfile.FindMemCardSlot(caller);
        if (slot < 0) {
            return;
        }
        info = &TheProfile.MemCardInfo[slot];
        if (info->Selected != 0) {
            if (MemFlash > 1.0f) {
                MemFlash -= 1.0f;
            } else {
                MemFlash = FRAMETIME + MemFlash;
            }
        }
        if (info->active != 0) {
            *(GUIIcon **)destination = MaskSaveIcon[slot];
            return;
        }
    }
    *(GUIIcon **)destination = NULL;
}

extern NAMEID BossCDataNameList[];

// FUNCTION: BIONICLE 0x456d40
void GUI_GetStatusUnlockedCharacter(GUIWindow *caller, void *destination, int param) {
    char Name[32];
    int id;

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (Game.LevelsAvailable != NULL) {
            if (param == 0 && (id = Game.LevelsAvailable->UnlockBonusId[Game.LastLevelPlayed]) != -1) {
                sprintf(Name, "%s", ConvertIdToName(BossCDataNameList, id));
            } else if (param != 0 && (id = Game.LastUnlockedChar) != -1) {
                sprintf(Name, "%s", ConvertIdToName(BossCDataNameList, id));
            } else {
                // STRING: BIONICLE 0x5d0b7c
                sprintf(Name, "None Unlocked");
            }
            NuAsciiToUnicode(*(NUWCHAR **)destination, Name);
        }
    }
}

// FUNCTION: BIONICLE 0x457220
void GUI_DrawBossMaskIcon(GUIWindow *caller, GUINamed *param) {
    if (theCreatureManager->BossCreature != NULL && theGuiMaker != NULL && caller != NULL && caller->icon != NULL &&
        caller->icon->image != NULL && caller->icon->image->mtl != NULL && theCreatureManager->BossMaskIcon != NULL) {
        theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 0.0f, theCreatureManager->BossMaskIcon->col,
                             theCreatureManager->BossMaskIcon->image->mtl);
    }
}

/* The level screen's canister counters: the silver ones (one counter) and the gold ones (four
 * slots) fade in as they are collected. The scale is the window's size factor (1.0). */
// GLOBAL: BIONICLE 0x650734
static float SilvAlpha;

// GLOBAL: BIONICLE 0x650738
static float LevelCharAlpha;

// GLOBAL: BIONICLE 0x65073c
static int SilvField3c;

// GLOBAL: BIONICLE 0x650740
static int SilvField40;

// GLOBAL: BIONICLE 0x650744
static int SilvCount;

// GLOBAL: BIONICLE 0x650748
static int GoldCount;

// GLOBAL: BIONICLE 0x65074c
static int SilvState;

// GLOBAL: BIONICLE 0x650750
static int LevelCharState;

// GLOBAL: BIONICLE 0x650754
int SilvTotal;

// GLOBAL: BIONICLE 0x650758
int GoldTotal;

// GLOBAL: BIONICLE 0x65075c
static float GoldAlpha[4];

// GLOBAL: BIONICLE 0x65076c
static int GoldField6c[4];

// GLOBAL: BIONICLE 0x65077c
static float GoldPulse[4];

// GLOBAL: BIONICLE 0x65078c
static int GoldState[4];

// GLOBAL: BIONICLE 0x604df4
static float SilvScale = 1.0f;

// GLOBAL: BIONICLE 0x604df8
static float GoldScale[4] = {1.0f, 1.0f, 1.0f, 1.0f};

extern int NumSilverCanisters;
extern int SilverCanistersGot[6];
extern int NumGoldCanisters;
extern int GoldCanistersGot[4];
extern int GotLevelBoss; /* LoadingScreen.cpp */
extern float CALCPOW_0_25f;
extern "C" float SlowButSafeDiv(float Numerator, float Denominator);

/* SlowButSafeDiv, inline (the PS2's header version) where the original inlines it. */
static __forceinline float SafeDivInline(float Numerator, float Denominator) {
    if (Numerator != 0.0f && Denominator != 0.0f) {
        return Numerator / Denominator;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x45a560
void GUI_InitNewCannistersSilv(GUIWindow *caller, GUINamed *param) {
    SilvCount = 0;
    SilvTotal = 0;
    SilvAlpha = 0.0f;
    SilvScale = 1.0f;
    SilvField3c = 0;
    SilvField40 = 0;
}

// FUNCTION: BIONICLE 0x45a590
void GUI_InitNewCannistersGold(GUIWindow *caller, GUINamed *param) {
    int which = (int)param;

    GoldCount = 0;
    GoldTotal = 0;
    GoldAlpha[which] = 0.0f;
    GoldScale[which] = 1.0f;
    GoldField6c[which] = 0;
    GoldPulse[which] = 0.0f;
}

// FUNCTION: BIONICLE 0x45a5d0
void GUI_ProcessSilverCanChris(GUIWindow *caller, GUINamed *param) {
    int i;

    if (theGuiMaker != NULL && caller != NULL) {
        SilvTotal = 0;
        for (i = 0; i < NumSilverCanisters; i++) {
            if (SilverCanistersGot[i] != 0) {
                SilvTotal++;
            }
        }
        if (SilvState == 1 && SilvTotal < 5) {
            SilvState = 0;
        }
        switch (SilvState) {
        case 0:
            SilvAlpha = 0.25f;
            if (SilvTotal >= 5) {
                SilvState = 1;
            }
            break;
        case 1:
            SilvAlpha = 1.0f;
            break;
        case 2:
            SilvAlpha = 1.0f;
            SilvState = 1;
            break;
        case 3:
            NewSeekHalfLife(&SilvAlpha, 0.25f, CALCPOW_0_25f);
            NewSeekHalfLife(&SilvAlpha, 1.0f, CALCPOW_0_25f);
            break;
        }
        SilvCount = SilvTotal;
    }
}

// FUNCTION: BIONICLE 0x45a6e0
void GUI_DrawSilverCanChris(GUIWindow *caller, GUINamed *param) {
    NUCOLOUR32 col;
    float width;
    float height;
    GUIMaker *gm = theGuiMaker;

    if (gm != NULL && caller != NULL && Game.LoadingMasksMtl[4] != NULL) {
        col = 0x80808080;
        switch (SilvState) {
        case 1:
            col = ((int)(SilvAlpha * 128.0f) << 24) | 0x808080;
            break;
        case 0:
        case 2:
        case 3:
            col = (int)(SilvAlpha * 128.0f) << 24;
            break;
        }
        width = SilvScale * caller->w;
        height = SilvScale * caller->h;
        gm->DrawBox(-SlowButSafeDiv(width - caller->w, 2.0f), -SlowButSafeDiv(height - caller->h, 2.0f), width,
                             height, 0.0f, 0.0f, 0.0f, col, Game.LoadingMasksMtl[4]);
    }
}

// FUNCTION: BIONICLE 0x45a7e0
void GUI_ProcessLevelChar(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL) {
        LevelCharState = GotLevelBoss != 0;
        switch (LevelCharState) {
        case 0:
            NewSeekHalfLife(&LevelCharAlpha, 0.25f, CALCPOW_0_25f);
            break;
        case 1:
            NewSeekHalfLife(&LevelCharAlpha, 1.0f, CALCPOW_0_25f);
            break;
        }
    }
}

// FUNCTION: BIONICLE 0x45a840
void GUI_DrawLevelChar(GUIWindow *caller, GUINamed *param) {
    NUCOLOUR32 col;
    float width;
    float height;
    float xOffset;
    float yOffset;

    if (theGuiMaker != NULL && caller != NULL) {
        col = 0x80808080;
        switch (LevelCharState) {
        case 0:
            col = (int)(LevelCharAlpha * 128.0f) << 24;
            break;
        case 1:
            col = ((int)(LevelCharAlpha * 128.0f) << 24) | 0x808080;
            break;
        }
        width = caller->w;
        height = caller->h;
        xOffset = -SafeDivInline(width - caller->w, 2.0f);
        yOffset = -SafeDivInline(height - caller->h, 2.0f);
        theGuiMaker->DrawBox(xOffset, yOffset, width, height, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, col, Game.LoadingMasksMtl[5]);
    }
}

// FUNCTION: BIONICLE 0x45a950
void GUI_ProcessGoldCanChris(GUIWindow *caller, GUINamed *param) {
    int i;

    if (theGuiMaker != NULL && caller != NULL) {
        GoldTotal = 0;
        for (i = 0; i < NumGoldCanisters; i++) {
            if (GoldCanistersGot[i] != 0) {
                GoldTotal++;
            }
        }
        for (i = 0; i < 4; i++) {
            if (GoldState[i] == 1 && GoldCanistersGot[i] == 0) {
                GoldState[i] = 0;
            }
            switch (GoldState[i]) {
            case 0:
                GoldAlpha[i] = 0.25f;
                if (GoldCanistersGot[i] != 0) {
                    GoldPulse[i] = 0.5f;
                    GoldState[i] = 2;
                }
                break;
            case 1:
                GoldAlpha[i] = 1.0f;
                break;
            case 2:
                GoldAlpha[i] = 1.0f;
                GoldState[i] = 1;
                break;
            case 3:
                NewSeekHalfLife(&GoldAlpha[i], 1.0f, CALCPOW_0_25f);
                break;
            }
        }
        GoldCount = GoldTotal;
    }
}

/* The gold canister slots' draw offsets (the four corners of a 2x2 block). */
// GLOBAL: BIONICLE 0x603dc0
static float GoldOffset[4][2] = {{-30.0f, -30.0f}, {30.0f, -30.0f}, {-30.0f, 30.0f}, {30.0f, 30.0f}};

// FUNCTION: BIONICLE 0x45aa60
void GUI_DrawGoldCanChris(GUIWindow *caller, GUINamed *param) {
    NUCOLOUR32 col;
    float width;
    float height;
    float xOffset;
    float yOffset;
    int i;

    if (theGuiMaker != NULL && caller != NULL) {
        col = 0x80808080;
        for (i = 0; i < 4; i++) {
            switch (GoldState[i]) {
            case 1:
                col = ((int)(GoldAlpha[i] * 128.0f) << 24) | 0x808080;
                break;
            case 0:
            case 2:
            case 3:
                col = (int)(GoldAlpha[i] * 128.0f) << 24;
                break;
            }
            width = GoldScale[i] * caller->w;
            height = GoldScale[i] * caller->h;
            xOffset = -SafeDivInline(width - caller->w, 2.0f);
            yOffset = -SafeDivInline(height - caller->h, 2.0f);
            theGuiMaker->DrawBox(xOffset + GoldOffset[i][0], yOffset + GoldOffset[i][1], width, height, 0.0f, 0.0f, 1.0f,
                                 1.0f, 0.0f, 0.0f, 0.0f, col, Game.LoadingMasksMtl[i]);
        }
    }
}

/* The lego cog on the lego counter: spins faster while lego is being collected. */
// GLOBAL: BIONICLE 0x65079c
static float SpinAngle;

// GLOBAL: BIONICLE 0x6507a0
static float SpinSpeed;

// GLOBAL: BIONICLE 0x6507a4
static float SpinSfxTime;

extern float DAT_0069a9c8;
extern float DAT_0069a9e8;

// FUNCTION: BIONICLE 0x45abb0
void GUI_DrawLegoSpinner(GUIWindow *caller, GUINamed *param) {
    float newResetSfxTime;

    if (theGuiMaker != NULL && caller != NULL) {
        if (LegoDelta > 1.0f) {
            NewSeekHalfLife(&SpinSpeed, 5.0f, DAT_0069a9c8);
            newResetSfxTime = 1.0f / SpinSpeed;
            if (SpinSfxTime < 0.18f) {
                newResetSfxTime = 0.18f;
            }
            if (ProcessTimer(SpinSfxTime)) {
                PlayStatusSfx(3);
                SpinSfxTime = newResetSfxTime;
            }
        } else {
            NewSeekHalfLife(&SpinSpeed, 0.0f, CALCPOW_0_25f);
        }
        SpinAngle = SpinAngle + SpinSpeed;
        theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, Icon_legoCog->u, Icon_legoCog->v, Icon_legoCog->w,
                             Icon_legoCog->h, SpinAngle, caller->w, caller->h * 0.5f, Icon_legoCog->col,
                             Icon_legoCog->image->mtl);
        theGuiMaker->DrawBox(caller->w, 0.0f, caller->w, caller->h, Icon_legoCog->w, Icon_legoCog->v, Icon_legoCog->u,
                             Icon_legoCog->h, SpinAngle, 0.0f, caller->h * 0.5f, Icon_legoCog->col,
                             Icon_legoCog->image->mtl);
    }
}

extern float DAT_006507a8;
extern float DAT_006507ac;
extern float DAT_006507b0;

// FUNCTION: BIONICLE 0x45ad10
void GUI_UpdateCanisterPulse(GUIWindow *caller, GUINamed *param) {
    if (DAT_006507a8 < 1.0f) {
        DAT_006507a8 = FRAMETIME + DAT_006507a8;
    } else {
        DAT_006507a8 = 1.0f;
    }
    if (DAT_006507ac < 1.0f) {
        DAT_006507ac = DAT_006507ac + FRAMETIME;
    } else {
        DAT_006507ac = 1.0f;
    }
}

// FUNCTION: BIONICLE 0x45ad80
void GUI_DrawCannister(GUIWindow *caller, GUINamed *param) {
    float PlusScale;
    int which = (int)param;
    float *timer;
    float width;
    float height;

    if (theGuiMaker != NULL && caller != NULL && caller->icon != NULL) {
        timer = &(&DAT_006507b0)[which];
        if (*timer > 0.0f) {
            if ((&DAT_006507a8)[which] < 0.3f) {
                (&DAT_006507a8)[which] = FRAMETIME + (&DAT_006507a8)[which];
            } else {
                (&DAT_006507a8)[which] = (&DAT_006507a8)[which] - 0.3f;
            }
            *timer = *timer - FRAMETIME;
        } else {
            *timer = 0.0f;
        }
        PlusScale = NU_SIN_LUT((int)(((&DAT_006507a8)[which] * 3.3333333f) * 65536.0f)) * *timer * 0.3f;
        height = PlusScale * caller->h;
        width = PlusScale * caller->w;
        theGuiMaker->DrawBox(width * -0.5f, height * -0.5f, width + caller->w, height + caller->h, 0.0f, 0.0f, 0.0f,
                             caller->icon->col, caller->icon->image->mtl);
    }
}

// FUNCTION: BIONICLE 0x45aeb0
void GUI_ShopConfirm(GUIWindow *caller, GUINamed *param) {
    int value;

    if (theGuiMaker != NULL && caller != NULL && TheFrontEnd != NULL) {
        value = (param != (GUINamed *)1) + 2;
        if (value > 0 || value <= 3) {
            TheFrontEnd->ShopRoom.ConfirmValue = value;
        }
    }
}

// FUNCTION: BIONICLE 0x45aef0
void GUI_DrawToaUpgradeBar(GUIWindow *caller, GUINamed *param) {
    int level;

    if (TheFrontEnd != NULL && theGuiMaker != NULL) {
        caller->Animate(DAT_0069a9e8);
        level = TheFrontEnd->ShopRoom.GetToaLevel((int)param - 1);
        caller->SetTarget(caller->GetStartX() + level * 33, caller->GetCurrentY());
    }
}

// FUNCTION: BIONICLE 0x45af60
void GUI_ActivateConfirm(GUIWindow *caller, GUINamed *param) {
    if (TheFrontEnd != NULL && theGuiMaker != NULL) {
        TheFrontEnd->ShopRoom.ConfirmValue = 1;
    }
}

extern "C" void NuEmptyFolded();

// FUNCTION: BIONICLE 0x45af80
void GUI_ToggleVibration(GUIWindow *caller, GUINamed *param) {
    GUIButton *button;

    if (theGuiMaker != NULL && caller != NULL && !(caller->animdir < 0.0f)) {
        button = caller->bolt_on_button;
        if (button->slider_value == 0) {
            button->slider_value = 1;
            ((void (*)(int, int))NuEmptyFolded)(0, 0);
            ((void (*)(int, NUPAD *))NuEmptyFolded)(0, jpad[0]);
            ((void (*)(NUPAD *, float, int, int, int))NuEmptyFolded)(jpad[0], 0.1f, 0, 0, 0);
            TheProfile.Preferences.Vibration = (char)button->slider_value;
            return;
        } else {
            button->slider_value = 0;
            TheProfile.Preferences.Vibration = (char)button->slider_value;
        }
    }
}

// FUNCTION: BIONICLE 0x45b010
void GUI_ToggleWidescreen(GUIWindow *caller, GUINamed *param) {
    GUIButton *button;

    if (theGuiMaker != NULL && caller != NULL && !(caller->animdir < 0.0f)) {
        button = caller->bolt_on_button;
        button->slider_value = button->slider_value == 0;
        TheProfile.SetPrefWideScreen(button->slider_value);
    }
}

// FUNCTION: BIONICLE 0x45b060
void GUI_ToggleInvert(GUIWindow *caller, GUINamed *param) {
    GUIButton *button;

    if (theGuiMaker != NULL && caller != NULL && !(caller->animdir < 0.0f)) {
        button = caller->bolt_on_button;
        button->slider_value = button->slider_value == 0;
        TheProfile.Preferences.Field1c = button->slider_value;
    }
}

// FUNCTION: BIONICLE 0x45b0b0
void GUI_ToggleJonMode(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL && !(caller->animdir < 0.0f)) {
        Game.GenFlags[0x7f] = Game.GenFlags[0x7f] == 0;
    }
}

// FUNCTION: BIONICLE 0x45b0f0
void GUI_CharWallPipLinkUp(GUIWindow *caller, GUINamed *param) {
    float x;
    float y;
    float w;
    float h;
    GUIWindow *p;

    if (theGuiMaker != NULL && caller != NULL) {
        x = caller->x;
        y = caller->y;
        w = caller->w;
        h = caller->h;
        for (p = caller->parent; p != NULL; p = p->parent) {
            x += p->x;
            y += p->y;
        }
        TheFrontEnd->UnlockRoom.CharWall.ProcessLinkUpWindow(x, y * 0.46666667f, w, h * 0.46666667f);
    }
}

// FUNCTION: BIONICLE 0x45b170
void GUI_UpgradeToaPipLinkUp(GUIWindow *caller, GUINamed *param) {
    float x;
    float y;
    float w;
    float h;
    GUIWindow *p;

    if (theGuiMaker != NULL && caller != NULL) {
        x = caller->x;
        y = caller->y;
        w = caller->w;
        h = caller->h;
        for (p = caller->parent; p != NULL; p = p->parent) {
            x += p->x;
            y += p->y;
        }
        TheFrontEnd->ShopRoom.ProcessLinkUpWindow(x - 5.0f, y * 0.46666667f - 4.0f, w + 16.5f, h * 0.46666667f + 10.0f);
    }
}

// FUNCTION: BIONICLE 0x45b850
void GUI_MoveCogsWeapon(GUIWindow *caller, GUINamed *param) {
    float x;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        x = (float)(TheFrontEnd->ShopRoom.GetToaLevel(2) * 17 + 15);
        caller->SetTarget(x, caller->GetCurrentY());
        caller->Activate(1);
        caller->Animate(FRAMETIME);
    }
}

// FUNCTION: BIONICLE 0x45b8c0
void GUI_MoveCogsAbility(GUIWindow *caller, GUINamed *param) {
    float x;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        x = (float)(TheFrontEnd->ShopRoom.GetToaLevel(1) * 17 + 15);
        caller->SetTarget(x, caller->GetCurrentY());
        caller->Activate(1);
    }
}

// FUNCTION: BIONICLE 0x45b920
void GUI_MoveCogsHealth(GUIWindow *caller, GUINamed *param) {
    float x;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        x = (float)(TheFrontEnd->ShopRoom.GetToaLevel(0) * 17 + 15);
        caller->SetTarget(x, caller->GetCurrentY());
        caller->Activate(1);
    }
}

/* The angle (in 1/65536 turns) of the pulsing alpha. */
// GLOBAL: BIONICLE 0x6507c8
static float PulseAngle;

// FUNCTION: BIONICLE 0x45b980
void GUI_ResetPulseAngle(GUIWindow *caller, GUINamed *param) {
    PulseAngle = 0.0f;
}

// FUNCTION: BIONICLE 0x45b990
void GUI_BluntPulsateAlpha(GUIWindow *caller, GUINamed *param) {
    if (caller != NULL && theGuiMaker != NULL) {
        PulseAngle = PulseAngle + (float)(int)(FRAMETIME * 65536.0f);
        caller->alpha = (NU_SIN_LUT((int)PulseAngle) + 1.0f) * 0.5f;
    }
}

/* The video modes the options screen offers (width, height). */
// GLOBAL: BIONICLE 0x603df8
static int ResolutionTable[9][2] = {{640, 480},  {720, 576},  {800, 600},   {1024, 768}, {1152, 864},
                                    {1280, 960}, {1280, 1024}, {1360, 1024}, {1600, 1200}};

extern "C" unsigned int PCGetScreenWidth(void);
extern "C" unsigned int PCGetScreenHeight(void);

/* The display's refresh rates for the chosen size (filled by PCGetRefreshRates). */
// GLOBAL: BIONICLE 0x64f398
static int RefreshRates[32];

extern int DAT_0063a280;
extern "C" int PCGetRefreshRates(int width, int height, int *rates);
extern "C" int PCDisplayGetField188(void);
extern "C" int PCPickClosestValue(int unused, int *values, int count);
extern "C" void PCSetVideoMode(int width, int height, int refresh, int windowed);

// FUNCTION: BIONICLE 0x45b9f0
void GUI_AdjustRes(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;
    int sel;
    int *size;
    int count;
    int closest;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d0dac
        w = theGuiMaker->FindWindowIncChildren("Resolution");
        if (w != NULL) {
            sel = w->bolt_on_button->slider_value;
            PCDisplayGetField188();
            size = ResolutionTable[sel];
            count = PCGetRefreshRates(size[0], size[1], RefreshRates);
            if (count != 0) {
                closest = PCPickClosestValue(size[0], RefreshRates, count);
                if (PCGetScreenWidth() != size[0] || PCGetScreenHeight() != size[1]) {
                    PCSetVideoMode(size[0], size[1], closest, DAT_0063a280);
                    PCSetConfigValue(0, size[0]);
                    PCSetConfigValue(1, size[1]);
                    TheProfile.WriteNuConfig();
                }
                theGuiMaker->Backout(caller, 0);
            } else {
                // STRING: BIONICLE 0x5d0d9c
                theGuiMaker->ActivateWindow("UnsupportedRes", 1);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x45baf0
void GUI_GetCurrentRes(GUIWindow *caller, GUINamed *param) {
    unsigned int width = PCGetScreenWidth();
    unsigned int height = PCGetScreenHeight();
    int i;

    if (width != 0 && height != 0) {
        for (i = 0; i < 9; i++) {
            if (ResolutionTable[i][0] == width && ResolutionTable[i][1] == height) {
                if (i > -1) {
                    caller->bolt_on_button->slider_value = i;
                    return;
                }
                break;
            }
        }
        caller->bolt_on_button->slider_value = 0;
    }
}

/* The level select cursor's smoothed position. */
// GLOBAL: BIONICLE 0x6507cc
static float LvlSelPos;

// GLOBAL: BIONICLE 0x6507d0
static float LvlSelSeek;

// FUNCTION: BIONICLE 0x45bb50
void GUI_MoveLvlSel(GUIWindow *caller, GUINamed *param) {
    int sel;
    float yy;
    GUIWindow *p;

    if (theGuiMaker != NULL && caller != NULL) {
        sel = caller->GetDepthFromParent() + 1;
        if (caller->state == 1) {
            NewSeekHalfLife(&LvlSelSeek, (float)sel * caller->h, CALCPOW_0_03f);
        }
        yy = 0.0f;
        for (p = caller->parent; p != NULL; p = p->parent) {
            yy += (int)p->y;
        }
        LvlSelPos = LvlSelSeek + caller->y;
    }
}

// FUNCTION: BIONICLE 0x45bbd0
void GUI_LevelSelPos(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && caller != NULL) {
        if (TheLevelManager != NULL) {
            *(float *)destination = LvlSelPos;
        } else {
            *(int *)destination = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x45bc10
void GUI_GetRackColour(GUIWindow *caller, GUINamed *param) {
    GUIStyle *old = caller->style[0];

    caller->style[0] = theGuiMaker->FindStyle(TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 0 ? "TINTRED1" :
                                              // STRING: BIONICLE 0x5d0dc4
                                              "WHITE128");
    if (caller->style[0] == NULL) {
        caller->style[0] = old;
    }
    if (TheFrontEnd->ShopRoom.GetToaLevel(TheFrontEnd->ShopRoom.GetUpgradeAttrib()) == 10) {
        // STRING: BIONICLE 0x5d0db8
        caller->style[0] = theGuiMaker->FindStyle("GOLDSTYLE");
    }
}

// FUNCTION: BIONICLE 0x45bc90
void GUI_GetRackColour2(GUIWindow *caller, GUINamed *param) {
    GUIStyle *old = caller->style[0];

    caller->style[0] = theGuiMaker->FindStyle(TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 1 ? "TINTRED1" : "WHITE128");
    if (caller->style[0] == NULL) {
        caller->style[0] = old;
    }
}

// FUNCTION: BIONICLE 0x45bcd0
void GUI_GetRackColour1(GUIWindow *caller, GUINamed *param) {
    GUIStyle *old = caller->style[0];

    caller->style[0] = theGuiMaker->FindStyle(TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 2 ? "TINTRED1" : "WHITE128");
    if (caller->style[0] == NULL) {
        caller->style[0] = old;
    }
}

#pragma inline_depth(0)
// FUNCTION: BIONICLE 0x45bd10
void GUI_GetAbilityUpgradeText(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (TheFrontEnd->ShopRoom.GetToaLevel(1) != 10) {
            // STRING: BIONICLE 0x5d0de4
            NuSPrintfW(*(NUWCHAR **)destination, NuStringTableGetByName("PURCHASE_ARMOURA"),
                       TheProfile.GetToaAbilityLevel(TheFrontEnd->ShopRoom.GetCurSelectedToa()));
        } else {
            // STRING: BIONICLE 0x5d0dd0
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("PURCHASE_ARMOURB"));
        }
    }
}
#pragma inline_depth()

/* The number of achievements the player has (set by the status screen). */
// GLOBAL: BIONICLE 0x650728
static int AchieveCount;

// FUNCTION: BIONICLE 0x45bda0
void GUI_GetNumAcheive(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        GUI_SPrintInt(*(NUWCHAR **)destination, AchieveCount);
    }
}

#pragma inline_depth(0)
// FUNCTION: BIONICLE 0x45be00
void GUI_GameProgress(GUIWindow *caller, void *destination, int param) {
    NUWCHAR number[16];

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0df8
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("GAMEPROGRESS"));
        TheProfile.CalcGameCompletion();
        GUI_SPrintInt(number, (int)TheProfile.GameCompletion);
        NuStrCatW(*(NUWCHAR **)destination, number);
        // STRING: BIONICLE 0x5cfc28
        NuStrCatW(*(NUWCHAR **)destination, (NUWCHAR *)L"%");
    }
}

// FUNCTION: BIONICLE 0x45c0a0
void GUI_GetHealthUpgradeText(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (TheFrontEnd->ShopRoom.GetToaLevel(0) < 10) {
            NuSPrintfW(*(NUWCHAR **)destination, NuStringTableGetByName("PURCHASE_ARMOURA"),
                       TheProfile.ToaStrengthLevel[TheFrontEnd->ShopRoom.GetCurSelectedToa()] + 1);
        } else {
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("PURCHASE_ARMOURB"));
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetById(TheFrontEnd->ShopRoom.GetAttribName()));
        }
    }
}

// FUNCTION: BIONICLE 0x45c150
void GUI_GetWeaponUpgradeText(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
    }
}
#pragma inline_depth()

/* Set by the video option setters when a setting changed (applied when the options are left). */
// GLOBAL: BIONICLE 0x6507f0
static int VideoOptionsChanged;

extern "C" void PCSetConfigValue(int index, int value);

// FUNCTION: BIONICLE 0x45c450
void GUI_SetHiDef(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;
    int value;

    // STRING: BIONICLE 0x5d0e14
    w = theGuiMaker->FindWindowIncChildren("HiDefTex");
    if (w != NULL && w->bolt_on_button != NULL) {
        value = w->bolt_on_button->slider_value;
        if (value != PCGetConfigValue(0x14)) {
            TheProfile.Preferences.Field18 = (char)value;
            VideoOptionsChanged = 1;
            PCSetConfigValue(0x14, value);
        }
    }
}

// FUNCTION: BIONICLE 0x45c4a0
void GUI_GetCurHiRes(GUIWindow *caller, GUINamed *param) {
    GUIButton *button;

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        button->slider_value = PCGetConfigValue(0x14);
    }
}

// FUNCTION: BIONICLE 0x45c4d0
void GUI_SetShader(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;
    short s;
    int value;

    // STRING: BIONICLE 0x5d0e20
    w = theGuiMaker->FindWindowIncChildren("Shader");
    if (w != NULL && w->bolt_on_button != NULL) {
        s = w->bolt_on_button->slider_value;
        value = s;
        if (PCGetConfigValue(0x13) != value + 1) {
            PCSetConfigValue(0x13, s != 0 ? value + 1 : value);
            VideoOptionsChanged = 1;
        }
    }
}

/* The brightness and gamma sliders (the slider's value, and the setting's). */
// GLOBAL: BIONICLE 0x603e40
float GammaSlider = 6.0f;

// GLOBAL: BIONICLE 0x603e44
static float GammaCurrent = 6.0f;

// GLOBAL: BIONICLE 0x603e48
float BrightSlider = 6.0f;

// GLOBAL: BIONICLE 0x603e4c
static float BrightCurrent = 6.0f;

// FUNCTION: BIONICLE 0x45c530
void GUI_GetCurBright(GUIWindow *caller, GUINamed *param) {
    GUIButton *button;

    BrightCurrent = (float)PCGetConfigValue(0x16);
    button = caller->bolt_on_button;
    if (button != NULL) {
        button->slider_value = (short)(int)BrightCurrent;
    }
}

// FUNCTION: BIONICLE 0x45c570
void GUI_GetCurGamma(GUIWindow *caller, GUINamed *param) {
    GUIButton *button;

    GammaCurrent = (float)PCGetConfigValue(0x17);
    button = caller->bolt_on_button;
    if (button != NULL) {
        button->slider_value = (short)(int)GammaCurrent;
    }
}

// FUNCTION: BIONICLE 0x45c5b0
void GUI_SetBrightness(GUIWindow *caller, GUINamed *param) {
    if (BrightCurrent != BrightSlider) {
        PCSetConfigValue(0x16, (int)BrightSlider);
    }
}

// FUNCTION: BIONICLE 0x45c5f0
void GUI_SetGamma(GUIWindow *caller, GUINamed *param) {
    if (GammaCurrent != GammaSlider) {
        PCSetConfigValue(0x17, (int)GammaSlider);
    }
}

// FUNCTION: BIONICLE 0x45c750
void GUI_SetAA(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;
    GUIButton *button;
    short value;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d0e28
        w = theGuiMaker->FindWindowIncChildren("Antialias");
        if (w != NULL && w->bolt_on_button != NULL) {
            button = w->bolt_on_button;
            value = button->slider_value;
            if (PCGetConfigValue(10) != value) {
                VideoOptionsChanged = 1;
                PCSetConfigValue(10, value);
            }
        }
    }
}

extern "C" {
PC_INPUT_RUNTIME *PcInput_GetRuntime(void);
void PcInput_CopyBindings(int port, int to_shared);
void PcInput_ClearBindings(int port, int shared);
void PcInput_RebindAction(int axis, int active, int port, unsigned int kind, int value, int unknown, int shared);
int PcInput_ScanForAnyInput(unsigned int excluded, char keyboard_only, int *kind, int *value);
void NuPadSetStatus(int gamepad, int active);
void NuPadMapPortToPS2Port(int gamepad, int port);
int NuPadGetFirstActivePad(void);
}
#define PcInput_GetPadPort ((int (*)(int))NuPadGetFirstActivePad)

/* How many frames ChangeControlDevice has scanned without an input (a new device needs a steady press). */
// GLOBAL: BIONICLE 0x65091d
static signed char DeviceScanFrames;

// FUNCTION: BIONICLE 0x45c7b0
void GUI_ChangeControlDevice(GUIWindow *caller, GUINamed *param) {
    PC_INPUT_RUNTIME *runtime;
    int port;
    int kind;
    int value;

    runtime = PcInput_GetRuntime();
    if (!(caller->animdir < 0.0f)) {
        port = PcInput_ScanForAnyInput(0, 1, &kind, &value);
        if (DeviceScanFrames < 4) {
            if (port < 0) {
                DeviceScanFrames++;
                return;
            }
        } else {
            if (port < 0) {
                return;
            }
            NuPadSetStatus(0, 0);
            NuPadMapPortToPS2Port(0, port);
            NuPadSetStatus(0, 1);
            runtime->BindPreferredConfig(7, port);
            PcInput_CopyBindings(PcInput_GetPadPort(0), 1);
            theGuiMaker->Backout(caller, 0);
        }
        DeviceScanFrames = 0;
    }
}

// GLOBAL: BIONICLE 0x603e50
static int ControlPad = 0;

// GLOBAL: BIONICLE 0x6507f8
int ControlChanged;

// FUNCTION: BIONICLE 0x45c870
void GUI_changeSFXVolume(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL) {
        ControlPad = PcInput_GetPadPort(0);
        PcInput_CopyBindings(ControlPad, 1);
        ControlChanged = -1;
    }
}

// FUNCTION: BIONICLE 0x45c8b0
void GUI_ResetToDefault(GUIWindow *caller, GUINamed *param) {
    PC_INPUT_CONFIG config;
    int buttons;
    int axes;
    int povs;
    int port;
    PC_INPUT_RUNTIME *runtime;

    port = PcInput_GetPadPort(0);
    runtime = PcInput_GetRuntime();
    if (runtime->FindConfig(1, port) != NULL) {
        runtime->BindPreferredConfig(1, port);
        PcInput_CopyBindings(port, 1);
        return;
    }
    runtime->GetDeviceCounts(port, &buttons, &axes, &povs);
    if (buttons >= 1 && (povs >= 1 || buttons >= 3)) {
        PcInput_ClearBindings(port, 1);
        if (axes >= 2) {
            PcInput_RebindAction(1, 1, port, 2, 1, 1, 1);
            PcInput_RebindAction(1, 2, port, 2, 1, 1, 1);
            PcInput_RebindAction(0, 1, port, 2, 0, 1, 1);
            PcInput_RebindAction(0, 2, port, 2, 0, 1, 1);
        }
        runtime->ExportConfig(port, &config);
        runtime->PromoteConfig(&config);
        runtime->BindPreferredConfig(2, port);
        return;
    }
    PcInput_ClearBindings(port, 1);
}

// FUNCTION: BIONICLE 0x45c9f0
void GUI_GetCurMouseSense(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL && caller->bolt_on_button != NULL) {
        caller->bolt_on_button->slider_value = PCGetConfigValue(9);
    }
}

// FUNCTION: BIONICLE 0x45ca30
void GUI_GetCurMouseInvert(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL && caller->bolt_on_button != NULL) {
        caller->bolt_on_button->slider_value = PCGetConfigValue(8);
    }
}

// FUNCTION: BIONICLE 0x45ca70
void GUI_ChangeMouseSens(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;
    GUIButton *button;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d0e34
        w = theGuiMaker->FindWindowIncChildren("MouseSens");
        if (w != NULL) {
            button = w->bolt_on_button;
            TheProfile.Preferences.Field20 = ((float)button->slider_value + 1.0f) * 0.4f;
            PCSetConfigValue(9, button->slider_value);
        }
        TheProfile.WriteNuConfig();
    }
}

// FUNCTION: BIONICLE 0x45cae0
void GUI_ChangeInvertY(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;
    GUIButton *button;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d0e40
        w = theGuiMaker->FindWindowIncChildren("InvertY");
        if (w != NULL) {
            button = w->bolt_on_button;
            if (button != NULL) {
                switch (button->slider_value) {
                case 0:
                    TheProfile.Preferences.Field1c = 0;
                    break;
                case 1:
                    TheProfile.Preferences.Field1c = 1;
                    break;
                default:
                    TheProfile.Preferences.Field1c = 0;
                    break;
                }
            }
            PCSetConfigValue(8, button->slider_value);
        }
    }
}

// FUNCTION: BIONICLE 0x45cb40
void GUI_AdjustScreenPos(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL && !(caller->animdir < 0.0f)) {
        TheProfile.Preferences.ScreenOffset[0] = ScreenX;
        TheProfile.Preferences.ScreenOffset[1] = ScreenY;
    }
}

/* The level select's bar: where it is going (BarX/BarY), and its state (0: at the start, 1: moving, 2: arrived). */
// GLOBAL: BIONICLE 0x6507fc
static float BarX;

// GLOBAL: BIONICLE 0x650800
static float BarY;

// GLOBAL: BIONICLE 0x650804
int BarMoving;

extern int LegoFinishedCounting; /* LoadingScreen.cpp (0x651938) */

// FUNCTION: BIONICLE 0x45cdf0
void GUI_NoteBarPosition(GUIWindow *caller, GUINamed *param) {
    GUIWindow *top;

    if (theGuiMaker != NULL && caller != NULL) {
        BarX = 0.0f;
        BarY = 0.0f;
        top = theGuiMaker->GetTopmostParent(caller);
        if (top != NULL) {
            BarX = top->x + caller->x;
            BarY = top->y + 48.0f;
        }
    }
}

/* The float's absolute value by masking its sign bit. */
static __inline float FabsMask(float f) {
    int i = *(int *)&f & 0x7fffffff;

    return *(float *)&i;
}

// FUNCTION: BIONICLE 0x45ce40
void GUI_MoveToBar(GUIWindow *caller, GUINamed *param) {
    float seekToBar;
    float result;

    if (theGuiMaker != NULL && caller != NULL) {
        result = caller->ay[0];
        if (LegoFinishedCounting == 0) {
            BarMoving = 0;
            caller->y = 190.0f;
            caller->ay[0] = 190.0f;
            caller->ay[1] = 190.0f;
            caller->ay[2] = 190.0f;
            caller->SetTarget(caller->x, 190.0f);
            if (caller->age > 0.1f) {
                caller->bolt_on_text->Draw();
            }
        } else if (LegoFinishedCounting == 1) {
            seekToBar = result - BarY;
            seekToBar = FabsMask(seekToBar);
            if (seekToBar > 5.0f) {
                BarMoving = 0;
                NewSeekLinear(&result, BarY, 150.0f, 150.0f);
                caller->SetTarget(caller->x, result);
                caller->bolt_on_text->Draw();
            } else {
                caller->SetTarget(caller->x, BarY);
                LegoFinishedCounting = 2;
                BarMoving = 1;
                caller->ActivateWithoutAnim(0);
                caller->y = 190.0f;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x45cf80
void GUI_GetTextureNow(GUIWindow *caller, GUINamed *param) {
    NUCOLOUR32 col;
    int slot;
    NUMTL *mtl;
    GUIMaker *gm = theGuiMaker;

    if (gm != NULL && caller != NULL) {
        col = ((int)(caller->aalpha[0] * 128.0f) << 24) | 0x808080;
        slot = Game.LoadingScreenCurrentSlotA;
        if (slot < 0) {
            slot = 0;
        }
        mtl = Game.LoadingScreenMtl[slot];
        if (mtl != NULL) {
            gm->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, col, mtl);
        }
    }
}

// FUNCTION: BIONICLE 0x45cff0
void GUI_GetTextureNow1(GUIWindow *caller, GUINamed *param) {
    NUCOLOUR32 col;
    int slot;
    NUMTL *mtl;
    GUIMaker *gm = theGuiMaker;

    if (gm != NULL && caller != NULL) {
        col = ((int)(caller->aalpha[0] * 128.0f) << 24) | 0x808080;
        slot = Game.LoadingScreenCurrentSlotB;
        if (slot < 0) {
            slot = 0;
        }
        mtl = Game.LoadingScreenMtl[slot];
        if (mtl != NULL) {
            gm->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, col, mtl);
        }
    }
}

// FUNCTION: BIONICLE 0x45d060
void GUI_SaveVidOptions(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;
    GUIButton *button;

    // STRING: BIONICLE 0x5d0eac
    w = theGuiMaker->FindWindowIncChildren("WidescreenPC");
    GUI_SetShader(caller, param);
    GUI_AdjustRes(caller, param);
    GUI_SetHiDef(caller, param);
    GUI_SetAA(caller, param);
    if (GammaSlider != GammaCurrent) {
        PCSetConfigValue(0x17, (int)GammaSlider);
    }
    if (BrightSlider != BrightCurrent) {
        PCSetConfigValue(0x16, (int)BrightSlider);
    }
    if (w != NULL && (button = w->bolt_on_button) != NULL) {
        PCSetConfigValue(0x15, button->slider_value);
    }
    TheProfile.WriteNuConfig();
    if (VideoOptionsChanged) {
        VideoOptionsChanged = 0;
        // STRING: BIONICLE 0x5d0e9c
        theGuiMaker->ActivateWindow("ResetChanges", 1);
    }
}

// FUNCTION: BIONICLE 0x45d150
void GUI_SaveAudioOptions(GUIWindow *caller, GUINamed *param) {
    GUIWindow *music;
    GUIWindow *sfx;

    // STRING: BIONICLE 0x5d0ec8
    music = theGuiMaker->FindWindowIncChildren("MusicVolPC");
    // STRING: BIONICLE 0x5d0ebc
    sfx = theGuiMaker->FindWindowIncChildren("SFXVolPC");
    if (music != NULL && music->bolt_on_button != NULL) {
        PCSetConfigValue(5, music->bolt_on_button->slider_value);
    }
    if (sfx != NULL && sfx->bolt_on_button != NULL) {
        PCSetConfigValue(6, sfx->bolt_on_button->slider_value);
    }
    TheProfile.WriteNuConfig();
}

extern "C" void PCSetGamma(float gamma, float brightness);

// FUNCTION: BIONICLE 0x45d1c0
void GUI_ResetChanges(GUIWindow *caller, GUINamed *param) {
    PCSetGamma(2.0f - (GammaCurrent * 0.1f + 0.5f), BrightCurrent * 0.2f);
}

/* The electric effect on the lego counter: steps through four frames of the icon. */
// GLOBAL: BIONICLE 0x65080c
static float ElectTimer;

// GLOBAL: BIONICLE 0x650810
static int ElectFrame;

// FUNCTION: BIONICLE 0x45d200
void GUI_CycleElect(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL && caller->icon != NULL && caller->icon->image != NULL &&
        caller->icon->image->mtl != NULL) {
        caller->icon->h = 0.25f;
        if (ElectTimer >= 0.05f) {
            ElectTimer = 0.0f;
            ElectFrame = ElectFrame > 2 ? 0 : ElectFrame + 1;
        } else {
            ElectTimer = FRAMETIME + ElectTimer;
        }
        if (ElectFrame < 4) {
            caller->icon->v = (float)ElectFrame * 0.25f;
        }
    }
}

// FUNCTION: BIONICLE 0x45d2b0
void GUI_DrawCharacterSelect(GUIWindow *caller, GUINamed *param) {
    int slot;
    GUIIcon *icon;
    NUCOLOUR32 col;

    if (theGuiMaker != NULL && caller != NULL && DAT_00652cbc != NULL) {
        slot = DAT_00652cbc->CurrentCharacterSlot + (int)param;
        icon = NULL;
        col = -1;
        if (slot > 6) {
            slot -= 6;
        }
        switch (slot - 1) {
        case 0:
            icon = Icon_CharIconRed;
            break;
        case 1:
            icon = Icon_CharIconBlue;
            break;
        case 2:
            icon = Icon_CharIconGreen;
            break;
        case 3:
            icon = Icon_CharIconWhite;
            break;
        case 4:
            icon = Icon_CharIconBrown;
            break;
        case 5:
            icon = Icon_CharIconBlack;
            break;
        }
        if (DAT_00652cbc->CharacterDeathTime[slot - 1] > 0.0f) {
            col = 0x80404040;
        }
        if ((int)param > 1) {
            col = (col & 0xffffff) | 0x60000000;
        }
        theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, col,
                             icon->image->mtl);
    }
}

void GUI_GiveDeathSentence(GUIWindow *caller, GUINamed *param);
extern TargetManager *TheTargetManager;

// FUNCTION: BIONICLE 0x45d3b0
void GUI_VorticesDeathSentence(GUIWindow *caller, GUINamed *param) {
    if (TheTargetManager != NULL) {
        TheTargetManager->RemoveTargetDamage(caller);
        GUI_GiveDeathSentence(caller, param);
    }
}

// FUNCTION: BIONICLE 0x45e070
void GUI_RadarAngle(GUIWindow *caller, void *destination, int param) {
    if (TheLevelManager != NULL && DAT_00652cbc != NULL) {
        *(float *)destination =
            ((float)NuAtan2D(DAT_00652cbc->CameraMtx.m[2][0], -DAT_00652cbc->CameraMtx.m[2][2]) * 1.5258789e-05f) * 360.0f +
            180.0f;
    }
}

/* The angle of the pulsating alpha (in 1/65536 turns). */
// GLOBAL: BIONICLE 0x650920
static int PulsateAngle;

// FUNCTION: BIONICLE 0x45e110
void GUI_GetPulsatingAlpha(GUIWindow *caller, void *destination, int param) {
    PulsateAngle += (int)(FRAMETIME * 21845.0f);
    *(float *)destination = (NU_SIN_LUT(PulsateAngle) + 1.0f) * 0.5f;
}

/* The "new" pop-ups' font scale pulse: set off when the pop-up value (NewStatus_NewAchievementAlpha and the like,
 * written by the pickups) rises above 0.9 after being small; it rings for three seconds. */
// GLOBAL: BIONICLE 0x650834
static float AchPrev;

// GLOBAL: BIONICLE 0x650838
static float AchTimer;

// GLOBAL: BIONICLE 0x603e60
static float AchOut = 1.0f;

// GLOBAL: BIONICLE 0x603e64
static float AchScale = 1.0f;

// GLOBAL: BIONICLE 0x603e68
static float AchTimerInit = 3.0f;

// GLOBAL: BIONICLE 0x603e6c
static float AchRate = 3.0f;

// GLOBAL: BIONICLE 0x603e70
static float AchAmp = -0.1f;

extern float NewStatus_NewAchievementAlpha;
extern float NewStatus_NewCanisterAlpha;
extern float NewStatus_NewGoldCanisterAlpha;
extern int NewStatus_NewCanisterPulse;
extern int NewStatus_NewGoldCanisterPulse;

// FUNCTION: BIONICLE 0x45e160
void GUI_GetNewAchievementAlpha(GUIWindow *caller, void *destination, int param) {
    *(float *)destination = NewStatus_NewAchievementAlpha;
    if (AchPrev < 0.1f && NewStatus_NewAchievementAlpha > 0.9f) {
        AchTimer = AchTimerInit;
        AchScale = 1.0f;
    }
    AchPrev = NewStatus_NewAchievementAlpha;
    if (AchTimer > 0.0f) {
        AchTimer = AchTimer - AchRate * FRAMETIME;
        AchScale = AchTimer / AchTimerInit;
        AchOut = AchAmp * NU_SIN_LUT((int)(AchTimer * 32768.0f)) * AchScale + 1.0f;
    } else {
        AchOut = 1.0f;
    }
    if (caller != NULL && caller->style[0] != NULL) {
        caller->style[0]->fontScale[0] = (NewStatus_NewAchievementAlpha * 0.1f + 0.9f) * AchOut * 16.0f;
        caller->style[0]->fontScale[1] = (NewStatus_NewAchievementAlpha * 0.1f + 0.9f) * AchOut * 13.0f;
    }
}

// GLOBAL: BIONICLE 0x65083c
static float CanPrev;

// GLOBAL: BIONICLE 0x650840
static float CanTimer;

// GLOBAL: BIONICLE 0x603e74
static float CanOut = 1.0f;

// GLOBAL: BIONICLE 0x603e78
static float CanScale = 1.0f;

// GLOBAL: BIONICLE 0x603e7c
static float CanTimerInit = 3.0f;

// GLOBAL: BIONICLE 0x603e80
static float CanRate = 3.0f;

// GLOBAL: BIONICLE 0x603e84
static float CanAmp = 0.1f;

// FUNCTION: BIONICLE 0x45e290
void GUI_GetNewCanisterAlpha(GUIWindow *caller, void *destination, int param) {
    *(float *)destination = NewStatus_NewCanisterAlpha;
    if ((CanPrev < 0.1f && NewStatus_NewCanisterAlpha > 0.9f) || NewStatus_NewCanisterPulse != 0) {
        CanTimer = CanTimerInit;
        CanScale = 1.0f;
        NewStatus_NewCanisterPulse = 0;
    }
    CanPrev = NewStatus_NewCanisterAlpha;
    if (CanTimer > 0.0f) {
        CanTimer = CanTimer - CanRate * FRAMETIME;
        CanScale = CanTimer / CanTimerInit;
        CanOut = CanAmp * NU_SIN_LUT((int)(CanTimer * 32768.0f)) * CanScale + 1.0f;
    } else {
        CanOut = 1.0f;
    }
    if (caller != NULL && caller->style[0] != NULL) {
        caller->style[0]->fontScale[0] = (NewStatus_NewCanisterAlpha * 0.1f + 0.9f) * CanOut * 16.0f;
        caller->style[0]->fontScale[1] = (NewStatus_NewCanisterAlpha * 0.1f + 0.9f) * CanOut * 13.0f;
    }
}

// GLOBAL: BIONICLE 0x650844
static float GoldCanPrev;

// GLOBAL: BIONICLE 0x650848
static float GoldCanTimer;

// GLOBAL: BIONICLE 0x603e88
static float GoldCanOut = 1.0f;

// GLOBAL: BIONICLE 0x603e8c
static float GoldCanScale = 1.0f;

// GLOBAL: BIONICLE 0x603e90
static float GoldCanTimerInit = 3.0f;

// GLOBAL: BIONICLE 0x603e94
static float GoldCanRate = 3.0f;

// GLOBAL: BIONICLE 0x603e98
static float GoldCanAmp = 0.1f;

// FUNCTION: BIONICLE 0x45e3d0
void GUI_GetNewGoldCanisterAlpha(GUIWindow *caller, void *destination, int param) {
    *(float *)destination = NewStatus_NewGoldCanisterAlpha;
    if ((GoldCanPrev < 0.1f && NewStatus_NewGoldCanisterAlpha > 0.9f) || NewStatus_NewGoldCanisterPulse != 0) {
        GoldCanTimer = GoldCanTimerInit;
        GoldCanScale = 1.0f;
        NewStatus_NewGoldCanisterPulse = 0;
    }
    GoldCanPrev = NewStatus_NewGoldCanisterAlpha;
    if (GoldCanTimer > 0.0f) {
        GoldCanTimer = GoldCanTimer - GoldCanRate * FRAMETIME;
        GoldCanScale = GoldCanTimer / GoldCanTimerInit;
        GoldCanOut = GoldCanAmp * NU_SIN_LUT((int)(GoldCanTimer * 32768.0f)) * GoldCanScale + 1.0f;
    } else {
        GoldCanOut = 1.0f;
    }
    if (caller != NULL && caller->style[0] != NULL) {
        caller->style[0]->fontScale[0] = (NewStatus_NewGoldCanisterAlpha * 0.1f + 0.9f) * GoldCanOut * 16.0f;
        caller->style[0]->fontScale[1] = (NewStatus_NewGoldCanisterAlpha * 0.1f + 0.9f) * GoldCanOut * 13.0f;
    }
}

// FUNCTION: BIONICLE 0x45e530
void GUI_GetStatusCanisterIcon(GUIWindow *caller, void *destination, int param) {
    int depth;
    int id;

    if (theGuiMaker != NULL && Game.LevelsAvailable != NULL) {
        depth = caller->GetDepthFromParent();
        id = Game.LevelsAvailable->UnlockBonusId[Game.LastLevelPlayed];
        if (id != -1) {
            if (TheProfile.GetRequirement(1, id / 6, id - id / 6 * 6, depth)) {
                *(GUIIcon **)destination = Icon_Canister_Silver;
                return;
            }
        }
        *(GUIIcon **)destination = Icon_Spinner_2;
    }
}

// FUNCTION: BIONICLE 0x45e5b0
void GUI_GetRequiredConstractIcon(GUIWindow *caller, void *destination, int param) {
    if (TheHelp == NULL) {
        *(GUIIcon **)destination = theGuiMaker->m_EmptyIcon;
    } else {
        *(GUIIcon **)destination = MaskIcon[TheHelp->SuggestedConstractToa];
    }
}

// FUNCTION: BIONICLE 0x45e5e0
void GUI_GetRequiredConstractChangeIcon(GUIWindow *caller, void *destination, int param) {
    if (TheHelp == NULL) {
        *(GUIIcon **)destination = theGuiMaker->m_EmptyIcon;
    } else if (TheHelp->SuggestedConstractToa != 7) {
        // STRING: BIONICLE 0x5d0f4c
        *(GUIIcon **)destination = theGuiMaker->FindIcon("ButtonTriangle");
    } else {
        // STRING: BIONICLE 0x5d0f3c
        *(GUIIcon **)destination = theGuiMaker->FindIcon("ButtonSquare");
    }
}

#pragma inline_depth(0)
// FUNCTION: BIONICLE 0x45edc0
void GUI_GetNameChar(GUIWindow *caller, void *destination, int param) {
    char Text[64];
    char Name[32];
    LOCKITEM *item;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        item = TheProfile.GetLockItem(1, TheFrontEnd->UnlockRoom.CharWall.CursorY, TheFrontEnd->UnlockRoom.CharWall.CursorX);
        if (item != NULL && item->Locked != 0) {
            if (item->NumRequirementsNeeded == 0) {
                return;
            }
            if (item->NumRequirementsNeeded > 1) {
                sprintf(Name, "%i/%i", TheProfile.GetNumRequirements(item), item->NumRequirementsNeeded);
            } else {
                Name[0] = 0;
            }
            NuUnicodeToAscii(Text, NuStringTableGetByName("LOCKED"));
            if (item->NumRequirementsNeeded > 1) {
                sprintf(Text, "%s %s", Text, Name);
            }
            NuAsciiToUnicode(*(NUWCHAR **)destination, Text);
            return;
        }
        NuStrCpy(Text, TheFrontEnd->UnlockableCharData[TheFrontEnd->UnlockRoom.CharWall.CursorY *
                                                           TheFrontEnd->UnlockRoom.CharWall.Width +
                                                       TheFrontEnd->UnlockRoom.CharWall.CursorX].Name);
        NuAsciiToUnicode(*(NUWCHAR **)destination, Text);
    }
}

// FUNCTION: BIONICLE 0x45ef10
void GUI_GetNameAchieve(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = NuStringTableGetByName(TheFrontEnd->UnlockRoom.GetCurrentSubInfo(0));
    }
}

// FUNCTION: BIONICLE 0x45ef50
void GUI_GetLevelToUnlock(GUIWindow *caller, void *destination, int param) {
    char *level;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        char Name[128] = {' '};

        level = TheFrontEnd->UnlockRoom.GetCurrentSubInfo(1);
        if (level != NULL) {
            RemapLevelName(level);
            NuStrCpy(Name, level);
            NuUnicodeToAscii(level, NuStringTableGetByName(Name));
            RemapLevelName(level);
            NuStrCpy(Name, level);
            *(NUWCHAR **)destination = NuStringTableGetByName(Name);
        } else {
            NuStrCpy(Name, "");
        }
    }
}

// FUNCTION: BIONICLE 0x45f030
void GUI_ConfirmShopBuy(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *price;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        price = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0f78
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("CONFIRMBUY"));
        GUI_SPrintInt(price, TheFrontEnd->ShopRoom.GetHintTextCost() * 10);
        NuStrCatW(*(NUWCHAR **)destination, price);
        // STRING: BIONICLE 0x5cf110
        NuStrCatW(*(NUWCHAR **)destination, (NUWCHAR *)L"?");
    }
}

// FUNCTION: BIONICLE 0x45f0b0
void GUI_ConfirmShopUpgradeBuy(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *price;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        price = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("CONFIRMBUY"));
        GUI_SPrintInt(price, TheFrontEnd->ShopRoom.GetAttribPrice(TheFrontEnd->ShopRoom.GetUpgradeAttrib()) * 10);
        NuStrCatW(*(NUWCHAR **)destination, price);
        NuStrCatW(*(NUWCHAR **)destination, (NUWCHAR *)L"?");
    }
}

// FUNCTION: BIONICLE 0x45f140
void GUI_GetShelfName(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        switch (TheFrontEnd->ShopRoom.curRow) {
        case 0:
            // STRING: BIONICLE 0x5d0f84
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("HINTS"));
            break;
        case 1:
            // STRING: BIONICLE 0x5d0f8c
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("CHEATS"));
            break;
        case 2:
            // STRING: BIONICLE 0x5d0f94
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("UPGRADES"));
            break;
        }
    }
}
#pragma inline_depth()

/* The flashing window's timer. */
// GLOBAL: BIONICLE 0x6506e4
static float FlashTimer;

// FUNCTION: BIONICLE 0x4581b0
void GUI_FlashWindow(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL) {
        if (FlashTimer > 0.0f) {
            FlashTimer = FlashTimer - FRAMETIME;
            caller->aalpha[0] = FlashTimer;
        } else {
            caller->aalpha[0] = FlashTimer = 1.0f;
        }
    }
}

/* The flame hands' pulse (the timer, and the offset of each side). */
// GLOBAL: BIONICLE 0x6506e8
static float FlameTimer;

// GLOBAL: BIONICLE 0x6506ec
static float FlameOffsetA;

// GLOBAL: BIONICLE 0x6506f0
static float FlameOffsetB;

// FUNCTION: BIONICLE 0x458200
void GUI_PulseFlameHands(GUIWindow *caller, GUINamed *param) {
    float x;

    if (theGuiMaker != NULL && caller != NULL) {
        if (caller->angle < 180.0f) {
            if (FlameTimer > 0.0f) {
                FlameTimer = FlameTimer - FRAMETIME;
            } else {
                FlameTimer = 3.0f;
            }
        }
        if (caller->angle < 180.0f) {
            FlameOffsetA = NU_SIN_LUT((int)((FlameTimer * 0.33333334f) * 65536.0f)) * 4.0f;
        } else {
            FlameOffsetB = NU_SIN_LUT((int)((FlameTimer * 0.33333334f) * 65536.0f)) * -4.0f;
        }
        x = FlameOffsetA;
        if (!(caller->angle < 180.0f)) {
            x = FlameOffsetB;
        }
        theGuiMaker->DrawBox(x, 0.0f, caller->w, caller->h, 0.0f, 0.0f,
                             caller->icon->w, caller->icon->h, 0.0f, 0.0f, 0.0f, caller->icon->col,
                             caller->icon->image->mtl);
    }
}

/* The boss health hearts (a column of two per tenth of the boss's health). */
// GLOBAL: BIONICLE 0x64ef38
static BOSSHEART BossHearts[10][2];

// FUNCTION: BIONICLE 0x457180
void InitBossHearts() {
    int i;
    int j;

    memset(BossHearts, 0, sizeof(BossHearts));
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 2; j++) {
            BossHearts[i][j].HealthMax = ((float)i + 0.5f) * 0.1f + 0.001f;
            BossHearts[i][j].HealthMin = (float)i * 0.1f + 0.001f;
            BossHearts[i][j].PrevScale = 1.0f;
            BossHearts[i][j].TargetScale = 1.0f;
            BossHearts[i][j].CurrentScale = 1.0f;
            BossHearts[i][j].PulseTime = 0.0f;
        }
    }
}

struct AIMESSAGESYS_s;
struct AIMESSAGE;
extern "C" float GetAIMessage(AIMESSAGESYS_s *sys, char *name, AIMESSAGE *message);
#define AIMESSAGES (*(AIMESSAGESYS_s **)(DAT_0064dc80 + 0x1564))

// FUNCTION: BIONICLE 0x455cc0
void GUI_QuitLevel(GUIWindow *caller, GUINamed *param) {
    if (DAT_00648c40 != 0) {
        if (Game.Field108 != 0) {
            Game.Field108 = 0;
        } else {
            Game.QuitFlag3c8 = 1;
            Game.DemoPan = 1;
            ChangeLevel("FrontEnd_Hub", 2);
            return;
        }
    }
    Game.LastLevelPlayed = Game.LevelsAvailable->CurrentLevelSlot;
    if (Game.GenFlags[0x4c] != 1) {
        Game.GenFlags[0x4c] = 2;
    }
    if (TheFrontEnd != NULL) {
        Game.GenFlags[0x4c] = 0;
    }
    if (Game.GenFlags[0x2c] != 0) {
        Game.Reset();
        Game.DemoPan = 1;
        theGuiMaker->GetTopmostParent(caller)->Activate(0);
        return;
    }
    // STRING: BIONICLE 0x5d0a90
    if (Game.LastLevelCompleted != 0 && GetAIMessage(AIMESSAGES, "GoToCredits", NULL) == 1.0f) {
        goto credits;
    }
    if (GetAIMessage(AIMESSAGES, "GoToCredits", NULL) == 3.0f) {
    credits:
        Game.Field108 = 1;
        // STRING: BIONICLE 0x5c92b0
        ChangeLevel("Credits", 0);
        return;
    }
    if (Game.LastLevelCompleted != 0 && GetAIMessage(AIMESSAGES, "GoToCredits", NULL) == 2.0f) {
        // STRING: BIONICLE 0x5d0a88
        ChangeLevel("Outro", 0);
        TheProfile.EverPlayedOutro = 1;
        return;
    }
    if (Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed] != 0) {
        // STRING: BIONICLE 0x5d0a7c
        ChangeLevel("Pirakabeach", 2);
    } else {
        ChangeLevel("FrontEnd_Hub", 2);
    }
}

extern "C" int freedebkeyptr;

// FUNCTION: BIONICLE 0x45e680
void GUI_GetLegoCount(GUIWindow *caller, void *destination, int param) {
    int lego;

    *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
    if (Game.GenFlags[0x12] != 0) {
        GUI_SPrintInt(*(NUWCHAR **)destination, freedebkeyptr);
        return;
    }
    if (Game.Paused() == 0) {
        if (Game.LevelsAvailable->CurrentLevelSlot == 3 || Game.LevelsAvailable->CurrentLevelSlot == 4) {
            lego = TheProfile.TotalLegoCollected - TheProfile.TotalLegoSpent;
        } else {
            lego = (int)DAT_00652cbc->CollectedLegoCount;
        }
        if (caller->style[0]->fontScale[0] != (float)LegoFontW) {
            float scale = caller->style[0]->fontScale[0];

            NewSeekHalfLife(&scale, (float)LegoFontW, CALCPOW_0_1f);
            caller->style[0]->fontScale[0] = (float)(int)scale;
        }
        if (caller->style[0]->fontScale[1] != (float)LegoFontH) {
            float scale = caller->style[0]->fontScale[1];

            NewSeekHalfLife(&scale, (float)LegoFontH, CALCPOW_0_1f);
            caller->style[0]->fontScale[1] = (float)(int)scale;
        }
        LegoFontW = 14;
        LegoFontH = 12;
        if (lego > LegoCountVal) {
            LegoCountVal = lego;
            caller->style[0]->fontScale[0] = 28.0f;
            caller->style[0]->fontScale[1] = 24.0f;
            DAT_0065069c = 1;
        } else if ((int)DAT_00652cbc->CollectedLegoCount < LegoCountVal) {
            DAT_0065069c = -1;
            LegoCountVal = lego;
        } else {
            DAT_0065069c = 0;
        }
    }
    GUI_SPrintInt(*(NUWCHAR **)destination, LegoCountVal * 10);
}

// FUNCTION: BIONICLE 0x45e870
void GUI_GetVorticesLegoRem(GUIWindow *caller, void *destination, int param) {
    int i;
    int count;
    TargetInfo *target;

    if (TheTargetManager != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        count = 0;
        target = NULL;
        for (i = 0; i < 10; i++) {
            if (TheTargetManager->TargetHealthBars[i].window == caller) {
                target = TheTargetManager->TargetHealthBars[i].Target;
                count = (int)TheTargetManager->TargetHealthBars[i].newHealth;
                if (count < 0) {
                    count = 0;
                }
                break;
            }
        }
        if (Game.Paused() == 0 && target != NULL) {
            caller->style[1]->fontScale[0] = (float)LegoFontW;
            caller->style[1]->fontScale[1] = (float)LegoFontH;
        }
        GUI_SPrintInt(*(NUWCHAR **)destination, count);
    }
}

/* The Zamor counter's last shown value and font size. */
// GLOBAL: BIONICLE 0x603e9c
static int ZamorLast = 0;

// GLOBAL: BIONICLE 0x603ea0
static int ZamorFontW = 14;

// GLOBAL: BIONICLE 0x603ea4
static int ZamorFontH = 12;

#pragma inline_depth(0)
// FUNCTION: BIONICLE 0x45e950
void GUI_GetZamorCount(GUIWindow *caller, void *destination, int param) {
    int cur;

    if (DAT_00652cbc != NULL && theGuiMaker != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (Game.GenFlags[0x12] != 0) {
            GUI_SPrintInt(*(NUWCHAR **)destination, freedebkeyptr);
            return;
        }
        if (Game.Paused() == 0) {
                if (caller->style[0]->fontScale[0] != (float)ZamorFontW) {
                float scale = caller->style[0]->fontScale[0];

                NewSeekHalfLife(&scale, (float)ZamorFontW, CALCPOW_0_1f);
                caller->style[0]->fontScale[0] = (float)(int)scale;
            }
                if (caller->style[0]->fontScale[1] != (float)ZamorFontH) {
                float scale = caller->style[0]->fontScale[1];

                NewSeekHalfLife(&scale, (float)ZamorFontH, CALCPOW_0_1f);
                caller->style[0]->fontScale[1] = (float)(int)scale;
            }
            cur = DAT_00652cbc->CurrentZamorsCount;
            ZamorFontW = 14;
            ZamorFontH = 12;
            if (cur > ZamorLast) {
                ZamorLast = cur;
            } else if (cur >= ZamorLast) {
                GUI_SPrintInt(*(NUWCHAR **)destination, ZamorLast);
                return;
            } else {
                ZamorLast = ZamorLast - 5;
                if (cur > ZamorLast) {
                    ZamorLast = cur;
                }
            }
            caller->style[0]->fontScale[0] = 28.0f;
            caller->style[0]->fontScale[1] = 24.0f;
        }
        GUI_SPrintInt(*(NUWCHAR **)destination, ZamorLast);
    }
}
#pragma inline_depth()

/* The Zamor meter's pulses: one per eighth of the gold mode price the Lego count passes. */
// GLOBAL: BIONICLE 0x603da0
static float ZamorPulseScale[7] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

// GLOBAL: BIONICLE 0x650700
static float ZamorPulse[7];

// FUNCTION: BIONICLE 0x458ca0
void PulseZamor() {
    int i;

    for (i = 0; i < 7; i++) {
        if (DAT_00652cbc->GoldModePrice * ((float)i * 0.125f) < DAT_00652cbc->CurrentLegoCount &&
            DAT_00652cbc->GoldModePrice * ((float)(i + 1) * 0.125f) >= DAT_00652cbc->CurrentLegoCount) {
            ZamorPulseScale[i] = 3.0f;
            ZamorPulse[i] = 1.0f;
        }
    }
}

/* PART3-END (new code goes above this line) */
// FUNCTION: BIONICLE 0x45d3e0
void GUI_ToggleGenFlag(GUIWindow *caller, GUINamed *param) {
    int i;
    int id;

    i = caller->GetDepthFromParent();
    if (i < Game.GenFlagCount) {
        id = GenFlagLists[0].list[i].Id;
        Game.GenFlags[id] = Game.GenFlags[id] == 0;
    }
}

// FUNCTION: BIONICLE 0x45d410
void GUI_ToggleGodMode(GUIWindow *caller, GUINamed *param) {
    Game.GenFlags[2] = Game.GenFlags[2] == 0;
}

// FUNCTION: BIONICLE 0x45d430
void GUI_GiveAllToa(GUIWindow *caller, GUINamed *param) {
    Game.GenFlags[5] = 1;
    if (theGuiMaker != NULL) {
        Game.Pause(0);
        theGuiMaker->GetTopmostParent(caller)->Activate(0);
    }
}

// FUNCTION: BIONICLE 0x45d470
void GUI_JumpToCheckpoint(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL && DAT_00652cbc != NULL) {
        int i = caller->GetDepthFromParent();
        DAT_00652cbc->ResetToCheckpoint(i, 0);
    }
}

// FUNCTION: BIONICLE 0x45d4a0
void GUI_StoreOptions(GUIWindow *caller, GUINamed *param) {
    TheProfile.NewBackupPreferences[0] = TheProfile.Preferences;
}

// FUNCTION: BIONICLE 0x45d4c0
void GUI_RecoverOptions(GUIWindow *caller, GUINamed *param) {
    TheProfile.Preferences = TheProfile.NewBackupPreferences[0];
    Game.SetScreenOffsets(1);
}

// FUNCTION: BIONICLE 0x45d4f0
void GUI_StoreOptions1(GUIWindow *caller, GUINamed *param) {
    TheProfile.NewBackupPreferences[1] = TheProfile.Preferences;
}

// FUNCTION: BIONICLE 0x45d510
void GUI_RecoverOptions1(GUIWindow *caller, GUINamed *param) {
    TheProfile.Preferences = TheProfile.NewBackupPreferences[1];
    Game.SetScreenOffsets(1);
}

/* The button's parameter is stored in debug flag 0x8f. */
// FUNCTION: BIONICLE 0x45dfd0
void GUI_SetFlag8f(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL) {
        Game.GenFlags[0x8f] = (char)(int)param;
    }
}

// FUNCTION: BIONICLE 0x45e000
void GUI_SelectLanguage360(GUIWindow *caller, GUINamed *param) {
    NuLanguageSet(caller->GetDepthFromParent() == 1 ? 8 : 1);
    theGuiMaker->SetLanguage(NuLanguageGet());
}

// FUNCTION: BIONICLE 0x45e030
void GUI_AnimAngle(GUIWindow *caller, void *destination, int param) {
    if (TheLevelManager != NULL) {
        *(float *)destination = TheLevelManager->anim_rotate;
    }
}

// FUNCTION: BIONICLE 0x45e050
void GUI_AnimAngle2(GUIWindow *caller, void *destination, int param) {
    if (TheLevelManager != NULL) {
        *(float *)destination = TheLevelManager->anim_rotate2;
    }
}

/* The language flags, one per button position. */
// GLOBAL: BIONICLE 0x65065c
static GUIIcon *FlagIcons[6];

// GLOBAL: BIONICLE 0x603ccc
static char *FlagIconName[6] = {
    // STRING: BIONICLE 0x5cdcc0
    "FlagEnglish",
    // STRING: BIONICLE 0x5cdcb4
    "FlagFrench",
    // STRING: BIONICLE 0x5cdca8
    "FlagItalian",
    // STRING: BIONICLE 0x5cdc9c
    "FlagGerman",
    // STRING: BIONICLE 0x5cdc90
    "FlagSpanish",
    // STRING: BIONICLE 0x5cdc84
    "FlagDanish",
};

// FUNCTION: BIONICLE 0x45e0c0
void GUI_GetFlagIcon(GUIWindow *caller, void *destination, int param) {
    int i;
    GUIIcon *icon;

    i = caller->GetDepthFromParent();
    if (FlagIcons[i] == NULL) {
        icon = theGuiMaker->FindIcon(FlagIconName[i]);
        FlagIcons[i] = icon;
        *(GUIIcon **)destination = icon;
    } else {
        *(GUIIcon **)destination = FlagIcons[i];
    }
}

// FUNCTION: BIONICLE 0x45e510
void GUI_GetNumHealthBars(GUIWindow *caller, void *destination, int param) {
    *(int *)destination = 0;
    if (DAT_00652cbc != NULL) {
        *(int *)destination = DAT_00652cbc->HealthBars;
    }
}

// FUNCTION: BIONICLE 0x45e630
void GUI_GetTimeStamp(GUIWindow *caller, void *destination, int param) {
    *(int *)destination = 0;
}

// FUNCTION: BIONICLE 0x45e640
void GUI_DisableWhileAutosaving(GUIWindow *caller, void *destination, int param) {
    *(int *)destination = 1;
    if (DAT_006c9578 != 0) {
        *(int *)destination = 0;
    }
}

// FUNCTION: BIONICLE 0x45e660
void GUI_GetNumArenaCreatures(GUIWindow *caller, void *destination, int param) {
    *(int *)destination = *(int *)(DAT_006509e8 + 0x144) + 1;
}

// FUNCTION: BIONICLE 0x45ead0
void GUI_GetNumGenFlags(GUIWindow *caller, void *destination, int param) {
    *(int *)destination = Game.GenFlagCount;
}

// FUNCTION: BIONICLE 0x45eae0
void GUI_GetGenFlagText(GUIWindow *caller, void *destination, int param) {
    char Name[256];
    int i;
    NAMEID *list;

    if (theGuiMaker != NULL && caller != NULL) {
        i = caller->GetDepthFromParent();
        if (i < Game.GenFlagCount) {
            list = GenFlagLists[0].list;
            *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
            NuStrCpy(Name, list[i].Name);
            sprintf(Name, "%s %d", Name, Game.GenFlags[list[i].Id]);
            NuAsciiToUnicode(*(NUWCHAR **)destination, Name);
        }
    }
}

// FUNCTION: BIONICLE 0x45eb90
void GUI_GetCannisterTextSilv(GUIWindow *caller, void *destination, int param) {
    char Name[256];

    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0f64
        sprintf(Name, "%i/%i", TheLevelManager->CollCannisters, 5);
        NuAsciiToUnicode(*(NUWCHAR **)destination, Name);
    }
}

// FUNCTION: BIONICLE 0x45ec10
void GUI_GetCannisterTextGold(GUIWindow *caller, void *destination, int param) {
    char Name[256];

    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        sprintf(Name, "%i/%i", TheLevelManager->CollBonCannisters, 4);
        NuAsciiToUnicode(*(NUWCHAR **)destination, Name);
    }
}

// FUNCTION: BIONICLE 0x45ec90
void GUI_GetNumCheckpoints(GUIWindow *caller, void *destination, int param) {
    if (TheLevelManager != NULL) {
        *(int *)destination = TheLevelManager->NumCheckpoints;
    }
}

// FUNCTION: BIONICLE 0x45ecb0
void GUI_GetJumpCheckpointText(GUIWindow *caller, void *destination, int param) {
    int i;

    if (theGuiMaker != NULL && caller != NULL && TheLevelManager != NULL) {
        i = caller->GetDepthFromParent();
        if (i < TheLevelManager->NumCheckpoints) {
            *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
            NuAsciiToUnicode(*(NUWCHAR **)destination, TheLevelManager->CheckpointData[i].Bounds->Name);
        }
    }
}

// FUNCTION: BIONICLE 0x45ed20
void GUI_GetGodModeText(GUIWindow *caller, void *destination, int param) {
    char Name[256];

    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0f6c
        NuStrCpy(Name, "GOD MODE...");
        // STRING: BIONICLE 0x5d0628
        NuStrCat(Name, Game.GenFlags[2] != 0 ? "ON" : "OFF");
        NuAsciiToUnicode(*(NUWCHAR **)destination, Name);
    }
}

/* The pause text's width, kept for the cursor (PS2 currentTextLength). */
// GLOBAL: BIONICLE 0x603d4c
static float currentTextLength = 1.0f;

// FUNCTION: BIONICLE 0x457e40
void GUI_StashPauseTextLength(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL) {
        currentTextLength = theGuiMaker->GetTopmostParent(caller)->GetTextPixelsWide();
    }
}

/* The options sliders: "GetCurrent*" sets a slider from the setting, "*Process" applies the
 * slider (after it moved) to the setting. */
// FUNCTION: BIONICLE 0x457e70
void GUI_GetCurrentSFXVol(GUIWindow *caller, GUINamed *param) {
    GUIButton *b = caller->bolt_on_button;

    if (b != NULL) {
        b->slider_value = PCGetConfigValue(6);
    }
}

#pragma optimize("p", on)
// FUNCTION: BIONICLE 0x457e90
void GUI_SFXVolProcess(GUIWindow *caller, GUINamed *param) {
    GUIButton *b;
    float vol;

    if (!(caller->animdir < 0.0f)) {
        b = caller->bolt_on_button;
        vol = (float)b->slider_value / (b->slider_max - b->slider_min);
        if (TheProfile.Preferences.SFXVol != vol) {
            SetSoundVolume(vol);
            TheProfile.SetPrefSFXVolume(vol);
        }
    }
}

#pragma optimize("p", off)
// FUNCTION: BIONICLE 0x457f00
void GUI_GetCurrentMusicVol(GUIWindow *caller, GUINamed *param) {
    GUIButton *b = caller->bolt_on_button;

    b->slider_value = PCGetConfigValue(5);
}

/* (the PS2's motion blur slider is the mouse sensitivity on the PC) */
// FUNCTION: BIONICLE 0x457f20
void GUI_GetCurrentMotionBlur(GUIWindow *caller, GUINamed *param) {
    caller->bolt_on_button->slider_value = (short)(int)TheProfile.Preferences.MouseSens;
}

// FUNCTION: BIONICLE 0x457f40
void GUI_GetCurrentAdof(GUIWindow *caller, GUINamed *param) {
    caller->bolt_on_button->slider_value = (short)TheProfile.Preferences.InvertedLookup;
}

// FUNCTION: BIONICLE 0x457f60
void GUI_GetCurrentScreenPosX(GUIWindow *caller, GUINamed *param) {
    caller->bolt_on_button->slider_value = (short)TheProfile.Preferences.ScreenOffset[0];
    ScreenX = (short)TheProfile.Preferences.ScreenOffset[0];
}

// FUNCTION: BIONICLE 0x457f90
void GUI_GetCurrentScreenPosY(GUIWindow *caller, GUINamed *param) {
    caller->bolt_on_button->slider_value = (short)TheProfile.Preferences.ScreenOffset[1];
    ScreenY = (short)TheProfile.Preferences.ScreenOffset[1];
}

#pragma optimize("p", on)
// FUNCTION: BIONICLE 0x457fc0
void GUI_MusicVolProcess(GUIWindow *caller, GUINamed *param) {
    GUIButton *b;
    float vol;

    if (!(caller->animdir < 0.0f)) {
        b = caller->bolt_on_button;
        vol = (float)b->slider_value / (b->slider_max - b->slider_min);
        if (TheProfile.Preferences.MusicVol != vol) {
            SetMusicVolume(vol);
            TheProfile.SetPrefMusicVolume(vol);
        }
    }
}

// FUNCTION: BIONICLE 0x458030
void GUI_MotionBlurProcess(GUIWindow *caller, GUINamed *param) {
    float sens;

    if (!(caller->animdir < 0.0f)) {
        sens = (float)caller->bolt_on_button->slider_value;
        if (TheProfile.Preferences.MouseSens != sens) {
            TheProfile.SetPrefMouseSens(sens);
        }
    }
}

// FUNCTION: BIONICLE 0x458080
void GUI_AdofProcess(GUIWindow *caller, GUINamed *param) {
    float v;

    if (!(caller->animdir < 0.0f)) {
        v = (float)caller->bolt_on_button->slider_value;
        if ((float)TheProfile.Preferences.InvertedLookup != v) {
            TheProfile.SetPrefLookupInverted((int)v);
        }
    }
}

#pragma optimize("p", off)
// FUNCTION: BIONICLE 0x4580d0
void GUI_ScreenPosProcessX(GUIWindow *caller, GUINamed *param) {
    int v;

    if (!(caller->animdir < 0.0f)) {
        v = caller->bolt_on_button->slider_value;
        TheProfile.Preferences.ScreenOffset[0] = v;
        Game.SetScreenOffsets(1);
        ScreenX = v;
    }
}

// FUNCTION: BIONICLE 0x458110
void GUI_ScreenPosProcessY(GUIWindow *caller, GUINamed *param) {
    int v;

    if (!(caller->animdir < 0.0f)) {
        v = caller->bolt_on_button->slider_value;
        TheProfile.Preferences.ScreenOffset[1] = v;
        Game.SetScreenOffsets(1);
        ScreenY = v;
    }
}

// FUNCTION: BIONICLE 0x458150
void GUI_GetCurrentInvert(GUIWindow *caller, GUINamed *param) {
    caller->bolt_on_button->slider_value = PCGetConfigValue(8);
}

// FUNCTION: BIONICLE 0x458170
void GUI_GetCurrentVibration(GUIWindow *caller, GUINamed *param) {
    short v = TheProfile.Preferences.Vibration != 0;

    caller->bolt_on_button->slider_value = v;
}

// FUNCTION: BIONICLE 0x458190
void GUI_GetCurrentWidescreen(GUIWindow *caller, GUINamed *param) {
    caller->bolt_on_button->slider_value = PCGetConfigValue(0x15);
}

// FUNCTION: BIONICLE 0x45be90
void GUI_PulsateHealth(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        if (caller != NULL) {
            if (TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 0) {
                caller->alpha = 1.0f;
            } else {
                caller->alpha = 0.0f;
            }
            if (TheFrontEnd->ShopRoom.GetToaLevel(0) == 10) {
                caller->state = SELECTED;
                caller->alpha = 1.0f;
            } else {
                caller->state = ENABLED;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x45bf00
void GUI_PulsateAbility(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        if (caller != NULL) {
            if (TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 1) {
                caller->alpha = 1.0f;
            } else {
                caller->alpha = 0.0f;
            }
            if (TheFrontEnd->ShopRoom.GetToaLevel(1) == 10) {
                caller->state = SELECTED;
                caller->alpha = 1.0f;
            } else {
                caller->state = ENABLED;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x45bf70
void GUI_PulsateWeapon(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        if (caller != NULL) {
            if (TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 2) {
                caller->alpha = 1.0f;
            } else {
                caller->alpha = 0.0f;
            }
            if (TheFrontEnd->ShopRoom.GetToaLevel(2) == 10) {
                caller->state = SELECTED;
                caller->alpha = 1.0f;
            } else {
                caller->state = ENABLED;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x45bfe0
void GUI_GetHWasherColour(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        if (caller != NULL) {
            caller->state = (STATE)(param > TheFrontEnd->ShopRoom.GetToaLevel(0));
        }
    }
}

// FUNCTION: BIONICLE 0x45c020
void GUI_GetAWasherColour(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        if (caller != NULL) {
            caller->state = (STATE)(param > TheFrontEnd->ShopRoom.GetToaLevel(1));
        }
    }
}

// FUNCTION: BIONICLE 0x45c060
void GUI_GetWWasherColour(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        if (caller != NULL) {
            caller->state = (STATE)(param > TheFrontEnd->ShopRoom.GetToaLevel(2));
        }
    }
}
