#include "gui/gamemenu/nuconfig.h"

#include <string.h>
#include <stdio.h>

extern "C" {
#include "gui/gamemenu/apimenu.h"
}
#include "gui/gamemenu/apilang.h"

/* The control tables the menus show and the text for a control's key (game code between
 * apimenu.c and edsubsys.cpp; no PS2 counterpart, so names are ours). */
extern char **TextInputKeyNames;

/* A joystick's state (dinput's DIJOYSTATE: six axes, two sliders, the hats, the buttons) and
 * the part of its capabilities the controls screen reads (DIDEVCAPS::dwAxes). */
typedef struct PADSTATE_s {
    int axis[8];
    unsigned int pov[4];
    unsigned char buttons[32];
} PADSTATE;

typedef struct PADCAPS_s {
    int size;
    int flags;
    int type;
    unsigned int axes;
} PADCAPS;

/* The pad state and capabilities calls (folded: they return 0 on this platform). */
#include "folded.h"
#include "nustring.h"
#include "pcapi.h" /* PC_DI_MOUSE_STATE */
extern "C" {
#include "nulang.h"
}
#define PcGetPad ((void *(*)(int))NuPCZeroFolded)
extern "C" const unsigned char *PcInput_GetMouseSample(void);
extern "C" int PcInput_GetKeyboardOverride(void);
extern "C" int NuInputIsKeyboardKey(unsigned int key);

/* The controls screen's state (names ours). */
extern "C" {
// GLOBAL: BIONICLE 0x6cb000
NUCONFIGSETTINGS *PcCtlTable1;
// GLOBAL: BIONICLE 0x6cb008
NUCONFIGSETTINGS *PcCtlTable2;
// GLOBAL: BIONICLE 0x3546980
char *PcCtlLabel;
// GLOBAL: BIONICLE 0x60eb10
char PcCtlBlank2[36] = "                                ";
// GLOBAL: BIONICLE 0x6cb220
int PcCtlPlayer;
// GLOBAL: BIONICLE 0x6cb224
int PcCtlWaiting;
// GLOBAL: BIONICLE 0x6cb0d0
int PcCtlRow[24];
// GLOBAL: BIONICLE 0x3546720
int PcCtlMouseKeyA;
// GLOBAL: BIONICLE 0x3546be4
int PcCtlMouseKeyB;
// GLOBAL: BIONICLE 0x3546c14
const PC_DI_MOUSE_STATE *PcCtlMouse;
// GLOBAL: BIONICLE 0x3546bf0
PADSTATE *PcCtlPad1;
// GLOBAL: BIONICLE 0x3546bf4
PADSTATE *PcCtlPad2;
// GLOBAL: BIONICLE 0x3546c1c
PADCAPS *PcCtlCaps1;
// GLOBAL: BIONICLE 0x3546c08
PADCAPS *PcCtlCaps2;
// GLOBAL: BIONICLE 0x3546c18
unsigned int PcCtlPadMask1;
// GLOBAL: BIONICLE 0x3546724
unsigned int PcCtlPadMask2;
// GLOBAL: BIONICLE 0x3546984
char *PcCtlOffText;
// GLOBAL: BIONICLE 0x3546c20
char *PcCtlOnText;
// GLOBAL: BIONICLE 0x3546c10
char **PcCtlPlayerNames;
// GLOBAL: BIONICLE 0x3546c00
char *PcCtlAntialiasText;
// GLOBAL: BIONICLE 0x3546c04
char *PcCtlEnterText;
// GLOBAL: BIONICLE 0x3546be0
char **PcCtlNames2;
// GLOBAL: BIONICLE 0x3546c40
char PcCtlName1[36];
// GLOBAL: BIONICLE 0x6c9798
char PcCtlNameBuf2[0xc00];
// GLOBAL: BIONICLE 0x6ca3a0
char *PcCtlNamePtrs1[24];
// GLOBAL: BIONICLE 0x6ca400
char PcCtlNameBuf1[0xc00];
// GLOBAL: BIONICLE 0x6cb130
char *PcCtlNamePtrs2[24];
// GLOBAL: BIONICLE 0x6cb22c
int PcCtlReady;
}

