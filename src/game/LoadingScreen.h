#ifndef LOADINGSCREEN_H
#define LOADINGSCREEN_H

/* game/LoadingScreen.cpp: the loading and status screens (PS2: Bionicle.ps2/LoadingScreen.cpp;
 * PC 0x47f5b0-0x484e28). The loops get the background loader's function and call it with 0. */

typedef void LoadingBgFn(int);

void ProcessBuildInfoStage(int &Stage);
void ResetSparkleTimer();
void PlayStatusSfx(int n);
void ProcessSparkleSfx();
void LoadingScreenLoop_NoBgLoad(LoadingBgFn *dofn, int total);
void InfoScreenLoop();

#endif
