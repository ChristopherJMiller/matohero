#include "nuhgobj.h"

#include <string.h>
#include <windows.h>

#include "nufile.h"
#include "nugscn.h"
#include "numem.h"
#include "numtl.h"
#include "numtx.h"
#include "nuvu0.h"
#include "nurndr.h"
#include "nurndrstencil.h"
#include "nustring.h"
#include "nutex.h"
#include "nutexanim.h"
#ifdef __clang__
#include "../../../../port/loaders/bh_loaders.h"
#endif

void d3dCreateIndexBuffer(int length, int usage, int format, int pool, void **ib, void *unknown);
void d3dCreateTextureFromMemory(void *data, int size, void **tex);
void d3dCreateCubeTextureFromMemory(void *data, int size, void **tex);

/* The PC's hierarchical object code (PS2: nu3d/ps2/nuhgobj.c): releasing one, a point
 * of interest's matrix, and reading a .ghp file. The Direct3D buffers and textures are
 * made while fixing the file up. In PC order. */

void PCFrameLock(void);
void PCFrameUnlock(void);

/* The number of live hierarchical objects (name ours). */
// GLOBAL: BIONICLE 0x348c97c
int num_hgobjs;

/* Releases a loaded object's texture animations and materials. (PC only, name ours; a
 * static the compiler passes hgobj to in esi, so it stays above its caller.) */
// FUNCTION: BIONICLE 0x545010
static void NuHGobjDestroyLoaded(NUHGOBJ *hgobj) {
    MEMORYSTATUS ms;
    int i;

    GlobalMemoryStatus(&ms);
    if (hgobj->texanims != NULL) {
        NuTexAnimRemoveList(hgobj->texanims);
    }
    GlobalMemoryStatus(&ms);
    GlobalMemoryStatus(&ms);
    if (hgobj->mtls != NULL) {
        for (i = 0; i < hgobj->nummtl; i++) {
            NuMtlDestroy(hgobj->mtls[i]);
        }
    }
    GlobalMemoryStatus(&ms);
    GlobalMemoryStatus(&ms);
    if (hgobj->texanims != NULL) {
        NuTexAnimRemoveList(hgobj->texanims);
    }
    GlobalMemoryStatus(&ms);
}

/* Releases a dynamically loaded object's texture animations, materials and textures. */
// FUNCTION: BIONICLE 0x5450a0
static void NuHGobjDestroyDynamic(NUHGOBJ *hgobj) {
    int i;

    if (hgobj->texanims != NULL) {
        NuTexAnimRemoveList(hgobj->texanims);
    }
    for (i = 0; i < hgobj->nummtl; i++) {
        NuMtlDestroy(hgobj->mtls[i]);
    }
    for (i = 0; i < hgobj->numtid; i++) {
        NuTexDestroy(hgobj->tids[i]);
    }
}

// FUNCTION: BIONICLE 0x545100
void NuHGobjDestroy(NUHGOBJ *hgobj) {
    int i;

    PCFrameLock();
    if (hgobj != NULL) {
        for (i = 0; i < hgobj->num_vertex_buffers; i++) {
            d3dRelease(&hgobj->vertex_buffers[i]);
        }
        for (i = 0; i < hgobj->num_d3d_textures; i++) {
            d3dRelease(&hgobj->d3d_textures[i]);
        }
        d3dRelease(&hgobj->index_buffer);
        switch (hgobj->loadtype) {
        case 1:
            NuHGobjDestroyDynamic(hgobj);
            break;
        default:
            NuHGobjDestroyLoaded(hgobj);
            break;
        }
        num_hgobjs--;
    }
    memset(hgobj, 0, sizeof(NUHGOBJ));
    PCFrameUnlock();
}

/* A point of interest's matrix in the object's space: its offset, times the matrix of
 * the joint it hangs from unless that is 0xff. */
// FUNCTION: BIONICLE 0x5451b0
void NuHGobjPOILocalMtxFromIX(NUHGOBJ *hgobj, unsigned char poi_ix, NUMTX *mtx_array, NUMTX *mtx) {
    NUPOINTOFINTEREST *poi;

    poi = &hgobj->points_of_interest[poi_ix];
    if (poi->parent_joint_ix == 0xff) {
        *mtx = poi->offset;
        return;
    }
    NuMtxMulVU0(mtx, &poi->offset, mtx_array + poi->parent_joint_ix);
}