/* Whether a key index is a keyboard key. */
// FUNCTION: BIONICLE 0x526690
extern "C" int NuInputIsKeyboardKey(unsigned int key) {
    if (key == 0xdd || key == 0xdb || key == 0xdc || key == 0x45 || key == 0x46 || key == 0xb7 || key == 0xc5 || key == 0x3a) {
        return 0;
    }
    if (key >= 2 && key <= 0x3a) {
        return 1;
    }
    if (key >= 0x45 && key <= 0x54) {
        return 1;
    }
    if (key >= 0x9c && key <= 0x9d) {
        return 1;
    }
    if (key >= 0xb3 && key <= 0xdd) {
        return 1;
    }
    return 0;
}

/* The name of a key index: the keyboard's, then the pad's and the mouse's. */
// FUNCTION: BIONICLE 0x526700
static char *NuInputKeyName(int key) {
    if (key == 0) {
        return PcNoKeyName;
    }
    if (key < 0xee) {
        if (key == 0x56) {
            key = 0x2b;
        }
        return TextInputKeyNames[key];
    }
    if (key < 0xf6) {
        return PcPadKeyNames[key - 0xf0];
    }
    if (key < 0x117) {
        return PcMouseKeyNames[key - 0xf7];
    }
    return PcMouseKeyNames[key - 0xf8];
}

/* Whether a mouse key of the given kind (1: 0xf6-0x117, else 0x117-0x138) is bound to one
 * of the controls in use for a player. */
// FUNCTION: BIONICLE 0x526760
extern "C" int PcCtlMouseKeyUsed(int player, int which) {
    int result;
    int lo;
    int hi;
    int *used;
    int *cur;
    int n;
    int off;

    result = 0;
    if (which == 1) {
        lo = 0xf6;
        hi = 0x117;
    } else {
        lo = 0x117;
        hi = 0x138;
    }
    off = player == 1 ? 24 : 0;
    cur = &PcInputCur1.v[off];
    used = &PcControlUsed[off];
    for (n = 4; n != 0; n--) {
    do {
        if (*used == 0) {
            break;
        }
        if (*cur > lo && *cur < hi) {
            result = 1;
        }
        used++;
        cur++;
        if (*used == 0) {
            break;
        }
        if (*cur > lo && *cur < hi) {
            result = 1;
        }
        used++;
        cur++;
        if (*used == 0) {
            break;
        }
        if (*cur > lo && *cur < hi) {
            result = 1;
        }
        used++;
        cur++;
        if (*used == 0) {
            break;
        }
        if (*cur > lo && *cur < hi) {
            result = 1;
        }
        used++;
        cur++;
        if (*used == 0) {
            break;
        }
        if (*cur > lo && *cur < hi) {
            result = 1;
        }
        used++;
        cur++;
        if (*used == 0) {
            break;
        }
        if (*cur > lo && *cur < hi) {
            result = 1;
        }
        used++;
        cur++;
    } while (0);
    }
    return result;
}

/* What a pad is doing as a bit mask: the sticks and sliders past their thresholds, the hat's
 * direction and the buttons held (-1 without a state, 0 without capabilities). */
