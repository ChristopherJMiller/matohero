#include "gui/gamemenu/apitext.h"

#include "nulang.h"
#include "nustring.h"
#include "numem.h"

/* gameapi/gui/gamemenu/apitext.c: text for the menus (PS2 names). The PC build has no
 * LoadGameFont/UnloadGameFont, MessageBox or Debug_Print here. */

/* Not in this file: the button-icon string for "[L]"/"[R]", and apimenu.c's flag that stops drawing. */
char *GetButtonIconString(int button, char *a, char *b);
extern int MenuStopDraw;

// GLOBAL: BIONICLE 0x6c14c4
NUQFNT *QFont2D;

// GLOBAL: BIONICLE 0x6c14c8
NUQFNT *QFont2DLower;

// GLOBAL: BIONICLE 0x6c14d8
NUQFNT *SmartTextFont;

// GLOBAL: BIONICLE 0x6c14f0
static int font_loaded;

// GLOBAL: BIONICLE 0x6c14f4
static int followon_line;

// GLOBAL: BIONICLE 0x6c14f8
static int smarttext_fwn;

// GLOBAL: BIONICLE 0x607ffc
static float QFONTSCALEX = 1.0f;

// GLOBAL: BIONICLE 0x608000
static float QFONTSCALEY = 1.0f;

// GLOBAL: BIONICLE 0x608004
static float DEFAULTMAXSMARTFONTWIDTH = 1.5f;

// GLOBAL: BIONICLE 0x608008
static unsigned char text_preset_r[12] = {0x80, 0x80, 0x00, 0x00, 0x00, 0x80, 0x80, 0x80, 0x00, 0x00, 0x00, 0x00};

// GLOBAL: BIONICLE 0x608014
static unsigned char text_preset_g[12] = {0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x80, 0x60, 0x00, 0x00, 0x00, 0x00};

