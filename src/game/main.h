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
    int UniqueId;
    int OwnerId;
    BaseCamera *Cam;
    int Flags; /* 1 = the main window, 8 = draws the level */
    void *SpecificThing;
};

void DrawObj(pipwindow_s *PipWindow);
void RenderPipWindow(pipwindow_s *PipWindow);
void MainRender3d(int rtarget, int ztarget, int clear, pipwindow_s *PipWindow);
void InitSpecialMaterials(VARIPTR *ptr, VARIPTR end);
void InitDebrisStuff();
struct bgprocinfo_s;
void PlayFMV(char *fname, int skippable, int FinalClear, VARIPTR *BuffStart, VARIPTR *BuffEnd);
void PlayLevelFMV(int type);
void LoadLevelFn(bgprocinfo_s *info);
void GUI_ProcessStatusScr(void (*fn)(bgprocinfo_s *info), int arg);
void PlayLevel();
void ProcessScreenDump();
void MainLevelLoop();
void InitLevelObj(VARIPTR *Ptr, VARIPTR End);
void ProcessInputs();
void SummonPauseMenu();

#endif
