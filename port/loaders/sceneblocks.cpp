/* sceneblocks.cpp: a scene's pointer blocks by converting loaders (docs/64bit.md 5, step 5). Port builds only
 * (tools/build.py never compiles port/), with the game's flags and include path.
 *
 * A pointer block is data followed by a table of the slots in it that hold pointers, each slot an offset from its
 * own address. The original's NuPtrBlockRead (nuptrblock.c) adds each listed slot's address to it in place, 0
 * included (a 0 becomes the slot's own address), and the game uses the block's bytes as its structs. Here the
 * structs the game reads are filled from the file's 32-bit offsets, from the scene's buffer, with the pointers the
 * original's fix-up gives (a slot the table doesn't list keeps its value, as in place); the block is not written.
 * The arrays without pointers stay where the file has them. The game reads two kinds:
 *
 * - NKDT, the terrain's kd-tree (DynoScene::LoadTerrainFromGscene): a KdTerrainDescriptor, its four arrays
 *   (vertices, quads, nodes, buckets) in place;
 * - DNO2, the physics set (DynoScene::LoadFromDynoBlock2, LoadPlatforms, CreateShape): a DynoSetData; its bodies
 *   (a name each), platforms (vertices, indices) and convex meshes (vertices, polygons, indices) are new arrays,
 *   the constraints, geoms and transforms in place.
 *
 * The other five (TREE, BOXT, OCLU, ABSP, DYNO) nothing reads: their data is kept as the file has it, unfixed.
 *
 * BH_DAT_CHECK=FILE: each block's numbers, pointers (as offsets from the block's struct, `+0x...`, or `raw` for a
 * slot the table doesn't list) and its arrays' entries are appended to FILE; on i686 each is compared with the
 * original's fix-up of a copy of the block, and the table's slots must be exactly the ones converted. Each block
 * ends `OK` or `FAIL`. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
#include "nufile.h"
#include "nuptrblock.h"
}
#include "Engine/DynoSetData.h"
#include "Geoms/KdTerrain.h"
#include "bh_loaders.h"

/* The file's layouts (cl's i686 layouts), each pointer a 32-bit offset from its own slot. */
struct KdTerrainDescriptorFile {
    int Version;
    int NumVerts;
    int NumNodes;
    int NumQuads;
    int NumBuckets;
    int Verts;
    int Quads;
    int Nodes;
    int Buckets;
};

struct dynoRigidBodyFile {
    float mass;
    float Damping;
    int Name;
    char passive;
    char Hibernating;
    short specialIndex;
    float LocalCom[3];
};

struct dynoPlatformFile {
    int Verts;
    int Indecies;
    unsigned short NumVerts;
    unsigned short NumTris;
    short specialIndex;
};

struct dynoConvexMeshFile {
    short specialIndex;
    short TransformIndex;
    int Verts;
    int Polys;
    int Indecies;
    unsigned short NumPolys;
    unsigned short NumVerts;
    unsigned short NumIndecies;
};

struct DynoSetDataFile {
    int Version;
    int NumBodies;
    int Bodies;
    int NumConstraints;
    int Constraints;
    int NumGeoms;
    int Geoms;
    int NumPlatforms;
    int Platforms;
    int NumMeshes;
    int MeshGeoms;
    int NumTransforms;
    int Transforms;
};

#define BH_CHK(name, cond) typedef char bh_chk_##name[(cond) ? 1 : -1]
BH_CHK(kdfile, sizeof(KdTerrainDescriptorFile) == 0x24);
BH_CHK(bodyfile, sizeof(dynoRigidBodyFile) == 0x1c);
BH_CHK(platfile, sizeof(dynoPlatformFile) == 0x10);
BH_CHK(meshfile, sizeof(dynoConvexMeshFile) == 0x18);
BH_CHK(setfile, sizeof(DynoSetDataFile) == 0x34);
/* On i686 the game's structs are the file's: the converted ones can be compared byte for byte with in place. */
#define BH_I686(t, f) BH_CHK(t##_##f, sizeof(void *) != 4 || offsetof(t, f) == offsetof(t##File, f))
BH_I686(KdTerrainDescriptor, Buckets);
BH_I686(dynoRigidBody, LocalCom);
BH_I686(dynoPlatform, specialIndex);
BH_I686(dynoConvexMesh, NumIndecies);
BH_I686(DynoSetData, Transforms);
BH_CHK(i686sizes, sizeof(void *) != 4 || (sizeof(KdTerrainDescriptor) == 0x24 && sizeof(dynoRigidBody) == 0x1c &&
                                          sizeof(dynoPlatform) == 0x10 && sizeof(dynoConvexMesh) == 0x18 &&
                                          sizeof(DynoSetData) == 0x34));

