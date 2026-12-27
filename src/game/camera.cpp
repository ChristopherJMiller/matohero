extern "C" {
#include "nuvec.h"
#include "numtx.h"
#include "nuquat.h"
#include "nuvport.h"
#include "nucamera.h"
#include "nuspecial.h"
#include "nufloat.h"
#include "nurndr.h"
}
#include "camera.h"
#include "gamesys.h"
#include "player.h"
#include "profile.h"
#include "support.h"
#include "lev.h"
#include "creaturemgr.h"
#include "terrchar.h"
#include "frontend.h"
#include "download.h"
#include "scenemgr.h"
#include "Engine/DynoScene.h"
extern "C" void SmartTextSetWidescreen(int enabled);

/* game/camera.cpp (PC 0x402950-0x4038b0; PS2: Bionicle.ps2/camera.cpp). */

// FUNCTION: BIONICLE 0x402950
inline void VuMtx::SetTrans(VuVec &v) {
    (*this)[3] = v;
    m[3][3] = 1.0f;
}

/* Placeholder globals of other game files. */
extern bh_intptr_t DAT_00648c40; /* the credits' data: its camera matrix is at +0x40 */
extern int *DAT_0064dc44;
extern char *DAT_006509e8; /* the level's data (leveldata_s) */
extern FPSPlayer *DAT_00652cbc;
extern float FRAMETIME;
extern float CALCPOW_0_03f;
extern float CALCPOW_0_1f;
extern float CALCPOW_0_125f;
extern float CALCPOW_0_3f;
extern float CALCPOW_0_5f;
extern float DAT_00605974; /* 1.0f (the player's scale?) */

/* The debug draw calls (empty on PC, folded into 0x5af030). */
#define DrawDebugSphere ((void (*)(VuVec *, float, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
void NuEmptyFolded();

/* The cameras: the one being drawn, and the game's two (the first three constructed). */
extern BaseCamera *DAT_0063a2c8;
extern char *DAT_0063a2cc;
// GLOBAL: BIONICLE 0x63a2d0
BaseCamera *DAT_0063a2d0;

/* The first viewport a camera was initialised with. */
// GLOBAL: BIONICLE 0x63a2d4
static int gameVPSet;
// GLOBAL: BIONICLE 0x63a288
static NUVIEWPORT2 gameViewPort;

// GLOBAL: BIONICLE 0x5f9130
static short SHOULDERCAMANGX = 0x300;
// GLOBAL: BIONICLE 0x5f9134
static float SHOULDERCAMRADIUS = 0.5f;
// GLOBAL: BIONICLE 0x5f9144
float CAMTESTTWEEN[3] = {0.0f, 0.5f, 1.0f};
// GLOBAL: BIONICLE 0x5f9150
static float ZOOMFOV = 0.2f;
// GLOBAL: BIONICLE 0x5f9154
static float HUBFOV = 0.8f;
// GLOBAL: BIONICLE 0x5f915c
int DEBUG_CRE_CAM_ID = -1;
// GLOBAL: BIONICLE 0x5f9160
static float PANSPEED = 256.0f;

// GLOBAL: BIONICLE 0x5f9170
static VuVecData WATER1DEMOPANCAMPOS_D = {9.7f, 1.5f, 2.5f, 1.0f};
// GLOBAL: BIONICLE 0x5f9180
static VuVecData SHOULDERCAMOFFA1_D = {0.375f, 1.0f, -0.25f, 1.0f};
// GLOBAL: BIONICLE 0x5f9190
static VuVecData SHOULDERCAMOFFB1_D = {1.25f, 1.25f, -3.5f, 1.0f};
// GLOBAL: BIONICLE 0x5f91a0
static VuVecData SHOULDERCAMOFFA2_D = {0.325f, 1.1f, -0.25f, 1.0f};
// GLOBAL: BIONICLE 0x5f91b0
static VuVecData SHOULDERCAMOFFB2_D = {0.5f, 1.0f, -3.5f, 1.0f};

#define WATER1DEMOPANCAMPOS (*(VuVec *)&WATER1DEMOPANCAMPOS_D)
#define SHOULDERCAMOFFA1 (*(VuVec *)&SHOULDERCAMOFFA1_D)
#define SHOULDERCAMOFFB1 (*(VuVec *)&SHOULDERCAMOFFB1_D)
#define SHOULDERCAMOFFA2 (*(VuVec *)&SHOULDERCAMOFFA2_D)
#define SHOULDERCAMOFFB2 (*(VuVec *)&SHOULDERCAMOFFB2_D)

