#include "GuiGame.h"
#include "gamesys.h"
#include "lev.h"
#include "profile.h"
#include "player.h"
#include "frontend.h"
#include "levelmgr.h"
#include "download.h"
#include "support.h"
#include "gui/guimaker/guimaker.h"

extern "C" {
#include <stdio.h>
#include <stdlib.h>
#include "nulang.h"
#include "nustring.h"
#include "nupad.h"
#include "nufloat.h"
}
#include <math.h>

/* game/GuiGame.cpp (PS2: Bionicle.ps2/GuiGame.cpp), part 2: PC 0x460050 on, to the end of the
 * object (GUI_AddGameSpecificActions, 0x464360). Mostly PC-only text queries (settings, controls),
 * the HUD and the tables that register the callbacks. Kept in its own file until merged with
 * part 1 (GuiGame.cpp, below 0x460000). */

/* Placeholder globals of other game files. */
extern int *DAT_0064dc44;
extern int DAT_00648c40;
extern float DAT_0064dfd0;
extern FPSPlayer *DAT_00652cbc;
extern LevelManager *DAT_006517c0;
extern char *DAT_006509b8;
#define TheFrontEnd ((FrontEnd *)DAT_0064dc44)
#define CreditsData ((char *)DAT_00648c40)

extern "C" char *PcInput_GetCtrlInputString(int port, int index, int shared);
extern "C" void PcInput_CopyBindings(int port, int to_shared);
extern "C" int PcInput_PortIsKeyboard(int pad);
extern "C" void PCSetGamma(float gamma, float brightness);
/* The pad's input port (NuPadGetFirstActivePad's body, which ignores its argument). */
#define PcInput_GetPadPort ((int (*)(int))NuPadGetFirstActivePad)

/* The PC's video settings: gamma and brightness are slider positions (the gamma ramp is built
 * from them), the control method is 0 keyboard, 2 gamepad... */
// GLOBAL: BIONICLE 0x603e40
float PcGamma = 6.0f;

// GLOBAL: BIONICLE 0x603e48
float PcBrightness = 6.0f;

// GLOBAL: BIONICLE 0x603e54
int PcControlMethod = 2;

/* The spinner's speed (degrees per second) and the range the vertical fade covers. */
// GLOBAL: BIONICLE 0x603ea8
float GuiSpinSpeed = 360.0f;

// GLOBAL: BIONICLE 0x603eac
float GuiVerticalFadeRange = 100.0f;

/* Which control method the last query saw. */
// GLOBAL: BIONICLE 0x6507f8
static int LastControlMethod;

/* The hint text's fade-in, and how many lines of help text there are. */
// GLOBAL: BIONICLE 0x650850
static float HintFade;

// GLOBAL: BIONICLE 0x65084c
static int NumHelpLines;

/* The start text's fade. */
// GLOBAL: BIONICLE 0x650854
static float StartTextFade;

/* The level name the level select shows. */
// GLOBAL: BIONICLE 0x650924
static NUWCHAR *SelectedLevelName;

/* Which controls are taken (the PC's key list). */
extern char DAT_006507d9[23];
/* The canister counts the pause and status screens show: collected so far and in the level. */
extern int NewSilvCans;
extern int TotalSilvCans;
extern int NewGoldCans;
extern int TotalGoldCans;
extern int NewLegoAlphaOn;
extern int AI_PRINT_INDEX;
extern float AI_PRINT_TIMER;
extern int LastDeadCount;

extern float DAT_0065173c;
extern "C" float NuTrigTable[32768];
extern float CALCPOW_0_25f;
extern float FRAMETIME;

void GUI_SPrintInt(NUWCHAR *txt, int num);

/* GUIMaker::GetTempTextBuffer, inlined by the original in a few of the queries below. */
static __forceinline NUWCHAR *TempText(GUIMaker *gui) {
    gui->m_TextBuffer[gui->m_TextBufferFree % 42][0] = 0;
    return gui->m_TextBuffer[gui->m_TextBufferFree++ % 42];
}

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
        PcBrightness = (float)button->slider_value;
        PCSetGamma(2.0f - (PcGamma * 0.1f + 0.5f), PcBrightness * 0.2f);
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
            PcGamma = (float)button->slider_value;
            // STRING: BIONICLE 0x5d1090
            NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("PCGAMMA"));
            GUI_SPrintInt(num, (int)PcGamma);
            PCSetGamma(2.0f - (PcGamma * 0.1f + 0.5f), PcBrightness * 0.2f);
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
        if (TheFrontEnd->MapRoom.ChosenLevelIndx < 0) {
            goto done;
        }
        sprintf(text, "Level_%s", Game.LevelsAvailable->LevelName[TheFrontEnd->MapRoom.ChosenLevelIndx]);
    } else {
        sprintf(text, "Level_%s", Game.LevelsAvailable->LevelName[Game.LevelsAvailable->CurrentLevelSlot]);
    }
    SelectedLevelName = NuStringTableGetByName(text);
