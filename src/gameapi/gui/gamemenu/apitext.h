#ifndef APITEXT_H
#define APITEXT_H

#include "nuvec.h"
#include "nuqfnt.h"

/* PS2: gameapi/gui/gamemenu/apitext.c. The game's text drawing over the engine's quick
 * fonts: UTF-8 text with "~" colour codes and "[L]"/"[R]" button icons, optionally
 * wrapped to a width. */

typedef struct MESSAGEBOX_s {
    int id;
    NUVEC pos;
    float width;
    float height;
    int init;
} MESSAGEBOX;

extern NUQFNT *QFont2D;
extern NUQFNT *QFont2DLower;
extern NUQFNT *SmartTextFont;

int TextStrLen(unsigned char *txtin);
int TextFindStrPos(unsigned char *txtin, int pos);
void Text3DStringEncode(unsigned char *txtin, NUWCHAR *txtout);
void TextDecode(unsigned char *txtin, unsigned char *txtout);
void Text3DEx(unsigned char *txtin, float x, float y, float z, float scalex, float scaley, float scalez,
              int align, unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void Text3DEx2(unsigned char *txtin, float x, float y, float z, float scalex, float scaley, float scalez,
               int align, unsigned char r, unsigned char g, unsigned char b, unsigned char a);
int FindNextBreak(unsigned char *txt, int start);
int FindNearestBreak(unsigned char *txt, int start);
void SmartTextEx(unsigned char *txt, float x, float y, float z, float scalex, float scaley, float scalez,
                 int align, unsigned char r, unsigned char g, unsigned char b, float maxwidth,
                 int maxlines, MESSAGEBOX *messagebox, int dummy, int alpha);
void SmartTextEx2(unsigned char *txt, float x, float y, float z, float scalex, float scaley, float scalez,
                  int align, unsigned char r, unsigned char g, unsigned char b, float maxwidth,
                  int maxlines, MESSAGEBOX *messagebox, int dummy, int alpha);
void SmartTextSetFont(void *font);
void SetGameFont(void *font);
void SetQFont2D(void);
void SmartTextSetWidescreen(int enabled);

#endif