// GLOBAL: BIONICLE 0x63a2e4
static short InfoScreenAngY;
// GLOBAL: BIONICLE 0x63a2e8
static float IdleCamTween;

#include "scenemgr_spherecast.h"

// SYNTHETIC: BIONICLE 0x4033b0
// BaseCamera::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x402a90
BaseCamera::~BaseCamera() {
    if (this == DAT_0063a2c8) {
        DAT_0063a2c8 = NULL;
    }
    if ((char *)this == DAT_0063a2cc) {
        DAT_0063a2cc = NULL;
    }
    if (this == DAT_0063a2d0) {
        DAT_0063a2d0 = NULL;
    }
    if (NuCam != NULL) {
        NuCameraDestroy(NuCam);
    }
}

// FUNCTION: BIONICLE 0x402ae0
void BaseCamera::Initialise(NUCAMERA *cam, NUVIEWPORT2 *vp) {
    NuCam = cam;
    NuVpRestore();
    if (vp == NULL) {
        if (gameVPSet == 0) {
            NuVpGetCurrent2(&NuVp);
            vp = &NuVp;
            gameVPSet = 1;
            gameViewPort = *vp;
        } else {
            NuVp = gameViewPort;
        }
    } else {
        NuVp = *vp;
    }
    NuCam->scale.x = 1.0f;
    NuCam->aspect = 0.75f;
    NuCam->farclip = 3000.0f;
    NuCam->nearclip = 0.15f;
}

/* The environment mapping matrix the renderer wants: half the camera's inverse rotation,
 * shifted to the middle of the texture (inlined into the PS2's Set). */
// FUNCTION: BIONICLE 0x402b60
void SetEnvMapMtx() {
    NUMTX mtx;
    NUVEC scalevec;

    scalevec.x = 0.5f;
    scalevec.y = 0.5f;
    scalevec.z = 0.5f;
    NuMtxInvR(&mtx, &global_camera.mtx);
    NuMtxScale(&mtx, &scalevec);
    mtx._30 = 0.5f;
    mtx._31 = 0.5f;
    mtx._32 = 0.0f;
    mtx._33 = 1.0f;
    mtx._23 = 0.0f;
    mtx._13 = 0.0f;
    mtx._03 = 0.0f;
    NuRndrSetEnvMapMtx(&mtx);
}

// FUNCTION: BIONICLE 0x402be0
void BaseCamera::Set(int editor_active) {
    if (editor_active == 0) {
        NuVpSetCurrent2(&NuVp);
        NuVpUpdate();
        if (NuCam->fov != 0.0f) {
            NuCameraSet(NuCam);
        }
        SetEnvMapMtx();
    }
}

// FUNCTION: BIONICLE 0x402c30
void BaseCamera::Process(gamepad_s *GPad, NUPAD **Pad) {
    MtxLastFrame = NuCam->mtx;
}

/* VuVec::Magnitude expanded in place (SSE inline assembly on PC). `vec` is a reference parameter: the original
 * loads its address straight from the parameter slot (0x402dd3: mov eax, [ebp+0x14]), with no pointer local.
 * (clang read a reference named in __asm as the object it refers to, the vector's x, not its address; its builds
 * now have the asm in C, VuVec.h, which takes the address.) */
#ifdef __clang__
#define VU_MAGNITUDE(vec, result) { (result) = bh_vu_magnitude(&(vec)); }
#else
#define VU_MAGNITUDE(vec, result) \
    { \
        __asm mov eax, vec \
        __asm movaps xmm0, [eax] \
        __asm mulps xmm0, xmm0 \
        __asm movaps xmm1, xmm0 \
        __asm shufps xmm1, xmm1, 0x55 \
        __asm addss xmm0, xmm1 \
        __asm movhlps xmm1, xmm0 \
        __asm addss xmm0, xmm1 \
        __asm sqrtss xmm0, xmm0 \
        __asm movss result, xmm0 \
    }
#endif

