#include "nugscn.h"

#include "folded.h"
#include "nuanim.h"
#include "nuanimv3.h"
#include "nucamera.h"
#include "nudlist.h"
#include "nufile.h"
#include "numtl.h"
#include "nuptrblock.h"
#include "nurndr.h"
#include "nufloat.h"
#include "nustring.h"
#include "nutex.h"
#include "nutexanim.h"

#include <string.h>
#ifdef __clang__
#include "../../../../port/loaders/bh_loaders.h"
/* The records the readers below used in place, converted into structs of the port's own (port/loaders/scene.c;
 * docs/64bit.md 5, step 7), and each record's size in the file (cl's i686 layout) for the reader's seek. */
#define GSCN_MTL(f) bh_gscn_mtl(f)
#define GSCN_GEOM(f) bh_gscn_geom(f)
#define GSCN_PRIM(f) bh_gscn_prim(f)
#define GSCN_FACEON(f) bh_gscn_faceon(f)
#define GSCN_VBSET(geom, fh, size) bh_gscn_vbset(geom, NuMemFileAddr(fh), size)
#define GSCN_INSTANCES(f, n) bh_gscn_instances(f, n)
#define GSCN_SPECIALS(f, n) bh_gscn_specials(f, n)
#define GSCN_TEXANIMS(f, n) bh_gscn_texanims(f, n)
#define GSCN_TIDS(f, tex, n) bh_gscn_tids(f, tex, n)
#define GSCN_ROOMS(f, n) bh_gscn_rooms(f, n)
#define GSCN_PORTALS(f, n) bh_gscn_portals(f, n)
#define GSCN_ALA3(f, n) bh_gscn_ala3(f, n)
#define GSCN_ALA3_SLOT(orig, conv) (conv) /* converted already */
#define GSCN_SIZE(T, size) (size)
#define GSCN_BEGIN(name) bh_gscn_begin(name)
#define GSCN_CHECK(file, size) bh_gscn_check(file, size)
#define GSCN_DISP(fh) bh_gscn_disp(NuMemFileAddr(fh), gscfile) /* none shipped: converted (scene.c) */
#else
#define GSCN_MTL(f) (f)
#define GSCN_GEOM(f) (f)
#define GSCN_PRIM(f) (f)
#define GSCN_FACEON(f) (f)
#define GSCN_VBSET(geom, fh, size) FIXUP((geom)->vbset)
#define GSCN_INSTANCES(f, n) (f)
#define GSCN_SPECIALS(f, n) (f)
#define GSCN_TEXANIMS(f, n) (f)
#define GSCN_TIDS(f, tex, n) (f)
#define GSCN_ROOMS(f, n) (f)
#define GSCN_PORTALS(f, n) (f)
#define GSCN_ALA3(f, n) (f)
#define GSCN_ALA3_SLOT(orig, conv) (orig)
#define GSCN_SIZE(T, size) sizeof(T)
#define GSCN_BEGIN(name)
#define GSCN_CHECK(file, size)
#define GSCN_DISP(fh) NuMemFileAddr(fh)
#endif

/* PC scene loading and removal (PS2: nu3d/ps2/nugscn.c). The PC loads a ".nup" file
 * into the caller's buffer and fixes it up in place; the Direct3D buffers it creates are
 * held in the scene's PC fields and released with it. */

/* The load context (PS2 layout). */
typedef struct gsc_load_context_s {
    int memsize;
    VARIPTR memfile;
    VARIPTR *buffer;
    VARIPTR buffend;
    char *gscfile;
} GSC_LOAD_CONTEXT;

/* pcapi and the Direct3D wrappers (not decompiled yet). */
void PCFrameLock(void);
void PCFrameUnlock(void);
void d3dRelease(void **obj);
#ifndef __clang__ /* nurndr.h declares it with other integer types; cl warns (C4028), clang rejects. Same 32-bit arguments */
void d3dCreateVertexBuffer(int length, int usage, int fvf, int pool, void **vb);
#endif
void d3dCreateIndexBuffer(int length, int usage, int format, int pool, void **ib, void *unknown);
void d3dCreateTextureFromMemory(void *data, int size, void **tex);
void d3dCreateCubeTextureFromMemory(void *data, int size, void **tex);

/* Not decompiled yet. */
void NuGobjDestroy(NUGOBJ *gobj);
int NuRndrShadowsEnabled(void);
int NuRndrGetShadowCamera(int index, NUCAMERA *camera);
extern unsigned char nurndr_unknown_3513d58;
extern int nurndr_unknown_3513d5c;
extern int nurndr_unknown_3513d60;
extern NUCAMERA global_camera;

// GLOBAL: BIONICLE 0x616c54
int disable_crossfade = 1;

/* Set by NuInitHardware (to 1.0f, 0.5f and 0) and never read (names ours). */
// GLOBAL: BIONICLE 0x616c58
float nugscn_unknown_616c58 = 1.5f;

// GLOBAL: BIONICLE 0x616c5c
float nugscn_unknown_616c5c = 0.5f;

// GLOBAL: BIONICLE 0x348cad4
int nugscn_unknown_348cad4;

/* Set: an instance's draw distance never pushes the far clip past the camera's (name
 * ours). */
// GLOBAL: BIONICLE 0x96ce28
int nugscn_unknown_96ce28;

// GLOBAL: BIONICLE 0x348cac8
static VARIPTR buffer_start;

// GLOBAL: BIONICLE 0x348caac
static VARIPTR *buffer_freeptr;

// GLOBAL: BIONICLE 0x348cacc
static VARIPTR buffer_tmpptr;

// GLOBAL: BIONICLE 0x348c998
static VARIPTR buffer_endptr;

// GLOBAL: BIONICLE 0x348c9a0
static VARIPTR buffer_tmpstart;

// GLOBAL: BIONICLE 0x348caa8
static VARIPTR buffer_tmpend;

// GLOBAL: BIONICLE 0x348c994
static VARIPTR readfile_base;

// GLOBAL: BIONICLE 0x348cab0
static GSC_LOAD_CONTEXT gsc_load_context;

// GLOBAL: BIONICLE 0x348c99c
static NUGSCN *gscene;

/* Point sizes of named splines (PS2 layout). */
typedef struct nugscfg_s {
    char *name;
    int datasize;
} NUGSCFG;

// GLOBAL: BIONICLE 0x348cad0
NUGSCFG *nugscn_cfg;

// GLOBAL: BIONICLE 0x348cae0
static int already_got_texanimset;

/* The file stores pointers as offsets from where they are stored (0 for NULL). */
#define FIXUP(p) ((p) != NULL ? (void *)((bh_intptr_t)(p) + (bh_intptr_t)&(p)) : NULL)

/* Whether a gobj at wm is in the current camera's view; a gobj with a lower level of
 * detail that isn't one itself is tested at its origin offset (name ours). */
// FUNCTION: BIONICLE 0x548350
int GScnGobjInView(NUGOBJ *gobj, NUMTX *wm, int unused) {
    NUMTX m;
    NUMTX mtx;
    int outcode;

    if (gobj->next_gobj != NULL && (gobj->flags & 2) == 0) {
        NuMtxSetIdentity(&m);
        m._30 = gobj->exdata.origin.x;
        m._31 = gobj->exdata.origin.y;
        m._32 = gobj->exdata.origin.z;
        NuMtxMul(&mtx, &m, wm);
        outcode = NuCameraClipTestExtents(&gobj->min, &gobj->max, &mtx, 0.0f, 0);
    } else {
        outcode = NuCameraClipTestExtents(&gobj->min, &gobj->max, wm, 0.0f, 0);
    }
    if (outcode > 1) {
        outcode = 1;
    }
    return outcode;
}

/* Flags the visible instances that the shadow light's camera sees as receiving shadows
 * (name ours). */
// FUNCTION: BIONICLE 0x5483f0
void NuGScnShadowReceivers(NUGSCN *scn) {
    NUMTX windmtx;
    NUCAMERA scam;
    NUCAMERA cam;
    NUINSTANCE *i;
    int cnt;

    cam = *NuCameraGetCam();
    if (NuRndrGetShadowCamera(0, &scam) == -1) {
        return;
    }
    NuCameraSet(&scam);
    cnt = scn->numinstance;
    i = scn->instances + cnt;
    for (; cnt != 0; cnt--) {
        i--;
        if (i->flags.visible & (i->flags.visitest || i->flags.novisitest)) {
            if (i->anim != NULL) {
                i->flags.receives_shadows = GScnGobjInView(scn->gobjs[i->objid], &i->anim->mtx, 0);
            } else if ((float)i->windscale == 0.0f) {
                i->flags.receives_shadows = GScnGobjInView(scn->gobjs[i->objid], &i->mtx, 0);
            } else {
                WindShear(&windmtx, &i->mtx, i->windscale, i->windspeed);
                i->flags.receives_shadows = GScnGobjInView(scn->gobjs[i->objid], &windmtx, 0);
            }
        } else {
            i->flags.receives_shadows = 0;
        }
    }
    NuCameraSet(&cam);
}

/* The PC never draws the cross-fade, so this only steps the gobj counter on. */
// FUNCTION: BIONICLE 0x548520
void NuGSceneProcessCrossFade(NUGSCN *sc) {
    int count;

    if (disable_crossfade != 0) {
        return;
    }
    if (sc->gobjs[0]->colourref == NULL && sc->gobjs[0]->focolourref == NULL) {
        return;
    }
    if (sc->do_crossfade == 0) {
        return;
    }
    count = sc->crossfaderate;
    do {
        if (count > 0) {
            sc->crossfadegobj = sc->crossfadegobj + 1;
            if (sc->crossfadegobj >= sc->numgobj) {
                sc->crossfadegobj = 0;
            }
        } else {
            if (sc->crossfadecref->count == 0) {
                sc->crossfadegobj++;
            }
            if (sc->crossfadegobj >= sc->numgobj) {
                sc->crossfadegobj = 0;
            }
            break;
        }
    } while (sc->crossfadegobj != sc->crossfadefirst);
    if (sc->crossfadegobj == sc->crossfadefirst) {
        sc->do_crossfade = 0;
    }
}

