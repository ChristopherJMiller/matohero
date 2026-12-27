#ifndef DYNO_MEMORY_H
#define DYNO_MEMORY_H

#include <stddef.h>

#include "nutypes.h" /* bh_uintptr_t */

/* The Dyno SDK's allocator (gameapi/DynoSDK/Toolkit/Memory.cpp on the PS2; names and
 * layout from the PS2 and the exe's globals): a bump pointer over one big pool, with a
 * free list per 16-byte size class that freed blocks go back on. The class's `new` and
 * `delete` are inline everywhere, so the size class is a constant at each use. */

/* A bump pointer (the PS2's VARIPTR). */
struct DynoVariPtr {
    bh_uintptr_t addr;
};

/* The PS2's static members Memory::Pools and Memory::MemPool, as plain globals (the
 * hook tool reads a global's name without its class). */
extern void *Memory_Pools[128];
extern DynoVariPtr *Memory_MemPool;
extern DynoVariPtr *Memory_PoolEnd;

/* A free block of the large pool (Memory::AllocLarge's list): the size, then the link. */
struct DynoLargeBlock {
    unsigned int size;
    DynoLargeBlock *next;
};
extern DynoLargeBlock *Memory_LargePool;

struct Memory {
    static void Initialise(DynoVariPtr &PoolBegin, DynoVariPtr &_PoolEnd);
    static void *AllocLarge(size_t size);


        /* DynoMem<T>::operator new for a constant size. */
    static __inline void *Alloc(size_t size) {
        int c = ((int)size - 1) / 16;
        void *p = Memory_Pools[c];
        void *r;
        if (p == 0) {
            Memory_MemPool->addr += 0xf;
            Memory_MemPool->addr &= ~0xf;
            r = (void *)Memory_MemPool->addr;
            Memory_MemPool->addr = (bh_uintptr_t)r + (c + 1) * 16;
        } else {
            r = p;
            Memory_Pools[c] = *(void **)r;
        }
        return r;
    }
    /* `new (0) T`'s allocation: the free-list pop returns early, which leaves the block in
     * eax (Alloc keeps the pool head and the block in separate registers). */
    static __inline void *AllocEarly(size_t size) {
        int c = ((int)size - 1) / 16;
        void *p = Memory_Pools[c];
        if (p == 0) {
            Memory_MemPool->addr += 0xf;
            Memory_MemPool->addr &= ~0xf;
            bh_uintptr_t r = Memory_MemPool->addr;
            Memory_MemPool->addr = r + (c + 1) * 16;
            return (void *)r;
        }
        Memory_Pools[c] = *(void **)p;
        return p;
    }
    /* A 16-byte aligned block off the pool's bump pointer, never freed (the PS2's
     * Memory::Alloc16). */
    static __inline void *Alloc16(size_t size) {
        Memory_MemPool->addr += 0xf;
        Memory_MemPool->addr &= ~0xf;
        bh_uintptr_t r = Memory_MemPool->addr;
        Memory_MemPool->addr = (bh_uintptr_t)size + r;
        return (void *)r;
    }
    static __forceinline void Free(void *p, size_t size) {
        int c = ((int)size - 1) / 16;
        *(void **)p = Memory_Pools[c];
        Memory_Pools[c] = p;
    }
};

/* Base of every pooled Dyno class. `operator new` takes the size as an argument, so its
 * out-of-line copy is the same code for every class (the original linker folded them into
 * 0x5995d0); ours doesn't fold, so it lives in a non-template base. `operator delete`
 * has the class's size as a constant and is per class. */
#ifndef DYNO_NEW_ATTR
#define DYNO_NEW_ATTR
#endif

struct DynoMemBase {
    /* `new (0) T`: the early-return allocation, always expanded in place. A file-wide
     * `__forceinline` would also inline the `new`s of LoadTerrainFromGscene and LoadPlatforms. */
    __forceinline static void *operator new(size_t size, int) {
        return Memory::AllocEarly(size);
    }
    // FUNCTION: BIONICLE 0x5995d0
    DYNO_NEW_ATTR static void *operator new(size_t size) {
        return Memory::Alloc(size);
    }
};

#ifdef DYNO_EARLY_NEW
/* A class whose `new T` the original expands in place with the early-return allocation
 * (DynoScene's CreateBox and the like): `new T`, not `new (0) T`, so the unwind code of
 * the expression calls the one-argument `operator delete`. A TU opts in with DYNO_EARLY_NEW
 * and specialises DynoEarlyNew<T>::value before including the class's header. */
template <class T> struct DynoEarlyNew {
    enum { value = 0 };
};
template <class T, int Early = DynoEarlyNew<T>::value> struct DynoMemSel : DynoMemBase {};
template <class T> struct DynoMemSel<T, 1> : DynoMemBase {
    __forceinline static void *operator new(size_t size) {
        return Memory::AllocEarly(size);
    }
    __forceinline static void *operator new(size_t size, int i) {
        return DynoMemBase::operator new(size, i);
    }
};
template <class T> struct DynoMem : DynoMemSel<T> {
#else
template <class T> struct DynoMem : DynoMemBase {
#endif
    static void operator delete(void *p) {
        Memory::Free(p, sizeof(T));
    }
    static void operator delete(void *p, int) {
        Memory::Free(p, sizeof(T));
    }
};

#endif