// GLOBAL: BIONICLE 0x608020
static unsigned char text_preset_b[12] = {0x80, 0x00, 0x00, 0x80, 0x80, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// GLOBAL: BIONICLE 0x60802c
int apitext_half_rgb = 1;

// GLOBAL: BIONICLE 0x3556b90
static float smarttextex_longestwidth;

// GLOBAL: BIONICLE 0x3556b94
static float text3d_height;

// GLOBAL: BIONICLE 0x3556b98
static float text3d_width;

#define CURFONT() (SmartTextFont != NULL ? SmartTextFont : QFont2D)

#define IS_CONT(c) ((c) >= 0x80 && (c) <= 0xbf)

// FUNCTION: BIONICLE 0x4c3e50
int TextStrLen(unsigned char *txtin) {
    int c;
    int i;

    i = 0;
    c = 0;
    while (txtin[i] != 0) {
        c++;
        i++;
        while (IS_CONT(txtin[i])) {
            i++;
        }
    }
    return c;
}

// FUNCTION: BIONICLE 0x4c3e90
int TextFindStrPos(unsigned char *txtin, int pos) {
    int i;
    int c;

    i = 0;
    c = 0;
    if (pos == 0) {
        return 0;
    }
    while (txtin[i] != 0) {
        c++;
        i++;
        while (IS_CONT(txtin[i])) {
            i++;
        }
        if (pos == c) {
            break;
        }
    }
    return i;
}

// FUNCTION: BIONICLE 0x4c3ee0
void Text3DStringEncode(unsigned char *txtin, NUWCHAR *txtout) {
    NUWCHAR w;

    while (*txtin != 0) {
        txtin = NuUnicodeCharFromUTF8(&w, txtin);
        if (w == '~') {
            if (*txtin == 0) {
                break;
            }
            txtin = NuUnicodeCharFromUTF8(&w, txtin);
        } else {
            *txtout = NuQFntEncodeUnicodeChar(CURFONT(), w);
            if (*txtout == (NUWCHAR)-1) {
                // STRING: BIONICLE 0x5d9950
                NuUnicodeCharFromUTF8(&w, "\xe2\x96\xa1");
                *txtout = NuQFntEncodeUnicodeChar(CURFONT(), w);
                if (*txtout == (NUWCHAR)-1) {
                    *txtout = NuQFntEncodeUnicodeChar(CURFONT(), '?');
                }
            }
            txtout++;
        }
    }
    *txtout = 0;
}

// FUNCTION: BIONICLE 0x4c3fc0
void TextDecode(unsigned char *txtin, unsigned char *txtout) {
    int j;
    char *s;
    unsigned char *p;

    j = 0;
    p = txtin;
    while (*p != 0) {
        if (*p == '[') {
            p++;
            if (*p == 'L') {
                s = GetButtonIconString(0x10,
                                        // STRING: BIONICLE 0x5d9954
                                        "P1",
                                        // STRING: BIONICLE 0x5d9958
                                        "P2");
                if (j < 0x200 - NuStrLen(s)) {
                    NuStrCpy(txtout + j, s);
                    j += NuStrLen(s);
                }
            } else if (*p == 'R') {
                s = GetButtonIconString(0x12, "P1", "P2");
                if (j < 0x200 - NuStrLen(s)) {
                    NuStrCpy(txtout + j, s);
                    j += NuStrLen(s);
                }
            } else {
                p++;
                continue;
            }
        } else {
            txtout[j++] = *p;
            if (j >= 0x200) {
                j = 0x1ff;
            }
        }
        p++;
    }
    txtout[j] = 0;
}

#define MAKE_RGBA(r, g, b, a) \
    (apitext_half_rgb != 0 ? (((((((b) & ~1) << 8) | (g)) & ~1) | (((a) << 8) << 9)) << 7) | ((r) >> 1) \
                           : ((((((a) << 8) | (b)) << 8) | (g)) << 8) | (r))

// FUNCTION: BIONICLE 0x4c4070
void Text3DEx(unsigned char *txtin, float x, float y, float z, float scalex, float scaley, float scalez, int align, unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    unsigned char substr[8][512];
    int currentsubstr;
    int newcolour;
    unsigned int rgba[8];
    float width;
    int i;
    int j;
    NUWCHAR wtxt[512];
    unsigned char txt[512];
    float height;
    float halfheight;

    text3d_width = 0.0f;
    text3d_height = 0.0f;
    if (font_loaded == 0 || txtin == NULL || *txtin == 0 || MenuStopDraw != 0 || x < -2.0f || x > 2.0f ||
        y < -2.0f || y > 2.0f) {
        return;
    }
    {
        if (smarttext_fwn != 0) {
            NuQFntPushPrintMode(3);
        } else {
            NuQFntPushPrintMode(2);
        }
        TextDecode(txtin, txt);
        if (followon_line == 0) {
            NuQFntSet(CURFONT());
        }
        Text3DStringEncode(txt, wtxt);
        NuQFntSetScale(CURFONT(), QFONTSCALEX * scalex, QFONTSCALEY * scaley);
        text3d_width = NuQFntPrintLenW(CURFONT(), wtxt);
        width = text3d_width;
        text3d_height = NuQFntHeight(CURFONT());
        height = text3d_height;
        halfheight = height * 0.5f;
        y = y - halfheight;
        if ((align & 4) != 0) {
            y = y - halfheight;
        } else if ((align & 1) != 0) {
            y = halfheight + y;
        }
        if ((align & 2) == 0) {
            if ((align & 8) != 0) {
                x = x - width;
            } else {
                x = x - width * 0.5f;
            }
        }
        newcolour = 0;
        currentsubstr = 0;
        j = 0;
        i = 0;
        rgba[0] = MAKE_RGBA(r, g, b, a);
        if (txt[0] != 0) {
            unsigned char *p = txt;
            do {
                if (*p == '~') {
                    p++;
                    substr[currentsubstr][j] = 0;
                    currentsubstr++;
                    if (currentsubstr < 8) {
                        j = 0;
                        if (*p == '~') {
                            rgba[currentsubstr] = MAKE_RGBA(r, g, b, a);
                        } else {
                            int c = *p - '0';
                            if (r == 0 && g == 0 && b == 0) {
                                rgba[currentsubstr] = a << 24;
                            } else if (apitext_half_rgb != 0) {
                                rgba[currentsubstr] = (a << 24) | (text_preset_b[c] << 16) |
                                                      (text_preset_g[c] << 8) | text_preset_r[c];
                            } else {
                                rgba[currentsubstr] = ((text_preset_r[c] & 0x7f) << 1) |
                                                      ((text_preset_g[c] & 0x7f) << 9) |
                                                      ((text_preset_b[c] & 0x7f) << 17) | (a << 24);
                            }
                        }
                    } else {
                        currentsubstr--;
                    }
                } else {
                    substr[currentsubstr][j++] = *p;
                    if (j > 0x1ff) {
                        j = 0x1ff;
                    }
                }
                p++;
            } while (*p != 0);
        }
        substr[currentsubstr][j] = 0;
        for (i = 0; i <= currentsubstr; i++) {
            Text3DStringEncode(substr[i], wtxt);
            width = NuQFntPrintLenW(CURFONT(), wtxt);
            if (i != 0 || followon_line == 0) {
                NuQFntSetColour(CURFONT(), rgba[i]);
            }
            NuQFntMove(CURFONT(), x, y, z);
            NuQFntPrintW(CURFONT(), wtxt);
            x = x + width;
        }
        NuQFntPopPrintMode();
    }
}

// FUNCTION: BIONICLE 0x4c45b0
void Text3DEx2(unsigned char *txtin, float x, float y, float z, float scalex, float scaley, float scalez, int align, unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    NUQFNT *oldFont;

    if (QFont2DLower != NULL) {
        oldFont = SmartTextFont;
        SmartTextFont = QFont2DLower;
        Text3DEx(txtin, x, y, z, scalex, scaley, scalez, align, r, g, b, a);
        SmartTextFont = oldFont;
    }
}

// FUNCTION: BIONICLE 0x4c4620
int FindNextBreak(unsigned char *txt, int start) {
    int len;
    int distance;
    int english;
    int ascii;
    unsigned char c;

    distance = 0;
    english = 0;
    if (NuLanguageGet() == 0) {
        english = 1;
    }
    len = NuStrLen((char *)txt);
    c = txt[start];
    while (IS_CONT(c)) {
        start--;
        c = txt[start];
    }
    c = txt[start];
    if ((c == ' ' && txt[start + 1] != '!' && txt[start + 1] != '?' && txt[start + 1] != ';' &&
         txt[start + 1] != ':') ||
        (c == '.' && txt[start + 1] != '.') || c == '-' || c == ',') {
        return start;
    }
    ascii = c <= 0x7f;
    for (;;) {
        distance++;
        if (english && distance > 3 && !ascii) {
            break;
        }
        if (distance > 20) {
            break;
        }
        start++;
        if (start >= len) {
            return len;
        }
        c = txt[start];
        while (IS_CONT(c)) {
            start++;
            c = txt[start];
        }
        c = txt[start];
        if (c == ' ' && txt[start + 1] != '!' && txt[start + 1] != '?' && txt[start + 1] != ';' &&
            txt[start + 1] != ':') {
            return start;
        }
        if (c == '.' && txt[start + 1] != '.') {
            return start;
        }
        if (c == '-') {
            return start;
        }
        if (c == ',') {
            return start;
        }
        if (english && ((c <= 0x7f && !ascii) || (c >= 0x80 && ascii))) {
            break;
        }
    }
    if (txt[start] == '~') {
        if (start > 0 && txt[start - 1] == '~') {
            return start - 1;
        }
    } else if (start > 0 && txt[start - 1] == '~' && start > 1 && txt[start - 2] != '~') {
        start--;
    }
    return start;
}

// FUNCTION: BIONICLE 0x4c4790
int FindNearestBreak(unsigned char *txt, int start) {
    int before;
    int after;
    int distance;
    int len;
    int english;
    int ascii;
    unsigned char c;

    english = 0;
    if (NuLanguageGet() == 0) {
        english = 1;
    }
    c = txt[start];
    while (IS_CONT(c)) {
        start--;
        c = txt[start];
    }
    c = txt[start];
    if ((c == ' ' && txt[start + 1] != '!' && txt[start + 1] != '?' && txt[start + 1] != ';' &&
         txt[start + 1] != ':') ||
        (c == '.' && txt[start + 1] != '.') || c == ',') {
        return start;
    }
    ascii = c <= 0x7f;
    distance = 0;
    len = NuStrLen((char *)txt);
    before = start;
    after = start;
    for (;;) {
        distance++;
        if ((english && distance > 3 && !ascii) || distance > 10) {
            if (txt[start] == '~') {
                if (start > 0 && txt[start - 1] == '~') {
                    return start - 1;
                }
            } else if (start > 0 && txt[start - 1] == '~' && start > 1 && txt[start - 2] != '~') {
                start--;
            }
            return start;
        }
        if (before < len - 1) {
            before++;
        }
        c = txt[before];
        while (IS_CONT(c)) {
            before++;
            c = txt[before];
        }
        if (after > 0) {
            after--;
        }
        c = txt[after];
        while (IS_CONT(c)) {
            after--;
            c = txt[after];
        }
        c = txt[before];
        if ((c == ' ' && txt[before + 1] != '!' && txt[before + 1] != '?' && txt[before + 1] != ';' &&
             txt[before + 1] != ':') ||
            (c == '.' && txt[before + 1] != '.') || c == ',') {
            return before;
        }
        if (english && ((c <= 0x7f && !ascii) || (c >= 0x80 && ascii))) {
            break;
        }
        c = txt[after];
        if (c == ' ' && txt[after + 1] != '!' && txt[after + 1] != '?' && txt[after + 1] != ';' &&
            txt[after + 1] != ':') {
            return after;
        }
        if (c == '.' && txt[after + 1] != '.') {
            return after;
        }
        if (c == ',') {
            return after;
        }
        if (english && ((c <= 0x7f && !ascii) || (c >= 0x80 && ascii))) {
            if (txt[after] == '~') {
                if (after > 0 && txt[after - 1] == '~') {
                    return after - 1;
                }
            } else if (after > 0 && txt[after - 1] == '~' && after > 1 && txt[after - 2] != '~') {
                after--;
            }
            return after;
        }
    }
    if (txt[before] == '~') {
        if (before < 1) {
            return before;
        }
        if (txt[before - 1] != '~') {
            return before;
        }
        return before - 1;
    }
    if (before < 1) {
        return before;
    }
    if (txt[before - 1] != '~') {
        return before;
    }
    if (before < 2) {
        return before;
    }
    if (txt[before - 2] == '~') {
        return before;
    }
    return before - 1;
}

// FUNCTION: BIONICLE 0x4c4a30
void SmartTextEx(unsigned char *txt, float x, float y, float z, float scalex, float scaley, float scalez, int align, unsigned char r, unsigned char g, unsigned char b, float maxwidth, int maxlines, MESSAGEBOX *messagebox, int dummy, int alpha) {
    float width;
    float height;
    int i;
    int splits;
    unsigned char array[8][512];
    unsigned char tstr[512];
    int len;
    int ulen;
    float newy;
    float newscalex;
    float longestwidth;
    int newlines;
    int longestline;
    NUWCHAR wtxt[512];
    int lbreak;
    int rbreak;
    int bitlen;
    int oversize;
    unsigned char c;
    int test_rbreak;

    longestline = -1;
    if (font_loaded == 0 || txt == NULL || *txt == 0 || MenuStopDraw != 0) {
        return;
    }
    Text3DStringEncode(txt, wtxt);
    NuQFntSetScale(CURFONT(), QFONTSCALEX * scalex, QFONTSCALEY * scaley);
    width = NuQFntPrintLenW(CURFONT(), wtxt);
    height = NuQFntHeight(CURFONT());
    if (maxwidth <= 0.0f) {
        maxwidth = DEFAULTMAXSMARTFONTWIDTH;
    }
    newlines = 0;
    i = 0;
    c = txt[0];
    while (c != 0) {
        if (c == '\\') {
            i++;
            if (txt[i] == 'n') {
                newlines++;
            }
        }
        i++;
        while (IS_CONT(txt[i])) {
            i++;
        }
        c = txt[i];
    }
    splits = (int)(width / maxwidth);
    if (width / (float)(splits + 1) > maxwidth * 0.9f) {
        splits++;
    }
    oversize = 0;
    if (maxlines > 8) {
        maxlines = 8;
    }
    if (maxlines > 0) {
        if (splits + 1 > maxlines) {
            splits = maxlines - 1;
            oversize = 1;
        }
    }
    ulen = TextStrLen(txt);
    len = NuStrLen((char *)txt);
    longestwidth = 0.0f;
    if (newlines > 0) {
        rbreak = 0;
        for (i = 0; i <= newlines; i++) {
            if (i == 0) {
                lbreak = 0;
            } else {
                lbreak = rbreak + 3;
            }
            while (txt[lbreak] == ' ') {
                lbreak++;
            }
            rbreak = lbreak;
            while (rbreak < len && (txt[rbreak] != '\\' || txt[rbreak + 1] != 'n')) {
                rbreak++;
            }
            rbreak--;
            bitlen = rbreak - lbreak + 1;
            if (bitlen > 0x1ff) {
                bitlen = 0x1ff;
            }
            NuMemMove(array[i], txt + lbreak, bitlen);
            array[i][bitlen] = 0;
            Text3DStringEncode(array[i], wtxt);
            width = NuQFntPrintLenW(CURFONT(), wtxt);
            if (width > longestwidth) {
                longestline = i;
                longestwidth = width;
            }
        }
        splits = newlines;
    } else {
        if (splits <= 0) {
            longestwidth = width;
        } else if ((align & 10) == 0 || oversize != 0) {
            for (i = 0; i <= splits; i++) {
                if (i == 0) {
                    lbreak = 0;
                } else {
                    lbreak = FindNearestBreak(txt, TextFindStrPos(txt, (ulen / (splits + 1)) * i));
                }
                rbreak = len;
                if (i != splits) {
                    rbreak = FindNearestBreak(txt, TextFindStrPos(txt, (ulen / (splits + 1)) * (i + 1)));
                }
                if (txt[rbreak] != '-' && txt[rbreak] != '.' && txt[rbreak] != ',') {
                    rbreak--;
                }
                while (txt[rbreak] == ' ') {
                    rbreak--;
                }
                for (; txt[lbreak] == ' ' || txt[lbreak] == '.' || txt[lbreak] == ','; lbreak++) {
                }
                bitlen = rbreak - lbreak + 1;
                if (bitlen > 0x1ff) {
                    bitlen = 0x1ff;
                }
                NuMemMove(array[i], txt + lbreak, bitlen);
                array[i][bitlen] = 0;
                Text3DStringEncode(array[i], wtxt);
                width = NuQFntPrintLenW(CURFONT(), wtxt);
                if (width > longestwidth) {
                    longestline = i;
                    longestwidth = width;
                }
            }
        } else {
            rbreak = 0;
            for (i = 0; i <= splits; i++) {
                if (i == 0) {
                    lbreak = 0;
                } else {
                    lbreak = rbreak + 1;
                }
                while (txt[lbreak] == ' ') {
                    lbreak++;
                }
                test_rbreak = lbreak;
                width = 0.0f;
                if (i == splits) {
                    rbreak = len - 1;
                } else {
                    while (rbreak = test_rbreak, width < maxwidth) {
                        test_rbreak = rbreak + 1;
                        while (txt[test_rbreak] == ' ') {
                            test_rbreak++;
                        }
                        if (test_rbreak == len) {
                            break;
                        }
                        test_rbreak = FindNextBreak(txt, test_rbreak);
                        if (txt[test_rbreak] != '-' && txt[test_rbreak] != '.' && txt[test_rbreak] != ',') {
                            test_rbreak--;
                        }
                        while (txt[test_rbreak] == ' ') {
                            test_rbreak--;
                        }
                        bitlen = test_rbreak - lbreak + 1;
                        if (bitlen > 0x1ff) {
                            bitlen = 0x1ff;
                        }
                        NuMemMove(tstr, txt + lbreak, bitlen);
                        tstr[bitlen] = 0;
                        Text3DStringEncode(tstr, wtxt);
                        width = NuQFntPrintLenW(CURFONT(), wtxt);
                    }
                }
                bitlen = rbreak - lbreak + 1;
                if (bitlen > 0x1ff) {
                    bitlen = 0x1ff;
                }
                NuMemMove(array[i], txt + lbreak, bitlen);
                array[i][bitlen] = 0;
                Text3DStringEncode(array[i], wtxt);
                width = NuQFntPrintLenW(CURFONT(), wtxt);
                if (width > longestwidth) {
                    longestline = i;
                    longestwidth = width;
                }
            }
        }
    }
    if (array[splits][0] == 0) {
        splits--;
    }
    smarttextex_longestwidth = longestwidth;
    if (longestwidth <= maxwidth) {
        newscalex = scalex;
    } else {
        smarttextex_longestwidth = maxwidth;
        newscalex = (maxwidth / longestwidth) * scalex;
    }
    if (messagebox != NULL) {
        NuQFntSetScale(CURFONT(), newscalex, scaley);
        width = longestwidth;
        if (longestline >= 0) {
            Text3DStringEncode(array[longestline], wtxt);
            width = NuQFntPrintLenW(CURFONT(), wtxt);
        }
        messagebox->pos.x = x;
        messagebox->pos.y = y;
        messagebox->width = width;
        messagebox->height = (float)(splits + 1) * height * -1.0f;
    }
    followon_line = 0;
    if (dummy == 0) {
        if (splits <= 0) {
            Text3DEx(txt, x, y, z, newscalex, scaley, scalez, align, r, g, b, alpha);
        } else {
            for (i = 0; i <= splits; i++) {
                if ((align & 1) == 0) {
                    if ((align & 4) == 0) {
                        newy = (float)i * height + (y - (float)splits * height * 0.5f);
                    } else {
                        newy = (float)i * height + (y - (float)splits * height);
                    }
                } else {
                    newy = (float)i * height + y;
                }
                if (i != 0) {
                    followon_line = 1;
                }
                Text3DEx(array[i], x, newy, z, newscalex, scaley, scalez, align, r, g, b, alpha);
            }
        }
    }
    followon_line = 0;
}

// FUNCTION: BIONICLE 0x4c5340
void SmartTextEx2(unsigned char *txt, float x, float y, float z, float scalex, float scaley, float scalez, int align, unsigned char r, unsigned char g, unsigned char b, float maxwidth, int maxlines, MESSAGEBOX *messagebox, int dummy, int alpha) {
    NUQFNT *oldFont;

    if (QFont2DLower != NULL) {
        oldFont = QFont2D;
        SmartTextFont = QFont2DLower;
        SmartTextEx(txt, x, y, z, scalex, scaley, scalez, align, r, g, b, maxwidth, maxlines, messagebox, dummy, alpha);
        SmartTextFont = oldFont;
    }
}

// FUNCTION: BIONICLE 0x4c53c0
void SmartTextSetFont(void *font) {
    SmartTextFont = font;
    font_loaded = 1;
}

// FUNCTION: BIONICLE 0x4c53e0
void SetGameFont(void *font) {
    QFont2D = font;
    font_loaded = 1;
}

// FUNCTION: BIONICLE 0x4c5400
void SetQFont2D(void) {
    NuQFntSetCoordinateSystem(NUQFNT_CSMODE_NORMALISED);
    NuQFntSet(QFont2D);
    NuQFntSetSpaceWidth(QFont2D, 12.0f);
}

/* Narrows the 2D text for a 16:9 display. */
// FUNCTION: BIONICLE 0x4c5430
void SmartTextSetWidescreen(int enabled) {
    if (enabled) {
        QFONTSCALEX = 0.75f;
    } else {
        QFONTSCALEX = 1.0f;
    }
}
