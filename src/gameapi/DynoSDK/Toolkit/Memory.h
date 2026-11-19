#ifndef DYNO_MEMORY_H
#define DYNO_MEMORY_H

#include <stddef.h>

/* The Dyno SDK's allocator (gameapi/DynoSDK/Toolkit/Memory.cpp on the PS2; names and
 * layout from the PS2 and the exe's globals): a bump pointer over one big pool, with a
 * free list per 16-byte size class that freed blocks go back on. The class's `new` and
 * `delete` are inline everywhere, so the size class is a constant at each use. */

/* A bump pointer (the PS2's VARIPTR). */
struct DynoVariPtr {
    unsigned int addr;
};

/* The PS2's static members Memory::Pools and Memory::MemPool, as plain globals (the
 * hook tool reads a global's name without its class). */
extern void *Memory_Pools[128];
extern DynoVariPtr *Memory_MemPool;
extern DynoVariPtr *Memory_PoolEnd;

struct Memory {
    static void Initialise(DynoVariPtr &PoolBegin, DynoVariPtr &_PoolEnd);


        /* DynoMem<T>::operator new for a constant size. */
    static __inline void *Alloc(size_t size) {
        int c = (size - 1) / 16;
        void *p = Memory_Pools[c];
        void *r;
        if (p == 0) {
            Memory_MemPool->addr += 0xf;
            Memory_MemPool->addr &= ~0xf;
            r = (void *)Memory_MemPool->addr;
            Memory_MemPool->addr = (unsigned int)r + (c + 1) * 16;
        } else {
            r = p;
            Memory_Pools[c] = *(void **)r;
        }
        return r;
    }
    static __inline void Free(void *p, size_t size) {
        int c = (size - 1) / 16;
        *(void **)p = Memory_Pools[c];
        Memory_Pools[c] = p;
    }
};

/* Base of every pooled Dyno class. */
template <class T> struct DynoMem {
    static void *operator new(size_t size) {
        return Memory::Alloc(size);
    }
    static void operator delete(void *p) {
        Memory::Free(p, sizeof(T));
    }
};

#endif
