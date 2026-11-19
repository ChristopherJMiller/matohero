#ifndef GLUTILS_H
#define GLUTILS_H

#include "numtl.h"
#include "nutypes.h"

/* Game library helpers (gamelib/glutils.c; on PC only CreateAlphaBlendTexture is left
 * of it). */

NUMTL *CreateAlphaBlendTexture(VARIPTR *buffer, VARIPTR buffend, char *filename, int uvmode, int alpha, int pri, int zmode);

#endif
