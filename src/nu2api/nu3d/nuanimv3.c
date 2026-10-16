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
    IKeyBlock = IFrame / 4;
    FrameFrac = Frame - IFrame;
    ISubKey = IFrame & 3;
    CurveSize = AHdr->CurveGroupSize;
    ShortArray = (short *)AHdr->Constants;
    KeyTypes = AHdr->KeyTypes;
    CurveFlags = (unsigned char *)(KeyTypes + AHdr->NumNodes * NumCurves);
    Constants = AHdr->Constants + AHdr->NumShortIntegers - 16;
    CurveScalesMins = AHdr->CurveScalesMins;
    Keys = (unsigned char *)AHdr->Keys + IKeyBlock * CurveSize;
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
            IValue0 = *(unsigned int *)Keys & 0xff;
            IBlend0 = (*(unsigned int *)Keys >> 8 >> (ISubKey * 6)) & 0x3f;
            IValue1 = *(unsigned int *)(Keys + CurveSize) & 0xff;
            Blend = IBlend0 * 0.0158730205f;
            if (ISubKey < 3) {
                Blend = (((*(unsigned int *)Keys >> 8 >> ((ISubKey + 1) * 6)) & 0x3f) * 0.0158730205f - Blend) * FF + Blend;
                *Results = (((float)IValue1 - (float)IValue0) * Blend + (float)IValue0) * CurveScalesMins->Scale + CurveScalesMins->Min;
            } else {
                Value0 = ((float)IValue1 - (float)IValue0) * Blend + (float)IValue0;
                Value1 = ((float)(*(unsigned int *)(Keys + CurveSize * 2) & 0xff) - (float)IValue1) * (((*(unsigned int *)(Keys + CurveSize) >> 8) & 0x3f) * 0.0158730205f) + (float)IValue1;
                *Results = ((Value1 - Value0) * FF + Value0) * CurveScalesMins->Scale + CurveScalesMins->Min;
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

/* Relocates an 'ANI4' header's arrays by Offset. An 'ANI3' file is a NUANIMDATAHDR
 * over NUANIMDATA2: its data moves by where it was saved, and the curve pointer is
 * advanced in curves rather than bytes. */
// FUNCTION: BIONICLE 0x552660
void ANI_FixUpAddrs(ANI3_ANIMHEADER *AHdr, int Offset) {
    if (AHdr->Version == 'ANI4') {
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
    } else if (AHdr->Version == 'ANI3') {
        NUANIMDATA2 *animdata;

        Offset = (int)AHdr - ((NUANIMDATAHDR *)AHdr)->address_offset;
        ((NUANIMDATAHDR *)AHdr)->animdata = (void *)((int)((NUANIMDATAHDR *)AHdr)->animdata + Offset);
        animdata = ((NUANIMDATAHDR *)AHdr)->animdata;
        animdata->curveflags = animdata->curveflags + Offset;
        animdata->curves = animdata->curves + Offset;
        animdata->curvesetflags = animdata->curvesetflags + Offset;
    }

}
