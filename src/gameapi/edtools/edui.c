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

// GLOBAL: BIONICLE 0x608fa4
static float slider_acceleration = 0.016666668f;

// GLOBAL: BIONICLE 0x608fa8
static char *textcaps[4] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL_", "ZXCVBNM<>?"};

// GLOBAL: BIONICLE 0x608fb8
static char *textlow[4] = {"1234567890", "qwertyuiop", "asdfghjkl_", "zxcvbnm<>?"};

// GLOBAL: BIONICLE 0x608fc8
static char *TextPickCopyHelp = "Copy L2+R2 Paste L1+R1"; // STRING: BIONICLE 0x5dbaa8

// GLOBAL: BIONICLE 0x608fcc
static int cursor_period = 32;

// GLOBAL: BIONICLE 0x608fd0
int edui_filepick_listsize = 8;

// GLOBAL: BIONICLE 0x608fe0
static int rep_timer = 30;

// GLOBAL: BIONICLE 0x608fe4
static float dynascale = 1.0f;

// GLOBAL: BIONICLE 0x6c75a0
static float tp_right_rept;

// GLOBAL: BIONICLE 0x6c75a4
static float tp_up_rept;

// GLOBAL: BIONICLE 0x6c75ac
static EDUIMENU *tpent;

// GLOBAL: BIONICLE 0x6c75b0
static float tp_left_rept;

// GLOBAL: BIONICLE 0x6c75b4
static EDUIMENU *gpcfg;

// GLOBAL: BIONICLE 0x6c75b8
static char *textrow[4];

// GLOBAL: BIONICLE 0x6c75d4
static float tp_down_rept;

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

// GLOBAL: BIONICLE 0x6c75f4
static float framefix;

// GLOBAL: BIONICLE 0x6c75f8
static EDUIMENU *active_menu;

// GLOBAL: BIONICLE 0x6c7600
static char TextPickCopyBuffer[64];

// GLOBAL: BIONICLE 0x6c7640
static int cursor_flash;

// GLOBAL: BIONICLE 0x6c765c
static float accel;

// GLOBAL: BIONICLE 0x6c7660
static float up_rept;

// GLOBAL: BIONICLE 0x6c7664
static float down_rept;

// GLOBAL: BIONICLE 0x3556aa8
EDUIMENU *edui_messagemenu;

// GLOBAL: BIONICLE 0x3556ac0
NUMTL *uimtls[UIMTL_CNT];

// GLOBAL: BIONICLE 0x3556ad4
EDUIITEM *edui_last_item;