/* Steps the scene's instance animations by dt and sets their matrices (the evaluated
 * matrix, moved by the instance's position), then the cross-fade. */
// FUNCTION: BIONICLE 0x5485a0
void NuGScnUpdate(NUGSCN *scn, float dt) {
    NUANIMDATA *animdata;
    float AnimEndTime;
    int cnt;
    NUINSTANCE *i;
    float ltime;
    float dtime;
    NUMTX *prev_eval_mtx;
    NUINSTANIM *instanim;

    instanim = scn->instanimblock;
    ltime = 0.0f;
    prev_eval_mtx = scn->prev_eval_mtx;
    if (scn->instanimdata != NULL) {
        for (cnt = 0; cnt < scn->ninstanims; cnt++, instanim++, prev_eval_mtx++) {
            i = &scn->instances[instanim->instance_ix];
            if ((i->flags.visitest || i->flags.novisitest) && i->flags.visible) {
                animdata = scn->instanimdata[instanim->anim_ix];
                if (animdata != NULL) {
                    AnimEndTime = NuAnimEndFrameOld(animdata);
                    if (instanim->playing) {
                        instanim->ltime += dt * instanim->tfactor;
                        dtime = instanim->ltime;
                        if (instanim->waiting && dtime >= instanim->tfirst) {
                            instanim->waiting = 0;
                            instanim->ltime -= instanim->tfirst - 1.0f;
                        }
                        if (instanim->waiting) {
                            goto eval;
                        }
                        dtime = AnimEndTime + instanim->tinterval;
                        if (instanim->ltime >= dtime) {
                            if (instanim->repeating) {
                                dtime = (instanim->ltime - 1.0f) / (dtime - 1.0f);
                                instanim->ltime -= NuFloor(dtime) * (AnimEndTime + instanim->tinterval - 1.0f);
                                ltime = instanim->ltime;
                            } else {
                                instanim->playing = 0;
                                instanim->ltime = AnimEndTime;
                                ltime = AnimEndTime;
                            }
                        } else if (instanim->ltime > AnimEndTime) {
                            ltime = AnimEndTime;
                        } else if (instanim->ltime < 1.0f) {
                            instanim->ltime = 1.0f;
                            instanim->playing = 0;
                            ltime = 1.0f;
                        } else {
                            ltime = instanim->ltime;
                        }
                        if (instanim->backwards) {
                            ltime = AnimEndTime + 1.0f - ltime;
                        }
                    } else {
                        ltime = instanim->ltime;
                    }
                eval:
                    if (ltime != instanim->prev_eval_time) {
                        NuAnimData2CalcMatrix(animdata, 0, ltime, prev_eval_mtx);
                        instanim->prev_eval_time = ltime;
                    }
                    instanim->mtx = *prev_eval_mtx;
                    instanim->mtx._30 += i->mtx._30;
                    instanim->mtx._31 += i->mtx._31;
                    instanim->mtx._32 += i->mtx._32;
                }
            }
        }
    }
    NuGSceneProcessCrossFade(scn);
}

/* PC-only, in the place of the PS2's NuGScnSetTmpWkspc and NuGScnSetCfg (name ours). */
// FUNCTION: BIONICLE 0x5487e0
void NuGScnSetPCParams(float a, float b, int c) {
    nugscn_unknown_616c58 = a;
    nugscn_unknown_616c5c = b;
    nugscn_unknown_348cad4 = c;
}

/* Releases the scene's Direct3D objects (PC only; name ours). */
// FUNCTION: BIONICLE 0x548800
void NuGScnReleasePC(NUGSCN *scn) {
    int i;

    PCFrameLock();
    if (scn->vbs != NULL && scn->nvbs != 0) {
        for (i = 0; i < scn->nvbs; i++) {
            d3dRelease(&scn->vbs[i]);
        }
        scn->vbs = NULL;
        scn->nvbs = 0;
    }
    if (scn->ibs != NULL && scn->nibs != 0) {
        for (i = 0; i < scn->nibs; i++) {
            d3dRelease(&scn->ibs[i]);
        }
        scn->ibs = NULL;
        scn->nibs = 0;
    }
    for (i = 0; i < scn->ntextures; i++) {
        d3dRelease(&scn->textures[i]);
    }
    PCFrameUnlock();
}

// FUNCTION: BIONICLE 0x5488d0
void NuGScnRemove(NUGSCN *scn) {
    int n;

    if (scn->texanims != NULL) {
        NuTexAnimRemoveList(scn->texanims);
    }
    for (n = 0; n < scn->nummtl; n++) {
        while (scn->mtls[n]->next != NULL) {
            NuMtlDetachMtl(scn->mtls[n]);
        }
        NuMtlDestroy(scn->mtls[n]);
    }
    for (n = 0; n < scn->numtid; n++) {
        NuTexDestroy(scn->tids[n]);
    }
    NuGScnReleasePC(scn);
    switch (scn->owns_gobjs) {
    case 1:
        for (n = 0; n < scn->numgobj; n++) {
            NuGobjDestroy(scn->gobjs[n]);
        }
        break;
    }
}

static __inline float GScnSqr(float f) {
    float result;

    result = f * f;
    return result;
}

#define GScnMax(a, b) ((a) > (b) ? (a) : (b))

/* Sets a gobj's centre and its radii, from the origin and from the centre: the largest
 * distance to a corner of its box (name ours; ReadObjSet and ReEvalLevelOfDetail). Too
 * big for /Ob1 to inline as __inline. */
static __forceinline void GScnCalcBounds(NUGOBJ *gobj) {
    gobj->cntr.x = (gobj->min.x + gobj->max.x) * 0.5f;
    gobj->cntr.y = (gobj->min.y + gobj->max.y) * 0.5f;
    gobj->cntr.z = (gobj->max.z + gobj->min.z) * 0.5f;
    {
        float x2;
        float y2;
        float z2;
        float X2;
        float Y2;
        float Z2;

        z2 = GScnSqr(gobj->min.z);
        y2 = GScnSqr(gobj->min.y);
        x2 = GScnSqr(gobj->min.x);
        gobj->r2 = x2 + y2 + z2;
        X2 = GScnSqr(gobj->max.x);
        gobj->r2 = GScnMax(gobj->r2, X2 + y2 + z2);
        Y2 = GScnSqr(gobj->max.y);
        gobj->r2 = GScnMax(gobj->r2, Y2 + x2 + z2);
        gobj->r2 = GScnMax(gobj->r2, Y2 + X2 + z2);
        Z2 = GScnSqr(gobj->max.z);
        gobj->r2 = GScnMax(gobj->r2, Z2 + x2 + y2);
        gobj->r2 = GScnMax(gobj->r2, Z2 + X2 + y2);
        gobj->r2 = GScnMax(gobj->r2, Z2 + Y2 + x2);
        gobj->r2 = GScnMax(gobj->r2, Z2 + Y2 + X2);
        gobj->r = NuFsqrt(gobj->r2);
    }
    {
        float x2;
        float y2;
        float z2;
        float X2;
        float Y2;
        float Z2;

        z2 = GScnSqr(gobj->min.z - gobj->cntr.z);
        y2 = GScnSqr(gobj->min.y - gobj->cntr.y);
        x2 = GScnSqr(gobj->min.x - gobj->cntr.x);
        gobj->cntr_r2 = x2 + y2 + z2;
        X2 = GScnSqr(gobj->max.x - gobj->cntr.x);
        gobj->cntr_r2 = GScnMax(gobj->cntr_r2, X2 + y2 + z2);
        Y2 = GScnSqr(gobj->max.y - gobj->cntr.y);
        gobj->cntr_r2 = GScnMax(gobj->cntr_r2, (Y2 + z2) + x2);
        gobj->cntr_r2 = GScnMax(gobj->cntr_r2, (Y2 + z2) + X2);
        Z2 = GScnSqr(gobj->max.z - gobj->cntr.z);
        gobj->cntr_r2 = GScnMax(gobj->cntr_r2, Z2 + x2 + y2);
        gobj->cntr_r2 = GScnMax(gobj->cntr_r2, Z2 + X2 + y2);
        gobj->cntr_r2 = GScnMax(gobj->cntr_r2, Z2 + Y2 + x2);
        gobj->cntr_r2 = GScnMax(gobj->cntr_r2, Z2 + Y2 + X2);
        gobj->cntr_r = NuFsqrt(gobj->cntr_r2);
    }
}

/* Sets the bounds of a gobj's levels of detail from the first one's box, and their
 * switch distances (PS2 name). */
// FUNCTION: BIONICLE 0x548990
static void ReEvalLevelOfDetail(NUGOBJ *gobj) {
    NUGOBJ *prev_gobj;

    prev_gobj = NULL;
    NuEquivTollerance(0.1f);
    if (gobj == NULL) {
        return;
    }
    GScnCalcBounds(gobj);
    do {
        if (prev_gobj != NULL) {
            gobj->cntr = prev_gobj->cntr;
            gobj->r2 = prev_gobj->r2;
            gobj->r = prev_gobj->r;
            gobj->cntr_r2 = prev_gobj->cntr_r2;
            gobj->cntr_r = prev_gobj->cntr_r;
            gobj->exdata.lod.centre_at_origin = prev_gobj->exdata.lod.centre_at_origin;
        } else if (NuEquiv(gobj->cntr.x, 0.0f) && NuEquiv(gobj->cntr.y, 0.0f) && NuEquiv(gobj->cntr.z, 0.0f)) {
            gobj->exdata.lod.centre_at_origin = 1;
        } else {
            gobj->exdata.lod.centre_at_origin = 0;
        }
        gobj->exdata.lod.dist2 = GScnSqr(gobj->exdata.lod.dist = gobj->cntr_r + gobj->exdata.lod.dist);
        prev_gobj = gobj;
        gobj = gobj->next_gobj;
    } while (gobj != NULL);
}

