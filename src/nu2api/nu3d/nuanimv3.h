#ifndef NUANIMV3_H
#define NUANIMV3_H

#include "nuanim.h"

/* 'ANI3'/'ANI4' animation files (PS2 layouts). */
typedef struct ani3_scalemin_s {
    float Scale;
    float Min;
} ANI3_SCALEMIN;

typedef struct FRAMEGROUPINDEX_s {
    float Start;
    float End;
} FRAMEGROUPINDEX;

struct ani3_animheader_s {
    unsigned int Version;
    unsigned short NumNodes;
    unsigned short NumFrames;
    unsigned short CurveGroupSize;
    unsigned short OriginalNumFrames;
    unsigned short NumCurves;
    unsigned short FirstFrame;
    unsigned char EndFrames;
    unsigned char NumShortIntegers;
    unsigned char FixedUp;
    unsigned char Unused1;
    int Unused2;
    FRAMEGROUPINDEX *FrameIndexList;
    float ConstantBase;
    float ConstantScale;
    ANI3_SCALEMIN *CurveScalesMins;
    unsigned short *Constants;
    unsigned short *KeyTypes;
    void *Keys;
    unsigned char *curvesetflags;
    unsigned char *TangentKeys;
};

int NuAnimNumNodes(NUANIMDATA2 *Anim);
float NuAnimEndFrameOld(NUANIMDATA *Anim);
float CalcValue1648(char *Keys, int ISubKey, int CurveSize, float FrameFrac, ANI3_SCALEMIN *CurveScalesMins);
extern char ForcePlayEndFrame;

void ANI_Ani3ExtractAllNodeCurves(ANI3_ANIMHEADER *AHdr, float Frame, float *Results, int NodeNum, signed char *CurveFilter);

#endif
