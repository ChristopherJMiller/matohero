#include "edui.h"

#include <stdio.h>

#include "folded.h"
#include "nucamera.h"
#include "numtx.h"
#include "nuvec.h"
#include "nuvu0.h"

/* The editors' shared helpers (PS2: gameapi/stded/stded.c): the sub-menu callbacks, the
 * colour picker menu and the debug shapes (a circle in three planes' worth of line
 * segments). Names are the PS2's; the statics' are ours. */

/* The colour picker: its menu, the colour picker item, the "R:.. G:.. B:.." item that
 * toggles RGB and HSV, the clipboard buttons and where the colour is written. */
// GLOBAL: BIONICLE 0x6cb8c4
static EDUIMENU *cp_menu;

// GLOBAL: BIONICLE 0x6cb8c8
static eduicbp *cp_oldprocess;

// GLOBAL: BIONICLE 0x6cb8cc
static float *cp_pb;

// GLOBAL: BIONICLE 0x6cb8d0
static float cp_b;

// GLOBAL: BIONICLE 0x6cb8d4
static float cp_g;

// GLOBAL: BIONICLE 0x6cb8d8
static EDUIITEM *cp_modeitem;

// GLOBAL: BIONICLE 0x6cb8dc
static float *cp_pr;

// GLOBAL: BIONICLE 0x6cb8e0
static EDUIITEM *cp_item;

// GLOBAL: BIONICLE 0x6cb8e4
static EDUIITEM *cp_pasteitem;

// GLOBAL: BIONICLE 0x6cb8e8
static EDUIITEM *cp_copyitem;

// GLOBAL: BIONICLE 0x6cb8ec
static unsigned int *cp_prgba;

// GLOBAL: BIONICLE 0x6cb8f0
static float *cp_pa;

// GLOBAL: BIONICLE 0x6cb8f4
static float *cp_pg;

// GLOBAL: BIONICLE 0x6cb8f8
static float cp_a;

// GLOBAL: BIONICLE 0x6cb8fc
static float cp_r;

/* Set by cbNearClipAtCursor (the near clip at the cursor's depth). */
// GLOBAL: BIONICLE 0x6cb900
static int ed_nearclip_at_cursor;

// GLOBAL: BIONICLE 0x6cb904
static int cp_initialised;

/* The clipboard colour. */
// GLOBAL: BIONICLE 0x611d54
static float cp_clip_r;

// GLOBAL: BIONICLE 0x611d58
static float cp_clip_g;

// GLOBAL: BIONICLE 0x611d5c
static float cp_clip_b;

/* Opens the sub-menu in the item's value beside the item. */
// FUNCTION: BIONICLE 0x532be0
void cbTriggerSubMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *submenu;

    submenu = (EDUIMENU *)item->uval;
    if (submenu) {
        eduiMenuAttach(menu, submenu);
        submenu->x = item->xp + 10;
        submenu->y = 50;
        submenu->y = (nurndr_pixel_height * 2 - submenu->h < 50) ? nurndr_pixel_height * 2 - submenu->h : 50;
    }
    item->highlight = 0;
}

// FUNCTION: BIONICLE 0x532c30
void cbCancelSubMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDetach(menu);
}

// FUNCTION: BIONICLE 0x532c40
void cbNearClipAtCursor(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    ed_nearclip_at_cursor = item->highlight;
}

/* The picker's colour was chosen: copies it out and closes the picker. */
// FUNCTION: BIONICLE 0x532c60
static void cbColourPickSel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_COLOURPICK *cp;
    float b;

    cp = (EDUIITEM_COLOURPICK *)cp_item;
    *cp_pr = cp->r;
    *cp_pg = cp->g;
    b = cp->b;
    *cp_pb = b;
    if (cp_prgba) {
        *cp_prgba = (((((int)(*cp_pa * 255.0f) << 8) | ((int)(b * 255.0f) & 0xff)) << 8 | ((int)(*cp_pg * 255.0f) & 0xff)) << 8) | ((int)(*cp_pr * 255.0f) & 0xff);
    }
    eduiMenuDetach(menu);
}

/* Runs the picker's own process, then shows the colour as "R:.. G:.. B:.." or "H:.. S:.. V:..". */
// FUNCTION: BIONICLE 0x532d10
static unsigned int cbProcessColourPick(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad) {
    EDUIITEM_COLOURPICK *cp;
    unsigned int buttons;
    char txt[256];

    cp = (EDUIITEM_COLOURPICK *)cp_item;
    buttons = cp_oldprocess(m, item, frametime, pad);
    if (cp_modeitem->uval) {
        // STRING: BIONICLE 0x5dfd54
        sprintf(txt, "R:%1.2f G:%1.2f B:%1.2f", cp->r, cp->g, cp->b);
    } else {
        // STRING: BIONICLE 0x5dfd3c
        sprintf(txt, "H:%1.2f S:%1.2f V:%1.2f", cp->h, cp->s, cp->v);
    }
    eduiItemSetText(cp_modeitem, txt);
    return buttons;
}

