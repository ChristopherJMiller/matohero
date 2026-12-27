/* scene.c: the scenes' (.nup) blocks that nugscn.c's readers used in place (docs/64bit.md 5, step 7), converted into
 * structs of the port's own. Port builds only (tools/build.py never compiles port/), with the game's flags and include
 * path.
 *
 * The original's NuGScnLoadFix (nugscn.c) reads the scene's blocks from the loaded file and uses seven kinds of record
 * where the file has them, writing its pointers into them: MS00's materials (NUMTL), OBJ0's geometry (NUGEOM, its
 * primitives NUGEOMPRIM, face-on geometry NUFACEONGEOM and a geometry's NUGEOMVBSET), INST's instances (NUINSTANCE),
 * SPEC's specials (NUSPECIAL written over the file's NUFSPECIAL records), TAS0's texture animations (NUTEXANIM, and the
 * texture ids it ORs 0x8000 into), PORT's rooms and portals (NUROOM, NUPORTAL) and ALA3's animation slots. In cl's
 * i686 layout those records hold pointers as 4-byte offsets or indices, so on x86_64, where the structs grow, the
 * readers misread them (64bit.md 5, step 6c). In the port builds each reader takes its records through the
 * converters here instead (nugscn.c's GSCN_ macros): each returns a struct of the port's own from the scene's buffer
 * (bh_scene_alloc; the heap if it is full), with the file's fields widened (a pointer field holds the file's 4-byte
 * value until the reader replaces it, as the original's in-place record does), and the reader then does what the
 * original does, in the original's order, on that struct. The file is not written; the arrays without pointers (the
 * face-ons, the portals' points and planes, the rooms' indices, the name table) stay where the file has them.
 *
 * With BH_DAT_CHECK=FILE, on i686 (where the file's layout is the structs'): each converted record is compared byte
 * for byte with the file's record (the conversion), and at the end of the blocks each record, as the readers left
 * it, with the original's in-place fix-up of a copy of the file (gscn_reloc: what the seven readers write into the
 * file, without what they do besides: the materials' list, the texture animations' environments); a pointer matches
 * when it points to the same place (the copy's record to our converted one, the copy's data to the file's). An S line
 * per scene is appended to FILE. BH_DAT_CHECK_LOAD=nup (checkload.c) loads every scene in bionicle.dat through
 * nugscn.c's bh_gscn_check_load (the seven readers only) with the check on.
 *
 * The display scene (a DISP block, FixDisplayScene) is not converted: no file in bionicle.dat has one (docs/64bit.md 5,
 * step 9). bh_gscn_disp counts it for the S line (`disp N in-place`), leaves it to the original's in-place fix-up
 * where pointers are 4 bytes, and stops with a line on stderr where they are 8; bh_gscn_check_load counts the blocks
 * too, so BH_DAT_CHECK_LOAD=nup names every scene that has one. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nugscn.h"
#include "numtl.h"
#include "nutexanim.h"
#include "bh_loaders.h"

/* the file's fields, by their offsets in cl's i686 layout */
#define F32(p, o) (*(const unsigned int *)((const char *)(p) + (o)))
#define FI(p, o) (*(const int *)((const char *)(p) + (o)))
/* a run of fields without pointers: the file's len bytes at off into T's fields from first on (the same on i686) */
#define RUN(dst, T, first, f, off, len) memcpy((char *)(dst) + offsetof(T, first), (const char *)(f) + (off), (len))
/* a pointer field as the file has it (an offset, an index or a flag until the reader replaces it) */
#define RAW(f, o) ((void *)(bh_uintptr_t)F32(f, o))
/* an id field, sign-extended (-1: none) */
#define SID(f, o) ((bh_uintptr_t)(bh_intptr_t)FI(f, o))

enum { K_MTL, K_GEOM, K_PRIM, K_FACEON, K_VBSET, K_INST, K_SPEC, K_TEXANIM, K_ROOM, K_PORTAL, K_ALA3, K_N };
static const char *const kind_names[K_N] = {"mtl", "geom", "prim", "faceon", "vbset", "inst", "spec", "texanim",
                                           "room", "portal", "ala3"};
/* the records' sizes in the file (cl's i686 layout) */
static const int file_sizes[K_N] = {0x214, 0x98, 0x50, 0x1c, 0x2c, 0x50, 0x4c, 0x20, 0x18, 0x20, 4};

/* the converted structs' sizes on x86_64 (clang's layout; checked there), for the memory each scene's conversion takes
 * there, measured on i686 too */
