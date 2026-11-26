#include "charsys/charvfx.h"

extern "C" {
#include "vfx/vfx_sys.h"
}

/* gameapi/charsys/charvfx.cpp (PS2: charvfx.cpp), from 0x4f5870. */

/* How many tracking effects a character can have (the module's parameter). */
// GLOBAL: BIONICLE 0x608e94
int numTrackingVFX;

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
