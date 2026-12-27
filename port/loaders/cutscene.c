/* cutscene.c: the cutscenes (.cu2, versions 0x204 and 0x205: version 10 on) by a converting loader (docs/64bit.md 5,
 * step 5). Port builds only (tools/build.py never compiles port/), with the game's flags and include path.
 *
 * A cutscene file holds a NUGCUTSCENE and its systems in cl's i686 layout, each pointer the exporter's address, which
 * the original's NuGCutSceneFixPtrs (gcutscn.c) moves by address_offset in place (names as 1-based indices into the
 * name table, animations by anim_address_offset through NuAnimData2FixPtrs). bh_cutscene_convert fills the structs
 * that hold pointers (the scene, the camera, locator, rigid, character and trigger systems, their locators, locator
 * types, rigids, characters and triggers, the state animations) with the pointers the original's fix-up gives, from
 * buff; the arrays without pointers (cameras, the characters' extras, the box, the names, the state animations'
 * frames and states, the animations' data) stay where the file has them, and the file is not written. Its
 * animations are fixed up as NuGCutSceneFixPtrs does them ('ANI4' in place, version 2 converted: nuanim.c).
 *
 * bh_cutscene_load is the port builds' NuGCutSceneLoadAddr, and NuGCutSceneLoad's for a cutscene that doesn't stream
 * (none of the shipped ones does; gcutscn.c). With BH_DAT_CHECK=FILE it compares each cutscene with the original's
 * in-place load of a copy of the file (on i686) and appends a U line to FILE; BH_DAT_CHECK_LOAD=cu2 (checkload.c)
 * loads every cutscene in bionicle.dat through it (docs/64bit.md 5, step 5f). */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nufile.h"
#include "nuanim.h"
#include "gcutscn.h"
#include "bh_loaders.h"

/* the file's fields, by their offsets in cl's i686 layout */
#define F32(p, o) (*(const unsigned int *)((const char *)(p) + (o)))
#define F16(p, o) (*(const unsigned short *)((const char *)(p) + (o)))
#define F8(p, o) (*(const unsigned char *)((const char *)(p) + (o)))

enum {
    SCENE_SIZE = 0x70,
    CAMSYS_SIZE = 0x2c,
    LOCSYS_SIZE = 0xc,
    LOCATOR_SIZE = 0x64,
    LOCTYPE_SIZE = 0xc,
    RIGIDSYS_SIZE = 8,
    RIGID_SIZE = 0x5c,
    CHARSYS_SIZE = 8,
    CHAR_SIZE = 0x64,
    TRIGSYS_SIZE = 8,
    TRIGGER_SIZE = 0xc,
    STATEANIM_SIZE = 0xc
};

#define CUT_CHK(name, cond) typedef char cut_chk_##name[(cond) ? 1 : -1]
/* on i686 the game's structs are the file's layout */
#define CUT_I686(cond) (sizeof(void *) != 4 || (cond))
CUT_CHK(scene, CUT_I686(sizeof(NUGCUTSCENE) == SCENE_SIZE && offsetof(NUGCUTSCENE, buffer_size) == 0x3c &&
                        offsetof(NUGCUTSCENE, chars_extra) == 0x50 && offsetof(NUGCUTSCENE, FileSize) == 0x58));
CUT_CHK(camsys, CUT_I686(sizeof(NUGCUTCAMSYS) == CAMSYS_SIZE && offsetof(NUGCUTCAMSYS, camanim2) == 0x1c));
CUT_CHK(loc, CUT_I686(sizeof(NUGCUTLOCATORSYS) == LOCSYS_SIZE && sizeof(NUGCUTLOCATOR) == LOCATOR_SIZE &&
                      offsetof(NUGCUTLOCATOR, anim) == 0x50 && sizeof(NUGCUTLOCATORTYPE) == LOCTYPE_SIZE &&
                      offsetof(NUGCUTLOCATORTYPE, ix) == 6));
CUT_CHK(rigid, CUT_I686(sizeof(NUGCUTRIGIDSYS) == RIGIDSYS_SIZE && sizeof(NUGCUTRIGID) == RIGID_SIZE &&
                        offsetof(NUGCUTRIGID, anim) == 0x4c && offsetof(NUGCUTRIGID, flags) == 0x58));
CUT_CHK(chr, CUT_I686(sizeof(NUGCUTCHARSYS) == CHARSYS_SIZE && sizeof(NUGCUTCHAR) == CHAR_SIZE &&
                      offsetof(NUGCUTCHAR, face_anim) == 0x4c && offsetof(NUGCUTCHAR, animrate) == 0x58));