/* RGB (0..1) to HSV (h in degrees); the PS2 has it inline (name ours). */
// FUNCTION: BIONICLE 0x4f6cb0
static void RGBtoHSV(float r, float g, float b, float *h, float *s, float *v) {
    float delta;
    float minv;
    float maxv;

    maxv = MAX(r, MAX(g, b));
    minv = MIN(r, MIN(g, b));
    *v = maxv;
    if (maxv != 0.0f) {
        *s = (maxv - minv) / maxv;
    } else {
        *s = 0.0f;
    }
    if (*s == 0.0f) {
        *h = 0.0f;
        return;
    }
    delta = maxv - minv;
    if (r == maxv) {
        *h = (g - b) / delta;
    } else if (g == maxv) {
        *h = (b - r) / delta + 2.0f;
    } else if (b == maxv) {
        *h = (r - g) / delta + 4.0f;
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
    int x1;
    int x2;

    col[2] = c0;
    col[0] = c0;
    col[3] = c1;
    col[1] = c1;
    x <<= 4;
    y <<= 3;
    w <<= 4;
    h <<= 3;
    x1 = (int)((float)w * a0) + x;
    x2 = (int)((float)w * a1) + x;
    NuRndrGradRect2di(x1, y, x2 - x1, h, col, uimtls[ui_bgmtl]);
}

/* A gradient box between four corner colours (the left and right edges are interpolated
 * from the top to the bottom in n steps), covering a0..a1 of the width (name ours). */
// FUNCTION: BIONICLE 0x4f7050
static void eduiRenderGradBox(int x, int y, int w, int h, float a0, float a1, NUCOLOUR32 c0, NUCOLOUR32 c1, NUCOLOUR32 c2, NUCOLOUR32 c3, int n) {
    EDUICOL col[4];
    int x1;
    int x2;
    int i;

    x <<= 4;
    y <<= 3;
    w <<= 4;
    h <<= 3;
    x1 = (int)((float)w * a0) + x;
    x2 = (int)((float)w * a1) + x;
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
        col[0].all = col[2].all;
        col[1].all = col[3].all;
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
__inline EDUIITEM *eduiMenuAddItem(EDUIMENU *m, EDUIITEM *i) {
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
__inline int eduiMenuAttach(EDUIMENU *parent, EDUIMENU *child) {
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
int eduiMenuDetach(EDUIMENU *child) {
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
    char *cur;
    int fl;

    cur = i->txt;
    if (cur) {
        fl = NuStrLen(txt);
        if (NuStrLen(cur) < fl) {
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
    if (item->disabled) {
        x <<= 4;
        y <<= 3;
        w <<= 4;
        h <<= 3;
        NuRndrLine2di(x, y, x + w / 4, y + h, item->attr.acol[0], uimtls[ui_bgmtl]);
        NuRndrLine2di(x + w / 4, y, x + w / 2, y + h, item->attr.acol[0], uimtls[ui_bgmtl]);
        NuRndrLine2di(x + w / 2, y, x + w * 3 / 4, y + h, item->attr.acol[0], uimtls[ui_bgmtl]);
        NuRndrLine2di(x + w * 3 / 4, y, x + w, y + h, item->attr.acol[0], uimtls[ui_bgmtl]);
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
    col = (((((0x80 << 8) + (int)(b * 255.0f)) << 8) + (int)(g * 255.0f)) << 8) + (int)(r * 255.0f);
    eduiRenderGradBar(x + w - 45, y, 40, h, 0.0f, 1.0f, col, col);
    return h;
}

/* A check box: the text, then a diamond on the right (outlined, or a tick when lit). */
// FUNCTION: BIONICLE 0x4f7d80
static int eduicbRenderCheck(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    int t;
    int r;
    int b;
    int h;
    int yoff;
    int l;
    int pts[12];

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
        pts[2] = (((r + l) >> 1) + l) >> 1;
        pts[1] = (b + t) >> 1;
        pts[3] = (pts[1] + b) >> 1;
        pts[5] = t;
        pts[4] = r;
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

    char *cur;
    int fl;

    tp = (EDUIITEM_TEXTPICK *)i;
    cur = tp->fmt;
    if (cur != NULL) {
        fl = NuStrLen(fmt);
        if (NuStrLen(cur) < fl) {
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
    int iw;
    int row;
    int col;
    NUCOLOUR32 cc;

    tp = (EDUIITEM_TEXTPICK *)item;
    tp->i.xp = x;
    tp->i.yp = y;
    h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    if (tp->active) {
        iw = w;
        if (iw <= h * 10) {
            iw = h * 10;
        }
        item_width = iw;
        if (tp->clipbuffer) {
            NuRndrRect2di(x << 4, y << 3, item_width << 4, h * 3 << 4, tp->i.attr.bcol[0], uimtls[ui_bgmtl]);
        } else {
            NuRndrRect2di(x << 4, y << 3, item_width << 4, h * 5 << 3, tp->i.attr.bcol[0], uimtls[ui_bgmtl]);
        }
        for (row = 0; row < 4; row++) {
            for (col = 0; col < 10; col++) {
                if (row == tp->y && col == tp->x) {
                    NuQFntSet(system_qfont);
                    NuQFntSetColour(system_qfont, tp->i.attr.acol[1]);
                } else {
                    NuQFntSet(system_qfont);
                    NuQFntSetColour(system_qfont, tp->i.attr.acol[0]);
                }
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

/* Removes a gradient stage from the list (the picked one moves to a neighbour) and frees
 * it. */
// FUNCTION: BIONICLE 0x4f88d0
__inline void eduiGradStageDelete(EDUIITEM *i, EDUIGRADSTAGE *gs) {
    EDUIITEM_GRADPICK *gp;

    gp = (EDUIITEM_GRADPICK *)i;
    if (gs->prev) {
        gs->prev->succ = gs->succ;
    } else {
        gp->stages = gs->succ;
    }
    if (gs->succ) {
        gs->succ->prev = gs->prev;
    }
    gp->pick = gs->succ ? gs->succ : gs->prev;
    NuMemFreeAt(gs, 2560);
}

/* Reads the stages of a gradient picker into data (up to dcnt of them); returns how many
 * there are. */
// FUNCTION: BIONICLE 0x4f8920
int eduiGradPickRead(EDUIITEM *i, EDUIGPDATA *data, int dcnt) {
    int scnt;
    float r;
    float g;
    float b;
    EDUIGRADSTAGE *gs;

    scnt = 0;
    for (gs = ((EDUIITEM_GRADPICK *)i)->stages; gs; gs = gs->succ) {
        if (scnt < dcnt) {
            data[scnt].pos = gs->pos;
            data[scnt].h = gs->h;
            data[scnt].s = gs->s;
            data[scnt].v = gs->v;
            HSVtoRGB(gs->h, gs->s, gs->v, &r, &g, &b);
            data[scnt].r = r;
            data[scnt].g = g;
            data[scnt].b = b;
            data[scnt].col = (((((0x80 << 8) + (int)(b * 255.0f)) << 8) + (int)(g * 255.0f)) << 8) + (int)(r * 255.0f);
            data[scnt].data = gs->data;
        }
        scnt++;
    }
    return scnt;
}

/* Destroys a gradient picker: its stages, then the item. */
// FUNCTION: BIONICLE 0x4f8a20
static void eduicbItemGradPickDestroy(EDUIMENU *m, EDUIITEM *i) {
    while (((EDUIITEM_GRADPICK *)i)->stages) {
        eduiGradStageDelete(i, ((EDUIITEM_GRADPICK *)i)->stages);
    }
    NuMemFreeAt(i, 2610);
}

/* Draws a gradient picker: its label (or the picked stage's position), the gradient and a
 * box for each stage. Returns its height. */
// FUNCTION: BIONICLE 0x4f8a90
static int eduicbRenderGradPick(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    float lastpos;
    EDUIITEM_GRADPICK *gp;
    int px;
    int h;
    int yoff;
    EDUIGRADSTAGE *gs;
    NUCOLOUR32 lastcol;

    gp = (EDUIITEM_GRADPICK *)item;
    item->xp = x;
    item->yp = y;
    h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 2;
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    NuRndrRect2di(x << 4, y << 3, w << 4, h << 3, item->attr.bcol[item->highlight], uimtls[ui_bgmtl]);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, item->attr.acol[item->highlight]);
    if (gp->timer && gp->pick) {
        // STRING: BIONICLE 0x5dbb30
        NuQFntPrintEx(system_qfont, (w + x * 2) << 3, yoff + (y << 3), 2, "%1.03f", gp->pick->pos);
        gp->timer--;
    } else {
        NuQFntPrintEx(system_qfont, (x * 2 + w) << 3, yoff + (y << 3), 2, item->txt);
    }
    gs = gp->stages;
    if (gs) {
        lastpos = gs->pos;
        lastcol = gs->col;
        for (gs = gs->succ; gs; gs = gs->succ) {
            eduiRenderGradBar(x, y + (h >> 1), w, h >> 1, lastpos, gs->pos, lastcol, gs->col);
            lastpos = gs->pos;
            lastcol = gs->col;
        }
    }
    for (gs = gp->stages; gs; gs = gs->succ) {
        px = (int)((float)w * gs->pos) + x;
        NuRndrRect2di((px - 2) << 4, ((h & ~1) - 4 + y * 2) * 4, 80, (h & ~1) * 4 + 16, gs->col, uimtls[UIMTL_SOLID]);
        if (gs == gp->pick) {
            NuRndrLineRect2di((px - 2) << 4, ((h & ~1) - 4 + 2 * y) * 4, 80, (h & ~1) * 4 + 16, 0x80ffffff,
                              uimtls[UIMTL_SOLID]);
        } else {
            NuRndrLineRect2di((px - 2) << 4, ((h & ~1) - 4 + y * 2) * 4, 80, (h & ~1) * 4 + 16, 0x80000000,
                              uimtls[UIMTL_SOLID]);
        }
    }
    return h;
}

/* Sets a colour picker's colour from HSV (inlined where used; no out-of-line copy). */
__inline void eduiItemColourPickSetHSV(EDUIITEM *i, float h, float s, float v) {
    EDUIITEM_COLOURPICK *cp;

    cp = (EDUIITEM_COLOURPICK *)i;
    cp->h = h;
    cp->s = s;
    cp->v = v;
    cp->x = h / 360.0f;
    cp->y = v;
}

/* Sets a colour picker's colour from RGB. */
// FUNCTION: BIONICLE 0x4f8ce0
void eduiItemColourPickSetRGB(EDUIITEM *i, float r, float g, float b) {
    EDUIITEM_COLOURPICK *cp;

    cp = (EDUIITEM_COLOURPICK *)i;
    RGBtoHSV(r, g, b, &cp->h, &cp->s, &cp->v);
    cp->x = cp->h / 360.0f;
    cp->y = cp->v;
}

/* Moves the colour picker's cursor with the left stick (the right and left triggers change
 * the saturation); the cross button calls the callback. */
// FUNCTION: BIONICLE 0x4f8d20
static unsigned int eduicbProcessColourPick(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad) {
    int dx;
    int dy;
    float v;

    dx = pad->l_alg_x - 128;
    if (dx > 0) {
        if (dx < 32) {
            dx = 0;
        } else {
            dx = (dx - 32) * 255 / 223;
        }
    } else if (dx > -32) {
        dx = 0;
    } else {
        dx = (dx + 32) * 255 / 223;
    }
    dy = pad->l_alg_y - 128;
    if (dy > 0) {
        if (dy < 32) {
            dy = 0;
        } else {
            dy = (dy - 32) * 255 / 223;
        }
    } else if (dy > -32) {
        dy = 0;
    } else {
        dy = (dy + 32) * 255 / 223;
    }
    ((EDUIITEM_COLOURPICK *)item)->x = (float)dx * frametime * 0.01f + ((EDUIITEM_COLOURPICK *)item)->x;
    ((EDUIITEM_COLOURPICK *)item)->y = (float)dy * frametime * 0.01f + ((EDUIITEM_COLOURPICK *)item)->y;
    ((EDUIITEM_COLOURPICK *)item)->x = MIN(1.0f, MAX(0.0f, ((EDUIITEM_COLOURPICK *)item)->x));
    ((EDUIITEM_COLOURPICK *)item)->y = MIN(1.0f, MAX(0.0f, ((EDUIITEM_COLOURPICK *)item)->y));
    if (pad->l2_alg) {
        v = ((EDUIITEM_COLOURPICK *)item)->s - (float)pad->l2_alg * frametime * 0.005f;
        ((EDUIITEM_COLOURPICK *)item)->s = MAX(0.0f, v);
        return 1;
    }
    if (pad->r2_alg) {
        ((EDUIITEM_COLOURPICK *)item)->s = MIN(1.0f, (float)pad->r2_alg * frametime * 0.005f + ((EDUIITEM_COLOURPICK *)item)->s);
        return 1;
    }
    ((EDUIITEM_COLOURPICK *)item)->h = ((EDUIITEM_COLOURPICK *)item)->x * 360.0f;
    ((EDUIITEM_COLOURPICK *)item)->v = ((EDUIITEM_COLOURPICK *)item)->y;
    HSVtoRGB(((EDUIITEM_COLOURPICK *)item)->h, ((EDUIITEM_COLOURPICK *)item)->s, ((EDUIITEM_COLOURPICK *)item)->v, &((EDUIITEM_COLOURPICK *)item)->r, &((EDUIITEM_COLOURPICK *)item)->g, &((EDUIITEM_COLOURPICK *)item)->b);
    if ((pad->paddata_db & 0x40) && ((EDUIITEM_COLOURPICK *)item)->cbOnPress) {
        ((EDUIITEM_COLOURPICK *)item)->cbOnPress(m, item, pad->paddata);
    }
    return 0;
}

/* The grey picker: the triggers move the value; the callback fires on cross. */
// FUNCTION: BIONICLE 0x4f8ff0
static unsigned int eduicbProcessGreyPick(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad) {
    EDUIITEM_COLOURPICK *cp;
    int ladj;
    int radj;

    cp = (EDUIITEM_COLOURPICK *)item;
    ladj = pad->l2_alg;
    radj = pad->r2_alg;
    if (pad->l1_alg) {
        ladj = pad->l1_alg;
    }
    if (pad->r1_alg) {
        radj = pad->r1_alg;
    }
    if (ladj) {
        cp->v = MAX(0.0f, cp->v - (float)ladj / 4192.0f);
        return 1;
    }
    if (radj) {
        cp->v = MIN(1.0f, (float)radj / 4192.0f + cp->v);
        return 1;
    }
    cp->s = 0.0f;
    cp->h = 0.0f;
    if ((pad->paddata_db & 0x40) && cp->cbOnPress) {
        cp->cbOnPress(m, item, pad->paddata);
    }
    return 0;
}

/* Draws the colour picker: the hue/value box with a cross at the cursor, the saturation
 * strip and a swatch of the colour. Returns its height. */
// FUNCTION: BIONICLE 0x4f90f0
static int eduicbRenderColourPick(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    EDUIITEM_COLOURPICK *cp;
    int h;
    int b;
    int h8;
    float r;
    float g;
    float bl;
    NUCOLOUR32 col0;
    NUCOLOUR32 col1;

    cp = (EDUIITEM_COLOURPICK *)item;
    item->xp = x;
    item->yp = y;
    h = w * 3 / 4;
    eduiRenderGradBox(x, y, w, h, 0.0f, 0.16666667f, 0x80000000, 0x80000000, 0x800000ff, 0x8000ffff, 8);
    eduiRenderGradBox(x, y, w, h, 0.16666667f, 0.33333334f, 0x80000000, 0x80000000, 0x8000ffff, 0x8000ff00, 8);
    eduiRenderGradBox(x, y, w, h, 0.33333334f, 0.5f, 0x80000000, 0x80000000, 0x8000ff00, 0x80ffff00, 8);
    eduiRenderGradBox(x, y, w, h, 0.5f, 0.6666667f, 0x80000000, 0x80000000, 0x80ffff00, 0x80ff0000, 8);
    eduiRenderGradBox(x, y, w, h, 0.6666667f, 0.8333333f, 0x80000000, 0x80000000, 0x80ff0000, 0x80ff00ff, 8);
    eduiRenderGradBox(x, y, w, h, 0.8333333f, 1.0f, 0x80000000, 0x80000000, 0x80ff00ff, 0x800000ff, 8);
    NuRndrLine2di(x << 4, (int)((float)(int)(float)h * cp->y + (float)y) << 3, ((x + w) << 4) - 16,
                  (int)((float)h * cp->y + (float)y) << 3, 0x80ffffff, uimtls[UIMTL_SOLID]);
    h += y;
    NuRndrLine2di((int)((float)w * cp->x + (float)x) << 4, y << 3, (int)((float)w * cp->x + (float)x) << 4,
                  (h << 3) - 8, 0x80ffffff, uimtls[UIMTL_SOLID]);
    h8 = w / 8;
    HSVtoRGB(cp->h, 1.0f, cp->v, &r, &g, &bl);
    col1 = ((((((char)0x80 << 8) + (int)(bl * 255.0f)) << 8) + (int)(g * 255.0f)) << 8) + (int)(r * 255.0f);
    HSVtoRGB(cp->h, 0.0f, cp->v, &r, &g, &bl);
    col0 = ((((((char)0x80 << 8) + (int)(bl * 255.0f)) << 8) + (int)(g * 255.0f)) << 8) + (int)(r * 255.0f);
    eduiRenderGradBar(x, h, w, h8, 0.0f, 1.0f, col0, col1);
    b = (h8 & ~1) + h * 2;
    NuRndrLine2di((int)((float)(w - 2) * cp->s + (float)(x + 1)) << 4, h << 3,
                  (int)((float)(w - 2) * cp->s + (float)(x + 1)) << 4, 4 * b - 8, 0x80ffffff, uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * cp->s + (float)x) << 4, h << 3,
                  (int)((float)(w - 2) * cp->s + (float)x) << 4, b * 4 - 8, 0x80ffffff, uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * cp->s + (float)(x - 1)) << 4, h << 3,
                  (int)((float)(w - 2) * cp->s + (float)(x - 1)) << 4, b * 4 - 8, 0x80ffffff, uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * cp->s + (float)(x + 1)) << 4, b * 4,
                  (int)((float)(w - 2) * cp->s + (float)(x + 1)) << 4, ((h + h8) << 3) - 8, 0x80000000,
                  uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * cp->s + (float)x) << 4, b * 4,
                  (int)((float)(w - 2) * cp->s + (float)x) << 4, ((h + h8) << 3) - 8, 0x80000000,
                  uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * cp->s + (float)(x - 1)) << 4, b * 4,
                  (int)((float)(w - 2) * cp->s + (float)(x - 1)) << 4, ((h + h8) << 3) - 8, 0x80000000,
                  uimtls[UIMTL_SOLID]);
    HSVtoRGB(cp->h, cp->s, cp->v, &r, &g, &bl);
    col0 = ((((((char)0x80 << 8) + (int)(bl * 255.0f)) << 8) + (int)(g * 255.0f)) << 8) + (int)(r * 255.0f);
    eduiRenderGradBar(x, h + h8, w, h8, 0.0f, 1.0f, col0, col0);
    return w;
}

/* Draws the grey picker: a black to white bar with a marker at the value. Returns its
 * height. */
// FUNCTION: BIONICLE 0x4f95d0
static int eduicbRenderGreyPick(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    int h;
    int b;

    h = w / 4;
    item->xp = x;
    item->yp = y;
    eduiRenderGradBar(x, y, w, h, 0.0f, 1.0f, 0x80000000, 0x80ffffff);
    b = (h & ~1) + y * 2;
    NuRndrLine2di((int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)(x + 1)) << 4, y << 3,
                  (int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)(x + 1)) << 4, b * 4 - 8, 0x80ffffff, uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)x) << 4, y << 3,
                  (int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)x) << 4, b * 4 - 8, 0x80ffffff, uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)(x - 1)) << 4, y << 3,
                  (int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)(x - 1)) << 4, b * 4 - 8, 0x80ffffff, uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)(x + 1)) << 4, b * 4,
                  (int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)(x + 1)) << 4, ((y + h) << 3) - 8, 0x80000000,
                  uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)x) << 4, b * 4,
                  (int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)x) << 4, ((y + h) << 3) - 8, 0x80000000,
                  uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)(x - 1)) << 4, b * 4,
                  (int)((float)(w - 2) * ((EDUIITEM_COLOURPICK *)item)->v + (float)(x - 1)) << 4, ((y + h) << 3) - 8, 0x80000000,
                  uimtls[UIMTL_SOLID]);
    return h;
}