enum { X64_MTL = 584, X64_GEOM = 208, X64_PRIM = 88, X64_FACEON = 40, X64_VBSET = 88 /* to counts */, X64_INST = 88,
       X64_SPEC = 88, X64_TEXANIM = 64, X64_ROOM = 40, X64_PORTAL = 40, X64_PTR = 8 };
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8
typedef char gscn_x64_sizes[sizeof(NUMTL) == X64_MTL && sizeof(NUGEOM) == X64_GEOM && sizeof(NUGEOMPRIM) == X64_PRIM &&
                            sizeof(NUFACEONGEOM) == X64_FACEON && offsetof(NUGEOMVBSET, counts) == X64_VBSET &&
                            sizeof(NUINSTANCE) == X64_INST && sizeof(NUSPECIAL) == X64_SPEC &&
                            sizeof(NUTEXANIM) == X64_TEXANIM && sizeof(NUROOM) == X64_ROOM &&
                            sizeof(NUPORTAL) == X64_PORTAL ? 1 : -1];
#endif

/* ---- the conversions' record (for the check) ---- */

typedef struct {
    int kind;
    const char *file; /* the file's record (SPEC: where the original writes the special) */
    void *conv;
    int size; /* in the file */
} GscnRec;

static struct {
    int on;   /* BH_DAT_CHECK, i686 */
    int heap; /* allocations from the heap (the buffer full) */
    const char *name;
    const char *last_geom; /* the file's geometry bh_gscn_geom converted last (its vbset is self-relative) */
    GscnRec *recs;
    int nrecs, maxrecs;
    int conv_ok[K_N], conv_bad[K_N];
    const short *tids_file; /* TAS0's texture ids: the file's table and our copy */
    short *tids_copy;
    int ntids;
    int check_only; /* bh_gscn_check_load: the seven readers only (no TST0) */
    /* the check's materials: the fix-ups on copies of the records (the reference), not in the file's copy */
    char *mtl_copy;
    const char *mtl_file;
    int mtl_n;
    int mtl_overlap; /* materials past their block's end */
    int ndisp;       /* display scenes (DISP blocks): none shipped, fixed up in place where pointers are 4 bytes */
    size_t bytes, bytes64; /* the converted structs' memory (16-aligned), here and on x86_64 */
} G;

static void *gscn_alloc(size_t size, size_t size64) {
    void *p = bh_scene_alloc((int)size, 16);

    G.bytes += (size + 15) & ~(size_t)15;
    G.bytes64 += (size64 + 15) & ~(size_t)15;
    if (p == NULL) {
        if (G.heap++ == 0) {
            fprintf(stderr, "bh: scene %s: the buffer is full; the rest of its converted records from the heap\n",
                    G.name != NULL ? G.name : "?");
        }
        return calloc(1, size);
    }
    memset(p, 0, size);
    return p;
}

/* a converted record: compared with the file's (the conversion; not for SPEC and ALA3, whose records the reader
 * makes rather than reads) and kept for the check at the end */
static void gscn_rec(int kind, const void *file, void *conv, int size) {
    if (!G.on) {
        return;
    }
    if (kind == K_SPEC || kind == K_ALA3) {
    } else if (memcmp(conv, file, (size_t)size) == 0) {
        G.conv_ok[kind]++;
    } else {
        G.conv_bad[kind]++;
    }
    if (G.nrecs == G.maxrecs) {
        G.maxrecs = G.maxrecs ? 2 * G.maxrecs : 4096;
        G.recs = (GscnRec *)realloc(G.recs, (size_t)G.maxrecs * sizeof(GscnRec));
    }
    G.recs[G.nrecs].kind = kind;
    G.recs[G.nrecs].file = (const char *)file;
    G.recs[G.nrecs].conv = conv;
    G.recs[G.nrecs].size = size;
    G.nrecs++;
}

/* ---- the converters (nugscn.c's GSCN_ macros) ---- */

NUMTL *bh_gscn_mtl(const void *f) {
    NUMTL *m = (NUMTL *)gscn_alloc(sizeof(NUMTL), X64_MTL);

    bh_mtl_from_file(m, (const char *)f);
    gscn_rec(K_MTL, f, m, file_sizes[K_MTL]);
    return m;
}

NUGEOM *bh_gscn_geom(const void *f) {
    NUGEOM *g = (NUGEOM *)gscn_alloc(sizeof(NUGEOM), X64_GEOM);
    int i;

    g->next = (NUGEOM *)RAW(f, 0);
    g->mtl = (NUMTL *)RAW(f, 4);
    RUN(g, NUGEOM, mtl_id, f, 8, 0x20 - 8);
    g->unknown_20 = FI(f, 0x20);
    RUN(g, NUGEOM, unknown_24, f, 0x24, 0x2c - 0x24);
    g->prim = (NUGEOMPRIM *)RAW(f, 0x2c);
    RUN(g, NUGEOM, unknown_30, f, 0x30, 0x38 - 0x30);
    g->vbset = (NUGEOMVBSET *)RAW(f, 0x38);
    g->ib = SID(f, 0x3c);
    g->pcflags = F32(f, 0x40);
    g->nvb = F32(f, 0x44);
    for (i = 0; i < NUGEOM_VB_MAX; i++) {
        g->vb[i] = SID(f, 0x48 + 4 * i);
    }
    RUN(g, NUGEOM, vbtype, f, 0x68, 0x98 - 0x68);
    G.last_geom = (const char *)f;
    gscn_rec(K_GEOM, f, g, file_sizes[K_GEOM]);
    return g;
}

