/* ghg.c: the hierarchical objects (.hgp: the characters', the toys' and the cutscenes' models, loose or in the
 * character paks) by a converting loader (docs/64bit.md 5, step 5g). Port builds only (tools/build.py never compiles
 * port/), with the game's flags and include path.
 *
 * An .hgp file holds the object's header (ints: counts, and offsets from the file's start), its materials, joints,
 * points of interest, layers with their graphics objects (gobjs: chains of geometries with their primitives, blend
 * shapes and face-on geometry), collision headers, texture animations, shadow casters and a texture and a buffer
 * block, in cl's i686 layout with offsets where the structs have pointers. The original's NuGHGFixup (nuhgobj.c)
 * turns the offsets into pointers in place and reuses the file's texture and vertex buffer tables as the arrays of
 * the Direct3D objects it makes. bh_ghg_fixup is the port builds' NuGHGFixup: it fills structs of its own for
 * everything that holds a pointer (the materials, joints, points of interest, layers and their gobj arrays, gobjs,
 * geometries, primitives, blend shapes with their offset arrays, face-on geometry, collision headers, texture
 * animations with their texture ids, shadow casters and meshes, the Direct3D arrays) from the caller's buffer after
 * the object, with the pointers the original's fix-up gives; the arrays without pointers (matrices, joint and point
 * indices, the strings, the vertex, index and texture data, the shadows' ellipsoids, cylinders and vertices, the blend
 * shapes' data) stay where the file has them, and the file is not written. Then it does what the original does with
 * them, in the original's order: the materials added and updated and their passes linked, the texture animations'
 * environments, the textures and buffers made, the geometry bound to them.
 *
 * With BH_DAT_CHECK=FILE each object is compared on i686 with the original's relocation of a copy of the file (its
 * NuGHGFixupGobj for the gobj chains) and a G line appended to FILE; BH_DAT_CHECK_LOAD=hgp (checkload.c) converts and
 * checks every object in bionicle.dat (the conversion only: the materials, textures and buffers need the renderer,
 * which is not up yet when the dat is set). */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nufile.h"
#include "numtl.h"
#include "nugscn.h"
#include "nuhgobj.h"
#include "nutexanim.h"
#include "nurndr.h"
#include "nurndrstencil.h"
#include "bh_loaders.h"

/* nuhgobj.c's */
void PCFrameLock(void);
void PCFrameUnlock(void);
void d3dCreateIndexBuffer(int length, int usage, int format, int pool, void **ib, void *unknown);
void d3dCreateTextureFromMemory(void *data, int size, void **tex);
void d3dCreateCubeTextureFromMemory(void *data, int size, void **tex);
void NuGHGBindLayers(NUHGOBJ *hgobj);
extern int nughg_version;

/* the file's fields, by their offsets in cl's i686 layout */
#define F32(p, o) (*(const unsigned int *)((const char *)(p) + (o)))
#define FI(p, o) (*(const int *)((const char *)(p) + (o)))
#define F16(p, o) (*(const short *)((const char *)(p) + (o)))
#define F8(p, o) (*(const unsigned char *)((const char *)(p) + (o)))

enum {
    MTL_SIZE = 0x214,
    JOINT_SIZE = 0x60,
    POI_SIZE = 0x50,
    LAYER_SIZE = 0x14,
    GOBJ_SIZE = 0x70,
    GEOM_SIZE = 0x98,
    PRIM_SIZE = 0x50,
    BLEND_SIZE = 0x14,
    FACEON_SIZE = 0x1c,
    TEXANIM_SIZE = 0x20,
    SHADOW_SIZE = 0x10,
    SMESH_SIZE = 8,
    CHDR_SIZE = 8,
    GEOM_VBUFS = NUGEOM_VB_MAX, /* the buffers a geometry has room for (at 0x48; then the vertex types at 0x68) */
    TEX_SIZE = 0x14, /* a texture table's entry */
    BUF_SIZE = 0xc   /* a buffer table's entry */
};

/* The collision headers (nuhgobj.c's NUCOLLISIONDATA and NUCOLLISIONHDR, local there). */
typedef struct {
    int type;
    void *data;
} GHGCOLLHDR;

typedef struct {
    unsigned int nitems;
    GHGCOLLHDR *hdrs;
} GHGCOLL;

/* IDirect3DVertexBuffer9's and IDirect3DIndexBuffer9's Lock and Unlock (nuhgobj.c's NUGHGBUFVTBL) */
typedef struct {
    void *unknown_00[11];
    bh_long32_t(__stdcall *Lock)(void *self, unsigned int offset, unsigned int size, void **data, unsigned int flags);
    bh_long32_t(__stdcall *Unlock)(void *self);
} GHGBUFVTBL;

#define GHG_CHK(name, cond) typedef char ghg_chk_##name[(cond) ? 1 : -1]
/* on i686 the game's structs are the file's layout */
#define GHG_I686(cond) (sizeof(void *) != 4 || (cond))
GHG_CHK(mtl, GHG_I686(sizeof(NUMTL) == MTL_SIZE && offsetof(NUMTL, rs) == 4 && offsetof(NUMTL, unknown_14) == 0x14 &&
                      offsetof(NUMTL, snext) == 0x28 && offsetof(NUMTL, next) == 0x30 &&
                      offsetof(NUMTL, unknown_34) == 0x34 && offsetof(NUMTL, dlist_mtl) == 0x3c &&
                      offsetof(NUMTL, attrib) == 0x40 && offsetof(NUMTL, anim_textures) == 0x70 &&
                      offsetof(NUMTL, alpha) == 0x74 && offsetof(NUMTL, shader) == 0x1bc &&
                      offsetof(NUMTL, desc) == 0xb8 && offsetof(NUMTL, anim) == 0x1c0 &&
                      offsetof(NUMTL, unknown_210) == 0x210));
GHG_CHK(joint, GHG_I686(sizeof(NUJOINTDATA) == JOINT_SIZE && offsetof(NUJOINTDATA, name) == 0x4c &&
                        offsetof(NUJOINTDATA, parent_ix) == 0x50));
GHG_CHK(poi, GHG_I686(sizeof(NUPOINTOFINTEREST) == POI_SIZE && offsetof(NUPOINTOFINTEREST, name) == 0x40 &&
                      offsetof(NUPOINTOFINTEREST, parent_joint_ix) == 0x44));
GHG_CHK(layer, GHG_I686(sizeof(NULAYERDATA) == LAYER_SIZE));
/* the gobjs are the renderer's NUGOBJs (nurndr.c casts them back); NUGOBJPC names three of their fields */
GHG_CHK(gobj, GHG_I686(sizeof(NUGOBJ) == GOBJ_SIZE && offsetof(NUGOBJ, geom) == offsetof(NUGOBJPC, geoms) &&
                       offsetof(NUGOBJ, faceon_geom) == offsetof(NUGOBJPC, faceongeoms) &&
                       offsetof(NUGOBJ, next_gobj) == offsetof(NUGOBJPC, next) && offsetof(NUGOBJ, type) == 8 &&
                       offsetof(NUGOBJ, r) == 0x14 && offsetof(NUGOBJ, exdata) == 0x50 &&
                       offsetof(NUGOBJ, colourref) == 0x5c && offsetof(NUGOBJ, unknown_6c) == 0x6c));
GHG_CHK(geom, GHG_I686(sizeof(NUGEOMPC) == GEOM_SIZE && offsetof(NUGEOMPC, mtl_id) == 8 &&
                       offsetof(NUGEOMPC, prim) == 0x2c && offsetof(NUGEOMPC, unknown_30) == 0x30 &&
                       offsetof(NUGEOMPC, blend) == 0x38 && offsetof(NUGEOMPC, unknown_40) == 0x40 &&
                       offsetof(NUGEOMPC, vbufs) == 0x48));
GHG_CHK(geomtail, GHG_I686(offsetof(NUGEOMPC, vbtype) == 0x68 && offsetof(NUGEOMPC, stride) == 0x88 &&
                           offsetof(NUGEOMPC, unknown_20) == 0x20 && sizeof(NUGEOM) == GEOM_SIZE &&
                           offsetof(NUGEOM, vb) == 0x48 && offsetof(NUGEOM, vbtype) == 0x68 &&
                           offsetof(NUGEOM, stride) == 0x88 && offsetof(NUGEOMVBSET, counts) == 0x2c));
GHG_CHK(prim, GHG_I686(sizeof(NUPRIMPC) == PRIM_SIZE && offsetof(NUPRIMPC, flag) == 0xc));
GHG_CHK(blend, GHG_I686(sizeof(NUBLENDGEOMPC) == BLEND_SIZE && offsetof(NUBLENDGEOMPC, vbuf) == 0x10));
/* On every port target the converted structs are the renderer's, which reads them by its own names (nurndr.c,
 * nurndritem.cpp): the PC views' fields where the renderer's are, as wide (docs/64bit.md 5, step 6). */
#define GHG_SAME(T, f, U, g) (offsetof(T, f) == offsetof(U, g) && sizeof(((T *)0)->f) == sizeof(((U *)0)->g))
GHG_CHK(gobj_view, sizeof(NUGOBJPC) <= sizeof(NUGOBJ) && GHG_SAME(NUGOBJPC, geoms, NUGOBJ, geom) &&
                       GHG_SAME(NUGOBJPC, faceongeoms, NUGOBJ, faceon_geom) && GHG_SAME(NUGOBJPC, next, NUGOBJ, next_gobj) &&
                       GHG_SAME(NUGOBJPC, unknown_08, NUGOBJ, type) && offsetof(NUGOBJPC, unknown_14) == offsetof(NUGOBJ, r));
