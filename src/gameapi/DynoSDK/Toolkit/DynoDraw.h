#ifndef DYNO_DYNODRAW_H
#define DYNO_DYNODRAW_H

#include "VuVec.h"

/* gameapi/DynoSDK/Toolkit/DynoDraw.cpp: debug drawing. */
void RenderSphere(VuMtx &T, float Radius, int Colour);
void RenderLine(VuVec &A, VuVec &B, int Colour);
void RenderTri(VuVec &A, VuVec &B, VuVec &C, int Colour);
void RenderBox(VuMtx &T, VuVec &Extents, int Colour);

#endif
