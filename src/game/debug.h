#ifndef DEBUG_H
#define DEBUG_H

extern "C" {
#include "nutypes.h"
#include "nupad.h"
}
#include "DynoSDK/VuVec.h"
#include "camera.h"

/* game/debug.cpp (PS2: Bionicle.ps2/debug.cpp; PC 0x421910-0x423b20): the game's debug
 * support: the debug switches (DebugSupport, the one object is GameDebug), the two debug
 * cameras and the immediate-mode debug drawing (DrawDebugDraw; the PC build keeps the
 * drawing but the callers' DrawLine/DrawSphere/... are empty and folded into 0x5af030).
 * Names and layouts are the PS2 prototype's (orig/ps2proto/stdump/types.h). */

struct leveldata_s;
struct gamepad_s;

struct DebugSupport {
    /* 0x00 */ int LatchData;
    /* 0x04 */ int InvOldPadData;
    /* 0x08 */ int Enabled;
    /* 0x0c */ int DrawEnabled;
    /* 0x10 */ int DebugDisplay;
    /* 0x14 */ int DebugHud;
    /* 0x18 */ int CameraEnabled;
    /* 0x1c */ int SingleStepEnabled;
    /* 0x20 */ int SingleStepNow;
    /* 0x24 */ int Frame;
    /* 0x28 */ int StepAtFrame;
    /* 0x2c */ int ResetAtFrame;
    /* 0x30 */ int Cam2;
    /* 0x34 */ int FinalMenus;
    /* 0x38 */ int LapsOverride;
    /* 0x3c */ int Gui_NoBGLoad;
    /* 0x40 */ int Gui_NoGfx;
    /* 0x44 */ int MenuTrack;
    /* 0x48 */ int FullScreenEffect;
    /* 0x4c */ int DisableFog;
    /* 0x50 */ int DisableRain;
    /* 0x54 */ int DisableWeather;
    /* 0x58 */ int ForceRain;
    /* 0x5c */ int ShowCacheMisses;
    /* 0x60 */ int MaxRalliesInChamp;
    /* 0x64 */ int StartChampAtRally;
    /* 0x68 */ int AutoChamp;
    /* 0x6c */ int DisableRenderThings;
    /* 0x70 */ char PlayerName[16];

    void Initialise(VARIPTR *Pntr, VARIPTR End);
    void Reset();
    void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    int Process(int Paused, NUPAD *PadA, NUPAD *PadB);
    void Draw();
};

typedef char chk_DebugSupport_Enabled[(int)&((DebugSupport *)0)->Enabled == 0x08 ? 1 : -1];
typedef char chk_DebugSupport_Frame[(int)&((DebugSupport *)0)->Frame == 0x24 ? 1 : -1];
typedef char chk_DebugSupport_AutoChamp[(int)&((DebugSupport *)0)->AutoChamp == 0x68 ? 1 : -1];
typedef char chk_DebugSupport_Size[sizeof(DebugSupport) == 0x80 ? 1 : -1];

/* The debug camera driven by the pad (TT_DBUGCAM1; the PC has no vtable of its own for it,
 * only GrabCameraPosition). */
struct DbugCamera : BaseCamera {
    /* 0x90 */ VuVec CamPos;
    /* 0xa0 */ VuVec CentreAbsPos;
    /* 0xb0 */ short AngX;
    /* 0xb2 */ short AngY;
    /* 0xb4 */ short AngZ;
    /* 0xb8 */ float Mag;

    void GrabCameraPosition();
};

/* The editor's camera (TT_DBUGCAM2): follows edcam's position. */
// VTABLE: BIONICLE 0x5c9528
struct DbugCamera2 : BaseCamera {
    /* 0x90 */ NUVEC edCamPos;
    /* 0x9c */ int edCamAx;
    /* 0xa0 */ int edCamAy;

    DbugCamera2();
    void GrabCameraPosition();
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **CtrlPads);
    virtual void Display();
    virtual void Set(int editor_active);
};

typedef char chk_DbugCamera_CamPos[BH_LAYOUT32((int)&((DbugCamera *)0)->CamPos == 0x90) ? 1 : -1];
typedef char chk_DbugCamera2_edCamPos[BH_LAYOUT32((int)&((DbugCamera2 *)0)->edCamPos == 0x90) ? 1 : -1];
typedef char chk_DbugCamera2_edCamAy[BH_LAYOUT32((int)&((DbugCamera2 *)0)->edCamAy == 0xa0) ? 1 : -1];

/* debug.cpp's globals. */
extern DebugSupport GameDebug;
extern BaseCamera *DebugCam;

void DrawDebugDraw();

#endif
