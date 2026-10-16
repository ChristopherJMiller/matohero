#ifndef NUANIM_H
#define NUANIM_H

#include "nutypes.h"
#include "numath.h"

/* Keyframed animation curves (PS2 layouts). */
typedef struct nuanimkey_s {
    float time;
    float dtime;
    float c;
    float d;
} NUANIMKEY;

typedef struct nuanimcurve_s {
    unsigned int mask;
    NUANIMKEY *animkeys;
    unsigned int numkeys;
    unsigned int flags;
} NUANIMCURVE;

typedef struct nuanimcurveset_s {
    int flags;
    float *constants;
    NUANIMCURVE **set;
    char ncurves;
    char pad[3];
} NUANIMCURVESET;

typedef struct nuanimdatachunk_s {
    int numnodes;
    int num_valid_animcurvesets;
    NUANIMCURVESET **animcurvesets;
    NUANIMKEY *keys;
    NUANIMCURVE *curves;
} NUANIMDATACHUNK;

typedef struct nuanimdata_s {
    float time;
    char *node_name;
    int nchunks;
    NUANIMDATACHUNK **chunks;
} NUANIMDATA;

typedef struct nuanimcurvedata_s {
    unsigned int *mask;
    unsigned short *key_ixs;
    void *key_array;
} NUANIMCURVEDATA;

typedef struct nuanimcurve2_s {
    union {
        float constant;
        NUANIMCURVEDATA *curvedata;
    } data;
} NUANIMCURVE2;

/* In 'ANI4'/'ANI5' data the first word holds the version and pad the end frame (an
 * unsigned frame count); older data keeps the end frame in _endframe. */
typedef struct nuanimdata2_s {
    float _endframe;
    short _nnodes;
    short ncurves;
    short nchunks;
    short pad;
    NUANIMCURVE2 *curves;
    char *curveflags;
    char *curvesetflags;
} NUANIMDATA2;

/* The header of an animation file. */
typedef struct NUANIMDATAHDR_s {
    int version;
    int address_offset;
    void *animdata;
} NUANIMDATAHDR;

/* A time split into 32-frame chunks: chunk_frame is the frame in the chunk, time_byte
 * and time_mask select the key bits up to it. */
typedef struct nuanimtime_s {
    float time;
    float time_offset;
    int chunk;
    unsigned int time_mask;
    unsigned int time_byte;
    unsigned int chunk_frame;
} NUANIMTIME;

void buildBitCountTable(void);
void NuAnimInit(int max_joints, VARIPTR *buff, VARIPTR buffend);
NUANIMDATA2 *NuAnimData2FixPtrs(NUANIMDATA2 *animdata, int address_offset, int RelocateFlag);
void NuAnimDataCalcTime(NUANIMDATA *animdata, float time, NUANIMTIME *atime);
void NuAnimData2CalcTime(NUANIMDATA2 *animdata, float time, NUANIMTIME *atime);
void NuPause(int paused);
int NuIsPaused(void);
NUANIMDATA2 *NuAnimData2Fixup(int fsize, NUANIMDATAHDR **animhdr);
NUANIMDATA2 *NuAnimData2LoadBuffEx(char *file, VARIPTR *buff, VARIPTR *endbuff, NUANIMDATAHDR **animhdr);
NUANIMDATA2 *NuAnimData2LoadBuff(char *file, VARIPTR *buff, VARIPTR *endbuff);

/* nuanimbuffer. ANI_FixUpAddrs fixes up an 'ANI3'/'ANI4' file in place (PS2 type
 * ANI3_ANIMHEADER). */
void NuAnimBuffInit(int njoints, VARIPTR *buff, VARIPTR buffend);
void ANI_FixUpAddrs(void *AHdr, int Offset);

#endif
