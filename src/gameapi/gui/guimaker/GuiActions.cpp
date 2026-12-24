#include "gui/guimaker/guimaker.h"

extern "C" {
#include "nulang.h"
#include "folded.h"
#include "nustring.h"
#include <stdio.h>
}

/* gameapi/gui/guimaker/GuiActions.cpp: what the menu scripts' buttons do (actions, which take
 * the window that fired them and a parameter) and what their text and state ask for
 * (queries, which write an answer through a pointer), plus the on-screen keyboard's state.
 * Names are the PS2's (GUI_...); the script names are in the registration functions at the
 * end. Several actions take the object they work on from the window's fields directly
 * (a list's fields through `parent`), so those are cast here. */

/* The keyboard: numbers shown for list entries ("0".."20"), the string being typed, the
 * finished string, the keys (up to three characters each, "OK" for '@') and their count. */
// GLOBAL: BIONICLE 0x6a85a8
static int GUI_NumKeys;

// GLOBAL: BIONICLE 0x6a8428
static NUWCHAR GUI_Keys[64][3];

// GLOBAL: BIONICLE 0x6a8410
static NUWCHAR GUI_KeyFinalString[12];

// GLOBAL: BIONICLE 0x6a83f8
static NUWCHAR GUI_KeyEditString[12];

// GLOBAL: BIONICLE 0x6a8350
static NUWCHAR GUI_Numbers[21][4];

// FUNCTION: BIONICLE 0x4c0f20
void GUI_AddPage(GUIWindow *caller, GUINamed *param) {
    if (param != NULL) {
        theGuiMaker->SetNewPage((GUIWindow *)param);
    }
}

/* GotoPage, ChangePage and ChangePageNoBack are all this one. */
// FUNCTION: BIONICLE 0x4c0f40
void GUI_ChangePage(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w = (GUIWindow *)param;
    GUIWindow *top;

    if (w != NULL) {
        top = theGuiMaker->GetTopmostParent(caller);
        top->Activate(0);
        w->previous = top;
        theGuiMaker->SetNewPage(w);
    }
}

// FUNCTION: BIONICLE 0x4c0f80
void GUI_ClosePage(GUIWindow *caller, GUINamed *param) {
    if (param != NULL) {
        ((GUIWindow *)param)->Activate(0);
    } else {
        theGuiMaker->GetTopmostParent(caller)->Activate(0);
    }
}

// FUNCTION: BIONICLE 0x4c0fb0
void GUI_GiveDeathSentence(GUIWindow *caller, GUINamed *param) {
    int i;
    int ins;
    int n;

    i = 0;
    ins = -1;
    if (theGuiMaker->m_DeathWindowList[0] == NULL) {
        ins = 0;
    }
    n = theGuiMaker->m_DeathWindowCount;
    for (; i < n; i++) {
        if (theGuiMaker->m_DeathWindowList[i] == caller) {
            return;
        }
        if (ins < 0 && theGuiMaker->m_DeathWindowList[i]->z < caller->z) {
            ins = i;
        }
    }
    if (ins < 0) {
        ins = n;
    }
    for (i = n - 1; i >= ins; i--) {
        theGuiMaker->m_DeathWindowList[i + 1] = theGuiMaker->m_DeathWindowList[i];
    }
    theGuiMaker->m_DeathWindowList[ins] = caller;
    theGuiMaker->m_DeathWindowCount++;
}

// FUNCTION: BIONICLE 0x4c1050
void GUI_ExitGUI(GUIWindow *caller, GUINamed *param) {
    theGuiMaker->exit = 1;
}

// FUNCTION: BIONICLE 0x4c1060
void GUI_StartEditor(GUIWindow *caller, GUINamed *param) {
    theGuiMaker->editor_launched = 1;
}

// FUNCTION: BIONICLE 0x4c1070
void GUI_Backout(GUIWindow *caller, GUINamed *param) {
    theGuiMaker->Backout(caller, (int)(bh_intptr_t)param);
}

