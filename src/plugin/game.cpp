/* game.cpp: the half of the plugin host that touches the game (host.h): what bh.game reads, what
 * bh.render2d draws, what bh.creature reads and writes, and the pads for the input filter. Compiled
 * with the game's flags and include path, in the port builds only (BH_PLUGINS=ON; tools/build.py skips
 * src/plugin/). Main thread only. */
#include "lev.h"
#include "gamesys.h"
#include "creature.h"
#include "player.h"
#include "shootable.h"
#include "levelmgr.h"
#include "creaturemgr.h"
#include "gui/guimaker/guimaker.h"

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
extern LevelManager *DAT_006517c0; /* the level manager */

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

/* ---- bh.level: the level's named things (ABI 0.3) ---- */

void *bhg_find_named_creature(const char *name) {
    if (theCreatureManager == NULL) {
        return NULL;
    }
    return theCreatureManager->FindNamedCreature((char *)name);
}

int bhg_shootable_count(void) {
    return DAT_006517c0 != NULL && DAT_006517c0->ShootableData != NULL ? DAT_006517c0->NumShootable : 0;
}

/* The table index of a SHOOTABLE, or -1. */
int bhg_shootable_index(void *shootable) {
    int n = bhg_shootable_count();
    SHOOTABLE *s = (SHOOTABLE *)shootable;

    if (s == NULL || n <= 0 || s < DAT_006517c0->ShootableData || s >= DAT_006517c0->ShootableData + n) {
        return -1;
    }
    return (int)(s - DAT_006517c0->ShootableData);
}

int bhg_find_shootable(const char *name) {
    SHOOTABLE *s;

    if (bhg_shootable_count() <= 0) {
        return -1;
    }
    s = DAT_006517c0->FindShootableByName((char *)name);
    return bhg_shootable_index(s);
}

const char *bhg_shootable_name(int i) {
    return DAT_006517c0->ShootableData[i].Name;
}

void bhg_shootable_position(int i, float *xyz) {
    SHOOTABLE *s = &DAT_006517c0->ShootableData[i];

    xyz[0] = s->Mtx.m[3][0];
    xyz[1] = s->Mtx.m[3][1];
    xyz[2] = s->Mtx.m[3][2];
}

void bhg_shootable_state(int i, int *hits, int *active, int *triggered, int *room) {
    SHOOTABLE *s = &DAT_006517c0->ShootableData[i];

    *hits = s->Hits;
    *active = s->Active != 0;
    *triggered = s->Triggered != 0;
    *room = s->RoomId;
}

/* A puzzle by name: 0 if the level has none of that name. */
int bhg_puzzle_state(const char *name, int *progress, int *segments, int *complete, int *room) {
    PUZZLE *p;

    if (DAT_006517c0 == NULL || DAT_006509e8 == NULL) {
        return 0;
    }
    p = DAT_006517c0->FindPuzzleByName((char *)name);
    if (p == NULL) {
        return 0;
    }
    *progress = p->Progress;
    *segments = p->NumSegments;
    *complete = p->Complete != 0;
    *room = p->RoomId;
    return 1;
}

/* ---- bh.gui: plugins' GUI actions and queries (ABI 0.3) ----
 *
 * The game calls an action as fn(caller, param) and a query as fn(caller, destination, param): neither
 * says which action or query it is, so each plugin entry gets its own trampoline, BHG_GUI_MAX of each.
 * Their GUIAction and GUIQuery objects live here, not in the GUI's pools (docs/plugins.md 3.7): their
 * names are the host's strings (SetName would take them from BigBuffer). They are appended to the game's
 * lists after its own, which the GUI never clears. */

static GUIAction gui_actions[BHG_GUI_MAX];
static GUIQuery gui_queries[BHG_GUI_MAX];
static NUWCHAR gui_wtext[BHG_GUI_MAX][BHG_GUI_TEXT];

/* What the parser made of an action's parameter (GuiParser.cpp, fnGUIWindowAction and GUIWindowOnEvent): a
 * number; a window or an icon by name; else, for a button, a string it allocated, and for an event, a
 * string-table entry (wide, or NULL). */