// FUNCTION: BIONICLE 0x402c50
void Camera::CalcPlayerCamera(VuMtx &Mtx, float TweenVal, VuVec &Start, VuVec &TempDir, float &CamDist, float ZoomExtraScale, float CamDistScale, VuVec *BaseShoulderPos) {
    VuVec TempA;
    VuVec TempB;

    float ax;
    float ay;
    float az;
    float fMag;
    float rx;
    float ry;

    if (NULL != BaseShoulderPos) {
        VuVecTween(&TempA, BaseShoulderPos, &SHOULDERCAMOFFA2, ZoomExtraScale);
    } else {
        VuVecTween(&TempA, &SHOULDERCAMOFFA1, &SHOULDERCAMOFFA2, ZoomExtraScale);
    }
    VuVecTween(&TempB, &SHOULDERCAMOFFB1, &SHOULDERCAMOFFB2, ZoomExtraScale);
    ax = DAT_00605974 * TempA.x;
    ay = DAT_00605974 * TempA.y;
    az = DAT_00605974 * TempA.z;
    TempB.x = TempB.x * DAT_00605974;
    TempB.y = DAT_00605974 * TempB.y;
    TempB.z = DAT_00605974 * TempB.z;
    {
        rx = (az * Mtx.m[2][0] + ax * Mtx.m[0][0]) + ay * Mtx.m[1][0];
        ry = (az * Mtx.m[2][1] + ax * Mtx.m[0][1]) + ay * Mtx.m[1][1];
        TempA.z = (ax * Mtx.m[0][2] + ay * Mtx.m[1][2]) + az * Mtx.m[2][2];
        TempA.x = rx;
        TempA.y = ry;
    }
    {
        float bx = (TempB.x * Mtx.m[0][0] + TempB.y * Mtx.m[1][0]) + TempB.z * Mtx.m[2][0];
        float by = (TempB.x * Mtx.m[0][1] + TempB.y * Mtx.m[1][1]) + TempB.z * Mtx.m[2][1];
        TempB.z = (TempB.x * Mtx.m[0][2] + TempB.y * Mtx.m[1][2]) + TempB.z * Mtx.m[2][2];
        TempB.x = bx;
        TempB.y = by;
    }
    Start.x = rx + Mtx.m[3][0];
    Start.y = ry + Mtx.m[3][1];
    Start.z = TempA.z + Mtx.m[3][2];
    TempDir.x = TempB.x - rx;
    TempDir.y = TempB.y - ry;
    TempDir.z = TempB.z - TempA.z;
    VU_MAGNITUDE(TempDir, fMag)
    CamDist = fMag;
    float s = 1.0f / fMag;
    TempDir.x = s * TempDir.x;
    TempDir.y = s * TempDir.y;
    TempDir.z = s * TempDir.z;
    CamDist = CamDistScale * CamDist;
    if (SceneMgr->SphereCast(Start, TempDir, SHOULDERCAMRADIUS, 1.0f, CamDist, NULL) == NULL) {
        return;
    }
    IsColliding = 1;
    
}

