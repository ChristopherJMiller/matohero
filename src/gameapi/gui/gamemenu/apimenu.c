#include "gui/gamemenu/apimenu.h"

#include "gamelib/audio.h"
#include "nufloat.h"
#include "nustring.h"
#include "saveload.h"

#include <stdio.h>

/* gameapi/gui/gamemenu/apimenu.c: the menu stack and its helpers (PS2 names). The PC build
 * keeps the menu core and the memory-card slot drawing; the PS2's Draw_*, MenuDraw* and
 * MenuUpdate* screens are other files here. */

void PcInput_SetKeyboardUiOverride(int value);

/* Memory-card state owned by the save code (the PS2's apisave.c / the PC's save screens),
 * named by address until those are decompiled. */
extern int SAVESLOTS;
extern int apisave_609eb4;
extern int apisave_609eb8;
extern int apisave_6c9604;
extern int apisave_617170;
extern int apisave_61716c;
extern int apisave_617174;
extern int apisave_34b72bc;
extern int apisave_6c9540;
extern int apisave_6c956c;
extern float apisave_6c9570;
extern float apisave_6c9574;
extern int apisave_6c95dc;
extern void (*apisave_6c95f4)(void);

/* The menu state. */
// GLOBAL: BIONICLE 0x6c949c
int MenuDisableHeaders;

// GLOBAL: BIONICLE 0x6c94a0
int MenuStopDraw;

// GLOBAL: BIONICLE 0x6092b8
int GameMenuLevel = -1;

// GLOBAL: BIONICLE 0x6092bc
int MenuLanguages = 1;

// GLOBAL: BIONICLE 0x6092c0
int MenusUsed = 25;

// GLOBAL: BIONICLE 0x6c94ac
int MenuResult;

// GLOBAL: BIONICLE 0x6c94bc
int Menu_InSaveFlow;

// GLOBAL: BIONICLE 0x6c94c8
int Menu_InHeaderSave;

// GLOBAL: BIONICLE 0x6c94cc
int Menu_LastFlow;

// GLOBAL: BIONICLE 0x6092c4
int MENUSFX_MENUMOVE = -1;

// GLOBAL: BIONICLE 0x6092c8
int MENUSFX_MENUSELECT = -1;

// GLOBAL: BIONICLE 0x6092cc
int MENUSFX_MENUBACK = -1;

// GLOBAL: BIONICLE 0x6092d0
int MENUSFX_MENUNOENTRY = -1;

// GLOBAL: BIONICLE 0x6c94d0
float MenuAlpha;

// GLOBAL: BIONICLE 0x6c94d4
int MenuA;

// GLOBAL: BIONICLE 0x6c94d8
int MenuFadeEnabled;

// GLOBAL: BIONICLE 0x6c94dc
NUANG menu_pulsate_angle;

// GLOBAL: BIONICLE 0x6c94e0
float menu_pulsate_speed;

// GLOBAL: BIONICLE 0x6c94e4
float menu_pulsate;

// GLOBAL: BIONICLE 0x6092d4
void (*drawslotinfofn)(float x, float y, int highlight, int slot) = APIMenuDrawGameState;

// GLOBAL: BIONICLE 0x6092d8
void (*drawslotsfn)(MENU *menu, float y) = APIMenuDrawMemCardSlots;

// GLOBAL: BIONICLE 0x6092dc
void (*headerdrawfn)(void) = DrawMenuHeader;

// GLOBAL: BIONICLE 0x6c94e8
void (*predrawfn)(MENU *menu);

// GLOBAL: BIONICLE 0x6c94ec
int MenuDrawDropShadows;

// GLOBAL: BIONICLE 0x6092e0
float MENUTOPY = 0.8f;

// GLOBAL: BIONICLE 0x6092e4
float MENUBOTY = -0.8f;

// GLOBAL: BIONICLE 0x6092e8
// STRING: BIONICLE 0x5ddf6c
char *apiGameName = "Game";

// GLOBAL: BIONICLE 0x6092ec
float MENUTEXTSCALE = 0.5f;

// GLOBAL: BIONICLE 0x6092f0
float MENUSCALE = 0.8f;

// GLOBAL: BIONICLE 0x6092f4
float MENUDY = -0.1085f;

// GLOBAL: BIONICLE 0x6c94f0
static int lastslot;

// GLOBAL: BIONICLE 0x6c94f4
static int slideleft;

// GLOBAL: BIONICLE 0x6c94f8
static int slideright;

// GLOBAL: BIONICLE 0x6c94fc
int CurrentMenuId;

// GLOBAL: BIONICLE 0x6c9500
static int fastup_lock;

// GLOBAL: BIONICLE 0x6c9504
static int fastdown_lock;

// GLOBAL: BIONICLE 0x6c9508
static int fastleft_lock;

// GLOBAL: BIONICLE 0x6c950c
static int fastright_lock;

// GLOBAL: BIONICLE 0x6c9510
float sfx_wait;

// GLOBAL: BIONICLE 0x6092f8
unsigned char MENUNORMALR = 0xff;

// GLOBAL: BIONICLE 0x6092f9
unsigned char MENUNORMALG = 0x7f;

// GLOBAL: BIONICLE 0x6c9514
unsigned char MENUNORMALB;

// GLOBAL: BIONICLE 0x6c9515
unsigned char MENUENTRYR;

// GLOBAL: BIONICLE 0x6092fa
unsigned char MENUENTRYG = 0x7f;

// GLOBAL: BIONICLE 0x6092fb
unsigned char MENUENTRYB = 0xff;

// GLOBAL: BIONICLE 0x6c9516
unsigned char MENUHEADERR;

