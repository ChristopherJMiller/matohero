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

void charsfxAdd(CHARSFXHNDL *hndls, int sfx_id, int poi_id, NUVEC *pos);

#endif