GHG_CHK(geom_view, sizeof(NUGEOMPC) == sizeof(NUGEOM) && GHG_SAME(NUGEOMPC, next, NUGEOM, next) &&
                       GHG_SAME(NUGEOMPC, mtl, NUGEOM, mtl) && GHG_SAME(NUGEOMPC, mtl_id, NUGEOM, mtl_id) &&
                       GHG_SAME(NUGEOMPC, unknown_20, NUGEOM, unknown_20) && GHG_SAME(NUGEOMPC, prim, NUGEOM, prim) &&
                       GHG_SAME(NUGEOMPC, blend, NUGEOM, vbset) && GHG_SAME(NUGEOMPC, index_buffer, NUGEOM, ib) &&
                       GHG_SAME(NUGEOMPC, unknown_40, NUGEOM, pcflags) && GHG_SAME(NUGEOMPC, num_vbufs, NUGEOM, nvb) &&
                       GHG_SAME(NUGEOMPC, vbufs, NUGEOM, vb) && GHG_SAME(NUGEOMPC, vbtype, NUGEOM, vbtype) &&
                       GHG_SAME(NUGEOMPC, stride, NUGEOM, stride) && GHG_SAME(NUGEOMPC, unknown_8c, NUGEOM, unknown_8c) &&
                       offsetof(NUGEOMPC, unknown_0c) == offsetof(NUGEOM, unknown_0c) &&
                       offsetof(NUGEOMPC, unknown_24) == offsetof(NUGEOM, unknown_24) &&
                       offsetof(NUGEOMPC, unknown_30) == offsetof(NUGEOM, unknown_30));
GHG_CHK(prim_view, sizeof(NUPRIMPC) == sizeof(NUGEOMPRIM) && GHG_SAME(NUPRIMPC, next, NUGEOMPRIM, next) &&
                       offsetof(NUPRIMPC, unknown_04) == offsetof(NUGEOMPRIM, type) &&
                       GHG_SAME(NUPRIMPC, flag, NUGEOMPRIM, unknown_0c));
/* a blend shape: the geometry's NUGEOMVBSET slot, which the skin draw reads as a NUGEOMDLSET (nurndritem.cpp) and
 * NuPCGeomRelease releases the buffer of as vb[3] (nugobj.c) */
GHG_CHK(blend_view, GHG_SAME(NUBLENDGEOMPC, count, NUGEOMDLSET, n) && GHG_SAME(NUBLENDGEOMPC, offsets, NUGEOMDLSET, items) &&
                        GHG_SAME(NUBLENDGEOMPC, unknown_08, NUGEOMDLSET, unknown_08) &&
                        GHG_SAME(NUBLENDGEOMPC, unknown_0c, NUGEOMDLSET, unknown_0c) &&
                        GHG_SAME(NUBLENDGEOMPC, count, NUGEOMVBSET, n) && GHG_SAME(NUBLENDGEOMPC, vbuf, NUGEOMVBSET, vb[3]) &&
                        offsetof(NUBLENDGEOMPC, offsets) == offsetof(NUGEOMVBSET, vb[0]));
GHG_CHK(faceon_view, GHG_SAME(NUFACEONGEOMPC, next, NUFACEONGEOM, next) && GHG_SAME(NUFACEONGEOMPC, mtl, NUFACEONGEOM, mtl) &&
                         GHG_SAME(NUFACEONGEOMPC, unknown_0c, NUFACEONGEOM, faceon_type) &&
                         GHG_SAME(NUFACEONGEOMPC, data, NUFACEONGEOM, faceons));
GHG_CHK(faceon, GHG_I686(sizeof(NUFACEONGEOM) == FACEON_SIZE && offsetof(NUFACEONGEOM, faceons) == 0x10 &&
                         offsetof(NUFACEONGEOM, nfaceons) == 0x14));
GHG_CHK(texanim, GHG_I686(sizeof(NUTEXANIM) == TEXANIM_SIZE && offsetof(NUTEXANIM, numtids) == 0xc &&
                          offsetof(NUTEXANIM, mtl) == 0x10 && offsetof(NUTEXANIM, ntaname) == 0x18 &&
                          offsetof(NUTEXANIM, scriptname) == 0x1c));
GHG_CHK(shadow, GHG_I686(sizeof(NUSHADOWDATA) == SHADOW_SIZE && offsetof(NUSHADOWDATA, nellipsoids) == 0xc &&
                         sizeof(NUSHADOWMESH) == SMESH_SIZE && offsetof(NUSHADOWMESH, verts) == 4));
GHG_CHK(coll, GHG_I686(sizeof(GHGCOLLHDR) == CHDR_SIZE && sizeof(GHGCOLL) == 8));

/* a run of fields without pointers: the file's len bytes at off into T's fields from first on (the same on i686) */
#define RUN(dst, T, first, f, off, len) memcpy((char *)(dst) + offsetof(T, first), (const char *)(f) + (off), (len))

typedef struct {
    const char *file;
    VARIPTR *ptr;
    VARIPTR end;
    const char *name;
    int heap; /* allocations from the heap (the buffer full) */
    int bad;  /* material indices out of range (the original reads past its array) */
    NUMTL **mtls;
    int nummtl;
} GhgConv;

static void *ghg_alloc(GhgConv *cv, size_t size) {
    void *p;

    if (size == 0) {
        return NULL;
    }
    p = (void *)((cv->ptr->intaddr + 15) & ~(bh_uintptr_t)15);
    if (size <= cv->end.intaddr - (bh_uintptr_t)p && (bh_uintptr_t)p <= cv->end.intaddr && (bh_uintptr_t)p >= cv->ptr->intaddr) {
        cv->ptr->intaddr = (bh_uintptr_t)p + size;
        memset(p, 0, size);
        return p;
    }
    if (cv->heap++ == 0) {
        fprintf(stderr, "bh: object %s: the buffer is full; the rest of its structs from the heap\n",
                cv->name != NULL ? cv->name : "(in a pak)");
    }
    return calloc(1, size);
}

/* a display scene's records (bh_disp_convert), from the object's buffer */
static void *ghg_disp_alloc(void *ctx, size_t size, size_t size64) {
    (void)size64;
    return ghg_alloc((GhgConv *)ctx, size);
}

/* a file offset as the original adds the file's address to it (0 too, where it doesn't check) */
static void *ghg_at(GhgConv *cv, unsigned int off) {
    return (void *)((bh_uintptr_t)cv->file + off);
}

/* where the original checks for 0 first */
static void *ghg_off(GhgConv *cv, unsigned int off) {
    return off != 0 ? ghg_at(cv, off) : NULL;
}

/* a field the fix-up leaves as the file has it */
static void *ghg_raw(unsigned int v) {
    return (void *)(bh_uintptr_t)v;
}

static NUMTL *ghg_mtl_ix(GhgConv *cv, int ix) {
    if (cv->mtls != NULL && ix >= 0 && ix < cv->nummtl) {
        return cv->mtls[ix];
    }
    cv->bad++;
    return NULL;
}

static NUMTL *ghg_mtl(GhgConv *cv, const char *f) {
    NUMTL *m = (NUMTL *)ghg_alloc(cv, sizeof(NUMTL));

    bh_mtl_from_file(m, f);
    return m;
}

/* a material's 0x214 bytes in the file (cl's i686 layout) into m: the pointer fields as the file has them */
void bh_mtl_from_file(NUMTL *m, const char *f) {
    memcpy(m, f, 4); /* the flags and unknown_02 */
    m->rs = (NURNDRITEM *)ghg_raw(F32(f, 4));
    m->unknown_08 = (NUMTLGEOMREF *)ghg_raw(F32(f, 8));
    m->unknown_0c = (NUMTLGEOMREF *)ghg_raw(F32(f, 0xc));
    m->unknown_10 = (NUMTLGEOMREF *)ghg_raw(F32(f, 0x10));
    RUN(m, NUMTL, unknown_14, f, 0x14, 0x28 - 0x14);
    m->snext = (NUMTL *)ghg_raw(F32(f, 0x28));
    m->slast = (NUMTL *)ghg_raw(F32(f, 0x2c));
    m->next = (NUMTL *)ghg_raw(F32(f, 0x30)); /* a pass's index until the passes are linked */
    RUN(m, NUMTL, unknown_34, f, 0x34, 0x3c - 0x34);
    m->dlist_mtl = (NUDISPLAYLIST *)ghg_raw(F32(f, 0x3c));
    RUN(m, NUMTL, attrib, f, 0x40, 0x70 - 0x40);
    m->anim_textures = (void **)ghg_raw(F32(f, 0x70));
    RUN(m, NUMTL, alpha, f, 0x74, 0xb8 - 0x74);
    RUN(m, NUMTL, desc, f, 0xb8, 0x1bc - 0xb8); /* the description's head and shader_flags */
    m->shader = FI(f, 0x1bc);
    RUN(m, NUMTL, anim, f, 0x1c0, 0x210 - 0x1c0);
    m->unknown_210 = ghg_raw(F32(f, 0x210));
}