// FUNCTION: BIONICLE 0x526870
extern "C" unsigned int PcPadMask(PADSTATE *state, PADCAPS *caps) {
    unsigned int mask;
    unsigned int axes;
    int i;

    mask = 0;
    if (state == NULL) {
        return -1;
    }
    if (caps == NULL) {
        return 0;
    }
    axes = caps->axes;
    if (axes >= 4) {
        if (state->axis[5] < 12000) {
            mask = 0x10;
        }
        if (state->axis[5] > 52000) {
            mask |= 0x20;
        }
        if (state->axis[2] < 12000) {
            mask |= 0x40;
        }
        if (state->axis[2] > 52000) {
            mask |= 0x80;
        }
    } else if (axes >= 2) {
        if (state->axis[1] < 12000) {
            mask = 4;
        }
        if (state->axis[1] > 52000) {
            mask |= 8;
        }
        if (state->axis[0] < 12000) {
            mask |= 1;
        }
        if (state->axis[0] > 52000) {
            mask |= 2;
        }
    }
    if (state->pov[0] == 0) {
        mask |= 0x400;
    }
    if (state->pov[0] == 18000) {
        mask |= 0x800;
    }
    if (state->pov[0] == 27000) {
        mask |= 0x100;
    }
    if (state->pov[0] == 9000) {
        mask |= 0x200;
    }
    if (axes >= 5) {
        if (state->axis[6] < 12000) {
            mask |= 0x1000;
        }
        if (state->axis[6] > 52000) {
            mask |= 0x2000;
        }
    }
    if (axes >= 6) {
        if (state->axis[7] < 12000) {
            mask |= 0x4000;
        }
        if (state->axis[7] > 52000) {
            mask |= 0x8000;
        }
    }
    for (i = 0; i < 16; i++) {
        if (state->buttons[i] > 0) {
            mask |= 1 << (i + 16);
        }
    }
    return mask;
}

/* Whether device `dev` has a control that's in use bound to a pad button. */
// FUNCTION: BIONICLE 0x526a20
extern "C" int NuInputPadBound(int dev) {
    int i;

    for (i = 0; i < 24; i++) {
        if (PcControlUsed[i] != 0 && PcInputMap[dev][i] > 0xf6) {
            return 1;
        }
    }
    return 0;
}

/* Unbinds whichever other controls (of either table) are bound to the same key as control
 * `index`. */
// FUNCTION: BIONICLE 0x526a60
extern "C" int PcCtlClearDuplicates(int index) {
    int key;
    int i;
    int none;
    int used;

    key = (&PcInputCur1.v[0])[index];
    none = 0;
    for (i = 0; i < 48; i++) {
        if (i < 24) {
            used = PcControlUsed[i];
        } else {
            used = PcControlUsed[i - 24];
        }
        if (used != none && index != i && (&PcInputCur1.v[0])[i] == key) {
            (&PcInputCur1.v[0])[i] = none;
        }
    }
    return -1;
}

/* The language texts are picked by the original's slot addresses (PcLangText starts at
 * 0x60c560, PcActionNames at 0x60eb40). */
#define LT(addr) (PcLangText[((addr) - 0x60c560) / 4])
#define LA(addr) (PcActionNames[((addr) - 0x60eb40) / 4])

/* A string copy as the original's inlined loop. */
static __inline void StrCopy(char *dst, char *src) {
    char c;

    do {
        c = *src++;
        *dst++ = c;
    } while (c != '\0');
}

/* Sets up the controls screens' texts for the current language: the labels, the key, pad and
 * mouse button names, and the two tables of control names (copied, with "xx" for the unused
 * ones; the defaults when `names1` is NULL), then which of the 24 controls are in use. */