NUGEOMPRIM *bh_gscn_prim(const void *f) {
    NUGEOMPRIM *p = (NUGEOMPRIM *)gscn_alloc(sizeof(NUGEOMPRIM), X64_PRIM);

    p->next = (NUGEOMPRIM *)RAW(f, 0);
    RUN(p, NUGEOMPRIM, type, f, 4, 0x50 - 4);
    gscn_rec(K_PRIM, f, p, file_sizes[K_PRIM]);
    return p;
}

NUFACEONGEOM *bh_gscn_faceon(const void *f) {
    NUFACEONGEOM *g = (NUFACEONGEOM *)gscn_alloc(sizeof(NUFACEONGEOM), X64_FACEON);

    g->next = (NUFACEONGEOM *)RAW(f, 0);
    g->mtl = (NUMTL *)RAW(f, 4);
    g->mtl_id = FI(f, 8);
    g->faceon_type = FI(f, 0xc);
    g->faceons = (NUFACEON *)RAW(f, 0x10);
    RUN(g, NUFACEONGEOM, nfaceons, f, 0x14, 0x1c - 0x14);
    gscn_rec(K_FACEON, f, g, file_sizes[K_FACEON]);
    return g;
}

/* The original's FIXUP(geom->vbset): the set is at its offset from the field (0x38 into the geometry in the file);
 * the record runs to the end of the size the reader read (here from data, the size's int read, size bytes with
 * it), the set's ints after 0x2c (one per pose, the morph's draw reads them) copied with it. */
NUGEOMVBSET *bh_gscn_vbset(NUGEOM *geom, const void *data, int size) {
    const char *f;
    const char *end = (const char *)data + size - 4;
    int ncounts = 1;
    int i;
    NUGEOMVBSET *s;

    if (geom->vbset == NULL || G.last_geom == NULL) {
        return NULL;
    }
    f = G.last_geom + 0x38 + (unsigned int)(bh_uintptr_t)geom->vbset;
    if (f >= (const char *)data && f + 0x2c <= end) {
        ncounts = (int)((end - (f + 0x2c)) / 4);
    } else {
        fprintf(stderr, "bh: scene %s: a geometry's vertex buffer set outside its record; one count kept\n",
                G.name != NULL ? G.name : "?");
    }
    s = (NUGEOMVBSET *)gscn_alloc(offsetof(NUGEOMVBSET, counts) + (size_t)(ncounts > 0 ? ncounts : 1) * sizeof(int),
                                    X64_VBSET + (size_t)(ncounts > 0 ? ncounts : 1) * sizeof(int));
    s->n = FI(f, 0);
    for (i = 0; i < 8; i++) {
        s->vb[i] = SID(f, 4 + 4 * i);
    }
    s->vb_24 = SID(f, 0x24);
    s->vb_28 = SID(f, 0x28);
    if (ncounts > 0) {
        memcpy(s->counts, f + 0x2c, (size_t)ncounts * sizeof(int));
    }
    gscn_rec(K_VBSET, f, s, 0x2c + 4 * (ncounts > 0 ? ncounts : 0));
    return s;
}

NUINSTANCE *bh_gscn_instances(const void *file, int n) {
    NUINSTANCE *a = (NUINSTANCE *)gscn_alloc((size_t)(n > 0 ? n : 0) * sizeof(NUINSTANCE), (size_t)(n > 0 ? n : 0) * X64_INST);
    int i;

    for (i = 0; i < n; i++) {
        const char *f = (const char *)file + i * 0x50;

        RUN(&a[i], NUINSTANCE, mtx, f, 0, 0x48);
        a[i].anim = (NUINSTANIM *)RAW(f, 0x48);
        RUN(&a[i], NUINSTANCE, windscale, f, 0x4c, 4);
        gscn_rec(K_INST, f, &a[i], file_sizes[K_INST]);
    }
    return a;
}

/* The original writes its specials (0x4c bytes) over the file's records (0x50) from the block's start, reading each
 * file record before its special covers it; a special's flags, which it doesn't write, are the file's bytes where the
 * special lies (0x48 into the n-th special: 0x4c n + 0x48 from the block's start). */
NUSPECIAL *bh_gscn_specials(const void *file, int n) {
    NUSPECIAL *a = (NUSPECIAL *)gscn_alloc((size_t)(n > 0 ? n : 0) * sizeof(NUSPECIAL), (size_t)(n > 0 ? n : 0) * X64_SPEC);
    int i;

    for (i = 0; i < n; i++) {
        a[i].flags = F32(file, 0x4c * i + 0x48);
        /* the conversion's check: only the flags come from the file here */
        gscn_rec(K_SPEC, (const char *)file + 0x4c * i, &a[i], file_sizes[K_SPEC]);
    }
    return a;
}

