#include "nuanim.h"

#include "nufile.h"
#include "nufloat.h"
#include "nuptrblock.h"

/* Animation data: loading, time calculation and curve evaluation (PS2:
 * nu3d/nuanim.c), in PC order. */

// GLOBAL: BIONICLE 0x348c984
static float nu2api_paused;

/* Empty in the PC build. */
static void NuError(char *msg) {
}

/* Empty in the PC build. */
static void NuWarning(char *msg, char *arg) {
}

// GLOBAL: BIONICLE 0x348c988
static int isBitCountTable;

/* The number of set bits in each byte value. */
// GLOBAL: BIONICLE 0x35e9180
unsigned char BitCountTable[256];

/* A pointer saved relative to a file, moved by offset (NULL stays NULL). */
#define NUANIM_RELOC(p, offset) ((p) != NULL ? (void *)((int)(p) + (offset)) : NULL)

// FUNCTION: BIONICLE 0x546ee0
void buildBitCountTable(void) {
    int i;
    int j;

    for (i = 0; i < 256; i++) {
        BitCountTable[i] = 0;
        for (j = 0; j < 8; j++) {
            if ((i >> j) & 1) {
                BitCountTable[i]++;
            }
        }
    }
    isBitCountTable = 1;
}

// FUNCTION: BIONICLE 0x546f60
void NuAnimInit(int max_joints, VARIPTR *buff, VARIPTR buffend) {
    buildBitCountTable();
    NuAnimBuffInit(max_joints, buff, buffend);
}

/* Relocates version 2 data by address_offset (its curves, flags and each flagged
 * curve's arrays). 'ANI4'/'ANI5' data fixes itself up, against address_offset when
 * relocating or else its own address. */
// FUNCTION: BIONICLE 0x546f70
NUANIMDATA2 *NuAnimData2FixPtrs(NUANIMDATA2 *animdata, int address_offset, int RelocateFlag) {
    int i;
    int totncurves;
    NUANIMCURVE2 *curve;

    if (!isBitCountTable) {
        buildBitCountTable();
    }
    animdata = NUANIM_RELOC(animdata, address_offset);
    if (animdata != NULL) {
        if (*(int *)&animdata->_endframe >= 'ANI4' && *(int *)&animdata->_endframe <= 'ANI5') {
            if (RelocateFlag) {
                ANI_FixUpAddrs(animdata, address_offset);
                return animdata;
            }
            ANI_FixUpAddrs(animdata, (int)animdata);
            return animdata;
        }
        animdata->curves = NUANIM_RELOC(animdata->curves, address_offset);
        animdata->curveflags = NUANIM_RELOC(animdata->curveflags, address_offset);
        animdata->curvesetflags = NUANIM_RELOC(animdata->curvesetflags, address_offset);
        totncurves = animdata->_nnodes * animdata->ncurves;
        for (i = 0; i < totncurves; i++) {
            if (animdata->curveflags[i]) {
                curve = &animdata->curves[i];
                curve->data.curvedata = NUANIM_RELOC(curve->data.curvedata, address_offset);
                curve->data.curvedata->mask = NUANIM_RELOC(curve->data.curvedata->mask, address_offset);
                curve->data.curvedata->key_ixs =
                    NUANIM_RELOC(curve->data.curvedata->key_ixs, address_offset);
                curve->data.curvedata->key_array =
                    NUANIM_RELOC(curve->data.curvedata->key_array, address_offset);
            }
        }
    }
    return animdata;
}

/* Clamps a time to [1, end - 0.01] and splits it into 32-frame chunks. An end time of
 * exactly 1 pins every time to the first frame. */
// FUNCTION: BIONICLE 0x547080
void NuAnimDataCalcTime(NUANIMDATA *animdata, float time, NUANIMTIME *atime) {
    int frame;

    if (time >= animdata->time) {
        if (animdata->time == 1.0f) {
            atime->time = 1.0f;
            atime->chunk = 0;
            atime->time_byte = 0;
            atime->time_mask = 1;
            return;
        }
        atime->time = animdata->time - 0.01f;
    } else if (time < 1.0f) {
        atime->time = 1.0f;
    } else {
        atime->time = time;
    }
    atime->chunk = ((int)atime->time - 1) >> 5;
    if (atime->chunk >= animdata->nchunks) {
        atime->chunk = animdata->nchunks - 1;
    }
    atime->time_offset = atime->time - (atime->chunk << 5);
    frame = (int)NuFloor(atime->time_offset) - 1;
    atime->chunk_frame = frame;
    atime->time_byte = (unsigned char)(frame / 8);
    atime->time_mask = (unsigned char)((1 << (frame % 8 + 1)) - 1);
}

