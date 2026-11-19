#include "edui.h"

#include <stdio.h>
#include <string.h>

#include "numem.h"
#include "nufloat.h"
#include "nustring.h"

/* The editor's UI: menus and their items. This part: colour conversion, the menu and item
 * list handling, and the first item renderers. */

// STRING: BIONICLE 0x5dbb14
// __FILE__, passed to NuMemAlloc and NuMemFree: ".\\edtools\\edui.c"

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

// GLOBAL: BIONICLE 0x608fc8
static char *TextPickCopyHelp = "Copy L2+R2 Paste L1+R1"; // STRING: BIONICLE 0x5dbaa8

// GLOBAL: BIONICLE 0x608fcc
static int cursor_period = 32;

// GLOBAL: BIONICLE 0x6c75b8
static char *textrow[4];

// GLOBAL: BIONICLE 0x6c75d8
static int item_width;

// GLOBAL: BIONICLE 0x6c75e0
int ui_bgmtl;

// GLOBAL: BIONICLE 0x6c75e4
static float cliph;

// GLOBAL: BIONICLE 0x6c75e8
static float clips;

// GLOBAL: BIONICLE 0x6c75ec
static float clipv;

// GLOBAL: BIONICLE 0x6c75f0
static float clipg;

// GLOBAL: BIONICLE 0x6c7600
static char TextPickCopyBuffer[64];

// GLOBAL: BIONICLE 0x6c7640
static int cursor_flash;

// GLOBAL: BIONICLE 0x3556ac0
NUMTL *uimtls[UIMTL_CNT];

// GLOBAL: BIONICLE 0x3556ad4
EDUIITEM *edui_last_item;

/* RGB (0..1) to HSV (h in degrees); the PS2 has it inline (name ours). */
// FUNCTION: BIONICLE 0x4f6cb0
static void RGBtoHSV(float r, float g, float b, float *h, float *s, float *v) {
    float minv;
    float maxv;

    maxv = MAX(r, MAX(g, b));
    minv = MIN(r, MIN(g, b));
    *v = maxv;
    if (maxv != 0.0f) {
        minv = maxv - minv;
        *s = minv / maxv;
    } else {
        *s = 0.0f;
    }
    if (*s == 0.0f) {
        *h = 0.0f;
        return;
    }
    if (r == maxv) {
        *h = (g - b) / minv;
    } else if (g == maxv) {
        *h = (b - r) / minv + 2.0f;
    } else if (b == maxv) {
        *h = (r - g) / minv + 4.0f;
    }
    *h *= 60.0f;
    if (*h < 0.0f) {
        *h += 360.0f;
    }
}

/* HSV to RGB; the PS2 has it inline (name ours). */
// FUNCTION: BIONICLE 0x4f6e60
static void HSVtoRGB(float h, float s, float v, float *r, float *g, float *b) {
    int i;
    float f;
    float p;
    float q;
    float t;

    if (s == 0.0f) {
        *r = v;
        *g = v;
        *b = v;
        return;
    }
    if (h == 360.0f) {
        h = 0.0f;
    }
    h /= 60.0f;
    i = (int)NuFloor(h);
    f = h - i;
    p = (1.0f - s) * v;
    q = (1.0f - f * s) * v;
    t = (1.0f - (1.0f - f) * s) * v;
    switch (i) {
    case 0:
        *r = v;
        *g = t;
        *b = p;
        return;
    case 1:
        *r = q;
        *g = v;
        *b = p;
        return;
    case 2:
        *r = p;
        *g = v;
        *b = t;
        return;
    case 3:
        *r = p;
        *g = q;
        *b = v;
        return;
    case 4:
        *r = t;
        *g = p;
        *b = v;
        return;
    case 5:
        *r = v;
        *g = p;
        *b = q;
        return;
    }
}

/* A horizontal bar of two-colour gradient from a0 to a1 (fractions of w); x and w in
 * 1/16 pixels... (name ours). */