NUTEXANIM *bh_gscn_texanims(const void *file, int n) {
    NUTEXANIM *a = (NUTEXANIM *)gscn_alloc((size_t)(n > 0 ? n : 0) * sizeof(NUTEXANIM), (size_t)(n > 0 ? n : 0) * X64_TEXANIM);
    int i;

    for (i = 0; i < n; i++) {
        const char *f = (const char *)file + i * 0x20;

        a[i].succ = (NUTEXANIM *)RAW(f, 0);
        a[i].prev = (NUTEXANIM *)RAW(f, 4);
        a[i].tids = (short *)RAW(f, 8);
        RUN(&a[i], NUTEXANIM, numtids, f, 0xc, 4);
        a[i].mtl = (NUMTL *)RAW(f, 0x10);
        a[i].env = (NUTEXANIMENV *)RAW(f, 0x14);
        a[i].ntaname = (char *)RAW(f, 0x18);
        a[i].scriptname = (char *)RAW(f, 0x1c);
        gscn_rec(K_TEXANIM, f, &a[i], file_sizes[K_TEXANIM]);
    }
    return a;
}

/* TAS0's texture ids (shorts; each animation's run at its index): a copy, which the reader ORs 0x8000 into, as far as
 * the animations' runs reach */
short *bh_gscn_tids(const void *file, NUTEXANIM *a, int n) {
    int len = 0;
    int i;
    short *t;

    for (i = 0; i < n; i++) {
        int end = (int)(bh_intptr_t)a[i].tids + a[i].numtids;

        if (end > len) {
            len = end;
        }
    }
    t = (short *)gscn_alloc((size_t)(len > 0 ? len : 1) * sizeof(short), (size_t)(len > 0 ? len : 1) * sizeof(short));
    memcpy(t, file, (size_t)len * sizeof(short));
    G.tids_file = (const short *)file;
    G.tids_copy = t;
    G.ntids = len;
    return t;
}

NUROOM *bh_gscn_rooms(const void *file, int n) {
    NUROOM *a = (NUROOM *)gscn_alloc((size_t)(n > 0 ? n : 0) * sizeof(NUROOM), (size_t)(n > 0 ? n : 0) * X64_ROOM);
    int i;

    for (i = 0; i < n; i++) {
        const char *f = (const char *)file + i * 0x18;

        a[i].instances = (short *)RAW(f, 0);
        a[i].plane_eqns = (NUVEC4 *)RAW(f, 4);
        a[i].portals = (short *)RAW(f, 8);
        RUN(&a[i], NUROOM, ninstances, f, 0xc, 0x18 - 0xc);
        gscn_rec(K_ROOM, f, &a[i], file_sizes[K_ROOM]);
    }
    return a;
}

NUPORTAL *bh_gscn_portals(const void *file, int n) {
    NUPORTAL *a = (NUPORTAL *)gscn_alloc((size_t)(n > 0 ? n : 0) * sizeof(NUPORTAL), (size_t)(n > 0 ? n : 0) * X64_PORTAL);
    int i;

    for (i = 0; i < n; i++) {
        const char *f = (const char *)file + i * 0x20;

        RUN(&a[i], NUPORTAL, plane_eqn, f, 0, 0x10);
        a[i].points = (NUVEC *)RAW(f, 0x10);
        RUN(&a[i], NUPORTAL, npoints, f, 0x14, 0x20 - 0x14);
        gscn_rec(K_PORTAL, f, &a[i], file_sizes[K_PORTAL]);
    }
    return a;
}

/* ALA3's slots: each an offset from the slot (0 for none), made the address, as the original's loop makes it */
struct nuanimdata_s **bh_gscn_ala3(const void *file, int n) {
    struct nuanimdata_s **a = (struct nuanimdata_s **)gscn_alloc((size_t)(n > 0 ? n : 1) * sizeof(void *), (size_t)(n > 0 ? n : 1) * X64_PTR);
    int i;

    for (i = 0; i < n; i++) {
        unsigned int off = F32(file, 4 * i);

        a[i] = off != 0 ? (struct nuanimdata_s *)((const char *)file + 4 * i + off) : NULL;
        gscn_rec(K_ALA3, (const char *)file + 4 * i, &a[i], 4);
    }
    return a;
}

/* ---- the check (i686): the original's in-place fix-up of a copy of the file ---- */

#define CHECK_I686 (sizeof(void *) == 4 && sizeof(NUMTL) == 0x214 && sizeof(NUGEOM) == 0x98 && \
                    sizeof(NUGEOMPRIM) == 0x50 && sizeof(NUFACEONGEOM) == 0x1c && sizeof(NUINSTANCE) == 0x50 && \
                    sizeof(NUSPECIAL) == 0x4c && sizeof(NUTEXANIM) == 0x20 && sizeof(NUROOM) == 0x18 && \
                    sizeof(NUPORTAL) == 0x20)

void bh_gscn_set_check_only(int on) {
    G.check_only = on;
}

