/* game.cpp: the half of the plugin host that touches the game (host.h): what bh.game reads, what
 * bh.render2d draws, what bh.creature reads and writes, and the pads for the input filter. Compiled
 * with the game's flags and include path, in the port builds only (BH_PLUGINS=ON; tools/build.py skips
 * src/plugin/). Main thread only. */
#include "lev.h"
#include "gamesys.h"
#include "creature.h"
#include "player.h"
#include "shootable.h"

extern "C" {
#include <string.h>
#include "nuqfnt.h"
#include "nurndr.h"
#include "numtl.h"
#include "nupad.h"
}

#include "host.h"

extern float FRAMETIME;
extern char *DAT_006509e8; /* CURLEV */
extern FPSPlayer *DAT_00652cbc; /* the player */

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

/* ---- bh.creature: a Creature * as the host keeps it (void *) ---- */

/* The pool slot (Creature::m_id: the block index, 0x2f for the player), or -1. */
int bhg_creature_slot(void *cr) {
    unsigned int id;

    if (cr == NULL) {
        return -1;
    }
    id = ((Creature *)cr)->m_id;
    return id < BHG_CREATURE_SLOTS ? (int)id : -1;
}

/* The player's Creature (FPSPlayer's Creature base at +0x10), or NULL. */
void *bhg_player(void) {
    return DAT_00652cbc != NULL ? (void *)static_cast<Creature *>(DAT_00652cbc) : NULL;
}

void bhg_creature_position(void *cr, float *xyz) {
    VuVec &p = ((Creature *)cr)->GetPos();

    xyz[0] = p.x;
    xyz[1] = p.y;
    xyz[2] = p.z;
}

/* The player's health is FPSPlayer::PlayerHealth (GenericDamage reads it the same way). */
int bhg_creature_health(void *cr) {
    Creature *c = (Creature *)cr;

    if (c->m_IsPlayer != 0 && DAT_00652cbc != NULL && c == static_cast<Creature *>(DAT_00652cbc)) {
        return (int)DAT_00652cbc->PlayerHealth;
    }
    return c->Health;
}

int bhg_creature_max_health(void *cr) {
    return ((Creature *)cr)->MaxHealth;
}

/* Clamped to 1..MaxHealth: setting health never kills (dying is GenericDamage's business). The player's
 * through SetHealth with flags 1, which stores it with no hit effects. */
void bhg_creature_set_health(void *cr, int health) {
    Creature *c = (Creature *)cr;
    int max = c->MaxHealth;

    if (max > 0 && health > max) {
        health = max;
    }
    if (health < 1) {
        health = 1;
    }
    if (c->m_IsPlayer != 0 && DAT_00652cbc != NULL && c == static_cast<Creature *>(DAT_00652cbc)) {
        DAT_00652cbc->SetHealth((float)health, 1);
    } else {
        c->Health = health;
    }
}

const char *bhg_creature_name(void *cr) {
    Creature *c = (Creature *)cr;

    return c->cdata != NULL ? c->cdata->name : NULL;
}

/* What a hit's TargetInfo says it belongs to (DamageFnDataParent: the Creature for a creature's target,
 * GenericDamage's LastHitBy). The host checks it against the creatures it knows. */
void *bhg_target_owner(void *target) {
    return target != NULL ? ((TargetInfo *)target)->DamageFnDataParent : NULL;
}

/* ---- the input filter: NUPAD *jpad[2] ---- */

void bhg_pad_get(void *pads, int i, bh_pad *out) {
    NUPAD *p = ((NUPAD **)pads)[i];

    if (p == NULL) {
        memset(out, 0, sizeof *out);
        out->lx = out->ly = out->rx = out->ry = 0x80;
        return;
    }
    out->valid = p->valid != 0;
    out->buttons = p->paddata;
    out->pressed = p->paddata_db;
    out->released = p->paddata_dbr;
    out->lx = p->l_alg_x;
    out->ly = p->l_alg_y;
    out->rx = p->r_alg_x;
    out->ry = p->r_alg_y;
}

/* One stick's derived values, as NuPadProcessReadData computes them from the bytes (nupad.c). */
static void stick(unsigned char ax, unsigned char ay, int *dx, int *dy, float *nx, float *ny, float ddx, float ddy) {
    *dx = ax - 0x80;
    *dy = 0x80 - ay;
    *nx = *dx / 128.0f;
    *ny = *dy / 128.0f;
    if (*nx > 0.0f) *nx = *nx - ddx > 0.0f ? *nx - ddx : 0.0f;
    if (*nx < 0.0f) *nx = *nx + ddx < 0.0f ? *nx + ddx : 0.0f;
    if (*ny > 0.0f) *ny = *ny - ddy > 0.0f ? *ny - ddy : 0.0f;
    if (*ny < 0.0f) *ny = *ny + ddy < 0.0f ? *ny + ddy : 0.0f;
}

/* Writes back what the filter chain changed: buttons and their edges as given, and a stick's derived
 * values only if its bytes changed (so a pad nobody touched keeps every bit the game read). */
void bhg_pad_set(void *pads, int i, const bh_pad *in) {
    NUPAD *p = ((NUPAD **)pads)[i];

    if (p == NULL) {
        return;
    }
    p->paddata = in->buttons;
    p->oldpaddata = in->buttons; /* as NuPadProcessReadData leaves it */
    p->paddata_db = in->pressed;
    p->paddata_dbr = in->released;
    if (in->lx != p->l_alg_x || in->ly != p->l_alg_y) {
        p->l_alg_x = in->lx;
        p->l_alg_y = in->ly;
        stick(in->lx, in->ly, &p->ldx, &p->ldy, &p->l_nx, &p->l_ny, p->l_dx, p->l_dy);
    }
    if (in->rx != p->r_alg_x || in->ry != p->r_alg_y) {
        p->r_alg_x = in->rx;
        p->r_alg_y = in->ry;
        stick(in->rx, in->ry, &p->rdx, &p->rdy, &p->r_nx, &p->r_ny, p->r_dx, p->r_dy);
    }
}