/* The texture picker: the left stick moves the cursor, the triggers zoom, circle toggles
 * which of the two cursors and cross calls the callback. */
// FUNCTION: BIONICLE 0x4f97a0
static unsigned int eduicbProcessTexturePick(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad) {
    int dx;
    int dy;
    int ladj;
    int radj;
    float v;

    dx = pad->l_alg_x - 128;
    if (dx > 0) {
        if (dx < 32) {
            dx = 0;
        } else {
            dx = (dx - 32) * 255 / 223;
        }
    } else if (dx > -32) {
        dx = 0;
    } else {
        dx = (dx + 32) * 255 / 223;
    }
    dy = pad->l_alg_y - 128;
    if (dy > 0) {
        if (dy < 32) {
            dy = 0;
        } else {
            dy = (dy - 32) * 255 / 223;
        }
    } else if (dy > -32) {
        dy = 0;
    } else {
        dy = (dy + 32) * 255 / 223;
    }
    ((EDUIITEM_TEXTUREPICK *)item)->x[((EDUIITEM_TEXTUREPICK *)item)->which] = ((float)dx) / (((EDUIITEM_TEXTUREPICK *)item)->zoom * 8192.0f) + ((EDUIITEM_TEXTUREPICK *)item)->x[((EDUIITEM_TEXTUREPICK *)item)->which];
    ((EDUIITEM_TEXTUREPICK *)item)->y[((EDUIITEM_TEXTUREPICK *)item)->which] = ((float)dy) / (((EDUIITEM_TEXTUREPICK *)item)->zoom * 8192.0f) + ((EDUIITEM_TEXTUREPICK *)item)->y[((EDUIITEM_TEXTUREPICK *)item)->which];
    ((EDUIITEM_TEXTUREPICK *)item)->x[((EDUIITEM_TEXTUREPICK *)item)->which] = MIN(1.0f, MAX(0.0f, ((EDUIITEM_TEXTUREPICK *)item)->x[((EDUIITEM_TEXTUREPICK *)item)->which]));
    ((EDUIITEM_TEXTUREPICK *)item)->y[((EDUIITEM_TEXTUREPICK *)item)->which] = MIN(1.0f, MAX(0.0f, ((EDUIITEM_TEXTUREPICK *)item)->y[((EDUIITEM_TEXTUREPICK *)item)->which]));
    ladj = pad->l2_alg;
    radj = pad->r2_alg;
    if (pad->l1_alg) {
        ladj = pad->l1_alg;
    }
    if (pad->r1_alg) {
        radj = pad->r1_alg;
    }
    if (ladj) {
        v = ((EDUIITEM_TEXTUREPICK *)item)->zoom - (float)ladj / 4192.0f;
        ((EDUIITEM_TEXTUREPICK *)item)->zoom = MAX(1.0f, v);
        return 1;
    }
    if (radj) {
        v = (float)radj / 4192.0f + ((EDUIITEM_TEXTUREPICK *)item)->zoom;
        ((EDUIITEM_TEXTUREPICK *)item)->zoom = MIN(16.0f, v);
        return 1;
    }
    if (pad->paddata_db & 0x100) {
        ((EDUIITEM_TEXTUREPICK *)item)->x[((EDUIITEM_TEXTUREPICK *)item)->which] = (float)(int)(((EDUIITEM_TEXTUREPICK *)item)->x[((EDUIITEM_TEXTUREPICK *)item)->which] * 256.0f + 0.5) / 256.0f;
        ((EDUIITEM_TEXTUREPICK *)item)->y[((EDUIITEM_TEXTUREPICK *)item)->which] = (float)(int)(((EDUIITEM_TEXTUREPICK *)item)->y[((EDUIITEM_TEXTUREPICK *)item)->which] * 256.0f + 0.5) / 256.0f;
    }
    if (pad->paddata_db & 0x80) {
        ((EDUIITEM_TEXTUREPICK *)item)->which = ((EDUIITEM_TEXTUREPICK *)item)->which != 1;
    }
    if ((pad->paddata_db & 0x40) && ((EDUIITEM_TEXTUREPICK *)item)->cbOnPress) {
        ((EDUIITEM_TEXTUREPICK *)item)->cbOnPress(m, item, pad->paddata);
    }
    return 0;
}

/* Draws the texture picker: the picked part of the texture with a cross for each of the
 * two cursors, and the active cursor's position. Returns its height. */