/* Whether a .ghp file starts with a header this reader takes (an 8-byte header whose
 * second word is "NU20" or "OU20"). Name ours. */
// FUNCTION: BIONICLE 0x545200
int NuGHGCheckHeader(char *fname) {
    NUFILE fh;
    int ok;
    int version;

    ok = 0;
    fh = NuFileOpen(fname, NUFILE_READ);
    if (fh != 0) {
        if (NuFileOpenSize(fh) >= 8) {
            NuFileReadInt(fh);
            version = NuFileReadInt(fh);
            if (version >= 0x3032554e && version <= 0x3032554f) {
                ok = 1;
            }
        }
        NuFileClose(fh);
    }
    return ok;
}

/* A texture's entry in a .ghp's table (0x14 bytes; a negative id marks a cube texture,
 * which takes six entries). A texture runs to the next entry's offset. */
typedef struct nughgtexpc_s {
    int id;
    int unknown_04[3];
    int offset;
} NUGHGTEXPC;

/* A vertex or index buffer's entry (0xc bytes). */
typedef struct nughgbufpc_s {
    int size;
    int unknown_04;
    int offset; /* into the data */
} NUGHGBUFPC;

/* Makes the object's Direct3D textures from the file's texture block and points its
 * materials at them. Name ours. */
// FUNCTION: BIONICLE 0x545260
void NuGHGCreateTextures(NUHGOBJ *hgobj, VARIPTR *pptr, VARIPTR *ptr, VARIPTR end) {
    int *hdr;
    NUGHGTEXPC *tex;
    char *data;
    int i;
    int j;

    hdr = pptr->s32;
    tex = (NUGHGTEXPC *)((char *)hdr + hdr[2]);
    data = (char *)hdr + hdr[3];
    hgobj->tids = NULL;
    hgobj->numtid = 0;
    hgobj->d3d_textures = (void **)tex;
    hgobj->num_d3d_textures = hdr[0];
    if (hdr[0] > 0) {
        i = 0;
        if (i < hdr[0] - 1) {
            do {
                PCFrameLock();
                hgobj->d3d_textures[i] = NULL;
                if (tex[i].id < 0) {
                    tex[i].id = -tex[i].id;
                    d3dCreateCubeTextureFromMemory(data + tex[i].offset, tex[i + 1].offset - tex[i].offset, &hgobj->d3d_textures[i]);
                    hgobj->d3d_textures[i + 1] = NULL;
                    hgobj->d3d_textures[i + 2] = NULL;
                    hgobj->d3d_textures[i + 3] = NULL;
                    hgobj->d3d_textures[i + 4] = NULL;
                    hgobj->d3d_textures[i + 5] = NULL;
                    i += 5;
                } else {
                    d3dCreateTextureFromMemory(data + tex[i].offset, tex[i + 1].offset - tex[i].offset, &hgobj->d3d_textures[i]);
                }
                PCFrameUnlock();
                i++;
            } while (i < hdr[0] - 1);
        }
        if (i < hdr[0]) {
            PCFrameLock();
            hgobj->d3d_textures[i] = NULL;
            if (tex[i].id < 0) {
                tex[i].id = -tex[i].id;
                d3dCreateCubeTextureFromMemory(data + tex[i].offset, hdr[4] - tex[i].offset, &hgobj->d3d_textures[i]);
                PCFrameUnlock();
            } else {
                d3dCreateTextureFromMemory(data + tex[i].offset, hdr[4] - tex[i].offset, &hgobj->d3d_textures[i]);
                PCFrameUnlock();
            }
        }
    } else {
        hgobj->d3d_textures = NULL;
    }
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
            if (hgobj->mtls[j]->fxid != 0x98 && hgobj->mtls[j]->fxid != 0x95 && hgobj->mtls[j]->fxid != 0x87 && hgobj->mtls[j]->fxid != 0x86 && hgobj->mtls[j]->fxid != 0x9b && hgobj->mtls[j]->fxid != 0x89 && hgobj->mtls[j]->fxid != 0x99 && hgobj->mtls[j]->fxid != 0x9a && hgobj->mtls[j]->fxid != 0x9c) {
                hgobj->mtls[j]->fxid = hgobj->mtls[j]->next->fxid;
            }
        } else {
            hgobj->mtls[j]->next = NULL;
        }
    }
}

