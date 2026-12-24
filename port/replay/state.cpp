/* state.cpp: the replay harness's half that reads the game (docs/replay.md): each frame's state line, and the
 * seed for the game's generators. Compiled with the game's flags and include path, in the port builds only
 * (CMake option BH_REPLAY; tools/build.py never compiles port/). Main thread only.
 *
 * bh_replay_state only reads: no game function is called that changes anything (GetPos is an inline accessor,
 * GetName a virtual getter), so a frame with the state line is the same frame without it. */
extern "C" {
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nurand.h"
}

#include "lev.h"
#include "gamesys.h"
#include "creaturemgr.h"
#include "player.h"
#include "gui/guimaker/guimaker.h"

#if defined(_WIN32)
#define snprintf _snprintf
#endif

extern float FRAMETIME;
extern char *DAT_006509e8; /* CURLEV */
extern FPSPlayer *DAT_00652cbc; /* the player */
extern GUIMaker *theGuiMaker;

extern "C" {
/* Read-only views of the generators' static state (each file's own, under BH_REPLAY). */
int *bh_replay_qrand_seed(void);        /* gamesys.cpp: qrand */
NURAND *bh_replay_nurand(void);         /* nurand.c: NuRand(NULL) */
unsigned int *bh_replay_debris_seed(void); /* debris.c */
void bh_replay_boot(void);              /* replay.c */
void bh_replay_state(char *out, int cap);
void bh_replay_gui_names(char *out, int cap);
void bh_replay_seed_generators(unsigned int seed);
}

/* Before main: the mode, and multithreaded = 0 before the game reads it. */
static int bh_replay_booted = (bh_replay_boot(), 1);

/* FNV-1a, 32 bits. */
struct Fnv {
    unsigned int h;
    Fnv() : h(2166136261u) {}
    void bytes(const void *p, unsigned int n) {
        const unsigned char *b = (const unsigned char *)p;
        while (n-- != 0) {
            h = (h ^ *b++) * 16777619u;
        }
    }
    void u32(unsigned int v) { bytes(&v, 4); }
    void f32(float v) { bytes(&v, 4); }
    void str(const char *s) {
        if (s != NULL) {
            bytes(s, (unsigned int)strlen(s));
        }
        u32(0xffffffffu);
    }
};

static unsigned int bits(float f) {
    unsigned int u;

    memcpy(&u, &f, 4);
    return u;
}

/* "<hash> lvl=.. lt=.. rnd=.. p=x,y,z hp=.. cr=N:.. gui=N:.. ft=..": the hash covers the fields after it; each
 * field is there too (hex bit patterns), so a difference says what differs. */
void bh_replay_state(char *out, int cap) {
    Fnv all, lvl, cr, gui;
    leveldata_s *lev = (leveldata_s *)DAT_006509e8;
    FPSPlayer *pl = DAT_00652cbc;
    Creature *c;
    unsigned int px = 0, py = 0, pz = 0, hp = 0, rnd[6], ncr = 0, ngui = 0;
    int i;

    lvl.str(lev != NULL ? lev->Name : NULL);
    if (pl != NULL) {
        VuVec &pos = static_cast<Creature *>(pl)->GetPos();
        px = bits(pos.x);
        py = bits(pos.y);
        pz = bits(pos.z);
        hp = bits(pl->PlayerHealth);
    }
    if (theCreatureManager != NULL) {
        for (c = theCreatureManager->m_Creatures.head; c != NULL && ncr < 256; c = c->next) {
            VuVec &pos = c->GetPos();
            cr.u32(c->m_id);
            cr.f32(pos.x);
            cr.f32(pos.y);
            cr.f32(pos.z);
            cr.u32(c->Health);
            ncr++;
        }
    }
    if (theGuiMaker != NULL) {
        ngui = theGuiMaker->m_ActiveWindowCount;
        for (i = 0; i < ngui && i < 32; i++) {
            GUIWindow *w = theGuiMaker->m_ActiveWindowList[i];
            gui.str(w != NULL ? w->name_gui : NULL);
            gui.u32(w != NULL ? (unsigned int)w->state : 0);
        }
        gui.str(theGuiMaker->m_CurSelWindow != NULL ? theGuiMaker->m_CurSelWindow->name_gui : NULL);
    }
    rnd[0] = fseed;
    rnd[1] = (unsigned int)*bh_replay_qrand_seed();
    rnd[2] = (unsigned int)bh_replay_nurand()->idum;
    rnd[3] = (unsigned int)NuWindQS;
    rnd[4] = *bh_replay_debris_seed();
    rnd[5] = Game.EssentialRandSeed;
    all.u32(lvl.h);
    all.f32(Game.LevelTime);
    all.bytes(rnd, sizeof(rnd));
    all.u32(px);
    all.u32(py);
    all.u32(pz);
    all.u32(hp);
    all.u32(ncr);
    all.u32(cr.h);
    all.u32(ngui);
    all.u32(gui.h);
    all.f32(FRAMETIME);
    snprintf(out, cap,
             "%08x lvl=%08x lt=%08x rnd=%08x,%04x,%08x,%04x,%08x,%08x p=%08x,%08x,%08x hp=%08x cr=%u:%08x gui=%u:%08x "
             "ft=%08x",
             all.h, lvl.h, bits(Game.LevelTime), rnd[0], rnd[1], rnd[2], rnd[3], rnd[4], rnd[5], px, py, pz, hp, ncr,
             cr.h, ngui, gui.h, bits(FRAMETIME));
    out[cap - 1] = '\0';
}

static void append(char *out, int cap, int *n, const char *s) {
    while (*s != '\0' && *n < cap - 1) {
        out[(*n)++] = *s++;
    }
    out[*n] = '\0';
}

/* What the gui field's hash covers, readable: "name:state ... sel=name" (BH_REPLAY_GUI's log lines). */
void bh_replay_gui_names(char *out, int cap) {
    char num[16];
    int n = 0;
    int i;

    out[0] = '\0';
    if (theGuiMaker == NULL) {
        return;
    }
    for (i = 0; i < theGuiMaker->m_ActiveWindowCount && i < 32; i++) {
        GUIWindow *w = theGuiMaker->m_ActiveWindowList[i];

        append(out, cap, &n, i != 0 ? " " : "");
        append(out, cap, &n, w != NULL && w->name_gui != NULL ? w->name_gui : "?");
        snprintf(num, sizeof(num), ":%d", w != NULL ? (int)w->state : 0);
        num[sizeof(num) - 1] = '\0';
        append(out, cap, &n, num);
    }
    append(out, cap, &n, " sel=");
    append(out, cap, &n, theGuiMaker->m_CurSelWindow != NULL && theGuiMaker->m_CurSelWindow->name_gui != NULL
                             ? theGuiMaker->m_CurSelWindow->name_gui
                             : "-");
}

/* BH_REPLAY_SEED (nonzero), at start: the generators GameSystem::Reset doesn't put back are seeded from it, and
 * the others too until the first Reset (which sets each to its constant: the game's own replays are seeded so). */
void bh_replay_seed_generators(unsigned int seed) {
    fseed = seed;
    *bh_replay_qrand_seed() = (int)(seed & 0xffff);
    NuRandSetSeed(NULL, (int)seed);
    NuWindQS = (int)(seed & 0xffff);
    *bh_replay_debris_seed() = seed;
    srand(seed);
}