// FUNCTION: BIONICLE 0x4f9ad0
static int eduicbRenderTexturePick(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    int h;
    int yoff;
    float tx;
    unsigned int col[2];
    float ty;
    float tw;
    float th;
    float ox[2];
    float oy[2];
    int i;

    item->xp = x;
    item->yp = y;
    tx = ((EDUIITEM_TEXTUREPICK *)item)->x[((EDUIITEM_TEXTUREPICK *)item)->which] - 0.5 / ((EDUIITEM_TEXTUREPICK *)item)->zoom;
    ty = ((EDUIITEM_TEXTUREPICK *)item)->y[((EDUIITEM_TEXTUREPICK *)item)->which] - 0.5 / ((EDUIITEM_TEXTUREPICK *)item)->zoom;
    tw = 1.0 / ((EDUIITEM_TEXTUREPICK *)item)->zoom;
    th = 1.0 / ((EDUIITEM_TEXTUREPICK *)item)->zoom;
    tx = MIN(1.0f - tw, MAX(0.0f, tx));
    ty = MIN(1.0f - th, MAX(0.0f, ty));
    for (i = 0; i < 2; i++) {
        ox[i] = (((EDUIITEM_TEXTUREPICK *)item)->x[i] - tx) / tw;
        ox[i] = MIN(1.0f, MAX(0.0f, ox[i]));
        oy[i] = (((EDUIITEM_TEXTUREPICK *)item)->y[i] - ty) / th;
        oy[i] = MIN(1.0f, MAX(0.0f, oy[i]));
    }
    col[1] = 0x807f7f7f;
    col[0] = 0x807f7f7f;
    col[((EDUIITEM_TEXTUREPICK *)item)->which] = 0x80ffffff;
    NuRndrRectUV2di(x << 4, y << 3, w << 4, w << 3, tx, ty, tw + tx, th + ty, 0x80808080, ((EDUIITEM_TEXTUREPICK *)item)->mtl);
    for (i = 0; i < 2; i++) {
        NuRndrLine2di(x << 4, (int)((float)(int)(float)w * oy[i] + (float)y) << 3, ((x + w) << 4) - 16,
                      (int)((float)w * oy[i] + (float)y) << 3, col[i], uimtls[UIMTL_SOLID]);
        NuRndrLine2di((int)((float)w * ox[i] + (float)x) << 4, y << 3, (int)((float)w * ox[i] + (float)x) << 4,
                      ((y + w) << 3) - 8, col[i], uimtls[UIMTL_SOLID]);
    }
    y += w;
    h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    NuRndrRect2di(x << 4, y << 3, w << 4, h << 3, item->attr.bcol[item->highlight], uimtls[ui_bgmtl]);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, item->attr.acol[item->highlight]);
    // STRING: BIONICLE 0x5dbb4c
    NuQFntPrintEx(system_qfont, (w + x * 2) << 3, yoff + (y << 3), 2, "%1.03f,%1.03f",
                  ((EDUIITEM_TEXTUREPICK *)item)->x[((EDUIITEM_TEXTUREPICK *)item)->which] * 256.0f, ((EDUIITEM_TEXTUREPICK *)item)->y[((EDUIITEM_TEXTUREPICK *)item)->which] * 256.0f);
    return h + w;
}

/* Sets a slider's value, (optionally) showing it for a while and calling its callback. */
// FUNCTION: BIONICLE 0x4f9f10
void eduiItemSliderSetValEx(EDUIITEM *i, float val, int show, int cb) {
    EDUIITEM_SLIDER *s;

    s = (EDUIITEM_SLIDER *)i;
    s->actval = val;
    s->val = (val - s->start) / s->rng;
    if (show) {
        s->timer = 60;
    }
    if (cb && s->OnChange) {
        s->OnChange(NULL, i, 0);
    }
}

/* Sets the printf format of a slider's value, reallocating when it gets longer. */
// FUNCTION: BIONICLE 0x4f9f60
void eduiItemSliderSetFmt(EDUIITEM *i, char *fmt) {
    EDUIITEM_SLIDER *s;
    char *cur;
    int fl;

    s = (EDUIITEM_SLIDER *)i;
    cur = s->fmt;
    if (cur != NULL) {
        fl = NuStrLen(fmt);
        if (NuStrLen(cur) < fl) {
            NuMemFreeAt(s->fmt, 3924);
            s->fmt = (char *)NuMemAllocAt(NuStrLen(fmt) + 1, 3925);
        }
    } else {
        s->fmt = (char *)NuMemAllocAt(NuStrLen(fmt) + 1, 3929);
    }
    NuStrCpy(s->fmt, fmt);
}

/* Sets how much a slider moves per step. */
// FUNCTION: BIONICLE 0x4f9fe0
void eduiItemSliderSetGranularity(EDUIITEM *i, float granularity) {
    ((EDUIITEM_SLIDER *)i)->granularity = granularity;
}

/* Slider item: frees the format as well. */
// FUNCTION: BIONICLE 0x4f9ff0
static void eduicbItemSliderDestroy(EDUIMENU *m, EDUIITEM *i) {
    if (((EDUIITEM_SLIDER *)i)->fmt) {
        NuMemFreeAt(((EDUIITEM_SLIDER *)i)->fmt, 3952);
    }
    eduicbItemDestroy(m, i);
}

/* The slider: left and right step the value (accelerating while held), the triggers move
 * it smoothly, both together reset it to 0 or 1. */
// FUNCTION: BIONICLE 0x4fa050
static unsigned int eduicbProcessSlider(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad) {
    EDUIITEM_SLIDER *s;
    float scale;

    s = (EDUIITEM_SLIDER *)item;
    if ((pad->paddata & 4) && (pad->paddata & 8)) {
        if (s->start <= 0.0f && s->rng + s->start >= 0.0f) {
            s->actval = 0.0f;
            s->timer = 60;
            s->val = (s->actval - s->start) / s->rng;
            if (s->OnChange) {
                s->OnChange(m, item, pad->paddata);
            }
        } else if (s->start <= 1.0 && s->rng + s->start >= 1.0) {
            s->actval = 1.0f;
            s->timer = 60;
            s->val = (s->actval - s->start) / s->rng;
            if (s->OnChange) {
                s->OnChange(m, item, pad->paddata);
            }
        }
        rep_timer = 30;
        return 0;
    }
    if (pad->paddata & 4) {
        if (0 > rep_timer - 1) {
            rep_timer = 0;
        } else if (--rep_timer != 0 && !(pad->paddata_db & 4)) {
            return 0;
        }
        s->actval = MAX(s->start, s->actval - dynascale * s->granularity);
        if (s->actval > 0.0f) {
            s->actval = dynascale * s->granularity / 2.0 + s->actval;
        } else {
            s->actval = s->actval - dynascale * s->granularity / 2.0;
        }
        scale = ((float)(int)(s->actval / (dynascale * s->granularity)) * dynascale) * ((EDUIITEM_SLIDER *)item)->granularity;
        s->actval = scale;
    } else if (pad->paddata & 8) {
        if (rep_timer - 1 < 0) {
            rep_timer = 0;
        } else if (--rep_timer != 0 && !(pad->paddata_db & 8)) {
            return 0;
        }
        s->actval = MIN(s->rng + s->start, dynascale * s->granularity + s->actval);
        if (s->actval > 0.0f) {
            s->actval = dynascale * s->granularity / 2.0 + s->actval;
        } else {
            s->actval = s->actval - dynascale * s->granularity / 2.0;
        }
        scale = ((float)(int)(s->actval / (dynascale * s->granularity)) * dynascale) * ((EDUIITEM_SLIDER *)item)->granularity;
        s->actval = scale;
    } else {
        rep_timer = 30;
        dynascale = 1.0f;
        if (pad->l2_alg) {
            if (pad->paddata & 0x20) {
                accel = accel * 1.05;
                s->val = MAX(0.0f, s->val - (float)pad->l2_alg * frametime / slider_acceleration * accel);
            } else {
                accel = 1.6276043e-07f;
                s->val = MAX(0.0f, s->val - (float)pad->l2_alg * frametime / slider_acceleration * 1.6276043e-05f);
            }
            /* The PS2 has this tail once per trigger (0x263fe4-0x26401c and 0x2640f0-0x264128);
             * MSVC merges the two (0x4fa48f), and with it written once the R2 arms take the
             * original's registers the other way round (movzx at 0x4fa3ef and 0x4fa441). */
            s->timer = 60;
            s->actval = s->val * s->rng + s->start;
            if (s->OnChange) {
                s->OnChange(m, item, pad->paddata);
            }
            return 0;
        } else if (pad->r2_alg) {
            if (pad->paddata & 0x20) {
                accel = 1.05 * accel;
                s->val = MIN(1.0f, (float)pad->r2_alg * frametime / slider_acceleration * accel + s->val);
            } else {
                accel = 1.6276043e-07f;
                s->val = MIN(1.0f, (float)pad->r2_alg * frametime / slider_acceleration * 1.6276043e-05f + s->val);
            }
        } else {
            accel = 1.6276043e-07f;
            return 0;
        }
        s->timer = 60;
        s->actval = s->val * s->rng + s->start;
        if (s->OnChange) {
            s->OnChange(m, item, pad->paddata);
        }
        return 0;
    }
    s->timer = 60;
    s->val = (scale - s->start) / s->rng;
    if (s->OnChange) {
        s->OnChange(m, item, pad->paddata);
    }
    dynascale = framefix + dynascale;
    return 0;
}

/* Draws a slider: the label with the value, and a tick marks when it is near the centre
 * (a short while after changing). Returns its height. */
// FUNCTION: BIONICLE 0x4fa4e0
static int eduicbRenderSlider(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    EDUIITEM_SLIDER *s;
    int yoff;
    int h;
    char tmp[512];

    s = (EDUIITEM_SLIDER *)item;
    item->xp = x;
    item->yp = y;
    h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    NuRndrRect2di(x << 4, y << 3, w << 4, h << 4, item->attr.bcol[item->highlight], uimtls[ui_bgmtl]);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, item->attr.acol[item->highlight]);
    NuStrCpy(tmp, item->txt);
    NuStrCat(tmp, s->fmt);
    NuQFntPrintEx(system_qfont, (w + x * 2) << 3, yoff + (y << 3), 2, tmp, s->actval);
    y += h;
    if (s->val >= 0.0 && s->val <= 1.0) {
        NuRndrLine2di((int)((float)(w - 2) * s->val + (float)(x + 1)) << 4, y << 3,
                      (int)((float)(w - 2) * s->val + (float)(x + 1)) << 4, (h + y) * 8 - 8,
                      item->attr.acol[item->highlight], uimtls[UIMTL_SOLID]);
        NuRndrLine2di((int)((float)(w - 2) * s->val + (float)x) << 4, y << 3,
                      (int)((float)(w - 2) * s->val + (float)x) << 4, (h + y) * 8 - 8,
                      item->attr.acol[item->highlight], uimtls[UIMTL_SOLID]);
        NuRndrLine2di((int)((float)(w - 2) * s->val + (float)(x - 1)) << 4, y << 3,
                      (int)((float)(w - 2) * s->val + (float)(x - 1)) << 4, (h + y) * 8 - 8,
                      item->attr.acol[item->highlight], uimtls[UIMTL_SOLID]);
    }
    return h * 2;
}