static int gui_param(GUIWindow *caller, GUIAction *a, GUINamed *param, int *ival, const char **text,
                     const NUWCHAR **wtext) {
    int i, b;

    *ival = 0;
    *text = NULL;
    *wtext = NULL;
    if (param == NULL) {
        return BH_GUIP_NONE;
    }
    /* A number: the parser stores NuAToI's value in the pointer (GuiParser.cpp), sign-extended through
     * bh_intptr_t; no window, icon or string lives in the lowest or the highest 64 KB, so -65536..65535 are
     * numbers. The whole pointer is compared: on x86_64 a window's address can have low 32 bits that look
     * like a number. */
    if ((bh_uintptr_t)param + 0x10000u < 0x20000u) {
        *ival = (int)(bh_intptr_t)param;
        return BH_GUIP_INT;
    }
    if (caller != NULL && *(void **)param == *(void **)caller) { /* a GUIWindow's vtable */
        *text = param->name_gui;
        return BH_GUIP_WINDOW;
    }
    if (theGuiMaker != NULL) {
        for (b = 0; b < theGuiMaker->m_DataBankCount; b++) {
            for (GUINamed *n = theGuiMaker->m_DataBank[b].icons.head; n != NULL; n = n->next) {
                if (n == param) {
                    *text = n->name_gui;
                    return BH_GUIP_ICON;
                }
            }
        }
    }
    if (caller != NULL && caller->bolt_on_button != NULL) {
        for (i = 0; i < 3; i++) {
            if (caller->bolt_on_button->action[i] == a && caller->bolt_on_button->params[i] == param) {
                *text = (const char *)param;
                return BH_GUIP_TEXT;
            }
        }
    }
    *wtext = (const NUWCHAR *)param;
    return BH_GUIP_TEXT;
}

static void gui_action(int index, GUIWindow *caller, GUINamed *param) {
    const char *text;
    const NUWCHAR *wtext;
    char narrow[BHG_GUI_TEXT];
    int ival, kind;

    kind = gui_param(caller, &gui_actions[index], param, &ival, &text, &wtext);
    if (wtext != NULL) {
        int n;
        for (n = 0; n + 1 < BHG_GUI_TEXT && wtext[n] != 0; n++) {
            narrow[n] = wtext[n] >= 0x20 && wtext[n] < 0x7f ? (char)wtext[n] : '?';
        }
        narrow[n] = '\0';
        text = narrow;
    }
    bh_gui_call_action(index, caller != NULL ? caller->name_gui : NULL, kind, ival, text);
}

/* The query's use: the caller's interaction slot that holds it says what the script asked for. */
static void gui_query(int index, GUIWindow *caller, void *destination, int param) {
    int i, type = (int)BH_GUIQ_OTHER, ival = 0;
    float fval = 0.0f;
    char text[BHG_GUI_TEXT];
    unsigned int len = 0;

    if (caller != NULL && caller->bolt_on_interaction != NULL) {
        for (i = 0; i < 3; i++) {
            if (caller->bolt_on_interaction->query[i] == &gui_queries[index]) {
                type = caller->bolt_on_interaction->querytype[i];
                break;
            }
        }
    }
    if (type != Q_TEXT && type != Q_STATE && !(type >= Q_POSX && type <= Q_ANGLE)) {
        type = (int)BH_GUIQ_OTHER;
    }
    if (!bh_gui_call_query(index, caller != NULL ? caller->name_gui : NULL, type, param, &ival, &fval, text,
                           sizeof text, &len)) {
        return; /* not answered: the window keeps what it had */
    }
    if (type == Q_TEXT) {
        NUWCHAR *w = gui_wtext[index];
        unsigned int n;
        for (n = 0; n < len && n + 1 < BHG_GUI_TEXT; n++) {
            w[n] = (unsigned char)text[n];
        }
        w[n] = 0;
        *(NUWCHAR **)destination = w;
    } else if (type == Q_STATE) {
        *(int *)destination = ival;
    } else if (type != (int)BH_GUIQ_OTHER) {
        *(float *)destination = fval;
    }
}

