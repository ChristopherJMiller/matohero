/* dispscene.c: tools/dispscene.py's test program, the display scene's converter (port/loaders/scene.c's
 * bh_disp_convert) on made-up scenes. No file in bionicle.dat has a display scene (docs/64bit.md 5, step 9), so this
 * builds two in memory, in cl's i686 layout (a NU20 file with an MS00 block of three materials and a DISP block): one
 * with every record kind FixDisplayScene reaches (each item kind it handles, a geometry shared by two calls and one
 * fixed up already, a material of the scene's and one of the display scene's own, items past the terminator and of
 * the materials' lists' own, an empty pointer slot), and an empty one (only its terminator).
 *
 *   dispscene check     (i686) each scene converted and run through the original's FixDisplayScene, as nugscn.c's
 *                       DISP case does, then scene.c's check (bh_gscn_check, BH_DAT_CHECK=FILE: an S line each)
 *                       twice: against scene.c's own in-place fix-up of the copy, and against the original's
 *                       FixDisplayScene itself on the copy (bh_disp_check_ref)
 *   dispscene conv      the converted scene after FixDisplayScene, dumped (each record's fields; a pointer as the
 *                       record it points to, or its offset in the file)
 *   dispscene inplace   (i686) the original's FixDisplayScene in place on the file, dumped the same way
 *
 * BH_DISPSCENE_BREAK=1: one converted field changed after the conversion (the check must fail, the dumps differ).
 * Linked with nugscn.c (FixDisplayScene), nudlist.c, nudlist_pc.c and nurndrstat.c (NuDisplaySceneAdd and what it
 * calls), scene.c and ghg.c; the rest of those files' references get zeroed stand-ins (tools/dispscene.py; never
 * used here). */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nugscn.h"
#include "numtl.h"
#include "nudlist.h"
#include "../../port/loaders/bh_loaders.h"

/* ---- what the linked files call that this program provides ---- */

int numtl_renderplane;

static const void *mtl_updates[16];
static int nmtl_updates;

void NuMtlUpdate(NUMTL *mtl) {
    if (nmtl_updates < 16) {
        mtl_updates[nmtl_updates++] = mtl;
    }
}

void NuThreadCriticalSectionBegin(int id) {
    (void)id;
}

void NuThreadCriticalSectionEnd(int id) {
    (void)id;
}

void NuMemSet128(void *dest, unsigned char value, int count) {
    memset(dest, value, (size_t)count * 16);
}

/* the port's path translation (port/shim/path.c): the path as it is here */
#undef fopen
FILE *bh_fopen(const char *path, const char *mode) {
    return fopen(path, mode);
}

/* nugscn.c's are renamed in its build (it allocates from a scene being loaded): the heap here */
void *bh_scene_alloc(int size, int alignment) {
    (void)alignment;
    return calloc(1, (size_t)size);
}

int bh_scene_room(void) {
    return 0;
}

/* ---- the made-up file (cl's i686 layout: offsets and 4-byte fields) ---- */

static unsigned char file[0x2000];
static int file_size;
static int D; /* the display scene's offset in the file (the DISP block's data) */
static int MS; /* the first material's */

static void w32(int off, unsigned int v) {
    memcpy(file + off, &v, 4);
}

static void w16(int off, unsigned short v) {
    memcpy(file + off, &v, 2);
}

/* a self-relative field at D + o pointing at D + t (NONE: none; t may be before D), and an item's next at D + it to
 * D + t */
#define NONE (-0x40000000)

static void rel(int o, int t) {
    w32(D + o, t == NONE ? 0 : (unsigned int)(t - o));
}

static void item(int it, int type, int id, int t, unsigned int p0, unsigned int p1) {
    file[D + it] = (unsigned char)type;
    file[D + it + 1] = (unsigned char)id;
    w16(D + it + 2, (unsigned short)(0x10 + id));
    w32(D + it + 4, t == NONE ? 0 : (unsigned int)(t - it));
    w32(D + it + 8, p0);
    w32(D + it + 0xc, p1);
}

static void fill(int o, int len, unsigned int seed) {
    int i;

    for (i = 0; i < len; i += 4) {
        w32(D + o + i, seed + (unsigned int)i);
    }
}

