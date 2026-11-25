#ifndef SCENEMGR_H
#define SCENEMGR_H

#include "DynoSDK/VuVec.h"

/* game/SceneMgr.cpp (PS2: Bionicle.ps2/SceneMgr.cpp): the scene manager (global SceneMgr,
 * 0x69a838). Only the members other game files call are declared so far. */
struct TargetInfo;

struct SceneManager {
    void AddShockWave(char *name, VuVec &Pos, TargetInfo *Owner, int DamageFlags);
};

extern SceneManager *SceneMgr;

#endif
