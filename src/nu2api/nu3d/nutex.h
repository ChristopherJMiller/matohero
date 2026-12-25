#ifndef NUTEX_H
#define NUTEX_H

/* PS2: nu3d/ps2/nutex.c, PC: pc/nutex.c. Textures, by id (1-based). */

#include "nutypes.h"

typedef enum nutextype_e {
    NUTEX_RGB16 = 0,
    NUTEX_RGBA16 = 1,
    NUTEX_RGB24 = 2,
    NUTEX_RGBA32 = 3,
    NUTEX_PAL4 = 4,
    NUTEX_PAL8 = 5,
    NUTEX_PAL4_S = 6,
    NUTEX_PAL8_S = 7,
    NUTEX_RT8 = 8,
    NUTEX_RTT8 = 9,
    NUTEX_RT8H = 10,
    NUTEX_RT32 = 11,
    NUTEX_RT24 = 12,
    NUTEX_RT16 = 13,
    NUTEX_RTT32 = 14,
    NUTEX_RTT24 = 15,
    NUTEX_RTT16 = 16,
    NUTEX_RZT32 = 17,
    NUTEX_RZT24 = 18,
    NUTEX_RZT16 = 19,
    NUTEX_NRMBUMP8 = 20,
    NUTEX_RTT8H = 21,
    NUTEX_RTT16S = 22,
    NUTEX_NUMTEXTURETYPES = 23
} NUTEXTYPE;

/* PC layout: the PS2 has two shorts, mmcnt and extrainfo, where the PC reads an int,
 * and ends at 0x18. */
typedef struct nutex_s {
    NUTEXTYPE type;
    int width;
    int height;
    int mmcnt; /* mipmap levels */
    void *bits;
    int *pal;
    short unknown_18; /* copied into the slot (both 0xfe while nutex_unknown_348d544) */
    short unknown_1a;
} NUTEX;

/* The PC's texture slot (the PS2's NUSYSTEX holds a PS2TEX instead of the Direct3D
 * objects; names of the PC fields are ours). */
typedef struct nusystex_s {
    NUTEX tex;
    int unknown_1c;
    void *d3dsurface;
    void *d3dtexture;
    int ref;
    int unknown_2c;
    int unknown_30; /* set: released and recreated around a device reset */
    int usage;      /* from the D3DSURFACE_DESC */
    int format;
} NUSYSTEX;

NUSYSTEX *NuTexGetSysTex(int tid);
void NuTexDestroy(int tid);
void NuTexReleaseD3D(int tid);
int NuTexUnRef(int tid);
int NuTexWidth(int tid);
int NuTexHeight(int tid);
void *NuTexGetD3DTexture(int tid);
void NuTexSetStageTexture(int stage, int tid);
int NuTexReserveEx(int bytes, int *reserveid);
void NuTexUnReserveEx(int *reserveid);
void *NuTexLoadCubeDDS(char *fname, int type);
void *NuTexLoadDDS(char *fname, int type);
int NuTexTypeFlag(int tid);
void NuTexReleaseForReset(void);
void NuTexClose(void);
int NuTexCreateFromDDS(char *fname);
void NuTexLoadDefaults(void);
void NuTexRecreateRenderTargets(void);
int NuTexCreate(NUTEX *tex);
int NuTexCreateNative(NUTEX *tex);

/* A native texture as the files hold it (the GUI paks' .pnt, a font's): a DDS file, the magic and the
 * 124-byte DDS_HEADER (0x80 bytes), then the data. NuTexCreateNative takes it as a NUTEX, whose pal (0x14
 * on i686) lies over the header's pitch-or-linear size, the top level's size; the port builds read that
 * field by name (docs/64bit.md 5), where a NUTEX's pal moves with the pointer size. */
#ifdef __clang__
typedef struct nutex_native_s {
    unsigned int magic; /* "DDS " */
    unsigned int size;  /* 124 */
    unsigned int flags;
    unsigned int height;
    unsigned int width;
    unsigned int linearsize;
    unsigned int depth;
    unsigned int mipmapcount;
    unsigned int rest[24];
} NUTEX_NATIVE;
typedef char NUTEX_NATIVE_size_check[sizeof(NUTEX_NATIVE) == 0x80 ? 1 : -1];
typedef char NUTEX_NATIVE_pal_check[sizeof(void *) != 4 || __builtin_offsetof(NUTEX, pal) == __builtin_offsetof(NUTEX_NATIVE, linearsize) ? 1 : -1];
#define NUTEX_NATIVE_SIZE(tex) ((int)((NUTEX_NATIVE *)(tex))->linearsize)
void NuTexCheckNative(NUTEX *tex, int size);
#else
#define NUTEX_NATIVE_SIZE(tex) ((int)(tex)->pal)
#endif
int NuTexRead(char *fname, VARIPTR *buff, VARIPTR buffend);

#endif
