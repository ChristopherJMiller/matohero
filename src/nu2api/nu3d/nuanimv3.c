#include "nuanimv3.h"

/* The 'ANI3'/'ANI4' animation player (PS2: nu3d/nuanimv3.c), in PC order. */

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
