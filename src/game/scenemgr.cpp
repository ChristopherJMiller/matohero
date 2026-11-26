#include "scenemgr.h"
#include "DynoSDK/Engine/DynoScene.h"

/* game/SceneMgr.cpp (PS2: Bionicle.ps2/SceneMgr.cpp, PC 0x49fc30 here; the rest of it is not
 * decompiled yet). */

// FUNCTION: BIONICLE 0x49fc30
KdTerrain *SceneManager::GetTerrain() {
    return Scene->GetTerrain();
}