// GLOBAL: BIONICLE 0x6092fc
unsigned char MENUHEADERG = 0x7f;

// GLOBAL: BIONICLE 0x6092fd
unsigned char MENUHEADERB = 0xff;

// GLOBAL: BIONICLE 0x6092fe
unsigned char MENUWARNR = 0xff;

// GLOBAL: BIONICLE 0x6c9517
unsigned char MENUWARNG;

// GLOBAL: BIONICLE 0x6c9518
unsigned char MENUWARNB;

// GLOBAL: BIONICLE 0x6c9519
unsigned char MENUFLASH0R;

// GLOBAL: BIONICLE 0x6092ff
unsigned char MENUFLASH0G = 0xff;

// GLOBAL: BIONICLE 0x609300
unsigned char MENUFLASH0B = 0x7f;

// GLOBAL: BIONICLE 0x609301
unsigned char MENUFLASH1R = 0xff;

// GLOBAL: BIONICLE 0x6c951a
unsigned char MENUFLASH1G;

// GLOBAL: BIONICLE 0x609302
unsigned char MENUFLASH1B = 0xff;

// GLOBAL: BIONICLE 0x609304
float dme_sx = 1.0f;

// GLOBAL: BIONICLE 0x609308
float dme_sy = 1.0f;

// GLOBAL: BIONICLE 0x6c951c
int dme_rgb;

// GLOBAL: BIONICLE 0x6c9520
int dme_align;

// GLOBAL: BIONICLE 0x3546c80
unsigned char dme_b;

// GLOBAL: BIONICLE 0x3546c84
int menu_flash;

// GLOBAL: BIONICLE 0x3546ca0
char MenuHeader[64];

// GLOBAL: BIONICLE 0x3546ce0
unsigned char dme_r;

// GLOBAL: BIONICLE 0x3546ce1
unsigned char dme_g;

// GLOBAL: BIONICLE 0x6c9498
static int header_r;

// GLOBAL: BIONICLE 0x6c9490
static int header_g;

// GLOBAL: BIONICLE 0x6c9494
static int header_b;

// GLOBAL: BIONICLE 0x3546d00
MENU GameMenu[10];

// GLOBAL: BIONICLE 0x6093c0
MENUFNINFO MenuInfo[100];

// GLOBAL: BIONICLE 0x60933c
// STRING: BIONICLE 0x5ddf04
char *apitxt_SLOT = "Slot";

// GLOBAL: BIONICLE 0x609340
// STRING: BIONICLE 0x5ddefc
char *apitxt_PRESENT = "Present";

// GLOBAL: BIONICLE 0x609344
// STRING: BIONICLE 0x5d9270
char *apitxt_EMPTY = "Empty";

// GLOBAL: BIONICLE 0x609348
// STRING: BIONICLE 0x5ddef0
char *apitxt_NOSPACE = "No Space";

// GLOBAL: BIONICLE 0x609350
// STRING: BIONICLE 0x5dded8
char *apitxt_SAVEGAME = "Save Game";

// GLOBAL: BIONICLE 0x609390
// STRING: BIONICLE 0x5ddd9c
char *apitxt_NEWSAVE = "New Save";

/* The save/load screens' texts, loaded from the TCR string table by LoadTCRStrings (game/main.cpp). */
// GLOBAL: BIONICLE 0x609328
char *apitxt_YES = "Yes";

// GLOBAL: BIONICLE 0x60932c
char *apitxt_NO = "No";

// GLOBAL: BIONICLE 0x609330
// STRING: BIONICLE 0x5ddf1c
char *apitxt_OK = "OK";

// GLOBAL: BIONICLE 0x609334
// STRING: BIONICLE 0x5ddf14
char *apitxt_CANCEL = "Cancel";

// GLOBAL: BIONICLE 0x609338
// STRING: BIONICLE 0x5ddf0c
char *apitxt_RETRY = "Retry";

// GLOBAL: BIONICLE 0x60934c
// STRING: BIONICLE 0x5ddee4
char *apitxt_CONTINUE = "Continue";

// GLOBAL: BIONICLE 0x609354
// STRING: BIONICLE 0x5ddecc
char *apitxt_LOADGAME = "Load Game";

// GLOBAL: BIONICLE 0x609358
// STRING: BIONICLE 0x5ddec0
char *apitxt_DELETEGAME = "Delete Game";

// GLOBAL: BIONICLE 0x60935c
// STRING: BIONICLE 0x5ddeb4
char *apitxt_GAMESAVED = "Game Saved";

// GLOBAL: BIONICLE 0x609360
// STRING: BIONICLE 0x5ddea8
char *apitxt_GAMELOADED = "Game Loaded";

// GLOBAL: BIONICLE 0x609364
// STRING: BIONICLE 0x5dde9c
char *apitxt_DELETING = "Deleting...";

// GLOBAL: BIONICLE 0x609368
// STRING: BIONICLE 0x5dde8c
char *apitxt_FORMATTING = "Formatting...";

// GLOBAL: BIONICLE 0x60936c
// STRING: BIONICLE 0x5dde78
char *apitxt_GAMEOVERWRITING = "Overwriting data...";

// GLOBAL: BIONICLE 0x609370
// STRING: BIONICLE 0x5dde68
char *apitxt_CORRUPTLOAD = "Load Corrupted";

// GLOBAL: BIONICLE 0x609374
// STRING: BIONICLE 0x5dde58
char *apitxt_CONFIRMLOAD = "Confirm Load?";

// GLOBAL: BIONICLE 0x609378
// STRING: BIONICLE 0x5dde48
char *apitxt_CONFIRMSAVE = "Confirm Save?";

