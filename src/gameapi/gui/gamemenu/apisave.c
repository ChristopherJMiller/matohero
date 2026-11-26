#include "gui/gamemenu/apimenu.h"

/* gameapi/gui/gamemenu/apisave.c: the memory card save screens (PS2: apisave.c); from 0x5255d0. */

/* The sum of a save's data taken as ints, which the save is checked against. */
// FUNCTION: BIONICLE 0x5255d0
unsigned int ChecksumSaveData(void *data, int size) {
    unsigned int sum;
    int i;

    sum = 0;
    for (i = 0; i < size / 4; i++) {
        sum += ((int *)data)[i];
    }
    return sum;
}