done:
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
        case 4:
            if (param == 0) {
                // STRING: BIONICLE 0x5d112c
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_SELECT"));
            } else if (param == 1) {
                // STRING: BIONICLE 0x5d1104
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_EXITNEW"));
            }
            break;
        case 7:
            if (param == 0) {
                if (TheFrontEnd->ShopRoom.FindActiveUpgrade() == -1) {
                    // STRING: BIONICLE 0x5d1118
                    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_XBACKUP"));
                } else {
                    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_SELECT"));
                }
            } else if (param == 1) {
                // STRING: BIONICLE 0x5d113c
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_BACKUP"));
            }
            break;
        case 9:
            if (param == 0) {
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_SELECT"));
            } else if (param == 1) {
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_BACKUP"));
            }
            break;
        case 10:
            if (param == 0) {
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_XBACKUP"));
            } else if (param == 1) {
                NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOPHELP_BACKUP"));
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
        if (LastControlMethod != method) {
            PcInput_CopyBindings(PcInput_GetPadPort(0), 1);
        }
        // STRING: BIONICLE 0x5d1184
        theGuiMaker->ActivateWindow("UserControls", method == 2);
        LastControlMethod = method;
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
            sprintf(text, "%s%i", *(char **)(DAT_006509b8 + 0x1a0), depth + 1);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
            if (frac < 1.0f) {
                caller->parent->parent->timeout = 0.0f;
            } else {
                caller->parent->parent->timeout = 0.5f;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x460c90
void GUI_GetNumHelpLines(GUIWindow *caller, void *destination, int param) {
    char text[64];
    int i;

    NumHelpLines = i = 0;
    do {
        i++;
        sprintf(text, "%s%i", *(char **)(DAT_006509b8 + 0x1a0), i);
        if (NuStringTableGetByName(text) == NULL) {
            *(int *)destination = NumHelpLines;
            return;
        }
        NumHelpLines++;
    } while (i < 7);
    *(int *)destination = NumHelpLines;
}

/* What a control is bound to, as text. The parent button's state shows whether the key can be
 * changed: keys the keyboard can't rebind are greyed out, a taken one is shown as such. */
// FUNCTION: BIONICLE 0x4602a0
void GUI_GetKeyName(GUIWindow *caller, void *destination, int param) {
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
            if (caller->parent->state == DSELECTED || (PcInput_PortIsKeyboard(0) == 0 && caller->parent->state == DISABLED)) {
                caller->parent->SetState(ENABLED);
            }
        }
        if (caller->state != 4 && caller->state != 5 && ctrl >= 0 && ctrl < 23) {
            if (DAT_006507d9[ctrl] != 0) {
                if (caller->parent != NULL) {
                    caller->parent->SetState((STATE)4);
                }
                caller->SetState((STATE)4);
            }
        }
        if (DAT_006507d9[ctrl] == 0 && caller->state == 4 && caller->parent != NULL) {
            caller->parent->SetState(ENABLED);
        }
        if (caller->parent != NULL) {
            caller->SetState(caller->parent->state);
        }
        NuUTF8ToUnicode(*(NUWCHAR **)destination, (NUWCHAR8 *)PcInput_GetCtrlInputString(PcInput_GetPadPort(0), ctrl, 1));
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
    *(float *)destination = CreditsData != NULL ? *(float *)(CreditsData + 0x18) : 0.0f;
}

// FUNCTION: BIONICLE 0x460e70
void GUI_GetCreditCount(GUIWindow *caller, void *destination, int param) {
    if (CreditsData != NULL) {
        *(int *)destination = *(int *)(CreditsData + 0x8c);
    } else {
        *(int *)destination = 0;
    }
}

// FUNCTION: BIONICLE 0x460ea0
void GUI_GetCreditLine(GUIWindow *caller, void *destination, int param) {
    int line;

    line = caller->GetDepthFromParent();
    if (CreditsData != NULL) {
        if (line < *(int *)(CreditsData + 8)) {
            *(char **)destination = (*(char ***)(CreditsData + 0x88))[line];
        } else {
            *(char **)destination = NULL;
        }
    } else {
        *(char **)destination = NULL;
    }
}

/* The unlock screen's text for the three Piraka (a name tied to what was just unlocked). */
// FUNCTION: BIONICLE 0x461390
void GUI_GetPirakaUnlock3dA(GUIWindow *caller, void *destination, int param) {
    char text[64];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = NULL;
        if (TheDownloadManager != NULL) {
            // STRING: BIONICLE 0x5d11bc
            sprintf(text, "NEWPIRAKAUNLOCKA%d", *(int *)((char *)TheDownloadManager + 0x20) - 5);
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
            sprintf(text, "NEWPIRAKAUNLOCKB%d", *(int *)((char *)TheDownloadManager + 0x20) - 5);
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
            sprintf(text, "NEWPIRAKAUNLOCKC%d", *(int *)((char *)TheDownloadManager + 0x20) - 5);
            *(NUWCHAR **)destination = NuStringTableGetByName(text);
            if (*(NUWCHAR **)destination != NULL) {
                return;
            }
        }
        *(NUWCHAR **)destination = theGuiMaker->GetTempTextBuffer();
        NuAsciiToUnicode(*(NUWCHAR **)destination, "");
    }
}

