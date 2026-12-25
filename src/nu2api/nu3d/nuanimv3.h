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
#ifdef __clang__
    /* docs/64bit.md 5: the arrays as the file holds them, offsets from the header (0 for none), so the
     * header is the file's 0x3c bytes on every target; ANI3_PTR reads one as its pointer. */
    int FrameIndexList;
    float ConstantBase;
    float ConstantScale;
    int CurveScalesMins;
    int Constants;
    int KeyTypes;
    int Keys;
    int curvesetflags;
    int TangentKeys;
#else
    FRAMEGROUPINDEX *FrameIndexList;
    float ConstantBase;
    float ConstantScale;
    ANI3_SCALEMIN *CurveScalesMins;
    unsigned short *Constants;
    unsigned short *KeyTypes;
    void *Keys;
    unsigned char *curvesetflags;
    unsigned char *TangentKeys;
#endif
};

/* An 'ANI4' header's array (field f, as type): the field itself under cl, which fixes them up in place
 * (ANI_FixUpAddrs); in the port builds the header's address plus the offset it holds, NULL for 0. */
#ifdef __clang__
#define ANI3_PTR(hdr, f, type) ((type)((hdr)->f != 0 ? (char *)(hdr) + (hdr)->f : (char *)0))
typedef char ANI3_ANIMHEADER_size_check[sizeof(struct ani3_animheader_s) == 0x3c ? 1 : -1];
#else
#define ANI3_PTR(hdr, f, type) ((hdr)->f)
#endif

#ifdef __clang__
void Ani3CheckFixUp(ANI3_ANIMHEADER *AHdr, int Offset, int *file);
#endif
int NuAnimNumNodes(NUANIMDATA2 *Anim);
float NuAnimEndFrameOld(NUANIMDATA *Anim);
float CalcValue1648(char *Keys, int ISubKey, int CurveSize, float FrameFrac, ANI3_SCALEMIN *CurveScalesMins);
extern char ForcePlayEndFrame;

void ANI_Ani3ExtractAllNodeCurves(ANI3_ANIMHEADER *AHdr, float Frame, float *Results, int NodeNum, signed char *CurveFilter);

#endif
