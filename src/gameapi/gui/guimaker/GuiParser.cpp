#include "gui/guimaker/guimaker.h"

#include <new>

extern "C" {
#include "numem.h"
#include "nufpar.h"
#include "nustring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
}

/* gameapi/gui/guimaker/GuiParser.cpp: the menu scripts' parser. Each script command
 * (`name`, `pos`, `icon` ...) has a handler taking the NUFPAR that reads its arguments, and
 * stores into the object being built, pGUI. This part of the object is the argument readers,
 * the font/image/movie/icon/style/window handlers, the file-name localisers and the object
 * factories; the command tables and the rest of the handlers are in the other half
 * (0x4bfc90-0x4c0fb0).
 *
 * The handlers are static in the original and reached only through those tables; they're
 * not static here so they survive without them. */

/* The command tables, in the other half of this object. */
extern NUFPCOMJMP guiWindow_com[51];
extern NUFPCOMJMP guiMaker_com[9];

/* The object being parsed, the script's directory, and the maker it's being added to. */
// GLOBAL: BIONICLE 0x6a82b4
static GUIPTR pGUI;

// GLOBAL: BIONICLE 0x6a82b8
static char scriptpath[64];

// GLOBAL: BIONICLE 0x6a82f8
static GUIMaker *pGUIMaker;

/* The window animation names, in ANIM order. */
// GLOBAL: BIONICLE 0x607da0
static char *anim_text[7] = {
    // STRING: BIONICLE 0x5c8fe8
    "none",
    // STRING: BIONICLE 0x5d94a4
    "children",
    // STRING: BIONICLE 0x5d949c
    "linear",
    // STRING: BIONICLE 0x5d9490
    "accelerate",
    // STRING: BIONICLE 0x5d9484
    "decelerate",
    // STRING: BIONICLE 0x5d947c
    "judder",
};

/* The original inlines a plain string copy here (and calls NuStrCpy elsewhere). */
static __inline void StrCpyInl(char *dst, char *src) {
    char c;

    do {
        c = *src++;
        *dst++ = c;
    } while (c != '\0');
}

static __inline void StrCpyInl2(char *dst, char *src) {
    while ((*dst++ = *src++) != '\0') {
    }
}

/* Packs four script numbers, first to last, into a colour. */
#define GUI_COLOUR(a, b, c, d) (((((((d) << 8) | ((c) & 0xff)) << 8) | ((b) & 0xff)) << 8) | ((a) & 0xff))

// FUNCTION: BIONICLE 0x4bdac0
int GUIGetInt(NUFPAR *fp) {
    float val = 0.0f;

    NuFParGetWord(fp);
    if (*fp->wbuff != '\0') {
        val = pGUIMaker->GetDefine(fp->wbuff);
        if (val == 0.0f) {
            val = (float)NuAToI(fp->wbuff);
        }
    }
    return (int)val;
}

// FUNCTION: BIONICLE 0x4bdb30
float GUIGetFloat(NUFPAR *fp) {
    float val = 0.0f;

    NuFParGetWord(fp);
    if (*fp->wbuff != '\0') {
        val = pGUIMaker->GetDefine(fp->wbuff);
        if (val == 0.0f) {
            val = NuAToF(fp->wbuff);
        }
    }
    return val;
}

// FUNCTION: BIONICLE 0x4bdb90
void GUIGetOptionalFloat(NUFPAR *fp, float *val) {
    float f;

    NuFParGetWord(fp);
    if (*fp->wbuff != '\0') {
        f = pGUIMaker->GetDefine(fp->wbuff);
        *val = f;
        if (f == 0.0f) {
            *val = NuAToF(fp->wbuff);
        }
    }
}