// FUNCTION: BIONICLE 0x402e60
void Camera::UpdatePlayerCamera(FPSPlayer *Player, VuMtx *UseCamMtx, float CamDistScale, VuVec *BaseShoulderPos) {
    VuVec Temp;
    VuVec TempDir;
    VuVec Start;
    VuVec CamPos;
    float CamDist;
    float ZoomMag;
    float DestFOV;
    int i;

    VuMtx *Mtx;
    float Tween;

    Mtx = &CamDrawMtx;
    ZoomMag = (Player->ZoomMagnification - 1.0f) * 0.17649135f;
    NuMtxCopy((NUMTX *)&OldCamDrawMtx, (NUMTX *)Mtx);
    NewSeekHalfLife(&CurrentCamDistScale, CamDistScale, CALCPOW_0_3f);
    if (DAT_0064dc44 != NULL && ((FrontEnd *)DAT_0064dc44)->ForceCamera != 0) {
        /* The PS2 lists this loop's i and VuMtx::operator[]'s this. MSVC reduces the row index to the
         * offset the original keeps at [esp+0x18] (0x402ec7-0x402f0a); written by hand as that offset,
         * the row's address took eax, not the dying offset's ecx (0x402eea). */
        for (i = 0; i < 4; i++) {
            NewSeekHalfLife(&CamDrawMtx[i], &((FrontEnd *)DAT_0064dc44)->ForceCameraMtx[i], CALCPOW_0_3f);
        }
        CamDrawMtx.m[0][3] = 0.0f;
        CamDrawMtx.m[1][3] = 0.0f;
        CamDrawMtx.m[2][3] = 0.0f;
        CamDrawMtx.m[3][3] = 1.0f;
    } else {
        NuMtxCopy((NUMTX *)Mtx, (NUMTX *)((char *)&Player->GetPos() - 0x30));
        NuMtxPreRotateX((NUMTX *)Mtx, Player->AngOffX + Player->DeathCamAngX + Player->AngX + SHOULDERCAMANGX);
        CamDrawMtx[3] += Player->CameraOffset;
        ViewIndx = 0;
        Tween = CAMTESTTWEEN[0];
        ViewTween = Tween;
        if (Player->Dead != 0) {
            ViewTween = (1.0f - Player->DeathEffect) * Tween + Player->DeathEffect * 0.5f;
        }
        IsColliding = 0;
        CalcPlayerCamera(*Mtx, ViewTween, Start, TempDir, CamDist, ZoomMag, CurrentCamDistScale, BaseShoulderPos);
        if (CamDist < 2.5f) {
            IsColliding = 1;
        }
        if (CamDist < CurrentCamDist) {
            CurrentCamDist = CamDist;
        } else {
            NewSeekHalfLife(&CurrentCamDist, CamDist, CALCPOW_0_1f);
        }
        VuVecAddScale((VuVec *)&CamDrawMtx.m[3][0], &Start, &TempDir, CurrentCamDist);
        if (Game.GenFlags[0x26] != 0) {
            DrawDebugSphere(&Start, SHOULDERCAMRADIUS, 1.0f, 0xffffff, 0, 2, 2500.0f);
            DrawDebugSphere((VuVec *)&CamDrawMtx.m[3][0], SHOULDERCAMRADIUS, 1.0f, 0xffffff, 0, 2, 2500.0f);
            DrawDebugLine(&Start, (VuVec *)&CamDrawMtx.m[3][0], 0xff00ff, 0, 2, 2500.0f);
        }
    }
    UseCamMtx->m[0][0] = Mtx->m[0][0];
    UseCamMtx->m[0][1] = Mtx->m[0][1];
    UseCamMtx->m[0][2] = Mtx->m[0][2];
    UseCamMtx->m[0][3] = Mtx->m[0][3];
    UseCamMtx->m[1][0] = Mtx->m[1][0];
    UseCamMtx->m[1][1] = Mtx->m[1][1];
    UseCamMtx->m[1][2] = Mtx->m[1][2];
    UseCamMtx->m[1][3] = Mtx->m[1][3];
    UseCamMtx->m[2][0] = Mtx->m[2][0];
    UseCamMtx->m[2][1] = Mtx->m[2][1];
    UseCamMtx->m[2][2] = Mtx->m[2][2];
    UseCamMtx->m[2][3] = Mtx->m[2][3];
    UseCamMtx->m[3][0] = Mtx->m[3][0];
    UseCamMtx->m[3][1] = Mtx->m[3][1];
    UseCamMtx->m[3][2] = Mtx->m[3][2];
    UseCamMtx->m[3][3] = Mtx->m[3][3];
    DestFOV = (1.0f - ZoomMag) * Player->CharAttrib->FOV + ZOOMFOV * ZoomMag;
    if (Player->GoldMode != 0 && Player->GoldFovOutTimer > 0.0f) {
        float a = DestFOV * 0.2f;
        DestFOV = a * (1.0f - Player->GoldFovOutTimer) + DestFOV;
    } else if (Player->GoldMode != 0 && Player->GoldFovInTimer > 0.0f) {
        float a = DestFOV * 0.2f;
        DestFOV = a * Player->GoldFovInTimer + DestFOV;
    } else if (Player->HealthPulseTimer != 0.0f) {
        float a = DestFOV * 0.05f;
        DestFOV = DestFOV - a * Player->HealthPulseTimer;
    }
    if (Player->GoldFovOutTimer < 0.1f && Player->GoldFovOutTimer >= 0.0f) {
        Player->GoldFovOutTimer = -1.0f;
        Player->GoldFovInTimer = 1.0f;
    } else if (Player->GoldFovOutTimer >= 0.0f) {
        NewSeekHalfLife(&Player->GoldFovOutTimer, 0.0f, CALCPOW_0_03f);
    }
    if (Player->GoldFovInTimer < 0.01f && Player->GoldFovOutTimer == -1.0f) {
        Player->GoldFovInTimer = -1.0f;
        Player->GoldFovOutTimer = -1.0f;
    } else {
        NewSeekHalfLife(&Player->GoldFovInTimer, 0.0f, CALCPOW_0_125f);
    }
    NewSeekHalfLife(&NuCam->fov, DestFOV, CALCPOW_0_5f);
    NuCam->fov = DestFOV;
    NuCam->mtx = *(NUMTX *)Mtx;
    MtxLastFrame = NuCam->mtx;
}

