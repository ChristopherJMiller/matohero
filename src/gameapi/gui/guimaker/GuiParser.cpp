#include "gui/guimaker/guimaker.h"

#include <new>

extern "C" {
#include "numem.h"
#include "nulang.h"
#include "folded.h"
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



/* The object being parsed, the script's directory, and the maker it's being added to. */
// GLOBAL: BIONICLE 0x6a82b4
static GUIPTR pGUI;

// GLOBAL: BIONICLE 0x6a82b8
static char scriptpath[64];

// GLOBAL: BIONICLE 0x6a82f8
static GUIMaker *pGUIMaker;

/* The original has three unused VARIPTRs (confile_end, confile_start, confile_curr, at
 * 0x6a82fc-0x6a8307) here; MSVC lays out the BSS in its own order, so they can't be
 * reproduced and the stack's address comparisons in fnParseBegin and fnGUIEnd differ. */
// GLOBAL: BIONICLE 0x6a8308
static CStack<GUIPTR, 16> pGUIStack;

/* The command tables, after the handlers. */
extern NUFPCOMJMP guiFont_com[];
extern NUFPCOMJMP guiImage_com[];
extern NUFPCOMJMP guiMovie_com[];
extern NUFPCOMJMP guiIcon_com[];
extern NUFPCOMJMP guiStyle_com[];
extern NUFPCOMJMP guiWindow_com[];
extern NUFPCOMJMP guiMaker_com[];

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
static void fnGUIName(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLen(fp->wbuff);
    pGUI.named->SetName(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4bdc20
static void fnGUIFontFile(NUFPAR *fp) {
    NuFParGetWord(fp);
    strncpy(pGUI.font->filename, fp->wbuff, 36);
    pGUI.font->filename[35] = '\0';
    NuStrLwr(pGUI.font->filename, pGUI.font->filename);
}

// FUNCTION: BIONICLE 0x4bdc60
static void fnGUIFontScale(NUFPAR *fp) {
    pGUI.font->scale_x = NuFParGetFloat(fp);
    pGUI.font->scale_y = NuFParGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4bdc90
static void fnGUIImageAlpha(NUFPAR *fp) {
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
static void fnGUIImageClamped(NUFPAR *fp) {
    pGUI.image->clamped = 1;
}

// FUNCTION: BIONICLE 0x4bddb0
static void fnGUIImageUnfiltered(NUFPAR *fp) {
    pGUI.image->unfiltered = 1;
}

// FUNCTION: BIONICLE 0x4bddc0
static void fnGUIMovieFile(NUFPAR *fp) {
    NuFParGetWord(fp);
    // STRING: BIONICLE 0x5d9578
    sprintf(pGUI.movie->filename, "%s.m2v", fp->wbuff);
    pGUI.movie->filename[35] = '\0';
    NuStrLwr(pGUI.movie->filename, pGUI.movie->filename);
}

// FUNCTION: BIONICLE 0x4bde00
static void fnGUIIconImage(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    pGUI.icon->image = pGUIMaker->FindImage(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4bde40
static void fnGUIIconMovie(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    pGUI.icon->movie = pGUIMaker->FindMovie(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4bde80
static void fnGUIIconCoords(NUFPAR *fp) {
    pGUI.icon->u = GUIGetFloat(fp);
    pGUI.icon->v = GUIGetFloat(fp);
    pGUI.icon->w = GUIGetFloat(fp);
    pGUI.icon->h = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4bded0
static void fnGUIIconNCoords(NUFPAR *fp) {
    pGUI.icon->u = GUIGetFloat(fp);
    pGUI.icon->v = GUIGetFloat(fp);
    pGUI.icon->w = GUIGetFloat(fp);
    pGUI.icon->h = GUIGetFloat(fp);
    pGUI.icon->ncoords = 1;
}

// FUNCTION: BIONICLE 0x4bdf20
static void fnGUIIconColour(NUFPAR *fp) {
    int a = GUIGetInt(fp);
    int b = GUIGetInt(fp);
    int c = GUIGetInt(fp);
    int d = GUIGetInt(fp);

    pGUI.icon->col = GUI_COLOUR(a, b, c, d);
}

// FUNCTION: BIONICLE 0x4bdf80
static void fnGUIIconUVScroll(NUFPAR *fp) {
    pGUI.icon->du = GUIGetFloat(fp);
    pGUI.icon->dv = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4bdfb0
static void fnGUIIconSolid(NUFPAR *fp) {
    pGUI.icon->solid = 1;
}

// FUNCTION: BIONICLE 0x4bdfc0
static void fnGUIStyleFont(NUFPAR *fp) {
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
static void fnGUIStyleBackgroundIcon(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrLwr(fp->wbuff, fp->wbuff);
    pGUI.style->bkgIcon = pGUIMaker->FindIcon(fp->wbuff);
}

// FUNCTION: BIONICLE 0x4be100
static void fnGUIStyleBackgroundColour(NUFPAR *fp) {
    int a = GUIGetInt(fp);
    int b = GUIGetInt(fp);
    int c = GUIGetInt(fp);
    int d = GUIGetInt(fp);

    pGUI.style->bkgColour = GUI_COLOUR(a, b, c, d);
}

// FUNCTION: BIONICLE 0x4be160
static void fnGUIStyleBorderIcon(NUFPAR *fp) {
    int i;

    for (i = 0; i < 8; i++) {
        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        pGUI.style->brdrIcon[i] = pGUIMaker->FindIcon(fp->wbuff);
    }
}

// FUNCTION: BIONICLE 0x4be1b0
static void fnGUIStyleBorderColour(NUFPAR *fp) {
    int a = GUIGetInt(fp);
    int b = GUIGetInt(fp);
    int c = GUIGetInt(fp);
    int d = GUIGetInt(fp);

    pGUI.style->brdrColour = GUI_COLOUR(a, b, c, d);
}

// FUNCTION: BIONICLE 0x4be210
static void fnGUIStyleBorderThickness(NUFPAR *fp) {
    pGUI.style->brdrThickness = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4be230
static void fnGUIStyleOutline(NUFPAR *fp) {
    pGUI.style->outline = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4be250
static void fnGUIStyleOutlineColour(NUFPAR *fp) {
    int a = GUIGetInt(fp);
    int b = GUIGetInt(fp);
    int c = GUIGetInt(fp);
    int d = GUIGetInt(fp);

    pGUI.style->outlineColour = GUI_COLOUR(a, b, c, d);
}

// FUNCTION: BIONICLE 0x4be2b0
static void fnGUIWindowPosition(NUFPAR *fp) {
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
static void fnGUIWindowSize(NUFPAR *fp) {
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
static void fnGUIWindowPivot(NUFPAR *fp) {
    pGUI.window->pivx = GUIGetFloat(fp);
    pGUI.window->pivy = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4be500
static void fnGUIWindowAnimPivot(NUFPAR *fp) {
    pGUI.window->flags |= FLAG_ANIMPIV;
}

// FUNCTION: BIONICLE 0x4be510
static void fnGUIWindowAngle(NUFPAR *fp) {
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
static void fnGUIWindowZOrder(NUFPAR *fp) {
    pGUI.window->z = GUIGetFloat(fp);
}

// FUNCTION: BIONICLE 0x4be5d0
static void fnGUIWindowAlpha(NUFPAR *fp) {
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
static void fnGUIWindowStyle(NUFPAR *fp) {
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
static void fnGUIWindowState(NUFPAR *fp) {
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
static void fnGUIWindowHold(NUFPAR *fp) {
    pGUI.window->flags |= FLAG_HOLD;
}

// FUNCTION: BIONICLE 0x4be820
static void fnGUIWindowWidescreen(NUFPAR *fp) {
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
static void fnGUIWindowIcon(NUFPAR *fp) {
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
static void fnGUIWindowAlign(NUFPAR *fp) {
    GUIWindow *parent = pGUI.window->parent;

    if (pGUI.window->bolt_on_text != NULL) {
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
        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        if (strcmp(fp->wbuff, "left") == 0) {
            pGUI.window->ax[0] = 0.0f;
        } else if (strcmp(fp->wbuff, "right") == 0) {
            pGUI.window->ax[0] = parent->aw[0] - pGUI.window->aw[0];
        } else if (strcmp(fp->wbuff, "center") == 0 || strcmp(fp->wbuff, "centre") == 0) {
            pGUI.window->ax[0] = (parent->aw[0] - pGUI.window->aw[0]) * 0.5f;
        }
        pGUI.window->ax[1] = pGUI.window->ax[0];
        pGUI.window->ax[2] = pGUI.window->ax[0];
    }
}

// FUNCTION: BIONICLE 0x4beb20
static void fnGUIWindowVAlign(NUFPAR *fp) {
    GUIWindow *parent = pGUI.window->parent;

    if (pGUI.window->bolt_on_text != NULL) {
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
        NuFParGetWord(fp);
        NuStrLwr(fp->wbuff, fp->wbuff);
        if (strcmp(fp->wbuff, "top") == 0) {
            pGUI.window->ay[0] = 0.0f;
        } else if (strcmp(fp->wbuff, "bottom") == 0) {
            pGUI.window->ay[0] = parent->ah[1] - pGUI.window->ah[0];
        } else if (strcmp(fp->wbuff, "center") == 0 || strcmp(fp->wbuff, "centre") == 0) {
            pGUI.window->ay[0] = (parent->ah[1] - pGUI.window->ah[0]) * 0.5f;
        }
        pGUI.window->ay[1] = pGUI.window->ay[0];
        pGUI.window->ay[2] = pGUI.window->ay[0];
    }
}

// FUNCTION: BIONICLE 0x4becf0
static void fnGUIWindowNoBlockInput(NUFPAR *fp) {
    pGUI.window->flags |= FLAG_NOBLOCKINPUT;
}

// FUNCTION: BIONICLE 0x4bed00
static void fnGUIWindowBlockInput(NUFPAR *fp) {
    pGUI.window->flags &= ~FLAG_NOBLOCKINPUT;
}

// FUNCTION: BIONICLE 0x4bed10
static void fnGUIWindowAnimation(NUFPAR *fp) {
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
static void fnGUIWindowTimeout(NUFPAR *fp) {
    pGUI.window->timeout = GUIGetFloat(fp);
}

__inline static int GUIFreeEventSlot(GUIInteraction *inter) {
    int n;

    for (n = 0; n < 3; n++) {
        if (inter->onEvent[n] == NULL) {
            return n;
        }
    }
    return -1;
}

/* Adds an event handler to the window: the action, then its parameter (a number after
 * "int", else a window, icon or string-table entry by name). */
// FUNCTION: BIONICLE 0x4bedd0
static void GUIWindowOnEvent(NUFPAR *fp, EVENTTYPE type) {
    int i;

    if (pGUI.window->bolt_on_interaction == NULL) {
        pGUI.window->CreateBoltOnInteraction();
    }
    i = GUIFreeEventSlot(pGUI.window->bolt_on_interaction);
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
                    pGUI.window->bolt_on_interaction->onEventParam[i] = (GUINamed *)(bh_intptr_t)NuAToI(fp->wbuff);
                } else {
                    pGUI.window->bolt_on_interaction->onEventParam[i] = pGUIMaker->FindWindowIncChildren(fp->wbuff);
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
static void fnGUIWindowOnSelected(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_SELECTED);
}

// FUNCTION: BIONICLE 0x4bef60
static void fnGUIWindowOnUnselected(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_UNSELECTED);
}

// FUNCTION: BIONICLE 0x4bef80
static void fnGUIWindowOnInfo(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_INFO);
}

// FUNCTION: BIONICLE 0x4befa0
static void fnGUIWindowOnCreate(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_CREATE);
}

// FUNCTION: BIONICLE 0x4befc0
static void fnGUIWindowOnActivate(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_ACTIVATE);
}

// FUNCTION: BIONICLE 0x4befe0
static void fnGUIWindowOnDeActivate(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_DEACTIVATE);
}

// FUNCTION: BIONICLE 0x4bf000
static void fnGUIWindowOnOpened(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_OPENED);
}

// FUNCTION: BIONICLE 0x4bf020
static void fnGUIWindowOnClosing(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_CLOSING);
}

// FUNCTION: BIONICLE 0x4bf040
static void fnGUIWindowOnDraw(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_DRAW);
}

// FUNCTION: BIONICLE 0x4bf060
static void fnGUIWindowOnDrawOverride(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_DRAW_OVERRIDE);
}

// FUNCTION: BIONICLE 0x4bf080
static void fnGUIWindowOnProcess(NUFPAR *fp) {
    GUIWindowOnEvent(fp, ON_PROCESS);
}

// FUNCTION: BIONICLE 0x4bf0a0
static void fnGUIWindowOnBackout(NUFPAR *fp) {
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
static void fnGUIPath(NUFPAR *fp) {
    NuFParGetWord(fp);
    StrCpyInl(scriptpath, fp->wbuff);
}

// FUNCTION: BIONICLE 0x4bf1a0
static void fnGUIDefine(NUFPAR *fp) {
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
__inline void GUIMaker::Tokenize(TOKEN token, unsigned char datasize, void *data) {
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
static void fnGUIImageFile(NUFPAR *fp) {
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
static void fnGUIWindowDependency(NUFPAR *fp) {
    NuFParGetWord(fp);
    NuStrToLower(fp->wbuff);
    // STRING: BIONICLE 0x5d96b4
    if (NuStrICmp(fp->wbuff, "previous") == 0) {
        pGUI.window->dependency = (GUIWindow *)pGUI.window->prev;
    } else {
        pGUI.window->dependency = pGUIMaker->FindWindowIncChildren(fp->wbuff);
    }
}

/* Adds the window's text, button or list bolt-on if it hasn't one. Not in the PS2's debug
 * info (inlined there); 0 when the pool is full. */
// FUNCTION: BIONICLE 0x4bfc90
static int GUIWindowAddText() {
    int bank;

    if (pGUI.window->bolt_on_text == NULL) {
        bank = theGuiMaker->m_DataBankCurrent;
        pGUI.window->bolt_on_text = MemoryPoolAllocator::CreateObject<GUIText>(
            theGuiMaker->m_DataBank[bank].TextPool);
        if (pGUI.window->bolt_on_text == NULL) {
            return 0;
        }
        pGUI.window->bolt_on_text->owner = pGUI.window;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4bfcf0
static void fnGUIWindowText(NUFPAR *fp) {
    char name[256];

    if (GUIWindowAddText()) {
        pGUI.window->bolt_on_text->wtext = NULL;
        NuFParGetWord(fp);
        if (*fp->wbuff == '?') {
            NuFParGetWord(fp);
            NuStrCpy(name, fp->wbuff);
            pGUI.window->SetQuery(name, Q_TEXT, NuFParGetInt(fp));
            return;
        }
        pGUI.window->bolt_on_text->wtext = NuStringTableGetByName(fp->wbuff);
        if (pGUI.window->bolt_on_text->wtext != NULL) {
            if (NuStringTableGetFormat() == 1) {
                if (theGuiMaker->PreScanStringW(pGUI.window->bolt_on_text->wtext, 0, 0) >= 0) {
                    pGUI.window->bolt_on_text->DoPreScanForCode = 1;
                }
            } else {
                if (theGuiMaker->PreScanString((char *)pGUI.window->bolt_on_text->wtext, 0, 0) >= 0) {
                    pGUI.window->bolt_on_text->DoPreScanForCode = 1;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4bfe30
static void fnGUIWindowMargin(NUFPAR *fp) {
    if (GUIWindowAddText()) {
        pGUI.window->bolt_on_text->margin_x = GUIGetFloat(fp);
        pGUI.window->bolt_on_text->margin_y = GUIGetFloat(fp);
    }
}

// FUNCTION: BIONICLE 0x4bfe70
static int GUIWindowAddButton() {
    int bank;

    if (pGUI.window->bolt_on_button == NULL) {
        bank = theGuiMaker->m_DataBankCurrent;
        pGUI.window->bolt_on_button = MemoryPoolAllocator::CreateObject<GUIButton>(
            theGuiMaker->m_DataBank[bank].ButtonPool);
        if (pGUI.window->bolt_on_button == NULL) {
            return 0;
        }
        pGUI.window->bolt_on_button->owner = pGUI.window;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4bfed0
static void fnGUIWindowAction(NUFPAR *fp) {
    int i;
    int val;

    if (GUIWindowAddButton()) {
        for (i = 0; i < 3; i++) {
            if (pGUI.window->bolt_on_button->action[i] != NULL) {
                continue;
            }
            if (i >= 0) {
                NuFParGetWord(fp);
                NuStrLwr(fp->wbuff, fp->wbuff);
                pGUI.window->bolt_on_button->action[i] = pGUIMaker->FindAction(fp->wbuff);
                NuFParGetWord(fp);
                NuStrLwr(fp->wbuff, fp->wbuff);
                if (*fp->wbuff != '\0') {
                    val = NuAToI(fp->wbuff);
                    if (val != 0) {
                        pGUI.window->bolt_on_button->params[i] = (GUINamed *)(bh_intptr_t)val;
                    } else {
                        pGUI.window->bolt_on_button->params[i] = pGUIMaker->FindWindowIncChildren(fp->wbuff);
                        if (pGUI.window->bolt_on_button->params[i] == NULL) {
                            pGUI.window->bolt_on_button->params[i] = pGUIMaker->FindIcon(fp->wbuff);
                        }
                        if (pGUI.window->bolt_on_button->params[i] == NULL) {
                            pGUI.window->bolt_on_button->params[i] = (GUINamed *)theGuiMaker->AllocString(fp->wbuff);
                        }
                    }
                }
            }
            break;
        }
    }
}

// FUNCTION: BIONICLE 0x4c0010
static void fnGUIWindowTooltip(NUFPAR *fp) {
    if (GUIWindowAddButton()) {
        pGUI.window->bolt_on_button->tooltip[1] = NULL;
        pGUI.window->bolt_on_button->tooltip[3] = NULL;
        NuFParGetWord(fp);
        if (strlen(fp->wbuff) != 0) {
            if (*fp->wbuff == '?') {
                NuFParGetWord(fp);
                pGUI.window->SetQuery(fp->wbuff, Q_TOOLTIP, 0);
            } else {
                pGUI.window->bolt_on_button->tooltip[1] = NuStringTableGetByName(fp->wbuff);
                pGUI.window->bolt_on_button->tooltip[3] = pGUI.window->bolt_on_button->tooltip[1];
            }
        }
        NuFParGetWord(fp);
        if (strlen(fp->wbuff) != 0) {
            if (*fp->wbuff == '?') {
                NuFParGetWord(fp);
                pGUI.window->SetQuery(fp->wbuff, Q_TOOLTIP, 0);
            } else {
                pGUI.window->bolt_on_button->tooltip[3] = NuStringTableGetByName(fp->wbuff);
            }
        }
        pGUI.window->bolt_on_button->tooltip[0] = pGUI.window->bolt_on_button->tooltip[1];
        pGUI.window->bolt_on_button->tooltip[2] = pGUI.window->bolt_on_button->tooltip[3];
    }
}

// FUNCTION: BIONICLE 0x4c0140
static void fnGUIWindowSlider(NUFPAR *fp) {
    if (GUIWindowAddButton()) {
        pGUI.window->bolt_on_button->slider_min = GUIGetInt(fp);
        pGUI.window->bolt_on_button->slider_max = GUIGetInt(fp);
        pGUI.window->bolt_on_button->slider_stepsize = GUIGetInt(fp);
        pGUI.window->bolt_on_button->slider_value = pGUI.window->bolt_on_button->slider_min;
        if (pGUI.window->bolt_on_button->slider_max - pGUI.window->bolt_on_button->slider_min > 100) {
            pGUI.window->bolt_on_button->slider_value =
                pGUI.window->bolt_on_button->slider_max / 2 + pGUI.window->bolt_on_button->slider_min;
        }
    }
}

// FUNCTION: BIONICLE 0x4c01d0
static int GUIWindowAddList() {
    int bank;

    if (pGUI.window->bolt_on_list == NULL) {
        bank = theGuiMaker->m_DataBankCurrent;
        pGUI.window->bolt_on_list = MemoryPoolAllocator::CreateObject<GUIList>(
            theGuiMaker->m_DataBank[bank].ListPool);
        if (pGUI.window->bolt_on_list == NULL) {
            return 0;
        }
        pGUI.window->bolt_on_list->owner = pGUI.window;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4c0230
static void fnGUIListSpace(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        pGUI.window->bolt_on_list->space = GUIGetFloat(fp);
    }
}

// FUNCTION: BIONICLE 0x4c0260
static void fnGUIListHorizontal(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        pGUI.window->bolt_on_list->horizontal = 1;
    }
}

// FUNCTION: BIONICLE 0x4c0280
static void fnGUIListPageScroll(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        pGUI.window->bolt_on_list->pagescroll = 1;
    }
}

// FUNCTION: BIONICLE 0x4c02a0
static void fnGUIListConstrainX(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        pGUI.window->bolt_on_list->constrainX = 1;
    }
}

// FUNCTION: BIONICLE 0x4c02c0
static void fnGUIListConstrainY(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        pGUI.window->bolt_on_list->constrainY = 1;
    }
}

// FUNCTION: BIONICLE 0x4c02e0
static void fnGUIListDynamic(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        NuFParGetWord(fp);
        if (*fp->wbuff == '?') {
            NuFParGetWord(fp);
            NuStrLwr(fp->wbuff, fp->wbuff);
            pGUI.window->bolt_on_list->dynamic = theGuiMaker->FindQuery(fp->wbuff);
        }
    }
}

// FUNCTION: BIONICLE 0x4c0340
static void fnGUIListWrap(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        pGUI.window->bolt_on_list->wrap = GUIGetInt(fp);
    }
}

// FUNCTION: BIONICLE 0x4c0370
static void fnGUIListLoop(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        pGUI.window->bolt_on_list->looping = 1;
    }
}

// FUNCTION: BIONICLE 0x4c0390
static void fnGUIListSkipDead(NUFPAR *fp) {
    if (GUIWindowAddList()) {
        pGUI.window->bolt_on_list->skip_dead_buttons = 1;
    }
}

// FUNCTION: BIONICLE 0x4c03b0
static void fnGUIWindowInclude(NUFPAR *fp) {
    char fname[64];

    NuFParGetWord(fp);
    // STRING: BIONICLE 0x5d96c0
    sprintf(fname, "%s\\%s.GUI", scriptpath, fp->wbuff);
    NuFParSuspend(fp);
    pGUIMaker->ParseFileWithinCommand(fname);
    NuFParResume(fp);
}

// FUNCTION: BIONICLE 0x4c0420
static void fnGUIDisplay(NUFPAR *fp) {
    float v[2];

    v[0] = GUIGetInt(fp);
    v[1] = GUIGetInt(fp);
    pGUIMaker->SetVirtualDisplaySize(v[0], v[1]);
    pGUIMaker->Tokenize(TOK_DISPLAY, 4, v);
}

/* Creates the object a `Begin` names, adds it to its data bank's list, or for a window to
 * its parent (or, if the parent is a list with a dynamic query, as the list's template). */
// FUNCTION: BIONICLE 0x4c04c0
static void fnParseBegin(short type) {
    GUIPTR parent;
    int bank;

    bank = theGuiMaker->m_DataBankCurrent;
    parent.named = NULL;
    if (pGUIStack.Size() > 0) {
        parent = *pGUIStack.Top();
    }
    switch (type) {
    case 2:
        pGUI.font = MemoryPoolAllocator::CreateObject<GUIFont>(theGuiMaker->m_DataBank[bank].FontPool);
        pGUIMaker->m_DataBank[(char)bank].fonts.Append(pGUI.named);
        break;
    case 3:
        pGUI.image = MemoryPoolAllocator::CreateObject<GUIImage>(theGuiMaker->m_DataBank[bank].ImagePool);
        pGUIMaker->m_DataBank[(char)bank].images.Append(pGUI.named);
        break;
    case 4:
        pGUI.movie = MemoryPoolAllocator::CreateObject<GUIMovie>(theGuiMaker->m_DataBank[bank].MoviePool);
        pGUIMaker->m_DataBank[(char)bank].movies.Append(pGUI.named);
        break;
    case 5:
        pGUI.icon = MemoryPoolAllocator::CreateObject<GUIIcon>(theGuiMaker->m_DataBank[bank].IconPool);
        pGUIMaker->m_DataBank[(char)bank].icons.Append(pGUI.named);
        break;
    case 7:
    case 8:
    case 9:
    case 10:
        /* All four window kinds create a window (the original's jump table sends 7-10 to
         * one block); with 8-10 as no-ops the stale pGUI, sometimes the parent itself,
         * was linked into the parent's childList below and FindChild recursed forever. */
        pGUI.window = MemoryPoolAllocator::CreateObject<GUIWindow>(theGuiMaker->m_DataBank[bank].WindowPool);
        if (pGUI.window != NULL) {
            pGUI.window->active = 0;
        }
        if (parent.named == NULL) {
            pGUIMaker->m_DataBank[(char)bank].windows.InsertWindow(pGUI.window);
        }
        pGUI.window->flags |= FLAG_NOBLOCKINPUT;
        break;
    case 6:
        pGUI.style = MemoryPoolAllocator::CreateObject<GUIStyle>(theGuiMaker->m_DataBank[bank].StylePool);
        pGUIMaker->m_DataBank[(char)bank].styles.Append(pGUI.named);
        break;
    }
    if (parent.named != NULL) {
        GUIList *list = parent.window->bolt_on_list;

        if (list == NULL || list->dynamic == NULL) {
            parent.window->childList.InsertWindow(pGUI.window);
            pGUI.window->parent = parent.window;
        } else if (list->template_win == NULL) {
            list->template_win = pGUI.window;
        }
    }
    pGUIStack.Push(pGUI);
}

// FUNCTION: BIONICLE 0x4c0720
static void fnGUIBegin(NUFPAR *fp) {
    char platformCheckBuff[256];
    short type;

    NuFParGetWord(fp);
    NuStrCpy(platformCheckBuff, fp->lbuff);
    if (GUIPlatformTag(platformCheckBuff) < 0) {
        // STRING: BIONICLE 0x5c7610
        while (NuStrICmp("End", fp->wbuff) != 0) {
            NuFParGetWord(fp);
            if (NuStrLen(fp->wbuff) == 0) {
                if (!NuFParGetLine(fp)) {
                    break;
                }
            }
        }
        return;
    }
    type = pGUIMaker->GetTypeId(fp->wbuff);
    fnParseBegin(type);
    pGUIMaker->Tokenize(TOK_BEGIN, 2, &type);
    switch (type) {
    case 2:
        NuFParPushCom(fp, guiFont_com);
        break;
    case 3:
        NuFParPushCom(fp, guiImage_com);
        break;
    case 4:
        NuFParPushCom(fp, guiMovie_com);
        break;
    case 5:
        NuFParPushCom(fp, guiIcon_com);
        break;
    case 6:
        NuFParPushCom(fp, guiStyle_com);
        break;
    case 7:
    case 8:
    case 9:
    case 10:
        NuFParPushCom(fp, guiWindow_com);
        break;
    }
}

// FUNCTION: BIONICLE 0x4c0890
static void fnGUIEnd(NUFPAR *fp) {
    if (pGUI.named->type == 7) {
        pGUI.window->OnEvent(ON_CREATE);
    }
    pGUIStack.Pop();
    if (pGUIStack.Size() > 0) {
        pGUI = *pGUIStack.Top();
    } else {
        pGUI.named = NULL;
    }
    NuFParPopCom(fp);
    pGUIMaker->Tokenize(TOK_END, 0, NULL);
}

// FUNCTION: BIONICLE 0x4c0930
static void fnGUIInclude(NUFPAR *fp) {
    char fname[64];

    NuFParGetWord(fp);
    sprintf(fname, "%s\\%s.GUI", scriptpath, fp->wbuff);
    NuFParSuspend(fp);
    pGUIMaker->ParseFile(fname);
    NuFParResume(fp);
}

// FUNCTION: BIONICLE 0x4c09a0
static void fnGUILanguage(NUFPAR *fp) {
    char data[256];
    char file[256];
    char label[64];
    char language[64];
    int lang;

    NuFParGetWord(fp);
    // STRING: BIONICLE 0x5d91d0
    if (NuStrICmp(fp->wbuff, "english") == 0) {
        lang = 1;
        // STRING: BIONICLE 0x5d91c4
    } else if (NuStrICmp(fp->wbuff, "japanese") == 0) {
        lang = 0;
        // STRING: BIONICLE 0x5d91bc
    } else if (NuStrICmp(fp->wbuff, "french") == 0) {
        lang = 2;
        // STRING: BIONICLE 0x5d91b4
    } else if (NuStrICmp(fp->wbuff, "spanish") == 0) {
        lang = 3;
        // STRING: BIONICLE 0x5d91ac
    } else if (NuStrICmp(fp->wbuff, "german") == 0) {
        lang = 4;
        // STRING: BIONICLE 0x5d91a4
    } else if (NuStrICmp(fp->wbuff, "italian") == 0) {
        lang = 5;
        // STRING: BIONICLE 0x5d919c
    } else if (NuStrICmp(fp->wbuff, "dutch") == 0) {
        lang = 6;
        // STRING: BIONICLE 0x5d9190
    } else if (NuStrICmp(fp->wbuff, "portuguese") == 0) {
        lang = 7;
        // STRING: BIONICLE 0x5d9184
    } else if (NuStrICmp(fp->wbuff, "norwegian") == 0) {
        lang = 15;
        // STRING: BIONICLE 0x5d917c
    } else if (NuStrICmp(fp->wbuff, "finnish") == 0) {
        lang = 17;
        // STRING: BIONICLE 0x5d9174
    } else if (NuStrICmp(fp->wbuff, "danish") == 0) {
        lang = 8;
        // STRING: BIONICLE 0x5d916c
    } else if (NuStrICmp(fp->wbuff, "polish") == 0) {
        lang = 11;
        // STRING: BIONICLE 0x5d9164
    } else if (NuStrICmp(fp->wbuff, "russian") == 0) {
        lang = 12;
        // STRING: BIONICLE 0x5d91d8
    } else if (NuStrICmp(fp->wbuff, "american") == 0) {
        lang = 18;
    } else {
        lang = -1;
    }
    NuFParGetWord(fp);
    NuStrCpy(file, fp->wbuff);
    theGuiMaker->PlatformCheckFileName(file, "#SKU");
    if (NuFParGetWord(fp)) {
        NuStrCpy(label, fp->wbuff);
    } else {
        label[0] = '\0';
    }
    if (NuFParGetWord(fp)) {
        NuStrCpy(language, fp->wbuff);
    } else {
        language[0] = '\0';
    }
    NuFParSuspend(fp);
    theGuiMaker->SetLanguage(NuLanguageGet());
    theGuiMaker->SetStringTable((char)lang, file, label, language);
    if ((char)lang == theGuiMaker->current_language) {
        theGuiMaker->LoadStrings();
        // STRING: BIONICLE 0x5d9608
        GuiSetVirtualKeyboardLetters(NuStringTableGetByName("VK_LETTERS"));
    }
    NuFParResume(fp);
    data[0] = (char)lang;
    data[1] = NuStrLen(fp->wbuff);
    NuStrCpy(&data[2], fp->wbuff);
    pGUIMaker->Tokenize(TOK_LANGUAGE, data[1] + 2, data);
}

// FUNCTION: BIONICLE 0x4c0cf0
static void fnGUIDatabank(NUFPAR *fp) {
    struct {
        char bank;
        char data[33];
    } l;

    l.bank = NuFParGetInt(fp);
    NuFParGetWord(fp);
    NuStrCpy(l.data, fp->wbuff);
    theGuiMaker->RegisterDataBank(l.bank, l.data);
    pGUIMaker->Tokenize(TOK_DATABANK, 33, &l);
}

// FUNCTION: BIONICLE 0x4c0db0
static void fnGUIPakFile(NUFPAR *fp) {
    int dataset;
    int perm;
    char filename[256];

    dataset = NuFParGetInt(fp);
    NuFParGetWord(fp);
    NuStrCpy(filename, fp->wbuff);
    perm = NuFParGetInt(fp);
    theGuiMaker->PlatformCheckFileName(filename, "#SKU");
    theGuiMaker->LocaliseFileName(filename, "#LAN");
    theGuiMaker->RegisterPakFile(dataset, filename, perm);
}

// FUNCTION: BIONICLE 0x4c0e50
int GUIMaker::LoadScript(char *filename) {
    int ret;
    char local_define_names[100][16];
    float local_define_values[100];
    char txt[256];

    ret = 0;
    pGUIStack.ix = 0;
    define_names = (char *)local_define_names;
    pGUIMaker = this;
    pGUI.named = NULL;
    define_values = local_define_values;
    if (m_UseRawScripts == 0) {
        if (NuStrLen(filename) > 0) {
            // STRING: BIONICLE 0x5d56c8
            sprintf(txt, "%sc", filename);
            ret = ParseFile(txt);
            if (ret == 0) {
                ret = ParseFile(filename);
            }
        }
    } else {
        ret = ParseFile(filename);
    }
    define_names = NULL;
    define_values = NULL;
    return ret;
}

// GLOBAL: BIONICLE 0x607c78
NUFPCOMJMP guiFont_com[5] = {
    // STRING: BIONICLE 0x5c9e60
    {"Name", fnGUIName},
    {"End", fnGUIEnd},
    // STRING: BIONICLE 0x5d9570
    {"File", fnGUIFontFile},
    // STRING: BIONICLE 0x5d9568
    {"Scale", fnGUIFontScale},
};

// GLOBAL: BIONICLE 0x607ca0
NUFPCOMJMP guiImage_com[7] = {
    {"Name", fnGUIName},
    {"End", fnGUIEnd},
    {"File", fnGUIImageFile},
    // STRING: BIONICLE 0x5d9560
    {"Alpha", fnGUIImageAlpha},
    // STRING: BIONICLE 0x5d9558
    {"Clamped", fnGUIImageClamped},
    // STRING: BIONICLE 0x5d954c
    {"Unfiltered", fnGUIImageUnfiltered},
};

// GLOBAL: BIONICLE 0x607cd8
NUFPCOMJMP guiMovie_com[4] = {
    {"Name", fnGUIName},
    {"End", fnGUIEnd},
    {"File", fnGUIMovieFile},
};

// GLOBAL: BIONICLE 0x607cf8
NUFPCOMJMP guiIcon_com[10] = {
    {"Name", fnGUIName},
    {"End", fnGUIEnd},
    // STRING: BIONICLE 0x5d9544
    {"Image", fnGUIIconImage},
    // STRING: BIONICLE 0x5d953c
    {"Movie", fnGUIIconMovie},
    // STRING: BIONICLE 0x5cdb04
    {"Coords", fnGUIIconCoords},
    // STRING: BIONICLE 0x5d9534
    {"NCoords", fnGUIIconNCoords},
    // STRING: BIONICLE 0x5ccd98
    {"Colour", fnGUIIconColour},
    // STRING: BIONICLE 0x5d9528
    {"UVScroll", fnGUIIconUVScroll},
    // STRING: BIONICLE 0x5d9520
    {"Solid", fnGUIIconSolid},
};

// GLOBAL: BIONICLE 0x607d48
NUFPCOMJMP guiStyle_com[11] = {
    {"Name", fnGUIName},
    {"End", fnGUIEnd},
    // STRING: BIONICLE 0x5d9518
    {"Font", fnGUIStyleFont},
    // STRING: BIONICLE 0x5d9508
    {"BackgroundIcon", fnGUIStyleBackgroundIcon},
    // STRING: BIONICLE 0x5d94f4
    {"BackgroundColour", fnGUIStyleBackgroundColour},
    // STRING: BIONICLE 0x5d94e8
    {"BorderIcon", fnGUIStyleBorderIcon},
    // STRING: BIONICLE 0x5d94d8
    {"BorderColour", fnGUIStyleBorderColour},
    // STRING: BIONICLE 0x5d94c8
    {"BorderThickness", fnGUIStyleBorderThickness},
    // STRING: BIONICLE 0x5d94c0
    {"Outline", fnGUIStyleOutline},
    // STRING: BIONICLE 0x5d94b0
    {"OutlineColour", fnGUIStyleOutlineColour},
};

// GLOBAL: BIONICLE 0x607dc0
NUFPCOMJMP guiWindow_com[51] = {
    {"Name", fnGUIName},
    {"End", fnGUIEnd},
    // STRING: BIONICLE 0x5c7904
    {"Begin", fnGUIBegin},
    // STRING: BIONICLE 0x5d9470
    {"Position", fnGUIWindowPosition},
    // STRING: BIONICLE 0x5d9468
    {"Size", fnGUIWindowSize},
    // STRING: BIONICLE 0x5d9460
    {"Pivot", fnGUIWindowPivot},
    // STRING: BIONICLE 0x5d9454
    {"AnimPivot", fnGUIWindowAnimPivot},
    // STRING: BIONICLE 0x5d944c
    {"Angle", fnGUIWindowAngle},
    // STRING: BIONICLE 0x5d9444
    {"ZOrder", fnGUIWindowZOrder},
    {"Alpha", fnGUIWindowAlpha},
    // STRING: BIONICLE 0x5d943c
    {"Style", fnGUIWindowStyle},
    // STRING: BIONICLE 0x5d9434
    {"Icon", fnGUIWindowIcon},
    // STRING: BIONICLE 0x5d942c
    {"Align", fnGUIWindowAlign},
    // STRING: BIONICLE 0x5d9424
    {"VAlign", fnGUIWindowVAlign},
    // STRING: BIONICLE 0x5d941c
    {"State", fnGUIWindowState},
    // STRING: BIONICLE 0x5d9414
    {"Hold", fnGUIWindowHold},
    // STRING: BIONICLE 0x5d9408
    {"Widescreen", fnGUIWindowWidescreen},
    // STRING: BIONICLE 0x5d93fc
    {"Animation", fnGUIWindowAnimation},
    // STRING: BIONICLE 0x5d93f4
    {"Depends", fnGUIWindowDependency},
    // STRING: BIONICLE 0x5d93ec
    {"Timeout", fnGUIWindowTimeout},
    // STRING: BIONICLE 0x5d93e4
    {"Looping", (nufpcomfn *)NuEmptyFolded},
    // STRING: BIONICLE 0x5d93d8
    {"BlockInput", fnGUIWindowBlockInput},
    // STRING: BIONICLE 0x5d93c8
    {"NoBlockInput", fnGUIWindowNoBlockInput},
    // STRING: BIONICLE 0x5d93bc
    {"OnActivate", fnGUIWindowOnActivate},
    // STRING: BIONICLE 0x5d93ac
    {"OnDeActivate", fnGUIWindowOnDeActivate},
    // STRING: BIONICLE 0x5d93a0
    {"OnOpened", fnGUIWindowOnOpened},
    // STRING: BIONICLE 0x5d9394
    {"OnClosing", fnGUIWindowOnClosing},
    // STRING: BIONICLE 0x5d938c
    {"OnDraw", fnGUIWindowOnDraw},
    // STRING: BIONICLE 0x5d937c
    {"OnDrawOverride", fnGUIWindowOnDrawOverride},
    // STRING: BIONICLE 0x5d9370
    {"OnProcess", fnGUIWindowOnProcess},
    // STRING: BIONICLE 0x5d9364
    {"OnBackout", fnGUIWindowOnBackout},
    // STRING: BIONICLE 0x5d9358
    {"OnCreate", fnGUIWindowOnCreate},
    // STRING: BIONICLE 0x5d9350
    {"Include", fnGUIWindowInclude},
    // STRING: BIONICLE 0x5d9348
    {"Text", fnGUIWindowText},
    // STRING: BIONICLE 0x5d9340
    {"Margin", fnGUIWindowMargin},
    // STRING: BIONICLE 0x5c9e44
    {"Action", fnGUIWindowAction},
    // STRING: BIONICLE 0x5d9334
    {"OnSelected", fnGUIWindowOnSelected},
    // STRING: BIONICLE 0x5d932c
    {"OnInfo", fnGUIWindowOnInfo},
    // STRING: BIONICLE 0x5d931c
    {"OnUnselected", fnGUIWindowOnUnselected},
    // STRING: BIONICLE 0x5d9314
    {"Slider", fnGUIWindowSlider},
    // STRING: BIONICLE 0x5d930c
    {"Tooltip", fnGUIWindowTooltip},
    // STRING: BIONICLE 0x5d9300
    {"ConstrainX", fnGUIListConstrainX},
    // STRING: BIONICLE 0x5d92f4
    {"ConstrainY", fnGUIListConstrainY},
    // STRING: BIONICLE 0x5d92ec
    {"Wrap", fnGUIListWrap},
    // STRING: BIONICLE 0x5d92e4
    {"Loop", fnGUIListLoop},
    // STRING: BIONICLE 0x5d92dc
    {"Space", fnGUIListSpace},
    // STRING: BIONICLE 0x5d92d4
    {"Dynamic", fnGUIListDynamic},
    // STRING: BIONICLE 0x5d92c8
    {"Horizontal", fnGUIListHorizontal},
    // STRING: BIONICLE 0x5d92bc
    {"PageScroll", fnGUIListPageScroll},
    // STRING: BIONICLE 0x5d92ac
    {"SkipDeadButtons", fnGUIListSkipDead},
};

// GLOBAL: BIONICLE 0x607f58
NUFPCOMJMP guiMaker_com[9] = {
    // STRING: BIONICLE 0x5d92a4
    {"Path", fnGUIPath},
    // STRING: BIONICLE 0x5d929c
    {"Display", fnGUIDisplay},
    {"Begin", fnGUIBegin},
    {"Include", fnGUIInclude},
    // STRING: BIONICLE 0x5d9294
    {"Define", fnGUIDefine},
    // STRING: BIONICLE 0x5cd484
    {"Language", fnGUILanguage},
    // STRING: BIONICLE 0x5d9288
    {"Databank", fnGUIDatabank},
    // STRING: BIONICLE 0x5d9280
    {"PakFile", fnGUIPakFile},
};

