#include "nutex.h"

#include "numem.h"

/* PC textures (PS2: nu3d/ps2/nutex.c): a fixed table of slots holding the Direct3D
 * objects, in PC order. */

// STRING: BIONICLE 0x5e0140
// __FILE__, passed to NuMemFree: ".\\pc\\nutex.c"

/* pcapi and the Direct3D wrappers (not decompiled yet). */
void PCFrameLock(void);
void PCFrameUnlock(void);
void d3dRelease(void **obj);
void d3dSetTexture(int stage, void *texture);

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