// FUNCTION: BIONICLE 0x548d70
__inline void *NuGScnBufferAllocAligned(int size, int alignment) {
    void *rv;
    unsigned char *freeptr;

    freeptr = (unsigned char *)((buffer_freeptr->intaddr + alignment - 1) & ~(alignment - 1));
    if (freeptr + size < buffer_tmpptr.u8) {
        rv = freeptr;
        buffer_freeptr->u8 = freeptr + size;
    } else {
        rv = NULL;
    }
    return rv;
}

// FUNCTION: BIONICLE 0x548da0
int NuGScnLoad(VARIPTR *buffer, VARIPTR buffend, char *gscfile) {
    int memsize;
    void *rv;

    buffer->intaddr = (buffer->intaddr + 0xf) & ~0xf;
    buffer_start = *buffer;
    buffer_freeptr = buffer;
    buffer_endptr = buffend;
    if (buffer_tmpstart.voidptr != NULL) {
        buffer_tmpptr = buffer_tmpend;
    } else {
        buffer_tmpptr = buffend;
    }
    rv = NuGScnBufferAllocAligned(0, 0x80);
    readfile_base.voidptr = rv;
    memsize = NuFileLoadBuffer(gscfile, rv, (int)(buffend.intaddr - buffer->intaddr));
    gsc_load_context.memsize = memsize;
    gsc_load_context.gscfile = gscfile;
    gsc_load_context.memfile.voidptr = rv;
    gsc_load_context.buffer = buffer;
    gsc_load_context.buffend = buffend;
    return memsize;
}

/* The block readers below that aren't decompiled yet are placeholders (they use fh so
 * that it is still passed). */

/* The texture block (PC; layouts ours). Each texture is a DDS file in the data; a
 * negative size marks a cube texture, which takes six slots. */
typedef struct nugscntexhdr_s {
    int ntex;
    int size; /* of the block, skipped at the end */
    int descs; /* offsets from the block's start */
    int data;
    int datasize;
} NUGSCNTEXHDR;

typedef struct nugscntexdesc_s {
    int size;
    int unknown_04[3];
    int offset; /* into the data; a texture runs to the next one's offset */
} NUGSCNTEXDESC;

// FUNCTION: BIONICLE 0x548e30
void ReadTextureSet(NUFILE fh) {
    unsigned char *base;
    NUGSCNTEXHDR hdr;
    NUGSCNTEXDESC *desc;
    unsigned char *data;
    int i;

    base = NuMemFileAddr(fh);
    NuFileRead(fh, &hdr, sizeof(NUGSCNTEXHDR));
    desc = (NUGSCNTEXDESC *)(base + hdr.descs);
    data = base + hdr.data;
    gscene->tids = NULL;
    gscene->numtid = 0;
    gscene->textures = (void **)desc;
    gscene->ntextures = hdr.ntex;
    if (hdr.ntex > 0) {
        for (i = 0; i < hdr.ntex - 1; i++) {
            PCFrameLock();
            gscene->textures[i] = NULL;
            if (desc[i].size < 0) {
                desc[i].size = -desc[i].size;
                d3dCreateCubeTextureFromMemory(data + desc[i].offset, desc[i + 1].offset - desc[i].offset, &gscene->textures[i]);
                gscene->textures[i + 1] = NULL;
                gscene->textures[i + 2] = NULL;
                gscene->textures[i + 3] = NULL;
                gscene->textures[i + 4] = NULL;
                gscene->textures[i + 5] = NULL;
                i += 5;
            } else {
                d3dCreateTextureFromMemory(data + desc[i].offset, desc[i + 1].offset - desc[i].offset, &gscene->textures[i]);
            }
            PCFrameUnlock();
        }
        if (i < hdr.ntex) {
            PCFrameLock();
            gscene->textures[i] = NULL;
            if (desc[i].size < 0) {
                desc[i].size = -desc[i].size;
                d3dCreateCubeTextureFromMemory(data + desc[i].offset, hdr.datasize - desc[i].offset, &gscene->textures[i]);
            } else {
                d3dCreateTextureFromMemory(data + desc[i].offset, hdr.datasize - desc[i].offset, &gscene->textures[i]);
            }
            PCFrameUnlock();
        }
    } else {
        gscene->textures = NULL;
    }
    NuMemFileSeek(fh, hdr.size, 1);
    for (i = 0; i < gscene->nummtl; i++) {
        gscene->mtls[i]->anim_textures = gscene->textures;
    }
}

/* The gobjs, their geometry and bounds; consecutive gobjs flagged as levels of detail
 * are chained and share their combined box. */
// FUNCTION: BIONICLE 0x549090
static void ReadObjSet(NUFILE fh) {
    int cnt;
    int i;
    int j;
    int ngeom;
    NUGEOM *geom;
    NUGEOM *prev_geom;
    NUFACEONGEOM *fgeom;
    NUFACEONGEOM *prev_fgeom;
    NUGOBJ *gobj;
    NUGOBJ *low_gobj;
    NUVEC zero;
    int flags;
    NUGEOMPRIM *prim;
    int size;

    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    cnt = NuFileReadInt(fh);
    NuFileReadInt(fh);
    gscene->gobjs = NuGScnBufferAllocAligned(cnt * sizeof(NUGOBJ *), 4);
    memset(gscene->gobjs, 0, cnt * sizeof(NUGOBJ *));
    gscene->numgobj = cnt;
    for (i = 0; cnt > i; i++) {
        flags = NuFileReadInt(fh);
        NuFileReadInt(fh);
        NuFileReadInt(fh);
        NuFileReadInt(fh);
        gobj = NuGScnBufferAllocAligned(sizeof(NUGOBJ), 4);
        gscene->gobjs[i] = gobj;
        memset(gobj, 0, sizeof(NUGOBJ));
        gobj->flags = flags;
        gobj->type = NuFileReadInt(fh);
        switch (gobj->type) {
        case 1:
        case 2:
            gobj->exdata.origin = zero;
            ngeom = NuFileReadInt(fh);
            if (gobj->flags & 2) {
                gobj->exdata.lod.dist = NuFileReadFloat(fh);
                gobj->exdata.lod.dist2 = NuFileReadFloat(fh);
            } else {
                NuFileReadInt(fh);
                NuFileReadInt(fh);
            }
            prev_fgeom = NULL;
            for (j = 0; j < ngeom; j++) {
                fgeom = GSCN_FACEON(NuMemFileAddr(fh));
                NuMemFileSeek(fh, GSCN_SIZE(NUFACEONGEOM, 0x1c), 1);
                if (j == 0) {
                    gobj->faceon_geom = fgeom;
                }
                if (prev_fgeom != NULL) {
                    prev_fgeom->next = fgeom;
                }
                fgeom->next = NULL;
                fgeom->mtl = gscene->mtls[fgeom->mtl_id];
                fgeom->faceons = NuMemFileAddr(fh);
                NuMemFileSeek(fh, fgeom->nfaceons * 0x18, 1);
                prev_fgeom = fgeom;
            }
            break;
        case 0:
            ngeom = NuFileReadInt(fh);
            NuFileRead(fh, &gobj->exdata, sizeof(gobj->exdata));
            NuFileReadInt(fh);
            NuFileReadInt(fh);
            NuFileReadInt(fh);
            prev_geom = NULL;
            for (j = 0; j < ngeom; j++) {
                geom = GSCN_GEOM(NuMemFileAddr(fh));
                NuMemFileSeek(fh, 0x98, 1); /* the PC NUGEOM */
                if (j == 0) {
                    gobj->geom = geom;
                }
                if (prev_geom != NULL) {
                    prev_geom->next = geom;
                }
                geom->next = NULL;
                geom->mtl = gscene->mtls[geom->mtl_id];
                if (geom->prim != NULL) {
                    geom->prim = GSCN_PRIM(NuMemFileAddr(fh));
                    NuMemFileSeek(fh, GSCN_SIZE(NUGEOMPRIM, 0x50), 1);
                    prim = geom->prim;
                    prim->unknown_0c = 1;
                    while (prim->next != NULL) {
                        prim->next = GSCN_PRIM(NuMemFileAddr(fh));
                        prim->next->unknown_0c = 1;
                        NuMemFileSeek(fh, GSCN_SIZE(NUGEOMPRIM, 0x50), 1);
                        prim = prim->next;
                    }
                }
                if (geom->vbset != NULL) {
                    size = NuFileReadInt(fh);
                    geom->vbset = GSCN_VBSET(geom, fh, size);
                    NuMemFileSeek(fh, size - 4, 1);
                }
                prev_geom = geom;
            }
            break;
        }
        NuFileRead(fh, &gobj->min, sizeof(NUVEC));
        NuFileRead(fh, &gobj->max, sizeof(NUVEC));
        NuFileReadInt(fh);
        NuFileReadInt(fh);
        GScnCalcBounds(gobj);
    }
    low_gobj = NULL;
    i = 0;
    if (i < cnt - 1) {
        do {
            gobj = gscene->gobjs[i];
            if (low_gobj != NULL && low_gobj != gobj) {
                if (gobj->max.x > low_gobj->max.x) {
                    low_gobj->max.x = gobj->max.x;
                }
                if (gobj->max.y > low_gobj->max.y) {
                    low_gobj->max.y = gobj->max.y;
                }
                if (gobj->max.z > low_gobj->max.z) {
                    low_gobj->max.z = gobj->max.z;
                }
                if (gobj->min.x < low_gobj->min.x) {
                    low_gobj->min.x = gobj->min.x;
                }
                if (gobj->min.y < low_gobj->min.y) {
                    low_gobj->min.y = gobj->min.y;
                }
                if (gobj->min.z < low_gobj->min.z) {
                    low_gobj->min.z = gobj->min.z;
                }
            }
            if (gobj->flags & 2) {
                gobj->next_gobj = gscene->gobjs[i + 1];
                if (low_gobj == NULL) {
                    low_gobj = gobj;
                }
            } else {
                if (low_gobj != NULL) {
                    ReEvalLevelOfDetail(low_gobj);
                }
                low_gobj = NULL;
            }
            i++;
        } while (i < cnt - 1);
    }
    if (low_gobj != NULL) {
        ReEvalLevelOfDetail(low_gobj);
    }
}