void bh_gscn_begin(const char *name) {
    const char *out = getenv("BH_DAT_CHECK");

    memset(G.conv_ok, 0, sizeof G.conv_ok);
    memset(G.conv_bad, 0, sizeof G.conv_bad);
    G.nrecs = 0;
    G.heap = 0;
    G.bytes = 0;
    G.bytes64 = 0;
    G.name = name;
    G.last_geom = NULL;
    G.tids_file = NULL;
    G.tids_copy = NULL;
    G.ntids = 0;
    G.ndisp = 0;
    G.on = out != NULL && *out != '\0' && CHECK_I686;
}

/* ---- the display scene (none shipped: docs/64bit.md 5, step 9) ---- */

void bh_display_scene_in_place(const char *what, const char *name) {
    if (sizeof(void *) != 4) {
        fprintf(stderr, "bh: %s %s: a display scene, which is read in place and has no converter (no file in "
                        "bionicle.dat has one): cl's 4-byte layout can't be read where pointers are 8 bytes; stopping\n",
                what, name != NULL ? name : "?");
        abort();
    }
    fprintf(stderr, "bh: %s %s: its display scene is fixed up in place (not converted)\n", what,
            name != NULL ? name : "?");
}

void bh_gscn_disp_seen(void) {
    G.ndisp++;
}

NUDISPLAYSCENE *bh_gscn_disp(void *block, const char *name) {
    G.ndisp++;
    bh_display_scene_in_place("scene", name);
    return (NUDISPLAYSCENE *)block;
}

/* What the seven readers write into the file, done to the copy c of the file (size bytes), in the blocks' order;
 * counts the records it fixed up per kind in n. The copy's records are the game's structs (i686). The materials are
 * fixed up in copies of their records (G.mtl_copy), not in the file's copy: where a block's materials run past its end
 * (G.mtl_overlap), the original's writes land in the next block and that block's in the materials, which the port,
 * not writing the file, doesn't do; the check compares each record with the original's fix-up of its own bytes. */