// FUNCTION: BIONICLE 0x526ac0
extern "C" void PcCtlInitText(char **names1, char **names2, char **padnames) {
    int valid[32];
    int i;
    int n;
    int off;

    if (names1 == NULL) {
        names1 = &PcActionNames[0];
        names2 = names1;
    }
    PcCtlBackText = LT(0x60c588);
    TextInputKeyNames = &LT(0x60c5a8);
    PcMouseKeyNames = &LT(0x60c960);
    PcPadKeyNames = &LT(0x60c590);
    PcCtlPlayerNames = &LT(0x60c570);
    PcCtlApplyText = LT(0x60c58c);
    PcCtlOnText = LT(0x60c57c);
    PcCtlOffText = LT(0x60c580);
    PcAntialiasNames[1] = PcCtlOffText;
    if (padnames != NULL) {
        if (padnames[0] != NULL) {
            StrCopy(PcCtlName1, padnames[0]);
        }
        if (padnames[1] != NULL) {
            StrCopy(PcCtlBlank1, padnames[1]);
        }
    }
    switch (NuLanguageGet()) {
    case 2:
        PcCtlLabel = LT(0x60ca9c);
        PcCtlBackText = LT(0x60caa0);
        PcCtlApplyText = LT(0x60caa4);
        PcCtlOnText = LT(0x60ca6c);
        PcCtlOffText = LT(0x60ca70);
        PcAntialiasNames[1] = PcCtlOffText;
        PcKeepDisplayText = LT(0x60ca7c);
        PcRestoreDisplayText = LT(0x60ca80);
        names1 = &LA(0x60ec60);
        names2 = &LA(0x60ecc0);
        TextInputKeyNames = &LT(0x60caa8);
        PcMouseKeyNames = &LT(0x60ce60);
        PcPadKeyNames = &LT(0x60ca84);
        PcCtlPlayerNames = &LT(0x60ca60);
        PcCtlAntialiasText = LT(0x60ca74);
        PcCtlEnterText = LT(0x60ca78);
        PcAntialiasNames[0] = LT(0x60ead4);
        break;
    case 4:
        PcCtlLabel = LT(0x60d48c);
        PcCtlBackText = LT(0x60d490);
        PcCtlApplyText = LT(0x60d494);
        PcCtlOnText = LT(0x60d460);
        PcCtlOffText = LT(0x60d464);
        PcAntialiasNames[1] = PcCtlOffText;
        PcKeepDisplayText = LT(0x60d498);
        PcRestoreDisplayText = LT(0x60d49c);
        names1 = &LA(0x60ede0);
        names2 = &LA(0x60ee40);
        TextInputKeyNames = &LT(0x60d4a8);
        PcMouseKeyNames = &LT(0x60d860);
        PcPadKeyNames = &LT(0x60d474);
        PcCtlPlayerNames = &LT(0x60d468);
        PcCtlAntialiasText = LT(0x60d4a0);
        PcCtlEnterText = LT(0x60d4a4);
        PcAntialiasNames[0] = LT(0x60eadc);
        break;
    case 5:
        PcCtlLabel = LT(0x60cf94);
        PcCtlBackText = LT(0x60cf98);
        PcCtlApplyText = LT(0x60cf9c);
        PcCtlOnText = LT(0x60cf60);
        PcCtlOffText = LT(0x60cf64);
        PcAntialiasNames[1] = PcCtlOffText;
        PcKeepDisplayText = LT(0x60cfa0);
        PcRestoreDisplayText = LT(0x60cfa4);
        names1 = &LA(0x60ed20);
        names2 = &LA(0x60ed80);
        TextInputKeyNames = &LT(0x60cfa8);
        PcMouseKeyNames = &LT(0x60d360);
        PcPadKeyNames = &LT(0x60cf74);
        PcCtlPlayerNames = &LT(0x60cf68);
        PcCtlAntialiasText = LT(0x60cf8c);
        PcCtlEnterText = LT(0x60cf90);
        PcAntialiasNames[0] = LT(0x60ead8);
        break;
    case 3:
        PcCtlLabel = LT(0x60d984);
        PcCtlBackText = LT(0x60d988);
        PcCtlApplyText = LT(0x60d98c);
        PcCtlOnText = LT(0x60d9a0);
        PcCtlOffText = LT(0x60d9a4);
        PcAntialiasNames[1] = PcCtlOffText;
        PcKeepDisplayText = LT(0x60d990);
        PcRestoreDisplayText = LT(0x60d994);
        names1 = &LA(0x60eea0);
        names2 = &LA(0x60ef00);
        TextInputKeyNames = &LT(0x60d9a8);
        PcMouseKeyNames = &LT(0x60dd60);
        PcPadKeyNames = &LT(0x60d96c);
        PcCtlPlayerNames = &LT(0x60d960);
        PcCtlAntialiasText = LT(0x60d998);
        PcCtlEnterText = LT(0x60d99c);
        PcAntialiasNames[0] = LT(0x60eae0);
        break;
    case 8:
        PcCtlLabel = LT(0x60e320);
        PcCtlBackText = LT(0x60e324);
        PcCtlApplyText = LT(0x60e328);
        PcCtlOnText = LT(0x60e350);
        PcCtlOffText = LT(0x60e354);
        PcAntialiasNames[1] = PcCtlOffText;
        PcKeepDisplayText = LT(0x60eac8);
        PcRestoreDisplayText = LT(0x60eacc);
        names1 = &LA(0x60ef60);
        names2 = &LA(0x60efc0);
        TextInputKeyNames = &LT(0x60de68);
        PcMouseKeyNames = &LT(0x60e220);
        PcPadKeyNames = &LT(0x60e338);
        PcCtlPlayerNames = &LT(0x60e32c);
        PcCtlAntialiasText = LT(0x60de60);
        PcCtlEnterText = LT(0x60de64);
        PcAntialiasNames[0] = LT(0x60eae4);
        break;
    case 0xc:
        TextInputKeyNames = &LT(0x60e358);
        break;
    case 0xb:
        TextInputKeyNames = &LT(0x60e710);
        break;
    default:
        PcCtlLabel = LT(0x60c584);
        PcCtlBackText = LT(0x60c588);
        PcCtlApplyText = LT(0x60c58c);
        PcCtlOnText = LT(0x60c57c);
        PcCtlOffText = LT(0x60c580);
        PcAntialiasNames[1] = PcCtlOffText;
        PcKeepDisplayText = LT(0x60c560);
        PcRestoreDisplayText = LT(0x60c564);
        names1 = &LA(0x60eba0);
        names2 = &LA(0x60ec00);
        TextInputKeyNames = &LT(0x60c5a8);
        PcMouseKeyNames = &LT(0x60c960);
        PcPadKeyNames = &LT(0x60c590);
        PcCtlPlayerNames = &LT(0x60c570);
        PcCtlAntialiasText = LT(0x60c568);
        PcCtlEnterText = LT(0x60c56c);
        PcAntialiasNames[0] = LT(0x60ead0);
        break;
    }
    memset(valid, 0, sizeof(valid));
    if (names1 != NULL) {
        off = 0;
        i = 0;
        do {
            if (names1[i] != NULL) {
                StrCopy(&PcCtlNameBuf1[off], names1[i]);
                PcCtlNamePtrs1[i] = &PcCtlNameBuf1[off];
                valid[i] = 1;
            } else {
                // STRING: BIONICLE 0x5de53c
                strcpy(&PcCtlNameBuf1[off], "xx");
                PcCtlNamePtrs1[i] = NULL;
                valid[i] = 0;
            }
            if (names2 != NULL) {
                if (names2[i] != NULL) {
                    StrCopy(&PcCtlNameBuf2[off], names2[i]);
                    PcCtlNamePtrs2[i] = &PcCtlNameBuf2[off];
                } else {
                    strcpy(&PcCtlNameBuf2[off], "xx");
                    PcCtlNamePtrs2[i] = NULL;
                }
            }
            off += 0x80;
            i++;
        } while (off < 0xc00);
    }
    NuPCEmptyFolded(valid, 0x18);
    PcControlUsed = (int *)PcCtlNamePtrs1;
    PcCtlNames2 = names2 != NULL ? PcCtlNamePtrs2 : NULL;
    /* The original clears n after the names2 select (0x527051) and stores PcCtlRow[n] before it tests
     * the name (0x527070, 0x527077): the test reads through PcControlUsed, which MSVC folds to
     * PcCtlNamePtrs1's address but keeps behind the store as a load through a pointer. */
    n = 0;
    for (i = 0; i < 0x18; i++) {
        PcCtlRow[n] = i;
        if (PcControlUsed[i] != 0) {
            n++;
        }
    }
    PcCtlCount = n;
    PcCtlReady = 1;
}