/* The vertex/index buffer block (PC only; layouts and names ours). Offsets are from the
 * block's start. */
typedef struct nugscnbufhdr_s {
    int nvbs;
    int nibs;
    int size; /* of the block, skipped at the end */
    int vbdescs;
    int vbdata;
    int unknown_14;
    int ibdescs;
    int ibdata;
    int unknown_20;
} NUGSCNBUFHDR;

typedef struct nugscnbufdesc_s {
    int size;
    int unknown_04;
    int offset; /* into the data */
} NUGSCNBUFDESC;

/* The IDirect3DVertexBuffer9/IDirect3DIndexBuffer9 methods used here. */
typedef struct nugscnbufvtbl_s {
    void *unknown_00[0x2c / 4];
    bh_long32_t(__stdcall *Lock)(void *self, unsigned int offset, unsigned int size, void **data, unsigned int flags);
    bh_long32_t(__stdcall *Unlock)(void *self);
} NUGSCNBUFVTBL;

typedef struct nugscnbufobj_s {
    NUGSCNBUFVTBL *lpVtbl;
} NUGSCNBUFOBJ;

/* Creates the scene's vertex and index buffers from the block (name ours). */
// FUNCTION: BIONICLE 0x5497c0
void ReadVertexBuffers(NUFILE fh) {
    NUGSCNBUFDESC *ibdesc;
    unsigned char *base;
    NUGSCNBUFDESC *vbdesc;
    NUGSCNBUFHDR hdr;
    unsigned char *vbdata;
    unsigned char *ibdata;
    void *vblock;
    void *iblock;
    int i;

    base = NuMemFileAddr(fh);
    NuFileRead(fh, &hdr, sizeof(NUGSCNBUFHDR));
    vbdesc = (NUGSCNBUFDESC *)(base + hdr.vbdescs);
    ibdesc = (NUGSCNBUFDESC *)(base + hdr.ibdescs);
    vbdata = base + hdr.vbdata;
    ibdata = base + hdr.ibdata;
    gscene->nvbs = hdr.nvbs;
    gscene->vbs = hdr.nvbs != 0 ? NuGScnBufferAllocAligned(hdr.nvbs * sizeof(void *), 4) : NULL;
    for (i = 0; i < hdr.nvbs; i++) {
        PCFrameLock();
        if (vbdesc[i].size != 0) {
            d3dCreateVertexBuffer(vbdesc[i].size, 0, 0, 1, &gscene->vbs[i]);
#ifdef __clang__
            /* The original copies through vblock whatever the lock returns: where it fails, vblock is the uninitialised
             * local's garbage (or the last buffer's). The port builds copy, and unlock, only after a lock that
             * succeeded, as NuRndrQueueDrawList and NuRndrFlushPrims do (docs/linux.md 1.31), and skip a buffer that
             * failed to create: NULL, which the original locks through (1.32; the draws skip its geometry) */
            if (gscene->vbs[i] != NULL && ((NUGSCNBUFOBJ *)gscene->vbs[i])->lpVtbl->Lock(gscene->vbs[i], 0, 0, &vblock, 0) >= 0) {
                memcpy(vblock, vbdata + vbdesc[i].offset, vbdesc[i].size);
                ((NUGSCNBUFOBJ *)gscene->vbs[i])->lpVtbl->Unlock(gscene->vbs[i]);
            }
#else
            ((NUGSCNBUFOBJ *)gscene->vbs[i])->lpVtbl->Lock(gscene->vbs[i], 0, 0, &vblock, 0);
            memcpy(vblock, vbdata + vbdesc[i].offset, vbdesc[i].size);
            ((NUGSCNBUFOBJ *)gscene->vbs[i])->lpVtbl->Unlock(gscene->vbs[i]);
#endif
        }
        PCFrameUnlock();
    }
    gscene->nibs = hdr.nibs;
    gscene->ibs = hdr.nibs != 0 ? NuGScnBufferAllocAligned(hdr.nibs * sizeof(void *), 4) : NULL;
    for (i = 0; i < hdr.nibs; i++) {
        PCFrameLock();
        if (ibdesc[i].size != 0) {
            d3dCreateIndexBuffer(ibdesc[i].size, 0, 0x65, 1, &gscene->ibs[i], NULL); /* D3DFMT_INDEX16 */
#ifdef __clang__
            /* The original copies through iblock whatever the lock returns: where it fails, iblock is the uninitialised
             * local's garbage (or the last buffer's). The port builds copy, and unlock, only after a lock that
             * succeeded, as NuRndrQueueDrawList and NuRndrFlushPrims do (docs/linux.md 1.31), and skip a buffer that
             * failed to create: NULL, which the original locks through (1.32; the draws skip its geometry) */
            if (gscene->ibs[i] != NULL && ((NUGSCNBUFOBJ *)gscene->ibs[i])->lpVtbl->Lock(gscene->ibs[i], 0, 0, &iblock, 0) >= 0) {
                memcpy(iblock, ibdata + ibdesc[i].offset, ibdesc[i].size);
                ((NUGSCNBUFOBJ *)gscene->ibs[i])->lpVtbl->Unlock(gscene->ibs[i]);
            }
#else
            ((NUGSCNBUFOBJ *)gscene->ibs[i])->lpVtbl->Lock(gscene->ibs[i], 0, 0, &iblock, 0);
            memcpy(iblock, ibdata + ibdesc[i].offset, ibdesc[i].size);
            ((NUGSCNBUFOBJ *)gscene->ibs[i])->lpVtbl->Unlock(gscene->ibs[i]);
#endif
        }
        PCFrameUnlock();
    }
    NuMemFileSeek(fh, hdr.size, 1);
}

#ifndef __clang__ /* the port builds: nugscn.h */
/* A display list's geometry call (PC layout; names ours). */
typedef struct nugeomcall_pc_s {
    int unknown_00[8];
    NUGEOM *geom;
    int unknown_24[4];
    void *unknown_34;
} NUGEOMCALLPC;
#endif

#define DLSET(geom) ((NUGEOMDLSET *)(geom)->vbset)

/* Fixes up a geometry call's pointers and, once, its geometry's (name ours). */
// FUNCTION: BIONICLE 0x549a20
void FixDisplayGeomCall(NUGEOMCALLPC *call, NUDISPLAYSCENE *ds) {
    NUGEOM *geom;
    int j;

    call->geom = FIXUP(call->geom);
    call->unknown_34 = FIXUP(call->unknown_34);
    geom = call->geom;
    if (geom != NULL && (geom->pcflags & 1) == 0) {
        geom->next = NULL;
        if (gscene != NULL) {
            geom->mtl = gscene->mtls[geom->mtl_id];
        } else {
            geom->mtl = ds->mtls[geom->mtl_id];
        }
        if (geom->prim != NULL) {
            geom->prim = FIXUP(geom->prim);
        }
        if (geom->vbset != NULL) {
            geom->vbset = FIXUP(geom->vbset);
            DLSET(geom)->unknown_08 = FIXUP(DLSET(geom)->unknown_08);
            DLSET(geom)->unknown_0c = FIXUP(DLSET(geom)->unknown_0c);
            DLSET(geom)->items = FIXUP(DLSET(geom)->items);
            for (j = 0; j < DLSET(geom)->n; j++) {
                if (DLSET(geom)->items[j] != NULL) {
                    DLSET(geom)->items[j] = FIXUP(DLSET(geom)->items[j]);
                }
            }
        }
        geom->pcflags |= 1;
    }
}

/* Turns a geometry call's buffer ids into the scene's buffers (name ours). */
// FUNCTION: BIONICLE 0x549b30
void FixGeomCallBuffers(NUGEOMCALLPC *call) {
    NUGEOM *geom;
    unsigned int i;

    geom = call->geom;
    if (geom != NULL) {
        for (i = 0; i < geom->nvb; i++) {
            if (geom->vb[i] < 0x4000 && geom->vb[i] != -1) {
                geom->vb[i] = (bh_uintptr_t)gscene->vbs[geom->vb[i]];
            }
        }
        if (geom->ib < 0x4000) {
            geom->ib = (bh_uintptr_t)gscene->ibs[geom->ib];
        }
    }
}

/* The same for each geometry call of a display scene (name ours). */
// FUNCTION: BIONICLE 0x549b90
void FixDisplayListBuffers(NUDISPLAYSCENE *ds) {
    NUDISPLAYLISTITEM *item;

    for (item = ds->items; item->type != 0x8e; item++) {
        switch (item->type) {
        case 0x82:
            FixGeomCallBuffers(item->next);
            break;
        case 0x8f:
            /* Nothing to fix. A second case that leaves by `continue` gives the original's
             * `movzx eax, al; sub eax, 0x82; jne` (0x549ba0); one case alone, or extra cases
             * that `break`, give `cmp al, 0x82`. Which type the original names is not known:
             * 0x8f is FixDisplayScene's third case. */
            continue;
        }
    }
}

/* Turns a display scene's file offsets into pointers and fixes up its display list
 * (the PS2's version also takes the scene; the PC's doesn't use it). */
