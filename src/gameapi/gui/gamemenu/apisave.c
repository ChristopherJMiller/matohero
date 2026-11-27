#include "gui/gamemenu/apisave.h"
#include "numem.h"
#include "saveload.h"
#include "gui/gamemenu/apimenu.h"
#include "nutime.h"
#include "folded.h"

// STRING: BIONICLE 0x5ddf94
// __FILE__, passed to NuMemAllocAt: ".\\gui\\gamemenu\\apisave.c"

/* Memory-card state shared with the menus (named by address until the rest of the save
 * code is decompiled). */
extern int apisave_6c9604;
extern int apisave_6c95dc;
extern void (*apisave_6c95f4)(void);
extern int DAT_006c95d8;
extern int saveload_034b72a0;
extern int apisave_61716c;
extern int apisave_617174;
extern int apisave_6c9540;
extern int apisave_6c956c;
extern float apisave_6c9570;
extern float apisave_6c9574;
extern int DAT_006c9578;
extern int DAT_006c957c;
extern int MenuLoadOccurred;

// GLOBAL: BIONICLE 0x6c95e0
void *SaveSlotPointer;

// GLOBAL: BIONICLE 0x6c95e4
void *SaveSlotBackup;

// GLOBAL: BIONICLE 0x6c95e8
int SaveSlotSize;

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

/* Runs the memory-card state machine each frame: counts the message and result timers down
 * and carries out the loads, saves, autosaves, deletes and formats the menus asked for
 * (PS2: apisave.c, where it is over twice the size). */
