#include "charsys/charptl.h"

extern "C" {
#include "debris.h"
}

/* gameapi/charsys/charptl.cpp (PS2: charptl.cpp), from 0x4f5c40. */

/* How many tracking particle effects a character can have (the module's parameter). */
// GLOBAL: BIONICLE 0x608eb8
int numTrackingPLT;

/* Starts a tracking particle effect at a point of interest, or marks the one already running
 * for the same effect and point as still wanted; it follows the matrix. */
// FUNCTION: BIONICLE 0x4f5c40
void charptlAddTrackingEffect(CHARPLTHNDL *hndls, int ptl_id, int poi_id, NUMTX *mtx, int once) {
    int i;
    CHARPLTHNDL *h;

    i = 0;
    if (0 < numTrackingPLT) {
        do {
            if (hndls[i].used && hndls[i].ptl_id == ptl_id && hndls[i].poi_id == poi_id) {
                h = &hndls[i];
                h->active = 1;
                if (i < numTrackingPLT) {
                    goto found;
                }
                break;
            }
            i++;
        } while (i < numTrackingPLT);
    }
    i = 0;
    if (0 < numTrackingPLT) {
        do {
            if (!hndls[i].used) {
                goto assign;
            }
            i++;
        } while (i < numTrackingPLT);
        return;
    assign:
        h = &hndls[i];
        h->poi_id = poi_id;
        h->key = -1;
        h->ptl_id = ptl_id;
        h->once = once;
        h->used = 1;
        h->active = 1;
        if (i < numTrackingPLT) {
        found:
            if (h->once) {
                if (h->key == -1) {
                    AddFiniteShotDebrisEffect(&h->key, h->ptl_id, (NUVEC *)&mtx->_30, -1);
                }
            } else if (h->key == -1) {
                AddDebrisEffect(&h->key, h->ptl_id, mtx->_30, mtx->_31, mtx->_32);
            }
            if (h->key >= 0) {
                DebrisPosOrientationMtx(h->key, mtx);
            }
        }
    }
}