/* The methods of IDirect3DVertexBuffer9 and IDirect3DIndexBuffer9 used here. */
typedef struct nughgbufvtbl_s {
    void *unknown_00[0x2c / 4];
    bh_long32_t(__stdcall *Lock)(void *self, unsigned int offset, unsigned int size, void **data, unsigned int flags);
    bh_long32_t(__stdcall *Unlock)(void *self);
} NUGHGBUFVTBL;

typedef struct nughgbufobj_s {
    NUGHGBUFVTBL *lpVtbl;
} NUGHGBUFOBJ;

/* Makes the object's vertex and index buffers from the file's buffer block. Name ours. */
// FUNCTION: BIONICLE 0x545550
void NuGHGCreateBuffers(NUHGOBJ *hgobj, VARIPTR *pptr, VARIPTR *ptr, VARIPTR end) {
    int *hdr;
    NUGHGBUFPC *vbdesc;
    NUGHGBUFPC *ibdesc;
    NUGHGBUFPC desc;
    char *ibdata;
    char *vbdata;
    void *vblock;
    void *iblock;
    int i;

    hdr = pptr->s32;
    vbdesc = (NUGHGBUFPC *)((char *)hdr + hdr[3]);
    ibdesc = (NUGHGBUFPC *)((char *)hdr + hdr[6]);
    vbdata = (char *)hdr + hdr[4];
    ibdata = (char *)hdr + hdr[7];
    hgobj->vertex_buffers = (void **)vbdesc;
    hgobj->num_vertex_buffers = hdr[0];
    for (i = 0; i < hdr[0]; i++) {
        PCFrameLock();
        if (vbdesc[i].size != 0) {
            desc = vbdesc[i];
            d3dCreateVertexBuffer(desc.size, 0, 0, 1, &hgobj->vertex_buffers[i]);
#ifdef __clang__
            /* The original copies through vblock whatever the lock returns: where it fails, vblock is the uninitialised
             * local's garbage (or the last buffer's). The port builds copy, and unlock, only after a lock that
             * succeeded, as NuRndrQueueDrawList and NuRndrFlushPrims do (docs/linux.md 1.31), and skip a buffer that
             * failed to create: NULL, which the original locks through (1.32). The port builds' objects are made by
             * port/loaders/ghg.c (NuGHGFixup, below), whose ghg_buffers does the same */
            if (hgobj->vertex_buffers[i] != NULL && ((NUGHGBUFOBJ *)hgobj->vertex_buffers[i])->lpVtbl->Lock(hgobj->vertex_buffers[i], 0, 0, &vblock, 0) >= 0) {
                memcpy(vblock, vbdata + desc.offset, desc.size);
                ((NUGHGBUFOBJ *)hgobj->vertex_buffers[i])->lpVtbl->Unlock(hgobj->vertex_buffers[i]);
            }
#else
            ((NUGHGBUFOBJ *)hgobj->vertex_buffers[i])->lpVtbl->Lock(hgobj->vertex_buffers[i], 0, 0, &vblock, 0);
            memcpy(vblock, vbdata + desc.offset, desc.size);
            ((NUGHGBUFOBJ *)hgobj->vertex_buffers[i])->lpVtbl->Unlock(hgobj->vertex_buffers[i]);
#endif
        }
        PCFrameUnlock();
    }
    for (i = 0; i < hdr[1]; i++) {
        PCFrameLock();
        if (0 != ibdesc[i].size) {
            desc = ibdesc[i];
            d3dCreateIndexBuffer(desc.size, 0, 0x65, 1, &hgobj->index_buffer, NULL); /* D3DFMT_INDEX16 */
#ifdef __clang__
            /* The original copies through iblock whatever the lock returns: where it fails, iblock is the uninitialised
             * local's garbage (or the last buffer's). The port builds copy, and unlock, only after a lock that
             * succeeded, as NuRndrQueueDrawList and NuRndrFlushPrims do (docs/linux.md 1.31), and skip a buffer that
             * failed to create: NULL, which the original locks through (1.32). The port builds' objects are made by
             * port/loaders/ghg.c (NuGHGFixup, below), whose ghg_buffers does the same */
            if (hgobj->index_buffer != NULL && ((NUGHGBUFOBJ *)hgobj->index_buffer)->lpVtbl->Lock(hgobj->index_buffer, 0, 0, &iblock, 0) >= 0) {
                memcpy(iblock, ibdata + desc.offset, desc.size);
                ((NUGHGBUFOBJ *)hgobj->index_buffer)->lpVtbl->Unlock(hgobj->index_buffer);
            }
#else
            ((NUGHGBUFOBJ *)hgobj->index_buffer)->lpVtbl->Lock(hgobj->index_buffer, 0, 0, &iblock, 0);
            memcpy(iblock, ibdata + desc.offset, desc.size);
            ((NUGHGBUFOBJ *)hgobj->index_buffer)->lpVtbl->Unlock(hgobj->index_buffer);
#endif
        }
        PCFrameUnlock();
    }
}