// GLOBAL: BIONICLE 0x60937c
// STRING: BIONICLE 0x5dde20
char *apitxt_CONFIRMOVERWRITE = "Do you wish to overwrite previous Save?";

// GLOBAL: BIONICLE 0x609380
// STRING: BIONICLE 0x5dde00
char *apitxt_DOYOUWANTTOSTART = "Do you want to start the game?";

// GLOBAL: BIONICLE 0x609384
// STRING: BIONICLE 0x5ddde0
char *apitxt_DOYOUWANTTOABORT = "Do you want to cancel the Save?";

// GLOBAL: BIONICLE 0x609388
// STRING: BIONICLE 0x5dddc0
char *apitxt_DOYOUWANTTOABORTLOAD = "Do you want to cancel the Load?";

// GLOBAL: BIONICLE 0x60938c
// STRING: BIONICLE 0x5ddda8
char *apitxt_CONTINUEWITHOUTSAVING = "Continue without Saving";

// GLOBAL: BIONICLE 0x609394
// STRING: BIONICLE 0x5ddd8c
char *apitxt_GAMESAVING = "Saving game...";

// GLOBAL: BIONICLE 0x609398
// STRING: BIONICLE 0x5ddd7c
char *apitxt_GAMELOADING = "Loading game...";

// GLOBAL: BIONICLE 0x60939c
// STRING: BIONICLE 0x5ddd6c
char *apitxt_FAILEDTOLOAD = "Failed to Load";

// GLOBAL: BIONICLE 0x6093a0
// STRING: BIONICLE 0x5ddd5c
char *apitxt_FAILEDTOSAVE = "Failed to Save";

// GLOBAL: BIONICLE 0x6093a4
// STRING: BIONICLE 0x5ddd48
char *apitxt_FAILEDTOOVERWRITE = "Failed to Overwrite";

// GLOBAL: BIONICLE 0x6093a8
// STRING: BIONICLE 0x5ddd34
char *apitxt_NODATAAVAILABLE = "No %s data present";

// GLOBAL: BIONICLE 0x6093ac
// STRING: BIONICLE 0x5ddd14
char *apitxt_AUTOSAVE_ENABLED = "Autosave will now use Game %i";

// GLOBAL: BIONICLE 0x6093b0
// STRING: BIONICLE 0x5ddd00
char *apitxt_FORMATTINGCOMPLETE = "Formatting complete";

// GLOBAL: BIONICLE 0x6093b4
// STRING: BIONICLE 0x5ddcf0
char *apitxt_DELETECOMPLETE = "Delete complete";

// GLOBAL: BIONICLE 0x6093b8
// STRING: BIONICLE 0x5ddcc8
char *apitxt_NOTENOUGHSPACE = "Insufficient drive space to save games.";

/* The pulsating colour of the selected item: the flash colours blended by menu_pulsate. */
#define PULSE(a, b) ((int)((float)(a) * (1.0f - menu_pulsate) + (float)(b) * menu_pulsate))

// FUNCTION: BIONICLE 0x521d90
void MenuSmartTextEx(unsigned char *txt, float x, float y, float z, float scalex, float scaley, float scalez, int align, unsigned char r, unsigned char g, unsigned char b, float maxwidth, int maxlines, MESSAGEBOX *messagebox, int dummy, int alpha) {
    float sx;
    float sy;

    if (MenuDrawDropShadows != 0) {
        sx = scalex * 0.015f + x;
        sy = y - scaley * 0.015f;
        SmartTextEx2(txt, sx, sy, z, scalex, scaley, scalez, align, 0, 0, 0, maxwidth, maxlines, messagebox, dummy, alpha >> 2);
    }
    SmartTextEx(txt, x, y, z, scalex, scaley, scalez, align, r, g, b, maxwidth, maxlines, messagebox, dummy, alpha);
}

// FUNCTION: BIONICLE 0x521e70
void MenuText3DEx(unsigned char *txt, float x, float y, float z, float scalex, float scaley, float scalez, int align, unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    float sx;
    float sy;

    if (MenuDrawDropShadows != 0) {
        sx = scalex * 0.015f + x;
        sy = y - scaley * 0.015f;
        Text3DEx2(txt, sx, sy, z, scalex, scaley, scalez, align, 0, 0, 0, (a >> 2) & 0x3f);
    }
    Text3DEx(txt, x, y, z, scalex, scaley, scalez, align, r, g, b, a);
}

// FUNCTION: BIONICLE 0x521f20
void MenuInitialise(MENUFNINFO *gamemenus, int numgamemenus, int Languages, void (*fn)(float x, float y, int highlight, int slot), int fadeenabled, int shadowenabled) {
    char buf[64];
    int i;

    if (numgamemenus + 25 > 100) {
        numgamemenus = 75;
    }
    for (i = 0; i < numgamemenus; i++) {
        MenuInfo[25 + i] = gamemenus[i];
    }
    MenusUsed = numgamemenus + 25;
    // STRING: BIONICLE 0x5ddf78
    sprintf(buf, "Menus used: %d", MenusUsed);
    MenuLanguages = Languages;
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    MenuHeader[0] = 0;
    if (fn != NULL) {
        drawslotinfofn = fn;
    }
    MenuFadeEnabled = fadeenabled;
    MenuDrawDropShadows = shadowenabled;
    PcInput_SetKeyboardUiOverride(-1);
}

