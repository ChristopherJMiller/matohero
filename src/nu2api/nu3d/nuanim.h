#ifndef NUANIM_H
#define NUANIM_H

#include "nutypes.h"
#include "numath.h"
#include "nurndr.h"

/* A joint of a hierarchical object (PS2 layout). Flag 8: has a locator offset. */
typedef struct nujointdata_s {
    NUMTX orient;
    NUVEC locator_offset;
    char *name;
    unsigned char parent_ix;
    char flags;
    char pad[14];
} NUJOINTDATA;

/* Procedural offsets added to a joint's animation, with rotation limits. */
struct nujointanim_s {
    float rx;
    float ry;
    float rz;
    float tx;
    float ty;
    float tz;
    float sx;
    float sy;
    float sz;
    short max_rx;
    short max_ry;
    short max_rz;
    short min_rx;
    short min_ry;
    short min_rz;
    unsigned char joint_id;
    unsigned char flags;
    unsigned char pad[2];
};

enum {
    NUJOINTANIM_ROTATE = 1,
    NUJOINTANIM_TRANSLATE = 2,
    NUJOINTANIM_SCALE = 4,
    NUJOINTANIM_APPLY_X_ROTATE_LIMITS = 8,
    NUJOINTANIM_APPLY_Y_ROTATE_LIMITS = 16,
    NUJOINTANIM_APPLY_Z_ROTATE_LIMITS = 32
};

typedef enum NUANIMKEYTYPES_e {
    NUANIMKEYTYPE_NONE = 0,
    NUANIMKEYTYPE_BIG = 1,
    NUANIMKEYTYPE_SMALL = 2,
    NUANIMKEYTYPE_INTEGER = 3,
    NUANIMKEYTYPE_BOOLEAN = 4,
    NUANIMKEYTYPE_INTERMEDIATE = 5,
    NUANIMKEYTYPE_INTERMEDIATE_TIMESCALE = 6
} NUANIMKEYTYPES;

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

/* Packed key formats for NUANIMCURVE2 data. */
typedef struct NUANIMKEYBIG_s {
    float time;
    float dtime;
    float val;
    float grad;
} NUANIMKEYBIG;

typedef struct NUANIMKEYSMALL_s {
    short val;
    char grad;
    unsigned char time;
} NUANIMKEYSMALL;

typedef struct NUANIMKEYINTERMEDIATE_s {
    short val;
    char grad;
    unsigned short time;
} NUANIMKEYINTERMEDIATE;

typedef struct NUANIMKEYINTEGER_s {
    float val;
    float time;
} NUANIMKEYINTEGER;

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
#ifdef __clang__
/* The port builds' version 2 animations are converted (nuanim.c, docs/64bit.md 5): where NuAnimData2FixPtrs puts
 * them until NuAnimData2ConvertEnd (buff NULL: the heap), and the file they are checked in (BH_DAT_CHECK). */
void NuAnimData2ConvertBegin(VARIPTR *buff, VARIPTR *end, const void *file, int fsize, const char *name);
void NuAnimData2ConvertEnd(void);
/* NuAnimData2FixPtrs (RelocateFlag 0) for animdata already moved to where it is, its version 2 pointers delta from
 * the exporter's (a delta that need not fit an int: port/loaders/cutscene.c). */
NUANIMDATA2 *NuAnimData2FixPtrsDelta(void *animdata, bh_intptr_t delta, const char *name);
#endif
void NuAnimDataCalcTime(NUANIMDATA *animdata, float time, NUANIMTIME *atime);
void NuAnimData2CalcTime(NUANIMDATA2 *animdata, float time, NUANIMTIME *atime);
float NuAnimCurveCalcVal2(NUANIMCURVE *animcurve, NUANIMTIME *atime);
float NuAnimCurve2CalcValEx(NUANIMCURVE2 *animcurve, NUANIMTIME *atime, NUANIMKEYTYPES keytype);
void NuAnimCurve2SetApplyToJointTransLoc(NUANIMCURVE2 *animcurveset, char *curveflags, char curvesetflags,
                                         NUANIMTIME *atime, NUJOINTDATA *jointdata, NUVEC *scale,
                                         NUVEC *parentscale, NUMTX *T, NUJOINTANIM *offset, NUVEC *trans1,
                                         NUVEC *loc_off);
void NuAnimCurve2SetApplyToJoint(NUANIMCURVE2 *animcurveset, char *curveflags, char curvesetflags,
                                 NUANIMTIME *atime, NUJOINTDATA *jointdata, NUVEC *scale, NUVEC *parentscale,
                                 NUMTX *T, NUJOINTANIM *offset);
void NuAnimCurveSetApplyToMatrix(NUANIMCURVESET *animcurveset, NUANIMTIME *atime, NUMTX *T);
void NuAnimCurve2SetApplyToMatrix(NUANIMCURVE2 *animcurveset, char *curveflags, char curvesetflags,
                                  NUANIMTIME *atime, NUMTX *T);
void NuPause(int paused);
int NuIsPaused(void);
NUANIMDATA2 *NuAnimData2Fixup(int fsize, NUANIMDATAHDR **animhdr);
NUANIMDATA2 *NuAnimData2LoadBuffEx(char *file, VARIPTR *buff, VARIPTR *endbuff, NUANIMDATAHDR **animhdr);
NUANIMDATA2 *NuAnimData2LoadBuff(char *file, VARIPTR *buff, VARIPTR *endbuff);

/* nuanimbuffer */
void NuAnimBuffInit(int njoints, VARIPTR *buff, VARIPTR buffend);

/* nuanimv3: fixes up an 'ANI3'/'ANI4' file in place. */
typedef struct ani3_animheader_s ANI3_ANIMHEADER;
void ANI_FixUpAddrs(ANI3_ANIMHEADER *AHdr, int Offset);

/* nuanimbuffer.c */
void NuAnimData2CalcMatrix(NUANIMDATA *animdata, int NodeNum, float current_frame, NUMTX *Mat);

#endif
