#include "nuanimbuffer.h"
#include "nuanimv3.h"

/* The 'ANI3'/'ANI4' animation player (PS2: nu3d/nuanimv3.c), in PC order. */

/* Holds every animation on its last frame (a debug switch). */
// GLOBAL: BIONICLE 0x348f888
char ForcePlayEndFrame;

/* Bytes per key block for keyed curve types 0-15; types 16 and up are constants. */
// GLOBAL: BIONICLE 0x5e02cc
const unsigned char KeyStructSizes[16] = {3, 4, 4, 3, 4, 3, 4, 8, 4, 0, 0, 0, 0, 0, 0, 0};

/* 'ANI4'/'ANI5' data starts with an ANI3_ANIMHEADER; older NUANIMDATA2 keeps the counts
 * in its own fields. */
// FUNCTION: BIONICLE 0x551480
int NuAnimNumNodes(NUANIMDATA2 *Anim) {
    if (*(int *)&Anim->_endframe >= 'ANI4' && *(int *)&Anim->_endframe <= 'ANI5') {
        return ((ANI3_ANIMHEADER *)Anim)->NumNodes;
    }
    return Anim->_nnodes;
}

/* The PC links NuAnimEndFrame, which has the same body, here too. */
// FUNCTION: BIONICLE 0x5514a0
float NuAnimEndFrameOld(NUANIMDATA *Anim) {
    if (*(int *)&Anim->time >= 'ANI4' && *(int *)&Anim->time <= 'ANI5') {
        return (float)((ANI3_ANIMHEADER *)Anim)->OriginalNumFrames + (float)((ANI3_ANIMHEADER *)Anim)->FirstFrame;
    }
    return Anim->time;
}

/* A value from a block of 16-bit keys with 12-bit blends packed in their top bits:
 * sub-key ISubKey interpolates between this block's key and the next (CurveSize bytes
 * on), scaled into the curve's range. */
// FUNCTION: BIONICLE 0x5514d0
float CalcValue1648(char *Keys, int ISubKey, int CurveSize, float FrameFrac, ANI3_SCALEMIN *CurveScalesMins) {
    unsigned short *K0;
    unsigned short *K1;
    float Value;
    float Blend;
    float Blend2;
    int Blend0;
    int Blend1;

    K0 = (unsigned short *)Keys;
    K1 = (unsigned short *)(Keys + CurveSize);
    Value = 0.0f;
    switch (ISubKey) {
    case 0:
        Blend0 = K0[1] & 0xfff;
        Blend1 = K0[2] & 0xfff;
        Blend = (Blend1 - Blend0) * FrameFrac + Blend0;
        Value = (K1[0] - K0[0]) * (Blend * (1.0f / 4095.0f)) + K0[0];
        Value = Value * CurveScalesMins->Scale + CurveScalesMins->Min;
        break;
    case 1:
        Blend0 = K0[2] & 0xfff;
        Blend1 = K0[3] & 0xfff;
        Blend = (Blend1 - Blend0) * FrameFrac + Blend0;
        Value = (K1[0] - K0[0]) * (Blend * (1.0f / 4095.0f)) + K0[0];
        Value = Value * CurveScalesMins->Scale + CurveScalesMins->Min;
        break;
    case 2:
        Blend0 = K0[3] & 0xfff;
        Blend1 = (K0[1] >> 12) | ((K0[2] & 0xf000) >> 8) | ((K0[3] & 0xf000) >> 4);
        Blend = (Blend1 - Blend0) * FrameFrac + Blend0;
        Value = (K1[0] - K0[0]) * (Blend * (1.0f / 4095.0f)) + K0[0];
        Value = Value * CurveScalesMins->Scale + CurveScalesMins->Min;
        break;
    case 3:
        Blend0 = (unsigned short)((K0[1] >> 12) | ((K0[2] & 0xf000) >> 8) | ((K0[3] & 0xf000) >> 4));
        Blend1 = K1[1] & 0xfff;
        Blend = (float)Blend0 * (K1[0] - K0[0]) * (1.0f / 4095.0f) + K0[0];
        Blend2 = (float)(((unsigned short *)(Keys + CurveSize * 2))[0] - K1[0]) * Blend1 * (1.0f / 4095.0f) + K1[0];
        Value = (Blend2 - Blend) * FrameFrac + Blend;
        Value = Value * CurveScalesMins->Scale + CurveScalesMins->Min;
        break;
    }
    return Value;

}

