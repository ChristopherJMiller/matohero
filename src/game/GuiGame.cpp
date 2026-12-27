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
#include "download.h"
#include "soundmgr.h"
#include "gui/guimaker/guimaker.h"
#include "gameai.h"
#include "credits.h"
extern "C" {
#include <stdio.h>
#include <stdlib.h>
#include "nulang.h"
#include "nustring.h"
#include "gamelib/audio.h"
#include "nutrig.h"
#include "pcapi.h"
#include "nufloat.h"
#include "nupad.h"
#include "nurand.h"
#include "nurndr.h"
#include "nuqfnt.h"
}
#include <math.h>
#include "pcdisplay.h"

#ifdef FindWindow
#undef FindWindow /* windows.h: the member is GUIMaker::FindWindow */
#endif

/* game/GuiGame.cpp (PS2: Bionicle.ps2/GuiGame.cpp), part 1: PC 0x455030 on. The game's GUI
 * glue: the actions and queries the GUI scripts call (GUI_*), the HUD drawing, and the
 * tables that register them (GUI_AddGameSpecificActions/Queries). The PC order differs
 * from the PS2's; PC-only additions (resolution, shader, keys) are mixed in. */

extern "C" void MenuCallSystemOptions(int a);

/* Placeholder globals of other game files. */
extern int *DAT_0064dc44;
extern bh_intptr_t DAT_00648c40;
extern float DAT_0064dfd0;
extern float CALCPOW_0_05f;
extern float CALCPOW_0_3f;
extern char *DAT_0064dc80;
extern FPSPlayer *DAT_00652cbc;
extern int DAT_00652510;
extern float FRAMETIME;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509e8;
extern "C" int DAT_006c9578;
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)
#define CreditsData ((Credits *)DAT_00648c40)

extern "C" int PCGetConfigValue(int index);
extern "C" void PCSetConfigValue(int index, int value);

/* The nameid tables the debug flags live in (gamesys.cpp has the same declaration). */
struct NAMEIDLIST {
    NAMEID *list;
    char *Name;
};
extern NAMEIDLIST GenFlagLists[];
#define TheLevelManager DAT_006517c0

typedef char LevelManagerCheck_CollCannisters[BH_LAYOUT32((int)&((LevelManager *)0)->CollCannisters == 0x21e8) ? 1 : -1];
typedef char LevelManagerCheck_NumCheckpoints[BH_LAYOUT32((int)&((LevelManager *)0)->NumCheckpoints == 0xaa4) ? 1 : -1];

extern "C" char *PcInput_GetCtrlInputString(int port, int index, int shared);
extern "C" void PcInput_CopyBindings(int port, int to_shared);
extern "C" int PcInput_PortIsKeyboard(int pad);
extern "C" void PcInput_CommitMouseRanges(void);
extern int pc_intel_extreme_graphics;
/* The PC's video settings: gamma and brightness are slider positions (the gamma ramp is built
 * from them), the control method is 0 keyboard, 2 gamepad... */
// GLOBAL: BIONICLE 0x603e54
int PcControlMethod = 2;

/* The spinner's speed (degrees per second) and the range the vertical fade covers. */
// GLOBAL: BIONICLE 0x603ea8
float GuiSpinSpeed = 360.0f;

// GLOBAL: BIONICLE 0x603eac
float GuiVerticalFadeRange = 100.0f;

/* The hint text's fade-in, and how many lines of help text there are. */
// GLOBAL: BIONICLE 0x650850
static float HintFade;

// GLOBAL: BIONICLE 0x65084c
static int NumHelpLines;

/* The start text's fade. */
// GLOBAL: BIONICLE 0x650854
float StartTextFade; /* GameSystem::Process counts it down too */

/* The level name the level select shows. */
// GLOBAL: BIONICLE 0x650924
static NUWCHAR *SelectedLevelName;

/* Which controls are not bound yet (by their position in the key list, from 1; AcceptControls sets them). */
// GLOBAL: BIONICLE 0x6507d8
static char ControlTaken[23];
extern int AI_PRINT_INDEX;
extern float AI_PRINT_TIMER;
extern int LastDeadCount;

extern float DAT_0065173c;
extern "C" float NuTrigTable[32768];

/* GUIMaker::GetTempTextBuffer, inlined by the original in a few of the queries below. */
static __forceinline NUWCHAR *TempText(GUIMaker *gui) {
    gui->m_TextBuffer[gui->m_TextBufferFree % 42][0] = 0;
    return gui->m_TextBuffer[gui->m_TextBufferFree++ % 42];
}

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
    MenuCallSystemOptions(0);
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
int LegoCountVal = 0;

// GLOBAL: BIONICLE 0x603d20
int LegoFontW = 14;

// GLOBAL: BIONICLE 0x603d24
int LegoFontH = 12;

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
    float lastScore;

    lastScore = LegoLastScore;
    *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
    LegoLastScore = (float)Game.LevelLegoCollected;
    LegoDelta = LegoLastScore - lastScore;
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
void GUI_GetStatusCompleteIcon(GUIWindow *caller, VARIPTR destination, int param) {
    int c;

    if (theGuiMaker != NULL && Game.LevelsAvailable != NULL) {
        c = 0;
        if (Game.LevelsAvailable->CompletionId[Game.LastLevelPlayed] > 0) {
            c = TheProfile.LevelCompletePendingState;
        }
        switch (c) {
        case 1:
            *(GUIIcon **)destination.voidptr = Icon_disc_blue;
            break;
        case 2:
            *(GUIIcon **)destination.voidptr = Icon_disc_bronze;
            break;
        case 3:
            *(GUIIcon **)destination.voidptr = Icon_disc_silver;
            break;
        case 4:
            *(GUIIcon **)destination.voidptr = Icon_disc_gold;
            break;
        default:
            *(GUIIcon **)destination.voidptr = Icon_disc_blue;
            break;
        }
    }
}

/* The medal the status screen shows for the level before (-1: none). */
// GLOBAL: BIONICLE 0x603d28
static int StatusLastComplete = -1;

// FUNCTION: BIONICLE 0x456c40
void GUI_GetStatusLastCompleteIcon(GUIWindow *caller, VARIPTR destination, int param) {
    if (theGuiMaker != NULL && Game.LevelsAvailable != NULL && StatusLastComplete >= 0) {
        switch (StatusLastComplete) {
        case 1:
            *(GUIIcon **)destination.voidptr = Icon_disc_blue;
            break;
        case 2:
            *(GUIIcon **)destination.voidptr = Icon_disc_bronze;
            break;
        case 3:
            *(GUIIcon **)destination.voidptr = Icon_disc_silver;
            break;
        case 4:
            *(GUIIcon **)destination.voidptr = Icon_disc_gold;
            break;
        default:
            *(GUIIcon **)destination.voidptr = NULL;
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
        if (info->active == 0) {
            *(GUIIcon **)destination = NULL;
        } else {
            *(GUIIcon **)destination = MaskSaveIcon[slot];
        }
    } else {
        *(GUIIcon **)destination = NULL;
    }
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

/* The colour the death tint seeks (the red, green and blue of the current tint style). */
// GLOBAL: BIONICLE 0x6506d0
static float seekColour[3];

// FUNCTION: BIONICLE 0x457cb0
void GUI_TintDeathDraw(GUIWindow *caller, GUINamed *param) {
    GUIStyle *tintBlend;
    NUCOLOUR32 currentColour;
    float alpha;

    if (theGuiMaker != NULL && caller != NULL && DAT_00652cbc != NULL) {
        alpha = caller->alpha;
        switch (DAT_00652cbc->TheMasks[0].character) {
        case 1:
            tintBlend = Style_TINTBLUE1;
            break;
        case 2:
            tintBlend = Style_TINTGREEN1;
            break;
        case 3:
            tintBlend = Style_TINTWHITE1;
            break;
        case 4:
            tintBlend = Style_TINTBROWN1;
            break;
        case 5:
            tintBlend = Style_TINTBLACK1;
            break;
        default:
            tintBlend = Style_TINTRED1;
            break;
        }
        currentColour = tintBlend->bkgColour;
        NewSeekHalfLife(&seekColour[0], (float)(currentColour & 0xff), CALCPOW_0_3f);
        NewSeekHalfLife(&seekColour[1], (float)((currentColour >> 8) & 0xff), CALCPOW_0_3f);
        NewSeekHalfLife(&seekColour[2], (float)((currentColour >> 16) & 0xff), CALCPOW_0_3f);
        theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                             ((((((int)(alpha * 128.0f) << 8) | ((int)seekColour[2] & 0xff)) << 8) |
                               ((int)seekColour[1] & 0xff))
                              << 8) |
                                 ((int)seekColour[0] & 0xff),
                             theGuiMaker->editMtlAlpha);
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
static int SilvTotal;

// GLOBAL: BIONICLE 0x650758
static int GoldTotal;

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
    int which = (int)(bh_intptr_t)param;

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
    float width;
    NUCOLOUR32 col;
    float height;
    float xOffset;
    float yOffset;
    int i;

    if (theGuiMaker != NULL && caller != NULL) {
        col = 0x80808080;
        i = 0;
        if (i < 4) {
            do {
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
                height = caller->h * GoldScale[i];
                xOffset = -SafeDivInline(width - caller->w, 2.0f);
                yOffset = -SafeDivInline(height - caller->h, 2.0f);
                theGuiMaker->DrawBox(xOffset + GoldOffset[i][0], yOffset + GoldOffset[i][1], width, height, 0.0f, 0.0f, 1.0f,
                                     1.0f, 0.0f, 0.0f, 0.0f, col, Game.LoadingMasksMtl[i]);
                i++;
            } while (4 > i);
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
    float width;
    float height;

    if (theGuiMaker != NULL && caller != NULL && caller->icon != NULL) {
        if ((&DAT_006507b0)[(int)(bh_intptr_t)param] > 0.0f) {
            if ((&DAT_006507a8)[(int)(bh_intptr_t)param] < 0.3f) {
                (&DAT_006507a8)[(int)(bh_intptr_t)param] = FRAMETIME + (&DAT_006507a8)[(int)(bh_intptr_t)param];
            } else {
                (&DAT_006507a8)[(int)(bh_intptr_t)param] = (&DAT_006507a8)[(int)(bh_intptr_t)param] - 0.3f;
            }
            (&DAT_006507b0)[(int)(bh_intptr_t)param] = (&DAT_006507b0)[(int)(bh_intptr_t)param] - FRAMETIME;
        } else {
            (&DAT_006507b0)[(int)(bh_intptr_t)param] = 0.0f;
        }
        PlusScale = NU_SIN_LUT((int)(((&DAT_006507a8)[(int)(bh_intptr_t)param] * 3.3333333f) * 65536.0f)) * (&DAT_006507b0)[(int)(bh_intptr_t)param] * 0.3f;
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
        level = TheFrontEnd->ShopRoom.GetToaLevel((int)(bh_intptr_t)param - 1);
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
        } else {
            button->slider_value = 0;
        }
        TheProfile.Preferences.Vibration = (char)button->slider_value;
    }
}

// FUNCTION: BIONICLE 0x45b010
void GUI_ToggleWidescreen(GUIWindow *caller, GUINamed *param) {
    GUIButton *slider;

    if (theGuiMaker != NULL && caller != NULL && !(caller->animdir < 0.0f)) {
        slider = caller->bolt_on_button;
        if (slider->slider_value == 0) {
            slider->slider_value = 1;
        } else {
            slider->slider_value = 0;
        }
        TheProfile.SetPrefWideScreen(slider->slider_value);
    }
}

// FUNCTION: BIONICLE 0x45b060
void GUI_ToggleInvert(GUIWindow *caller, GUINamed *param) {
    GUIButton *slider;

    if (theGuiMaker != NULL && caller != NULL && !(caller->animdir < 0.0f)) {
        slider = caller->bolt_on_button;
        if (slider->slider_value == 0) {
            slider->slider_value = 1;
        } else {
            slider->slider_value = 0;
        }
        TheProfile.Preferences.Field1c = slider->slider_value;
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

/* The windows of the status (level complete) screen, looked up once by name. */
// GLOBAL: BIONICLE 0x64ee30
static GUIWindow *Win_LevCompleteTitle;

// GLOBAL: BIONICLE 0x64edf0
static GUIWindow *Win_LoadingInfo;

// GLOBAL: BIONICLE 0x64ee04
static GUIWindow *Win_LoadingStatusNew;

// GLOBAL: BIONICLE 0x64edf8
static GUIWindow *Win_LoadingStatusMaskUnlock;

// GLOBAL: BIONICLE 0x64edfc
static GUIWindow *Win_LoadingStatusCharacterUnlock;

// GLOBAL: BIONICLE 0x64ee00
static GUIWindow *Win_StatusLevel;

// GLOBAL: BIONICLE 0x64edf4
static GUIWindow *Win_StatusCompleted;

// GLOBAL: BIONICLE 0x64ee10
static GUIWindow *Win_StatusLoadingUnlockCharacter;

// GLOBAL: BIONICLE 0x64ee14
static GUIWindow *Win_StatusLoadingUnlockMask;

// GLOBAL: BIONICLE 0x64ee18
static GUIWindow *Win_StatusLoadingUnlockLevel;

// GLOBAL: BIONICLE 0x64ee1c
static GUIWindow *Win_StatusLoadingUnlockPiraka;

// GLOBAL: BIONICLE 0x64ee20
static GUIWindow *Win_StatusLoadingLegoCount;

// GLOBAL: BIONICLE 0x64ee28
static GUIWindow *Win_StatusLoadingUnlockAchievment;

// GLOBAL: BIONICLE 0x64ee0c
static GUIWindow *Win_StatusLoadingDone;

// GLOBAL: BIONICLE 0x64ee34
static GUIWindow *Win_StatusTick[8];

/* The status screen's state machine: the timer, the step, the pending unlock being shown, and the
 * speed the lego count runs up at (it accelerates to ActionAmountSpeed). */
// GLOBAL: BIONICLE 0x6507b8
static float StatusScrTimer;

// GLOBAL: BIONICLE 0x6507bc
static int StatusScrState;

// GLOBAL: BIONICLE 0x6507c0
static int PendingIndx;

// GLOBAL: BIONICLE 0x6507c4
static float LegoActionSpeed;

// GLOBAL: BIONICLE 0x603de0
static float STATUS_WAIT_A = 3.0f;

// GLOBAL: BIONICLE 0x603de4
static float STATUS_WAIT_B = 2.0f;

// GLOBAL: BIONICLE 0x603de8
static float STATUS_WAIT_C = 1.0f;

// GLOBAL: BIONICLE 0x603dec
static float ActionAmountSpeed = 10000.0f;

// GLOBAL: BIONICLE 0x603df0
static float LEGOACTIONSPEEDB = 1000.0f;


// FUNCTION: BIONICLE 0x45b1f0
void GUI_ProcessStatusScr(GUIWindow *caller, GUINamed *param) {
    NEWUNLOCK NewUnlock;

    if (theGuiMaker == NULL) {
        return;
    }
    if (caller->age < 0.1f) {
        StatusScrTimer = STATUS_WAIT_C;
        LegoActionSpeed = 0.0f;
        PendingIndx = 0;
        StatusScrState = 0;
    }
    if (Win_LevCompleteTitle == NULL) {
        // STRING: BIONICLE 0x5d0d88
        Win_LevCompleteTitle = theGuiMaker->FindWindow("LevCompleteTitle", 1);
    }
    if (Win_LoadingInfo == NULL) {
        // STRING: BIONICLE 0x5d0d7c
        Win_LoadingInfo = theGuiMaker->FindWindow("LoadingInfo", 1);
    }
    if (Win_LoadingStatusNew == NULL) {
        // STRING: BIONICLE 0x5d0d68
        Win_LoadingStatusNew = theGuiMaker->FindWindow("LoadingStatusNew", 1);
    }
    if (Win_LoadingStatusMaskUnlock == NULL) {
        // STRING: BIONICLE 0x5d0d50
        Win_LoadingStatusMaskUnlock = theGuiMaker->FindWindow("LoadingStatusMaskUnlock", 1);
    }
    if (Win_LoadingStatusCharacterUnlock == NULL) {
        // STRING: BIONICLE 0x5d0d30
        Win_LoadingStatusCharacterUnlock = theGuiMaker->FindWindow("LoadingStatusCharacterUnlock", 1);
    }
    if (Win_StatusLevel == NULL) {
        // STRING: BIONICLE 0x5d0d24
        Win_StatusLevel = theGuiMaker->FindWindow("StatusLevel", 1);
    }
    if (Win_StatusCompleted == NULL) {
        // STRING: BIONICLE 0x5d0d14
        Win_StatusCompleted = theGuiMaker->FindWindow("StatusCompleted", 1);
    }
    if (Win_StatusLoadingUnlockCharacter == NULL) {
        // STRING: BIONICLE 0x5d0cf4
        Win_StatusLoadingUnlockCharacter = theGuiMaker->FindWindow("StatusLoadingUnlockCharacter", 1);
    }
    if (Win_StatusLoadingUnlockMask == NULL) {
        // STRING: BIONICLE 0x5d0cdc
        Win_StatusLoadingUnlockMask = theGuiMaker->FindWindow("StatusLoadingUnlockMask", 1);
    }
    if (Win_StatusLoadingUnlockLevel == NULL) {
        // STRING: BIONICLE 0x5d0cc0
        Win_StatusLoadingUnlockLevel = theGuiMaker->FindWindow("StatusLoadingUnlockLevel", 1);
    }
    if (Win_StatusLoadingUnlockPiraka == NULL) {
        // STRING: BIONICLE 0x5d0ca4
        Win_StatusLoadingUnlockPiraka = theGuiMaker->FindWindow("StatusLoadingUnlockPiraka", 1);
    }
    if (Win_StatusLoadingLegoCount == NULL) {
        // STRING: BIONICLE 0x5d0c8c
        Win_StatusLoadingLegoCount = theGuiMaker->FindWindow("StatusLoadingLegoCount", 1);
    }
    if (Win_StatusLoadingUnlockAchievment == NULL) {
        // STRING: BIONICLE 0x5d0c6c
        Win_StatusLoadingUnlockAchievment = theGuiMaker->FindWindow("StatusLoadingUnlockAchievment", 1);
    }
    if (Win_StatusLoadingDone == NULL) {
        // STRING: BIONICLE 0x5d0c58
        Win_StatusLoadingDone = theGuiMaker->FindWindow("StatusLoadingDone", 1);
    }
    if (Win_StatusTick[0] == NULL) {
        // STRING: BIONICLE 0x5d0c4c
        Win_StatusTick[0] = theGuiMaker->FindWindow("StatusTick1", 1);
    }
    if (Win_StatusTick[1] == NULL) {
        // STRING: BIONICLE 0x5d0c40
        Win_StatusTick[1] = theGuiMaker->FindWindow("StatusTick2", 1);
    }
    if (Win_StatusTick[2] == NULL) {
        // STRING: BIONICLE 0x5d0c34
        Win_StatusTick[2] = theGuiMaker->FindWindow("StatusTick3", 1);
    }
    if (Win_StatusTick[3] == NULL) {
        // STRING: BIONICLE 0x5d0c28
        Win_StatusTick[3] = theGuiMaker->FindWindow("StatusTick4", 1);
    }
    if (Win_StatusTick[4] == NULL) {
        // STRING: BIONICLE 0x5d0c1c
        Win_StatusTick[4] = theGuiMaker->FindWindow("StatusTick5", 1);
    }
    if (Win_StatusTick[5] == NULL) {
        // STRING: BIONICLE 0x5d0c10
        Win_StatusTick[5] = theGuiMaker->FindWindow("StatusTick6", 1);
    }
    if (Win_StatusTick[6] == NULL) {
        // STRING: BIONICLE 0x5d0c04
        Win_StatusTick[6] = theGuiMaker->FindWindow("StatusTick7", 1);
    }
    if (Win_StatusTick[7] == NULL) {
        // STRING: BIONICLE 0x5d0bf8
        Win_StatusTick[7] = theGuiMaker->FindWindow("StatusTick8", 1);
    }
    if (StatusScrState == 0) {
        Win_LevCompleteTitle->Activate(1);
        if (Win_LoadingStatusNew != NULL && !Win_LoadingStatusNew->active) {
            Win_LoadingStatusNew->Activate(1);
        }
    } else if (StatusScrState == 1) {
        if (Win_StatusLevel != NULL && !Win_StatusLevel->active) {
            Win_StatusLevel->Activate(1);
        }
        if (!Win_StatusTick[0]->active) {
            Win_StatusTick[0]->Activate(1);
        }
        if (StatusScrTimer < STATUS_WAIT_B) {
            if (!Win_StatusTick[1]->active) {
                Win_StatusTick[1]->Activate(1);
            }
        }
    } else if (StatusScrState == 2) {
        if (Win_StatusLevel != NULL && Win_StatusLevel->active) {
            Win_StatusLevel->Activate(0);
        }
        if (Win_StatusLoadingLegoCount != NULL && !Win_StatusCompleted->active) {
            Win_StatusLoadingLegoCount->Activate(1);
        }
        LegoActionSpeed = FRAMETIME * LEGOACTIONSPEEDB + LegoActionSpeed;
        if (LegoActionSpeed > ActionAmountSpeed) {
            LegoActionSpeed = ActionAmountSpeed;
        }
        if (TheProfile.PendingLegoCollected > 0) {
            TheProfile.ActionPendingLegoCount((int)(FRAMETIME * LegoActionSpeed));
        } else {
            StatusScrTimer = STATUS_WAIT_A;
            StatusScrState++;
        }
        if (!Win_StatusTick[2]->active) {
            Win_StatusTick[2]->Activate(1);
        }
    } else if (StatusScrState == 3) {
    } else if (StatusScrState == 4) {
        Win_StatusLoadingLegoCount->Activate(0);
        if (Win_LoadingStatusCharacterUnlock != NULL && !Win_LoadingStatusCharacterUnlock->active) {
            Win_LoadingStatusCharacterUnlock->Activate(1);
        }
        if (!Win_StatusTick[3]->active) {
            Win_StatusTick[3]->Activate(1);
        }
    } else if (StatusScrState == 5) {
        Win_LoadingStatusCharacterUnlock->Activate(0);
        if (Win_LoadingStatusMaskUnlock != NULL && !Win_LoadingStatusMaskUnlock->active) {
            Game.LastMaskUnlocked = NewUnlock.UnlockId;
            Win_LoadingStatusMaskUnlock->Activate(1);
        }
        if (!Win_StatusTick[4]->active) {
            Win_StatusTick[4]->Activate(1);
        }
    } else if (StatusScrState == 6) {
        Win_LoadingStatusMaskUnlock->Activate(0);
        Win_StatusLoadingUnlockMask->Activate(0);
        if (!Win_StatusTick[5]->active) {
            Win_StatusTick[5]->Activate(1);
        }
        if (Win_StatusLoadingUnlockLevel != NULL && !Win_StatusLoadingUnlockLevel->active) {
            Game.NumLevelsUnlocked--;
            Game.LastLevelUnlocked = Game.LevelsUnlocked[Game.NumLevelsUnlocked];
            Win_StatusLoadingUnlockLevel->Activate(1);
        }
    } else if (StatusScrState == 7) {
        Win_StatusLoadingUnlockLevel->Activate(0);
        if (!Win_StatusLoadingUnlockPiraka->active) {
            Game.LastPirakaUnlocked = Game.PirakaUnlocked;
            Game.PirakaUnlocked = -1;
            Win_StatusLoadingUnlockPiraka->Activate(1);
        }
        if (!Win_StatusTick[6]->active) {
            Win_StatusTick[6]->Activate(1);
        }
    } else if (StatusScrState == 8) {
        Win_StatusLoadingUnlockPiraka->Activate(0);
        Game.LastAchievmentUnlocked = -1;
        if (!Win_StatusLoadingUnlockAchievment->active) {
            Game.NumAchievmentsUnlocked--;
            Game.LastAchievmentUnlocked = Game.AchievmentsUnlocked[Game.NumAchievmentsUnlocked];
            Win_StatusLoadingUnlockAchievment->Activate(1);
        }
        if (!Win_StatusTick[7]->active) {
            Win_StatusTick[7]->Activate(1);
        }
    } else if (StatusScrState >= 9) {
        if (StatusScrState >= 9) {
            Win_LevCompleteTitle->Activate(0);
            Win_StatusLoadingUnlockAchievment->Activate(0);
            if (!Win_StatusLoadingDone->active) {
                Win_StatusLoadingDone->Activate(1);
            }
        }
    }
    if (ProcessTimer(StatusScrTimer) && StatusScrState <= 11 && StatusScrState != 2) {
        StatusScrState++;
        switch (StatusScrState) {
        case 0:
        case 3:
            StatusScrTimer = STATUS_WAIT_A;
            break;
        case 1:
        case 4:
            StatusScrTimer = STATUS_WAIT_A;
            break;
        default:
            StatusScrTimer = STATUS_WAIT_A;
            break;
        }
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
    int count;
    int closest;
    int width;
    int height;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d0dac
        w = theGuiMaker->FindWindowIncChildren("Resolution");
        if (w != NULL) {
            sel = w->bolt_on_button->slider_value;
            PCDisplayGetField188();
            count = PCGetRefreshRates(ResolutionTable[sel][0], ResolutionTable[sel][1], RefreshRates);
            if (count != 0) {
                closest = PCPickClosestValue(ResolutionTable[sel][0], RefreshRates, count);
                width = PCGetScreenWidth();
                height = PCGetScreenHeight();
                if (width != ResolutionTable[sel][0] || height != ResolutionTable[sel][1]) {
                    PCSetVideoMode(ResolutionTable[sel][0], ResolutionTable[sel][1], closest, DAT_0063a280);
                    PCSetConfigValue(0, ResolutionTable[sel][0]);
                    PCSetConfigValue(1, ResolutionTable[sel][1]);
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
    GUIWindow *p;

    if (theGuiMaker != NULL && caller != NULL) {
        sel = caller->GetDepthFromParent() + 1;
        if (caller->state == 1) {
            NewSeekHalfLife(&LvlSelSeek, (float)sel * caller->h, CALCPOW_0_03f);
        }
        LvlSelPos = 0.0f;
        for (p = caller->parent; p != NULL; p = p->parent) {
            LvlSelPos += (int)p->y;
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

    if (TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 0) {
        caller->style[0] = theGuiMaker->FindStyle("TINTRED1");
    } else {
        // STRING: BIONICLE 0x5d0dc4
        caller->style[0] = theGuiMaker->FindStyle("WHITE128");
    }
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

    if (TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 1) {
        caller->style[0] = theGuiMaker->FindStyle("TINTRED1");
    } else {
        caller->style[0] = theGuiMaker->FindStyle("WHITE128");
    }
    if (caller->style[0] == NULL) {
        caller->style[0] = old;
    }
}

// FUNCTION: BIONICLE 0x45bcd0
void GUI_GetRackColour1(GUIWindow *caller, GUINamed *param) {
    GUIStyle *old = caller->style[0];

    if (TheFrontEnd->ShopRoom.GetUpgradeAttrib() == 2) {
        caller->style[0] = theGuiMaker->FindStyle("TINTRED1");
    } else {
        caller->style[0] = theGuiMaker->FindStyle("WHITE128");
    }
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

/* Set when a mask's unlock message starts (ShowUnlockMessage 0). */
// GLOBAL: BIONICLE 0x650724
static char UnlockMessageShown;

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
            /* The level as a local: the original loads *destination after pushing the format string
             * (0x45c100-0x45c103). */
            int lvl = TheProfile.ToaStrengthLevel[TheFrontEnd->ShopRoom.GetCurSelectedToa()] + 1;
            NuSPrintfW(*(NUWCHAR **)destination, NuStringTableGetByName("PURCHASE_ARMOURA"), lvl);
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

/* The control being rebound (1 + its index in the controls list, 0 for none) and what the
 * screen is doing about it. */
// GLOBAL: BIONICLE 0x6507d4
static char ChangeKeyIndex;

// GLOBAL: BIONICLE 0x6507d5
static char ChangeKeyState;

// FUNCTION: BIONICLE 0x45c170
void GUI_ChangeKey(GUIWindow *caller, GUINamed *param) {
    ChangeKeyIndex = (char)(int)(bh_intptr_t)param;
    jpad[0]->paddata_db = 0;
    ChangeKeyState = 5;
    PcInput_CommitMouseRanges();
    theGuiMaker->SetSuppressControls(1);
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
    if (w == NULL || w->bolt_on_button == NULL) {
        return;
    }
    s = w->bolt_on_button->slider_value;
    value = s;
    if (PCGetConfigValue(0x13) != value + 1) {
        if (s != 0) {
            PCSetConfigValue(0x13, value + 1);
        } else {
            PCSetConfigValue(0x13, value);
        }
        VideoOptionsChanged = 1;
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

// FUNCTION: BIONICLE 0x45c630
void GUI_GetCurShader(GUIWindow *caller, GUINamed *param) {
    int sel;
    GUIButton *button;

    sel = -1;
    if (pc_display.caps.VertexShaderVersion >= 0xfffe0101 && pc_display.caps.PixelShaderVersion >= 0xffff0101) {
        sel = 0;
    }
    if (pc_display.caps.VertexShaderVersion >= 0xfffe0200 && pc_display.caps.PixelShaderVersion >= 0xffff0200) {
        sel++;
    }
    if (pc_display.caps.VertexShaderVersion > 0xfffe0200 && pc_display.caps.PixelShaderVersion > 0xffff0200) {
        sel++;
    }
    if (pc_display.caps.VertexShaderVersion >= 0xfffe0300 && pc_display.caps.PixelShaderVersion >= 0xffff0300) {
        sel++;
    }
    if (theGuiMaker != NULL && caller != NULL) {
        if (pc_intel_extreme_graphics != 0 || sel == 0) {
            sel = 0;
            caller->state = (STATE)3;
        }
        button = caller->bolt_on_button;
        button->slider_value = PCGetConfigValue(0x13) - 1;
        button->slider_max = sel;
    }
}

// FUNCTION: BIONICLE 0x45c6d0
void GUI_GetCurAA(GUIWindow *caller, GUINamed *param) {
    int count;

    if (theGuiMaker != NULL && caller != NULL) {
        count = 0;
        if (pc_display.multisample_types[0] != 0) {
            count++;
        }
        if (pc_display.multisample_types[1] != 0) {
            count++;
        }
        if (pc_display.multisample_types[2] != 0) {
            count++;
        }
        if (pc_display.multisample_types[3] != 0) {
            count++;
        }
        if (caller->bolt_on_button != NULL) {
            caller->bolt_on_button->slider_max = count;
        }
        caller->bolt_on_button->slider_value = pc_display.multisample_index;
        if (count == 0) {
            if (caller->bolt_on_button != NULL) {
                caller->bolt_on_button->slider_stepsize = count;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x45c750
void GUI_SetAA(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;
    short value;
    GUIButton *dead;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d0e28
        w = theGuiMaker->FindWindowIncChildren("Antialias");
        if (w != NULL && w->bolt_on_button != NULL) {
            /* Never read: it stands in for a dead use of the pointer in the original's source (round 64). The
             * store leaves no code, but it gives the pointer's common subexpression a third use before the
             * next call, so MSVC loads it into ecx and copies it to eax (mov eax,ecx at 0x45c77b), as the original
             * does. The PS2 lists no such local. */
            dead = w->bolt_on_button;
            value = w->bolt_on_button->slider_value;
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

extern "C" {
int PcInput_KeyDown(int scan_code);
int PcInput_PortIsKeyboardMouse(int pad);
void PcInput_AssignBinding(int index, int port, unsigned int kind, int value, int unknown, int shared);
}
extern char **TextInputKeyNames;

/* The input the key-binding screen scanned this frame (the port, what kind of input and which one) and
 * last frame, and how many frames in a row it has seen nothing. */
// GLOBAL: BIONICLE 0x650904
static int KeyScanPrevValue;

// GLOBAL: BIONICLE 0x650908
static int KeyScanPrevKind;

// GLOBAL: BIONICLE 0x65090c
static int KeyScanPrevPort;

// GLOBAL: BIONICLE 0x650910
static int KeyScanValue;

// GLOBAL: BIONICLE 0x650914
static int KeyScanKind;

// GLOBAL: BIONICLE 0x650918
static int KeyScanPort;

// GLOBAL: BIONICLE 0x65091c
static signed char KeyScanIdle;

/* Waits for the input to bind to the control being changed (ChangeKey): escape cancels; an input
 * is taken once it is let go again, and keys that can't be bound are refused. */
// FUNCTION: BIONICLE 0x45c1a0
void GUI_WaitForKeyPress(GUIWindow *caller, GUINamed *param) {
    PC_INPUT_RUNTIME *runtime;
    int pad;
    int kind;
    int button;
    int unknown;
    int axis;
    int valid;

    if (ChangeKeyIndex != 0) {
        if (caller->state == SELECTED || (int)caller->state == 5) {
            if (PcInput_KeyDown(1) != 0) {
                theGuiMaker->SetSuppressControls(0);
                // STRING: BIONICLE 0x5d0e08
                theGuiMaker->ActivateWindow("AssignKey", 0);
                ChangeKeyIndex = 0;
                KeyScanIdle = 0;
                return;
            }
            pad = PcInput_GetPadPort(0);
            runtime = PcInput_GetRuntime();
            if (PcInput_PortIsKeyboard(0) != 0) {
                kind = runtime->GetSharedBindingKind(ChangeKeyIndex - 1);
                if (kind == 12 || kind == 13) {
                    theGuiMaker->SetSuppressControls(0);
                    ChangeKeyIndex = 0;
                    return;
                }
            }
            if (PcInput_PortIsKeyboardMouse(0) != 0) {
                runtime->GetInputRecord(ChangeKeyIndex - 1, &kind, &axis, &button, &unknown);
                if (button == 11) {
                    theGuiMaker->SetSuppressControls(0);
                    ChangeKeyIndex = 0;
                    return;
                }
            }
            theGuiMaker->ActivateWindow("AssignKey", 1);
            KeyScanPrevPort = KeyScanPort;
            KeyScanPrevKind = KeyScanKind;
            KeyScanPrevValue = KeyScanValue;
            KeyScanPort = PcInput_ScanForAnyInput(0, 0, &KeyScanKind, &KeyScanValue);
            if (KeyScanIdle < 4) {
                if (KeyScanPort < 0) {
                    KeyScanIdle++;
                } else {
                    KeyScanIdle = 0;
                }
                return;
            }
            if (KeyScanPrevPort >= 0) {
                if (KeyScanPort >= 0) {
                    PcInput_CommitMouseRanges();
                    return;
                }
                if (KeyScanPrevPort != pad) {
                    NuPadSetStatus(0, 0);
                    NuPadMapPortToPS2Port(0, KeyScanPrevPort);
                    NuPadSetStatus(0, 1);
                    runtime->BindPreferredConfig(3, KeyScanPrevPort);
                    PcInput_CopyBindings(KeyScanPrevPort, 1);
                } else {
                    valid = 1;
                    if (KeyScanPrevKind == 7) {
                        if ((KeyScanPrevValue >= 100 && KeyScanPrevValue < 141) ||
                            (KeyScanPrevValue > 141 && KeyScanPrevValue < 156) ||
                            (KeyScanPrevValue > 157 && KeyScanPrevValue < 181) ||
                            (KeyScanPrevValue > 184 && KeyScanPrevValue < 197) ||
                            (KeyScanPrevValue > 211 && KeyScanPrevValue < 219) || KeyScanPrevValue == 183 ||
                            KeyScanPrevValue >= 221) {
                            valid = 0;
                        }
                        if (TextInputKeyNames[KeyScanPrevValue][0] == 0) {
                            return;
                        }
                    } else if ((KeyScanPrevKind == 5 || KeyScanPrevKind == 6) && KeyScanPrevValue != 2) {
                        valid = 0;
                    }
                    if (valid == 0) {
                        return;
                    }
                    PcInput_AssignBinding(ChangeKeyIndex - 1, KeyScanPrevPort, KeyScanPrevKind, KeyScanPrevValue, 1, 1);
                }
                theGuiMaker->SetSuppressControls(0);
                theGuiMaker->ActivateWindow("AssignKey", 0);
                ChangeKeyIndex = 0;
                KeyScanIdle = 0;
            }
        }
    }
}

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
            DeviceScanFrames = 0;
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
            DeviceScanFrames = 0;
        }
    }
}

// GLOBAL: BIONICLE 0x603e50
static int ControlPad = -1;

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
static int BarMoving;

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
            if (ElectFrame <= 2) {
                ElectFrame = ElectFrame + 1;
            } else {
                ElectFrame = 0;
            }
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
        slot = DAT_00652cbc->CurrentCharacterSlot + (int)(bh_intptr_t)param;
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
        if ((int)(bh_intptr_t)param > 1) {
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
    char *LevelString;
    NUWCHAR *stringEntry;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        char tableString[128] = {' '};

        LevelString = TheFrontEnd->UnlockRoom.GetCurrentSubInfo(1);
        if (LevelString != NULL) {
            RemapLevelName(LevelString);
            NuStrCpy(tableString, LevelString);
            stringEntry = NuStringTableGetByName(tableString);
        } else {
            NuStrCpy(tableString, "");
        }
        if (LevelString != NULL) {
            NuUnicodeToAscii(LevelString, stringEntry);
            RemapLevelName(LevelString);
            NuStrCpy(tableString, LevelString);
            *(NUWCHAR **)destination = NuStringTableGetByName(tableString);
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

// FUNCTION: BIONICLE 0x45f1c0
void GUI_GetCheatText(GUIWindow *caller, void *destination, int param) {
    NUWCHAR cost[16];
    int id;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (TheFrontEnd->ShopRoom.curRow < 2) {
            id = TheFrontEnd->ShopRoom.GetHintTextTitle();
            if (id >= 0) {
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetById(id));
            }
        } else {
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetById(TheFrontEnd->ShopRoom.GetToaName()));
        }
    }
}

// FUNCTION: BIONICLE 0x45f240
void GUI_GetCheatText2(GUIWindow *caller, void *destination, int param) {
    NUWCHAR cost[16];
    int price;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (TheFrontEnd->ShopRoom.curRow < 2) {
            price = TheFrontEnd->ShopRoom.GetHintTextCost() * 10;
            if (price != 0) {
                GUI_SPrintInt(cost, price);
                NuStrCatW(*(NUWCHAR **)destination, cost);
            }
        } else {
            (*(NUWCHAR **)destination)[0] = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x45f2d0
void GUI_GetCheatName(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetById(TheFrontEnd->ShopRoom.GetHintTextTitle()));
    }
}

// FUNCTION: BIONICLE 0x45f320
void GUI_DrawBoughtHint(GUIWindow *caller, void *destination, int param) {
    if (caller != NULL && theGuiMaker != NULL && TheFrontEnd != NULL) {
        NUWCHAR OrigString[1024] = {0};
        float windowW;
        float CHARDISTAPART;
        int MAXCHARSPERLINE;
        int OrigStrLen;
        int strLen;
        int numLines;
        int curNumPerLine;
        int lastLineEnd;

        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (caller->bolt_on_text != NULL) {
            caller->bolt_on_text->DoPreScanForCode = 1;
        }
        NuStrCpyW(OrigString, NuStringTableGetById(TheFrontEnd->ShopRoom.GetHintTextDesc()));
        windowW = caller->w * 0.95f;
        CHARDISTAPART = caller->style[0]->fontScale[0] * 1.05f;
        MAXCHARSPERLINE = (int)(windowW / CHARDISTAPART);
        int charsinLine[5] = {0};
        numLines = 0;
        strLen = NuStrLenW(OrigString);
        OrigStrLen = strLen;
        lastLineEnd = 0;
        NUWCHAR strings[5][64];
        memset(strings, 0, sizeof(strings));
        while (strLen > MAXCHARSPERLINE) {
            curNumPerLine = MAXCHARSPERLINE;
            for (int i = MAXCHARSPERLINE; i > 0; i--) {
                if (OrigString[lastLineEnd + i] == ' ') {
                    curNumPerLine = i;
                    strLen -= i;
                    break;
                }
            }
            charsinLine[numLines] = curNumPerLine;
            numLines++;
            lastLineEnd = curNumPerLine;
        }
        charsinLine[numLines] = strLen;
        strLen = OrigStrLen;
        for (int i = numLines; i >= 0; i--) {
            strLen -= charsinLine[i];
            NuStrCpyW(strings[i], &OrigString[strLen]);
            OrigString[strLen] = 0;
        }
        NuStrCpyW(*(NUWCHAR **)destination, strings[param]);
    }
}

/* The original inlines CShopRoom::IsPirakaHint here. */
#pragma inline_depth()
// FUNCTION: BIONICLE 0x45f4f0
void GUI_GetBoughtCheatText(GUIWindow *caller, void *destination, int param) {

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        if (caller->bolt_on_text != NULL) {
            caller->bolt_on_text->DoPreScanForCode = 1;
        }
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetById(TheFrontEnd->ShopRoom.GetHintTextDesc()));
        if (TheFrontEnd->ShopRoom.IsPirakaHint()) {
            // STRING: BIONICLE 0x5d0fa0
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("CR"));
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("PIRAKABEACH"));
        }
    }
}

#pragma inline_depth(0)
// FUNCTION: BIONICLE 0x45f5b0
void GUI_GetShopUnlocked(GUIWindow *caller, void *destination, int param) {
    int id;

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        id = TheFrontEnd->ShopRoom.GetUnlockMessage();
        if (id >= 0) {
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetById(id));
        }
    }
}

#pragma inline_depth()
// FUNCTION: BIONICLE 0x45f600
void GUI_GetToaArmourLevelPrice(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *price;

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    price = TempText(theGuiMaker);
    GUI_SPrintInt(price, TheFrontEnd->ShopRoom.GetAttribPrice(0) * 10);
    if (TheFrontEnd->ShopRoom.GetToaLevel(0) == 10) {
        // STRING: BIONICLE 0x5d0fa4
        NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("WELLDONE"));
    } else {
        NuStrCatW(*(NUWCHAR **)destination, price);
    }
}
#pragma inline_depth(0)

// FUNCTION: BIONICLE 0x45f6f0
void GUI_GetToaArmourLevel(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0fb0
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOP_UPGRADEHEALTH"));
    }
}

#pragma inline_depth()
// FUNCTION: BIONICLE 0x45f730
void GUI_GetToaAbilityLevelPrice(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *price;

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    price = TempText(theGuiMaker);
    GUI_SPrintInt(price, TheFrontEnd->ShopRoom.GetAttribPrice(1) * 10);
    if (TheFrontEnd->ShopRoom.GetToaLevel(1) == 10) {
        NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("WELLDONE"));
    } else {
        NuStrCatW(*(NUWCHAR **)destination, price);
    }
}
#pragma inline_depth(0)

// FUNCTION: BIONICLE 0x45f820
void GUI_GetToaAbilityLevel(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetById(TheFrontEnd->ShopRoom.GetAttribName()));
    }
}

#pragma inline_depth()
// FUNCTION: BIONICLE 0x45f870
void GUI_GetToaWeaponLevelPrice(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *price;

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    price = TempText(theGuiMaker);
    GUI_SPrintInt(price, TheFrontEnd->ShopRoom.GetAttribPrice(2) * 10);
    if (TheFrontEnd->ShopRoom.GetToaLevel(2) == 10) {
        NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("WELLDONE"));
    } else {
        NuStrCatW(*(NUWCHAR **)destination, price);
    }
}
#pragma inline_depth(0)

// FUNCTION: BIONICLE 0x45f960
void GUI_GetToaWeaponLevel(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetById(TheFrontEnd->ShopRoom.GetWeaponName()));
    }
}

// FUNCTION: BIONICLE 0x45f9b0
void GUI_GetToaName(GUIWindow *caller, void *destination, int param) {
    NUWCHAR plus[8];

    if (theGuiMaker != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetById(TheFrontEnd->ShopRoom.GetToaName()));
        if (TheProfile.GetToaAbilityLevel(TheFrontEnd->ShopRoom.GetCurSelectedToa()) != 0) {
            NuAsciiToUnicode(plus, "+");
            NuStrCatW(*(NUWCHAR **)destination, plus);
        }
    }
}

// FUNCTION: BIONICLE 0x45fa50
void GUI_GetSFXVolume(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    NUWCHAR *num;

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        num = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0fc4
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SFX_VOL"));
        GUI_SPrintInt(num, button->slider_value);
        NuStrCatW(*(NUWCHAR **)destination, num);
    }
}

