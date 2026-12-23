/* game.cpp: the half of the plugin host that touches the game (host.h): what bh.game reads and what
 * bh.render2d draws. Compiled with the game's flags and include path, in the port builds only
 * (BH_PLUGINS=ON; tools/build.py skips src/plugin/). Main thread only. */
#include "lev.h"
#include "gamesys.h"

extern "C" {
#include <string.h>
#include "nuqfnt.h"
#include "nurndr.h"
#include "numtl.h"
}

#include "host.h"

extern float FRAMETIME;
extern char *DAT_006509e8; /* CURLEV */

float bhg_frame_time(void) {
    return FRAMETIME;
}

int bhg_paused(void) {
    return Game.Paused() != 0;
}

unsigned int bhg_level_name(char *buf, unsigned int cap) {
    const char *name;
    unsigned int len;

    if (DAT_006509e8 == NULL || (name = ((leveldata_s *)DAT_006509e8)->Name) == NULL) {
        return 0;
    }
    len = (unsigned int)strlen(name);
    memcpy(buf, name, len < cap ? len : cap);
    return len;
}

/* The rectangles' material: untextured, blended as main.cpp's player tint (InitSpecialMaterials). Made
 * once at game_ready, and only when some plugin is loaded: it takes a slot of the material store, which
 * the game without plugins never gives up. */
static NUMTL *rect_mtl;

void bhg_game_ready(void) {
    NUMTL *mtl;

    if (rect_mtl != NULL) {
        return;
    }
    mtl = NuMtlCreate(1);
    if (mtl == NULL) {
        bh_host_logf("host: no material for bh.render2d rect (the store is full): rect draws nothing");
        return;
    }
    mtl->tid = 0;
    mtl->diffuse.r = 1.0f;
    mtl->diffuse.g = 1.0f;
    mtl->diffuse.b = 1.0f;
    mtl->alpha = 1.0f;
    *(unsigned int *)&mtl->attrib = (*(unsigned int *)&mtl->attrib & 0xfffef531) | 0x2c501;
    NuMtlUpdate(mtl);
    rect_mtl = mtl;
}

/* The system font's state, which the game's own debug text sets as it likes: saved around each
 * render_2d dispatch so that plugins neither see nor leave changes. */
static unsigned int saved_abgr;
static float saved_sx, saved_sy, saved_icgap, saved_space;
static int font_ok;

void bhg_render_begin(void) {
    VUFNT *f = (VUFNT *)system_qfont;

    font_ok = f != NULL && f->abgr != NULL && f->scale_x != NULL && f->scale_y != NULL;
    if (font_ok) {
        saved_abgr = *f->abgr;
        saved_sx = *f->scale_x;
        saved_sy = *f->scale_y;
        saved_icgap = f->icgap;
        saved_space = nuqfnt_space_width;
        /* The spacing NuQFntInit gives the system font, and its own space width. */
        f->icgap = 1.0f;
        nuqfnt_space_width = 0.0f;
    }
    NuQFntPushCoordinateSystem(NUQFNT_CSMODE_PIXEL);
    NuRndrPushCoordMode(0); /* the field scaled to the viewport, whatever the game left */
}

void bhg_render_end(void) {
    VUFNT *f = (VUFNT *)system_qfont;

    NuRndrPopCoordMode();
    NuQFntPopCoordinateSystem();
    if (font_ok) {
        *f->abgr = saved_abgr;
        *f->scale_x = saved_sx;
        *f->scale_y = saved_sy;
        f->icgap = saved_icgap;
        nuqfnt_space_width = saved_space;
    }
}

/* 0xRRGGBBAA to the engine's colour (a PS2 ABGR word; NURNDR_D3DCOLOUR turns it into D3D's ARGB). */
static unsigned int to_abgr(unsigned int rgba) {
    return ((rgba & 0xff) << 24) | (((rgba >> 8) & 0xff) << 16) | (((rgba >> 16) & 0xff) << 8) | (rgba >> 24);
}

/* Plugins draw on a 640x480 screen, origin top left. The engine's 2D units are the PS2's field, PS2_VREZ_W
 * x PS2_VREZ_H (640x224), which coordinate mode 0 scales to the viewport. Coordinates are clamped first so
 * that no float overflows an int. */
static float clampf(int v) {
    return v < -8192 ? -8192.0f : v > 8192 ? 8192.0f : (float)v;
}

static int round_int(float v) {
    return v < 0.0f ? -(int)(0.5f - v) : (int)(v + 0.5f);
}

/* x, y: the top left of the line. In the pixel coordinate system NuQFntMoveRS puts a pixel x at x + 1 on
 * the field and a pixel y at y / 2 + 1 less the font's baseline (the line's top): so the field's top line,
 * y * PS2_VREZ_H / 480, goes back through that with the baseline added. NuQFntSetScale(1, 1) is the
 * font's own size. */
void bhg_text(int x, int y, unsigned int rgba, const char *text) {
    VUFNT *f = (VUFNT *)system_qfont;
    float top;

    if (!font_ok) {
        return;
    }
    NuQFntSetColour(system_qfont, to_abgr(rgba));
    NuQFntSetScale(system_qfont, 1.0f, 1.0f);
    top = clampf(y) * (float)PS2_VREZ_H / 480.0f;
    NuQFntPrintEx(system_qfont, round_int(clampf(x) * (float)PS2_VREZ_W / 640.0f - 1.0f),
                  round_int(2.0f * (top + *f->scale_y * f->baseline - 1.0f)), 0, (char *)"%s", text);
}

/* NuRndrRect2di takes the field in 12.4 fixed point. */
void bhg_rect(int x, int y, int w, int h, unsigned int rgba) {
    float sx = (float)PS2_VREZ_W * 16.0f / 640.0f, sy = (float)PS2_VREZ_H * 16.0f / 480.0f;
    int x0, y0;

    if (rect_mtl == NULL || w <= 0 || h <= 0) {
        return;
    }
    x0 = round_int(clampf(x) * sx);
    y0 = round_int(clampf(y) * sy);
    NuRndrRect2di(x0, y0, round_int((clampf(x) + clampf(w)) * sx) - x0, round_int((clampf(y) + clampf(h)) * sy) - y0,
                  (NUCOLOUR32)to_abgr(rgba), rect_mtl);
}