// FUNCTION: BIONICLE 0x549bd0
void FixDisplayScene(NUDISPLAYSCENE *ds, NUMTL **mtls, NUBOUNDS *bounds, NUGSCN *gscene) {
    NUDISPLAYLISTITEM *tag;
    unsigned int i;
    int n;
    NUDISPLAYLIST *dm;
    void *next;

    ds->name = FIXUP(ds->name);
    ds->items = FIXUP(ds->items);
    ds->nclip_items = FIXUP(ds->nclip_items);
    ds->cliptags = FIXUP(ds->cliptags);
    ds->tagoffset = FIXUP(ds->tagoffset);
    ds->mtl_clip = FIXUP(ds->mtl_clip);
    ds->mtl_used[0] = FIXUP(ds->mtl_used[0]);
    ds->mtl_used[1] = FIXUP(ds->mtl_used[1]);
    ds->clip_used[0] = FIXUP(ds->clip_used[0]);
    ds->clip_used[1] = FIXUP(ds->clip_used[1]);
    ds->clip_range = FIXUP(ds->clip_range);
    ds->farclip = FIXUP(ds->farclip);
    ds->local_state = FIXUP(ds->local_state);
    ds->ps = FIXUP(ds->ps);
    ds->visibility_flags = FIXUP(ds->visibility_flags);
    ds->SpecialFlags = FIXUP(ds->SpecialFlags);
    ds->clip_objects = FIXUP(ds->clip_objects);
    for (n = 0; n < ds->nclip_objects; n++) {
        ds->clip_objects[n].items = FIXUP(ds->clip_objects[n].items);
        ds->clip_objects[n].mtls = FIXUP(ds->clip_objects[n].mtls);
    }
    ds->specials = FIXUP(ds->specials);
    for (n = 0; n < ds->nspecials; n++) {
        ds->specials[n].name = FIXUP(ds->specials[n].name);
        ds->specials[n].clip_objects = FIXUP(ds->specials[n].clip_objects);
        ds->specials[n].clip_range = FIXUP(ds->specials[n].clip_range);
    }
    ds->sort_pris = FIXUP(ds->sort_pris);
    for (n = 0; n < ds->nsort_pris; n++) {
        ds->sort_pris[n].items = FIXUP(ds->sort_pris[n].items);
        ds->sort_pris[n].dlist_next = FIXUP(ds->sort_pris[n].dlist_next);
        ds->sort_pris[n].display_scene = FIXUP(ds->sort_pris[n].display_scene);
    }
    ds->mtls = mtls;
    ds->dlist_mtls = FIXUP(ds->dlist_mtls);
    for (i = 0; i < ds->nmtls; i++) {
        ds->dlist_mtls[i] = FIXUP(ds->dlist_mtls[i]);
        dm = ds->dlist_mtls[i];
        dm->dlist = FIXUP(dm->dlist);
        dm->state = FIXUP(dm->state);
        dm->mtl_item = FIXUP(dm->mtl_item);
        dm->dyn_geom = FIXUP(dm->dyn_geom);
        dm->first = FIXUP(dm->first);
        dm->mtl_last = dm->first;
    }
    for (i = 0; i < ds->nmtls; i++) {
        ds->mtls[i]->dlist_mtl = ds->dlist_mtls[i];
    }
    if (bounds != NULL) {
        ds->bounds = *bounds;
    }
    for (tag = ds->items; tag->type != 0x8e; tag++) {
        next = tag->next;
        if (next != NULL) {
            next = (char *)next + (bh_intptr_t)tag;
        }
        tag->next = next;
        switch (tag->type) {
        case 0x80:
            NuMtlUpdate(tag->next);
            break;
        case 0x82:
            FixDisplayGeomCall(tag->next, ds);
            break;
        case 0x8f:
            ((NUFACEONGEOM *)tag->next)->faceons = FIXUP(((NUFACEONGEOM *)tag->next)->faceons);
            break;
        }
    }
    NuDisplaySceneAdd(ds);
}

// FUNCTION: BIONICLE 0x549fc0
static void ReadMaterialSet(NUFILE fh) {
    int cnt;
    int i;

    cnt = NuFileReadInt(fh);
    NuFileReadInt(fh);
    gscene->mtls = NuGScnBufferAllocAligned(cnt * sizeof(NUMTL *), 4);
    gscene->nummtl = cnt;
    for (i = 0; i < cnt; i++) {
        gscene->mtls[i] = GSCN_MTL(NuMemFileAddr(fh));
        NuMemFileSeek(fh, GSCN_SIZE(NUMTL, 0x214), 1);
        if (gscene->mtls[i]->unknown_b4 != 0) {
            gscene->mtls[i]->shader = 0;
        }
    }
    for (i = 0; i < cnt; i++) {
        gscene->mtls[i]->next = NULL;
    }
    for (i = 0; i < gscene->nummtl; i++) {
        if (gscene->mtls[i]->attrib.alpha == 11) {
            gscene->mtls[i]->attrib.alpha = 0;
        }
        if (gscene->mtls[i]->tid == -1) {
            gscene->mtls[i]->tid = 0;
            gscene->mtls[i]->unknown_24 = 0;
            gscene->mtls[i]->unknown_25 = 0;
        } else {
            gscene->mtls[i]->tid |= 0x8000;
        }
        NuMtlInsert(gscene->mtls[i], 0);
    }
}

/* The binary blocks' names (inline on PS2; name ours). The block addresses follow. */
// FUNCTION: BIONICLE 0x54a0f0
static void ReadBinaryNames(NUFILE fh) {
    int i;

    gscene->nbinary = NuFileReadInt(fh);
    gscene->binary_names = NuMemFileAddr(fh);
    for (i = 0; i < gscene->nbinary; i++) {
        gscene->binary_names[i] = gscene->nametable + NuFileReadInt(fh);
    }
    gscene->binary_blocks = NuMemFileAddr(fh);
    NuMemFileSeek(fh, gscene->nbinary * 4, 1);
    gscene->nbinary = 0;
}

/* One binary block (inline on PS2; name ours). */
// FUNCTION: BIONICLE 0x54a190
static void ReadBinaryBlock(NUFILE fh) {
    gscene->binary_blocks[gscene->nbinary] = NuMemFileAddr(fh);
    gscene->nbinary++;
}

/* The instances (inline on PS2; name ours). */
// FUNCTION: BIONICLE 0x54a1c0
static void ReadInstanceSet(NUFILE fh) {
    int i;

    gscene->numinstance = NuFileReadInt(fh);
    NuFileReadInt(fh);
    gscene->instances = GSCN_INSTANCES(NuMemFileAddr(fh), gscene->numinstance);
    NuMemFileSeek(fh, gscene->numinstance * GSCN_SIZE(NUINSTANCE, 0x50), 1);
    for (i = 0; i < gscene->numinstance; i++) {
        gscene->instances[i].flags.visitest = 1;
    }
}

// FUNCTION: BIONICLE 0x54a230
static void ReadTexAnimSet(NUFILE fh) {
    bh_uintptr_t start;
    // GLOBAL: BIONICLE 0x348cac4
    static int i;
    short *base;
    NUTEXANIM *tex;
    VARIPTR buff_after;
    NUTEXANIMPROG *prog;
    int j;

    if (already_got_texanimset == 0) {
        already_got_texanimset = 1;
        gscene->numtexanims = NuFileReadInt(fh);
        NuFileReadInt(fh);
        gscene->texanims = GSCN_TEXANIMS(NuMemFileAddr(fh), gscene->numtexanims);
        NuMemFileSeek(fh, gscene->numtexanims * GSCN_SIZE(NUTEXANIM, 0x20), 1);
        NuFileReadInt(fh);
        base = GSCN_TIDS(NuMemFileAddr(fh), gscene->texanims, gscene->numtexanims);
        for (i = 0; i < gscene->numtexanims; i++) {
            tex = &gscene->texanims[i];
            tex->tids = base + (int)(bh_intptr_t)gscene->texanims[i].tids;
            tex->succ = NULL;
            tex->prev = NULL;
            for (j = 0; j < tex->numtids; j++) {
                tex->tids[j] |= 0x8000;
            }
            /* ntaname before scriptname, each after its own nametable read, as the original
             * (0x54a2f8-0x54a30b): the stores go through tex and the reads through gscene. */
            tex->ntaname = gscene->nametable + (int)(bh_intptr_t)tex->ntaname;
            tex->scriptname = gscene->nametable + (int)(bh_intptr_t)tex->scriptname;
            tex->mtl = gscene->mtls[(int)(bh_intptr_t)tex->mtl];
            tex->dynalloc = 0;
            prog = NuTexAnimProgFind(tex->scriptname);
            buff_after.intaddr = (buffer_freeptr->intaddr + 0xf) & ~0xf;
            start = buff_after.intaddr;
            tex->env = NuTexAnimEnvCreate(&buff_after, tex->mtl, tex->tids, prog);
            NuGScnBufferAllocAligned((int)(buff_after.intaddr - start), 0x10);
        }
        for (i = 0; i < gscene->numtexanims - 1; i++) {
            gscene->texanims[i].succ = &gscene->texanims[i + 1];
            gscene->texanims[i + 1].prev = &gscene->texanims[i];
        }
        NuTexAnimAddList(gscene->texanims);
    }
}

