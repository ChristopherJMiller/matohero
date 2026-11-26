#ifndef CHARPTL_H
#define CHARPTL_H

#include "charsys/charbase.h"

/* gameapi/charsys/charptl.cpp (PS2: charptl.cpp): particle effects a character's animations
 * spawn at points of interest. */

/* A tracking particle effect a character has running (8 bytes; the PS2's CHARPLTHNDL). */
struct charptlhndl_s {
    int key;
    short ptl_id;
    char poi_id;
    unsigned char used : 1;
    unsigned char active : 1;
    unsigned char once : 1;
    unsigned char unused : 5;
};
typedef charptlhndl_s CHARPLTHNDL;

void charptlAddTrackingEffect(CHARPLTHNDL *hndls, int ptl_id, int poi_id, NUMTX *mtx, int once);
typedef charptlhndl_s CHARPTLHNDL; /* the PS2 spells it CHARPLTHNDL too */

struct charptlpoi_s {
    /* 0x0 */ char *name;
    /* 0x4 */ short id;
    /* 0x6:0 */ unsigned char attached : 1;
    /* 0x6:1 */ unsigned char finite : 1;
    /* 0x6:2 */ unsigned char once : 1;
    /* 0x7 */ unsigned char count;
};
typedef charptlpoi_s CHARPTLPOI;

extern CHARMODULE CharModuleB;

void charptlPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
void charptlAddTrackingEffect(CHARPTLHNDL *hndls, int ptl_id, int poi_id, NUMTX *mtx, int once);

#endif