// FUNCTION: BIONICLE 0x522000
void MenuSetColours(unsigned char normalr, unsigned char normalg, unsigned char normalb, unsigned char entryr, unsigned char entryg, unsigned char entryb, unsigned char headerr, unsigned char headerg, unsigned char headerb, unsigned char warnr, unsigned char warng, unsigned char warnb, unsigned char flash0r, unsigned char flash0g, unsigned char flash0b, unsigned char flash1r, unsigned char flash1g, unsigned char flash1b) {
    MENUNORMALR = normalr;
    MENUNORMALG = normalg;
    MENUNORMALB = normalb;
    MENUENTRYR = entryr;
    MENUENTRYG = entryg;
    MENUENTRYB = entryb;
    MENUHEADERR = headerr;
    MENUHEADERG = headerg;
    MENUHEADERB = headerb;
    MENUWARNR = warnr;
    MENUWARNG = warng;
    MENUWARNB = warnb;
    MENUFLASH0R = flash0r;
    MENUFLASH0G = flash0g;
    MENUFLASH0B = flash0b;
    MENUFLASH1R = flash1r;
    MENUFLASH1G = flash1g;
    MENUFLASH1B = flash1b;
}

// FUNCTION: BIONICLE 0x5220b0
void MenuSetPulsateSpeed(float speed) {
    menu_pulsate_speed = speed;
}

// FUNCTION: BIONICLE 0x5220c0
void MenuReset(void) {
    memset(GameMenu, 0, sizeof(GameMenu));
    GameMenu[0].menu = -1;
    GameMenu[0].sfx = -1;
    GameMenuLevel = 0;
    PcInput_SetKeyboardUiOverride(-1);
}

// FUNCTION: BIONICLE 0x522100
void MenuRegisterSoundFX(int move, int select, int back, int noentry) {
    MENUSFX_MENUMOVE = move;
    MENUSFX_MENUSELECT = select;
    MENUSFX_MENUBACK = back;
    MENUSFX_MENUNOENTRY = noentry;
}

/* Remembers the cursor position in the menu's type, for those that keep one. */
// FUNCTION: BIONICLE 0x522130
void MenuSaveMemory(MENU *menu) {
    if (menu->menu != -1) {
        if (MenuInfo[menu->menu].memory_x != -1) {
            MenuInfo[menu->menu].memory_x = menu->x;
        }
        if (MenuInfo[menu->menu].memory_y != -1) {
            MenuInfo[menu->menu].memory_y = menu->y;
        }
    }
}

// FUNCTION: BIONICLE 0x522180
MENU *NewMenu(int menucode, int y, int level) {
    MENU *menu;
    int parent_menu;
    int menu_index;
    int i;
    short bound;

    i = 0;
    menu_index = -1;
    PcInput_SetKeyboardUiOverride(1);
    CurrentMenuId = menucode;
    for (i = 0; i < MenusUsed; i++) {
        if (MenuInfo[i].id == menucode) {
            menu_index = i;
            break;
        }
    }
    GameMenu[GameMenuLevel].post = 0;
    parent_menu = GameMenu[GameMenuLevel].menu;
    if (GameMenu[GameMenuLevel].menu != -1) {
        if (MenuInfo[GameMenu[GameMenuLevel].menu].memory_x != -1) {
            MenuInfo[GameMenu[GameMenuLevel].menu].memory_x = GameMenu[GameMenuLevel].x;
        }
        if (MenuInfo[GameMenu[GameMenuLevel].menu].memory_y != -1) {
            MenuInfo[GameMenu[GameMenuLevel].menu].memory_y = GameMenu[GameMenuLevel].y;
        }
    }
    if (menu_index != -1) {
        GameMenuLevel++;
        if (GameMenuLevel >= 10) {
            GameMenuLevel--;
        }
        menu = &GameMenu[GameMenuLevel];
        menu->pre = 1;
        menu->dummy = 1;
        MenuStopDraw = 1;
        menu->parent_menu = parent_menu;
        menu->menu_time = 0.0f;
        menu->item_time = 0.0f;
        menu->x_min = 0;
        menu->y_min = 0;
        menu->x_max = 0;
        menu->y_max = 0;
        menu->xscroll = 0;
        menu->draw_i = 0;
        menu->init = 0;
        menu->next_menu = 0;
        menu->usebothpads = 0;
        menu->menu = menu_index;
        if (MenuInfo[menu->menu].id != -1 && MenuInfo[menu->menu].drawfn != NULL) {
            MenuInfo[menu->menu].drawfn(menu);
        }
        menu->y_max = menu->draw_i - 1;
        MenuStopDraw = 0;
        if (y < menu->y_min || y > menu->y_max) {
            menu->y = 0;
        } else {
            menu->y = y;
        }
        menu->x = 0;
        if (MenuInfo[menu->menu].enterfn != NULL) {
            MenuInfo[menu->menu].enterfn(menu);
        }
        if (MenuInfo[menu->menu].memory_x != -1) {
            menu->x = MenuInfo[menu->menu].memory_x;
        }
        if (menu->x < (bound = menu->x_min) || (bound = menu->x_max, menu->x > bound)) {
            menu->x = bound;
        }
        if (menu->y_min <= y && y <= menu->y_max) {
            menu->menu_time = 0.0f;
            menu->item_time = 0.0f;
            menu->itemwait_duration = 0.0f;
            menu->itemwait_time = 0.0f;
            MenuAlpha = 0.0f;
            MenuA = 0;
            menu->y = y;
            menu->itemwait_menu = -1;
            return menu;
        }
        if (MenuInfo[menu->menu].memory_y != -1) {
            menu->y = MenuInfo[menu->menu].memory_y;
        }
        if (menu->y < (bound = menu->y_min) || (bound = menu->y_max, menu->y > bound)) {
            menu->y = bound;
        }
        menu->menu_time = 0.0f;
        menu->item_time = 0.0f;
        menu->itemwait_duration = 0.0f;
        menu->itemwait_time = 0.0f;
        MenuAlpha = 0.0f;
        MenuA = 0;
        menu->itemwait_menu = -1;
        return menu;
    }
    GameMenu[GameMenuLevel].menu = -1;
    GameMenu[GameMenuLevel].sfx = -1;
    MenuAlpha = 0.0f;
    MenuA = 0;
    return NULL;
}