// FUNCTION: BIONICLE 0x45fac0
void GUI_GetMusicVolume(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    NUWCHAR *num;

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        num = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0fcc
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("MUSIC_VOL"));
        GUI_SPrintInt(num, button->slider_value);
        NuStrCatW(*(NUWCHAR **)destination, num);
    }
}

// FUNCTION: BIONICLE 0x45fb30
void GUI_GetMotionBlur(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    NUWCHAR *num;

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        num = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0fd8
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("MOTION_BLUR"));
        GUI_SPrintInt(num, button->slider_value);
        NuStrCatW(*(NUWCHAR **)destination, num);
    }
}

// FUNCTION: BIONICLE 0x45fba0
void GUI_GetAdof(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d0fe4
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("ADAPTIVE_DOF"));
        if (button->slider_value == 0) {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("OFF"));
        } else {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("ON"));
        }
    }
}

// FUNCTION: BIONICLE 0x45fc20
void GUI_GetScreenPos(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    NUWCHAR *num;

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        num = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (param == 0) {
            // STRING: BIONICLE 0x5d1004
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SCREEN_ADJUST_X"));
        } else {
            // STRING: BIONICLE 0x5d0ff4
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SCREEN_ADJUST_Y"));
        }
        GUI_SPrintInt(num, button->slider_value);
        NuStrCatW(*(NUWCHAR **)destination, num);
    }
}

// FUNCTION: BIONICLE 0x45fca0
void GUI_GetWidescreen(GUIWindow *caller, void *destination, int param) {
    GUIButton *slider;

    if (theGuiMaker != NULL && caller != NULL) {
        slider = caller->bolt_on_button;
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d1014
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("WIDESCREEN"));
        if (slider->slider_value == 0) {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("OFF"));
        } else {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("ON"));
        }
        if (!(caller->animdir < 0.0f)) {
            TheProfile.SetPrefWideScreen(slider->slider_value);
        }
    }
}

// FUNCTION: BIONICLE 0x45fd40
void GUI_GetVibration(GUIWindow *caller, void *destination, int param) {
    GUIButton *slider;

    if (theGuiMaker != NULL && caller != NULL) {
        slider = caller->bolt_on_button;
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d1020
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("VIBRATION"));
        if (slider->slider_value == 0) {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("OFF"));
        } else {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("ON"));
        }
        if (!(caller->animdir < 0.0f)) {
            TheProfile.Preferences.Vibration = (char)slider->slider_value;
        }
    }
}

// FUNCTION: BIONICLE 0x45fdd0
void GUI_GetJonMode(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d102c
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("JON_MODE"));
        if (Game.GenFlags[0x7f] != 0) {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("ON"));
        } else {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("OFF"));
        }
    }
}

// FUNCTION: BIONICLE 0x45fe50
void GUI_GetResolution(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    NUWCHAR *num;

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        num = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d103c
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("RESOLUTION"));
        GUI_SPrintInt(num, ResolutionTable[button->slider_value][0]);
        NuStrCatW(*(NUWCHAR **)destination, num);
        // STRING: BIONICLE 0x5d1038
        NuAsciiToUnicode(num, " x ");
        NuStrCatW(*(NUWCHAR **)destination, num);
        GUI_SPrintInt(num, ResolutionTable[button->slider_value][1]);
        NuStrCatW(*(NUWCHAR **)destination, num);
    }
}

// FUNCTION: BIONICLE 0x45fef0
void GUI_GetShaderVersion(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    char text[8];
    NUWCHAR wtext[8];

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d105c
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHADERVERSION"));
        switch (button->slider_value + 1) {
        case 2:
            // STRING: BIONICLE 0x5d1048
            NuStrCpy(text, "2.0");
            break;
        case 3:
            // STRING: BIONICLE 0x5d104c
            NuStrCpy(text, "2.0A");
            break;
        case 4:
            // STRING: BIONICLE 0x5d1054
            NuStrCpy(text, "3.0");
            break;
        default:
            // STRING: BIONICLE 0x5d1058
            NuStrCpy(text, "1.1");
            break;
        }
        NuAsciiToUnicode(wtext, text);
        NuStrCatW(*(NUWCHAR **)destination, wtext);
    }
}

// FUNCTION: BIONICLE 0x45ffc0
void GUI_GetHiDef(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    NUWCHAR text[16];

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d1078
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("HIRES"));
        if (button->slider_value != 0) {
            // STRING: BIONICLE 0x5d1070
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("HIGH"));
        } else {
            // STRING: BIONICLE 0x5d106c
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("LOW"));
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
        float v;

        if (FlashTimer > 0.0f) {
            v = FlashTimer - FRAMETIME;
        } else {
            v = 1.0f;
        }
        caller->aalpha[0] = FlashTimer = v;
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
        if (caller->angle < 180.0f) {
            theGuiMaker->DrawBox(FlameOffsetA, 0.0f, caller->w, caller->h, 0.0f, 0.0f,
                                 caller->icon->w, caller->icon->h, 0.0f, 0.0f, 0.0f, caller->icon->col,
                                 caller->icon->image->mtl);
        } else {
            theGuiMaker->DrawBox(FlameOffsetB, 0.0f, caller->w, caller->h, 0.0f, 0.0f,
                                 caller->icon->w, caller->icon->h, 0.0f, 0.0f, 0.0f, caller->icon->col,
                                 caller->icon->image->mtl);
        }
    }
}

/* The pause text's width, kept for the cursor (PS2 currentTextLength). */
// GLOBAL: BIONICLE 0x603d4c
static float currentTextLength = 1.0f;

/* The laser menu's bar (PS2 drawLength / negDrawLength), grown towards the pause text's width. */
// GLOBAL: BIONICLE 0x603d50
static float drawLength = 1.0f;

// GLOBAL: BIONICLE 0x603d54
static float negDrawLength = 1.0f;

// FUNCTION: BIONICLE 0x458320
void GUI_LaserMenu(GUIWindow *caller, GUINamed *param) {
    float randOffset;

    if (theGuiMaker != NULL && caller != NULL && caller->icon != NULL && caller->icon->image != NULL &&
        caller->icon->image->mtl != NULL) {
        randOffset = NuRandFloat() * 0.1f;
        if (caller->w >= 0.0f) {
            NewSeekHalfLife(&drawLength, caller->w - currentTextLength * 0.5f, CALCPOW_0_05f);
            drawLength = (1.0f - randOffset) * drawLength;
        } else {
            NewSeekHalfLife(&negDrawLength, caller->w - currentTextLength * -0.5f, CALCPOW_0_05f);
            negDrawLength = (1.0f - randOffset) * negDrawLength;
        }
        if (caller->w >= 0.0f) {
            theGuiMaker->DrawBox(FlameOffsetA, 0.0f, drawLength, caller->h, 0.0f, 0.0f, caller->icon->w,
                                 caller->icon->h, 0.0f, 0.0f, 0.0f, caller->icon->col, caller->icon->image->mtl);
        } else {
            theGuiMaker->DrawBox(FlameOffsetB, 0.0f, negDrawLength, caller->h, 0.0f, 0.0f, caller->icon->w,
                                 caller->icon->h, 0.0f, 0.0f, 0.0f, caller->icon->col, caller->icon->image->mtl);
        }
    }
}

// FUNCTION: BIONICLE 0x458a70
void GUI_DrawVorticesCount(GUIWindow *caller, GUINamed *param) {
    float scale;
    float barsize;
    float uvsize;
    NUCOLOUR32 col;

    if (theGuiMaker != NULL && DAT_00652cbc != NULL) {
        if (caller != NULL && caller->icon != NULL && caller->icon->image != NULL && caller->icon->image->mtl != NULL) {
            scale = DAT_00652cbc->GetHealthNormalised(-1);
            barsize = scale * caller->h;
            uvsize = caller->icon->h;
            theGuiMaker->DrawBox(0.0f, caller->h - barsize, caller->w, barsize, 0.0f, uvsize - uvsize * scale,
                                 caller->icon->w, caller->icon->h, 0.0f, 0.0f, 0.0f, col, caller->icon->image->mtl);
        }
    }
}

/* The slot whose mask bounced last (PS2 lastSelected). */
// GLOBAL: BIONICLE 0x603d9c
static int lastSelected = -1;

// FUNCTION: BIONICLE 0x458b20
void GUI_DrawMaskBounce(GUIWindow *caller, GUINamed *param) {
    int Slot;
    float scale;

    if (theGuiMaker != NULL && caller != NULL && caller->icon != NULL && caller->icon->image != NULL &&
        caller->icon->image->mtl != NULL) {
        Slot = TheProfile.FindMemCardSlot(caller);
        if (Slot >= 0) {
            if (TheProfile.MemCardInfo[Slot].Selected != 0) {
                if (lastSelected != Slot) {
                    MemFlash = 0.0f;
                }
                scale = NU_SIN_LUT((int)(MemFlash * 65536.0f)) * 0.18f + 1.0f;
                theGuiMaker->DrawBox(-((scale - 1.0f) * caller->w * 0.5f), -((scale - 1.0f) * caller->h * 0.5f),
                                     scale * caller->w, scale * caller->h, caller->icon->u, caller->icon->v,
                                     caller->icon->u + caller->icon->w, caller->icon->v + caller->icon->h, 0.0f,
                                     0.0f, 0.0f, caller->icon->col, caller->icon->image->mtl);
                lastSelected = Slot;
            } else {
                theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, caller->icon->u, caller->icon->v,
                                     caller->icon->u + caller->icon->w, caller->icon->v + caller->icon->h, 0.0f,
                                     0.0f, 0.0f, caller->icon->col, caller->icon->image->mtl);
            }
        }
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
            BossHearts[i][j].PrevScale = 1.0f;
            BossHearts[i][j].CurrentScale = 1.0f;
            BossHearts[i][j].TargetScale = 1.0f;
            BossHearts[i][j].PulseTime = 0.0f;
            BossHearts[i][j].HealthMax = ((float)i + 0.5f) * 0.1f + 0.001f;
            BossHearts[i][j].HealthMin = (float)i * 0.1f + 0.001f;
        }
    }
}

struct AIMESSAGESYS_s;
struct AIMESSAGE;
extern "C" float GetAIMessage(AIMESSAGESYS_s *sys, char *name, AIMESSAGE *message);
#define AIMESSAGES (((GameAI *)DAT_0064dc80)->aimessagesys)

