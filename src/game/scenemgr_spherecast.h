#ifndef SCENEMGR_SPHERECAST_H
#define SCENEMGR_SPHERECAST_H

#include "scenemgr.h"
#include "Engine/DynoScene.h"
#include "Geoms/Geom.h"

/* SceneManager::SphereCast (YScale overload), the original's COMDAT at 0x4029d0: it sits among camera.cpp's
 * functions (0x402950 VuMtx::SetTrans, 0x402a90 ~BaseCamera), not among SceneMgr's, so it was an inline body
 * whose first user was camera.cpp. A caller that includes this header sees its body (S4). */
// FUNCTION: BIONICLE 0x4029d0
inline Geom *SceneManager::SphereCast(VuVec &Origin, VuVec &Dir, float Radius, float YScale, float &Tofi, RayResult *Result) {
    DynoRay Ray;
    RayResult Local;

    if (Result == NULL) {
        Result = &Local;
    }
    Ray.Origin = Origin;
    Ray.Length = Tofi;
    Ray.Normal = Dir;
    Ray.MinTime = 0.0f;
    Ray.MaxTime = Ray.Length;
    Ray.Radius = Radius;
    Ray.YScale = YScale;
    Geom *C = Scene->BionicleCast(Ray, *Result, RAY_PENDEPTH, 0xffff);
    if (Result->Tofi < 0.0f) {
        Result->Tofi = 0.0f;
    }
    Tofi = Result->Tofi;
    return C;
}

#endif
