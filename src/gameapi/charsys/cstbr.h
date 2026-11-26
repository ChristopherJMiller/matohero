#ifndef CSTBR_H
#define CSTBR_H

#include "numath.h"

/* gameapi/charsys/cstbr.c: time-based rendering of characters (a character's picture is
 * rendered to a texture slot and redrawn until it needs updating). Layouts from the PS2
 * prototype, with its DMA buffer's place taken by the PC's 0xb0 bytes (only the owner
 * words after it are used so far). */
struct tbrobj_s;

typedef struct tbrdma_s {
    char data[0xb0];
    struct tbrobj_s *owner;
    struct tbrobj_s *newowner;
} TBRDMA;

typedef struct tbrobj_s {
    /* 0x00 */ NUMTX mtx;
    /* 0x40 */ int used;
    /* 0x44 */ int type;
    /* 0x48 */ int reqtype;
    /* 0x4c */ short orientation;
    /* 0x4e */ short updated;
    /* 0x50 */ TBRDMA *dma;
    /* 0x54 */ TBRDMA *lodma;
    /* 0x58 */ TBRDMA *tmpdma;
    /* 0x5c */ TBRDMA *newdma;
    /* 0x60 */ int id;
    /* 0x64 */ float csds;
    /* 0x68 */ short sortix;
    /* 0x6a */ short flags;
    /* 0x6c */ void *owner;
    /* 0x70 */ int pad[2];
    /* 0x78 */ float xscale;
    /* 0x7c */ float yscale;
    /* 0x80 */ NUMTX scalemtx;
} TBROBJ;

extern TBROBJ *cstbr_objs;

void tbrRelease(int idx);

#endif