// FUNCTION: BIONICLE 0x54a400
static void ReadTexAnimSet2(NUFILE fh) {
    // GLOBAL: BIONICLE 0x348c990
    static int i;
    short *base;
    NUTEXANIM *tex;
    VARIPTR buff_after;
    bh_uintptr_t start;
    NUTEXANIMPROG *prog;
    int j;

    NuFileReadInt(fh);
    gscene->numtexanims = NuFileReadInt(fh);
    NuFileReadInt(fh);
    gscene->texanims = NuMemFileAddr(fh);
    NuMemFileSeek(fh, gscene->numtexanims * sizeof(NUTEXANIM), 1);
    NuFileReadInt(fh);
    base = NuMemFileAddr(fh);
    {
        for (i = 0; i < gscene->numtexanims; i++) {
            tex = &gscene->texanims[i];
            tex->tids = base + (int)(bh_intptr_t)gscene->texanims[i].tids;
            tex->succ = NULL;
            tex->prev = NULL;
            for (j = 0; j < tex->numtids; j++) {
                tex->tids[j] |= 0x8000;
            }
            /* ntaname before scriptname, each after its own nametable read, as the original
             * (0x54a4b8-0x54a4cb): the stores go through tex and the reads through gscene. */
            tex->ntaname = gscene->nametable + (int)(bh_intptr_t)tex->ntaname;
            tex->scriptname = gscene->nametable + (int)(bh_intptr_t)tex->scriptname;
            tex->mtl = gscene->mtls[(int)(bh_intptr_t)tex->mtl];
            tex->dynalloc = 0;
            prog = NuTexAnimProgFind(tex->scriptname);
            buff_after.intaddr = (buffer_freeptr->intaddr + 0xf) & ~0xf;
            start = buff_after.intaddr;
            tex->env = NuTexAnimEnvCreate(&buff_after, tex->mtl, tex->tids, prog);
            NuGScnBufferAllocAligned((int)(buff_after.intaddr - start), 0x10);
        }
        for (i = 0; i < gscene->numtexanims - 1; i++) {
            gscene->texanims[i].succ = &gscene->texanims[i + 1];
            gscene->texanims[i + 1].prev = &gscene->texanims[i];
        }
        NuTexAnimAddList(gscene->texanims);
    }
}

// FUNCTION: BIONICLE 0x54a5c0
static void ReadAnimationLibraryANI3(NUFILE fh) {
    int i;
    NUANIMDATA *animdata;

    gscene->ninstanimdata = NuFileReadInt(fh);
    NuFileReadInt(fh);
    gscene->instanimdata = GSCN_ALA3(NuMemFileAddr(fh), gscene->ninstanimdata);
    for (i = 0; i < gscene->ninstanimdata; i++) {
        gscene->instanimdata[i] = GSCN_ALA3_SLOT(gscene->instanimdata[i] != NULL
            ? (NUANIMDATA *)((int)gscene->instanimdata[i] + (int)gscene->instanimdata + i * 4)
            : NULL, gscene->instanimdata[i]);
        animdata = gscene->instanimdata[i];
        if (animdata != NULL) {
            ANI_FixUpAddrs((ANI3_ANIMHEADER *)animdata, (int)(bh_intptr_t)animdata);
        }
    }
}