static int gscn_reloc(char *c, int size, int *n) {
    int pos = 16;
    NUMTL **mtls = NULL;
    int nummtl = 0;
    NUINSTANCE *inst = NULL;
    char *names = NULL;
    void **textures = NULL;
    int bad = 0;
    int got_texanims = 0;

    while (pos + 8 <= size) {
        unsigned int tag = F32(c, pos);
        int bsize = FI(c, pos + 4);
        char *d = c + pos + 8;
        int i, j;

        if (bsize < 0) {
            bsize = -bsize;
        }
        if (bsize < 8 || pos + bsize > size) {
            break;
        }
        switch (tag) {
        case 0x4c42544e: /* NTBL */
            names = d + 4;
            break;
        case 0x30545354: /* TST0: the textures' array laid over the descriptions */
            if (G.check_only) {
                break;
            }
            textures = FI(d, 0) > 0 ? (void **)(d + F32(d, 8)) : NULL;
            for (i = 0; i < nummtl; i++) {
                mtls[i]->anim_textures = textures;
            }
            break;
        case 0x3030534d: /* MS00 */
            nummtl = FI(d, 0);
            if (nummtl < 0 || d + 8 + (size_t)nummtl * 0x214 > c + size) {
                bad = 1;
                nummtl = 0;
                break;
            }
            free(mtls);
            mtls = (NUMTL **)calloc((size_t)(nummtl > 0 ? nummtl : 1), sizeof(NUMTL *));
            free(G.mtl_copy);
            G.mtl_copy = (char *)malloc((size_t)(nummtl > 0 ? nummtl : 1) * 0x214);
            memcpy(G.mtl_copy, d + 8, (size_t)nummtl * 0x214);
            G.mtl_n = nummtl;
            G.mtl_file = d + 8; /* in the copy; made the file's by bh_gscn_check */
            if (8 + nummtl * 0x214 > bsize) {
                G.mtl_overlap += (8 + nummtl * 0x214 - bsize + 0x213) / 0x214;
            }
            for (i = 0; i < nummtl; i++) {
                NUMTL *m = (NUMTL *)(G.mtl_copy + i * 0x214);

                mtls[i] = m;
                if (m->unknown_b4 != 0) {
                    m->shader = 0;
                }
                m->next = NULL;
            }
            for (i = 0; i < nummtl; i++) {
                NUMTL *m = mtls[i];

                if (m->attrib.alpha == 11) {
                    m->attrib.alpha = 0;
                }
                if (m->tid == -1) {
                    m->tid = 0;
                    m->unknown_24 = 0;
                    m->unknown_25 = 0;
                } else {
                    m->tid |= 0x8000;
                }
                m->renderplane = 0; /* NuMtlInsert's (its snext and slast are the game's list) */
                n[K_MTL]++;
            }
            break;
        case 0x304a424f: { /* OBJ0 */
            char *p = d;
            int cnt = FI(p, 0);

            p += 8;
            char *bend = c + pos + bsize;

            for (i = 0; i < cnt && !bad; i++) {
                int type;
                int ngeom;

                if (p + 24 > bend) {
                    bad = 1;
                    break;
                }
                type = FI(p, 16);
                ngeom = FI(p, 20);

                p += 20;
                if (type == 1 || type == 2) {
                    NUFACEONGEOM *prev = NULL;

                    p += 12;
                    for (j = 0; j < ngeom && !bad; j++) {
                        NUFACEONGEOM *g = (NUFACEONGEOM *)p;

                        if (p + 0x1c > bend) {
                            bad = 1;
                            break;
                        }
                        p += 0x1c;
                        if (prev != NULL) {
                            prev->next = g;
                        }
                        g->next = NULL;
                        g->mtl = g->mtl_id >= 0 && g->mtl_id < nummtl ? mtls[g->mtl_id] : NULL;
                        g->faceons = (NUFACEON *)p;
                        p += g->nfaceons * 0x18;
                        prev = g;
                        n[K_FACEON]++;
                    }
                } else if (type == 0) {
                    NUGEOM *prev = NULL;

                    p += 4 + 0xc + 12; /* ngeom, the exdata (the origin), three ints */
                    for (j = 0; j < ngeom && !bad; j++) {
                        NUGEOM *g = (NUGEOM *)p;

                        if (p + 0x98 > bend) {
                            bad = 1;
                            break;
                        }
                        p += 0x98;
                        if (prev != NULL) {
                            prev->next = g;
                        }
                        g->next = NULL;
                        g->mtl = g->mtl_id >= 0 && g->mtl_id < nummtl ? mtls[g->mtl_id] : NULL;
                        n[K_GEOM]++;
                        if (g->prim != NULL) {
                            NUGEOMPRIM *pr = (NUGEOMPRIM *)p;

                            g->prim = pr;
                            p += 0x50;
                            pr->unknown_0c = 1;
                            n[K_PRIM]++;
                            while (pr->next != NULL && p + 0x50 <= bend) {
                                pr->next = (NUGEOMPRIM *)p;
                                pr->next->unknown_0c = 1;
                                p += 0x50;
                                pr = pr->next;
                                n[K_PRIM]++;
                            }
                        }
                        if (g->vbset != NULL) {
                            int vsize = p + 4 <= bend ? FI(p, 0) : 0;

                            if (vsize < 4 || p + vsize > bend) {
                                bad = 1;
                                break;
                            }
                            g->vbset = (NUGEOMVBSET *)((char *)&g->vbset + (bh_intptr_t)g->vbset);
                            p += vsize;
                            n[K_VBSET]++;
                        }
                        prev = g;
                    }
                } else {
                    bad = 1;
                }
                p += 0x20; /* min, max, two ints */
                if (p > c + pos + bsize) {
                    bad = 1;
                }
            }
            break;
        }
        case 0x54534e49: /* INST */
            inst = (NUINSTANCE *)(d + 8);
            for (i = 0; i < FI(d, 0); i++) {
                inst[i].flags.visitest = 1;
                n[K_INST]++;
            }
            break;
        case 0x43455053: { /* SPEC: the specials over the file's records, as the original writes them */
            NUSPECIAL *sp = (NUSPECIAL *)(d + 8);
            char *fsp = d + 8;

            for (i = 0; i < FI(d, 0) && inst != NULL && names != NULL; i++) {
                int ix = FI(fsp, 0x40);
                int nameix = FI(fsp, 0x44);

                sp->mtx = inst[ix].mtx;
                sp->instance = &inst[ix];
                sp->name = names + nameix;
                sp++;
                fsp += 0x50;
                n[K_SPEC]++;
            }
            break;
        }
        case 0x30534154: { /* TAS0 (the first only, as the reader) */
            int nt = FI(d, 0);
            NUTEXANIM *t = (NUTEXANIM *)(d + 8);
            short *base = (short *)(d + 8 + nt * 0x20 + 4);

            if (got_texanims++ != 0) {
                break;
            }
            for (i = 0; i < nt && names != NULL; i++) {
                t[i].tids = base + (int)(bh_intptr_t)t[i].tids;
                t[i].succ = NULL;
                t[i].prev = NULL;
                for (j = 0; j < t[i].numtids; j++) {
                    t[i].tids[j] |= 0x8000;
                }
                t[i].ntaname = names + (int)(bh_intptr_t)t[i].ntaname;
                t[i].scriptname = names + (int)(bh_intptr_t)t[i].scriptname;
                j = (int)(bh_intptr_t)t[i].mtl;
                t[i].mtl = j >= 0 && j < nummtl ? mtls[j] : NULL;
                t[i].dynalloc = 0;
                n[K_TEXANIM]++;
            }
            for (i = 0; i < nt - 1; i++) {
                t[i].succ = &t[i + 1];
                t[i + 1].prev = &t[i];
            }
            break;
        }
        case 0x54524f50: { /* PORT */
            int np = *(short *)(d + 4), nr = *(short *)(d + 6), ni = *(short *)(d + 8);
            int npl = *(short *)(d + 10), npt = *(short *)(d + 12), npi = *(short *)(d + 14);
            short *instances = (short *)(d + 16);
            NUVEC4 *planes = (NUVEC4 *)((char *)instances + ni * 2);
            short *pindex = (short *)((char *)planes + npl * 16);
            NUVEC *points = (NUVEC *)((char *)pindex + npi * 2);
            NUROOM *rooms = (NUROOM *)((char *)points + npt * 12);
            NUPORTAL *portals = (NUPORTAL *)((char *)rooms + nr * 0x18);

            for (i = 0; i < np; i++) {
                portals[i].points = &points[(int)(bh_intptr_t)portals[i].points];
                n[K_PORTAL]++;
            }
            for (i = 0; i < nr; i++) {
                rooms[i].instances = &instances[(int)(bh_intptr_t)rooms[i].instances];
                rooms[i].plane_eqns = &planes[(int)(bh_intptr_t)rooms[i].plane_eqns];
                rooms[i].portals = &pindex[(int)(bh_intptr_t)rooms[i].portals];
                n[K_ROOM]++;
            }
            break;
        }
        case 0x33414c41: { /* ALA3 */
            int na = FI(d, 0);
            char **slots = (char **)(d + 8);

            for (i = 0; i < na; i++) {
                slots[i] = slots[i] != NULL ? (char *)slots + 4 * i + (bh_intptr_t)slots[i] : NULL;
                n[K_ALA3]++;
            }
            break;
        }
        }
        pos += bsize;
    }
    free(mtls);
    return bad;
}