/* Evaluates every curve of node NodeNum at Frame into Results (CurveFilter, if given,
 * lists the curves wanted in order). Frame is mapped onto the stored frames; keys come
 * in blocks of four frames (CurveSize bytes per block), and each curve's key type picks
 * its decoder: 6 is an 8-bit value with 6-bit blends, 7 CalcValue1648's 16-bit values,
 * 8 an index into the short array, and 16 and up a constant. */
// FUNCTION: BIONICLE 0x5516d0
void ANI_Ani3ExtractAllNodeCurves(ANI3_ANIMHEADER *AHdr, float Frame, float *Results, int NodeNum, signed char *CurveFilter) {
    int IFrame;
    int ISubKey;
    int IKeyBlock;
    float FrameFrac;
    unsigned short *KeyTypes;
    unsigned char *Keys;
    unsigned short *Constants;
    short *ShortArray;
    unsigned char *CurveFlags;
    ANI3_SCALEMIN *CurveScalesMins;
    unsigned int CurveSize;
    unsigned short KeyType;
    int NumCurves;
    int a;
    int b;
    float numframes;

    NumCurves = AHdr->NumCurves;
    if (ForcePlayEndFrame && AHdr->EndFrames) {
        Frame = AHdr->NumFrames + AHdr->EndFrames - 4;
    } else if (AHdr->NumFrames == 1) {
        Frame = 0.0f;
    } else {
        numframes = AHdr->OriginalNumFrames - 1;
        if (numframes <= 1.1920929e-07f) {
            numframes = 1.0f;
        }
        Frame = (Frame - AHdr->FirstFrame) * (AHdr->NumFrames - 1);
        Frame /= numframes;
        if (Frame < 0.0f) {
            Frame = 0.0f;
        }
        if (Frame >= AHdr->NumFrames - 1) {
            Frame = AHdr->NumFrames - 1;
        }
    }
    IFrame = Frame;
    FrameFrac = Frame - IFrame;
    ISubKey = IFrame & 3;
    CurveSize = AHdr->CurveGroupSize;
    CurveFlags = (unsigned char *)(ANI3_PTR(AHdr, KeyTypes, unsigned short *) + AHdr->NumNodes * NumCurves);
    KeyTypes = ANI3_PTR(AHdr, KeyTypes, unsigned short *);
    CurveScalesMins = ANI3_PTR(AHdr, CurveScalesMins, ANI3_SCALEMIN *);
    ShortArray = (short *)ANI3_PTR(AHdr, Constants, unsigned short *);
    Constants = ANI3_PTR(AHdr, Constants, unsigned short *) + AHdr->NumShortIntegers - 16;
    IKeyBlock = IFrame / 4;
    Keys = (unsigned char *)ANI3_PTR(AHdr, Keys, void *) + IKeyBlock * CurveSize;
    for (a = 0; a < NodeNum; a++) {
        for (b = 0; b < NumCurves; b++) {
            KeyType = *KeyTypes++;
            CurveFlags++;
            if (KeyType < 16) {
                Keys += KeyStructSizes[KeyType];
                CurveScalesMins++;
            }
        }
    }
    for (b = 0; b < NumCurves; b++, Results++, CurveFlags++) {
        unsigned int IValue0;
        unsigned int IValue1;
        unsigned int IBlend0;
        float Value0;
        float Value1;
        float Blend;
        float FF;

        KeyType = *KeyTypes++;
        if (CurveFilter != NULL) {
            if (b != *CurveFilter) {
                switch (KeyType) {
                case 6:
                    Keys += 4;
                    CurveScalesMins++;
                    break;
                case 7:
                    Keys += 8;
                    CurveScalesMins++;
                    break;
                case 8:
                    Keys += 4;
                    break;
                }
                continue;
            }
            CurveFilter++;
        }
        if (*CurveFlags & 1) {
            FF = 0.0f;
        } else {
            FF = FrameFrac;
        }
        switch (KeyType) {
        case 6:
            IBlend0 = *(unsigned int *)Keys >> 8;
            IValue0 = *(unsigned int *)Keys & 0xff;
            IValue1 = *(unsigned int *)(Keys + CurveSize) & 0xff;
            Blend = ((IBlend0 >> (ISubKey * 6)) & 0x3f) * 0.0158730205f;
            if (ISubKey < 3) {
                Value0 = (float)IValue0;
                *Results = (((float)IValue1 - Value0) * ((((IBlend0 >> ((ISubKey + 1) * 6)) & 0x3f) * 0.0158730205f - Blend) * FF + Blend) + Value0) * CurveScalesMins->Scale + CurveScalesMins->Min;
            } else {
                Value1 = (float)IValue1;
                Value0 = (float)IValue0;
                Value0 = (Value1 - Value0) * Blend + Value0;
                *Results = (((((float)(*(unsigned int *)(Keys + CurveSize * 2) & 0xff) - Value1) * ((float)((*(unsigned int *)(Keys + CurveSize) >> 8) & 0x3f) * 0.0158730205f) + Value1) - Value0) * FF + Value0) * CurveScalesMins->Scale + CurveScalesMins->Min;
            }
            Keys += 4;
            CurveScalesMins++;
            break;
        case 7:
            *Results = CalcValue1648((char *)Keys, ISubKey, CurveSize, FF, CurveScalesMins);
            Keys += 8;
            CurveScalesMins++;
            break;
        case 8:
            *Results = ShortArray[Keys[ISubKey]];
            Keys += 4;
            break;
        default:
            *Results = Constants[KeyType] * AHdr->ConstantScale + AHdr->ConstantBase;
            break;
        }
    }
}