/* The tail-calling wrapper nuconfig's defaults call (name ours). */
// FUNCTION: BIONICLE 0x5277b0
extern "C" void ConfigInitUnknown5277b0(char **names1, char **names2, char **padnames) {
    PcCtlInitText(names1, names2, padnames);
}

/* A line of the controls screen: DrawMenuEntryEx's text at an x offset from the menu's, which
 * leaves the menu's row and the overrides alone; the colour is the entry colour (the flash
 * colours for the selected row) or, when `entry` is 0, the plain menu colour. */
// FUNCTION: BIONICLE 0x5270d0
extern "C" void MenuDrawControlText(MENU *menu, char *txt, unsigned char alpha, float xoff, int entry) {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    float scale;
    float x;
    float y;

    alpha = alpha > 0x80 ? 0x80 : alpha;
    scale = (menu->scale == 0.0f ? MENUTEXTSCALE : menu->scale) * dme_sy;
    if (menu->backdropVec != NULL) {
        x = xoff + menu->draw_x;
        y = menu->draw_y;
        x = menu->backdropVec->x * menu->backdropScale + x;
        y = menu->backdropVec->y * menu->backdropScale + y;
        Text3DEx2((unsigned char *)txt, x, y, menu->draw_z, dme_sx * scale, scale, scale, 0, 0, 0, 0, alpha >> 2);
    }
    if ((unsigned int)menu->draw_i >= (unsigned int)menu->y_min && (unsigned int)menu->draw_i <= (unsigned int)menu->y_max) {
        if (menu->draw_i == menu->y) {
            if (menu_flash != 0) {
                r = MENUFLASH0R;
                g = MENUFLASH0G;
                b = MENUFLASH0B;
            } else {
                r = MENUFLASH1R;
                g = MENUFLASH1G;
                b = MENUFLASH1B;
            }
            if (menu_pulsate > 0.0f) {
                r = PULSE(MENUFLASH1R, MENUFLASH0R);
                g = PULSE(MENUFLASH1G, MENUFLASH0G);
                b = PULSE(MENUFLASH1B, MENUFLASH0B);
            }
        } else {
            if (dme_rgb != 0) {
                r = dme_r;
                g = dme_g;
                b = dme_b;
            } else {
                r = MENUENTRYR;
                g = MENUENTRYG;
                b = MENUENTRYB;
            }
        }
        if (entry == 0) {
            r = MENUNORMALR;
            g = MENUNORMALG;
            b = MENUNORMALB;
        }
        if (menu->backdropVec != NULL) {
            Text3DEx((unsigned char *)txt, xoff + menu->draw_x, menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, 0, r, g, b, alpha);
        } else {
            MenuText3DEx((unsigned char *)txt, xoff + menu->draw_x, menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, 0, r, g, b, alpha);
        }
    }
}