/* the file's records (offsets from the display scene) */
enum { DS = 0, NAME = 0x100, ITEMS = 0x120, CLIPS = 0x200, SPECS = 0x220, SORTS = 0x3c0, DLISTP = 0x410,
       DLIST0 = 0x420, DLIST1 = 0x470, RSTATE0 = 0x4c0, RSTATE1 = 0x500, GSTATE = 0x540, FIRSTS = 0x6e0,
       GCALLA = 0x700, GCALLB = 0x740, GCALLC = 0x780, GEOMX = 0x7c0, GEOMY = 0x860, PRIMP = 0x900, DLSETD = 0x960,
       SLOTS = 0x970, FACEONF = 0x980, FACEONS = 0x9a0, OWNMTL = 0xa00, DATA = 0xc20, DISP_SIZE = 0x1000 };

static void build(int full) {
    int ms00 = 16, nmtl = 3, disp;
    int i;

    memset(file, 0, sizeof file);
    memcpy(file, "NU20", 4);
    /* MS00: three materials (zero: ReadMaterialSet's fix-ups are known) */
    memcpy(file + ms00, "MS00", 4);
    w32(ms00 + 4, 8 + 8 + nmtl * 0x214);
    w32(ms00 + 8, (unsigned int)nmtl);
    MS = ms00 + 16;
    disp = ms00 + 8 + 8 + nmtl * 0x214;
    memcpy(file + disp, "DISP", 4);
    w32(disp + 4, 8 + DISP_SIZE);
    D = disp + 8;
    file_size = D + DISP_SIZE;
    w32(4, (unsigned int)file_size);
    memcpy(file + D + NAME, full ? "a made-up display scene" : "an empty one", full ? 24 : 13);
    if (!full) {
        rel(0x00, NAME);
        w32(D + 0x04, 1);
        rel(0x08, ITEMS);
        item(ITEMS, 0x8e, 0, NONE, 0, 0);
        return;
    }
    /* NUDISPLAYSCENE */
    rel(0x00, NAME);
    w32(D + 0x04, 12);
    rel(0x08, ITEMS);
    w32(D + 0x0c, 0xc0ffee);
    w32(D + 0x10, 2);
    rel(0x14, CLIPS);
    rel(0x18, DATA + 0x00); /* nclip_items */
    rel(0x1c, DATA + 0x08); /* cliptags */
    rel(0x20, DATA + 0x10); /* tagoffset */
    rel(0x24, DATA + 0x20); /* mtl_clip */
    rel(0x28, DATA + 0x30); /* clip_range */
    rel(0x2c, DATA + 0x40); /* farclip */
    rel(0x30, DATA + 0x50); /* clip_used */
    rel(0x34, DATA + 0x60);
    w32(D + 0x38, 1); /* bounds: nspheres, nbounds, spheres, boxes (as the file has them) */
    w32(D + 0x3c, 2);
    w32(D + 0x40, 0x10);
    w32(D + 0x44, 0x20);
    rel(0x48, DATA + 0x70); /* visibility_flags */
    w32(D + 0x4c, 2);       /* nmtls */
    w32(D + 0x50, 0);       /* mtls: the caller's */
    rel(0x54, DLISTP);
    rel(0x58, DATA + 0x80); /* mtl_used */
    rel(0x5c, DATA + 0x90);
    w32(D + 0x60, 2);
    rel(0x64, SORTS);
    w32(D + 0x68, 5);
    w32(D + 0x6c, 2);
    rel(0x70, SPECS);
    w32(D + 0x74, 0x0000a5ffu); /* the flags: buffer 1, a clone, ... */
    w32(D + 0x78, 0);
    rel(0x7c, DATA + 0xb0); /* ps */
    rel(0x80, GSTATE);
    w32(D + 0x84, 7);
    rel(0x88, DATA + 0xa0); /* SpecialFlags */
    w32(D + 0x8c, 0x99);    /* mtl_anims */
    /* the items: each kind FixDisplayScene handles, jumps, one past the terminator */
    item(ITEMS + 0x00, 0x85, 1, ITEMS + 0x50, 0x100, 0x101);          /* MTL_CLIP to item 5 */
    item(ITEMS + 0x10, 0x80, 1, MS + 1 * 0x214 - D, 0x110, 0x111);    /* MTL: the scene's material 1 */
    item(ITEMS + 0x20, 0x82, 3, GCALLA, 0x120, 0x121);                /* GEOMCALL */
    item(ITEMS + 0x30, 0x82, 3, GCALLB, 0x130, 0x131);                /* GEOMCALL, the same geometry */
    item(ITEMS + 0x40, 0x8f, 3, FACEONF, 0x140, 0x141);               /* FACEON */
    item(ITEMS + 0x50, 0x8b, 1, ITEMS + 0x70, 0x150, 0x151);          /* DYNAMIC GEOMETRY to item 7 */
    item(ITEMS + 0x60, 0x83, 3, DATA + 0x100, 0x160, 0x161);          /* MTXLOAD: a matrix */
    item(ITEMS + 0x70, 0x84, 4, NONE, 0x170, 0x171);                    /* TERMINATE */
    item(ITEMS + 0x80, 0x82, 3, GCALLC, 0x180, 0x181);                /* GEOMCALL, geometry fixed up already */
    item(ITEMS + 0x90, 0x80, 1, OWNMTL, 0x190, 0x191);                /* MTL: the display scene's own */
    item(ITEMS + 0xa0, 0x8e, 0, NONE, 0, 0);                            /* END ITEM */
    item(ITEMS + 0xb0, 0x87, 0, NONE, 0x1b0, 0x1b1);                    /* past the end (nitems 12) */
    w32(D + ITEMS + 0xb4, 0x1234);                                    /* its next as the file has it */
    /* clip objects */
    w32(D + CLIPS + 0x0, 2);
    rel(CLIPS + 0x4, DATA + 0xc0);
    rel(CLIPS + 0x8, DATA + 0xd0);
    w32(D + CLIPS + 0xc, 1);
    rel(CLIPS + 0x10, DATA + 0xc8);
    rel(CLIPS + 0x14, DATA + 0xd8);
    /* specials */
    for (i = 0; i < 2; i++) {
        int s = SPECS + i * 0xd0;

        fill(s, 0xb0, 0x3f800000u + (unsigned int)i * 0x1000);
        rel(s + 0xb0, i == 0 ? CLIPS + 0xc : NONE);
        rel(s + 0xb4, DATA + 0xe0 + i * 8);
        w32(D + s + 0xb8, 0x11 + (unsigned int)i);
        rel(s + 0xbc, DATA + 0xf0);
        w32(D + s + 0xc0, (unsigned int)i);
        w32(D + s + 0xc4, i == 0 ? 0 : 0xffffffffu); /* anim: an index, -1 none */
        w16(D + s + 0xc8, 0x22);
        w16(D + s + 0xca, 0x33);
        w32(D + s + 0xcc, 0x44);
    }
    memcpy(file + D + DATA + 0xe0, "spec0", 6);
    memcpy(file + D + DATA + 0xe8, "spec1", 6);
    /* sort priorities */
    w32(D + SORTS + 0x00, 0x10);
    rel(SORTS + 0x04, ITEMS);
    w32(D + SORTS + 0x0c, 5);
    rel(SORTS + 0x10, SORTS + 0x24);
    w32(D + SORTS + 0x14, 1);
    rel(SORTS + 0x1c, DS);
    w16(D + SORTS + 0x20, 2);
    w32(D + SORTS + 0x24, 0x20);
    rel(SORTS + 0x28, ITEMS + 0x80);
    rel(SORTS + 0x24 + 0x1c, DS);
    /* the materials' lists */
    rel(DLISTP + 0, DLIST0);
    rel(DLISTP + 4, DLIST1);
    for (i = 0; i < 2; i++) {
        int l = i == 0 ? DLIST0 : DLIST1, s = i == 0 ? RSTATE0 : RSTATE1;

        rel(l + 0x00, DS);
        w32(D + l + 0x04, (unsigned int)i);
        rel(l + 0x08, s);
        rel(l + 0x0c, i == 0 ? ITEMS + 0x10 : ITEMS + 0x90);
        rel(l + 0x10, FIRSTS + i * 0x10); /* NuDisplayListCreate's firsts: items of their own */
        w32(D + l + 0x14, 3);
        rel(l + 0x18, i == 0 ? ITEMS + 0x50 : NONE);
        w32(D + l + 0x1c, 4);
        w32(D + l + 0x20, 1);
        w32(D + l + 0x24, 0x55);
        w32(D + l + 0x28, 0x10);
        w32(D + l + 0x2c, 0x20);
        w32(D + l + 0x30, 0x30);
        w32(D + l + 0x34, 1);
        w32(D + l + 0x38, 3);
        fill(s, 0x34, 0x7000 + (unsigned int)i * 0x100);
        item(FIRSTS + i * 0x10, 0x8d, 1, NONE, 0, 0);
        w32(D + FIRSTS + i * 0x10 + 4, i * 0x40);
    }
    fill(GSTATE, 0x198, 0x9000);
    /* the geometry calls, their geometry, primitive and blend set */
    fill(GCALLA, 0x38, 0xa000);
    rel(GCALLA + 0x20, GEOMX);
    rel(GCALLA + 0x34, DATA + 0x140);
    fill(GCALLB, 0x38, 0xb000);
    rel(GCALLB + 0x20, GEOMX);
    w32(D + GCALLB + 0x34, 0);
    fill(GCALLC, 0x38, 0xc000);
    rel(GCALLC + 0x20, GEOMY);
    rel(GCALLC + 0x34, DATA + 0x150);
    for (i = 0; i < 2; i++) {
        int g = i == 0 ? GEOMX : GEOMY;
        int k;

        fill(g, 0x98, 0xd000 + (unsigned int)i * 0x100);
        w32(D + g + 0x00, 0x123);
        w32(D + g + 0x04, 0x456);
        w32(D + g + 0x08, (unsigned int)(2 - i)); /* mtl_id */
        w32(D + g + 0x3c, 3);                     /* ib */
        w32(D + g + 0x40, (unsigned int)i);       /* pcflags: Y fixed up already */
        w32(D + g + 0x44, 2);                     /* nvb */
        for (k = 0; k < 8; k++) {
            w32(D + g + 0x48 + 4 * k, k < 2 ? (unsigned int)k : 0xffffffffu);
        }
    }
    rel(GEOMX + 0x2c, PRIMP);
    rel(GEOMX + 0x38, DLSETD);
    w32(D + GEOMY + 0x2c, 0x55); /* as the file has them (pcflags bit 0) */
    w32(D + GEOMY + 0x38, 0x66);
    fill(PRIMP, 0x50, 0xe000);
    w32(D + PRIMP, 0x77);
    w32(D + DLSETD, 3);
    rel(DLSETD + 4, SLOTS);
    rel(DLSETD + 8, DATA + 0x160);
    rel(DLSETD + 0xc, DATA + 0x170);
    rel(SLOTS + 0, DATA + 0x180);
    w32(D + SLOTS + 4, 0);
    rel(SLOTS + 8, DATA + 0x190);
    /* face-on geometry */
    w32(D + FACEONF + 0x08, 1);
    w32(D + FACEONF + 0x0c, 2);
    rel(FACEONF + 0x10, FACEONS);
    w32(D + FACEONF + 0x14, 2);
    w32(D + FACEONF + 0x18, 0x40000000u);
    fill(FACEONS, 0x30, 0xf000);
    /* the display scene's own material */
    fill(OWNMTL, 0x214, 0x60000);
    for (i = 0; i < 0x200; i += 4) {
        w32(D + DATA + i, 0x5000 + (unsigned int)i);
    }
}