/* Draws an integer slider: like the slider but with the value as an int. */
// FUNCTION: BIONICLE 0x4fa750
static int eduicbRenderSliderInt(EDUIMENU *menu, EDUIITEM *item, int x, int y, int w, int sel) {
    EDUIITEM_SLIDER *s;
    int h;
    int yoff;
    char tmp[512];

    s = (EDUIITEM_SLIDER *)item;
    item->xp = x;
    item->yp = y;
    h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 3;
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    NuRndrRect2di(x << 4, y << 3, w << 4, h << 4, item->attr.bcol[item->highlight], uimtls[UIMTL_SOLID]);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, item->attr.acol[item->highlight]);
    NuStrCpy(tmp, item->txt);
    NuStrCat(tmp, s->fmt);
    NuQFntPrintEx(system_qfont, (w + x * 2) << 3, yoff + (y << 3), 2, tmp, (int)s->actval);
    y += h;
    NuRndrLine2di((int)((float)w * s->val + (float)(x + 1)) << 4, y << 3,
                  (int)((float)w * s->val + (float)(x + 1)) << 4, (h + y) * 8 - 8,
                  item->attr.acol[item->highlight], uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)w * s->val + (float)x) << 4, y << 3,
                  (int)((float)w * s->val + (float)x) << 4, (h + y) * 8 - 8,
                  item->attr.acol[item->highlight], uimtls[UIMTL_SOLID]);
    NuRndrLine2di((int)((float)w * s->val + (float)(x - 1)) << 4, y << 3,
                  (int)((float)w * s->val + (float)(x - 1)) << 4, (h + y) * 8 - 8,
                  item->attr.acol[item->highlight], uimtls[UIMTL_SOLID]);
    return h * 2;
}

/* Destroys the message menu and forgets it. */
// FUNCTION: BIONICLE 0x4fa980
void eduicbCancelMessageMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edui_messagemenu);
    edui_messagemenu = NULL;
}

/* Renders one item (selection box when it is the current one, hatching when disabled).
 * Returns its height. */
// FUNCTION: BIONICLE 0x4fa9c0
int eduiItemRender(EDUIITEM *item, EDUIMENU *menu, int x, int y, int w, int sel) {
    int h;

    item_width = w;
    h = item->Render(menu, item, x, y, w, sel);
    if (sel) {
        NuRndrLineRect2di((x + 1) << 4, y << 3, (item_width << 4) - 16, h * 8 - 8, 0x80ffffff,
                          uimtls[UIMTL_SOLID]);
    }
    eduiDrawDisabled(item, x, y, w, h);
    return h;
}

/* Renders a menu: the title, the visible items from top (with scroll arrows when there are
 * more above or below), a frame, then its child menu. */
// FUNCTION: BIONICLE 0x4faa50
void eduiMenuRender(EDUIMENU *m) {
    EDUIITEM *i;
    int y;
    int h;
    int yoff;
    int track_down;

    y = m->y;
    NuQFntPushCoordinateSystem(1);
    NuQFntPushPrintMode(2);
    NuQFntSet(system_qfont);
    NuQFntSetScale(system_qfont, 0.9f, 0.9f);
    h = (int)(NuQFntHeight(system_qfont) * 0.15625f);
    yoff = (int)(NuQFntHeight(system_qfont) * 0.125f + NuQFntBaseline(system_qfont));
    if (m->title) {
        NuRndrRect2di(m->x << 4, y << 3, m->w << 4, h << 3, 0x80000000, uimtls[ui_bgmtl]);
        NuQFntSet(system_qfont);
        NuQFntSetColour(system_qfont, 0x807f7f7f);
        NuQFntPrintEx(system_qfont, (m->x + 1) << 4, yoff + (y << 3), 0, m->title);
        y += h;
    }
    if (m->top) {
        i = m->top;
        track_down = m->curr != NULL;
        if (i != m->items) {
            h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 4;
            NuRndrRect2di(m->x << 4, y << 3, m->w << 4, h << 3, 0x80000000, uimtls[ui_bgmtl]);
            NuRndrLine2di((m->w + m->x * 2) << 3, (y << 3) + 8, ((m->w + 4 + m->x * 2) << 3) - (h << 4),
                          ((h + y) << 3) - 16, 0x80ffffff, uimtls[UIMTL_SOLID]);
            NuRndrLine2di((m->w + m->x * 2) << 3, (y << 3) + 8, (m->w - 4 + (m->x + h) * 2) << 3,
                          ((h + y) << 3) - 16, 0x80ffffff, uimtls[UIMTL_SOLID]);
            y = h + y;
        }
        m->bot = i;
        while (i) {
            if (i == m->curr) {
                track_down = 0;
            }
            h = eduiItemRender(i, m, m->x, y, m->w, i == m->curr && m->child == NULL);
            i = i->succ;
            y += h;
            if (i == NULL) {
                break;
            }
            if (y >= m->h + m->y) {
                h = (int)(NuQFntHeight(system_qfont) * 1.25f) >> 4;
                NuRndrRect2di(m->x << 4, y << 3, m->w << 4, h << 3, 0x80000000, uimtls[ui_bgmtl]);
                NuRndrLine2di((m->w + m->x * 2) << 3, ((h + y) << 3) - 16,
                              ((m->w + 4 + m->x * 2) << 3) - (h << 4), (y << 3) + 8, 0x80ffffff,
                              uimtls[UIMTL_SOLID]);
                NuRndrLine2di((m->w + m->x * 2) << 3, ((h + y) << 3) - 16, (m->w - 4 + (m->x + h) * 2) << 3,
                              (y << 3) + 8, 0x80ffffff, uimtls[UIMTL_SOLID]);
                break;
            }
            m->bot = i;
        }
        if (track_down && m->top->succ) {
            m->top = m->top->succ;
        }
    }
    NuRndrLineRect2di((m->x << 4) - 16, (m->y << 3) - 8, (m->w + 2) << 4, ((y - m->y) << 3) + 16, 0x80404040,
                      uimtls[UIMTL_SOLID]);
    if (m->child) {
        eduiMenuRender(m->child);
    }
    NuQFntPopPrintMode();
    NuQFntPopCoordinateSystem();
}

/* Processes a menu's input (only the last child gets any): the current item's button
 * callback and Process, then up/down (with L2 for the first/last item, R2 for a page),
 * and circle to cancel. */
// FUNCTION: BIONICLE 0x4fadf0
unsigned int eduiMenuProcess(EDUIMENU *m, float frametime, NUPAD *pad) {
    int top_pressed;
    int up_pressed;
    int down_pressed;
    int page_up_pressed;
    int bot_pressed;
    int page_down_pressed;
    int process_rv;
    EDUIITEM *i;
    int icnt;
    EDUIMENU *parent;

    active_menu = NULL;
    if (pad == NULL) {
        return 0;
    }
    if (m->child) {
        eduiMenuProcess(m->child, frametime, pad);
        return 0;
    }
    active_menu = m;
    if (m->curr == NULL) {
        m->curr = m->items;
    }
    if (m->curr == NULL) {
        return 0;
    }
    /* A callback's non-zero result ends the frame's processing, but the function still
     * returns 0: both exits join the final `xor eax, eax` (0x4fae6b and 0x4fae8a jump to
     * 0x4fb1c5; the PS2 clears v0 in both branches' delay slots, 0x26555c and 0x26558c). */
    if (m->curr->OnButton && pad->paddata && !m->curr->disabled) {
        process_rv = m->curr->OnButton(m, m->curr, pad->paddata, pad->paddata_db);
        if (process_rv) {
            return 0;
        }
    }
    process_rv = 0;
    if (!m->curr->disabled) {
        process_rv = m->curr->Process(m, m->curr, frametime, pad);
    }
    if (process_rv) {
        return 0;
    }
    bot_pressed = 0;
    top_pressed = 0;
    down_pressed = 0;
    up_pressed = 0;
    page_down_pressed = 0;
    page_up_pressed = 0;
    if (pad->paddata_db & 0x1000) {
        up_pressed = 1;
        up_rept = 0.33333334f;
    }
    if ((pad->paddata & 0x1000) && up_rept > 0.0f) {
        up_rept = up_rept - frametime;
        if (up_rept <= 0.0f) {
            up_pressed = 1;
            up_rept = 0.16666667f;
        }
    }
    if ((pad->paddata & 0x8000) && !m->locked) {
        m->x = (int)((float)m->x - MAX(1.0f, 1500.0f * frametime));
    }
    if ((pad->paddata & 0x2000) && !m->locked) {
        m->x = (int)((float)m->x + MAX(1.0f, frametime * 1500.0f));
    }
    if (pad->paddata_db & 0x4000) {
        down_pressed = 1;
        down_rept = 0.33333334f;
    }
    if ((pad->paddata & 0x4000) && down_rept > 0.0f) {
        down_rept = down_rept - frametime;
        if (down_rept <= 0.0f) {
            down_pressed = 1;
            down_rept = 0.16666667f;
        }
    }
    if (up_pressed && (pad->paddata & 1)) {
        top_pressed = 1;
    }
    if (down_pressed && (pad->paddata & 1)) {
        bot_pressed = 1;
    }
    if (up_pressed && (pad->paddata & 2)) {
        page_up_pressed = 1;
    }
    if (down_pressed && (pad->paddata & 2) && m->bot != NULL) {
        icnt = 1;
        for (i = m->top; i && i != m->bot; i = i->succ) {
            icnt++;
        }
        if (icnt == 0) {
            return 0;
        }
        while ((i = m->curr->succ) != NULL) {
            icnt--;
            m->curr = i;
            if (icnt != 0) {
                continue;
            }
            return 0;
        }
    } else if (page_up_pressed && m->bot != NULL) {
        icnt = 1;
        i = m->top;
        while (i && i != m->bot) {
            icnt++;
            i = i->succ;
        }
        m->curr = m->top;
        if (icnt != 0) {
            while (m->curr->prev) {
                icnt--;
                m->curr = m->curr->prev;
                m->top = m->curr;
                if (icnt != 0) {
                    continue;
                }
                return 0;
            }
        }
    } else if (up_pressed && m->curr->prev) {
        for (;;) {
            if (m->curr == m->top) {
                m->top = m->curr->prev;
            }
            m->curr = m->curr->prev;
            if (m->curr->prev == NULL) {
                break;
            }
            if (!top_pressed) {
                return 0;
            }
        }
    } else if (down_pressed && m->curr->succ) {
        for (;;) {
            m->curr = m->curr->succ;
            if (m->curr->succ == NULL) {
                break;
            }
            if (bot_pressed) {
                continue;
            }
            return 0;
        }
        if (bot_pressed) {
            icnt = 1;
            for (i = m->top; i && i != m->bot; i = i->succ) {
                icnt++;
            }
            m->top = m->curr;
            if (icnt != 0) {
                while (m->top->prev) {
                    icnt--;
                    m->top = m->top->prev;
                    if (icnt != 0) {
                        continue;
                    }
                    return 0;
                }
            }
        }
    } else if (pad->paddata_db & 0x10) {
        parent = NULL;
        if (m->parent) {
            parent = m->parent;
            eduiMenuDetach(m);
        }
        if (m->OnCancel) {
            m->OnCancel(m, parent);
        }
    }
    return 0;
}