// FUNCTION: BIONICLE 0x4f6fc0
static void eduiRenderGradBar(int x, int y, int w, int h, float a0, float a1, NUCOLOUR32 c0, NUCOLOUR32 c1) {
    NUCOLOUR32 col[4];
    float fw;
    int x1;
    int x2;

    col[0] = c0;
    col[1] = c1;
    col[2] = c0;
    col[3] = c1;
    w <<= 4;
    fw = (float)w;
    x <<= 4;
    x1 = (int)(fw * a0) + x;
    x2 = (int)(fw * a1) + x;
    NuRndrGradRect2di(x1, y << 3, x2 - x1, h << 3, col, uimtls[ui_bgmtl]);
}

/* A gradient box between four corner colours (the left and right edges are interpolated
 * from the top to the bottom in n steps), covering a0..a1 of the width (name ours). */
// FUNCTION: BIONICLE 0x4f7050
static void eduiRenderGradBox(int x, int y, int w, int h, float a0, float a1, NUCOLOUR32 c0, NUCOLOUR32 c1, NUCOLOUR32 c2, NUCOLOUR32 c3, int n) {
    EDUICOL col[4];
    float fw;
    int x1;
    int x2;
    int i;

    x <<= 4;
    y <<= 3;
    w <<= 4;
    h <<= 3;
    fw = (float)w;
    x1 = (int)(fw * a0) + x;
    x2 = (int)(fw * a1) + x;
    col[0].all = c0;
    col[1].all = c1;
    for (i = 0; i < n; i++) {
        col[2].comp[0] = ((unsigned char *)&c0)[0] + i * (((unsigned char *)&c2)[0] - ((unsigned char *)&c0)[0]) / n;
        col[2].comp[1] = ((unsigned char *)&c0)[1] + i * (((unsigned char *)&c2)[1] - ((unsigned char *)&c0)[1]) / n;
        col[2].comp[2] = ((unsigned char *)&c0)[2] + i * (((unsigned char *)&c2)[2] - ((unsigned char *)&c0)[2]) / n;
        col[2].comp[3] = ((unsigned char *)&c0)[3] + i * (((unsigned char *)&c2)[3] - ((unsigned char *)&c0)[3]) / n;
        col[3].comp[0] = ((unsigned char *)&c1)[0] + i * (((unsigned char *)&c3)[0] - ((unsigned char *)&c1)[0]) / n;
        col[3].comp[1] = ((unsigned char *)&c1)[1] + i * (((unsigned char *)&c3)[1] - ((unsigned char *)&c1)[1]) / n;
        col[3].comp[2] = ((unsigned char *)&c1)[2] + i * (((unsigned char *)&c3)[2] - ((unsigned char *)&c1)[2]) / n;
        col[3].comp[3] = ((unsigned char *)&c1)[3] + i * (((unsigned char *)&c3)[3] - ((unsigned char *)&c1)[3]) / n;
        NuRndrGradRect2di(x1, y + i * h / n, x2 - x1, h / n, (NUCOLOUR32 *)col, uimtls[ui_bgmtl]);
    }
}

/* Frees an item and its text. */
// FUNCTION: BIONICLE 0x4f7340
__inline void eduicbItemDestroy(EDUIMENU *m, EDUIITEM *i) {
    if (i->txt) {
        NuMemFreeAt(i->txt, 699);
    }
    NuMemFreeAt(i, 701);
    m->top = m->items;
}

/* Appends an item. The PS2's eduiMenuAddItem and eduiMenuAddItemLast are the same code;
 * the linker folded them on PC. */
// FUNCTION: BIONICLE 0x4f7380
EDUIITEM *eduiMenuAddItem(EDUIMENU *m, EDUIITEM *i) {
    if (m->tail) {
        m->tail->succ = i;
    } else {
        m->items = i;
    }
    i->prev = m->tail;
    i->succ = NULL;
    m->tail = i;
    m->top = m->items;
    edui_last_item = i;
    m->bot = NULL;
    return i;
}