// FUNCTION: BIONICLE 0x4bdbf0
void fnGUIName(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLen(fp->wbuff);
    pGUI.named->SetName(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4bdc20
void fnGUIFontFile(NUFPAR *fp) {
    NuFParGetWord(fp);
    strncpy(pGUI.font->filename, fp->wbuff, 36);
    pGUI.font->filename[35] = '\0';
    NuStrLwr(pGUI.font->filename, pGUI.font->filename);
}

// FUNCTION: BIONICLE 0x4bdc60
void fnGUIFontScale(NUFPAR *fp) {
    pGUI.font->scale_x = NuFParGetFloat(fp);
    pGUI.font->scale_y = NuFParGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4bdc90
void fnGUIImageAlpha(NUFPAR *fp) {
    NuFParGetWord(fp);
    // STRING: BIONICLE 0x5d05a0
    if (NuStrICmp(fp->wbuff, "0") == 0) {
        pGUI.image->alpha = 0;
        // STRING: BIONICLE 0x5d0624
    } else if (NuStrICmp(fp->wbuff, "OFF") == 0) {
        pGUI.image->alpha = 0;
        // STRING: BIONICLE 0x5ccd58
    } else if (NuStrICmp(fp->wbuff, "ADD") == 0) {
        pGUI.image->alpha = 2;
        // STRING: BIONICLE 0x5ccd54
    } else if (NuStrICmp(fp->wbuff, "SUB") == 0) {
        pGUI.image->alpha = 3;
        // STRING: BIONICLE 0x5c8e58
    } else if (NuStrICmp(fp->wbuff, "SCALE") == 0) {
        pGUI.image->alpha = 6;
        // STRING: BIONICLE 0x5ccd4c
    } else if (NuStrICmp(fp->wbuff, "LIGHTEN") == 0) {
        pGUI.image->alpha = 4;
        // STRING: BIONICLE 0x5ccd44
    } else if (NuStrICmp(fp->wbuff, "DARKEN") == 0) {
        pGUI.image->alpha = 5;
    } else {
        pGUI.image->alpha = 1;
    }
}

// FUNCTION: BIONICLE 0x4bdda0
void fnGUIImageClamped(NUFPAR *fp) {
    pGUI.image->clamped = 1;
}

// FUNCTION: BIONICLE 0x4bddb0
void fnGUIImageUnfiltered(NUFPAR *fp) {
    pGUI.image->unfiltered = 1;
}

// FUNCTION: BIONICLE 0x4bddc0
void fnGUIMovieFile(NUFPAR *fp) {
    NuFParGetWord(fp);
    // STRING: BIONICLE 0x5d9578
    sprintf(pGUI.movie->filename, "%s.m2v", fp->wbuff);
    pGUI.movie->filename[35] = '\0';
    NuStrLwr(pGUI.movie->filename, pGUI.movie->filename);
}

// FUNCTION: BIONICLE 0x4bde00
void fnGUIIconImage(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    pGUI.icon->image = pGUIMaker->FindImage(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4bde40
void fnGUIIconMovie(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    pGUI.icon->movie = pGUIMaker->FindMovie(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4bde80
void fnGUIIconCoords(NUFPAR *fp) {
    pGUI.icon->u = GUIGetFloat(fp);
    pGUI.icon->v = GUIGetFloat(fp);
    pGUI.icon->w = GUIGetFloat(fp);
    pGUI.icon->h = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4bded0
void fnGUIIconNCoords(NUFPAR *fp) {
    pGUI.icon->u = GUIGetFloat(fp);
    pGUI.icon->v = GUIGetFloat(fp);
    pGUI.icon->w = GUIGetFloat(fp);
    pGUI.icon->h = GUIGetFloat(fp);
    pGUI.icon->ncoords = 1;
}

// FUNCTION: BIONICLE 0x4bdf20
void fnGUIIconColour(NUFPAR *fp) {
    int a = GUIGetInt(fp);
    int b = GUIGetInt(fp);
    int c = GUIGetInt(fp);
    int d = GUIGetInt(fp);

    pGUI.icon->col = GUI_COLOUR(a, b, c, d);
}

// FUNCTION: BIONICLE 0x4bdf80
void fnGUIIconUVScroll(NUFPAR *fp) {
    pGUI.icon->du = GUIGetFloat(fp);
    pGUI.icon->dv = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4bdfb0
void fnGUIIconSolid(NUFPAR *fp) {
    pGUI.icon->solid = 1;
}

// FUNCTION: BIONICLE 0x4bdfc0
void fnGUIStyleFont(NUFPAR *fp) {
    float val;

    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    pGUI.style->font = NULL;
    pGUI.style->font = pGUIMaker->FindFont(fp->wbuff);
    {
        int a = GUIGetInt(fp);
        int b = GUIGetInt(fp);
        int c = GUIGetInt(fp);
        int d = GUIGetInt(fp);

        pGUI.style->fontColour = GUI_COLOUR(a, b, c, d);
    }
    val = (float)GUIGetInt(fp);
    pGUI.style->fontScale[0] = (float)(int)(val * pGUI.style->font->scale_x);
    val = (float)GUIGetInt(fp);
    pGUI.style->fontScale[1] = (float)(int)(val * pGUI.style->font->scale_y);
}

// FUNCTION: BIONICLE 0x4be0c0
void fnGUIStyleBackgroundIcon(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    pGUI.style->bkgIcon = pGUIMaker->FindIcon(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4be100
void fnGUIStyleBackgroundColour(NUFPAR *fp) {
    int a = GUIGetInt(fp);
    int b = GUIGetInt(fp);
    int c = GUIGetInt(fp);
    int d = GUIGetInt(fp);

    pGUI.style->bkgColour = GUI_COLOUR(a, b, c, d);
}

// FUNCTION: BIONICLE 0x4be160
void fnGUIStyleBorderIcon(NUFPAR *fp) {
    int i;

    for (i = 0; i < 8; i++) {
        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        pGUI.style->brdrIcon[i] = pGUIMaker->FindIcon(fp->wbuff);
    }
}

// FUNCTION: BIONICLE 0x4be1b0
void fnGUIStyleBorderColour(NUFPAR *fp) {
    int a = GUIGetInt(fp);
    int b = GUIGetInt(fp);
    int c = GUIGetInt(fp);
    int d = GUIGetInt(fp);

    pGUI.style->brdrColour = GUI_COLOUR(a, b, c, d);
}

// FUNCTION: BIONICLE 0x4be210
void fnGUIStyleBorderThickness(NUFPAR *fp) {
    pGUI.style->brdrThickness = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4be230
void fnGUIStyleOutline(NUFPAR *fp) {
    pGUI.style->outline = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4be250
void fnGUIStyleOutlineColour(NUFPAR *fp) {
    int a = GUIGetInt(fp);
    int b = GUIGetInt(fp);
    int c = GUIGetInt(fp);
    int d = GUIGetInt(fp);

    pGUI.style->outlineColour = GUI_COLOUR(a, b, c, d);
}

// FUNCTION: BIONICLE 0x4be2b0
void fnGUIWindowPosition(NUFPAR *fp) {
    pGUI.window->ax[0] = GUIGetFloat(fp);
    if (*fp->wbuff == '?') {
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_POSX, 0);
    }
    pGUI.window->ay[0] = GUIGetFloat(fp);
    if (*fp->wbuff == '?') {
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_POSY, 0);
    }
    pGUI.window->ax[1] = pGUI.window->ax[0];
    pGUI.window->ay[1] = pGUI.window->ay[0];
    GUIGetOptionalFloat(fp, &pGUI.window->ax[1]);
    GUIGetOptionalFloat(fp, &pGUI.window->ay[1]);
    pGUI.window->ax[2] = pGUI.window->ax[1];
    pGUI.window->ay[2] = pGUI.window->ay[1];
    GUIGetOptionalFloat(fp, &pGUI.window->ax[2]);
    GUIGetOptionalFloat(fp, &pGUI.window->ay[2]);
    pGUI.window->x = pGUI.window->ax[0];
    pGUI.window->y = pGUI.window->ay[0];
}

// FUNCTION: BIONICLE 0x4be3c0
void fnGUIWindowSize(NUFPAR *fp) {
    pGUI.window->aw[0] = GUIGetFloat(fp);
    if (*fp->wbuff == '?') {
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_WIDTH, 0);
    }
    pGUI.window->ah[0] = GUIGetFloat(fp);
    if (*fp->wbuff == '?') {
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_HEIGHT, 0);
    }
    pGUI.window->aw[1] = pGUI.window->aw[0];
    pGUI.window->ah[1] = pGUI.window->ah[0];
    GUIGetOptionalFloat(fp, &pGUI.window->aw[1]);
    GUIGetOptionalFloat(fp, &pGUI.window->ah[1]);
    pGUI.window->aw[2] = pGUI.window->aw[1];
    pGUI.window->ah[2] = pGUI.window->ah[1];
    GUIGetOptionalFloat(fp, &pGUI.window->aw[2]);
    GUIGetOptionalFloat(fp, &pGUI.window->ah[2]);
    pGUI.window->w = pGUI.window->aw[0];
    pGUI.window->h = pGUI.window->ah[0];
}

// FUNCTION: BIONICLE 0x4be4d0
void fnGUIWindowPivot(NUFPAR *fp) {
    pGUI.window->pivx = GUIGetFloat(fp);
    pGUI.window->pivy = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4be500
void fnGUIWindowAnimPivot(NUFPAR *fp) {
    pGUI.window->flags |= FLAG_ANIMPIV;
}

// FUNCTION: BIONICLE 0x4be510
void fnGUIWindowAngle(NUFPAR *fp) {
    float val = GUIGetFloat(fp);

    pGUI.window->aangle[0] = val;
    if (*fp->wbuff == '?') {
        pGUI.window->aangle[0] = 0.0f;
        pGUI.window->aangle[1] = 0.0f;
        pGUI.window->aangle[2] = 0.0f;
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_ANGLE, 0);
        return;
    }
    pGUI.window->aangle[1] = val;
    GUIGetOptionalFloat(fp, &pGUI.window->aangle[1]);
    pGUI.window->aangle[2] = pGUI.window->aangle[1];
    GUIGetOptionalFloat(fp, &pGUI.window->aangle[2]);
}

// FUNCTION: BIONICLE 0x4be5b0
void fnGUIWindowZOrder(NUFPAR *fp) {
    pGUI.window->z = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4be5d0
void fnGUIWindowAlpha(NUFPAR *fp) {
    float val = GUIGetFloat(fp);

    pGUI.window->aalpha[0] = val;
    if (*fp->wbuff == '?') {
        pGUI.window->aalpha[0] = 0.0f;
        pGUI.window->aalpha[1] = 0.0f;
        pGUI.window->aalpha[2] = 0.0f;
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_ALPHA, 0);
        return;
    }
    pGUI.window->aalpha[1] = val;
    GUIGetOptionalFloat(fp, &pGUI.window->aalpha[1]);
    pGUI.window->aalpha[2] = pGUI.window->aalpha[1];
    GUIGetOptionalFloat(fp, &pGUI.window->aalpha[2]);
}

// FUNCTION: BIONICLE 0x4be670
void fnGUIWindowStyle(NUFPAR *fp) {
    int i;

    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    if (*fp->wbuff == '?') {
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_STYLE, 0);
        return;
    }
    for (i = 0; i < 6; i++) {
        if (strlen(fp->wbuff) != 0) {
            pGUI.window->style[i] = pGUIMaker->FindStyle(fp->wbuff);
            if (pGUI.window->style[i] != NULL && i == 1) {
                pGUI.window->style[3] = pGUI.window->style[i];
            }
        } else if (i > 0) {
            pGUI.window->style[i] = pGUI.window->style[i - 1];
        }
        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
    }
}

// FUNCTION: BIONICLE 0x4be740
void fnGUIWindowState(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    if (*fp->wbuff == '?') {
        pGUI.window->SetState(ENABLED);
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_STATE, 0);
        // STRING: BIONICLE 0x5d958c
    } else if (NuStrICmp(fp->wbuff, "ENABLED") == 0) {
        pGUI.window->SetState(ENABLED);
        // STRING: BIONICLE 0x5d0644
    } else if (NuStrICmp(fp->wbuff, "DISABLED") == 0) {
        pGUI.window->SetState(DISABLED);
        // STRING: BIONICLE 0x5d9580
    } else if (NuStrICmp(fp->wbuff, "SELECTED") == 0) {
        pGUI.window->SetState(SELECTED);
    }
}

// FUNCTION: BIONICLE 0x4be810
void fnGUIWindowHold(NUFPAR *fp) {
    pGUI.window->flags |= FLAG_HOLD;
}

// FUNCTION: BIONICLE 0x4be820
void fnGUIWindowWidescreen(NUFPAR *fp) {
    pGUI.window->flags &= ~(FLAG_WIDESCREEN_LEFT | FLAG_WIDESCREEN_RIGHT | FLAG_WIDESCREEN_CENTRE);
    while (NuFParGetWord(fp)) {
        // STRING: BIONICLE 0x5d95ac
        if (NuStrICmp(fp->wbuff, "LEFT") == 0) {
            pGUI.window->flags |= FLAG_WIDESCREEN_LEFT;
            // STRING: BIONICLE 0x5d95a4
        } else if (NuStrICmp(fp->wbuff, "RIGHT") == 0) {
            pGUI.window->flags |= FLAG_WIDESCREEN_RIGHT;
            // STRING: BIONICLE 0x5d959c
        } else if (NuStrICmp(fp->wbuff, "CENTRE") == 0 ||
                   // STRING: BIONICLE 0x5d9594
                   NuStrICmp(fp->wbuff, "CENTER") == 0) {
            pGUI.window->flags |= FLAG_WIDESCREEN_CENTRE;
        }
    }
}

// FUNCTION: BIONICLE 0x4be8e0
void fnGUIWindowIcon(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    if (*fp->wbuff == '?') {
        pGUI.window->icon = NULL;
        NuFParGetWord(fp);
        pGUI.window->SetQuery(fp->wbuff, Q_ICON, 0);
    } else {
        pGUI.window->icon = pGUIMaker->FindIcon(fp->wbuff);
    }
}

// FUNCTION: BIONICLE 0x4be960
void fnGUIWindowAlign(NUFPAR *fp) {
    GUIText *text = pGUI.window->bolt_on_text;
    GUIWindow *parent = pGUI.window->parent;

    if (text != NULL) {
        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        // STRING: BIONICLE 0x5d95cc
        if (strcmp(fp->wbuff, "left") == 0) {
            pGUI.window->bolt_on_text->alignment = 3;
            // STRING: BIONICLE 0x5d95c4
        } else if (strcmp(fp->wbuff, "right") == 0) {
            pGUI.window->bolt_on_text->alignment = 4;
            // STRING: BIONICLE 0x5d95bc
        } else if (strcmp(fp->wbuff, "center") == 0) {
            pGUI.window->bolt_on_text->alignment = 1;
            // STRING: BIONICLE 0x5c8730
        } else if (strcmp(fp->wbuff, "centre") == 0) {
            pGUI.window->bolt_on_text->alignment = 1;
            // STRING: BIONICLE 0x5d95b4
        } else if (strcmp(fp->wbuff, "scroll") == 0) {
            pGUI.window->bolt_on_text->alignment = 5;
            pGUI.window->bolt_on_text->margin_x = NuFParGetFloat(fp);
        }
    } else if (parent != NULL) {
        GUIWindow *win;

        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        win = pGUI.window;
        if (strcmp(fp->wbuff, "left") == 0) {
            win->ax[0] = 0.0f;
        } else if (strcmp(fp->wbuff, "right") == 0) {
            win->ax[0] = parent->aw[0] - win->aw[0];
        } else if (strcmp(fp->wbuff, "center") == 0 || strcmp(fp->wbuff, "centre") == 0) {
            win->ax[0] = (parent->aw[0] - win->aw[0]) * 0.5f;
        }
        win->ax[1] = win->ax[0];
        win->ax[2] = win->ax[0];
    }
}

// FUNCTION: BIONICLE 0x4beb20
void fnGUIWindowVAlign(NUFPAR *fp) {
    GUIText *text = pGUI.window->bolt_on_text;
    GUIWindow *parent = pGUI.window->parent;

    if (text != NULL) {
        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        // STRING: BIONICLE 0x5d95dc
        if (strcmp(fp->wbuff, "top") == 0) {
            pGUI.window->bolt_on_text->valignment = 0;
            // STRING: BIONICLE 0x5d95d4
        } else if (strcmp(fp->wbuff, "bottom") == 0) {
            pGUI.window->bolt_on_text->valignment = 2;
        } else if (strcmp(fp->wbuff, "center") == 0) {
            pGUI.window->bolt_on_text->valignment = 1;
        } else if (strcmp(fp->wbuff, "centre") == 0) {
            pGUI.window->bolt_on_text->valignment = 1;
        } else if (strcmp(fp->wbuff, "scroll") == 0) {
            pGUI.window->bolt_on_text->valignment = 5;
            pGUI.window->bolt_on_text->margin_y = NuFParGetFloat(fp);
        }
    } else if (parent != NULL) {
        GUIWindow *win;

        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        win = pGUI.window;
        if (strcmp(fp->wbuff, "top") == 0) {
            win->ay[0] = 0.0f;
        } else if (strcmp(fp->wbuff, "bottom") == 0) {
            win->ay[0] = parent->ah[0] - win->ah[0];
        } else if (strcmp(fp->wbuff, "center") == 0 || strcmp(fp->wbuff, "centre") == 0) {
            win->ay[0] = (parent->ah[0] - win->ah[0]) * 0.5f;
        }
        win->ay[1] = win->ay[0];
        win->ay[2] = win->ay[0];
    }
}

// FUNCTION: BIONICLE 0x4becf0
void fnGUIWindowNoBlockInput(NUFPAR *fp) {
    pGUI.window->flags |= FLAG_NOBLOCKINPUT;
}

// FUNCTION: BIONICLE 0x4bed00
void fnGUIWindowBlockInput(NUFPAR *fp) {
    pGUI.window->flags &= ~FLAG_NOBLOCKINPUT;
}

// FUNCTION: BIONICLE 0x4bed10
void fnGUIWindowAnimation(NUFPAR *fp) {
    int i;
    float len;

    NuFParGetWord(fp);
    NuStrToLower(fp->wbuff);
    for (i = 0; i < 6; i++) {
        if (NuStrICmp(fp->wbuff, anim_text[i]) == 0) {
            break;
        }
    }
    if (i > 0 && i < 6) {
        pGUI.window->animtype = (ANIM)i;
        len = GUIGetFloat(fp);
        pGUI.window->alen = len;
        if (len == 0.0f) {
            pGUI.window->alen = 0.1f;
        }
        pGUI.window->SetParentAnimated();
    }
}

// FUNCTION: BIONICLE 0x4bedb0
void fnGUIWindowTimeout(NUFPAR *fp) {
    pGUI.window->timeout = GUIGetFloat(fp);
}

/* Adds an event handler to the window: the action, then its parameter (a number after
 * "int", else a window, icon or string-table entry by name). */
// FUNCTION: BIONICLE 0x4bedd0
static void GUIWindowOnEvent(NUFPAR *fp, EVENTTYPE type) {
    int i;

    if (pGUI.window->bolt_on_interaction == NULL) {
        pGUI.window->CreateBoltOnInteraction();
    }
    for (i = 0; i < 3; i++) {
        if (pGUI.window->bolt_on_interaction->onEvent[i] == NULL) {
            break;
        }
    }
    if (i == 3) {
        return;
    }
    if (i >= 0) {
        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        pGUI.window->bolt_on_interaction->onEvent[i] = pGUIMaker->FindAction(fp->wbuff);
        if (pGUI.window->bolt_on_interaction->onEvent[i] != NULL) {
            pGUI.window->bolt_on_interaction->onEventType[i] = type;
            NuFParGetWord(fp);
            NuStrLwr(fp->wbuff, fp->wbuff);
            if (*fp->wbuff != '\0') {
                // STRING: BIONICLE 0x5d95e0
                if (NuStrICmp("int", fp->wbuff) == 0) {
                    NuFParGetInt(fp);
                    pGUI.window->bolt_on_interaction->onEventParam[i] = (GUINamed *)NuAToI(fp->wbuff);
                } else {
                    pGUI.window->bolt_on_interaction->onEventParam[i] = pGUIMaker->FindWindow(fp->wbuff);
                    if (pGUI.window->bolt_on_interaction->onEventParam[i] == NULL) {
                        pGUI.window->bolt_on_interaction->onEventParam[i] = pGUIMaker->FindIcon(fp->wbuff);
                    }
                    if (pGUI.window->bolt_on_interaction->onEventParam[i] == NULL) {
                        pGUI.window->bolt_on_interaction->onEventParam[i] =
                            (GUINamed *)NuStringTableGetByName(fp->wbuff);
                    }
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4bef40
void fnGUIWindowOnSelected(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_SELECTED);
}

// FUNCTION: BIONICLE 0x4bef60
void fnGUIWindowOnUnselected(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_UNSELECTED);
}

// FUNCTION: BIONICLE 0x4bef80
void fnGUIWindowOnInfo(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_INFO);
}

// FUNCTION: BIONICLE 0x4befa0
void fnGUIWindowOnCreate(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_CREATE);
}

// FUNCTION: BIONICLE 0x4befc0
void fnGUIWindowOnActivate(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_ACTIVATE);
}

// FUNCTION: BIONICLE 0x4befe0
void fnGUIWindowOnDeActivate(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_DEACTIVATE);
}

// FUNCTION: BIONICLE 0x4bf000
void fnGUIWindowOnOpened(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_OPENED);
}

// FUNCTION: BIONICLE 0x4bf020
void fnGUIWindowOnClosing(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_CLOSING);
}

// FUNCTION: BIONICLE 0x4bf040
void fnGUIWindowOnDraw(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_DRAW);
}

// FUNCTION: BIONICLE 0x4bf060
void fnGUIWindowOnDrawOverride(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_DRAW_OVERRIDE);
}

// FUNCTION: BIONICLE 0x4bf080
void fnGUIWindowOnProcess(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_PROCESS);
}

// FUNCTION: BIONICLE 0x4bf0a0
void fnGUIWindowOnBackout(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_BACKOUT);
}

