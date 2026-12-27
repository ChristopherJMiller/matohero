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
 * The display scene (a DISP block, FixDisplayScene; an object's, ghg.c) is converted too (bh_disp_convert, below),
 * though no file in bionicle.dat has one (docs/64bit.md 5, step 9): for data the game doesn't ship, tested with made-up
 * scenes (tools/dispscene.py). Its records are kinds of their own in the check (`ds` on), compared with the original's
 * fix-up of the copy's display scene; the S line counts the display scenes (`disp N`), and bh_gscn_check_load counts
 * the blocks too, so BH_DAT_CHECK_LOAD=nup names every scene that has one. */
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

/* the seven readers' kinds, then the display scene's (K_DS on; its geometry, primitives, face-ons and materials of its
 * own counted with the others) */
enum { K_MTL, K_GEOM, K_PRIM, K_FACEON, K_VBSET, K_INST, K_SPEC, K_TEXANIM, K_ROOM, K_PORTAL, K_ALA3, K_DS, K_ITEM,
       K_CLIPOBJ, K_SPECOBJ, K_SORTPRI, K_DLISTP, K_DLIST, K_RSTATE, K_GSTATE, K_GCALL, K_DLSET, K_DLSETP, K_N };
static const char *const kind_names[K_N] = {"mtl", "geom", "prim", "faceon", "vbset", "inst", "spec", "texanim",
                                           "room", "portal", "ala3", "ds", "item", "clipobj", "specobj", "sortpri",
                                           "dlistp", "dlist", "rstate", "gstate", "gcall", "dlset", "dlsetp"};
/* the records' sizes in the file (cl's i686 layout; dlistp and dlsetp: a slot of the pointer arrays) */
static const int file_sizes[K_N] = {0x214, 0x98, 0x50, 0x1c, 0x2c, 0x50, 0x4c, 0x20, 0x18, 0x20, 4,
                                    0x90, 0x10, 0xc, 0xd0, 0x24, 4, 0x44, 0x34, 0x198, 0x38, 0x10, 4};

/* the converted structs' sizes on x86_64 (clang's layout; checked there), for the memory each scene's conversion takes
 * there, measured on i686 too */
enum { X64_MTL = 592, X64_GEOM = 208, X64_PRIM = 88, X64_FACEON = 40, X64_VBSET = 88 /* to counts */, X64_INST = 88,
       X64_SPEC = 88, X64_TEXANIM = 64, X64_ROOM = 40, X64_PORTAL = 40, X64_PTR = 8 };
/* the display scene's */
enum { X64_DS = 264, X64_ITEM = 24, X64_CLIPOBJ = 24, X64_SPECOBJ = 240, X64_SORTPRI = 72, X64_DLIST = 112,
       X64_RSTATE = 64, X64_GSTATE = 472, X64_GCALL = 64, X64_DLSET = 32 };
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8
typedef char gscn_x64_sizes[sizeof(NUMTL) == X64_MTL && sizeof(NUGEOM) == X64_GEOM && sizeof(NUGEOMPRIM) == X64_PRIM &&
                            sizeof(NUFACEONGEOM) == X64_FACEON && offsetof(NUGEOMVBSET, counts) == X64_VBSET &&
                            sizeof(NUINSTANCE) == X64_INST && sizeof(NUSPECIAL) == X64_SPEC &&
                            sizeof(NUTEXANIM) == X64_TEXANIM && sizeof(NUROOM) == X64_ROOM &&
                            sizeof(NUPORTAL) == X64_PORTAL ? 1 : -1];
typedef char gscn_x64_disp_sizes[sizeof(NUDISPLAYSCENE) == X64_DS && sizeof(NUDISPLAYLISTITEM) == X64_ITEM &&
                                 sizeof(NUCLIPOBJECT) == X64_CLIPOBJ && sizeof(NUSPECIALOBJECT) == X64_SPECOBJ &&
                                 sizeof(NUSORTPRI) == X64_SORTPRI && sizeof(NUDISPLAYLIST) == X64_DLIST &&
                                 sizeof(NURNDRSTATE) == X64_RSTATE && sizeof(NUGLOBALRNDRSTATE) == X64_GSTATE &&
                                 sizeof(NUGEOMCALLPC) == X64_GCALL && sizeof(NUGEOMDLSET) == X64_DLSET ? 1 : -1];
#endif

/* ---- the conversions' record (for the check) ---- */

typedef struct {
    int kind;
    const char *file; /* the file's record (SPEC: where the original writes the special) */
    void *conv;
    int size; /* in the file */
    int disp; /* a display scene's record */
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
    int ndisp;       /* display scenes (DISP blocks): none shipped (bh_gscn_disp converts them) */
    int in_disp;     /* the display scene's records: their pointer fields hold offsets until FixDisplayScene's */
    /* the scene's materials (MS00), the file's record and ours, for a display scene's material items */
    const char **mtl_files;
    NUMTL **mtl_convs;
    int nmtlmap, maxmtlmap;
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
    if (kind == K_SPEC || kind == K_ALA3 || G.in_disp) {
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
    G.recs[G.nrecs].disp = G.in_disp;
    G.nrecs++;
}

/* ---- the converters (nugscn.c's GSCN_ macros) ---- */

NUMTL *bh_gscn_mtl(const void *f) {
    NUMTL *m = (NUMTL *)gscn_alloc(sizeof(NUMTL), X64_MTL);

    bh_mtl_from_file(m, (const char *)f);
    gscn_rec(K_MTL, f, m, file_sizes[K_MTL]);
    if (G.nmtlmap == G.maxmtlmap) {
        G.maxmtlmap = G.maxmtlmap ? 2 * G.maxmtlmap : 256;
        G.mtl_files = (const char **)realloc((void *)G.mtl_files, (size_t)G.maxmtlmap * sizeof(char *));
        G.mtl_convs = (NUMTL **)realloc(G.mtl_convs, (size_t)G.maxmtlmap * sizeof(NUMTL *));
    }
    G.mtl_files[G.nmtlmap] = (const char *)f;
    G.mtl_convs[G.nmtlmap++] = m;
    return m;
}

/* a geometry's fields, the pointers as the file has them (OBJ0's, and a display scene's) */
static void gscn_geom_fields(NUGEOM *g, const void *f) {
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
}

NUGEOM *bh_gscn_geom(const void *f) {
    NUGEOM *g = (NUGEOM *)gscn_alloc(sizeof(NUGEOM), X64_GEOM);

    gscn_geom_fields(g, f);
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
    G.in_disp = 0;
    G.nmtlmap = 0;
    G.on = out != NULL && *out != '\0' && CHECK_I686;
}

/* ---- the display scene (a DISP block; an object's display scene): none shipped (docs/64bit.md 5, step 9) ---- */

/* The original's FixDisplayScene (nugscn.c) fixes up a display scene in place: its pointer fields are offsets from
 * the field (FIXUP), an item's next an offset from the item, and it walks NUDISPLAYSCENE (0x90 bytes in cl's i686
 * layout), its items (NUDISPLAYLISTITEM, 0x10, to the 0x8e that ends them), clip objects (NUCLIPOBJECT), specials
 * (NUSPECIALOBJECT, 0xd0), sort priorities (NUSORTPRI), the materials' lists (NUDISPLAYLIST through an array of
 * pointers, each with its NURNDRSTATE), its render state (NUGLOBALRNDRSTATE), and through the items the geometry calls
 * (NUGEOMCALLPC) with their geometry (NUGEOM: its first primitive, NUGEOMPRIM, and its NUGEOMDLSET with an array of
 * pointers), face-on geometry (NUFACEONGEOM) and materials (NUMTL, NuMtlUpdate's). bh_disp_convert makes a struct of
 * the port's own for each of those records, in two passes over the file: the first finds them as FixDisplayScene's
 * walk does (each once: geometry shared by two calls is one record), the second fills them, a pointer field holding the
 * same offset as the file's but in the port's layout (the converted target's address less the converted field's, or
 * the item's for an item's next; a target that isn't one of the records stays where the file has it: the strings, the
 * index, flag and float arrays, the face-ons, the blend data), fields FixDisplayScene leaves alone as the file has
 * them. The caller then runs the original's FixDisplayScene on the converted scene, which turns those offsets into
 * the same pointers as on the file, in its own order of steps (NuMtlUpdate, the geometry's materials, the materials'
 * lists, NuDisplaySceneAdd). The file is not written by the conversion; the game writes its run-time bits into the
 * arrays it keeps where the file has them (mtl_used, clip_used, visibility_flags), as the original does. */

/* the file's records, cl's i686 layout */
enum { DS_SIZE = 0x90, ITEM_SIZE = 0x10, CLIPOBJ_SIZE = 0xc, SPECOBJ_SIZE = 0xd0, SORTPRI_SIZE = 0x24,
       DLIST_SIZE = 0x44, RSTATE_SIZE = 0x34, GSTATE_SIZE = 0x198, GCALL_SIZE = 0x38, DLSET_SIZE = 0x10,
       GEOM_SIZE = 0x98, PRIM_SIZE = 0x50, FACEON_SIZE = 0x1c, MTL_SIZE = 0x214 };

#define F16(p, o) (*(const unsigned short *)((const char *)(p) + (o)))
#define F8(p, o) (*(const unsigned char *)((const char *)(p) + (o)))
/* the byte offset of the bit-field word that follows field */
#define BITS_AFTER(T, field) (offsetof(T, field) + sizeof(((T *)0)->field))
/* a run of fields copied as RUN copies it must be as long here as in the file */
#define RUN_LEN_OK(T, first, last, len) (offsetof(T, last) + sizeof(((T *)0)->last) - offsetof(T, first) == (len))
typedef char disp_runs_ok[RUN_LEN_OK(NUSPECIALOBJECT, mtx, sphere, 0xb0) &&
                          RUN_LEN_OK(NUGLOBALRNDRSTATE, ambient_intensity, specular_intensity, 0xa4) &&
                          RUN_LEN_OK(NUGLOBALRNDRSTATE, view, proj_32, 0x54) &&
                          RUN_LEN_OK(NUGLOBALRNDRSTATE, fog_enabled, fog_density, 0x14) &&
                          RUN_LEN_OK(NUGLOBALRNDRSTATE, vpx, reflection, 0x14) &&
                          RUN_LEN_OK(NURNDRSTATE, lights_id, reflection_id, 0x10) &&
                          RUN_LEN_OK(NUGEOMCALLPC, unknown_00, unknown_00, 0x20) &&
                          RUN_LEN_OK(NUGEOMCALLPC, unknown_24, unknown_24, 0x10) ? 1 : -1];
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
/* where pointers are 4 bytes the port's structs are cl's records */
typedef char disp_i686_layout[sizeof(NUDISPLAYSCENE) == DS_SIZE && sizeof(NUDISPLAYLISTITEM) == ITEM_SIZE &&
                              sizeof(NUCLIPOBJECT) == CLIPOBJ_SIZE && sizeof(NUSPECIALOBJECT) == SPECOBJ_SIZE &&
                              sizeof(NUSORTPRI) == SORTPRI_SIZE && sizeof(NUDISPLAYLIST) == DLIST_SIZE &&
                              sizeof(NURNDRSTATE) == RSTATE_SIZE && sizeof(NUGLOBALRNDRSTATE) == GSTATE_SIZE &&
                              sizeof(NUGEOMCALLPC) == GCALL_SIZE && sizeof(NUGEOMDLSET) == DLSET_SIZE &&
                              offsetof(NUDISPLAYSCENE, bounds) == 0x38 && offsetof(NUDISPLAYSCENE, specials) == 0x70 &&
                              BITS_AFTER(NUDISPLAYSCENE, specials) == 0x74 && offsetof(NUDISPLAYSCENE, mtl_anims) == 0x8c &&
                              offsetof(NUSPECIALOBJECT, RigidBody) == 0xcc && BITS_AFTER(NUSORTPRI, dlist_next) == 0x14 &&
                              offsetof(NUSORTPRI, mtl_first) == 0x22 && BITS_AFTER(NUDISPLAYLIST, texture_slots) == 0x20 &&
                              offsetof(NUDISPLAYLIST, expansion_6) == 0x40 && offsetof(NURNDRSTATE, global_id) == 0x20 &&
                              offsetof(NUGLOBALRNDRSTATE, reflection_state) == 0x18c && offsetof(NUGEOMCALLPC, geom) == 0x20 &&
                              offsetof(NUGEOMCALLPC, unknown_34) == 0x34 ? 1 : -1];
#endif

/* a converted record (or array of n): the file's, ours */
typedef struct {
    const char *file;
    char *conv;
    int n, fsize, csize, kind;
    int walked; /* items: the first walked ones are FixDisplayScene's (their next fixed up) */
} DispRec;

typedef struct {
    BhDispAlloc alloc;
    void *ctx;
    const char *const *mtl_files; /* the materials converted already: the file's records and ours */
    NUMTL *const *mtls;
    int nmtls;
    const char *what, *name;
    int check; /* the scene's check (bh_gscn_disp) */
    DispRec *recs;
    int nrecs, maxrecs;
    int interior; /* pointers into a record past its start (where the layouts differ) */
} DispConv;

/* a self-relative field's target in the file (NULL for 0), and an item's next (relative to the item) */
static const char *disp_target(const char *f, int o) {
    int v = FI(f, o);

    return v != 0 ? f + o + v : NULL;
}

static const char *disp_item_target(const char *item) {
    int v = FI(item, 4);

    return v != 0 ? item + v : NULL;
}

static DispRec *disp_find(DispConv *cv, const char *a, int *idx, int *off) {
    int i;

    for (i = cv->nrecs - 1; i >= 0; i--) {
        DispRec *r = &cv->recs[i];

        if (a >= r->file && a < r->file + (size_t)r->n * r->fsize) {
            *idx = (int)((a - r->file) / r->fsize);
            *off = (int)((a - r->file) % r->fsize);
            return r;
        }
    }
    return NULL;
}

/* a record's field at the file's offset off in ours: the same offset where the layouts are the same */
static int disp_off(DispConv *cv, int off) {
    if (off == 0 || sizeof(void *) == 4) {
        return off;
    }
    if (cv->interior++ == 0) {
        fprintf(stderr, "bh: %s %s: a display scene's pointer into a record past its start; its start taken\n",
                cv->what, cv->name != NULL ? cv->name : "?");
    }
    return 0;
}

/* where a file address is in the converted scene: a converted record (a material converted already), or the file */
static char *disp_map(DispConv *cv, const char *a) {
    DispRec *r;
    int i, idx, off;

    if (a == NULL) {
        return NULL;
    }
    for (i = 0; i < cv->nmtls; i++) {
        if (cv->mtl_files[i] != NULL && a >= cv->mtl_files[i] && a < cv->mtl_files[i] + MTL_SIZE) {
            return (char *)cv->mtls[i] + disp_off(cv, (int)(a - cv->mtl_files[i]));
        }
    }
    r = disp_find(cv, a, &idx, &off);
    if (r != NULL) {
        return r->conv + (size_t)idx * r->csize + disp_off(cv, off);
    }
    return (char *)a;
}

/* a pointer field the original fixes up: its target's offset from the field (from the item for an item's next) */
static void disp_set(DispConv *cv, void *field, const void *from, const char *target) {
    char *t = disp_map(cv, target);

    *(void **)field = t != NULL ? (void *)((bh_intptr_t)t - (bh_intptr_t)from) : NULL;
}

#define DSET(cv, field, f, o) disp_set(cv, &(field), &(field), disp_target(f, o))

/* the record (array) of kind at file, once */
static DispRec *disp_add(DispConv *cv, int kind, const char *file, int n, int fsize, size_t csize, size_t csize64) {
    DispRec *r;
    int idx, off;

    if (file == NULL || n <= 0) {
        return NULL;
    }
    r = disp_find(cv, file, &idx, &off);
    if (r != NULL) {
        return r; /* found already (as itself, or inside another: an item of the items' array) */
    }
    if (cv->nrecs == cv->maxrecs) {
        cv->maxrecs = cv->maxrecs ? 2 * cv->maxrecs : 64;
        cv->recs = (DispRec *)realloc(cv->recs, (size_t)cv->maxrecs * sizeof(DispRec));
    }
    r = &cv->recs[cv->nrecs++];
    r->file = file;
    r->n = n;
    r->fsize = fsize;
    r->csize = (int)csize;
    r->kind = kind;
    r->walked = 0;
    r->conv = (char *)cv->alloc(cv->ctx, (size_t)n * csize, (size_t)n * csize64);
    return r;
}

static int disp_is_mtl(DispConv *cv, const char *a) {
    int i;

    for (i = 0; i < cv->nmtls; i++) {
        if (cv->mtl_files[i] == a) {
            return 1;
        }
    }
    return 0;
}

/* pass 1: the records, as FixDisplayScene's walk reaches them */
static void disp_find_records(DispConv *cv, const char *f) {
    const char *p;
    DispRec *items;
    int i, n;

    disp_add(cv, K_DS, f, 1, DS_SIZE, sizeof(NUDISPLAYSCENE), X64_DS);
    p = disp_target(f, 0x08);
    items = NULL;
    if (p != NULL) {
        for (n = 0; F8(p, n * ITEM_SIZE) != 0x8e; n++) {
        }
        /* to the terminator, or nitems if more (NuDisplaySceneAddPS's loop) */
        items = disp_add(cv, K_ITEM, p, FI(f, 4) > n + 1 ? FI(f, 4) : n + 1, ITEM_SIZE, sizeof(NUDISPLAYLISTITEM),
                         X64_ITEM);
        items->walked = n;
    }
    disp_add(cv, K_CLIPOBJ, disp_target(f, 0x14), FI(f, 0x10), CLIPOBJ_SIZE, sizeof(NUCLIPOBJECT), X64_CLIPOBJ);
    disp_add(cv, K_SPECOBJ, disp_target(f, 0x70), FI(f, 0x6c), SPECOBJ_SIZE, sizeof(NUSPECIALOBJECT), X64_SPECOBJ);
    p = disp_target(f, 0x64);
    if (disp_add(cv, K_SORTPRI, p, FI(f, 0x60), SORTPRI_SIZE, sizeof(NUSORTPRI), X64_SORTPRI) != NULL) {
        for (i = 0; i < FI(f, 0x60); i++) {
            disp_add(cv, K_ITEM, disp_target(p + i * SORTPRI_SIZE, 4), 1, ITEM_SIZE, sizeof(NUDISPLAYLISTITEM), X64_ITEM);
        }
    }
    p = disp_target(f, 0x54);
    if (disp_add(cv, K_DLISTP, p, (int)F32(f, 0x4c), 4, sizeof(void *), X64_PTR) != NULL) {
        for (i = 0; i < (int)F32(f, 0x4c); i++) {
            const char *dm = disp_target(p, 4 * i);

            if (disp_add(cv, K_DLIST, dm, 1, DLIST_SIZE, sizeof(NUDISPLAYLIST), X64_DLIST) != NULL) {
                disp_add(cv, K_RSTATE, disp_target(dm, 8), 1, RSTATE_SIZE, sizeof(NURNDRSTATE), X64_RSTATE);
                /* its items: in the items' array, or of their own (NuDisplayListCreate's firsts) */
                disp_add(cv, K_ITEM, disp_target(dm, 0xc), 1, ITEM_SIZE, sizeof(NUDISPLAYLISTITEM), X64_ITEM);
                disp_add(cv, K_ITEM, disp_target(dm, 0x10), 1, ITEM_SIZE, sizeof(NUDISPLAYLISTITEM), X64_ITEM);
                disp_add(cv, K_ITEM, disp_target(dm, 0x18), 1, ITEM_SIZE, sizeof(NUDISPLAYLISTITEM), X64_ITEM);
            }
        }
    }
    disp_add(cv, K_GSTATE, disp_target(f, 0x80), 1, GSTATE_SIZE, sizeof(NUGLOBALRNDRSTATE), X64_GSTATE);
    for (i = 0; items != NULL && i < items->walked; i++) {
        const char *tag = items->file + i * ITEM_SIZE;
        const char *t = disp_item_target(tag);

        if (t == NULL) {
            continue;
        }
        switch (F8(tag, 0)) {
        case 0x80: /* a material (NuMtlUpdate's): the scene's (or the object's), else one of the display scene's own */
            if (!disp_is_mtl(cv, t)) {
                disp_add(cv, K_MTL, t, 1, MTL_SIZE, sizeof(NUMTL), X64_MTL);
            }
            break;
        case 0x82: { /* a geometry call, its geometry (once: FixDisplayGeomCall's pcflags bit) */
            const char *g = disp_target(t, 0x20);
            int idx, off;

            disp_add(cv, K_GCALL, t, 1, GCALL_SIZE, sizeof(NUGEOMCALLPC), X64_GCALL);
            if (g == NULL || disp_find(cv, g, &idx, &off) != NULL) {
                break;
            }
            disp_add(cv, K_GEOM, g, 1, GEOM_SIZE, sizeof(NUGEOM), X64_GEOM);
            if ((F32(g, 0x40) & 1) == 0) {
                const char *s = disp_target(g, 0x38);

                disp_add(cv, K_PRIM, disp_target(g, 0x2c), 1, PRIM_SIZE, sizeof(NUGEOMPRIM), X64_PRIM);
                if (disp_add(cv, K_DLSET, s, 1, DLSET_SIZE, sizeof(NUGEOMDLSET), X64_DLSET) != NULL) {
                    disp_add(cv, K_DLSETP, disp_target(s, 4), FI(s, 0), 4, sizeof(void *), X64_PTR);
                }
            }
            break;
        }
        case 0x8f:
            disp_add(cv, K_FACEON, t, 1, FACEON_SIZE, sizeof(NUFACEONGEOM), X64_FACEON);
            break;
        }
    }
}

static void disp_rstate(NURNDRSTATE *s, const char *f) {
    s->gs_bot = FI(f, 0);
    s->gs_top = FI(f, 4);
    s->mtl = (NUMTL *)RAW(f, 8);
    s->unused = F16(f, 0xc);
    s->mpg = (unsigned char *)RAW(f, 0x10);
    s->tid = FI(f, 0x14);
    s->gs_ptr = FI(f, 0x18);
    s->texture_slots = F16(f, 0x1c);
    s->konst_id = (short)F16(f, 0x1e);
    s->global_id = FI(f, 0x20);
    RUN(s, NURNDRSTATE, lights_id, f, 0x24, 0x10);
}

/* pass 2: one record of r (element i) from the file */
static void disp_fill(DispConv *cv, DispRec *r, int i) {
    const char *f = r->file + (size_t)i * r->fsize;
    char *c = r->conv + (size_t)i * r->csize;
    int j;

    switch (r->kind) {
    case K_DS: {
        NUDISPLAYSCENE *d = (NUDISPLAYSCENE *)c;

        DSET(cv, d->name, f, 0x00);
        d->nitems = FI(f, 4);
        DSET(cv, d->items, f, 0x08);
        d->CRC = FI(f, 0xc);
        d->nclip_objects = FI(f, 0x10);
        DSET(cv, d->clip_objects, f, 0x14);
        DSET(cv, d->nclip_items, f, 0x18);
        DSET(cv, d->cliptags, f, 0x1c);
        DSET(cv, d->tagoffset, f, 0x20);
        DSET(cv, d->mtl_clip, f, 0x24);
        DSET(cv, d->clip_range, f, 0x28);
        DSET(cv, d->farclip, f, 0x2c);
        DSET(cv, d->clip_used[0], f, 0x30);
        DSET(cv, d->clip_used[1], f, 0x34);
        d->bounds.nspheres = FI(f, 0x38); /* FixDisplayScene copies the caller's bounds over these, if it has some */
        d->bounds.nbounds = FI(f, 0x3c);
        d->bounds.spheres = (NUVEC4 *)RAW(f, 0x40);
        d->bounds.boxes = (NUVEC4 *)RAW(f, 0x44);
        DSET(cv, d->visibility_flags, f, 0x48);
        d->nmtls = F32(f, 0x4c);
        d->mtls = (NUMTL **)RAW(f, 0x50); /* the caller's */
        DSET(cv, d->dlist_mtls, f, 0x54);
        DSET(cv, d->mtl_used[0], f, 0x58);
        DSET(cv, d->mtl_used[1], f, 0x5c);
        d->nsort_pris = FI(f, 0x60);
        DSET(cv, d->sort_pris, f, 0x64);
        d->nstaticinstances = F32(f, 0x68);
        d->nspecials = FI(f, 0x6c);
        DSET(cv, d->specials, f, 0x70);
        memcpy(c + BITS_AFTER(NUDISPLAYSCENE, specials), f + 0x74, 4);
        d->gscene = (NUGSCN *)RAW(f, 0x78);
        DSET(cv, d->ps, f, 0x7c);
        DSET(cv, d->local_state, f, 0x80);
        d->NumInstances = F32(f, 0x84);
        DSET(cv, d->SpecialFlags, f, 0x88);
        d->mtl_anims = RAW(f, 0x8c);
        break;
    }
    case K_ITEM: {
        NUDISPLAYLISTITEM *it = (NUDISPLAYLISTITEM *)c;

        it->type = F8(f, 0);
        it->id = F8(f, 1);
        it->size = F16(f, 2);
        if (i < r->walked) {
            disp_set(cv, &it->next, it, disp_item_target(f));
        } else {
            it->next = RAW(f, 4); /* past the walk: as the file has it */
        }
        it->p[0] = F32(f, 8);
        it->p[1] = F32(f, 0xc);
        break;
    }
    case K_CLIPOBJ: {
        NUCLIPOBJECT *o = (NUCLIPOBJECT *)c;

        o->nclip_items = F32(f, 0);
        DSET(cv, o->mtls, f, 4);
        DSET(cv, o->items, f, 8);
        break;
    }
    case K_SPECOBJ: {
        NUSPECIALOBJECT *o = (NUSPECIALOBJECT *)c;

        RUN(o, NUSPECIALOBJECT, mtx, f, 0, 0xb0);
        DSET(cv, o->clip_objects, f, 0xb0);
        DSET(cv, o->name, f, 0xb4);
        o->flags = F32(f, 0xb8);
        DSET(cv, o->clip_range, f, 0xbc);
        o->instance_ix = FI(f, 0xc0);
        o->anim = (NUINSTANIM *)SID(f, 0xc4); /* an index (-1: none) until IABL's ReadInstAnimBlockDlist */
        o->wind_speed = (short)F16(f, 0xc8);
        o->wind_scale = (short)F16(f, 0xca);
        o->RigidBody = RAW(f, 0xcc);
        break;
    }
    case K_SORTPRI: {
        NUSORTPRI *o = (NUSORTPRI *)c;

        o->sort_pri = FI(f, 0);
        DSET(cv, o->items, f, 4);
        o->sys_next = (NUSORTPRI *)RAW(f, 8);
        o->sys_last = (NUSORTPRI *)RAW(f, 0xc);
        DSET(cv, o->dlist_next, f, 0x10);
        memcpy(c + BITS_AFTER(NUSORTPRI, dlist_next), f + 0x14, 4);
        o->mtl = (NUMTL *)RAW(f, 0x18);
        DSET(cv, o->display_scene, f, 0x1c);
        o->nmtls = F16(f, 0x20);
        o->mtl_first = F16(f, 0x22);
        break;
    }
    case K_DLISTP: /* the whole array; each slot an offset from itself */
        for (j = 0; j < r->n; j++) {
            disp_set(cv, c + j * sizeof(void *), c + j * sizeof(void *), disp_target(f, 4 * j));
        }
        break;
    case K_DLIST: {
        NUDISPLAYLIST *o = (NUDISPLAYLIST *)c;

        DSET(cv, o->dlist, f, 0);
        o->mtl_id = FI(f, 4);
        DSET(cv, o->state, f, 8);
        DSET(cv, o->mtl_item, f, 0xc);
        DSET(cv, o->first, f, 0x10);
        o->mtl_last = (NUDISPLAYLISTITEM *)RAW(f, 0x14);
        DSET(cv, o->dyn_geom, f, 0x18);
        o->texture_slots = F32(f, 0x1c);
        memcpy(c + BITS_AFTER(NUDISPLAYLIST, texture_slots), f + 0x20, 4);
        o->add_item = (NUDISPLAYLISTITEM *)RAW(f, 0x24);
        o->scene_first[0] = (NUDISPLAYLISTITEM *)RAW(f, 0x28);
        o->scene_first[1] = (NUDISPLAYLISTITEM *)RAW(f, 0x2c);
        o->scene_next = (NUDISPLAYLISTITEM *)RAW(f, 0x30);
        o->scene_buffer = FI(f, 0x34);
        o->nscene_items = FI(f, 0x38);
        o->expansion_5 = FI(f, 0x3c);
        o->expansion_6 = FI(f, 0x40);
        break;
    }
    case K_RSTATE:
        disp_rstate((NURNDRSTATE *)c, f);
        break;
    case K_GSTATE: { /* the run-time caches: their pointers as the file has them */
        NUGLOBALRNDRSTATE *o = (NUGLOBALRNDRSTATE *)c;

        disp_rstate(&o->state, f);
        o->light_state = RAW(f, 0x34);
        RUN(o, NUGLOBALRNDRSTATE, ambient_intensity, f, 0x38, 0xa4);
        o->lights_state_diffuse = RAW(f, 0xdc);
        o->lights_state_specular = RAW(f, 0xe0);
        o->lights_state_fx = RAW(f, 0xe4);
        o->const_alpha_enabled = F32(f, 0xe8);
        RUN(o, NUGLOBALRNDRSTATE, const_alpha, f, 0xec, 4);
        o->const_alpha_mtl = (NUMTL *)RAW(f, 0xf0);
        o->const_tint_enabled = F32(f, 0xf4);
        RUN(o, NUGLOBALRNDRSTATE, const_tint, f, 0xf8, 0xc);
        o->camera_state = RAW(f, 0x104);
        RUN(o, NUGLOBALRNDRSTATE, view, f, 0x108, 0x54);
        o->fog_state = RAW(f, 0x15c);
        RUN(o, NUGLOBALRNDRSTATE, fog_enabled, f, 0x160, 0x14);
        o->konst_state = RAW(f, 0x174);
        RUN(o, NUGLOBALRNDRSTATE, vpx, f, 0x178, 0x14);
        o->reflection_state = RAW(f, 0x18c);
        RUN(o, NUGLOBALRNDRSTATE, pad, f, 0x190, 8);
        break;
    }
    case K_GCALL: {
        NUGEOMCALLPC *o = (NUGEOMCALLPC *)c;

        RUN(o, NUGEOMCALLPC, unknown_00, f, 0, 0x20);
        DSET(cv, o->geom, f, 0x20);
        RUN(o, NUGEOMCALLPC, unknown_24, f, 0x24, 0x10);
        DSET(cv, o->unknown_34, f, 0x34);
        break;
    }
    case K_GEOM: {
        NUGEOM *g = (NUGEOM *)c;

        gscn_geom_fields(g, f);
        if ((F32(f, 0x40) & 1) == 0) { /* FixDisplayGeomCall's (fixed up already where the bit is set) */
            DSET(cv, g->prim, f, 0x2c);
            DSET(cv, g->vbset, f, 0x38); /* a NUGEOMDLSET */
        }
        break;
    }
    case K_PRIM: {
        NUGEOMPRIM *p = (NUGEOMPRIM *)c;

        p->next = (NUGEOMPRIM *)RAW(f, 0); /* FixDisplayGeomCall fixes up the first only */
        RUN(p, NUGEOMPRIM, type, f, 4, 0x50 - 4);
        break;
    }
    case K_DLSET: {
        NUGEOMDLSET *s = (NUGEOMDLSET *)c;

        s->n = FI(f, 0);
        DSET(cv, s->items, f, 4);
        DSET(cv, s->unknown_08, f, 8);
        DSET(cv, s->unknown_0c, f, 0xc);
        break;
    }
    case K_DLSETP:
        for (j = 0; j < r->n; j++) {
            disp_set(cv, c + j * sizeof(void *), c + j * sizeof(void *), disp_target(f, 4 * j));
        }
        break;
    case K_FACEON: {
        NUFACEONGEOM *g = (NUFACEONGEOM *)c;

        g->next = (NUFACEONGEOM *)RAW(f, 0);
        g->mtl = (NUMTL *)RAW(f, 4);
        g->mtl_id = FI(f, 8);
        g->faceon_type = FI(f, 0xc);
        DSET(cv, g->faceons, f, 0x10);
        RUN(g, NUFACEONGEOM, nfaceons, f, 0x14, 0x1c - 0x14);
        break;
    }
    case K_MTL:
        bh_mtl_from_file((NUMTL *)c, f);
        break;
    }
}

static void *gscn_disp_alloc(void *ctx, size_t size, size_t size64);

NUDISPLAYSCENE *bh_disp_convert(const void *file, const void *const *mtl_files, NUMTL *const *mtls, int nmtls,
                                BhDispAlloc alloc, void *ctx, const char *what, const char *name) {
    DispConv cv;
    NUDISPLAYSCENE *ds;
    int i, k;

    memset(&cv, 0, sizeof cv);
    cv.alloc = alloc;
    cv.ctx = ctx;
    cv.mtl_files = (const char *const *)mtl_files;
    cv.mtls = mtls;
    cv.nmtls = nmtls;
    cv.what = what;
    cv.name = name;
    cv.check = alloc == gscn_disp_alloc;
    disp_find_records(&cv, (const char *)file);
    G.in_disp = cv.check;
    for (i = 0; i < cv.nrecs; i++) {
        DispRec *r = &cv.recs[i];

        if (r->kind == K_DLISTP || r->kind == K_DLSETP) {
            disp_fill(&cv, r, 0);
            if (cv.check) {
                gscn_rec(r->kind, r->file, r->conv, r->n * 4);
            }
            continue;
        }
        for (k = 0; k < r->n; k++) {
            disp_fill(&cv, r, k);
            if (cv.check) {
                gscn_rec(r->kind, r->file + (size_t)k * r->fsize, r->conv + (size_t)k * r->csize, r->fsize);
            }
        }
    }
    G.in_disp = 0;
    ds = (NUDISPLAYSCENE *)cv.recs[0].conv;
    free(cv.recs);
    return ds;
}

static void *gscn_disp_alloc(void *ctx, size_t size, size_t size64) {
    (void)ctx;
    return gscn_alloc(size, size64);
}

void bh_gscn_disp_seen(void) {
    G.ndisp++;
}

/* nugscn.c's DISP case: the display scene at the block's data, converted (the scene's materials converted already) */
NUDISPLAYSCENE *bh_gscn_disp(void *block, const char *name) {
    G.ndisp++;
    return bh_disp_convert(block, (const void *const *)G.mtl_files, G.mtl_convs, G.nmtlmap, gscn_disp_alloc, NULL,
                           "scene", name);
}

/* ---- the display scene's check (i686): the original's in-place fix-up of the copy's display scene ---- */

void (*bh_disp_check_ref)(NUDISPLAYSCENE *ds, NUMTL **mtls);

#define RFIX(p) ((p) != NULL ? (void *)((bh_intptr_t)(p) + (bh_intptr_t)&(p)) : NULL)

/* What FixDisplayScene and the NuDisplaySceneAdd it ends with write into the display scene's records, done to the
 * copy's (the structs are cl's records here), with the reference's materials (mtls): without what they do besides
 * (NuMtlUpdate, the bounds' copy, the global sort list, the used bits' arrays). bh_disp_check_ref, where a test sets
 * it, is used instead: the original's own FixDisplayScene on the copy. */
static void disp_reloc(NUDISPLAYSCENE *ds, NUMTL **mtls) {
    NUDISPLAYLISTITEM *tag;
    NUDISPLAYLIST *dm;
    NUGEOMCALLPC *call;
    NUGEOM *geom;
    unsigned int i;
    int n, j;

    if (bh_disp_check_ref != NULL) {
        bh_disp_check_ref(ds, mtls);
        return;
    }
    ds->name = RFIX(ds->name);
    ds->items = RFIX(ds->items);
    ds->nclip_items = RFIX(ds->nclip_items);
    ds->cliptags = RFIX(ds->cliptags);
    ds->tagoffset = RFIX(ds->tagoffset);
    ds->mtl_clip = RFIX(ds->mtl_clip);
    ds->mtl_used[0] = RFIX(ds->mtl_used[0]);
    ds->mtl_used[1] = RFIX(ds->mtl_used[1]);
    ds->clip_used[0] = RFIX(ds->clip_used[0]);
    ds->clip_used[1] = RFIX(ds->clip_used[1]);
    ds->clip_range = RFIX(ds->clip_range);
    ds->farclip = RFIX(ds->farclip);
    ds->local_state = RFIX(ds->local_state);
    ds->ps = RFIX(ds->ps);
    ds->visibility_flags = RFIX(ds->visibility_flags);
    ds->SpecialFlags = RFIX(ds->SpecialFlags);
    ds->clip_objects = RFIX(ds->clip_objects);
    for (n = 0; n < ds->nclip_objects; n++) {
        ds->clip_objects[n].items = RFIX(ds->clip_objects[n].items);
        ds->clip_objects[n].mtls = RFIX(ds->clip_objects[n].mtls);
    }
    ds->specials = RFIX(ds->specials);
    for (n = 0; n < ds->nspecials; n++) {
        ds->specials[n].name = RFIX(ds->specials[n].name);
        ds->specials[n].clip_objects = RFIX(ds->specials[n].clip_objects);
        ds->specials[n].clip_range = RFIX(ds->specials[n].clip_range);
    }
    ds->sort_pris = RFIX(ds->sort_pris);
    for (n = 0; n < ds->nsort_pris; n++) {
        ds->sort_pris[n].items = RFIX(ds->sort_pris[n].items);
        ds->sort_pris[n].dlist_next = RFIX(ds->sort_pris[n].dlist_next);
        ds->sort_pris[n].display_scene = RFIX(ds->sort_pris[n].display_scene);
    }
    ds->mtls = mtls;
    ds->dlist_mtls = RFIX(ds->dlist_mtls);
    for (i = 0; i < ds->nmtls; i++) {
        ds->dlist_mtls[i] = RFIX(ds->dlist_mtls[i]);
        dm = ds->dlist_mtls[i];
        dm->dlist = RFIX(dm->dlist);
        dm->state = RFIX(dm->state);
        dm->mtl_item = RFIX(dm->mtl_item);
        dm->dyn_geom = RFIX(dm->dyn_geom);
        dm->first = RFIX(dm->first);
        dm->mtl_last = dm->first;
    }
    for (i = 0; i < ds->nmtls; i++) {
        ds->mtls[i]->dlist_mtl = ds->dlist_mtls[i];
    }
    for (tag = ds->items; tag->type != 0x8e; tag++) {
        if (tag->next != NULL) {
            tag->next = (char *)tag->next + (bh_intptr_t)tag;
        }
        if (tag->type == 0x82) { /* FixDisplayGeomCall */
            call = (NUGEOMCALLPC *)tag->next;
            call->geom = RFIX(call->geom);
            call->unknown_34 = RFIX(call->unknown_34);
            geom = call->geom;
            if (geom != NULL && (geom->pcflags & 1) == 0) {
                geom->next = NULL;
                geom->mtl = ds->mtls[geom->mtl_id];
                if (geom->prim != NULL) {
                    geom->prim = RFIX(geom->prim);
                }
                if (geom->vbset != NULL) {
                    NUGEOMDLSET *s;

                    geom->vbset = RFIX(geom->vbset);
                    s = (NUGEOMDLSET *)geom->vbset;
                    s->unknown_08 = RFIX(s->unknown_08);
                    s->unknown_0c = RFIX(s->unknown_0c);
                    s->items = RFIX(s->items);
                    for (j = 0; j < s->n; j++) {
                        if (s->items[j] != NULL) {
                            s->items[j] = RFIX(s->items[j]);
                        }
                    }
                }
                geom->pcflags |= 1;
            }
        } else if (tag->type == 0x8f) {
            ((NUFACEONGEOM *)tag->next)->faceons = RFIX(((NUFACEONGEOM *)tag->next)->faceons);
        }
    }
    /* NuDisplaySceneAdd: DisplayListBeforeFrame(ds, 1), the sort priorities' render plane, the clone's flags */
    for (i = 0; i < ds->nmtls; i++) {
        dm = ds->dlist_mtls[i];
        dm->mtl_last = dm->first;
        dm->scene_buffer = 0;
        dm->scene_next = dm->scene_first[dm->scene_buffer];
        dm->state->mtl = NULL; /* RndrStateClear */
        dm->state->tid = -1;
        dm->state->global_id = -1;
        dm->state->lights_id = -1;
        dm->state->camera_id = -1;
        dm->state->fog_id = -1;
        dm->state->konst_id = -1;
    }
    ds->dynamic_used_this_frame = 0;
    ds->scene_used_this_frame = 0;
    ds->sorted_this_frame = 0;
    for (n = 0; n < ds->nsort_pris; n++) {
        if (numtl_renderplane != 0) {
            ds->sort_pris[n].sort_pri += numtl_renderplane << 17;
        }
    }
    ds->scene_supports_instancing = 0;
    ds->is_a_clone = 0;
    ds->mtl_anims = NULL;
}

static void *disp_count_alloc(void *ctx, size_t size, size_t size64) {
    static char dummy[16];

    (void)ctx;
    (void)size;
    (void)size64;
    return dummy;
}

/* the copy's display scene at d: its records counted into n (as the converter finds them), then fixed up */
static void disp_reloc_block(char *d, NUMTL **mtls, const char *const *mtl_files, int nmtls, int *n) {
    DispConv cv;
    int i;

    memset(&cv, 0, sizeof cv);
    cv.alloc = disp_count_alloc;
    cv.mtl_files = mtl_files;
    cv.mtls = mtls;
    cv.nmtls = nmtls;
    cv.what = "scene";
    cv.name = G.name;
    disp_find_records(&cv, d);
    for (i = 0; i < cv.nrecs; i++) {
        n[cv.recs[i].kind] += cv.recs[i].kind == K_DLISTP || cv.recs[i].kind == K_DLSETP ? 1 : cv.recs[i].n;
    }
    free(cv.recs);
    disp_reloc((NUDISPLAYSCENE *)d, mtls);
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
        case 0x50534944: { /* DISP: the display scene at the block's data (the copy's materials' records for its items) */
            const char **files = (const char **)calloc((size_t)(nummtl > 0 ? nummtl : 1), sizeof(char *));

            for (i = 0; i < nummtl; i++) {
                files[i] = G.mtl_file + i * 0x214;
            }
            disp_reloc_block(d, mtls, files, nummtl, n);
            free((void *)files);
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
        if (G.recs[i].kind == K_MTL && !G.recs[i].disp) {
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
    /* a material's record in the copy's MS00 block (a display scene's material item), where no other record lies
     * (the materials may run past their block, over the next one's records) */
    if (G.mtl_file != NULL && v >= (bh_uintptr_t)G.mtl_file && v < (bh_uintptr_t)G.mtl_file + (bh_uintptr_t)G.mtl_n * 0x214) {
        bh_uintptr_t k = (v - (bh_uintptr_t)G.mtl_file) / 0x214;

        if (k < (bh_uintptr_t)gscn_nmtls) {
            return (bh_uintptr_t)gscn_mtls[k]->conv + (v - (bh_uintptr_t)G.mtl_file) % 0x214;
        }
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
                             off == (int)(offsetof(NUMTL, desc) + offsetof(NUSHADERMTLDESC, layer_tex))));
    case K_TEXANIM:
        return off == 0x14; /* env */
    case K_INST:
        return off == 0x48 && ref != 0; /* anim: IABL's */
    case K_DS:
        return (off >= 0x38 && off < 0x48) || off == 0x50; /* the caller's bounds and materials */
    case K_SORTPRI:
        return off == 8; /* sys_next: the global sort list (NuDisplaySceneAdd's) */
    case K_SPECOBJ:
        return off == 0xc4; /* anim: IABL's (ReadInstAnimBlockDlist) */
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
        fprintf(fp, " disp %d", G.ndisp); /* display scenes (their records are the kinds from ds on) */
    }
    if (G.heap != 0) {
        fprintf(fp, " heap %d", G.heap);
    }
    /* the converted structs' bytes here and on x86_64, and the scene buffer's room left after the blocks */
    fprintf(fp, " converted %u x86_64 %u room %d", (unsigned int)G.bytes, (unsigned int)G.bytes64, bh_scene_room());
    fprintf(fp, " %s\n", total_bad == 0 ? "OK" : "FAIL");
    fclose(fp);
}