// FUNCTION: BIONICLE 0x4c1090
void GUI_ScrollToBottom(GUIList *list, GUINamed *param) {
    if (list != NULL) {
        list->current_topmost = list->current_count - list->num_visible_entries;
        if (list->current_topmost < 0) {
            list->current_topmost = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x4c10b0
void GUI_ScrollToTop(GUIList *list, GUINamed *param) {
    if (list != NULL) {
        list->current_topmost = 0;
    }
}

// FUNCTION: BIONICLE 0x4c10c0
void GUI_ScrollToMe(GUIWindow *caller, GUINamed *param) {
    GUIList *list;
    int n;

    if (caller != NULL) {
        list = (GUIList *)caller->parent;
        if (list != NULL) {
            n = list->num_visible_entries;
            list->current_topmost = caller->GetDepthFromParent() - (n >> 1);
            if (list->current_topmost > list->current_count - n) {
                list->current_topmost = list->current_count - n;
            }
            if (list->current_topmost < 0) {
                list->current_topmost = 0;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4c1100
void GUI_CycleSlider(GUIWindow *caller, GUINamed *param) {
    if (caller != NULL && caller->bolt_on_button != NULL) {
        caller->bolt_on_button->slider_value += caller->bolt_on_button->slider_stepsize;
        if (caller->bolt_on_button->slider_value > caller->bolt_on_button->slider_max) {
            caller->bolt_on_button->slider_value = caller->bolt_on_button->slider_min;
        }
    }
}

// FUNCTION: BIONICLE 0x4c1140
void GUI_SetFocus(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;

    if (param == NULL) {
        for (w = caller; w != NULL; w = w->parent) {
            if (w == theGuiMaker->GetFocus()) {
                theGuiMaker->SetFocus(NULL);
                return;
            }
        }
    } else {
        theGuiMaker->SetFocus((GUIWindow *)param);
    }
}

// FUNCTION: BIONICLE 0x4c1190
void GUI_KeyClearString(GUIWindow *caller, GUINamed *param) {
    GUI_KeyEditString[0] = 0;
    GUI_KeyFinalString[0] = 0;
}

// FUNCTION: BIONICLE 0x4c11a0
void GUI_KeyPressed(GUIWindow *caller, GUINamed *param) {
    int x;
    int len;

    if (caller != NULL) {
        x = caller->GetDepthFromParent();
        len = NuStrLenW(GUI_KeyEditString);
        if (GUI_Keys[x][0] == 'O' && GUI_Keys[x][1] == 'K') {
            NuStrCpyW(GUI_KeyFinalString, GUI_KeyEditString);
            theGuiMaker->Backout(caller, 0);
        } else if (GUI_Keys[x][0] == '<') {
            if (len > 0) {
                GUI_KeyEditString[len - 1] = 0;
            }
        } else if (len < 10) {
            NuStrCatW(GUI_KeyEditString, GUI_Keys[x]);
        }
    }
}

// FUNCTION: BIONICLE 0x4c1240
void GUI_SetTarget(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w = (GUIWindow *)param;

    if (w != NULL) {
        if (caller != NULL) {
            caller->SetTarget(w->GetAbsoluteX() + w->pivx, w->GetAbsoluteY() + w->pivy);
        }
    }
}

// FUNCTION: BIONICLE 0x4c1280
void GUI_SetLanguage(GUIWindow *caller, GUINamed *param) {
    switch (caller->GetDepthFromParent()) {
    case 1:
        NuLanguageSet(2);
        break;
    case 2:
        NuLanguageSet(5);
        break;
    case 3:
        NuLanguageSet(4);
        break;
    case 4:
        NuLanguageSet(3);
        break;
    case 5:
        NuLanguageSet(8);
        break;
    case 6:
        NuLanguageSet(7);
        break;
    case 7:
        NuLanguageSet(15);
        break;
    case 8:
        NuLanguageSet(17);
        break;
    case 9:
        NuLanguageSet(0);
        break;
    case 10:
        NuLanguageSet(12);
        break;
    default:
        NuLanguageSet(1);
        break;
    }
    theGuiMaker->SetLanguage(NuLanguageGet());
}

// FUNCTION: BIONICLE 0x4c1310
void GUI_Attract(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w = (GUIWindow *)param;

    if (w != NULL) {
        if (caller != NULL) {
            w->SetTarget(caller->GetAbsoluteX() + caller->pivx, caller->GetAbsoluteY() + caller->pivy);
        }
    }
}

// FUNCTION: BIONICLE 0x4c1350
void GUI_AttachUpArrow(GUIWindow *caller, GUINamed *param) {
    if (param != NULL && caller != NULL && param->type == 10) {
        ((GUIList *)param)->SetUpArrow(caller);
    }
}

// FUNCTION: BIONICLE 0x4c1370
void GUI_AttachDownArrow(GUIWindow *caller, GUINamed *param) {
    if (param != NULL && caller != NULL && param->type == 10) {
        ((GUIList *)param)->SetDownArrow(caller);
    }
}

// FUNCTION: BIONICLE 0x4c1390
void GUI_GetNumKeyboardChars(GUIWindow *caller, void *destination, int param) {
    *(int *)destination = GUI_NumKeys;
}

// FUNCTION: BIONICLE 0x4c13a0
void GUI_GetKey(GUIWindow *caller, void *destination, int param) {
    *(NUWCHAR **)destination = GUI_Keys[param];
}

/* GetKeyEditString and GetKeyFinalString are both this one. */
// FUNCTION: BIONICLE 0x4c13c0
void GUI_GetKeyEditString(GUIWindow *caller, void *destination, int param) {
    *(NUWCHAR **)destination = GUI_KeyEditString;
}

// FUNCTION: BIONICLE 0x4c13d0
void GUI_GetTooltipString(GUIWindow *caller, void *destination, int param) {
    *(unsigned short **)destination = theGuiMaker->m_Tooltip;
}

// FUNCTION: BIONICLE 0x4c13f0
void GUI_GetParentState(GUIWindow *caller, void *destination, int param) {
    int *pint = (int *)destination;

    if (caller != NULL && caller->parent != NULL) {
        *pint = (caller->parent->state == SELECTED || caller->parent->state == ENABLED);
    } else {
        *pint = 1;
    }
}

// FUNCTION: BIONICLE 0x4c1430
void GUI_GetListNum(GUIWindow *caller, void *destination, int param) {
    *(NUWCHAR **)destination = GUI_Numbers[caller->GetDepthFromParent() + 1];
}

// FUNCTION: BIONICLE 0x4c1450
void GUI_CanSliderMoveLeft(GUIWindow *caller, void *destination, int param) {
    int *pint = (int *)destination;
    GUIButton *button = (GUIButton *)caller->parent;

    if (button != NULL && button->slider_value > button->slider_min) {
        *pint = 1;
    } else {
        *pint = 0;
    }
}

// FUNCTION: BIONICLE 0x4c1480
void GUI_CanSliderMoveRight(GUIWindow *caller, void *destination, int param) {
    int *pint = (int *)destination;
    GUIButton *button = (GUIButton *)caller->parent;

    if (button != NULL && button->slider_value < button->slider_max) {
        *pint = 1;
    } else {
        *pint = 0;
    }
}

// FUNCTION: BIONICLE 0x4c14b0
void GUI_AddGenericQueries(GUIMaker *pGUIMaker) {
    GUIQueryList *list = &pGUIMaker->queries;
    char number[8];
    int i;

    // STRING: BIONICLE 0x5d9760
    list->NewQuery("Dummy", (GUIQUERYFN *)NuEmptyFolded);
    // STRING: BIONICLE 0x5d974c
    list->NewQuery("GetNumKeyboardChars", GUI_GetNumKeyboardChars);
    // STRING: BIONICLE 0x5d9744
    list->NewQuery("GetKey", GUI_GetKey);
    // STRING: BIONICLE 0x5d9730
    list->NewQuery("GetKeyEditString", GUI_GetKeyEditString);
    // STRING: BIONICLE 0x5d971c
    list->NewQuery("GetKeyFinalString", GUI_GetKeyEditString);
    // STRING: BIONICLE 0x5d9710
    list->NewQuery("GetTooltip", GUI_GetTooltipString);
    // STRING: BIONICLE 0x5d9704
    list->NewQuery("GetListNum", GUI_GetListNum);
    // STRING: BIONICLE 0x5d96f0
    list->NewQuery("CanSliderMoveLeft", GUI_CanSliderMoveLeft);
    // STRING: BIONICLE 0x5d96dc
    list->NewQuery("CanSliderMoveRight", GUI_CanSliderMoveRight);
    // STRING: BIONICLE 0x5d96cc
    list->NewQuery("GetParentState", GUI_GetParentState);
    for (i = 0; i <= 20; i++) {
        sprintf(number, "%d", i);
        NuAsciiToUnicode(GUI_Numbers[i], number);
    }
}

// FUNCTION: BIONICLE 0x4c15c0
void GuiSetVirtualKeyboardLetters(void *letters) {
    NUWCHAR *keys = (NUWCHAR *)letters;
    int n;
    int i;

    GUI_NumKeys = 0;
    GUI_KeyEditString[0] = 0;
    GUI_KeyFinalString[0] = 0;
    if (keys != NULL) {
        n = NuStrLenW(keys);
        GUI_NumKeys = n;
        if (n > 64) {
            n = 64;
            GUI_NumKeys = n;
        }
        for (i = 0; i < n; i++) {
            if (keys[i] == '@') {
                GUI_Keys[i][0] = 'O';
                GUI_Keys[i][1] = 'K';
            } else {
                GUI_Keys[i][0] = keys[i];
                GUI_Keys[i][1] = 0;
            }
            GUI_Keys[i][2] = 0;
        }
    }
}

/* The highlight actions take the list's window as `caller`. */
// FUNCTION: BIONICLE 0x4c1640
void GUI_Cycle(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w = (GUIWindow *)param;
    GUIWindow *sel;
    GUIWindow *next;

    if (w != NULL) {
        sel = ((GUIList *)w)->GetSelected();
        if (sel != NULL) {
            next = (GUIWindow *)sel->next;
            if (next == NULL) {
                next = (GUIWindow *)w->childList.head;
            }
            if (w->bolt_on_list != NULL) {
                w->bolt_on_list->SetSelected(next);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4c1670
void GUI_HighlightTop(GUIWindow *caller, GUINamed *param) {
    if (caller->bolt_on_list != NULL) {
        caller->bolt_on_list->SetSelected((GUIWindow *)caller->childList.head);
    }
}

// FUNCTION: BIONICLE 0x4c1690
void GUI_HighlightTopButOne(GUIWindow *caller, GUINamed *param) {
    GUIWindow *w;

    if (caller->bolt_on_list != NULL) {
        w = (GUIWindow *)caller->childList.head->next;
        if (w != NULL) {
            caller->bolt_on_list->SetSelected(w);
        }
    }
}

// FUNCTION: BIONICLE 0x4c16b0
void GUI_HighlightBottom(GUIWindow *caller, GUINamed *param) {
    if (caller->bolt_on_list != NULL) {
        caller->bolt_on_list->SetSelected((GUIWindow *)caller->childList.tail);
    }
}

// FUNCTION: BIONICLE 0x4c16d0
void GUI_AddGenericActions(GUIMaker *pGUIMaker) {
    GUIActionList *list = &pGUIMaker->actions;

    list->NewAction("Dummy", (GUIACTIONFN *)NuEmptyFolded);
    // STRING: BIONICLE 0x5d98a8
    list->NewAction("GotoPage", GUI_ChangePage);
    // STRING: BIONICLE 0x5d989c
    list->NewAction("ChangePage", GUI_ChangePage);
    // STRING: BIONICLE 0x5d9888
    list->NewAction("ChangePageNoBack", GUI_ChangePage);
    // STRING: BIONICLE 0x5d9880
    list->NewAction("AddPage", GUI_AddPage);
    // STRING: BIONICLE 0x5d9874
    list->NewAction("ClosePage", GUI_ClosePage);
    // STRING: BIONICLE 0x5d9860
    list->NewAction("GiveDeathSentence", GUI_GiveDeathSentence);
    // STRING: BIONICLE 0x5d9858
    list->NewAction("ExitGUI", GUI_ExitGUI);
    // STRING: BIONICLE 0x5d984c
    list->NewAction("StartEditor", GUI_StartEditor);
    // STRING: BIONICLE 0x5d9844
    list->NewAction("Backout", GUI_Backout);
    // STRING: BIONICLE 0x5d9834
    list->NewAction("ScrollToBottom", (GUIACTIONFN *)GUI_ScrollToBottom);
    // STRING: BIONICLE 0x5d9828
    list->NewAction("ScrollToTop", (GUIACTIONFN *)GUI_ScrollToTop);
    // STRING: BIONICLE 0x5d981c
    list->NewAction("ScrollToMe", GUI_ScrollToMe);
    // STRING: BIONICLE 0x5d9814
    list->NewAction("Cycle", GUI_Cycle);
    // STRING: BIONICLE 0x5d9808
    list->NewAction("CycleSlider", GUI_CycleSlider);
    // STRING: BIONICLE 0x5d97fc
    list->NewAction("SetFocus", GUI_SetFocus);
    // STRING: BIONICLE 0x5d97ec
    list->NewAction("HighlightTop", GUI_HighlightTop);
    // STRING: BIONICLE 0x5d97d8
    list->NewAction("HighlightTopButOne", GUI_HighlightTopButOne);
    // STRING: BIONICLE 0x5d97c8
    list->NewAction("HighlightBottom", GUI_HighlightBottom);
    // STRING: BIONICLE 0x5d97bc
    list->NewAction("KeyPressed", GUI_KeyPressed);
    // STRING: BIONICLE 0x5d97ac
    list->NewAction("KeyClearString", GUI_KeyClearString);
    // STRING: BIONICLE 0x5d97a0
    list->NewAction("SetTarget", GUI_SetTarget);
    // STRING: BIONICLE 0x5d9790
    list->NewAction("SelectLanguage", GUI_SetLanguage);
    // STRING: BIONICLE 0x5d9788
    list->NewAction("Attract", GUI_Attract);
    // STRING: BIONICLE 0x5d9778
    list->NewAction("AttachUpArrow", GUI_AttachUpArrow);
    // STRING: BIONICLE 0x5d9768
    list->NewAction("AttachDownArrow", GUI_AttachDownArrow);
}