/* Copies the colour to the clipboard and shows it on the paste button. */
// FUNCTION: BIONICLE 0x532dd0
static void cbCopy(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    cp_clip_r = *cp_pr;
    cp_clip_g = *cp_pg;
    cp_clip_b = *cp_pb;
    cp_pasteitem->attr.bcol[0] = (((((char)0x80 << 8) | ((int)(cp_clip_b * 255.0f) & 0xff)) << 8 | ((int)(cp_clip_g * 255.0f) & 0xff)) << 8) | ((int)(cp_clip_r * 255.0f) & 0xff);
}

/* Pastes the clipboard colour. */
// FUNCTION: BIONICLE 0x532e60
static void cbPaste(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    *cp_pr = cp_clip_r;
    *cp_pg = cp_clip_g;
    *cp_pb = cp_clip_b;
    if (cp_prgba) {
        *cp_prgba = (((((int)(*cp_pa * 255.0f) << 8) | ((int)(cp_clip_b * 255.0f) & 0xff)) << 8 | ((int)(*cp_pg * 255.0f) & 0xff)) << 8) | ((int)(*cp_pr * 255.0f) & 0xff);
    }
    eduiItemColourPickSetRGB(cp_item, cp_clip_r, cp_clip_g, cp_clip_b);
}

/* Switches the picker's readout between RGB and HSV. */
// FUNCTION: BIONICLE 0x532f20
static void cbToggleIndicatorMode(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_COLOURPICK *cp;
    char txt[256];

    item->uval = 1 - item->uval;
    cp = (EDUIITEM_COLOURPICK *)cp_item;
    if (item->uval) {
        sprintf(txt, "R:%1.2f G:%1.2f B:%1.2f", cp->r, cp->g, cp->b);
    } else {
        sprintf(txt, "H:%1.2f S:%1.2f V:%1.2f", cp->h, cp->s, cp->v);
    }
    eduiItemSetText(item, txt);
}

/* Opens the colour picker beside an item, editing r/g/b (floats) or, if r/g/b are NULL, an
 * RGBA word. */
// FUNCTION: BIONICLE 0x532fc0
void AddColourPick(EDUIMENU *menu, EDUIITEM *item, float *r, float *g, float *b, unsigned int *rgba) {
    float *pr;
    float *pg;
    float *pb;
    int y;
    char txt[256];

    eduiMenuAttach(menu, cp_menu);
    if (item) {
        cp_menu->x = item->xp + 10;
        y = item->yp;
    } else {
        cp_menu->x = 10 + menu->x;
        y = menu->y;
    }
    cp_menu->y = y + 10;
    cp_menu->y = (cp_menu->y < nurndr_pixel_height - cp_menu->h - 20) ? cp_menu->y : nurndr_pixel_height - cp_menu->h - 20;
    cp_prgba = rgba;
    if (rgba) {
        cp_r = (*rgba & 0xff) / 255.0f;
        cp_g = ((unsigned char *)rgba)[1] / 255.0f;
        cp_b = ((unsigned char *)rgba)[2] / 255.0f;
        cp_a = ((unsigned char *)rgba)[3] / 255.0f;
        pr = &cp_r;
        pg = &cp_g;
        pb = &cp_b;
    } else {
        pr = r;
        pg = g;
        pb = b;
    }
    cp_pb = pb;
    cp_pg = pg;
    cp_pr = pr;
    cp_pa = &cp_a;
    eduiItemColourPickSetRGB(cp_item, *pr, *pg, *pb);
    sprintf(txt, "R:%1.2f G:%1.2f B:%1.2f", *cp_pr, *cp_pg, *cp_pb);
    eduiItemSetText(cp_modeitem, txt);
}

