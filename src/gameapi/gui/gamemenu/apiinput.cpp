#include "gui/gamemenu/nuconfig.h"

#include <string.h>
#include <stdio.h>

extern "C" {
#include "gui/gamemenu/apimenu.h"
}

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
const unsigned char *PcCtlMouse;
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
    used = &PcControlUsed[off];
    cur = &PcInputCur1.v[off];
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
    unsigned int pov;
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
    pov = state->pov[0];
    if (pov == 0) {
        mask |= 0x400;
    }
    if (pov == 18000) {
        mask |= 0x800;
    }
    if (pov == 27000) {
        mask |= 0x100;
    }
    if (pov == 9000) {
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

    if (alpha > 0x80) {
        alpha = 0x80;
    }
    if (menu->scale == 0.0f) {
        scale = MENUTEXTSCALE;
    } else {
        scale = menu->scale;
    }
    scale = dme_sy * scale;
    if (menu->backdropVec != NULL) {
        x = menu->backdropVec->x * menu->backdropScale + (xoff + menu->draw_x);
        y = menu->backdropVec->y * menu->backdropScale + menu->draw_y;
        Text3DEx2((unsigned char *)txt, x, y, menu->draw_z, dme_sx * scale, scale, scale, 0, 0, 0, 0, alpha >> 2);
    }
    if ((unsigned int)menu->draw_i >= (unsigned int)menu->y_min && (unsigned int)menu->draw_i <= (unsigned int)menu->y_max) {
        if (menu->draw_i == menu->y) {
            r = MENUFLASH1R;
            g = MENUFLASH1G;
            b = MENUFLASH1B;
            if (menu_flash != 0) {
                r = MENUFLASH0R;
                g = MENUFLASH0G;
                b = MENUFLASH0B;
            }
            if (menu_pulsate > 0.0f) {
                r = PULSE(MENUFLASH1R, MENUFLASH0R);
                g = PULSE(MENUFLASH1G, MENUFLASH0G);
                b = PULSE(MENUFLASH1B, MENUFLASH0B);
            }
        } else {
            r = MENUENTRYR;
            g = MENUENTRYG;
            b = MENUENTRYB;
            if (dme_rgb != 0) {
                r = dme_r;
                g = dme_g;
                b = dme_b;
            }
        }
        if (entry == 0) {
            r = MENUNORMALR;
            g = MENUNORMALG;
            b = MENUNORMALB;
        }
        if (menu->backdropVec == NULL) {
            MenuText3DEx((unsigned char *)txt, xoff + menu->draw_x, menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, 0, r, g, b, alpha);
        } else {
            Text3DEx((unsigned char *)txt, xoff + menu->draw_x, menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, 0, r, g, b, alpha);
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
    const unsigned char *mouse;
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
    sum = mouse[0xc] + mouse[0xd] + mouse[0xe];
    if (sum != 0) {
        if (mouse[0xc] != 0) {
            key = 0xf3;
        } else {
            key = mouse[0xd] != 0 ? 0xf4 : 0xf5;
        }
    }
    return key;
}
