#include "gui/gamemenu/apimenu.h"
#include "gui/gamemenu/apisave.h"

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
extern int DAT_006c95d8;
extern int DAT_006c957c;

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
float MENUDY = -0.10664f;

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
unsigned char MENUFLASH0B = 0xff;

// GLOBAL: BIONICLE 0x609301
unsigned char MENUFLASH1R = 0x7f;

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

/* The menus' functions by id: the save and load screens (1000-1021), the PC's control screens
 * (1022-1024: their draw and update functions are not decompiled yet, so NULL here). The
 * empty entries are the one empty function the linker folded them into (0x5af030). */
void NuEmptyFolded(void);
void PcCtlReadPads(void);
void MenuDrawAutoSaveCancel(MENU *menu);
void MenuDrawAutoSaveWarning(MENU *menu);
void MenuDrawDeleting(MENU *menu);
void MenuDrawFileCorrupt(MENU *menu);
void MenuDrawFormatting(MENU *menu);
void MenuDrawInsertCard(MENU *menu);
void MenuDrawLoad(MENU *menu);
void MenuDrawLoadCancel(MENU *menu);
void MenuDrawLoadConfirm(MENU *menu);
void MenuDrawLoading(MENU *menu);
void MenuDrawNoData(MENU *menu);
void MenuDrawNoMemoryCard(MENU *menu);
void MenuDrawNotEnoughSpace(MENU *menu);
void MenuDrawSave(MENU *menu);
void MenuDrawSaveCancel(MENU *menu);
void MenuDrawSaveConfirm(MENU *menu);
void MenuDrawSaving(MENU *menu);
void MenuEnterAutoSaveCancel(MENU *menu);
void MenuEnterAutoSaveWarning(MENU *menu);
void MenuEnterCardWarning(MENU *menu);
void MenuEnterHeaderSave(MENU *menu);
void MenuEnterLoad(MENU *menu);
void MenuEnterSave(MENU *menu);
void MenuEnterSaveConfirm(MENU *menu);
void MenuEnterStartNewGame(MENU *menu);
void MenuExitCardWarning(MENU *menu);
void MenuExitLoad(MENU *menu);
void MenuExitSave(MENU *menu);
void MenuUpdateAutoSaveCancel(MENU *menu);
void MenuUpdateAutoSaveWarning(MENU *menu);
void MenuUpdateCardWarning(MENU *menu);
void MenuUpdateDeleting(MENU *menu);
void MenuUpdateDoNotRemoveCard(MENU *menu);
void MenuUpdateFileCorrupt(MENU *menu);
void MenuUpdateFormatConfirm(MENU *menu);
void MenuUpdateFormatting(MENU *menu);
void MenuUpdateInsertCard(MENU *menu);
void MenuUpdateLoad(MENU *menu);
void MenuUpdateLoadConfirm(MENU *menu);
void MenuUpdateLoading(MENU *menu);
void MenuUpdateNoData(MENU *menu);
void MenuUpdateNoMemoryCard(MENU *menu);
void MenuUpdateNotEnoughSpace(MENU *menu);
void MenuUpdateSave(MENU *menu);
void MenuUpdateSaveCancel(MENU *menu);
void MenuUpdateSaveConfirm(MENU *menu);
void MenuUpdateSaving(MENU *menu);
// GLOBAL: BIONICLE 0x6093c0
MENUFNINFO MenuInfo[100] = {
    {1000, MenuEnterSave, MenuDrawSave, MenuUpdateSave, MenuExitSave, -1, -1, 0},
    {1001, 0, (void (*)(MENU *))NuEmptyFolded, MenuUpdateDoNotRemoveCard, 0, -1, -1, 0},
    {1002, (void (*)(MENU *))NuEmptyFolded, MenuDrawInsertCard, MenuUpdateInsertCard, 0, -1, -1, 0},
    {1004, (void (*)(MENU *))NuEmptyFolded, MenuDrawNoMemoryCard, MenuUpdateNoMemoryCard, 0, -1, -1, 0},
    {1003, 0, MenuDrawNotEnoughSpace, MenuUpdateNotEnoughSpace, 0, -1, -1, 0},
    {1005, 0, MenuDrawNoData, MenuUpdateNoData, 0, -1, -1, 0},
    {1006, 0, (void (*)(MENU *))NuEmptyFolded, MenuUpdateFormatConfirm, 0, -1, -1, 0},
    {1007, 0, MenuDrawFormatting, MenuUpdateFormatting, 0, -1, -1, 0},
    {1008, MenuEnterSaveConfirm, MenuDrawSaveConfirm, MenuUpdateSaveConfirm, 0, -1, -1, 0},
    {1009, 0, MenuDrawSaving, MenuUpdateSaving, 0, -1, -1, 0},
    {1010, MenuEnterAutoSaveWarning, MenuDrawAutoSaveWarning, MenuUpdateAutoSaveWarning, 0, -1, -1, 0},
    {1011, MenuEnterAutoSaveCancel, MenuDrawAutoSaveCancel, MenuUpdateAutoSaveCancel, 0, -1, -1, 0},
    {1012, MenuEnterLoad, MenuDrawLoad, MenuUpdateLoad, MenuExitLoad, -1, -1, 0},
    {1013, 0, MenuDrawLoadConfirm, MenuUpdateLoadConfirm, 0, -1, -1, 0},
    {1014, 0, MenuDrawLoading, MenuUpdateLoading, 0, -1, -1, 0},
    {1015, 0, MenuDrawDeleting, MenuUpdateDeleting, 0, -1, -1, 0},
    {1016, 0, MenuDrawSaveCancel, MenuUpdateSaveCancel, 0, -1, -1, 0},
    {1017, 0, MenuDrawLoadCancel, MenuUpdateSaveCancel, 0, -1, -1, 0},
    {1018, MenuEnterCardWarning, MenuDrawInsertCard, MenuUpdateCardWarning, MenuExitCardWarning, -1, -1, 0},
    {1019, 0, MenuDrawFileCorrupt, MenuUpdateFileCorrupt, 0, -1, -1, 0},
    {1020, MenuEnterHeaderSave, 0, 0, 0, -1, -1, 0},
    {1021, MenuEnterStartNewGame, 0, 0, 0, -1, -1, 0},
    {1022, (void (*)(MENU *))PcCtlReadPads, 0 /* original 0x5273c0, not decompiled yet */, 0 /* original 0x527de0, not decompiled yet */, 0, -1, -1, 0},
    {1023, 0, 0 /* original 0x526090, not decompiled yet */, 0 /* original 0x5264d0, not decompiled yet */, 0, -1, -1, 0},
    {1024, 0, 0 /* original 0x526360, not decompiled yet */, 0 /* original 0x526450, not decompiled yet */, 0, -1, -1, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
};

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

#ifdef __clang__
/* A menu type's remembered cursor, as NewMenu reads it. An enter function can back out of the menu it
 * is called for (MenuEnterStartNewGame's BackupMenu), and NewMenu then reads MenuInfo[-1]'s memory_x
 * and memory_y: in the original the 4 bytes at 0x6093b8, apitxt_NOTENOUGHSPACE, the pointer just before
 * the array (and 4 bytes of padding), its low half memory_x and its high half memory_y. The port
 * builds take the same halves of the same pointer (docs/linux.md 1.22). */
static short MenuMemory(int m, int high) {
    bh_uintptr_t bits;

    if (m == -1) {
        bits = (bh_uintptr_t)apitxt_NOTENOUGHSPACE;
        return (short)(high ? bits >> 16 : bits);
    }
    return high ? MenuInfo[m].memory_y : MenuInfo[m].memory_x;
}
#define MENU_MEMORY_X(m) MenuMemory((m), 0)
#define MENU_MEMORY_Y(m) MenuMemory((m), 1)
#else
#define MENU_MEMORY_X(m) (MenuInfo[(m)].memory_x)
#define MENU_MEMORY_Y(m) (MenuInfo[(m)].memory_y)
#endif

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
    char bffr[64];
    int i;

    if (numgamemenus + 25 > 100) {
        numgamemenus = 75;
    }
    for (i = 0; i < numgamemenus; i++) {
        MenuInfo[25 + i] = gamemenus[i];
    }
    MenusUsed = numgamemenus + 25;
    // STRING: BIONICLE 0x5ddf78
    sprintf(bffr, "Menus used: %d", MenusUsed);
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
    int i;
    MENU *menu;
    int parent_menu;
    int menu_index;

    menu_index = -1;
    i = 0;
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
        if (MenuInfo[parent_menu].memory_x != -1) {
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
        if (MENU_MEMORY_X(menu->menu) != -1) {
            menu->x = MENU_MEMORY_X(menu->menu);
        }
        if (menu->x < menu->x_min) {
            menu->x = menu->x_min;
        } else if (menu->x > menu->x_max) {
            menu->x = menu->x_max;
        }
        if (y >= menu->y_min && y <= menu->y_max) {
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
        if (MENU_MEMORY_Y(menu->menu) != -1) {
            menu->y = MENU_MEMORY_Y(menu->menu);
        }
        if (menu->y < menu->y_min) {
            menu->y = menu->y_min;
        } else if (menu->y > menu->y_max) {
            menu->y = menu->y_max;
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
        menu->init = 0;
        menu->next_menu = 0;
        menu->menu_time = 0.0f;
        menu->sfx = MENUSFX_MENUBACK;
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
    MENU *menu;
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
    short y_min;
    int x_count;
    int y_count;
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
        if (0 != FASTUP) {
            FASTUP = 0;
        } else {
            fastup_lock = 0;
        }
    }
    FASTDOWN = bits & 0x4000;
    if (fastdown_lock != 0) {
        if (FASTDOWN != 0) {
            FASTDOWN = 0;
        } else {
            fastdown_lock = 0;
        }
    }
    FASTLEFT = bits & 0x8000;
    if (0 != fastleft_lock) {
        if (FASTLEFT != 0) {
            FASTLEFT = 0;
        } else {
            fastleft_lock = 0;
        }
    }
    FASTRIGHT = bits & 0x2000;
    if (fastright_lock != 0) {
        if (FASTRIGHT != 0) {
            FASTRIGHT = 0;
        } else {
            fastright_lock = 0;
        }
    }
    RIGHT1 = bits_db & 8;
    LEFT1 = bits_db & 4;
    SELECT = bits_db & BUTTON_MENUSELECT;
    CANCEL = bits_db & BUTTON_MENUCANCEL;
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
    if (LEFT1 != 0 && 0 != RIGHT1) {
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
    x_count = menu->x_max - menu->x_min + 1;
    y_count = menu->y_max - menu->y_min + 1;
    y_min = menu->y_min;
    if (menu->itemwait_time < menu->itemwait_duration) {
        CANCEL = 0;
        SELECT = 0;
        menu->itemwait_time = frametime + menu->itemwait_time;
        if (menu->itemwait_time >= menu->itemwait_duration) {
            menu->itemwait_time = menu->itemwait_duration;
            if (menu->itemwait_menu != -1) {
                NewMenu(menu->itemwait_menu, -1, -1);
            }
        }
    } else {
        moved = 0;
        old = menu->y;
        if (menu->y < y_min) {
            menu->y = y_min;
            moved = 1;
        } else if (menu->y > menu->y_max) {
            menu->y = menu->y_max;
            moved = 1;
        } else if (MenuInfo[menu->menu].wrap != 0) {
            if (DOWN != 0) {
                menu->y = menu->y + 1;
                if (menu->y > menu->y_max) {
                    menu->y = y_min;
                }
            } else if (UP != 0) {
                menu->y = menu->y - 1;
                if (menu->y < y_min) {
                    menu->y = menu->y_max;
                }
            }
        } else if (DOWN != 0 && menu->y < menu->y_max) {
            menu->y = menu->y + 1;
        } else if (UP != 0 && menu->y > y_min) {
            menu->y = menu->y - 1;
        }
        if (menu->y != old) {
            menu->item_time = 0.0f;
            if (0 == moved) {
                sfx = MENUSFX_MENUMOVE;
            }
        }
        if (menu->xscroll == 1 || (menu->xscroll == 2 && menu->y == 0) ||
            (menu->xscroll == 3 && menu->y != menu->y_max)) {
            old = menu->x;
            if (menu->x < menu->x_min) {
                menu->x = menu->x_min;
            } else if (menu->x > menu->x_max) {
                menu->x = menu->x_max;
            }
            if (RIGHT != 0 && menu->x < menu->x_max) {
                menu->x = menu->x + 1;
            } else if (LEFT != 0 && menu->x > menu->x_min) {
                menu->x = menu->x - 1;
            }
            if (menu->x != old) {
                menu->item_time = 0.0f;
                sfx = MENUSFX_MENUMOVE;
            }
        }
    }
    menu->menu_time = frametime + menu->menu_time;
    menu->i = menu->y;
    menu->item_time = frametime + menu->item_time;
    menu->j = menu->x;
    menu->old = old;
    menu->bits = bits;
    menu->bits_db = bits_db;
    menu->x_count = x_count;
    menu->y_count = y_count;
    menu->sfx = sfx;
    menu->UP = UP2;
    menu->DOWN = DOWN2;
    menu->LEFT = LEFT;
    menu->RIGHT = RIGHT;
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
    float tx;
    float ty;

    alpha = alpha > 0x80 ? 0x80 : alpha;
    scale = (menu->scale == 0.0f ? MENUTEXTSCALE : menu->scale) * dme_sy;
    dy = (menu->dy == 0.0f ? MENUDY : menu->dy) * dme_sy;
    if (menu->backdropVec != NULL) {
        tx = menu->draw_x;
        ty = menu->draw_y;
        tx = menu->backdropVec->x * menu->backdropScale + tx;
        ty = menu->backdropVec->y * menu->backdropScale + ty;
        Text3DEx2(txt, tx, ty, menu->draw_z, dme_sx * scale, scale, scale, dme_align, 0, 0, 0, alpha >> 2);
    }
    if (menu->draw_i >= menu->y_min && menu->draw_i <= menu->y_max) {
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
        if (menu->backdropVec != NULL) {
            Text3DEx(txt, menu->draw_x, menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, dme_align, r, g, b, alpha);
        } else {
            MenuText3DEx(txt, menu->draw_x, menu->draw_y, menu->draw_z, dme_sx * scale, scale, scale, dme_align, r, g, b, alpha);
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
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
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

/* The save and load flow's state: set by the enter functions, read by the screens. */
// GLOBAL: BIONICLE 0x6c94a4
int MenuLoadOccurred;

// GLOBAL: BIONICLE 0x6c94a8
int MenuLoadStarted;

// GLOBAL: BIONICLE 0x6c94b0
int Menu_Overwriteflag;

// GLOBAL: BIONICLE 0x6c94b4
int MenuCardWarningState;

// GLOBAL: BIONICLE 0x6c94b8
int MenuASCancelFinished;

// GLOBAL: BIONICLE 0x6c94c0
int Menu_InLoadFlow;

// GLOBAL: BIONICLE 0x6c94c4
int Menu_InWarningFlow;

/* Whether the slot about to be saved already holds a game. */
// FUNCTION: BIONICLE 0x523310
void MenuEnterSaveConfirm(MENU *menu) {
    int idx;

    if (Menu_InHeaderSave != 0) {
        idx = SAVESLOTS;
    } else {
        idx = apisave_6c9540;
    }
    Menu_Overwriteflag = saveload_slotused[idx] != 0;
}

// FUNCTION: BIONICLE 0x523340
void MenuEnterAutoSaveWarning(MENU *menu) {
    DAT_006c95d8 = 1;
    DAT_006c957c = 0;
}

// FUNCTION: BIONICLE 0x523360
void MenuEnterAutoSaveCancel(MENU *menu) {
    DAT_006c95d8 = 0;
    DAT_006c957c = 0;
    menu->y_max = 0;
}

// FUNCTION: BIONICLE 0x523380
void MenuEnterLoad(MENU *menu) {
    int slots;

    apisave_6c95dc = 0;
    slots = SAVESLOTS;
    if (SAVESLOTS > 6) {
        slots = apisave_6c9604;
    }
    menu->x_max = (short)(slots - 1);
    menu->xscroll = 2;
    menu->y_max = 1;
    lastslot = 0;
    slideleft = 0;
    slideright = 0;
    Menu_InLoadFlow = 1;
    Menu_LastFlow = 3;
    MenuLoadOccurred = 0;
    MenuLoadStarted = 0;
    if (apisave_34b72bc != 0) {
        NewMenu(0x3fb, -1, -1);
        return;
    }
    if (apisave_61716c != 2) {
        NewMenu(0x3ec, -1, -1);
        return;
    }
    if (saveload_savepresent == 0 || apisave_617174 == 0) {
        NewMenu(0x3ed, -1, -1);
    }
}

// FUNCTION: BIONICLE 0x523440
void MenuEnterCardWarning(MENU *menu) {
    MenuCardWarningState = 0;
}

// FUNCTION: BIONICLE 0x523450
void MenuEnterHeaderSave(MENU *menu) {
    Menu_InHeaderSave = 1;
    BackupMenuNoFn();
    NewMenu(0x3e8, -1, -1);
}

// FUNCTION: BIONICLE 0x523480
void MenuEnterStartNewGame(MENU *menu) {
    DAT_006c95d8 = 0;
    saveload_autosave = -1;
    BackupMenu();
}

// FUNCTION: BIONICLE 0x5234a0
void MenuExitSave(MENU *menu) {
    Menu_InSaveFlow = 0;
}

// FUNCTION: BIONICLE 0x5234b0
void MenuExitLoad(MENU *menu) {
    Menu_InLoadFlow = 0;
}

// FUNCTION: BIONICLE 0x5234c0
void MenuExitCardWarning(MENU *menu) {
    Menu_InWarningFlow = 0;
}

// FUNCTION: BIONICLE 0x5234d0
void APIMenuDrawGameState(float x, float y, int highlight, int slot) {
    int r;
    int g;
    int b;
    char txt[32];

    if (highlight != 0) {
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
        r = MENUFLASH1R;
        g = MENUFLASH1G;
        b = MENUFLASH1B;
    }
    // STRING: BIONICLE 0x5ddf88
    sprintf(txt, "%s %i", apitxt_SLOT, slot + 1);
    MenuText3DEx(txt, x, y, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, r, g, b, MenuA);
    if (saveload_slotused[slot] != 0) {
        MenuSmartTextEx((unsigned char *)apitxt_PRESENT, x, MENUTEXTSCALE * 0.5f + y, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 0.4f, 2, NULL, 0, MenuA);
    } else if (apisave_617170 >= apisave_609eb8) {
        MenuSmartTextEx((unsigned char *)apitxt_EMPTY, x, MENUTEXTSCALE * 0.5f + y, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 0.4f, 2, NULL, 0, MenuA);
    } else {
        MenuSmartTextEx((unsigned char *)apitxt_NOSPACE, x, MENUTEXTSCALE * 0.5f + y, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUWARNR, MENUWARNG, MENUWARNB, 0.4f, 2, NULL, 0, MenuA);
    }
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
    if (SAVESLOTS > 3) {
        if (lastslot != menu->x) {
            if (lastslot > menu->x) {
                slideright = 10;
            } else {
                slideleft = 10;
            }
            lastslot = menu->x;
        }
        leftslot = menu->x - 2;
        rightslot = menu->x + 2;
    } else {
        leftslot = 0;
        rightslot = SAVESLOTS - 1;
    }
    if (SAVESLOTS <= 6) {
        maxslots = SAVESLOTS;
    } else {
        maxslots = apisave_6c9604;
    }
    if (SAVESLOTS <= 3) {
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

/* The memory-card messages (PS2: Draw_*, one line of text each). The ones the PS2 makes static
 * are called by the screens below. */
// FUNCTION: BIONICLE 0x523c90
void Draw_NOTENOUGHSPACE(void) {
    float scale = MENUTEXTSCALE;
    MenuSmartTextEx(apitxt_NOTENOUGHSPACE, 0.0f, 0.3f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 2, NULL, 0, MenuA);
}

// FUNCTION: BIONICLE 0x523cf0
void Draw_NODATAAVAILABLE(void) {
    char txt[0x400];
    float scale = MENUTEXTSCALE;

    sprintf(txt, apitxt_NODATAAVAILABLE, apiGameName);
    MenuSmartTextEx(txt, 0.0f, -0.4f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 3, NULL, 0, MenuA);
}

// FUNCTION: BIONICLE 0x523d90
void Draw_SAVING(void) {
    float scale = MENUTEXTSCALE;
    MenuSmartTextEx(apitxt_GAMESAVING, 0.0f, -0.2f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 2, NULL, 0, MenuA);
}

// FUNCTION: BIONICLE 0x523df0
void Draw_SAVED(void) {
    float scale = MENUTEXTSCALE;
    MenuText3DEx(apitxt_GAMESAVED, 0.0f, -0.2f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, MenuA);
}

// FUNCTION: BIONICLE 0x523e40
void Draw_SAVEFAILED(void) {
    float scale = MENUTEXTSCALE;
    if (Menu_Overwriteflag != 0) {
        MenuSmartTextEx(apitxt_FAILEDTOOVERWRITE, 0.0f, 0.0f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 2, NULL, 0, MenuA);
    } else {
        MenuSmartTextEx(apitxt_FAILEDTOSAVE, 0.0f, 0.0f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 2, NULL, 0, MenuA);
    }
}

// FUNCTION: BIONICLE 0x523ed0
void Draw_LOADING(void) {
    float scale = MENUTEXTSCALE;
    MenuSmartTextEx(apitxt_GAMELOADING, 0.0f, -0.4f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 2, NULL, 0, MenuA);
}

// FUNCTION: BIONICLE 0x523f30
void Draw_LOADED(void) {
    float scale = MENUTEXTSCALE;
    MenuText3DEx(apitxt_GAMELOADED, 0.0f, -0.5f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, MenuA);
}

// FUNCTION: BIONICLE 0x523f80
void Draw_LOADFAILED(void) {
    float scale = MENUTEXTSCALE;
    MenuSmartTextEx(apitxt_FAILEDTOLOAD, 0.0f, 0.0f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 2, NULL, 0, MenuA);
}

// FUNCTION: BIONICLE 0x523fd0
void Draw_LOADCORRUPT(void) {
    float scale = MENUTEXTSCALE;
    MenuText3DEx(apitxt_CORRUPTLOAD, 0.0f, 0.0f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, MenuA);
}

// FUNCTION: BIONICLE 0x524020
void Draw_FORMATTINGCOMPLETE(void) {
    float scale = MENUTEXTSCALE;
    MenuText3DEx(apitxt_FORMATTINGCOMPLETE, 0.0f, 0.0f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, MenuA);
}

// FUNCTION: BIONICLE 0x524070
void Draw_DELETECOMPLETE(void) {
    float scale = MENUTEXTSCALE;
    MenuText3DEx(apitxt_DELETECOMPLETE, 0.0f, 0.0f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, MenuA);
}

// FUNCTION: BIONICLE 0x5240c0
void Draw_AUTOSAVEWARNING(void) {
    char txt[0x80];
    float scale = MENUTEXTSCALE;

    if (apisave_6c95f4 != NULL) {
        apisave_6c95f4();
    }
    sprintf(txt, apitxt_AUTOSAVE_ENABLED, saveload_autosave + 1);
    MenuSmartTextEx(txt, 0.0f, 0.45f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 3, NULL, 0, MenuA);
}

/* The memory-card screens' draw functions on the PC (the PS2's MenuDraw*). The PC has no
 * card, so most of them show the flow's last message. */
// FUNCTION: BIONICLE 0x524160
void MenuDrawInsertCard(MENU *menu) {
    char text[16];
}

// FUNCTION: BIONICLE 0x524180
void MenuDrawNotEnoughSpace(MENU *menu) {
    char text[16];

    Draw_NOTENOUGHSPACE();
}

static __inline void Draw_FORMATTING(void) {
    float scale = MENUTEXTSCALE;

    MenuText3DEx(apitxt_FORMATTING, 0.0f, 0.0f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, MenuA);
}

static __inline void Draw_FORMATFAILED(void) {
}

// GLOBAL: BIONICLE 0x6c9524
static int format_shown;

// FUNCTION: BIONICLE 0x5241a0
void MenuDrawFormatting(MENU *menu) {
    if (memcard_formatting == 0 && memcard_formatme == 0 && !(memcard_formatmessage_delay > 0.0f)) {
        if (memcard_formatfailed != 0) {
            if (format_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                format_shown = 1;
            }
            Draw_FORMATFAILED();
        } else {
            if (format_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                format_shown = 1;
            }
            Draw_FORMATTINGCOMPLETE();
        }
    } else {
        format_shown = 0;
        Draw_FORMATTING();
    }
}

static __inline void Draw_DELETING(void) {
    float scale = MENUTEXTSCALE;

    MenuText3DEx(apitxt_DELETING, 0.0f, 0.0f, 1.0f, scale, scale, scale, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, MenuA);
}

// GLOBAL: BIONICLE 0x6c9528
static int delete_shown;

// FUNCTION: BIONICLE 0x524260
void MenuDrawDeleting(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_DELETEGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    if (memcard_deleteneeded == 0 && memcard_deletestarted == 0 && !(memcard_deletemessage_delay > 0.0f)) {
        if (memcard_deletefailed != 0) {
            if (delete_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                delete_shown = 1;
            }
        } else {
            if (delete_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                delete_shown = 1;
            }
            Draw_DELETECOMPLETE();
        }
    } else {
        delete_shown = 0;
        Draw_DELETING();
    }
}

// FUNCTION: BIONICLE 0x524350
void MenuDrawFileCorrupt(MENU *menu) {
    char txt[0x400];

    sprintf(txt, apitxt_CORRUPTLOAD);
    if (MenuInfo[GameMenu[GameMenuLevel - 1].menu].id == 0x3f4) {
        MenuSmartTextEx(txt, 0.0f, 0.0f, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.3f, 3, NULL, 0, MenuA);
    } else {
        MenuSmartTextEx(txt, 0.0f, 0.25f, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.3f, 3, NULL, 0, MenuA);
    }
}

// GLOBAL: BIONICLE 0x6c952c
static int save_shown;

// FUNCTION: BIONICLE 0x524440
void MenuDrawSaving(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_SAVEGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    if (memcard_saveneeded == 0 && memcard_savestarted == 0 && !(memcard_savemessage_delay > 0.0f)) {
        if (memcard_savefailed != 0) {
            if (save_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                save_shown = 1;
            }
            Draw_SAVEFAILED();
        } else {
            if (save_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                save_shown = 1;
            }
            Draw_SAVED();
        }
    } else {
        save_shown = 0;
        Draw_SAVING();
    }
}

// GLOBAL: BIONICLE 0x6c9534
static int load_shown;

// FUNCTION: BIONICLE 0x524500
void MenuDrawLoading(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_LOADGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    if (memcard_loadneeded == 0 && memcard_loadstarted == 0 && !(memcard_loadmessage_delay > 0.0f)) {
        if (memcard_loadfailed != 0) {
            if (load_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                load_shown = 1;
            }
            Draw_LOADFAILED();
        } else if (memcard_loadcorrupt != 0) {
            if (load_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                load_shown = 1;
            }
            Draw_LOADCORRUPT();
        } else {
            if (load_shown == 0) {
                MenuAlpha = 0.0f;
                MenuA = 0;
                load_shown = 1;
            }
            Draw_LOADED();
        }
    } else {
        load_shown = 0;
        Draw_LOADING();
    }
}

/* The memory-card screens' update functions (PS2: MenuUpdate*). */
// FUNCTION: BIONICLE 0x5245f0
void MenuUpdateSave(MENU *menu) {
    int slot;

    if (apisave_6c95dc != 0 || apisave_61716c != 2) {
        MenuEnterSave(menu);
    }
    slot = menu->x - menu->x_min;
    if (menu->SELECT != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        if (menu->y == 0) {
            if (saveload_slotused[slot] == 0 && apisave_617170 < apisave_609eb8) {
                menu->sfx = MENUSFX_MENUNOENTRY;
                return;
            }
            apisave_6c9540 = slot;
            NewMenu(0x3f0, 1, -1);
            return;
        }
        if (menu->y == menu->y_max) {
            NewMenu(0x3f8, 1, -1);
        }
    } else if (menu->CANCEL != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        NewMenu(0x3f8, 1, -1);
    }
}

// FUNCTION: BIONICLE 0x5246b0
void MenuUpdateDoNotRemoveCard(MENU *menu) {
    if (menu->menu_time > 2.0f && saveload_status == 1) {
        BackupMenu();
    }
}

// FUNCTION: BIONICLE 0x5246e0
void MenuUpdateInsertCard(MENU *menu) {
    if (menu->CANCEL != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        BackupMenuNoFn();
        NewMenu(0x3f8, 1, -1);
    }
    if (menu->SELECT != 0 && menu->y == menu->y_max) {
        menu->sfx = MENUSFX_MENUSELECT;
        BackupMenuNoFn();
        NewMenu(0x3f8, 1, -1);
    }
}

// FUNCTION: BIONICLE 0x524740
void MenuUpdateNoMemoryCard(MENU *menu) {
    if (menu->SELECT != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        if (menu->y == 0) {
            BackupMenu();
        } else {
            BackupMenuNoFn();
            NewMenu(0x3f9, 1, -1);
        }
    }
    if (menu->CANCEL != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        BackupMenuNoFn();
        NewMenu(0x3f9, 1, -1);
    }
}

// FUNCTION: BIONICLE 0x5247a0
void MenuUpdateNotEnoughSpace(MENU *menu) {
    if (menu->CANCEL != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        BackupMenuNoFn();
        NewMenu(0x3f8, 1, -1);
    }
}

// FUNCTION: BIONICLE 0x5247d0
void MenuUpdateNoData(MENU *menu) {
    if (menu->SELECT != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        BackupMenuNoFn();
        BackupMenu();
    }
    if (menu->CANCEL != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        BackupMenuNoFn();
        BackupMenu();
    }
}

// FUNCTION: BIONICLE 0x524810
void MenuUpdateFormatConfirm(MENU *menu) {
    if (menu->SELECT != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        return;
    }
    if (menu->CANCEL != 0 && MenuInfo[GameMenu[GameMenuLevel - 1].menu].id != 0x3fa) {
        menu->sfx = MENUSFX_MENUSELECT;
        if (MenuInfo[GameMenu[GameMenuLevel - 1].menu].id == 0x3e8) {
            BackupMenuNoFn();
            NewMenu(0x3f8, 1, -1);
            return;
        }
        if (MenuInfo[GameMenu[GameMenuLevel - 1].menu].id == 0x3fa) {
            MenuCardWarningState = 3;
            apisave_6c95dc = 0;
            BackupMenuNoFn();
            return;
        }
        BackupMenuNoFn();
        NewMenu(0x3f9, 1, -1);
    }
}

// FUNCTION: BIONICLE 0x5248d0
void MenuUpdateFileCorrupt(MENU *menu) {
    if (menu->SELECT != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
    } else if (menu->CANCEL != 0 && MenuInfo[GameMenu[GameMenuLevel - 1].menu].id != 0x3fa) {
        menu->sfx = MENUSFX_MENUSELECT;
    } else {
        return;
    }
    if (MenuInfo[GameMenu[GameMenuLevel - 1].menu].id == 0x3e8) {
        BackupMenuNoFn();
        NewMenu(0x3f8, 1, -1);
        return;
    }
    if (MenuInfo[GameMenu[GameMenuLevel - 1].menu].id == 0x3fa) {
        MenuCardWarningState = 3;
        apisave_6c95dc = 0;
        BackupMenuNoFn();
        return;
    }
    BackupMenuNoFn();
    NewMenu(0x3f9, 1, -1);
}

// FUNCTION: BIONICLE 0x524990
void MenuUpdateFormatting(MENU *menu) {
    if (memcard_formatme != 0) {
        memcard_formatmessage_delay = 1.5f;
    }
    if (memcard_formatme != 0 || memcard_formatting != 0 || memcard_formatmessage_delay > 0.0f) {
        memcard_formatresult_delay = 1.5f;
        if (memcard_formatme != 0 && apisave_6c95dc != 0) {
            memcard_formatme = 0;
            memcard_formatfailed = 1;
        }
    } else if (memcard_formatresult_delay <= 0.0f) {
        BackupMenu();
    }
}

// FUNCTION: BIONICLE 0x524a10
void MenuUpdateDeleting(MENU *menu) {
    if (memcard_deleteneeded != 0 || memcard_deletemessage_delay > 0.0f) {
        memcard_deleteresult_delay = 1.5f;
        if (memcard_deleteneeded == 0 || apisave_6c95dc == 0) {
            return;
        }
        memcard_deleteneeded = 0;
        BackupMenuNoFn();
        MenuEnterLoad(&GameMenu[GameMenuLevel]);
    }
    if (memcard_deleteresult_delay <= 0.0f) {
        BackupMenu();
    }
}

// FUNCTION: BIONICLE 0x524a90
void MenuUpdateSaveConfirm(MENU *menu) {
    if (menu->SELECT != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        if (menu->y == 1) {
            BackupMenu();
            return;
        }
        memcard_saveneeded = 1;
        memcard_savestarted = 0;
        memcard_savefailed = 0;
        BackupMenuNoFn();
        NewMenu(0x3f1, 0, -1);
    } else if (menu->CANCEL != 0) {
        BackupMenu();
        menu->sfx = MENUSFX_MENUSELECT;
    }
}

// FUNCTION: BIONICLE 0x524b00
void MenuUpdateSaving(MENU *menu) {
    if (memcard_saveneeded != 0) {
        memcard_savemessage_delay = 1.5f;
    }
    if (memcard_saveneeded != 0 || memcard_savestarted != 0 || memcard_savemessage_delay > 0.0f) {
        memcard_saveresult_delay = 1.5f;
        if (memcard_saveneeded != 0 && apisave_6c95dc != 0) {
            memcard_saveneeded = 0;
            memcard_savefailed = 1;
        }
    } else if (memcard_saveresult_delay <= 0.0f) {
        if (memcard_savefailed == 0) {
            if (memcard_autosave != 0 && saveload_autosave != -1) {
                BackupMenuNoFn();
                BackupMenuNoFn();
                NewMenu(0x3f2, 1, -1);
                return;
            }
            BackupMenuNoFn();
        }
        BackupMenu();
    }
}

// FUNCTION: BIONICLE 0x524bb0
void MenuUpdateAutoSaveWarning(MENU *menu) {
    if (apisave_6c95dc != 0) {
        BackupMenu();
    }
    if (menu->SELECT != 0 || menu->CANCEL != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        BackupMenu();
    }
}

// FUNCTION: BIONICLE 0x524be0
void MenuUpdateAutoSaveCancel(MENU *menu) {
    if (!(memcard_saveresult_delay > 0.0f)) {
        if (MenuASCancelFinished != 0) {
            MenuResult = 1;
            MenuASCancelFinished = 0;
            BackupMenu();
            return;
        }
        if (memcard_savefailed != 0) {
            NewMenu(0x3e8, -1, -1);
            MenuASCancelFinished = 1;
        }
        if (menu->SELECT != 0 || menu->CANCEL != 0) {
            MenuASCancelFinished = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x524c60
void MenuUpdateLoad(MENU *menu) {
    int slot;

    if (apisave_6c95dc != 0 || apisave_61716c != 2) {
        MenuEnterLoad(menu);
    }
    if (menu->SELECT != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        if (menu->y == 0) {
            slot = menu->x - menu->x_min;
            apisave_6c9540 = slot;
            if (saveload_slotused[slot] != 0) {
                NewMenu(0x3f5, 1, -1);
                return;
            }
            menu->sfx = MENUSFX_MENUNOENTRY;
            return;
        }
        if (menu->y == menu->y_max) {
            NewMenu(0x3f9, 1, -1);
        }
    } else if (menu->CANCEL != 0) {
        NewMenu(0x3f9, 1, -1);
        menu->sfx = MENUSFX_MENUSELECT;
    }
}

// FUNCTION: BIONICLE 0x524d10
void MenuUpdateLoadConfirm(MENU *menu) {
    if (menu->SELECT != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        if (menu->y == 1) {
            BackupMenu();
            return;
        }
        MenuLoadStarted = 1;
        memcard_loadneeded = 1;
        memcard_loadstarted = 0;
        memcard_loadfailed = 0;
        memcard_loadcorrupt = 0;
        BackupMenuNoFn();
        NewMenu(0x3f6, 0, -1);
    } else if (menu->CANCEL != 0) {
        menu->sfx = MENUSFX_MENUSELECT;
        BackupMenu();
    }
}

// FUNCTION: BIONICLE 0x524d90
void MenuUpdateLoading(MENU *menu) {
    if (memcard_loadneeded != 0) {
        memcard_loadmessage_delay = 1.5f;
    }
    if (memcard_loadneeded != 0 || memcard_loadstarted != 0 || memcard_loadmessage_delay > 0.0f) {
        memcard_loadresult_delay = 1.5f;
        if (memcard_loadneeded != 0 && apisave_6c95dc != 0) {
            memcard_loadneeded = 0;
            memcard_loadfailed = 1;
        }
    } else if (memcard_loadresult_delay <= 0.0f) {
        if (memcard_loadfailed == 0 && memcard_loadcorrupt == 0) {
            if (memcard_autosave != 0 && saveload_autosave != -1) {
                BackupMenuNoFn();
                BackupMenuNoFn();
                NewMenu(0x3f2, 1, -1);
                return;
            }
            BackupMenuNoFn();
        }
        BackupMenu();
    }
}

// FUNCTION: BIONICLE 0x524e50
void MenuUpdateSaveCancel(MENU *menu) {
    if (menu->SELECT != 0) {
        if (menu->y == 0) {
            BackupMenuNoFn();
            BackupMenu();
            menu->sfx = MENUSFX_MENUSELECT;
            return;
        }
        BackupMenu();
        menu->sfx = MENUSFX_MENUSELECT;
        return;
    }
    if (menu->CANCEL != 0) {
        BackupMenu();
        menu->sfx = MENUSFX_MENUSELECT;
    }
}

// FUNCTION: BIONICLE 0x524ea0
void MenuUpdateCardWarning(MENU *menu) {
    menu->old = MenuCardWarningState;
    switch (MenuCardWarningState) {
    case 0:
        MenuCardWarningState = 3;
        if (saveload_status == 1) {
            Menu_InWarningFlow = 1;
            Menu_LastFlow = 1;
            apisave_6c95dc = 0;
        }
        break;
    case 7:
        if (menu->SELECT != 0) {
            MenuCardWarningState = 3;
            menu->sfx = MENUSFX_MENUSELECT;
        }
        break;
    }
    if (MenuCardWarningState == 3) {
        BackupMenu();
    } else if (menu->old != MenuCardWarningState) {
        menu->item_time = 0.0f;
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

// FUNCTION: BIONICLE 0x524f80
void MenuDrawSave(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_SAVEGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    if (MenuStopDraw == 0 && drawslotsfn != NULL) {
        drawslotsfn(menu, 0.0f);
    }
    menu->draw_i++;
    menu->draw_y = MENUBOTY;
    DrawMenuEntryEx(menu, apitxt_CANCEL, MenuA);
}

// FUNCTION: BIONICLE 0x525010
void MenuDrawNoMemoryCard(MENU *menu) {
    menu->draw_y = MENUBOTY - MENUDY;
    DrawMenuEntryEx(menu, apitxt_RETRY, MenuA);
    DrawMenuEntryEx(menu, apitxt_CANCEL, MenuA);
}

// FUNCTION: BIONICLE 0x525060
void MenuDrawNoData(MENU *menu) {
    Draw_NODATAAVAILABLE();
    menu->draw_y = MENUBOTY;
    DrawMenuEntryEx(menu, apitxt_CANCEL, MenuA);
}

// FUNCTION: BIONICLE 0x525090
void MenuDrawSaveConfirm(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_SAVEGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    if (Menu_Overwriteflag != 0) {
        MenuSmartTextEx(apitxt_CONFIRMOVERWRITE, 0.0f, -0.3f, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.2f, 2, NULL, 0, MenuA);
    } else {
        MenuSmartTextEx(apitxt_CONFIRMSAVE, 0.0f, -0.3f, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.2f, 2, NULL, 0, MenuA);
    }
    menu->draw_y = MENUBOTY - MENUDY;
    DrawMenuEntryEx(menu, apitxt_YES, MenuA);
    DrawMenuEntryEx(menu, apitxt_NO, MenuA);
}

// FUNCTION: BIONICLE 0x5251b0
void MenuDrawAutoSaveWarning(MENU *menu) {
    Draw_AUTOSAVEWARNING();
    menu->draw_y = MENUBOTY;
    DrawMenuEntryEx(menu, apitxt_OK, MenuA);
}

// GLOBAL: BIONICLE 0x6c9530
static int autosavecancel_shown;

// FUNCTION: BIONICLE 0x5251e0
void MenuDrawAutoSaveCancel(MENU *menu) {
    if (MenuASCancelFinished == 0) {
        if (memcard_saveresult_delay > 0.0f) {
            autosavecancel_shown = 0;
            Draw_SAVEFAILED();
            return;
        }
        if (autosavecancel_shown == 0) {
            MenuAlpha = 0.0f;
            MenuA = 0;
            autosavecancel_shown = 1;
        }
        menu->draw_y = MENUBOTY;
        DrawMenuEntryEx(menu, apitxt_OK, MenuA);
    }
}

// FUNCTION: BIONICLE 0x525260
void MenuDrawLoad(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_LOADGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    if (MenuStopDraw == 0 && drawslotsfn != NULL) {
        drawslotsfn(menu, 0.0f);
    }
    menu->draw_i++;
    menu->draw_y = MENUBOTY;
    DrawMenuEntryEx(menu, apitxt_CANCEL, MenuA);
}

// FUNCTION: BIONICLE 0x5252f0
void MenuDrawLoadConfirm(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_LOADGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    MenuText3DEx(apitxt_CONFIRMLOAD, 0.0f, -0.3f, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, MenuA);
    menu->draw_y = MENUBOTY - MENUDY;
    DrawMenuEntryEx(menu, apitxt_YES, MenuA);
    DrawMenuEntryEx(menu, apitxt_NO, MenuA);
}

// FUNCTION: BIONICLE 0x5253c0
void MenuDrawSaveCancel(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_SAVEGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    MenuSmartTextEx(apitxt_DOYOUWANTTOABORT, 0.0f, -0.3f, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 2, NULL, 0, MenuA);
    menu->draw_y = MENUBOTY - MENUDY;
    DrawMenuEntryEx(menu, apitxt_YES, MenuA);
    DrawMenuEntryEx(menu, apitxt_NO, MenuA);
}

// FUNCTION: BIONICLE 0x525490
void MenuDrawLoadCancel(MENU *menu) {
    NuStrCpy(MenuHeader, apitxt_LOADGAME);
    header_r = MENUHEADERR;
    header_g = MENUHEADERG;
    header_b = MENUHEADERB;
    MenuSmartTextEx(apitxt_DOYOUWANTTOABORTLOAD, 0.0f, -0.3f, 1.0f, MENUTEXTSCALE, MENUTEXTSCALE, MENUTEXTSCALE, 0, MENUNORMALR, MENUNORMALG, MENUNORMALB, 1.5f, 2, NULL, 0, MenuA);
    menu->draw_y = MENUBOTY - MENUDY;
    DrawMenuEntryEx(menu, apitxt_YES, MenuA);
    DrawMenuEntryEx(menu, apitxt_NO, MenuA);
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
