#include "nutex.h"

#include "numem.h"
#include "numtl.h"
#include "nurndr.h"
#include "nustring.h"

#include <string.h>

/* PC textures (PS2: nu3d/ps2/nutex.c): a fixed table of slots holding the Direct3D
 * objects, in PC order. */

// STRING: BIONICLE 0x5e0140
// __FILE__, passed to NuMemFree: ".\\pc\\nutex.c"

/* pcapi and the Direct3D wrappers (not decompiled yet). */
void NudxTx_GetTextureSurface(void *tex, int level, void **surface);
void NudxTx_CreateTexture(int format, int width, int height, int levels, int rendertarget, void **tex);
void d3dSetRenderTarget(int index, void *surface);
void d3dClear(int count, void *rects, int flags, unsigned int colour, float z, int stencil);
void d3dSetRenderState(int state, int value);
void PCFrameLock(void);
void PCFrameUnlock(void);
void d3dRelease(void **obj);
void d3dSetTexture(int stage, void *texture);
void d3dSetTextureStageState(int stage, int type, int value);
void d3dCreateTextureFromFile(char *fname, void **tex);
void d3dCreateCubeTextureFromFile(char *fname, void **tex);
void d3dCreateTextureFromMemory(void *data, int size, void **tex);

/* The Direct3D 9 surface description (layout of D3DSURFACE_DESC). */
typedef struct d3dsurface_desc_pc_s {
    int Format;
    int Type;
    int Usage;
    int Pool;
    int MultiSampleType;
    int MultiSampleQuality;
    int Width;
    int Height;
} D3DSURFACE_DESC_PC;

D3DSURFACE_DESC_PC *NudxTx_GetTextureDesc(void *tex, int level);

/* The next free texture address and a stack of reserved ones (PS2: gs_botfree in the
 * GS code, with the stack after it). */
// GLOBAL: BIONICLE 0x35bd248
int gs_botfree;

// GLOBAL: BIONICLE 0x348d110
static int reserve_stack[256];

// GLOBAL: BIONICLE 0x348d534
int nutex_alloc_cnt;

// GLOBAL: BIONICLE 0x348d54c
static int nutex_reserve_sp;

// GLOBAL: BIONICLE 0x35bd260
NUSYSTEX tinfo[3000];

/* Where the .dds helpers build their path (size ours). */
// GLOBAL: BIONICLE 0x348caf8
static char dds_path[256];

/* The shared reflection, cube and phong textures (names ours). */
// GLOBAL: BIONICLE 0x348d510
void *nutex_ref_white;

// GLOBAL: BIONICLE 0x348d514
void *nutex_ref_grey;

// GLOBAL: BIONICLE 0x348d518
void *nutex_ref_black;

// GLOBAL: BIONICLE 0x348d51c
void *nutex_cubemap;

// GLOBAL: BIONICLE 0x348d520
void *nutex_phongmap;

// GLOBAL: BIONICLE 0x348d52c
static int initialised;

// GLOBAL: BIONICLE 0x348d538
static int tpid;

/* Released at close; holds the address of a COM pointer (name ours). */
// GLOBAL: BIONICLE 0x348d540
static void **nutex_unknown_348d540;

/* The highest slot taken (name ours). */
// GLOBAL: BIONICLE 0x348d548
int nutex_max_slot;

/* A texture id destroyed at close, and a value cleared with it (names ours). */
// GLOBAL: BIONICLE 0x35bd24c
int nutex_unknown_tid;

// GLOBAL: BIONICLE 0x348c94c
int nutex_unknown_348c94c;

// GLOBAL: BIONICLE 0x348d544
int nutex_unknown_348d544;

/* A COM object's Release, through its vtable. */
typedef struct nutexcomvtbl_s {
    void *QueryInterface;
    void *AddRef;
    bh_ulong32_t(__stdcall *Release)(void *self);
} NUTEXCOMVTBL;

typedef struct nutexcomobj_s {
    NUTEXCOMVTBL *lpVtbl;
} NUTEXCOMOBJ;

/* Recreates the render target textures NuTexReleaseForReset released (they hold the
 * marker 1), cleared to black (name ours). */
