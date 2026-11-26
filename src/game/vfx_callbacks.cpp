#include "scenemgr.h"
#include "gui/guimaker/guimaker.h"

extern "C" {
#include "nuvec.h"
#include "nucamera.h"
}

/* game/vfx_callbacks.cpp (PS2: Bionicle.ps2/vfx_callbacks.cpp, PC 0x4ad7a0-0x4ad8c0): the game
 * functions the effects editor can pick for an effect's key. */

extern NUCAMERA global_camera;

typedef void vfxgamefunc();

struct CALLBACK_MAP {
    char *name;
    vfxgamefunc *fn;
};

// FUNCTION: BIONICLE 0x4ad7a0
void fnShockwave(VuMtx *mtx) {
    SceneMgr->AddShockWave(0, *(VuVec *)&mtx->m[3], NULL, 0);
}

// FUNCTION: BIONICLE 0x4ad7c0
void fnFlashScreen(VuMtx *mtx) {
    VuVec look;
    VuVec campos;

    if (theGuiMaker != NULL && mtx != NULL) {
        look.x = global_camera.mtx._20;
        look.y = global_camera.mtx._21;
        look.z = global_camera.mtx._22;
        campos.x = global_camera.mtx._30;
        campos.y = global_camera.mtx._31;
        campos.z = global_camera.mtx._32;
        campos.w = 1.0f;
        VuVec v = ((VuVec *)&mtx->m[3])->operator-(campos);
        NuVecNorm((NUVEC *)&v, (NUVEC *)&v);
        v.w = 1.0f;
        if (v.z * look.z + v.y * look.y + v.x * look.x > 0.70710677f) {
            theGuiMaker->FlashScreen();
        }
    }
}

// FUNCTION: BIONICLE 0x4ad890
void fnTremor(VuMtx *mtx) {
    if (SceneMgr != NULL) {
        SceneMgr->AddTremor(1.0f, 5.0f, 50.0f, *(VuVec *)&mtx->m[3]);
    }
}

// GLOBAL: BIONICLE 0x607860
CALLBACK_MAP callback_list[4] = {
    {"Shockwave", (vfxgamefunc *)fnShockwave},
    // STRING: BIONICLE 0x5d8c04
    {"FlashScreen", (vfxgamefunc *)fnFlashScreen},
    // STRING: BIONICLE 0x5d8bfc
    {"Tremor", (vfxgamefunc *)fnTremor},
    {0, 0},
};

// FUNCTION: BIONICLE 0x4ad8c0
int fnGetNumGameFuncs() {
    int count;

    count = 0;
    while (callback_list[count].name != NULL) {
        count++;
    }
    return count;
}
