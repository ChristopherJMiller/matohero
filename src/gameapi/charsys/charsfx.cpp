#include <string.h>
#include "charsys/charsfx.h"

extern "C" {
#include "numtx.h"
#include "nuvec.h"
#include "nuvu0.h"
#include "gamelib/audio.h"
}

/* The id charsfxInit was given for this module. */
// GLOBAL: BIONICLE 0x6c7590
static int charsfx_id;

/* The console the sounds are for (set by the game; unused on the PC). */
// GLOBAL: BIONICLE 0x6c7594
static int charsfx_console_id;

/* gameapi/charsys/charsfx.cpp (PS2: charsfx.cpp), from 0x4f6040. */

/* How many looping sounds a character can have (the module's parameter). */
// GLOBAL: BIONICLE 0x608edc
int numLoopingSFX = 1;

/* Starts a looping sound at a point of interest, or marks the one already playing for the same
 * sound and point as still wanted; it plays at the position. */
// FUNCTION: BIONICLE 0x4f6040
void charsfxAdd(CHARSFXHNDL *hndls, int sfx_id, int poi_id, NUVEC *pos) {
    int i;
    CHARSFXHNDL *h;

    i = 0;
    if (0 < numLoopingSFX) {
        do {
            if (hndls[i].sfx_id == sfx_id && hndls[i].poi_id == poi_id) {
                hndls[i].pos = *pos;
                hndls[i].active = 1;
                h = &hndls[i];
                if (i < numLoopingSFX) {
                    goto found;
                }
                break;
            }
            i++;
        } while (i < numLoopingSFX);
    }
    i = 0;
    if (0 < numLoopingSFX) {
        do {
            if (!hndls[i].used) {
                goto assign;
            }
            i++;
        } while (i < numLoopingSFX);
        return;
    assign:
        h = &hndls[i];
        h->pos = *pos;
        h->sfx_id = sfx_id;
        h->poi_id = poi_id;
        h->used = 1;
        h->active = 1;
        if (i < numLoopingSFX) {
        found:
            PlaySfxById(h->sfx_id, &h->pos);
        }
    }
}

// FUNCTION: BIONICLE 0x4f6120
void charsfxPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi) {
    CHARSFXPOI *sp;
    NUVEC pos;

    sp = (CHARSFXPOI *)poi->data;
    if (sp->id >= 0) {
        NuVecMtxTransform(&pos, (NUVEC *)&lmtx->_30, &i->mtx);
        if (IsSfxLooping(sp->id)) {
            charsfxAdd((CHARSFXHNDL *)((char *)i + char_modules[charsfx_id].offset + sizeof(CHARINST)), sp->id, poi->id, &pos);
        } else {
            PlaySfxById(sp->id, &pos);
        }
    }
}

// FUNCTION: BIONICLE 0x4f61f0
void charsfxFixup(void) {
    CHARDEF *cd;
    __declspec(align(8)) int it[2];
    CHARSFXPOI *sp;

    for (cd = charbaseGetCharDef(0); cd; cd = charbaseGetCharDef(cd)) {
        memset(it, 0, sizeof(it));
        while (charbaseIteratePOIData(cd, (charpoifn *)charsfxPoiCB, (CHARITERATOR *)it, (void **)&sp)) {
            sp->id = GetSfxId(sp->name);
        }
    }
}

/* Sets how many looping sounds each character holds (PS2: charsfxParams). */
// FUNCTION: BIONICLE 0x4f62b0
void CharModuleCSetMax(int n) {
    numLoopingSFX = n;
    CharModuleC.datasize = n << 4;
}

// FUNCTION: BIONICLE 0x4f62d0
void charsfxSetConsoleId(int id) {
    charsfx_console_id = id;
}
