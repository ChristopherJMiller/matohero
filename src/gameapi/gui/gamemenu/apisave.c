#include "gui/gamemenu/apisave.h"
#include "numem.h"
#include "saveload.h"
#include "gui/gamemenu/apimenu.h"

// STRING: BIONICLE 0x5ddf94
// __FILE__, passed to NuMemAllocAt: ".\\gui\\gamemenu\\apisave.c"

/* Memory-card state shared with the menus (named by address until the rest of the save
 * code is decompiled). */
extern int apisave_6c9604;
extern int apisave_6c95dc;
extern void (*apisave_6c95f4)(void);
extern int DAT_006c95d8;
extern int saveload_034b72a0;

void UpdateSaveSlots(void);

// GLOBAL: BIONICLE 0x6c95e0
static void *SaveSlotPointer;

// GLOBAL: BIONICLE 0x6c95e4
static void *SaveSlotBackup;

// GLOBAL: BIONICLE 0x6c95e8
static int SaveSlotSize;

// GLOBAL: BIONICLE 0x6c95ec
int memcard_autosave;

// GLOBAL: BIONICLE 0x6c95f0
static unsigned int (*SaveHashFn)(void);

// GLOBAL: BIONICLE 0x6c9568
static int memcard_autosaveneeded;

// FUNCTION: BIONICLE 0x525560
void SaveSystemInitialiseEx(int numslots, unsigned int (*hashfn)(void), void *data, int size, int autosave, void (*autosavefn)(void)) {
    SAVESLOTS = numslots;
    if (numslots >= 6) {
        SAVESLOTS = 6;
    }
    SaveHashFn = hashfn;
    SaveSlotSize = size;
    SaveSlotPointer = data;
    SaveSlotBackup = NuMemAllocAt(size + 4, 0x13a);
    memcard_autosave = autosave;
    apisave_6c95f4 = autosavefn;
}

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

// FUNCTION: BIONICLE 0x525c90
int TriggerAutoSave(void) {
    if (memcard_autosave != 0 && DAT_006c95d8 != 0 && saveload_autosave != -1) {
        memcard_autosaveneeded = 1;
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x525cc0
void loadsaveCallEachFrame(void) {
    int i;
    int n;

    saveloadASCallEachFrame();
    if (saveload_034b72a0 != 0) {
        apisave_6c95dc = 1;
    }
    UpdateSaveSlots();
    n = 0;
    apisave_6c9604 = 0;
    if (saveload_savepresent != 0) {
        for (i = 0; i < SAVESLOTS; i++) {
            if (saveload_slotused[i] != 0) {
                n++;
            }
        }
        apisave_6c9604 = n;
    }
}
