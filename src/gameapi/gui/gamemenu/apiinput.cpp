#include "gui/gamemenu/nuconfig.h"

#include <string.h>

/* The control tables the menus show and the text for a control's key (game code between
 * apimenu.c and edsubsys.cpp; no PS2 counterpart, so names are ours). */
extern char **TextInputKeyNames;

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
