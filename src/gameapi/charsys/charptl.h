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

#endif