/* Relocates a geometry object chain read from a .ghp: adds start to the offsets,
 * looks up the materials and links the primitives behind each geometry. Name from the PS2
 * (nu3d/ps2/nuhgobj.c). */
// FUNCTION: BIONICLE 0x545710
void NuGHGFixupGobj(VARIPTR start, NUGOBJPC *gobj, NUHGOBJ *hgo) {
    NUGOBJPC *g;
    NUGEOMPC *geom;
    NUPRIMPC *prim;
    NUPRIMPC *p;
    NUBLENDGEOMPC *blend;
    NUFACEONGEOMPC *fg;
    int i;
    bh_intptr_t *offp;

    g = gobj;
    if (g == NULL) {
        return;
    }
    do {
        if (g->geoms != NULL) {
            g->geoms = (NUGEOMPC *)((char *)g->geoms + start.intaddr);
            geom = g->geoms;
            if (geom != NULL) {
                do {
                    geom->mtl = hgo->mtls[geom->mtl_id];
                    prim = (NUPRIMPC *)(geom + 1);
                    if (geom->prim != NULL) {
                        geom->prim = prim;
                        prim = prim + 1;
                        p = geom->prim;
                        p->flag = 1;
                        while (p->next != NULL) {
                            p->next = prim;
                            prim = prim + 1;
                            p->next->flag = 1;
                            p = p->next;
                        }
                    }
                    if (geom->blend != NULL) {
                        blend = (NUBLENDGEOMPC *)((char *)geom->blend + (bh_intptr_t)geom + 0x38);
                        geom->blend = blend;
                        blend->unknown_08 = blend->unknown_08 != NULL ? (int *)((char *)blend->unknown_08 + (bh_intptr_t)blend + 8) : NULL;
                        geom->blend->unknown_0c = geom->blend->unknown_0c != NULL ? (int *)((char *)geom->blend->unknown_0c + (bh_intptr_t)geom->blend + 0xc) : NULL;
                        geom->blend->offsets = geom->blend->offsets != NULL ? (bh_intptr_t *)((char *)geom->blend->offsets + (bh_intptr_t)geom->blend + 4) : NULL;
                        for (i = 0; i < geom->blend->count; i++) {
                            offp = &geom->blend->offsets[i];
                            if (*offp != 0) {
                                *offp = geom->blend->offsets[i] + (bh_intptr_t)geom->blend->offsets + i * 4;
                            }
                        }
                    }
                    if (geom->next == NULL) {
                        break;
                    }
                    geom->next = (NUGEOMPC *)((char *)geom->next + start.intaddr);
                    geom = geom->next;
                } while (geom != NULL);
            }
        }
        if (g->faceongeoms != NULL) {
            g->faceongeoms = (NUFACEONGEOMPC *)((char *)g->faceongeoms + start.intaddr);
            fg = g->faceongeoms;
            if (fg != NULL) {
                do {
                    fg->mtl = hgo->mtls[fg->mtl_id];
                    fg->data = fg->data + start.intaddr;
                    if (fg->next == NULL) {
                        break;
                    }
                    fg->next = (NUFACEONGEOMPC *)((char *)fg->next + start.intaddr);
                    fg = fg->next;
                } while (fg != NULL);
            }
        }
        if (g->next == NULL) {
            return;
        }
        g->next = (NUGOBJPC *)((char *)g->next + start.intaddr);
        g = g->next;
    } while (g != NULL);
}