/* ReadMaterialSet's steps after its converter (nugscn.c), on the zero materials */
static void read_materials(NUMTL **m, int n) {
    int i;

    for (i = 0; i < n; i++) {
        if (m[i]->unknown_b4 != 0) {
            m[i]->shader = 0;
        }
        m[i]->next = NULL;
        if (m[i]->attrib.alpha == 11) {
            m[i]->attrib.alpha = 0;
        }
        if (m[i]->tid == -1) {
            m[i]->tid = 0;
        } else {
            m[i]->tid |= 0x8000;
        }
        m[i]->renderplane = 0;
    }
}

/* ---- the dump ---- */

typedef struct {
    const void *p;
    size_t size;
    char label[32];
    int kind;
} Lab;

enum { L_DS, L_ITEM, L_CLIP, L_SPEC, L_SORT, L_DLISTP, L_DLIST, L_RSTATE, L_GSTATE, L_GCALL, L_GEOM, L_PRIM, L_DLSET,
       L_DLSETP, L_FACEON, L_MTL };

static Lab dlabs[256];
static int ndlabs;
static const unsigned char *dump_base;
static NUMTL **dump_mtls;

static int lab_find(const void *p) {
    int i;

    for (i = 0; i < ndlabs; i++) {
        if ((const char *)p >= (const char *)dlabs[i].p && (const char *)p < (const char *)dlabs[i].p + dlabs[i].size) {
            return i;
        }
    }
    return -1;
}

