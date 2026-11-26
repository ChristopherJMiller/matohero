#include "GuiGame.h"
#include "gamesys.h"
#include "lev.h"
#include "profile.h"
#include "player.h"
#include "pickup.h"
#include "frontend.h"
#include "levelmgr.h"
#include "support.h"
#include "soundmgr.h"
#include "gui/guimaker/guimaker.h"

extern "C" {
#include <stdio.h>
#include <stdlib.h>
#include "nulang.h"
#include "nustring.h"
#include "gamelib/audio.h"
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

// GLOBAL: BIONICLE 0x6506dc
static int ScreenX;

// GLOBAL: BIONICLE 0x6506e0
static int ScreenY;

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