/* Which platform's name a script's file name mentions: 1 for this one (WIN_PC), -1 for
 * another, else 0. Called from the other half; the wrapper after it keeps it alive here. */
// FUNCTION: BIONICLE 0x4bf0c0
static int GUIPlatformTag(char *name) {
    int other = 0;
    int mine = 0;

    // STRING: BIONICLE 0x5d9600
    if (NuStrIStr(name, "WIN_PC") != NULL) {
        mine = 1;
    }
    // STRING: BIONICLE 0x5d95fc
    if (NuStrIStr(name, "NGC") != NULL) {
        other = -1;
    }
    // STRING: BIONICLE 0x5d95f8
    if (NuStrIStr(name, "PSP") != NULL) {
        other = -1;
    }
    // STRING: BIONICLE 0x5d95f4
    if (NuStrIStr(name, "PS2") != NULL) {
        other = -1;
    }
    // STRING: BIONICLE 0x5d95f0
    if (NuStrIStr(name, "PS3") != NULL) {
        other = -1;
    }
    // STRING: BIONICLE 0x5d95e8
    if (NuStrIStr(name, "XBOX") != NULL) {
        other = -1;
    }
    // STRING: BIONICLE 0x5d95e4
    if (NuStrIStr(name, "360") != NULL) {
        other = -1;
    }
    if (mine) {
        return 1;
    }
    return other;
}

