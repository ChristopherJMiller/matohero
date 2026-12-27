#ifndef CAMERA_H
#define CAMERA_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nucamera.h"
#include "nuvport.h"
#include "nupad.h"
}
#include <string.h>
#include "DynoSDK/VuVec.h"
#include "things.h"

/* game/camera.cpp (PS2: Bionicle.ps2/camera.cpp; PC 0x402950-0x4038b0): the game's cameras.
 * Names are the PS2 prototype's (orig/ps2proto/stdump/types.h); the PC's Thing base is 8
 * bytes, so every offset is the PS2's minus the padding up to the first 16-byte member
 * (BaseCamera is 0x90 bytes here, 0xc0 there). */

struct FPSPlayer;
struct gamepad_s;

/* The level buffer's bump pointer (a stub global, gamesys.h's type). */
extern VARIPTR *DAT_0064ecd0;

/* PS2: pipwindow's camera, and the base of the game camera. The PC allocates the cameras out
 * of the level's buffer (PS2: operator new(size, clear)), 16-byte aligned, the block zeroed
 * when clear is set; the deletes are empty. */
// VTABLE: BIONICLE 0x5c7508
struct BaseCamera : Thing {
    /* 0x08 */ NUCAMERA *NuCam;
    /* 0x0c */ NUVIEWPORT2 NuVp;
    /* 0x4c */ int ChangedLastFrame;
    /* 0x50 */ NUMTX MtxLastFrame;

    static void *operator new(size_t size, int clear) {
        void *mem;

        mem = (void *)((DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        DAT_0064ecd0->intaddr += size;
        DAT_0064ecd0->intaddr = (DAT_0064ecd0->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        if (clear != 0) {
            memset(mem, 0, size);
        }
        return mem;
    }
    static void operator delete(void *mem) {
    }
    static void operator delete(void *mem, int clear) {
    }

    BaseCamera(NUCAMERA *cam, NUVIEWPORT2 *vp);
    virtual ~BaseCamera();
    void Initialise(NUCAMERA *cam, NUVIEWPORT2 *vp);
    virtual int CamInterest(char *Name, int LocalIndx) {
        return 0;
    }
    virtual int GetNumCamInterest() {
        return 0;
    }
    virtual void Set(int editor_active);
    virtual void Process(gamepad_s *GPad, NUPAD **Pad);
};

/* The game camera (PS2: Camera, 0x240; here 0x1f0). */
// VTABLE: BIONICLE 0x5c7578
struct Camera : BaseCamera {
    /* 0x090 */ VuMtx InterestMtx;
    /* 0x0d0 */ VuMtx InterestMtx2D;
    /* 0x110 */ VuMtx CamDrawMtx;
    /* 0x150 */ VuMtx OldCamDrawMtx;
    /* 0x190 */ VuMtx PanMtx;
    /* 0x1d0 */ int Enabled;
    /* 0x1d4 */ float CurrentCamDist;
    /* 0x1d8 */ float ViewTween;
    /* 0x1dc */ int ViewIndx;
    /* 0x1e0 */ float BaseFov;
    /* 0x1e4 */ float CurrentCamDistScale;
    /* 0x1e8 */ int IsColliding;

    Camera(NUCAMERA *cam, NUVIEWPORT2 *vp);
    void Initialise(int SoftReset);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void ProcessOnlyWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Reset();
    void UpdatePlayerCamera(FPSPlayer *Player, VuMtx *UseCamMtx, float CamDistScale, VuVec *BaseShoulderPos);
    void CalcPlayerCamera(VuMtx &Mtx, float TweenVal, VuVec &Start, VuVec &TempDir, float &CamDist, float ZoomExtraScale, float CamDistScale, VuVec *BaseShoulderPos);
    void WidescreenCode();
};

typedef char chk_BaseCamera_NuCam[BH_LAYOUT32((int)&((BaseCamera *)0)->NuCam == 0x08) ? 1 : -1];
typedef char chk_BaseCamera_NuVp[BH_LAYOUT32((int)&((BaseCamera *)0)->NuVp == 0x0c) ? 1 : -1];
typedef char chk_BaseCamera_Changed[BH_LAYOUT32((int)&((BaseCamera *)0)->ChangedLastFrame == 0x4c) ? 1 : -1];
typedef char chk_BaseCamera_Mtx[BH_LAYOUT32((int)&((BaseCamera *)0)->MtxLastFrame == 0x50) ? 1 : -1];
typedef char chk_BaseCamera_Size[BH_LAYOUT32(sizeof(BaseCamera) == 0x90) ? 1 : -1];
typedef char chk_Camera_Interest[BH_LAYOUT32((int)&((Camera *)0)->InterestMtx == 0x90) ? 1 : -1];
typedef char chk_Camera_Interest2D[BH_LAYOUT32((int)&((Camera *)0)->InterestMtx2D == 0xd0) ? 1 : -1];
typedef char chk_Camera_Draw[BH_LAYOUT32((int)&((Camera *)0)->CamDrawMtx == 0x110) ? 1 : -1];
typedef char chk_Camera_OldDraw[BH_LAYOUT32((int)&((Camera *)0)->OldCamDrawMtx == 0x150) ? 1 : -1];
typedef char chk_Camera_Pan[BH_LAYOUT32((int)&((Camera *)0)->PanMtx == 0x190) ? 1 : -1];
typedef char chk_Camera_Enabled[BH_LAYOUT32((int)&((Camera *)0)->Enabled == 0x1d0) ? 1 : -1];
typedef char chk_Camera_BaseFov[BH_LAYOUT32((int)&((Camera *)0)->BaseFov == 0x1e0) ? 1 : -1];
typedef char chk_Camera_IsColliding[BH_LAYOUT32((int)&((Camera *)0)->IsColliding == 0x1e8) ? 1 : -1];
typedef char chk_Camera_Size[BH_LAYOUT32(sizeof(Camera) == 0x1f0) ? 1 : -1];

#endif