/* The block's pointer table: at the block's start an offset (from the start) to it, then a count and the entries,
 * each an offset from its own address to a slot. */
struct PtrTable {
    const int *ents;
    int n;
    int used; /* listed slots converted */
};

static void pt_init(PtrTable *t, void *block) {
    const char *tb = (const char *)block + *(const unsigned int *)block;

    t->n = *(const int *)tb;
    t->ents = (const int *)(tb + 4);
    t->used = 0;
}

static int pt_listed(const PtrTable *t, const void *slot) {
    int i;

    for (i = 0; i < t->n; i++) {
        if ((const char *)&t->ents[i] + t->ents[i] == (const char *)slot) {
            return 1;
        }
    }
    return 0;
}

/* The pointer a slot gives after the original's fix-up: its own address plus its offset when the table lists it,
 * else its value. */
static void *pt_ptr(PtrTable *t, const int *slot) {
    if (pt_listed(t, slot)) {
        t->used++;
        return (void *)((const char *)slot + *slot);
    }
    return (void *)(uintptr_t)(unsigned int)*slot;
}

static int pt_size(void *block) {
    unsigned int off = *(const unsigned int *)block;

    return (int)off + 4 + 4 * *(const int *)((const char *)block + off);
}

static void *scene_alloc(int size) {
    void *p = bh_scene_alloc(size, 16);

    if (p == NULL && size > 0) {
        /* the scene's buffer is full: where the original had the block's bytes, the port needs these */
        fprintf(stderr, "bh: scene block: the scene's buffer is full; %d bytes from the heap\n", size);
        p = calloc(1, size);
    }
    return p;
}

/* ---- the check ---- */

static FILE *check_open(void) {
    const char *out = getenv("BH_DAT_CHECK");

    if (out == NULL || *out == '\0') {
        return NULL;
    }
    return fopen(out, "a");
}

/* The original's in-place load of a copy of the block (i686: it stores addresses in 32-bit slots); NULL
 * elsewhere. */
static char *inplace_copy(void *block, int size) {
    char *copy;
    NUFILE fh;

    if (sizeof(void *) != 4 || (copy = (char *)malloc(size)) == NULL) {
        return NULL;
    }
    memcpy(copy, block, size);
    fh = NuMemFileOpen(copy, size, NUFILE_READ);
    if (fh == 0) {
        free(copy);
        return NULL;
    }
    NuPtrBlockRead(fh);
    NuMemFileClose(fh);
    return copy;
}

struct Check {
    FILE *f;
    const char *block; /* the file's block */
    const char *base;  /* the file's struct (block + 4), for the dump's offsets */
    const char *copy;  /* the in-place copy, or NULL */
    int size;          /* the block's */
    int bad;
    char line[512];
    int len;
};

