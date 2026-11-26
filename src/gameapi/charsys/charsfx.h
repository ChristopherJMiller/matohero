#ifndef CHARSFX_H
#define CHARSFX_H

#include "charsys/charbase.h"

/* gameapi/charsys/charsfx.cpp (PS2: charsfx.cpp): sounds a character's animations play at
 * points of interest. */

/* A looping sound a character has running (0x10 bytes; the PS2's CHARSFXHNDL). */
struct charsfxhndl_s {
    NUVEC pos;
    short sfx_id;
    unsigned char poi_id;
    unsigned char used : 1;
    unsigned char active : 1;
    unsigned char unused : 6;
};
typedef charsfxhndl_s CHARSFXHNDL;

/* A sound point of interest's data (the PS2's CHARSFXPOI). */
struct charsfxpoi_s {
    /* 0x0 */ char *name;
    /* 0x4 */ int id;
};
typedef charsfxpoi_s CHARSFXPOI;

extern CHARMODULE CharModuleC;

void charsfxPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi);
void charsfxAdd(CHARSFXHNDL *hndls, int sfx_id, int poi_id, NUVEC *pos);

#endif