// FUNCTION: BIONICLE 0x54b6b0
void NuTexRecreateRenderTargets(void) {
    int i;
    void *surface;

    for (i = 0; i < 2999; i++) {
        if (tinfo[i].d3dtexture == (void *)1 && tinfo[i].unknown_30 != 0 && tinfo[i].usage == 1) {
            NudxTx_CreateTexture(tinfo[i].format, tinfo[i].tex.width, tinfo[i].tex.height, tinfo[i].tex.mmcnt, 1, &tinfo[i].d3dtexture);
            NudxTx_GetTextureSurface(tinfo[i].d3dtexture, 0, &surface);
            d3dSetRenderTarget(0, surface);
            d3dSetRenderState(0xa8, 0xf); /* D3DRS_COLORWRITEENABLE: all */
            d3dClear(0, NULL, 1, 0xff000000, 1.0f, 0);
            d3dSetRenderTarget(0, NULL);
            ((NUTEXCOMOBJ *)surface)->lpVtbl->Release(surface);
        }
    }
}

/* Takes a free slot for tex: a render target for the render-target types, an empty
 * 32-bit texture for NUTEX_RGBA32, otherwise no Direct3D texture. PS2 name: every PC
 * caller passes only tex (the PS2's NuTexCreateEx also takes buffers). */
// FUNCTION: BIONICLE 0x54b760
int NuTexCreate(NUTEX *tex) {
    int id;

    for (id = 0; id < 3000; id++) {
        if (tinfo[id].d3dtexture == NULL) {
            goto found;
        }
    }
    id = 3000;
    goto alloc;
found:
    if (id > nutex_max_slot) {
        nutex_max_slot = id;
    }
alloc:
    if (tex->type == NUTEX_RTT32 || tex->type == NUTEX_RT32 || tex->type == NUTEX_RTT24 || tex->type == 0x1e) {
        tinfo[id].format = 0x15; /* D3DFMT_A8R8G8B8 */
        tinfo[id].usage = 1;
        tinfo[id].unknown_30 = 1;
        tex->mmcnt = 1;
        NudxTx_CreateTexture(tinfo[id].format, tex->width, tex->height, tex->mmcnt, 1, &tinfo[id].d3dtexture);
    } else if (tex->type == NUTEX_RGB24) {
        return 0;
    } else if (tex->type == NUTEX_RGBA32) {
        tinfo[id].unknown_30 = 0;
        tinfo[id].usage = 0;
        tinfo[id].format = 0x15;
        NudxTx_CreateTexture(0x15, tex->width, tex->height, tex->mmcnt, 0, &tinfo[id].d3dtexture);
    } else {
        tinfo[id].unknown_30 = 0;
        tinfo[id].d3dtexture = NULL;
    }
    tinfo[id].tex.bits = NULL;
    tinfo[id].d3dsurface = NULL;
    tinfo[id].tex.type = tex->type;
    tinfo[id].tex.unknown_18 = tex->unknown_18;
    tinfo[id].tex.unknown_1a = tex->unknown_1a;
    tinfo[id].tex.width = tex->width;
    tinfo[id].tex.height = tex->height;
    tinfo[id].tex.mmcnt = tex->mmcnt;
    if (nutex_unknown_348d544 != 0) {
        tinfo[id].tex.unknown_18 = 0xfe;
        tinfo[id].tex.unknown_1a = 0xfe;
    }
    nutex_alloc_cnt++;
    return id + 1;
}

/* Takes a free slot for tex and creates its Direct3D texture from the DDS file at tex (its
 * 0x80-byte header, then as many bytes as the header's linear size, which NUTEX's pal lies
 * over); returns the id, or 0 if creation failed. Same slot search as NuTexCreateFromDDS.
 * PS2 name (the PS2 takes the native data as a void *). */