CUT_CHK(trig, CUT_I686(sizeof(NUGCUTTRIGGERSYS) == TRIGSYS_SIZE && sizeof(NUGCUTTRIGGER) == TRIGGER_SIZE &&
                       sizeof(NUSTATEANIM) == STATEANIM_SIZE));

typedef struct {
    const char *file;
    bh_intptr_t delta;  /* the file's address against the exporter's (address_offset) */
    bh_intptr_t adelta; /* the animations' (anim_address_offset); 0: not fixed (a preloaded cutscene) */
    char *name_table;
    VARIPTR *buff;
    VARIPTR *end;
    const char *name;
} CutConv;

static void *cut_alloc(CutConv *cv, int size) {
    void *p;

    if (size <= 0) {
        return NULL;
    }
    p = (void *)((cv->buff->intaddr + 15) & ~(bh_uintptr_t)15);
    if ((bh_uintptr_t)p + size <= cv->end->intaddr) {
        cv->buff->intaddr = (bh_uintptr_t)p + size;
        memset(p, 0, size);
        return p;
    }
    fprintf(stderr, "bh: cutscene %s: the buffer is full; %d bytes from the heap\n", cv->name, size);
    return calloc(1, size);
}

/* a stored address moved by delta: NULL stays NULL */
static void *cut_ptr(unsigned int v, bh_intptr_t delta) {
    return v != 0 ? (void *)((bh_uintptr_t)v + delta) : NULL;
}

/* a field the fix-up leaves as the file has it (a value no reader uses as a pointer) */
static void *cut_raw(unsigned int v) {
    return (void *)(bh_uintptr_t)v;
}

/* a name: the file's 1-based index into the name table (RelocateFlag 0) */
static char *cut_name(CutConv *cv, unsigned int v) {
    return v != 0 ? cv->name_table + (int)v - 1 : NULL;
}

/* StateAnimFixPtrs: a NUSTATEANIM of our own, its frames and states in the file */
static NUSTATEANIM *cut_stateanim(CutConv *cv, unsigned int v, bh_intptr_t delta) {
    const char *f = (const char *)cut_ptr(v, delta);
    NUSTATEANIM *s;

    if (f == NULL) {
        return NULL;
    }
    s = (NUSTATEANIM *)cut_alloc(cv, sizeof(NUSTATEANIM));
    s->nchanges = (int)F32(f, 0);
    s->frames = (float *)cut_ptr(F32(f, 4), delta);
    s->states = (unsigned char *)cut_ptr(F32(f, 8), delta);
    return s;
}

/* an animation as NuAnimData2FixPtrs fixes it (RelocateFlag 0) */
static NUANIMDATA2 *cut_anim(CutConv *cv, unsigned int v) {
    if (v == 0) {
        return NULL;
    }
    return NuAnimData2FixPtrsDelta(cut_ptr(v, cv->adelta), cv->adelta, cv->name);
}

static void cut_mtx(void *to, const char *f) {
    memcpy(to, f, sizeof(NUMTX));
}

/* NuGCutCamsSysFixPtrs */
static NUGCUTCAMSYS *cut_cams(CutConv *cv, int version, unsigned int v) {
    const char *f = (const char *)cut_ptr(v, cv->delta);
    NUGCUTCAMSYS *c = (NUGCUTCAMSYS *)cut_alloc(cv, sizeof(NUGCUTCAMSYS));

    c->ncutcams = F32(f, 0);
    c->cutcams = (NUGCUTCAM *)cut_ptr(F32(f, 4), cv->delta);
    c->camanim = (NUANIMDATA2 *)cut_raw(F32(f, 8));
    c->camchanges = (NUSTATEANIM *)cut_raw(F32(f, 0xc));
    c->initial_camid = (char)F8(f, 0x10);
    memcpy(c->remap_table, f + 0x11, sizeof c->remap_table);
    c->pad = F8(f, 0x1b);
    /* before version 5 the struct ends at 0x1c in the file: the rest as the file's bytes there, unread */
    c->camanim2 = (NUANIMDATA2 *)cut_raw(F32(f, 0x1c));
    c->camfocuschanges = (NUSTATEANIM *)cut_raw(F32(f, 0x20));
    c->Unused[0] = (int)F32(f, 0x24);
    c->Unused[1] = (int)F32(f, 0x28);
    if (cv->adelta != 0) {
        if ((version & 0xff) >= 5) {
            if (F32(f, 0x1c) != 0) {
                c->camanim2 = cut_anim(cv, F32(f, 0x1c));
            }
            c->camfocuschanges = cut_stateanim(cv, F32(f, 0x20), cv->adelta);
        }
        if (F32(f, 8) != 0) {
            c->camanim = cut_anim(cv, F32(f, 8));
        }
        c->camchanges = cut_stateanim(cv, F32(f, 0xc), cv->adelta);
    }
    return c;
}