// FUNCTION: BIONICLE 0x54a650
static void ReadAnimationLibrary(NUFILE fh) {
    int i;
    int j;
    int k;
    int l;
    NUANIMDATA ***animlib;
    NUANIMDATA *animdata;
    NUANIMDATACHUNK *chunk;
    NUANIMCURVESET *curveset;
    NUANIMCURVE *curve;

    gscene->ninstanimdata = NuFileReadInt(fh);
    NuFileReadInt(fh);
    animlib = &gscene->instanimdata;
    *animlib = NuMemFileAddr(fh);
    for (i = 0; i < gscene->ninstanimdata; i++) {
        (*animlib)[i] = FIXUP((*animlib)[i]);
        animdata = (*animlib)[i];
        if (animdata != NULL) {
            animdata->chunks = FIXUP(animdata->chunks);
            for (j = 0; j < animdata->nchunks; j++) {
                animdata->chunks[j] = FIXUP(animdata->chunks[j]);
                chunk = animdata->chunks[j];
                chunk->animcurvesets = FIXUP(chunk->animcurvesets);
                for (k = 0; k < chunk->numnodes; k++) {
                    chunk->animcurvesets[k] = FIXUP(chunk->animcurvesets[k]);
                    curveset = chunk->animcurvesets[k];
                    curveset->constants = FIXUP(curveset->constants);
                    curveset->set = FIXUP(curveset->set);
                    for (l = 0; l < curveset->ncurves; l++) {
                        if (curveset->set[l] != NULL) {
                            curveset->set[l] = FIXUP(curveset->set[l]);
                            curve = curveset->set[l];
                            curve->animkeys = FIXUP(curve->animkeys);
                        }
                    }
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x54a7f0
static void ReadPortalSet(NUFILE fh) {
    int i;
    NUPORTALINFO *p;
    NUROOM *r;

    p = &gscene->portalinfo;
    gscene->visibility.portalsys = p;
    p->version = NuFileReadInt(fh);
    p->nportals = NuFileReadShort(fh);
    p->nrooms = NuFileReadShort(fh);
    p->ninstances = NuFileReadShort(fh);
    p->nplanes = NuFileReadShort(fh);
    p->npoints = NuFileReadShort(fh);
    p->nportal_index = NuFileReadShort(fh);
    p->max_depth = 0x100;
    p->instances = NuMemFileAddr(fh);
    NuMemFileSeek(fh, p->ninstances * sizeof(short), 1);
    p->planes = NuMemFileAddr(fh);
    NuMemFileSeek(fh, p->nplanes * sizeof(NUVEC4), 1);
    p->portal_index = NuMemFileAddr(fh);
    NuMemFileSeek(fh, p->nportal_index * sizeof(short), 1);
    p->points = NuMemFileAddr(fh);
    NuMemFileSeek(fh, p->npoints * sizeof(NUVEC), 1);
    p->rooms = GSCN_ROOMS(NuMemFileAddr(fh), p->nrooms);
    NuMemFileSeek(fh, p->nrooms * GSCN_SIZE(NUROOM, 0x18), 1);
    p->portals = GSCN_PORTALS(NuMemFileAddr(fh), p->nportals);
    NuMemFileSeek(fh, p->nportals * GSCN_SIZE(NUROOM, 0x18), 1); /* sic: a NUPORTAL is 0x20 bytes */
    for (i = 0; i < p->nportals; i++) {
        p->portals[i].points = &p->points[(int)(bh_intptr_t)p->portals[i].points];
    }
    for (i = 0; i < p->nrooms; i++) {
        r = &p->rooms[i];
        r->instances = &p->instances[(int)(bh_intptr_t)r->instances];
        r->plane_eqns = &p->planes[(int)(bh_intptr_t)r->plane_eqns];
        r->portals = &p->portal_index[(int)(bh_intptr_t)r->portals];
    }
}

/* The instances' bounds (inline on PS2; name ours). */
// FUNCTION: BIONICLE 0x54a970
static void ReadBounds(NUFILE fh) {
    NUBOUNDS *s;

    s = &gscene->bounds;
    NuFileReadInt(fh);
    s->nspheres = NuFileReadInt(fh);
    s->nbounds = s->nspheres;
    NuFileReadInt(fh);
    NuFileReadInt(fh);
    s->spheres = NuMemFileAddr(fh);
    NuMemFileSeek(fh, s->nspheres * sizeof(NUVEC4), 1);
    s->boxes = NuMemFileAddr(fh);
    NuMemFileSeek(fh, s->nbounds * (2 * sizeof(NUVEC4)), 1);
}

// FUNCTION: BIONICLE 0x54a9d0
static void ReadPrelightSet(NUFILE fh) {
    NUPRELIGHTINFO *p;
    unsigned int i;

    p = &gscene->prelight_info;
    p->nvtx = NuFileReadInt(fh);
    p->ngobjs = NuFileReadInt(fh);
    NuFileReadInt(fh);
    NuFileReadInt(fh);
    if (p->nvtx != 0) {
        p->vtx = NuMemFileAddr(fh);
        NuMemFileSeek(fh, p->nvtx * 0x20, 1);
    }
    if (p->ngobjs != 0) {
        p->gobjvtxindex = NuMemFileAddr(fh);
        NuMemFileSeek(fh, p->ngobjs * sizeof(unsigned int), 1);
    }
    NuFileReadInt(fh);
    p->nlight_sets = NuFileReadInt(fh);
    NuFileReadInt(fh);
    NuFileReadInt(fh);
    for (i = 0; i < p->nlight_sets; i++) {
        p->nlights[i] = NuFileReadInt(fh);
        NuFileReadInt(fh);
        NuFileReadInt(fh);
        NuFileReadInt(fh);
        p->lights[i] = NuMemFileAddr(fh);
        NuMemFileSeek(fh, p->nlights[i] * sizeof(NUPRELIGHT), 1);
    }
    p->nmtls = NuFileReadInt(fh);
    NuFileReadInt(fh);
    NuFileReadInt(fh);
    NuFileReadInt(fh);
    p->mtls = NuMemFileAddr(fh);
    NuMemFileSeek(fh, p->nmtls * 0x70, 1);
    p->gamma = NuFileReadFloat(fh);
    p->brightness = NuFileReadFloat(fh);
    p->ambient = NuFileReadFloat(fh);
}

/* A special as stored in the file (PS2 layout). The specials are rewritten in place. */
typedef struct nufspecial_s {
    NUMTX mtx;
    int instanceix;
    int nameix;
    unsigned int flags;
    int pad;
} NUFSPECIAL;

// FUNCTION: BIONICLE 0x54ab10
static void ReadSpecialSet(NUFILE fh) {
    NUFSPECIAL *fsp;
    NUSPECIAL *sp;
    int n;

    gscene->numspecial = NuFileReadInt(fh);
    NuFileReadInt(fh);
    gscene->specials = GSCN_SPECIALS(NuMemFileAddr(fh), gscene->numspecial);
    fsp = NuMemFileAddr(fh);
    NuMemFileSeek(fh, gscene->numspecial * sizeof(NUFSPECIAL), 1);
    sp = gscene->specials;
    for (n = 0; n < gscene->numspecial; n++) {
        sp->mtx = gscene->instances[fsp->instanceix].mtx;
        sp->instance = &gscene->instances[fsp->instanceix];
        sp->name = gscene->nametable + fsp->nameix;
        sp++;
        fsp++;
    }
}

/* Allocates from the top of the buffer, below the temporary workspace (inline on PS2
 * too; name ours). */
static __inline void *NuGScnBufferAllocTmp(int size) {
    unsigned char *freeptr;
    void *rv;

    freeptr = buffer_tmpstart.u8;
    if (freeptr == NULL) {
        freeptr = buffer_freeptr->u8;
    }
    if (buffer_tmpptr.u8 > freeptr + size + 4) {
        buffer_tmpptr.intaddr = (buffer_tmpptr.intaddr - size) & ~3;
        rv = buffer_tmpptr.voidptr;
    } else {
        rv = NULL;
    }
    return rv;
}

/* The point size of the named spline: from the configuration, or a NUVEC. */
static __inline int FindSplinePtSize(char *name) {
    NUGSCFG *cfg;

    cfg = nugscn_cfg;
    if (cfg != NULL) {
        for (; cfg->name != NULL; cfg++) {
            if (strstr(name, cfg->name) != NULL) {
                return cfg->datasize;
            }
        }
    }
    return sizeof(NUVEC);
}

// FUNCTION: BIONICLE 0x54abc0
static void ReadSplineSet(NUFILE fh) {
    int n;
    int m;
    int datasize;
    VARIPTR ptr;
    VARIPTR dptr;

    gscene->numsplines = NuFileReadInt(fh);
    datasize = NuFileReadInt(fh);
    gscene->splines = NuGScnBufferAllocAligned(gscene->numsplines * sizeof(NUGSPLINE), 4);
    ptr.voidptr = NuGScnBufferAllocTmp(datasize);
    NuFileRead(fh, ptr.voidptr, datasize);
    for (n = 0; n < gscene->numsplines; n++) {
        gscene->splines[n].len = *ptr.s16;
        ptr.s32++;
        gscene->splines[n].name = gscene->nametable + *ptr.s32;
        ptr.s32++;
        gscene->splines[n].ptsize = FindSplinePtSize(gscene->splines[n].name);
        gscene->splines[n].pts = NuGScnBufferAllocAligned(gscene->splines[n].ptsize * gscene->splines[n].len, 4);
        dptr.voidptr = gscene->splines[n].pts;
        for (m = 0; m < gscene->splines[n].len; m++) {
            dptr.f32[0] = ptr.f32[0];
            dptr.f32[1] = ptr.f32[1];
            dptr.f32[2] = ptr.f32[2];
            dptr.u8 += gscene->splines[n].ptsize;
            ptr.u8 += sizeof(NUVEC);
        }
    }
    if (buffer_tmpstart.voidptr == NULL) {
        buffer_tmpptr = buffer_endptr;
    } else {
        buffer_tmpptr = buffer_tmpend;
    }
}

/* Turns the buffer ids of every geometry of the scene into its buffers (name ours). */
// FUNCTION: BIONICLE 0x54ad90
static void FixGeomBuffers(void) {
    int i;
    NUGEOM *geom;
    unsigned int j;
    int k;
    NUGEOMPRIM *prim;

    for (i = 0; i < gscene->numgobj; i++) {
        geom = gscene->gobjs[i]->geom;
        if (geom != NULL) {
            do {
                for (j = 0; j < geom->nvb; j++) {
                    if (geom->vb[j] != -1) {
                        geom->vb[j] = (bh_uintptr_t)gscene->vbs[geom->vb[j]];
                    }
                }
                geom->ib = (bh_uintptr_t)gscene->ibs[geom->ib];
                if (geom->vbset != NULL) {
                    if (geom->vbset->vb_24 != -1) {
                        geom->vbset->vb_24 = (bh_uintptr_t)gscene->vbs[geom->vbset->vb_24];
                    }
                    for (k = 0; k < geom->vbset->n; k++) {
                        if (geom->vbset->vb[k] != -1) {
                            geom->vbset->vb[k] = (bh_uintptr_t)gscene->vbs[geom->vbset->vb[k]];
                        }
                    }
                    if (geom->vbset->vb_28 != -1) {
                        geom->vbset->vb_28 = (bh_uintptr_t)gscene->vbs[geom->vbset->vb_28];
                    }
                }
                for (prim = geom->prim; prim != NULL; prim = prim->next) {
                }
                geom = geom->next;
            } while (geom != NULL);
        }
    }
}

/* The scene's pointer blocks: the original fixes each up in place (NuPtrBlockRead); the port builds convert the
 * two the game reads, the terrain's kd-tree and the physics set, into structs of their own and keep the others,
 * which nothing reads, as the file has them (port/loaders/sceneblocks.cpp; docs/64bit.md 5, step 5). */
#ifdef __clang__
#define GSCN_BLOCK_KD(fh) bh_scene_kd_block(NuMemFileAddr(fh), gscfile)
#define GSCN_BLOCK_DYNO(fh) bh_scene_dyno_block(NuMemFileAddr(fh), gscfile)
#define GSCN_BLOCK_UNREAD(fh, kind) bh_scene_unread_block(NuMemFileAddr(fh), kind, gscfile)

void *bh_scene_alloc(int size, int alignment) {
    return NuGScnBufferAllocAligned(size, alignment);
}

/* the scene buffer's room left (below its temporary workspace) */
int bh_scene_room(void) {
    return (int)(bh_intptr_t)(buffer_tmpptr.intaddr - buffer_freeptr->intaddr);
}
#else
#define GSCN_BLOCK_KD(fh) NuPtrBlockRead(fh)
#define GSCN_BLOCK_DYNO(fh) NuPtrBlockRead(fh)
#define GSCN_BLOCK_UNREAD(fh, kind) NuPtrBlockRead(fh)
#endif

/* Reads the scene's blocks from the loaded file (the PS2's NuGScnLoadFix2, with the PC
 * blocks). */
// FUNCTION: BIONICLE 0x54ae90
NUGSCN *NuGScnLoadFix(void) {
    NUFILE memfh;
    int blk;
    int i;
    int memsize;
    VARIPTR memfile;
    VARIPTR *buffer;
    char *gscfile;
    int is_display_scene;
    NUMTL *mtl;

    is_display_scene = 0;
    gscene = NULL;
    already_got_texanimset = 0;
    NuPCEmptyFolded();
    memsize = gsc_load_context.memsize;
    buffer = gsc_load_context.buffer;
    gscfile = gsc_load_context.gscfile;
    GSCN_BEGIN(gscfile);
    if (memsize > 0) {
        memfile.voidptr = NuGScnBufferAllocAligned(memsize, 0x10);
        gscene = NuGScnBufferAllocAligned(sizeof(NUGSCN), 4);
        if (gscene != NULL) {
            memset(gscene, 0, sizeof(NUGSCN));
            gscene->owns_gobjs = 2;
            memfh = NuMemFileOpen(memfile.voidptr, memsize, NUFILE_READ);
            if (memfh != 0) {
                NuFileBeginBlkRead(memfh, 0x3032554e); /* "NU20" */
                NuFileReadInt(memfh);
                NuFileReadInt(memfh);
                while ((blk = NuFileBeginBlkRead(memfh, 0)) != 0) {
                    switch (blk) {
                    case 0x32545354: /* "TST2" */
                        ReadTextureSet(memfh);
                        break;
                    case 0x30545354: /* "TST0" */
                        ReadTextureSet(memfh);
                        break;
                    case 0x3030534d: /* "MS00" */
                    case 0x3230534d: /* "MS02" */
                        ReadMaterialSet(memfh);
                        break;
                    case 0x304a424f: /* "OBJ0" */
                        ReadObjSet(memfh);
                        break;
                    case 0x42494256: /* "VBIB" */
                        ReadVertexBuffers(memfh);
                        break;
                    case 0x50534944: /* "DISP" */
                        is_display_scene = 1;
                        gscene->display_list = GSCN_DISP(memfh);
                        FixDisplayScene(gscene->display_list, gscene->mtls, &gscene->bounds, gscene);
                        break;
                    case 0x54534e49: /* "INST" */
                        ReadInstanceSet(memfh);
                        break;
                    case 0x4c42544e: /* "NTBL" */
                        i = NuFileReadInt(memfh);
                        gscene->nametable = NuMemFileAddr(memfh);
                        NuMemFileSeek(memfh, i, 1);
                        break;
                    case 0x43455053: /* "SPEC" */
                        ReadSpecialSet(memfh);
                        break;
                    case 0x30545353: /* "SST0" */
                        ReadSplineSet(memfh);
                        break;
                    case 0x4c424149: /* "IABL" */
                        if (is_display_scene == 0) {
                            ReadInstAnimBlock(memfh, gscene);
                        } else {
                            ReadInstAnimBlockDlist(memfh, gscene);
                        }
                        break;
                    case 0x42494c41: /* "ALIB" */
                        ReadAnimationLibrary(memfh);
                        break;
                    case 0x33414c41: /* "ALA3" */
                        ReadAnimationLibraryANI3(memfh);
                        break;
                    case 0x44494e49: /* "INID" */
                        ReadInstanceIDs(memfh, gscene);
                        break;
                    case 0x30534154: /* "TAS0" */
                        ReadTexAnimSet(memfh);
                        break;
                    case 0x32534154: /* "TAS2" */
                        ReadTexAnimSet2(memfh);
                        break;
                    case 0x54524f50: /* "PORT" */
                        ReadPortalSet(memfh);
                        break;
                    case 0x53444e42: /* "BNDS" */
                        ReadBounds(memfh);
                        break;
                    case 0x54474c50: /* "PLGT" */
                        ReadPrelightSet(memfh);
                        break;
                    case 0x484e4942: /* "BINH" */
                        ReadBinaryNames(memfh);
                        break;
                    case 0x304e4942: /* "BIN0" */
                        ReadBinaryBlock(memfh);
                        break;
                    case 0x45455254: /* "TREE" */
                        gscene->visibility.octree = GSCN_BLOCK_UNREAD(memfh, "TREE");
                        break;
                    case 0x54584f42: /* "BOXT" */
                        gscene->visibility.boxtree = GSCN_BLOCK_UNREAD(memfh, "BOXT");
                        break;
                    case 0x554c434f: /* "OCLU" */
                        gscene->visibility.occlusion = GSCN_BLOCK_UNREAD(memfh, "OCLU");
                        break;
                    case 0x50534241: /* "ABSP" */
                        gscene->KdTerrainBlock = GSCN_BLOCK_UNREAD(memfh, "ABSP");
                        break;
                    case 0x54444b4e: /* "NKDT" */
                        gscene->TerrainKd = GSCN_BLOCK_KD(memfh);
                        break;
                    case 0x4f4e5944: /* "DYNO" */
                        gscene->DynoBlock = GSCN_BLOCK_UNREAD(memfh, "DYNO");
                        break;
                    case 0x324f4e44: /* "DNO2" */
                        gscene->DynoBlock2 = GSCN_BLOCK_DYNO(memfh);
                        break;
                    case 0x44584154: /* "TAXD" */
                        NuFileReadInt(memfh);
                        NuFileReadInt(memfh);
                        break;
                    case 0x444e4154: /* "TAND" */
                        NuFileReadInt(memfh);
                        NuFileReadInt(memfh);
                        break;
                    }
                    NuFileEndBlkRead(memfh);
                }
                NuFileEndBlkRead(memfh);
                NuMemFileClose(memfh);
                GSCN_CHECK(memfile.voidptr, memsize);
            }
            buffer->intaddr = (buffer->intaddr + 0xf) & ~0xf;
        }
    }
    FixGeomBuffers();
    if (gscene->display_list != NULL) {
        FixDisplayListBuffers(gscene->display_list);
        gscene->display_list->gscene = gscene;
    }
    // STRING: BIONICLE 0x5e0130
    if (gscfile != NULL && NuStrICmp(gscfile, "misc/things.nup") == 0) {
        for (i = 0; i < gscene->nummtl; i++) {
            mtl = gscene->mtls[i];
            if (mtl->unknown_b4 != 0 && mtl->sort_pri == 0xca && (mtl->desc.flags & 0x600) == 0x600) {
                mtl->desc.flags = (mtl->desc.flags & ~0x400) | 0x400000;
                mtl->unknown_68 *= 6.5f;
                mtl->attrib.cull = 2;
                mtl->attrib.zmode = 1;
                mtl->attrib.atst = 5;
                mtl->attrib.aref = 1;
                mtl->unknown_6c += mtl->unknown_6c;
            }
        }
    }
    for (i = 0; i < gscene->nummtl; i++) {
        if (gscene->mtls[i]->unknown_b4 != 0) {
            if (gscene->mtls[i]->fxid != 0x9d) {
                gscene->mtls[i]->fxid = 0x9d;
            }
            NuMtlUpdate(gscene->mtls[i]);
        }
    }
    return gscene;
}

/* Loads the ".nup" file of the given name, if it is a "NU20" file. */
// FUNCTION: BIONICLE 0x54b3f0
NUGSCN *NuGScnRead(VARIPTR *buffer, VARIPTR buffend, char *gscfile) {
    char name[500];
    char *ext;
    NUFILE fh;
    int ok;

    strcpy(name, gscfile);
    ext = NuStrRChr(name, '.');
    if (ext != NULL) {
        ext++;
        *ext++ = 'n';
        *ext++ = 'u';
        *ext = 'p';
    }
    ok = 0;
    fh = NuFileOpen(name, NUFILE_READ);
    if (fh == 0) {
        return NULL;
    }
    if (NuFileOpenSize(fh) >= 4 && NuFileReadInt(fh) == 0x3032554e) { /* "NU20" */
        ok = 1;
    }
    NuFileClose(fh);
    if (ok == 0 || NuGScnLoad(buffer, buffend, name) == 0) {
        return NULL;
    }
    return NuGScnLoadFix();
}

/* Draws the scene's instances, last to first: each at its draw distance (the camera's
 * far clip is set to it), swayed by the wind if it has a wind scale, receiving shadows
 * if flagged (PS2: NuGScnRndr3 calls NuGScnRndr, which has more). */
// FUNCTION: BIONICLE 0x54b4e0
void NuGScnRndr3(NUGSCN *scn) {
    NUMTX windmtx;
    NUINSTANCE *i;
    int cnt;
    int curdrawdist;
    float origclipdist;
    float clipdist;
    NUMTX *mtx;
    int shadows;
    short n;
    NUGOBJ *gobj;

    if (nurndr_unknown_3513d58 & 1) {
        return;
    }
    shadows = NuRndrShadowsEnabled();
    if (shadows != 0) {
        NuGScnShadowReceivers(scn);
    }
    cnt = scn->numinstance;
    i = scn->instances + cnt;
    nurndr_unknown_3513d5c = cnt;
    nurndr_unknown_3513d60 = 0;
    origclipdist = global_camera.cfarclip;
    curdrawdist = 0;
    for (; cnt != 0; cnt--) {
        i--;
        if (i->flags.visible & (i->flags.visitest || i->flags.novisitest)) {
            if (shadows == 0) {
                i->flags.receives_shadows = 0;
            } else if (i->flags.receives_shadows) {
                NuRndrStartShadowReceiveRender();
            }
            mtx = (NUMTX *)i->anim;
            if (curdrawdist != i->drawdist) {
                if (i->drawdist == 0) {
                    global_camera.cfarclip = origclipdist;
                } else {
                    clipdist = (float)i->drawdist * 0.0625f;
                    if (clipdist < origclipdist || nugscn_unknown_96ce28 == 0) {
                        global_camera.cfarclip = clipdist;
                    } else {
                        global_camera.cfarclip = origclipdist;
                    }
                }
                NuCameraSet(&global_camera);
                curdrawdist = i->drawdist;
            }
            if (mtx == NULL) {
                if ((float)i->windscale == 0.0f) {
                    mtx = &i->mtx;
                } else {
                    WindShear(&windmtx, &i->mtx, i->windscale, i->windspeed);
                    mtx = &windmtx;
                }
            }
            n = i->objid;
            i->flags.onscreen = 0;
            do {
                gobj = scn->gobjs[n++];
                i->flags.onscreen |= NuRndrGScnObj(gobj, mtx);
            } while (gobj->flags & 0x20);
            if (i->flags.receives_shadows) {
                NuRndrEndShadowReceiveRender();
            }
        }
    }
    if (curdrawdist != 0) {
        global_camera.cfarclip = origclipdist;
        NuCameraSet(&global_camera);
    }
}

#ifdef __clang__
/* BH_DAT_CHECK_LOAD=nup (port/loaders/checkload.c): the scene NAME loaded as NuGScnRead loads it, into buf, and its
 * blocks through the seven readers whose records scene.c converts (with NTBL, which they use), the check on; nothing
 * else of the scene (no textures, buffers, splines or animations; the materials are taken out of the game's list again
 * and the texture animations out of its own). */
int bh_gscn_check_load(char *name, void *buf, int bufsize) {
    VARIPTR b;
    VARIPTR e;
    VARIPTR memfile;
    VARIPTR tmpstart;
    NUFILE memfh;
    NUGSCN scn;
    int memsize;
    int blk;
    int i;

    b.voidptr = buf;
    e.intaddr = b.intaddr + (bh_uintptr_t)bufsize;
    tmpstart = buffer_tmpstart;
    buffer_tmpstart.voidptr = NULL;
    memsize = NuGScnLoad(&b, e, name);
    buffer_tmpstart = tmpstart;
    if (memsize <= 0) {
        return 0;
    }
    memfile.voidptr = NuGScnBufferAllocAligned(memsize, 0x10);
    gscene = &scn;
    memset(gscene, 0, sizeof(NUGSCN));
    already_got_texanimset = 0;
    bh_gscn_set_check_only(1);
    GSCN_BEGIN(name);
    memfh = NuMemFileOpen(memfile.voidptr, memsize, NUFILE_READ);
    if (memfh == 0) {
        gscene = NULL;
        return 0;
    }
    NuFileBeginBlkRead(memfh, 0x3032554e); /* "NU20" */
    NuFileReadInt(memfh);
    NuFileReadInt(memfh);
    while ((blk = NuFileBeginBlkRead(memfh, 0)) != 0) {
        switch (blk) {
        case 0x3030534d: /* "MS00" */
            ReadMaterialSet(memfh);
            break;
        case 0x304a424f: /* "OBJ0" */
            ReadObjSet(memfh);
            break;
        case 0x54534e49: /* "INST" */
            ReadInstanceSet(memfh);
            break;
        case 0x4c42544e: /* "NTBL" */
            i = NuFileReadInt(memfh);
            gscene->nametable = NuMemFileAddr(memfh);
            NuMemFileSeek(memfh, i, 1);
            break;
        case 0x43455053: /* "SPEC" */
            ReadSpecialSet(memfh);
            break;
        case 0x33414c41: /* "ALA3" */
            ReadAnimationLibraryANI3(memfh);
            break;
        case 0x30534154: /* "TAS0" */
            ReadTexAnimSet(memfh);
            break;
        case 0x54524f50: /* "PORT" */
            ReadPortalSet(memfh);
            break;
        case 0x50534944: /* "DISP": counted (its fix-up needs the renderer) */
            bh_gscn_disp_seen();
            break;
        }
        NuFileEndBlkRead(memfh);
    }
    NuFileEndBlkRead(memfh);
    NuMemFileClose(memfh);
    GSCN_CHECK(memfile.voidptr, memsize);
    bh_gscn_set_check_only(0);
    for (i = 0; i < gscene->nummtl; i++) {
        NuMtlRemove(gscene->mtls[i]);
    }
    if (gscene->texanims != NULL) {
        NuTexAnimRemoveList(gscene->texanims);
    }
    gscene = NULL;
    return 1;
}
#endif