/* A plain item (the others build on it). */
// FUNCTION: BIONICLE 0x4fb1d0
EDUIITEM *eduiItemSelCreate(bh_uintptr_t uval, EDUIATTR *attr, int highlight, int mxgroup, eduicb *cbOnPress, char *txt) {
    EDUIITEM_SEL *i;

    i = (EDUIITEM_SEL *)NuMemAllocAt(sizeof(EDUIITEM_SEL), 1207);
    if (i) {
        memset(i, 0, sizeof(EDUIITEM_SEL));
        i->i.type = EDUI_SEL;
        i->i.uval = uval;
        i->i.attr = *attr;
        i->i.mxgroup = mxgroup;
        i->i.text_alignment = 2;
        i->i.highlight = highlight;
        i->i.Process = eduicbProcessSel;
        i->i.Render = eduicbRenderSel;
        i->i.Destroy = eduicbItemDestroy;
        eduiItemSetText(&i->i, txt);
        i->cbOnPress = cbOnPress;
        return &i->i;
    }
    return NULL;
}

/* A plain item drawn with the clipboard colour behind it. Inline everywhere on PC (no
 * standalone copy), so no address. */
__inline EDUIITEM *eduiItemSelWithClipColourCreate(bh_uintptr_t uval, EDUIATTR *attr, int highlight, int mxgroup, eduicb *cbOnPress, char *txt) {
    EDUIITEM *i;

    i = eduiItemSelCreate(uval, attr, highlight, mxgroup, cbOnPress, txt);
    if (i) {
        i->Render = eduicbRenderSelWithClipColour;
    }
    return i;
}

/* A check box: a plain item drawn with a tick. */
// FUNCTION: BIONICLE 0x4fb270
EDUIITEM *eduiItemCheckCreate(bh_uintptr_t uval, EDUIATTR *attr, int highlight, int mxgroup, eduicb *cbOnPress, char *txt) {
    EDUIITEM *rv;

    rv = eduiItemSelCreate(uval, attr, highlight, mxgroup, cbOnPress, txt);
    if (rv) {
        rv->type = EDUI_CHECK;
        rv->Process = eduicbProcessSel;
        rv->Render = eduicbRenderCheck;
    }
    return rv;
}

/* A toggle: the same, flipping when pressed. */
// FUNCTION: BIONICLE 0x4fb2b0
EDUIITEM *eduiItemToggleCreate(bh_uintptr_t uval, EDUIATTR *attr, int highlight, int mxgroup, eduicb *cbOnPress, char *txt) {
    EDUIITEM *rv;

    rv = eduiItemSelCreate(uval, attr, highlight, mxgroup, cbOnPress, txt);
    if (rv) {
        rv->type = EDUI_TOGGLE;
        rv->Process = eduicbProcessSel;
        rv->Render = eduicbRenderCheck;
    }
    return rv;
}

static unsigned int eduicbProcessTextPick(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad);

/* A text entry item (a character grid when picked). */
// FUNCTION: BIONICLE 0x4fb2f0
EDUIITEM *eduiItemTextPickCreate(bh_uintptr_t uval, EDUIATTR *attr, eduicb *cbOnEnter, char *txt) {
    EDUIITEM_TEXTPICK *i;

    i = (EDUIITEM_TEXTPICK *)NuMemAllocAt(sizeof(EDUIITEM_TEXTPICK), 1496);
    if (i) {
        memset(i, 0, sizeof(EDUIITEM_TEXTPICK));
        i->i.uval = uval;
        i->i.type = EDUI_TEXTPICK;
        i->i.attr = *attr;
        i->i.text_alignment = 2;
        i->i.mxgroup = 0;
        i->i.Process = eduicbProcessTextPick;
        i->i.Render = eduicbRenderTextPick;
        i->i.Destroy = eduicbItemTextPickDestroy;
        eduiItemSetText(&i->i, txt);
        i->maxlen = 255;
        i->OnEnter = cbOnEnter;
        i->fmt = NULL;
        i->curpos = 0;
        // STRING: BIONICLE 0x5dbb88
        eduiItemTextPickSetFmt(&i->i, "\"%s\"");
        textrow[0] = textcaps[0];
        textrow[1] = textcaps[1];
        textrow[2] = textcaps[2];
        textrow[3] = textcaps[3];
        return &i->i;
    }
    return NULL;
}

/* Opens the character grid menu for a text-pick: a child menu with an editing copy of the
 * item. */
// FUNCTION: BIONICLE 0x4fb3e0
static void eduiAddTextPickEnt(EDUIMENU *m, EDUIITEM *i) {
    EDUIITEM_TEXTPICK *tp;
    EDUIITEM_TEXTPICK *ptp;

    ptp = (EDUIITEM_TEXTPICK *)i;
    // STRING: BIONICLE 0x5dbb90
    tpent = eduiMenuCreate(i->xp + 10, i->yp + 10, 180, 50, m->fnt, NULL, "Enter Text");
    if (tpent) {
        tp = (EDUIITEM_TEXTPICK *)eduiItemTextPickCreate((bh_uintptr_t)i, &ed_attr, tpentOnEnter, "");
        eduiMenuAddItem(tpent, &tp->i);
        eduiMenuAttach(m, tpent);
        tp->i.attr = i->attr;
        NuStrCpy(tp->buff, ptp->buff);
        tp->maxlen = ptp->maxlen;
        tp->active = 1;
        eduiMenuFitWidth(tpent, 8);
        tp->curpos = NuStrLen(tp->buff);
        tp->clipbuffer = ptp->clipbuffer;
    }
}

/* The text-pick's input: a movable cursor over the character grid, cross to type, square
 * to delete, triangle to confirm, and L2+R2 (and friends) for the clipboard. */