/* Leaves the current menu, with its exit function, and returns to the one below: that one's
 * enter function runs again. Without a menu left, the keyboard override goes. */
// FUNCTION: BIONICLE 0x5223f0
void BackupMenu(void) {
    MENU *menu;
    MENU *child;

    child = &GameMenu[GameMenuLevel];
    if (MenuInfo[child->menu].exitfn != NULL) {
        MenuInfo[child->menu].exitfn(child);
    }
    if (child->menu != -1) {
        if (MenuInfo[child->menu].memory_x != -1) {
            MenuInfo[child->menu].memory_x = child->x;
        }
        if (MenuInfo[child->menu].memory_y != -1) {
            MenuInfo[child->menu].memory_y = child->y;
        }
    }
    GameMenuLevel--;
    child->menu = -1;
    child->dummy = 0;
    child->post = 0;
    child->pre = 1;
    menu = &GameMenu[GameMenuLevel];
    menu->pre = 1;
    menu->dummy = 1;
    menu->sfx = MENUSFX_MENUBACK;
    menu->init = 0;
    menu->next_menu = 0;
    menu->menu_time = 0.0f;
    if (menu->menu != -1) {
        if (MenuInfo[menu->menu].enterfn != NULL) {
            MenuInfo[menu->menu].enterfn(menu);
        }
    }
    MenuAlpha = 0.0f;
    MenuA = 0;
    if (GameMenuLevel == 0) {
        PcInput_SetKeyboardUiOverride(-1);
    }
}

/* BackupMenu without the enter function of the menu returned to (and, if the level is 0
 * before the call, without doing anything). */
// FUNCTION: BIONICLE 0x5224f0
void BackupMenuNoFn(void) {
    MENU *menu;
    MENU *child;

    if (GameMenuLevel != 0) {
        child = &GameMenu[GameMenuLevel];
        if (MenuInfo[child->menu].exitfn != NULL) {
            MenuInfo[child->menu].exitfn(child);
        }
        MenuSaveMemory(child);
        GameMenuLevel--;
        child->menu = -1;
        child->dummy = 0;
        child->post = 0;
        child->pre = 1;
        menu = &GameMenu[GameMenuLevel];
        menu->pre = 1;
        menu->dummy = 1;
        menu->sfx = MENUSFX_MENUBACK;
        menu->init = 0;
        menu->next_menu = 0;
        menu->menu_time = 0.0f;
        if (GameMenuLevel == 0) {
            PcInput_SetKeyboardUiOverride(-1);
        }
        MenuAlpha = 0.0f;
        MenuA = 0;
    }
}

// FUNCTION: BIONICLE 0x5225b0
void MenuRepeat(int *key, int *out, float *time, unsigned char *count, float delay, float frametime) {
    if (*key != 0) {
        if (*time > 0.0f) {
            *time = *time - frametime;
            if (*time <= 0.0f) {
                *out = 1;
                *time = delay;
                (*count)++;
            }
        }
    } else {
        *time = 0.5f;
        *count = 0;
    }
}