EDUIITEM *eduiMenuAddItemLast(EDUIMENU *m, EDUIITEM *i) {
    if (m->tail) {
        m->tail->succ = i;
    } else {
        m->items = i;
    }
    i->prev = m->tail;
    i->succ = NULL;
    m->tail = i;
    m->top = m->items;
    edui_last_item = i;
    m->bot = NULL;
    return i;
}

/* Inserts an item at the head. */
// FUNCTION: BIONICLE 0x4f73c0
EDUIITEM *eduiMenuAddItemFirst(EDUIMENU *m, EDUIITEM *i) {
    if (m->items) {
        m->items->prev = i;
    } else {
        m->tail = i;
    }
    i->prev = NULL;
    i->succ = m->items;
    m->items = i;
    m->top = i;
    edui_last_item = i;
    m->bot = NULL;
    return i;
}

/* Bubble sorts the items by text (stops at an item without one). */
// FUNCTION: BIONICLE 0x4f7400
void eduiMenuSortItemsByTxt(EDUIMENU *m) {
    EDUIITEM *i;
    EDUIITEM *it;
    EDUIITEM *succ;
    EDUIITEM *prev;
    int sorted;

    it = m->items;
    if (it != NULL) {
        do {
            i = it;
            sorted = 1;
            while (i->succ != NULL) {
                if (i->txt == NULL || i->succ->txt == NULL) {
                    break;
                }
                if (NuStrICmp(i->txt, i->succ->txt) > 0) {
                    if (i != m->tail) {
                        succ = i->succ;
                        prev = i->prev;
                        i->prev = succ;
                        i->succ = succ->succ;
                        if (i->succ != NULL) {
                            i->succ->prev = i;
                        } else {
                            m->tail = i;
                        }
                        if (prev != NULL) {
                            prev->succ = succ;
                        } else {
                            m->items = succ;
                        }
                        succ->prev = prev;
                        succ->succ = i;
                        m->top = m->items;
                        m->bot = NULL;
                    }
                    if (i == it) {
                        it = i->prev;
                    }
                    sorted = 0;
                } else {
                    i = i->succ;
                }
            }
        } while (!sorted);
    }
}

/* Destroys all items of a menu. */
// FUNCTION: BIONICLE 0x4f74b0
void eduiMenuDestroyItems(EDUIMENU *m) {
    EDUIITEM *next;

    if (m != NULL) {
        while (m->items != NULL) {
            next = m->items->succ;
            m->items->Destroy(m, m->items);
            m->items = next;
        }
        m->tail = NULL;
        m->curr = NULL;
        m->top = NULL;
        m->bot = NULL;
    }
}

/* A menu with room for its title after it. */
// FUNCTION: BIONICLE 0x4f74f0
EDUIMENU *eduiMenuCreate(int x, int y, int w, int h, NUFNT *fnt, eduimcb *OnCancel, char *title) {
    EDUIMENU *m;
    int size;

    size = sizeof(EDUIMENU);
    if (title) {
        size += NuStrLen(title) + 1;
    }
    m = (EDUIMENU *)NuMemAllocAt(size, 977);
    if (m) {
        memset(m, 0, size);
        m->x = x;
        m->y = y;
        m->w = w;
        m->h = h;
        m->fnt = fnt;
        m->OnCancel = OnCancel;
        m->locked = 0;
        m->title = (char *)(m + 1);
        if (title) {
            NuStrCpy(m->title, title);
        }
    }
    return m;
}

