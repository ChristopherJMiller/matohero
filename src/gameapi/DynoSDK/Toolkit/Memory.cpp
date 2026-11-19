#include <string.h>
#include "Toolkit/Memory.h"

/* The Dyno SDK's allocator (PS2: gameapi/DynoSDK/Toolkit/Memory.cpp). */

// FUNCTION: BIONICLE 0x59b280
void Memory::Initialise(DynoVariPtr &PoolBegin, DynoVariPtr &_PoolEnd) {
    Memory_MemPool = &PoolBegin;
    Memory_PoolEnd = &_PoolEnd;
    memset(Memory_Pools, 0, sizeof(Memory_Pools));
}
