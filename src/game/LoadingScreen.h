#ifndef LOADINGSCREEN_H
#define LOADINGSCREEN_H

/* game/LoadingScreen.cpp: the loading and status screens (PS2: Bionicle.ps2/LoadingScreen.cpp;
 * PC 0x47f5b0-0x484e28). The loops get the background loader's function and call it with 0. */

#include "DynoSDK/VuVec.h"

typedef void LoadingBgFn(int);

struct bgprocinfo_s;
void LoadingScreenAck(bgprocinfo_s *info);
void ProcessBuildInfoStage(int &Stage);
void ResetSparkleTimer();
void PlayStatusSfx(int n);
void ProcessSparkleSfx();
void LoadingScreenLoop_NoBgLoad(LoadingBgFn *dofn, int total);
void InfoScreenLoop();
void LoadingScreenLoop(LoadingBgFn *dofn, int total);
void TriggerLoadingPtl(int id, VuVec *pos);

/* The status screen's stages (PS2 names and layouts; the PC's are the same). The loop owns one
 * of each as locals. Process returns the stage's wish for the status screen (0 none, 1-3
 * hold/ok flags, 8/10 etc.). */
struct NewStatusLevelBoss {
    /* 0x00 */ int Stage;
    /* 0x04 */ float Timer;
    /* 0x08 */ int Skipping;
    /* 0x0c */ int Getting;
    /* 0x10 */ float SkipTimer;
    /* 0x14 */ float ActionAmountSpeed;

    int Process(int Flags);
    void Init();
};

struct NewStatusBoss3D {
    /* 0x00 */ int Stage;
    /* 0x04 */ float Timer;
    /* 0x08 */ int Skipping;
    /* 0x0c */ float SkipTimer;
    /* 0x10 */ float ActionAmountSpeed;
    /* 0x14 */ short NewPirakaDrawAngleY;
    /* 0x18 */ float NewRotationSpeedY;
    /* 0x1c */ int NewPirakaTurnStage;
    /* 0x20 */ float NewPirakaTurnTimer;
    char pad_24[0xc];
    /* 0x30 */ VuVec NewBasePirakaPos;
    /* 0x40 */ VuVec NewBasePirakaVel;
    /* 0x50 */ int Got;
    /* 0x54 */ int Getting;
    char pad_58[0x8];

    int Process(int Flags);
    void Init();
    void Render();
};

struct NewStatusAchievements {
    /* 0x000 */ int Stage;
    /* 0x004 */ int SubStage;
    /* 0x008 */ int SubAchievementId;
    char pad_00c[0x4];
    /* 0x010 */ VuMtx SubAchievementMtx;
    /* 0x050 */ VuMtx GridMtx[7][7];
    /* 0xc90 */ float GridVelZ[7][7];
    /* 0xd54 */ short GridAngX[7][7];
    /* 0xdb6 */ short GridAngY[7][7];
    /* 0xe18 */ char NewAchievements[49];
    /* 0xe49 */ char VisualAchievements[49];
    char pad_e7a[0x2];
    /* 0xe7c */ int SubAchievementX;
    /* 0xe80 */ int SubAchievementY;
    /* 0xe84 */ float SubTimer;
    /* 0xe88 */ float Timer;
    /* 0xe8c */ float GridSize;
    /* 0xe90 */ VuVec BasePos;
    /* 0xea0 */ VuVec SubAchievementVel;
    /* 0xeb0 */ VuVec TargetBasePos;
    /* 0xec0 */ short SubAchievementAngX;
    /* 0xec2 */ short SubAchievementAngY;
    /* 0xec4 */ float SubAchievementScale;
    /* 0xec8 */ float SubAchievementVelAngX;
    /* 0xecc */ float SubAchievementVelAngY;
    /* 0xed0 */ int WibbleImpactActive;
    /* 0xed4 */ int WibbleImpactX;
    /* 0xed8 */ int WibbleImpactY;
    /* 0xedc */ int Skipping;
    /* 0xee0 */ float SkipTimer;
    char pad_ee4[0xc];

    void CalcWibbleFriendsForce(int MeX, int MeY, int ThemX, int ThemY, float ForceVal);
    void AddWibble(int Indx, float MinVal, float MaxVal);
};

#endif