// FUNCTION: BIONICLE 0x522620
int UpdateMenu(unsigned int padbits, unsigned int padbits_db, unsigned int l_bits, unsigned int l_bits_db, float frametime, int BUTTON_MENUSELECT, int BUTTON_MENUCANCEL, int BUTTON_START, int BUTTON_SELECT) {
    int old;
    int sfx;
    int UP;
    int DOWN;
    int LEFT;
    int RIGHT;
    int SELECT;
    int CANCEL;
    int FASTUP;
    int FASTDOWN;
    int FASTLEFT;
    int FASTRIGHT;
    int START;
    int SELECTBUTTON;
    int LEFT1;
    int RIGHT1;
    int bits;
    int bits_db;
    int UP2;
    int DOWN2;
    MENU *menu;
    short x_min;
    short x_max;
    short y_min;
    short y_max;
    int moved;

    menu = &GameMenu[GameMenuLevel];
    old = 0;
    MenuResult = 0;
    if (MenuFadeEnabled == 0 || (MenuAlpha < 1.0f && (MenuAlpha = frametime + frametime + MenuAlpha, MenuAlpha > 1.0f))) {
        MenuAlpha = 1.0f;
    }
    MenuA = (int)(NU_SIN_LUT((int)(MenuAlpha * 16384.0f)) * 128.0f);
    if (menu_pulsate_speed > 0.0f) {
        menu_pulsate_angle += (int)(menu_pulsate_speed * frametime * 65536.0f);
        menu_pulsate = (NU_SIN_LUT(menu_pulsate_angle) + 1.0f) * 0.5f;
    } else {
        menu_pulsate = 0.0f;
    }
    menu->sfx = -1;
    if (sfx_wait > 0.0f) {
        sfx_wait = sfx_wait - frametime;
    }
    if (menu->menu == -1) {
        return 0;
    }
    sfx = -1;
    bits = padbits;
    bits_db = padbits_db;
    if ((bits & 0xf000) == 0) {
        bits = bits | l_bits;
    }
    if ((bits_db & 0xf000) == 0) {
        bits_db = bits_db | l_bits_db;
    }
    UP = bits_db & 0x1000;
    DOWN = bits_db & 0x4000;
    LEFT = bits_db & 0x8000;
    RIGHT = bits_db & 0x2000;
    FASTUP = bits & 0x1000;
    if (fastup_lock != 0) {
        if (FASTUP == 0) {
            fastup_lock = 0;
        } else {
            FASTUP = 0;
        }
    }
    FASTDOWN = bits & 0x4000;
    if (fastdown_lock != 0) {
        if (FASTDOWN == 0) {
            fastdown_lock = 0;
        } else {
            FASTDOWN = 0;
        }
    }
    FASTLEFT = bits & 0x8000;
    if (fastleft_lock != 0) {
        if (FASTLEFT == 0) {
            fastleft_lock = 0;
        } else {
            FASTLEFT = 0;
        }
    }
    FASTRIGHT = bits & 0x2000;
    if (fastright_lock != 0) {
        if (FASTRIGHT == 0) {
            fastright_lock = 0;
        } else {
            FASTRIGHT = 0;
        }
    }
    RIGHT1 = bits_db & 8;
    SELECT = bits_db & BUTTON_MENUSELECT;
    CANCEL = bits_db & BUTTON_MENUCANCEL;
    LEFT1 = bits_db & 4;
    START = bits_db & BUTTON_START;
    SELECTBUTTON = bits_db & BUTTON_SELECT;
    if (menu->item_time == 0.0f) {
        CANCEL = 0;
        SELECT = 0;
    }
    if (UP != 0 && DOWN != 0) {
        DOWN = 0;
        UP = 0;
    }
    if (LEFT != 0 && RIGHT != 0) {
        RIGHT = 0;
        LEFT = 0;
    }
    if (FASTUP != 0 && FASTDOWN != 0) {
        FASTDOWN = 0;
        FASTUP = 0;
    }
    if (FASTLEFT != 0 && FASTRIGHT != 0) {
        FASTRIGHT = 0;
        FASTLEFT = 0;
    }
    if (LEFT1 != 0 && RIGHT1 != 0) {
        RIGHT1 = 0;
        LEFT1 = 0;
    }
    UP2 = UP;
    DOWN2 = DOWN;
    if (menu->disable != 0) {
        UP = 0;
        DOWN = 0;
        START = 0;
        SELECT = 0;
        CANCEL = 0;
    }
    MenuRepeat(&FASTUP, &UP, &menu->up_repeat_time, &menu->up_repeat_count, 0.1f, frametime);
    MenuRepeat(&FASTDOWN, &DOWN, &menu->down_repeat_time, &menu->down_repeat_count, 0.1f, frametime);
    MenuRepeat(&FASTLEFT, &LEFT, &menu->left_repeat_time, &menu->left_repeat_count, 0.1f, frametime);
    MenuRepeat(&FASTRIGHT, &RIGHT, &menu->right_repeat_time, &menu->right_repeat_count, 0.1f, frametime);
    x_max = menu->x_max;
    x_min = menu->x_min;
    y_max = menu->y_max;
    y_min = menu->y_min;
    if (menu->itemwait_time < menu->itemwait_duration) {
        menu->itemwait_time = frametime + menu->itemwait_time;
        CANCEL = 0;
        SELECT = 0;
        if (menu->itemwait_duration <= menu->itemwait_time) {
            menu->itemwait_time = menu->itemwait_duration;
            if (menu->itemwait_menu != -1) {
                NewMenu(menu->itemwait_menu, -1, -1);
            }
        }
    } else {
        old = menu->y;
        moved = 0;
        if (menu->y < y_min) {
            menu->y = y_min;
            moved = 1;
        } else if (menu->y > menu->y_max) {
            menu->y = menu->y_max;
            moved = 1;
        } else if (MenuInfo[menu->menu].wrap == 0) {
            if (DOWN != 0 && menu->y < menu->y_max) {
                menu->y = menu->y + 1;
            } else if (UP != 0 && menu->y > y_min) {
                menu->y = menu->y - 1;
            }
        } else if (DOWN == 0) {
            if (UP != 0) {
                menu->y = menu->y - 1;
                if (menu->y < y_min) {
                    menu->y = menu->y_max;
                }
            }
        } else {
            menu->y = menu->y + 1;
            if (menu->y > menu->y_max) {
                menu->y = y_min;
            }
        }
        if (menu->y != old) {
            menu->item_time = 0.0f;
            if (moved == 0) {
                sfx = MENUSFX_MENUMOVE;
            }
        }
        if (menu->xscroll == 1 || (menu->xscroll == 2 && menu->y == 0) ||
            (menu->xscroll == 3 && menu->y != menu->y_max)) {
            old = menu->x;
            if (menu->x < x_min) {
                menu->x = x_min;
            } else if (menu->x > menu->x_max) {
                menu->x = menu->x_max;
            }
            if (RIGHT != 0 && menu->x < menu->x_max) {
                menu->x = menu->x + 1;
            } else if (LEFT != 0 && x_min < menu->x) {
                menu->x = menu->x - 1;
            }
            if (menu->x != old) {
                menu->item_time = 0.0f;
                sfx = MENUSFX_MENUMOVE;
            }
        }
    }
    menu->j = menu->x;
    menu->menu_time = frametime + menu->menu_time;
    menu->sfx = sfx;
    menu->i = menu->y;
    menu->item_time = frametime + menu->item_time;
    menu->LEFT = LEFT;
    menu->old = old;
    menu->RIGHT = RIGHT;
    menu->UP = UP2;
    menu->DOWN = DOWN2;
    menu->bits = bits;
    menu->bits_db = bits_db;
    menu->SELECT = SELECT;
    menu->CANCEL = CANCEL;
    menu->FASTUP = FASTUP;
    menu->FASTDOWN = FASTDOWN;
    menu->FASTLEFT = FASTLEFT;
    menu->FASTRIGHT = FASTRIGHT;
    menu->START = START;
    menu->SELECTBUTTON = SELECTBUTTON;
    menu->LEFT1 = LEFT1;
    menu->RIGHT1 = RIGHT1;
    menu->y_count = y_max - y_min + 1;
    menu->x_count = x_max - x_min + 1;
    if (MenuInfo[menu->menu].updatefn != NULL) {
        MenuInfo[menu->menu].updatefn(menu);
    }
    if (menu->sfx != -1 && menu->disable == 0) {
        PlaySfxById(menu->sfx, NULL);
        menu->sfx = -1;
    }
    return MenuResult;
}