// FUNCTION: BIONICLE 0x403310
void Camera::WidescreenCode() {
    if (TheProfile.GetPrefWideScreen() != 0) {
        NuCam->aspect = 0.5625f;
        NuCam->fov = ((float)(BaseFov * 0.75f) + BaseFov) * 0.5f;
    } else {
        NuCam->aspect = 0.75f;
        NuCam->fov = BaseFov;
    }
    SmartTextSetWidescreen(TheProfile.GetPrefWideScreen());
}

// FUNCTION: BIONICLE 0x403380
__inline BaseCamera::BaseCamera(NUCAMERA *cam, NUVIEWPORT2 *vp) {
    Type = TT_BASECAM;
    if (cam == NULL) {
        cam = NuCameraCreate();
    }
    Initialise(cam, vp);
}

// FUNCTION: BIONICLE 0x4033c0
__inline void Camera::Initialise(int SoftReset) {
    NUHSPECIAL Special;

    if (SoftReset == 0) {
        NuMtxCopy((NUMTX *)&PanMtx, &numtx_identity);
        if (NuSpecialFind(((leveldata_s *)DAT_006509e8)->Scene, &Special, "CamPan", 0) != 0) {
            PanMtx = *(VuMtx *)NuSpecialGetMtx(&Special);
        } else {
            *(VuVec *)&PanMtx.m[3][0] = WATER1DEMOPANCAMPOS;
        }
    }
    CurrentCamDistScale = 1.0f;
    IsColliding = 0;
}

// FUNCTION: BIONICLE 0x4034b0
Camera::Camera(NUCAMERA *cam, NUVIEWPORT2 *vp) : BaseCamera(cam, vp) {
    Initialise(0);
    if (DAT_0063a2c8 == NULL) {
        DAT_0063a2c8 = this;
    }
    if (DAT_0063a2cc == NULL) {
        DAT_0063a2cc = (char *)this;
    } else if (DAT_0063a2d0 == NULL) {
        DAT_0063a2d0 = this;
    }
}

// SYNTHETIC: BIONICLE 0x403540
// Camera::~Camera

// SYNTHETIC: BIONICLE 0x403530
// Camera::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x403550
void Camera::Reset() {
    Initialise(1);
}

// FUNCTION: BIONICLE 0x403570
void Camera::ProcessOnlyWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    short DeltaAngY;

    if (Game.DemoPan != 0) {
        NuMtxCopy((NUMTX *)&OldCamDrawMtx, (NUMTX *)&CamDrawMtx);
        DeltaAngY = (short)(PANSPEED * FRAMETIME);
        InfoScreenAngY += DeltaAngY;
        NuMtxCopy((NUMTX *)&CamDrawMtx, (NUMTX *)&PanMtx);
        NuMtxPreRotateY((NUMTX *)&CamDrawMtx, InfoScreenAngY);
        NuCam->fov = HUBFOV;
        NuCam->mtx = *(NUMTX *)&CamDrawMtx;
        MtxLastFrame = NuCam->mtx;
        BaseFov = NuCam->fov;
    }
    WidescreenCode();
}

