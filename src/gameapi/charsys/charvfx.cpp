#include <string.h>
#include "charsys/charvfx.h"

extern "C" {
#include "numtx.h"
#include "nuvec.h"
#include "vfx/vfx_sys.h"
}

/* The id charvfxInit was given for this module (what char_modules[] is indexed by). */
// GLOBAL: BIONICLE 0x6c7588
static int charvfx_id;

/* gameapi/charsys/charvfx.cpp (PS2: charvfx.cpp), from 0x4f5870. */

/* How many tracking effects a character can have (the module's parameter). */
// GLOBAL: BIONICLE 0x608e94
int numTrackingVFX = 8;

/* Starts a tracking effect at a point of interest, or marks the one already running for the
 * same effect and point as still wanted; its matrix follows the point. */
// FUNCTION: BIONICLE 0x4f5870
void charvfxAddTrackingEffect(CHARVFXHNDL *hndls, int vfx_id, int poi_id, NUMTX *mtx, int once) {
    int i;
    CHARVFXHNDL *h;

    i = 0;
    if (0 < numTrackingVFX) {
        do {
            if (hndls[i].vfx_id == vfx_id && hndls[i].poi_id == poi_id) {
                h = &hndls[i];
                h->active = 1;
                if (i < numTrackingVFX) {
                    goto found;
                }
                break;
            }
            i++;
        } while (i < numTrackingVFX);
    }
    i = 0;
    if (0 < numTrackingVFX) {
        do {
            if (!hndls[i].used) {
                goto assign;
            }
            i++;
        } while (i < numTrackingVFX);
        return;
    assign:
        h = &hndls[i];
        h->poi_id = poi_id;
        h->key = -1;
        h->vfx_id = vfx_id;
        h->once = once;
        h->used = 1;
        h->active = 1;
        if (i < numTrackingVFX) {
        found:
            if (h->once) {
                if (h->key == -1) {
                    VFX_Trigger(h->vfx_id, mtx);
                }
            } else if (h->key == -1) {
                h->key = VFX_Trigger(h->vfx_id, mtx);
            }
            if (h->key >= 0) {
                VFX_UpdateMtx(h->key, mtx);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4f5970
void charvfxPoiCB(CHARINST *i, NUMTX *lmtx, void *Data, struct charanimpoiinfo_s *poi) {
    CHARVFXPOI *vp;
    __declspec(align(16)) NUMTX mtx;

    vp = (CHARVFXPOI *)poi->data;
    if (vp->id >= 0) {
        NuMtxMul(&mtx, lmtx, &i->mtx);
        if (vp->attached) {
            charvfxAddTrackingEffect((CHARVFXHNDL *)((char *)i + char_modules[charvfx_id].offset + sizeof(CHARINST)), vp->id,
                                     poi->id, &mtx, vp->once);
        } else {
            VFX_Trigger(vp->id, &mtx);
        }
    }
}

// FUNCTION: BIONICLE 0x4f5aa0
void charvfxFixup(void) {
    CHARDEF *cd;
    __declspec(align(8)) int it[2];
    CHARVFXPOI *vp;

    for (cd = charbaseGetCharDef(0); cd; cd = charbaseGetCharDef(cd)) {
        memset(it, 0, sizeof(it));
        while (charbaseIteratePOIData(cd, (charpoifn *)charvfxPoiCB, (CHARITERATOR *)it, (void **)&vp)) {
            vp->id = VFX_GetByName(vp->name);
        }
    }
}

/* Sets how many tracking effects each character holds (PS2: charvfxParams). */
// FUNCTION: BIONICLE 0x4f5b60
void CharModuleVfxSetMax(int n) {
    numTrackingVFX = n;
    CharModuleVfx.datasize = n * 0x48;
}
