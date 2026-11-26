#ifndef CHARVFX_H
#define CHARVFX_H

#include "charsys/charbase.h"

/* gameapi/charsys/charvfx.cpp (PS2: charvfx.cpp): effects a character's animations spawn at
 * points of interest. The PS2's CHARVFXPOI (0xc bytes; same on the PC). */
struct charvfxpoi_s {
    /* 0x0 */ char *name;
    /* 0x4 */ int id;
    /* 0x8:0 */ unsigned char attached : 1;
    /* 0x8:1 */ unsigned char once : 1;
    /* 0x8:2 */ unsigned char unused : 6;
};
typedef charvfxpoi_s CHARVFXPOI;

/* A tracking effect a character has running (0x48 bytes; the PS2's CHARVFXHNDL): the matrix
 * it follows, the effect's key, which effect and point of interest, and flags. */
struct charvfxhndl_s {
    NUMTX mtx;
    int key;
    short vfx_id;
    unsigned char poi_id;
    unsigned char used : 1;
    unsigned char active : 1;
    unsigned char once : 1;
    unsigned char unused : 5;
};
typedef charvfxhndl_s CHARVFXHNDL;

void charvfxAddTrackingEffect(CHARVFXHNDL *hndls, int vfx_id, int poi_id, NUMTX *mtx, int once);

extern CHARMODULE CharModuleVfx;

void charvfxPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
void charvfxAddTrackingEffect(CHARVFXHNDL *hndls, int vfx_id, int poi_id, NUMTX *mtx, int once);

#endif