/* Binds a key to a row of the controls screen, for a player. */
// FUNCTION: BIONICLE 0x527720
extern "C" void PcCtlBind(int player, int row, int key) {
    int index;

    index = PcCtlRow[row] + player * 24;
    (&PcInputCur1.v[0])[index] = key;
    PcCtlClearDuplicates(index);
    NuPCEmptyFolded(&PcInputCur1);
    PcCtlWaiting = 0;
}

/* Reads the two pads' states for the controls screen. */
// FUNCTION: BIONICLE 0x527760
extern "C" void PcCtlReadPads(void) {
    PcCtlPad1 = (PADSTATE *)PcGetPad(0);
    PcCtlPad2 = (PADSTATE *)PcGetPad(1);
    PcCtlPadMask1 = PcPadMask(PcCtlPad1, PcCtlCaps1);
    PcCtlPadMask2 = PcPadMask(PcCtlPad2, PcCtlCaps2);
}

/* Picks the two tables of controls the menus show (from the mode, else the devices in use)
 * and copies them. */
static __forceinline void NuInputSelectTables(void) {
    NUCONFIGSETTINGS *map;
    int f0;
    int f1;

    f1 = PCGetKeyFlag(1);
    f0 = PCGetKeyFlag(0);
    if (PcInputMode != 0) {
        map = (NUCONFIGSETTINGS *)PcInputMap[PcInputMode];
    } else if (f0 == 0 && NuInputPadBound(0) == 1) {
        map = (NUCONFIGSETTINGS *)PcInputMap[0];
    } else {
        map = (NUCONFIGSETTINGS *)PcInputMap[2];
    }
    PcInputSrc1 = map;
    f1 = PCGetKeyFlag(1);
    f0 = PCGetKeyFlag(0);
    if (PcInputMode != 0) {
        map = (NUCONFIGSETTINGS *)PcInputMap[PcInputMode + 1];
    } else if (f1 == 0 && NuInputPadBound(1) == 1) {
        map = (NUCONFIGSETTINGS *)PcInputMap[1];
    } else {
        map = (NUCONFIGSETTINGS *)PcInputMap[3];
    }
    PcInputCur1 = *PcInputSrc1;
    PcInputSrc2 = map;
    PcInputCur2 = *map;
}