// FUNCTION: BIONICLE 0x54b8b0
int NuTexCreateNative(NUTEX *tex) {
    int i;
    int id;
    int size;
    D3DSURFACE_DESC_PC *desc;

    size = NUTEX_NATIVE_SIZE(tex) + 0x80; /* the DDS file's header and its top level (NUTEX_NATIVE) */
#ifdef __clang__
    NuTexCheckNative(tex, size);
#endif
    for (i = 0; i < 3000; i++) {
        if (tinfo[i].d3dtexture == NULL) {
            goto found;
        }
    }
    id = 3000;
    goto alloc;
found:
    if (i > nutex_max_slot) {
        nutex_max_slot = i;
    }
    id = i;
alloc:
    memset(&tinfo[id], 0, sizeof(NUSYSTEX));
    d3dCreateTextureFromMemory(tex, size, &tinfo[id].d3dtexture);
    tinfo[id].tex.bits = NULL;
    tinfo[id].unknown_30 = 0;
    if (tinfo[id].d3dtexture == NULL) {
        return 0;
    }
    desc = NudxTx_GetTextureDesc(tinfo[id].d3dtexture, 0);
    if (desc != NULL) {
        tinfo[id].tex.width = desc->Width;
        tinfo[id].tex.height = desc->Height;
        tinfo[id].format = desc->Format;
        tinfo[id].usage = desc->Usage;
    } else {
        tinfo[id].tex.width = 0;
        tinfo[id].tex.height = 0;
        tinfo[id].format = 0;
        tinfo[id].usage = 0;
    }
    nutex_alloc_cnt++;
    return id + 1;
}

// FUNCTION: BIONICLE 0x54b9b0
NUSYSTEX *NuTexGetSysTex(int tid) {
    return &tinfo[tid - 1];
}

// FUNCTION: BIONICLE 0x54b9c0
void NuTexDestroy(int tid) {
    int id;

    id = tid - 1;
    PCFrameLock();
    if (id >= 0) {
        if (tinfo[id].tex.bits != NULL) {
            NuMemFreeAt(tinfo[id].tex.bits, 1165);
            tinfo[id].tex.bits = NULL;
        }
        if (tinfo[id].d3dtexture != NULL) {
            d3dRelease(&tinfo[id].d3dtexture);
            tinfo[id].d3dtexture = NULL;
        }
        if (tinfo[id].d3dsurface != NULL) {
            d3dRelease(&tinfo[id].d3dsurface);
            tinfo[id].d3dsurface = NULL;
        }
        nutex_alloc_cnt--;
    }
    PCFrameUnlock();
}

/* As NuTexDestroy but keeps the slot counted (used to free textures for a device
 * reset). */
// FUNCTION: BIONICLE 0x54ba50
void NuTexReleaseD3D(int tid) {
    int id;

    id = tid - 1;
    PCFrameLock();
    if (id >= 0) {
        if (tinfo[id].tex.bits != NULL) {
            NuMemFreeAt(tinfo[id].tex.bits, 1190);
            tinfo[id].tex.bits = NULL;
        }
        if (tinfo[id].d3dtexture != NULL) {
            d3dRelease(&tinfo[id].d3dtexture);
            tinfo[id].d3dtexture = NULL;
        }
        if (tinfo[id].d3dsurface != NULL) {
            d3dRelease(&tinfo[id].d3dsurface);
            tinfo[id].d3dsurface = NULL;
        }
    }
    PCFrameUnlock();
}

