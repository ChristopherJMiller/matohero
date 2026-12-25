#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "nufile.h"
#include "saveload.h"
/* The replay harness's seams (docs/replay.md): empty unless the port build has BH_REPLAY. */
#include "../../../../port/replay/bh_replay.h"
/* The test aids' seams (docs/running.md, "Test aids"): empty unless the port build has BH_TEST_AIDS. */
#include "../../../../port/testaids/bh_testaids.h"

/* PC save slots: slot n is the folder savegame_n in the save folder, holding the game's
 * data in savegame.bin and its 4-byte code in code.bin. Loads and saves finish at once;
 * the status settles a second later, after the slots are rescanned. The API and globals
 * are the PS2 saveload.c's; the path helpers and statics are named as in saga's PC-derived
 * gameframework/saveload.c. */

void PCGetSaveFolder(char *path);

// GLOBAL: BIONICLE 0x34b7298
int saveload_status;

// GLOBAL: BIONICLE 0x617178
int saveload_autosave = -1;

// GLOBAL: BIONICLE 0x34b72a8
int saveload_savepresent;

// GLOBAL: BIONICLE 0x3607af8
int saveload_slotid;

// GLOBAL: BIONICLE 0x3607ae0
int saveload_slotused[6];

// GLOBAL: BIONICLE 0x3607ac0
unsigned int saveload_slotcode[6];

/* Set by a load or save until the status is reset a second later (name as saga's). */
// GLOBAL: BIONICLE 0x34b72c0
static int statuswait;

/* GetTickCount at the last load or save (name as saga's). */
// GLOBAL: BIONICLE 0x34b7188
static int savetimer;

/* The slot's file name: always savegame.bin, in the slot's folder (name as saga's). */
static __inline char *slotname(int index) {
    // GLOBAL: BIONICLE 0x34b7190
    static char name[256];

    // STRING: BIONICLE 0x5e0794
    sprintf(name, "savegame.bin", index);
    return name;
}

/* The slot's folder (name as saga's). */
// FUNCTION: BIONICLE 0x562d80
char *slotfolder(int index) {
    // GLOBAL: BIONICLE 0x34b6e88
    static char name[256];
    char folder[256];

    PCGetSaveFolder(name);
    // STRING: BIONICLE 0x5e07a4
    sprintf(folder, "savegame_%d", index);
    strcat(name, "\\");
    strcat(name, folder);
    return name;
}

/* The unused buffers here and below give the functions the original's /GS cookie (any
 * local array over 4 bytes does, and an unused one takes no stack); perhaps they were
 * used by debug-only code. */
// FUNCTION: BIONICLE 0x562e20
void createslotfolder(int slot) {
    // GLOBAL: BIONICLE 0x34b6f88
    static char name[256];
    char unused[256];

    strcpy(name, slotfolder(slot));
    NuFileCreateDir(name);
}

// FUNCTION: BIONICLE 0x562e70
char *fullslotname(int index) {
    // GLOBAL: BIONICLE 0x34b7088
    static char name[256];

    strcpy(name, slotfolder(index));
    strcat(name, "\\");
    strcat(name, slotname(index));
    return name;
}

// FUNCTION: BIONICLE 0x562ef0
char *fullcodename(int index) {
    // GLOBAL: BIONICLE 0x34b6d88
    static char name[256];

    strcpy(name, slotfolder(index));
    strcat(name, "\\");
    // STRING: BIONICLE 0x5e07b0
    strcat(name, "code.bin");
    return name;
}

/* Rescans the slots: which have a code.bin, and their codes. Returns how many do. */
// FUNCTION: BIONICLE 0x562f60
static int saveload_getinfo(void) {
    int i;
    int count;
    char *path;
    FILE *fp;
    unsigned int code;
    char unused[256];

    count = 0;
    saveload_savepresent = 0;
    for (i = 0; i < 6; i++) {
        saveload_slotused[i] = 0;
        saveload_slotcode[i] = 0;
        path = fullcodename(i);
        fp = fopen(path, "rb");
        if (fp != NULL) {
            fread(&code, 4, 1, fp);
            count++;
            saveload_slotused[i] = 1;
            saveload_slotcode[i] = code;
            saveload_savepresent = 1;
            fclose(fp);
        }
    }
    return count;
}

// FUNCTION: BIONICLE 0x563010
void saveloadASLoad(int slotid, void *data, int size) {
    char *path;
    FILE *fp;
    char unused[256];

    saveload_status = 7;
    path = fullslotname(slotid);
    fp = fopen(path, "rb");
    fread(data, size, 1, fp);
    fclose(fp);
    statuswait = 1;
    savetimer = BH_REPLAY_TICKS(GetTickCount());
    saveload_slotid = slotid;
    saveload_autosave = slotid;
}

/* Rescans the slots and sets the status back to 1 a second after a load or save. */
// FUNCTION: BIONICLE 0x563090
void saveloadASCallEachFrame(void) {
    if (statuswait) {
        if ((int)BH_REPLAY_TICKS(GetTickCount()) - savetimer > 1000) {
            statuswait = 0;
            saveload_getinfo();
            saveload_status = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x5630d0
void saveloadASSave(int slotid, void *data, int size, unsigned int code) {
    char *path;
    FILE *fp;
    char unused[256];

    if (!saveload_slotused[slotid]) {
        BH_REPLAY_LIVE(BH_TEST_AIDS_LIVE(createslotfolder(slotid)));
    }
    statuswait = 1;
    savetimer = BH_REPLAY_TICKS(GetTickCount());
    saveload_status = 11;
    path = fullslotname(slotid);
    BH_REPLAY_SAVE_PATH(path);
    BH_TEST_AIDS_SAVE_PATH(path);
    // STRING: BIONICLE 0x5df46c
    fp = fopen(path, "wb");
    fwrite(data, size, 1, fp);
    fclose(fp);
    path = fullcodename(slotid);
    BH_REPLAY_SAVE_PATH(path);
    BH_TEST_AIDS_SAVE_PATH(path);
    fp = fopen(path, "wb");
    fwrite(&code, 4, 1, fp);
    fclose(fp);
    saveload_autosave = slotid;
    saveload_slotid = slotid;
}

/* Deletes savegame.bin from the current directory, not the slot's folder. */
// FUNCTION: BIONICLE 0x563190
void saveloadASDelete(int slotid) {
    remove(slotname(slotid));
    saveload_slotid = slotid;
    if (saveload_autosave == slotid) {
        saveload_autosave = -1;
    }
}

/* The PC ignores the PS2's memory card settings. */
// FUNCTION: BIONICLE 0x5631d0
void saveloadInit(VARIPTR *buff, VARIPTR buffend, int maxsavegamesize, char *prodcode, char *iconname, char *unicodename, unsigned short namelinefeedpos) {
    saveload_getinfo();
    saveload_status = 1;
    saveload_autosave = -1;
}