// FUNCTION: BIONICLE 0x4fb510
static unsigned int eduicbProcessTextPick(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad) {
    EDUIITEM_TEXTPICK *tp;
    int down_pressed;
    int up_pressed;
    int left_pressed;
    int right_pressed;
    int n;

    tp = (EDUIITEM_TEXTPICK *)item;
    if (tp->active != 0) {
        right_pressed = 0;
        left_pressed = 0;
        down_pressed = 0;
        up_pressed = 0;
        if (pad->paddata_db & 0x1000) {
            up_pressed = 1;
            tp_up_rept = 20.0f;
        }
        if ((pad->paddata & 0x1000) && tp_up_rept > 0.0f) {
            tp_up_rept = tp_up_rept - frametime;
            if (tp_up_rept <= 0.0f) {
                up_pressed = 1;
                tp_up_rept = 0.16666667f;
            }
        }
        if (pad->paddata_db & 0x4000) {
            down_pressed = 1;
            tp_down_rept = 20.0f;
        }
        if ((pad->paddata & 0x4000) && tp_down_rept > 0.0f) {
            tp_down_rept = tp_down_rept - frametime;
            if (tp_down_rept <= 0.0f) {
                down_pressed = 1;
                tp_down_rept = 0.16666667f;
            }
        }
        if (pad->paddata_db & 0x8000) {
            left_pressed = 1;
            tp_left_rept = 20.0f;
        }
        if ((pad->paddata & 0x8000) && tp_left_rept > 0.0f) {
            tp_left_rept = tp_left_rept - frametime;
            if (tp_left_rept <= 0.0f) {
                left_pressed = 1;
                tp_left_rept = 0.16666667f;
            }
        }
        if (pad->paddata_db & 0x2000) {
            right_pressed = 1;
            tp_right_rept = 20.0f;
        }
        if ((pad->paddata & 0x2000) && tp_right_rept > 0.0f) {
            tp_right_rept = tp_right_rept - frametime;
            if (tp_right_rept <= 0.0f) {
                right_pressed = 1;
                tp_right_rept = 0.16666667f;
            }
        }
        if (down_pressed) {
            tp->y++;
            if (tp->clipbuffer) {
                if (tp->y > 5) {
                    tp->y = 0;
                }
            } else if (tp->y > 3) {
                tp->y = 0;
            }
        }
        if (up_pressed) {
            tp->y--;
            if (tp->y < 0) {
                if (tp->clipbuffer) {
                    tp->y = 5;
                } else {
                    tp->y = 3;
                }
            }
        }
        if (left_pressed && tp->y < 4) {
            tp->x--;
            if (tp->x < 0) {
                tp->x = NuStrLen(textrow[tp->y]) - 1;
            }
        }
        if (right_pressed && tp->y < 4) {
            tp->x++;
            if (tp->x >= strlen(textrow[tp->y])) {
                tp->x = 0;
            }
        }
        if ((pad->paddata & 0xc) == 0xc) {
            tp->curpos = 0;
            tp->buff[0] = 0;
            if (tp->clipbuffer && TextPickCopyBuffer[0]) {
                NuStrNCpy(tp->buff, TextPickCopyBuffer, tp->maxlen - 1);
                tp->buff[tp->maxlen - 1] = 0;
                tp->curpos = NuStrLen(tp->buff);
            }
        }
        if ((pad->paddata & 3) == 3 && tp->clipbuffer) {
            NuStrNCpy(TextPickCopyBuffer, tp->buff, 64);
            tp->buff[63] = 0;
        }
        if (pad->paddata_db & 4) {
            tp->curpos = (tp->curpos - 1 < 0) ? 0 : tp->curpos - 1;
        }
        if (pad->paddata_db & 8) {
            tp->curpos = MIN(NuStrLen(tp->buff), tp->curpos + 1);
        }
        if ((pad->paddata_db & 0x40) && NuStrLen(tp->buff) < tp->maxlen) {
            if (tp->curpos < 256) {
                n = 256;
                do {
                    n--;
                    tp->buff[n] = tp->buff[n - 1];
                } while (n > tp->curpos);
            }
            tp->buff[tp->curpos] = textrow[tp->y][tp->x];
            tp->curpos++;
        }
        if ((pad->paddata_db & 0x80) && tp->curpos != 0) {
            if (tp->buff[tp->curpos--] != 0) {
                for (n = tp->curpos; n < 255; n++) {
                    tp->buff[n] = tp->buff[n + 1];
                }
            } else {
                tp->buff[tp->curpos] = 0;
            }
        }
        if ((pad->paddata_db & 0x10) && tp->OnEnter) {
            tp->OnEnter(m, item, pad->paddata);
        }
        if (pad->paddata_db & 0x20) {
            if (textrow[1] == textcaps[1]) {
                textrow[0] = textlow[0];
                textrow[1] = textlow[1];
                textrow[2] = textlow[2];
                textrow[3] = textlow[3];
            } else {
                textrow[1] = textcaps[1];
                textrow[0] = textcaps[0];
                textrow[2] = textcaps[2];
                textrow[3] = textcaps[3];
            }
        }
        return 1;
    }
    if (pad->paddata_db & 0x40) {
        eduiAddTextPickEnt(m, item);
    }
    return 0;
}

/* Gradient picker's add button: adds a stage between the picked one and the next, and
 * closes the menu. */