// FUNCTION: BIONICLE 0x522c90
void DrawMenuHeader(void) {
    if (MenuDisableHeaders == 0) {
        MenuSmartTextEx(MenuHeader, 0.0f, MENUTOPY, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, header_r, header_g, header_b, 1.2f, 1, NULL, 0, MenuA);
    }
}

// FUNCTION: BIONICLE 0x522cf0
void DrawMenuEntryEx(MENU *menu, char *txt, unsigned char alpha) {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    float scale;
    float dy;

    if (alpha > 0x80) {
        alpha = 0x80;
    }
    if (menu->scale == 0.0f) {
        scale = MENUTEXTSCALE;
    } else {
        scale = menu->scale;
    }
    scale = scale * dme_sy;
    if (menu->dy == 0.0f) {
        dy = MENUDY;
    } else {
        dy = menu->dy;
    }
    dy = dy * dme_sy;
    if (menu->backdropVec != NULL) {
        Text3DEx2(txt, menu->backdropVec->x * menu->backdropScale + menu->draw_x, menu->backdropVec->y * menu->backdropScale + menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, dme_align, 0, 0, 0, alpha >> 2);
    }
    if (menu->draw_i >= menu->y_min && menu->draw_i <= menu->y_max) {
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
        if (menu->backdropVec == NULL) {
            MenuText3DEx(txt, menu->draw_x, menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, dme_align, r, g, b, alpha);
        } else {
            Text3DEx(txt, menu->draw_x, menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, dme_align, r, g, b, alpha);
        }
    }
    menu->draw_i = menu->draw_i + 1;
    menu->draw_y = dy + menu->draw_y;
    dme_sx = 1.0f;
    dme_sy = 1.0f;
    dme_rgb = 0;
    dme_align = 0;
}

// FUNCTION: BIONICLE 0x523060
void DrawMenu(int paused) {
    MENU *menu;
    float oldbaseline;
    VUFNT *font;

    if (apisave_6c956c != 0 || apisave_6c9574 > 0.0f || apisave_6c9570 > 0.0f) {
        if (apisave_6c95f4 != NULL) {
            apisave_6c95f4();
            return;
        }
    } else {
        menu = &GameMenu[GameMenuLevel];
        if (menu->menu != -1) {
            font = (VUFNT *)(SmartTextFont != NULL ? SmartTextFont : QFont2D);
            oldbaseline = font->baseline;
            font = (VUFNT *)(SmartTextFont != NULL ? SmartTextFont : QFont2D);
            font->baseline = 0.0f;
            menu->draw_i = menu->y_min;
            menu->draw_f = 1.0f;
            menu->draw_z = 1.0f;
            menu->draw_dx = 0.0f;
            menu->draw_x = 0.0f;
            menu->paused = paused;
            MenuHeader[0] = 0;
            menu->draw_dy = (float)(menu->y_max - menu->y_min) * MENUDY * 0.5f;
            menu->draw_y = -menu->draw_dy;
            if (predrawfn != NULL) {
                predrawfn(menu);
            }
            if (MenuInfo[menu->menu].drawfn != NULL) {
                MenuInfo[menu->menu].drawfn(menu);
            }
            if (headerdrawfn != NULL) {
                headerdrawfn();
            }
            font = (VUFNT *)(SmartTextFont != NULL ? SmartTextFont : QFont2D);
            font->baseline = oldbaseline;
        }
    }
}

// FUNCTION: BIONICLE 0x5231b0
void MenuEnterSave(MENU *menu) {
    apisave_6c95dc = 0;
    Menu_InSaveFlow = 1;
    Menu_LastFlow = 2;
    if (SAVESLOTS <= 6) {
        menu->x_max = (short)SAVESLOTS - 1;
    } else {
        menu->x_max = (short)apisave_6c9604;
        if (apisave_6c9604 == SAVESLOTS || apisave_617170 < apisave_609eb8) {
            menu->x_max = menu->x_max - 1;
        }
    }
    menu->xscroll = 2;
    lastslot = 0;
    slideleft = 0;
    slideright = 0;
    NuStrCpy(MenuHeader, apitxt_SAVEGAME);
    header_b = MENUHEADERB;
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    menu->y_max = 1;
    if (apisave_61716c != 2) {
        NewMenu(0x3ea, -1, -1);
        return;
    }
    if (apisave_34b72bc != 0) {
        NewMenu(0x3fb, -1, -1);
        return;
    }
    if (apisave_617174 == 0) {
        NewMenu(0x3ee, 1, -1);
        return;
    }
    if (saveload_savepresent == 0 && apisave_617170 < apisave_609eb4) {
        NewMenu(0x3eb, -1, -1);
        return;
    }
    if (Menu_InHeaderSave != 0) {
        apisave_6c9540 = -1;
        NewMenu(0x3f0, 1, -1);
    }
}

