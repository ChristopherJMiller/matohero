#include <string.h>
#include "charsys/charptl.h"

extern "C" {
#include "numtx.h"
#include "nuvec.h"
#include "debris.h"
}

/* The id charptlInit was given for this module. */
// GLOBAL: BIONICLE 0x6c758c
static int charptl_id;

/* gameapi/charsys/charptl.cpp (PS2: charptl.cpp), from 0x4f5c40. */

/* How many tracking particle effects a character can have (the module's parameter). */
// GLOBAL: BIONICLE 0x608eb8
int numTrackingPLT = 8;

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

// FUNCTION: BIONICLE 0x4f5d50
void charptlPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi) {
    CHARPTLPOI *pp;
    NUMTX mtx;
    NUVEC pos;
    int key;

    pp = (CHARPTLPOI *)poi->data;
    key = -1;
    if (pp->id >= 0) {
        NuMtxMul(&mtx, lmtx, &i->mtx);
        if (pp->attached) {
            charptlAddTrackingEffect((CHARPTLHNDL *)((char *)i + char_modules[charptl_id].offset + sizeof(CHARINST)), pp->id,
                                     poi->id, &mtx, pp->once);
        } else if (pp->once) {
            AddFiniteShotDebrisEffect(&key, pp->id, (NUVEC *)&mtx._30, 1);
        } else if (pp->finite) {
            AddFiniteShotDebrisEffect(&key, pp->id, (NUVEC *)&mtx._30, pp->count);
        } else {
            AddVariableShotDebrisEffect(pp->id, (NUVEC *)&mtx._30, pp->count, 0, 0);
        }
    }
}

// FUNCTION: BIONICLE 0x4f5f30
void charptlFixup(void) {
    CHARDEF *cd;
    __declspec(align(8)) int it[2];
    CHARPTLPOI *pp;

    for (cd = charbaseGetCharDef(0); cd; cd = charbaseGetCharDef(cd)) {
        memset(it, 0, sizeof(it));
        while (charbaseIteratePOIData(cd, (charpoifn *)charptlPoiCB, (CHARITERATOR *)it, (void **)&pp)) {
            pp->id = LookupDebrisEffectPage(pp->name, 0);
        }
    }
}

/* Sets how many tracking particle effects each character holds (PS2: charptlParams). */
// FUNCTION: BIONICLE 0x4f5ff0
void CharModuleBSetMax(int n) {
    numTrackingPLT = n;
    CharModuleB.datasize = n * 8;
}