/* The controls screen's enter function: picks the control tables and opens the menu. */
// FUNCTION: BIONICLE 0x5277c0
extern "C" void MenuEnterControls(MENU *menu) {
    PcCtlPlayer = 0;
    PcCtlWaiting = 0;
    PcCtlCaps1 = (PADCAPS *)PcGetPad(0);
    PcCtlCaps2 = (PADCAPS *)PcGetPad(1);
    NuInputSelectTables();
    PcCtlTable1 = &PcInputCur1;
    PcCtlTable2 = &PcInputCur2;
    // STRING: BIONICLE 0x5de54c
    sprintf(PcCtlBlank2, "(%s)", PcCtlLabel);
    NewMenu(0x3fe, 0, -1);
}

/* The text for a control's key: the first table's if only one player is wanted (b is
 * NULL), the second's if neither is, else "<key> (1)/ <key> (2)". */
// FUNCTION: BIONICLE 0x5278e0
extern "C" char *GetButtonIconString(int button, char *a, char *b) {
    NuInputSelectTables();
    if (a != NULL) {
        if (b != NULL) {
            strcpy(PcButtonText, NuInputKeyName(PcInputCur1.v[button]));
            // STRING: BIONICLE 0x5de558
            strcat(PcButtonText, " (");
            strcat(PcButtonText, "1");
            // STRING: BIONICLE 0x5de554
            strcat(PcButtonText, ")/ ");
            strcat(PcButtonText, NuInputKeyName(PcInputCur2.v[button]));
            strcat(PcButtonText, " (");
            // STRING: BIONICLE 0x5d05c0
            strcat(PcButtonText, "2");
            // STRING: BIONICLE 0x5cfd6c
            strcat(PcButtonText, ")");
            return PcButtonText;
        }
        strcpy(PcButtonText, NuInputKeyName(PcInputCur1.v[button]));
        return PcButtonText;
    }
    strcpy(PcButtonText, NuInputKeyName(PcInputCur2.v[button]));
    return PcButtonText;
}

/* Which input of a pad is active, as the number the controls screen binds: the axes' two
 * directions, the hat's, then the buttons (-1 if none). `ignore` is the mask of inputs that
 * were already active. */
