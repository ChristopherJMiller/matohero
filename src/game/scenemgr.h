#ifndef SCENEMGR_H
#define SCENEMGR_H

#include "DynoSDK/VuVec.h"

/* game/SceneMgr.cpp (PS2: Bionicle.ps2/SceneMgr.cpp): the scene manager (global SceneMgr,
 * 0x69a838). Only the members other game files call are declared so far (pickup.cpp and
 * terrchar.cpp still have local views: fold them in). The PS2's static lookups are members
 * on the PC, called through the instance pointer. */
struct TargetInfo;
struct RayResult;
struct Geom;
struct DynoScene;
struct KdTerrain;

struct SceneManager {
    char pad_00[0x8];
    /* 0x08 */ DynoScene *Scene;
    void AddShockWave(char *name, VuVec &Pos, TargetInfo *Owner, int DamageFlags);
    void AddTremor(float strength, float inner, float outer, VuVec &Pos);
    void AddShockWave(int Id, VuVec &Pos, TargetInfo *Owner, int DamageFlags);
    int GetShockWaveId(char *Name);
    KdTerrain *GetTerrain();
    Geom *SphereCast(VuVec &Origin, VuVec &Dir, float Radius, float YScale, float &Tofi, RayResult *Result);
    Geom *RayCast(VuVec &Origin, VuVec &Dir, float &Tofi, int Flags, RayResult *Result);
};

extern SceneManager *SceneMgr;

/* The effects manager and its beams are in effectsmgr.h. */
#include "effectsmgr.h"

#endif