static void cut_locator(CutConv *cv, NUGCUTLOCATOR *l, const char *f) {
    cut_mtx(&l->mtx, f);
    memcpy(&l->pivot, f + 0x40, sizeof l->pivot);
    memcpy(&l->rate, f + 0x4c, 4);
    l->anim = (NUANIMDATA2 *)cut_raw(F32(f, 0x50));
    l->direction = (LOCATORDIRECTION)F32(f, 0x54);
    l->flags = F8(f, 0x58);
    l->locator_type = F8(f, 0x59);
    l->joint_ix = F8(f, 0x5a);
    l->CharID = F8(f, 0x5b);
    memcpy(&l->param1, f + 0x5c, 4);
    memcpy(&l->param2, f + 0x60, 4);
}

/* NuGCutLocatorSysFixPtrs */
static NUGCUTLOCATORSYS *cut_locs(CutConv *cv, unsigned int v) {
    const char *f = (const char *)cut_ptr(v, cv->delta);
    NUGCUTLOCATORSYS *s = (NUGCUTLOCATORSYS *)cut_alloc(cv, sizeof(NUGCUTLOCATORSYS));
    const char *fl = (const char *)cut_ptr(F32(f, 0), cv->delta);
    const char *ft = (const char *)cut_ptr(F32(f, 4), cv->delta);
    int i;

    s->nlocators = F8(f, 8);
    s->ntypes = F8(f, 9);
    s->pad[0] = (char)F8(f, 10);
    s->pad[1] = (char)F8(f, 11);
    if (fl != NULL) {
        s->locators = (NUGCUTLOCATOR *)cut_alloc(cv, s->nlocators * (int)sizeof(NUGCUTLOCATOR));
        for (i = 0; i < s->nlocators; i++) {
            const char *e = fl + i * LOCATOR_SIZE;

            cut_locator(cv, &s->locators[i], e);
            if (cv->adelta != 0 && F32(e, 0x50) != 0) {
                s->locators[i].anim = cut_anim(cv, F32(e, 0x50));
            }
        }
        if (s->locators == NULL) {
            /* no locators: a pointer into the file all the same */
            s->locators = (NUGCUTLOCATOR *)fl;
        }
    }
    if (ft != NULL) {
        s->locator_types = (NUGCUTLOCATORTYPE *)cut_alloc(cv, s->ntypes * (int)sizeof(NUGCUTLOCATORTYPE));
        for (i = 0; i < s->ntypes; i++) {
            const char *e = ft + i * LOCTYPE_SIZE;
            NUGCUTLOCATORTYPE *t = &s->locator_types[i];

            t->name = cut_name(cv, F32(e, 0));
            t->flags = F8(e, 4);
            t->ix = F16(e, 6);
            t->pad = (char)F8(e, 8);
        }
        if (s->locator_types == NULL) {
            s->locator_types = (NUGCUTLOCATORTYPE *)ft;
        }
    }
    return s;
}

/* NuGCutRigidSysFixPtrs */
static NUGCUTRIGIDSYS *cut_rigids(CutConv *cv, unsigned int v) {
    const char *f = (const char *)cut_ptr(v, cv->delta);
    NUGCUTRIGIDSYS *s = (NUGCUTRIGIDSYS *)cut_alloc(cv, sizeof(NUGCUTRIGIDSYS));
    const char *fr = (const char *)cut_ptr(F32(f, 0), cv->delta);
    int i;

    s->nrigids = F16(f, 4);
    s->pad[0] = (char)F8(f, 6);
    s->pad[1] = (char)F8(f, 7);
    if (fr != NULL) {
        s->rigids = (NUGCUTRIGID *)cut_alloc(cv, s->nrigids * (int)sizeof(NUGCUTRIGID));
        for (i = 0; i < s->nrigids; i++) {
            const char *e = fr + i * RIGID_SIZE;
            NUGCUTRIGID *r = &s->rigids[i];

            cut_mtx(&r->mtx, e);
            r->name = F32(e, 0x40) != 0 ? cut_name(cv, F32(e, 0x40)) : NULL;
            r->special.scene = (struct nugscn_s *)cut_raw(F32(e, 0x44));
            r->special.special = cut_raw(F32(e, 0x48));
            r->anim = (NUANIMDATA2 *)cut_raw(F32(e, 0x4c));
            r->visibiltyanim = (NUSTATEANIM *)cut_raw(F32(e, 0x50));
            r->locators = (NUGCUTLOCATOR *)cut_raw(F32(e, 0x54));
            r->flags = F8(e, 0x58);
            r->nlocators = F8(e, 0x59);
            r->first_locator = F8(e, 0x5a);
            r->pad = (char)F8(e, 0x5b);
            if (cv->adelta != 0) {
                if (F32(e, 0x4c) != 0) {
                    r->anim = cut_anim(cv, F32(e, 0x4c));
                }
                r->visibiltyanim = cut_stateanim(cv, F32(e, 0x50), cv->adelta);
            }
        }
        if (s->rigids == NULL) {
            s->rigids = (NUGCUTRIGID *)fr;
        }
    }
    return s;
}