/* As NuAnimDataCalcTime; 'ANI4'/'ANI5' data only clamps the time to its frame count. */
// FUNCTION: BIONICLE 0x547170
void NuAnimData2CalcTime(NUANIMDATA2 *animdata, float time, NUANIMTIME *atime) {
    int frame;

    if (*(int *)&animdata->_endframe >= 'ANI4' && *(int *)&animdata->_endframe <= 'ANI5') {
        if (time < 1.0f) {
            atime->time = 1.0f;
        } else if (time >= (unsigned short)animdata->pad) {
            atime->time = (unsigned short)animdata->pad - 0.01f;
        } else {
            atime->time = time;
        }
        return;
    }
    if (time >= animdata->_endframe) {
        if (animdata->_endframe == 1.0f) {
            atime->time = 1.0f;
            atime->chunk = 0;
            atime->time_byte = 0;
            atime->time_mask = 1;
            return;
        }
        atime->time = animdata->_endframe - 0.01f;
    } else if (time < 1.0f) {
        atime->time = 1.0f;
    } else {
        atime->time = time;
    }
    atime->chunk = ((int)atime->time - 1) >> 5;
    if (atime->chunk >= animdata->nchunks) {
        atime->chunk = animdata->nchunks - 1;
    }
    atime->time_offset = atime->time - (atime->chunk << 5);
    frame = (int)NuFloor(atime->time_offset) - 1;
    atime->chunk_frame = frame;
    atime->time_byte = (unsigned char)(frame / 8);
    atime->time_mask = (unsigned char)((1 << (frame % 8 + 1)) - 1);
}

// FUNCTION: BIONICLE 0x548220
void NuPause(int paused) {
    nu2api_paused = paused;
}

// FUNCTION: BIONICLE 0x548230
int NuIsPaused(void) {
    return nu2api_paused;
}

/* Relocates a loaded file's data and returns it. 'ANI5' files carry a pointer block,
 * 'ANI3'/'ANI4' fix themselves up, and version 2 is relocated by the address it was
 * saved at (the header then records the file size and its new address). */
// FUNCTION: BIONICLE 0x548240
NUANIMDATA2 *NuAnimData2Fixup(int fsize, NUANIMDATAHDR **animhdr) {
    NUANIMDATAHDR *hdr;
    int Version;
    int offset;

    hdr = *animhdr;
    Version = hdr->version;
    if (hdr->address_offset == 'ANI5') {
        return NuPtrBlockFix(hdr);
    }
    if (Version == 'ANI3' || Version == 'ANI4') {
        ANI_FixUpAddrs(hdr, (int)hdr);
        return (NUANIMDATA2 *)hdr;
    }
    if (Version != 2) {
        NuError("NuAnimDataLoadBuff: Is in old format, expecting new format.");
    }
    hdr->version = fsize;
    offset = (int)*animhdr - (*animhdr)->address_offset;
    (*animhdr)->animdata = NuAnimData2FixPtrs((*animhdr)->animdata, offset, 0);
    (*animhdr)->address_offset = (int)*animhdr;
    return (*animhdr)->animdata;
}

/* Loads an animation file into buff (16-byte aligned) and fixes it up. */
// FUNCTION: BIONICLE 0x5482b0
NUANIMDATA2 *NuAnimData2LoadBuffEx(char *file, VARIPTR *buff, VARIPTR *endbuff, NUANIMDATAHDR **animhdr) {
    int fsize;
    int use_autoptr_load;

    use_autoptr_load = 0;
    buff->intaddr = (buff->intaddr + 15) & ~15;
    fsize = NuFileLoadBuffer(file, buff->voidptr, endbuff->intaddr - buff->intaddr);
    if (fsize == 0) {
        NuWarning("******** MISSING ANIMATION %s ***********\n", file);
        return NULL;
    }
    if (((NUANIMDATAHDR *)buff->voidptr)->address_offset == 'ANI5') {
        use_autoptr_load = 1;
        buff->voidptr = NuPtrBlockFix(buff->voidptr);
    }
    *animhdr = buff->voidptr;
    buff->intaddr += fsize;
    if (use_autoptr_load) {
        return (NUANIMDATA2 *)*animhdr;
    }
    return NuAnimData2Fixup(fsize, animhdr);
}

// FUNCTION: BIONICLE 0x548330
NUANIMDATA2 *NuAnimData2LoadBuff(char *file, VARIPTR *buff, VARIPTR *endbuff) {
    NUANIMDATAHDR *animhdr;

    return NuAnimData2LoadBuffEx(file, buff, endbuff, &animhdr);
}
