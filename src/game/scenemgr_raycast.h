#ifndef SCENEMGR_RAYCAST_H
#define SCENEMGR_RAYCAST_H

#include "scenemgr.h"
#include "Engine/DynoScene.h"
#include "Geoms/Geom.h"

/* SceneManager::RayCast, the original's COMDAT at 0x405840. A caller that includes this header sees its
 * body, which gives an address-taken float passed as Tofi the shared slot of the original (S4: the
 * compiler has seen the callee, ProcessAutoLook) and lets MSVC inline it as the original did. Only the
 * files whose functions match with the body visible include it; the others call the COMDAT. */
// FUNCTION: BIONICLE 0x405840
inline Geom *SceneManager::RayCast(VuVec &Origin, VuVec &Dir, float &Tofi, int Flags, RayResult *Result) {
    RayResult tmp;
    DynoRay ray;

    if (Result == NULL) {
        Result = &tmp;
    }
    ray.Origin = Origin;
    ray.Normal = Dir;
    ray.Length = Tofi;
    ray.MinTime = 0.0f;
    ray.MaxTime = ray.Length;
    Geom *g = Scene->RayCast(ray, *Result, (RayFlags)0, (unsigned short)Flags);
    Tofi = Result->Tofi;
    return g;
}


#endif