/* Which curve set flag bits say a joint has translation, rotation and scale curves. */
// GLOBAL: BIONICLE 0x5e02dc
static unsigned char CurveSetMask[3] = {2, 1, 8};

/* Decodes one curve of a joint at the current key block into *dst: a 6-bit blended pair of
 * 8-bit keys, or a constant. */
#define V4_JOINT_KEY6(dst) \
        IBlend0 = *(unsigned int *)Keys >> 8;                                                                      \
        IValue0 = *(unsigned int *)Keys & 0xff;                                                                    \
        IValue1 = *(unsigned int *)(Keys + CurveSize) & 0xff;                                                      \
        Blend = ((IBlend0 >> (ISubKey * 6)) & 0x3f) * 0.0158730205f;                                               \
        if (ISubKey < 3) {                                                                                         \
            Value0 = (float)IValue0;                                                                               \
            *(dst) = (((float)IValue1 - Value0) *                                                                  \
                          ((((IBlend0 >> ((ISubKey + 1) * 6)) & 0x3f) * 0.0158730205f - Blend) * FrameFrac + Blend) + \
                      Value0) *                                                                                    \
                         CurveScalesMins->Scale +                                                                  \
                     CurveScalesMins->Min;                                                                         \
        } else {                                                                                                   \
            Value1 = (float)IValue1;                                                                               \
            Value0 = (float)IValue0;                                                                               \
            Value0 = (Value1 - Value0) * Blend + Value0;                                                           \
            *(dst) = (((((float)(*(unsigned int *)(Keys + CurveSize * 2) & 0xff) - Value1) *                       \
                            ((float)((*(unsigned int *)(Keys + CurveSize) >> 8) & 0x3f) * 0.0158730205f) +         \
                        Value1) -                                                                                   \
                       Value0) *                                                                                    \
                          FrameFrac +                                                                               \
                      Value0) *                                                                                     \
                         CurveScalesMins->Scale +                                                                   \
                     CurveScalesMins->Min;                                                                          \
        }                                                                                                          \
        Keys += 4;                                                                                                 \
        CurveScalesMins++;

#define V4_JOINT_CURVE(dst, kt)                                                                                    \
    if ((kt) == 6) {                                                                                               \
        V4_JOINT_KEY6(dst)                                                                                         \
    } else {                                                                                                       \
        *(dst) = Constants[kt] * AHdr->ConstantScale + AHdr->ConstantBase;                                         \
    }