/* Points a geometry object chain's geometries at the object's Direct3D vertex buffers and
 * index buffer. Name ours. */
// FUNCTION: BIONICLE 0x545890
void NuGHGBindGobj(NUHGOBJ *hgobj, NUGOBJPC *gobj) {
    NUGEOMPC *geom;
    NUPRIMPC *prim;
    unsigned int i;

    for (; gobj != NULL; gobj = gobj->next) {
        for (geom = gobj->geoms; geom != NULL; geom = geom->next) {
            for (i = 0; i < geom->num_vbufs; i++) {
                if (geom->vbufs[i] != -1) {
                    geom->vbufs[i] = (bh_intptr_t)hgobj->vertex_buffers[geom->vbufs[i]];
                }
            }
            geom->index_buffer = hgobj->index_buffer;
            for (prim = geom->prim; prim != NULL; prim = prim->next) {
            }
            if (geom->blend != NULL) {
                if (geom->blend->vbuf == -1) {
                    geom->blend->vbuf = 0;
                } else {
                    geom->blend->vbuf = (bh_intptr_t)hgobj->vertex_buffers[geom->blend->vbuf];
                }
            }
        }
    }
}

/* Binds every layer's geometry objects (and blend shapes) to the buffers. Name ours. */
// FUNCTION: BIONICLE 0x545940
void NuGHGBindLayers(NUHGOBJ *hgobj) {
    int i;
    int j;
    NULAYERDATA *layer;

    layer = hgobj->layers;
    for (i = 0; i < hgobj->num_layers; i++, layer++) {
        if (layer->gobjs != NULL) {
            for (j = 0; j < hgobj->num_joints; j++) {
                if (layer->gobjs[j] != NULL) {
                    NuGHGBindGobj(hgobj, layer->gobjs[j]);
                }
            }
        }
        if (layer->skin_gobj != NULL) {
            NuGHGBindGobj(hgobj, layer->skin_gobj);
        }
        if (layer->blend_gobjs != NULL) {
            for (j = 0; j < hgobj->num_joints; j++) {
                if (layer->blend_gobjs[j] != NULL) {
                    NuGHGBindGobj(hgobj, layer->blend_gobjs[j]);
                }
            }
        }
        if (layer->blend_skin_gobj != NULL) {
            NuGHGBindGobj(hgobj, layer->blend_skin_gobj);
        }
    }
}

/* The version of the files this reader takes, less one (name ours; the display scene
 * is only there in later ones). */
// GLOBAL: BIONICLE 0x616c44
int nughg_version = 0x3032554e; /* "NU20" */

typedef struct nucollisionhdr_s {
    int type;
    void *data;
} NUCOLLISIONHDR;

typedef struct nucollisiondata_s {
    unsigned int nitems;
    NUCOLLISIONHDR *hdrs;
} NUCOLLISIONDATA;

/* Fixes a loaded .ghp up into an object: allocates it from *ptr, relocates the file's
 * offsets, makes its materials, joints, layers, texture animations, shadow records and
 * buffers. */
