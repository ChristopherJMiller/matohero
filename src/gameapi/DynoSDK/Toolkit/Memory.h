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

/* A pooled record's size where pointers are 4 bytes (cl's, i686's): the record's header gives it with DYNO_SIZE32
 * after the record, which checks it there. A pointer is 4 bytes. */
template <class T> struct DynoSize32;
template <class T> struct DynoSize32<T *> {
    enum { value = 4 };
};
#define DYNO_SIZE32(T, n)                                                                                              \
    template <> struct DynoSize32<T> {                                                                                 \
        enum { value = n };                                                                                            \
    };                                                                                                                 \
    typedef char DynoSize32Check_##T[BH_LAYOUT32(sizeof(T) == n) ? 1 : -1]

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
/* Where pointers are 8 bytes the pool is twice cl's (scenemgr.cpp) and its records are larger, so the room it leaves
 * for the solver's constraints (Island::Evolve) differs from i686's, and the solver would keep contacts that i686
 * drops. So the pool also counts what it would hold where pointers are 4 bytes: i686's bump pointer, moved by each
 * record's i686 size the way Alloc, Alloc16 and AllocLarge move it, from a start on 16 bytes (the exe's pool, at
 * 0x670020), and the length of each of i686's free lists, so that a record i686 takes off a list carves nothing.
 * (Nothing frees into the large pool, so AllocLarge always carves.) Each carve takes the record's i686 size as a
 * second argument (DYNO_SIZE32_OF), the one-argument forms a size that is the same in both layouts (a
 * ContactPoint2's, an array of vectors). Island::Evolve caps its room at what this count leaves of cl's pool
 * (docs/64bit.md step 12). */
#define DYNO_POOL32_BYTES 0x2a800 /* scenemgr.cpp's PhysicsPool where pointers are 4 bytes */
struct DynoPool32 {
    bh_uintptr_t addr;      /* from the pool's start */
    unsigned int Free[128]; /* the blocks on each free list */
};
extern DynoPool32 Memory_Pool32;
#define DYNO_SIZE32_ARG , size_t size32
#define DYNO_SIZE32_OF(n) , n
#else
#define DYNO_SIZE32_ARG
#define DYNO_SIZE32_OF(n)
#endif

struct Memory {
    static void Initialise(DynoVariPtr &PoolBegin, DynoVariPtr &_PoolEnd);
    static void *AllocLarge(size_t size DYNO_SIZE32_ARG);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
    /* i686's carve for Alloc and AllocEarly: off its free list if there is a block on it, else off the bump pointer. */
    static __inline void Carve32(size_t size32) {
        int c = ((int)size32 - 1) / 16;
        if (Memory_Pool32.Free[c]) {
            Memory_Pool32.Free[c]--;
        } else {
            Memory_Pool32.addr = ((Memory_Pool32.addr + 0xf) & ~(bh_uintptr_t)0xf) + (c + 1) * 16;
        }
    }
    /* i686's carve for Alloc16 and AllocLarge. */
    static __inline void CarveBytes32(size_t size32) {
        Memory_Pool32.addr = ((Memory_Pool32.addr + 0xf) & ~(bh_uintptr_t)0xf) + size32;
    }
    /* How many records of i686 size size32 i686's room holds (Island::Evolve's division, in i686's 32-bit unsigned
     * arithmetic). */
    static __inline int Room32(unsigned int size32) {
        return (int)((unsigned int)(DYNO_POOL32_BYTES - Memory_Pool32.addr) / size32);
    }
    static __inline void *Alloc(size_t size) {
        return Alloc(size, size);
    }
    static __inline void *AllocEarly(size_t size) {
        return AllocEarly(size, size);
    }
    static __inline void *Alloc16(size_t size) {
        return Alloc16(size, size);
    }
    static __inline void Free(void *p, size_t size) {
        Free(p, size, size);
    }
#endif


        /* DynoMem<T>::operator new for a constant size. */
    static __inline void *Alloc(size_t size DYNO_SIZE32_ARG) {
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
        Carve32(size32);
#endif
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
    static __inline void *AllocEarly(size_t size DYNO_SIZE32_ARG) {
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
        Carve32(size32);
#endif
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
    static __inline void *Alloc16(size_t size DYNO_SIZE32_ARG) {
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
        CarveBytes32(size32);
#endif
        Memory_MemPool->addr += 0xf;
        Memory_MemPool->addr &= ~0xf;
        bh_uintptr_t r = Memory_MemPool->addr;
        Memory_MemPool->addr = (bh_uintptr_t)size + r;
        return (void *)r;
    }
    static __forceinline void Free(void *p, size_t size DYNO_SIZE32_ARG) {
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
        Memory_Pool32.Free[((int)size32 - 1) / 16]++;
#endif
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
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
    /* With the record's i686 size, for i686's count (Memory_Pool32). EllipseGeom's are SphereGeom's
     * (DynoMem<SphereGeom>; the same 16-byte class, EllipseGeom.h). */
    static void *operator new(size_t size) {
        return Memory::Alloc(size, DynoSize32<T>::value);
    }
    static void *operator new(size_t size, int) {
        return Memory::AllocEarly(size, DynoSize32<T>::value);
    }
#endif
    static void operator delete(void *p) {
        Memory::Free(p, sizeof(T) DYNO_SIZE32_OF(DynoSize32<T>::value));
    }
    static void operator delete(void *p, int) {
        Memory::Free(p, sizeof(T) DYNO_SIZE32_OF(DynoSize32<T>::value));
    }
};

#endif