/* The same with the constant first (ANI_SimpleAni3PlayerV4Joint). */
#define V4_JOINT_CURVE_C(dst, kt)                                                                                  \
    if ((kt) != 6) {                                                                                               \
        *(dst) = Constants[kt] * AHdr->ConstantScale + AHdr->ConstantBase;                                         \
    } else {                                                                                                       \
        V4_JOINT_KEY6(dst)                                                                                         \
    }

/* Plays an animation's joints (StartJoint on, NumJoints of them) at Frame into AnimBuf: for
 * each joint with translation, rotation or scale curves, its three curves of each. */
// FUNCTION: BIONICLE 0x551ab0
int ANI_SimpleAni3PlayerV4Joint(ANI3_ANIMHEADER *AHdr, float Frame, NUANIMBUFF *AnimBuf, int NumJoints, int StartJoint) {
    int ISubKey;
    unsigned char *curvesetflagsEND;
    int IFrame;
    float FrameFrac;
    float *Results;
    unsigned short *KeyTypes;
    unsigned char *Keys;
    unsigned short *Constants;
    ANI3_SCALEMIN *CurveScalesMins;
    unsigned int CurveSize;
    int TriXYZ;
    unsigned char *curvesetflags;
    char *DestCurveSetFlags;
    unsigned char CurveSetFlag;
    unsigned short KeyType;
    unsigned short KT;
    int K;
    int NJ;
    unsigned int IValue0;
    unsigned int IValue1;
    unsigned int IBlend0;
    float Value0;
    float Blend;
    float Value1;

    curvesetflags = ANI3_PTR(AHdr, curvesetflags, unsigned char *);
    if (AHdr->NumFrames == 1) {
        Frame = 0.0f;
    } else {
        Frame = (Frame - AHdr->FirstFrame) * (AHdr->NumFrames - 1) / (AHdr->OriginalNumFrames - 1);
        if (Frame < 0.0f) {
            Frame = 0.0f;
        }
        if (Frame >= AHdr->NumFrames - 1) {
            Frame = AHdr->NumFrames - 1;
        }
    }
    Results = (float *)AnimBuf->joints;
    IFrame = Frame;
    CurveSize = AHdr->CurveGroupSize;
    KeyTypes = ANI3_PTR(AHdr, KeyTypes, unsigned short *);
    CurveScalesMins = ANI3_PTR(AHdr, CurveScalesMins, ANI3_SCALEMIN *);
    Constants = ANI3_PTR(AHdr, Constants, unsigned short *) - 16;
    FrameFrac = Frame - IFrame;
    ISubKey = IFrame & 3;
    Keys = (unsigned char *)ANI3_PTR(AHdr, Keys, void *) + IFrame / 4 * CurveSize;
    NJ = NumJoints;
    if (AHdr->NumNodes < NJ) {
        NJ = AHdr->NumNodes;
    }
    curvesetflagsEND = curvesetflags + StartJoint;
    DestCurveSetFlags = AnimBuf->CurveSetFlags + StartJoint;
    for (; curvesetflags < curvesetflagsEND; curvesetflags++) {
        TriXYZ = 0;
        CurveSetFlag = *curvesetflags;
        do {
            if ((CurveSetMask[TriXYZ] & CurveSetFlag) == 0) {
                Results += 3;
                KeyTypes += 3;
            } else {
                KeyType = *KeyTypes++;
                if (KeyType < 16) {
                    Keys += 4;
                    CurveScalesMins++;
                }
                KeyType = *KeyTypes++;
                if (KeyType < 16) {
                    Keys += 4;
                    CurveScalesMins++;
                }
                KeyType = *KeyTypes++;
                if (KeyType < 16) {
                    Keys += 4;
                    CurveScalesMins++;
                }
                Results += 3;
            }
            TriXYZ++;
        } while (TriXYZ < 3);
    }
    curvesetflagsEND += NJ;
    for (; curvesetflags < curvesetflagsEND; curvesetflags++) {
        CurveSetFlag = *curvesetflags;
        *DestCurveSetFlags = CurveSetFlag;
        DestCurveSetFlags++;
        for (TriXYZ = 0; TriXYZ < 3; TriXYZ++) {
            if ((CurveSetMask[TriXYZ] & CurveSetFlag) == 0) {
                if (TriXYZ != 2) {
                    Results[2] = 0.0f;
                    Results[1] = 0.0f;
                    Results[0] = 0.0f;
                } else {
                    Results[2] = 1.0f;
                    Results[1] = 1.0f;
                    Results[0] = 1.0f;
                }
                Results = Results + 3;
                KeyTypes += 3;
            } else {
                KT = *KeyTypes++;
                K = KT;
                V4_JOINT_CURVE_C(Results, K)
                Results++;
                KT = *KeyTypes++;
                K = KT;
                V4_JOINT_CURVE_C(Results, K)
                Results++;
                KT = *KeyTypes++;
                K = KT;
                V4_JOINT_CURVE_C(Results, K)
                Results++;
            }
        }
    }
    return 0;
}

