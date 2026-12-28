/* state.cpp: the replay harness's half that reads the game (docs/replay.md): each frame's state line, and the
 * seed for the game's generators. Compiled with the game's flags and include path, in the port builds only
 * (CMake option BH_REPLAY; tools/build.py never compiles port/). Main thread only.
 *
 * bh_replay_state only reads: no game function is called that changes anything (GetPos is an inline accessor,
 * GetName a virtual getter), so a frame with the state line is the same frame without it. */
extern "C" {
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nurand.h"
#include "nuvec.h"
#include "nutrig.h"
#include "gamelib/audio.h"
extern int fake_seeking; /* audio.c */
}

#include "lev.h"
#include "gamesys.h"
#include "creaturemgr.h"
#include "player.h"
#include "gui/guimaker/guimaker.h"
#include "target.h"
#include "help.h"
#include "levelmgr.h"
#include "cutscn.h"

#if defined(_WIN32)
#define snprintf _snprintf
#endif

extern float FRAMETIME;
extern char *DAT_006509e8; /* CURLEV */
extern FPSPlayer *DAT_00652cbc; /* the player */
extern GUIMaker *theGuiMaker;
extern TargetManager *TheTargetManager;
extern LevelManager *DAT_006517c0;
extern float CALCPOW_0_1f, CALCPOW_0_3f, CALCPOW_1_0f;