// FUNCTION: BIONICLE 0x545a00
NUHGOBJ *NuGHGFixup(VARIPTR start, VARIPTR *ptr, VARIPTR end) {
#ifdef __clang__
    /* the port builds convert the object into structs of their own (port/loaders/ghg.c; docs/64bit.md 5) */
    return bh_ghg_fixup(start, ptr, end, NULL);
}
#else
    NUHGOBJ *hgo;
    NUSHADOWDATA *shad;
    NUSHADOWMESH *smesh;
    int i;
    int base;
    int *f;
    int j;
    int *table;
    NUMTL *mtl;
    NUMTL *saved_next;
    NULAYERDATA *layer;
    NUCOLLISIONDATA *coll;
    NUCOLLISIONHDR *chdr;
    unsigned int u;
    NUTEXANIM *ta;
    int nshadow;
    VARIPTR tex;
    VARIPTR buf;
    NUGOBJPC **gobjs;
    NUTEXANIMPROG *prog;

    f = start.s32;
    base = start.intaddr;
    hgo = (NUHGOBJ *)((ptr->intaddr + 0xf) & ~0xf);
    ptr->intaddr = (bh_uintptr_t)hgo + sizeof(NUHGOBJ);
    memset(hgo, 0, sizeof(NUHGOBJ));
    hgo->loadtype = 1;
    if (f[0x14 / 4] != 0) {
        hgo->mtls = (NUMTL **)ptr->intaddr;
        ptr->intaddr += f[0x10 / 4] * 4;
        hgo->nummtl = f[0x10 / 4];
        table = (int *)(f[0x14 / 4] + base);
        for (i = 0; i < hgo->nummtl; i++) {
            hgo->mtls[i] = (NUMTL *)(table[i] + base);
            if (hgo->mtls[i]->unknown_b4 != 0) {
                hgo->mtls[i]->shader = 0;
            }
            saved_next = hgo->mtls[i]->next;
            NuMtlAdd(hgo->mtls[i]);
            mtl = hgo->mtls[i];
            if (mtl->unknown_b4 == 1 && mtl->fxid == 0x9d && (mtl->desc.flags & 0xff800000) == 0 && mtl->desc.specular_k_cos_power != 0.0f) {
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
            u = (unsigned int)mtl->next;
            if (u == 0xffffffff) {
                mtl->next = NULL;
            } else if (u != 0 && u < 0x10000) {
                mtl->next = hgo->mtls[u - 1];
            }
        }
    }
    ptr->intaddr = (ptr->intaddr + 0xf) & ~0xf;
    hgo->tbrdist = *(float *)&f[0x84 / 4];
    hgo->string_table = (char *)(f[0x30 / 4] + base);
    hgo->string_table_size = f[0x34 / 4];
    hgo->num_joints = (unsigned char)f[0x18 / 4];
    hgo->joints = (NUJOINTDATA *)(f[0x1c / 4] + base);
    hgo->T = (NUMTX *)(f[0x20 / 4] + base);
    hgo->INV_WT = (NUMTX *)(f[0x24 / 4] + base);
    hgo->num_joint_ixs = (unsigned char)f[0x28 / 4];
    hgo->joint_ixs = (unsigned char *)(f[0x2c / 4] + base);
    for (i = 0; i < hgo->num_joints; i++) {
        if (*(int *)((char *)hgo->joints + i * 0x60 + 0x4c) != 0) {
            *(int *)((char *)hgo->joints + i * 0x60 + 0x4c) += base;
        }
    }
    if (f[0x38 / 4] != 0) {
        hgo->num_poi_ixs = (unsigned char)f[0x38 / 4];
        hgo->poi_ixs = (unsigned char *)(f[0x3c / 4] + base);
    }
    if (f[0x40 / 4] != 0) {
        hgo->num_points_of_interest = (unsigned char)f[0x40 / 4];
        hgo->points_of_interest = (NUPOINTOFINTEREST *)(f[0x44 / 4] + base);
        for (i = 0; i < hgo->num_points_of_interest; i++) {
            if (hgo->points_of_interest[i].name != NULL) {
                hgo->points_of_interest[i].name += base;
            }
        }
    }
    layer = hgo->layers = (NULAYERDATA *)(f[0x4c / 4] + base);
    hgo->num_layers = (unsigned char)f[0x48 / 4];
    for (i = 0; i < hgo->num_layers; i++) {
        if (layer->name != NULL) {
            layer->name += base;
        }
        if (layer->gobjs != NULL) {
            gobjs = (NUGOBJPC **)((int)layer->gobjs + base);
            layer->gobjs = gobjs;
            for (j = 0; j < hgo->num_joints; j++) {
                if (gobjs[j] != NULL) {
                    gobjs[j] = (NUGOBJPC *)((int)gobjs[j] + base);
                    NuGHGFixupGobj(start, gobjs[j], hgo);
                }
            }
        }
        if (layer->skin_gobj != NULL) {
            layer->skin_gobj = (NUGOBJPC *)((int)layer->skin_gobj + base);
            NuGHGFixupGobj(start, layer->skin_gobj, hgo);
        }
        if (layer->blend_gobjs != NULL) {
            gobjs = (NUGOBJPC **)((int)layer->blend_gobjs + base);
            layer->blend_gobjs = gobjs;
            for (j = 0; j < hgo->num_joints; j++) {
                if (gobjs[j] != NULL) {
                    gobjs[j] = (NUGOBJPC *)((int)gobjs[j] + base);
                    NuGHGFixupGobj(start, gobjs[j], hgo);
                }
            }
        }
        if (layer->blend_skin_gobj != NULL) {
            layer->blend_skin_gobj = (NUGOBJPC *)((int)layer->blend_skin_gobj + base);
            NuGHGFixupGobj(start, layer->blend_skin_gobj, hgo);
        }
        layer++;
    }
    *(int *)&hgo->sphere_radius = f[0x54 / 4];
    *(int *)&hgo->sphere_yoff = f[0x58 / 4];
    hgo->min = *(NUVEC *)&f[0x5c / 4];
    hgo->max = *(NUVEC *)&f[0x68 / 4];
    *(int *)&hgo->cylinder_yoff = f[0x74 / 4];
    *(int *)&hgo->cylinder_height = f[0x78 / 4];
    *(int *)&hgo->cylinder_radius = f[0x7c / 4];
    hgo->collision_data = NULL;
    if (f[0x80 / 4] != 0) {
        coll = (NUCOLLISIONDATA *)(f[0x80 / 4] + base);
        hgo->collision_data = coll;
        coll->hdrs = (NUCOLLISIONHDR *)((int)coll->hdrs + base);
        for (u = 0; u < coll->nitems; u++) {
            chdr = &coll->hdrs[u];
            chdr->data = (void *)((int)chdr->data + base);
        }
    }
    hgo->numtexanims = f[0x88 / 4];
    if (hgo->numtexanims != 0) {
        hgo->texanims = (NUTEXANIM *)(f[0x8c / 4] + base);
        for (i = 0; i < hgo->numtexanims; i++) {
            ta = &hgo->texanims[i];
            ta->prev = NULL;
            ta->succ = NULL;
            ta->tids = (short *)((int)ta->tids + base);
            for (j = 0; j < ta->numtids; j++) {
                ta->tids[j] |= 0x8000;
            }
            ta->mtl = hgo->mtls[(int)ta->mtl];
            ta->scriptname += base;
            ta->ntaname += base;
            prog = NuTexAnimProgFind(ta->scriptname);
            ptr->intaddr = (ptr->intaddr + 0xf) & ~0xf;
            ta->env = NuTexAnimEnvCreate(ptr, ta->mtl, ta->tids, prog);
        }
        for (i = 0; i < hgo->numtexanims - 1; i++) {
            hgo->texanims[i].succ = &hgo->texanims[i + 1];
            hgo->texanims[i + 1].prev = &hgo->texanims[i];
        }
        NuTexAnimAddList(hgo->texanims);
    }
    hgo->shadow_data = NULL;
    hgo->nshadow_data_pc = 0;
    if (f[0x50 / 4] != 0) {
        shad = hgo->shadow_data = (NUSHADOWDATA *)(f[0x50 / 4] + base);
        nshadow = 0;
        while ((signed char)shad->joint != -1) {
            nshadow++;
            if (shad->nellipsoids != 0) {
                shad->ellipsoids = (NUELLIPSOID *)((int)shad->ellipsoids + base);
            }
            if (shad->ncylinders != 0) {
                shad->cylinders = (NUCYLINDER *)((int)shad->cylinders + base);
            }
            if (shad->nshadow_meshes != 0) {
                smesh = (NUSHADOWMESH *)((int)shad->shadow_meshes + base);
                shad->shadow_meshes = smesh;
                for (j = 0; j < shad->nshadow_meshes; j++) {
                    smesh->verts = (NUVEC4 *)((int)smesh->verts + base);
                    smesh->normals = (NUVEC4 *)((int)smesh->normals + base);
                    smesh++;
                }
            }
            shad++;
        }
        hgo->nshadow_data_pc = nshadow;
    }
    tex.s32 = (int *)(*(int *)(f[0xc / 4] + base) + base);
    buf.s32 = (int *)(*(int *)(f[0xc / 4] + base + 4) + base);
    NuGHGCreateTextures(hgo, &tex, ptr, end);
    NuGHGCreateBuffers(hgo, &buf, ptr, end);
    NuGHGBindLayers(hgo);
    if (f[4 / 4] >= nughg_version + 1 && f[0x90 / 4] != 0) {
        hgo->display_scene_pc = (void *)(base + f[0x90 / 4]);
        FixDisplayScene((NUDISPLAYSCENE *)hgo->display_scene_pc, hgo->mtls, NULL, NULL);
    }
    ptr->intaddr = (ptr->intaddr + 0xf) & ~0xf;
    return hgo;
}
#endif