// FUNCTION: BIONICLE 0x527b00
extern "C" int PcPadFirstInput(PADSTATE *state, PADCAPS *caps, unsigned int ignore) {
    unsigned int axes;
    int i;

    if (state == NULL) {
        return -1;
    }
    if (caps == NULL) {
        return -1;
    }
    axes = caps->axes;
    if (axes >= 4) {
        if (state->axis[5] < 12000 && (ignore & 0x10) == 0) {
            return 4;
        }
        if (state->axis[5] > 52000 && (ignore & 0x20) == 0) {
            return 5;
        }
        if (state->axis[2] < 12000 && (ignore & 0x40) == 0) {
            return 6;
        }
        if (state->axis[2] > 52000 && (ignore & 0x80) == 0) {
            return 7;
        }
    }
    if (axes >= 2) {
        if (state->axis[1] < 12000 && (ignore & 4) == 0) {
            return 2;
        }
        if (state->axis[1] > 52000 && (ignore & 8) == 0) {
            return 3;
        }
        if (state->axis[0] < 12000 && (ignore & 1) == 0) {
            return 0;
        }
        if (state->axis[0] > 52000 && (ignore & 2) == 0) {
            return 1;
        }
    }
    if (state->pov[0] == 0) {
        return 10;
    }
    if (state->pov[0] == 18000) {
        return 11;
    }
    if (state->pov[0] == 27000) {
        return 8;
    }
    if (state->pov[0] == 9000) {
        return 9;
    }
    if (axes >= 5) {
        if (state->axis[6] < 12000 && (ignore & 0x1000) == 0) {
            return 12;
        }
        if (state->axis[6] > 52000 && (ignore & 0x2000) == 0) {
            return 13;
        }
    }
    if (axes >= 6) {
        if (state->axis[7] < 12000 && (ignore & 0x4000) == 0) {
            return 14;
        }
        if (state->axis[7] > 52000 && (ignore & 0x8000) == 0) {
            return 15;
        }
    }
    for (i = 0; i < 16; i++) {
        if (state->buttons[i] > 0) {
            return i + 16;
        }
    }
    return -1;
}

/* The key (or mouse/pad input) the player pressed on the controls screen, as the number the
 * bindings hold (-1 if none). */
// FUNCTION: BIONICLE 0x527c80
extern "C" int PcCtlPollKey(void) {
    int key;
    int flags;
    int player;
    int f0;
    int f1;
    const PC_DI_MOUSE_STATE *mouse;
    int sum;

    key = -1;
    if (PcInput_GetKeyboardOverride() != 0) {
        int k = PcInput_GetKeyboardOverride();
        if (NuInputIsKeyboardKey(k) == 1) {
            key = k;
        }
        return key;
    }
    if (PcCtlMouseKeyA != -1) {
        f1 = PCGetKeyFlag(1);
        f0 = PCGetKeyFlag(0);
        flags = 0;
        if (f0 != 0) {
            flags = 1;
        }
        if (f1 != 0) {
            flags += 2;
        }
        player = PcCtlPlayer;
        if ((flags & NuInputPadBound(player)) == 0) {
            if (PcCtlMouseKeyUsed(player, 2) == 0 && PcCtlMouseKeyUsed(player ^ 1, 1) == 0) {
                key = PcCtlMouseKeyA + 0xf7;
            }
            return key;
        }
    }
    if (PcCtlMouseKeyB != -1) {
        f1 = PCGetKeyFlag(1);
        f0 = PCGetKeyFlag(0);
        flags = 0;
        if (f0 != 0) {
            flags = 1;
        }
        if (f1 != 0) {
            flags += 2;
        }
        player = PcCtlPlayer;
        if ((flags & NuInputPadBound(player)) == 0) {
            if (PcCtlMouseKeyUsed(player, 1) == 0 && PcCtlMouseKeyUsed(player ^ 1, 2) == 0) {
                key = PcCtlMouseKeyB + 0x118;
            }
            return key;
        }
    }
    mouse = PcCtlMouse;
    sum = mouse->buttons[0] + mouse->buttons[1] + mouse->buttons[2];
    if (sum != 0) {
        if (mouse->buttons[0] != 0) {
            key = 0xf3;
        } else {
            key = mouse->buttons[1] != 0 ? 0xf4 : 0xf5;
        }
    }
    return key;
}