static void lab(const void *p, size_t size, int kind, const char *fmt, int n) {
    if (p == NULL || lab_find(p) >= 0 || ndlabs == 256) {
        return;
    }
    dlabs[ndlabs].p = p;
    dlabs[ndlabs].size = size;
    dlabs[ndlabs].kind = kind;
    snprintf(dlabs[ndlabs].label, sizeof dlabs[ndlabs].label, fmt, n);
    ndlabs++;
}

/* a pointer: none, a record's label, an offset in the file, or the value as the file has it */
static const char *desc(const void *p) {
    static char buf[8][48];
    static int k;
    char *b = buf[k++ & 7];
    int i;

    if (p == NULL) {
        return "0";
    }
    i = lab_find(p);
    if (i >= 0) {
        snprintf(b, 48, "%s%s", dlabs[i].label, p == dlabs[i].p ? "" : "+?");
    } else if ((const unsigned char *)p >= dump_base && (const unsigned char *)p < dump_base + file_size) {
        snprintf(b, 48, "F+0x%x", (unsigned int)((const unsigned char *)p - dump_base));
    } else {
        snprintf(b, 48, "=0x%08x", (unsigned int)(bh_uintptr_t)p);
    }
    return b;
}

/* a pointer worth following (not a value the file has where the fix-up leaves a field alone) */
#define LIVE(p) ((bh_uintptr_t)(p) >= 0x100000)

