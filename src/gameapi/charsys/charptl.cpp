#include <string.h>
#include "charsys/charptl.h"

extern "C" {
#include "numtx.h"
#include "nuvec.h"
#include "nufpar.h"
#include "nustring.h"
#include "debris.h"
}

/* The id charptlInit was given for this module. */
// GLOBAL: BIONICLE 0x6c758c
static int charptl_id;

/* gameapi/charsys/charptl.cpp (PS2: charptl.cpp), from 0x4f5b80. */

void charptlInit(int id, VARIPTR *ptr, VARIPTR end);
void charptlCreate(CHARINST *i, void *data);
void charptlDestroy(CHARINST *i, void *data);
void charptlProcess(CHARINST *i, void *data);

/* How many tracking particle effects a character can have (the module's parameter). */
// GLOBAL: BIONICLE 0x608eb8
int numTrackingPLT = 8;

/* The module: each character holds numTrackingPLT CHARPTLHNDLs. Its name is "sfx" in the
 * original too (the same string as the sound module's). */
// GLOBAL: BIONICLE 0x608ebc
CHARMODULE CharModuleB = {"sfx", 8 * sizeof(CHARPTLHNDL), 15, charptlInit, charptlCreate, charptlDestroy, charptlProcess, NULL};

/* A new character's tracking particle effects start with no debris key. */
// FUNCTION: BIONICLE 0x4f5b80
void charptlCreate(CHARINST *i, void *data) {
    CHARPTLHNDL *h;
    int n;

    h = (CHARPTLHNDL *)data;
    for (n = 0; n < numTrackingPLT; n++) {
        h[n].key = -1;
    }
}

/* A character going away frees its tracking particle effects' debris. */
// FUNCTION: BIONICLE 0x4f5bb0
void charptlDestroy(CHARINST *i, void *data) {
    CHARPTLHNDL *h;
    int n;

    h = (CHARPTLHNDL *)data;
    for (n = 0; n < numTrackingPLT; n++) {
        if (h[n].key >= 0) {
            DebFree(&h[n].key);
        }
    }
}

/* Once a frame: a tracking particle effect no point of interest kept wanted this frame is freed
 * and its slot cleared. */
// FUNCTION: BIONICLE 0x4f5be0
void charptlProcess(CHARINST *i, void *data) {
    CHARPTLHNDL *h;
    int n;

    h = (CHARPTLHNDL *)data;
    for (n = 0; n < numTrackingPLT; n++, h++) {
        if (h->active) {
            h->active = 0;
        } else {
            if (h->key >= 0) {
                DebFree(&h->key);
                h->key = -1;
            }
            h->used = 0;
            h->ptl_id = -1;
            h->poi_id = -1;
        }
    }
}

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

/* Reads a PTL point of interest's data: the effect's name, the words ATTACHED, LOOPING and
 * ONCE, and COUNT n (default 1). */
// FUNCTION: BIONICLE 0x4f5e40
void xcharptlPoiCB(NUFPAR *fp, struct charanimpoiinfo_s *poi) {
    CHARPTLPOI *pp;

    pp = (CHARPTLPOI *)charbaseAlloc(sizeof(CHARPTLPOI), 4);
    poi->data = pp;
    pp->name = NULL;
    pp->id = -1;
    pp->count = 1;
    NuFParGetWord(fp);
    while (fp->wbuff[0] != 0 && fp->wbuff[0] != ';') {
        if (NuStrICmp(fp->wbuff, "ATTACHED") == 0) {
            pp->attached = 1;
        } else if (NuStrICmp(fp->wbuff, "LOOPING") == 0) {
            pp->finite = 1;
        } else if (NuStrICmp(fp->wbuff, "ONCE") == 0) {
            pp->once = 1;
        // STRING: BIONICLE 0x5dba94
        } else if (NuStrICmp(fp->wbuff, "COUNT") == 0) {
            pp->count = NuFParGetInt(fp);
        } else {
            pp->name = charbaseStringAlloc(fp->wbuff);
        }
        NuFParGetWord(fp);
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
/* The module's initialiser: keeps its id and registers the "PTL" point of interest data. */
// FUNCTION: BIONICLE 0x4f5fc0
void charptlInit(int id, VARIPTR *ptr, VARIPTR end) {
    charptl_id = id;
    // STRING: BIONICLE 0x5dba9c
    charbaseAddPOIDataHandler("PTL", xcharptlPoiCB, charptlPoiCB);
}

// FUNCTION: BIONICLE 0x4f5ff0
void CharModuleBSetMax(int n) {
    numTrackingPLT = n;
    CharModuleB.datasize = n * 8;
}