extern "C" {
/* Read-only views of the generators' static state (each file's own, under BH_REPLAY). */
int *bh_replay_qrand_seed(void);        /* gamesys.cpp: qrand */
NURAND *bh_replay_nurand(void);         /* nurand.c: NuRand(NULL) */
unsigned int *bh_replay_debris_seed(void); /* debris.c */
void bh_replay_boot(void);              /* replay.c */
void bh_replay_state(char *out, int cap);
void bh_replay_gui_names(char *out, int cap);
void bh_replay_seed_generators(unsigned int seed);
void bh_replay_debug(char *out, int cap);
void bh_replay_pads_debug(char *out, int cap); /* pads.cpp */
#if defined(_WIN32)
void *__cdecl _getptd(void); /* LIBCMT's per-thread block: rand()'s _holdrand at +0x14 (port/shim/crt.c) */
#else
unsigned int bh_crt_rand_state(void); /* port/shim/crt.c */
#endif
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

/* BH_REPLAY_DEBUG's line (replay.c: "# dbg N: ..."), read only, for finding where the builds part when the
 * state line can't say: the C library's rand() state (this thread's), the player's camera matrix (UseCamMtx,
 * every float), its pitch (AngX) and terrain matrix, the sine table and three of the frame's ease factors
 * (support.cpp's CALC_POW: NuPow, exp(log(x) * y)), the auto-aim's target list (the one FindBestTarget reads),
 * each ability target's position in camera space with the two ratios FindBestTarget compares against its width
 * and height checks, the ability target the player has (its position, and its puzzle segment's flags), and the
 * construction prompt's state (help.cpp's Help::Process). */
/* TargetInfo's flag word (Lockable ... ContactDamage, AbilityTarget its 0x200), the word after Max: 0x24 where
 * pointers are 4 bytes, 0x30 on x86_64 (docs/64bit.md step 12). */
#define TARGET_FLAGS(t) (*(unsigned int *)((char *)(t) + offsetof(TargetInfo, Max) + sizeof((t)->Max)))

void bh_replay_debug(char *out, int cap) {
    FPSPlayer *pl = DAT_00652cbc;
    TargetManager *tm = TheTargetManager;
    Fnv trig, terr, pow, tl;
    unsigned int crand;
    int n = 0;
    int i, k;

    out[0] = '\0';
    trig.bytes(NuTrigTable, sizeof(NuTrigTable));
    pow.f32(CALCPOW_0_1f);
    pow.f32(CALCPOW_0_3f);
    pow.f32(CALCPOW_1_0f);
#if defined(_WIN32)
    crand = *(unsigned int *)((char *)_getptd() + 0x14);
#else
    crand = bh_crt_rand_state();
#endif
    n += snprintf(out + n, cap - n, "crand=%08x trig=%08x pow=%08x", crand, trig.h, pow.h);
    if (pl == NULL || n >= cap) {
        out[cap - 1] = '\0';
        return;
    }
    terr.bytes(&pl->TerrMtx(), sizeof(VuMtx));
    n += snprintf(out + n, cap - n, " angx=%04x terr=%08x cam=", (unsigned short)pl->AngX, terr.h);
    for (i = 0; i < 4 && n < cap; i++) {
        for (k = 0; k < 4 && n < cap; k++) {
            n += snprintf(out + n, cap - n, "%s%08x", i + k != 0 ? "," : "", bits(pl->UseCamMtx.m[i][k]));
        }
    }
    if (tm != NULL && n < cap) {
        int list = 1 - tm->CurrentTargetList;
        int nt = tm->NumTargets[list];

        for (i = 0; i < nt && i < 128; i++) {
            TargetInfo *t = tm->Targets[list][i];

            if (t != NULL && t->Mtx != NULL) {
                tl.bytes(&t->Mtx->m[3][0], 12);
            }
            tl.u32(t != NULL ? TARGET_FLAGS(t) : 0);
        }
        n += snprintf(out + n, cap - n, " tl=%d:%08x", nt, tl.h);
        for (i = 0, k = 0; i < nt && i < 128 && k < 8 && n < cap; i++) {
            TargetInfo *t = tm->Targets[list][i];
            VuVec local;

            if (t == NULL || t->Mtx == NULL || (TARGET_FLAGS(t) & 0x200) == 0) {
                continue;
            }
            NuVecInvMtxTransform((NUVEC *)&local, (NUVEC *)&t->Mtx->m[3][0], (NUMTX *)&pl->UseCamMtx);
            n += snprintf(out + n, cap - n, " a%d=%08x,%08x,%08x", i, bits(local.x), bits(local.y), bits(local.z));
            if (local.z != 0.0f && n < cap) {
                float x = local.x < 0.0f ? -local.x : local.x;
                float y = local.y < 0.0f ? -local.y : local.y;

                n += snprintf(out + n, cap - n, "/%08x,%08x", bits(x * (1.0f / local.z)), bits((1.0f / local.z) * y));
            }
            k++;
        }
    }
    if (n < cap) {
        TargetInfo *a = pl->AbilityTargetInfo;
        int idx = -1;

        if (a != NULL && tm != NULL) {
            int list = 1 - tm->CurrentTargetList;

            for (i = 0; i < tm->NumTargets[list] && i < 128; i++) {
                if (tm->Targets[list][i] == a) {
                    idx = i;
                }
            }
        }
        if (a == NULL) {
            n += snprintf(out + n, cap - n, " abil=0");
        } else {
            PUZZLESEGMENT *seg = a->Constraction;

            n += snprintf(out + n, cap - n, " abil=%d:%08x,%08x,%08x", idx,
                          a->Mtx != NULL ? bits(a->Mtx->m[3][0]) : 0, a->Mtx != NULL ? bits(a->Mtx->m[3][1]) : 0,
                          a->Mtx != NULL ? bits(a->Mtx->m[3][2]) : 0);
            if (seg != NULL && n < cap) {
                n += snprintf(out + n, cap - n, " seg=%d,%d,%d,%d,%d,%d", (int)seg->SegColour, (int)seg->HoldComplete,
                              seg->Parent != NULL ? (int)seg->Parent->Complete : -1, (int)seg->Automatic,
                              (int)seg->SegColourUpgrade,
                              DAT_006517c0 != NULL ? DAT_006517c0->PuzzleSegmentNeedsButton(seg) : -1);
            }
        }
    }
    /* Help::Process's construction prompt: its four windows (found?), whether the prompt's place is live, the
     * flash toggle and the Toa it suggests; and whether a cutscene camera stops it. */
    if (TheHelp != NULL && n < cap) {
        Help *h = TheHelp;

        n += snprintf(out + n, cap - n, " help=%d%d%d%d,%d,%d,%d,%d cut=%d", h->Prompt_ConstractAbility != NULL,
                      h->Prompt_ConstractToa != NULL, h->Prompt_ConstractToa_Upgrade != NULL,
                      h->Prompt_ConstractChange != NULL, h->ConstractPromptLocationActive, h->ConstractAbilityToggle,
                      (int)h->IdealToa, (int)h->SuggestedConstractToa,
                      theCutSceneManager != NULL && theCutSceneManager->CutCameraScene != NULL);
    }
    /* The music's state machine and its two streams (each stream's queue is a thread of its own: the status is
     * where it has got to), and a pending cutscene, which waits for the music's seek (CutSceneManager::Process). */
    if (n < cap) {
        n += snprintf(out + n, cap - n, " mus=%d,%d,%d,%d,%d,%d,%d,%d", (int)Music.CurMode, (int)Music.CurPreSeek,
                      (int)Music.CurStream, (int)Music.CurPlayCnt, (int)Music.SeekNotDone, fake_seeking,
                      (int)NuSoundGetStereoStreamStatus(0), (int)NuSoundGetStereoStreamStatus(1));
    }
    if (theCutSceneManager != NULL && n < cap) {
        CutSceneManager *cm = theCutSceneManager;

        n += snprintf(out + n, cap - n, " pend=%d,%d,%d,%08x,%08x,%d", cm->m_PendingCutscene.icut != NULL,
                      cm->m_PendingCutscene.id, cm->m_PendingCutscene.streamed, bits(cm->m_FadeTimer),
                      bits(cm->m_PreseekTimeout), cm->m_PreSeekFailed);
    }
    /* The pads (pads.cpp): the rescan schedule, the ports' kinds, game pad 0's port. */
    if (n > 0 && n < cap - 2) {
        out[n++] = ' ';
        bh_replay_pads_debug(out + n, cap - n);
    }
    out[cap - 1] = '\0';
}