/* NuGCutCharSysFixPtrs */
static NUGCUTCHARSYS *cut_chars(CutConv *cv, unsigned int v) {
    const char *f = (const char *)cut_ptr(v, cv->delta);
    NUGCUTCHARSYS *s = (NUGCUTCHARSYS *)cut_alloc(cv, sizeof(NUGCUTCHARSYS));
    const char *fc = (const char *)cut_ptr(F32(f, 0), cv->delta);
    int i;

    s->nchars = F16(f, 4);
    s->pad[0] = (char)F8(f, 6);
    s->pad[1] = (char)F8(f, 7);
    if (fc != NULL) {
        s->chars = (NUGCUTCHAR *)cut_alloc(cv, s->nchars * (int)sizeof(NUGCUTCHAR));
        for (i = 0; i < s->nchars; i++) {
            const char *e = fc + i * CHAR_SIZE;
            NUGCUTCHAR *c = &s->chars[i];
            static const int anims[3] = {0x44, 0x48, 0x4c};
            NUANIMDATA2 **to[3];
            int k;

            cut_mtx(&c->mtx, e);
            c->name = F32(e, 0x40) != 0 ? cut_name(cv, F32(e, 0x40)) : NULL;
            to[0] = &c->char_anim;
            to[1] = &c->joint_anim;
            to[2] = &c->face_anim;
            for (k = 0; k < 3; k++) {
                *to[k] = (NUANIMDATA2 *)cut_raw(F32(e, anims[k]));
                if (cv->adelta != 0 && F32(e, anims[k]) != 0) {
                    *to[k] = cut_anim(cv, F32(e, anims[k]));
                }
            }
            c->character = cut_raw(F32(e, 0x50));
            c->locators = (NUGCUTLOCATOR *)cut_raw(F32(e, 0x54));
            memcpy(&c->animrate, e + 0x58, 4);
            c->flags = F8(e, 0x5c);
            c->animix = F8(e, 0x5d);
            c->nlocators = F8(e, 0x5e);
            c->type = F8(e, 0x5f);
            c->first_locator = F8(e, 0x60);
            c->blendframes = F8(e, 0x61);
            c->ownerix = (char)F8(e, 0x62);
            c->startframe = (char)F8(e, 0x63);
        }
        if (s->chars == NULL) {
            s->chars = (NUGCUTCHAR *)fc;
        }
    }
    return s;
}

/* NuGCutTriggerSysFixPtrs: names and state animations against the file's base, not the animations' */
static NUGCUTTRIGGERSYS *cut_triggers(CutConv *cv, unsigned int v) {
    const char *f = (const char *)cut_ptr(v, cv->delta);
    NUGCUTTRIGGERSYS *s = (NUGCUTTRIGGERSYS *)cut_alloc(cv, sizeof(NUGCUTTRIGGERSYS));
    const char *ft = (const char *)cut_ptr(F32(f, 4), cv->delta);
    int i;

    s->ntriggers = (int)F32(f, 0);
    if (ft != NULL) {
        s->triggers = (NUGCUTTRIGGER *)cut_alloc(cv, s->ntriggers * (int)sizeof(NUGCUTTRIGGER));
        for (i = 0; i < s->ntriggers; i++) {
            const char *e = ft + i * TRIGGER_SIZE;
            NUGCUTTRIGGER *t = &s->triggers[i];

            t->ix = (short)F16(e, 0);
            t->pad = (short)F16(e, 2);
            t->triggername = (char *)cut_ptr(F32(e, 4), cv->delta);
            t->enableflag1anim = cut_stateanim(cv, F32(e, 8), cv->delta);
        }
        if (s->triggers == NULL) {
            s->triggers = (NUGCUTTRIGGER *)ft;
        }
    }
    return s;
}

