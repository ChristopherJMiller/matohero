#ifndef APIMENU_H
#define APIMENU_H

#include "nuvec.h"
#include "nutrig.h"
#include "gui/gamemenu/apitext.h"

/* PS2: gameapi/gui/gamemenu/apimenu.c. The game's menu stack: each level is a MENU the
 * menu functions (MENUFNINFO: enter, draw, update, exit) work on. UpdateMenu reads the pad,
 * moves the cursor and fills the menu's input fields; DrawMenu runs the draw function with
 * the menu's draw_* cursor. Layouts from the PS2 prototype. */

typedef struct MENU_s {
    float menu_time;
    float item_time;
    short x;
    short y;
    short x_min;
    short y_min;
    short x_max;
    short y_max;
    short menu;
    signed char parent_menu;
    signed char itemwait_menu;
    float itemwait_time;
    float itemwait_duration;
    float up_repeat_time;
    float down_repeat_time;
    float left_repeat_time;
    float right_repeat_time;
    unsigned char up_repeat_count;
    unsigned char down_repeat_count;
    unsigned char left_repeat_count;
    unsigned char right_repeat_count;
    int i;
    int j;
    int old;
    int bits;
    int bits_db;
    int x_count;
    int y_count;
    int sfx;
    int usebothpads;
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
    int draw_i;
    float draw_f;
    float draw_x;
    float draw_y;
    float draw_z;
    float draw_dx;
    float draw_dy;
    float main_y;
    int paused;
    int init;
    int dummy;
    int pre;
    int post;
    int next_menu;
    NUVEC *backdropVec;
    float backdropScale;
    float dx;
    float scale;
    float dy;
    int disable;
    int xscroll;
} MENU;

typedef struct MENUFNINFO_s {
    int id;
    void (*enterfn)(MENU *menu);
    void (*drawfn)(MENU *menu);
    void (*updatefn)(MENU *menu);
    void (*exitfn)(MENU *menu);
    short memory_x;
    short memory_y;
    char wrap;
} MENUFNINFO;

extern int MenuStopDraw;
extern int GameMenuLevel;
extern MENU GameMenu[10];
extern MENUFNINFO MenuInfo[100];
/* The save/load texts (loaded by LoadTCRStrings in game/main.cpp). */
extern char *apiGameName;
extern char *apitxt_YES;
extern char *apitxt_NO;
extern char *apitxt_OK;
extern char *apitxt_CANCEL;
extern char *apitxt_RETRY;
extern char *apitxt_SLOT;
extern char *apitxt_PRESENT;
extern char *apitxt_EMPTY;
extern char *apitxt_NOSPACE;
extern char *apitxt_CONTINUE;
extern char *apitxt_SAVEGAME;
extern char *apitxt_LOADGAME;
extern char *apitxt_DELETEGAME;
extern char *apitxt_GAMESAVED;
extern char *apitxt_GAMELOADED;
extern char *apitxt_DELETING;
extern char *apitxt_FORMATTING;
extern char *apitxt_GAMEOVERWRITING;
extern char *apitxt_CORRUPTLOAD;
extern char *apitxt_CONFIRMLOAD;
extern char *apitxt_CONFIRMSAVE;
extern char *apitxt_CONFIRMOVERWRITE;
extern char *apitxt_DOYOUWANTTOSTART;
extern char *apitxt_DOYOUWANTTOABORT;
extern char *apitxt_DOYOUWANTTOABORTLOAD;
extern char *apitxt_CONTINUEWITHOUTSAVING;
extern char *apitxt_NEWSAVE;
extern char *apitxt_GAMESAVING;
extern char *apitxt_GAMELOADING;
extern char *apitxt_FAILEDTOLOAD;
extern char *apitxt_FAILEDTOSAVE;
extern char *apitxt_FAILEDTOOVERWRITE;
extern char *apitxt_NODATAAVAILABLE;
extern char *apitxt_AUTOSAVE_ENABLED;
extern char *apitxt_FORMATTINGCOMPLETE;
extern char *apitxt_DELETECOMPLETE;
extern char *apitxt_NOTENOUGHSPACE;

/* The menu's colours, text scale and the next entry's overrides (defined in apimenu.c). */
extern float MENUTEXTSCALE;
extern unsigned char MENUNORMALR, MENUNORMALG, MENUNORMALB;
extern unsigned char MENUENTRYR, MENUENTRYG, MENUENTRYB;
extern unsigned char MENUFLASH0R, MENUFLASH0G, MENUFLASH0B;
extern unsigned char MENUFLASH1R, MENUFLASH1G, MENUFLASH1B;
extern float dme_sx;
extern float dme_sy;
extern int dme_rgb;
extern int dme_align;
extern unsigned char dme_r, dme_g, dme_b;
extern int menu_flash;
extern float menu_pulsate;

/* A colour channel between the two flash colours, by how far the pulse is. */
#define PULSE(a, b) ((int)((float)(a) * (1.0f - menu_pulsate) + (float)(b) * menu_pulsate))

void MenuSmartTextEx(unsigned char *txt, float x, float y, float z, float scalex, float scaley, float scalez, int align,
                     unsigned char r, unsigned char g, unsigned char b, float maxwidth, int maxlines,
                     MESSAGEBOX *messagebox, int dummy, int alpha);
void MenuText3DEx(unsigned char *txt, float x, float y, float z, float scalex, float scaley, float scalez, int align,
                  unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void MenuInitialise(MENUFNINFO *gamemenus, int numgamemenus, int Languages, void (*fn)(float x, float y, int highlight, int slot), int fadeenabled, int shadowenabled);
void MenuSetColours(unsigned char normalr, unsigned char normalg, unsigned char normalb, unsigned char entryr, unsigned char entryg, unsigned char entryb, unsigned char headerr, unsigned char headerg, unsigned char headerb, unsigned char warnr, unsigned char warng, unsigned char warnb, unsigned char flash0r, unsigned char flash0g, unsigned char flash0b, unsigned char flash1r, unsigned char flash1g, unsigned char flash1b);
void MenuSetPulsateSpeed(float speed);
void MenuReset(void);
void MenuRegisterSoundFX(int move, int select, int back, int noentry);
MENU *NewMenu(int menucode, int y, int level);
void MenuSaveMemory(MENU *menu);
void BackupMenu(void);
void BackupMenuNoFn(void);
void MenuRepeat(int *key, int *out, float *time, unsigned char *count, float delay, float frametime);
int UpdateMenu(unsigned int padbits, unsigned int padbits_db, unsigned int l_bits, unsigned int l_bits_db, float frametime, int BUTTON_MENUSELECT, int BUTTON_MENUCANCEL, int BUTTON_START, int BUTTON_SELECT);
void DrawMenuHeader(void);
void DrawMenuEntryEx(MENU *menu, char *txt, unsigned char alpha);
void DrawMenuEntry(MENU *menu, char *txt);

/* apisave.c */
unsigned int ChecksumSaveData(void *data, int size);
void DrawMenu(int paused);
void MenuEnterSave(MENU *menu);
void APIMenuDrawGameState(float x, float y, int highlight, int slot);
void APIMenuDrawMemCardSlots(MENU *menu, float y);
int MenuInMemoryCard(void);

#endif