// FUNCTION: BIONICLE 0x4fb9f0
static void cbgpcfgAdd(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_GRADPICK *gp;
    EDUIGRADSTAGE *gs;
    float pos;
    float h;
    float s;
    float v;

    gp = (EDUIITEM_GRADPICK *)item->uval;
    gs = gp->pick;
    if (gs == NULL) {
        pos = 0.0f;
        h = 0.0f;
        s = 0.0f;
        v = 1.0f;
    } else {
        if (gs->succ) {
            pos = (gs->succ->pos + gs->pos) / 2.0f;
        } else {
            pos = (gs->pos + 1.0f) / 2.0f;
        }
        h = gs->h;
        s = gs->s;
        v = gs->v;
    }
    gp->pick = eduiGradStageAdd(&gp->i, pos, h, s, v);
    if (gp->cbOnCfgAdd) {
        gp->cbOnCfgAdd(menu, item, buttons);
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

/* Gradient picker's delete button. */
// FUNCTION: BIONICLE 0x4fbab0
static void cbgpcfgDel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_GRADPICK *gp;

    gp = (EDUIITEM_GRADPICK *)item->uval;
    if (gp->cbOnCfgDel) {
        gp->cbOnCfgDel(menu, item, buttons);
    }
    if (gp->pick) {
        eduiGradStageDelete(&gp->i, gp->pick);
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

/* Gradient picker's paste button: sets the picked stage's colour from the clipboard. */
// FUNCTION: BIONICLE 0x4fbb30
static void cbgpcfgPaste(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_GRADPICK *gp;

    gp = (EDUIITEM_GRADPICK *)item->uval;
    if (gp->pick) {
        if (item->type == EDUI_GRADPICK) {
            eduiGradStageSetHSV(gp->pick, cliph, clips, clipv);
        }
        if (item->type == EDUI_GREYGRADPICK) {
            eduiGradStageSetHSV(gp->pick, 0.0f, 0.0f, clipg);
        }
        if (gp->cbOnCfgPaste) {
            gp->cbOnCfgPaste(menu, item, buttons);
        }
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

/* The colour picker button of the gradient picker's menu: copies its colour to the stage. */
// FUNCTION: BIONICLE 0x4fbbe0
static void cbgpcfgCPPress(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_GRADPICK *gp;

    gp = (EDUIITEM_GRADPICK *)item->uval;
    if (gp->pick) {
        if (item->type == EDUI_COLOURPICK || item->type == EDUI_GREYPICK) {
            eduiGradStageSetHSV(gp->pick, ((EDUIITEM_COLOURPICK *)item)->h, ((EDUIITEM_COLOURPICK *)item)->s,
                                ((EDUIITEM_COLOURPICK *)item)->v);
        }
        if (gp->cbOnCfgEdit) {
            gp->cbOnCfgEdit(menu, item, buttons);
        }
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

/* A colour picker item. */
// FUNCTION: BIONICLE 0x4fbc70
EDUIITEM *eduiItemColourPickCreate(bh_uintptr_t uval, EDUIATTR *attr, eduicb *cbOnPress, char *txt) {
    EDUIITEM_COLOURPICK *i;

    i = (EDUIITEM_COLOURPICK *)NuMemAllocAt(sizeof(EDUIITEM_COLOURPICK), 2861);
    if (i) {
        memset(i, 0, sizeof(EDUIITEM_COLOURPICK));
        i->i.uval = uval;
        i->i.type = EDUI_COLOURPICK;
        i->i.attr = *attr;
        i->i.text_alignment = 2;
        i->i.mxgroup = 0;
        i->i.Process = eduicbProcessColourPick;
        i->i.Render = eduicbRenderColourPick;
        i->i.Destroy = eduicbItemDestroy;
        eduiItemSetText(&i->i, txt);
        i->x = 0.5f;
        i->y = 0.5f;
        i->v = 0.5f;
        i->cbOnPress = cbOnPress;
        i->h = 180.0f;
        i->s = 1.0f;
        return &i->i;
    }
    return NULL;
}

/* A texture picker item. */
// FUNCTION: BIONICLE 0x4fbd20
EDUIITEM *eduiItemTexturePickCreate(bh_uintptr_t uval, EDUIATTR *attr, eduicb *cbOnPress, char *txt) {
    EDUIITEM_TEXTUREPICK *i;

    i = (EDUIITEM_TEXTUREPICK *)NuMemAllocAt(sizeof(EDUIITEM_TEXTUREPICK), 3197);
    if (i) {
        memset(i, 0, sizeof(EDUIITEM_TEXTUREPICK));
        i->i.uval = uval;
        i->i.type = EDUI_TEXTUREPICK;
        i->i.attr = *attr;
        i->i.text_alignment = 2;
        i->i.mxgroup = 0;
        i->i.Process = eduicbProcessTexturePick;
        i->i.Render = eduicbRenderTexturePick;
        i->i.Destroy = eduicbItemDestroy;
        eduiItemSetText(&i->i, txt);
        i->x[0] = 0.4f;
        i->y[0] = 0.4f;
        i->x[1] = 0.5f;
        i->y[1] = 0.5f;
        i->cbOnPress = cbOnPress;
        i->which = 0;
        i->zoom = 1.0f;
        return &i->i;
    }
    return NULL;
}

/* A slider between start and start + rng. */
// FUNCTION: BIONICLE 0x4fbde0
EDUIITEM *eduiItemSliderCreate(bh_uintptr_t uval, EDUIATTR *attr, int mxgroup, eduicb *OnChange, float start, float rng, float val, char *txt) {
    EDUIITEM_SLIDER *i;

    i = (EDUIITEM_SLIDER *)NuMemAllocAt(sizeof(EDUIITEM_SLIDER), 3965);
    if (i) {
        memset(i, 0, sizeof(EDUIITEM_SLIDER));
        i->i.uval = uval;
        i->i.type = EDUI_SLIDER;
        i->i.attr = *attr;
        i->i.text_alignment = 2;
        i->i.mxgroup = mxgroup;
        i->i.Process = eduicbProcessSlider;
        i->i.Render = eduicbRenderSlider;
        i->i.Destroy = eduicbItemSliderDestroy;
        eduiItemSetText(&i->i, txt);
        i->OnChange = OnChange;
        i->start = start;
        i->rng = rng;
        i->fmt = NULL;
        i->granularity = 0.001f;
        // STRING: BIONICLE 0x5dbb9c
        eduiItemSliderSetFmt(&i->i, "(%1.03f)");
        i->actval = val;
        i->timer = 60;
        i->val = (val - i->start) / i->rng;
        if (i->OnChange) {
            i->OnChange(NULL, &i->i, 0);
        }
        return &i->i;
    }
    return NULL;
}

/* A slider of whole numbers. */
// FUNCTION: BIONICLE 0x4fbed0
EDUIITEM *eduiItemSliderCreateInt(bh_uintptr_t uval, EDUIATTR *attr, int mxgroup, eduicb *OnChange, int start, int rng, int val, char *txt) {
    EDUIITEM *i;

    i = eduiItemSliderCreate(uval, attr, mxgroup, OnChange, (float)start, (float)rng, (float)val, txt);
    if (i) {
        // STRING: BIONICLE 0x5dbb80
        eduiItemSliderSetFmt(i, "(%d)");
        i->Render = eduicbRenderSliderInt;
        ((EDUIITEM_SLIDER *)i)->granularity = 1.0f;
    }
    return i;
}

/* Creates the message menu: one line of text; flag 1 draws it green, otherwise red. */
// FUNCTION: BIONICLE 0x4fbf40
void eduiCreateMessageMenu(EDUIMENU *menu, char *message, int flag) {
    EDUIATTR attr;

    attr.acol[0] = 0x800000c0;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (flag == 1) {
        attr.acol[0] = 0x8000c000;
    }
    // STRING: BIONICLE 0x5c9e28
    edui_messagemenu = eduiMenuCreate(70, 70, 180, 250, menu->fnt, eduicbCancelMessageMenu, "Message");
    if (edui_messagemenu) {
        eduiMenuAddItem(edui_messagemenu, eduiItemSelCreate(1, &attr, 0, 0, NULL, message));
        eduiMenuAttach(menu, edui_messagemenu);
        edui_messagemenu->x = menu->x + 10;
        edui_messagemenu->y = menu->y + 40;
    }
}

/* Opens the gradient picker's menu: the colour (or an edit button), add, delete, copy and
 * paste. */
// FUNCTION: BIONICLE 0x4fc050
static void eduiAddGradPickCFG(EDUIMENU *m, EDUIITEM *i) {
    EDUIITEM *cp;

    // STRING: BIONICLE 0x5dbbc8
    gpcfg = eduiMenuCreate(m->x + 10, m->y + 40, 180, 250, m->fnt, (eduimcb *)eduiMenuDestroy, "GradPick Adjust");
    if (gpcfg) {
        switch (i->type) {
        case EDUI_GREYGRADPICK:
            // STRING: BIONICLE 0x5dbbbc
            cp = eduiItemColourPickCreate((bh_uintptr_t)i, &ed_attr, cbgpcfgCPPress, "Colourpick");
            if (cp) {
                cp->type = EDUI_GREYPICK;
                cp->Process = eduicbProcessGreyPick;
                cp->Render = eduicbRenderGreyPick;
            }
            if (((EDUIITEM_GRADPICK *)i)->pick) {
                eduiItemColourPickSetHSV(cp, ((EDUIITEM_GRADPICK *)i)->pick->h, ((EDUIITEM_GRADPICK *)i)->pick->s,
                                         ((EDUIITEM_GRADPICK *)i)->pick->v);
            }
            break;
        case EDUI_DATAGRADPICK:
            // STRING: BIONICLE 0x5dbbb4
            cp = eduiItemSelCreate((bh_uintptr_t)i, &ed_attr, 0, 0, cbgpcfgCPPress, "Edit");
            break;
        default:
            cp = eduiItemColourPickCreate((bh_uintptr_t)i, &ed_attr, cbgpcfgCPPress, "Colourpick");
            if (((EDUIITEM_GRADPICK *)i)->pick) {
                eduiItemColourPickSetHSV(cp, ((EDUIITEM_GRADPICK *)i)->pick->h, ((EDUIITEM_GRADPICK *)i)->pick->s,
                                         ((EDUIITEM_GRADPICK *)i)->pick->v);
            }
            break;
        }
        eduiMenuAddItem(gpcfg, cp);
        // STRING: BIONICLE 0x5d3694
        eduiMenuAddItem(gpcfg, eduiItemSelCreate((bh_uintptr_t)i, &ed_attr, 0, 0, cbgpcfgAdd, "Add"));
        // STRING: BIONICLE 0x5dbbb0
        eduiMenuAddItem(gpcfg, eduiItemSelCreate((bh_uintptr_t)i, &ed_attr, 0, 0, cbgpcfgDel, "Del"));
        // STRING: BIONICLE 0x5db71c
        eduiMenuAddItem(gpcfg, eduiItemSelCreate((bh_uintptr_t)i, &ed_attr, 0, 0, cbgpcfgCopy, "Copy"));
        edui_last_item->type = i->type;
        // STRING: BIONICLE 0x5dbba8
        eduiMenuAddItem(gpcfg, eduiItemSelWithClipColourCreate((bh_uintptr_t)i, &ed_attr, 0, 0, cbgpcfgPaste, "Paste"));
        edui_last_item->type = i->type;
        eduiMenuAttach(m, gpcfg);
    }
}

/* The gradient picker: the pad's directions step between stages, the triggers slide the
 * picked stage's position between its neighbours, cross opens the adjust menu. */
// FUNCTION: BIONICLE 0x4fc2d0
static unsigned int eduicbProcessGradPick(EDUIMENU *m, EDUIITEM *item, float frametime, NUPAD *pad) {
    EDUIGRADSTAGE *gs;
    float minval;
    float maxval;
    int ladj;
    int radj;

    if (((EDUIITEM_GRADPICK *)item)->cbOnChange) {
        ((EDUIITEM_GRADPICK *)item)->cbOnChange(m, item, pad->paddata);
    }
    if (pad->paddata_db & 0x40) {
        eduiAddGradPickCFG(m, item);
        return 0;
    }
    if (((EDUIITEM_GRADPICK *)item)->pick == NULL) {
        ((EDUIITEM_GRADPICK *)item)->pick = ((EDUIITEM_GRADPICK *)item)->stages;
    }
    gs = ((EDUIITEM_GRADPICK *)item)->pick;
    if (gs != NULL) {
        if (pad->paddata_db & 0x8000) {
            if (gs->prev) {
                ((EDUIITEM_GRADPICK *)item)->pick = gs->prev;
            }
            return 1;
        } else if (pad->paddata_db & 0x2000) {
            if (gs->succ) {
                ((EDUIITEM_GRADPICK *)item)->pick = gs->succ;
            }
            return 1;
        } else {
            {
                if (pad->paddata & 0xa000) {
                    return 1;
                }
                minval = 0.0f;
                maxval = 1.0f;
                if (gs->prev) {
                    minval = gs->prev->pos;
                }
                if (gs->succ) {
                    maxval = gs->succ->pos;
                }
                ladj = pad->l2_alg;
                radj = pad->r2_alg;
                if (pad->l1_alg) {
                    ladj = pad->l1_alg;
                }
                if (pad->r1_alg) {
                    radj = pad->r1_alg;
                }
                if (ladj != 0) {
                    gs->pos = minval > gs->pos - (float)ladj / 15360.0f ? minval : gs->pos - (float)ladj / 15360.0f;
                    ((EDUIITEM_GRADPICK *)item)->timer = 60;
                    return 0;
                } else {
                    if (radj == 0) {
                        return 0;
                    }
                    gs->pos = maxval < (float)radj / 15360.0f + gs->pos ? maxval : (float)radj / 15360.0f + gs->pos;
                    ((EDUIITEM_GRADPICK *)item)->timer = 60;
                }
            }
        }
    }
    return 0;
}

/* A gradient picker item. */
// FUNCTION: BIONICLE 0x4fc450
EDUIITEM *eduiItemGradPickCreate(bh_uintptr_t uval, EDUIATTR *attr, eduicb *cbOnChange, char *txt) {
    EDUIITEM_GRADPICK *i;

    i = (EDUIITEM_GRADPICK *)NuMemAllocAt(sizeof(EDUIITEM_GRADPICK), 2621);
    if (i) {
        memset(i, 0, sizeof(EDUIITEM_GRADPICK));
        i->i.uval = uval;
        i->i.type = EDUI_GRADPICK;
        i->i.attr = *attr;
        i->i.text_alignment = 2;
        i->i.mxgroup = 0;
        i->i.Process = eduicbProcessGradPick;
        i->i.Render = eduicbRenderGradPick;
        i->i.Destroy = eduicbItemGradPickDestroy;
        eduiItemSetText(&i->i, txt);
        i->cbOnChange = cbOnChange;
        i->timer = 0;
        return &i->i;
    }
    return NULL;
}

/* A gradient picker for greyscale values. */
// FUNCTION: BIONICLE 0x4fc4f0
EDUIITEM *eduiItemGreyGradPickCreate(bh_uintptr_t uval, EDUIATTR *attr, eduicb *cbOnChange, char *txt) {
    EDUIITEM *i;

    i = eduiItemGradPickCreate(uval, attr, cbOnChange, txt);
    if (i) {
        i->type = EDUI_GREYGRADPICK;
    }
    return i;
}
