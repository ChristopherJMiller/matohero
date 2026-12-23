#include "debris.h"

/* The debris generators by debinftype.gensort (called without a NULL check). Entries 1-5 are,
 * in the original, 0x4e4930: a function that only jumps to GenDebIndex (not decompiled; its
 * target stands in for it). */
// GLOBAL: BIONICLE 0x608c9c
DEBGENFN gensorttab[13] = {
    GenDebIndex,
    GenDebIndex,
    GenDebIndex,
    GenDebIndex,
    GenDebIndex,
    GenDebIndex,
    GenDebIndexRadial,
    GenDebIndexRadialRotor,
    GenDebIndexSpheroid,
    GenDebIndexBounceY,
    GenDebIndexBounceXZ,
    GenDebIndexImprovedRadial,
    GenDebIndexRadialStar,
};
