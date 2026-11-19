#include "Toolkit/Memory.h"

/* The Dyno allocator's free list per 16-byte size class. */
// GLOBAL: BIONICLE 0x3533548
void *Memory_Pools[128];