// FUNCTION: BIONICLE 0x403610
void Camera::Process(gamepad_s *GamePad, NUPAD **Pad) {
    VuMtx ResultMtx;
    VuVec NewCamPos;
    VuVec Delta;
    NUQUAT PlyrQuat;
    NUQUAT IdleQuat;
    NUQUAT Result;
    Creature *cre;

    if (DAT_00648c40 != 0) {
        NuMtxCopy((NUMTX *)&OldCamDrawMtx, (NUMTX *)&CamDrawMtx);
        NuMtxCopy((NUMTX *)&CamDrawMtx, (NUMTX *)(DAT_00648c40 + 0x40));
        NuCam->fov = HUBFOV;
    } else if (DEBUG_CRE_CAM_ID != -1) {
        NuMtxCopy((NUMTX *)&OldCamDrawMtx, (NUMTX *)&CamDrawMtx);
        cre = theCreatureManager->GetCreById(DEBUG_CRE_CAM_ID);
        if (cre != NULL) {
            NuMtxCopy((NUMTX *)&CamDrawMtx, (NUMTX *)&CREATURE_TERRCHAR(cre)->Mtx);
        } else if (DAT_00652cbc != NULL) {
            NuMtxCopy((NUMTX *)&CamDrawMtx, (NUMTX *)&DAT_00652cbc->CameraMtx);
        }
    } else if (DAT_00652cbc != NULL) {
        if (DAT_00652cbc->VortexJumping != 0) {
            return;
        }
        if (TheDownloadManager != NULL) {
            if (TheDownloadManager->Toy.IdleCamActive > 1) {
                if (TheDownloadManager->Toy.PirakaIdleTimer < 5.0f) {
                    NewSeekHalfLife(&IdleCamTween, 1.0f, CALCPOW_0_5f);
                } else if (TheDownloadManager->Toy.PirakaIdleTimer > 8.0f) {
                    NewSeekHalfLife(&IdleCamTween, 0.0f, CALCPOW_0_3f);
                }
                Delta.x = TheDownloadManager->Toy.IdleCamMtx.m[3][0] - CamDrawMtx.m[3][0];
                Delta.y = TheDownloadManager->Toy.IdleCamMtx.m[3][1] - CamDrawMtx.m[3][1];
                Delta.z = TheDownloadManager->Toy.IdleCamMtx.m[3][2] - CamDrawMtx.m[3][2];
                Delta.x *= IdleCamTween;
                Delta.y *= IdleCamTween;
                Delta.z *= IdleCamTween;
                NewCamPos.x = Delta.x + CamDrawMtx.m[3][0];
                NewCamPos.y = Delta.y + CamDrawMtx.m[3][1];
                NewCamPos.z = Delta.z + CamDrawMtx.m[3][2];
                NuMtxToQuat((NUMTX *)&TheDownloadManager->Toy.IdleCamMtx, &IdleQuat);
                NuMtxToQuat((NUMTX *)&CamDrawMtx, &PlyrQuat);
                NuQuatSlerp(&Result, &PlyrQuat, &IdleQuat, IdleCamTween);
                NuQuatToMtx(&Result, (NUMTX *)&ResultMtx);
                TidyMtx(&ResultMtx);
                ResultMtx.SetTrans(NewCamPos);
                NuCam->mtx = *(NUMTX *)&ResultMtx;
                return;
            }
            IdleCamTween = 0.0f;
        }
        if (NuCam->fov < 0.1f) {
            NuCam->fov = 0.1f;
        }
        BaseFov = NuCam->fov;
        WidescreenCode();
        return;
    } else {
        NuMtxSetIdentity((NUMTX *)&CamDrawMtx);
    }
    NuCam->mtx = *(NUMTX *)&CamDrawMtx;
    MtxLastFrame = NuCam->mtx;
    BaseFov = NuCam->fov;
    WidescreenCode();
}

#ifndef _MSC_VER
/* Linux: cl emits an inline function out of line wherever it doesn't inline a call, and other
 * files call that copy (the declarations they see aren't inline); clang keeps a copy only when
 * asked. These are the ones other files call (docs/linux.md 1.11). */
#include <new>
__attribute__((used, optnone)) static void bh_keep_camera_inlines(void *p, NUCAMERA *cam, NUVIEWPORT2 *vp) {
    ::new (p) BaseCamera(cam, vp);
}
static Geom *(SceneManager::*const bh_keep_SphereCast)(VuVec &, VuVec &, float, float, float &, RayResult *)
    __attribute__((used)) = &SceneManager::SphereCast;
#endif

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
#include <stdio.h>
#include <stdlib.h>
/* gamesys.h's CAM_AT: the camera's fields other files reach by cl's offsets */
char *bh_camera_at(char *p, int off) {
    Camera *c = (Camera *)p;

    if (off >= 0xd0 && off < 0x110) {
        return (char *)&c->InterestMtx2D + (off - 0xd0);
    }
    if (off >= 0x110 && off < 0x150) {
        return (char *)&c->CamDrawMtx + (off - 0x110);
    }
    if (off >= 0x150 && off < 0x190) {
        return (char *)&c->OldCamDrawMtx + (off - 0x150);
    }
    if (off == 0x1d0) {
        return (char *)&c->Enabled;
    }
    if (off == 0x1e8) {
        return (char *)&c->IsColliding;
    }
    fprintf(stderr, "bh-port: %s: no member mapped at cl's offset 0x%x\n", __func__, off);
    abort();
}
#endif