// FUNCTION: BIONICLE 0x525600
void UpdateSaveSlots(void) {
    float frametime;
    unsigned int hash;

    frametime = NuTimeGetFrameTime();
    if (memcard_loadmessage_delay > 0.0f) {
        memcard_loadmessage_delay -= frametime;
    } else if (memcard_loadresult_delay > 0.0f) {
        memcard_loadresult_delay -= frametime;
    }
    if (memcard_savemessage_delay > 0.0f) {
        memcard_savemessage_delay -= frametime;
    } else if (memcard_saveresult_delay > 0.0f) {
        memcard_saveresult_delay -= frametime;
    }
    if (apisave_6c9570 > 0.0f) {
        apisave_6c9570 -= frametime;
    } else if (apisave_6c9574 > 0.0f) {
        apisave_6c9574 -= frametime;
        if (apisave_6c9574 <= 0.0f) {
            DAT_006c9578 = 0;
        }
    }
    if (memcard_formatmessage_delay > 0.0f) {
        memcard_formatmessage_delay -= frametime;
    } else if (memcard_formatresult_delay > 0.0f) {
        memcard_formatresult_delay -= frametime;
    }
    if (memcard_createmessage_delay > 0.0f) {
        memcard_createmessage_delay -= frametime;
    } else if (memcard_createresult_delay > 0.0f) {
        memcard_createresult_delay -= frametime;
    }
    if (memcard_deletemessage_delay > 0.0f) {
        memcard_deletemessage_delay -= frametime;
    } else if (memcard_deleteresult_delay > 0.0f) {
        memcard_deleteresult_delay -= frametime;
    }
    if (memcard_message_delay > 0.0f) {
        memcard_message_delay -= frametime;
    } else if (memcard_result_delay > 0.0f) {
        memcard_result_delay -= frametime;
    }
    if (apisave_61716c != 2) {
        memcard_justformatted = 0;
    }
    if (memcard_loadneeded != 0) {
        if (saveload_status == 1 && apisave_61716c == 2 && apisave_617174 != 0) {
            memcard_loadmessage_delay = 1.5f;
            if (SaveSlotBackup != NULL && SaveSlotSize != 0) {
                saveloadASLoad(apisave_6c9540, SaveSlotBackup, SaveSlotSize + 4);
                memcard_loadneeded = 0;
                memcard_loadcorrupt = 0;
                if (saveload_status != 1) {
                    memcard_loadstarted = 1;
                    memcard_loadfailed = 0;
                } else {
                    memcard_loadstarted = 0;
                    memcard_loadfailed = 1;
                }
            } else {
                memcard_loadfailed = 1;
                memcard_loadneeded = 0;
                memcard_loadstarted = 0;
                return;
            }
        }
    } else if (memcard_loadstarted != 0 && saveload_status == 1) {
        memcard_loadstarted = 0;
        if (saveload_error == 0) {
            if (ChecksumSaveData(SaveSlotBackup, SaveSlotSize) != *(unsigned int *)((char *)SaveSlotBackup + SaveSlotSize)) {
                memcard_loadcorrupt = 1;
                saveload_autosave = -1;
            } else {
                NuMemMove(SaveSlotPointer, SaveSlotBackup, SaveSlotSize);
                MenuLoadOccurred = 1;
            }
        } else {
            saveload_autosave = -1;
            memcard_loadfailed = 1;
        }
    }
    if (memcard_autosaveneeded != 0) {
        memcard_autosaveneeded = 0;
        if (saveload_autosave != -1) {
            apisave_6c956c = 1;
            DAT_006c9578 = 1;
            apisave_6c9570 = 1.5f;
        }
    } else if (apisave_6c956c != 0) {
        if (memcard_saveneeded == 0) {
            if (memcard_savestarted == 0) {
                if (apisave_6c9570 <= 0.0f) {
                    apisave_6c9540 = saveload_autosave;
                    memcard_saveneeded = 1;
                }
            }
        }
    }
    if (memcard_saveneeded != 0) {
        if (saveload_status == 1 && apisave_61716c == 2 && apisave_617174 != 0) {
            memcard_savemessage_delay = 1.5f;
            if (SaveSlotBackup != NULL && SaveSlotSize != 0) {
                if (SaveHashFn != NULL) {
                    hash = SaveHashFn();
                } else {
                    hash = -1;
                }
                if (apisave_6c9540 != -1) {
                    NuMemMove(SaveSlotBackup, SaveSlotPointer, SaveSlotSize);
                    *(unsigned int *)((char *)SaveSlotBackup + SaveSlotSize) = ChecksumSaveData(SaveSlotBackup, SaveSlotSize);
                    saveloadASSave(apisave_6c9540, SaveSlotBackup, SaveSlotSize + 4, hash);
                }
                memcard_saveneeded = 0;
                if (saveload_status != 1) {
                    memcard_savestarted = 1;
                    memcard_savefailed = 0;
                } else {
                    memcard_savestarted = 0;
                    memcard_savefailed = 1;
                    if (saveload_autosave != -1) {
                        saveload_saveinprogress = 1;
                        saveload_autosave = -1;
                    }
                }
                memcard_justformatted = 0;
            } else {
                memcard_savefailed = 1;
                memcard_saveneeded = 0;
                memcard_savestarted = 0;
                return;
            }
        }
    } else if (memcard_savestarted != 0) {
        if (saveload_status == 1) {
            memcard_savestarted = 0;
            if (saveload_error != 0) {
                memcard_savefailed = 1;
                if (saveload_autosave != -1) {
                    saveload_saveinprogress = 1;
                    saveload_autosave = -1;
                }
                DAT_006c9578 = 0;
                apisave_6c956c = 0;
            } else if (apisave_6c956c != 0) {
                apisave_6c9574 = 1.5f;
                apisave_6c956c = 0;
            }
        }
    }
    if (memcard_deleteneeded != 0) {
        if (saveload_status == 1 && apisave_61716c == 2 && apisave_617174 != 0) {
            saveloadASDelete(apisave_6c9540);
            memcard_deleteneeded = 0;
            memcard_deletestarted = 1;
            memcard_deletemessage_delay = 1.5f;
            memcard_deletefailed = 1;
        }
    } else if (memcard_deletestarted != 0 && saveload_status == 1) {
        memcard_deletestarted = 0;
        memcard_deletefailed = 0;
        if (saveload_error != 0) {
            memcard_deletefailed = 1;
        }
    }
    if (memcard_formatme != 0) {
        if (saveload_status == 1 && apisave_61716c == 2) {
            NuEmptyFolded();
            memcard_formatme = 0;
            memcard_formatting = 1;
            memcard_formatfailed = 0;
            memcard_formatmessage_delay = 1.5f;
            memcard_justformatted = 0;
        }
    } else if (memcard_formatting != 0 && saveload_status == 3) {
        memcard_formatting = 0;
        if (saveload_error == 0) {
            memcard_justformatted = 1;
        } else {
            memcard_formatfailed = 1;
        }
    }
    if (saveload_saveinprogress != 0) {
        if (apisave_6c956c != 0) {
            memcard_saveresult_delay = 1.5f;
            memcard_savefailed = 1;
        }
        apisave_6c956c = 0;
        DAT_006c9578 = 0;
        memcard_autosaveneeded = 0;
        apisave_6c9570 = 0.0f;
        apisave_6c9574 = 0.0f;
        DAT_006c957c = 1;
    }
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
        i = 0;
        if (SAVESLOTS > 0) {
            do {
                if (saveload_slotused[i] != 0) {
                    n++;
                }
                i++;
            } while (i < SAVESLOTS);
            apisave_6c9604 = n;
        }
    }
}