/* Blends an animation's joints into AnimBuf: each curve moves the value already there by
 * ABlend of the way to the new one (rotations the short way round), scales and missing
 * curves too. Trans1, if given and StartJoint is 0, gets the first joint's translation
 * (with z negated). Like ANI_SimpleAni3PlayerV4Joint otherwise. */
// FUNCTION: BIONICLE 0x552180
int ANI_SimpleAni3PlayerV4Joint_Blend(ANI3_ANIMHEADER *AHdr, float Frame, NUANIMBUFF *AnimBuf, float ABlend, int NumJoints, int StartJoint, NUVEC *Trans1) {
    float FrameFrac;
    float Dif;
    char *DestCurveSetFlags;
    int IFrame;
    int ISubKey;
    float *Results;
    unsigned short *KeyTypes;
    unsigned char *Keys;
    unsigned short *Constants;
    unsigned int CurveSize;
    ANI3_SCALEMIN *CurveScalesMins;
    int TriXYZ;
    int j;
    unsigned char *curvesetflags;
    unsigned char *curvesetflagsEND;
    char CurveSetFlag;
    unsigned int KeyType;
    unsigned int IValue1;
    unsigned int IValue0;
    unsigned int IBlend0;
    float Value0;
    float Value1;
    float Blend;
    float Result;
    float InvBlend;

    InvBlend = 1.0f - ABlend;
    curvesetflags = ANI3_PTR(AHdr, curvesetflags, unsigned char *);
    Frame = (Frame - AHdr->FirstFrame) * (AHdr->NumFrames - 1) / (AHdr->OriginalNumFrames - 1);
    if (Frame < 0.0f) {
        Frame = 0.0f;
    }
    if (Frame >= AHdr->NumFrames) {
        Frame = AHdr->NumFrames - 1;
    }
    Results = (float *)AnimBuf->joints;
    IFrame = Frame;
    CurveScalesMins = ANI3_PTR(AHdr, CurveScalesMins, ANI3_SCALEMIN *);
    Constants = ANI3_PTR(AHdr, Constants, unsigned short *) - 16;
    FrameFrac = Frame - IFrame;
    KeyTypes = ANI3_PTR(AHdr, KeyTypes, unsigned short *);
    ISubKey = IFrame & 3;
    CurveSize = AHdr->CurveGroupSize;
    Keys = (unsigned char *)ANI3_PTR(AHdr, Keys, void *) + IFrame / 4 * CurveSize;
    if (AHdr->NumNodes < NumJoints) {
        NumJoints = AHdr->NumNodes;
    }
    curvesetflagsEND = curvesetflags + StartJoint;
    DestCurveSetFlags = AnimBuf->CurveSetFlags + StartJoint;
    if (StartJoint != 0) {
        Trans1 = NULL;
    }
    for (; curvesetflagsEND > curvesetflags; curvesetflags++) {
        TriXYZ = 0;
        do {
            if ((CurveSetMask[TriXYZ] & *curvesetflags) == 0) {
                Results = Results + 3;
                KeyTypes += 3;
            } else {
                KeyType = *KeyTypes++;
                if (KeyType < 16) {
                    Keys += KeyStructSizes[KeyType];
                    CurveScalesMins++;
                }
                KeyType = *KeyTypes++;
                if (KeyType < 16) {
                    Keys += KeyStructSizes[KeyType];
                    CurveScalesMins++;
                }
                KeyType = *KeyTypes++;
                if (KeyType < 16) {
                    Keys += KeyStructSizes[KeyType];
                    CurveScalesMins++;
                }
                Results += 3;
            }
            TriXYZ++;
        } while (3 > TriXYZ);
    }
    curvesetflagsEND += NumJoints;
    for (; curvesetflags < curvesetflagsEND; curvesetflags++) {
        CurveSetFlag = *curvesetflags;
        *DestCurveSetFlags |= CurveSetFlag;
        DestCurveSetFlags++;
        for (TriXYZ = 0; 3 > TriXYZ; TriXYZ++) {
            if ((CurveSetMask[TriXYZ] & CurveSetFlag) == 0) {
                if (TriXYZ != 2) {
                    Results[0] = Results[0] * InvBlend;
                    Results[1] = InvBlend * Results[1];
                    Results[2] = InvBlend * Results[2];
                    if (Trans1 != NULL) {
                        Trans1->z = 0.0f;
                        Trans1->y = 0.0f;
                        Trans1->x = 0.0f;
                        Trans1 = NULL;
                        Results += 3;
                        KeyTypes += 3;
                        continue;
                    }
                } else {
                    Results[0] = ABlend + InvBlend * Results[0];
                    Results[1] = InvBlend * Results[1] + ABlend;
                    Results[2] = ABlend + Results[2] * InvBlend;
                }
            } else {
                for (j = 0; j < 3; j++) {
                    V4_JOINT_CURVE_C((&Result), *KeyTypes)
                    KeyTypes++;
                    Dif = Result - *Results;
                    if (TriXYZ == 1 && (Dif > 3.14159274f || Dif < -3.14159274f)) {
                        int v;

                        v = (int)(10430.3779f * Dif) & 0xffff;
                        if (v >= 0x8000) {
                            v -= 0x10000;
                        }
                        Dif = v * 9.58738019e-05f;
                    }
                    if (Trans1 != NULL) {
                        if (j == 0) {
                            Trans1->x = Result;
                        } else if (j == 1) {
                            Trans1->y = Result;
                        } else {
                            Trans1->z = -Result;
                            Trans1 = NULL;
                        }
                    }
                    *Results += Dif * ABlend;
                    Results++;
                }
                continue;
            }
            Results = Results + 3;
            KeyTypes += 3;
        }
    }
    return 0;
}