// FUNCTION: BIONICLE 0x455cc0
void GUI_QuitLevel(GUIWindow *caller, GUINamed *param) {
    if (DAT_00648c40 != 0) {
        if (Game.Field108 != 0) {
            Game.Field108 = 0;
        } else {
            Game.QuitFlag3c8 = 1;
            Game.DemoPan = 1;
            ChangeLevel("FrontEnd_Hub", 0);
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
    int legoCount;
    float seekcur;

    *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
    if (Game.GenFlags[0x12] != 0) {
        GUI_SPrintInt(*(NUWCHAR **)destination, freedebkeyptr);
        return;
    }
    if (Game.Paused() == 0) {
        if (Game.LevelsAvailable->CurrentLevelSlot == 3 || Game.LevelsAvailable->CurrentLevelSlot == 4) {
            legoCount = TheProfile.TotalLegoCollected - TheProfile.TotalLegoSpent;
        } else {
            legoCount = (int)DAT_00652cbc->CollectedLegoCount;
        }
        if (caller->style[0]->fontScale[0] != (float)LegoFontW) {
            seekcur = caller->style[0]->fontScale[0];

            NewSeekHalfLife(&seekcur, (float)LegoFontW, CALCPOW_0_1f);
            caller->style[0]->fontScale[0] = (float)(int)seekcur;
        }
        if (caller->style[0]->fontScale[1] != (float)LegoFontH) {
            seekcur = caller->style[0]->fontScale[1];

            NewSeekHalfLife(&seekcur, (float)LegoFontH, CALCPOW_0_1f);
            caller->style[0]->fontScale[1] = (float)(int)seekcur;
        }
        LegoFontW = 14;
        LegoFontH = 12;
        if (legoCount > LegoCountVal) {
            LegoCountVal = legoCount;
            caller->style[0]->fontScale[0] = 28.0f;
            caller->style[0]->fontScale[1] = 24.0f;
            DAT_0065069c = 1;
        } else if ((int)DAT_00652cbc->CollectedLegoCount < LegoCountVal) {
            DAT_0065069c = -1;
            LegoCountVal = legoCount;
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
    float scale;

    if (DAT_00652cbc != NULL && theGuiMaker != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (Game.GenFlags[0x12] != 0) {
            GUI_SPrintInt(*(NUWCHAR **)destination, freedebkeyptr);
            return;
        }
        if (Game.Paused() == 0) {
                if (caller->style[0]->fontScale[0] != (float)ZamorFontW) {
                scale = caller->style[0]->fontScale[0];

                NewSeekHalfLife(&scale, (float)ZamorFontW, CALCPOW_0_1f);
                caller->style[0]->fontScale[0] = (float)(int)scale;
            }
                if (caller->style[0]->fontScale[1] != (float)ZamorFontH) {
                scale = caller->style[0]->fontScale[1];

                NewSeekHalfLife(&scale, (float)ZamorFontH, CALCPOW_0_1f);
                caller->style[0]->fontScale[1] = (float)(int)scale;
            }
            cur = DAT_00652cbc->CurrentZamorsCount;
            ZamorFontW = 14;
            ZamorFontH = 12;
            if (cur > ZamorLast) {
                ZamorLast = cur;
            } else if (cur < ZamorLast) {
                ZamorLast = ZamorLast - 5;
                if (cur > ZamorLast) {
                    ZamorLast = cur;
                }
            } else {
                goto print;
            }
            caller->style[0]->fontScale[0] = 28.0f;
            caller->style[0]->fontScale[1] = 24.0f;
        }
    print:
        GUI_SPrintInt(*(NUWCHAR **)destination, ZamorLast);
    }
}
#pragma inline_depth()

/* The Zamor meter's pulses: one per eighth of the gold mode price the Lego count passes. */
#ifdef __clang__
/* Port builds (docs/linux.md 1.21): the GUI scripts draw eight spheres (drawZamorSphere int 0 to 7), and
 * GUI_DrawZamorSphere(Status) write element 7 every frame the meter shows. The original has room for it (the
 * next globals are 0x20 on, and the exe's eighth float here is 0.0); with 7 the write lands on the next
 * variable of the port's layout (the Linux build: TooltipIconFire, so the Actions list's [[fire]] icon
 * crashed in a level, play6). */
#define ZAMOR_SPHERES 8
#else
#define ZAMOR_SPHERES 7
#endif
// GLOBAL: BIONICLE 0x603da0
static float ZamorPulseScale[ZAMOR_SPHERES] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};

// GLOBAL: BIONICLE 0x650700
static float ZamorPulse[ZAMOR_SPHERES];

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

// FUNCTION: BIONICLE 0x459510
void GUI_DrawHitZone(GUIWindow *caller, GUINamed *param) {
    NUCOLOUR32 col;
    float sin;
    float cos;
    int rndrPoints[8];
    float rndrUvs[8];
    float x[4];
    float y[4];
    float tx;
    float ty;
    int j;

    sin = NU_SIN_LUT((int)((caller->aangle[0] * 0.0027777778f) * 65536.0f));
    cos = NU_SIN_LUT((int)((caller->aangle[0] * 0.0027777778f) * 65536.0f + 16384.0f));
    rndrUvs[0] = caller->icon->u;
    rndrUvs[1] = caller->icon->v;
    rndrUvs[2] = caller->icon->u + caller->icon->w;
    rndrUvs[3] = caller->icon->v;
    rndrUvs[4] = caller->icon->u;
    rndrUvs[5] = caller->icon->h + caller->icon->v;
    rndrUvs[6] = caller->icon->u + caller->icon->w;
    rndrUvs[7] = caller->icon->h + caller->icon->v;
    x[0] = 0.0f;
    y[0] = 0.0f;
    y[1] = 0.0f;
    x[2] = 0.0f;
    x[1] = caller->w;
    y[2] = caller->h;
    x[3] = caller->w;
    y[3] = caller->h;
    for (j = 0; j < 4; j++) {
        tx = x[j] - caller->pivx;
        ty = y[j] - caller->pivy - caller->ay[0];
        rndrPoints[j * 2] = (int)(tx * cos - ty * sin) + 320;
        rndrPoints[j * 2 + 1] = (int)(ty * cos + tx * sin) + 240;
    }
    for (j = 0; j < 4; j++) {
        rndrPoints[j * 2] = (int)(((float)rndrPoints[j * 2] + theGuiMaker->physicalDisplay.x) *
                                  theGuiMaker->PhysToVirtualRatioWidth * 16.0f);
        rndrPoints[j * 2 + 1] = (int)(((float)rndrPoints[j * 2 + 1] + theGuiMaker->physicalDisplay.y) *
                                      theGuiMaker->PhysToVirtualRatioHeight * 16.0f);
    }
    // STRING: BIONICLE 0x5d0bcc
    col = theGuiMaker->FindStyle("HITRED")->bkgColour & 0xffffff;
    col |= (int)(caller->alpha * 128.0f) << 24;
    NuRndrTriStrip2di(rndrPoints, rndrUvs, 4, col, (NUMTL *)caller->icon->image->mtl);
}

// FUNCTION: BIONICLE 0x459c50
void GUI_DrawCurSelImage(GUIWindow *caller, GUINamed *param) {
    unsigned int col;

    if (theGuiMaker != NULL && caller != NULL) {
        col = ((int)(caller->aalpha[0] * 128.0f) << 24) | 0x808080;
        theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, col,
                             TheFrontEnd->UnlockRoom.GetCurrentSubImg());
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

/* The tooltip icons the text control codes ("fire", "change", "back", "action", "gold") draw;
 * looked up on first use, cleared when a level loads. */
// GLOBAL: BIONICLE 0x65081c
GUIIcon *TooltipIconFire;

// GLOBAL: BIONICLE 0x650820
GUIIcon *TooltipIconChange;

// GLOBAL: BIONICLE 0x650824
GUIIcon *TooltipIconConst;

// GLOBAL: BIONICLE 0x650828
GUIIcon *TooltipIconGold;

// GLOBAL: BIONICLE 0x65082c
GUIIcon *TooltipIconBack;

// GLOBAL: BIONICLE 0x603e58
float TooltipIconOffsetX = 1.0f;

// GLOBAL: BIONICLE 0x603e5c
float TooltipIconOffsetY = 4.0f;

/* The prescan callback of the GUI's text control codes: draws the icon a code like "fire"
 * names at the place in the line where the code stood (a = the window, b = the code's index in
 * the text, c = the code, d = the full text). */
// FUNCTION: BIONICLE 0x45d540
void GUI_ControlCodeHandler(bh_intptr_t a, int b, bh_intptr_t c, bh_intptr_t d) {
    GUIWindow *caller;
    int len;
    char *code;
    NUWCHAR *string;
    GUIIcon *icon;
    GUIStyle *s;
    GUIText *t;
    float ICON_RADIUS;
    float squash_adjust;
    float screen_w;
    float screen_h;
    float qb;
    float strlen;
    float offset;
    float xPos;
    float yPos;
    float iconX;
    float iconY;
    NUWCHAR wtemp[512];
    NUWCHAR wtempfull[512];

    caller = (GUIWindow *)a;
    len = b;
    code = (char *)c;
    string = (NUWCHAR *)d;
    if (theGuiMaker != NULL && caller != NULL) {
        ICON_RADIUS = 16.0f;
        if (TooltipIconFire == NULL) {
            // STRING: BIONICLE 0x5d0f28
            TooltipIconFire = theGuiMaker->FindIcon("Tooltip_fire");
        }
        if (TooltipIconChange == NULL) {
            // STRING: BIONICLE 0x5d0f1c
            TooltipIconChange = theGuiMaker->FindIcon("ChangeToa");
        }
        if (TooltipIconConst == NULL) {
            TooltipIconConst = theGuiMaker->FindIcon("Tooltip_const");
        }
        if (TooltipIconBack == NULL) {
            // STRING: BIONICLE 0x5d0efc
            TooltipIconBack = theGuiMaker->FindIcon("ButtonEscBack");
        }
        // STRING: BIONICLE 0x5d0ef4
        if (NuStrICmp(code, "fire") == 0) {
            icon = TooltipIconFire;
        } else {
            // STRING: BIONICLE 0x5d0eec
            if (NuStrICmp(code, "change") == 0) {
                icon = TooltipIconChange;
            } else {
                // STRING: BIONICLE 0x5d0ee4
                if (NuStrICmp(code, "back") == 0) {
                    icon = TooltipIconBack;
                } else {
                    if (NuStrICmp(code, "action") == 0) {
                        icon = TooltipIconConst;
                    } else {
                        // STRING: BIONICLE 0x5d0ed4
                        if (NuStrICmp(code, "gold") == 0) {
                            icon = TooltipIconGold;
                        } else {
                            return;
                        }
                    }
                }
            }
        }
        if (icon == NULL) {
            return;
        }
        s = caller->style[caller->state];
        NuStrCpyW(wtemp, string);
        NuQFntEncodeUnicodeString((NUQFNT *)s->font->qfnt, wtemp);
        NuStrCpyW(wtempfull, wtemp);
        wtemp[len] = 0;
        screen_w = theGuiMaker->virtualDisplay.w * 0.5f;
        screen_h = theGuiMaker->virtualDisplay.h * 0.5f;
        NuQFntSet((NUQFNT *)s->font->qfnt);
        squash_adjust = TheProfile.GetPrefWideScreen() ? 0.75f : 1.0f;
        squash_adjust = (s->fontScale[0] * 0.0625f) * squash_adjust;
        NuQFntSetScale((NUQFNT *)s->font->qfnt, squash_adjust, 1.0f);
        qb = NuQFntBaseline((NUQFNT *)s->font->qfnt) * screen_h;
        strlen = NuQFntPrintLenW((NUQFNT *)s->font->qfnt, wtempfull) * screen_w;
        if (strlen > caller->w) {
            NuQFntSetScale((NUQFNT *)s->font->qfnt, ((squash_adjust * caller->w) * 0.95f) / strlen, 1.0f);
            strlen = NuQFntPrintLenW((NUQFNT *)s->font->qfnt, wtempfull) * screen_w;
        }
        offset = NuQFntPrintLenW((NUQFNT *)s->font->qfnt, wtemp) * screen_w;
        t = caller->bolt_on_text;
        switch (t->alignment) {
        case 3:
            xPos = offset + t->margin_x;
            break;
        case 4:
            xPos = offset + (caller->w - t->margin_x - strlen);
            break;
        default:
            xPos = offset + (caller->w * 0.5f - strlen * 0.5f);
            break;
        }
        switch (t->valignment) {
        case 0:
            yPos = t->margin_y + 16.0f;
            break;
        case 2:
            yPos = caller->h - t->margin_y - 16.0f - qb * 0.5f;
            break;
        default:
            yPos = caller->h * 0.5f;
            break;
        }
        xPos = TooltipIconOffsetX + xPos;
        yPos = TooltipIconOffsetY + yPos;
        if (Game.InsidePreLoop) {
            ICON_RADIUS = 8.0f;
            yPos -= 3.0f;
        }
        iconX = xPos - (TheProfile.GetPrefWideScreen() ? 0.75f : 1.0f) * ICON_RADIUS;
        iconY = yPos - ICON_RADIUS;
        theGuiMaker->DrawBox(iconX, iconY, (ICON_RADIUS + ICON_RADIUS) * (TheProfile.GetPrefWideScreen() ? 0.75f : 1.0f),
                             ICON_RADIUS + ICON_RADIUS, icon->u, icon->v, icon->w + icon->u, icon->h + icon->v, 0.0f,
                             0.0f, 0.0f, icon->col, icon->image->mtl);
    }
}

/* The status screen's unlock icons: the masks (0 to 3) and the characters (4 to 8) of the
 * level's unlock, then the other canister and mask animations. */
// GLOBAL: BIONICLE 0x64f118
static MASKCANDATA MaskCans[14];

/* The status screen's pulse timer (0 to 1) and whether all five silver canisters are won. */
// GLOBAL: BIONICLE 0x650730
static float StatusPulseTimer;

// GLOBAL: BIONICLE 0x650830
static char AllSilvCansUnlocked;

/* Starts the status screen's animation for what the level just unlocked (0: a mask, 1: the
 * characters' pair, 2: the silver canister set, 3: the bonus). */
// FUNCTION: BIONICLE 0x45d960
void ShowUnlockMessage(int type) {
    switch (type) {
    case 0:
        MaskCans[9].state = 1;
        MaskCans[9].x = 320.0f;
        MaskCans[9].y = 240.0f;
        MaskCans[9].scale = 0.0f;
        UnlockMessageShown = 1;
        break;
    case 1:
        if (TheProfile.LevelCompletePendingState > StatusLastComplete) {
            MaskCans[10].state = 1;
            MaskCans[10].x = 320.0f;
            MaskCans[10].y = 240.0f;
            MaskCans[10].scale = 0.0f;
            MaskCans[11].state = 1;
            MaskCans[11].x = 320.0f;
            MaskCans[11].y = 240.0f;
            MaskCans[11].scale = 0.0f;
        }
        break;
    case 2:
        if (MaskCans[12].state == 0) {
            MaskCans[12].state = 1;
            MaskCans[12].x = 320.0f;
            MaskCans[12].y = 240.0f;
            MaskCans[12].scale = 0.0f;
        }
        break;
    case 3:
        if (MaskCans[13].state == 0 && Game.LevelsAvailable->LevelTypeSlot[Game.LastLevelPlayed] != 3) {
            MaskCans[13].state = 1;
            MaskCans[13].x = 320.0f;
            MaskCans[13].y = 240.0f;
            MaskCans[13].scale = 0.0f;
        }
        break;
    }
}

// FUNCTION: BIONICLE 0x45da90
void GUI_StatusMaskIcon(GUIWindow *caller, GUINamed *param) {
    int SilvCansUnlocked;
    int CompletionId;
    int UnlockCharId;
    int Id;
    int Y;
    int i;

    SilvCansUnlocked = 0;
    if (caller->age < 0.1f) {
        CompletionId = Game.LevelsAvailable->CompletionId[Game.LastLevelPlayed];
        if (CompletionId > 0) {
            StatusLastComplete = TheProfile.LevelsCompleted[CompletionId];
        }
    }
    int X;
    if (caller->age < 0.1f) {
        for (i = 0; i < 4; i++) {
            Id = Game.LevelMaskIds[i];
            MaskCans[i].state = 0;
            MaskCans[i].icon = NULL;
            MaskCans[i].scale = 1.0f;
            MaskCans[i].alpha = 1.0f;
            MaskCans[i].x = 0.0f;
            MaskCans[i].y = 0.0f;
            Y = Id / 10;
            X = Id - Y * 10;
            MaskCans[i].state = TheProfile.GetRequirement(0, Y, X, 0) != 0 ? 5 : 0;
        }
    }
    for (i = 0; i < 4; i++) {
        if (MaskCans[i].state == 0) {
            Id = Game.LevelMaskIds[i];
            Y = Id / 10;
            X = Id - Y * 10;
            if (TheProfile.GetRequirement(0, Y, X, 0) != 0 && MaskCans[i].state != 5) {
                MaskCans[i].state = 1;
                MaskCans[i].x = 320.0f;
                MaskCans[i].y = 240.0f;
                MaskCans[i].scale = 0.0f;
            }
        }
    }
    if (caller->age < 0.1f) {
        AllSilvCansUnlocked = 0;
        for (i = 4; i < 9; i++) {
            UnlockCharId = Game.LevelsAvailable->UnlockBonusId[Game.LastLevelPlayed];
            MaskCans[i].state = 0;
            MaskCans[i].icon = NULL;
            MaskCans[i].scale = 1.0f;
            MaskCans[i].alpha = 1.0f;
            MaskCans[i].x = 0.0f;
            MaskCans[i].y = 0.0f;
            Y = UnlockCharId / 6;
            if (UnlockCharId == -1) {
                MaskCans[i].state = 7;
            } else {
                X = UnlockCharId - Y * 6;
                if (TheProfile.GetRequirement(1, Y, X, i - 4) != 0) {
                    MaskCans[i].state = 5;
                    SilvCansUnlocked++;
                } else {
                    MaskCans[i].state = 0;
                }
            }
        }
        if (SilvCansUnlocked >= 5) {
            AllSilvCansUnlocked = 1;
            MaskCans[12].state = 5;
        }
    }
    for (i = 4; i < 9; i++) {
        if (MaskCans[i].state == 0) {
            UnlockCharId = Game.LevelsAvailable->UnlockBonusId[Game.LastLevelPlayed];
            Y = UnlockCharId / 6;
            X = UnlockCharId - Y * 6;
            if (UnlockCharId == -1) {
                MaskCans[i].state = 7;
            }
            if (TheProfile.GetRequirement(1, Y, X, i - 4) != 0 && MaskCans[i].state != 5) {
                MaskCans[i].state = 1;
                MaskCans[i].x = 320.0f;
                MaskCans[i].y = 240.0f;
                MaskCans[i].scale = 0.0f;
                continue;
            }
        }
        if (MaskCans[i].state == 5 || MaskCans[i].state == 6) {
            SilvCansUnlocked++;
        }
    }
    if (SilvCansUnlocked >= 5) {
        if (MaskCans[4].state == 5) {
            MaskCans[4].state = 6;
        }
        if (MaskCans[5].state == 5) {
            MaskCans[5].state = 6;
        }
        if (MaskCans[6].state == 5) {
            MaskCans[6].state = 6;
        }
        if (MaskCans[7].state == 5) {
            MaskCans[7].state = 6;
        }
        if (MaskCans[8].state == 5) {
            MaskCans[8].state = 6;
        }
        if (AllSilvCansUnlocked == 0 && MaskCans[12].state == 0) {
            MaskCans[12].state = 1;
            MaskCans[12].x = 320.0f;
            MaskCans[12].y = 240.0f;
            MaskCans[12].scale = 0.0f;
        }
    }
    if (caller->age < 0.1f) {
        AchieveCount = 0;
        for (i = 0; i < 0x31; i++) {
            if (TheProfile.AchievmentsUnlocked[i] != 0) {
                AchieveCount++;
            }
        }
        if (AchieveCount == 0) {
            MaskCans[9].state = 0;
        }
        MaskCans[10].state = 0;
        MaskCans[11].state = 0;
        if (AllSilvCansUnlocked == 0) {
            MaskCans[12].state = 0;
        }
        UnlockCharId = Game.LevelsAvailable->UnlockCharId[Game.LastLevelPlayed];
        Y = UnlockCharId / 6;
        X = UnlockCharId - Y * 6;
        if (UnlockCharId == -1 || TheProfile.GetRequirement(1, Y, X, 0) != 0) {
            if (Game.LevelsAvailable->LevelTypeSlot[Game.LastLevelPlayed] != 3) {
                MaskCans[13].state = 5;
            }
        } else {
            MaskCans[13].state = 0;
        }
    }
    if (StatusPulseTimer < 1.0f) {
        StatusPulseTimer = FRAMETIME + StatusPulseTimer;
    } else {
        StatusPulseTimer -= 1.0f;
    }
}

// FUNCTION: BIONICLE 0x45dec0
void GUI_StatusCharIcon(GUIWindow *caller, GUINamed *param) {
    int i;
    int Id;
    int Y;
    int X;

    if (caller->age < 0.1f) {
        for (i = 4; i < 9; i++) {
            Id = Game.LevelsAvailable->UnlockBonusId[Game.LastLevelPlayed];
            MaskCans[i].state = 0;
            MaskCans[i].icon = NULL;
            MaskCans[i].scale = 1.0f;
            MaskCans[i].alpha = 1.0f;
            MaskCans[i].x = 0.0f;
            MaskCans[i].y = 0.0f;
            Y = Id / 6;
            X = Id - Y * 6;
            if (TheProfile.GetRequirement(1, Y, X, i) != 0) {
                MaskCans[i].state = 5;
            }
        }
    }
    for (i = 4; i < 9; i++) {
        if (MaskCans[i].state == 0) {
            Id = Game.LevelsAvailable->UnlockBonusId[Game.LastLevelPlayed];
            Y = Id / 6;
            X = Id - Y * 6;
            if (TheProfile.GetRequirement(1, Y, X, i) != 0 && MaskCans[i].state != 5) {
                MaskCans[i].state = 1;
                MaskCans[i].x = 320.0f;
                MaskCans[i].y = 240.0f;
                MaskCans[i].scale = 0.0f;
            }
        }
    }
}

extern float CALCPOW_0_04f;
extern float CALCPOW_0_02f;
extern int DAT_00651920;

/* The status screen's last sine value (the bonus icons bob on it). */
// GLOBAL: BIONICLE 0x65072c
static float StatusMaskSin;

/* One unlock icon of the status screen (`param` is its index plus one: the masks 0 to 3, the characters
 * 4 to 8, the achievements 9, the complete discs 10 and 11, the bonus slots 12 and 13): moves it
 * through its states (fly in, wait, settle, bob) and draws it. */
// FUNCTION: BIONICLE 0x459cc0
void GUI_DrawMaskCan(GUIWindow *caller, GUINamed *param) {
    float width;
    float height;
    GUIIcon *tempBuff;
    GUIIcon *icon;
    int Indx;
    int Option;
    NUCOLOUR32 col;
    VARIPTR tempVp;

    if (theGuiMaker == NULL || caller == NULL) {
        return;
    }
    Indx = (int)(bh_intptr_t)param - 1;
    icon = NULL;
    theGuiMaker->GetTopmostParent(caller);
    if (Indx < 4) {
        icon = Icon_can_gold_bg;
    } else if (Indx < 9) {
        icon = Icon_can_sil_bg;
    } else if (Indx < 10) {
        icon = Icon_acheiveStar;
    } else if (Indx < 12) {
        tempVp.voidptr = &tempBuff;
        GUI_GetStatusCompleteIcon(NULL, tempVp, 0);
        icon = tempBuff;
    }
    if (MaskCans[Indx].state == 7) {
        return;
    }
    switch (MaskCans[Indx].state) {
    case 0:
        MaskCans[Indx].x = caller->x;
        MaskCans[Indx].y = caller->y;
        MaskCans[Indx].scale = 0.0f;
        MaskCans[Indx].alpha = 0.0f;
        break;
    case 1:
        MaskCans[Indx].state = 2;
        MaskCans[Indx].timer = 1.0f;
        if (DAT_00651920 != 0) {
            MaskCans[Indx].scale = 1.0f;
            MaskCans[Indx].state = 5;
            MaskCans[Indx].alpha = 1.0f;
            if (Indx == 9) {
                AchieveCount++;
            }
        }
        break;
    case 2:
        if (Indx >= 12 && Indx <= 13) {
            NewSeekHalfLife(&MaskCans[Indx].alpha, 1.0f, CALCPOW_0_25f);
            MaskCans[Indx].x = 0.0f;
            MaskCans[Indx].y = 0.0f;
            MaskCans[Indx].scale = 1.0f;
            if (MaskCans[Indx].alpha >= 0.95f) {
                MaskCans[Indx].alpha = 1.0f;
                MaskCans[Indx].state = 5;
            }
        } else {
            NewSeekHalfLife(&MaskCans[Indx].timer, 0.0f, CALCPOW_0_04f);
            MaskCans[Indx].alpha = 1.0f;
            MaskCans[Indx].scale = (1.0f - MaskCans[Indx].timer) * 2.5f;
            if (MaskCans[Indx].scale >= 2.25f) {
                MaskCans[Indx].scale = 2.5f;
                MaskCans[Indx].alpha = 1.0f;
                MaskCans[Indx].state++;
                MaskCans[Indx].timer = 0.0f;
                ResetSparkleTimer();
                PlayStatusSfx(1);
            }
            width = caller->w * MaskCans[Indx].scale;
            height = caller->h * MaskCans[Indx].scale;
            MaskCans[Indx].x = ((320.0f - width * 0.5f) - theGuiMaker->GetTopmostParent(caller)->x) - caller->x;
            MaskCans[Indx].y = ((240.0f - height * 0.5f) - theGuiMaker->GetTopmostParent(caller)->y) - caller->y;
        }
        break;
    case 3:
        if (MaskCans[Indx].timer < (Indx == 12 || Indx == 13 ? 1.6f : 0.95f)) {
            MaskCans[Indx].timer = FRAMETIME + MaskCans[Indx].timer;
        } else {
            MaskCans[Indx].state = 4;
            MaskCans[Indx].timer = 0.0f;
        }
        break;
    case 4:
        if (Indx < 4) {
            NewSeekHalfLife(&MaskCans[Indx].scale, 1.0f, CALCPOW_0_03f);
        } else {
            NewSeekHalfLife(&MaskCans[Indx].scale, 1.0f, CALCPOW_0_03f);
        }
        if (Indx < 4) {
            NewSeekHalfLife(&MaskCans[Indx].x, 16.0f, CALCPOW_0_03f);
            NewSeekHalfLife(&MaskCans[Indx].y, 0.0f, CALCPOW_0_03f);
            if (MaskCans[Indx].x >= -16.5f && MaskCans[Indx].x <= 16.5f) {
                MaskCans[Indx].alpha = 0.0f;
                MaskCans[Indx].state++;
                PlayStatusSfx(4);
            }
        } else {
            NewSeekHalfLife(&MaskCans[Indx].x, 0.0f, CALCPOW_0_03f);
            NewSeekHalfLife(&MaskCans[Indx].y, 0.0f, CALCPOW_0_03f);
            if (MaskCans[Indx].x >= -0.5f && MaskCans[Indx].x <= 0.5f) {
                MaskCans[Indx].state++;
                PlayStatusSfx(4);
                MaskCans[Indx].timer = 0.0f;
                if (Indx == 9) {
                    AchieveCount++;
                }
            }
        }
        break;
    case 5:
        if (Indx == 10) {
            if (MaskCans[10].timer < 1.0f) {
                MaskCans[10].timer = MaskCans[10].timer + FRAMETIME;
            } else {
                MaskCans[10].timer = MaskCans[10].timer - 1.0f;
            }
        }
        if (Indx == 10 || Indx == 11) {
            MaskCans[Indx].scale = NU_SIN_LUT((int)(MaskCans[10].timer * 32768.0f)) * 0.1f + 1.0f;
            height = MaskCans[Indx].scale * caller->h;
            width = MaskCans[Indx].scale * caller->w;
            MaskCans[Indx].x = -((width - caller->w) * 0.5f);
            MaskCans[Indx].y = -((height - caller->h) * 0.5f);
        } else {
            MaskCans[Indx].x = 0.0f;
            MaskCans[Indx].y = 0.0f;
            MaskCans[Indx].scale = 1.0f;
            if (Indx < 4) {
                NewSeekHalfLife(&MaskCans[Indx].alpha, 1.0f, CALCPOW_0_25f);
            }
        }
        if (Indx != 10 && Indx != 11 && Indx != 9 && Indx != 12) {
            icon = MaskCans[Indx].icon;
        }
        break;
    case 6:
        StatusMaskSin = NU_SIN_LUT((int)((((float)Indx - 4.0f) * 0.2f + StatusPulseTimer) * 65536.0f));
        MaskCans[Indx].x = 0.0f;
        NewSeekHalfLife(&MaskCans[Indx].y, (1.0f - StatusMaskSin) * 6.0f, CALCPOW_0_02f);
        break;
    }
    width = MaskCans[Indx].scale * caller->w;
    height = MaskCans[Indx].scale * caller->h;
    if (MaskCans[Indx].state < 5 && Indx >= 10 && Indx <= 13) {
        if (Indx == 12 || Indx == 13) {
            Option = 0;
            if (Indx == 12) {
                Option = 4;
            } else if (Indx == 13) {
                Option = 5;
            }
            if (Game.LevelsAvailable->LevelTypeSlot[Game.LastLevelPlayed] != 3) {
                theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 0.0f, 0x20000000,
                                     Game.LoadingMasksMtl[Option]);
            }
        }
        if (Indx <= 11) {
            VARIPTR tempVp2;
            GUIIcon *tempBuff2;

            tempBuff2 = NULL;
            tempVp2.voidptr = &tempBuff2;
            GUI_GetStatusLastCompleteIcon(NULL, tempVp2, 0);
            if (tempBuff2 == NULL) {
                theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 0.0f, 0x20000000,
                                     icon->image->mtl);
            } else {
                theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 0.0f, 0x80808080,
                                     tempBuff2->image->mtl);
            }
        }
    }
    if (Indx < 4) {
        if (MaskCans[Indx].state == 5) {
            theGuiMaker->DrawBox(0.0f, 0.0f, caller->w * 2.0f, caller->h, 0.0f, 0.0f, 0.0f,
                                 ((int)(MaskCans[Indx].alpha * 128.0f) << 24) | 0x808080,
                                 Game.LoadingMasksMtl[Indx]);
        } else {
            theGuiMaker->DrawBox(0.0f, 0.0f, caller->w * 2.0f, caller->h, 0.0f, 0.0f, 0.0f, 0x20000000,
                                 Game.LoadingMasksMtl[Indx]);
        }
    } else if (Indx != 10 && Indx != 11 && Indx != 12 && Indx != 13) {
        if (MaskCans[Indx].state >= 5 && Indx != 9) {
            theGuiMaker->DrawBox(MaskCans[Indx].x, MaskCans[Indx].y, caller->w, caller->h, 0.0f, 0.0f, 0.0f,
                                 0x80808080, Icon_canister_silver->image->mtl);
        } else if (Indx != 9) {
            theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 0.0f, 0x20000000,
                                 Icon_can_null_sil->image->mtl);
        } else if (AchieveCount == 0) {
            theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 0.0f, 0x80808080,
                                 Icon_acheiveStarNull->image->mtl);
        } else {
            theGuiMaker->DrawBox(0.0f, 0.0f, caller->w, caller->h, 0.0f, 0.0f, 0.0f, 0x80808080,
                                 Icon_acheiveStar->image->mtl);
        }
    }
    col = ((int)(MaskCans[Indx].alpha * 128.0f) << 24) | 0x808080;
    if (icon != NULL && Indx != 13 && Indx != 12 &&
        (MaskCans[Indx].state < 5 || Indx == 10 || Indx == 11 || Indx == 9)) {
        theGuiMaker->DrawBox(MaskCans[Indx].x, MaskCans[Indx].y, width, height, 0.0f, 0.0f, 0.0f, col,
                             icon->image->mtl);
    } else if (Indx == 12) {
        theGuiMaker->DrawBox(MaskCans[Indx].x, MaskCans[Indx].y, width, height, 0.0f, 0.0f, 0.0f, col,
                             Game.LoadingMasksMtl[4]);
    } else if (Indx == 13) {
        theGuiMaker->DrawBox(MaskCans[13].x, MaskCans[13].y, width, height, 0.0f, 0.0f, 0.0f, col,
                             Game.LoadingMasksMtl[5]);
    }
}

/* The button's parameter is stored in debug flag 0x8f. */
// FUNCTION: BIONICLE 0x45dfd0
void GUI_SetFlag8f(GUIWindow *caller, GUINamed *param) {
    if (theGuiMaker != NULL && caller != NULL) {
        Game.GenFlags[0x8f] = (char)(int)(bh_intptr_t)param;
    }
}

// FUNCTION: BIONICLE 0x45e000
void GUI_SelectLanguage360(GUIWindow *caller, GUINamed *param) {
    int depth = caller->GetDepthFromParent();
    if (--depth != 0) {
        NuLanguageSet(1);
    } else {
        NuLanguageSet(8);
    }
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

    i = caller->GetDepthFromParent();
    if (FlagIcons[i] == NULL) {
        FlagIcons[i] = theGuiMaker->FindIcon(FlagIconName[i]);
    }
    *(GUIIcon **)destination = FlagIcons[i];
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
    *(int *)destination = ((leveldata_s *)DAT_006509e8)->NumLevelChars + 1;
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
#ifdef __clang__ /* the literals' conditional is const char *; cl 7.1 converts it to char * as it does a literal */
        NuStrCat(Name, (char *)(Game.GenFlags[2] != 0 ? "ON" : "OFF"));
#else
        // STRING: BIONICLE 0x5d0628
        NuStrCat(Name, Game.GenFlags[2] != 0 ? "ON" : "OFF");
#endif
        NuAsciiToUnicode(*(NUWCHAR **)destination, Name);
    }
}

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

// FUNCTION: BIONICLE 0x457e90
void GUI_SFXVolProcess(GUIWindow *caller, GUINamed *param) {
    GUIButton *b;
    float vol;

    if (!(caller->animdir < 0.0f)) {
        b = caller->bolt_on_button;
        vol = (float)b->slider_value / (b->slider_max - b->slider_min);
        if (vol != TheProfile.Preferences.SFXVol) {
            SetSoundVolume(vol);
            TheProfile.SetPrefSFXVolume(vol);
        }
    }
}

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

// FUNCTION: BIONICLE 0x457fc0
void GUI_MusicVolProcess(GUIWindow *caller, GUINamed *param) {
    GUIButton *b;
    float vol;

    if (!(caller->animdir < 0.0f)) {
        b = caller->bolt_on_button;
        vol = (float)b->slider_value / (b->slider_max - b->slider_min);
        if (vol != TheProfile.Preferences.MusicVol) {
            SetMusicVolume(vol);
            TheProfile.SetPrefMusicVolume(vol);
        }
    }
}

#pragma optimize("p", on)
// FUNCTION: BIONICLE 0x458030
void GUI_MotionBlurProcess(GUIWindow *caller, GUINamed *param) {
    float sens;

    if (!(caller->animdir < 0.0f)) {
        sens = (float)caller->bolt_on_button->slider_value;
        // The original loads MouseSens first, then sens (0x45805d, 0x458063; fucompp at 0x458067).
        if (sens != TheProfile.Preferences.MouseSens) {
            TheProfile.SetPrefMouseSens(sens);
        }
    }
}

#pragma optimize("p", off)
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
    GUIButton *b = caller->bolt_on_button;

    b->slider_value = PCGetConfigValue(8);
}

// FUNCTION: BIONICLE 0x458170
void GUI_GetCurrentVibration(GUIWindow *caller, GUINamed *param) {
    bool v = TheProfile.Preferences.Vibration != 0;

    caller->bolt_on_button->slider_value = v;
}

// FUNCTION: BIONICLE 0x458190
void GUI_GetCurrentWidescreen(GUIWindow *caller, GUINamed *param) {
    GUIButton *b = caller->bolt_on_button;

    b->slider_value = PCGetConfigValue(0x15);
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

/* PC 0x460050 on (part 2): mostly PC-only text queries (settings, controls), the HUD and the
 * tables that register the callbacks. */
// FUNCTION: BIONICLE 0x460050
void GUI_GetPCBrightness(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    NUWCHAR *buf;
    NUWCHAR num[4];

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        buf = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = buf;
        // STRING: BIONICLE 0x5d1080
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("PCBRIGHTNESS"));
        GUI_SPrintInt(num, button->slider_value);
        BrightSlider = (float)button->slider_value;
        PCSetGamma(2.0f - (GammaSlider * 0.1f + 0.5f), BrightSlider * 0.2f);
        NuStrCatW(*(NUWCHAR **)destination, num);
    }
}

// FUNCTION: BIONICLE 0x460110
void GUI_GetPCGamma(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;
    NUWCHAR *buf;
    NUWCHAR num[4];

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        if (button != NULL) {
            buf = theGuiMaker->GetTempTextBuffer();
            *(NUWCHAR **)destination = buf;
            GammaSlider = (float)button->slider_value;
            // STRING: BIONICLE 0x5d1090
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("PCGAMMA"));
            GUI_SPrintInt(num, (int)GammaSlider);
            PCSetGamma(2.0f - (GammaSlider * 0.1f + 0.5f), BrightSlider * 0.2f);
            NuStrCatW(*(NUWCHAR **)destination, num);
        }
    }
}

// FUNCTION: BIONICLE 0x4601f0
void GUI_GetAntialias(GUIWindow *caller, void *destination, int param) {
    NUWCHAR *level;

    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (caller->bolt_on_button != NULL) {
            switch (caller->bolt_on_button->slider_value) {
            case 1:
                // STRING: BIONICLE 0x5d1098
                level = NuStringTableGetByName("AA_2X");
                break;
            case 2:
                // STRING: BIONICLE 0x5d10a0
                level = NuStringTableGetByName("AA_4X");
                break;
            case 3:
                // STRING: BIONICLE 0x5d10a8
                level = NuStringTableGetByName("AA_8X");
                break;
            default:
                // STRING: BIONICLE 0x5d10b0
                level = NuStringTableGetByName("AA_NONE");
                break;
            }
        }
        // STRING: BIONICLE 0x5d067c
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("ANTIALIAS"));
        NuStrCatW(*(NUWCHAR **)destination, level);
    }
}

// FUNCTION: BIONICLE 0x4603e0
void GUI_GetInvertText(GUIWindow *caller, void *destination, int param) {
    GUIButton *button;

    if (theGuiMaker != NULL && caller != NULL) {
        button = caller->bolt_on_button;
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d10b8
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("INVERT_Y"));
        if (button->slider_value == 0) {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("OFF"));
        } else {
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("ON"));
        }
    }
}

