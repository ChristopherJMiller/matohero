#ifndef EDUI_H
#define EDUI_H

#include "nupad.h"
#include "nurndr.h"
#include "nugscn.h"
#include "nuqfnt.h"

/* The in-game editor's UI: menus of items (gameapi/edtools/edui.c on the PS2; the types
 * and names are the PS2's). A menu is a list of items plus a chain of child menus; every
 * item type fills in its own Process/Render/Destroy callbacks. */

typedef struct nugraph_s NUGRAPH;
typedef struct eduimenu_s EDUIMENU;
typedef struct eduiitem_s EDUIITEM;

/* Item types (EDUIITEM.type). */
enum {
    EDUI_SEL = 0,
    EDUI_TEXTPICK = 1,
    EDUI_CHECK = 2,
    EDUI_TOGGLE = 3,
    EDUI_SUBMENU = 4,
    EDUI_MENUUP = 5,
    EDUI_SLIDER = 6,
    EDUI_GRADPICK = 7,
    EDUI_GREYGRADPICK = 8,
    EDUI_DATAGRADPICK = 9,
    EDUI_COLOURPICK = 10,
    EDUI_GREYPICK = 11,
    EDUI_TEXTUREPICK = 12,
    EDUI_COLOURSLIDER = 13,
    EDUI_TEXTPICK2 = 14,
    EDUI_GRAPH = 15,
    EDUI_FILESELECTOR = 16,
    EDUI_CNT = 17
};

/* Material slots of uimtls[]. */
enum {
    UIMTL_SOLID = 0,
    UIMTL_SUB = 1,
    UIMTL_ADD = 2,
    UIMTL_MOD = 3,
    UIMTL_TEST = 4,
    UIMTL_CNT = 5
};