NUGCUTSCENE *bh_cutscene_convert(const void *file, int fsize, VARIPTR *buff, VARIPTR *end, const char *name) {
    const char *f = (const char *)file;
    NUGCUTSCENE *c;
    CutConv cv;
    unsigned int bits;

    if (F32(f, 0) < 10) {
        return NULL;
    }
    cv.file = f;
    cv.buff = buff;
    cv.end = end;
    cv.name = name != NULL ? name : "(a cutscene)";
    cv.delta = (bh_intptr_t)((bh_uintptr_t)f - (bh_uintptr_t)F32(f, 4));
    bits = F32(f, 0x38);
    /* a preloaded cutscene's animations are not fixed up here (NuGCutSceneFixPtrs(cutscene, 0, 0)) */
    cv.adelta = (bits & 8) != 0 ? 0 : (bh_intptr_t)((bh_uintptr_t)f - (bh_uintptr_t)F32(f, 0x28));
    cv.name_table = (char *)cut_ptr(F32(f, 0xc), cv.delta);
    c = (NUGCUTSCENE *)cut_alloc(&cv, sizeof(NUGCUTSCENE));
    /* the version 2 animations into buff too, checked against the file (nuanim.c) */
    NuAnimData2ConvertBegin(buff, end, f, fsize, cv.name);
    c->version = (int)F32(f, 0);
    /* address_offset: 0 once fixed (NuGCutSceneLoadAddr); anim_address_offset the original's int, unread after */
    c->address_offset = 0;
    memcpy(&c->nframes, f + 8, 4);
    c->name_table = cv.name_table;
    c->anim_address_offset = (int)(bh_intptr_t)((bh_uintptr_t)f - (bh_uintptr_t)F32(f, 0x28));
    c->filename = (char *)cut_raw(F32(f, 0x2c));
    c->streambuff[0] = (unsigned char *)cut_raw(F32(f, 0x30));
    c->streambuff[1] = (unsigned char *)cut_raw(F32(f, 0x34));
    c->is_streaming = bits & 1;
    c->doublebuff = (bits >> 1) & 1;
    c->hassfx = (bits >> 2) & 1;
    c->preload = (bits >> 3) & 1;
    c->bitpad = bits >> 4;
    c->buffer_size = F32(f, 0x3c);
    c->nchunks = F8(f, 0x40);
    c->pad = F8(f, 0x41);
    c->NumFramesRemaining = F16(f, 0x42);
    c->gscene = (struct nugscn_s *)cut_raw(F32(f, 0x44));
    c->nutriggersys = (NUTRIGGERSYS *)cut_raw(F32(f, 0x48));
    c->header_size = (int)F32(f, 0x4c);
    c->chars_extra = (NUGCUTCHAR_EXTRA *)cut_raw(F32(f, 0x50));
    c->FocusRemapTable = (short *)cut_raw(F32(f, 0x54));
    c->FileSize = fsize;
    c->Unused2 = (int)F32(f, 0x5c);
    c->Unused3 = (int)F32(f, 0x60);
    c->Unused4 = (int)F32(f, 0x64);
    c->Unused5 = (int)F32(f, 0x68);
    c->Unused6 = (int)F32(f, 0x6c);
    /* NuGCutSceneFixPtrs' order: cameras, locators, rigids, characters, triggers, the box */
    if (F32(f, 0x10) != 0) {
        c->cameras = cut_cams(&cv, c->version, F32(f, 0x10));
    }
    if (F32(f, 0x1c) != 0) {
        c->locators = cut_locs(&cv, F32(f, 0x1c));
    }
    if (F32(f, 0x14) != 0) {
        c->rigids = cut_rigids(&cv, F32(f, 0x14));
    }
    if (F32(f, 0x18) != 0) {
        c->chars = cut_chars(&cv, F32(f, 0x18));
        if ((c->version & 0xff) >= 4) {
            c->chars_extra = (NUGCUTCHAR_EXTRA *)cut_ptr(F32(f, 0x50), cv.delta);
        }
    }
    if (F32(f, 0x24) != 0) {
        c->triggersys = cut_triggers(&cv, F32(f, 0x24));
    }
    c->bbox = (NUGCUTBBOX *)cut_ptr(F32(f, 0x20), cv.delta);
    NuAnimData2ConvertEnd();
    return c;
}

/* ---- the check ---- */

typedef struct {
    const char *file;
    const char *copy;
    int size;
    int bad;
} CutCmp;

static int cmp_infile(const CutCmp *k, const void *c, const void *r) {
    return (const char *)c >= k->file && (const char *)c < k->file + k->size && (const char *)r >= k->copy &&
           (const char *)r < k->copy + k->size && (const char *)c - k->file == (const char *)r - k->copy;
}

/* a pointer: the same value (NULL, a field left as the file has it) or the same place in the file */
static int cmp_p(CutCmp *k, const void *c, const void *r) {
    int ok = c == r || cmp_infile(k, c, r);

    k->bad += !ok;
    return ok;
}

static int in_copy(const CutCmp *k, const void *r) {
    return r != NULL && (const char *)r >= k->copy && (const char *)r < k->copy + k->size;
}