/* Sets the menu's width to the widest item plus border. */
// FUNCTION: BIONICLE 0x4f7590
void eduiMenuFitWidth(EDUIMENU *menu, int border) {
    EDUIITEM *i;
    int widest;
    int w;
    int h;
    char tmp[512];
    char tmp2[512];

    i = menu->items;
    widest = 0;
    w = 0;
    NuQFntPushCoordinateSystem(1);
    NuQFntSet(NULL);
    if (menu->title) {
        w = (int)NuQFntPrintLenU(system_qfont, menu->title) >> 4;
        if (w > widest) {
            widest = w;
        }
    }
    while (i) {
        switch (i->type) {
        case EDUI_TEXTPICK:
            h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
            w = h * 10;
            break;
        case EDUI_CHECK:
        case EDUI_TOGGLE:
            if (i->txt) {
                h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
                w = (int)NuQFntPrintLenU(system_qfont, i->txt) >> 4;
                w += h;
            }
            break;
        case EDUI_SLIDER:
            NuStrCpy(tmp, i->txt);
            NuStrCat(tmp, ((EDUIITEM_SLIDER *)i)->fmt);
            sprintf(tmp2, tmp, 0.0);
            w = (int)NuQFntPrintLenU(system_qfont, tmp2) >> 4;
            break;
        default:
            if (i->txt) {
                w = (int)NuQFntPrintLenU(system_qfont, i->txt) >> 4;
            }
            break;
        }
        if (w > widest) {
            widest = w;
        }
        i = i->succ;
    }
    menu->w = widest + border;
    NuQFntPopCoordinateSystem();
}

/* Copies an attribute set to every item of the menu and its children. */
// FUNCTION: BIONICLE 0x4f7750
void eduiMenuSetAttr(EDUIMENU *menu, EDUIATTR *attr) {
    EDUIITEM *i;

    for (;;) {
        for (i = menu->items; i; i = i->succ) {
            i->attr = *attr;
        }
        if (menu->child == NULL) {
            break;
        }
        menu = menu->child;
    }
}

/* Enables or disables every item of the menu and its children. */
// FUNCTION: BIONICLE 0x4f77a0
void eduiMenuSetDisabled(EDUIMENU *menu, int disabled) {
    EDUIITEM *i;

    for (;;) {
        for (i = menu->items; i; i = i->succ) {
            i->disabled = disabled;
        }
        if (menu->child == NULL) {
            break;
        }
        menu = menu->child;
    }
}

/* Chains a child menu after the last of parent's children. */
// FUNCTION: BIONICLE 0x4f77e0
int eduiMenuAttach(EDUIMENU *parent, EDUIMENU *child) {
    EDUIMENU *actual_parent;

    if (child->parent == NULL) {
        actual_parent = parent;
        while (actual_parent->child) {
            actual_parent = actual_parent->child;
        }
        child->parent = actual_parent;
        actual_parent->child = child;
        return 1;
    }
    return 0;
}

/* Unchains a menu and everything after it. */
// FUNCTION: BIONICLE 0x4f7820
__inline int eduiMenuDetach(EDUIMENU *child) {
    if (child->parent) {
        if (child->child) {
            eduiMenuDetach(child->child);
        }
        child->parent->child = NULL;
        child->parent = NULL;
        return 1;
    }
    return 0;
}

/* Highlights an item: a toggle flips, otherwise it becomes the only one lit in its
 * mutual-exclusion group (when it has one). */
// FUNCTION: BIONICLE 0x4f7860
void eduiMenuHighlight(EDUIMENU *menu, EDUIITEM *item) {
    EDUIITEM *i;

    if (item->mxgroup) {
        for (i = menu->items; i; i = i->succ) {
            if (i == item) {
                if (i->type != EDUI_TOGGLE) {
                    i->highlight = 1;
                } else {
                    i->highlight = 1 - i->highlight;
                }
            } else if (i->mxgroup == item->mxgroup) {
                i->highlight = 0;
            }
        }
    }
}

