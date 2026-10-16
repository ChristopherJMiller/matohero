#include "nulight.h"

#include "nurndr.h"

#include <string.h>

/* PC nulight.o (0x54c450-0x54dc75). Most of the PS2 file is GS packet code; the PC keeps
 * the add materials and fog, has its own light slots, and starts with three water
 * helpers (PS2: nuwater.c; the PC's NuWaterSpeed and BuildWaterTable sit elsewhere). */

// GLOBAL: BIONICLE 0x348d758
static int water_use_ref_tables;

// GLOBAL: BIONICLE 0x348d760
static int nwater_tables;

/* A COM object's Release, through its vtable. */
typedef struct nulightcomvtbl_s {
    void *QueryInterface;
    void *AddRef;
    unsigned long(__stdcall *Release)(void *self);
} NULIGHTCOMVTBL;

typedef struct nulightcomobj_s {
    NULIGHTCOMVTBL *lpVtbl;
} NULIGHTCOMOBJ;

/* The water's copy of the screen (PS2: a render target handle). */
// GLOBAL: BIONICLE 0x348d76c
static NULIGHTCOMOBJ *nuwater_rt;

// GLOBAL: BIONICLE 0x348d770
static NULIGHTSLOT lights[8];

/* The slot lists (names ours): free count, free head, used head. */
// GLOBAL: BIONICLE 0x616c90
int nulight_nfree = 8;

// GLOBAL: BIONICLE 0x616c94
int nulight_free = -1;

// GLOBAL: BIONICLE 0x616c98
int nulight_used = -1;

// GLOBAL: BIONICLE 0x348dc64
int nulight_unknown_348dc64;

// GLOBAL: BIONICLE 0x348dc68
int nulight_unknown_348dc68;

// GLOBAL: BIONICLE 0x35bc430
NUMTL *NuLightAddMat;

// GLOBAL: BIONICLE 0x35bd240
NUMTL *NuLightAddMat2;

// GLOBAL: BIONICLE 0x35bc434
int NuLgtArcLaserCnt;

// GLOBAL: BIONICLE 0x35bbf64
int NuLgtArcLaserOldCnt;

// FUNCTION: BIONICLE 0x54c450
void NuWaterReset(void) {
    water_use_ref_tables = 1;
    nwater_tables = 0;
}

/* Releases the water's screen copy before the device is reset (name ours). */
// FUNCTION: BIONICLE 0x54c470
void NuWaterReleaseForReset(void) {
    if (nuwater_rt != NULL) {
        nuwater_rt->lpVtbl->Release(nuwater_rt);
        nuwater_rt = NULL;
    }
}

/* The water at half the game speed (ProcessScreenDump passes 0 while paused; name ours). */
// FUNCTION: BIONICLE 0x54c490
void NuWaterTimeScale(float scale) {
    NuWaterSpeed(scale * 0.5f);
}

/* PC: blur and haze are ignored; the last argument is the fog density. */
// FUNCTION: BIONICLE 0x54c4b0
void NuLightFogG(float fognear, float fogfar, unsigned int colour, int blur, int haze, int unknown, float density) {
    NuRndrFogMode(1);
    NuRndrFogSet(fognear, fogfar, colour, density);
}

// FUNCTION: BIONICLE 0x54c4e0
void NuLightMatInit(void) {
    NuLightAddMat = NuMtlCreate(1);
    NuLightAddMat->diffuse.r = 1.0f;
    NuLightAddMat->diffuse.g = 1.0f;
    NuLightAddMat->diffuse.b = 1.0f;
    NuLightAddMat->attrib.cull = 2;
    NuLightAddMat->attrib.zmode = 1;
    NuLightAddMat->alpha = 0.999f;
    NuLightAddMat->attrib.alpha = 1;
    NuLightAddMat->attrib.afail = 1;
    NuLightAddMat->attrib.utc = 1;
    NuLightAddMat->attrib.vtc = 1;
    NuLightAddMat->attrib.lighting = 2;
    NuLightAddMat->tid = 0;
    NuLightAddMat->sort_pri = 0x100;
    NuMtlUpdate(NuLightAddMat);
    NuLightAddMat2 = NuMtlCreate(1);
    NuLightAddMat2->diffuse.r = 1.0f;
    NuLightAddMat2->diffuse.g = 1.0f;
    NuLightAddMat2->diffuse.b = 1.0f;
    NuLightAddMat2->attrib.cull = 2;
    NuLightAddMat2->attrib.zmode = 1;
    NuLightAddMat2->alpha = 0.999f;
    NuLightAddMat2->attrib.alpha = 2;
    NuLightAddMat2->attrib.afail = 1;
    NuLightAddMat2->attrib.utc = 1;
    NuLightAddMat2->attrib.vtc = 1;
    NuLightAddMat2->attrib.lighting = 2;
    NuLightAddMat2->tid = 0;
    NuLightAddMat2->sort_pri = 0x100;
    NuMtlUpdate(NuLightAddMat2);
}

/* Links the eight light slots into the free list. */
// FUNCTION: BIONICLE 0x54dbb0
void NuLightInit(void) {
    int i;

    nulight_unknown_348dc68 = 0;
    nulight_nfree = 8;
    memset(lights, 0, sizeof(lights));
    for (i = 0; i < 8; i++) {
        lights[i].last = i - 1;
        lights[i].next = i + 1;
    }
    lights[7].next = -1;
    nulight_free = 0;
    nulight_used = -1;
    nulight_unknown_348dc64 = 1;
    NuLgtArcLaserCnt = 0;
    NuLgtArcLaserOldCnt = 0;
}
