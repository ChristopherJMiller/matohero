#include "gamesys.h"

/* GlobalAllocator.cpp (PS2: Bionicle.ps2/GlobalAllocator.o): the level buffer's bump pointer. */

extern VARIPTR *DAT_0064ecd0;
extern bh_uintptr_t DAT_0064eccc;
extern bh_intptr_t DAT_0064ecc0;
extern int DAT_0064ecc4;

// FUNCTION: BIONICLE 0x454f30
void InitGlobalAllocator(VARIPTR *ptr, VARIPTR end) {
    bh_intptr_t start;

    start = ptr->intaddr;
    DAT_0064ecd0 = ptr;
    DAT_0064eccc = end.intaddr;
    DAT_0064ecc0 = start;
    DAT_0064ecc4 = (int)(end.intaddr - start);
}

// FUNCTION: BIONICLE 0x454f60
void *AllocMem16(int size) {
    void *mem;

    DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
    mem = (void *)((DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
    DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
    DAT_0064ecd0->intaddr += size;
    DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
    return mem;
}