/* Sets an item's text, reallocating when the new text is longer. */
// FUNCTION: BIONICLE 0x4f78c0
int eduiItemSetText(EDUIITEM *i, char *txt) {
    if (i->txt) {
        if (NuStrLen(i->txt) < NuStrLen(txt)) {
            NuMemFreeAt(i->txt, 1181);
            i->txt = NULL;
        }
    }
    if (i->txt == NULL) {
        i->txt = (char *)NuMemAllocAt(NuStrLen(txt) + 1, 1186);
    }
    if (i->txt) {
        NuStrCpy(i->txt, txt);
        return 1;
    }
    return 0;
}

/* A plain item: the cross button highlights it and calls its callback. */
// FUNCTION: BIONICLE 0x4f7950
static unsigned int eduicbProcessSel(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad) {
    if (!(pad->paddata_db & 0x40)) {
        return 0;
    }
    eduiMenuHighlight(m, item);
    if (((EDUIITEM_SEL *)item)->cbOnPress) {
        ((EDUIITEM_SEL *)item)->cbOnPress(m, item, pad->paddata);
    }
    return 0;
}

/* Hatches a disabled item with four diagonal lines (x in 1/16 pixels, y in 1/8). */
// FUNCTION: BIONICLE 0x4f7990
static void eduiDrawDisabled(EDUIITEM *item, int x, int y, int w, int h) {
    int bottom;

    if (item->disabled) {
        x <<= 4;
        y <<= 3;
        w <<= 4;
        h <<= 3;
        bottom = y + h;
        NuRndrLine2di(x, y, x + w / 4, bottom, item->attr.acol[0], uimtls[ui_bgmtl]);
        NuRndrLine2di(x + w / 4, y, x + w / 2, bottom, item->attr.acol[0], uimtls[ui_bgmtl]);
        NuRndrLine2di(x + w / 2, y, x + w * 3 / 4, bottom, item->attr.acol[0], uimtls[ui_bgmtl]);
        NuRndrLine2di(x + w * 3 / 4, y, x + w, bottom, item->attr.acol[0], uimtls[ui_bgmtl]);
    }
}

/* Draws a plain item: its background and the text, aligned left, right or centred.
 * Returns its height. */
// FUNCTION: BIONICLE 0x4f7a80
static int eduicbRenderSel(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    int h;
    int yoff;

    item->xp = x;
    item->yp = y;
    h = (int)(NuQFntHeight(system_qfont) * 0.15625f);
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    NuRndrRect2di(x << 4, y << 3, w << 4, h << 3, item->attr.bcol[item->highlight], uimtls[ui_bgmtl]);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, item->attr.acol[item->highlight]);
    switch (item->text_alignment) {
    case 0:
        NuQFntPrintEx(system_qfont, x << 4, yoff + (y << 3), 0, item->txt);
        break;
    case 1:
        NuQFntPrintEx(system_qfont, (x + w) << 4, yoff + (y << 3), 1, item->txt);
        break;
    default:
        NuQFntPrintEx(system_qfont, (x * 2 + w) << 3, yoff + (y << 3), item->text_alignment, item->txt);
        break;
    }
    return h;
}

/* A plain item with a colour swatch of the picker's current colour on the right. */
// FUNCTION: BIONICLE 0x4f7be0
static int eduicbRenderSelWithClipColour(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    int h;
    int yoff;
    float r;
    float g;
    float b;
    NUCOLOUR32 col;

    item->xp = x;
    item->yp = y;
    h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    NuRndrRect2di(x << 4, y << 3, w << 4, h << 3, item->attr.bcol[item->highlight], uimtls[ui_bgmtl]);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, item->attr.acol[item->highlight]);
    NuQFntPrintEx(system_qfont, (x * 2 + w) << 3, yoff + (y << 3), 2, item->txt);
    if (item->type == EDUI_GRADPICK) {
        HSVtoRGB(cliph, clips, clipv, &r, &g, &b);
    } else {
        HSVtoRGB(0.0f, 0.0f, clipg, &r, &g, &b);
    }
    col = (((((0x80 << 8) | (int)(b * 255.0f)) << 8) | (int)(g * 255.0f)) << 8) | (int)(r * 255.0f);
    eduiRenderGradBar(x + w - 45, y, 40, h, 0.0f, 1.0f, col, col);
    return h;
}