/* the records (but ALA3's slots) by their place in the file, for gscn_map */
static GscnRec **gscn_sorted;
static int gscn_nsorted;
/* the materials' records in their order (where a block's materials run past its end, other records lie in them) */
static GscnRec **gscn_mtls;
static int gscn_nmtls;

static int gscn_cmp(const void *a, const void *b) {
    const char *x = (*(GscnRec *const *)a)->file, *y = (*(GscnRec *const *)b)->file;

    return x < y ? -1 : x > y;
}

static void gscn_sort(void) {
    int i;

    gscn_sorted = (GscnRec **)realloc(gscn_sorted, (size_t)(G.nrecs > 0 ? G.nrecs : 1) * sizeof(GscnRec *));
    gscn_mtls = (GscnRec **)realloc(gscn_mtls, (size_t)(G.nrecs > 0 ? G.nrecs : 1) * sizeof(GscnRec *));
    gscn_nsorted = 0;
    gscn_nmtls = 0;
    for (i = 0; i < G.nrecs; i++) {
        if (G.recs[i].kind == K_MTL) {
            gscn_mtls[gscn_nmtls++] = &G.recs[i];
        } else if (G.recs[i].kind != K_ALA3) {
            gscn_sorted[gscn_nsorted++] = &G.recs[i];
        }
    }
    qsort(gscn_sorted, (size_t)gscn_nsorted, sizeof(GscnRec *), gscn_cmp);
}

/* a pointer of the copy as ours: into a converted record (ours), into the texture ids (our copy), else into the file */
static bh_uintptr_t gscn_map(const char *f, const char *c, int size, bh_uintptr_t v) {
    int lo = 0, hi = gscn_nsorted;
    const char *fv;

    if (G.mtl_copy != NULL && v >= (bh_uintptr_t)G.mtl_copy && v < (bh_uintptr_t)G.mtl_copy + (bh_uintptr_t)G.mtl_n * 0x214) {
        bh_uintptr_t k = (v - (bh_uintptr_t)G.mtl_copy) / 0x214;

        return k < (bh_uintptr_t)gscn_nmtls ? (bh_uintptr_t)gscn_mtls[k]->conv + (v - (bh_uintptr_t)G.mtl_copy) % 0x214 : v;
    } else if (v < (bh_uintptr_t)c || v >= (bh_uintptr_t)c + (bh_uintptr_t)size) {
        return v;
    } else {
        fv = f + (v - (bh_uintptr_t)c);
    }
    while (lo < hi) { /* the last record starting at or before fv */
        int mid = (lo + hi) / 2;

        if (gscn_sorted[mid]->file <= fv) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo > 0 && fv < gscn_sorted[lo - 1]->file + gscn_sorted[lo - 1]->size) {
        return (bh_uintptr_t)gscn_sorted[lo - 1]->conv + (bh_uintptr_t)(fv - gscn_sorted[lo - 1]->file);
    }
    if (G.tids_file != NULL) {
        const char *t = c + ((const char *)G.tids_file - f);

        if (v >= (bh_uintptr_t)t && v <= (bh_uintptr_t)t + (bh_uintptr_t)G.ntids * 2) { /* the end too: no ids */
            return (bh_uintptr_t)G.tids_copy + (v - (bh_uintptr_t)t);
        }
    }
    return (bh_uintptr_t)f + (v - (bh_uintptr_t)c);
}

/* the fields the check leaves out: set by what the readers call (NuMtlInsert's list, the environments), by the
 * blocks read after (IABL's instance animations), or by the game meanwhile (a level loads in the background:
 * NuMtlAnimate moves the listed materials' layer offsets each frame, NuTexAnimProcess an animated material's tid,
 * bit 15 set, and the description's copy of it, NTA_SETTEX); rec: the original's record */
