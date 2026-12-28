#include <string.h>
#include "Toolkit/Memory.h"

/* The Dyno SDK's allocator (PS2: gameapi/DynoSDK/Toolkit/Memory.cpp). */

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
/* What the pool would hold where pointers are 4 bytes (Memory.h). */
DynoPool32 Memory_Pool32;
#endif

// FUNCTION: BIONICLE 0x59b280
void Memory::Initialise(DynoVariPtr &PoolBegin, DynoVariPtr &_PoolEnd) {
    Memory_MemPool = &PoolBegin;
    Memory_PoolEnd = &_PoolEnd;
    memset(Memory_Pools, 0, sizeof(Memory_Pools));
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
    memset(&Memory_Pool32, 0, sizeof(Memory_Pool32));
#endif
}