/* Makes the colour picker menu (once). */
// FUNCTION: BIONICLE 0x5331a0
void CreateColourPicker(void) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x800000ff;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80f0f0f0;
    if (!cp_initialised) {
        cp_initialised = 1;
        // STRING: BIONICLE 0x5dfda8
        cp_menu = eduiMenuCreate(200, 70, 180, 250, 0, cbCancelSubMenu, "Pick Colour");
        if (cp_menu) {
            cp_item = eduiMenuAddItem(cp_menu, eduiItemColourPickCreate(0, &attr, cbColourPickSel, ""));
            cp_oldprocess = cp_item->Process;
            cp_item->Process = cbProcessColourPick;
            // STRING: BIONICLE 0x5dfd98
            cp_modeitem = eduiMenuAddItem(cp_menu, eduiItemSelCreate(1, &attr, 0, 0, cbToggleIndicatorMode, "R:?? G:?? B:??"));
            // STRING: BIONICLE 0x5dfd84
            cp_copyitem = eduiMenuAddItem(cp_menu, eduiItemSelCreate(1, &attr, 0, 0, cbCopy, "Copy To Clipboard"));
            // STRING: BIONICLE 0x5dfd6c
            cp_pasteitem = eduiMenuAddItem(cp_menu, eduiItemSelCreate(1, &attr, 0, 0, cbPaste, "Paste From Clipboard"));
        }
    }
}

/* Draws the segment p[0]..p[1], moved by mtx (if any); the PC build's line is an empty
 * function. */
// FUNCTION: BIONICLE 0x5332d0
__declspec(noinline) static void RndrDebugLine(NUMTX *mtx, NUVTX_TC1 *p) {
    _VUVEC p1;
    _VUVEC p2;
    _VUMTX *pm0;
    _VUMTX vmtx;

    p1.v = p[0].pnt;
    p2.v = p[1].pnt;
    if (mtx) {
        pm0 = (_VUMTX *)mtx;
        if ((unsigned int)pm0 & 15) {
            vmtx = *pm0;
            pm0 = &vmtx;
        }
        NuVecMtxTransform(&p1.v, &p1.v, &pm0->m);
        NuVecMtxTransform(&p2.v, &p2.v, &pm0->m);
    }
    NuRndrLine3dDbg(p1.x, p1.y, p1.z, p2.x, p2.y, p2.z, p[0].diffuse);
}

/* A circle of radius r around pos in the camera's plane, in segs segments. */
// FUNCTION: BIONICLE 0x533370
void RndrOSphere(NUVEC *pos, float r, unsigned int col, int segs, NUMTL *mtl) {
    NUMTX mtx;
    NUVTX_TC1 p[2];
    int n;
    int step;

    mtx = global_camera.mtx;
    mtx._30 = pos->x;
    mtx._31 = pos->y;
    mtx._32 = pos->z;
    p[0].diffuse = col;
    p[1].diffuse = col;
    p[0].pnt.x = r;
    p[0].pnt.y = 0.0f;
    p[0].pnt.z = 0.0f;
    step = 0x10000 / segs;
    NuVecRotateZ(&p[1].pnt, &p[0].pnt, step);
    for (n = segs; n > 0; n--) {
        RndrDebugLine(&mtx, p);
        p[0].pnt = p[1].pnt;
        NuVecRotateZ(&p[1].pnt, &p[1].pnt, step);
    }
}

/* A square of half-width r around pos in the camera's plane. */
// FUNCTION: BIONICLE 0x533450
void RndrOSquare(NUVEC *pos, float r, unsigned int col, NUMTL *mtl) {
    float scale[8];
    NUMTX mtx;
    NUVTX_TC1 p[2];
    int n;

    scale[6] = scale[3] = scale[1] = scale[0] = -1.0f;
    scale[7] = scale[5] = scale[4] = scale[2] = 1.0f;

    mtx = global_camera.mtx;
    mtx._30 = pos->x;
    mtx._31 = pos->y;
    mtx._32 = pos->z;
    p[0].pnt.z = 0.0f;
    p[1].pnt.z = 0.0f;
    p[0].diffuse = col;
    p[1].diffuse = col;
    for (n = 0; n < 4; n++) {
        p[0].pnt.x = r * scale[(n & 3) * 2];
        p[0].pnt.y = r * scale[(n * 2 + 1) & 7];
        p[1].pnt.x = r * scale[(n * 2 + 2) & 7];
        p[1].pnt.y = r * scale[(n * 2 + 3) & 7];
        RndrDebugLine(&mtx, p);
    }
}

/* The camera's view plane (its z axis and distance), kept for the debug drawing. */
// GLOBAL: BIONICLE 0x6cb908
float ed_camera_plane[4];

// FUNCTION: BIONICLE 0x533560
void NuRndrUpdateCameraPlane(void) {
    NUCAMERA cam;

    NuCameraGet(&cam);
    ed_camera_plane[0] = cam.mtx._20;
    ed_camera_plane[1] = cam.mtx._21;
    ed_camera_plane[2] = cam.mtx._22;
    ed_camera_plane[3] = -(cam.mtx._32 * cam.mtx._22 + cam.mtx._31 * cam.mtx._21 + cam.mtx._30 * cam.mtx._20);
}