/* NuGHGFixupGobj's blend shape: self-relative offsets (from each field), its offsets made addresses */
static NUBLENDGEOMPC *ghg_blend(GhgConv *cv, const char *f) {
    NUBLENDGEOMPC *b = (NUBLENDGEOMPC *)ghg_alloc(cv, sizeof(NUBLENDGEOMPC));
    const char *of;
    bh_intptr_t *offs;
    int i;

    b->count = FI(f, 0);
    b->unknown_08 = F32(f, 8) != 0 ? (int *)((bh_uintptr_t)f + 8 + F32(f, 8)) : NULL;
    b->unknown_0c = F32(f, 0xc) != 0 ? (int *)((bh_uintptr_t)f + 0xc + F32(f, 0xc)) : NULL;
    of = F32(f, 4) != 0 ? (const char *)((bh_uintptr_t)f + 4 + F32(f, 4)) : NULL;
    if (of != NULL && b->count > 0) {
        offs = (bh_intptr_t *)ghg_alloc(cv, b->count * sizeof(bh_intptr_t));
        for (i = 0; i < b->count; i++) {
            /* a pointer-sized int that holds an address (the type's, as the original's int) */
            offs[i] = F32(of, 4 * i) != 0 ? (bh_intptr_t)((bh_uintptr_t)of + 4 * i + F32(of, 4 * i)) : 0;
        }
        b->offsets = offs;
    } else {
        b->offsets = (bh_intptr_t *)of;
    }
    b->vbuf = FI(f, 0x10); /* an index (-1 for none, sign-extended) until bound */
    return b;
}

/* NuGHGFixupGobj's geometry chain: each geometry's primitives follow it in the file */
static NUGEOMPC *ghg_geoms(GhgConv *cv, unsigned int off) {
    NUGEOMPC *first = NULL;
    NUGEOMPC **link = &first;

    while (off != 0) {
        const char *f = (const char *)ghg_at(cv, off);
        int nvb = (int)F32(f, 0x44);
        NUGEOMPC *g = (NUGEOMPC *)ghg_alloc(cv, sizeof(NUGEOMPC));
        int i;

        g->mtl_id = FI(f, 8);
        g->mtl = ghg_mtl_ix(cv, g->mtl_id);
        RUN(g, NUGEOMPC, unknown_0c, f, 0xc, 0x20 - 0xc);
        g->unknown_20 = FI(f, 0x20);
        RUN(g, NUGEOMPC, unknown_24, f, 0x24, 0x2c - 0x24);
        if (F32(f, 0x2c) != 0) {
            const char *pf = f + GEOM_SIZE;
            NUPRIMPC **pl = &g->prim;

            for (;;) {
                NUPRIMPC *p = (NUPRIMPC *)ghg_alloc(cv, sizeof(NUPRIMPC));

                RUN(p, NUPRIMPC, unknown_04, pf, 4, PRIM_SIZE - 4);
                p->flag = 1;
                *pl = p;
                pl = &p->next;
                if (F32(pf, 0) == 0) {
                    break;
                }
                pf += PRIM_SIZE;
            }
        }
        RUN(g, NUGEOMPC, unknown_30, f, 0x30, 0x38 - 0x30);
        if (F32(f, 0x38) != 0) {
            g->blend = ghg_blend(cv, (const char *)((bh_uintptr_t)f + 0x38 + F32(f, 0x38)));
        }
        g->index_buffer = ghg_raw(F32(f, 0x3c));
        g->unknown_40 = FI(f, 0x40);
        if (nvb < 0 || nvb > GEOM_VBUFS) {
            /* the original's binding would write the buffers over the vertex types (none in the data) */
            fprintf(stderr, "bh: object %s: a geometry with %d vertex buffers; the first %d kept\n",
                    cv->name != NULL ? cv->name : "(in a pak)", nvb, GEOM_VBUFS);
            nvb = nvb < 0 ? 0 : GEOM_VBUFS;
        }
        g->num_vbufs = (unsigned int)nvb;
        for (i = 0; i < GEOM_VBUFS; i++) {
            g->vbufs[i] = FI(f, 0x48 + 4 * i); /* indices (-1 for none, sign-extended) until bound */
        }
        RUN(g, NUGEOMPC, vbtype, f, 0x68, GEOM_SIZE - 0x68);
        *link = g;
        link = &g->next;
        off = F32(f, 0);
    }
    return first;
}

/* NuGHGFixupGobj's face-on chain (the renderer's NUFACEONGEOM; none in the shipped data) */
static NUFACEONGEOM *ghg_faceons(GhgConv *cv, unsigned int off) {
    NUFACEONGEOM *first = NULL;
    NUFACEONGEOM **link = &first;

    while (off != 0) {
        const char *f = (const char *)ghg_at(cv, off);
        NUFACEONGEOM *g = (NUFACEONGEOM *)ghg_alloc(cv, sizeof(NUFACEONGEOM));

        g->mtl_id = FI(f, 8);
        g->mtl = ghg_mtl_ix(cv, g->mtl_id);
        g->faceon_type = FI(f, 0xc);
        g->faceons = (NUFACEON *)ghg_at(cv, F32(f, 0x10));
        RUN(g, NUFACEONGEOM, nfaceons, f, 0x14, FACEON_SIZE - 0x14);
        *link = g;
        link = &g->next;
        off = F32(f, 0);
    }
    return first;
}

/* NuGHGFixupGobj: a gobj chain (the levels of detail, next_gobj) */
static NUGOBJPC *ghg_gobjs(GhgConv *cv, unsigned int off) {
    NUGOBJ *first = NULL;
    NUGOBJ **link = &first;

    while (off != 0) {
        const char *f = (const char *)ghg_at(cv, off);
        NUGOBJ *g = (NUGOBJ *)ghg_alloc(cv, sizeof(NUGOBJ));

        g->sysnext = (NUGOBJ *)ghg_raw(F32(f, 0));
        g->syslast = (NUGOBJ *)ghg_raw(F32(f, 4));
        g->type = FI(f, 8);
        g->geom = F32(f, 0xc) != 0 ? (NUGEOM *)ghg_geoms(cv, F32(f, 0xc)) : NULL;
        g->faceon_geom = F32(f, 0x10) != 0 ? ghg_faceons(cv, F32(f, 0x10)) : NULL;
        RUN(g, NUGOBJ, r, f, 0x14, 0x4c - 0x14);
        RUN(g, NUGOBJ, exdata, f, 0x50, 0x5c - 0x50);
        g->colourref = (struct nucolourref_s *)ghg_raw(F32(f, 0x5c));
        g->colourref_size = FI(f, 0x60);
        g->focolourref = (struct nucolourref_s *)ghg_raw(F32(f, 0x64));
        g->focolourref_size = FI(f, 0x68);
        g->unknown_6c = FI(f, 0x6c);
        *link = g;
        link = &g->next_gobj;
        off = F32(f, 0x4c);
    }
    return (NUGOBJPC *)first;
}

/* a layer's array of gobj chains, one per joint */
static NUGOBJPC **ghg_gobj_array(GhgConv *cv, unsigned int off, int njoints) {
    NUGOBJPC **a;
    int j;

    if (njoints <= 0) {
        return (NUGOBJPC **)ghg_at(cv, off);
    }
    a = (NUGOBJPC **)ghg_alloc(cv, njoints * sizeof(NUGOBJPC *));
    for (j = 0; j < njoints; j++) {
        a[j] = ghg_gobjs(cv, F32(cv->file, off + 4 * j));
    }
    return a;
}

/* Phase 1: the object's structs converted (nothing the original does with them yet: no material added, no texture
 * made); materials' passes still the file's indices. */
