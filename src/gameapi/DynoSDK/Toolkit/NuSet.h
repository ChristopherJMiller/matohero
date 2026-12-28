#ifndef DYNO_NUSET_H
#define DYNO_NUSET_H

#include <string.h>
#include "Toolkit/Memory.h"

enum NuSetNoInit { NUSET_NOINIT };

/* The PS2's NuSet: a sorted array. */
template <class T> struct NuSet {
    unsigned short NumItems;
    unsigned short MaxItems;
    T *Data;

    /* A scratch set the caller fills in itself (a temporary on the stack). */
    NuSet(NuSetNoInit) {
    }
    NuSet() {
        NumItems = 0;
        MaxItems = 0;
        Data = 0;
    }
    void Alloc(unsigned short maxitems) {
        NumItems = 0;
        MaxItems = maxitems;
        Data = (T *)Memory::AllocLarge(maxitems * sizeof(T) DYNO_SIZE32_OF(maxitems * DynoSize32<T>::value));
    }
    void Erase(int Index) {
        memmove(&Data[Index], &Data[Index + 1], (NumItems - Index) * sizeof(T));
        NumItems--;
    }
    T *Insert(T &Item);
    void Erase(T &Item);
};

#endif