/* The collected/total canister counts as text (the text buffer's ring is inlined here). */
// FUNCTION: BIONICLE 0x461510
void GUI_GetNewNumSilvCans(GUIWindow *caller, void *destination, int param) {
    char text[12];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = TempText(theGuiMaker);
        sprintf(text, "%i/%i", NewSilvCans, TotalSilvCans);
        NuAsciiToUnicode(*(NUWCHAR **)destination, text);
    }
}

// FUNCTION: BIONICLE 0x4615b0
void GUI_GetNewNumGoldCans(GUIWindow *caller, void *destination, int param) {
    char text[12];

    if (theGuiMaker != NULL) {
        *(NUWCHAR **)destination = TempText(theGuiMaker);
        sprintf(text, "%i/%i", NewGoldCans, TotalGoldCans);
        NuAsciiToUnicode(*(NUWCHAR **)destination, text);
    }
}

/* "<action>:  <key>" for the three keys the controls screen shows. */
// FUNCTION: BIONICLE 0x461650
void GUI_GetChangeToaKey(GUIWindow *caller, void *destination, int param) {
    NUWCHAR sep[4];
    NUWCHAR key[68];

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    sep[0] = ':';
    sep[1] = ' ';
    sep[2] = ' ';
    sep[3] = 0;
    caller->bolt_on_text->DoPreScanForCode = 1;
    NuUTF8ToUnicode(key, (NUWCHAR8 *)PcInput_GetCtrlInputString(PcInput_GetPadPort(0), 2, 1));
    // STRING: BIONICLE 0x5d11f8
    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("CHANGETOA"));
    NuStrCatW(*(NUWCHAR **)destination, sep);
    NuStrCatW(*(NUWCHAR **)destination, key);
}

// FUNCTION: BIONICLE 0x461750
void GUI_GetConstKey(GUIWindow *caller, void *destination, int param) {
    NUWCHAR sep[4];
    NUWCHAR key[68];

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    sep[0] = ':';
    sep[1] = ' ';
    sep[2] = ' ';
    sep[3] = 0;
    caller->bolt_on_text->DoPreScanForCode = 1;
    NuUTF8ToUnicode(key, (NUWCHAR8 *)PcInput_GetCtrlInputString(PcInput_GetPadPort(0), 2, 1));
    // STRING: BIONICLE 0x5d1204
    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("CONSTRACT"));
    NuStrCatW(*(NUWCHAR **)destination, sep);
    NuStrCatW(*(NUWCHAR **)destination, key);
}

// FUNCTION: BIONICLE 0x461850
void GUI_GetShootKey(GUIWindow *caller, void *destination, int param) {
    NUWCHAR sep[4];
    NUWCHAR key[68];

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    sep[0] = ':';
    sep[1] = ' ';
    sep[2] = ' ';
    sep[3] = 0;
    caller->bolt_on_text->DoPreScanForCode = 1;
    NuUTF8ToUnicode(key, (NUWCHAR8 *)PcInput_GetCtrlInputString(PcInput_GetPadPort(0), 2, 1));
    // STRING: BIONICLE 0x5d1210
    NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("SHOOT"));
    NuStrCatW(*(NUWCHAR **)destination, sep);
    NuStrCatW(*(NUWCHAR **)destination, key);
}

// FUNCTION: BIONICLE 0x461950
void GUI_SlotSelected(GUIWindow *caller, void *destination, int param) {
    int slot;

    slot = TheProfile.GetMemCardSlot(caller);
    if (slot >= 0) {
        *(int *)destination = *(int *)(TheProfile.MemCardInfo[slot] + 0x2c) == 0;
    }
}