/* A check box: the text, then a diamond on the right (outlined, or a tick when lit). */
// FUNCTION: BIONICLE 0x4f7d80
static int eduicbRenderCheck(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    int h;
    int yoff;
    int pts[12];
    int l;
    int r;
    int t;
    int b;

    item->xp = x;
    item->yp = y;
    h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    NuRndrRect2di(x << 4, y << 3, w << 4, h << 3, item->attr.bcol[0], uimtls[ui_bgmtl]);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, item->attr.acol[item->highlight]);
    NuQFntPrintEx(system_qfont, x << 4, yoff + (y << 3), 0, item->txt);
    l = ((x - h + w) << 4) - 16;
    t = (y << 3) + 16;
    r = l + ((h - 3) << 4);
    b = t + ((h - 3) << 3);
    if (item->highlight) {
        pts[0] = l;
        pts[1] = (b + t) >> 1;
        pts[2] = (((r + l) >> 1) + l) >> 1;
        pts[3] = (pts[1] + b) >> 1;
        pts[4] = pts[2];
        pts[5] = b;
        pts[6] = r;
        pts[7] = t;
        NuRndrTriStrip2di(pts, 0, 4, item->attr.acol[0], uimtls[0]);
    } else {
        pts[0] = l;
        pts[1] = (b + t) >> 1;
        pts[2] = (((r + l) >> 1) + l) >> 1;
        pts[3] = (pts[1] + b) >> 1;
        pts[4] = r;
        pts[5] = t;
        pts[6] = pts[2];
        pts[7] = b;
        pts[8] = l;
        pts[9] = pts[1];
        NuRndrLineStrip2di(pts, 0, 5, item->attr.acol[0], uimtls[0]);
    }
    return h;
}

/* Text-pick item: frees the format as well. */
// FUNCTION: BIONICLE 0x4f7f60
static void eduicbItemTextPickDestroy(EDUIMENU *m, EDUIITEM *i) {
    if (((EDUIITEM_TEXTPICK *)i)->fmt) {
        NuMemFreeAt(((EDUIITEM_TEXTPICK *)i)->fmt, 1468);
    }
    eduicbItemDestroy(m, i);
}

/* Sets the printf format used to show the value, reallocating when it gets longer. */
// FUNCTION: BIONICLE 0x4f7fc0
void eduiItemTextPickSetFmt(EDUIITEM *i, char *fmt) {
    EDUIITEM_TEXTPICK *tp;

    tp = (EDUIITEM_TEXTPICK *)i;
    if (tp->fmt != NULL) {
        if (NuStrLen(tp->fmt) < NuStrLen(fmt)) {
            NuMemFreeAt(tp->fmt, 1479);
            tp->fmt = (char *)NuMemAllocAt(NuStrLen(fmt) + 1, 1480);
        }
    } else {
        tp->fmt = (char *)NuMemAllocAt(NuStrLen(fmt) + 1, 1484);
    }
    NuStrCpy(tp->fmt, fmt);
}

/* Picking an entry of a text-pick's list: copies it to the text-pick, calls its OnEnter
 * and closes the list menu. */