// FUNCTION: BIONICLE 0x460460
void GUI_GetCurRoomName(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        *(NUWCHAR **)destination = NuStringTableGetByName(TheFrontEnd->RoomDescStr);
        if (caller->bolt_on_text != NULL) {
            caller->bolt_on_text->DoPreScanForCode = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x4604b0
void GUI_GetBossDesc(GUIWindow *caller, void *destination, int param) {
    char text[64];

    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (param == 0) {
            // STRING: BIONICLE 0x5d10e0
            sprintf(text, "Boss%i_Name", TheFrontEnd->BossRoom.SelIndx + 1);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
        } else if (param == 1) {
            // STRING: BIONICLE 0x5d10d4
            sprintf(text, "Boss%i_Desc", TheFrontEnd->BossRoom.SelIndx + 1);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
        } else if (param == 2) {
            // STRING: BIONICLE 0x5d10d0
            sprintf(text, "%i", TheFrontEnd->BossRoom.SelIndx + 1);
            NuAsciiToUnicode(*(NUWCHAR **)destination, text);
        } else if (param == 3) {
            if (TheFrontEnd->BossRoom.GetBossUnlocked(TheFrontEnd->BossRoom.SelIndx) != 0) {
                sprintf(text, "Boss%i_Name", TheFrontEnd->BossRoom.SelIndx + 1);
                *(NUWCHAR **)destination = NuStringTableGetByName(text);
            } else {
                // STRING: BIONICLE 0x5d10c4
                *(NUWCHAR **)destination = NuStringTableGetByName("MEM_EMPTY");
            }
        }
    }
}

// FUNCTION: BIONICLE 0x460630
void GUI_GetSelectedLevelName(GUIWindow *caller, void *destination, int param) {
    char text[64];

    if (theGuiMaker == NULL) {
        return;
    }
    if (caller == NULL) {
        return;
    }
    if (TheFrontEnd != NULL) {
        if (TheFrontEnd->MapRoom.ChosenLevelIndx >= 0) {
            sprintf(text, "Level_%s", Game.LevelsAvailable->LevelName[TheFrontEnd->MapRoom.ChosenLevelIndx]);
            SelectedLevelName = NuStringTableGetByName(text);
        }
    } else {
        sprintf(text, "Level_%s", Game.LevelsAvailable->LevelName[Game.LevelsAvailable->CurrentLevelSlot]);
        SelectedLevelName = NuStringTableGetByName(text);
    }
    *(NUWCHAR **)destination = SelectedLevelName;
}

// FUNCTION: BIONICLE 0x4606d0
void GUI_GetSelectedZoneName(GUIWindow *caller, void *destination, int param) {
    char text[64];

    if (theGuiMaker != NULL && caller != NULL && TheFrontEnd != NULL && TheFrontEnd->MapRoom.ChosenZone != -1) {
        // STRING: BIONICLE 0x5d10ec
        sprintf(text, "Levelset_%s", Game.LevelsAvailable->LevelSet[TheFrontEnd->MapRoom.ChosenZone + 2].Name);
        *(NUWCHAR **)destination = NuStringTableGetByName(text);
    }
}

/* The navigation hint on the level select: shown while the front end has one for this direction. */
// FUNCTION: BIONICLE 0x460750
void GUI_GetNavInst(GUIWindow *caller, void *destination, int param) {
    char text[64];

    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        if (caller->bolt_on_text != NULL) {
            caller->bolt_on_text->DoPreScanForCode = 1;
        }
        if (TheFrontEnd->NavHelp[param] != 0) {
            // STRING: BIONICLE 0x5d10f8
            sprintf(text, "NAV_INSTR%i", param);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
            NewSeekHalfLife(&caller->aalpha[0], 1.0f, CALCPOW_0_25f);
        } else {
            NewSeekHalfLife(&caller->aalpha[0], 0.0f, CALCPOW_0_25f);
        }
    }
}

/* What the shop's help line says, by what the shop is doing (param 0: the select/accept
 * button, 1: the back button). */
// FUNCTION: BIONICLE 0x460820
void GUI_GetShopHelp(GUIWindow *caller, void *destination, int param) {
    int context;

    if (theGuiMaker != NULL && caller != NULL && TheFrontEnd != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        context = TheFrontEnd->ShopRoom.UpdateShopContext();
        switch (context) {
        case 9:
            switch (param) {
            case 0:
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_SELECT"));
                break;
            case 1:
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_BACKUP"));
                break;
            }
            break;
        case 7:
            switch (param) {
            case 0:
                if (TheFrontEnd->ShopRoom.FindActiveUpgrade() == -1) {
                    // STRING: BIONICLE 0x5d1118
                    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_XBACKUP"));
                } else {
                    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_SELECT"));
                }
                break;
            case 1:
                // STRING: BIONICLE 0x5d113c
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_BACKUP"));
                break;
            }
            break;
        case 4:
            switch (param) {
            case 0:
                // STRING: BIONICLE 0x5d112c
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_SELECT"));
                break;
            case 1:
                // STRING: BIONICLE 0x5d1104
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_EXITNEW"));
                break;
            }
            break;
        case 10:
            switch (param) {
            case 0:
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_XBACKUP"));
                break;
            case 1:
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_BACKUP"));
                break;
            }
            break;
        default:
            caller->Activate(0);
            break;
        }
        if (caller->bolt_on_text != NULL) {
            caller->bolt_on_text->DoPreScanForCode = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x460990
void GUI_GetMouseSensTxt(GUIWindow *caller, void *destination, int param) {
    char text[32];
    NUWCHAR num[32];

    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d114c
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("MOUSE_SENS"));
        sprintf(text, "%d", caller->bolt_on_button->slider_value + 1);
        NuAsciiToUnicode(num, text);
        NuStrCatW(*(NUWCHAR **)destination, num);
    }
}

/* The control method's name (keyboard, gamepad or custom) and the settings that go with it. */
// FUNCTION: BIONICLE 0x460a20
void GUI_PredefControls(GUIWindow *caller, void *destination, int param) {
    int method;

    if (theGuiMaker != NULL && caller != NULL) {
        method = caller->bolt_on_button->slider_value;
        switch (method) {
        case 0:
            PcControlMethod = 2;
            break;
        case 1:
            PcControlMethod = 0;
            break;
        case 2:
            PcControlMethod = 3;
            break;
        }
        if (ControlChanged != method) {
            PcInput_CopyBindings(PcInput_GetPadPort(0), 1);
        }
        if (method == 2) {
            // STRING: BIONICLE 0x5d1184
            theGuiMaker->ActivateWindow("UserControls", 1);
        } else {
            theGuiMaker->ActivateWindow("UserControls", 0);
        }
        ControlChanged = method;
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        // STRING: BIONICLE 0x5d1174
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("CONTROLMETHOD"));
        switch (method) {
        case 0:
            // STRING: BIONICLE 0x5d1158
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("KEYBOARD1"));
            break;
        case 1:
            // STRING: BIONICLE 0x5d1164
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("GAMEPAD"));
            break;
        case 2:
            // STRING: BIONICLE 0x5d116c
            NuStrCatW(*(NUWCHAR **)destination, NuStringTableGetByName("CUSTOM"));
            break;
        }
    }
}

/* The help text the pause menu cycles through: "<prefix>1".."<prefix>5", fading in as the
 * window ages. */
// FUNCTION: BIONICLE 0x460b30
void GUI_GetHintCurrent(GUIWindow *caller, void *destination, int param) {
    char text[256];
    float duration;
    float frac;
    int depth;

    if (theGuiMaker != NULL && caller != NULL) {
        if (caller->bolt_on_text != NULL) {
            caller->bolt_on_text->DoPreScanForCode = 1;
        }
        duration = (float)(NumHelpLines * 3) + 1.0f;
        frac = caller->age / duration;
        HintFade = caller->age - duration;
        if (frac > 1.0f) {
            frac = 1.0f;
        }
        if (HintFade < 0.0f) {
            HintFade = 0.0f;
        }
        depth = caller->GetDepthFromParent();
        if (depth <= 4) {
            *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
            // STRING: BIONICLE 0x5d1194
            sprintf(text, "%s%i", TheHelp->CurrentHintText, depth + 1);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
            if (frac >= 1.0f) {
                caller->parent->parent->timeout = 0.5f;
            } else {
                caller->parent->parent->timeout = 0.0f;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x460c90
void GUI_GetNumHelpLines(GUIWindow *caller, void *destination, int param) {
    char text[64];
    int i;

    NumHelpLines = 0;
    for (i = 0; i < 7; i++) {
        sprintf(text, "%s%i", TheHelp->CurrentHintText, i + 1);
        if (NuStringTableGetByName(text) == NULL) {
            break;
        }
        NumHelpLines++;
    }
    *(int *)destination = NumHelpLines;
}

/* What a control is bound to, as text. The parent button's state shows whether the key can be
 * changed: keys the keyboard can't rebind are greyed out, a taken one is shown as such. */
// FUNCTION: BIONICLE 0x4602a0
void GUI_GetKeyName(GUIWindow *caller, void *destination, int param) {
    int pad;
    int key;
    int ctrl;

    if (theGuiMaker != NULL && caller != NULL) {
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        ctrl = param;
        key = ctrl + 1;
        if (PcInput_PortIsKeyboard(0) != 0 && caller->parent != NULL &&
            (key == 8 || key == 14 || key == 13 || key == 21 || key == 22 || key == 11 || key == 12 || key == 15)) {
            caller->parent->SetState(DISABLED);
        } else {
            if (caller->parent->state == DSELECTED) {
                caller->parent->SetState(ENABLED);
            } else if (PcInput_PortIsKeyboard(0) == 0 && caller->parent->state == DISABLED) {
                caller->parent->SetState(ENABLED);
            }
        }
        if (caller->state != 4 && caller->state != 5 && ctrl >= 0 && ctrl < 23) {
            if (ControlTaken[ctrl + 1] != 0) {
                if (caller->parent != NULL) {
                    caller->parent->SetState((STATE)4);
                }
                caller->SetState((STATE)4);
            }
        }
        if (ControlTaken[ctrl + 1] == 0 && caller->state == 4 && caller->parent != NULL) {
            caller->parent->SetState(ENABLED);
        }
        if (caller->parent != NULL) {
            caller->SetState(caller->parent->state);
        }
        pad = PcInput_GetPadPort(0);
        NuUTF8ToUnicode(*(NUWCHAR **)destination, (NUWCHAR8 *)PcInput_GetCtrlInputString(pad, ctrl, 1));
    }
}

// FUNCTION: BIONICLE 0x460d30
void GUI_GetSpinnerAngle(GUIWindow *caller, void *destination, int param) {
    Game.SpinAngle += FRAMETIME * GuiSpinSpeed;
    if (Game.SpinAngle >= 360.0f) {
        Game.SpinAngle -= 360.0f;
    }
    if (Game.SpinAngle < 0.0f) {
        Game.SpinAngle += 360.0f;
    }
    *(float *)destination = Game.SpinAngle;
}

// FUNCTION: BIONICLE 0x460da0
void GUI_GetStartTextFadeAlpha(GUIWindow *caller, void *destination, int param) {
    *(float *)destination = StartTextFade;
}

// FUNCTION: BIONICLE 0x460db0
void GUI_GetPauseTextFadeAlpha(GUIWindow *caller, void *destination, int param) {
    if (DAT_0064dfd0 > 0.5f) {
        *(float *)destination = 0.0f;
    } else {
        *(float *)destination = 1.0f - DAT_0064dfd0 * 2.0f;
    }
}

// FUNCTION: BIONICLE 0x460df0
void GUI_GetVerticalFadeAlpha(GUIWindow *caller, void *destination, int param) {
    if (caller != NULL) {
        *(float *)destination = NuFabs((caller->GetAbsoluteY() + caller->h * 0.5f - 240.0f) / GuiVerticalFadeRange);
    }
}

// FUNCTION: BIONICLE 0x460e30
void GUI_GetLevelIntroNameFadeAlpha(GUIWindow *caller, void *destination, int param) {
    *(float *)destination = DAT_0064dfd0;
}

// FUNCTION: BIONICLE 0x460e40
void GUI_GetCustomFadeAlpha(GUIWindow *caller, void *destination, int param) {
    *(float *)destination = DAT_0065173c;
}

/* The credits: the scroll position, the number of lines and each line's text (a window's
 * place among its siblings is its line). */
// FUNCTION: BIONICLE 0x460e50
void GUI_GetCreditScroll(GUIWindow *caller, void *destination, int param) {
    *(float *)destination = CreditsData != NULL ? CreditsData->m_ScrollOffset : 0.0f;
}

// FUNCTION: BIONICLE 0x460e70
void GUI_GetCreditCount(GUIWindow *caller, void *destination, int param) {
    if (CreditsData != NULL) {
        *(int *)destination = CreditsData->m_CreditCount;
    } else {
        *(int *)destination = 0;
    }
}

// FUNCTION: BIONICLE 0x460ea0
void GUI_GetCreditLine(GUIWindow *caller, void *destination, int param) {
    int line;
    char *text;

    line = caller->GetDepthFromParent();
    if (CreditsData != NULL) {
        if (line < CreditsData->MAX_CREDITS) {
            text = (char *)CreditsData->m_CreditText[line];
        } else {
            text = NULL;
        }
        *(char **)destination = text;
    } else {
        *(char **)destination = NULL;
    }
}

/* The unlock screen's text for the three Piraka (a name tied to what was just unlocked). */
/* (These call GUIMaker::GetTempTextBuffer where part 1 and the queries below inline it.) */
#pragma inline_depth(0)
// FUNCTION: BIONICLE 0x461390
void GUI_GetPirakaUnlock3dA(GUIWindow *caller, void *destination, int param) {
    char text[64];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = NULL;
        if (TheDownloadManager != NULL) {
            // STRING: BIONICLE 0x5d11bc
            sprintf(text, "NEWPIRAKAUNLOCKA%d", TheDownloadManager->Toy.PirakaCharacterIndx - 5);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
            if (*(NUWCHAR **)destination != NULL) {
                return;
            }
        }
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuAsciiToUnicode(*(NUWCHAR **)destination, "");
    }
}

/* The other two Piraka's unlock text. */
// FUNCTION: BIONICLE 0x461410
void GUI_GetPirakaUnlock3dB(GUIWindow *caller, void *destination, int param) {
    char text[64];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = NULL;
        if (TheDownloadManager != NULL) {
            // STRING: BIONICLE 0x5d11d0
            sprintf(text, "NEWPIRAKAUNLOCKB%d", TheDownloadManager->Toy.PirakaCharacterIndx - 5);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
            if (*(NUWCHAR **)destination != NULL) {
                return;
            }
        }
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuAsciiToUnicode(*(NUWCHAR **)destination, "");
    }
}

// FUNCTION: BIONICLE 0x461490
void GUI_GetPirakaUnlock3dC(GUIWindow *caller, void *destination, int param) {
    char text[64];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = NULL;
        if (TheDownloadManager != NULL) {
            // STRING: BIONICLE 0x5d11e4
            sprintf(text, "NEWPIRAKAUNLOCKC%d", TheDownloadManager->Toy.PirakaCharacterIndx - 5);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
            if (*(NUWCHAR **)destination != NULL) {
                return;
            }
        }
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuAsciiToUnicode(*(NUWCHAR **)destination, "");
    }
}

#pragma inline_depth()

/* The collected/total canister counts as text (the text buffer's ring is inlined here). */
// FUNCTION: BIONICLE 0x461510
void GUI_GetNewNumSilvCans(GUIWindow *caller, void *destination, int param) {
    char text[12];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = TempText(theGuiMaker);
        sprintf(text, "%i/%i", SilvTotal, NumSilverCanisters);
        NuAsciiToUnicode(*(NUWCHAR **)destination, text);
    }
}

// FUNCTION: BIONICLE 0x4615b0
void GUI_GetNewNumGoldCans(GUIWindow *caller, void *destination, int param) {
    char text[12];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = TempText(theGuiMaker);
        sprintf(text, "%i/%i", GoldTotal, NumGoldCanisters);
        NuAsciiToUnicode(*(NUWCHAR **)destination, text);
    }
}

/* "<action>:  <key>" for the three keys the controls screen shows. */
// FUNCTION: BIONICLE 0x461650
void GUI_GetChangeToaKey(GUIWindow *caller, void *destination, int param) {
    NUWCHAR sep[6];
    NUWCHAR key[64];

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    sep[0] = ':';
    sep[1] = ' ';
    sep[2] = ' ';
    sep[3] = 0;
    caller->bolt_on_text->DoPreScanForCode = 1;
    param = PcInput_GetPadPort(0);
    NuUTF8ToUnicode(key, (NUWCHAR8 *)PcInput_GetCtrlInputString(param, 2, 1));
    // STRING: BIONICLE 0x5d11f8
    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("CHANGETOA"));
    NuStrCatW(*(NUWCHAR **)destination, sep);
    NuStrCatW(*(NUWCHAR **)destination, key);
}

// FUNCTION: BIONICLE 0x461750
void GUI_GetConstKey(GUIWindow *caller, void *destination, int param) {
    NUWCHAR sep[6];
    NUWCHAR key[64];

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    sep[0] = ':';
    sep[1] = ' ';
    sep[2] = ' ';
    sep[3] = 0;
    caller->bolt_on_text->DoPreScanForCode = 1;
    param = PcInput_GetPadPort(0);
    NuUTF8ToUnicode(key, (NUWCHAR8 *)PcInput_GetCtrlInputString(param, 2, 1));
    // STRING: BIONICLE 0x5d1204
    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("CONSTRACT"));
    NuStrCatW(*(NUWCHAR **)destination, sep);
    NuStrCatW(*(NUWCHAR **)destination, key);
}

// FUNCTION: BIONICLE 0x461850
void GUI_GetShootKey(GUIWindow *caller, void *destination, int param) {
    NUWCHAR sep[6];
    NUWCHAR key[64];

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    sep[0] = ':';
    sep[1] = ' ';
    sep[2] = ' ';
    sep[3] = 0;
    caller->bolt_on_text->DoPreScanForCode = 1;
    param = PcInput_GetPadPort(0);
    NuUTF8ToUnicode(key, (NUWCHAR8 *)PcInput_GetCtrlInputString(param, 2, 1));
    // STRING: BIONICLE 0x5d1210
    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOOT"));
    NuStrCatW(*(NUWCHAR **)destination, sep);
    NuStrCatW(*(NUWCHAR **)destination, key);
}

// FUNCTION: BIONICLE 0x461950
void GUI_SlotSelected(GUIWindow *caller, void *destination, int param) {
    int slot;

    slot = TheProfile.FindMemCardSlot(caller);
    if (slot >= 0) {
        *(int *)destination = TheProfile.MemCardInfo[slot].Selected == 0;
    }
}