static void cmp_anim(CutCmp *k, const NUANIMDATA2 *c, const NUANIMDATA2 *r) {
    if (c == r || cmp_infile(k, c, r)) {
        return;
    }
    /* version 2: both converted (nuanim.c checks each against the file) */
    if (c == NULL || r == NULL || in_copy(k, r) || memcmp(c, r, 12) != 0) {
        k->bad++;
        return;
    }
    cmp_p(k, c->curveflags, r->curveflags);
    cmp_p(k, c->curvesetflags, r->curvesetflags);
}

static void cmp_sanim(CutCmp *k, const NUSTATEANIM *c, const NUSTATEANIM *r) {
    if (c == r) {
        return;
    }
    if (c == NULL || !in_copy(k, r) || c->nchanges != r->nchanges) {
        k->bad++;
        return;
    }
    cmp_p(k, c->frames, r->frames);
    cmp_p(k, c->states, r->states);
}

/* the rest of a struct: a copy of each with the pointer fields (and padding) cleared, byte for byte */
#define CMP_REST(k, T, c, r, clear)                                                                                   \
    do {                                                                                                               \
        T a_ = *(c);                                                                                                   \
        T b_ = *(r);                                                                                                   \
        T *a = &a_;                                                                                                    \
        T *b = &b_;                                                                                                    \
        clear;                                                                                                         \
        (k)->bad += memcmp(a, b, sizeof(T)) != 0;                                                                      \
    } while (0)

static void cmp_locsys(CutCmp *k, const NUGCUTLOCATORSYS *c, const NUGCUTLOCATORSYS *r) {
    int i;

    CMP_REST(k, NUGCUTLOCATORSYS, c, r, (a->locators = b->locators = NULL, a->locator_types = b->locator_types = NULL));
    if (c->locators != NULL && in_copy(k, r->locators) && !cmp_infile(k, c->locators, r->locators)) {
        for (i = 0; i < c->nlocators; i++) {
            const NUGCUTLOCATOR *cl = &c->locators[i];
            const NUGCUTLOCATOR *rl = &r->locators[i];

            cmp_anim(k, cl->anim, rl->anim);
            CMP_REST(k, NUGCUTLOCATOR, cl, rl, (a->anim = b->anim = NULL));
        }
    } else {
        cmp_p(k, c->locators, r->locators);
    }
    if (c->locator_types != NULL && in_copy(k, r->locator_types) && !cmp_infile(k, c->locator_types, r->locator_types)) {
        for (i = 0; i < c->ntypes; i++) {
            const NUGCUTLOCATORTYPE *ct = &c->locator_types[i];
            const NUGCUTLOCATORTYPE *rt = &r->locator_types[i];

            cmp_p(k, ct->name, rt->name);
            CMP_REST(k, NUGCUTLOCATORTYPE, ct, rt,
                     (a->name = b->name = NULL, ((char *)a)[5] = ((char *)b)[5] = 0, memset((char *)a + 9, 0, 3),
                      memset((char *)b + 9, 0, 3)));
        }
    } else {
        cmp_p(k, c->locator_types, r->locator_types);
    }
}

static void cmp_rigidsys(CutCmp *k, const NUGCUTRIGIDSYS *c, const NUGCUTRIGIDSYS *r) {
    int i;

    CMP_REST(k, NUGCUTRIGIDSYS, c, r, (a->rigids = b->rigids = NULL));
    if (c->rigids != NULL && in_copy(k, r->rigids) && !cmp_infile(k, c->rigids, r->rigids)) {
        for (i = 0; i < c->nrigids; i++) {
            const NUGCUTRIGID *cr = &c->rigids[i];
            const NUGCUTRIGID *rr = &r->rigids[i];

            cmp_p(k, cr->name, rr->name);
            cmp_anim(k, cr->anim, rr->anim);
            cmp_sanim(k, cr->visibiltyanim, rr->visibiltyanim);
            CMP_REST(k, NUGCUTRIGID, cr, rr,
                     (a->name = b->name = NULL, a->anim = b->anim = NULL, a->visibiltyanim = b->visibiltyanim = NULL));
        }
    } else {
        cmp_p(k, c->rigids, r->rigids);
    }
}

static void cmp_charsys(CutCmp *k, const NUGCUTCHARSYS *c, const NUGCUTCHARSYS *r) {
    int i;

    CMP_REST(k, NUGCUTCHARSYS, c, r, (a->chars = b->chars = NULL));
    if (c->chars != NULL && in_copy(k, r->chars) && !cmp_infile(k, c->chars, r->chars)) {
        for (i = 0; i < c->nchars; i++) {
            const NUGCUTCHAR *cc = &c->chars[i];
            const NUGCUTCHAR *rc = &r->chars[i];

            cmp_p(k, cc->name, rc->name);
            cmp_anim(k, cc->char_anim, rc->char_anim);
            cmp_anim(k, cc->joint_anim, rc->joint_anim);
            cmp_anim(k, cc->face_anim, rc->face_anim);
            CMP_REST(k, NUGCUTCHAR, cc, rc,
                     (a->name = b->name = NULL, a->char_anim = b->char_anim = NULL, a->joint_anim = b->joint_anim = NULL,
                      a->face_anim = b->face_anim = NULL));
        }
    } else {
        cmp_p(k, c->chars, r->chars);
    }
}