/* Callbacks (the PS2 debug info has no parameters for these; they are from the code). */
typedef void eduicb(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
typedef int eduicbb(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons, unsigned int buttons_db);
typedef void eduimcb(EDUIMENU *menu, EDUIMENU *parent);
typedef void eduiicb(EDUIMENU *m, EDUIITEM *i);
typedef int eduicbr(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel);
typedef unsigned int eduicbp(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad);

/* An editor's registration (gameapi/edtools/ed.c on the PS2; the type is the PS2's). */
typedef struct edreg_s EDREG;
struct edreg_s {
    EDREG *succ;
    EDREG *prev;
    char *name;
    void (*Init)(void);
    void (*Close)(void);
    void (*Enter)(void);
    void (*Leave)(void);
    void (*Apply)(void);
    void (*Write)(void);
    void (*Read)(void);
    int ckid;
    int (*Proc)(float frametime, NUPAD *ctlpad);
    void (*Render)(void);
    int disabled;
};

/* Two colours for the text (normal, highlighted) and two for the background. */
typedef struct eduiiattr_s {
    NUCOLOUR32 acol[2];
    NUCOLOUR32 bcol[2];
} EDUIATTR;

typedef union eduicol_u {
    unsigned int all;
    unsigned char comp[4];
} EDUICOL;

struct eduiitem_s {
    EDUIITEM *succ;
    EDUIITEM *prev;
    unsigned int type;
    unsigned int uval;
    unsigned char highlight : 1;
    unsigned char disabled : 1;
    char text_alignment;
    char pad[2];
    int mxgroup;
    int xp;
    int yp;
    char *txt;
    EDUIATTR attr;
    eduicbb *OnButton;
    eduicbp *Process;
    eduicbr *Render;
    eduiicb *Destroy;
};

typedef struct eduiitem_sel_s {
    EDUIITEM i;
    eduicb *cbOnPress;
} EDUIITEM_SEL;

typedef struct eduiitem_textpick_s {
    EDUIITEM i;
    char buff[256];
    int x;
    int y;
    int curpos;
    short active;
    short maxlen;
    eduicb *OnEnter;
    char *fmt;
    unsigned int doubleheight : 1;
    unsigned int clipbuffer : 1;
} EDUIITEM_TEXTPICK;

typedef struct eduiitem_filepick_s {
    EDUIITEM i;
    eduicb *OnEnter;
    char *fmt;
    short doubleheight;
    short rebuild_dirlist;
    char file[64];
    char root[256];
    char path[256];
    char ext[8];
    int (*compare)(void *elem1, void *elem2);
} EDUIITEM_FILEPICK;

typedef struct eduigpdata_s {
    float pos;
    float h;
    float s;
    float v;
    float r;
    float g;
    float b;
    NUCOLOUR32 col;
    void *data;
} EDUIGPDATA;

/* One stage (colour stop) of a gradient, in a list sorted by pos. */
typedef struct eduigradstage_s {
    struct eduigradstage_s *succ;
    struct eduigradstage_s *prev;
    float pos;
    NUCOLOUR32 col;
    float h;
    float s;
    float v;
    void *data;
} EDUIGRADSTAGE;

typedef struct eduiitem_gradpick_s {
    EDUIITEM i;
    EDUIGRADSTAGE *stages;
    EDUIGRADSTAGE *pick;
    eduicb *cbOnChange;
    eduicb *cbOnCfgEdit;
    eduicb *cbOnCfgAdd;
    eduicb *cbOnCfgDel;
    eduicb *cbOnCfgCopy;
    eduicb *cbOnCfgPaste;
    int timer;
} EDUIITEM_GRADPICK;

typedef struct eduiitem_colourpick_s {
    EDUIITEM i;
    float x;
    float y;
    float h;
    float s;
    float v;
    float r;
    float g;
    float b;
    eduicb *cbOnPress;
} EDUIITEM_COLOURPICK;

typedef struct eduiitem_fileselector_s {
    EDUIITEM i;
    float x;
    float y;
    float h;
    float s;
    float v;
    eduicb *cbOnPress;
} EDUIITEM_FILESELECTOR;

typedef struct eduiitem_colour_slider_s {
    EDUIITEM i;
    eduicb *OnChange;
    float val;
    float actval;
    float start;
    float rng;
    int timer;
    char *fmt;
    float granularity;
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char pad;
} EDUIITEM_COLOUR_SLIDER;

typedef struct eduiitem_texturepick_s {
    EDUIITEM i;
    float x[2];
    float y[2];
    eduicb *cbOnPress;
    NUMTL *mtl;
    int which;
    float zoom;
} EDUIITEM_TEXTUREPICK;

typedef struct eduiitem_graph_s {
    EDUIITEM i;
    NUGRAPH *graph;
    NUGRAPH *onionskins[8];
    eduicb *cbOnApply;
    float x;
    float y;
    int sizex;
    int sizey;
    float gridx;
    float gridy;
    int nearest_point;
    char title[16];
    char xaxis[16];
    char yaxis[16];
} EDUIITEM_GRAPH;

typedef struct eduiitem_slider_s {
    EDUIITEM i;
    eduicb *OnChange;
    float val;
    float actval;
    float start;
    float rng;
    int timer;
    char *fmt;
    float granularity;
} EDUIITEM_SLIDER;

/* A menu: its items as a doubly linked list (items..tail), the selected one (curr), the
 * visible window (top, bot), and chained menus (child/parent). The title is allocated
 * after the structure. */
struct eduimenu_s {
    EDUIITEM *items;
    EDUIITEM *tail;
    EDUIITEM *curr;
    EDUIITEM *top;
    EDUIITEM *bot;
    int x;
    int y;
    int w;
    int h;
    NUFNT *fnt;
    eduimcb *OnCancel;
    char *title;
    int locked : 1;
    EDUIMENU *child;
    EDUIMENU *parent;
};

/* uimtls[ui_bgmtl] is the material the UI draws its rectangles and lines with. */
extern int ui_bgmtl;
extern NUMTL *uimtls[UIMTL_CNT];
extern EDUIITEM *edui_last_item;
extern EDUIATTR ed_attr;
extern EDUIMENU *edui_messagemenu;
extern int edui_filepick_listsize;

/* nu3d/pc/nurndr2d.c (PS2 names; the PC build has no header for them yet). */
void NuRndrLine2di(int x1, int y1, int x2, int y2, NUCOLOUR32 col, NUMTL *mtl);
void NuRndrRect2di(int x, int y, int w, int h, NUCOLOUR32 col, NUMTL *mtl);
void NuRndrGradRect2di(int x, int y, int w, int h, NUCOLOUR32 *col, NUMTL *mtl);
void NuRndrLineStrip2di(int *pts, float *uvs, int cnt, NUCOLOUR32 col, NUMTL *mtl);
void NuRndrTriStrip2di(int *pts, float *uvs, int cnt, NUCOLOUR32 col, NUMTL *mtl);

void eduiInitMaterials(void);
void eduiMenuFitWidth(EDUIMENU *menu, int border);
void eduiInit(void);
void eduiSetRenderPlane(int rpid);
EDUIMENU *eduiGetActiveMenu(void);
EDUIMENU *eduiClearActiveMenu(void);

EDUIMENU *eduiMenuCreate(int x, int y, int w, int h, NUFNT *fnt, eduimcb *OnCancel, char *title);
void eduiMenuDestroy(EDUIMENU *m);
void eduiMenuDestroyItems(EDUIMENU *m);
int eduiMenuAttach(EDUIMENU *parent, EDUIMENU *child);
int eduiMenuDetach(EDUIMENU *child);
void eduiMenuRender(EDUIMENU *m);
unsigned int eduiMenuProcess(EDUIMENU *m, float frametime, NUPAD *pad);
void eduiMenuHighlight(EDUIMENU *menu, EDUIITEM *item);
void eduiMenuSetAttr(EDUIMENU *menu, EDUIATTR *attr);
void eduiMenuSetDisabled(EDUIMENU *menu, int disabled);
void eduiMenuSelectFirstEntry(EDUIMENU *m);
void eduiMenuSortItemsByTxt(EDUIMENU *m);

EDUIITEM *eduiMenuAddItem(EDUIMENU *m, EDUIITEM *i);
EDUIITEM *eduiMenuAddItemFirst(EDUIMENU *m, EDUIITEM *i);
EDUIITEM *eduiMenuAddItemAfter(EDUIMENU *m, EDUIITEM *i, EDUIITEM *prev);
EDUIITEM *eduiMenuAddItemLast(EDUIMENU *m, EDUIITEM *i);
EDUIITEM *eduiMenuAddItemBefore(EDUIMENU *m, EDUIITEM *i, EDUIITEM *succ);
int eduiMenuItemMoveUp(EDUIMENU *m, EDUIITEM *i);
int eduiMenuItemMoveDown(EDUIMENU *m, EDUIITEM *i);
void eduiMenuRemoveItem(EDUIMENU *m, EDUIITEM *i);
void eduicbItemDestroy(EDUIMENU *m, EDUIITEM *i);
void eduicbCancelMessageMenu(EDUIMENU *menu, EDUIMENU *parent);
int eduiItemRender(EDUIITEM *item, EDUIMENU *menu, int x, int y, int w, int sel);

void eduiCreateMessageMenu(EDUIMENU *menu, char *message, int flag);
void eduiCreate3LineMessageMenu(EDUIMENU *menu, char *message1, char *message2, char *message3,
                                int flag1, int flag2, int flag3);
void CreateTestMenu(NUFNT *fnt);
void TestMenu(NUPAD *pad);

int eduiItemSetText(EDUIITEM *i, char *txt);
EDUIITEM *eduiItemSelCreate(unsigned int uval, EDUIATTR *attr, int highlight, int mxgroup, eduicb *cbOnPress, char *txt);
EDUIITEM *eduiItemSelWithClipColourCreate(unsigned int uval, EDUIATTR *attr, int highlight, int mxgroup,
                                          eduicb *cbOnPress, char *txt);
EDUIITEM *eduiItemCheckCreate(unsigned int uval, EDUIATTR *attr, int highlight, int mxgroup, eduicb *cbOnPress, char *txt);
EDUIITEM *eduiItemToggleCreate(unsigned int uval, EDUIATTR *attr, int highlight, int mxgroup, eduicb *cbOnPress, char *txt);
EDUIITEM *eduiItemTextPickCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnEnter, char *txt);
void eduiItemTextPickSetFmt(EDUIITEM *i, char *fmt);
EDUIITEM *eduiItemFilePickCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnEnter, char *txt);
void eduiItemFilePickSetFmt(EDUIITEM *i, char *fmt);
int cbCompateDirentByDateAsc(void *elem1, void *elem2);
int cbCompateDirentByDateDec(void *elem1, void *elem2);
int cbCompateDirentBySizeAsc(void *elem1, void *elem2);
int cbCompateDirentBySizeDec(void *elem1, void *elem2);
int cbCompateDirentByNameAsc(void *elem1, void *elem2);
int cbCompateDirentByNameDec(void *elem1, void *elem2);