/* Relocates an 'ANI4' header's arrays by Offset. An 'ANI3' file is a NUANIMDATAHDR
 * over NUANIMDATA2: its data moves by where it was saved, and the curve pointer is
 * advanced in curves rather than bytes. */
// FUNCTION: BIONICLE 0x552660
void ANI_FixUpAddrs(ANI3_ANIMHEADER *AHdr, int Offset) {
    if (AHdr->Version == 'ANI4') {
#ifdef __clang__
        /* The port builds keep the arrays' fields offsets from the header (ANI3_PTR, docs/64bit.md 5): a
         * header fixed against its own address (an .an3, a scene's anims) stays as the file has it; one
         * fixed against another base (a cutscene's, Offset its delta) is made relative to itself. */
        int rel = Offset - (int)(bh_intptr_t)AHdr;
        int file[6];

        file[0] = AHdr->Constants;
        file[1] = AHdr->CurveScalesMins;
        file[2] = AHdr->Keys;
        file[3] = AHdr->KeyTypes;
        file[4] = AHdr->curvesetflags;
        file[5] = AHdr->TangentKeys;
        if (AHdr->Constants != 0) {
            AHdr->Constants += rel;
        }
        if (AHdr->CurveScalesMins != 0) {
            AHdr->CurveScalesMins += rel;
        }
        if (AHdr->Keys != 0) {
            AHdr->Keys += rel;
        }
        if (AHdr->KeyTypes != 0) {
            AHdr->KeyTypes += rel;
        }
        if (AHdr->curvesetflags != 0) {
            AHdr->curvesetflags += rel;
        }
        if (AHdr->TangentKeys != 0) {
            AHdr->TangentKeys += rel;
        }
        Ani3CheckFixUp(AHdr, Offset, file);
#else
        if (AHdr->Constants != NULL) {
            AHdr->Constants = (unsigned short *)((int)AHdr->Constants + Offset);
        }
        if (AHdr->CurveScalesMins != NULL) {
            AHdr->CurveScalesMins = (ANI3_SCALEMIN *)((int)AHdr->CurveScalesMins + Offset);
        }
        if (AHdr->Keys != NULL) {
            AHdr->Keys = (void *)((int)AHdr->Keys + Offset);
        }
        if (AHdr->KeyTypes != NULL) {
            AHdr->KeyTypes = (unsigned short *)((int)AHdr->KeyTypes + Offset);
        }
        if (AHdr->curvesetflags != NULL) {
            AHdr->curvesetflags = (unsigned char *)((int)AHdr->curvesetflags + Offset);
        }
        if (AHdr->TangentKeys != NULL) {
            AHdr->TangentKeys = (unsigned char *)((int)AHdr->TangentKeys + Offset);
        }
#endif
    } else if (AHdr->Version == 'ANI3') {
        NUANIMDATA2 *animdata;

        Offset = (int)(bh_intptr_t)AHdr - ((NUANIMDATAHDR *)AHdr)->address_offset;
        ((NUANIMDATAHDR *)AHdr)->animdata = (void *)((bh_intptr_t)((NUANIMDATAHDR *)AHdr)->animdata + Offset);
        animdata = ((NUANIMDATAHDR *)AHdr)->animdata;
        animdata->curveflags = animdata->curveflags + Offset;
        animdata->curves = animdata->curves + Offset;
        animdata->curvesetflags = animdata->curvesetflags + Offset;
    }

}

