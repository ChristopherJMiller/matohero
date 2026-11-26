#ifndef EDMAIN_H
#define EDMAIN_H

#include "numath.h"
#include "nucamera.h"

#include "nupad.h"

/* gameapi/edtools/edmain.c: the editor shell (the EDREG registration type is in edui.h). */
void edmainSetCamera(NUMTX *mtx);
NUCAMERA *edmainGetCamera(void);
void edmainExtCamera(NUCAMERA *cam);
void edmainClose(void);
int edmainProcess(float frametime, NUPAD *ctlpad);
void edmainRender(void);

#endif