// FUNCTION: BIONICLE 0x5234d0
void APIMenuDrawGameState(float x, float y, int highlight, int slot) {
    int r;
    int g;
    int b;
    char txt[32];
    float inv;
    char *s;

    if (highlight != 0) {
        r = MENUFLASH1R;
        g = MENUFLASH1G;
        b = MENUFLASH1B;
        if (menu_flash != 0) {
            r = MENUFLASH0R;
            g = MENUFLASH0G;
            b = MENUFLASH0B;
        }
        if (menu_pulsate > 0.0f) {
            inv = 1.0f - menu_pulsate;
            r = (int)((float)MENUFLASH1R * inv + (float)MENUFLASH0R * menu_pulsate);
            g = (int)((float)MENUFLASH1G * inv + (float)MENUFLASH0G * menu_pulsate);
            b = (int)((float)MENUFLASH1B * inv + (float)MENUFLASH0B * menu_pulsate);
        }
    } else {
        r = MENUFLASH1R;
        g = MENUFLASH1G;
        b = MENUFLASH1B;
    }
    // STRING: BIONICLE 0x5ddf88
    sprintf(txt, "%s %i", apitxt_SLOT, slot + 1);
    MenuText3DEx(txt, x, y, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, r, g, b, MenuA);
    s = apitxt_PRESENT;
    r = MENUNORMALR;
    g = MENUNORMALG;
    b = MENUNORMALB;
    if (saveload_slotused[slot] == 0) {
        s = apitxt_NOSPACE;
        r = MENUWARNR;
        g = MENUWARNG;
        b = MENUWARNB;
        if (apisave_609eb8 <= apisave_617170) {
            s = apitxt_EMPTY;
            r = MENUNORMALR;
            g = MENUNORMALG;
            b = MENUNORMALB;
        }
    }
    MenuSmartTextEx(s, x, MENUTEXTSCALE * 0.5f + y, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, r, g, b, 0.4f, 2, NULL, 0, MenuA);
}

// FUNCTION: BIONICLE 0x523790
void APIMenuDrawMemCardSlots(MENU *menu, float y) {
    float x;
    int i;
    int highlight;
    int leftslot;
    int rightslot;
    float arrsize;
    int r;
    int g;
    int b;
    int maxslots;

    if (slideright > 0) {
        slideright--;
    }
    if (slideleft > 0) {
        slideleft--;
    }
    if (SAVESLOTS < 4) {
        leftslot = 0;
        rightslot = SAVESLOTS - 1;
    } else {
        if (lastslot != menu->x) {
            if (lastslot > menu->x) {
                slideright = 10;
                lastslot = menu->x;
            } else {
                slideleft = 10;
                lastslot = menu->x;
            }
        }
        leftslot = menu->x - 2;
        rightslot = menu->x + 2;
    }
    if (SAVESLOTS < 7) {
        maxslots = SAVESLOTS;
    } else {
        maxslots = apisave_6c9604;
    }
    if (SAVESLOTS < 4) {
        x = (float)(SAVESLOTS - 1) * -0.25f;
    } else {
        x = ((float)slideleft * 0.5f) / 10.0f + ((0.0f - (float)(menu->x - leftslot) * 0.5f) - ((float)slideright * 0.5f) / 10.0f);
    }
    for (i = leftslot; i <= rightslot; i++) {
        if (menu->y == menu->y_min && menu->x == i && slideleft == 0 && slideright == 0) {
            highlight = 1;
        } else {
            highlight = 0;
        }
        if (i >= 0 && i <= menu->x_max) {
            if (i < maxslots) {
                drawslotinfofn(x, y, highlight, i);
            } else {
                if (menu->x == maxslots && menu->y == 0) {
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
                }
                MenuText3DEx(apitxt_NEWSAVE, x, y, 1.0f, MENUTEXTSCALE * 0.75f, MENUTEXTSCALE * 0.75f, MENUTEXTSCALE, 0, r, g, b, MenuA);
            }
        }
        x = x + 0.5f;
    }
    if (menu->y == 0) {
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
    }
    arrsize = MENUTEXTSCALE + MENUTEXTSCALE;
    if (leftslot > 0) {
        // STRING: BIONICLE 0x5cfc38
        MenuText3DEx("<", -0.8f, y, 1.0f, arrsize, arrsize, arrsize, 0, r, g, b, MenuA);
    }
    if (rightslot < menu->x_max) {
        // STRING: BIONICLE 0x5dad70
        MenuText3DEx(">", 0.8f, y, 1.0f, arrsize, arrsize, arrsize, 0, r, g, b, MenuA);
    }
}

// FUNCTION: BIONICLE 0x524f20
int MenuInMemoryCard(void) {
    if (GameMenuLevel != -1 && MenuInfo[GameMenu[GameMenuLevel].menu].id >= 1000 && MenuInfo[GameMenu[GameMenuLevel].menu].id < 0x401) {
        return 1;
    }
    return 0;
}

/* A menu entry's text, at the menu's current alpha. */
// FUNCTION: BIONICLE 0x524f60
void DrawMenuEntry(MENU *menu, char *txt) {
    DrawMenuEntryEx(menu, txt, MenuA);
}

/* Opens the system options menu (menu code 0x3ff) from the in-game GUI; the PC's own menu
 * entry point (not in the PS2 list; name ours). The three words are state the options
 * screens read, named by address. */
extern int menu_6c978c;
extern int menu_6c9790;
extern int menu_6c9794;
extern int menu_3546c24;

// FUNCTION: BIONICLE 0x526490
void MenuCallSystemOptions(int a) {
    menu_6c9794 = a;
    menu_3546c24 = 0;
    menu_6c9790 = menu_6c978c;
    NewMenu(0x3ff, 0, -1);
}