#ifdef __clang__
/* BH_DAT_CHECK=FILE (docs/64bit.md 5): each 'ANI4' header fixed up, its numbers and its arrays' offsets from
 * the header appended to FILE ("file": as the file holds them; "rebased": against a cutscene's base), and on
 * i686 each array's pointer as ANI3_PTR gives it against the original's in-place fix-up (the file's value
 * plus Offset, NULL kept). */
#include <stdio.h>
#include <stdlib.h>

void Ani3CheckFixUp(ANI3_ANIMHEADER *AHdr, int Offset, int *file) {
    const char *out = getenv("BH_DAT_CHECK");
    void *conv[6];
    FILE *f;
    int bad = 0;
    int i;

    if (out == NULL || *out == '\0' || (f = fopen(out, "a")) == NULL) {
        return;
    }
    conv[0] = ANI3_PTR(AHdr, Constants, void *);
    conv[1] = ANI3_PTR(AHdr, CurveScalesMins, void *);
    conv[2] = ANI3_PTR(AHdr, Keys, void *);
    conv[3] = ANI3_PTR(AHdr, KeyTypes, void *);
    conv[4] = ANI3_PTR(AHdr, curvesetflags, void *);
    conv[5] = ANI3_PTR(AHdr, TangentKeys, void *);
    for (i = 0; i < 6; i++) {
        if (sizeof(void *) == 4 &&
            conv[i] != (void *)(bh_uintptr_t)(file[i] != 0 ? (unsigned int)file[i] + (unsigned int)Offset : 0u)) {
            bad++;
        }
    }
    fprintf(f, "A %s nodes %u frames %u group %u original %u curves %u first %u end %u shorts %u: constants %#x scales %#x "
            "keys %#x keytypes %#x setflags %#x tangents %#x; %s\n", Offset == (int)(bh_intptr_t)AHdr ? "file" : "rebased",
            AHdr->NumNodes, AHdr->NumFrames, AHdr->CurveGroupSize, AHdr->OriginalNumFrames, AHdr->NumCurves,
            AHdr->FirstFrame, AHdr->EndFrames, AHdr->NumShortIntegers, AHdr->Constants, AHdr->CurveScalesMins, AHdr->Keys,
            AHdr->KeyTypes, AHdr->curvesetflags, AHdr->TangentKeys, bad == 0 ? "OK" : "FAIL");
    fclose(f);
}
#endif
