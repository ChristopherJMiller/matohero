#ifndef MAIN_H
#define MAIN_H

/* game/main.cpp: the game's main loop and start-up (PS2: Bionicle.ps2/main.cpp; PC
 * 0x486240-0x489be0). */

struct NUPAD_;

#include "nutypes.h"

extern "C" {
#include "nucamera.h"
#include "nuvport.h"
}
#include "camera.h"

/* A picture-in-picture window (PS2: pipwindow_s; the PC's is the same 0x1c bytes). */
struct pipwindow_s {
    float LastRequestTime;
    int Active;
    bh_intptr_t UniqueId;
    bh_intptr_t OwnerId;
    BaseCamera *Cam;
    int Flags; /* 1 = the main window, 8 = draws the level */
    void *SpecificThing;
};

/* What a room asks the picture-in-picture manager for (PS2: PIPWINDOWREQ, 0x14). */
struct PIPWINDOWREQ {
    bh_intptr_t UniqueId;
    bh_intptr_t OwnerId;
    BaseCamera *Cam;
    int Flags;
    void *SpecificThing;
};

/* The picture-in-picture manager (PS2: PicInPic, 0x104; the global is at 0x6055e8). */
struct PicInPic {
    /* 0x000 */ pipwindow_s MainWindow;
    /* 0x01c */ pipwindow_s Windows[8];
    /* 0x0fc */ int CurrentWindow;
    /* 0x100 */ float Timer;

    int RequestPipWindow(PIPWINDOWREQ *Req);
    void ResetForRender();
    pipwindow_s *NextWindow(int Mask, int Compare);
    pipwindow_s *FindPipWindow(bh_intptr_t Id);
    __forceinline pipwindow_s *GetFreeWindow();
    void ProcessAllPipWindows();
    void Process();
};
extern PicInPic ThePicInPic;

void DrawObj(pipwindow_s *PipWindow);
void RenderPipWindow(pipwindow_s *PipWindow);
void MainRender3d(int rtarget, int ztarget, int clear, pipwindow_s *PipWindow);
void MainRenderFx(int rtarget, int ztarget, pipwindow_s *PipWindow);
void MainRender2d(int rtarget, int ztarget);
void InitSpecialMaterials(VARIPTR *ptr, VARIPTR end);
void InitDebrisStuff();
struct bgprocinfo_s;
void PlayFMV(char *fname, int skippable, int FinalClear, VARIPTR *BuffStart, VARIPTR *BuffEnd);
void PlayLevelFMV(int type);
void PlayAttract(VARIPTR *BuffStart, VARIPTR *BuffEnd);
void PlayIntro();
void PlayTrailer(VARIPTR *BuffStart, VARIPTR *BuffEnd);
void LoadLevelFn(bgprocinfo_s *info);
void LoadStartFn(bgprocinfo_s *info);
/* PS2: LoadingScreenLoop_New(bgprocdofn *, int); the PC inlines much more of it (0x484e60, 5 KB). */
void LoadingScreenLoop_New(void (*dofn)(bgprocinfo_s *info), int total);
void PlayLevel();
int NuMain(int argc, char **argv);
void ProcessScreenDump();
void MainLevelLoop();
void InitLevelObj(VARIPTR *Ptr, VARIPTR End);
void ProcessInputs();
void SummonPauseMenu();

#endif