static NUHGOBJ *ghg_convert(GhgConv *cv) {
    const char *f = cv->file;
    NUHGOBJ *hgo;
    int i;
    int j;
    int n;

    hgo = (NUHGOBJ *)((cv->ptr->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
    cv->ptr->intaddr = (bh_uintptr_t)hgo + sizeof(NUHGOBJ);
    memset(hgo, 0, sizeof(NUHGOBJ));
    hgo->loadtype = 1;
    if (FI(f, 0x14) != 0) {
        hgo->mtls = (NUMTL **)cv->ptr->intaddr;
        cv->ptr->intaddr += FI(f, 0x10) * sizeof(NUMTL *);
        hgo->nummtl = FI(f, 0x10);
        for (i = 0; i < hgo->nummtl; i++) {
            hgo->mtls[i] = ghg_mtl(cv, (const char *)ghg_at(cv, F32(f, F32(f, 0x14) + 4 * i)));
        }
    }
    cv->mtls = hgo->mtls;
    cv->nummtl = hgo->nummtl;
    *(int *)&hgo->tbrdist = FI(f, 0x84);
    hgo->string_table = (char *)ghg_at(cv, F32(f, 0x30));
    hgo->string_table_size = FI(f, 0x34);
    hgo->num_joints = (unsigned char)F32(f, 0x18);
    if (hgo->num_joints != 0) {
        hgo->joints = (NUJOINTDATA *)ghg_alloc(cv, hgo->num_joints * sizeof(NUJOINTDATA));
        for (i = 0; i < hgo->num_joints; i++) {
            const char *jf = (const char *)ghg_at(cv, F32(f, 0x1c) + JOINT_SIZE * i);

            RUN(&hgo->joints[i], NUJOINTDATA, orient, jf, 0, 0x4c);
            hgo->joints[i].name = (char *)ghg_off(cv, F32(jf, 0x4c));
            RUN(&hgo->joints[i], NUJOINTDATA, parent_ix, jf, 0x50, JOINT_SIZE - 0x50);
        }
    } else {
        hgo->joints = (NUJOINTDATA *)ghg_at(cv, F32(f, 0x1c));
    }
    hgo->T = (NUMTX *)ghg_at(cv, F32(f, 0x20));
    hgo->INV_WT = (NUMTX *)ghg_at(cv, F32(f, 0x24));
    hgo->num_joint_ixs = (unsigned char)F32(f, 0x28);
    hgo->joint_ixs = (unsigned char *)ghg_at(cv, F32(f, 0x2c));
    if (FI(f, 0x38) != 0) {
        hgo->num_poi_ixs = (unsigned char)F32(f, 0x38);
        hgo->poi_ixs = (unsigned char *)ghg_at(cv, F32(f, 0x3c));
    }
    if (FI(f, 0x40) != 0) {
        hgo->num_points_of_interest = (unsigned char)F32(f, 0x40);
        if (hgo->num_points_of_interest != 0) {
            hgo->points_of_interest =
                (NUPOINTOFINTEREST *)ghg_alloc(cv, hgo->num_points_of_interest * sizeof(NUPOINTOFINTEREST));
            for (i = 0; i < hgo->num_points_of_interest; i++) {
                const char *pf = (const char *)ghg_at(cv, F32(f, 0x44) + POI_SIZE * i);

                RUN(&hgo->points_of_interest[i], NUPOINTOFINTEREST, offset, pf, 0, 0x40);
                hgo->points_of_interest[i].name = (char *)ghg_off(cv, F32(pf, 0x40));
                RUN(&hgo->points_of_interest[i], NUPOINTOFINTEREST, parent_joint_ix, pf, 0x44, POI_SIZE - 0x44);
            }
        } else {
            hgo->points_of_interest = (NUPOINTOFINTEREST *)ghg_at(cv, F32(f, 0x44));
        }
    }
    hgo->num_layers = (unsigned char)F32(f, 0x48);
    if (hgo->num_layers != 0) {
        hgo->layers = (NULAYERDATA *)ghg_alloc(cv, hgo->num_layers * sizeof(NULAYERDATA));
        for (i = 0; i < hgo->num_layers; i++) {
            const char *lf = (const char *)ghg_at(cv, F32(f, 0x4c) + LAYER_SIZE * i);
            NULAYERDATA *layer = &hgo->layers[i];

            layer->name = (char *)ghg_off(cv, F32(lf, 0));
            layer->gobjs = F32(lf, 4) != 0 ? ghg_gobj_array(cv, F32(lf, 4), hgo->num_joints) : NULL;
            layer->skin_gobj = ghg_gobjs(cv, F32(lf, 8));
            layer->blend_gobjs = F32(lf, 0xc) != 0 ? ghg_gobj_array(cv, F32(lf, 0xc), hgo->num_joints) : NULL;
            layer->blend_skin_gobj = ghg_gobjs(cv, F32(lf, 0x10));
        }
    } else {
        hgo->layers = (NULAYERDATA *)ghg_at(cv, F32(f, 0x4c));
    }
    *(int *)&hgo->sphere_radius = FI(f, 0x54);
    *(int *)&hgo->sphere_yoff = FI(f, 0x58);
    memcpy(&hgo->min, f + 0x5c, sizeof(NUVEC));
    memcpy(&hgo->max, f + 0x68, sizeof(NUVEC));
    *(int *)&hgo->cylinder_yoff = FI(f, 0x74);
    *(int *)&hgo->cylinder_height = FI(f, 0x78);
    *(int *)&hgo->cylinder_radius = FI(f, 0x7c);
    if (FI(f, 0x80) != 0) {
        const char *cf = (const char *)ghg_at(cv, F32(f, 0x80));
        GHGCOLL *coll = (GHGCOLL *)ghg_alloc(cv, sizeof(GHGCOLL));

        coll->nitems = F32(cf, 0);
        if (coll->nitems != 0) {
            coll->hdrs = (GHGCOLLHDR *)ghg_alloc(cv, coll->nitems * sizeof(GHGCOLLHDR));
            for (i = 0; i < (int)coll->nitems; i++) {
                const char *hf = (const char *)ghg_at(cv, F32(cf, 4) + CHDR_SIZE * i);

                coll->hdrs[i].type = FI(hf, 0);
                coll->hdrs[i].data = ghg_at(cv, F32(hf, 4));
            }
        } else {
            coll->hdrs = (GHGCOLLHDR *)ghg_at(cv, F32(cf, 4));
        }
        hgo->collision_data = coll;
    }
    hgo->numtexanims = FI(f, 0x88);
    if (hgo->numtexanims != 0) {
        n = hgo->numtexanims > 0 ? hgo->numtexanims : 0;
        hgo->texanims = n > 0 ? (NUTEXANIM *)ghg_alloc(cv, n * sizeof(NUTEXANIM))
                              : (NUTEXANIM *)ghg_at(cv, F32(f, 0x8c));
        for (i = 0; i < n; i++) {
            const char *tf = (const char *)ghg_at(cv, F32(f, 0x8c) + TEXANIM_SIZE * i);
            NUTEXANIM *ta = &hgo->texanims[i];

            ta->numtids = F16(tf, 0xc);
            ta->dynalloc = F8(tf, 0xe);
            ta->layer = F8(tf, 0xf);
            if (ta->numtids > 0) {
                /* the original sets bit 15 of each id in the file */
                ta->tids = (short *)ghg_alloc(cv, ta->numtids * sizeof(short));
                for (j = 0; j < ta->numtids; j++) {
                    ta->tids[j] = (short)(F16(ghg_at(cv, F32(tf, 8)), 2 * j) | 0x8000);
                }
            } else {
                ta->tids = (short *)ghg_at(cv, F32(tf, 8));
            }
            ta->mtl = ghg_mtl_ix(cv, FI(tf, 0x10));
            ta->env = (NUTEXANIMENV *)ghg_raw(F32(tf, 0x14)); /* made in phase 2 */
            ta->ntaname = (char *)ghg_at(cv, F32(tf, 0x18));
            ta->scriptname = (char *)ghg_at(cv, F32(tf, 0x1c));
        }
        for (i = 0; i < n - 1; i++) {
            hgo->texanims[i].succ = &hgo->texanims[i + 1];
            hgo->texanims[i + 1].prev = &hgo->texanims[i];
        }
    }
    if (FI(f, 0x50) != 0) {
        const char *sf = (const char *)ghg_at(cv, F32(f, 0x50));
        NUSHADOWDATA *shad;

        for (n = 0; (signed char)F8(sf, SHADOW_SIZE * n + 0xf) != -1; n++) {
        }
        /* the casters and the terminator after them */
        shad = (NUSHADOWDATA *)ghg_alloc(cv, (n + 1) * sizeof(NUSHADOWDATA));
        for (i = 0; i <= n; i++) {
            const char *s = sf + SHADOW_SIZE * i;

            RUN(&shad[i], NUSHADOWDATA, nellipsoids, s, 0xc, 4);
            shad[i].ellipsoids = (NUELLIPSOID *)(i < n && shad[i].nellipsoids != 0 ? ghg_at(cv, F32(s, 0))
                                                                                   : ghg_raw(F32(s, 0)));
            shad[i].cylinders = (NUCYLINDER *)(i < n && shad[i].ncylinders != 0 ? ghg_at(cv, F32(s, 4))
                                                                                : ghg_raw(F32(s, 4)));
            if (i < n && shad[i].nshadow_meshes != 0) {
                shad[i].shadow_meshes = (NUSHADOWMESH *)ghg_alloc(cv, shad[i].nshadow_meshes * sizeof(NUSHADOWMESH));
                for (j = 0; j < shad[i].nshadow_meshes; j++) {
                    const char *mf = (const char *)ghg_at(cv, F32(s, 8) + SMESH_SIZE * j);

                    shad[i].shadow_meshes[j].normals = (NUVEC4 *)ghg_at(cv, F32(mf, 0));
                    shad[i].shadow_meshes[j].verts = (NUVEC4 *)ghg_at(cv, F32(mf, 4));
                }
            } else {
                shad[i].shadow_meshes = (NUSHADOWMESH *)ghg_raw(F32(s, 8));
            }
        }
        hgo->shadow_data = shad;
        hgo->nshadow_data_pc = n;
    }
    /* the Direct3D arrays, in place of the file's tables (filled in phase 2) */
    {
        const char *tb = (const char *)ghg_at(cv, F32(f, F32(f, 0xc)));
        const char *bb = (const char *)ghg_at(cv, F32(f, F32(f, 0xc) + 4));

        n = FI(tb, 0);
        /* a cube texture at the end would clear five slots past it, as the original does in its table */
        hgo->d3d_textures = n > 0 ? (void **)ghg_alloc(cv, (n + 5) * sizeof(void *)) : NULL;
        n = FI(bb, 0);
        if (n > 0) {
            hgo->vertex_buffers = (void **)ghg_alloc(cv, n * sizeof(void *));
            for (i = 0; i < n; i++) {
                /* a buffer of size 0 isn't made: the original's slot keeps the table's bytes there */
                hgo->vertex_buffers[i] = ghg_raw(F32(bb + FI(bb, 0xc), 4 * i));
            }
        } else {
            hgo->vertex_buffers = (void **)(bb + FI(bb, 0xc));
        }
    }
    return hgo;
}

/* NuGHGCreateTextures, from the file's texture block into the converted array (the table not written) */
static void ghg_textures(NUHGOBJ *hgobj, const char *hdr) {
    const char *tex = hdr + FI(hdr, 8);
    char *data = (char *)hdr + FI(hdr, 0xc);
    void **d3d = hgobj->d3d_textures;
    int n = FI(hdr, 0);
    int i;
    int j;
    int id;

#define TEXOFF(k) FI(tex, TEX_SIZE * (k) + 0x10)
/* the original stores the first slot's NULL over the first entry's id before it reads the id (its array is the
 * table): the first texture is never a cube */
#define TEXID(k) ((k) == 0 ? 0 : FI(tex, TEX_SIZE * (k)))
    hgobj->tids = NULL;
    hgobj->numtid = 0;
    hgobj->num_d3d_textures = n;
    if (n > 0) {
        i = 0;
        while (i < n - 1) {
            PCFrameLock();
            d3d[i] = NULL;
            id = TEXID(i);
            if (id < 0) {
                d3dCreateCubeTextureFromMemory(data + TEXOFF(i), TEXOFF(i + 1) - TEXOFF(i), &d3d[i]);
                d3d[i + 1] = NULL;
                d3d[i + 2] = NULL;
                d3d[i + 3] = NULL;
                d3d[i + 4] = NULL;
                d3d[i + 5] = NULL;
                i += 5;
            } else {
                d3dCreateTextureFromMemory(data + TEXOFF(i), TEXOFF(i + 1) - TEXOFF(i), &d3d[i]);
            }
            PCFrameUnlock();
            i++;
        }
        if (i < n) {
            PCFrameLock();
            d3d[i] = NULL;
            if (TEXID(i) < 0) {
                d3dCreateCubeTextureFromMemory(data + TEXOFF(i), FI(hdr, 0x10) - TEXOFF(i), &d3d[i]);
                PCFrameUnlock();
            } else {
                d3dCreateTextureFromMemory(data + TEXOFF(i), FI(hdr, 0x10) - TEXOFF(i), &d3d[i]);
                PCFrameUnlock();
            }
        }
    } else {
        hgobj->d3d_textures = NULL;
    }
#undef TEXOFF
#undef TEXID
    for (j = 0; j < hgobj->nummtl; j++) {
        if (hgobj->mtls[j]->tid == 0) {
            hgobj->mtls[j]->tid = 0;
            hgobj->mtls[j]->unknown_24 = 0;
            hgobj->mtls[j]->unknown_25 = 0;
        } else {
            hgobj->mtls[j]->tid = (hgobj->mtls[j]->tid - 1) | 0x8000;
        }
    }
    for (j = 0; j < hgobj->nummtl; j++) {
        hgobj->mtls[j]->anim_textures = hgobj->d3d_textures;
    }
    for (j = 0; j < hgobj->nummtl; j++) {
        if (hgobj->mtls[j]->next != NULL) {
            if (hgobj->mtls[j]->fxid != 0x98 && hgobj->mtls[j]->fxid != 0x95 && hgobj->mtls[j]->fxid != 0x87 &&
                hgobj->mtls[j]->fxid != 0x86 && hgobj->mtls[j]->fxid != 0x9b && hgobj->mtls[j]->fxid != 0x89 &&
                hgobj->mtls[j]->fxid != 0x99 && hgobj->mtls[j]->fxid != 0x9a && hgobj->mtls[j]->fxid != 0x9c) {
                hgobj->mtls[j]->fxid = hgobj->mtls[j]->next->fxid;
            }
        } else {
            hgobj->mtls[j]->next = NULL;
        }
    }
}

/* NuGHGCreateBuffers, from the file's buffer block into the converted array (the table not written). As nuhgobj.c's
 * port branch: a buffer that failed to create (NULL) is skipped, and the copy and the unlock follow only a lock that
 * succeeded (docs/linux.md 1.31, 1.32; the original locks through either) */
static void ghg_buffers(NUHGOBJ *hgobj, const char *hdr) {
    const char *vbdesc = hdr + FI(hdr, 0xc);
    const char *ibdesc = hdr + FI(hdr, 0x18);
    const char *vbdata = hdr + FI(hdr, 0x10);
    const char *ibdata = hdr + FI(hdr, 0x1c);
    void *vblock;
    void *iblock;
    int size;
    int off;
    int i;

    hgobj->num_vertex_buffers = FI(hdr, 0);
    for (i = 0; i < FI(hdr, 0); i++) {
        PCFrameLock();
        if (FI(vbdesc, BUF_SIZE * i) != 0) {
            size = FI(vbdesc, BUF_SIZE * i);
            off = FI(vbdesc, BUF_SIZE * i + 8);
            d3dCreateVertexBuffer(size, 0, 0, 1, &hgobj->vertex_buffers[i]);
            if (hgobj->vertex_buffers[i] != NULL &&
                (*(GHGBUFVTBL **)hgobj->vertex_buffers[i])->Lock(hgobj->vertex_buffers[i], 0, 0, &vblock, 0) >= 0) {
                memcpy(vblock, vbdata + off, size);
                (*(GHGBUFVTBL **)hgobj->vertex_buffers[i])->Unlock(hgobj->vertex_buffers[i]);
            }
        }
        PCFrameUnlock();
    }
    for (i = 0; i < FI(hdr, 4); i++) {
        PCFrameLock();
        if (0 != FI(ibdesc, BUF_SIZE * i)) {
            size = FI(ibdesc, BUF_SIZE * i);
            off = FI(ibdesc, BUF_SIZE * i + 8);
            d3dCreateIndexBuffer(size, 0, 0x65, 1, &hgobj->index_buffer, NULL); /* D3DFMT_INDEX16 */
            if (hgobj->index_buffer != NULL &&
                (*(GHGBUFVTBL **)hgobj->index_buffer)->Lock(hgobj->index_buffer, 0, 0, &iblock, 0) >= 0) {
                memcpy(iblock, ibdata + off, size);
                (*(GHGBUFVTBL **)hgobj->index_buffer)->Unlock(hgobj->index_buffer);
            }
        }
        PCFrameUnlock();
    }
}

/* Phase 2: what NuGHGFixup does with the relocated object, in its order */
static void ghg_finish(GhgConv *cv, NUHGOBJ *hgo) {
    const char *f = cv->file;
    NUMTL *mtl;
    NUMTL *saved_next;
    NUTEXANIM *ta;
    NUTEXANIMPROG *prog;
    unsigned int u;
    int i;

    for (i = 0; i < hgo->nummtl; i++) {
        if (hgo->mtls[i]->unknown_b4 != 0) {
            hgo->mtls[i]->shader = 0;
        }
        saved_next = hgo->mtls[i]->next;
        NuMtlAdd(hgo->mtls[i]);
        mtl = hgo->mtls[i];
        if (mtl->unknown_b4 == 1 && mtl->fxid == 0x9d && (mtl->desc.flags & 0xff800000) == 0 &&
            mtl->desc.specular_k_cos_power != 0.0f) {
            PCFrameLock();
            NuMtlUpdate(hgo->mtls[i]);
            PCFrameUnlock();
        }
        hgo->mtls[i]->next = saved_next;
        if (hgo->mtls[i]->fxid == 0x82) {
            hgo->mtls[i]->attrib.alpha = 0;
            hgo->mtls[i]->attrib.lighting = 2;
        } else if (hgo->mtls[i]->fxid == 0x81) {
            hgo->mtls[i]->attrib.alpha = 0;
        }
    }
    for (i = 0; i < hgo->nummtl; i++) {
        mtl = hgo->mtls[i];
        u = (unsigned int)(bh_uintptr_t)mtl->next;
        if (u == 0xffffffff) {
            mtl->next = NULL;
        } else if (u != 0 && u < 0x10000) {
            mtl->next = hgo->mtls[u - 1];
        }
    }
    cv->ptr->intaddr = (cv->ptr->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
    if (hgo->numtexanims != 0) {
        for (i = 0; i < hgo->numtexanims; i++) {
            ta = &hgo->texanims[i];
            prog = NuTexAnimProgFind(ta->scriptname);
            cv->ptr->intaddr = (cv->ptr->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
            ta->env = NuTexAnimEnvCreate(cv->ptr, ta->mtl, ta->tids, prog);
        }
        NuTexAnimAddList(hgo->texanims);
    }
    ghg_textures(hgo, (const char *)ghg_at(cv, F32(f, F32(f, 0xc))));
    ghg_buffers(hgo, (const char *)ghg_at(cv, F32(f, F32(f, 0xc) + 4)));
    NuGHGBindLayers(hgo);
    if (FI(f, 4) >= nughg_version + 1 && FI(f, 0x90) != 0) {
        /* a display scene (none in the shipped data): converted as a scene's (scene.c), then the original's fix-up */
        const void **mtl_files = (const void **)calloc((size_t)(hgo->nummtl > 0 ? hgo->nummtl : 1), sizeof(void *));

        for (i = 0; i < hgo->nummtl; i++) {
            mtl_files[i] = ghg_at(cv, F32(f, F32(f, 0x14) + 4 * i));
        }
        hgo->display_scene_pc = bh_disp_convert(ghg_at(cv, F32(f, 0x90)), mtl_files, hgo->mtls, hgo->nummtl,
                                                ghg_disp_alloc, cv, "object", cv->name != NULL ? cv->name : "(in a pak)");
        free((void *)mtl_files);
        FixDisplayScene((NUDISPLAYSCENE *)hgo->display_scene_pc, hgo->mtls, NULL, NULL);
    }
    cv->ptr->intaddr = (cv->ptr->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
}

/* ---- the check: the original's relocation of a copy of the file, and the converted structs against it ---- */

/* NuGHGFixup's relocation of the file at b (what it does to the file's bytes, without the materials added, the
 * environments, textures and buffers made or the geometry bound), into r; its gobj chains by the original's own
 * NuGHGFixupGobj. mtls: room for the materials' pointers. Their passes stay indices (as phase 1 leaves them). */
static void ghg_reloc(char *b, NUHGOBJ *r, NUMTL **mtls) {
    VARIPTR start;
    int *f = (int *)b;
    bh_intptr_t base = (bh_intptr_t)b;
    int *table;
    NULAYERDATA *layer;
    NUGOBJPC **gobjs;
    GHGCOLL *coll;
    NUTEXANIM *ta;
    NUSHADOWDATA *shad;
    NUSHADOWMESH *smesh;
    unsigned int u;
    int nshadow;
    int i;
    int j;

    start.voidptr = b;
    memset(r, 0, sizeof *r);
    r->loadtype = 1;
    if (f[0x14 / 4] != 0) {
        r->mtls = mtls;
        r->nummtl = f[0x10 / 4];
        table = (int *)(f[0x14 / 4] + base);
        for (i = 0; i < r->nummtl; i++) {
            r->mtls[i] = (NUMTL *)(table[i] + base);
        }
    }
    r->tbrdist = *(float *)&f[0x84 / 4];
    r->string_table = (char *)(f[0x30 / 4] + base);
    r->string_table_size = f[0x34 / 4];
    r->num_joints = (unsigned char)f[0x18 / 4];
    r->joints = (NUJOINTDATA *)(f[0x1c / 4] + base);
    r->T = (NUMTX *)(f[0x20 / 4] + base);
    r->INV_WT = (NUMTX *)(f[0x24 / 4] + base);
    r->num_joint_ixs = (unsigned char)f[0x28 / 4];
    r->joint_ixs = (unsigned char *)(f[0x2c / 4] + base);
    for (i = 0; i < r->num_joints; i++) {
        if (*(int *)((char *)r->joints + i * 0x60 + 0x4c) != 0) {
            *(int *)((char *)r->joints + i * 0x60 + 0x4c) += (int)base;
        }
    }
    if (f[0x38 / 4] != 0) {
        r->num_poi_ixs = (unsigned char)f[0x38 / 4];
        r->poi_ixs = (unsigned char *)(f[0x3c / 4] + base);
    }
    if (f[0x40 / 4] != 0) {
        r->num_points_of_interest = (unsigned char)f[0x40 / 4];
        r->points_of_interest = (NUPOINTOFINTEREST *)(f[0x44 / 4] + base);
        for (i = 0; i < r->num_points_of_interest; i++) {
            if (r->points_of_interest[i].name != NULL) {
                r->points_of_interest[i].name += base;
            }
        }
    }
    layer = r->layers = (NULAYERDATA *)(f[0x4c / 4] + base);
    r->num_layers = (unsigned char)f[0x48 / 4];
    for (i = 0; i < r->num_layers; i++, layer++) {
        if (layer->name != NULL) {
            layer->name += base;
        }
        if (layer->gobjs != NULL) {
            gobjs = (NUGOBJPC **)((int)(bh_intptr_t)layer->gobjs + base);
            layer->gobjs = gobjs;
            for (j = 0; j < r->num_joints; j++) {
                if (gobjs[j] != NULL) {
                    gobjs[j] = (NUGOBJPC *)((int)(bh_intptr_t)gobjs[j] + base);
                    NuGHGFixupGobj(start, gobjs[j], r);
                }
            }
        }
        if (layer->skin_gobj != NULL) {
            layer->skin_gobj = (NUGOBJPC *)((int)(bh_intptr_t)layer->skin_gobj + base);
            NuGHGFixupGobj(start, layer->skin_gobj, r);
        }
        if (layer->blend_gobjs != NULL) {
            gobjs = (NUGOBJPC **)((int)(bh_intptr_t)layer->blend_gobjs + base);
            layer->blend_gobjs = gobjs;
            for (j = 0; j < r->num_joints; j++) {
                if (gobjs[j] != NULL) {
                    gobjs[j] = (NUGOBJPC *)((int)(bh_intptr_t)gobjs[j] + base);
                    NuGHGFixupGobj(start, gobjs[j], r);
                }
            }
        }
        if (layer->blend_skin_gobj != NULL) {
            layer->blend_skin_gobj = (NUGOBJPC *)((int)(bh_intptr_t)layer->blend_skin_gobj + base);
            NuGHGFixupGobj(start, layer->blend_skin_gobj, r);
        }
    }
    *(int *)&r->sphere_radius = f[0x54 / 4];
    *(int *)&r->sphere_yoff = f[0x58 / 4];
    r->min = *(NUVEC *)&f[0x5c / 4];
    r->max = *(NUVEC *)&f[0x68 / 4];
    *(int *)&r->cylinder_yoff = f[0x74 / 4];
    *(int *)&r->cylinder_height = f[0x78 / 4];
    *(int *)&r->cylinder_radius = f[0x7c / 4];
    if (f[0x80 / 4] != 0) {
        coll = (GHGCOLL *)(f[0x80 / 4] + base);
        r->collision_data = coll;
        coll->hdrs = (GHGCOLLHDR *)((int)(bh_intptr_t)coll->hdrs + base);
        for (u = 0; u < coll->nitems; u++) {
            coll->hdrs[u].data = (void *)((int)(bh_intptr_t)coll->hdrs[u].data + base);
        }
    }
    r->numtexanims = f[0x88 / 4];
    if (r->numtexanims != 0) {
        r->texanims = (NUTEXANIM *)(f[0x8c / 4] + base);
        for (i = 0; i < r->numtexanims; i++) {
            ta = &r->texanims[i];
            ta->prev = NULL;
            ta->succ = NULL;
            ta->tids = (short *)((int)(bh_intptr_t)ta->tids + base);
            for (j = 0; j < ta->numtids; j++) {
                ta->tids[j] |= 0x8000;
            }
            u = (unsigned int)(bh_uintptr_t)ta->mtl;
            ta->mtl = r->mtls != NULL && u < (unsigned int)r->nummtl ? r->mtls[u] : NULL;
            ta->scriptname += base;
            ta->ntaname += base;
        }
        for (i = 0; i < r->numtexanims - 1; i++) {
            r->texanims[i].succ = &r->texanims[i + 1];
            r->texanims[i + 1].prev = &r->texanims[i];
        }
    }
    if (f[0x50 / 4] != 0) {
        shad = (NUSHADOWDATA *)(f[0x50 / 4] + base);
        r->shadow_data = shad;
        nshadow = 0;
        while ((signed char)shad->joint != -1) {
            nshadow++;
            if (shad->nellipsoids != 0) {
                shad->ellipsoids = (NUELLIPSOID *)((int)(bh_intptr_t)shad->ellipsoids + base);
            }
            if (shad->ncylinders != 0) {
                shad->cylinders = (NUCYLINDER *)((int)(bh_intptr_t)shad->cylinders + base);
            }
            if (shad->nshadow_meshes != 0) {
                smesh = (NUSHADOWMESH *)((int)(bh_intptr_t)shad->shadow_meshes + base);
                shad->shadow_meshes = smesh;
                for (j = 0; j < shad->nshadow_meshes; j++) {
                    smesh->verts = (NUVEC4 *)((int)(bh_intptr_t)smesh->verts + base);
                    smesh->normals = (NUVEC4 *)((int)(bh_intptr_t)smesh->normals + base);
                    smesh++;
                }
            }
            shad++;
        }
        r->nshadow_data_pc = nshadow;
    }
}

typedef struct {
    const char *file;
    const char *copy;
    int size;
    int bad;
    int first; /* the line of ghg.c of the first difference */
    NUMTL **cm;
    NUMTL **rm;
    int nummtl;
    /* the counts the G line gives */
    int gobjs, geoms, prims, vbufs, blends, targets, faceons, shortmtls;
} GhgCmp;

#define BAD(k, cond) ghg_bad((k), (cond), __LINE__)
static void ghg_bad(GhgCmp *k, int cond, int line) {
    if (cond) {
        k->bad++;
        if (k->first == 0) {
            k->first = line;
        }
    }
}

static int cmp_infile(const GhgCmp *k, const void *c, const void *r) {
    return (const char *)c >= k->file && (const char *)c < k->file + k->size && (const char *)r >= k->copy &&
           (const char *)r < k->copy + k->size && (const char *)c - k->file == (const char *)r - k->copy;
}

/* a pointer: the same value (NULL, a field left as the file has it) or the same place in the file */
static void cmp_p(GhgCmp *k, const void *c, const void *r) {
    BAD(k, !(c == r || cmp_infile(k, c, r)));
}

/* a converted struct: in our memory, the reference in the copy */
static int cmp_conv(GhgCmp *k, const void *c, const void *r) {
    int ok = c != NULL && r != NULL && !((const char *)c >= k->file && (const char *)c < k->file + k->size) &&
             (const char *)r >= k->copy && (const char *)r < k->copy + k->size;

    BAD(k, !ok && c != r);
    return ok;
}

static int mtl_ix(NUMTL **m, int n, const NUMTL *p) {
    int i;

    for (i = 0; i < n; i++) {
        if (m[i] == p) {
            return i;
        }
    }
    return p == NULL ? -1 : -2;
}

static void cmp_mtlp(GhgCmp *k, const NUMTL *c, const NUMTL *r) {
    int a = mtl_ix(k->cm, k->nummtl, c);

    BAD(k, a == -2 || a != mtl_ix(k->rm, k->nummtl, r));
}

/* the rest of a struct (size bytes): a copy of each with the pointer fields cleared, byte for byte */
#define CMP_REST(k, T, c, r, size, clear)                                                                            \
    do {                                                                                                               \
        T a_;                                                                                                          \
        T b_;                                                                                                          \
        T *a = &a_;                                                                                                    \
        T *b = &b_;                                                                                                    \
        memcpy(a, (c), (size));                                                                                        \
        memcpy(b, (r), (size));                                                                                        \
        clear;                                                                                                         \
        BAD((k), memcmp(a, b, (size)) != 0);                                                                    \
    } while (0)

/* The room a material has in the file: up to the next of the structures the header places (some objects' materials are
 * an older 0xc0-byte record, and a NUMTL read there runs on into the next ones, the strings and the joints). */
static int mtl_room(const char *file, int size, int moff) {
    static const int fields[] = {0xc, 0x1c, 0x20, 0x24, 0x2c, 0x30, 0x3c, 0x44, 0x4c, 0x50, 0x80, 0x8c};
    int room = size - moff;
    int i;
    int o;

    for (i = 0; i < (int)(sizeof fields / sizeof fields[0]); i++) {
        o = FI(file, fields[i]);
        if (o > moff && o - moff < room) {
            room = o - moff;
        }
    }
    for (i = 0; FI(file, 0x14) != 0 && i < FI(file, 0x10); i++) {
        o = FI(file, FI(file, 0x14) + 4 * i);
        if (o > moff && o - moff < room) {
            room = o - moff;
        }
    }
    return room;
}

/* A material: byte for byte (the pointers the fix-up leaves stay as the file has them). One with less room than a
 * NUMTL: its record against the reference, the rest against the file (where the original's NUMTL runs into the
 * other structures, which its relocation and the materials' own writes change in place, the converted one keeps
 * the file's bytes: docs/64bit.md 5, step 5g). */
static void cmp_mtl(GhgCmp *k, const NUMTL *c, const NUMTL *r) {
    int moff;
    int room;

    if (!cmp_conv(k, c, r)) {
        return;
    }
    moff = (int)((const char *)r - k->copy);
    room = mtl_room(k->file, k->size, moff);
    if (room >= (int)sizeof(NUMTL)) {
        CMP_REST(k, NUMTL, c, r, sizeof(NUMTL), (void)0);
        return;
    }
    k->shortmtls++;
    BAD(k, memcmp(c, r, room) != 0);
    BAD(k, memcmp((const char *)c + room, k->file + moff + room, sizeof(NUMTL) - room) != 0);
}

static void cmp_blend(GhgCmp *k, const NUBLENDGEOMPC *c, const NUBLENDGEOMPC *r) {
    int i;

    if (!cmp_conv(k, c, r)) {
        return;
    }
    k->blends++;
    k->targets += c->count;
    cmp_p(k, c->unknown_08, r->unknown_08);
    cmp_p(k, c->unknown_0c, r->unknown_0c);
    if (c->count > 0 && c->offsets != NULL && cmp_conv(k, c->offsets, r->offsets)) {
        for (i = 0; i < c->count; i++) {
            cmp_p(k, (const void *)(bh_intptr_t)c->offsets[i], (const void *)(bh_intptr_t)r->offsets[i]);
        }
    } else {
        cmp_p(k, c->offsets, r->offsets);
    }
    CMP_REST(k, NUBLENDGEOMPC, c, r, sizeof(NUBLENDGEOMPC),
             (a->offsets = b->offsets = NULL, a->unknown_08 = b->unknown_08 = NULL, a->unknown_0c = b->unknown_0c = NULL));
}

static void cmp_geoms(GhgCmp *k, const NUGEOMPC *c, const NUGEOMPC *r) {
    for (; c != NULL || r != NULL; c = c->next, r = r->next) {
        const NUPRIMPC *cp;
        const NUPRIMPC *rp;

        if (!cmp_conv(k, c, r)) {
            return;
        }
        k->geoms++;
        k->vbufs += c->num_vbufs;
        cmp_mtlp(k, c->mtl, r->mtl);
        for (cp = c->prim, rp = r->prim; cp != NULL || rp != NULL; cp = cp->next, rp = rp->next) {
            if (!cmp_conv(k, cp, rp)) {
                break;
            }
            k->prims++;
            CMP_REST(k, NUPRIMPC, cp, rp, sizeof(NUPRIMPC), (a->next = b->next = NULL));
        }
        if (c->blend != NULL || r->blend != NULL) {
            cmp_blend(k, c->blend, r->blend);
        }
        /* a geometry with more vertex buffers than the struct's (8) is a FAIL: none in the data */
        CMP_REST(k, NUGEOMPC, c, r, sizeof(NUGEOMPC),
                 (a->next = b->next = NULL, a->mtl = b->mtl = NULL, a->prim = b->prim = NULL,
                  a->blend = b->blend = NULL));
    }
}

static void cmp_faceons(GhgCmp *k, const NUFACEONGEOM *c, const NUFACEONGEOM *r) {
    for (; c != NULL || r != NULL; c = c->next, r = r->next) {
        if (!cmp_conv(k, c, r)) {
            return;
        }
        k->faceons++;
        cmp_mtlp(k, c->mtl, r->mtl);
        cmp_p(k, c->faceons, r->faceons);
        CMP_REST(k, NUFACEONGEOM, c, r, sizeof(NUFACEONGEOM),
                 (a->next = b->next = NULL, a->mtl = b->mtl = NULL, a->faceons = b->faceons = NULL));
    }
}

static void cmp_gobjs(GhgCmp *k, const NUGOBJPC *cpc, const NUGOBJPC *rpc) {
    const NUGOBJ *c = (const NUGOBJ *)cpc;
    const NUGOBJ *r = (const NUGOBJ *)rpc;

    for (; c != NULL || r != NULL; c = c->next_gobj, r = r->next_gobj) {
        if (!cmp_conv(k, c, r)) {
            return;
        }
        k->gobjs++;
        cmp_geoms(k, (const NUGEOMPC *)c->geom, (const NUGEOMPC *)r->geom);
        cmp_faceons(k, (const NUFACEONGEOM *)c->faceon_geom, (const NUFACEONGEOM *)r->faceon_geom);
        CMP_REST(k, NUGOBJ, c, r, sizeof(NUGOBJ),
                 (a->geom = b->geom = NULL, a->faceon_geom = b->faceon_geom = NULL, a->next_gobj = b->next_gobj = NULL));
    }
}

static void cmp_gobj_array(GhgCmp *k, NUGOBJPC *const *c, NUGOBJPC *const *r, int njoints) {
    int j;

    if (njoints <= 0 || c == NULL || r == NULL) {
        cmp_p(k, c, r);
        return;
    }
    if (!cmp_conv(k, c, r)) {
        return;
    }
    for (j = 0; j < njoints; j++) {
        cmp_gobjs(k, c[j], r[j]);
    }
}

static void cmp_hgo(GhgCmp *k, const NUHGOBJ *c, const NUHGOBJ *r) {
    int i;
    int j;

    for (i = 0; i < c->nummtl && i < r->nummtl; i++) {
        cmp_mtl(k, c->mtls[i], r->mtls[i]);
    }
    cmp_p(k, c->string_table, r->string_table);
    cmp_p(k, c->T, r->T);
    cmp_p(k, c->INV_WT, r->INV_WT);
    cmp_p(k, c->joint_ixs, r->joint_ixs);
    cmp_p(k, c->poi_ixs, r->poi_ixs);
    if (c->num_joints != 0 && cmp_conv(k, c->joints, r->joints)) {
        for (i = 0; i < c->num_joints; i++) {
            cmp_p(k, c->joints[i].name, r->joints[i].name);
            CMP_REST(k, NUJOINTDATA, &c->joints[i], &r->joints[i], sizeof(NUJOINTDATA), (a->name = b->name = NULL));
        }
    } else {
        cmp_p(k, c->joints, r->joints);
    }
    if (c->num_points_of_interest != 0 && cmp_conv(k, c->points_of_interest, r->points_of_interest)) {
        for (i = 0; i < c->num_points_of_interest; i++) {
            cmp_p(k, c->points_of_interest[i].name, r->points_of_interest[i].name);
            CMP_REST(k, NUPOINTOFINTEREST, &c->points_of_interest[i], &r->points_of_interest[i],
                     sizeof(NUPOINTOFINTEREST), (a->name = b->name = NULL));
        }
    } else {
        cmp_p(k, c->points_of_interest, r->points_of_interest);
    }
    if (c->num_layers != 0 && cmp_conv(k, c->layers, r->layers)) {
        for (i = 0; i < c->num_layers; i++) {
            const NULAYERDATA *cl = &c->layers[i];
            const NULAYERDATA *rl = &r->layers[i];

            cmp_p(k, cl->name, rl->name);
            cmp_gobj_array(k, cl->gobjs, rl->gobjs, c->num_joints);
            cmp_gobjs(k, cl->skin_gobj, rl->skin_gobj);
            cmp_gobj_array(k, cl->blend_gobjs, rl->blend_gobjs, c->num_joints);
            cmp_gobjs(k, cl->blend_skin_gobj, rl->blend_skin_gobj);
        }
    } else {
        cmp_p(k, c->layers, r->layers);
    }
    if (c->collision_data != NULL || r->collision_data != NULL) {
        const GHGCOLL *cc = (const GHGCOLL *)c->collision_data;
        const GHGCOLL *rc = (const GHGCOLL *)r->collision_data;

        if (cmp_conv(k, cc, rc)) {
            BAD(k, cc->nitems != rc->nitems);
            if (cc->nitems != 0 && cmp_conv(k, cc->hdrs, rc->hdrs)) {
                for (i = 0; i < (int)cc->nitems; i++) {
                    BAD(k, cc->hdrs[i].type != rc->hdrs[i].type);
                    cmp_p(k, cc->hdrs[i].data, rc->hdrs[i].data);
                }
            } else {
                cmp_p(k, cc->hdrs, rc->hdrs);
            }
        }
    }
    if (c->numtexanims > 0 && cmp_conv(k, c->texanims, r->texanims)) {
        for (i = 0; i < c->numtexanims; i++) {
            const NUTEXANIM *ct = &c->texanims[i];
            const NUTEXANIM *rt = &r->texanims[i];

            BAD(k, (ct->succ != NULL ? ct->succ - c->texanims : -1) != (rt->succ != NULL ? rt->succ - r->texanims : -1));
            BAD(k, (ct->prev != NULL ? ct->prev - c->texanims : -1) != (rt->prev != NULL ? rt->prev - r->texanims : -1));
            if (ct->numtids > 0 && cmp_conv(k, ct->tids, rt->tids)) {
                for (j = 0; j < ct->numtids; j++) {
                    BAD(k, ct->tids[j] != rt->tids[j]);
                }
            } else {
                cmp_p(k, ct->tids, rt->tids);
            }
            cmp_mtlp(k, ct->mtl, rt->mtl);
            cmp_p(k, ct->ntaname, rt->ntaname);
            cmp_p(k, ct->scriptname, rt->scriptname);
            CMP_REST(k, NUTEXANIM, ct, rt, sizeof(NUTEXANIM),
                     (a->succ = b->succ = NULL, a->prev = b->prev = NULL, a->tids = b->tids = NULL, a->mtl = b->mtl = NULL,
                      a->ntaname = b->ntaname = NULL, a->scriptname = b->scriptname = NULL));
        }
    } else {
        cmp_p(k, c->texanims, r->texanims);
    }
    if (c->shadow_data != NULL && cmp_conv(k, c->shadow_data, r->shadow_data)) {
        const NUSHADOWDATA *cs = (const NUSHADOWDATA *)c->shadow_data;
        const NUSHADOWDATA *rs = (const NUSHADOWDATA *)r->shadow_data;

        /* the casters and the terminator */
        for (i = 0; i <= c->nshadow_data_pc; i++) {
            cmp_p(k, cs[i].ellipsoids, rs[i].ellipsoids);
            cmp_p(k, cs[i].cylinders, rs[i].cylinders);
            if (i < c->nshadow_data_pc && cs[i].nshadow_meshes != 0 && cmp_conv(k, cs[i].shadow_meshes, rs[i].shadow_meshes)) {
                for (j = 0; j < cs[i].nshadow_meshes; j++) {
                    cmp_p(k, cs[i].shadow_meshes[j].normals, rs[i].shadow_meshes[j].normals);
                    cmp_p(k, cs[i].shadow_meshes[j].verts, rs[i].shadow_meshes[j].verts);
                }
            } else {
                cmp_p(k, cs[i].shadow_meshes, rs[i].shadow_meshes);
            }
            CMP_REST(k, NUSHADOWDATA, &cs[i], &rs[i], sizeof(NUSHADOWDATA),
                     (a->ellipsoids = b->ellipsoids = NULL, a->cylinders = b->cylinders = NULL,
                      a->shadow_meshes = b->shadow_meshes = NULL));
        }
    } else {
        cmp_p(k, c->shadow_data, r->shadow_data);
    }
    CMP_REST(k, NUHGOBJ, c, r, sizeof(NUHGOBJ),
             (a->mtls = b->mtls = NULL, a->joints = b->joints = NULL, a->T = b->T = NULL, a->INV_WT = b->INV_WT = NULL,
              a->joint_ixs = b->joint_ixs = NULL, a->layers = b->layers = NULL,
              a->points_of_interest = b->points_of_interest = NULL, a->poi_ixs = b->poi_ixs = NULL,
              a->string_table = b->string_table = NULL, a->shadow_data = b->shadow_data = NULL,
              a->collision_data = b->collision_data = NULL, a->texanims = b->texanims = NULL,
              /* the Direct3D arrays: phase 1's (the reference makes none) */
              a->d3d_textures = b->d3d_textures = NULL, a->vertex_buffers = b->vertex_buffers = NULL));
}

/* the G line's counts that the walk over the converted object doesn't give */
static void ghg_counts(const NUHGOBJ *c, const char *file, int *links, int *tids, int *meshes, int *cubes, int *vbs,
                       int *ibs, int *textures) {
    const char *tb = file + F32(file, F32(file, 0xc));
    const char *bb = file + F32(file, F32(file, 0xc) + 4);
    unsigned int u;
    int i;

    *links = *tids = *meshes = *cubes = 0;
    for (i = 0; i < c->nummtl; i++) {
        u = (unsigned int)(bh_uintptr_t)c->mtls[i]->next;
        *links += u != 0xffffffff && u != 0 && u < 0x10000;
    }
    for (i = 0; i < c->numtexanims; i++) {
        *tids += c->texanims[i].numtids;
    }
    for (i = 0; i < c->nshadow_data_pc; i++) {
        *meshes += ((const NUSHADOWDATA *)c->shadow_data)[i].nshadow_meshes;
    }
    *textures = FI(tb, 0);
    /* as ghg_textures makes them: the first is never a cube */
    for (i = 0; i < *textures; i++) {
        if (i != 0 && FI(tb + FI(tb, 8), TEX_SIZE * i) < 0) {
            ++*cubes;
            i += 5;
        }
    }
    *vbs = FI(bb, 0);
    *ibs = FI(bb, 4);
}

int bh_ghg_check_only;

NUHGOBJ *bh_ghg_fixup(VARIPTR start, VARIPTR *ptr, VARIPTR end, const char *name) {
    const char *out = getenv("BH_DAT_CHECK");
    GhgConv cv;
    NUHGOBJ *hgo;
    char *copy = NULL;
    int size = FI(start.voidptr, 0);
    bh_uintptr_t from;

    memset(&cv, 0, sizeof cv);
    cv.file = (const char *)start.voidptr;
    cv.ptr = ptr;
    cv.end = end;
    cv.name = name;
    if (sizeof(void *) == 4 && out != NULL && *out != '\0' && size > 0 && (copy = (char *)malloc(size)) != NULL) {
        memcpy(copy, start.voidptr, size);
    }
    hgo = ghg_convert(&cv);
    from = (bh_uintptr_t)(hgo->mtls != NULL ? (char *)(hgo->mtls + hgo->nummtl) : (char *)(hgo + 1));
    if (out != NULL && *out != '\0') {
        FILE *fp;
        GhgCmp k;
        NUHGOBJ r;
        NUMTL **rm = NULL;
        int links, tids, meshes, cubes, vbs, ibs, textures;
        char where[80] = "";

        memset(&k, 0, sizeof k);
        k.file = cv.file;
        k.copy = copy;
        k.size = size;
        if (copy != NULL) {
            rm = (NUMTL **)calloc(hgo->nummtl > 0 ? hgo->nummtl : 1, sizeof(NUMTL *));
            ghg_reloc(copy, &r, rm);
            k.cm = hgo->mtls;
            k.rm = r.mtls;
            k.nummtl = hgo->nummtl;
            cmp_hgo(&k, hgo, &r);
        }
        ghg_counts(hgo, cv.file, &links, &tids, &meshes, &cubes, &vbs, &ibs, &textures);
        if (k.bad != 0) {
            sprintf(where, " (%d differences, the first at ghg.c:%d)", k.bad, k.first);
        } else if (cv.bad != 0) {
            sprintf(where, " (%d material indices out of range)", cv.bad);
        }
        if ((fp = fopen(out, "a")) != NULL) {
            fprintf(fp,
                    "G %s: joints %d layers %d mtls %d links %d short %d pois %d poi_ixs %d texanims %d tids %d shadows %d "
                    "meshes %d gobjs %d geoms %d prims %d vbufs %d blends %d targets %d faceons %d textures %d cubes %d "
                    "vbs %d ibs %d strings %d (%d bytes converted, %d left in the buffer%s); %s%s\n",
                    name != NULL ? name : "(in a pak)", hgo->num_joints, hgo->num_layers, hgo->nummtl, links, k.shortmtls,
                    hgo->num_points_of_interest, hgo->num_poi_ixs, hgo->numtexanims, tids, hgo->nshadow_data_pc, meshes,
                    k.gobjs, k.geoms, k.prims, k.vbufs, k.blends, k.targets, k.faceons, textures, cubes, vbs, ibs,
                    hgo->string_table_size, (int)(ptr->intaddr - from),
                    (int)((bh_intptr_t)end.intaddr - (bh_intptr_t)ptr->intaddr),
                    cv.heap != 0 ? ", some from the heap" : "",
                    copy == NULL ? "no in-place load to compare with on this target"
                    : k.bad != 0 || cv.bad != 0 ? "FAIL"
                                                : "OK",
                    where);
            fclose(fp);
        }
        free(rm);
    }
    free(copy);
    if (cv.bad != 0) {
        fprintf(stderr, "bh: object %s: %d material indices out of range (NULL in their place)\n",
                name != NULL ? name : "(in a pak)", cv.bad);
    }
    if (!bh_ghg_check_only) {
        ghg_finish(&cv, hgo);
    }
    return hgo;
}