void eduiGradStageSetHSV(EDUIGRADSTAGE *gs, float h, float s, float v);
void eduiGradStageSetRGB(EDUIGRADSTAGE *gs, float r, float g, float b);
EDUIGRADSTAGE *eduiGradStageAdd(EDUIITEM *i, float pos, float h, float s, float v);
EDUIGRADSTAGE *eduiGradStageAddRGB(EDUIITEM *i, float pos, float r, float g, float b);
void eduiGradStageDelete(EDUIITEM *i, EDUIGRADSTAGE *gs);
int eduiGradPickRead(EDUIITEM *i, EDUIGPDATA *data, int dcnt);
EDUIITEM *eduiItemGradPickCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnChange, char *txt);
EDUIITEM *eduiItemGreyGradPickCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnChange, char *txt);
EDUIITEM *eduiItemDataGradPickCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnChange, eduicb *cbOnCfgEdit,
                                     eduicb *cbOnCfgAdd, eduicb *cbOnCfgDel, eduicb *cbOnCfgCopy,
                                     eduicb *cbOnCfgPaste, char *txt);
EDUIITEM *eduiItemGreyPickCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnPress, char *txt);
void eduiItemColourPickSetHSV(EDUIITEM *i, float h, float s, float v);
void eduiItemColourPickSetRGB(EDUIITEM *i, float r, float g, float b);
EDUIITEM *eduiItemColourPickCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnPress, char *txt);
EDUIITEM *eduiItemTexturePickCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnPress, char *txt);
EDUIITEM *eduiItemGraphCreate(unsigned int uval, EDUIATTR *attr, eduicb *cbOnApply, NUGRAPH *graph, int sizex,
                              int sizey);