// FUNCTION: BIONICLE 0x461980
void GUI_SilvCansTextAlpha(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && caller != NULL) {
        if (TotalSilvCans != 0 && NewSilvCans < 5) {
            *(float *)destination = 1.0f;
        } else {
            *(float *)destination = 0.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x4619c0
void GUI_GetNewLegoAlpha(GUIWindow *caller, void *destination, int param) {
    if (theGuiMaker != NULL && caller != NULL) {
        if (NewLegoAlphaOn != 0) {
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
    NUWCHAR wtext[8];
    char text[132];

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    switch (AI_PRINT_INDEX) {
    case 1:
        // STRING: BIONICLE 0x5d1290
        *(NUWCHAR **)destination = NuStringTableGetByName("AI_PRINT1");
        break;
    case 2:
        text[0] = 0;
        // STRING: BIONICLE 0x5d1284
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("AI_PRINT2"));
        // STRING: BIONICLE 0x5d1244
        sprintf(text, " %i", LastDeadCount);
        NuAsciiToUnicode(wtext, text);
        NuStrCatW(*(NUWCHAR **)destination, wtext);
        break;
    case 3:
        // STRING: BIONICLE 0x5d1278
        *(NUWCHAR **)destination = NuStringTableGetByName("AI_PRINT3");
        break;
    case 4:
        // STRING: BIONICLE 0x5d126c
        *(NUWCHAR **)destination = NuStringTableGetByName("AI_PRINT4");
        break;
    case 5:
        if (AI_PRINT_TIMER > 0.0f) {
            // STRING: BIONICLE 0x5d1264
            sprintf(text, "%.01f", AI_PRINT_TIMER);
        } else {
            sprintf(text, "0.0");
        }
        NuAsciiToUnicode(*(NUWCHAR **)destination, text);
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
        if (line < *(int *)(CreditsData + 8)) {
            style = (*(int **)(CreditsData + 0x84))[line];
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

/* How far the window is from the middle of the list (1 at the start of the visible area, fading to 0). */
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
extern float MemSlotPulse;

/* The save slot screens' texts, by slot (the slot is found from the window): 0 the slot number,
 * 1 the profile's name, 2 its second line, 3 the completion percentage, 4 "MEM_SLOT" and the number,
 * 5 "complete", 6 "last saved", 7 the empty slot's text (pulsing). */
// FUNCTION: BIONICLE 0x461a10
void GUI_MemCardText(GUIWindow *caller, void *destination, int param) {
    char text[128];
    NUWCHAR wtext[128];
    int slot;
    int *info;
    int angle;
    float scale;

    *(NUWCHAR **)destination = TempText(theGuiMaker);
    slot = TheProfile.GetMemCardSlot(caller);
    if (slot < 0) {
        return;
    }
    info = (int *)TheProfile.MemCardInfo[slot];
    switch (param) {
    case 0:
        sprintf(text, "%i", info[0xc] + 1);
        NuAsciiToUnicode(*(NUWCHAR **)destination, text);
        break;
    case 1:
        if (info[0] != 0) {
            NuAsciiToUnicode(*(NUWCHAR **)destination, (char *)&info[5]);
        }
        break;
    case 2:
        if (info[0] != 0) {
            NuAsciiToUnicode(*(NUWCHAR **)destination, (char *)&info[1]);
        }
        break;
    case 3:
        if (info[0] != 0) {
            // STRING: BIONICLE 0x5d1258
            sprintf(text, "%i%%", info[9] / 10);
        } else {
            NuStrCpy(text, " ");
        }
        NuAsciiToUnicode(*(NUWCHAR **)destination, text);
        break;
    case 4:
        // STRING: BIONICLE 0x5d1248
        NuStrCpyW(*(NUWCHAR **)destination, NuStringTableGetByName("MEM_SLOT"));
        sprintf(text, " %i", info[0xc] + 1);
        NuAsciiToUnicode(wtext, text);
        NuStrCatW(*(NUWCHAR **)destination, wtext);
        break;
    case 5:
        if (info[0] != 0) {
            // STRING: BIONICLE 0x5d1234
            *(NUWCHAR **)destination = NuStringTableGetByName("MEM_COMPLETE");
        }
        break;
    case 6:
        if (info[0] != 0 && NuStrLen((char *)&info[1]) != 0) {
            // STRING: BIONICLE 0x5d1224
            *(NUWCHAR **)destination = NuStringTableGetByName("MEM_LAST_SAVED");
        }
        break;
    case 7:
        if (info[0] == 0) {
            *(NUWCHAR **)destination = NuStringTableGetByName("MEM_EMPTY");
            if (info[0xb] != 0) {
                angle = (int)(MemSlotPulse * 65536.0f);
                scale = NuTrigTable[(angle >> 1) & 0x7fff] * 0.18f + 1.0f;
                caller->style[2]->fontScale[0] = (float)(int)(17.5f * scale);
                caller->style[2]->fontScale[1] = (float)(int)(scale * 15.0f);
            }
        } else {
            sprintf(text, " ");
            NuAsciiToUnicode(*(NUWCHAR **)destination, text);
        }
        break;
    }
}

/* The HUD styles of the Toa (indexed by the current Toa, all but the last found by name when the HUD is set
 * up) and the style that blends from the current Toa's colour to the next. */
extern GUIStyle *DAT_006505a0;
extern GUIStyle *DAT_006505a4;
extern GUIStyle *DAT_0064edd8;
extern GUIStyle *DAT_0064eea4;
extern GUIStyle *DAT_0064eec8;
extern GUIStyle *DAT_0064ecdc;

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
        ToaStyleTemp = *DAT_006505a0;
        switch (DAT_00652cbc->CurrentCharacterSlot) {
        case 0:
            r = (float)(DAT_006505a4->bkgColour & 0xff);
            g = (float)((DAT_006505a4->bkgColour >> 8) & 0xff);
            b = (float)((DAT_006505a4->bkgColour >> 16) & 0xff);
            break;
        case 1:
            r = (float)(DAT_0064edd8->bkgColour & 0xff);
            g = (float)((DAT_0064edd8->bkgColour >> 8) & 0xff);
            b = (float)((DAT_0064edd8->bkgColour >> 16) & 0xff);
            break;
        case 2:
            r = (float)(DAT_0064eea4->bkgColour & 0xff);
            g = (float)((DAT_0064eea4->bkgColour >> 8) & 0xff);
            b = (float)((DAT_0064eea4->bkgColour >> 16) & 0xff);
            break;
        case 3:
            r = (float)(DAT_006505a0->bkgColour & 0xff);
            g = (float)((DAT_006505a0->bkgColour >> 8) & 0xff);
            b = (float)((DAT_006505a0->bkgColour >> 16) & 0xff);
            break;
        case 4:
            r = (float)(DAT_0064eec8->bkgColour & 0xff);
            g = (float)((DAT_0064eec8->bkgColour >> 8) & 0xff);
            b = (float)((DAT_0064eec8->bkgColour >> 16) & 0xff);
            break;
        case 5:
            r = (float)(DAT_0064ecdc->bkgColour & 0xff);
            g = (float)((DAT_0064ecdc->bkgColour >> 8) & 0xff);
            b = (float)((DAT_0064ecdc->bkgColour >> 16) & 0xff);
            break;
        default:
            r = (float)(DAT_006505a0->bkgColour & 0xff);
            g = (float)((DAT_006505a0->bkgColour >> 8) & 0xff);
            b = (float)((DAT_006505a0->bkgColour >> 16) & 0xff);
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
            id = Game.LevelsAvailable->GoldCanisterMask[indx][i];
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
        for (j = 0; j < 16; j++) {
            id = (&Game.LevelsAvailable->GoldCanisterMask[i][0])[j];
            if (id != -1) {
                lockItem = TheProfile.GetLockItem(0, id / 10, id - id / 10 * 10);
                if (lockItem->Locked == 0) {
                    got++;
                }
                total++;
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

/* The callbacks below 0x460000 (part 1; the ones it hasn't reached yet are stubs in src/stubs). */
void GUI_ControlCodeHandler(int a, int b, int c, int d);
void GUI_AI_PRINT(GUIWindow *caller, void *destination, int param);
void GUI_AbilityUpgradeText(GUIWindow *caller, void *destination, int param);
void GUI_AcceptControls(GUIWindow *caller, GUINamed *param);
void GUI_ActivateConfirm(GUIWindow *caller, GUINamed *param);
void GUI_AdjustRes(GUIWindow *caller, GUINamed *param);
void GUI_AdjustScreenPos(GUIWindow *caller, GUINamed *param);
void GUI_AdofProcess(GUIWindow *caller, GUINamed *param);
void GUI_AnimAngle(GUIWindow *caller, void *destination, int param);
void GUI_AnimAngle2(GUIWindow *caller, void *destination, int param);
void GUI_BluntPulsateAlpha(GUIWindow *caller, GUINamed *param);
void GUI_CallLoadProfile(GUIWindow *caller, GUINamed *param);
void GUI_CallSystemOptions(GUIWindow *caller, GUINamed *param);
void GUI_ChangeControlDevice(GUIWindow *caller, GUINamed *param);
void GUI_ChangeInvertY(GUIWindow *caller, GUINamed *param);
void GUI_ChangeKey(GUIWindow *caller, GUINamed *param);
void GUI_ChangeLevVortex(GUIWindow *caller, GUINamed *param);
void GUI_ChangeMouseSens(GUIWindow *caller, GUINamed *param);
void GUI_CharWallPipLinkUp(GUIWindow *caller, GUINamed *param);
void GUI_ConfirmShopBuy(GUIWindow *caller, void *destination, int param);
void GUI_ConfirmShopUpgradeBuy(GUIWindow *caller, void *destination, int param);
void GUI_CycleElect(GUIWindow *caller, GUINamed *param);
void GUI_DisableWhileAutosaving(GUIWindow *caller, void *destination, int param);
void GUI_DrawBossHealthIcon(GUIWindow *caller, GUINamed *param);
void GUI_DrawBossMaskIcon(GUIWindow *caller, GUINamed *param);
void GUI_DrawBoughtHint(GUIWindow *caller, void *destination, int param);
void GUI_DrawCannister(GUIWindow *caller, GUINamed *param);
void GUI_DrawCharacterSelect(GUIWindow *caller, GUINamed *param);
void GUI_DrawCurSelImage(GUIWindow *caller, GUINamed *param);
void GUI_DrawGoldCanChris(GUIWindow *caller, GUINamed *param);
void GUI_DrawGoldModeBar(GUIWindow *caller, GUINamed *param);
void GUI_DrawHealthBar(GUIWindow *caller, GUINamed *param);
void GUI_DrawHealthIcon(GUIWindow *caller, GUINamed *param);
void GUI_DrawHitZone(GUIWindow *caller, GUINamed *param);
void GUI_DrawLegoSpinner(GUIWindow *caller, GUINamed *param);
void GUI_DrawLevelChar(GUIWindow *caller, GUINamed *param);
void GUI_DrawMaskBar(GUIWindow *caller, GUINamed *param);
void GUI_DrawMaskCan(GUIWindow *caller, GUINamed *param);
void GUI_DrawMaskIcons(GUIWindow *caller, GUINamed *param);
void GUI_DrawRadar(GUIWindow *caller, GUINamed *param);
void GUI_DrawSilverCanChris(GUIWindow *caller, GUINamed *param);
void GUI_DrawTempIcon(GUIWindow *caller, GUINamed *param);
void GUI_DrawTempNeedle(GUIWindow *caller, GUINamed *param);
void GUI_DrawTextTicker(GUIWindow *caller, GUINamed *param);
void GUI_DrawToaUpgradeBar(GUIWindow *caller, GUINamed *param);
void GUI_DrawVorticesCount(GUIWindow *caller, GUINamed *param);
void GUI_DrawZamorSphere(GUIWindow *caller, GUINamed *param);
void GUI_DrawZamorSphereStatus(GUIWindow *caller, GUINamed *param);
void GUI_FlashWindow(GUIWindow *caller, GUINamed *param);
void GUI_GameProgress(GUIWindow *caller, void *destination, int param);
void GUI_GetAWasherColour(GUIWindow *caller, void *destination, int param);
void GUI_GetAdof(GUIWindow *caller, void *destination, int param);
void GUI_GetAlphaFromMid(GUIWindow *caller, void *destination, int param);
void GUI_GetAlphaFromMid2(GUIWindow *caller, void *destination, int param);
void GUI_GetBoughtHintText(GUIWindow *caller, void *destination, int param);
void GUI_GetCannisterTextGold(GUIWindow *caller, void *destination, int param);
void GUI_GetCannisterTextSilv(GUIWindow *caller, void *destination, int param);
void GUI_GetCheatName(GUIWindow *caller, void *destination, int param);
void GUI_GetCheatText(GUIWindow *caller, void *destination, int param);
void GUI_GetCheatText2(GUIWindow *caller, void *destination, int param);
void GUI_GetCreditStyle(GUIWindow *caller, void *destination, int param);
void GUI_GetCurAA(GUIWindow *caller, GUINamed *param);
void GUI_GetCurBright(GUIWindow *caller, GUINamed *param);
void GUI_GetCurGamma(GUIWindow *caller, GUINamed *param);
void GUI_GetCurHiRes(GUIWindow *caller, GUINamed *param);
void GUI_GetCurMouseInvert(GUIWindow *caller, GUINamed *param);
void GUI_GetCurMouseSense(GUIWindow *caller, GUINamed *param);
void GUI_GetCurShader(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentAdof(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentInvert(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentMotionBlur(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentMusicVol(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentRes(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentSFXVol(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentScreenPosX(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentScreenPosY(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentVibration(GUIWindow *caller, GUINamed *param);
void GUI_GetCurrentWidescreen(GUIWindow *caller, GUINamed *param);
void GUI_GetDialogButton(GUIWindow *caller, void *destination, int param);
void GUI_GetDialogText(GUIWindow *caller, void *destination, int param);
void GUI_GetDialogText2(GUIWindow *caller, void *destination, int param);
void GUI_GetDialogText3(GUIWindow *caller, void *destination, int param);
void GUI_GetDialogText4(GUIWindow *caller, void *destination, int param);
void GUI_GetFlagIcon(GUIWindow *caller, void *destination, int param);
void GUI_GetGenFlagText(GUIWindow *caller, void *destination, int param);
void GUI_GetGodModeText(GUIWindow *caller, void *destination, int param);
void GUI_GetHWasherColour(GUIWindow *caller, void *destination, int param);
void GUI_GetHiDef(GUIWindow *caller, void *destination, int param);
void GUI_GetJonMode(GUIWindow *caller, void *destination, int param);
void GUI_GetJumpCheckpointText(GUIWindow *caller, void *destination, int param);
void GUI_GetLegoCount(GUIWindow *caller, void *destination, int param);
void GUI_GetLevelInfo(GUIWindow *caller, void *destination, int param);
void GUI_GetLevelSelPos(GUIWindow *caller, void *destination, int param);
void GUI_GetLevelToUnlock(GUIWindow *caller, void *destination, int param);
void GUI_GetMotionBlur(GUIWindow *caller, void *destination, int param);
void GUI_GetMusicVolume(GUIWindow *caller, void *destination, int param);
void GUI_GetNameAchieve(GUIWindow *caller, void *destination, int param);
void GUI_GetNameChar(GUIWindow *caller, void *destination, int param);
void GUI_GetNewAchievementAlpha(GUIWindow *caller, void *destination, int param);
void GUI_GetNewCanisterAlpha(GUIWindow *caller, void *destination, int param);
void GUI_GetNewGoldCanisterAlpha(GUIWindow *caller, void *destination, int param);
void GUI_GetNewStatusLegoGot(GUIWindow *caller, void *destination, int param);
void GUI_GetNumAcheive(GUIWindow *caller, void *destination, int param);
void GUI_GetNumArenaCreatures(GUIWindow *caller, void *destination, int param);
void GUI_GetNumCheckpoints(GUIWindow *caller, void *destination, int param);
void GUI_GetNumGenFlags(GUIWindow *caller, void *destination, int param);
void GUI_GetNumHealthBars(GUIWindow *caller, void *destination, int param);
void GUI_GetPulsatingAlpha(GUIWindow *caller, void *destination, int param);
void GUI_GetRackColour(GUIWindow *caller, void *destination, int param);
void GUI_GetRackColour1(GUIWindow *caller, void *destination, int param);
void GUI_GetRackColour2(GUIWindow *caller, void *destination, int param);
void GUI_GetRequiredConstractChangeIcon(GUIWindow *caller, void *destination, int param);
void GUI_GetRequiredConstractIcon(GUIWindow *caller, void *destination, int param);
void GUI_GetResolution(GUIWindow *caller, void *destination, int param);
void GUI_GetSFXVolume(GUIWindow *caller, void *destination, int param);
void GUI_GetScreenPos(GUIWindow *caller, void *destination, int param);
void GUI_GetShaderVersion(GUIWindow *caller, void *destination, int param);
void GUI_GetShelfName(GUIWindow *caller, void *destination, int param);
void GUI_GetShopUnlocked(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusCanisterIcon(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusComplete(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusCompleteIcon(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusLastCompleteIcon(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusLegoCount(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusLevel(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusUnlockedAchievment(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusUnlockedCharacter(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusUnlockedLevel(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusUnlockedMask(GUIWindow *caller, void *destination, int param);
void GUI_GetStatusUnlockedPiraka(GUIWindow *caller, void *destination, int param);
void GUI_GetTextureNow(GUIWindow *caller, GUINamed *param);
void GUI_GetTextureNow1(GUIWindow *caller, GUINamed *param);
void GUI_GetTimeStamp(GUIWindow *caller, void *destination, int param);
void GUI_GetToaAbilityLevel(GUIWindow *caller, void *destination, int param);
void GUI_GetToaAbilityLevelPrice(GUIWindow *caller, void *destination, int param);
void GUI_GetToaArmourLevel(GUIWindow *caller, void *destination, int param);
void GUI_GetToaArmourLevelPrice(GUIWindow *caller, void *destination, int param);
void GUI_GetToaName(GUIWindow *caller, void *destination, int param);
void GUI_GetToaStyle(GUIWindow *caller, void *destination, int param);
void GUI_GetToaWeaponLevel(GUIWindow *caller, void *destination, int param);
void GUI_GetToaWeaponLevelPrice(GUIWindow *caller, void *destination, int param);
void GUI_GetTotalLegoCount(GUIWindow *caller, void *destination, int param);
void GUI_GetVibration(GUIWindow *caller, void *destination, int param);
void GUI_GetVorticesLegoRem(GUIWindow *caller, void *destination, int param);
void GUI_GetWWasherColour(GUIWindow *caller, void *destination, int param);
void GUI_GetWidescreen(GUIWindow *caller, void *destination, int param);
void GUI_GetZamorCount(GUIWindow *caller, void *destination, int param);
void GUI_GiveAllToa(GUIWindow *caller, GUINamed *param);
void GUI_HealthUpgradeText(GUIWindow *caller, void *destination, int param);
void GUI_HighlightCurrentToa(GUIWindow *caller, GUINamed *param);
void GUI_InitNewCannistersGold(GUIWindow *caller, GUINamed *param);
void GUI_InitNewCannistersSilv(GUIWindow *caller, GUINamed *param);
void GUI_JumpToCheckpoint(GUIWindow *caller, GUINamed *param);
void GUI_LaserMenu(GUIWindow *caller, GUINamed *param);
void GUI_LoadGame(GUIWindow *caller, GUINamed *param);
void GUI_MaskBounce(GUIWindow *caller, GUINamed *param);
void GUI_MemActiveSlot(GUIWindow *caller, void *destination, int param);
void GUI_MemCardText(GUIWindow *caller, void *destination, int param);
void GUI_MotionBlurProcess(GUIWindow *caller, GUINamed *param);
void GUI_MoveCogsAbility(GUIWindow *caller, GUINamed *param);
void GUI_MoveCogsHealth(GUIWindow *caller, GUINamed *param);
void GUI_MoveCogsWeapon(GUIWindow *caller, GUINamed *param);
void GUI_MoveLvlSel(GUIWindow *caller, GUINamed *param);
void GUI_MoveToBar(GUIWindow *caller, GUINamed *param);
void GUI_MusicVolProcess(GUIWindow *caller, GUINamed *param);
void GUI_NewGame(GUIWindow *caller, GUINamed *param);
void GUI_NoteBarPosition(GUIWindow *caller, GUINamed *param);
void GUI_PickupBossMask(GUIWindow *caller, GUINamed *param);
void GUI_PlayCredits(GUIWindow *caller, GUINamed *param);
void GUI_PlayTrailer(GUIWindow *caller, GUINamed *param);
void GUI_ProcessGoldCanChris(GUIWindow *caller, GUINamed *param);
void GUI_ProcessLevelChar(GUIWindow *caller, GUINamed *param);
void GUI_ProcessSilverCanChris(GUIWindow *caller, GUINamed *param);
void GUI_ProcessStatusScr(GUIWindow *caller, GUINamed *param);
void GUI_PulsateAbility(GUIWindow *caller, GUINamed *param);
void GUI_PulsateHealth(GUIWindow *caller, GUINamed *param);
void GUI_PulsateWeapon(GUIWindow *caller, GUINamed *param);
void GUI_PulseFlameHands(GUIWindow *caller, GUINamed *param);
void GUI_QuitGame(GUIWindow *caller, GUINamed *param);
void GUI_QuitGamePC(GUIWindow *caller, GUINamed *param);
void GUI_QuitLevel(GUIWindow *caller, GUINamed *param);
void GUI_RadarAngle(GUIWindow *caller, void *destination, int param);
void GUI_RecoverOptions(GUIWindow *caller, GUINamed *param);
void GUI_RecoverOptions1(GUIWindow *caller, GUINamed *param);
void GUI_ResetChanges(GUIWindow *caller, GUINamed *param);
void GUI_ResetPulseAngle(GUIWindow *caller, GUINamed *param);
void GUI_ResetToCheckPoint(GUIWindow *caller, GUINamed *param);
void GUI_ResetToDefault(GUIWindow *caller, GUINamed *param);
void GUI_RestartLevel(GUIWindow *caller, GUINamed *param);
void GUI_ResumeGame(GUIWindow *caller, GUINamed *param);
void GUI_SFXVolProcess(GUIWindow *caller, GUINamed *param);
void GUI_SaveAudioOptions(GUIWindow *caller, GUINamed *param);
void GUI_SaveVidOptions(GUIWindow *caller, GUINamed *param);
void GUI_ScreenPosProcessX(GUIWindow *caller, GUINamed *param);
void GUI_ScreenPosProcessY(GUIWindow *caller, GUINamed *param);
void GUI_SelectLanguage360(GUIWindow *caller, GUINamed *param);
void GUI_SetAA(GUIWindow *caller, GUINamed *param);
void GUI_SetBrightness(GUIWindow *caller, GUINamed *param);
void GUI_SetFlag8f(GUIWindow *caller, GUINamed *param);
void GUI_SetGamma(GUIWindow *caller, GUINamed *param);
void GUI_SetHiDef(GUIWindow *caller, GUINamed *param);
void GUI_SetShader(GUIWindow *caller, GUINamed *param);
void GUI_ShopConfirm(GUIWindow *caller, GUINamed *param);
void GUI_StartButtonOnly(GUIWindow *caller, GUINamed *param);
void GUI_StartCheatLevel(GUIWindow *caller, GUINamed *param);
void GUI_StartLevel(GUIWindow *caller, GUINamed *param);
void GUI_StashPauseTextLength(GUIWindow *caller, GUINamed *param);
void GUI_StatusCharIcon(GUIWindow *caller, GUINamed *param);
void GUI_StatusMaskIcon(GUIWindow *caller, GUINamed *param);
void GUI_StoreOptions(GUIWindow *caller, GUINamed *param);
void GUI_StoreOptions1(GUIWindow *caller, GUINamed *param);
void GUI_TintDeathDraw(GUIWindow *caller, GUINamed *param);
void GUI_ToggleGenFlag(GUIWindow *caller, GUINamed *param);
void GUI_ToggleGodMode(GUIWindow *caller, GUINamed *param);
void GUI_ToggleInvert(GUIWindow *caller, GUINamed *param);
void GUI_ToggleJonMode(GUIWindow *caller, GUINamed *param);
void GUI_ToggleVibration(GUIWindow *caller, GUINamed *param);
void GUI_ToggleWidescreen(GUIWindow *caller, GUINamed *param);
void GUI_UpdateCanisterPulse(GUIWindow *caller, GUINamed *param);
void GUI_UpgradeToaPipLinkUp(GUIWindow *caller, GUINamed *param);
void GUI_VorticesDeathSentence(GUIWindow *caller, GUINamed *param);
void GUI_WaitForKeyPress(GUIWindow *caller, GUINamed *param);
void GUI_WeaponUpgradeText(GUIWindow *caller, void *destination, int param);
void GUI_WordWrap(GUIWindow *caller, GUINamed *param);
void GUI_changeSFXVolume(GUIWindow *caller, GUINamed *param);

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
    list->NewQuery("GetStatusCompleteIcon", GUI_GetStatusCompleteIcon);
    // STRING: BIONICLE 0x5d1a20
    list->NewQuery("GetStatusLastCompleteIcon", GUI_GetStatusLastCompleteIcon);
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
    list->NewQuery("GetBoughtHintText", GUI_GetBoughtHintText);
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
    list->NewQuery("LevelSelPos", GUI_GetLevelSelPos);
    // STRING: BIONICLE 0x5d15c8
    list->NewQuery("GetRackColour", GUI_GetRackColour);
    // STRING: BIONICLE 0x5d15b8
    list->NewQuery("GetRackColour1", GUI_GetRackColour1);
    // STRING: BIONICLE 0x5d15a8
    list->NewQuery("GetRackColour2", GUI_GetRackColour2);
    // STRING: BIONICLE 0x5d1590
    list->NewQuery("GetWeaponUpgradeText", GUI_WeaponUpgradeText);
    // STRING: BIONICLE 0x5d1578
    list->NewQuery("GetAbilityUpgradeText", GUI_AbilityUpgradeText);
    // STRING: BIONICLE 0x5d1560
    list->NewQuery("GetHealthUpgradeText", GUI_HealthUpgradeText);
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
    list->NewAction("MaskBounce", GUI_MaskBounce);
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
    // STRING: BIONICLE 0x5d0e9c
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