// FUNCTION: BIONICLE 0x461980
void GUI_SilvCansTextAlpha(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && caller != NULL) {
        if (NumSilverCanisters != 0 && SilvTotal < 5) {
            *(float *)destination = 1.0f;
        } else {
            *(float *)destination = 0.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x4619c0
void GUI_GetNewLegoAlpha(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && caller != NULL) {
        if (BarMoving != 0) {
            *(float *)destination = 1.0f;
        } else {
            *(float *)destination = 0.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x4619f0
void GUI_PressStartCB(GUIWindow *caller, void *destination, int param) {
    // STRING: BIONICLE 0x5d1218
    *(NUWCHAR **)destination = NuStringTableGetByName("PRESS_START");
}

/* The AI script's print text (index 1-4: fixed texts, 2 with the dead creature count, 5 the timer). */
// FUNCTION: BIONICLE 0x461cc0
void GUI_AI_PRINT(GUIWindow *caller, void *destination, int param) {
    NUWCHAR wtext[10];
    char text[128];
    NUWCHAR **ptxt = (NUWCHAR **)destination;

    NUWCHAR *buf = TempText(theGuiMaker);
    *ptxt = buf;
    switch (AI_PRINT_INDEX) {
    case 1:
        // STRING: BIONICLE 0x5d1290
        *ptxt = NuStringTableGetByName("AI_PRINT1");
        break;
    case 2:
        text[0] = 0;
        *ptxt = buf;
        // STRING: BIONICLE 0x5d1284
        NuStrCpyW(*ptxt, NuStringTableGetByName("AI_PRINT2"));
        // STRING: BIONICLE 0x5d1244
        sprintf(text, " %i", LastDeadCount);
        NuAsciiToUnicode(wtext, text);
        NuStrCatW(*ptxt, wtext);
        break;
    case 3:
        // STRING: BIONICLE 0x5d1278
        *ptxt = NuStringTableGetByName("AI_PRINT3");
        break;
    case 4:
        // STRING: BIONICLE 0x5d126c
        *ptxt = NuStringTableGetByName("AI_PRINT4");
        break;
    case 5:
        if (AI_PRINT_TIMER > 0.0f) {
            // STRING: BIONICLE 0x5d1264
            sprintf(text, "%.01f", AI_PRINT_TIMER);
        } else {
            sprintf(text, "0.0");
        }
        NuAsciiToUnicode(*ptxt, text);
        break;
    }
}

/* The credits' text styles: the five CREDITS_n styles, looked up on first use. */
// GLOBAL: BIONICLE 0x64eda8
GUIStyle *CreditStyles[10];

// FUNCTION: BIONICLE 0x461e40
void GUI_GetCreditStyle(GUIWindow *caller, void *destination, int param) {
    int line;
    int style;

    if (CreditsData != NULL) {
        if (CreditStyles[0] == NULL) {
            // STRING: BIONICLE 0x5d12cc
            CreditStyles[0] = theGuiMaker->FindStyle("CREDITS_0");
        }
        if (CreditStyles[1] == NULL) {
            // STRING: BIONICLE 0x5d12c0
            CreditStyles[1] = theGuiMaker->FindStyle("CREDITS_1");
        }
        if (CreditStyles[2] == NULL) {
            // STRING: BIONICLE 0x5d12b4
            CreditStyles[2] = theGuiMaker->FindStyle("CREDITS_2");
        }
        if (CreditStyles[3] == NULL) {
            // STRING: BIONICLE 0x5d12a8
            CreditStyles[3] = theGuiMaker->FindStyle("CREDITS_3");
        }
        if (CreditStyles[4] == NULL) {
            // STRING: BIONICLE 0x5d129c
            CreditStyles[4] = theGuiMaker->FindStyle("CREDITS_4");
        }
        line = caller->GetDepthFromParent();
        if (line < CreditsData->MAX_CREDITS) {
            style = CreditsData->m_CreditStyle[line];
        } else {
            style = 0;
        }
        if (style < 10) {
            *(GUIStyle **)destination = CreditStyles[style];
            return;
        }
    }
    *(GUIStyle **)destination = NULL;
}

/* The radar window's tuning: the world range it covers, where the fade starts and ends, the
 * blip sizes and the colours of the blip types. */
// GLOBAL: BIONICLE 0x603d60
float RadarRange = 25.0f;

// GLOBAL: BIONICLE 0x603d64
float RadarFadeEnd = 100.0f;

// GLOBAL: BIONICLE 0x603d68
float RadarEdgeScale = 0.7f;

// GLOBAL: BIONICLE 0x603d6c
float RadarBlipSize = 4.0f;

// GLOBAL: BIONICLE 0x603d74
float RadarBlipSizeLarge = 6.0f;

// GLOBAL: BIONICLE 0x603d78
unsigned int RadarColours[8] = {0x80000080, 0x80800000, 0x80008000, 0x80808080,
                                0x80286480, 0x80000000, 0x80000080, 0x80007680};

// GLOBAL: BIONICLE 0x603eb0
float RadarSizeX = 9500.0f;

// GLOBAL: BIONICLE 0x603eb4
float RadarPosX = 10400.0f;

// GLOBAL: BIONICLE 0x603eb8
float RadarPosY = 3600.0f;

// GLOBAL: BIONICLE 0x603ebc
float RadarAspect = 0.4f;

extern float RadarScale;

// FUNCTION: BIONICLE 0x461f30
void GUI_DrawRadar(GUIWindow *caller, GUINamed *param) {
    float x;
    GUIIcon *current_blob;
    NUCOLOUR32 col;
    RadarBlip *blip;
    float x_mul;
    float y_mul;
    int lookAngle;
    float diameter;
    float rotAngle;
    float x_orig;
    float y_orig;
    float progress_pulsate;
    float rad;
    float blipAnim;
    VuVec target_pos;
    VuVec ZLook;
    float rsin;
    float rcos;
    float w;
    float result;
    float uv[2][2];
    float inv;

    if (!(theGuiMaker != NULL && theRadar != NULL && caller != NULL && DAT_00652cbc != NULL)) {
        return;
    }
    theRadar->radarMap.Draw(
        NULL, caller->w * theGuiMaker->PhysToVirtualRatioWidth * RadarSizeX * 0.5f - 70.0f,
        (theGuiMaker->physicalDisplay.x + theGuiMaker->PhysToVirtualRatioWidth * caller->parent->x) * RadarPosX + 35.0f,
        (theGuiMaker->physicalDisplay.y + caller->parent->y * theGuiMaker->PhysToVirtualRatioHeight) * RadarPosY + 35.0f,
        (theGuiMaker->PhysToVirtualRatioHeight / theGuiMaker->PhysToVirtualRatioWidth) * RadarAspect, 1.3f);
    progress_pulsate = 0.0f;
    if (TheLevelManager != NULL) {
        progress_pulsate = RadarBlipSize * TheLevelManager->fast_pulsate * 0.5f;
    }
    ZLook.x = DAT_00652cbc->CameraMtx.m[2][0];
    ZLook.z = DAT_00652cbc->CameraMtx.m[2][2];
    lookAngle = NuAtan2D(ZLook.x, ZLook.z);
    rsin = NU_SIN_LUT(lookAngle);
    rcos = NU_COS_LUT(lookAngle);
    blip = theRadar->Blips.head;
    x_orig = caller->w * 0.5f;
    y_orig = caller->h * 0.5f;
    w = 1.0f / (RadarRange / RadarScale);
    x_mul = x_orig * w;
    x_mul = x_mul * RadarEdgeScale;
    y_mul = y_orig * w;
    y_mul = y_mul * RadarEdgeScale;
    for (; blip != NULL; blip = blip->next) {
        target_pos.x = blip->pos.x;
        target_pos.z = blip->pos.z;
        rotAngle = 0.0f;
        blipAnim = 1.0f;
        inv = 1.0f / RadarScale;
        inv = inv * RadarRange;
        if (blip->range_sqr > inv * inv) {
            x = NuFsqrt(blip->range_sqr);
            w = RadarRange / RadarScale;
            target_pos.x = target_pos.x * (w / x);
            target_pos.z = w / x * target_pos.z;
            blipAnim = RadarFadeEnd - w;
            x = x - w;
            result = x != 0.0f && blipAnim != 0.0f ? x / blipAnim : 0.0f;
            blipAnim = 1.0f - result;
        }
        if (blip->critical == 0 && blip->type != 5) {
            rad = RadarBlipSize;
        } else {
            blipAnim = 1.0f;
            rad = RadarBlipSizeLarge + progress_pulsate;
        }
        switch (blip->type) {
        case 5:
            col = ((int)(blipAnim * 128.0f) << 24) | 0x80;
            current_blob = Icon_radar_blob_boss;
            break;
        case 4:
            col = ((int)(blipAnim * 128.0f) << 24) | 0x80;
            current_blob = blip->critical ? Icon_radar_blob_arrow : Icon_radar_blob_enemy;
            break;
        case 6:
            col = ((int)(blipAnim * 128.0f) << 24) | 0x8000;
            current_blob = Icon_radar_blob_enemy;
            break;
        case 7:
        case 8:
            col = (((int)((TheLevelManager->fast_pulsate + 1.0f) * 64.0f) & 0xff) | ((int)(128.0f * blipAnim) << 16)) << 8 | 0x80;
            if (blip->critical) {
                current_blob = Icon_radar_blob_arrow;
            } else {
                current_blob = Icon_radar_blob_filled;
            }
            break;
        case 1:
            col = ((int)(blipAnim * 128.0f) << 24) | 0x8080;
            if (blip->critical) {
                current_blob = Icon_radar_blob_arrow;
            } else {
                current_blob = Icon_radar_blob_filled;
            }
            break;
        case 2:
            col = ((int)(blipAnim * 128.0f) << 24) | 0x286480;
            current_blob = Icon_radar_blob_filled;
            if (DAT_00652cbc->CharacterDeathTime[4] != 0.0f) {
                current_blob = Icon_radar_blob_hollow;
            }
            if (theRadar->mask_required == 4) {
                rad = RadarBlipSizeLarge;
            }
            break;
        case 0:
            current_blob = Icon_radar_blob_mask;
            col = RadarColours[blip->colour];
            if (theRadar->mask_required == blip->colour || blip->colour >= 6) {
                rad = RadarBlipSizeLarge + progress_pulsate;
            } else {
                rad = RadarBlipSizeLarge;
            }
            break;
        case 3:
            col = RadarColours[blip->colour];
            if (DAT_00652cbc->CharacterDeathTime[blip->colour] == 0.0f) {
                current_blob = blip->critical ? Icon_radar_blob_arrow : Icon_radar_blob_filled;
            } else {
                current_blob = Icon_radar_blob_hollow;
            }
            if (theRadar->mask_required == blip->colour) {
                rad = RadarBlipSize;
            }
            break;
        case 9:
            col = RadarColours[3];
            current_blob = Icon_radar_blob_canister;
            break;
        case 10:
            col = RadarColours[7];
            current_blob = Icon_radar_blob_canister;
            break;
        default:
            col = 0;
            current_blob = NULL;
            rad = 0.0f;
            break;
        }
        if (current_blob == Icon_radar_blob_arrow) {
            rotAngle = (float)(NuAtan2D(target_pos.x, target_pos.z) - lookAngle) * (1.0f / 65536.0f);
            rotAngle = rotAngle * 360.0f;
        }
        if (col != 0 && current_blob != NULL && rad != 0.0f) {
            diameter = rad * 0.0f + (rad + rad);
            uv[0][0] = current_blob->u;
            uv[0][1] = current_blob->v;
            uv[1][0] = current_blob->w + current_blob->u;
            uv[1][1] = uv[0][1] + current_blob->h;
            w = diameter * 0.5f;
            theGuiMaker->DrawBox((rcos * target_pos.x - rsin * target_pos.z) * x_mul + x_orig - w,
                                 y_orig - (rsin * target_pos.x + rcos * target_pos.z) * y_mul - w, diameter,
                                 diameter, uv[0][0], uv[0][1], uv[1][0], uv[1][1], rotAngle, w, w, col,
                                 current_blob->image->mtl);
        }
    }
    uv[0][0] = Icon_radar_blob_enemy->u;
    uv[0][1] = Icon_radar_blob_enemy->v;
    uv[1][0] = Icon_radar_blob_enemy->w + Icon_radar_blob_enemy->u;
    uv[1][1] = uv[0][1] + Icon_radar_blob_enemy->h;
    theGuiMaker->DrawBox(x_orig - 4.0f, y_orig - 4.0f, 8.0f, 8.0f, uv[0][0], uv[0][1], uv[1][0], uv[1][1], 0.0f, 0.0f,
                         0.0f, 0x80808080, Icon_radar_blob_enemy->image->mtl);
    NuAtan2D(target_pos.x, target_pos.z);
    
}

/* How far the window is from the middle of the list (1 at the start of the visible area, fading to 0). */
// FUNCTION: BIONICLE 0x49f2c0
void RadarManager::AddBlip(SHOOTABLE *shoot) {
    int crit;
    RadarBlip *blip;

    if (prog != NULL && prog->Task == shoot->Init) {
        crit = 1;
    } else {
        crit = 0;
        if (show_all == 0) {
            return;
        }
    }
    blip = AddBlipInternal((VuVec *)&shoot->Mtx.m[3][0], crit);
    if (blip != NULL) {
        blip->type = 1;
    }
}

// FUNCTION: BIONICLE 0x49f300
void RadarManager::AddBlip(ABILITYTRIGGER *trig) {
    int crit;
    RadarBlip *blip;

    if (prog != NULL && prog->Task == trig) {
        crit = 1;
    } else {
        crit = 0;
        if (show_all == 0) {
            return;
        }
    }
    blip = AddBlipInternal((VuVec *)&trig->Mtx.m[3][0], crit);
    if (blip != NULL) {
        blip->type = 3;
        if (trig->Type == 0) {
            blip->colour = 4;
        } else {
            blip->colour = trig->Type - 1;
        }
    }
}

/* RadarManager::AddBlip: the puzzle segment's canister and trigger, and a creature (PS2:
 * Bionicle.ps2/radar; the PC's are far from the other radar code). */
// FUNCTION: BIONICLE 0x49f360
void RadarManager::AddBlip(PUZZLESEGMENT *seg) {
    int crit;
    int x;
    int y;
    RadarBlip *blip;

    if (seg->CanisterHiddenId != -1) {
        if (TheProfile.GoodieLocks[1][16] == 0 && Game.GenFlags[0xa1] == 0) {
            return;
        }
        y = seg->CanisterHiddenId / 10;
        x = seg->CanisterHiddenId - y * 10;
        if (TheProfile.GetRequirement(0, y, x, 0) == 0 && seg->Parent->Pos.Magnitude() > 0.0f) {
            blip = AddBlipInternal(&seg->Parent->Pos, 0);
            if (blip != NULL) {
                blip->type = (seg->CanisterHiddenId <= 100) + 9;
            }
        }
    }
    if (prog != NULL && prog->Task == seg->Parent) {
        crit = 1;
    } else {
        crit = 0;
        if (show_all == 0) {
            return;
        }
    }
    blip = AddBlipInternal((VuVec *)((char *)&seg->TriggerMtx + 0x30), crit);
    if (blip != NULL) {
        blip->type = 2;
    }
}

// FUNCTION: BIONICLE 0x49f450
void RadarManager::AddBlip(Creature *cr) {
    RadarBlip *blip;

    if (cr != NULL && !cr->cdata->AbilityTarget) {
        blip = AddBlipInternal(CREATURE_TERRPOS(cr), 0);
        if (blip != NULL) {
            if (cr->cdata->IsBoss != 0) {
                blip->type = 5;
            } else {
                blip->type = (cr->cdata->IsFriendly != 0) * 2 + 4;
            }
            if (blip->range_sqr < m_HostileRange * m_HostileRange) {
                found_hostile = 1;
            }
        }
    }
}

/* The mask and Lego blip adders (PS2 RadarManager::AddBlip overloads). */
// FUNCTION: BIONICLE 0x49f4d0
void RadarManager::AddBlip(LEGOSTATIC *mask) {
    int crit;
    RadarBlip *blip;

    crit = 0;
    if (mask->Type == 0x12 || mask->Type == 0x13) {
        if (TheProfile.GoodieLocks[1][16] == 0 && Game.GenFlags[0xa1] == 0) {
            return;
        }
        if (mask->BeenCollected != 0) {
            return;
        }
    } else {
        /* A character mask (types 100 on): its character's death time, as the original indexes it. */
        if (DAT_00652cbc->CharacterDeathTime[mask->Type - 100] == 0.0f && show_all == 0) {
            return;
        }
        if (prog != NULL && prog->Type == 1 && ((ABILITYTRIGGER *)prog->Task)->Type == mask->Type) {
            crit = 1;
        }
    }
    blip = AddBlipInternal(&mask->Pos, crit);
    if (blip != NULL) {
        if (mask->Type == 0x6a) {
            blip->type = 0xb;
            blip->colour = 8;
            return;
        }
        if (mask->Type == 0x12) {
            blip->type = 9;
            return;
        }
        if (mask->Type == 0x13) {
            blip->type = 10;
            return;
        }
        blip->colour = mask->Type - 100;
        blip->type = 0;
    }
}

// FUNCTION: BIONICLE 0x49f5a0
void RadarManager::AddBlip(DynLegoBlock *mask) {
    RadarBlip *blip;
    int Zone;

    if (mask->Type - 100 < 6 && DAT_00652cbc->CharacterDeathTime[mask->Type - 100] == 0.0f && show_all == 0) {
        return;
    }
    blip = AddBlipInternal((VuVec *)&mask->Mtx.m[3][0], 0);
    int index;
    int colour;
    if (blip != NULL) {
        colour = 0;
        index = Game.LevelsAvailable->CurrentLevelSlot;
        if (index > -1) {
            Zone = Game.LevelsAvailable->LevelType[index];
            if (Game.LevelsAvailable->LevelTypeSlot[index] == 0) {
                blip->type = 0xc;
                switch (Zone) {
                case 3:
                    colour = 0;
                    break;
                case 4:
                    colour = 1;
                    break;
                case 5:
                    colour = 4;
                    break;
                case 6:
                    colour = 3;
                    break;
                case 7:
                    colour = 2;
                    break;
                case 8:
                    colour = 5;
                    break;
                default:
                    colour = 0;
                    break;
                }
            } else if (Game.LevelsAvailable->LevelTypeSlot[index] == 1) {
                blip->type = 0xb;
                blip->colour = 8;
            } else if (Game.LevelsAvailable->LevelTypeSlot[index] == 2) {
                blip->type = 0xc;
                switch (Zone) {
                case 3:
                    colour = 7;
                    break;
                case 4:
                    colour = 3;
                    break;
                case 5:
                    colour = 1;
                    break;
                case 6:
                    colour = 2;
                    break;
                case 7:
                    colour = 0;
                    break;
                case 8:
                    colour = 3;
                    break;
                default:
                    colour = 0;
                    break;
                }
            } else if (3 == Game.LevelsAvailable->LevelTypeSlot[index]) {
                blip->type = 0xc;
                switch (Zone) {
                case 3:
                    colour = 0;
                    break;
                case 4:
                    colour = 1;
                    break;
                case 5:
                    colour = 4;
                    break;
                case 6:
                    colour = 3;
                    break;
                case 7:
                    colour = 2;
                    break;
                case 8:
                    colour = 5;
                    break;
                default:
                    colour = 0;
                    break;
                }
            }
        }
        blip->colour = colour;
        blip->type = 0;
    }
    
}

// FUNCTION: BIONICLE 0x462610
void GUI_GetAlphaFromMid(GUIWindow *caller, void *destination, int param) {
    GUIWindow *start;
    GUIDisplay *display;
    float a;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d12e4
        start = theGuiMaker->FindWindowIncChildren("ListStart");
        display = theGuiMaker->currentDisplay.Top();
        if (display != NULL) {
            a = (float)fabs((display->y + caller->h) - (start->y + caller->h)) * 0.0083333338f;
            *(float *)destination = 1.0f - NuFabs(a);
            if (*(float *)destination < 0.0f) {
                *(float *)destination = 0.0f;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4626a0
void GUI_GetAlphaFromMid2(GUIWindow *caller, void *destination, int param) {
    GUIWindow *start;
    GUIDisplay *display;
    float a;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d12f0
        start = theGuiMaker->FindWindowIncChildren("OptionsList");
        display = theGuiMaker->currentDisplay.Top();
        if (display != NULL) {
            a = (float)fabs((display->y + caller->h) - (start->y + caller->h)) * 0.0083333338f;
            *(float *)destination = 1.0f - NuFabs(a);
            if (*(float *)destination < 0.0f) {
                *(float *)destination = 0.0f;
            }
        }
    }
}

/* A memory card slot's pulse timer (the empty slot's text pulses). */
extern float MemFlash;

/* The save slot screens' texts, by slot (the slot is found from the window): 0 the slot number,
 * 1 the profile's name, 2 its second line, 3 the completion percentage, 4 "MEM_SLOT" and the number,
 * 5 "complete", 6 "last saved", 7 the empty slot's text (pulsing). */
// FUNCTION: BIONICLE 0x461a10
void GUI_MemCardText(GUIWindow *caller, void *destination, int param) {
    char text[128];
    NUWCHAR wtext[128];
    NUWCHAR **ptxt;
    int slot;
    MemCardInfoStuff *mc;
    int angle;
    float scale;

    ptxt = (NUWCHAR **)destination;
    *ptxt = TempText(theGuiMaker);
    slot = TheProfile.FindMemCardSlot(caller);
    if (slot < 0) {
        return;
    }
    mc = &TheProfile.MemCardInfo[slot];
    switch (param) {
    case 0:
        sprintf(text, "%i", mc->Slot + 1);
        NuAsciiToUnicode(*ptxt, text);
        break;
    case 1:
        if (mc->active != 0) {
            NuAsciiToUnicode(*ptxt, mc->Date);
        }
        break;
    case 2:
        if (mc->active != 0) {
            NuAsciiToUnicode(*ptxt, mc->Time);
        }
        break;
    case 3:
        if (mc->active != 0) {
            // STRING: BIONICLE 0x5d1258
            sprintf(text, "%i%%", mc->Percent / 10);
            NuAsciiToUnicode(*ptxt, text);
        } else {
            NuStrCpy(text, " ");
            NuAsciiToUnicode(*ptxt, text);
        }
        break;
    case 7:
        if (mc->active == 0) {
            *ptxt = NuStringTableGetByName("MEM_EMPTY");
            if (mc->Selected != 0) {
                angle = (int)(MemFlash * 65536.0f);
                scale = NuTrigTable[(angle >> 1) & 0x7fff] * 0.18f + 1.0f;
                caller->style[2]->fontScale[0] = (float)(int)(17.5f * scale);
                caller->style[2]->fontScale[1] = (float)(int)(scale * 15.0f);
            }
        } else {
            sprintf(text, " ");
            NuAsciiToUnicode(*ptxt, text);
        }
        break;
    case 4:
        // STRING: BIONICLE 0x5d1248
        NuStrCpyW(*ptxt, NuStringTableGetByName("MEM_SLOT"));
        sprintf(text, " %i", mc->Slot + 1);
        NuAsciiToUnicode(wtext, text);
        NuStrCatW(*ptxt, wtext);
        break;
    case 5:
        if (mc->active != 0) {
            // STRING: BIONICLE 0x5d1234
            *ptxt = NuStringTableGetByName("MEM_COMPLETE");
        }
        break;
    case 6:
        if (mc->active != 0 && NuStrLen(mc->Time) != 0) {
            // STRING: BIONICLE 0x5d1224
            *ptxt = NuStringTableGetByName("MEM_LAST_SAVED");
        }
        break;
    }
}

/* The HUD styles of the Toa (indexed by the current Toa, all but the last found by name when the HUD is set
 * up) and the style that blends from the current Toa's colour to the next. */
extern GUIStyle *Style_TINTWHITE1;
extern GUIStyle *Style_TINTRED1;
extern GUIStyle *Style_TINTBLUE1;
extern GUIStyle *Style_TINTGREEN1;
extern GUIStyle *Style_TINTBROWN1;
extern GUIStyle *Style_TINTBLACK1;

// GLOBAL: BIONICLE 0x650858
GUIStyle ToaStyleTemp;

// GLOBAL: BIONICLE 0x64ef20
float ToaColourR;

// GLOBAL: BIONICLE 0x64ef24
float ToaColourG;

// GLOBAL: BIONICLE 0x64ef28
float ToaColourB;

extern float CALCPOW_0_75f;

// FUNCTION: BIONICLE 0x4627d0
void GUI_GetToaStyle(GUIWindow *caller, void *destination, int param) {
    float r;
    float g;
    float b;

    if (DAT_00652cbc != NULL) {
        ToaStyleTemp = *Style_TINTWHITE1;
        switch (DAT_00652cbc->CurrentCharacterSlot) {
        case 0:
            r = (float)(Style_TINTRED1->bkgColour & 0xff);
            g = (float)((Style_TINTRED1->bkgColour >> 8) & 0xff);
            b = (float)((Style_TINTRED1->bkgColour >> 16) & 0xff);
            break;
        case 1:
            r = (float)(Style_TINTBLUE1->bkgColour & 0xff);
            g = (float)((Style_TINTBLUE1->bkgColour >> 8) & 0xff);
            b = (float)((Style_TINTBLUE1->bkgColour >> 16) & 0xff);
            break;
        case 2:
            r = (float)(Style_TINTGREEN1->bkgColour & 0xff);
            g = (float)((Style_TINTGREEN1->bkgColour >> 8) & 0xff);
            b = (float)((Style_TINTGREEN1->bkgColour >> 16) & 0xff);
            break;
        case 3:
            r = (float)(Style_TINTWHITE1->bkgColour & 0xff);
            g = (float)((Style_TINTWHITE1->bkgColour >> 8) & 0xff);
            b = (float)((Style_TINTWHITE1->bkgColour >> 16) & 0xff);
            break;
        case 4:
            r = (float)(Style_TINTBROWN1->bkgColour & 0xff);
            g = (float)((Style_TINTBROWN1->bkgColour >> 8) & 0xff);
            b = (float)((Style_TINTBROWN1->bkgColour >> 16) & 0xff);
            break;
        case 5:
            r = (float)(Style_TINTBLACK1->bkgColour & 0xff);
            g = (float)((Style_TINTBLACK1->bkgColour >> 8) & 0xff);
            b = (float)((Style_TINTBLACK1->bkgColour >> 16) & 0xff);
            break;
        default:
            r = (float)(Style_TINTWHITE1->bkgColour & 0xff);
            g = (float)((Style_TINTWHITE1->bkgColour >> 8) & 0xff);
            b = (float)((Style_TINTWHITE1->bkgColour >> 16) & 0xff);
            break;
        }
        NewSeekHalfLife(&ToaColourR, r, CALCPOW_0_75f);
        NewSeekHalfLife(&ToaColourG, g, CALCPOW_0_75f);
        NewSeekHalfLife(&ToaColourB, b, CALCPOW_0_75f);
        ToaStyleTemp.bkgColour = ((((int)ToaColourB & 0xff | 0x7f00) << 8 | ((int)ToaColourG & 0xff)) << 8) | ((int)ToaColourR & 0xff);
        *(GUIStyle **)destination = &ToaStyleTemp;
    }
}

/* The level select's last chosen level and zone (kept while nothing is chosen). */
// GLOBAL: BIONICLE 0x650928
static int UseCurZone;

// GLOBAL: BIONICLE 0x65092c
static int UseCurLevel;

/* The level select's information texts, by param: 1 the level's status (standard to gold), 2 the character
 * pieces, 3 the gold canisters of the level, 4 the zone's levels completed, 5 the zone's character pieces,
 * 6 the zone's canisters, 7 the bonus level's score name, 8 its kills. */
// FUNCTION: BIONICLE 0x460ee0
void GUI_GetLevelInfo(GUIWindow *caller, void *destination, int param) {
    char buffer[128];
    char StringIdent[32];
    int indx;
    int zone;
    int i;
    int j;
    int got;
    int total;
    int id;
    int X;
    int Y;
    LOCKITEM *lockItem;
    int numItems;

    if (TheFrontEnd == NULL) {
        return;
    }
    *(NUWCHAR **)destination = TempText(theGuiMaker);
    if (TheFrontEnd->MapRoom.ChosenLevelIndx != -1) {
        UseCurLevel = TheFrontEnd->MapRoom.ChosenLevelIndx;
    }
    indx = UseCurLevel;
    if (TheFrontEnd->MapRoom.ChosenZone != -1) {
        UseCurZone = TheFrontEnd->MapRoom.ChosenZone;
    }
    zone = UseCurZone;
    switch (param) {
    case 1:
        switch (TheProfile.LevelsCompleted[Game.LevelsAvailable->CompletionId[indx]]) {
        case 1:
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Standard");
            break;
        case 2:
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Bronze");
            break;
        case 3:
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Silver");
            break;
        case 4:
            *(NUWCHAR **)destination = NuStringTableGetByName("Status_Gold");
            break;
        default:
            // STRING: BIONICLE 0x5d11ac
            *(NUWCHAR **)destination = NuStringTableGetByName("Not_Completed");
            break;
        }
        break;
    case 2:
        got = 0;
        id = Game.LevelsAvailable->UnlockBonusId[indx];
        Y = id / 6;
        X = id - Y * 6;
        if (X >= 0 && Y >= 0) {
            lockItem = TheProfile.GetLockItem(1, Y, X);
            numItems = lockItem->NumRequirementsNeeded;
            for (i = 0; i < numItems; i++) {
                if (lockItem->Requirements[i] != 0) {
                    got++;
                }
            }
            sprintf(buffer, "%i/%i", got, numItems);
            NuAsciiToUnicode(*(NUWCHAR **)destination, buffer);
        }
        break;
    case 3:
        got = 0;
        total = 0;
        for (i = 0; i < 4; i++) {
            id = Game.LevelsAvailable->GoldCanisterMask[UseCurLevel][i];
            if (id != -1) {
                total++;
                lockItem = TheProfile.GetLockItem(0, id / 10, id - id / 10 * 10);
                if (lockItem->Locked == 0) {
                    got++;
                }
            }
        }
        sprintf(buffer, "%i/%i", got, total);
        NuAsciiToUnicode(*(NUWCHAR **)destination, buffer);
        break;
    case 4:
        i = Game.LevelsAvailable->LevelSet[zone + 2].Indx;
        got = 0;
        if (TheProfile.LevelsCompleted[Game.LevelsAvailable->CompletionId[i]] != 0) {
            got = 1;
        }
        if (TheProfile.LevelsCompleted[Game.LevelsAvailable->CompletionId[i + 1]] != 0) {
            got++;
        }
        if (TheProfile.LevelsCompleted[Game.LevelsAvailable->CompletionId[i + 2]] != 0) {
            got++;
        }
        if (TheProfile.LevelsCompleted[Game.LevelsAvailable->CompletionId[i + 3]] != 0) {
            got++;
        }
        sprintf(buffer, "%i/%i", got, 4);
        NuAsciiToUnicode(*(NUWCHAR **)destination, buffer);
        break;
    case 5:
        got = 0;
        total = 0;
        i = Game.LevelsAvailable->LevelSet[zone + 2].Indx;
        for (j = 0; j < 4; j++) {
            id = Game.LevelsAvailable->UnlockBonusId[i + j];
            Y = id / 6;
            X = id - Y * 6;
            if (Y >= 0 && X >= 0) {
                lockItem = TheProfile.GetLockItem(1, Y, X);
                numItems = lockItem->NumRequirementsNeeded;
                for (id = 0; id < numItems; id++) {
                    if (lockItem->Requirements[id] != 0) {
                        got++;
                    }
                }
                total += numItems;
            }
        }
        sprintf(buffer, "%i/%i", got, total);
        NuAsciiToUnicode(*(NUWCHAR **)destination, buffer);
        break;
    case 6:
        got = 0;
        total = 0;
        i = Game.LevelsAvailable->LevelSet[zone + 2].Indx;
        for (numItems = 0; numItems < 4; numItems++) {
            /* A char counter (the PS2 has int): the original keeps one running offset for both loops
             * and two down-counters (0x461242-0x4612a4), which MSVC gives when x cannot index directly. */
            char x;

            for (x = 0; x < 4; x++) {
                id = Game.LevelsAvailable->GoldCanisterMask[i + numItems][x];
                if (id != -1) {
                    lockItem = TheProfile.GetLockItem(0, id / 10, id - id / 10 * 10);
                    if (lockItem->Locked == 0) {
                        got++;
                    }
                    total++;
                }
            }
        }
        sprintf(buffer, "%i/%i", got, total);
        NuAsciiToUnicode(*(NUWCHAR **)destination, buffer);
        break;
    case 7:
        // STRING: BIONICLE 0x5d119c
        sprintf(StringIdent, "BONUS_SCORE_%i", Game.LevelsAvailable->BonusStage[indx]);
        *(NUWCHAR **)destination = NuStringTableGetByName(StringIdent);
        break;
    case 8:
        sprintf(buffer, "%i", TheProfile.CreatureKills[2 + Game.LevelsAvailable->BonusStage[indx]]);
        NuAsciiToUnicode(*(NUWCHAR **)destination, buffer);
        break;
    }
}

/* Set once the start button has bound a controller (PS2: the start button picks the pad). */
// GLOBAL: BIONICLE 0x65067c
static int StartButtonBound;

// FUNCTION: BIONICLE 0x4558c0
void GUI_StartButtonOnly(GUIWindow *caller, GUINamed *param) {
    PC_INPUT_CONFIG config;
    int buttons;
    int axes;
    int povs;
    int kind;
    int value;
    int port;
    PC_INPUT_RUNTIME *runtime;

    if (theGuiMaker != NULL) {
        theGuiMaker->SetAcceptOverride(0x80000000);
        runtime = PcInput_GetRuntime();
        port = PcInput_ScanForAnyInput(0, 1, &kind, &value);
        if (port >= 0) {
            runtime->GetDeviceCounts(port, &buttons, &axes, &povs);
            if (buttons >= 1 && (povs >= 1 || buttons >= 3)) {
                if (runtime->HasConfig(port, 3) != 0 && StartButtonBound == 0) {
                    NuPadSetStatus(0, 0);
                    NuPadMapPortToPS2Port(0, port);
                    NuPadSetStatus(0, 1);
                    runtime->BindPreferredConfig(3, port);
                    theGuiMaker->ActivateWindow("MainMenu", 0);
                    theGuiMaker->ActivateWindow("MainMenu2", 1);
                    theGuiMaker->SetAcceptOverride(0);
                    return;
                }
                PcInput_ClearBindings(port, 0);
                if (axes >= 2) {
                    PcInput_RebindAction(1, 1, port, 2, 1, 1, 0);
                    PcInput_RebindAction(1, 2, port, 2, 1, 1, 0);
                    PcInput_RebindAction(0, 1, port, 2, 0, 1, 0);
                    PcInput_RebindAction(0, 2, port, 2, 0, 1, 0);
                }
                runtime->ExportConfig(port, &config);
                runtime->PromoteConfig(&config);
                runtime->BindPreferredConfig(2, port);
                NuPadSetStatus(0, 0);
                NuPadMapPortToPS2Port(0, port);
                NuPadSetStatus(0, 1);
                StartButtonBound = 1;
                PcInput_CopyBindings(port, 1);
                theGuiMaker->ActivateWindow("MainMenu", 0);
                theGuiMaker->ActivateWindow("ControlConfig", 1);
            } else {
                // STRING: BIONICLE 0x5d0a60
                theGuiMaker->ActivateWindow("NotEnoughButtons", 1);
            }
        }
    }
}

/* The health the heart icons saw last frame (PS2 PrevHealth), per heart. */
// GLOBAL: BIONICLE 0x603cec
static float PrevHealth[6] = {100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f};

/* PulseHeart, inlined by the original here. */
static __forceinline void PulseHeartInline(int Indx, float Val) {
    if (Indx >= 0) {
        PulseTimers[Indx] = Val;
    }
}

/* One heart of the health display: `param` is its number (1-6), 20 health points each. The heart
 * is drawn full, half or not at all by the player's health, silver over the normal icon where the
 * toa's strength upgrade has covered it, and pulses (PulseHeart) when health crosses a step. */
// FUNCTION: BIONICLE 0x456e50
void GUI_DrawHealthIcon(GUIWindow *caller, GUINamed *param) {
    float playerHealth;
    float heartTop;
    float barHeight;
    float barsize;
    float scale;
    float timeSin;
    float playerStrength;
    int halfHeartSilv;
    GUIIcon *icon;

    if (theGuiMaker != NULL && caller != NULL && DAT_00652cbc != NULL && caller->icon != NULL &&
        caller->icon->image != NULL && caller->icon->image->mtl != NULL) {
        halfHeartSilv = 0;
        playerStrength = 1.0f - (TheProfile.GetToaStrengthLevel(DAT_00652cbc->CurrentCharacterSlot) - 0.5f) * 2.0f;
        if (DAT_00652cbc->GoldMode != 0 && Icon_heart_gold != NULL) {
            icon = Icon_heart_gold;
        } else if (playerStrength >= (float)(int)(bh_intptr_t)param * 0.2f - 0.01f) {
            icon = Icon_heart_silver;
        } else {
            icon = caller->icon;
            if (playerStrength >= (float)(int)(bh_intptr_t)param * 0.2f - 0.101f) {
                halfHeartSilv = 1;
            }
        }
        playerHealth = DAT_00652cbc->GetHealthNormalised(-1) * 100.0f;
        heartTop = (float)(int)(bh_intptr_t)param * 20.0f;
        if (PrevHealth[(int)(bh_intptr_t)param - 1] > heartTop && playerHealth <= heartTop) {
            PulseHeartInline((int)(bh_intptr_t)param - 1, 1.0f);
        } else if (heartTop - 10.0f <= PrevHealth[(int)(bh_intptr_t)param - 1] && playerHealth < heartTop - 10.0f) {
            PulseHeartInline((int)(bh_intptr_t)param - 1, 0.5f);
        } else if (PrevHealth[(int)(bh_intptr_t)param - 1] < heartTop - 10.0f && heartTop - 10.0f <= playerHealth) {
            PulseHeartInline((int)(bh_intptr_t)param - 1, 1.0f);
        } else if (heartTop - 20.0f > PrevHealth[(int)(bh_intptr_t)param - 1] && playerHealth >= heartTop - 20.0f) {
            PulseHeartInline((int)(bh_intptr_t)param - 1, 0.5f);
        }
        PrevHealth[(int)(bh_intptr_t)param - 1] = playerHealth;
        do {
            if (playerHealth > heartTop - 10.0f) {
                scale = 1.0f;
            } else if (heartTop - 20.0f < playerHealth) {
                scale = 0.5f;
            } else {
                scale = 0.0f;
            }
            if (scale != 0.0f && halfHeartSilv == 2) {
                scale = 0.5f;
            }
            barHeight = caller->h;
            barsize = scale * caller->w;
            timeSin = NU_SIN_LUT((int)(PulseTimers[(int)(bh_intptr_t)param - 1] * 32768.0f));
            theGuiMaker->DrawBox(barsize * timeSin * -0.5f, barHeight * timeSin * -0.5f, (timeSin + 1.0f) * barsize,
                                 (timeSin + 1.0f) * barHeight, 0.0f, 0.0f, scale * icon->w, icon->h, 0.0f, 0.0f, 0.0f,
                                 caller->icon->col, icon->image->mtl);
            if (halfHeartSilv == 1) {
                icon = Icon_heart_silver;
                halfHeartSilv = 2;
            } else if (halfHeartSilv == 2) {
                halfHeartSilv = 0;
            }
        } while (halfHeartSilv != 0);
        ProcessHeartPulse((int)(bh_intptr_t)param - 1);
    }
}

/* Debug overrides of the boss's health (negative: use the real one) and of whether it is
 * invulnerable. */
// GLOBAL: BIONICLE 0x603d2c
static float BossHealthOverride = -1.0f;

// GLOBAL: BIONICLE 0x603d30
static int BossInvulnerableOverride = -1;

extern float CALCPOW_0_2f;

/* One column of the boss's health display: two hearts (a normal one and a silver one over it, shown
 * while the boss can't be hurt) per tenth of its health, pulsing when their size changes. `param`
 * is the column's number (1-10). */
// FUNCTION: BIONICLE 0x457290
void GUI_DrawBossHealthIcon(GUIWindow *caller, GUINamed *param) {
    int Invulnerable;
    float BossHealth;
    float timeSin = 0.0f; /* dead: the original has no store for it; with it MSVC folds timeSin into
                             * fmul [esp+0x4c] (0x45751c, 0x45752a) as the original does */
    float barsize;
    float barHeight;
    int i;
    GUIIcon *icons[2];
    GUIIcon *icon;
    BOSSHEART *Heart;

    if (theCreatureManager->BossCreature != NULL && theGuiMaker != NULL && caller != NULL && (icon = caller->icon) != NULL &&
        icon->image != NULL && icon->image->mtl != NULL) {
        if (BossHealthOverride >= 0.0f) {
            BossHealth = BossHealthOverride;
        } else {
            BossHealth = (float)theCreatureManager->BossCreature->Health / theCreatureManager->BossCreature->MaxHealth;
        }
        if (BossInvulnerableOverride >= 0) {
            Invulnerable = BossInvulnerableOverride;
        } else if (theCreatureManager->BossCreature->HitTargets == NULL) {
            Invulnerable = theCreatureManager->BossCreature->IsInvulnerable();
        } else {
            Invulnerable = 1;
            for (i = 0; i < theCreatureManager->BossCreature->cdata->NumSubTargets; i++) {
                if (Invulnerable == 0) {
                    break;
                }
                if (theCreatureManager->BossCreature->HitTargets[i].Enabled != 0 &&
                    theCreatureManager->BossCreature->HitTargets[i].Active != 0) {
                    Invulnerable = 0;
                }
            }
        }
        icons[0] = icon;
        icons[1] = Icon_heart_silver;
        for (i = 0; i < 2; i++) {
            Heart = &BossHearts[(int)(bh_intptr_t)param - 1][i];
            Heart->PrevScale = Heart->TargetScale;
            if (BossHealth > Heart->HealthMax) {
                Heart->TargetScale = 1.0f;
            } else if (BossHealth > Heart->HealthMin) {
                Heart->TargetScale = 0.5f;
            } else {
                Heart->TargetScale = 0.0f;
            }
            if (i == 1 && Invulnerable == 0) {
                Heart->TargetScale = 0.0f;
            }
            if (Heart->PrevScale != Heart->TargetScale) {
                Heart->PulseTime = 1.0f;
            } else if (Heart->PulseTime > 0.0f) {
                Heart->PulseTime -= FRAMETIME * 2.0f;
            }
            if (Heart->PulseTime < 0.0f) {
                Heart->PulseTime = 0.0f;
            }
            NewSeekHalfLife(&Heart->CurrentScale, Heart->TargetScale, CALCPOW_0_2f);
            if ((i == 1 || BossHearts[(int)(bh_intptr_t)param - 1][1].CurrentScale < 0.999f) && Heart->CurrentScale > 0.001f) {
                barsize = caller->w * Heart->CurrentScale;
                barHeight = caller->h;
                timeSin = NU_SIN_LUT((int)(Heart->PulseTime * 32768.0f));
                theGuiMaker->DrawBox(barsize * timeSin * -0.5f, barHeight * timeSin * -0.5f, (timeSin + 1.0f) * barsize,
                                     (timeSin + 1.0f) * barHeight, 0.0f, 0.0f, icons[i]->w * Heart->CurrentScale,
                                     icons[i]->h, 0.0f, 0.0f, 0.0f, caller->icon->col, icons[i]->image->mtl);
            }
        }
    }
}

/* The mask bar (the toa's masks along the top of the screen): its spacing, how far its slide
 * has got (maskAnimTimer, while MaskAnimState is 1), where the masks are, and how many. */
// GLOBAL: BIONICLE 0x603d34
float MASK_OFFSET = 35.0f;

// GLOBAL: BIONICLE 0x603d38
static int MaskAnimState = -1;

// GLOBAL: BIONICLE 0x603d3c
static float PLUSOFFX = -5.0f;

// GLOBAL: BIONICLE 0x603d40
static float PLUSOFFY = -5.0f;

// GLOBAL: BIONICLE 0x603d44
static float PLUSWIDTH = 20.0f;

// GLOBAL: BIONICLE 0x603d48
static float PLUSHEIGHT = 20.0f;

// GLOBAL: BIONICLE 0x6506b0
static float pulseTimer;

// GLOBAL: BIONICLE 0x6506b4
static float maskAnimTimer;

// GLOBAL: BIONICLE 0x6506b8
static float AnimX;

// GLOBAL: BIONICLE 0x6506bc
static float AnimY;

// GLOBAL: BIONICLE 0x6506c0
static int lastNumMasks;

// GLOBAL: BIONICLE 0x6506c4
static int numMasks;

/* (the mask bar's own lastSelected: the mask that last swelled) */
// GLOBAL: BIONICLE 0x6506c8
static int lastSelectedMask;

// GLOBAL: BIONICLE 0x6506cc
static float animMaskBarSize;

extern float CALCPOW_0_1f;

/* The toa's mask icons along the top of the screen: each one slides to its place (DestOffset, less the
 * bar's scroll), fades at both ends, swells while selected or suggested, and gets a little "+" cross
 * where it has an ability upgrade (drawn after all the masks). */
// FUNCTION: BIONICLE 0x457550
void GUI_DrawMaskIcons(GUIWindow *caller, GUINamed *param) {
    int Ability;
    GUIIcon *currentMask;
    float width;
    float height;
    float alpha;
    float PlusX[7];
    float PlusY[7];
    float PlusW[7];
    float PlusH[7];
    int PlusCol[7];
    int NumPlus;
    int IdealToa;
    int i;
    float offset;
    float offsetY;
    float xOff;
    float yOff;
    NUCOLOUR32 col;
    float sin;

    if (theGuiMaker != NULL && caller != NULL && DAT_00652cbc != NULL) {
        NumPlus = 0;
        IdealToa = TheHelp != NULL ? TheHelp->IdealToa : -1;
        numMasks = 0;
        pulseTimer += FRAMETIME * 1.5f;
        if (pulseTimer > 1.0f) {
            pulseTimer = NuFmod(pulseTimer, 1.0f);
        }
        for (i = 0; i < 7; i++) {
            if (DAT_00652cbc->ClrAnmMasks[i].active != 0) {
                numMasks++;
            }
            if (IdealToa == i) {
                NewSeekHalfLife(&DAT_00652cbc->ClrAnmMasks[i].animSize, 1.25f, CALCPOW_0_1f);
            } else {
                NewSeekHalfLife(&DAT_00652cbc->ClrAnmMasks[i].animSize, 1.0f, CALCPOW_0_1f);
            }
        }
        lastNumMasks = numMasks;
        for (i = 0; i < 7; i++) {
            if (DAT_00652cbc->ClrAnmMasks[i].active != 0) {
                Ability = 0;
                if (i <= 5) {
                    currentMask = MaskIcon[i];
                    Ability = TheProfile.GetToaAbilityLevel(i);
                } else {
                    currentMask = MaskIcon[TheDownloadManager->Toy.PirakaCharacterIndx + 2];
                }
                alpha = 1.0f;
                offset = DAT_00652cbc->ClrAnmMasks[i].DestOffset - DAT_00652cbc->mScrollOffset;
                offsetY = MASK_OFFSET * 0.25f;
                if (offset > ((float)numMasks - 0.5f) || offset <= -0.5f) {
                    alpha = (offset - ((float)numMasks - 0.5f)) * 2.0f;
                } else if (offset > (float)numMasks - 0.95f) {
                    alpha = 1.0f - (offset - ((float)numMasks - 1.0f)) * 2.0f;
                }
                if (offset < 0.0f && offset >= -1.0f) {
                    alpha = (-offset - 0.5f) * 2.0f;
                    if (offset >= -0.5f) {
                        alpha = offset * 2.0f + 1.0f;
                    }
                }
                if (offset > (float)numMasks || offset < -1.0f) {
                    alpha = 1.0f;
                }
                if (DAT_00652cbc->ClrAnmMasks[i].timer == 1.0f) {
                    alpha = 0.0f;
                }
                if (offset > ((float)numMasks - 0.5f)) {
                    offsetY += (float)numMasks * MASK_OFFSET;
                } else if (offset <= -0.5f) {
                    offsetY -= (float)numMasks * MASK_OFFSET;
                }
                if (DAT_00652cbc->CurrentCharacterSlot == i) {
                    if (lastSelectedMask != i) {
                        pulseTimer = 0.0f;
                    }
                    sin = NU_SIN_LUT((int)(pulseTimer * 65536.0f));
                    DAT_00652cbc->ClrAnmMasks[i].animSize = sin * 0.25f + 1.5f;
                    lastSelectedMask = i;
                    if (offset <= -0.5f) {
                        DAT_00652cbc->ClrAnmMasks[i].animSize = 1.0f;
                        pulseTimer = 0.0f;
                    }
                }
                width = (DAT_00652cbc->ClrAnmMasks[i].animSize * 32.0f) * alpha;
                height = (DAT_00652cbc->ClrAnmMasks[i].animSize * 32.0f) * alpha;
                if (DAT_00652cbc->ClrAnmMasks[i].active == -1) {
                    width = width * (1.0f - DAT_00652cbc->ClrAnmMasks[i].timer);
                    height = (1.0f - DAT_00652cbc->ClrAnmMasks[i].timer) * height;
                }
                if (DAT_00652cbc->ClrAnmMasks[i].active == 2) {
                    width = width * DAT_00652cbc->ClrAnmMasks[i].timer;
                    height = height * DAT_00652cbc->ClrAnmMasks[i].timer;
                }
                xOff = ((float)(numMasks - 1) * MASK_OFFSET + offsetY - MASK_OFFSET * DAT_00652cbc->ClrAnmMasks[i].DestOffset +
                        MASK_OFFSET * DAT_00652cbc->mScrollOffset) +
                       (32.0f - width) * 0.5f;
                yOff = (32.0f - height) * 0.5f;
                col = ((int)(alpha * 128.0f) << 24) | 0x808080;
                if (currentMask != NULL) {
                    theGuiMaker->DrawBox(AnimX + xOff, AnimY + yOff, width, height, 0.0f, 0.0f, 1.0f,
                                         1.0f, 0.0f, 0.0f, 0.0f, col, currentMask->image->mtl);
                }
                if (Ability != 0) {
                    PlusCol[NumPlus] = col;
                    PlusX[NumPlus] = PLUSOFFX * DAT_00652cbc->ClrAnmMasks[i].animSize * alpha + AnimX + xOff;
                    PlusY[NumPlus] = PLUSOFFY * DAT_00652cbc->ClrAnmMasks[i].animSize * alpha + AnimY + yOff;
                    PlusW[NumPlus] = PLUSWIDTH * DAT_00652cbc->ClrAnmMasks[i].animSize * alpha;
                    PlusH[NumPlus] = PLUSHEIGHT * DAT_00652cbc->ClrAnmMasks[i].animSize * alpha;
                    NumPlus++;
                }
            }
        }
        if (Icon_upgrade_cross != NULL) {
            for (i = 0; i < NumPlus; i++) {
                theGuiMaker->DrawBox(PlusX[i], PlusY[i], PlusW[i], PlusH[i], Icon_upgrade_cross->u, Icon_upgrade_cross->v,
                                     Icon_upgrade_cross->u + Icon_upgrade_cross->w,
                                     Icon_upgrade_cross->v + Icon_upgrade_cross->h, 0.0f, 0.0f, 0.0f, PlusCol[i],
                                     Icon_upgrade_cross->image->mtl);
            }
        }
    }
}

/* The frame the mask icons sit in: an end cap on each side (the right one turned round) and the middle
 * stretched to the animated length. */
// FUNCTION: BIONICLE 0x457ad0
void GUI_DrawMaskBar(GUIWindow *caller, GUINamed *param) {
    float animSize;

    if (theGuiMaker != NULL && caller != NULL && DAT_00652cbc != NULL && Icon_frame_middle != NULL &&
        Icon_frame_end != NULL) {
        animSize = 0.0f;
        if (MaskAnimState == 1) {
            animSize = -(MASK_OFFSET * maskAnimTimer);
        }
        NewSeekHalfLife(&animMaskBarSize, (float)numMasks, CALCPOW_0_2f);
        caller->w = animMaskBarSize * MASK_OFFSET;
        theGuiMaker->DrawBox(0.0f, 0.0f, MASK_OFFSET * 0.5f, caller->h, Icon_frame_end->u, Icon_frame_end->v,
                             Icon_frame_end->u + Icon_frame_end->w, Icon_frame_end->v + Icon_frame_end->h, 0.0f, 0.0f,
                             0.0f, Icon_frame_end->col, Icon_frame_end->image->mtl);
        theGuiMaker->DrawBox(MASK_OFFSET * 0.5f, 0.0f, animSize + caller->w - MASK_OFFSET * 0.5f, caller->h,
                             Icon_frame_middle->u, Icon_frame_middle->v, Icon_frame_middle->u + Icon_frame_middle->w,
                             Icon_frame_middle->v + Icon_frame_middle->h, 0.0f, 0.0f, 0.0f, Icon_frame_middle->col,
                             Icon_frame_middle->image->mtl);
        theGuiMaker->DrawBox(animSize + caller->w - 3.0f, 0.0f, MASK_OFFSET * 0.5f, caller->h, Icon_frame_end->u,
                             Icon_frame_end->v, Icon_frame_end->u + Icon_frame_end->w,
                             Icon_frame_end->v + Icon_frame_end->h, 180.0f, MASK_OFFSET * 0.25f, caller->h * 0.5f,
                             Icon_frame_end->col, Icon_frame_end->image->mtl);
    }
}

/* The gold mode bar: whether the player was in gold mode last frame, the lego count when that
 * changed, and the (smoothed) level the bar shows. */
// GLOBAL: BIONICLE 0x6506f4
static float maxLego;

// GLOBAL: BIONICLE 0x6506f8
static bool wasGold;

// GLOBAL: BIONICLE 0x6506fc
static float animGoldLevel;

extern float CALCPOW_0_5f;

/* The lego bar that fills towards the gold price and, in gold mode, empties again. `param` says
 * which half: 1 the first half of the bar, 2 the second, otherwise the whole of it. */
// FUNCTION: BIONICLE 0x458490
void GUI_DrawGoldModeBar(GUIWindow *caller, GUINamed *param) {
    float barScale;
    float barHeight;
    float goldLevel;
    float scaleup;
    float barGoldLevel;

    if (theGuiMaker != NULL && caller != NULL && caller->icon != NULL && caller->icon->image != NULL &&
        caller->icon->image->mtl != NULL && DAT_00652cbc != NULL && DAT_00652cbc->InFrontEnd == 0) {
        scaleup = 0.0f;
        if (wasGold != DAT_00652cbc->GoldMode) {
            maxLego = DAT_00652cbc->CurrentLegoCount;
        }
        if (DAT_00652cbc->GoldMode != 0) {
            if ((float)DAT_00652cbc->LegoAtGoldTime != 0.0f) {
                goldLevel = DAT_00652cbc->CurrentLegoCount / (float)DAT_00652cbc->LegoAtGoldTime;
            } else {
                goldLevel = 0.0f;
            }
        } else {
            goldLevel = DAT_00652cbc->CurrentLegoCount / DAT_00652cbc->GoldModePrice;
        }
        if (goldLevel > 1.0f) {
            goldLevel = 1.0f;
        } else if (goldLevel < 0.0f) {
            goldLevel = 0.0f;
        }
        NewSeekHalfLife(&animGoldLevel, goldLevel, CALCPOW_0_5f);
        barGoldLevel = 0.0f;
        if ((int)(bh_intptr_t)param == 1) {
            if (animGoldLevel < 0.5f) {
                barGoldLevel = 0.0f;
            } else {
                barGoldLevel = (animGoldLevel - 0.5f) * 2.0f;
            }
            barScale = barGoldLevel * caller->w;
            barHeight = caller->h;
        } else if ((int)(bh_intptr_t)param == 2) {
            if (animGoldLevel > 0.5f) {
                barGoldLevel = 1.0f;
            } else {
                barGoldLevel = animGoldLevel * 2.0f;
            }
            barScale = barGoldLevel * caller->w;
            barHeight = caller->h;
        } else {
            barScale = goldLevel * caller->w;
            barHeight = caller->h;
        }
        theGuiMaker->DrawBox(-(caller->w * scaleup), -(caller->h * scaleup), barScale, barHeight, caller->icon->u,
                             caller->icon->v, caller->icon->u + barGoldLevel * caller->icon->w,
                             caller->icon->v + caller->icon->h, 0.0f, 0.0f, 0.0f, 0x80808080,
                             caller->icon->image->mtl);
        wasGold = DAT_00652cbc->GoldMode != 0;
    }
}

/* The distances between which a target's health bar shrinks with distance. */
// GLOBAL: BIONICLE 0x603d58
static float MaxDistance = 50.0f;

// GLOBAL: BIONICLE 0x603d5c
static float MinDistance = 10.0f;

extern float CALCPOW_0_02f;

/* VuVec::Magnitude as the out-of-line function (player.cpp, 0x48e980). */
float VuVecMagOut(VuVec *v);

/* VuVec::operator-, inlined here by the original. */
static __forceinline VuVec VuVecSub(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

/* The floating health bar over a target: a dark surround, the green part up to the health and
 * the red part after it, shrinking with the distance from the player (never below 0.3). */
// FUNCTION: BIONICLE 0x4586c0
void GUI_DrawHealthBar(GUIWindow *caller, GUINamed *param) {
    TargetInfo *Target;
    float HealthValue;
    VuVec Distance;
    float ScaleDistance;
    float height;
    float width;
    float barsize;
    float uv[2][2];
    int i;
    TargetManager *tm;

    if (!(theGuiMaker != NULL && caller != NULL && (tm = TheTargetManager) != NULL && Icon_EnemyHealthBar_green != NULL &&
        Icon_EnemyHealthBar_red != NULL && Icon_EnemyHealthSur != NULL && theCutSceneManager->Func_405800() == 0)) {
        return;
    }
    height = caller->h;
    width = caller->w;
    i = 0;
    float gradOffset;
    if (i < 10) {
        do {
            if (tm->TargetHealthBars[i].window == caller) {
                Target = tm->TargetHealthBars[i].Target;
                HealthValue = tm->TargetHealthBars[i].animHealth;
                NewSeekHalfLife(&tm->TargetHealthBars[i].animHealth, tm->TargetHealthBars[i].newHealth,
                                CALCPOW_0_02f);
                if (Target != NULL && Target->Mtx != NULL) {
                    /* The original loads the target's position as four floats, stores all four to
                     * Distance (0x458799-0x4587c5), then subtracts the player's position from the
                     * values still on the x87 stack (0x4587cb-0x4587e9): a vector temporary copied
                     * in and subtracted from (declare, assign, assign, as CollideTerrSegmentCache's
                     * tan2). The PS2 lists no local for it (its vector code is VU, `V128 result`). */
                    VuVec pos;
                    pos = *(VuVec *)Target->Mtx->m[3];
                    Distance = pos;
                    Distance -= DAT_00652cbc->GetPos();
                    ScaleDistance = VuVecMagOut(&Distance);
                    if (ScaleDistance < MinDistance) {
                        ScaleDistance = 1.0f;
                    } else if (ScaleDistance >= MinDistance && ScaleDistance <= MaxDistance) {
                        ScaleDistance = ((MaxDistance - MinDistance) - (ScaleDistance - MinDistance)) / (MaxDistance - MinDistance);
                    }
                    if (ScaleDistance < 0.3f) {
                        ScaleDistance = 0.3f;
                    } else if (ScaleDistance > 1.0f) {
                        ScaleDistance = 1.0f;
                    }
                    height = height * ScaleDistance;
                    width = width * ScaleDistance;
                    if (HealthValue < 0.0f) {
                        HealthValue = 0.0f;
                    } else if (HealthValue > 1.0f) {
                        HealthValue = 1.0f;
                    }
                    barsize = HealthValue * caller->w;
                    barsize *= ScaleDistance;
                    uv[0][0] = Icon_EnemyHealthSur->u;
                    uv[0][1] = Icon_EnemyHealthSur->v;
                    uv[1][0] = uv[0][0] + Icon_EnemyHealthSur->w;
                    uv[1][1] = uv[0][1] + Icon_EnemyHealthSur->h;
                    theGuiMaker->DrawBox(-3.0f * ScaleDistance - 0.5f * width, -3.0f * ScaleDistance, 6.0f * ScaleDistance + width,
                                         height + 6.0f * ScaleDistance, uv[0][0], uv[0][1], uv[1][0], uv[1][1], 0.0f, 0.0f, 0.0f,
                                         0x80808080, Icon_EnemyHealthSur->image->mtl);
                    uv[0][0] = Icon_EnemyHealthBar_green->u;
                    uv[0][1] = Icon_EnemyHealthBar_green->v;
                    uv[1][0] = uv[0][0] + Icon_EnemyHealthBar_green->w;
                    uv[1][1] = uv[0][1] + Icon_EnemyHealthBar_green->h;
                    theGuiMaker->DrawBox(width * -0.5f, 0.0f, barsize, height, uv[0][0], uv[0][1], uv[1][0], uv[1][1], 0.0f, 0.0f,
                                         0.0f, 0x80808080, Icon_EnemyHealthBar_green->image->mtl);
                    gradOffset = 0.0f;
                    if (HealthValue <= 0.1f) {
                        gradOffset = 0.1f;
                    }
                    uv[0][0] = gradOffset + Icon_EnemyHealthBar_red->u;
                    uv[0][1] = Icon_EnemyHealthBar_red->v;
                    uv[1][0] = Icon_EnemyHealthBar_red->u + Icon_EnemyHealthBar_red->w;
                    uv[1][1] = uv[0][1] + Icon_EnemyHealthBar_red->h;
                    theGuiMaker->DrawBox(barsize - width * 0.5f, 0.0f, width - barsize, height, uv[0][0], uv[0][1], uv[1][0],
                                         uv[1][1], 0.0f, 0.0f, 0.0f, 0x80808080, Icon_EnemyHealthBar_red->image->mtl);
                }
                break;
            }
            i++;
        } while (i < 10);
    }
    
}

/* The text ticker's timing and spacing (PS2 TELEPRINTSPEEDPERCHAR, CHARSTRANSALPHA, CHARSTRANSLETTERS,
 * PREPRINTWAIT; the character and line distances are set from the style each call). */
// GLOBAL: BIONICLE 0x603d04
static float TELEPRINTSPEEDPERCHAR = 0.05f;

// GLOBAL: BIONICLE 0x603d08
static float CHARSTRANSALPHA = 5.0f;

// GLOBAL: BIONICLE 0x603d0c
static float CHARSTRANSLETTERS = 5.0f;

// GLOBAL: BIONICLE 0x603d10
static float PREPRINTWAIT = 2.0f;

// GLOBAL: BIONICLE 0x603d14
static float CHARDISTAPART = 10.0f;

// GLOBAL: BIONICLE 0x603d18
static float LINEDISTAPART = 15.0f;

/* How far each character of the ticker text has faded in (PS2 CurrentUnlockTimer) and how far the
 * scrolling text has moved up. */
// GLOBAL: BIONICLE 0x64f498
static float CurrentUnlockTimer[1024];

// GLOBAL: BIONICLE 0x650698
static float teleMoveY;

// SYNTHETIC: BIONICLE 0x462730
// GUIStyle::operator=

/* The typewriter text of the unlock, boss and status screens (`param` says which text: -1 the window's
 * own, 0 to 9 the unlock room's character, mask and achievement texts, 10 a boss description, 11 a
 * creature, 12 to 19 the status screen headings, anything else a string). The characters appear one
 * at a time (`~n` waits n seconds, `*` and `@` break the line, `^X` inserts a status value). Drawn
 * twice: the shadow style first, then the main style. */
// FUNCTION: BIONICLE 0x463400
void GUI_DrawTextTicker(GUIWindow *caller, GUINamed *param) {
    int NoEndChar;
    float timerD;
    int centered;
    float centreOffset;
    float scrollY;
    float cycle;
    float alpha;
    NUCOLOUR32 col;
    int scrollText;
    int iProgress;
    int isEnd;
    int firstPass;
    int stringLength;
    int nextSpace;
    int SearchDist;
    int s;
    int id;
    int n;
    float age;
    NUWCHAR *tempBuff;
    GUIQuery *q;
    char *LevelName;
    float barProgress;
    float fProgress;
    float individualProg;
    GUIWindow *top;
    int i;
    float x;
    NUWCHAR letter[2];
    unsigned char lower;
    int colR;
    int colB;
    int colG;
    NUWCHAR wCharBuff[20];
    float y;

    if (NULL == theGuiMaker) {
        return;
    }
    char tableString[1024] = {' '};
    NUWCHAR buffer[1024] = {' '};
    letter[0] = 0;
    letter[1] = 0;
    scrollText = 0;
    NoEndChar = 0;
    GUIStyle Style[2];
    Style[0] = *caller->style[0];
    Style[1] = *caller->style[1];
    centered = 0;
    if ((int)(bh_intptr_t)param != 10) {
        NuStrCpy(tableString, TheFrontEnd->UnlockRoom.GetCurrentSubStr((int)(bh_intptr_t)param));
    }
    if ((int)(bh_intptr_t)param == 0 || (caller->bolt_on_text != NULL && caller->bolt_on_text->alignment == 1)) {
        centered = 1;
    }
    Style[0].fontScale[0] = (TheProfile.GetPrefWideScreen() ? 0.75f : 1.0f) * Style[0].fontScale[0];
    Style[1].fontScale[0] = (TheProfile.GetPrefWideScreen() ? 0.75f : 1.0f) * Style[1].fontScale[0];
    CHARDISTAPART = Style[0].fontScale[0] * 1.05f;
    LINEDISTAPART = Style[0].fontScale[1] * 1.75f;
    top = theGuiMaker->GetTopmostParent(caller);
    firstPass = 1;
    if ((int)(bh_intptr_t)param == -1) {
        if (caller->bolt_on_text != NULL && (q = caller->GetQueryForType(0, NULL)) != NULL &&
            caller->bolt_on_text != NULL) {
            q->fn(caller, &caller->bolt_on_text->wtext, 0);
        }
        NuStrCpyW(buffer, caller->bolt_on_text->wtext);
    } else if ((int)(bh_intptr_t)param == 10) {
        sprintf(tableString, "Boss%i_Desc", TheFrontEnd->BossRoom.SelIndx + 1);
        NuStrCpyW(buffer, NuStringTableGetByName(tableString));
    } else if ((int)(bh_intptr_t)param == 11) {
        if (TheFrontEnd->SelCreatSet == -1) {
            goto done;
        }
        // STRING: BIONICLE 0x5d1d2c
        sprintf(tableString, "Creat_%i", TheFrontEnd->SelCreatSet);
        NuStrCpyW(buffer, NuStringTableGetByName(tableString));
    } else if ((int)(bh_intptr_t)param >= 12 && (int)(bh_intptr_t)param <= 19) {
        NoEndChar = 1;
        switch ((int)(bh_intptr_t)param) {
        case 12:
            // STRING: BIONICLE 0x5d1d14
            tempBuff = NuStringTableGetByName("STATUS_LEVEL_COMPLETED");
            NuStrCpyW(buffer, tempBuff);
            break;
        case 13:
            // STRING: BIONICLE 0x5d1d04
            tempBuff = NuStringTableGetByName("STATUS_GRADE");
            NuStrCpyW(buffer, tempBuff);
            break;
        case 14:
            // STRING: BIONICLE 0x5d1cf8
            tempBuff = NuStringTableGetByName("STATUS_LEGO");
            NuStrCpyW(buffer, tempBuff);
            break;
        case 15:
            // STRING: BIONICLE 0x5d1ce8
            tempBuff = NuStringTableGetByName("STATUS_SILVERC");
            NuStrCpyW(buffer, tempBuff);
            break;
        case 16:
            // STRING: BIONICLE 0x5d1cd8
            tempBuff = NuStringTableGetByName("STATUS_GOLDC");
            NuStrCpyW(buffer, tempBuff);
            break;
        case 17:
            // STRING: BIONICLE 0x5d1cc4
            tempBuff = NuStringTableGetByName("STATUS_LEVEL_UNLOCK");
            NuStrCpyW(buffer, tempBuff);
            break;
        case 18:
            // STRING: BIONICLE 0x5d1cac
            tempBuff = NuStringTableGetByName("STATUS_PIRAKA_UNLOCK");
            NuStrCpyW(buffer, tempBuff);
            break;
        case 19:
            // STRING: BIONICLE 0x5d1c98
            tempBuff = NuStringTableGetByName("STATUS_ACHEIVEMENT");
            NuStrCpyW(buffer, tempBuff);
            break;
        default:
            NuStrCpyW(buffer, (NUWCHAR *)param);
            break;
        }
    } else if ((int)(bh_intptr_t)param == 0 || (int)(bh_intptr_t)param == 6 || (int)(bh_intptr_t)param == 8) {
        NuAsciiToUnicode(buffer, tableString);
    } else {
        NuStrCpyW(buffer, NuStringTableGetByName(tableString));
    }
    stringLength = NuStrLenW(buffer);
    i = 0;
    while (i < stringLength) {
        if (buffer[i] == '^') {
            if (buffer[i + 1] == 'L') {
                buffer[i] = 0;
                LevelName = TheFrontEnd->UnlockRoom.GetCurrentSubInfo(1);
                if (LevelName != NULL) {
                    RemapLevelName(LevelName);
                    NuStrCpy(tableString, LevelName);
                } else {
                    NuStrCpy(tableString, "");
                }
                NuStrCatW(buffer, NuStringTableGetByName(tableString));
                stringLength = NuStrLenW(buffer);
            } else if (buffer[i + 1] == 'S' || buffer[i + 1] == 'T' || buffer[i + 1] == 'U' || buffer[i + 1] == 'V' ||
                       buffer[i + 1] == 'W' || buffer[i + 1] == 'X' || buffer[i + 1] == 'Y' || buffer[i + 1] == 'Z') {
                if (buffer[i + 1] == 'S') {
                    GUI_GetStatusLevel(NULL, &tempBuff, 0);
                } else if (buffer[i + 1] == 'T') {
                    GUI_GetStatusComplete(NULL, &tempBuff, 0);
                } else if (buffer[i + 1] == 'U') {
                    tempBuff = wCharBuff;
                    GUI_SPrintInt(wCharBuff, (int)LegoLastScore);
                } else if (buffer[i + 1] == 'V') {
                    GUI_GetStatusUnlockedCharacter(NULL, &tempBuff, 0);
                } else if (buffer[i + 1] == 'W') {
                    GUI_GetStatusUnlockedMask(NULL, &tempBuff, 0);
                } else if (buffer[i + 1] == 'X') {
                    GUI_GetStatusUnlockedLevel(NULL, &tempBuff, 0);
                } else if (buffer[i + 1] == 'Y') {
                    GUI_GetStatusUnlockedPiraka(NULL, &tempBuff, 0);
                } else if (buffer[i + 1] == 'Z') {
                    GUI_GetStatusUnlockedAchievment(NULL, &tempBuff, 0);
                }
                NuStrCatW(&buffer[stringLength], tempBuff);
                stringLength = NuStrLenW(buffer);
            }
        }
        i++;
    }
    if ((int)(bh_intptr_t)param == 7 || (int)(bh_intptr_t)param == 1 || (int)(bh_intptr_t)param == 9 || (int)(bh_intptr_t)param == 10) {
        scrollText = 1;
    }
    if ((int)(bh_intptr_t)param == 0) {
        age = PREPRINTWAIT * 0.33333334f;
        if (top->age < age) {
            memset(CurrentUnlockTimer, 0, sizeof(CurrentUnlockTimer));
            teleMoveY = 0.0f;
        }
        age = top->age - age;
    } else if ((int)(bh_intptr_t)param == 11) {
        age = PREPRINTWAIT * 0.33333334f;
        if (top->age < age) {
            memset(CurrentUnlockTimer, 0, sizeof(CurrentUnlockTimer));
            teleMoveY = 0.0f;
        }
        age = top->age - age;
    } else if ((int)(bh_intptr_t)param != -1) {
        if (top->age < PREPRINTWAIT) {
            memset(CurrentUnlockTimer, 0, sizeof(CurrentUnlockTimer));
            teleMoveY = 0.0f;
        }
        age = top->age - PREPRINTWAIT;
    } else {
        age = top->age;
    }
    if (age < 0.0f) {
        age = 0.0f;
    }
    if (1) {
        do {
            fProgress = (age / TELEPRINTSPEEDPERCHAR) * 0.0009765625f;
            if (top->age > 1.0f && (jpad[0]->paddata & 0x40) != 0 && fProgress <= 1.0f) {
                top->age = FRAMETIME + FRAMETIME + top->age;
            }
            if (firstPass == 0) {
                fProgress = fProgress - CHARSTRANSLETTERS * 0.0009765625f;
            }
            iProgress = (int)(fProgress * 1024.0f);
            x = 0.0f;
            y = 0.0f;
            i = 0;
            if (iProgress >= 0) {
                for (;;) {
                    isEnd = 0;
                    if (iProgress == i) {
                        isEnd = 1;
                    }
                    if (i == stringLength && NoEndChar == 0) {
                        isEnd = 1;
                    }
                    if (i > stringLength) {
                        break;
                    }
                    if (buffer[i] == '~') {
                        n = NuAToIW(&buffer[i + 1]);
                        if ((float)i + (float)n / TELEPRINTSPEEDPERCHAR > (float)iProgress) {
                            isEnd = 1;
                        } else {
                            fProgress = fProgress - ((float)n / TELEPRINTSPEEDPERCHAR) * 0.0009765625f;
                            iProgress = (int)(fProgress * 1024.0f);
                            i = i + 2;
                        }
                    }
                    individualProg = fProgress * 1024.0f - (float)i;
                    if (fProgress * 1024.0f > CHARSTRANSLETTERS && firstPass == 1) {
                        individualProg = individualProg - CHARSTRANSLETTERS;
                        if (individualProg < 0.0f) {
                            CurrentUnlockTimer[i] = 1.0f;
                        } else if (individualProg > CHARSTRANSALPHA) {
                            CurrentUnlockTimer[i] = 0.0f;
                        } else {
                            CurrentUnlockTimer[i] = 1.0f - individualProg / CHARSTRANSALPHA;
                        }
                    } else if (0.0f > individualProg || individualProg > CHARSTRANSALPHA) {
                        CurrentUnlockTimer[i] = 1.0f;
                    } else {
                        CurrentUnlockTimer[i] = individualProg / CHARSTRANSALPHA;
                    }
                    nextSpace = 0;
                    SearchDist = 20;
                    if (stringLength - i < SearchDist) {
                        SearchDist = stringLength - i;
                    }
                    if (buffer[i] == ' ') {
                        for (s = 1; s < SearchDist; s++) {
                            nextSpace++;
                            if (buffer[i + s] == ' ' || buffer[i + s] == 0) {
                                break;
                            }
                        }
                    }
                    if (buffer[i] == '*') {
                        y = y + LINEDISTAPART;
                        x = 0.0f;
                    } else if (nextSpace != 0 &&
                               (float)(nextSpace + 1) * CHARDISTAPART + x > 0.95f * caller->parent->w) {
                        x = 0.0f;
                        y = y + LINEDISTAPART;
                    } else if (buffer[i] == '@') {
                        x = 0.0f;
                        y = LINEDISTAPART * 0.5f + y;
                    } else if (buffer[i] == '^') {
                        if (firstPass != 1 && (id = NuAToIW(&buffer[i + 1])) != 0) {
                            barProgress = (fProgress - (float)i * 0.0009765625f) * 3.0f;
                            timerD = (float)stringLength * 0.0009765625f;
                            barProgress = SafeDivInline(barProgress, timerD);
                            if (barProgress > 1.0f) {
                                barProgress = 1.0f;
                            }
                            DrawPowerBar(caller, 100.0f, (float)TheFrontEnd->UnlockRoom.GetCurrentInt(5, id - 1),
                                         barProgress, 64.0f, 11.5f, (x + caller->x) + 10.0f,
                                         (y + caller->y) - 4.0f);
                        }
                        i++;
                    } else {
                        /* The cursor glyph (0xa3) is chosen by these tests alone; a text character takes its fade
                         * timer's alpha even when it is itself 0xa3 (every buffer[i] arm jumps to 0x463f50). */
                        if (isEnd == 0 && i != iProgress) {
                            letter[0] = buffer[i];
                            alpha = caller->alpha * CurrentUnlockTimer[i];
                        } else if ((int)(bh_intptr_t)param == 0 ? (float)stringLength * 0.0009765625f > fProgress
                                                   : ((int)(bh_intptr_t)param > 0 &&
                                                      ((top->age - 0.33333334f * PREPRINTWAIT) / TELEPRINTSPEEDPERCHAR) *
                                                              0.0009765625f >
                                                          0.01171875f) ||
                                                         ((int)(bh_intptr_t)param == -1 && isEnd != 0)) {
                            letter[0] = 0xa3;
                            cycle = NuFmod(top->age, 1.0f);
                            if (i == iProgress && age != 0.0f) {
                                alpha = caller->alpha;
                            } else if (isEnd == 0 && age != 0.0f) {
                                alpha = caller->alpha;
                            } else if (cycle < 0.8f) {
                                alpha = (1.0f - cycle * 1.25f) * caller->alpha;
                            } else {
                                alpha = 0.0f;
                            }
                        } else {
                            letter[0] = buffer[i];
                            alpha = caller->alpha * CurrentUnlockTimer[i];
                        }
                        if ((firstPass == 1 || letter[0] == 0xa3) && (firstPass == 0 || letter[0] != 0xa3)) {
                            colB = ((unsigned char *)&Style[1].fontColour)[2];
                            colR = Style[1].fontColour & 0xff;
                            colG = ((unsigned char *)&Style[1].fontColour)[1];
                            col = ((((int)(128.0f * alpha) << 8 | (colB & 0xff)) << 8 | (colG & 0xff)) << 8) | (colR & 0xff);
                            if (letter[0] != ' ' && letter[0] != 0xa3) {
                                lower = NuToLower(letter[0]);
                                if ((char)lower < 'a' || (char)lower > 'z') {
                                    lower = letter[0] % 26 + 'a';
                                }
                                letter[0] = lower;
                                scrollY = 0.0f;
                                if (scrollText != 0) {
                                    scrollY = teleMoveY;
                                }
                                centreOffset = 0.0f;
                                if (centered != 0) {
                                    centreOffset = (float)stringLength * CHARDISTAPART * -0.5f;
                                }
                                if (scrollText == 0 || scrollY + y >= 0.0f) {
                                    theGuiMaker->DrawChar(centreOffset + x, (Style[1].fontScale[1] * 0.5f + scrollY) + y, 2,
                                                          col, letter, &Style[1]);
                                }
                            }
                        } else {
                            colB = ((unsigned char *)&Style[0].fontColour)[2];
                            colR = Style[0].fontColour & 0xff;
                            colG = ((unsigned char *)&Style[0].fontColour)[1];
                            col = ((((int)(128.0f * alpha) << 8 | (colB & 0xff)) << 8 | (colG & 0xff)) << 8) | (colR & 0xff);
                            scrollY = 0.0f;
                            if (scrollText != 0) {
                                scrollY = teleMoveY;
                            }
                            centreOffset = 0.0f;
                            if (centered != 0) {
                                centreOffset = (float)stringLength * CHARDISTAPART * -0.5f;
                            }
                            if (scrollText == 0 || scrollY + y >= 0.0f) {
                                theGuiMaker->DrawChar(centreOffset + x, scrollY + y, 2, col, letter, &Style[0]);
                            }
                        }
                        x = x + CHARDISTAPART;
                    }
                    if (isEnd != 0 && scrollText != 0) {
                        centreOffset = caller->parent->h * 0.9f;
                        if (y > centreOffset) {
                            NewSeekHalfLife(&teleMoveY, -(y - centreOffset), CALCPOW_0_1f);
                        }
                        break;
                    }
                    i++;
                    if (!(i > iProgress)) {
                        continue;
                    }
                    break;
                }
            }
            if (1 != firstPass) {
            done:
                return;
            }
            firstPass = 0;
        } while (1);
    }
    
}

/* The window's text (from its query, if it has one) wrapped over up to five lines, drawn
 * centred a line apart (PS2: GUI_DrawWrappedText). */
// FUNCTION: BIONICLE 0x458ea0
void GUI_WordWrap(GUIWindow *caller, GUINamed *param) {
    float windowW;
    float windowMid;
    float y;
    float CHARDISTAPART;
    float WWLINEDISTAPART;
    int MAXCHARSPERLINE;
    int strLen;
    int OrigStrLen;
    int charsinLine[5];
    int numLines;
    NUWCHAR OrigString[1024];
    int curNumPerLine;
    int lastLineEnd;
    NUWCHAR strings[5][32];
    GUIQuery *q;
    int i;
    int j;
    int line;

    if (caller != NULL && theGuiMaker != NULL && TheFrontEnd != NULL) {
        if (caller->bolt_on_text != NULL) {
            caller->bolt_on_text->DoPreScanForCode = 1;
        }
        windowMid = caller->w * 0.5f;
        y = 0.0f;
        CHARDISTAPART = caller->style[0]->fontScale[0] * 1.05f;
        WWLINEDISTAPART = caller->style[0]->fontScale[1] * 1.75f;
        windowW = caller->w * 0.95f;
        MAXCHARSPERLINE = (int)(windowW / CHARDISTAPART);
        numLines = 0;
        if (caller->bolt_on_text != NULL && (q = caller->GetQueryForType(0, NULL)) != NULL &&
            caller->bolt_on_text != NULL) {
            q->fn(caller, &caller->bolt_on_text->wtext, 0);
            NuStrCpyW(OrigString, caller->bolt_on_text->wtext);
        }
        strLen = OrigStrLen = NuStrLenW(caller->bolt_on_text->wtext);
        lastLineEnd = 0;
        while (strLen > MAXCHARSPERLINE) {
            curNumPerLine = MAXCHARSPERLINE;
            for (i = MAXCHARSPERLINE; i > 0; i--) {
                if (OrigString[lastLineEnd + i] == ' ') {
                    curNumPerLine = i;
                    strLen -= i;
                    break;
                }
            }
            charsinLine[numLines] = curNumPerLine;
            numLines++;
            lastLineEnd = curNumPerLine;
        }
        charsinLine[numLines] = strLen;
        strLen = OrigStrLen;
        numLines++;
        for (j = numLines - 1; j >= 0; j--) {
            strLen -= charsinLine[j];
            NuStrCpyW(strings[j], &OrigString[strLen]);
            OrigString[strLen] = 0;
        }
        for (line = 0; line < numLines; line++) {
            if (line > 0) {
                y = WWLINEDISTAPART + y;
            }
            theGuiMaker->DrawChar(windowMid, y, 2, caller->style[0]->fontColour, strings[line], caller->style[0]);
        }
    }
}

/* The Zamor sphere meter: eight spheres (`param` is the sphere's number, 0-7), each filling over
 * its eighth of the gold mode price; once gold mode can be entered they all pulse. Each swells
 * when its eighth is passed (PulseZamor) and fades with its level. */
// FUNCTION: BIONICLE 0x459070
void GUI_DrawZamorSphere(GUIWindow *caller, GUINamed *param) {
    float ZamorLevel;
    float SinCycle;
    float width;
    float height;
    float uv[2][2];
    NUCOLOUR32 col;
    float alphaDif;
    float alpha;
    float ZamorScore;
    float halfZamor;
    float result;

    if (Icon_zamor_sphere_gold != NULL && DAT_00652cbc->InFrontEnd == 0) {
        halfZamor = (float)(int)(bh_intptr_t)param * 0.125f + 0.0625f;
        if (DAT_00652cbc->GoldMode != 0) {
            ZamorScore = DAT_00652cbc->CurrentLegoCount / (float)DAT_00652cbc->LegoAtGoldTime;
        } else {
            ZamorScore = DAT_00652cbc->CurrentLegoCount / DAT_00652cbc->GoldModePrice;
        }
        ZamorLevel = ZamorScore;
        if (DAT_00652cbc->CanGoGold != 0) {
            SinCycle = NU_SIN_LUT((int)((TheLevelManager->anim_rotate2 * 0.0027777778f) * 65536.0f));
            result = (halfZamor - (SinCycle + 1.0f) * 0.5f) * 3.0f;
            result = FabsMask(result * result);
            ZamorLevel = 1.0f - result;
            if (ZamorLevel < 0.0f) {
                ZamorLevel = 0.0f;
            }
        } else if (halfZamor - 0.0625f + 0.125f < ZamorScore) {
            ZamorLevel = 1.0f;
        } else if (ZamorScore > halfZamor - 0.0625f) {
            ZamorLevel = SlowButSafeDiv(ZamorScore - (halfZamor - 0.0625f), 0.125f);
        } else {
            ZamorLevel = 0.0f;
        }
        NewSeekHalfLife(&ZamorPulse[(int)(bh_intptr_t)param], ZamorLevel, CALCPOW_0_1f);
        NewSeekHalfLife(&ZamorPulseScale[(int)(bh_intptr_t)param], 1.0f, CALCPOW_0_1f);
        width = caller->w * ZamorPulseScale[(int)(bh_intptr_t)param];
        height = caller->h * ZamorPulseScale[(int)(bh_intptr_t)param];
        alphaDif = -SafeDivInline(width, 2.0f);
        alpha = -SafeDivInline(height, 2.0f);
        uv[0][0] = Icon_zamor_sphere_gold->u;
        uv[0][1] = Icon_zamor_sphere_gold->v;
        uv[1][0] = uv[0][0] + Icon_zamor_sphere_gold->w;
        uv[1][1] = uv[0][1] + Icon_zamor_sphere_gold->h;
        col = ((int)(ZamorPulse[(int)(bh_intptr_t)param] * 128.0f) << 24) | (Icon_zamor_sphere_gold->col & 0xffffff);
        theGuiMaker->DrawBox(alphaDif, alpha, width, height, uv[0][0], uv[0][1], uv[1][0], uv[1][1], 0.0f, 0.0f, 0.0f, col,
                             Icon_zamor_sphere_gold->image->mtl);
    }
}

/* The Zamor sphere meter of the status screen (it pulses while the lego counts up). */
// GLOBAL: BIONICLE 0x650720
static float anim_rotatestatus;

extern int LegoCountGot;

// FUNCTION: BIONICLE 0x4592e0
void GUI_DrawZamorSphereStatus(GUIWindow *caller, GUINamed *param) {
    float ZamorLevel;
    float SinCycle;
    float width;
    float height;
    float uv[2][2];
    NUCOLOUR32 col;
    float alphaDif;
    float alpha;
    float halfZamor;
    float result;

    if (Icon_zamor_sphere_gold != NULL) {
        halfZamor = (float)(int)(bh_intptr_t)param * 0.125f + 0.0625f;
        if ((int)(bh_intptr_t)param == 0) {
            if (LegoFinishedCounting >= 2 && LegoCountGot > 0) {
                anim_rotatestatus = FRAMETIME * 180.0f + anim_rotatestatus;
                if (anim_rotatestatus > 360.0f) {
                    anim_rotatestatus = anim_rotatestatus - 360.0f;
                }
            } else {
                anim_rotatestatus = 180.0f;
            }
        }
        if (LegoFinishedCounting >= 2 && LegoCountGot > 0) {
            SinCycle = NU_SIN_LUT((int)((anim_rotatestatus * 0.0027777778f) * 65536.0f));
            result = (halfZamor - (SinCycle + 1.0f) * 0.5f) * 3.0f;
            result = FabsMask(result * result);
            ZamorLevel = 1.0f - result;
            if (ZamorLevel < 0.0f) {
                ZamorLevel = 0.0f;
            }
        } else {
            ZamorLevel = 0.0f;
        }
        NewSeekHalfLife(&ZamorPulse[(int)(bh_intptr_t)param], ZamorLevel, CALCPOW_0_1f);
        NewSeekHalfLife(&ZamorPulseScale[(int)(bh_intptr_t)param], 1.0f, CALCPOW_0_1f);
        width = caller->w * ZamorPulseScale[(int)(bh_intptr_t)param];
        height = caller->h * ZamorPulseScale[(int)(bh_intptr_t)param];
        alphaDif = -SafeDivInline(width, 2.0f);
        alpha = -SafeDivInline(height, 2.0f);
        uv[0][0] = Icon_zamor_sphere_gold->u;
        uv[0][1] = Icon_zamor_sphere_gold->v;
        uv[1][0] = uv[0][0] + Icon_zamor_sphere_gold->w;
        uv[1][1] = uv[0][1] + Icon_zamor_sphere_gold->h;
        col = ((int)(ZamorPulse[(int)(bh_intptr_t)param] * 128.0f) << 24) | (Icon_zamor_sphere_gold->col & 0xffffff);
        theGuiMaker->DrawBox(alphaDif, alpha, width, height, uv[0][0], uv[0][1], uv[1][0], uv[1][1], 0.0f, 0.0f, 0.0f, col,
                             Icon_zamor_sphere_gold->image->mtl);
    }
}

/* The weapon heat gauge's icon: the lit icon shakes (judders) as the weapon heats up past 0.7, and
 * is tinted while it is overheated. */
// FUNCTION: BIONICLE 0x4596f0
void GUI_DrawTempIcon(GUIWindow *caller, GUINamed *param) {
    float temp;
    float scaleTemp;
    float judderOffsetX;
    float judderOffsetY;
    float H;
    float W;
    int rndrPoints[8];
    float rndrUvs[8];
    float x[4];
    float y[4];
    NUCOLOUR32 col;
    int j;
    int i;

    if (theGuiMaker != NULL && DAT_00652cbc != NULL && caller != NULL && caller->icon != NULL &&
        caller->icon->image != NULL && caller->icon->image->mtl != NULL) {
        if (DAT_00652cbc->Weapon[DAT_00652cbc->CurrentCharacterSlot] != NULL) {
            temp = DAT_00652cbc->Weapon[DAT_00652cbc->CurrentCharacterSlot]->Temperature;
        } else {
            temp = 0.0f;
        }
        scaleTemp = SlowButSafeDiv(temp - 0.7f, 0.3f);
        if (scaleTemp > 1.0f) {
            scaleTemp = 1.0f;
        } else if (scaleTemp < 0.0f) {
            scaleTemp = 0.0f;
        }
        judderOffsetX = 0.0f;
        if (scaleTemp > 0.0f) {
            judderOffsetX = NuRandFloat() * scaleTemp * 4.0f;
        }
        judderOffsetY = 0.0f;
        if (scaleTemp > 0.0f) {
            judderOffsetY = NuRandFloat() * scaleTemp * 4.0f;
        }
        caller->x = judderOffsetX + caller->x;
        caller->y = judderOffsetY + caller->y;
        H = caller->h;
        W = caller->w;
        rndrUvs[0] = caller->icon->u;
        rndrUvs[1] = caller->icon->v;
        rndrUvs[2] = caller->icon->u + caller->icon->w;
        rndrUvs[3] = caller->icon->v;
        rndrUvs[4] = caller->icon->u;
        rndrUvs[5] = caller->icon->h + caller->icon->v;
        rndrUvs[6] = caller->icon->u + caller->icon->w;
        rndrUvs[7] = caller->icon->h + caller->icon->v;
        x[0] = 0.0f;
        y[0] = 0.0f;
        y[1] = 0.0f;
        x[2] = 0.0f;
        y[2] = H;
        x[1] = W;
        x[3] = W;
        y[3] = H;
        for (j = 0; j < 4; j++) {
            rndrPoints[j * 2] = (int)((x[j] + caller->parent->x) + caller->x);
            rndrPoints[j * 2 + 1] = (int)((y[j] + caller->parent->y) + caller->y);
        }
        for (j = 0; j < 4; j++) {
            rndrPoints[j * 2] = (int)(((float)rndrPoints[j * 2] + theGuiMaker->physicalDisplay.x) *
                                      theGuiMaker->PhysToVirtualRatioWidth * 16.0f);
            rndrPoints[j * 2 + 1] = (int)(((float)rndrPoints[j * 2 + 1] + theGuiMaker->physicalDisplay.y) *
                                          theGuiMaker->PhysToVirtualRatioHeight * 16.0f);
        }
        if (temp <= 0.7f) {
            col = 0x80808080;
        } else {
            col = ((((int)((1.0f - scaleTemp) * 128.0f) & 0xff) << 8 | ((int)((1.0f - scaleTemp) * 128.0f) & 0xff)) << 8) |
                  0x80000080;
        }
        if (DAT_00652cbc->Weapon[DAT_00652cbc->CurrentCharacterSlot]->Overheated != 0) {
            if (temp <= 0.2f) {
                col = ((((int)((1.0f - temp * 5.0f) * 128.0f) & 0xff) << 8 | ((int)((1.0f - temp * 5.0f) * 128.0f) & 0xff))
                       << 8) |
                      0x80000080;
            } else {
                col = 0x80000080;
            }
        }
        NuRndrTriStrip2di(rndrPoints, rndrUvs, 4, col, (NUMTL *)caller->icon->image->mtl);
    }
}

/* The needle of the weapon heat gauge: turned by the temperature, up to 0x471c. */
// FUNCTION: BIONICLE 0x459a00
void GUI_DrawTempNeedle(GUIWindow *caller, GUINamed *param) {
    float temp;
    float H;
    float W;
    int rndrPoints[8];
    float rndrUvs[8];
    short ang;
    float sin;
    float cos;
    float x[4];
    float y[4];
    float tx;
    float ty;
    int j;
    int i;

    if (theGuiMaker != NULL && DAT_00652cbc != NULL && caller != NULL && caller->icon != NULL &&
        caller->icon->image != NULL && caller->icon->image->mtl != NULL) {
        temp = DAT_00652cbc->Weapon[DAT_00652cbc->CurrentCharacterSlot]->Temperature;
        H = caller->h;
        W = caller->w;
        rndrUvs[0] = caller->icon->u;
        rndrUvs[1] = caller->icon->v;
        rndrUvs[2] = caller->icon->u + caller->icon->w;
        rndrUvs[3] = caller->icon->v;
        rndrUvs[4] = caller->icon->u;
        rndrUvs[5] = caller->icon->h + caller->icon->v;
        rndrUvs[6] = caller->icon->u + caller->icon->w;
        rndrUvs[7] = caller->icon->h + caller->icon->v;
        ang = (short)(int)(temp * 16384.0f);
        if (ang > 0x471c) {
            ang = 0x471c;
        }
        sin = NuTrigTable[(unsigned short)ang >> 1];
        cos = NU_SIN_LUT(ang + 0x4000);
        x[0] = 0.0f;
        y[0] = 0.0f;
        y[1] = 0.0f;
        x[2] = 0.0f;
        x[1] = W;
        y[2] = H;
        x[3] = W;
        y[3] = H;
        for (j = 0; j < 4; j++) {
            tx = x[j] - W * 0.5f + caller->pivx;
            ty = y[j] + caller->pivy;
            rndrPoints[j * 2] = (int)(tx * cos - ty * sin);
            rndrPoints[j * 2 + 1] = (int)(ty * cos + tx * sin);
            rndrPoints[j * 2] += (int)((caller->parent->parent->x + caller->parent->x + caller->x) + W * 0.5f);
            rndrPoints[j * 2 + 1] += (int)(caller->parent->parent->y + caller->parent->y + caller->y);
        }
        for (j = 0; j < 4; j++) {
            rndrPoints[j * 2] = (int)(((float)rndrPoints[j * 2] + theGuiMaker->physicalDisplay.x) *
                                      theGuiMaker->PhysToVirtualRatioWidth * 16.0f);
            rndrPoints[j * 2 + 1] = (int)(((float)rndrPoints[j * 2 + 1] + theGuiMaker->physicalDisplay.y) *
                                          theGuiMaker->PhysToVirtualRatioHeight * 16.0f);
        }
        NuRndrTriStrip2di(rndrPoints, rndrUvs, 4, 0x80808080, (NUMTL *)caller->icon->image->mtl);
    }
}

#undef FindWindow /* windows.h's FindWindowA */
extern "C" void PcInput_SavePlayerConfig(int pad);
extern "C" unsigned int PcInput_GetActiveActionMask(void);

/* The actions that must be bound for the controls to be accepted (the keyboard's set and the
 * pad's: either is enough). */
// GLOBAL: BIONICLE 0x603ce4
static unsigned int RequiredActionsKeyboard = 0x7f67;

// GLOBAL: BIONICLE 0x603ce8
static unsigned int RequiredActionsPad = 0x7f87;

/* The OK button of the controls screen: if the actions that must be bound all are, the bindings are
 * kept and saved and the screen is left; otherwise the unbound controls' buttons turn red
 * (ControlTaken says which) and the screen that tells the player is shown. */
// FUNCTION: BIONICLE 0x45cb80
void GUI_AcceptControls(GUIWindow *caller, GUINamed *param) {
    GUIWindow *actionButton;
    GUIWindow *moveButton;
    GUIWindow *menuButton;
    GUIWindow *top;
    GUIWindow *next;
    unsigned int mask;
    unsigned int bit;
    int i;

    if (theGuiMaker != NULL && caller != NULL) {
        // STRING: BIONICLE 0x5d0e84
        actionButton = theGuiMaker->FindWindowIncChildren("CTRLActionButton");
        // STRING: BIONICLE 0x5d0e74
        moveButton = theGuiMaker->FindWindowIncChildren("CTRLMoveButton");
        // STRING: BIONICLE 0x5d0e64
        menuButton = theGuiMaker->FindWindowIncChildren("CTRLMenuButton");
        mask = PcInput_GetActiveActionMask();
        if ((RequiredActionsPad & mask) != RequiredActionsPad && (RequiredActionsKeyboard & mask) != RequiredActionsKeyboard) {
            mask = PcInput_GetActiveActionMask();
            for (i = 0; i < 22; i++) {
                bit = 1 << i;
                if ((mask & bit) == 0 && ((RequiredActionsPad & bit) != 0 || (RequiredActionsKeyboard & bit) != 0)) {
                    ControlTaken[i + 1] = 1;
                    if ((bit & 0xc01f) != 0 && actionButton != NULL) {
                        actionButton->SetState((STATE)4);
                    }
                    if ((bit & 0x303fe0) != 0 && moveButton != NULL) {
                        moveButton->SetState((STATE)4);
                    }
                    if ((bit & 0x90000) != 0 && menuButton != NULL) {
                        menuButton->SetState((STATE)4);
                    }
                } else {
                    ControlTaken[i + 1] = 0;
                }
            }
            // STRING: BIONICLE 0x5d0e54
            theGuiMaker->ActivateWindow("FillinBlanks", 1);
            return;
        }
        PcInput_CopyBindings(PcInput_GetPadPort(0), 0);
        PcInput_SavePlayerConfig(0);
        GUI_ChangeMouseSens(caller, param);
        GUI_ChangeInvertY(caller, param);
        TheProfile.WriteNuConfig();
        theGuiMaker->Backout(caller, 0);
        memset(ControlTaken, 0, 23);
        if (actionButton != NULL) {
            actionButton->SetState(ENABLED);
        }
        if (menuButton != NULL) {
            menuButton->SetState(ENABLED);
        }
        if (moveButton != NULL) {
            moveButton->SetState(ENABLED);
        }
        if (StartButtonBound != 0) {
            StartButtonBound = 0;
            top = theGuiMaker->GetTopmostParent(theGuiMaker->FindWindow("ControlConfig", 1));
            // STRING: BIONICLE 0x5d0e48
            next = theGuiMaker->FindWindow("mainmenu2", 1);
            if (top != NULL && next != NULL) {
                top->Activate(0);
                next->previous = top;
                theGuiMaker->SetNewPage(next);
            }
        } else {
            top = theGuiMaker->GetTopmostParent(theGuiMaker->FindWindow("ControlConfig", 1));
            next = theGuiMaker->FindWindow("PCOptions", 1);
            if (top != NULL && next != NULL) {
                top->Activate(0);
                next->previous = top;
                theGuiMaker->SetNewPage(next);
            }
        }
    }
}

/* The callbacks below 0x460000 (part 1; the ones it hasn't reached yet are stubs in src/stubs). */
void GUI_DrawMaskCan(GUIWindow *caller, GUINamed *param);
void GUI_DrawTextTicker(GUIWindow *caller, GUINamed *param);

/* The three words the pause screens print (looked up once the string table is loaded). */
// GLOBAL: BIONICLE 0x64ed90
NUWCHAR *ContinueText;

// GLOBAL: BIONICLE 0x64eeb8
NUWCHAR *QuitText;

// GLOBAL: BIONICLE 0x64f38c
NUWCHAR *PausedText;

/* Registers the game's queries (what text, icons and numbers the windows ask for), by the names the scripts use. */
// FUNCTION: BIONICLE 0x462ab0
void GUI_AddGameSpecificQueries(GUIMaker *pGUIMaker) {
    GUIQueryList *list = &pGUIMaker->queries;

    // STRING: BIONICLE 0x5d1c84
    list->NewQuery("GetFlagIcon", GUI_GetFlagIcon);
    // STRING: BIONICLE 0x5d1c74
    list->NewQuery("GetNumAcheive", GUI_GetNumAcheive);
    // STRING: BIONICLE 0x5d1c64
    list->NewQuery("GetTimeStamp", GUI_GetTimeStamp);
    // STRING: BIONICLE 0x5d1c4c
    list->NewQuery("GetNumArenaCreatures", GUI_GetNumArenaCreatures);
    // STRING: BIONICLE 0x5d1c34
    list->NewQuery("DisableWhileAutosaving", GUI_DisableWhileAutosaving);
    // STRING: BIONICLE 0x5d1c28
    list->NewQuery("AnimAngle", GUI_AnimAngle);
    // STRING: BIONICLE 0x5d1c1c
    list->NewQuery("AnimAngle2", GUI_AnimAngle2);
    // STRING: BIONICLE 0x5d1c10
    list->NewQuery("RadarAngle", GUI_RadarAngle);
    // STRING: BIONICLE 0x5d1bfc
    list->NewQuery("GetPulsatingAlpha", GUI_GetPulsatingAlpha);
    // STRING: BIONICLE 0x5d1be4
    list->NewQuery("GetNewAchievementAlpha", GUI_GetNewAchievementAlpha);
    // STRING: BIONICLE 0x5d1bd0
    list->NewQuery("GetNewCanisterAlpha", GUI_GetNewCanisterAlpha);
    // STRING: BIONICLE 0x5d1bb8
    list->NewQuery("GetNewGoldCanisterAlpha", GUI_GetNewGoldCanisterAlpha);
    // STRING: BIONICLE 0x5d1ba8
    list->NewQuery("GetNewLegoAlpha", GUI_GetNewLegoAlpha);
    // STRING: BIONICLE 0x5d1b94
    list->NewQuery("GetNumHealthBars", GUI_GetNumHealthBars);
    // STRING: BIONICLE 0x5d1b80
    list->NewQuery("GetRequiredToaIcon", GUI_GetRequiredConstractIcon);
    // STRING: BIONICLE 0x5d1b64
    list->NewQuery("GetRequiredConstractIcon", GUI_GetRequiredConstractIcon);
    // STRING: BIONICLE 0x5d1b44
    list->NewQuery("GetRequiredConstractChangeIcon", GUI_GetRequiredConstractChangeIcon);
    // STRING: BIONICLE 0x5d1b34
    list->NewQuery("GetLegoCount", GUI_GetLegoCount);
    // STRING: BIONICLE 0x5d1b20
    list->NewQuery("GetVorticesLegoRem", GUI_GetVorticesLegoRem);
    // STRING: BIONICLE 0x5d1b10
    list->NewQuery("GetZamorCount", GUI_GetZamorCount);
    // STRING: BIONICLE 0x5d1af8
    list->NewQuery("GetCannisterTextSilv", GUI_GetCannisterTextSilv);
    // STRING: BIONICLE 0x5d1ae0
    list->NewQuery("GetCannisterTextGold", GUI_GetCannisterTextGold);
    // STRING: BIONICLE 0x5d1ad0
    list->NewQuery("GetNumGenFlags", GUI_GetNumGenFlags);
    // STRING: BIONICLE 0x5d1ac0
    list->NewQuery("GetGenFlagText", GUI_GetGenFlagText);
    // STRING: BIONICLE 0x5d1ab0
    list->NewQuery("GetGodModeText", GUI_GetGodModeText);
    // STRING: BIONICLE 0x5d1a9c
    list->NewQuery("GetNumCheckpoints", GUI_GetNumCheckpoints);
    // STRING: BIONICLE 0x5d1a84
    list->NewQuery("GetJumpCheckpointText", GUI_GetJumpCheckpointText);
    // STRING: BIONICLE 0x5d1a74
    list->NewQuery("GetLoadingText", (GUIQUERYFN *)NuEmptyFolded);
    // STRING: BIONICLE 0x5d1a68
    list->NewQuery("GetLastFile", (GUIQUERYFN *)NuEmptyFolded);
    // STRING: BIONICLE 0x5d1a54
    list->NewQuery("GetStatusComplete", GUI_GetStatusComplete);
    // STRING: BIONICLE 0x5d1a3c
    list->NewQuery("GetStatusCompleteIcon", (GUIQUERYFN *)GUI_GetStatusCompleteIcon);
    // STRING: BIONICLE 0x5d1a20
    list->NewQuery("GetStatusLastCompleteIcon", (GUIQUERYFN *)GUI_GetStatusLastCompleteIcon);
    // STRING: BIONICLE 0x5d1a10
    list->NewQuery("MemActiveSlot", GUI_MemActiveSlot);
    // STRING: BIONICLE 0x5d19fc
    list->NewQuery("GetStatusLegoCount", GUI_GetStatusLegoCount);
    // STRING: BIONICLE 0x5d19e8
    list->NewQuery("GetTotalLegoCount", GUI_GetTotalLegoCount);
    // STRING: BIONICLE 0x5d19d0
    list->NewQuery("GetStatusCanisterIcon", GUI_GetStatusCanisterIcon);
    // STRING: BIONICLE 0x5d19bc
    list->NewQuery("GetNewStatusLegoGot", GUI_GetNewStatusLegoGot);
    // STRING: BIONICLE 0x5d19a0
    list->NewQuery("GetStatusUnlockedCharacter", GUI_GetStatusUnlockedCharacter);
    // STRING: BIONICLE 0x5d1988
    list->NewQuery("GetStatusUnlockedMask", GUI_GetStatusUnlockedMask);
    // STRING: BIONICLE 0x5d196c
    list->NewQuery("GetStatusUnlockedAchievment", GUI_GetStatusUnlockedAchievment);
    // STRING: BIONICLE 0x5d1954
    list->NewQuery("GetStatusUnlockedLevel", GUI_GetStatusUnlockedLevel);
    // STRING: BIONICLE 0x5d1944
    list->NewQuery("GetStatusLevel", GUI_GetStatusLevel);
    // STRING: BIONICLE 0x5d192c
    list->NewQuery("GetStatusUnlockedPiraka", GUI_GetStatusUnlockedPiraka);
    // STRING: BIONICLE 0x5d191c
    list->NewQuery("GetHint_Current", GUI_GetHintCurrent);
    // STRING: BIONICLE 0x5d190c
    list->NewQuery("GetNumHelpLines", GUI_GetNumHelpLines);
    // STRING: BIONICLE 0x5d18fc
    list->NewQuery("GetDialogText", GUI_GetDialogText);
    // STRING: BIONICLE 0x5d18ec
    list->NewQuery("GetDialogText2", GUI_GetDialogText2);
    // STRING: BIONICLE 0x5d18dc
    list->NewQuery("GetDialogText3", GUI_GetDialogText3);
    // STRING: BIONICLE 0x5d18cc
    list->NewQuery("GetDialogText4", GUI_GetDialogText4);
    // STRING: BIONICLE 0x5d18bc
    list->NewQuery("GetDialogButton", GUI_GetDialogButton);
    // STRING: BIONICLE 0x5d18b0
    list->NewQuery("GetToaStyle", GUI_GetToaStyle);
    // STRING: BIONICLE 0x5d18a4
    list->NewQuery("GetNameMask", GUI_GetNameAchieve);
    // STRING: BIONICLE 0x5d1898
    list->NewQuery("GetNameChar", GUI_GetNameChar);
    // STRING: BIONICLE 0x5d1888
    list->NewQuery("GetNameAchieve", GUI_GetNameAchieve);
    // STRING: BIONICLE 0x5d1874
    list->NewQuery("GetLevelToUnlock", GUI_GetLevelToUnlock);
    // STRING: BIONICLE 0x5d1864
    list->NewQuery("GetShelfName", GUI_GetShelfName);
    // STRING: BIONICLE 0x5d1854
    list->NewQuery("ConfirmShopBuy", GUI_ConfirmShopBuy);
    // STRING: BIONICLE 0x5d183c
    list->NewQuery("ConfirmShopUpgradeBuy", GUI_ConfirmShopUpgradeBuy);
    // STRING: BIONICLE 0x5d182c
    list->NewQuery("GetCheatText", GUI_GetCheatText);
    // STRING: BIONICLE 0x5d181c
    list->NewQuery("GetCheatText2", GUI_GetCheatText2);
    // STRING: BIONICLE 0x5d180c
    list->NewQuery("GetCheatName", GUI_GetCheatName);
    // STRING: BIONICLE 0x5d17f8
    list->NewQuery("GetBoughtHintText", GUI_GetBoughtCheatText);
    // STRING: BIONICLE 0x5d17e8
    list->NewQuery("DrawBoughtHint", GUI_DrawBoughtHint);
    // STRING: BIONICLE 0x5d17dc
    list->NewQuery("GetToaName", GUI_GetToaName);
    // STRING: BIONICLE 0x5d17c8
    list->NewQuery("GetToaWeaponLevel", GUI_GetToaWeaponLevel);
    // STRING: BIONICLE 0x5d17b0
    list->NewQuery("GetToaWeaponLevelPrice", GUI_GetToaWeaponLevelPrice);
    // STRING: BIONICLE 0x5d179c
    list->NewQuery("GetToaAbilityLevel", GUI_GetToaAbilityLevel);
    // STRING: BIONICLE 0x5d1784
    list->NewQuery("GetToaAbilityLevelPrice", GUI_GetToaAbilityLevelPrice);
    // STRING: BIONICLE 0x5d1770
    list->NewQuery("GetToaArmourLevel", GUI_GetToaArmourLevel);
    // STRING: BIONICLE 0x5d1758
    list->NewQuery("GetToaArmourLevelPrice", GUI_GetToaArmourLevelPrice);
    // STRING: BIONICLE 0x5d1748
    list->NewQuery("GetShopUnlocked", GUI_GetShopUnlocked);
    // STRING: BIONICLE 0x5d1738
    list->NewQuery("GetSFXVolume", GUI_GetSFXVolume);
    // STRING: BIONICLE 0x5d1728
    list->NewQuery("GetMusicVolume", GUI_GetMusicVolume);
    // STRING: BIONICLE 0x5d1718
    list->NewQuery("GetMotionBlur", GUI_GetMotionBlur);
    // STRING: BIONICLE 0x5d1710
    list->NewQuery("GetAdof", GUI_GetAdof);
    // STRING: BIONICLE 0x5d1700
    list->NewQuery("GetScreenPos", GUI_GetScreenPos);
    // STRING: BIONICLE 0x5d16f0
    list->NewQuery("GetWidescreen", GUI_GetWidescreen);
    // STRING: BIONICLE 0x5d16e0
    list->NewQuery("GetVibration", GUI_GetVibration);
    // STRING: BIONICLE 0x5d16d4
    list->NewQuery("GetJonMode", GUI_GetJonMode);
    // STRING: BIONICLE 0x5d16c4
    list->NewQuery("GetResolution", GUI_GetResolution);
    // STRING: BIONICLE 0x5d16b0
    list->NewQuery("GetShaderVersion", GUI_GetShaderVersion);
    // STRING: BIONICLE 0x5d16a4
    list->NewQuery("GetHiDef", GUI_GetHiDef);
    // STRING: BIONICLE 0x5d1694
    list->NewQuery("GetPCBrightness", GUI_GetPCBrightness);
    // STRING: BIONICLE 0x5d1688
    list->NewQuery("GetPCGamma", GUI_GetPCGamma);
    // STRING: BIONICLE 0x5d1678
    list->NewQuery("GetAntialias", GUI_GetAntialias);
    // STRING: BIONICLE 0x5d166c
    list->NewQuery("GetBloom", (GUIQUERYFN *)NuEmptyFolded);
    // STRING: BIONICLE 0x5d1660
    list->NewQuery("GetKeyName", GUI_GetKeyName);
    // STRING: BIONICLE 0x5d1650
    list->NewQuery("PredefControls", GUI_PredefControls);
    // STRING: BIONICLE 0x5d1640
    list->NewQuery("GetMouseSensTxt", GUI_GetMouseSensTxt);
    // STRING: BIONICLE 0x5d1630
    list->NewQuery("GetInvertText", GUI_GetInvertText);
    // STRING: BIONICLE 0x5d1620
    list->NewQuery("GetCurRoomName", GUI_GetCurRoomName);
    // STRING: BIONICLE 0x5d1614
    list->NewQuery("GetBossDesc", GUI_GetBossDesc);
    // STRING: BIONICLE 0x5d160c
    list->NewQuery("NavInst", GUI_GetNavInst);
    list->NewQuery("ShopHelp", GUI_GetShopHelp);
    // STRING: BIONICLE 0x5d15f8
    list->NewQuery("SelectedZoneName", GUI_GetSelectedZoneName);
    // STRING: BIONICLE 0x5d15e4
    list->NewQuery("SelectedLevelName", GUI_GetSelectedLevelName);
    // STRING: BIONICLE 0x5d15d8
    list->NewQuery("LevelSelPos", GUI_LevelSelPos);
    // STRING: BIONICLE 0x5d15c8
    list->NewQuery("GetRackColour", (GUIQUERYFN *)GUI_GetRackColour);
    // STRING: BIONICLE 0x5d15b8
    list->NewQuery("GetRackColour1", (GUIQUERYFN *)GUI_GetRackColour1);
    // STRING: BIONICLE 0x5d15a8
    list->NewQuery("GetRackColour2", (GUIQUERYFN *)GUI_GetRackColour2);
    // STRING: BIONICLE 0x5d1590
    list->NewQuery("GetWeaponUpgradeText", GUI_GetWeaponUpgradeText);
    // STRING: BIONICLE 0x5d1578
    list->NewQuery("GetAbilityUpgradeText", GUI_GetAbilityUpgradeText);
    // STRING: BIONICLE 0x5d1560
    list->NewQuery("GetHealthUpgradeText", GUI_GetHealthUpgradeText);
    // STRING: BIONICLE 0x5d1550
    list->NewQuery("PulsateHealth", (GUIQUERYFN *)GUI_PulsateHealth);
    // STRING: BIONICLE 0x5d1540
    list->NewQuery("PulsateAbility", (GUIQUERYFN *)GUI_PulsateAbility);
    // STRING: BIONICLE 0x5d1530
    list->NewQuery("PulsateWeapon", (GUIQUERYFN *)GUI_PulsateWeapon);
    // STRING: BIONICLE 0x5d151c
    list->NewQuery("GetHWasherColour", GUI_GetHWasherColour);
    // STRING: BIONICLE 0x5d1508
    list->NewQuery("GetAWasherColour", GUI_GetAWasherColour);
    // STRING: BIONICLE 0x5d14f4
    list->NewQuery("GetWWasherColour", GUI_GetWWasherColour);
    // STRING: BIONICLE 0x5d14e4
    list->NewQuery("GameProgress", GUI_GameProgress);
    // STRING: BIONICLE 0x5d14d0
    list->NewQuery("GetCustomFadeAlpha", GUI_GetCustomFadeAlpha);
    // STRING: BIONICLE 0x5d14b4
    list->NewQuery("GetLevelIntroNameFadeAlpha", GUI_GetLevelIntroNameFadeAlpha);
    // STRING: BIONICLE 0x5d149c
    list->NewQuery("GetPauseTextFadeAlpha", GUI_GetPauseTextFadeAlpha);
    // STRING: BIONICLE 0x5d1484
    list->NewQuery("GetVerticalFadeAlpha", GUI_GetVerticalFadeAlpha);
    // STRING: BIONICLE 0x5d146c
    list->NewQuery("GetStartTextFadeAlpha", GUI_GetStartTextFadeAlpha);
    // STRING: BIONICLE 0x5d145c
    list->NewQuery("GetSpinnerAngle", GUI_GetSpinnerAngle);
    // STRING: BIONICLE 0x5d144c
    list->NewQuery("GetCreditScroll", GUI_GetCreditScroll);
    // STRING: BIONICLE 0x5d143c
    list->NewQuery("GetCreditCount", GUI_GetCreditCount);
    // STRING: BIONICLE 0x5d142c
    list->NewQuery("GetCreditLine", GUI_GetCreditLine);
    // STRING: BIONICLE 0x5d141c
    list->NewQuery("GetCreditStyle", GUI_GetCreditStyle);
    // STRING: BIONICLE 0x5d140c
    list->NewQuery("GetLevelInfo", GUI_GetLevelInfo);
    // STRING: BIONICLE 0x5d1400
    list->NewQuery("MemCardText", GUI_MemCardText);
    // STRING: BIONICLE 0x5d13f0
    list->NewQuery("PRESSSTARTCB", GUI_PressStartCB);
    list->NewQuery("AI_PRINT", GUI_AI_PRINT);
    // STRING: BIONICLE 0x5d13d4
    list->NewQuery("GetStatusUnlockedPiraka3dA", GUI_GetPirakaUnlock3dA);
    // STRING: BIONICLE 0x5d13b8
    list->NewQuery("GetStatusUnlockedPiraka3dB", GUI_GetPirakaUnlock3dB);
    // STRING: BIONICLE 0x5d139c
    list->NewQuery("GetStatusUnlockedPiraka3dC", GUI_GetPirakaUnlock3dC);
    // STRING: BIONICLE 0x5d138c
    list->NewQuery("SlotSelected", GUI_SlotSelected);
    // STRING: BIONICLE 0x5d137c
    list->NewQuery("GetAlphaFromMid", GUI_GetAlphaFromMid);
    // STRING: BIONICLE 0x5d1368
    list->NewQuery("GetAlphaFromMid2", GUI_GetAlphaFromMid2);
    // STRING: BIONICLE 0x5d1354
    list->NewQuery("SilvCansTextAlpha", GUI_SilvCansTextAlpha);
    // STRING: BIONICLE 0x5d1344
    list->NewQuery("NewNumSilvCans", GUI_GetNewNumSilvCans);
    // STRING: BIONICLE 0x5d1334
    list->NewQuery("NewNumGoldCans", GUI_GetNewNumGoldCans);
    // STRING: BIONICLE 0x5d1324
    list->NewQuery("GetChangeToaKey", GUI_GetChangeToaKey);
    // STRING: BIONICLE 0x5d1318
    list->NewQuery("GetConstKey", GUI_GetConstKey);
    // STRING: BIONICLE 0x5d130c
    list->NewQuery("GetShootKey", GUI_GetShootKey);
    // STRING: BIONICLE 0x5c906c
    ContinueText = NuStringTableGetByName("CONTINUE");
    // STRING: BIONICLE 0x5d1304
    QuitText = NuStringTableGetByName("QUIT");
    // STRING: BIONICLE 0x5d12fc
    PausedText = NuStringTableGetByName("PAUSED");
}

/* Registers the game's actions (what buttons do), and the prescan callback for the text control codes. */
// FUNCTION: BIONICLE 0x464360
void GUI_AddGameSpecificActions(GUIMaker *pGUIMaker) {
    GUIActionList *list = &pGUIMaker->actions;

    // STRING: BIONICLE 0x5d25cc
    list->NewAction("ResumeGame", GUI_ResumeGame);
    // STRING: BIONICLE 0x5d25bc
    list->NewAction("StartButtonOnly", GUI_StartButtonOnly);
    // STRING: BIONICLE 0x5d25b0
    list->NewAction("StartLevel", GUI_StartLevel);
    // STRING: BIONICLE 0x5d25a4
    list->NewAction("QuitLevel", GUI_QuitLevel);
    // STRING: BIONICLE 0x5d2594
    list->NewAction("ChangeLevVortex", GUI_ChangeLevVortex);
    // STRING: BIONICLE 0x5d2588
    list->NewAction("QuitGame", GUI_QuitGame);
    // STRING: BIONICLE 0x5d2578
    list->NewAction("PickupBossMask", GUI_PickupBossMask);
    // STRING: BIONICLE 0x5d2570
    list->NewAction("NewGame", GUI_NewGame);
    // STRING: BIONICLE 0x5d2564
    list->NewAction("LoadGame", GUI_LoadGame);
    // STRING: BIONICLE 0x5d2558
    list->NewAction("PlayCredits", GUI_PlayCredits);
    // STRING: BIONICLE 0x5d254c
    list->NewAction("PlayTrailer", GUI_PlayTrailer);
    // STRING: BIONICLE 0x5d253c
    list->NewAction("RestartLevel", GUI_RestartLevel);
    // STRING: BIONICLE 0x5d2528
    list->NewAction("ResetToCheckPoint", GUI_ResetToCheckPoint);
    // STRING: BIONICLE 0x5d2518
    list->NewAction("StartCheatLevel", GUI_StartCheatLevel);
    // STRING: BIONICLE 0x5d2504
    list->NewAction("CallSystemOptions", GUI_CallSystemOptions);
    // STRING: BIONICLE 0x5d24f4
    list->NewAction("CallLoadProfile", GUI_CallLoadProfile);
    // STRING: BIONICLE 0x5d24e8
    list->NewAction("QuitGamePC", GUI_QuitGamePC);
    // STRING: BIONICLE 0x5d24cc
    list->NewAction("TargetHealthDeathSentence", GUI_VorticesDeathSentence);
    // STRING: BIONICLE 0x5d24b4
    list->NewAction("VorticesDeathSentence", GUI_VorticesDeathSentence);
    // STRING: BIONICLE 0x5d24a4
    list->NewAction("ToggleGenFlag", GUI_ToggleGenFlag);
    // STRING: BIONICLE 0x5d2494
    list->NewAction("ToggleGodMode", GUI_ToggleGodMode);
    // STRING: BIONICLE 0x5d2488
    list->NewAction("GiveAllToa", GUI_GiveAllToa);
    // STRING: BIONICLE 0x5d2474
    list->NewAction("JumpToCheckpoint", GUI_JumpToCheckpoint);
    // STRING: BIONICLE 0x5d2464
    list->NewAction("StoreOptions", GUI_StoreOptions);
    // STRING: BIONICLE 0x5d2454
    list->NewAction("RecoverOptions", GUI_RecoverOptions);
    // STRING: BIONICLE 0x5d2444
    list->NewAction("StoreOptions1", GUI_StoreOptions1);
    // STRING: BIONICLE 0x5d2434
    list->NewAction("RecoverOptions1", GUI_RecoverOptions1);
    // STRING: BIONICLE 0x5d2420
    list->NewAction("HighlightCurrentToa", GUI_HighlightCurrentToa);
    // STRING: BIONICLE 0x5d2410
    list->NewAction("DrawHealthIcon", GUI_DrawHealthIcon);
    // STRING: BIONICLE 0x5d23fc
    list->NewAction("DrawBossHealthIcon", GUI_DrawBossHealthIcon);
    // STRING: BIONICLE 0x5d23e8
    list->NewAction("DrawBossMaskIcon", GUI_DrawBossMaskIcon);
    // STRING: BIONICLE 0x5d23d8
    list->NewAction("DrawMaskIcons", GUI_DrawMaskIcons);
    // STRING: BIONICLE 0x5d23cc
    list->NewAction("DrawMaskBar", GUI_DrawMaskBar);
    // STRING: BIONICLE 0x5d23bc
    list->NewAction("DrawHealthBar", GUI_DrawHealthBar);
    // STRING: BIONICLE 0x5d23ac
    list->NewAction("TintDeathDraw", GUI_TintDeathDraw);
    // STRING: BIONICLE 0x5d23a0
    list->NewAction("DrawRadar", GUI_DrawRadar);
    // STRING: BIONICLE 0x5d238c
    list->NewAction("DrawVorticesCount", GUI_DrawVorticesCount);
    // STRING: BIONICLE 0x5d237c
    list->NewAction("DrawZamorSphere", GUI_DrawZamorSphere);
    // STRING: BIONICLE 0x5d2364
    list->NewAction("DrawZamorSphereStatus", GUI_DrawZamorSphereStatus);
    // STRING: BIONICLE 0x5d2358
    list->NewAction("WordWrap", GUI_WordWrap);
    // STRING: BIONICLE 0x5d234c
    list->NewAction("MaskBounce", GUI_DrawMaskBounce);
    // STRING: BIONICLE 0x5d2340
    list->NewAction("DrawHitZone", GUI_DrawHitZone);
    // STRING: BIONICLE 0x5d2330
    list->NewAction("DrawTempIcon", GUI_DrawTempIcon);
    // STRING: BIONICLE 0x5d2320
    list->NewAction("DrawTempNeedle", GUI_DrawTempNeedle);
    // STRING: BIONICLE 0x5d230c
    list->NewAction("DrawCharacterSelect", GUI_DrawCharacterSelect);
    // STRING: BIONICLE 0x5d22fc
    list->NewAction("DrawCurSelImage", GUI_DrawCurSelImage);
    // STRING: BIONICLE 0x5d22ec
    list->NewAction("DrawCannister", GUI_DrawCannister);
    // STRING: BIONICLE 0x5d22d8
    list->NewAction("UpdateCanisterPulse", GUI_UpdateCanisterPulse);
    // STRING: BIONICLE 0x5d22c8
    list->NewAction("GetTextureNow", GUI_GetTextureNow);
    // STRING: BIONICLE 0x5d22b8
    list->NewAction("GetTextureNow1", GUI_GetTextureNow1);
    // STRING: BIONICLE 0x5d22ac
    list->NewAction("CycleElect", GUI_CycleElect);
    // STRING: BIONICLE 0x5d22a0
    list->NewAction("LaserMenu", GUI_LaserMenu);
    // STRING: BIONICLE 0x5d2290
    list->NewAction("DrawGoldModeBar", GUI_DrawGoldModeBar);
    // STRING: BIONICLE 0x5d2278
    list->NewAction("StashPauseTextLength", GUI_StashPauseTextLength);
    // STRING: BIONICLE 0x5d2268
    list->NewAction("GetCurrentRes", GUI_GetCurrentRes);
    // STRING: BIONICLE 0x5d2254
    list->NewAction("GetCurrentSFXVol", GUI_GetCurrentSFXVol);
    // STRING: BIONICLE 0x5d2244
    list->NewAction("SFXVolProcess", GUI_SFXVolProcess);
    // STRING: BIONICLE 0x5d2230
    list->NewAction("GetCurrentMusicVol", GUI_GetCurrentMusicVol);
    // STRING: BIONICLE 0x5d2218
    list->NewAction("GetCurrentMotionBlur", GUI_GetCurrentMotionBlur);
    // STRING: BIONICLE 0x5d2208
    list->NewAction("GetCurrentAdof", GUI_GetCurrentAdof);
    // STRING: BIONICLE 0x5d21f0
    list->NewAction("GetCurrentScreenPosX", GUI_GetCurrentScreenPosX);
    // STRING: BIONICLE 0x5d21d8
    list->NewAction("GetCurrentScreenPosY", GUI_GetCurrentScreenPosY);
    // STRING: BIONICLE 0x5d21c4
    list->NewAction("GetCurrentInvert", GUI_GetCurrentInvert);
    // STRING: BIONICLE 0x5d21b0
    list->NewAction("GetCurrentVibration", GUI_GetCurrentVibration);
    // STRING: BIONICLE 0x5d2198
    list->NewAction("GetCurrentWidescreen", GUI_GetCurrentWidescreen);
    // STRING: BIONICLE 0x5d2188
    list->NewAction("MusicVolProcess", GUI_MusicVolProcess);
    // STRING: BIONICLE 0x5d2174
    list->NewAction("MotionBlurProcess", GUI_MotionBlurProcess);
    // STRING: BIONICLE 0x5d2168
    list->NewAction("AdofProcess", GUI_AdofProcess);
    // STRING: BIONICLE 0x5d2154
    list->NewAction("ScreenPosProcessX", GUI_ScreenPosProcessX);
    // STRING: BIONICLE 0x5d2140
    list->NewAction("ScreenPosProcessY", GUI_ScreenPosProcessY);
    // STRING: BIONICLE 0x5d2134
    list->NewAction("FlashWindow", GUI_FlashWindow);
    // STRING: BIONICLE 0x5d2124
    list->NewAction("PulseFlameHands", GUI_PulseFlameHands);
    // STRING: BIONICLE 0x5d2114
    list->NewAction("DrawTextTicker", GUI_DrawTextTicker);
    // STRING: BIONICLE 0x5d2108
    list->NewAction("DrawMaskCan", GUI_DrawMaskCan);
    // STRING: BIONICLE 0x5d20f8
    list->NewAction("DrawLegoSpinner", GUI_DrawLegoSpinner);
    // STRING: BIONICLE 0x5d20ec
    list->NewAction("ShopConfirm", GUI_ShopConfirm);
    // STRING: BIONICLE 0x5d20dc
    list->NewAction("ActivateConfirm", GUI_ActivateConfirm);
    // STRING: BIONICLE 0x5d20c8
    list->NewAction("DrawToaUpgradeBar", GUI_DrawToaUpgradeBar);
    // STRING: BIONICLE 0x5d20b8
    list->NewAction("ChangeVolume", (GUIACTIONFN *)NuEmptyFolded);
    // STRING: BIONICLE 0x5d20a8
    list->NewAction("ToggleVibration", GUI_ToggleVibration);
    // STRING: BIONICLE 0x5d2094
    list->NewAction("ToggleWidescreen", GUI_ToggleWidescreen);
    // STRING: BIONICLE 0x5d2084
    list->NewAction("ToggleInvert", GUI_ToggleInvert);
    // STRING: BIONICLE 0x5d2074
    list->NewAction("ToggleJonMode", GUI_ToggleJonMode);
    // STRING: BIONICLE 0x5d2060
    list->NewAction("CharWallPipLinkUp", GUI_CharWallPipLinkUp);
    // STRING: BIONICLE 0x5d204c
    list->NewAction("UpgradeToaPipLinkUp", GUI_UpgradeToaPipLinkUp);
    // STRING: BIONICLE 0x5d2040
    list->NewAction("MoveLvlSel", GUI_MoveLvlSel);
    // STRING: BIONICLE 0x5d2028
    list->NewAction("ProcessSilverCanChris", GUI_ProcessSilverCanChris);
    // STRING: BIONICLE 0x5d2014
    list->NewAction("ProcessGoldCanChris", GUI_ProcessGoldCanChris);
    // STRING: BIONICLE 0x5d2000
    list->NewAction("ProcessLevelChar", GUI_ProcessLevelChar);
    // STRING: BIONICLE 0x5d1fec
    list->NewAction("DrawSilverCanChris", GUI_DrawSilverCanChris);
    // STRING: BIONICLE 0x5d1fd8
    list->NewAction("DrawGoldCanChris", GUI_DrawGoldCanChris);
    // STRING: BIONICLE 0x5d1fc8
    list->NewAction("DrawLevelChar", GUI_DrawLevelChar);
    // STRING: BIONICLE 0x5d1fb0
    list->NewAction("InitNewCannistersSilv", GUI_InitNewCannistersSilv);
    // STRING: BIONICLE 0x5d1f98
    list->NewAction("InitNewCannistersGold", GUI_InitNewCannistersGold);
    // STRING: BIONICLE 0x5d1f8c
    list->NewAction("AdjustRes", GUI_AdjustRes);
    // STRING: BIONICLE 0x5d1f80
    list->NewAction("ChangeKey", GUI_ChangeKey);
    // STRING: BIONICLE 0x5d1f70
    list->NewAction("WaitForKeyPress", GUI_WaitForKeyPress);
    // STRING: BIONICLE 0x5d1f64
    list->NewAction("SetHiDef", GUI_SetHiDef);
    // STRING: BIONICLE 0x5d1f58
    list->NewAction("GetCurHiRes", GUI_GetCurHiRes);
    // STRING: BIONICLE 0x5d1f48
    list->NewAction("ResetToDefault", GUI_ResetToDefault);
    // STRING: BIONICLE 0x5d1f38
    list->NewAction("AcceptControls", GUI_AcceptControls);
    // STRING: BIONICLE 0x5d1f28
    list->NewAction("CancelControls", (GUIACTIONFN *)NuEmptyFolded);
    // STRING: BIONICLE 0x5d1f18
    list->NewAction("NewControlSetup", GUI_changeSFXVolume);
    // STRING: BIONICLE 0x5d1f04
    list->NewAction("ChangeControlDevice", GUI_ChangeControlDevice);
    // STRING: BIONICLE 0x5d1ef4
    list->NewAction("GetCurShader", GUI_GetCurShader);
    // STRING: BIONICLE 0x5d1ee8
    list->NewAction("GetCurAA", GUI_GetCurAA);
    // STRING: BIONICLE 0x5d1ee0
    list->NewAction("SetAA", GUI_SetAA);
    // STRING: BIONICLE 0x5d1ed0
    list->NewAction("GetCurBright", GUI_GetCurBright);
    // STRING: BIONICLE 0x5d1ec4
    list->NewAction("GetCurGamma", GUI_GetCurGamma);
    // STRING: BIONICLE 0x5d1eb4
    list->NewAction("SaveVidOptions", GUI_SaveVidOptions);
    // STRING: BIONICLE 0x5d1ea0
    list->NewAction("SaveAudioOptions", GUI_SaveAudioOptions);
    list->NewAction("ResetChanges", GUI_ResetChanges);
    // STRING: BIONICLE 0x5d1e94
    list->NewAction("SetShader", GUI_SetShader);
    // STRING: BIONICLE 0x5d1e88
    list->NewAction("SetGamma", GUI_SetGamma);
    // STRING: BIONICLE 0x5d1e78
    list->NewAction("SetBrightness", GUI_SetBrightness);
    // STRING: BIONICLE 0x5d1e68
    list->NewAction("changeSFXVolume", GUI_changeSFXVolume);
    // STRING: BIONICLE 0x5d1e58
    list->NewAction("ChangeMouseSens", GUI_ChangeMouseSens);
    // STRING: BIONICLE 0x5d1e44
    list->NewAction("GetCurMouseSense", GUI_GetCurMouseSense);
    // STRING: BIONICLE 0x5d1e30
    list->NewAction("GetCurMouseInvert", GUI_GetCurMouseInvert);
    // STRING: BIONICLE 0x5d1e20
    list->NewAction("ChangeInvertY", GUI_ChangeInvertY);
    // STRING: BIONICLE 0x5d1e10
    list->NewAction("AdjustScreenPos", GUI_AdjustScreenPos);
    // STRING: BIONICLE 0x5d1dfc
    list->NewAction("ProcessStatusScr", GUI_ProcessStatusScr);
    // STRING: BIONICLE 0x5d1dec
    list->NewAction("MoveCogsWeapon", GUI_MoveCogsWeapon);
    // STRING: BIONICLE 0x5d1ddc
    list->NewAction("MoveCogsAbility", GUI_MoveCogsAbility);
    // STRING: BIONICLE 0x5d1dcc
    list->NewAction("MoveCogsHealth", GUI_MoveCogsHealth);
    // STRING: BIONICLE 0x5d1dbc
    list->NewAction("ResetPulseAngle", GUI_ResetPulseAngle);
    // STRING: BIONICLE 0x5d1da8
    list->NewAction("BluntPulsateAlpha", GUI_BluntPulsateAlpha);
    // STRING: BIONICLE 0x5d1d98
    list->NewAction("StatusMaskIcon", GUI_StatusMaskIcon);
    // STRING: BIONICLE 0x5d1d88
    list->NewAction("StatusCharIcon", GUI_StatusCharIcon);
    // STRING: BIONICLE 0x5d1d78
    list->NewAction("FrontEndZoneSel", GUI_SetFlag8f);
    // STRING: BIONICLE 0x5d1d64
    list->NewAction("SelectLanguage360", GUI_SelectLanguage360);
    // STRING: BIONICLE 0x5d1d54
    list->NewAction("NoteBarPosition", GUI_NoteBarPosition);
    // STRING: BIONICLE 0x5d1d48
    list->NewAction("MoveToBar", GUI_MoveToBar);
    // STRING: BIONICLE 0x5d1d38
    list->NewAction("ResetProfiles", (GUIACTIONFN *)NuEmptyFolded);
    pGUIMaker->m_PreScanCallback = GUI_ControlCodeHandler;
}