void eduiItemGraphAddOnionSkin(EDUIITEM *item, NUGRAPH *graph);
void eduiItemGraphSetCursor(EDUIITEM *item, float x, float y);
void eduiItemGraphSetLabels(EDUIITEM *item, char *title, char *xaxis, char *yaxis);
EDUIITEM *eduiItemSliderCreate(unsigned int uval, EDUIATTR *attr, int mxgroup, eduicb *OnChange, float start,
                               float rng, float val, char *txt);
/* Sets a slider's value. The original inlines it (it has no address on the PC). */
static __inline void eduiItemSliderSetVal(EDUIITEM *i, float val) {
    EDUIITEM_SLIDER *s;

    s = (EDUIITEM_SLIDER *)i;
    s->actval = val;
    s->val = (val - s->start) / s->rng;
}
void eduiItemSliderSetValEx(EDUIITEM *i, float val, int show, int cb);
void eduiItemSliderSetFmt(EDUIITEM *i, char *fmt);
void eduiItemSliderSetGranularity(EDUIITEM *i, float granularity);
EDUIITEM *eduiItemSliderCreateInt(unsigned int uval, EDUIATTR *attr, int mxgroup, eduicb *OnChange, int start,
                                  int rng, int val, char *txt);
EDUIITEM *eduiItemNumberCreate(unsigned int uval, EDUIATTR *attr, int mxgroup, eduicb *OnChange, float start,
                               float rng, float val, char *txt);
EDUIITEM *eduiItemColourSliderCreate(unsigned int uval, EDUIATTR *attr, int mxgroup, eduicb *OnChange, float start,
                                     float rng, float val, unsigned char r, unsigned char g, unsigned char b,
                                     char *txt);
void eduiSetGlobalSliderAccel(float accel);

/* edtools/stded.c (the editors' shared helpers). */
void cbTriggerSubMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
void cbCancelSubMenu(EDUIMENU *menu, EDUIMENU *parent);
void cbNearClipAtCursor(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
void AddColourPick(EDUIMENU *menu, EDUIITEM *item, float *r, float *g, float *b, unsigned int *rgba);
void CreateColourPicker(void);
void RndrOSphere(NUVEC *pos, float r, unsigned int col, int segs, NUMTL *mtl);
void RndrOSquare(NUVEC *pos, float r, unsigned int col, NUMTL *mtl);

#endif
