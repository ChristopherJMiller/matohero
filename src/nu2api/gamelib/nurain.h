#ifndef NURAIN_H
#define NURAIN_H

#include "numath.h"

/* Rain (gamelib/ps2/nurain.c on PS2): drops emitted as particles of the "DAVE_RAIN"
 * debris effect around the camera, more of them the heavier NuRainFall (0 to 1). The
 * PS2 also draws its own drops; on PC the debris system draws them. Names are the
 * PS2's. */

extern int NuRainKey;
extern int testrain;
extern NUMTX NuRainOld;
extern float NuRainFall;
extern int NuCamAngx;
extern int NuCamAngy;
extern int NuCamAngxEx;
extern int NuRainTwist;
extern int NuRainWob;
extern int NuRainInactive;

void NuRainProcess(int paused);
void NuRainSetFall(float fall);

#endif