// FUNCTION: BIONICLE 0x54bad0
int NuTexUnRef(int tid) {
    int id;

    id = tid - 1;
    if (id >= 0) {
        return --tinfo[id].ref;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x54baf0
int NuTexWidth(int tid) {
    int id;

    id = tid - 1;
    if (id >= 0) {
        return tinfo[id].tex.width;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x54bb10
int NuTexHeight(int tid) {
    int id;

    id = tid - 1;
    if (id >= 0) {
        return tinfo[id].tex.height;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x54bb30
void *NuTexGetD3DTexture(int tid) {
    return tinfo[tid - 1].d3dtexture;
}

// FUNCTION: BIONICLE 0x54bb40
void NuTexSetStageTexture(int stage, int tid) {
    if (tid < 3000 && tid >= 0) {
        d3dSetTexture(stage, tinfo[tid - 1].d3dtexture);
    }
}

/* Loads a cube texture from fname with its extension replaced by "dds" (type unused). */
// FUNCTION: BIONICLE 0x54bb70
void *NuTexLoadCubeDDS(char *fname, int type) {
    void *tex;
    int len;
    char ext[8];

    strcpy(ext, "dds");
    tex = NULL;
    strcpy(dds_path, fname);
    len = strlen(dds_path);
    dds_path[len - 3] = ext[0];
    dds_path[len - 2] = ext[1];
    dds_path[len - 1] = ext[2];
    d3dCreateCubeTextureFromFile(dds_path, &tex);
    return tex;
}

/* As NuTexLoadCubeDDS for a 2D texture. */
// FUNCTION: BIONICLE 0x54bbf0
void *NuTexLoadDDS(char *fname, int type) {
    void *tex;
    int len;
    char ext[8];

    strcpy(ext, "dds");
    tex = NULL;
    strcpy(dds_path, fname);
    len = strlen(dds_path);
    dds_path[len - 3] = ext[0];
    dds_path[len - 2] = ext[1];
    dds_path[len - 1] = ext[2];
    d3dCreateTextureFromFile(dds_path, &tex);
    return tex;
}

/* Reserves bytes of texture memory (in 256-byte blocks, 32-block aligned) and returns
 * its address, or 0 when the stack of reservations is full. */
// FUNCTION: BIONICLE 0x54bc70
int NuTexReserveEx(int bytes, int *reserveid) {
    int addr;

    if (nutex_reserve_sp >= 256) {
        return 0;
    }
    reserve_stack[nutex_reserve_sp++] = gs_botfree;
    gs_botfree = (gs_botfree + 31) & ~31;
    addr = gs_botfree;
    gs_botfree += (bytes + 255) / 256;
    return addr;
}

// FUNCTION: BIONICLE 0x54bcc0
void NuTexUnReserveEx(int *reserveid) {
    if (nutex_reserve_sp != 0) {
        gs_botfree = reserve_stack[--nutex_reserve_sp];
    }
}

/* 0x40000 for the texture's type unless it's a bump map or one of the 8/16-bit render
 * targets (name ours). */
// FUNCTION: BIONICLE 0x54bce0
int NuTexTypeFlag(int tid) {
    if (tid > 0) {
        switch (tinfo[tid - 1].tex.type) {
        case NUTEX_RGB16:
        case NUTEX_RGBA16:
        case NUTEX_RGB24:
        case NUTEX_RGBA32:
        case NUTEX_PAL4:
        case NUTEX_PAL8:
        case NUTEX_PAL4_S:
        case NUTEX_PAL8_S:
        case NUTEX_RT8:
        case NUTEX_RTT8:
        case NUTEX_RT8H:
        case NUTEX_RT32:
        case NUTEX_RT24:
        case NUTEX_RT16:
        case NUTEX_RTT32:
        case NUTEX_RTT24:
        case NUTEX_RTT16:
        case NUTEX_RZT32:
        case NUTEX_RZT24:
        case NUTEX_RZT16:
        case NUTEX_NUMTEXTURETYPES:
            return 0x40000;
        case NUTEX_NRMBUMP8:
        case NUTEX_RTT8H:
        case NUTEX_RTT16S:
            return 0;
        }
    }
    return 0;

}

/* Releases the textures that must be recreated after a device reset, leaving a
 * non-NULL marker in their texture pointer (name ours). */
// FUNCTION: BIONICLE 0x54bd30
void NuTexReleaseForReset(void) {
    int i;

    for (i = 0; i < 2999; i++) {
        if (tinfo[i].d3dtexture != NULL && tinfo[i].unknown_30 != 0) {
            NuTexReleaseD3D(i + 1);
            tinfo[i].d3dtexture = (void *)1;
        }
    }
}

// FUNCTION: BIONICLE 0x54bd70
void NuTexClose(void) {
    int i;

    PCFrameLock();
    if (nutex_unknown_348d540 != NULL) {
        d3dRelease(nutex_unknown_348d540);
        nutex_unknown_348d540 = NULL;
    }
    if (nutex_unknown_tid != 0) {
        NuTexDestroy(nutex_unknown_tid);
        nutex_unknown_tid = 0;
        nutex_unknown_348c94c = 0;
    }
    d3dRelease(&nutex_ref_white);
    d3dRelease(&nutex_ref_grey);
    d3dRelease(&nutex_ref_black);
    d3dRelease(&nutex_cubemap);
    d3dRelease(&nutex_phongmap);
    for (i = 0; i < 3000; i++) {
        NuTexReleaseD3D(i);
    }
    PCFrameUnlock();
    nutex_alloc_cnt = 0;
    tpid = 0;
    initialised = 0;
}

/* Takes the first free slot (or, with none free, the one past the end) for a texture
 * loaded from a .dds file and returns its id, or 0 if the file didn't load (name
 * ours). */
// FUNCTION: BIONICLE 0x54be20
int NuTexCreateFromDDS(char *fname) {
    int i;
    int id;
    D3DSURFACE_DESC_PC *desc;

    for (i = 0; i < 3000; i++) {
        if (tinfo[i].d3dtexture == NULL) {
            goto found;
        }
    }
    id = 3000;
    goto alloc;
found:
    if (i > nutex_max_slot) {
        nutex_max_slot = i;
    }
    id = i;
alloc:
    memset(&tinfo[id], 0, sizeof(NUSYSTEX));
    tinfo[id].d3dtexture = NuTexLoadDDS(fname, 21);
    tinfo[id].tex.bits = NULL;
    tinfo[id].unknown_30 = 0;
    if (tinfo[id].d3dtexture == NULL) {
        return 0;
    }
    desc = NudxTx_GetTextureDesc(tinfo[id].d3dtexture, 0);
    if (desc != NULL) {
        tinfo[id].tex.width = desc->Width;
        tinfo[id].tex.height = desc->Height;
        tinfo[id].format = desc->Format;
        tinfo[id].usage = desc->Usage;
    } else {
        tinfo[id].tex.width = 0;
        tinfo[id].tex.height = 0;
        tinfo[id].format = 0;
        tinfo[id].usage = 0;
    }
    nutex_alloc_cnt++;
    return id + 1;
}

/* Loads the shared reflection, cube and phong textures (name ours). */
// FUNCTION: BIONICLE 0x54bf10
void NuTexLoadDefaults(void) {
    // STRING: BIONICLE 0x5e01b4
    nutex_ref_black = NuTexLoadDDS("pc\\stuff\\ref_black.dds", 23);
    // STRING: BIONICLE 0x5e019c
    nutex_ref_white = NuTexLoadDDS("pc\\stuff\\ref_white.dds", 23);
    // STRING: BIONICLE 0x5e0184
    nutex_ref_grey = NuTexLoadDDS("pc\\stuff\\ref_grey.dds", 23);
    // STRING: BIONICLE 0x5e0168
    nutex_cubemap = NuTexLoadCubeDDS("pc\\stuff\\LegoCubeMap.dds", 21);
    // STRING: BIONICLE 0x5e0150
    nutex_phongmap = NuTexLoadCubeDDS("pc\\stuff\\PhongMap.dds", 21);
}

/* Sets up texture stage 0 (and disables stage 1) for drawing with mtl, or with no
 * texture for NULL: the texture (or an animated one), the colour and alpha ops (alpha
 * mode 13 blends to a texture factor from the material's alpha), and the U/V address
 * modes for all four samplers. The V test for clamp checks utc, as in the original.
 * Direct3D numbers: stage states 1-6 colour/alpha op and args, 11 tex coord index,
 * 24 transform flags; render state 60 the texture factor; samplers 1/2 address U/V. */
// FUNCTION: BIONICLE 0x54bf70
void NuTexSetMtl(NUMTL *mtl) {
    int i;
    int a;

    d3dSetTextureStageState(1, 1, 1);
    if (mtl == NULL) {
        d3dSetTexture(0, NULL);
        d3dSetRenderState(60, -1);
        d3dSetTextureStageState(0, 1, 2);
        d3dSetTextureStageState(0, 2, 0);
        d3dSetTextureStageState(0, 4, 5);
        d3dSetTextureStageState(0, 5, 0);
        d3dSetTextureStageState(0, 6, 3);
        return;
    }
    if (mtl->tid == 0) {
        d3dSetTexture(0, NULL);
        if (mtl->attrib.lighting == 2) {
            d3dSetRenderState(60, -1);
            d3dSetTextureStageState(0, 2, 0);
            d3dSetTextureStageState(0, 1, 2);
        } else {
            d3dSetTextureStageState(0, 3, 2);
            d3dSetTextureStageState(0, 1, 4);
            d3dSetTextureStageState(0, 2, 0);
        }
        d3dSetTextureStageState(0, 4, 5);
        d3dSetTextureStageState(0, 5, 0);
        d3dSetTextureStageState(0, 6, 3);
        d3dSetSamplerState(0, 1, 3);
        d3dSetSamplerState(0, 2, 3);
    } else {
        d3dSetTexture(1, NULL);
        if (mtl->tid & (short)0x8000) {
            d3dSetTexture(0, mtl->anim_textures[mtl->tid & 0x7fff]);
        } else {
            NuTexSetStageTexture(0, mtl->tid);
        }
        if (mtl->attrib.lighting == 2) {
            d3dSetTextureStageState(0, 1, 5);
            d3dSetTextureStageState(0, 3, 2);
            d3dSetTextureStageState(0, 2, 0);
        } else {
            d3dSetTextureStageState(0, 3, 2);
            d3dSetTextureStageState(0, 1, 5);
            d3dSetTextureStageState(0, 2, 0);
        }
        if (mtl->attrib.alpha == 13) {
            a = mtl->alpha * 255.0f;
            d3dSetRenderState(60, (0xff << 24) | ((a & 0xff) << 16) | ((a & 0xff) << 8) | (a & 0xff));
            d3dSetTextureStageState(0, 1, 5);
            d3dSetTextureStageState(0, 2, 3);
            d3dSetTextureStageState(0, 3, 2);
        } else {
            d3dSetTextureStageState(0, 4, 5);
            d3dSetTextureStageState(0, 5, 0);
            d3dSetTextureStageState(0, 6, 2);
        }
        d3dSetTextureStageState(0, 11, 0);
        d3dSetTextureStageState(0, 24, 0);
    }
    if (mtl->attrib.utc == 0) {
        for (i = 0; i < 4; i++) {
            d3dSetSamplerState(i, 1, 1);
        }
    } else if (mtl->attrib.utc == 2) {
        for (i = 0; i < 4; i++) {
            d3dSetSamplerState(i, 1, 1);
        }
    } else if (mtl->attrib.utc == 3) {
        for (i = 0; i < 4; i++) {
            d3dSetSamplerState(i, 1, 1);
        }
    } else if (mtl->attrib.utc == 1) {
        for (i = 0; i < 4; i++) {
            d3dSetSamplerState(i, 1, 3);
        }
    }
    if (mtl->attrib.vtc == 0) {
        for (i = 0; i < 4; i++) {
            d3dSetSamplerState(i, 2, 1);
        }
    } else if (mtl->attrib.vtc == 2) {
        for (i = 0; i < 4; i++) {
            d3dSetSamplerState(i, 2, 1);
        }
    } else if (mtl->attrib.vtc == 3) {
        for (i = 0; i < 4; i++) {
            d3dSetSamplerState(i, 2, 1);
        }
    } else if (mtl->attrib.utc == 1) {
        for (i = 0; i < 4; i++) {
            d3dSetSamplerState(i, 2, 3);
        }
    }

}

// FUNCTION: BIONICLE 0x54c2a0
int NuTexRead(char *fname, VARIPTR *buff, VARIPTR buffend) {
    char filename[1024];

    // STRING: BIONICLE 0x5e01cc
    NuStrFixExt(filename, fname, "dds", sizeof(filename));
    return NuTexCreateFromDDS(filename);
}

/* Clears the texture table (PS2 name) and loads the shared textures. */
// FUNCTION: BIONICLE 0x54c300
void NuTexInit(void) {
    if (initialised) {
        NuTexClose();
    }
    memset(tinfo, 0, sizeof(tinfo));
    nutex_alloc_cnt = 0;
    tpid = 0;
    initialised = 1;
    NuTexLoadDefaults();
}

#ifdef __clang__
/* BH_DAT_CHECK=FILE (docs/64bit.md 5): each native texture's header, and on i686 the size as the original
 * reads it (NUTEX's pal) against NUTEX_NATIVE's, appended to FILE. */
#include <stdio.h>
#include <stdlib.h>

void NuTexCheckNative(NUTEX *tex, int size) {
    const char *out = getenv("BH_DAT_CHECK");
    NUTEX_NATIVE *n = (NUTEX_NATIVE *)tex;
    FILE *f;
    int bad = 0;

    if (out == NULL || *out == '\0' || (f = fopen(out, "a")) == NULL) {
        return;
    }
    if (n->magic != 0x20534444 || n->size != 124) {
        bad++;
    }
    if (sizeof(void *) == 4 && (int)(bh_intptr_t)tex->pal + 0x80 != size) {
        bad++;
    }
    fprintf(f, "T %ux%u flags %#x linear size %u, %u levels: %d bytes; %s\n", n->width, n->height, n->flags,
            n->linearsize, n->mipmapcount, size, bad == 0 ? "OK" : "FAIL");
    fclose(f);
}
#endif