template <int N> static void act_t(GUIWindow *c, GUINamed *p) {
    gui_action(N, c, p);
}
template <int N> static void qry_t(GUIWindow *c, void *d, int p) {
    gui_query(N, c, d, p);
}
typedef char bhg_gui_max_check[BHG_GUI_MAX == 64 ? 1 : -1];
static GUIACTIONFN *const act_fns[BHG_GUI_MAX] = {
    act_t<0>, act_t<1>, act_t<2>, act_t<3>, act_t<4>, act_t<5>, act_t<6>, act_t<7>, act_t<8>, act_t<9>, act_t<10>,
    act_t<11>, act_t<12>, act_t<13>, act_t<14>, act_t<15>, act_t<16>, act_t<17>, act_t<18>, act_t<19>, act_t<20>,
    act_t<21>, act_t<22>, act_t<23>, act_t<24>, act_t<25>, act_t<26>, act_t<27>, act_t<28>, act_t<29>, act_t<30>,
    act_t<31>, act_t<32>, act_t<33>, act_t<34>, act_t<35>, act_t<36>, act_t<37>, act_t<38>, act_t<39>, act_t<40>,
    act_t<41>, act_t<42>, act_t<43>, act_t<44>, act_t<45>, act_t<46>, act_t<47>, act_t<48>, act_t<49>, act_t<50>,
    act_t<51>, act_t<52>, act_t<53>, act_t<54>, act_t<55>, act_t<56>, act_t<57>, act_t<58>, act_t<59>, act_t<60>,
    act_t<61>, act_t<62>, act_t<63>
};
static GUIQUERYFN *const qry_fns[BHG_GUI_MAX] = {
    qry_t<0>, qry_t<1>, qry_t<2>, qry_t<3>, qry_t<4>, qry_t<5>, qry_t<6>, qry_t<7>, qry_t<8>, qry_t<9>, qry_t<10>,
    qry_t<11>, qry_t<12>, qry_t<13>, qry_t<14>, qry_t<15>, qry_t<16>, qry_t<17>, qry_t<18>, qry_t<19>, qry_t<20>,
    qry_t<21>, qry_t<22>, qry_t<23>, qry_t<24>, qry_t<25>, qry_t<26>, qry_t<27>, qry_t<28>, qry_t<29>, qry_t<30>,
    qry_t<31>, qry_t<32>, qry_t<33>, qry_t<34>, qry_t<35>, qry_t<36>, qry_t<37>, qry_t<38>, qry_t<39>, qry_t<40>,
    qry_t<41>, qry_t<42>, qry_t<43>, qry_t<44>, qry_t<45>, qry_t<46>, qry_t<47>, qry_t<48>, qry_t<49>, qry_t<50>,
    qry_t<51>, qry_t<52>, qry_t<53>, qry_t<54>, qry_t<55>, qry_t<56>, qry_t<57>, qry_t<58>, qry_t<59>, qry_t<60>,
    qry_t<61>, qry_t<62>, qry_t<63>
};

/* Adds a plugin's action (query = 0) or query to the game's list under lname (lower case, kept by the host
 * until exit). Returns 0 if the game already has the name. */
int bhg_gui_add(int query, int index, char *lname) {
    GUINamed *n;

    if (theGuiMaker == NULL || index < 0 || index >= BHG_GUI_MAX) {
        return -1;
    }
    if ((query ? theGuiMaker->queries.Find(lname) : theGuiMaker->actions.Find(lname)) != NULL) {
        return 0;
    }
    if (query) {
        gui_queries[index].fn = qry_fns[index];
        n = &gui_queries[index];
        n->name_gui = lname;
        theGuiMaker->queries.Append(n);
    } else {
        gui_actions[index].fn = act_fns[index];
        n = &gui_actions[index];
        n->name_gui = lname;
        theGuiMaker->actions.Append(n);
    }
    return 1;
}

