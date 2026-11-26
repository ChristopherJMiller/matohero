#include "charsys/charsfx.h"

extern "C" {
#include "gamelib/audio.h"
}

/* gameapi/charsys/charsfx.cpp (PS2: charsfx.cpp), from 0x4f6040. */

/* How many looping sounds a character can have (the module's parameter). */
// GLOBAL: BIONICLE 0x608edc
int numLoopingSFX;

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
                h = &hndls[i];
                h->pos = *pos;
                h->active = 1;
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