/* Not in the original: stands in for the other half's caller. */
int GuiParserKeepPlatformTag(char *name) {
    return GUIPlatformTag(name);
}

// FUNCTION: BIONICLE 0x4bf170
void fnGUIPath(NUFPAR *fp) {
    NuFParGetWord(fp);
    StrCpyInl(scriptpath, fp->wbuff);
}

// FUNCTION: BIONICLE 0x4bf1a0
void fnGUIDefine(NUFPAR *fp) {
    char name[64];
    float val;

    NuFParGetWord(fp);
    StrCpyInl2(name, fp->wbuff);
    val = GUIGetFloat(fp);
    pGUIMaker->AddDefine(name, val);
}

/* Both take a file name containing a placeholder (`mask`, "#SKU" or "#LAN") and swap it for
 * the platform's or the current language's tag: "file#LAN.txt" becomes "fileENG.txt". */
// FUNCTION: BIONICLE 0x4bf210
void GUIMaker::LocaliseFileName(char *input, char *mask) {
    char l_input[256];
    char *lang;
    char firstPart[256];
    char secondPart[256];
    int MaskLen;

    NuStrCpy(l_input, input);
    lang = NuStrIStr(l_input, mask);
    if (lang != NULL) {
        MaskLen = NuStrLen(mask);
        int language = theGuiMaker->current_language;

        *lang = '\0';
        NuStrCpy(firstPart, l_input);
        NuStrCpy(secondPart, lang + MaskLen);
        switch (language) {
        case 0:
            // STRING: BIONICLE 0x5d969c
            sprintf(l_input, "%sJPN%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 1:
        case 18:
            // STRING: BIONICLE 0x5d9694
            sprintf(l_input, "%sENG%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 2:
            // STRING: BIONICLE 0x5d968c
            sprintf(l_input, "%sFRE%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 3:
            // STRING: BIONICLE 0x5d9684
            sprintf(l_input, "%sSPA%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 4:
            // STRING: BIONICLE 0x5d967c
            sprintf(l_input, "%sGER%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 5:
            // STRING: BIONICLE 0x5d9674
            sprintf(l_input, "%sITA%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 6:
            // STRING: BIONICLE 0x5d966c
            sprintf(l_input, "%sDUT%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 7:
            // STRING: BIONICLE 0x5d9664
            sprintf(l_input, "%sPOR%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 8:
            // STRING: BIONICLE 0x5d965c
            sprintf(l_input, "%sDAN%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 9:
            // STRING: BIONICLE 0x5d9654
            sprintf(l_input, "%sGRE%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 10:
            // STRING: BIONICLE 0x5d964c
            sprintf(l_input, "%sCZE%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 11:
            // STRING: BIONICLE 0x5d9644
            sprintf(l_input, "%sPOL%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 12:
            // STRING: BIONICLE 0x5d963c
            sprintf(l_input, "%sRUS%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 13:
            // STRING: BIONICLE 0x5d9634
            sprintf(l_input, "%sKOR%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 14:
            // STRING: BIONICLE 0x5d962c
            sprintf(l_input, "%sSWE%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 15:
            // STRING: BIONICLE 0x5d9624
            sprintf(l_input, "%sNOR%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 16:
            // STRING: BIONICLE 0x5d961c
            sprintf(l_input, "%sBRA%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        case 17:
            // STRING: BIONICLE 0x5d9614
            sprintf(l_input, "%sFIN%s", firstPart, secondPart);
            NuStrCpy(input, l_input);
            break;
        }
    }
}

// FUNCTION: BIONICLE 0x4bf5a0
void GUIMaker::PlatformCheckFileName(char *input, char *mask) {
    char l_input[256];
    char *tag;
    char firstPart[256];
    char secondPart[256];
    int MaskLen;

    NuStrCpy(l_input, input);
    tag = NuStrIStr(l_input, mask);
    if (tag != NULL) {
        MaskLen = NuStrLen(mask);
        *tag = '\0';
        NuStrCpy(firstPart, l_input);
        NuStrCpy(secondPart, tag + MaskLen);
        // STRING: BIONICLE 0x5d96a4
        sprintf(l_input, "%sPC%s", firstPart, secondPart);
        NuStrCpy(input, l_input);
    }
}

// FUNCTION: BIONICLE 0x4bf660
void GUIMaker::ParseFileWithinCommand(char *filename) {
    NUFPAR *fp = NuFParCreate(filename);

    if (fp != NULL) {
        NuFParPushCom(fp, guiWindow_com);
        while (NuFParGetLine(fp)) {
            NuFParGetWord(fp);
            if (*fp->wbuff != '\0') {
                NuFParInterpretWord(fp);
            }
        }
        NuFParDestroy(fp);
    }
}

// FUNCTION: BIONICLE 0x4bf6d0
int GUIMaker::ParseFile(char *filename) {
    NUFPAR *fp = NuFParCreate(filename);

    if (fp != NULL) {
        NuFParPushCom(fp, guiMaker_com);
        while (NuFParGetLine(fp)) {
            NuFParGetWord(fp);
            if (*fp->wbuff != '\0') {
                NuFParInterpretWord(fp);
            }
        }
        NuFParDestroy(fp);
        return 1;
    }
    return 0;
}

/* Records a command in the token buffer when a script is being saved. */
// FUNCTION: BIONICLE 0x4bf750
void GUIMaker::Tokenize(TOKEN token, unsigned char datasize, void *data) {
    if (m_Decrypting == 0 && m_TokenData != NULL) {
        if (m_TokenPtr + datasize + 2 <= m_TokenData + 0x19000) {
            *m_TokenPtr = (char)token;
            m_TokenPtr++;
            *m_TokenPtr = datasize;
            m_TokenPtr++;
            if (datasize > 0) {
                NuMemMove(m_TokenPtr, data, datasize);
                m_TokenPtr += datasize;
            }
        }
    }
}

template <class T> T *MemoryPoolAllocator::CreateObject(MemoryPool<T> &Pool) {
    T *obj = NULL;
    void *mem = Pool.Alloc();

    if (mem != NULL) {
        obj = new (mem) T;
        obj->MemPool = &Pool;
    }
    return obj;
}

// TEMPLATE: BIONICLE 0x4bf7d0
// MemoryPoolAllocator::CreateObject<GUIText>
template GUIText *MemoryPoolAllocator::CreateObject<GUIText>(MemoryPool<GUIText> &Pool);

// TEMPLATE: BIONICLE 0x4bf840
// MemoryPoolAllocator::CreateObject<GUIButton>
template GUIButton *MemoryPoolAllocator::CreateObject<GUIButton>(MemoryPool<GUIButton> &Pool);

// TEMPLATE: BIONICLE 0x4bf8b0
// MemoryPoolAllocator::CreateObject<GUIList>
template GUIList *MemoryPoolAllocator::CreateObject<GUIList>(MemoryPool<GUIList> &Pool);

// TEMPLATE: BIONICLE 0x4bf920
// MemoryPoolAllocator::CreateObject<GUIFont>
template GUIFont *MemoryPoolAllocator::CreateObject<GUIFont>(MemoryPool<GUIFont> &Pool);

// TEMPLATE: BIONICLE 0x4bf990
// MemoryPoolAllocator::CreateObject<GUIImage>
template GUIImage *MemoryPoolAllocator::CreateObject<GUIImage>(MemoryPool<GUIImage> &Pool);

// TEMPLATE: BIONICLE 0x4bfa00
// MemoryPoolAllocator::CreateObject<GUIMovie>
template GUIMovie *MemoryPoolAllocator::CreateObject<GUIMovie>(MemoryPool<GUIMovie> &Pool);

// TEMPLATE: BIONICLE 0x4bfa70
// MemoryPoolAllocator::CreateObject<GUIIcon>
template GUIIcon *MemoryPoolAllocator::CreateObject<GUIIcon>(MemoryPool<GUIIcon> &Pool);

// TEMPLATE: BIONICLE 0x4bfae0
// MemoryPoolAllocator::CreateObject<GUIStyle>
template GUIStyle *MemoryPoolAllocator::CreateObject<GUIStyle>(MemoryPool<GUIStyle> &Pool);

// TEMPLATE: BIONICLE 0x4bfb50
// MemoryPoolAllocator::CreateObject<GUIWindow>
template GUIWindow *MemoryPoolAllocator::CreateObject<GUIWindow>(MemoryPool<GUIWindow> &Pool);

// FUNCTION: BIONICLE 0x4bfbc0
void fnGUIImageFile(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrCpy(pGUI.image->filename, fp->wbuff);
    // STRING: BIONICLE 0x5d96ac
    theGuiMaker->PlatformCheckFileName(pGUI.image->filename, "#SKU");
    // STRING: BIONICLE 0x5cc900
    theGuiMaker->LocaliseFileName(pGUI.image->filename, "#LAN");
    pGUI.image->filename[35] = '\0';
    NuStrLwr(pGUI.image->filename, pGUI.image->filename);
}

// FUNCTION: BIONICLE 0x4bfc30
void fnGUIWindowDependency(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrToLower(fp->wbuff);
    // STRING: BIONICLE 0x5d96b4
    if (NuStrICmp(fp->wbuff, "previous") == 0) {
        pGUI.window->dependency = (GUIWindow *)pGUI.window->prev;
    } else {
        pGUI.window->dependency = pGUIMaker->FindWindow(fp->wbuff);
    }
}