static void words(const char *name, const void *p, int len) {
    int i;

    printf("  %s", name);
    for (i = 0; i < len; i += 4) {
        unsigned int v;

        memcpy(&v, (const char *)p + i, 4);
        printf(" %08x", v);
    }
    printf("\n");
}

static void dump(NUDISPLAYSCENE *ds, int nmtls) {
    int i, n;

    ndlabs = 0;
    lab(ds, sizeof *ds, L_DS, "ds", 0);
    for (i = 0; i < nmtls; i++) {
        lab(dump_mtls[i], sizeof(NUMTL), L_MTL, "mtl%d", i);
    }
    for (n = 0; ds->items != NULL && ds->items[n].type != 0x8e; n++) {
    }
    for (i = 0; ds->items != NULL && i < (ds->nitems > n + 1 ? ds->nitems : n + 1); i++) {
        lab(&ds->items[i], sizeof(NUDISPLAYLISTITEM), L_ITEM, "item%d", i);
    }
    for (i = 0; i < ds->nclip_objects; i++) {
        lab(&ds->clip_objects[i], sizeof(NUCLIPOBJECT), L_CLIP, "clip%d", i);
    }
    for (i = 0; i < ds->nspecials; i++) {
        lab(&ds->specials[i], sizeof(NUSPECIALOBJECT), L_SPEC, "spec%d", i);
    }
    for (i = 0; i < ds->nsort_pris; i++) {
        lab(&ds->sort_pris[i], sizeof(NUSORTPRI), L_SORT, "sort%d", i);
    }
    if (ds->dlist_mtls != NULL) {
        lab(ds->dlist_mtls, ds->nmtls * sizeof(void *), L_DLISTP, "dlistp", 0);
    }
    for (i = 0; i < (int)ds->nmtls; i++) {
        NUDISPLAYLIST *dl = ds->dlist_mtls[i];

        lab(dl, sizeof *dl, L_DLIST, "dlist%d", i);
        lab(dl->state, sizeof(NURNDRSTATE), L_RSTATE, "rstate%d", i);
        lab(dl->first, sizeof(NUDISPLAYLISTITEM), L_ITEM, "first%d", i);
    }
    lab(ds->local_state, sizeof(NUGLOBALRNDRSTATE), L_GSTATE, "gstate", 0);
    for (i = 0; i < n; i++) {
        NUDISPLAYLISTITEM *it = &ds->items[i];

        if (it->type == 0x80) {
            lab(it->next, sizeof(NUMTL), L_MTL, "ownmtl%d", i);
        } else if (it->type == 0x8f) {
            lab(it->next, sizeof(NUFACEONGEOM), L_FACEON, "faceon%d", i);
        } else if (it->type == 0x82) {
            NUGEOMCALLPC *c = (NUGEOMCALLPC *)it->next;

            lab(c, sizeof *c, L_GCALL, "gcall%d", i);
            if (c->geom != NULL && lab_find(c->geom) < 0) {
                NUGEOM *g = c->geom;

                lab(g, sizeof *g, L_GEOM, "geom%d", i);
                if (LIVE(g->prim)) {
                    lab(g->prim, sizeof(NUGEOMPRIM), L_PRIM, "prim%d", i);
                }
                if (LIVE(g->vbset)) {
                    NUGEOMDLSET *s = (NUGEOMDLSET *)g->vbset;

                    lab(s, sizeof *s, L_DLSET, "dlset%d", i);
                    lab(s->items, s->n * sizeof(void *), L_DLSETP, "dlsetp%d", i);
                }
            }
        }
    }
    for (i = 0; i < ndlabs; i++) {
        const Lab *l = &dlabs[i];
        int j;

        printf("%s:\n", l->label);
        switch (l->kind) {
        case L_DS: {
            NUDISPLAYSCENE *d = (NUDISPLAYSCENE *)l->p;

            printf("  name %s \"%s\" nitems %d items %s CRC %x nclip %d clip %s\n", desc(d->name), d->name, d->nitems,
                   desc(d->items), d->CRC, d->nclip_objects, desc(d->clip_objects));
            printf("  nclip_items %s cliptags %s tagoffset %s mtl_clip %s clip_range %s farclip %s\n",
                   desc(d->nclip_items), desc(d->cliptags), desc(d->tagoffset), desc(d->mtl_clip), desc(d->clip_range),
                   desc(d->farclip));
            printf("  clip_used %s %s bounds %d %d %s %s vis %s nmtls %u mtls %s dlist_mtls %s\n", desc(d->clip_used[0]),
                   desc(d->clip_used[1]), d->bounds.nspheres, d->bounds.nbounds, desc(d->bounds.spheres),
                   desc(d->bounds.boxes), desc(d->visibility_flags), d->nmtls,
                   d->mtls == dump_mtls ? "the caller's" : desc(d->mtls), desc(d->dlist_mtls));
            printf("  mtl_used %s %s nsort %d sort %s nstatic %u nspec %d spec %s gscene %s ps %s local %s\n",
                   desc(d->mtl_used[0]), desc(d->mtl_used[1]), d->nsort_pris, desc(d->sort_pris), d->nstaticinstances,
                   d->nspecials, desc(d->specials), desc(d->gscene), desc(d->ps), desc(d->local_state));
            printf("  bits %u %u %u %u %u %x %u %u %u %u numinst %u specialflags %s mtl_anims %s\n", d->used_this_frame,
                   d->dynamic_used_this_frame, d->scene_used_this_frame, d->sorted_this_frame,
                   d->scene_supports_instancing, d->mtl_layer_mask, d->is_a_clone, d->bounds_version, d->buffer,
                   d->scene_specials, d->NumInstances, desc(d->SpecialFlags), desc(d->mtl_anims));
            break;
        }
        case L_ITEM: {
            NUDISPLAYLISTITEM *it = (NUDISPLAYLISTITEM *)l->p;

            printf("  type %02x id %d size %d next %s p %x %x\n", it->type, it->id, it->size, desc(it->next), it->p[0],
                   it->p[1]);
            break;
        }
        case L_CLIP: {
            NUCLIPOBJECT *o = (NUCLIPOBJECT *)l->p;

            printf("  n %u mtls %s items %s\n", o->nclip_items, desc(o->mtls), desc(o->items));
            break;
        }
        case L_SPEC: {
            NUSPECIALOBJECT *o = (NUSPECIALOBJECT *)l->p;

            words("mtx..sphere", o, 0xb0);
            printf("  clip %s name %s flags %x clip_range %s ix %d anim %s wind %d %d rigid %s\n", desc(o->clip_objects),
                   desc(o->name), o->flags, desc(o->clip_range), o->instance_ix, desc(o->anim), o->wind_speed,
                   o->wind_scale, desc(o->RigidBody));
            break;
        }
        case L_SORT: {
            NUSORTPRI *o = (NUSORTPRI *)l->p;

            printf("  pri %x items %s sys %s %s dlist_next %s bits %d %d mtl %s ds %s nmtls %u first %u\n", o->sort_pri,
                   desc(o->items), desc(o->sys_next), desc(o->sys_last), desc(o->dlist_next), o->used,
                   o->rendered_this_frame, desc(o->mtl), desc(o->display_scene), o->nmtls, o->mtl_first);
            break;
        }
        case L_DLISTP:
        case L_DLSETP:
            printf(" ");
            for (j = 0; j < (int)(l->size / sizeof(void *)); j++) {
                printf(" %s", desc(((void *const *)l->p)[j]));
            }
            printf("\n");
            break;
        case L_DLIST: {
            NUDISPLAYLIST *o = (NUDISPLAYLIST *)l->p;

            printf("  dlist %s mtl_id %d state %s mtl_item %s first %s last %s dyn %s slots %u upd %d\n", desc(o->dlist),
                   o->mtl_id, desc(o->state), desc(o->mtl_item), desc(o->first), desc(o->mtl_last), desc(o->dyn_geom),
                   o->texture_slots, o->can_be_updated);
            printf("  add %s scene_first %s %s scene_next %s buffer %d n %d exp %d %d\n", desc(o->add_item),
                   desc(o->scene_first[0]), desc(o->scene_first[1]), desc(o->scene_next), o->scene_buffer,
                   o->nscene_items, o->expansion_5, o->expansion_6);
            break;
        }
        case L_RSTATE:
        case L_GSTATE: {
            NURNDRSTATE *s = (NURNDRSTATE *)l->p;

            printf("  %d %d mtl %s %u mpg %s tid %d %d slots %u konst %d global %d", s->gs_bot, s->gs_top, desc(s->mtl),
                   s->unused, desc(s->mpg), s->tid, s->gs_ptr, s->texture_slots, s->konst_id, s->global_id);
            words("", &s->lights_id, 0x10);
            if (l->kind == L_GSTATE) {
                NUGLOBALRNDRSTATE *g = (NUGLOBALRNDRSTATE *)l->p;

                printf("  light %s diffuse %s specular %s fx %s alpha_mtl %s camera %s fog %s konst %s reflection %s\n",
                       desc(g->light_state), desc(g->lights_state_diffuse), desc(g->lights_state_specular),
                       desc(g->lights_state_fx), desc(g->const_alpha_mtl), desc(g->camera_state), desc(g->fog_state),
                       desc(g->konst_state), desc(g->reflection_state));
                words("ambient..specular", &g->ambient_intensity, 0xa4);
                printf("  %u %u", g->const_alpha_enabled, g->const_tint_enabled);
                words("", &g->const_alpha, 4);
                words("tint", &g->const_tint, 0xc);
                words("view..proj", &g->view, 0x54);
                words("fog", &g->fog_enabled, 0x14);
                words("vp..reflection", &g->vpx, 0x14);
                words("pad", g->pad, 8);
            }
            break;
        }
        case L_GCALL: {
            NUGEOMCALLPC *c = (NUGEOMCALLPC *)l->p;

            words("", c->unknown_00, 0x20);
            printf("  geom %s unknown_34 %s", desc(c->geom), desc(c->unknown_34));
            words("", c->unknown_24, 0x10);
            break;
        }
        case L_GEOM: {
            NUGEOM *g = (NUGEOM *)l->p;

            printf("  next %s mtl %s mtl_id %d prim %s vbset %s ib %s pcflags %x nvb %u vb", desc(g->next), desc(g->mtl),
                   g->mtl_id, desc(g->prim), desc(g->vbset), desc((void *)g->ib), g->pcflags, g->nvb);
            for (j = 0; j < 8; j++) {
                printf(" %x", (unsigned int)g->vb[j]);
            }
            printf("\n");
            words("0c..1c", &g->unknown_0c, 0x14);
            printf("  20 %x", (unsigned int)g->unknown_20);
            words(" 24", g->unknown_24, 8);
            words("30", g->unknown_30, 8);
            words("68..98", g->vbtype, 0x30);
            break;
        }
        case L_PRIM: {
            NUGEOMPRIM *p = (NUGEOMPRIM *)l->p;

            printf("  next %s", desc(p->next));
            words("", &p->type, 0x4c);
            break;
        }
        case L_DLSET: {
            NUGEOMDLSET *s = (NUGEOMDLSET *)l->p;

            printf("  n %d items %s 08 %s 0c %s\n", s->n, desc(s->items), desc(s->unknown_08), desc(s->unknown_0c));
            break;
        }
        case L_FACEON: {
            NUFACEONGEOM *g = (NUFACEONGEOM *)l->p;

            printf("  next %s mtl %s mtl_id %d type %d faceons %s n %d", desc(g->next), desc(g->mtl), g->mtl_id,
                   g->faceon_type, desc(g->faceons), g->nfaceons);
            words("", &g->faceon_radius, 4);
            break;
        }
        case L_MTL: {
            NUMTL *m = (NUMTL *)l->p;

            printf("  dlist_mtl %s\n", desc(m->dlist_mtl));
            break;
        }
        }
    }
    printf("NuMtlUpdate:");
    for (i = 0; i < nmtl_updates; i++) {
        printf(" %s", desc(mtl_updates[i]));
    }
    printf("\nNuDisplaySceneAdd: %s\n", global_dlist_manager.ndisplay_lists > 0
                                              ? desc(global_dlist_manager.dlists[global_dlist_manager.ndisplay_lists - 1])
                                              : "none");
}

