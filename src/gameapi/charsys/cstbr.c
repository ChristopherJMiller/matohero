#include "charsys/cstbr.h"

// GLOBAL: BIONICLE 0x6cb33c
TBROBJ *cstbr_objs;

/* Gives a character's slot back (index 0 means none; slots are numbered from 1). */
// FUNCTION: BIONICLE 0x52d530
void tbrRelease(int idx) {
    TBROBJ *obj;

    if (idx != 0) {
        obj = &cstbr_objs[idx - 1];
        obj->used = 0;
        obj->owner = 0;
        if (obj->dma != 0) {
            obj->dma->owner = 0;
            obj->dma->newowner = 0;
        }
    }
}