static void cmp_trigsys(CutCmp *k, const NUGCUTTRIGGERSYS *c, const NUGCUTTRIGGERSYS *r) {
    int i;

    CMP_REST(k, NUGCUTTRIGGERSYS, c, r, (a->triggers = b->triggers = NULL));
    if (c->triggers != NULL && in_copy(k, r->triggers) && !cmp_infile(k, c->triggers, r->triggers)) {
        for (i = 0; i < c->ntriggers; i++) {
            const NUGCUTTRIGGER *ct = &c->triggers[i];
            const NUGCUTTRIGGER *rt = &r->triggers[i];

            cmp_p(k, ct->triggername, rt->triggername);
            cmp_sanim(k, ct->enableflag1anim, rt->enableflag1anim);
            CMP_REST(k, NUGCUTTRIGGER, ct, rt,
                     (a->triggername = b->triggername = NULL, a->enableflag1anim = b->enableflag1anim = NULL));
        }
    } else {
        cmp_p(k, c->triggers, r->triggers);
    }
}

static int cut_lookats(const NUGCUTSCENE *s) {
    int n = 0;
    int i;

    if ((s->version & 0xff) < 5 || s->cameras == NULL || s->cameras->camfocuschanges == NULL || s->locators == NULL) {
        return 0;
    }
    for (i = 0; i < s->locators->nlocators; i++) {
        n += (s->locators->locator_types[s->locators->locators[i].locator_type].flags & CUTLOCATOR_LOOKAT) != 0;
    }
    return n;
}

static void cmp_scene(CutCmp *k, const NUGCUTSCENE *c, const NUGCUTSCENE *r) {
    const NUGCUTCAMSYS *cc = c->cameras;
    const NUGCUTCAMSYS *rc = r->cameras;
    int n;

    if (cc != NULL && rc != NULL && in_copy(k, rc)) {
        cmp_p(k, cc->cutcams, rc->cutcams);
        cmp_anim(k, cc->camanim, rc->camanim);
        cmp_sanim(k, cc->camchanges, rc->camchanges);
        cmp_anim(k, cc->camanim2, rc->camanim2);
        cmp_sanim(k, cc->camfocuschanges, rc->camfocuschanges);
        CMP_REST(k, NUGCUTCAMSYS, cc, rc,
                 (a->cutcams = b->cutcams = NULL, a->camanim = b->camanim = NULL, a->camchanges = b->camchanges = NULL,
                  a->camanim2 = b->camanim2 = NULL, a->camfocuschanges = b->camfocuschanges = NULL));
    } else {
        k->bad += (cc == NULL) != (rc == NULL);
    }
    if (c->locators != NULL && in_copy(k, r->locators)) {
        cmp_locsys(k, c->locators, r->locators);
    } else {
        k->bad += (c->locators == NULL) != (r->locators == NULL);
    }
    if (c->rigids != NULL && in_copy(k, r->rigids)) {
        cmp_rigidsys(k, c->rigids, r->rigids);
    } else {
        k->bad += (c->rigids == NULL) != (r->rigids == NULL);
    }
    if (c->chars != NULL && in_copy(k, r->chars)) {
        cmp_charsys(k, c->chars, r->chars);
    } else {
        k->bad += (c->chars == NULL) != (r->chars == NULL);
    }
    if (c->triggersys != NULL && in_copy(k, r->triggersys)) {
        cmp_trigsys(k, c->triggersys, r->triggersys);
    } else {
        k->bad += (c->triggersys == NULL) != (r->triggersys == NULL);
    }
    cmp_p(k, c->name_table, r->name_table);
    cmp_p(k, c->bbox, r->bbox);
    cmp_p(k, c->chars_extra, r->chars_extra);
    /* anim_address_offset: the file's address against the copy's */
    k->bad += c->anim_address_offset - (int)(bh_intptr_t)k->file != r->anim_address_offset - (int)(bh_intptr_t)k->copy;
    /* the look-at table (NuGCutSceneRemapFocusIdToLocaterNum): the same entries */
    n = cut_lookats(c);
    if (n != cut_lookats(r) || (c->FocusRemapTable == NULL) != (r->FocusRemapTable == NULL) ||
        (n > 0 && memcmp(c->FocusRemapTable, r->FocusRemapTable, n * sizeof(short)) != 0)) {
        k->bad++;
    }
    CMP_REST(k, NUGCUTSCENE, c, r,
             (a->name_table = b->name_table = NULL, a->cameras = b->cameras = NULL, a->rigids = b->rigids = NULL,
              a->chars = b->chars = NULL, a->locators = b->locators = NULL, a->bbox = b->bbox = NULL,
              a->triggersys = b->triggersys = NULL, a->anim_address_offset = b->anim_address_offset = 0,
              a->chars_extra = b->chars_extra = NULL, a->FocusRemapTable = b->FocusRemapTable = NULL));
}

