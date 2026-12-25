#ifndef TERRCHAR_H
#define TERRCHAR_H

extern "C" {
#include "nutypes.h"
}
#include "DynoSDK/VuVec.h"

/* game/terrchar.cpp (PS2: Bionicle.ps2/terrchar.cpp): the terrain character, a creature's
 * body for walking on the level's terrain (a Dyno ellipsoid plus a stack of terrain
 * casts). Names are the PS2's; the PC layout is the same (offsets from types.h), with only
 * the fields terrchar.cpp touches spelled out. */

struct RigidBody;
/* FPSPlayer: partial, in gamesys.h. */
#include "gamesys.h"
struct Creature;
struct COLLSPLINE;

#include "terrchartype.h"

void ClearTerrColliders();
void AddTerrSegmentsFromSpline(COLLSPLINE *Spline, VuVec *Min, VuVec *Max);
int CollideTerrSegmentCache(VuVec *Pos, VuVec *Move, VuVec *EdgeNormals, float *EdgeHitTimers, FPSPlayer *Player);

#endif