static void ck_put(Check *c, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void ck_put(Check *c, const char *fmt, ...) {
    va_list ap;
    int n;

    if (c->len >= (int)sizeof c->line - 1) {
        return;
    }
    va_start(ap, fmt);
#ifdef _WIN32
    /* the clang-cl build's C library (7.1's) has only _vsnprintf: -1 and no terminator when the line is full */
    n = _vsnprintf(c->line + c->len, sizeof c->line - 1 - c->len, fmt, ap);
#else
    n = vsnprintf(c->line + c->len, sizeof c->line - c->len, fmt, ap);
#endif
    va_end(ap);
    c->line[sizeof c->line - 1] = '\0';
    if (n < 0 || n > (int)sizeof c->line - 1 - c->len) {
        c->len = sizeof c->line - 1;
    } else {
        c->len += n;
    }
}

static void ck_end(Check *c, int bad) {
    if (c->f != NULL) {
        fprintf(c->f, "%s%s\n", c->line, c->copy == NULL ? "" : bad ? "; FAIL" : "; OK");
    }
    c->len = 0;
    c->line[0] = '\0';
    c->bad += bad;
}

/* A converted pointer against the in-place one at the same place of the copy: the same offset into its own copy
 * of the block, or the same value (a slot the table doesn't list). Dumped as an offset from the struct. */
static int ck_ptr(Check *c, const char *name, const void *conv, const void *ip) {
    const char *p = (const char *)conv;
    int bad = 0;

    if (p >= c->base && p < c->block + c->size) {
        ck_put(c, " %s +%#x", name, (unsigned int)(p - c->base));
    } else {
        ck_put(c, " %s raw %#x", name, (unsigned int)(uintptr_t)p);
    }
    if (c->copy != NULL) {
        bad = !(conv == ip || (conv != NULL && ip != NULL && p - c->block == (const char *)ip - c->copy));
        if (bad) {
            ck_put(c, " (in place %#x)", (unsigned int)((const char *)ip - c->copy));
        }
    }
    return bad;
}

#define CK_NUM(c, name, conv, ip) (ck_put(c, " %s %d", name, (int)(conv)), (c)->copy != NULL && (int)(conv) != (int)(ip))

static void ck_begin(Check *c, void *block) {
    c->f = check_open();
    c->block = (const char *)block;
    c->base = (const char *)block + 4;
    c->size = pt_size(block);
    c->copy = c->f != NULL ? inplace_copy(block, c->size) : NULL;
    c->bad = 0;
    c->len = 0;
    c->line[0] = '\0';
}

/* old: a block older than its reader's layout (a version 8 DNO2: its table lists slots past the fields the game
 * reads, which hold no entries), whose other slots need not be converted */
static void ck_close(Check *c, const char *kind, const char *scene, const PtrTable *t, int old) {
    if (c->f == NULL) {
        return;
    }
    fprintf(c->f, "%s %s: %d of the table's %d slots converted%s; %s\n", kind, scene, t->used, t->n,
            old && t->used != t->n ? " (an older layout: the others unread)" : "",
            c->copy == NULL                            ? "no in-place load to compare with on this target"
            : c->bad != 0 || (t->used != t->n && !old) ? "FAIL"
                                                       : "OK");
    fclose(c->f);
    free((void *)c->copy);
}

/* ---- NKDT ---- */

extern "C" void *bh_scene_kd_block(void *block, const char *scene) {
    KdTerrainDescriptorFile *f = (KdTerrainDescriptorFile *)((char *)block + 4);
    KdTerrainDescriptor *d = (KdTerrainDescriptor *)scene_alloc(sizeof(KdTerrainDescriptor));
    PtrTable t;
    Check c;

    if (scene == NULL) {
        scene = "(null)";
    }

    pt_init(&t, block);
    d->Version = f->Version;
    d->NumVerts = f->NumVerts;
    d->NumNodes = f->NumNodes;
    d->NumQuads = f->NumQuads;
    d->NumBuckets = f->NumBuckets;
    d->Verts = (VuVec *)pt_ptr(&t, &f->Verts);
    d->Quads = (KdQuad *)pt_ptr(&t, &f->Quads);
    d->Nodes = (KdNode *)pt_ptr(&t, &f->Nodes);
    d->Buckets = (KdBucket *)pt_ptr(&t, &f->Buckets);

    ck_begin(&c, block);
    if (c.f != NULL) {
        const KdTerrainDescriptor *ip = c.copy != NULL ? (const KdTerrainDescriptor *)(c.copy + 4) : d;
        int bad = 0;

        ck_put(&c, "K %s:", scene);
        bad |= CK_NUM(&c, "version", d->Version, ip->Version);
        bad |= CK_NUM(&c, "verts", d->NumVerts, ip->NumVerts);
        bad |= CK_NUM(&c, "nodes", d->NumNodes, ip->NumNodes);
        bad |= CK_NUM(&c, "quads", d->NumQuads, ip->NumQuads);
        bad |= CK_NUM(&c, "buckets", d->NumBuckets, ip->NumBuckets);
        bad |= ck_ptr(&c, "Verts", d->Verts, ip->Verts);
        bad |= ck_ptr(&c, "Quads", d->Quads, ip->Quads);
        bad |= ck_ptr(&c, "Nodes", d->Nodes, ip->Nodes);
        bad |= ck_ptr(&c, "Buckets", d->Buckets, ip->Buckets);
        ck_end(&c, bad);
    }
    ck_close(&c, "K", scene, &t, 0);
    return d;
}

/* ---- DNO2 ---- */

extern "C" void *bh_scene_dyno_block(void *block, const char *scene) {
    DynoSetDataFile *f = (DynoSetDataFile *)((char *)block + 4);
    DynoSetData *d = (DynoSetData *)scene_alloc(sizeof(DynoSetData));
    dynoRigidBodyFile *fb = NULL;
    dynoPlatformFile *fp = NULL;
    dynoConvexMeshFile *fm = NULL;
    PtrTable t;
    Check c;
    int i;

    if (scene == NULL) {
        scene = "(null)";
    }

    pt_init(&t, block);
    d->Version = f->Version;
    d->NumBodies = f->NumBodies;
    d->NumConstraints = f->NumConstraints;
    d->NumGeoms = f->NumGeoms;
    d->NumPlatforms = f->NumPlatforms;
    d->NumMeshes = f->NumMeshes;
    d->NumTransforms = f->NumTransforms;
    d->Constraints = (dynoConstraint *)pt_ptr(&t, &f->Constraints);
    d->Geoms = (dynoGeom *)pt_ptr(&t, &f->Geoms);
    d->Transforms = (VuMtx *)pt_ptr(&t, &f->Transforms);
    /* the arrays that hold pointers: new ones when the table lists them and they have entries, else the
     * pointer as in place (no entries to read through it) */
    d->Bodies = (dynoRigidBody *)pt_ptr(&t, &f->Bodies);
    if (pt_listed(&t, &f->Bodies) && f->NumBodies > 0) {
        fb = (dynoRigidBodyFile *)d->Bodies;
        d->Bodies = (dynoRigidBody *)scene_alloc(f->NumBodies * (int)sizeof(dynoRigidBody));
        for (i = 0; i < f->NumBodies; i++) {
            dynoRigidBody *b = &d->Bodies[i];

            b->mass = fb[i].mass;
            b->Damping = fb[i].Damping;
            b->Name = (char *)pt_ptr(&t, &fb[i].Name);
            b->passive = fb[i].passive;
            b->Hibernating = fb[i].Hibernating;
            b->specialIndex = fb[i].specialIndex;
            b->LocalCom[0] = fb[i].LocalCom[0];
            b->LocalCom[1] = fb[i].LocalCom[1];
            b->LocalCom[2] = fb[i].LocalCom[2];
        }
    }
    d->Platforms = (dynoPlatform *)pt_ptr(&t, &f->Platforms);
    if (pt_listed(&t, &f->Platforms) && f->NumPlatforms > 0) {
        fp = (dynoPlatformFile *)d->Platforms;
        d->Platforms = (dynoPlatform *)scene_alloc(f->NumPlatforms * (int)sizeof(dynoPlatform));
        for (i = 0; i < f->NumPlatforms; i++) {
            dynoPlatform *p = &d->Platforms[i];

            p->Verts = (VuVec *)pt_ptr(&t, &fp[i].Verts);
            p->Indecies = (unsigned short *)pt_ptr(&t, &fp[i].Indecies);
            p->NumVerts = fp[i].NumVerts;
            p->NumTris = fp[i].NumTris;
            p->specialIndex = fp[i].specialIndex;
        }
    }
    d->MeshGeoms = (dynoConvexMesh *)pt_ptr(&t, &f->MeshGeoms);
    if (pt_listed(&t, &f->MeshGeoms) && f->NumMeshes > 0) {
        fm = (dynoConvexMeshFile *)d->MeshGeoms;
        d->MeshGeoms = (dynoConvexMesh *)scene_alloc(f->NumMeshes * (int)sizeof(dynoConvexMesh));
        for (i = 0; i < f->NumMeshes; i++) {
            dynoConvexMesh *m = &d->MeshGeoms[i];

            m->specialIndex = fm[i].specialIndex;
            m->TransformIndex = fm[i].TransformIndex;
            m->Verts = (VuVec *)pt_ptr(&t, &fm[i].Verts);
            m->Polys = (dynoPolygon *)pt_ptr(&t, &fm[i].Polys);
            m->Indecies = (unsigned short *)pt_ptr(&t, &fm[i].Indecies);
            m->NumPolys = fm[i].NumPolys;
            m->NumVerts = fm[i].NumVerts;
            m->NumIndecies = fm[i].NumIndecies;
        }
    }

    ck_begin(&c, block);
    if (c.f != NULL) {
        const DynoSetData *ip = c.copy != NULL ? (const DynoSetData *)(c.copy + 4) : d;
        int bad = 0;

        ck_put(&c, "D %s:", scene);
        bad |= CK_NUM(&c, "version", d->Version, ip->Version);
        bad |= CK_NUM(&c, "bodies", d->NumBodies, ip->NumBodies);
        bad |= CK_NUM(&c, "constraints", d->NumConstraints, ip->NumConstraints);
        bad |= CK_NUM(&c, "geoms", d->NumGeoms, ip->NumGeoms);
        bad |= CK_NUM(&c, "platforms", d->NumPlatforms, ip->NumPlatforms);
        bad |= CK_NUM(&c, "meshes", d->NumMeshes, ip->NumMeshes);
        bad |= CK_NUM(&c, "transforms", d->NumTransforms, ip->NumTransforms);
        /* the converted arrays against their file arrays' places in the copy */
        bad |= ck_ptr(&c, "Bodies", fb != NULL ? (void *)fb : (void *)d->Bodies, ip->Bodies);
        bad |= ck_ptr(&c, "Constraints", d->Constraints, ip->Constraints);
        bad |= ck_ptr(&c, "Geoms", d->Geoms, ip->Geoms);
        bad |= ck_ptr(&c, "Platforms", fp != NULL ? (void *)fp : (void *)d->Platforms, ip->Platforms);
        bad |= ck_ptr(&c, "MeshGeoms", fm != NULL ? (void *)fm : (void *)d->MeshGeoms, ip->MeshGeoms);
        bad |= ck_ptr(&c, "Transforms", d->Transforms, ip->Transforms);
        ck_end(&c, bad);
        for (i = 0; fb != NULL && i < d->NumBodies; i++) {
            const dynoRigidBody *b = &d->Bodies[i];
            const dynoRigidBody *q = c.copy != NULL ? &ip->Bodies[i] : b;

            ck_put(&c, "D body %d:", i);
            bad = memcmp(&b->mass, &q->mass, 8) != 0 || memcmp(b->LocalCom, q->LocalCom, 12) != 0;
            ck_put(&c, " mass %g damping %g com %g %g %g", b->mass, b->Damping, b->LocalCom[0], b->LocalCom[1],
                   b->LocalCom[2]);
            bad |= CK_NUM(&c, "passive", b->passive, q->passive);
            bad |= CK_NUM(&c, "hibernating", b->Hibernating, q->Hibernating);
            bad |= CK_NUM(&c, "special", b->specialIndex, q->specialIndex);
            bad |= ck_ptr(&c, "Name", b->Name, q->Name);
            ck_end(&c, bad);
        }
        for (i = 0; fp != NULL && i < d->NumPlatforms; i++) {
            const dynoPlatform *p = &d->Platforms[i];
            const dynoPlatform *q = c.copy != NULL ? &ip->Platforms[i] : p;

            ck_put(&c, "D platform %d:", i);
            bad = CK_NUM(&c, "verts", p->NumVerts, q->NumVerts);
            bad |= CK_NUM(&c, "tris", p->NumTris, q->NumTris);
            bad |= CK_NUM(&c, "special", p->specialIndex, q->specialIndex);
            bad |= ck_ptr(&c, "Verts", p->Verts, q->Verts);
            bad |= ck_ptr(&c, "Indecies", p->Indecies, q->Indecies);
            ck_end(&c, bad);
        }
        for (i = 0; fm != NULL && i < d->NumMeshes; i++) {
            const dynoConvexMesh *m = &d->MeshGeoms[i];
            const dynoConvexMesh *q = c.copy != NULL ? &ip->MeshGeoms[i] : m;

            ck_put(&c, "D mesh %d:", i);
            bad = CK_NUM(&c, "special", m->specialIndex, q->specialIndex);
            bad |= CK_NUM(&c, "transform", m->TransformIndex, q->TransformIndex);
            bad |= CK_NUM(&c, "polys", m->NumPolys, q->NumPolys);
            bad |= CK_NUM(&c, "verts", m->NumVerts, q->NumVerts);
            bad |= CK_NUM(&c, "indices", m->NumIndecies, q->NumIndecies);
            bad |= ck_ptr(&c, "Verts", m->Verts, q->Verts);
            bad |= ck_ptr(&c, "Polys", m->Polys, q->Polys);
            bad |= ck_ptr(&c, "Indecies", m->Indecies, q->Indecies);
            ck_end(&c, bad);
        }
    }
    ck_close(&c, "D", scene, &t, d->Version < 9);
    return d;
}

/* ---- the blocks nothing reads ---- */

extern "C" void *bh_scene_unread_block(void *block, const char *kind, const char *scene) {
    FILE *f = check_open();

    if (scene == NULL) {
        scene = "(null)";
    }
    if (f != NULL) {
        fprintf(f, "P %s %s: %d bytes, %d pointers, not fixed up (nothing reads it)\n", kind, scene,
                (int)*(const unsigned int *)block - 4, *(const int *)((const char *)block + *(const unsigned int *)block));
        fclose(f);
    }
    return (char *)block + 4;
}