/* BH_DAT_CHECK off (set NULL) or back (set "BH_DAT_CHECK=FILE", kept: _putenv may keep the string itself) */
static void cut_env(char *set) {
#ifdef _WIN32
    _putenv(set != NULL ? set : (char *)"BH_DAT_CHECK=");
#else
    if (set != NULL) {
        setenv("BH_DAT_CHECK", set + sizeof "BH_DAT_CHECK=" - 1, 1);
        free(set);
    } else {
        unsetenv("BH_DAT_CHECK");
    }
#endif
}

static int cut_offset(const char *file, int size, const void *p) {
    return p != NULL && (const char *)p >= file && (const char *)p < file + size ? (int)((const char *)p - file) : -1;
}

int bh_cutscene_inplace;

int bh_cutscene_streams(const void *file) {
    return (F32(file, 0x38) & 1) != 0;
}

NUGCUTSCENE *bh_cutscene_load(char *name, void *data, int fsize, VARIPTR *buff, VARIPTR *end) {
    const char *out = getenv("BH_DAT_CHECK");
    char *saved = NULL;
    char *copy = NULL;
    NUGCUTSCENE *c;
    NUGCUTSCENE *r = NULL;
    CutCmp k;
    FILE *f;
    bh_uintptr_t start = buff->intaddr;

    if (fsize < SCENE_SIZE || F32(data, 0) < 10) {
        return NULL;
    }
    if (sizeof(void *) == 4 && out != NULL && *out != '\0' && (copy = (char *)malloc(fsize)) != NULL) {
        memcpy(copy, data, fsize);
    }
    c = bh_cutscene_convert(data, fsize, buff, end, name);
    NuGCutSceneRemapFocusIdToLocaterNum(c, buff);
    if (copy != NULL) {
        /* the original's in-place load of the copy, with the check's own lines off (they are the converter's) */
        VARIPTR rb = *buff;
        VARIPTR re = *end;

        if ((saved = (char *)malloc(strlen(out) + sizeof "BH_DAT_CHECK=")) != NULL) {
            strcpy(saved, "BH_DAT_CHECK=");
            strcat(saved, out);
            cut_env(NULL);
            bh_cutscene_inplace = 1;
            r = NuGCutSceneLoadAddr(name, copy, fsize, &rb, &re, 0);
            bh_cutscene_inplace = 0;
            cut_env(saved);
            out = getenv("BH_DAT_CHECK");
        }
    }
    if (out == NULL || *out == '\0' || (f = fopen(out, "a")) == NULL) {
        free(copy);
        return c;
    }
    k.file = (const char *)data;
    k.copy = copy;
    k.size = fsize;
    k.bad = 0;
    if (r != NULL) {
        cmp_scene(&k, c, r);
    }
    fprintf(f,
            "U %s: version %#x frames %g cameras %u locators %d types %d rigids %d chars %d triggers %d names %d "
            "box %d extras %d lookats %d%s (%d bytes converted, %d left in the buffer); %s\n",
            name, c->version, c->nframes, c->cameras != NULL ? c->cameras->ncutcams : 0,
            c->locators != NULL ? c->locators->nlocators : 0, c->locators != NULL ? c->locators->ntypes : 0,
            c->rigids != NULL ? c->rigids->nrigids : 0, c->chars != NULL ? c->chars->nchars : 0,
            c->triggersys != NULL ? c->triggersys->ntriggers : 0, cut_offset(k.file, fsize, c->name_table),
            cut_offset(k.file, fsize, c->bbox), cut_offset(k.file, fsize, c->chars_extra), cut_lookats(c),
            c->preload ? " preload" : "", (int)(buff->intaddr - start),
            (int)((bh_intptr_t)end->intaddr - (bh_intptr_t)buff->intaddr),
            copy == NULL ? "no in-place load to compare with on this target"
            : r == NULL  ? "FAIL (no in-place load)"
            : k.bad != 0 ? "FAIL"
                         : "OK");
    fclose(f);
    free(copy);
    return c;
}