/* The port builds' fix-up converts (port/loaders/ghg.c) and is told the file's name for BH_DAT_CHECK. */
#ifdef __clang__
#define GHG_FIXUP(start, ptr, end, name) bh_ghg_fixup(start, ptr, end, name)
#else
#define GHG_FIXUP(start, ptr, end, name) NuGHGFixup(start, ptr, end)
#endif

/* The most NuGHGLoad reads: the original passes the buffer's end address as the size (an address in an int: on
 * x86_64 its low half, negative for a buffer above 2 GB), the port builds the room to it (docs/linux.md 1.25). */
#ifdef __clang__
#define GHG_LOAD_SIZE(buf, end) ((int)((end).intaddr - (buf).intaddr))
#else
#define GHG_LOAD_SIZE(buf, end) ((end).intaddr)
#endif

/* Loads a .ghp into the buffer at *opbuff, fixes it up and makes its materials. Name
 * ours. */
// FUNCTION: BIONICLE 0x545fe0
NUHGOBJ *NuGHGLoad(char *fname, VARIPTR *opbuff, VARIPTR end) {
    VARIPTR buf;
    VARIPTR start;
    NUHGOBJ *hgo;
    int i;

    buf.intaddr = (opbuff->intaddr + 3) & ~3;
    hgo = NULL;
    if (NuFileLoadBuffer(fname, buf.voidptr, GHG_LOAD_SIZE(buf, end)) > 0) {
        start = buf;
        buf.intaddr += *start.s32;
        hgo = GHG_FIXUP(start, &buf, end, fname);
        opbuff->intaddr = buf.intaddr;
    }
    for (i = 0; i < hgo->nummtl; i++) {
        if (hgo->mtls[i]->unknown_b4 != 0) {
            if (hgo->mtls[i]->fxid != 0x9d) {
                hgo->mtls[i]->fxid = 0x9d;
            }
            NuMtlUpdate(hgo->mtls[i]);
        }
    }
    return hgo;
}

/* Reads fname with its extension changed to .ghp, into the buffer at opbuff if there
 * is one. */
// FUNCTION: BIONICLE 0x546080
NUHGOBJ *NuGHGRead(char *fname, VARIPTR *opbuff, VARIPTR end) {
    char ghpname[500];
    NUHGOBJ *hgo;
    char *ext;

    strcpy(ghpname, fname);
    ext = NuStrRChr(ghpname, '.');
    if (ext != NULL) {
        *++ext = 'h';
        *++ext = 'g';
        ext[1] = 'p';
    }
    if (opbuff != NULL) {
        NuMemSetExternal(opbuff, &end);
    }
    if (NuGHGCheckHeader(ghpname)) {
        hgo = NuGHGLoad(ghpname, opbuff, end);
    } else {
        hgo = NULL;
    }
    if (opbuff != NULL) {
        NuMemSetExternal(NULL, NULL);
    }
    return hgo;
}