// FUNCTION: BIONICLE 0x4f8050
static void tpentOnEnter(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_TEXTPICK *ptp;

    ptp = (EDUIITEM_TEXTPICK *)item->uval;
    NuStrCpy(ptp->buff, ((EDUIITEM_TEXTPICK *)item)->buff);
    if (ptp->OnEnter) {
        ptp->OnEnter(menu->parent, (EDUIITEM *)ptp, buttons);
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

/* Draws the blinking text cursor: a box over the character at curpos (name ours; x and y
 * are in 1/16 pixels). */
// FUNCTION: BIONICLE 0x4f80d0
static void eduiRenderCursor(char *txt, int curpos, int x, int y, NUCOLOUR32 col) {
    char c[2] = "@";
    int len;
    int xlen;
    int cw;
    char tmp[256];

    if (--cursor_flash <= 0) {
        cursor_flash = cursor_period;
    }
    if (cursor_flash >= cursor_period >> 1) {
        len = NuStrLen(txt);
        if (curpos != 0) {
            NuStrNCpy(tmp, txt, curpos + 1);
            xlen = (int)NuQFntPrintLenU(system_qfont, tmp);
        } else {
            xlen = 0;
        }
        if (curpos < len) {
            c[0] = txt[curpos];
        } else {
            c[0] = 'A';
        }
        cw = (int)NuQFntPrintLenU(system_qfont, c);
        y -= (int)NuQFntBaseline(system_qfont);
        NuRndrRect2di(xlen + x, y, cw, (int)NuQFntHeight(system_qfont), col, 0);
    }
}

/* Draws a text-pick: while being edited it shows the character grid, the text and the
 * cursor; otherwise one or two lines. Returns its height. */
// FUNCTION: BIONICLE 0x4f81f0
static int eduicbRenderTextPick(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    EDUIITEM_TEXTPICK *tp;
    char c[2] = "0";
    char tmp[64];
    int h;
    int yoff;
    int row;
    int col;
    NUCOLOUR32 cc;

    tp = (EDUIITEM_TEXTPICK *)item;
    tp->i.xp = x;
    tp->i.yp = y;
    h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    if (tp->active) {
        item_width = MAX(w, h * 10);
        NuRndrRect2di(x << 4, y << 3, item_width << 4, tp->clipbuffer ? h * 3 << 4 : h * 5 << 3, tp->i.attr.bcol[0],
                      uimtls[ui_bgmtl]);
        for (row = 0; row < 4; row++) {
            for (col = 0; col < 10; col++) {
                if (row == tp->y && col == tp->x) {
                    NuQFntSet(system_qfont);
                    cc = tp->i.attr.acol[1];
                } else {
                    NuQFntSet(system_qfont);
                    cc = tp->i.attr.acol[0];
                }
                NuQFntSetColour(system_qfont, cc);
                c[0] = textrow[row][col];
                NuQFntPrintEx(system_qfont, (x << 4) + (col * h << 4), yoff + ((y + row * h) << 3), 0, c);
            }
        }
        NuQFntSet(system_qfont);
        NuQFntSetColour(system_qfont, tp->i.attr.acol[1]);
        NuQFntPrintEx(system_qfont, x << 4, yoff + ((row * h + y) << 3), 0, tp->buff);
        eduiRenderCursor(tp->buff, tp->curpos, x << 4, yoff + ((row * h + y) << 3), tp->i.attr.acol[1] ^ 0xffffff);
        row++;
        if (tp->clipbuffer) {
            NuQFntSet(system_qfont);
            NuQFntSetColour(system_qfont, tp->i.attr.acol[0]);
            NuQFntPrintEx(system_qfont, x << 4, yoff + ((row * h + y) << 3), 0,
                          TextPickCopyBuffer[0] ? TextPickCopyBuffer : TextPickCopyHelp);
            return h * 6;
        }
        return h * 5;
    }
    if (tp->doubleheight) {
        NuRndrRect2di(x << 4, y << 3, w << 4, h << 4, tp->i.attr.bcol[tp->i.highlight], uimtls[ui_bgmtl]);
        NuQFntSet(system_qfont);
        NuQFntSetColour(system_qfont, tp->i.attr.acol[tp->i.highlight]);
        NuQFntPrintEx(system_qfont, (x * 2 + w) << 3, yoff + (y << 3), 2, tp->i.txt);
        NuQFntPrintEx(system_qfont, (x * 2 + w) << 3, yoff + ((h + y) << 3), 2, tp->fmt, tp->buff);
        return h * 2;
    }
    NuRndrRect2di(x << 4, y << 3, w << 4, h << 3, tp->i.attr.bcol[tp->i.highlight], uimtls[ui_bgmtl]);
    sprintf(tmp, tp->fmt, tp->buff);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, tp->i.attr.acol[tp->i.highlight]);
    NuQFntPrintEx(system_qfont, x << 4, yoff + (y << 3), 0, "%s %s", tp->i.txt, tmp);
    return h;
}

/* The gradient picker's copy button: remembers the picked stage's colour for pasting,
 * calls the callback and closes the menu. */
// FUNCTION: BIONICLE 0x4f8650
static void cbgpcfgCopy(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_GRADPICK *gp;

    gp = (EDUIITEM_GRADPICK *)item->uval;
    if (gp->pick) {
        if (item->type == EDUI_GRADPICK) {
            cliph = gp->pick->h;
            clips = gp->pick->s;
            clipv = gp->pick->v;
        }
        if (item->type == EDUI_GREYGRADPICK) {
            clipg = gp->pick->v;
        }
        if (gp->cbOnCfgCopy) {
            gp->cbOnCfgCopy(menu, item, buttons);
        }
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

/* Destroys a menu and its items. */
// FUNCTION: BIONICLE 0x4f8700
__inline void eduiMenuDestroy(EDUIMENU *m) {
    if (m != NULL) {
        eduiMenuDestroyItems(m);
        NuMemFreeAt(m, 961);
    }
}

/* Sets a gradient stage's colour from HSV. */
// FUNCTION: BIONICLE 0x4f8730
void eduiGradStageSetHSV(EDUIGRADSTAGE *gs, float h, float s, float v) {
    float r;
    float g;
    float b;

    HSVtoRGB(h, s, v, &r, &g, &b);
    r *= 255.0f;
    g *= 255.0f;
    b *= 255.0f;
    gs->col = (((((char)0x80 << 8) | (int)b) << 8 | (int)g) << 8) | (int)r;
    gs->v = v;
    gs->h = h;
    gs->s = s;
}

/* Inserts a gradient stage at pos (the list is sorted) and picks it. */
// FUNCTION: BIONICLE 0x4f87e0
EDUIGRADSTAGE *eduiGradStageAdd(EDUIITEM *i, float pos, float h, float s, float v) {
    EDUIGRADSTAGE *gs;
    EDUIGRADSTAGE *succ;
    EDUIGRADSTAGE *prev;

    gs = (EDUIGRADSTAGE *)NuMemAllocAt(sizeof(EDUIGRADSTAGE), 2502);
    if (gs) {
        memset(gs, 0, sizeof(EDUIGRADSTAGE));
        prev = NULL;
        for (succ = ((EDUIITEM_GRADPICK *)i)->stages; succ; succ = succ->succ) {
            if (succ->pos > pos) {
                break;
            }
            prev = succ;
        }
        if (prev) {
            prev->succ = gs;
        } else {
            ((EDUIITEM_GRADPICK *)i)->stages = gs;
        }
        if (succ) {
            succ->prev = gs;
        }
        gs->prev = prev;
        gs->succ = succ;
        gs->pos = pos;
        eduiGradStageSetHSV(gs, h, s, v);
        ((EDUIITEM_GRADPICK *)i)->pick = gs;
    }
    return gs;
}

/* Adds a stage from an RGB colour. */
// FUNCTION: BIONICLE 0x4f8880
EDUIGRADSTAGE *eduiGradStageAddRGB(EDUIITEM *i, float pos, float r, float g, float b) {
    float h;
    float s;
    float v;

    RGBtoHSV(r, g, b, &h, &s, &v);
    return eduiGradStageAdd(i, pos, h, s, v);
}