/* ---- the runs ---- */

static NUBOUNDS bounds = {3, 4, NULL, NULL};

/* bh_disp_check_ref: the original's FixDisplayScene on the check's copy */
static void original_on_copy(NUDISPLAYSCENE *ds, NUMTL **mtls) {
    FixDisplayScene(ds, mtls, &bounds, NULL);
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "conv";
    int full;

    if (strcmp(mode, "check") != 0 && strcmp(mode, "conv") != 0 && strcmp(mode, "inplace") != 0) {
        fprintf(stderr, "usage: dispscene check|conv|inplace\n");
        return 2;
    }
    for (full = 1; full >= 0; full--) {
        static unsigned char copy[sizeof file];
        NUMTL *mtls[3];
        NUDISPLAYSCENE *ds;
        const char *name = full ? "dispscene-full" : "dispscene-empty";
        int i;

        build(full);
        nmtl_updates = 0;
        printf("== %s (%s, %d-byte pointers)\n", name, mode, (int)sizeof(void *));
        if (strcmp(mode, "inplace") == 0) {
            if (sizeof(void *) != 4) {
                fprintf(stderr, "dispscene: inplace needs 4-byte pointers (cl's layout is the structs')\n");
                return 2;
            }
            memcpy(copy, file, sizeof file);
            for (i = 0; i < 3; i++) {
                mtls[i] = (NUMTL *)(copy + MS + i * 0x214);
            }
            read_materials(mtls, 3);
            ds = (NUDISPLAYSCENE *)(copy + D);
            FixDisplayScene(ds, mtls, &bounds, NULL);
            dump_base = copy;
        } else {
            bh_gscn_begin(name);
            for (i = 0; i < 3; i++) {
                mtls[i] = bh_gscn_mtl(file + MS + i * 0x214);
            }
            read_materials(mtls, 3);
            ds = bh_gscn_disp(file + D, name);
            FixDisplayScene(ds, mtls, &bounds, NULL);
            if (getenv("BH_DISPSCENE_BREAK") != NULL && *getenv("BH_DISPSCENE_BREAK") == '1' && ds->nitems > 3) {
                ds->items[3].p[1] ^= 1; /* as a converter's mistake would */
            }
            dump_base = file;
            if (strcmp(mode, "check") == 0) {
                bh_disp_check_ref = NULL; /* scene.c's own in-place fix-up of the copy */
                bh_gscn_check(file, file_size);
                bh_disp_check_ref = original_on_copy; /* the original's FixDisplayScene on the copy */
                bh_gscn_check(file, file_size);
                bh_disp_check_ref = NULL;
                continue;
            }
        }
        dump_mtls = mtls;
        dump(ds, 3);
    }
    return 0;
}