static int gscn_skip(int kind, int off, unsigned int ref, const char *rec) {
    int uv = (int)(offsetof(NUMTL, desc) + offsetof(NUSHADERMTLDESC, layer_uv));
    int animated = kind == K_MTL && (F32(rec, (int)offsetof(NUMTL, tid) & ~3) & 0x8000) != 0;

    switch (kind) {
    case K_MTL:
        return off == 0x28 || off == 0x2c || (off >= uv && off < uv + (int)sizeof(float[4][2])) || /* snext, slast */
               (animated && (off == (int)offsetof(NUMTL, tid) ||
                             off == (int)(offsetof(NUMTL, desc) + offsetof(NUSHADERMTLDESC, unknown_004))));
    case K_TEXANIM:
        return off == 0x14; /* env */
    case K_INST:
        return off == 0x48 && ref != 0; /* anim: IABL's */
    }
    return 0;
}

/* At the end of the blocks (nugscn.c's NuGScnLoadFix): each converted record as the readers left it against the
 * copy's; an S line appended to BH_DAT_CHECK's file. */
void bh_gscn_check(const void *file, int size) {
    const char *out = getenv("BH_DAT_CHECK");
    char *c;
    int n[K_N] = {0};
    int fixed_ok[K_N] = {0}, fixed_bad[K_N] = {0}, conv_n[K_N] = {0};
    int bad, i, k, total_bad = 0;
    FILE *fp;

    if (!G.on || out == NULL || size <= 0) {
        return;
    }
    c = (char *)malloc((size_t)size);
    if (c == NULL) {
        return;
    }
    memcpy(c, file, (size_t)size);
    G.mtl_n = 0;
    G.mtl_overlap = 0;
    bad = gscn_reloc(c, size, n);
    gscn_sort();
    for (i = 0; i < G.nrecs; i++) {
        const GscnRec *r = &G.recs[i];
        const char *ref = c + (r->file - (const char *)file);
        int len = r->size;

        if (r->kind == K_MTL && G.mtl_copy != NULL && ref >= G.mtl_file && ref < G.mtl_file + G.mtl_n * 0x214) {
            ref = G.mtl_copy + (ref - G.mtl_file);
        }
        int ok = 1, o;

        conv_n[r->kind]++;
        for (o = 0; o + 4 <= len; o += 4) {
            unsigned int cv = F32(r->conv, o), rv = F32(ref, o);

            if (cv != rv && (unsigned int)gscn_map((const char *)file, c, size, rv) != cv &&
                !gscn_skip(r->kind, o, rv, ref)) {
                if (ok && fixed_bad[r->kind] < 3) {
                    fprintf(stderr, "bh: scene %s: %s %d differs at +0x%x: 0x%08x, the original 0x%08x\n",
                            G.name != NULL ? G.name : "?", kind_names[r->kind], conv_n[r->kind] - 1, o, cv, rv);
                }
                ok = 0;
            }
        }
        if (ok) {
            fixed_ok[r->kind]++;
        } else {
            fixed_bad[r->kind]++;
        }
    }
    free(c);
    fp = fopen(out, "a");
    if (fp == NULL) {
        return;
    }
    fprintf(fp, "S %s %d bytes:", G.name != NULL ? G.name : "?", size);
    for (k = 0; k < K_N; k++) {
        int fixed_count = n[k]; /* the copy's records of the kind */

        if (conv_n[k] == 0 && fixed_count == 0) {
            continue;
        }
        fprintf(fp, " %s %d", kind_names[k], conv_n[k]);
        if (conv_n[k] != fixed_count) {
            fprintf(fp, "/%d", fixed_count);
            total_bad++;
        }
        if (G.conv_bad[k] != 0 && k != K_SPEC && k != K_ALA3) {
            fprintf(fp, " conv-FAIL %d", G.conv_bad[k]);
            total_bad += G.conv_bad[k];
        }
        if (fixed_bad[k] != 0) {
            fprintf(fp, " FAIL %d", fixed_bad[k]);
            total_bad += fixed_bad[k];
        }
    }
    if (bad) {
        fprintf(fp, " parse-FAIL");
        total_bad++;
    }
    if (G.mtl_overlap != 0) {
        fprintf(fp, " mtl-overlap %d", G.mtl_overlap);
    }
    if (G.ndisp != 0) {
        fprintf(fp, " disp %d in-place", G.ndisp); /* the original's fix-up itself (i686), nothing to compare */
    }
    if (G.heap != 0) {
        fprintf(fp, " heap %d", G.heap);
    }
    /* the converted structs' bytes here and on x86_64, and the scene buffer's room left after the blocks */
    fprintf(fp, " converted %u x86_64 %u room %d", (unsigned int)G.bytes, (unsigned int)G.bytes64, bh_scene_room());
    fprintf(fp, " %s\n", total_bad == 0 ? "OK" : "FAIL");
    fclose(fp);
}
