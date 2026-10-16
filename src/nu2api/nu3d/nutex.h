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

typedef struct nutex_s {
    NUTEXTYPE type;
    int width;
    int height;
    short mmcnt;
    short extrainfo;
    void *bits;
    int *pal;
} NUTEX;

/* The PC's texture slot (the PS2's NUSYSTEX holds a PS2TEX instead of the Direct3D
 * objects; names of the PC fields are ours). */
typedef struct nusystex_s {
    NUTEX tex;
    int unknown_18;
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

/* Not decompiled yet (nu3d_stubs.c). */
int NuTexCreate(NUTEX *tex);
int NuTexRead(char *fname, VARIPTR *buff, VARIPTR buffend);

#endif
