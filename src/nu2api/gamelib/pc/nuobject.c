#include "nuobject.h"

/* The PC version of gamelib/ps2/nuobject.c: fading scenery objects. */

/* The size of the group table (PS2 name; static there). */
// GLOBAL: BIONICLE 0x34b72d0
static int maxgroups;

// GLOBAL: BIONICLE 0x34b72d8
NuFadeObjGType *NuFadeObjGroup;

// GLOBAL: BIONICLE 0x3607aa4
int NuFadeObjWave;

// GLOBAL: BIONICLE 0x3607aa8
int NuFadeObjDataIndex;

// GLOBAL: BIONICLE 0x3607aac
int NuFadeObjDir;

// GLOBAL: BIONICLE 0x3607ab0
int NuFadeObjDir2;

/* Resets the wave and direction counters and frees every group, deleting its platforms
 * from the terrain it was added to. */
// FUNCTION: BIONICLE 0x5631f0
void NuFadeObjInit(void) {
    FadeInfo *data;
    void *curter;
    int i;
    int lp;

    NuFadeObjDir = 0;
    NuFadeObjDir2 = 0;
    NuFadeObjWave = 0;
    NuFadeObjDataIndex = 0;
    curter = TerrainGetCur();
    for (i = 0; i < maxgroups; i++) {
        if (NuFadeObjGroup[i].allocated) {
            TerrainSetCur(NuFadeObjGroup[i].curter);
            data = NuFadeObjGroup[i].data;
            for (lp = 0; lp < NuFadeObjGroup[i].objcount; lp++, data++) {
                if (data->plat != -1) {
                    DeletePlatinst(data->plat);
                }
            }
            NuFadeObjGroup[i].allocated = 0;
        }
    }
    TerrainSetCur(curter);
}

/* Returns the first free group, marked allocated, or NULL. */
// FUNCTION: BIONICLE 0x5632b0
NuFadeObjGType *NuFadeObjAllocateGrp(void) {
    int lp;

    for (lp = 0; lp < maxgroups; lp++) {
        if (NuFadeObjGroup[lp].allocated == 0) {
            NuFadeObjGroup[lp].allocated = 1;
            return &NuFadeObjGroup[lp];
        }
    }
    return NULL;
}
