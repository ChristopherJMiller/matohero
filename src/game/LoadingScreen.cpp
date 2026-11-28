#include "effectsmgr.h"
#include "LoadingScreen.h"
#include "main.h"
#include "gamesys.h"
#include "profile.h"
#include "support.h"
#include "soundmgr.h"
#include "gui/guimaker/guimaker.h"
#include "download.h"
#include "charsys/charbase.h"
#include "numtx.h"
#include <stdio.h>

extern "C" {
#include "nuapi.h"
#include "nurndr.h"
#include "bgproc.h"
#include "nutrig.h"
#include "gamelib/audio.h"
#include "debris.h"
void NuRndrClear(int flags, unsigned int colour, float depth);
int NuRndrBeginSceneEx(int id, int layer, int mode);
}

/* game/LoadingScreen.cpp (PC 0x47f5b0-0x484e28; PS2: Bionicle.ps2/LoadingScreen.cpp). */

/* Placeholder globals of other game files. */
extern float FRAMETIME;
extern float CALCPOW_0_1f;
extern float CALCPOW_0_2f;
extern float CALCPOW_0_3f;
extern int DAT_006518f4;
/* The level boss stage's "already got it" flag (PS2 GotLevelBoss). */
// GLOBAL: BIONICLE 0x651840
int GotLevelBoss;
/* The status screen's GUI windows (found by name in the loop) and sounds (PS2 NewStatWindow[15],
 * NewStatSfx[6]). */
// GLOBAL: BIONICLE 0x651860
static GUIWindow *NewStatWindow[15];
// GLOBAL: BIONICLE 0x6518a0
static int NewStatSfx[6];
/* The debug "loop this stage" flags (PS2 LOOPLEVELBOSS, LOOPBOSS3D, LOOPLEGOCOUNT). */
// GLOBAL: BIONICLE 0x65193c
static int LOOPLEVELBOSS;
// GLOBAL: BIONICLE 0x651940
static int LOOPBOSS3D;
// GLOBAL: BIONICLE 0x651944
static int LOOPLEGOCOUNT;
/* The 3D boss stage's constants and positions (PS2 BOSS3D*, PIRAKAPREVIEWTURNTIME). */
// GLOBAL: BIONICLE 0x604b80
static float PIRAKAPREVIEWTURNTIME = 6.0f;
// GLOBAL: BIONICLE 0x604e08
static float BOSS3DOFFSIDEVAL = 3.0f;
// GLOBAL: BIONICLE 0x604e0c
static float BOSS3DUPSPEED = 6.0f;
// GLOBAL: BIONICLE 0x604e10
static float BOSS3DTOENDSPEED = 6.0f;
// GLOBAL: BIONICLE 0x604e14
static float DROPSPEEDY = -6.0f;
// GLOBAL: BIONICLE 0x604f70
static VuVecData BOSS3DMIDDLEPOS = {0.0f, -2.2f, 6.8f, 1.0f};
// GLOBAL: BIONICLE 0x604f80
static VuVecData BOSS3DSTARTPOS = {0.0f, 3.5f, 6.8f, 1.0f};
// GLOBAL: BIONICLE 0x604f90
static VuVecData BOSS3DENDPOS = {-5.5f, -4.5f, 20.0f, 1.0f};
/* Set while the stages that count lego run (PS2 BlockLegoCounter). */
// GLOBAL: BIONICLE 0x651930
static int BlockLegoCounter;
/* The lego count stage (PS2 LEGOACTIONSPEEDA, NEWLEGOACTIONSPEEDB/APEEDDELTA, LegoCountGot,
 * LegoFinishedCounting; 0x605204 is a static of Process, the counting sound's rate). */
// GLOBAL: BIONICLE 0x604e18
static float NEWLEGOACTIONSPEEDB = 1000.0f;
// GLOBAL: BIONICLE 0x604e1c
static float NEWLEGOACTIONAPEEDDELTA = 150.0f;
// GLOBAL: BIONICLE 0x605204
static float lego_sfx_rate = 0.008f;
// GLOBAL: BIONICLE 0x651910
static float LEGOACTIONSPEEDA;
// GLOBAL: BIONICLE 0x651934
int LegoCountGot;
// GLOBAL: BIONICLE 0x651938
int LegoFinishedCounting;
/* The canister stages' constants (PS2 ICONCANISTER*, GGRIDSIZE, GOLDOBJSCALE, SGRIDSIZE,
 * SILOBJSCALE) and the icon canister's position. */
// GLOBAL: BIONICLE 0x604e20
static short ICONCANISTERANGX = 0x1000;
// GLOBAL: BIONICLE 0x604e30
static float GGRIDSIZE = 0.15f;
// GLOBAL: BIONICLE 0x604e44
static float GOLDOBJSCALE = 1.0f;
// GLOBAL: BIONICLE 0x604e48
static float ICONCANISTERSCALE = 1.0f;
// GLOBAL: BIONICLE 0x604e54
static float SGRIDSIZE = 0.15f;
// GLOBAL: BIONICLE 0x604e58
static float SILOBJSCALE = 1.0f;
// GLOBAL: BIONICLE 0x604e5c
static int ICONCANISTERDRAW = 1;
// GLOBAL: BIONICLE 0x604fa0
static VuVecData ICONCANISTERPOS = {-1.2f, -0.7f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x6050d0
static VuVecData TARGETBASEPOS = {0.0f, -0.45f, 0.0f, 1.0f};
/* The achievements stage's constants (PS2 names; the PC's data keeps them in this order). */
// GLOBAL: BIONICLE 0x604e60
static float TARGETGRIDSIZE = 0.2f;
// GLOBAL: BIONICLE 0x604e64
static float SUBACHTOSCREENSPEED = 80.0f;
// GLOBAL: BIONICLE 0x604e68
static float SUBACHTOGRIDSPEED = 20.0f;
// GLOBAL: BIONICLE 0x604e6c
static float WIBBLEINTERESTINGMINVAL = 4.0f;
// GLOBAL: BIONICLE 0x604e70
static float WIBBLEINTERESTINGMAXVAL = 7.0f;
// GLOBAL: BIONICLE 0x604e74
static float WIBBLEHITSCREENMINVAL = 7.0f;
// GLOBAL: BIONICLE 0x604e78
static float WIBBLEHITSCREENMAXVAL = 15.0f;
// GLOBAL: BIONICLE 0x604e7c
static float WIBBLEHITGRIDMINVAL = 7.0f;
// GLOBAL: BIONICLE 0x604e80
static float WIBBLEHITGRIDMAXVAL = 15.0f;
// GLOBAL: BIONICLE 0x604e84
static float CLOSEZVAL = -0.25f;
// GLOBAL: BIONICLE 0x604e88
static float MAXWIBBLEVAL = 3.0f;
// GLOBAL: BIONICLE 0x604e8c
static float FORCEVALA = -4.0f;
// GLOBAL: BIONICLE 0x604e90
static float FORCEVALB = 1.0f;
// GLOBAL: BIONICLE 0x604e94
static float FORCEVALC = 0.707f;
// GLOBAL: BIONICLE 0x604e98
static float VALTESTY = 2.0f;
// GLOBAL: BIONICLE 0x604e9c
static float VALTESTX = 2.0f;
// GLOBAL: BIONICLE 0x604ea0
static short NEWANGOFFY = -16384;
// GLOBAL: BIONICLE 0x604ea4
static short NEWANGOFFX = -16384;
// GLOBAL: BIONICLE 0x604ea8
static float TIMEACHWAIT2 = 1.75f;
// GLOBAL: BIONICLE 0x604eac
static float GRIDUPSPEED = 1.0f;
// GLOBAL: BIONICLE 0x604eb0
static float GRIDSTOPY = -0.1f;
// GLOBAL: BIONICLE 0x604eb4
static float WIBBLEINTERESTTIMEA = 5.0f;
// GLOBAL: BIONICLE 0x604eb8
static float WIBBLEINTERESTTIMEB = 7.0f;
// GLOBAL: BIONICLE 0x6050f0
static VuVecData TARGETSCREENPOS = {0.0f, 3.75f, -16.0f, 1.0f};
// GLOBAL: BIONICLE 0x605100
static VuVecData STARTSCREENPOS = {0.0f, 8.0f, 20.0f, 1.0f};
// GLOBAL: BIONICLE 0x651978
static int FORCELOOPACH;
// GLOBAL: BIONICLE 0x604ebc
static float ACHOBJSCALE = 0.94f;
// GLOBAL: BIONICLE 0x604ec0
static float QUESTIONOFF = 0.1f;
/* A debug draw of the screen target (PS2 DRAWTARGETPOS, ANGX/ANGY/ANGZ). */
// GLOBAL: BIONICLE 0x651968
static short ANGX;
// GLOBAL: BIONICLE 0x65196c
static short ANGY;
// GLOBAL: BIONICLE 0x651970
static short ANGZ;
// GLOBAL: BIONICLE 0x651974
static int DRAWTARGETPOS;
// GLOBAL: BIONICLE 0x651948
float NewStatus_NewAchievementAlpha;
// GLOBAL: BIONICLE 0x604fb0
static VuVecData GoldTargetBase = {-1.1f, 0.9f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x605040
static VuVecData SilverTargetBase = {-1.1f, 0.9f, 0.0f, 1.0f};
/* Where the gold canisters' masks sit (PS2 MASKPOS1-4). */
// GLOBAL: BIONICLE 0x604fc0
static VuVecData MASKPOS1 = {0.95f, -0.5f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604fd0
static VuVecData MASKPOS2 = {1.25f, -0.5f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604fe0
static VuVecData MASKPOS3 = {0.95f, -0.8f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604ff0
static VuVecData MASKPOS4 = {1.25f, -0.8f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604e24
static float ICONCANISTERANGYSPEED = 65536.0f;
// GLOBAL: BIONICLE 0x604e28
static float ICONCANISTERANGYSPEEDSLOW = 32768.0f;
// GLOBAL: BIONICLE 0x65194c
float NewStatus_NewCanisterAlpha;
// GLOBAL: BIONICLE 0x651950
int NewStatus_NewCanisterPulse;
// GLOBAL: BIONICLE 0x651848
int GoldCanistersGot[5];
/* VuMtx's member-wise copy (the PS2's operator=). */
static __inline void CopyMtx(VuMtx *Dest, VuMtx *Src) {
    Dest->m[0][0] = Src->m[0][0];
    Dest->m[0][1] = Src->m[0][1];
    Dest->m[0][2] = Src->m[0][2];
    Dest->m[0][3] = Src->m[0][3];
    Dest->m[1][0] = Src->m[1][0];
    Dest->m[1][1] = Src->m[1][1];
    Dest->m[1][2] = Src->m[1][2];
    Dest->m[1][3] = Src->m[1][3];
    Dest->m[2][0] = Src->m[2][0];
    Dest->m[2][1] = Src->m[2][1];
    Dest->m[2][2] = Src->m[2][2];
    Dest->m[2][3] = Src->m[2][3];
    Dest->m[3][0] = Src->m[3][0];
    Dest->m[3][1] = Src->m[3][1];
    Dest->m[3][2] = Src->m[3][2];
    Dest->m[3][3] = Src->m[3][3];
}
/* The gold canisters' flight (PS2 CANTARGSTART/END, SUBCANTOSCREENSPEED, SUBCANTOGRIDSPEED,
 * DELTAANGX, GOLDTIMECANWAIT2, FORCELOOPGCAN). */
// GLOBAL: BIONICLE 0x605000
static VuVecData CANTARGSTART = {0.0f, 0.0f, 20.0f, 1.0f};
// GLOBAL: BIONICLE 0x605010
static VuVecData CANTARGEND = {0.0f, 0.0f, -2.75f, 1.0f};
// GLOBAL: BIONICLE 0x604e2c
static float GOLDTIMECANWAIT2 = 1.0f;
// GLOBAL: BIONICLE 0x604e38
static float SUBCANTOSCREENSPEED = 30.0f;
// GLOBAL: BIONICLE 0x604e3c
static float SUBCANTOGRIDSPEED = 4.0f;
// GLOBAL: BIONICLE 0x604e40
static float DELTAANGX = 65536.0f;
// GLOBAL: BIONICLE 0x65195c
static int FORCELOOPGCAN;
/* The silver canisters' flight (PS2 SCANTARGSTART/END, SILVCANPTLPOSA-E, TIMECANWAIT2,
 * SCREENBLIPSIZE, BLIPNOW, FORCELOOPSCAN). */
// GLOBAL: BIONICLE 0x605050
static VuVecData SCANTARGSTART = {0.0f, 0.0f, 20.0f, 1.0f};
// GLOBAL: BIONICLE 0x605060
static VuVecData SCANTARGEND = {0.0f, 0.0f, -2.75f, 1.0f};
// GLOBAL: BIONICLE 0x605070
static VuVecData SILVCANPTLPOSA = {-1.25f, -0.75f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x605080
static VuVecData SILVCANPTLPOSB = {-0.95f, -0.75f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x605090
static VuVecData SILVCANPTLPOSC = {-1.25f, -0.45f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x6050a0
static VuVecData SILVCANPTLPOSD = {-0.95f, -0.45f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x6050b0
static VuVecData SILVCANPTLPOSE = {-1.1f, -0.6f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604e4c
static float TIMECANWAIT2 = 1.0f;
// GLOBAL: BIONICLE 0x604e50
static float SCREENBLIPSIZE = 0.8f;
// GLOBAL: BIONICLE 0x651960
static float BLIPNOW;
// GLOBAL: BIONICLE 0x651964
static int FORCELOOPSCAN;
// GLOBAL: BIONICLE 0x651954
float NewStatus_NewGoldCanisterAlpha;
// GLOBAL: BIONICLE 0x651958
int NewStatus_NewGoldCanisterPulse;

extern VuVecData v100;
extern VuVecData v010;
extern VuVecData v001;

/* VuVec::Magnitude as the out-of-line function (player.cpp, 0x48e980). */
float VuVecMagOut(VuVec *v);

/* VuVec::Magnitude, inlined (SSE inline assembly on PC); NewStatusSilverCanisters::SubProcess expands it. */
__inline float VuVecLength(VuVec *v) {
    float result;

    __asm {
        mov eax, v
        movaps xmm0, [eax]
        mulps xmm0, xmm0
        movaps xmm1, xmm0
        shufps xmm1, xmm1, 0x55
        addss xmm0, xmm1
        movhlps xmm1, xmm0
        addss xmm0, xmm1
        sqrtss xmm0, xmm0
        movss result, xmm0
    }
    return result;
}

/* Set once the whole status screen has finished (PS2 NewStatusAllDone). */
// GLOBAL: BIONICLE 0x65192c
int NewStatusAllDone;
/* How many canisters there are in the level's set, and which of them the player has (PS2
 * NumSilverCanisters/SilverCanistersGot, NumGoldCanisters). */
// GLOBAL: BIONICLE 0x651834
int NumSilverCanisters;
// GLOBAL: BIONICLE 0x651838
int NumGoldCanisters;
// GLOBAL: BIONICLE 0x6518bc
int SilverCanistersGot[5];
/* The level boss stage's particle bursts (PS2 LEVBOSSPTLPOSA-E). */
// GLOBAL: BIONICLE 0x604f20
static float LEVBOSSPTLPOSA[4] = {-1.25f, 0.2f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604f30
static float LEVBOSSPTLPOSB[4] = {-0.95f, 0.2f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604f40
static float LEVBOSSPTLPOSC[4] = {-1.25f, -0.2f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604f50
static float LEVBOSSPTLPOSD[4] = {-0.95f, -0.2f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604f60
static float LEVBOSSPTLPOSE[4] = {-1.1f, 0.0f, 0.0f, 1.0f};
int ZonePirakaType(int slot);
void TidyMtx(VuMtx *Mtx);
extern unsigned int DAT_006518d4;
/* The loading stage counter the background load's callers step (volatile in the original: every
 * access is a memory access). */
// GLOBAL: BIONICLE 0x6518d8
volatile int DAT_006518d8;
extern int DAT_0065183c;
extern float DAT_00604de8;

/* This file's statics (the PS2's SparkleTimer and SfxId1..6). */
// GLOBAL: BIONICLE 0x6518fc
float SparkleTimer;
// GLOBAL: BIONICLE 0x604db0
int SfxId1 = -1;
// GLOBAL: BIONICLE 0x604db4
int SfxId2 = -1;
// GLOBAL: BIONICLE 0x604db8
int SfxId3 = -1;
// GLOBAL: BIONICLE 0x604dbc
int SfxId4 = -1;
// GLOBAL: BIONICLE 0x604dc0
int SfxId5 = -1;
// GLOBAL: BIONICLE 0x604dc4
int SfxId6 = -1;

/* The matrix product at 0x47f420 (an inline VuMtx multiply, one copy per file): dst = A * B,
 * rotation and translation only. Same code as download.cpp's and GenWeapon.cpp's. */
// FUNCTION: BIONICLE 0x47f420
static void MtxMul(VuMtx *dst, VuMtx *A, VuMtx *B) {
    VuMtx R;

    R.m[0][3] = 0.0f;
    R.m[1][3] = 0.0f;
    {float x = A->m[0][0] * B->m[0][0]; float y = A->m[0][2] * B->m[2][0]; float z = B->m[1][0] * A->m[0][1]; R.m[0][0] = x + y + z;}
    {float x = A->m[0][2] * B->m[2][1]; float y = B->m[1][1] * A->m[0][1]; float z = B->m[0][1] * A->m[0][0]; R.m[0][1] = x + y + z;}
    {float x = B->m[2][2] * A->m[0][2]; float y = B->m[1][2] * A->m[0][1]; float z = A->m[0][0] * B->m[0][2]; R.m[0][2] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][0]; float y = A->m[1][0] * B->m[0][0]; float z = A->m[1][1] * B->m[1][0]; R.m[1][0] = x + y + z;}
    {float x = A->m[1][2] * B->m[2][1]; float y = A->m[1][1] * B->m[1][1]; float z = B->m[0][1] * A->m[1][0]; R.m[1][1] = x + y + z;}
    {float x = A->m[1][1] * B->m[1][2]; float y = A->m[1][0] * B->m[0][2]; float z = A->m[1][2] * B->m[2][2]; R.m[1][2] = x + y + z;}
    {float x = A->m[2][2] * B->m[2][0]; float y = A->m[2][0] * B->m[0][0]; float z = B->m[1][0] * A->m[2][1]; R.m[2][0] = x + y + z;}
    {float x = A->m[2][2] * B->m[2][1]; float y = B->m[0][1] * A->m[2][0]; float z = B->m[1][1] * A->m[2][1]; R.m[2][1] = x + y + z;}
    {float x = B->m[1][2] * A->m[2][1]; float y = A->m[2][0] * B->m[0][2]; float z = A->m[2][2] * B->m[2][2]; R.m[2][2] = x + y + z;}
    {float x = A->m[3][1] * B->m[1][0]; float y = A->m[3][2] * B->m[2][0]; float z = A->m[3][0] * B->m[0][0]; R.m[3][0] = x + y + z + B->m[3][0];}
    {float x = A->m[3][1] * B->m[1][1]; float y = A->m[3][0] * B->m[0][1]; float z = A->m[3][2] * B->m[2][1]; R.m[3][1] = x + y + z + B->m[3][1];}
    {float x = A->m[3][0] * B->m[0][2]; float y = B->m[2][2] * A->m[3][2]; float z = B->m[1][2] * A->m[3][1]; R.m[3][2] = x + y + z + B->m[3][2];}
    R.m[2][3] = 0.0f;
    R.m[3][3] = 1.0f;
    NuMtxCopy((NUMTX *)dst, (NUMTX *)&R);
}

/* The PS2's point of interest ids of the loading Piraka's head and weapon, the spine's joint
 * order, the angles the preview turns through and the draw angle (PS2 LOADINGPOIIDHEAD/WEAPON,
 * SpineJointConversion, PIRAKAPREVIEWANGSYA/B/C, PIRAKADRAWANGX). */
VuMtx *CalcPoiMtx(NUHGOBJ *GObj, VuMtx *MtxArray, int Id);
extern int SpineJointConversion[20];
// GLOBAL: BIONICLE 0x604b74
static int LOADINGPOIIDHEAD = 6;
// GLOBAL: BIONICLE 0x604b78
static int LOADINGPOIIDWEAPON = 5;
// GLOBAL: BIONICLE 0x604b84
static short PIRAKAPREVIEWANGSYA[4] = {0x1000, -0x1000, 0x1000, -0x1000};
// GLOBAL: BIONICLE 0x604b8c
static short PIRAKAPREVIEWANGSYB[4] = {0x1000, 0x4800, -0x4800, -0x1000};
// GLOBAL: BIONICLE 0x604b94
static short PIRAKAPREVIEWANGSYC[4] = {0x1000, 0x5800, -0x6800, -0x1000};
// GLOBAL: BIONICLE 0x6518f8
static short PIRAKADRAWANGX;

/* A matrix with a constructor: the PS2's VuMtx array locals get a vector constructor
 * iterator (the empty constructor 0x48b330). The constructor is only declared here: an empty
 * body in this file would let the compiler drop the iterator call, and the original's linker
 * folded it into VuVec's empty constructor, so the symbol is an alias of that one. */
struct LoadMtx : VuMtx {
    LoadMtx();
};
#pragma comment(linker, "/alternatename:??0LoadMtx@@QAE@XZ=??0VuVec@@QAE@XZ")

/* The background load's ack function: the load has finished. */
// FUNCTION: BIONICLE 0x47f5a0
void LoadingScreenAck(bgprocinfo_s *info) {
    DAT_0065183c = 1;
}

/* Debug build info: a pad combination ready (PS2 build stage 11) turns on the build info
 * screens. */
// FUNCTION: BIONICLE 0x47f5b0
void ProcessBuildInfoStage(int &Stage) {
    if (jpad[0] != NULL && DAT_006518f4 != 0) {
        Stage = 11;
        if ((jpad[0]->paddata & 4) != 0) {
            if ((jpad[0]->paddata & 1) != 0 && (jpad[0]->paddata & 8) != 0 && (jpad[0]->paddata & 2) != 0) {
                if ((jpad[0]->paddata & 0x100) != 0) {
                    Game.BuildInfo = 60;
                }
                if ((jpad[0]->paddata & 0x200) != 0 && (jpad[0]->paddata & 0x400) != 0) {
                    Game.BuildInfo = 60;
                    Game.GenFlags[0x4d] = 1;
                    Game.GenFlags[0x6a] = 1;
                }
                if ((jpad[0]->paddata & 0x10) != 0) {
                    Game.BuildInfo = 60;
                    Game.GenFlags[0x78] = 1;
                }
                if ((jpad[0]->paddata & 0x20) != 0) {
                    Game.BuildInfo = 60;
                    Game.GenFlags[2] = 1;
                }
                if ((jpad[0]->paddata & 0x80) != 0) {
                    Game.BuildInfo = 60;
                    Game.GenFlags[0x74] = 1;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x47f690
void ResetSparkleTimer() {
    SparkleTimer = 0.4f;
}

// FUNCTION: BIONICLE 0x47f6a0
void PlayStatusSfx(int n) {
    if (n == 0) {
        PlaySfxById(SfxId1, NULL);
    } else if (n == 1) {
        PlaySfxById(SfxId2, NULL);
    } else if (n == 2) {
        PlaySfxById(SfxId3, NULL);
    } else if (n == 3) {
        PlaySfxById(SfxId4, NULL);
    } else if (n == 4) {
        PlaySfxById(SfxId5, NULL);
    }
}

// FUNCTION: BIONICLE 0x47f720
void ProcessSparkleSfx() {
    if (SfxId1 == -1) {
        // STRING: BIONICLE 0x5cb0a4
        SfxId1 = GetSfxId("Shop_Buy_Cheat");
    }
    if (SfxId2 == -1) {
        // STRING: BIONICLE 0x5d4464
        SfxId2 = GetSfxId("canister_hit_screen");
    }
    if (SfxId3 == -1) {
        // STRING: BIONICLE 0x5d4454
        SfxId3 = GetSfxId("level_unlock");
    }
    if (SfxId4 == -1) {
        // STRING: BIONICLE 0x5d4448
        SfxId4 = GetSfxId("pu_counter");
    }
    if (SfxId5 == -1) {
        // STRING: BIONICLE 0x5d4434
        SfxId5 = GetSfxId("canister_fill_slot");
    }
    if (SfxId6 == -1) {
        // STRING: BIONICLE 0x5d4420
        SfxId6 = GetSfxId("StatusScreenLoop");
    }
    SetSoundBitsBySingleId(SfxId1, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId2, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId3, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId4, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId5, SetSfxBit_On);
    SetSoundBitsBySingleId(SfxId6, SetSfxBit_On);
    if (theSoundManager != NULL) {
        theSoundManager->ProcessEvenWhenPaused(NULL, NULL);
    }
}

// FUNCTION: BIONICLE 0x47f840
void LoadingScreenLoop_NoBgLoad(LoadingBgFn *dofn, int total) {
    int exitTimer;
    int wide;
    GUIMaker *gm;

    TheProfile.OkToCheckHardware = 1;
    // STRING: BIONICLE 0x5d4478
    theGuiMaker->ActivateWindow("LoadingNoBgLoad", 1);
    DAT_006518d8 = 100;
    exitTimer = 30;
    do {
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
        NuFrameBegin();
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, DAT_006518d4, 1.0f);
        if (theGuiMaker != NULL) {
            wide = TheProfile.GetPrefWideScreen();
            gm = theGuiMaker;
            gm->m_Widescreen = wide;
            gm->m_WideMultiplier = wide != 0 ? 0.75f : 1.0f;
            theGuiMaker->Render();
        }
        NuRndrEndScene();
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
        exitTimer--;
    } while (exitTimer != 0);
    dofn(0);
    DAT_0065183c = 1;
    theGuiMaker->CloseAllWindows(NULL);
    theCutSceneManager->FadeIn(1);
    exitTimer = 30;
    do {
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
        NuFrameBegin();
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, DAT_006518d4, 1.0f);
        if (theGuiMaker != NULL) {
            theGuiMaker->Render();
        }
        NuRndrEndScene();
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
        exitTimer--;
    } while (exitTimer != 0);
}

// FUNCTION: BIONICLE 0x47f9b0
void InfoScreenLoop() {
    float HardwareTimer;

    HardwareTimer = DAT_00604de8;
    Game.Display();
    if (theGuiMaker != NULL) {
        theGuiMaker->ActivateWindow("Splash", 1);
    }
    FRAMETIME = 0.1f;
    Game.InsidePreLoop = 0;
    while (theGuiMaker->AnyWindowsActive() != 0) {
        NuFrameBegin();
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, DAT_006518d4, 1.0f);
        if (theGuiMaker != NULL) {
            theGuiMaker->Render();
        }
        NuRndrEndScene();
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
        ProcessInputs();
        if (ProcessTimer(HardwareTimer) != 0) {
            Game.OkToCheckHardware();
            Game.InsidePreLoop = 1;
        }
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
    }
}

/* One entry of the intro's load order (PS2 LOADITEM; Type 1 is a static screen). */
struct LOADITEM {
    char *Name;
    int Type;
    float Time;
    int CanSkip;
};
/* The PC's intro screens (the table the PS2 calls LoadOrder_PC; the names were left out). */
// GLOBAL: BIONICLE 0x605160
static LOADITEM LoadOrder_PC[3] = {{NULL, 1, 5.0f, 0}, {NULL, 1, 20.0f, 0}, {NULL, 0, 0.0f, 0}};
// GLOBAL: BIONICLE 0x604dec
static LOADITEM *CurrentLoadItem = LoadOrder_PC;
// GLOBAL: BIONICLE 0x651924
static LOADITEM *LastLoadItem;
// GLOBAL: BIONICLE 0x651844
static float LoadItemTimer;
/* The progress through the intro (PS2 LoadDebug: written at each step of the loop). */
// GLOBAL: BIONICLE 0x651928
float LoadDebug;
// GLOBAL: BIONICLE 0x651918
int DAT_00651918;
// GLOBAL: BIONICLE 0x651920
int DAT_00651920;
// GLOBAL: BIONICLE 0x652558
int DAT_00652558;
// GLOBAL: BIONICLE 0x6518e4
static int BuildInfoStage;
/* GuiGame.cpp's tooltip icons (0x65081c-0x650828), cleared by the intro loop. */
extern GUIIcon *TooltipIconFire;
extern GUIIcon *TooltipIconChange;
extern GUIIcon *TooltipIconConst;
extern GUIIcon *TooltipIconGold;
extern GUIWindow *DAT_00651738;
extern float DAT_0065173c;
extern unsigned int DAT_0064eccc;
extern VARIPTR *DAT_0064ecd0;
extern int LoadingProgress;
extern "C" void DrawMenu(int paused);

// FUNCTION: BIONICLE 0x47faa0
void LoadingScreenLoop_MainIntro(LoadingBgFn *dofn, int total) {
    struct {
        float AlphaTestVal;
        char *List[8];
    } Intro;
    int NumStaticScreens;
    LOADITEM *LoadItem;
    int Finished = 0;
    int Done = 0;
    int AlmostFinished = 0;
    float FadeTimer = 0.0f;
    int RequestedAutoSave;
    int WindowsClosed;
    int CheckHardware;
    int WaitHardware;
    int Toggle;
    int NextSlot[2];
    GUIWindow *StatWindow[21];
    int i;
    int wide;
    GUIMaker *gm;

    Intro.AlphaTestVal = 10.0f;
    DAT_006518d8 = 0;
    DAT_00651918 = 0;
    Game.LoadingScreenCurrentSlotA = -1;
    Game.LoadingScreenCurrentSlotB = 0;
    DAT_00651738 = theGuiMaker->FindWindow("CustomFade", 1);
    if (DAT_00651738 != NULL) {
        DAT_00651738->Activate(0);
    }
    DAT_0065173c = 0.0f;
    LoadItem = CurrentLoadItem;
    NumStaticScreens = 0;
    while (LoadItem->Name != NULL && NumStaticScreens < 8) {
        if (LoadItem->Type == 1) {
            Intro.List[NumStaticScreens] = LoadItem->Name;
            NumStaticScreens++;
        }
        LoadItem++;
    }
    Game.LoadLoadingScreen(Intro.List, Game.LoadingScreenMtl, Game.LoadingScreenTexId, NumStaticScreens, (int)DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, NumStaticScreens << 21, &Game.LoadingScreenBufferStart, &Game.LoadingScreenBufferEnd, &Game.LoadingMasksPntr);
    for (i = 0; i < 21; i++) {
        StatWindow[i] = NULL;
    }
    DAT_00652558 = total;
    WaitHardware = 1;
    LoadDebug = 1.0f;
    Game.Field438 = 1;
    RequestedAutoSave = 0;
    WindowsClosed = 0;
    CheckHardware = 0;
    LoadingProgress = 0;
    DAT_0065183c = 0;
    // STRING: BIONICLE 0x5d44ac
    StatWindow[0] = theGuiMaker->FindWindow("LoadingMainA", 1);
    // STRING: BIONICLE 0x5d449c
    StatWindow[1] = theGuiMaker->FindWindow("LoadingMainB", 1);
    StatWindow[2] = theGuiMaker->FindWindow("LoadingInfo", 1);
    // STRING: BIONICLE 0x5d4488
    StatWindow[9] = theGuiMaker->FindWindow("StatusLoadingBar", 1);
    theGuiMaker->CloseAllWindowsImmediately(NULL);
    if (StatWindow[0] != NULL) {
        StatWindow[0]->Activate(1);
    }
    if (StatWindow[2] != NULL) {
        StatWindow[2]->Activate(1);
    }
    bgPostRequest((bgprocdofn *)dofn, (bgprocackfn *)LoadingScreenAck, NULL, 0);
    NextSlot[0] = 0;
    NextSlot[1] = -1;
    Toggle = 0;
    theGuiMaker->ActivateWindow("LegalPC", 1);
    if (StatWindow[9] != NULL) {
        StatWindow[9]->Activate(1);
    }
    do {
        LoadDebug = 2.0f;
        if (CurrentLoadItem->Name != NULL) {
            if (CurrentLoadItem != LastLoadItem) {
                if (theGuiMaker->FindWindow("LegalPC", 1) != NULL && theGuiMaker->FindWindow("LegalPC", 1)->active && LastLoadItem != NULL) {
                    theGuiMaker->FindWindow("LegalPC", 1)->ActivateWithoutAnim(0);
                }
                Toggle = 1 - Toggle;
                LoadItemTimer = CurrentLoadItem->Time;
                LastLoadItem = CurrentLoadItem;
                if (StatWindow[0] != NULL) {
                    StatWindow[0]->Activate(Toggle);
                }
                if (StatWindow[1] != NULL) {
                    StatWindow[1]->Activate(Toggle == 0);
                }
                NextSlot[Toggle] += 2;
            }
            if (ProcessTimer(LoadItemTimer) != 0) {
                CurrentLoadItem++;
            }
            if (StatWindow[0] == NULL || !StatWindow[0]->active) {
                Game.LoadingScreenCurrentSlotA = NextSlot[0];
            }
            if (StatWindow[1] == NULL || !StatWindow[1]->active) {
                Game.LoadingScreenCurrentSlotB = NextSlot[1];
            }
        }
        if (DAT_006518d8 >= 2 || DAT_0065183c != 0) {
            if (RequestedAutoSave == 0 && DAT_00651918 == 1) {
                RequestedAutoSave = 1;
                TheProfile.PleaseAutoSaveGame = 1;
                TheProfile.SaveLoadInProgress = 1;
            }
            AlmostFinished = 1;
        }
        LoadDebug = 4.0f;
        if (WindowsClosed != 0 || (CheckHardware == 0 && (AlmostFinished == 0 || (jpad[0] != NULL && (jpad[0]->paddata & 0x40) != 0)))) {
            CheckHardware = 0;
        } else {
            CheckHardware = 1;
        }
        if (StatWindow[9] != NULL && (CurrentLoadItem == NULL || CurrentLoadItem->Name == NULL)) {
            StatWindow[9]->Activate(AlmostFinished == 0);
        }
        LoadDebug = 6.0f;
        if (DAT_006518d8 >= 2 && WaitHardware == 0) {
            if (StatWindow[0] != NULL) {
                StatWindow[0]->Activate(0);
            }
            if (StatWindow[1] != NULL) {
                StatWindow[1]->Activate(0);
            }
            if (Game.LevelsAvailable->AllMem[Game.LevelsAvailable->CurrentLevelSlot] == 0) {
                DAT_006518d8 = 50;
            } else if ((StatWindow[0] == NULL || !StatWindow[0]->active) && (StatWindow[1] == NULL || !StatWindow[1]->active)) {
                DAT_006518d8++;
            }
            if (StatWindow[2] != NULL) {
                StatWindow[2]->Activate(0);
            }
        }
        LoadDebug = 8.0f;
        if (AlmostFinished != 0 && WindowsClosed == 0 && WaitHardware == 0) {
            for (i = 0; i < 21; i++) {
                if (StatWindow[i] != NULL) {
                    StatWindow[i]->Activate(0);
                }
            }
            WindowsClosed = 1;
        }
        LoadDebug = 9.0f;
        if (AlmostFinished != 0 && DAT_00651738 != NULL) {
            DAT_00651738->Activate(1);
            FadeTimer = FRAMETIME + FRAMETIME + FadeTimer;
            DAT_0065173c = FadeTimer;
            if (FadeTimer > 1.0f) {
                DAT_0065173c = 1.0f;
            }
        }
        if (Done == 0 && WindowsClosed != 0 && Game.LoadingScreenMtl[0] == NULL) {
            Done = 1;
            for (i = 0; i < 21; i += 3) {
                if (StatWindow[i] != NULL && StatWindow[i]->active) {
                    Done = 0;
                }
                if (StatWindow[i + 1] != NULL && StatWindow[i + 1]->active) {
                    Done = 0;
                }
                if (StatWindow[i + 2] != NULL && StatWindow[i + 2]->active) {
                    Done = 0;
                }
            }
            if (Done != 0) {
                theCutSceneManager->FadeIn(1);
            }
        }
        LoadDebug = 10.0f;
        if (Done != 0 && DAT_0065183c != 0) {
            Finished = 1;
        }
        ProcessInputs();
        ProcessBuildInfoStage(BuildInfoStage);
        LoadDebug = 13.0f;
        if (CheckHardware != 0) {
            Game.OkToCheckHardware();
        }
        if (Game.HardwareCheckCompleted() != 0) {
            WaitHardware = 0;
        }
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
        LoadDebug = 16.0f;
        NuFrameBegin();
        LoadDebug = 17.0f;
        NuRndrBeginSceneEx(1, 2, 1);
        LoadDebug = 19.0f;
        if (theGuiMaker != NULL) {
            wide = TheProfile.GetPrefWideScreen();
            gm = theGuiMaker;
            gm->m_Widescreen = wide;
            gm->m_WideMultiplier = wide != 0 ? 0.75f : 1.0f;
            theGuiMaker->Render();
        }
        if (Game.BlockingTrcMenu(0) == 0) {
            DrawMenu(0);
        }
        LoadDebug = 22.0f;
        NuRndrEndScene();
        LoadDebug = 23.0f;
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
    } while (Finished == 0);
    TooltipIconFire = NULL;
    TooltipIconChange = NULL;
    TooltipIconConst = NULL;
    TooltipIconGold = NULL;
    Game.Field438 = 0;
    Game.GenFlags[0x72] = 1;
    LoadDebug = 25.0f;
}

/* Level-complete sparkle: a debris burst (page spblastsilver/gold/all) at pos, scaled down. */
// GLOBAL: BIONICLE 0x605200
static float status_debris_fudge = 0.95f;

// FUNCTION: BIONICLE 0x480220
void TriggerLoadingPtl(int id, VuVec *pos) {
    int type;
    int key;
    VuVec adjusted_pos;

    switch (id) {
    case 0:
        // STRING: BIONICLE 0x5d44bc
        type = LookupDebrisEffectPage("spblastsilver", 0);
        break;
    case 1:
        // STRING: BIONICLE 0x5d44cc
        type = LookupDebrisEffectPage("spblastgold", 0);
        break;
    case 2:
        // STRING: BIONICLE 0x5d44d8
        type = LookupDebrisEffectPage("spblastall", 0);
        break;
    default:
        return;
    }
    if (type >= 0 && pos != NULL) {
        *(int *)&adjusted_pos.x = *(int *)&pos->x;
        *(int *)&adjusted_pos.y = *(int *)&pos->y;
        *(int *)&adjusted_pos.z = *(int *)&pos->z;
        adjusted_pos.z = adjusted_pos.z - 0.1f;
        adjusted_pos.x = status_debris_fudge * adjusted_pos.x;
        adjusted_pos.y = status_debris_fudge * adjusted_pos.y;
        key = -1;
        *(int *)&adjusted_pos.w = *(int *)&pos->w;
        AddFiniteShotDebrisEffect(&key, type, (NUVEC *)&adjusted_pos, 1);
    }
}

/* The plain loading screen: posts the load and presents empty frames until it is acked. */
// FUNCTION: BIONICLE 0x480170
void LoadingScreenLoop(LoadingBgFn *dofn, int total) {
    DAT_006518d8 = 0;
    DAT_0065183c = 0;
    Game.Field438 = 1;
    bgPostRequest((bgprocdofn *)dofn, (bgprocackfn *)LoadingScreenAck, NULL, 0);
    if (DAT_0065183c == 0) {
        do {
            if (DAT_006518d8 >= 2) {
                DAT_006518d8 = 100;
            }
            if (DAT_006518d8 >= 5) {
                Game.ScriptPrint = 0;
            }
            NuFrameBegin();
            NuRndrBeginSceneEx(1, 2, 1);
            NuRndrEndScene();
            FRAMETIME = NuFrameEnd();
            CalcFrameTimes();
        } while (DAT_0065183c == 0);
    }
    Game.Field438 = 0;
    Game.GenFlags[0x72] = 1;
}

// FUNCTION: BIONICLE 0x4802d0
void NewStatusLevelBoss::Init() {
    int InZoneIndx;

    Stage = 0;
    Skipping = 0;
    SkipTimer = 0.0f;
    InZoneIndx = Game.LevelsAvailable->LevelTypeSlot[Game.LastLevelPlayed];
    if (TheProfile.LevelsCompleted[Game.LevelsAvailable->CompletionId[Game.LastLevelPlayed]] != 0 && (InZoneIndx == 0 || InZoneIndx == 2)) {
        GotLevelBoss = 1;
    } else {
        GotLevelBoss = 0;
    }
    Getting = (InZoneIndx == 0 || InZoneIndx == 2) ? 1 : 0;
    if (GotLevelBoss != 0) {
        Getting = 1;
    }
    Game.LastUnlockedChar = Game.LevelsAvailable->UnlockCharId[Game.LastLevelPlayed];
    if (Game.LastUnlockedChar == -1) {
        Getting = 0;
        GotLevelBoss = 0;
    }
}

// FUNCTION: BIONICLE 0x480360
int NewStatusLevelBoss::Process(int Flags) {
    int Ret;

    Ret = 0;
    if ((Flags & 1) != 0) {
        if (GotLevelBoss == 0) {
            PlaySfxById(NewStatSfx[1], NULL);
            PlaySfxById(NewStatSfx[2], NULL);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSA);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSB);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSC);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSD);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSE);
        }
        GotLevelBoss = Getting;
        Skipping = 1;
    }
    switch (Stage) {
    case 1:
        if (GotLevelBoss != 0) {
            if (NewStatWindow[7] != NULL) {
                NewStatWindow[7]->Activate(1);
            }
            Timer = 2.0f;
            Stage = 5;
            break;
        }
        if (Getting != 0) {
            if (NewStatWindow[7] != NULL) {
                NewStatWindow[7]->Activate(1);
            }
            if (NewStatWindow[8] != NULL) {
                NewStatWindow[8]->Activate(1);
            }
            if (NewStatWindow[9] != NULL) {
                NewStatWindow[9]->Activate(1);
            }
            Timer = 2.0f;
            Stage++;
        } else {
            Ret = 8;
        }
        break;
    case 2:
        Ret = 1;
        if (Timer < 1.75f) {
            Ret = 3;
        }
        if (ProcessTimer(Timer) != 0 || Skipping != 0) {
            PlaySfxById(NewStatSfx[1], NULL);
            PlaySfxById(NewStatSfx[2], NULL);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSA);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSB);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSC);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSD);
            TriggerLoadingPtl(0, (VuVec *)LEVBOSSPTLPOSE);
            GotLevelBoss = Getting;
            Timer = 3.0f;
            Stage++;
        }
        break;
    case 3:
        Ret = 3;
        if (ProcessTimer(Timer) != 0 || Skipping != 0) {
            if (NewStatWindow[9] != NULL) {
                NewStatWindow[9]->Activate(0);
            }
            if (NewStatWindow[8] != NULL) {
                NewStatWindow[8]->Activate(0);
            }
            Timer = 1.0f;
            Stage++;
        }
        break;
    case 4:
        Stage++;
        break;
    case 5:
        Ret = 2;
        if (ProcessTimer(Timer) != 0 || (Skipping != 0 && Timer < 0.75f)) {
            if (Skipping == 0 && LOOPLEVELBOSS != 0 && Getting != 0) {
                Stage = 1;
                GotLevelBoss = 0;
            } else {
                Ret = 10;
            }
        } else {
            Ret = 3;
        }
        break;
    }
    if (Stage != 0) {
        if (Getting != 0 && NewStatWindow[7] != NULL) {
            NewStatWindow[7]->Activate(1);
        }
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x480610
void NewStatusBoss3D::Init() {
    int CompletionId;
    int ZoneType;

    Stage = 0;
    Skipping = 0;
    SkipTimer = 0.0f;
    CompletionId = Game.LevelsAvailable->CompletionId[Game.LastLevelPlayed];
    Got = TheProfile.LevelsCompleted[CompletionId];
    ZoneType = Game.LevelsAvailable->LevelType[Game.LastLevelPlayed];
    ZoneType = ZonePirakaType(ZoneType);
    Getting = TheProfile.IsPirakaPending(ZoneType + -6);
    if (Got != 0) {
        Getting = 1;
    }
    if (Game.LevelsAvailable->LevelTypeSlot[Game.LastLevelPlayed] != 3 && CompletionId != 0x19) {
        Getting = 0;
        Got = 0;
    }
}

// FUNCTION: BIONICLE 0x4806a0
int NewStatusBoss3D::Process(int Flags) {
    int Ret;
    VuVec Rel;

    Ret = 0;
    if ((Flags & 1) != 0) {
        Skipping = 1;
    }
    switch (Stage) {
    case 1:
        NewPirakaDrawAngleY = 0;
        NewRotationSpeedY = 0.0f;
        NewPirakaTurnStage = 0;
        NewPirakaTurnTimer = 0.0f;
        NewBasePirakaPos = *(VuVec *)&BOSS3DSTARTPOS;
        NewBasePirakaVel = *(VuVec *)&v000;
        if (Getting == 0) {
            Ret = 8;
        } else {
            Ret = 1;
            Timer = 1.0f;
            if (Got != 0) {
                NewBasePirakaPos = *(VuVec *)&BOSS3DENDPOS;
                NewBasePirakaPos.x = NewBasePirakaPos.x - BOSS3DOFFSIDEVAL;
                Stage = 6;
                return Ret;
            }
            NewBasePirakaVel.y = DROPSPEEDY;
            Stage = Stage + 1;
        }
        break;
    case 2:
        Ret = 1;
        if (ProcessTimer(Timer) != 0) {
            if (NewStatWindow[13] != NULL) {
                NewStatWindow[13]->Activate(1);
            }
            NewBasePirakaVel.y = NewBasePirakaVel.y - FRAMETIME * 9.8f;
            NewBasePirakaPos.y = NewBasePirakaVel.y * FRAMETIME + NewBasePirakaPos.y;
            if (NewBasePirakaPos.y < BOSS3DMIDDLEPOS.y) {
                PlaySfxById(NewStatSfx[0], NULL);
                NewBasePirakaPos.y = BOSS3DMIDDLEPOS.y;
                Timer = 10.0f;
                Stage++;
            }
        }
        break;
    case 3:
        if (ProcessTimer(NewPirakaTurnTimer) != 0) {
            NewPirakaTurnTimer = PIRAKAPREVIEWTURNTIME;
            NewPirakaTurnStage = (NewPirakaTurnStage + 1) & 3;
        }
        if (ProcessTimer(Timer) != 0 || Skipping != 0) {
            Timer = 1.0f;
            Stage++;
            Rel.x = BOSS3DENDPOS.x - NewBasePirakaPos.x;
            Rel.y = BOSS3DENDPOS.y - NewBasePirakaPos.y;
            Rel.z = BOSS3DENDPOS.z - NewBasePirakaPos.z;
            NuVecNorm((NUVEC *)&Rel, (NUVEC *)&Rel);
            NewBasePirakaVel.x = BOSS3DTOENDSPEED * Rel.x;
            NewBasePirakaVel.y = BOSS3DTOENDSPEED * Rel.y;
            NewBasePirakaVel.z = BOSS3DTOENDSPEED * Rel.z;
        }
        Ret = 3;
        break;
    case 4:
        if (NewPirakaTurnStage != 1) {
            if (ProcessTimer(NewPirakaTurnTimer) != 0) {
                NewPirakaTurnTimer = PIRAKAPREVIEWTURNTIME;
                NewPirakaTurnStage = 1;
            }
        }
        Ret = 1;
        VuVecScaleAccum(&NewBasePirakaPos, &NewBasePirakaVel, FRAMETIME);
        if (NewBasePirakaPos.x < BOSS3DENDPOS.x) {
            NewBasePirakaPos.x = BOSS3DENDPOS.x;
            NewBasePirakaPos.y = BOSS3DENDPOS.y;
            NewBasePirakaPos.z = BOSS3DENDPOS.z;
            NewBasePirakaPos.w = BOSS3DENDPOS.w;
            NewBasePirakaVel = *(VuVec *)&v000;
            if (LOOPBOSS3D != 0 && Skipping == 0) {
                Stage = 1;
                return Ret;
            }
            Timer = 1.0f;
            Stage++;
        }
        break;
    case 5:
        Ret = 1;
        if (NewPirakaTurnStage != 1) {
            if (ProcessTimer(NewPirakaTurnTimer) != 0) {
                NewPirakaTurnTimer = PIRAKAPREVIEWTURNTIME;
                NewPirakaTurnStage = 1;
            }
        }
        NewBasePirakaPos = *(VuVec *)&BOSS3DENDPOS;
        if (ProcessTimer(Timer) != 0) {
            if (NewStatWindow[13] != NULL) {
                NewStatWindow[13]->Activate(0);
            }
            Stage = 7;
            return 9;
        }
        break;
    case 6:
        NewPirakaTurnTimer = PIRAKAPREVIEWTURNTIME;
        NewPirakaTurnStage = 1;
        Ret = 1;
        NewBasePirakaPos.x = FRAMETIME * 5.0f + NewBasePirakaPos.x;
        if (BOSS3DENDPOS.x <= NewBasePirakaPos.x) {
            NewBasePirakaPos.x = BOSS3DENDPOS.x;
            Stage++;
        }
        break;
    case 7:
        if (NewPirakaTurnStage != 1) {
            if (ProcessTimer(NewPirakaTurnTimer) != 0) {
                NewPirakaTurnTimer = PIRAKAPREVIEWTURNTIME;
                NewPirakaTurnStage = 1;
            }
        }
        Ret = 8;
        break;
    }
    if (Stage >= 2 && Stage <= 5) {
        BlockLegoCounter = 1;
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x480ac0
int NewStatusLegoCount::Process(int Flags) {
    int Ret;
    float accel;

    Ret = 0;
    if ((Flags & 1) != 0) {
        Skipping = 1;
    }
    switch (Stage) {
    case 1:
        ActionAmountSpeed = LEGOACTIONSPEEDA;
        TriggeredFinalSound = 0;
        Ret = 1;
        if (NewStatWindow[10] != NULL) {
            NewStatWindow[10]->Activate(1);
        }
        if (NewStatWindow[11] != NULL) {
            NewStatWindow[11]->Activate(1);
        }
        Timer = 1.0f;
        Stage++;
        break;
    case 2:
        Ret = 1;
        if (ProcessTimer(Timer) != 0) {
            Timer = 0.0f;
            Stage++;
        }
        break;
    case 3:
        ActionAmountSpeed = FRAMETIME * NEWLEGOACTIONAPEEDDELTA + ActionAmountSpeed;
        if (ActionAmountSpeed > NEWLEGOACTIONSPEEDB) {
            ActionAmountSpeed = NEWLEGOACTIONSPEEDB;
        }
        LegoCountGot += (int)(FRAMETIME * ActionAmountSpeed);
        if (Skipping == 0 && LegoCountGot < LegoCountGetting) {
            if (SuppressLegoSfx == 0) {
                PlaySfxByIdAndSetVolume(NewStatSfx[3], NULL, RandomFloat(0.5f, 1.0f));
                accel = 10.0f - lego_sfx_rate * ActionAmountSpeed;
                if (!(accel > 0.0f)) {
                    accel = 0.0f;
                }
                SuppressLegoSfx = (int)accel;
                Ret = 3;
                break;
            }
            if (SuppressLegoSfx > 0) {
                SuppressLegoSfx--;
                Ret = 3;
                break;
            }
        } else {
            PlaySfxById(NewStatSfx[4], NULL);
            LegoCountGot = LegoCountGetting;
            LegoFinishedCounting = 1;
            if (NewStatWindow[12] != NULL) {
                NewStatWindow[12]->Activate(1);
            }
            if (NewStatWindow[10] != NULL) {
                NewStatWindow[10]->Activate(0);
            }
            Timer = 1.0f;
            Stage++;
        }
        Ret = 3;
        break;
    case 4:
        Ret = 3;
        SuppressLegoSfx = 0;
        if (TriggeredFinalSound == 0 && LegoFinishedCounting == 2) {
            TriggeredFinalSound = 1;
            PlaySfxById(NewStatSfx[2], NULL);
        }
        if (ProcessTimer(Timer) != 0) {
            if (LOOPLEGOCOUNT != 0 && Skipping == 0) {
                Stage = 1;
                LegoCountGot = 0;
            } else {
                Timer = 1.2f;
                Stage++;
            }
        }
        break;
    case 5:
        if (SuppressLegoSfx == 0) {
            PlaySfxById(NewStatSfx[2], NULL);
            SuppressLegoSfx = 1;
        }
        Ret = 8;
        break;
    }
    if (Stage != 0 && NewStatWindow[12] != NULL) {
        if (BlockLegoCounter == 0 && LegoFinishedCounting != 0) {
            NewStatWindow[12]->Activate(1);
            BlockLegoCounter = 0;
            return Ret;
        }
        NewStatWindow[12]->Activate(0);
    }
    BlockLegoCounter = 0;
    return Ret;
}

/* The loading screen's Piraka preview (PS2: PirakaDrawAngleY/TurnTimer/TurnStage, RotationSpeedY,
 * TEMPSPECINTENSITY, BaseCol, BasePirakaPos, BaseColDir, BaseSpecDir, BaseSpecAmb). */
// GLOBAL: BIONICLE 0x604b7c
static float RotationSpeedY = 1024.0f;
// GLOBAL: BIONICLE 0x604b9c
static float TEMPSPECINTENSITY = 1.0f;
// GLOBAL: BIONICLE 0x604ba0
static NUCOLOUR3 BaseCol = {2.0f, 2.0f, 2.0f};
// GLOBAL: BIONICLE 0x604ed0
static VuVecData BasePirakaPos = {0.0f, -2.2f, 6.8f, 1.0f};
// GLOBAL: BIONICLE 0x604ee0
static VuVecData BaseColDir = {0.0f, -1.0f, 0.0f, 1.0f};
// GLOBAL: BIONICLE 0x604ef0
static VuVecData BaseSpecDir = {0.0f, 0.0f, 1.0f, 1.0f};
// GLOBAL: BIONICLE 0x604f00
static VuVecData BaseSpecAmb = {0.5f, 0.5f, 0.5f, 1.0f};
// GLOBAL: BIONICLE 0x65185c
static float PirakaTurnTimer;
// GLOBAL: BIONICLE 0x65189c
static int PirakaTurnStage;
// GLOBAL: BIONICLE 0x6518b8
static short PirakaDrawAngleY;

// FUNCTION: BIONICLE 0x481880
static void DrawLoadingPiraka() {
    int ZoneType;
    VuMtx DrawMtx;
    VuMtx HeadMtx;
    VuMtx WeaponMtx;
    VuMtx Ident;
    VuMtx *TempMtx;
    VuMtx SpineMtx[20];
    NUMTX JointNuMtx[24];
    CHARINST *Inst;
    RTLDATA TempRtlData;
    int i;

    ZoneType = Game.LevelsAvailable->LevelType[Game.LastLevelPlayed];
    if (ZonePirakaType(ZoneType) == TheDownloadManager->Toy.PirakaCharacterIndx) {
    PirakaDrawAngleY += (short)(int)(RotationSpeedY * FRAMETIME);
    rtlResetEx(&TempRtlData, 1);
    TempRtlData.specular_intensity = TEMPSPECINTENSITY;
    TempRtlData.amb.r = 1.0f;
    TempRtlData.amb.g = 1.0f;
    TempRtlData.amb.b = 1.0f;
    TempRtlData.cols[0].r = TempRtlData.cols[0].g = TempRtlData.cols[0].b = 0.0f;
    TempRtlData.cols[1].r = TempRtlData.cols[1].g = TempRtlData.cols[1].b = 0.0f;
    TempRtlData.cols[2].r = TempRtlData.cols[2].g = TempRtlData.cols[2].b = 0.0f;
    SetLights(&BaseCol, (NUVEC *)&BaseColDir, &TempRtlData.cols[1], &TempRtlData.dirs[1], &TempRtlData.cols[2], &TempRtlData.dirs[2], (NUVEC *)&BaseSpecAmb, (NUVEC *)&BaseSpecDir, TempRtlData.specular_intensity);
    NewSeekHalfLife(&PirakaDrawAngleY, PIRAKAPREVIEWANGSYA[PirakaTurnStage], CALCPOW_0_2f);
    NuMtxSetRotationY((NUMTX *)&DrawMtx, PirakaDrawAngleY);
    NuMtxPreRotateX((NUMTX *)&DrawMtx, PIRAKADRAWANGX);
    if (ProcessTimer(PirakaTurnTimer) != 0) {
        PirakaTurnTimer = PIRAKAPREVIEWTURNTIME;
        PirakaTurnStage = (PirakaTurnStage + 1) & 3;
    }
    *(VuVec *)DrawMtx.m[3] = *(VuVec *)&BasePirakaPos;
    Inst = TheDownloadManager->Toy.BodyCharInst[1];
    if (Inst == NULL) {
        return;
    }
    Inst->mtx = *(NUMTX *)&DrawMtx;
    if ((i = charbaseFindAnimStateByDef(Inst->cd, "Walk")) != -1) {
        charbaseSetAnim(Inst, i, 0);
    }
    charbaseUpdateInst(Inst, FRAMETIME);
    charbaseEvalInst(Inst, NULL, (NUMTX *)TheDownloadManager->Toy.EvalMtxBuffer, &TheDownloadManager->Toy.EvalLayerMask, 0);
    for (i = 0; i < 20; i++) {
        TempMtx = CalcPoiMtx(Inst->cd->obj, TheDownloadManager->Toy.EvalMtxBuffer, i + 8);
        if (TempMtx != NULL) {
            NuMtxCopy((NUMTX *)&SpineMtx[SpineJointConversion[i]], (NUMTX *)TempMtx);
        }
    }
    TempMtx = CalcPoiMtx(Inst->cd->obj, TheDownloadManager->Toy.EvalMtxBuffer, LOADINGPOIIDHEAD);
    if (TempMtx != NULL) {
        MtxMul(&HeadMtx, TempMtx, &DrawMtx);
    }
    TempMtx = CalcPoiMtx(Inst->cd->obj, TheDownloadManager->Toy.EvalMtxBuffer, LOADINGPOIIDWEAPON);
    if (TempMtx != NULL) {
        MtxMul(&WeaponMtx, TempMtx, &DrawMtx);
    }
    NuSpecialForceMtl(TheDownloadManager->Toy.BodyMtl[TheDownloadManager->Toy.PirakaCharacterIndx]);
    charbaseRenderInst(Inst, NULL, (NUMTX *)TheDownloadManager->Toy.EvalMtxBuffer, &TheDownloadManager->Toy.EvalLayerMask, 0);
    NuSpecialForceMtl(NULL);
    Inst = TheDownloadManager->Spine.CharInst;
    if (Inst != NULL) {
        short layerlist[1];
        Inst->mtx = *(NUMTX *)&DrawMtx;
        layerlist[0] = 0;
        NuMtxCopy((NUMTX *)&Ident, &numtx_identity);
        JointNuMtx[0] = *(NUMTX *)&Ident;
        memcpy(&JointNuMtx[1], &JointNuMtx[0], sizeof(NUMTX) * 23);
        i = 0;
        do {
            JointNuMtx[Inst->cd->obj->joint_ixs[i]] = *(NUMTX *)&SpineMtx[i];
            JointNuMtx[Inst->cd->obj->joint_ixs[i + 1]] = *(NUMTX *)&SpineMtx[i + 1];
            JointNuMtx[Inst->cd->obj->joint_ixs[i + 2]] = *(NUMTX *)&SpineMtx[i + 2];
            JointNuMtx[Inst->cd->obj->joint_ixs[i + 3]] = *(NUMTX *)&SpineMtx[i + 3];
            JointNuMtx[Inst->cd->obj->joint_ixs[i + 4]] = *(NUMTX *)&SpineMtx[i + 4];
            i += 5;
        } while (i < 20);
        NuHGobjRndrMtxDwa(Inst->cd->obj, &Inst->mtx, 1, layerlist, JointNuMtx, NULL, 0);
    }
    Inst = TheDownloadManager->Face.CharInst[6];
    if (Inst != NULL) {
        Inst->mtx = *(NUMTX *)&HeadMtx;
        charbaseRenderInst(Inst, NULL, NULL, NULL, 0);
    }
    Inst = TheDownloadManager->Weapon.PermWeap[6].CharInst;
    if (Inst != NULL) {
        Inst->mtx = *(NUMTX *)&WeaponMtx;
        charbaseRenderInst(Inst, NULL, NULL, NULL, 0);
    }
    }
}

// FUNCTION: BIONICLE 0x481d70
void NewStatusBoss3D::Render() {
    int ZoneType;
    VuMtx DrawMtx;
    VuMtx HeadMtx;
    VuMtx WeaponMtx;
    VuMtx Ident;
    VuMtx *TempMtx;
    NUMTX JointNuMtx[24];
    CHARINST *Inst;
    int i;

    if (TheEffectsManager == NULL || Stage == 0 || NewStatusAllDone != 0) {
        return;
    }
    ZoneType = Game.LevelsAvailable->LevelType[Game.LastLevelPlayed];
    if (ZonePirakaType(ZoneType) != TheDownloadManager->Toy.PirakaCharacterIndx) {
        return;
    }
    {
    LoadMtx SpineMtx[20];
    NewPirakaDrawAngleY += (short)(int)(FRAMETIME * NewRotationSpeedY);
    NewSeekHalfLife(&NewPirakaDrawAngleY, PIRAKAPREVIEWANGSYA[NewPirakaTurnStage], CALCPOW_0_2f);
    NuMtxSetRotationY((NUMTX *)&DrawMtx, NewPirakaDrawAngleY);
    NuMtxPreRotateX((NUMTX *)&DrawMtx, PIRAKADRAWANGX);
    *(VuVec *)DrawMtx.m[3] = NewBasePirakaPos;
    Inst = TheDownloadManager->Toy.BodyCharInst[1];
    if (Inst == NULL) {
        return;
    }
    Inst->mtx = *(NUMTX *)&DrawMtx;
    if ((NewPirakaTurnStage == 1 && Stage >= 5 && (i = charbaseFindAnimStateByDef(Inst->cd, "Idle")) != -1) || (i = charbaseFindAnimStateByDef(Inst->cd, "Walk")) != -1) {
        charbaseSetAnim(Inst, i, 0);
    }
    charbaseUpdateInst(Inst, FRAMETIME);
    charbaseEvalInst(Inst, NULL, (NUMTX *)TheDownloadManager->Toy.EvalMtxBuffer, &TheDownloadManager->Toy.EvalLayerMask, 0);
    for (i = 0; i < 20; i++) {
        TempMtx = CalcPoiMtx(Inst->cd->obj, TheDownloadManager->Toy.EvalMtxBuffer, i + 8);
        if (TempMtx != NULL) {
            NuMtxCopy((NUMTX *)&SpineMtx[SpineJointConversion[i]], (NUMTX *)TempMtx);
        }
    }
    TempMtx = CalcPoiMtx(Inst->cd->obj, TheDownloadManager->Toy.EvalMtxBuffer, LOADINGPOIIDHEAD);
    if (TempMtx != NULL) {
        MtxMul(&HeadMtx, TempMtx, &DrawMtx);
    }
    TempMtx = CalcPoiMtx(Inst->cd->obj, TheDownloadManager->Toy.EvalMtxBuffer, LOADINGPOIIDWEAPON);
    if (TempMtx != NULL) {
        MtxMul(&WeaponMtx, TempMtx, &DrawMtx);
    }
    NuSpecialForceMtl(TheDownloadManager->Toy.BodyMtl[TheDownloadManager->Toy.PirakaCharacterIndx]);
    charbaseRenderInst(Inst, NULL, (NUMTX *)TheDownloadManager->Toy.EvalMtxBuffer, &TheDownloadManager->Toy.EvalLayerMask, 0);
    NuSpecialForceMtl(NULL);
    Inst = TheDownloadManager->Spine.CharInst;
    if (Inst != NULL) {
        short layerlist[1];
        Inst->mtx = *(NUMTX *)&DrawMtx;
        layerlist[0] = 0;
        NuMtxCopy((NUMTX *)&Ident, &numtx_identity);
        JointNuMtx[0] = *(NUMTX *)&Ident;
        memcpy(&JointNuMtx[1], &JointNuMtx[0], sizeof(NUMTX) * 23);
        i = 0;
        do {
            JointNuMtx[Inst->cd->obj->joint_ixs[i]] = *(NUMTX *)&SpineMtx[i];
            JointNuMtx[Inst->cd->obj->joint_ixs[i + 1]] = *(NUMTX *)&SpineMtx[i + 1];
            JointNuMtx[Inst->cd->obj->joint_ixs[i + 2]] = *(NUMTX *)&SpineMtx[i + 2];
            JointNuMtx[Inst->cd->obj->joint_ixs[i + 3]] = *(NUMTX *)&SpineMtx[i + 3];
            JointNuMtx[Inst->cd->obj->joint_ixs[i + 4]] = *(NUMTX *)&SpineMtx[i + 4];
            i += 5;
        } while (i < 20);
        NuHGobjRndrMtxDwa(Inst->cd->obj, &Inst->mtx, 1, layerlist, JointNuMtx, NULL, 0);
    }
    Inst = TheDownloadManager->Face.CharInst[6];
    if (Inst != NULL) {
        Inst->mtx = *(NUMTX *)&HeadMtx;
        charbaseRenderInst(Inst, NULL, NULL, NULL, 0);
    }
    Inst = TheDownloadManager->Weapon.PermWeap[6].CharInst;
    if (Inst != NULL) {
        Inst->mtx = *(NUMTX *)&WeaponMtx;
        charbaseRenderInst(Inst, NULL, NULL, NULL, 0);
    }
    }
}

// FUNCTION: BIONICLE 0x4821a0
void NewStatusGoldCanisters::Init() {
    int i;
    VuVec temp0;

    Stage = 0;
    IconCanisterScale = 1.0f;
    SubCanisterScale = 1.0f;
    SubCanisterId = -1;
    GoldCanistersGot[0] = 0;
    GoldCanistersGot[1] = 0;
    GoldCanistersGot[2] = 0;
    GoldCanistersGot[3] = 0;
    NumGoldCanisters = TheProfile.GetCollectedGoldCanisters(Getting);
    GridSize = 0.15f;
    if (Game.GenFlags[0xad] != 0) {
        for (i = 0; i < NumGoldCanisters; i++) {
            Getting[i] = 1;
        }
    }
    Skipping = 0;
    SkipTimer = 0.0f;
    IconCanisterAngYSpeed = ICONCANISTERANGYSPEED;
    for (i = 0; i < 5; i++) {
        CopyMtx(&GridMtx[i], (VuMtx *)&numtx_identity);
        GridMtx[i].m[3][0] = (float)(i - 2);
        GridMtx[i].m[3][1] = 0.0f;
        GridMtx[i].m[3][2] = 0.0f;
        GridMtx[i].m[3][3] = 1.0f;
        VuVecAddScale((VuVec *)GridMtx[i].m[3], (VuVec *)&GoldTargetBase, (VuVec *)GridMtx[i].m[3], GridSize);
        *(VuVec *)GridMtx[i].m[3] = *(VuVec *)&ICONCANISTERPOS;
    }
    *(VuVec *)GridMtx[0].m[3] = *(VuVec *)&MASKPOS1;
    *(VuVec *)GridMtx[1].m[3] = *(VuVec *)&MASKPOS2;
    *(VuVec *)GridMtx[2].m[3] = *(VuVec *)&MASKPOS3;
    *(VuVec *)GridMtx[3].m[3] = *(VuVec *)&MASKPOS4;
}

// FUNCTION: BIONICLE 0x482410
int NewStatusGoldCanisters::SubProcess(int SkipNow) {
    int Ret;
    int i;
    int type;
    VuVec adjusted_pos;
    int key;
    VuVec Rel;
    VuVec Dir;
    float fMag;
    float s;
    VuVec *pos;

    Ret = 0;
    if (SkipNow != 0 && Skipping == 0 && NumGoldCanisters > 0) {
        pos = (VuVec *)GridMtx[0].m[3];
        for (i = 0; i < NumGoldCanisters; i++) {
            GoldCanistersGot[i] = Getting[i];
            type = LookupDebrisEffectPage("spblastgold", 0);
            if (type >= 0 && pos != NULL) {
                *(int *)&adjusted_pos.x = *(int *)&pos->x;
                *(int *)&adjusted_pos.y = *(int *)&pos->y;
                *(int *)&adjusted_pos.z = *(int *)&pos->z;
                adjusted_pos.z = adjusted_pos.z - 0.1f;
                adjusted_pos.x = status_debris_fudge * adjusted_pos.x;
                adjusted_pos.y = status_debris_fudge * adjusted_pos.y;
                key = -1;
                *(int *)&adjusted_pos.w = *(int *)&pos->w;
                AddFiniteShotDebrisEffect(&key, type, (NUVEC *)&adjusted_pos, 1);
            }
            type = LookupDebrisEffectPage("spblastall", 0);
            if (type >= 0 && pos != NULL) {
                *(int *)&adjusted_pos.x = *(int *)&pos->x;
                *(int *)&adjusted_pos.y = *(int *)&pos->y;
                *(int *)&adjusted_pos.z = *(int *)&pos->z;
                adjusted_pos.z = adjusted_pos.z - 0.1f;
                adjusted_pos.x = adjusted_pos.x * status_debris_fudge;
                adjusted_pos.y = adjusted_pos.y * status_debris_fudge;
                key = -1;
                *(int *)&adjusted_pos.w = *(int *)&pos->w;
                AddFiniteShotDebrisEffect(&key, type, (NUVEC *)&adjusted_pos, 1);
            }
            pos = (VuVec *)((char *)pos + sizeof(VuMtx));
        }
        PlaySfxById(NewStatSfx[1], NULL);
        PlaySfxById(NewStatSfx[2], NULL);
    }
    Skipping = Skipping | SkipNow;
    if (Skipping != 0) {
        SubCanisterId = -1;
        SkipTimer = FRAMETIME + SkipTimer;
        if (SkipTimer > 1.0f) {
            SkipTimer = 1.0f;
            Ret = 8;
        }
    }
    switch (SubStage) {
    case 0:
        SubCanisterId = -1;
        for (i = 0; i < NumGoldCanisters; i++) {
            if (Getting[i] != 0 && GoldCanistersGot[i] == 0) {
                SubCanisterId = i;
                break;
            }
        }
        if (Skipping == 0 && SubCanisterId != -1) {
            NuMtxCopy((NUMTX *)&SubCanisterMtx, &numtx_identity);
            *(VuVec *)SubCanisterMtx.m[3] = *(VuVec *)&CANTARGSTART;
            SubCanisterVelAngX = 0.0f;
            SubCanisterAngX = (short)(int)-DELTAANGX;
            Rel.x = CANTARGEND.x - CANTARGSTART.x;
            Rel.y = CANTARGEND.y - CANTARGSTART.y;
            Rel.z = CANTARGEND.z - CANTARGSTART.z;
            NuVecNorm((NUVEC *)&Rel, (NUVEC *)&Rel);
            SubCanisterVel.x = Rel.x * SUBCANTOSCREENSPEED;
            SubCanisterVel.y = Rel.y * SUBCANTOSCREENSPEED;
            SubCanisterVel.z = Rel.z * SUBCANTOSCREENSPEED;
            SubStage++;
            return Ret;
        }
        SubStage = 100;
        return Ret;
    case 1:
        VuVecScaleAccum((VuVec *)SubCanisterMtx.m[3], &SubCanisterVel, FRAMETIME);
        if (SubCanisterMtx.m[3][2] <= CANTARGEND.z) {
            *(VuVec *)SubCanisterMtx.m[3] = *(VuVec *)&CANTARGEND;
            SubTimer = 1.0f;
            SubStage++;
            NewStatus_NewGoldCanisterAlpha = 1.0f;
            NewStatus_NewGoldCanisterPulse = 1;
            if (Skipping == 0) {
                PlaySfxById(NewStatSfx[0], NULL);
                return Ret;
            }
        }
        break;
    case 2:
        if (ProcessTimer(SubTimer) != 0 && Skipping == 0) {
            Rel.x = GridMtx[SubCanisterId].m[3][0] - SubCanisterMtx.m[3][0];
            Rel.y = GridMtx[SubCanisterId].m[3][1] - SubCanisterMtx.m[3][1];
            Rel.z = GridMtx[SubCanisterId].m[3][2] - SubCanisterMtx.m[3][2];
            fMag = VuVecMagOut(&Rel);
            if (fMag != 0.0f) {
                s = 1.0f / fMag;
                Dir.x = Rel.x * s;
                Dir.y = Rel.y * s;
                Dir.z = s * Rel.z;
            }
            SubCanisterVel.x = Dir.x * SUBCANTOGRIDSPEED;
            SubCanisterVel.y = Dir.y * SUBCANTOGRIDSPEED;
            SubCanisterVel.z = Dir.z * SUBCANTOGRIDSPEED;
            SubStage++;
            SubCanisterVelAngX = DELTAANGX / (fMag / SUBCANTOGRIDSPEED);
            return Ret;
        }
        break;
    case 3:
        VuVecScaleAccum((VuVec *)SubCanisterMtx.m[3], &SubCanisterVel, FRAMETIME);
        SubCanisterAngX += (short)(int)(FRAMETIME * SubCanisterVelAngX);
        if (SubCanisterMtx.m[3][2] >= 0.0f) {
            GoldCanistersGot[SubCanisterId] = Getting[SubCanisterId];
            SubCanisterMtx.m[3][2] = 0.0f;
            SubCanisterId = -1;
            SubStage++;
            SubTimer = GOLDTIMECANWAIT2;
            PlaySfxById(NewStatSfx[1], NULL);
            PlaySfxById(NewStatSfx[2], NULL);
            TriggerLoadingPtl(1, (VuVec *)SubCanisterMtx.m[3]);
            TriggerLoadingPtl(2, (VuVec *)SubCanisterMtx.m[3]);
            return Ret;
        }
        break;
    case 4:
        if (ProcessTimer(SubTimer) != 0 || Skipping != 0) {
            SubStage = 0;
            return Ret;
        }
        break;
    case 100:
        if (FORCELOOPGCAN == 0) {
            Ret = 1;
        } else {
            SubStage = 0;
            for (i = 0; i < NumGoldCanisters; i++) {
                GoldCanistersGot[i] = 0;
            }
            return Ret;
        }
        break;
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x483df0
int NewStatusGoldCanisters::Process(int Flags) {
    int Ret;

    Ret = 0;
    switch (Stage) {
    case 1:
        if (NumGoldCanisters != 0) {
            Ret = 1;
            if (NewStatWindow[5] != NULL) {
                NewStatWindow[5]->Activate(1);
            }
            Timer = 1.0f;
            Stage++;
        } else {
            Stage = 5;
        }
        break;
    case 2:
        NewStatus_NewGoldCanisterAlpha = 1.0f - Timer;
        Ret = 1;
        if (ProcessTimer(Timer) != 0) {
            Timer = 0.0f;
            SubStage = 0;
            Stage++;
        }
        break;
    case 3:
        Ret = 3;
        if (SubProcess(Flags & 1) != 0) {
            Timer = 0.0f;
            SubStage = 0;
            Stage++;
        }
        break;
    case 4:
        Ret = 1;
        if (ProcessTimer(Timer) != 0) {
            Stage++;
        }
        break;
    case 5:
        if (NewStatWindow[5] != NULL) {
            NewStatWindow[5]->Activate(0);
        }
        Ret = 8;
        break;
    }
    if (Skipping != 0) {
        NewSeekHalfLife(&SubCanisterScale, 0.0f, CALCPOW_0_1f);
        NewStatus_NewGoldCanisterAlpha = 1.0f - SkipTimer;
    } else {
        NewSeekHalfLife(&SubCanisterScale, 1.0f, CALCPOW_0_1f);
    }
    NewSeekHalfLife(&IconCanisterAngYSpeed, ICONCANISTERANGYSPEED, CALCPOW_0_3f);
    IconCanisterAngY = IconCanisterAngY + (short)(int)(FRAMETIME * IconCanisterAngYSpeed);
    NewSeekHalfLife(&IconCanisterScale, 1.0f, CALCPOW_0_1f);
    if (Stage != 0 && NumGoldCanisters != 0 && NewStatWindow[6] != NULL) {
        NewStatWindow[6]->Activate(1);
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x482c60
int NewStatusSilverCanisters::SubProcess(int SkipNow) {
    int Ret;
    int i;
    int type;
    VuVec adjusted_pos;
    int key;
    VuVec Rel;
    VuVec Dir;
    float fMag;
    float s;
    int Count;

    Ret = 0;
    if (SkipNow != 0 && Skipping == 0) {
        for (i = 0; i < NumSilverCanisters; i++) {
            SilverCanistersGot[i] = Getting[i];
        }
        SubStage = 3;
        *(VuVec *)SubCanisterMtx.m[3] = *(VuVec *)&ICONCANISTERPOS;
        SubCanisterAngX = 0;
        SubCanisterVelAngX = 0.0f;
        SubCanisterVel = *(VuVec *)&v000;
    }
    Skipping = Skipping | SkipNow;
    if (Skipping != 0) {
        for (i = 0; i < NumSilverCanisters; i++) {
            SilverCanistersGot[i] = Getting[i];
        }
        SkipTimer = FRAMETIME + SkipTimer;
        if (SkipTimer > 1.0f) {
            SkipTimer = 1.0f;
            Ret = 8;
        }
    }
    switch (SubStage) {
    case 0:
        SubCanisterId = -1;
        for (i = 0; i < NumSilverCanisters; i++) {
            if (Getting[i] != 0 && SilverCanistersGot[i] == 0) {
                SubCanisterId = i;
                break;
            }
        }
        if (Skipping == 0 && SubCanisterId != -1) {
            NuMtxCopy((NUMTX *)&SubCanisterMtx, &numtx_identity);
            *(VuVec *)SubCanisterMtx.m[3] = *(VuVec *)&SCANTARGSTART;
            SubCanisterVelAngX = 0.0f;
            SubCanisterAngX = (short)(int)-DELTAANGX;
            Rel.x = SCANTARGEND.x - SCANTARGSTART.x;
            Rel.y = SCANTARGEND.y - SCANTARGSTART.y;
            Rel.z = SCANTARGEND.z - SCANTARGSTART.z;
            NuVecNorm((NUVEC *)&Rel, (NUVEC *)&Rel);
            SubCanisterVel.x = SUBCANTOSCREENSPEED * Rel.x;
            SubCanisterVel.y = Rel.y * SUBCANTOSCREENSPEED;
            SubCanisterVel.z = Rel.z * SUBCANTOSCREENSPEED;
            SubStage++;
            return Ret;
        }
        SubStage = 100;
        return Ret;
    case 1:
        VuVecScaleAccum((VuVec *)SubCanisterMtx.m[3], &SubCanisterVel, FRAMETIME);
        if (SubCanisterMtx.m[3][2] <= SCANTARGEND.z) {
            IconCanisterScale = SCREENBLIPSIZE;
            *(VuVec *)SubCanisterMtx.m[3] = *(VuVec *)&SCANTARGEND;
            SubTimer = 1.0f;
            SubStage++;
            NewStatus_NewCanisterAlpha = 1.0f;
            NewStatus_NewCanisterPulse = 1;
            if (Skipping == 0) {
                PlaySfxById(NewStatSfx[0], NULL);
                return Ret;
            }
        }
        break;
    case 2:
        if (ProcessTimer(SubTimer) != 0 && Skipping == 0) {
            Rel.x = GridMtx[SubCanisterId].m[3][0] - SubCanisterMtx.m[3][0];
            Rel.y = GridMtx[SubCanisterId].m[3][1] - SubCanisterMtx.m[3][1];
            Rel.z = GridMtx[SubCanisterId].m[3][2] - SubCanisterMtx.m[3][2];
            fMag = VuVecLength(&Rel);
            if (fMag != 0.0f) {
                s = 1.0f / fMag;
                Dir.x = Rel.x * s;
                Dir.y = Rel.y * s;
                Dir.z = s * Rel.z;
            }
            SubCanisterVel.x = Dir.x * SUBCANTOGRIDSPEED;
            SubCanisterVel.y = Dir.y * SUBCANTOGRIDSPEED;
            SubCanisterVel.z = Dir.z * SUBCANTOGRIDSPEED;
            fMag = fMag / SUBCANTOGRIDSPEED;
            SubStage++;
            SubCanisterVelAngX = DELTAANGX / fMag;
            return Ret;
        }
        break;
    case 3:
        VuVecScaleAccum((VuVec *)SubCanisterMtx.m[3], &SubCanisterVel, FRAMETIME);
        SubCanisterAngX += (short)(int)(FRAMETIME * SubCanisterVelAngX);
        if (SubCanisterMtx.m[3][2] >= 0.0f) {
            SilverCanistersGot[SubCanisterId] = Getting[SubCanisterId];
            *(VuVec *)SubCanisterMtx.m[3] = *(VuVec *)&ICONCANISTERPOS;
            SubStage++;
            SubCanisterId = -1;
            SubTimer = TIMECANWAIT2;
            IconCanisterScale = 1.5f;
            Count = 0;
            for (i = 0; i < 5; i++) {
                if (SilverCanistersGot[i] != 0) {
                    Count++;
                }
            }
            PlaySfxById(NewStatSfx[1], NULL);
            TriggerLoadingPtl(0, (VuVec *)SubCanisterMtx.m[3]);
            if (Count != 5) {
                PlaySfxById(NewStatSfx[2], NULL);
                return Ret;
            }
            PlaySfxById(NewStatSfx[4], NULL);
            if (NewStatWindow[2] != NULL) {
                NewStatWindow[2]->ActivateWithoutAnim(0);
            }
            TriggerLoadingPtl(0, (VuVec *)&SILVCANPTLPOSA);
            TriggerLoadingPtl(0, (VuVec *)&SILVCANPTLPOSB);
            TriggerLoadingPtl(0, (VuVec *)&SILVCANPTLPOSC);
            TriggerLoadingPtl(0, (VuVec *)&SILVCANPTLPOSD);
            type = LookupDebrisEffectPage("spblastall", 0);
            if (type >= 0) {
                adjusted_pos.x = status_debris_fudge * SILVCANPTLPOSE.x;
                adjusted_pos.y = status_debris_fudge * SILVCANPTLPOSE.y;
                adjusted_pos.z = SILVCANPTLPOSE.z - 0.1f;
                *(int *)&adjusted_pos.w = *(int *)&SILVCANPTLPOSE.w;
                key = -1;
                AddFiniteShotDebrisEffect(&key, type, (NUVEC *)&adjusted_pos, 1);
                return Ret;
            }
        }
        break;
    case 4:
        if (ProcessTimer(SubTimer) != 0 || Skipping != 0) {
            SubStage = 0;
            return Ret;
        }
        break;
    case 100:
        if (FORCELOOPSCAN == 0) {
            Ret = 1;
        } else {
            SubStage = 0;
            for (i = 0; i < NumSilverCanisters; i++) {
                SilverCanistersGot[i] = 0;
            }
            return Ret;
        }
        break;
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x483fb0
int NewStatusSilverCanisters::Process(int Flags) {
    int Ret;
    int i;

    Ret = 0;
    switch (Stage) {
    case 1:
        if (NumSilverCanisters != 0) {
            Ret = 1;
            if (NewStatWindow[2] != NULL) {
                NewStatWindow[2]->Activate(1);
            }
            Timer = 1.0f;
            Stage++;
        } else {
            Stage = 5;
        }
        break;
    case 2:
        NewStatus_NewCanisterAlpha = 1.0f - Timer;
        Ret = 1;
        if (ProcessTimer(Timer) != 0) {
            Timer = 0.0f;
            SubStage = 0;
            Stage++;
        }
        break;
    case 3:
        Ret = 3;
        if (SubProcess(Flags & 1) != 0) {
            for (i = 0; i < NumSilverCanisters; i++) {
                SilverCanistersGot[i] = Getting[i];
            }
            Timer = 0.0f;
            SubStage = 0;
            Stage++;
        }
        break;
    case 4:
        Ret = 1;
        if (ProcessTimer(Timer) != 0) {
            Stage++;
        }
        break;
    case 5:
        if (NewStatWindow[2] != NULL && NewStatWindow[2]->active != 0) {
            NewStatWindow[2]->Activate(0);
        }
        Ret = 8;
        break;
    }
    if (Skipping != 0) {
        NewSeekHalfLife(&SubCanisterScale, 0.0f, CALCPOW_0_1f);
        NewStatus_NewCanisterAlpha = 1.0f - SkipTimer;
    } else {
        NewSeekHalfLife(&SubCanisterScale, 1.0f, CALCPOW_0_1f);
    }
    if (Stage == 5) {
        NewSeekHalfLife(&IconCanisterAngYSpeed, ICONCANISTERANGYSPEEDSLOW, CALCPOW_0_3f);
    } else {
        NewSeekHalfLife(&IconCanisterAngYSpeed, ICONCANISTERANGYSPEED, CALCPOW_0_3f);
    }
    IconCanisterAngY = IconCanisterAngY + (short)(int)(FRAMETIME * IconCanisterAngYSpeed);
    NewSeekHalfLife(&IconCanisterScale, 1.0f, CALCPOW_0_1f);
    if (BLIPNOW != 0.0f) {
        IconCanisterScale = BLIPNOW;
        BLIPNOW = 0.0f;
    }
    if (Stage != 0 && NewStatWindow[4] != NULL) {
        NewStatWindow[4]->Activate(1);
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x480d60
void NewStatusGoldCanisters::Render() {
    VuMtx Mtx;
    float s;
    /* the original calls VuVec::operator= out of line (0x41d8d0) */
    VuVec &(VuVec::*Assign)(const VuVec &) = &VuVec::operator=;

    if (TheEffectsManager != NULL && Stage != 0 && NewStatusAllDone == 0 && SubCanisterId != -1 && Stage != 5) {
        s = GOLDOBJSCALE * SubCanisterScale;
        GridSize = GGRIDSIZE;
        s = s * GGRIDSIZE;
        Mtx.m[0][0] = s * SubCanisterMtx.m[0][0];
        Mtx.m[0][1] = s * SubCanisterMtx.m[0][1];
        Mtx.m[0][2] = s * SubCanisterMtx.m[0][2];
        Mtx.m[1][0] = s * SubCanisterMtx.m[1][0];
        Mtx.m[1][1] = s * SubCanisterMtx.m[1][1];
        Mtx.m[1][2] = s * SubCanisterMtx.m[1][2];
        Mtx.m[2][0] = s * SubCanisterMtx.m[2][0];
        Mtx.m[2][1] = s * SubCanisterMtx.m[2][1];
        Mtx.m[2][2] = s * SubCanisterMtx.m[2][2];
        NuMtxRotateX((NUMTX *)&Mtx, ICONCANISTERANGX);
        NuMtxRotateY((NUMTX *)&Mtx, IconCanisterAngY);
        NuMtxRotateX((NUMTX *)&Mtx, SubCanisterAngX);
        (((VuVec *)Mtx.m[3])->*Assign)(*(VuVec *)SubCanisterMtx.m[3]);
        TidyMtx(&Mtx);
        NuSpecialDrawAt(&TheEffectsManager->LegoObj[19], (NUMTX *)&Mtx);
    }
}

// FUNCTION: BIONICLE 0x480ea0
void NewStatusSilverCanisters::Render() {
    VuMtx Mtx;
    float s;
    int Draw;
    int i;

    if (TheEffectsManager != NULL && Stage != 0 && NewStatusAllDone == 0) {
        if (SubCanisterId != -1 && Stage != 5) {
            s = SILOBJSCALE * SubCanisterScale;
            GridSize = SGRIDSIZE;
            s = s * SGRIDSIZE;
            Mtx.m[0][0] = s * SubCanisterMtx.m[0][0];
            Mtx.m[0][1] = s * SubCanisterMtx.m[0][1];
            Mtx.m[0][2] = s * SubCanisterMtx.m[0][2];
            Mtx.m[1][0] = s * SubCanisterMtx.m[1][0];
            Mtx.m[1][1] = s * SubCanisterMtx.m[1][1];
            Mtx.m[1][2] = s * SubCanisterMtx.m[1][2];
            Mtx.m[2][0] = s * SubCanisterMtx.m[2][0];
            Mtx.m[2][1] = s * SubCanisterMtx.m[2][1];
            Mtx.m[2][2] = s * SubCanisterMtx.m[2][2];
            NuMtxRotateX((NUMTX *)&Mtx, ICONCANISTERANGX);
            NuMtxRotateY((NUMTX *)&Mtx, IconCanisterAngY);
            NuMtxRotateX((NUMTX *)&Mtx, SubCanisterAngX);
            *(VuVec *)Mtx.m[3] = *(VuVec *)SubCanisterMtx.m[3];
            TidyMtx(&Mtx);
            NuSpecialDrawAt(&TheEffectsManager->LegoObj[18], (NUMTX *)&Mtx);
        }
        if (ICONCANISTERDRAW != 0) {
            Draw = 0;
            for (i = 0; i < NumSilverCanisters; i++) {
                if (SilverCanistersGot[i] == 0) {
                    Draw = 1;
                }
            }
            if (Skipping == 0 && Draw != 0) {
                NuMtxSetRotationX((NUMTX *)&Mtx, ICONCANISTERANGX);
                NuMtxRotateY((NUMTX *)&Mtx, IconCanisterAngY);
                *(VuVec *)Mtx.m[3] = *(VuVec *)&ICONCANISTERPOS;
                s = IconCanisterScale * GridSize * ICONCANISTERSCALE * SILOBJSCALE;
                Mtx.m[0][0] = Mtx.m[0][0] * s;
                Mtx.m[0][1] = Mtx.m[0][1] * s;
                Mtx.m[0][2] = Mtx.m[0][2] * s;
                Mtx.m[1][0] = Mtx.m[1][0] * s;
                Mtx.m[1][1] = Mtx.m[1][1] * s;
                Mtx.m[1][2] = Mtx.m[1][2] * s;
                Mtx.m[2][0] = Mtx.m[2][0] * s;
                Mtx.m[2][1] = Mtx.m[2][1] * s;
                Mtx.m[2][2] = Mtx.m[2][2] * s;
                TidyMtx(&Mtx);
                NuSpecialDrawAt(&TheEffectsManager->LegoObj[18], (NUMTX *)&Mtx);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x482a70
void NewStatusSilverCanisters::Init() {
    int i;
    VuVec temp0;

    Stage = 0;
    SubCanisterId = -1;
    IconCanisterScale = 1.0f;
    SubCanisterScale = 1.0f;
    SilverCanistersGot[0] = 0;
    SilverCanistersGot[1] = 0;
    SilverCanistersGot[2] = 0;
    SilverCanistersGot[3] = 0;
    SilverCanistersGot[4] = 0;
    NumSilverCanisters = TheProfile.GetCollectedSilverCanisters(Getting);
    if (Game.LevelsAvailable->UnlockBonusId[Game.LastLevelPlayed] == -1 || (NumSilverCanisters = 5, Game.LevelsAvailable->LevelTypeSlot[Game.LastLevelPlayed] == 3)) {
        NumSilverCanisters = 0;
    }
    GridSize = 0.15f;
    if (Game.GenFlags[0xad] != 0) {
        for (i = 0; i < NumSilverCanisters; i++) {
            Getting[i] = 1;
        }
    }
    Skipping = 0;
    SkipTimer = 0.0f;
    IconCanisterAngYSpeed = ICONCANISTERANGYSPEED;
    NewStatus_NewCanisterAlpha = 0.0f;
    for (i = 0; i < 5; i++) {
        CopyMtx(&GridMtx[i], (VuMtx *)&numtx_identity);
        GridMtx[i].m[3][0] = (float)(i - 2);
        GridMtx[i].m[3][1] = 0.0f;
        GridMtx[i].m[3][2] = 0.0f;
        GridMtx[i].m[3][3] = 1.0f;
        VuVecAddScale((VuVec *)GridMtx[i].m[3], (VuVec *)&SilverTargetBase, (VuVec *)GridMtx[i].m[3], GridSize);
        *(VuVec *)GridMtx[i].m[3] = *(VuVec *)&ICONCANISTERPOS;
    }
}

// FUNCTION: BIONICLE 0x481500
void NewStatusAchievements::Render() {
    VuMtx Mtx;
    int i;
    int Indx;
    int j;
    float s;

    i = 0;
    if (TheEffectsManager != NULL && NewStatusAllDone == 0 && Stage != 0) {
        Indx = 0;
        for (; i < 49; i += 7) {
            for (j = 0; j < 7; j++) {
                if (VisualAchievements[Indx] != -1) {
                    s = ACHOBJSCALE * GridSize;
                    Mtx.m[0][0] = s * GridMtx[0][i + j].m[0][0];
                    Mtx.m[0][1] = s * GridMtx[0][i + j].m[0][1];
                    Mtx.m[0][2] = s * GridMtx[0][i + j].m[0][2];
                    Mtx.m[1][0] = s * GridMtx[0][i + j].m[1][0];
                    Mtx.m[1][1] = s * GridMtx[0][i + j].m[1][1];
                    Mtx.m[1][2] = s * GridMtx[0][i + j].m[1][2];
                    Mtx.m[2][0] = s * GridMtx[0][i + j].m[2][0];
                    Mtx.m[2][1] = s * GridMtx[0][i + j].m[2][1];
                    Mtx.m[2][2] = s * GridMtx[0][i + j].m[2][2];
                    NuMtxRotateX((NUMTX *)&Mtx, GridAngX[0][i + j]);
                    NuMtxRotateY((NUMTX *)&Mtx, GridAngY[0][i + j]);
                    VuVecAddScale((VuVec *)Mtx.m[3], &TargetBasePos, (VuVec *)GridMtx[0][i + j].m[3], GridSize);
                    if (VisualAchievements[Indx] == 0) {
                        Mtx.m[3][2] = Mtx.m[3][2] + QUESTIONOFF;
                    }
                    TidyMtx(&Mtx);
                    NuSpecialDrawAt(&TheEffectsManager->AchievementObj[VisualAchievements[Indx]], (NUMTX *)&Mtx);
                }
                Indx++;
            }
        }
        if (SubAchievementId != -1) {
            s = SubAchievementScale * GridSize;
            Mtx.m[0][0] = v100.x * s;
            Mtx.m[0][1] = v100.y * s;
            Mtx.m[0][2] = v100.z * s;
            Mtx.m[1][0] = v010.x * s;
            Mtx.m[1][1] = v010.y * s;
            Mtx.m[1][2] = v010.z * s;
            Mtx.m[2][0] = v001.x * s;
            Mtx.m[2][1] = v001.y * s;
            Mtx.m[2][2] = v001.z * s;
            NuMtxRotateX((NUMTX *)&Mtx, SubAchievementAngX);
            NuMtxRotateY((NUMTX *)&Mtx, SubAchievementAngY);
            VuVecAddScale((VuVec *)Mtx.m[3], &TargetBasePos, (VuVec *)SubAchievementMtx.m[3], GridSize);
            TidyMtx(&Mtx);
            NuSpecialDrawAt(&TheEffectsManager->AchievementObj[NewAchievements[SubAchievementId]], (NUMTX *)&Mtx);
        }
        if (DRAWTARGETPOS != 0) {
            s = GridSize;
            Mtx.m[0][0] = v100.x * s;
            Mtx.m[0][1] = v100.y * s;
            Mtx.m[0][2] = v100.z * s;
            s = GridSize;
            Mtx.m[1][0] = v010.x * s;
            Mtx.m[1][1] = v010.y * s;
            Mtx.m[1][2] = v010.z * s;
            s = GridSize;
            Mtx.m[2][0] = v001.x * s;
            Mtx.m[2][1] = v001.y * s;
            Mtx.m[2][2] = v001.z * s;
            NuMtxRotateX((NUMTX *)&Mtx, ANGX);
            NuMtxRotateY((NUMTX *)&Mtx, ANGY);
            NuMtxRotateZ((NUMTX *)&Mtx, ANGZ);
            VuVecAddScale((VuVec *)Mtx.m[3], &TargetBasePos, (VuVec *)&TARGETSCREENPOS, GridSize);
            TidyMtx(&Mtx);
            NuSpecialDrawAt(&TheEffectsManager->AchievementObj[4], (NUMTX *)&Mtx);
        }
    }
}

// FUNCTION: BIONICLE 0x483370
void NewStatusAchievements::Init() {
    int i;
    int j;

    Stage = 0;
    Skipping = 0;
    SkipTimer = 0.0f;
    SubAchievementScale = 1.0f;
    GridSize = 0.0f;
    TargetBasePos = *(VuVec *)&TARGETBASEPOS;
    for (i = 3; i > -4; i--) {
        for (j = 0; j < 7; j++) {
            GridVelZ[3 - i][j] = 0.0f;
            CopyMtx(&GridMtx[3 - i][j], (VuMtx *)&numtx_identity);
            GridMtx[3 - i][j].m[3][0] = (float)(j - 3);
            GridMtx[3 - i][j].m[3][1] = (float)i;
            TidyMtx(&GridMtx[3 - i][j]);
        }
    }
    for (i = 0; i < 49; i++) {
        NewAchievements[i] = TheProfile.AchievmentsUnlocked[i];
        VisualAchievements[i] = TheProfile.AchievmentsUnlocked[i];
    }
    SubAchievementId = -1;
    WibbleImpactActive = 0;
    TheProfile.GetAllAchievements(NewAchievements);
    if (Game.GenFlags[0xad] != 0) {
        NewAchievements[1] = 1;
        NewAchievements[2] = 2;
        NewAchievements[3] = 3;
        NewAchievements[4] = 4;
        NewAchievements[10] = 3;
        NewAchievements[30] = 4;
        NewAchievements[14] = 1;
        NewAchievements[18] = 2;
        NewAchievements[40] = 3;
        NewAchievements[27] = 4;
    }
}

// FUNCTION: BIONICLE 0x4811d0
void NewStatusAchievements::ProcessWibble() {
    int i;
    int j;
    float DeltaX;
    float DeltaY;
    float *Z;
    float *VelZ;

    for (i = 0; i < 7; i++) {
        for (j = 0; j < 7; j++) {
            Z = &GridMtx[i][j].m[3][2];
            VelZ = &GridVelZ[i][j];
            *Z = FRAMETIME * *VelZ + *Z;
            if (GridMtx[i][j].m[3][2] > MAXWIBBLEVAL) {
                *Z = MAXWIBBLEVAL;
            } else if (-MAXWIBBLEVAL > GridMtx[i][j].m[3][2]) {
                *Z = -MAXWIBBLEVAL;
            }
            *VelZ = (((FORCEVALA * *Z * FRAMETIME) * 30.0f) * FRAMETIME) * 30.0f + *VelZ;
            CalcWibbleFriendsForce(i, j, i - 1, j, FORCEVALB);
            CalcWibbleFriendsForce(i, j, i + 1, j, FORCEVALB);
            CalcWibbleFriendsForce(i, j, i, j - 1, FORCEVALB);
            CalcWibbleFriendsForce(i, j, i, j + 1, FORCEVALB);
            CalcWibbleFriendsForce(i, j, i - 1, j - 1, FORCEVALC);
            CalcWibbleFriendsForce(i, j, i - 1, j + 1, FORCEVALC);
            CalcWibbleFriendsForce(i, j, i + 1, j - 1, FORCEVALC);
            CalcWibbleFriendsForce(i, j, i + 1, j + 1, FORCEVALC);
            NewSeekHalfLife(&GridVelZ[i][j], 0.0f, CALCPOW_0_2f);
        }
    }
    for (i = 0; i < 7; i++) {
        for (j = 0; j < 7; j++) {
            if (j == 0) {
                DeltaX = GridMtx[i][j + 1].m[3][2] - GridMtx[i][j].m[3][2];
            } else if (j == 6) {
                DeltaX = GridMtx[i][j].m[3][2] - GridMtx[i][j - 1].m[3][2];
            } else {
                DeltaX = GridMtx[i][j + 1].m[3][2] - GridMtx[i][j - 1].m[3][2];
            }
            if (i == 0) {
                DeltaY = GridMtx[i + 1][j].m[3][2] - GridMtx[i][j].m[3][2];
            } else if (i == 6) {
                DeltaY = GridMtx[i][j].m[3][2] - GridMtx[i - 1][j].m[3][2];
            } else {
                DeltaY = GridMtx[i + 1][j].m[3][2] - GridMtx[i - 1][j].m[3][2];
            }
            GridAngY[i][j] = NuAtan2D(VALTESTX, DeltaX) + NEWANGOFFX;
            GridAngX[i][j] = NuAtan2D(VALTESTY, DeltaY) + NEWANGOFFY;
        }
    }
}

// FUNCTION: BIONICLE 0x483570
int NewStatusAchievements::SubProcess(int SkipNow) {
    int Ret;
    int i;
    VuVec Rel;
    VuVec Dir;
    float fMag;
    float s;
    float *p;

    Ret = 0;
    if (SkipNow != 0 && Skipping == 0) {
        for (i = 0; i < 49; i++) {
            if (VisualAchievements[i] != NewAchievements[i]) {
                VisualAchievements[i] = NewAchievements[i];
            }
        }
    }
    Skipping = Skipping | SkipNow;
    if (Skipping != 0) {
        SkipTimer = FRAMETIME + SkipTimer;
        if (SkipTimer > 1.0f) {
            SkipTimer = 1.0f;
            Ret = 8;
        }
    }
    switch (SubStage) {
    case 0:
        SubAchievementId = -1;
        Game.LastAchievmentUnlocked = -1;
        for (i = 0; i < 49; i++) {
            if (VisualAchievements[i] != NewAchievements[i]) {
                SubAchievementId = i;
                Game.LastAchievmentUnlocked = i;
                break;
            }
        }
        if (SubAchievementId == -1 || Skipping != 0) {
            SubStage = 100;
        } else {
            SubStage++;
            NuMtxCopy((NUMTX *)&SubAchievementMtx, &numtx_identity);
            *(VuVec *)SubAchievementMtx.m[3] = *(VuVec *)&STARTSCREENPOS;
            SubAchievementAngX = (short)(int)-DELTAANGX;
            SubAchievementAngY = 0;
            SubAchievementVelAngX = 0.0f;
            SubAchievementVelAngY = 0.0f;
            Rel.x = TARGETSCREENPOS.x - STARTSCREENPOS.x;
            Rel.y = TARGETSCREENPOS.y - STARTSCREENPOS.y;
            Rel.z = TARGETSCREENPOS.z - STARTSCREENPOS.z;
            NuVecNorm((NUVEC *)&Rel, (NUVEC *)&Rel);
            Rel.w = 1.0f;
            SubAchievementVel.x = SUBACHTOSCREENSPEED * Rel.x;
            SubAchievementVel.y = SUBACHTOSCREENSPEED * Rel.y;
            SubAchievementVel.z = Rel.z * SUBACHTOSCREENSPEED;
            // STRING: BIONICLE 0x5d44e8
            theGuiMaker->ActivateWindow("NewAchievement", 1);
        }
        break;
    case 1:
        NewStatus_NewAchievementAlpha = 0.0f;
        VuVecScaleAccum((VuVec *)SubAchievementMtx.m[3], &SubAchievementVel, FRAMETIME);
        if (SubAchievementMtx.m[3][2] <= TARGETSCREENPOS.z) {
            *(VuVec *)SubAchievementMtx.m[3] = *(VuVec *)&TARGETSCREENPOS;
            AddWibble(-1, WIBBLEHITSCREENMINVAL, WIBBLEHITSCREENMAXVAL);
            SubTimer = 1.0f;
            SubStage++;
            if (Skipping == 0) {
                PlaySfxById(NewStatSfx[0], NULL);
                NewStatus_NewAchievementAlpha = 1.0f;
            }
        }
        break;
    case 2:
        if (ProcessTimer(SubTimer) == 0) {
            break;
        }
        if (Skipping == 0) {
            SubAchievementY = SubAchievementId / 7;
            SubAchievementX = SubAchievementId - SubAchievementY * 7;
            p = GridMtx[SubAchievementY][SubAchievementX].m[3];
            Rel.x = p[0] - SubAchievementMtx.m[3][0];
            Rel.y = p[1] - SubAchievementMtx.m[3][1];
            Rel.z = p[2] - SubAchievementMtx.m[3][2];
            fMag = VuVecMagOut(&Rel);
            if (fMag != 0.0f) {
                s = 1.0f / fMag;
                Dir.x = Rel.x * s;
                Dir.y = Rel.y * s;
                Dir.z = s * Rel.z;
            }
            SubAchievementVel.x = SUBACHTOGRIDSPEED * Dir.x;
            SubAchievementVel.y = Dir.y * SUBACHTOGRIDSPEED;
            SubAchievementVel.z = Dir.z * SUBACHTOGRIDSPEED;
            SubAchievementVelAngY = 0.0f;
            SubStage++;
            SubAchievementVelAngX = DELTAANGX / (fMag / SUBACHTOGRIDSPEED);
        }
        break;
    case 3:
        VuVecScaleAccum((VuVec *)SubAchievementMtx.m[3], &SubAchievementVel, FRAMETIME);
        SubAchievementAngX += (short)(int)(FRAMETIME * SubAchievementVelAngX);
        SubAchievementAngY += (short)(int)(FRAMETIME * SubAchievementVelAngY);
        if (NewStatus_NewAchievementAlpha > 0.0f) {
            NewStatus_NewAchievementAlpha = NewStatus_NewAchievementAlpha - FRAMETIME;
        }
        if (SubAchievementMtx.m[3][2] >= CLOSEZVAL + GridMtx[SubAchievementY][SubAchievementX].m[3][2]) {
            VisualAchievements[SubAchievementId] = (char)0xff;
        }
        if (SubAchievementMtx.m[3][2] >= 0.0f) {
            AddWibble(SubAchievementId, WIBBLEHITGRIDMINVAL, WIBBLEHITGRIDMAXVAL);
            VisualAchievements[SubAchievementId] = NewAchievements[SubAchievementId];
            SubAchievementMtx.m[3][2] = 0.0f;
            GridMtx[SubAchievementY][SubAchievementX].m[3][2] = 0.0f;
            SubAchievementId = -1;
            SubStage++;
            SubTimer = TIMEACHWAIT2;
            PlaySfxById(NewStatSfx[1], NULL);
            PlaySfxById(NewStatSfx[2], NULL);
        }
        break;
    case 4:
        if (NewStatus_NewAchievementAlpha > 0.0f) {
            NewStatus_NewAchievementAlpha = NewStatus_NewAchievementAlpha - FRAMETIME;
        }
        if (ProcessTimer(SubTimer) != 0 || Skipping != 0) {
            SubStage = 0;
            NewStatus_NewAchievementAlpha = 0.0f;
            theGuiMaker->ActivateWindow("NewAchievement", 0);
        }
        break;
    case 100:
        if (FORCELOOPACH == 0) {
            Ret = 1;
        } else {
            SubStage = 0;
            for (i = 0; i < 49; i++) {
                VisualAchievements[i] = 0;
            }
        }
        break;
    }
    if (Skipping != 0) {
        NewStatus_NewAchievementAlpha = 1.0f - SkipTimer;
        NewSeekHalfLife(&SubAchievementScale, 0.0f, CALCPOW_0_1f);
    } else {
        NewSeekHalfLife(&SubAchievementScale, 1.0f, CALCPOW_0_1f);
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x483b80
int NewStatusAchievements::Process(int Flags) {
    int Ret;

    Ret = 0;
    switch (Stage) {
    case 1:
        Timer = 1.0f;
        GridSize = 0.0f;
        BasePos = *(VuVec *)&v000;
        Ret = 1;
        Stage++;
        break;
    case 2:
        NewSeekHalfLife(&GridSize, TARGETGRIDSIZE, CALCPOW_0_1f);
        Ret = 1;
        if (ProcessTimer(Timer) != 0) {
            Timer = 0.0f;
            Stage++;
            SubStage = 0;
        }
        break;
    case 3:
        NewSeekHalfLife(&GridSize, TARGETGRIDSIZE, CALCPOW_0_1f);
        Ret = 3;
        BlockLegoCounter = 1;
        if (SubProcess(Flags & 1) != 0) {
            SubStage = 0;
            SubAchievementId = -1;
            Timer = 1.0f;
            Stage++;
        }
        break;
    case 4:
        Ret = 3;
        TargetBasePos.y = FRAMETIME * GRIDUPSPEED + TargetBasePos.y;
        if (TargetBasePos.y > GRIDSTOPY) {
            AddWibble(-1, WIBBLEHITSCREENMINVAL, WIBBLEHITSCREENMAXVAL);
            TargetBasePos.y = GRIDSTOPY;
            Stage++;
            Timer = 3.0f;
        }
        if ((Flags & 2) != 0) {
            Stage = 6;
        }
        break;
    case 5:
        if (ProcessTimer(Timer) != 0) {
            Timer = RandomFloat(WIBBLEINTERESTTIMEA, WIBBLEINTERESTTIMEB);
            AddWibble(RandomInt(0, 0x30), WIBBLEINTERESTINGMINVAL, WIBBLEINTERESTINGMAXVAL);
        }
        Ret = 5;
        if ((Flags & 2) != 0) {
            Timer = 0.0f;
            Stage = 6;
        }
        break;
    case 6:
        Ret = 1;
        NewSeekHalfLife(&GridSize, TARGETGRIDSIZE, CALCPOW_0_1f);
        if (ProcessTimer(Timer) != 0) {
            Ret = 9;
            Stage++;
        }
        break;
    case 7:
        Ret = 8;
        break;
    }
    if ((Ret & 1) != 0) {
        ProcessWibble();
    }
    return Ret;
}

// FUNCTION: BIONICLE 0x481120
void NewStatusAchievements::CalcWibbleFriendsForce(int MeX, int MeY, int ThemX, int ThemY, float ForceVal) {
    float DeltaZ;
    int Me;
    int Them;

    if (ThemX >= 0 && ThemX < 7 && ThemY >= 0 && ThemY < 7 && WibbleImpactActive != 0
        && (WibbleImpactX >= MeX || ThemX >= MeX) && (WibbleImpactX <= MeX || ThemX <= MeX)
        && (WibbleImpactY >= MeY || ThemY >= MeY) && (WibbleImpactY <= MeY || ThemY <= MeY)) {
        Me = MeY * 7 + MeX;
        Them = ThemY * 7 + ThemX;
        DeltaZ = GridMtx[0][Me].m[3][2] - GridMtx[0][Them].m[3][2];
        GridVelZ[0][Them] = DeltaZ * FRAMETIME * ForceVal * 30.0f + GridVelZ[0][Them];
    }
}

// FUNCTION: BIONICLE 0x481450
void NewStatusAchievements::AddWibble(int Indx, float MinVal, float MaxVal) {
    int i;
    int j;
    int IndxX;

    if (Indx == -1) {
        for (i = 0; i < 7; i++) {
            for (j = 0; j < 7; j++) {
                GridVelZ[i][j] = RandomFloat(MinVal, MaxVal) + GridVelZ[i][j];
            }
        }
        WibbleImpactActive = 0;
    } else {
        IndxX = Indx - Indx / 7 * 7;
        WibbleImpactX = IndxX;
        WibbleImpactActive = 1;
        WibbleImpactY = Indx / 7;
        GridVelZ[Indx / 7][IndxX] = RandomFloat(MinVal, MaxVal) + GridVelZ[Indx / 7][IndxX];
    }
}

/* The loading screens' camera (PS2: LoadingCam), the stage counters the status screens keep and the
 * rectangle the background picture is drawn in. */
// GLOBAL: BIONICLE 0x6518d0
static NUCAMERA *LoadingCam;
// GLOBAL: BIONICLE 0x6518dc
int LoadingLinkUpStageA;
// GLOBAL: BIONICLE 0x6518e0
int LoadingLinkUpStageB;
// GLOBAL: BIONICLE 0x65197c
static int LoadingRectX;
// GLOBAL: BIONICLE 0x651980
static int LoadingRectY;
// GLOBAL: BIONICLE 0x60520c
static int LoadingRectW = 0x2800;
// GLOBAL: BIONICLE 0x605208
static int LoadingRectH = 0xe00;
// GLOBAL: BIONICLE 0x604df0
static int RENDERBG = 1;
/* The lighting of the status screens' 3D stages (PS2 NewBaseColDir). */
// GLOBAL: BIONICLE 0x604f10
static VuVecData NewBaseColDir = {0.0f, 0.707f, -0.707f, 1.0f};
extern int DAT_00652554;
extern int LastDeadCount;

// FUNCTION: BIONICLE 0x4841e0
void LoadingScreenLoop_NewStatus(LoadingBgFn *dofn, int total) {
    NewStatusLegoCount LegoCount;
    NewStatusLevelBoss LevelBoss;
    NewStatusBoss3D Boss3D;
    NewStatusSilverCanisters SilverCanisters;
    NewStatusGoldCanisters GoldCanisters;
    NewStatusAchievements Achievements;
    int Stage;
    int CanSkip;
    int AchievementFlags;
    int Finished;
    float FadeOutTimer;
    int FinishStage;
    int LegoCountFlags;
    int PlayedSkipSfx;
    int Boss3DFlags;
    int GoldCanisterFlags;
    int LevelBossFlags;
    int SilverCanisterFlags;
    float FadeInTimer;
    int PlayedFinishSfx;
    int DoneCounter;
    int Done;
    int AchievementRet;
    int RequestedAutoSave;
    int Boss3DRet;
    int LegoCountRet;
    int SkipStage;
    int LevelBossRet;
    int GoldCanisterRet;
    int SilverCanisterRet;
    int PrevStage;
    int CanFinish;
    int BonusIndx;
    int i;
    int wide;
    int mtl;
    float Fade;
    RTLDATA TempRtlData;

    NewStatWindow[0] = NULL;
    NewStatWindow[1] = NULL;
    NewStatWindow[2] = NULL;
    NewStatWindow[3] = NULL;
    NewStatWindow[4] = NULL;
    NewStatWindow[5] = NULL;
    NewStatWindow[6] = NULL;
    NewStatWindow[7] = NULL;
    NewStatWindow[8] = NULL;
    NewStatWindow[9] = NULL;
    NewStatWindow[10] = NULL;
    NewStatWindow[11] = NULL;
    NewStatWindow[12] = NULL;
    NewStatWindow[13] = NULL;
    DAT_006518d8 = 0;
    Stage = 0;
    Finished = 0;
    Done = 0;
    CanSkip = 0;
    PlayedSkipSfx = 0;
    PlayedFinishSfx = 0;
    RequestedAutoSave = 0;
    SkipStage = 0;
    FinishStage = 0;
    AchievementFlags = 0;
    AchievementRet = 0;
    SilverCanisterFlags = 0;
    SilverCanisterRet = 0;
    GoldCanisterFlags = 0;
    GoldCanisterRet = 0;
    LegoCountFlags = 0;
    LegoCountRet = 0;
    Boss3DFlags = 0;
    Boss3DRet = 0;
    LevelBossFlags = 0;
    LevelBossRet = 0;
    NewStatusAllDone = 0;
    FadeInTimer = 1.0f;
    FadeOutTimer = 1.0f;
    NewStatWindow[14] = NULL;
    DoneCounter = 5;
    Game.Field438 = 1;
    DAT_0065183c = 0;
    // STRING: BIONICLE 0x5d4650
    Game.LoadLoadingScreen1("gui\\gfx\\Unlock\\status_back.pnt", (int)DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, 0x289800);
    Game.LoadLoadingMasks((int)DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, 0);
    BonusIndx = Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed];
    if (BonusIndx != 0 && Game.LastLevelCompleted != 0 && LastDeadCount > TheProfile.BonusKills[BonusIndx - 1]) {
        TheProfile.BonusKills[BonusIndx - 1] = LastDeadCount;
    }
    // STRING: BIONICLE 0x5d4640
    NewStatWindow[0] = theGuiMaker->FindWindow("NewStatusTitle", 1);
    // STRING: BIONICLE 0x5d4628
    NewStatWindow[1] = theGuiMaker->FindWindow("NewStatusPressXToSkip", 1);
    // STRING: BIONICLE 0x5d4610
    NewStatWindow[2] = theGuiMaker->FindWindow("NewStatusSilverCanister", 1);
    // STRING: BIONICLE 0x5d45f0
    NewStatWindow[3] = theGuiMaker->FindWindow("NewLoadingStatusCharacterUnlock", 1);
    // STRING: BIONICLE 0x5d45d8
    NewStatWindow[4] = theGuiMaker->FindWindow("NewChrisCannistersSilv", 1);
    // STRING: BIONICLE 0x5d45c0
    NewStatWindow[5] = theGuiMaker->FindWindow("NewStatusGoldCanister", 1);
    // STRING: BIONICLE 0x5d45a8
    NewStatWindow[6] = theGuiMaker->FindWindow("NewChrisCannistersGold", 1);
    // STRING: BIONICLE 0x5d4594
    NewStatWindow[7] = theGuiMaker->FindWindow("NewChrisLevelChar", 1);
    // STRING: BIONICLE 0x5d4578
    NewStatWindow[8] = theGuiMaker->FindWindow("NewStatusUnlockLevCharTitle", 1);
    // STRING: BIONICLE 0x5d455c
    NewStatWindow[9] = theGuiMaker->FindWindow("NewStatusUnlockLevCharName", 1);
    // STRING: BIONICLE 0x5d4544
    NewStatWindow[10] = theGuiMaker->FindWindow("NewStatusLegoCountTitle", 1);
    // STRING: BIONICLE 0x5d452c
    NewStatWindow[11] = theGuiMaker->FindWindow("NewStatusLegoCountNum", 1);
    // STRING: BIONICLE 0x5d4514
    NewStatWindow[12] = theGuiMaker->FindWindow("NewStatusLegoCountBar", 1);
    // STRING: BIONICLE 0x5d44f8
    NewStatWindow[13] = theGuiMaker->FindWindow("StatusLoadingUnlockPiraka3d", 1);
    NewStatSfx[0] = GetSfxId("canister_hit_screen");
    NewStatSfx[1] = GetSfxId("canister_fill_slot");
    NewStatSfx[2] = GetSfxId("medal");
    NewStatSfx[3] = GetSfxId("pu_counter");
    NewStatSfx[4] = GetSfxId("level_unlock");
    NewStatSfx[5] = GetSfxId("StatusScreenLoop");
    Achievements.Init();
    SilverCanisters.Init();
    GoldCanisters.Init();
    LegoCount.Stage = 0;
    LegoCountGot = 0;
    LegoFinishedCounting = 0;
    LegoCount.LegoCountGetting = TheProfile.PendingLegoCollected;
    if (Game.GenFlags[0xad] != 0) {
        LegoCount.LegoCountGetting = 15000;
    }
    LegoCount.ActionAmountSpeed = LEGOACTIONSPEEDA;
    LegoCount.SuppressLegoSfx = 0;
    LegoCount.Skipping = 0;
    LegoCount.SkipTimer = 0.0f;
    Boss3D.Init();
    LevelBoss.Init();
    LoadingCam = NuCameraCreate();
    if (LoadingCam != NULL) {
        NuMtxSetIdentity(&LoadingCam->mtx);
        LoadingCam->scale.x = 1.0f;
        if (TheProfile.GetPrefWideScreen() != 0) {
            LoadingCam->aspect = 0.5625f;
        } else {
            LoadingCam->aspect = 0.75f;
        }
        LoadingCam->farclip = 3000.0f;
        LoadingCam->nearclip = 0.3f;
        LoadingCam->fov = 0.5f;
        LoadingCam->mtx._30 = 0.0f;
        LoadingCam->mtx._31 = 0.0f;
        LoadingCam->mtx._32 = -5.0f;
    }
    NuCameraSet(LoadingCam);
    bgPostRequest((bgprocdofn *)dofn, (bgprocackfn *)LoadingScreenAck, NULL, 0);
    do {
        NuFrameBegin();
        ProcessTimer(FadeInTimer);
        if (TheProfile.BlockingMenuInProgress() != 0 || ((int(__fastcall *)(GameSystem *))NuZeroFolded)(&Game) != 0) {
            goto Draw;
        }
        PrevStage = Stage;
        CanFinish = 0;
        SkipStage = 0;
        PlaySfxById(NewStatSfx[5], NULL);
        switch (Stage) {
        case 0:
            SilverCanisters.Stage = 1;
            Stage = 1;
            break;
        case 1:
            if (CanSkip != 0) {
                SilverCanisterFlags = 1;
            }
            if ((SilverCanisterRet & 2) != 0) {
                CanFinish = 1;
            }
            if ((SilverCanisterRet & 8) != 0) {
                Stage = 2;
            }
            break;
        case 2:
            GoldCanisters.Stage = 1;
            Stage = 3;
            break;
        case 3:
            if (CanSkip != 0) {
                GoldCanisterFlags = 1;
            }
            if ((GoldCanisterRet & 2) != 0) {
                CanFinish = 1;
            }
            if ((GoldCanisterRet & 8) != 0) {
                Stage = 4;
            }
            break;
        case 4:
            LegoCount.Stage = 1;
            Stage = 5;
            break;
        case 5:
            if (CanSkip != 0) {
                LegoCountFlags = 1;
            }
            if ((LegoCountRet & 2) != 0) {
                CanFinish = 1;
            }
            if ((LegoCountRet & 8) != 0) {
                Stage = 6;
            }
            break;
        case 6:
            LevelBoss.Stage = 1;
            Stage = 7;
            break;
        case 7:
            if (CanSkip != 0) {
                LevelBossFlags = 1;
            }
            if ((LevelBossRet & 2) != 0) {
                CanFinish = 1;
            }
            if ((LevelBossRet & 8) != 0) {
                Stage = 8;
            }
            break;
        case 8:
            Boss3D.Stage = 1;
            Stage = 9;
            break;
        case 9:
            if (CanSkip != 0) {
                Boss3DFlags = 1;
            }
            if ((Boss3DRet & 2) != 0) {
                CanFinish = 1;
            }
            if ((Boss3DRet & 8) != 0) {
                Stage = 10;
            }
            break;
        case 10:
            Achievements.Stage = 1;
            Stage = 11;
            break;
        case 11:
            if (CanSkip != 0) {
                AchievementFlags = 1;
            }
            if (FinishStage != 0) {
                AchievementFlags |= 2;
            }
            if ((AchievementRet & 2) != 0) {
                CanFinish = 1;
            }
            if ((AchievementRet & 4) != 0) {
                SkipStage = 1;
            }
            if ((AchievementRet & 8) != 0) {
                FadeOutTimer = 1.0f;
                Stage = 12;
            }
            break;
        case 12:
            if (ProcessTimer(FadeOutTimer) != 0) {
                NewStatusAllDone = 1;
                Finished = 1;
                Stage = 13;
            }
            break;
        }
        if (PrevStage != Stage) {
            PlayedSkipSfx = 0;
        }
        CanSkip = 0;
        FinishStage = 0;
        if (CanFinish != 0) {
            Game.InOptionsMenu = 1;
            if (jpad[0] != NULL && (jpad[0]->paddata_db & 0x40) != 0) {
                if (PlayedSkipSfx == 0) {
                    PlayedSkipSfx = 1;
                    PlaySfxById(NewStatSfx[1], NULL);
                }
                CanSkip = 1;
            }
        }
        if (SkipStage != 0) {
            if (NewStatWindow[1] != NULL && !NewStatWindow[1]->active) {
                NewStatWindow[1]->Activate(1);
            }
            if (jpad[0] != NULL && (jpad[0]->paddata_db & 0x40) != 0) {
                if (PlayedFinishSfx == 0) {
                    PlayedFinishSfx = 1;
                    PlaySfxById(NewStatSfx[1], NULL);
                }
                CanSkip = 1;
                FinishStage = 1;
            }
        }
        AchievementRet = Achievements.Process(AchievementFlags);
        SilverCanisterRet = SilverCanisters.Process(SilverCanisterFlags);
        GoldCanisterRet = GoldCanisters.Process(GoldCanisterFlags);
        LegoCountRet = LegoCount.Process(LegoCountFlags);
        Boss3DRet = Boss3D.Process(Boss3DFlags);
        LevelBossRet = LevelBoss.Process(LevelBossFlags);
        SilverCanisterFlags = 0;
        GoldCanisterFlags = 0;
        LegoCountFlags = 0;
        Boss3DFlags = 0;
        LevelBossFlags = 0;
    Draw:
        if (Game.InOptionsMenu != 0 && RequestedAutoSave == 0) {
            RequestedAutoSave = 1;
            TheProfile.PleaseAutoSaveGame = 1;
            TheProfile.SaveLoadInProgress = 1;
        }
        if (DAT_006518d8 > 1 && Finished != 0) {
            DoneCounter--;
            if (DoneCounter < 0) {
                DAT_006518d8 = 100;
            }
        }
        if (DAT_0065183c != 0 && Finished != 0) {
            Done = 1;
        }
        Game.IsOnStatusScreen = 1;
        for (i = 0; i < 6; i++) {
            if (NewStatSfx[i] >= 0) {
                SetSoundBitsBySingleId(NewStatSfx[i], SetSfxBit_On);
            }
        }
        if (theSoundManager != NULL) {
            theSoundManager->ProcessEvenWhenPaused(NULL, NULL);
        }
        if (DAT_00652554 != 0) {
            Debris(0);
        }
        ProcessInputs();
        ProcessBuildInfoStage(BuildInfoStage);
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
        if (FadeOutTimer <= 0.0f) {
            theGuiMaker->CloseAllWindowsImmediately(NULL);
        }
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, 0, 1.0f);
        if (RENDERBG != 0 && Finished == 0 && theGuiMaker != NULL) {
            mtl = Game.LoadingScreenCurrentSlotA;
            if (Game.GenFlags[0xa7] != 0) {
                mtl = 0;
            }
            if (Game.LoadingScreenMtl[mtl] != NULL) {
                NuRndrRect2di(LoadingRectX, LoadingRectY, LoadingRectW, LoadingRectH, 0x80808080, Game.LoadingScreenMtl[mtl]);
            }
        }
        NuRndrEndScene();
        NuRndrBeginSceneEx(1, 2, 1);
        rtlResetEx(&TempRtlData, 1);
        TempRtlData.specular_intensity = TEMPSPECINTENSITY;
        TempRtlData.amb.r = 1.0f;
        TempRtlData.amb.g = 1.0f;
        TempRtlData.amb.b = 1.0f;
        TempRtlData.cols[0].r = TempRtlData.cols[0].g = TempRtlData.cols[0].b = 0.0f;
        TempRtlData.cols[1].r = TempRtlData.cols[1].g = TempRtlData.cols[1].b = 0.0f;
        TempRtlData.cols[2].r = TempRtlData.cols[2].g = TempRtlData.cols[2].b = 0.0f;
        SetLights(&BaseCol, (NUVEC *)&NewBaseColDir, &TempRtlData.cols[1], &TempRtlData.dirs[1], &TempRtlData.cols[2], &TempRtlData.dirs[2], (NUVEC *)&BaseSpecAmb, (NUVEC *)&BaseSpecDir, TempRtlData.specular_intensity);
        if (Finished == 0) {
            Achievements.Render();
            Boss3D.Render();
        }
        if (TheProfile.BlockingMenuInProgress() != 0 || (((int(__fastcall *)(GameSystem *))NuZeroFolded)(&Game) != 0 && Finished == 0)) {
            SilverCanisters.Render();
            GoldCanisters.Render();
            if (DAT_00652554 != 0) {
                DebrisDraw(0, 0);
            }
        }
        if (theGuiMaker != NULL) {
            wide = TheProfile.GetPrefWideScreen();
            theGuiMaker->m_Widescreen = wide;
            theGuiMaker->m_WideMultiplier = wide != 0 ? 0.75f : 1.0f;
            theGuiMaker->Render();
        }
        NuRndrEndScene();
        NuRndrBeginSceneEx(1, 2, 1);
        if (TheProfile.BlockingMenuInProgress() == 0 && ((int(__fastcall *)(GameSystem *))NuZeroFolded)(&Game) == 0 && Finished == 0) {
            SilverCanisters.Render();
            GoldCanisters.Render();
            if (DAT_00652554 != 0) {
                DebrisDraw(0, 0);
            }
        }
        NuRndrEndScene();
        NuRndrBeginSceneEx(1, 2, 1);
        if (Finished == 0) {
            Fade = 1.0f - FadeOutTimer;
            if (Fade < FadeInTimer) {
                Fade = FadeInTimer;
            }
            if (theGuiMaker != NULL) {
                mtl = Game.LoadingScreenCurrentSlotA;
                if (Game.GenFlags[0xa7] != 0) {
                    mtl = 0;
                }
                if (Game.LoadingScreenMtl[mtl] != NULL) {
                    NuRndrRect2di(LoadingRectX, LoadingRectY, LoadingRectW, LoadingRectH, (int)(Fade * 255.0f) << 24, Game.LoadingScreenMtl[mtl]);
                }
            }
        }
        if (Game.BlockingTrcMenu(0) == 0) {
            DrawMenu(0);
        }
        NuRndrEndScene();
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
    } while (Done == 0);
    if (LoadingCam != NULL) {
        NuCameraDestroy(LoadingCam);
        LoadingCam = NULL;
    }
    for (i = 0; i < 15; i++) {
        if (NewStatWindow[i] != NULL) {
            NewStatWindow[i]->ActivateWithoutAnim(0);
            NewStatWindow[i] = NULL;
        }
    }
    theGuiMaker->CloseAllWindowsImmediately(NULL);
    Game.Field438 = 0;
    Game.GenFlags[0x72] = 1;
}

/* The unlock pop-up the status screen starts for each kind of pending unlock (0x45d960; name ours). */
void ShowUnlockMessage(int type);
extern "C" int multithreaded;
/* Set once the status screen has nothing left to show (PS2 StatusScreenFinished). */
// GLOBAL: BIONICLE 0x65191c
int StatusScreenFinished;
// GLOBAL: BIONICLE 0x651914
static int NOLOADINGSCREENGFX;
// GLOBAL: BIONICLE 0x604dd8
static float LEGOACTIONSPEEDB = 10000.0f;
// GLOBAL: BIONICLE 0x604ddc
static float LEGOACTIONAPEEDDELTA = 1000.0f;
// GLOBAL: BIONICLE 0x604de0
static int UnlockPiraka3DStage = 10;
// GLOBAL: BIONICLE 0x604de4
static float UnlockPiraka3DStageTimer = 5.0f;

/* The loading screens' pictures: a row per zone (the random ones first), the bonus and Piraka
 * rows last (PS2: RandomDefaultScreenName, VolcanoLoadScreens ... PirakaLoadScreens). */
// GLOBAL: BIONICLE 0x604bb0
static char *LoadScreens[10][6] = {
    {
        // STRING: BIONICLE 0x5d43f4
        "gui\\gfx\\SplashScreen\\Loading_Random1.pnt",
        // STRING: BIONICLE 0x5d43c8
        "gui\\gfx\\SplashScreen\\Loading_Random2.pnt",
        // STRING: BIONICLE 0x5d439c
        "gui\\gfx\\SplashScreen\\Loading_Random3.pnt",
        // STRING: BIONICLE 0x5d4370
        "gui\\gfx\\SplashScreen\\Loading_Random4.pnt",
        // STRING: BIONICLE 0x5d4344
        "gui\\gfx\\SplashScreen\\Loading_Random5.pnt",
        // STRING: BIONICLE 0x5d4318
        "gui\\gfx\\SplashScreen\\Loading_Random6.pnt",
    },
    {
        // STRING: BIONICLE 0x5d42ec
        "gui\\gfx\\SplashScreen\\Loading_Volcano1.pnt",
        // STRING: BIONICLE 0x5d42c0
        "gui\\gfx\\SplashScreen\\Loading_Volcano2.pnt",
        // STRING: BIONICLE 0x5d4294
        "gui\\gfx\\SplashScreen\\Loading_Volcano3.pnt",
        // STRING: BIONICLE 0x5d4268
        "gui\\gfx\\SplashScreen\\Loading_Volcano4.pnt",
    },
    {
        // STRING: BIONICLE 0x5d4240
        "gui\\gfx\\SplashScreen\\Loading_Water1.pnt",
        // STRING: BIONICLE 0x5d4218
        "gui\\gfx\\SplashScreen\\Loading_Water2.pnt",
        // STRING: BIONICLE 0x5d41f0
        "gui\\gfx\\SplashScreen\\Loading_Water3.pnt",
        // STRING: BIONICLE 0x5d41c8
        "gui\\gfx\\SplashScreen\\Loading_Water4.pnt",
    },
    {
        // STRING: BIONICLE 0x5d4198
        "gui\\gfx\\SplashScreen\\Loading_Stronghold1.pnt",
        // STRING: BIONICLE 0x5d4168
        "gui\\gfx\\SplashScreen\\Loading_Stronghold2.pnt",
        // STRING: BIONICLE 0x5d4138
        "gui\\gfx\\SplashScreen\\Loading_Stronghold3.pnt",
        // STRING: BIONICLE 0x5d4108
        "gui\\gfx\\SplashScreen\\Loading_Stronghold4.pnt",
    },
    {
        // STRING: BIONICLE 0x5d40dc
        "gui\\gfx\\SplashScreen\\Loading_Mountain1.pnt",
        // STRING: BIONICLE 0x5d40b0
        "gui\\gfx\\SplashScreen\\Loading_Mountain2.pnt",
        // STRING: BIONICLE 0x5d4084
        "gui\\gfx\\SplashScreen\\Loading_Mountain3.pnt",
        // STRING: BIONICLE 0x5d4058
        "gui\\gfx\\SplashScreen\\Loading_Mountain4.pnt",
    },
    {
        // STRING: BIONICLE 0x5d402c
        "gui\\gfx\\SplashScreen\\Loading_Jungle1.pnt",
        // STRING: BIONICLE 0x5d4000
        "gui\\gfx\\SplashScreen\\Loading_Jungle2.pnt",
        // STRING: BIONICLE 0x5d3fd4
        "gui\\gfx\\SplashScreen\\Loading_Jungle3.pnt",
        // STRING: BIONICLE 0x5d3fa8
        "gui\\gfx\\SplashScreen\\Loading_Jungle4.pnt",
    },
    {
        // STRING: BIONICLE 0x5d3f7c
        "gui\\gfx\\SplashScreen\\Loading_Desert1.pnt",
        // STRING: BIONICLE 0x5d3f50
        "gui\\gfx\\SplashScreen\\Loading_Desert2.pnt",
        // STRING: BIONICLE 0x5d3f24
        "gui\\gfx\\SplashScreen\\Loading_Desert3.pnt",
        // STRING: BIONICLE 0x5d3ef8
        "gui\\gfx\\SplashScreen\\Loading_Desert4.pnt",
    },
    {
        // STRING: BIONICLE 0x5d3ed0
        "gui\\gfx\\SplashScreen\\Loading_BigBad.pnt",
    },
    {
        // STRING: BIONICLE 0x5d3ea8
        "gui\\gfx\\SplashScreen\\Loading_Bonus1.pnt",
        // STRING: BIONICLE 0x5d3e80
        "gui\\gfx\\SplashScreen\\Loading_Bonus2.pnt",
        // STRING: BIONICLE 0x5d3e58
        "gui\\gfx\\SplashScreen\\Loading_Bonus3.pnt",
    },
    {
        // STRING: BIONICLE 0x5d3e2c
        "gui\\gfx\\SplashScreen\\Loading_Piraka1.pnt",
        // STRING: BIONICLE 0x5d3e00
        "gui\\gfx\\SplashScreen\\Loading_Piraka2.pnt",
    },
};
// GLOBAL: BIONICLE 0x604ca4
static char *PegiScreenName =
    // STRING: BIONICLE 0x5d3dc0
    "gui\\gfx\\splashscreen\\pegi.pnt";

// FUNCTION: BIONICLE 0x484e60
void LoadingScreenLoop_New(void (*dofn)(bgprocinfo_s *info), int total) {
    int Stage;
    int PendingStage;
    int UnlockType;
    float ItemTimer;
    int WindowsClosed;
    float LegoSpeed;
    int Outro;
    int RequestedAutoSave;
    int AlmostFinished;
    GUIWindow *StatWindow[21];
    int Done;
    int Exit;
    float OutroTimer;
    LoadingBgFn *Fn;
    int Already;
    NEWUNLOCK NewUnlock;
    int Hold;
    int CanExit;
    int Ready;
    int i;
    int slot;
    int zone;
    int rnd;
    int wide;
    int mtl;
    PENDINGUNLOCK *Pending;
    char *Name;
    char acBuf[260];

    DAT_00651918 = 0;
    Stage = UnlockPiraka3DStage = 10;
    LegoSpeed = LEGOACTIONSPEEDA;
    OutroTimer = 10.0f;
    UnlockPiraka3DStageTimer = 5.0f;
    Game.GenFlags[0x8f] = 0;
    DAT_006518d8 = 0;
    LoadingLinkUpStageA = 0;
    PirakaDrawAngleY = 0;
    LoadingLinkUpStageB = 0;
    DAT_00651918 = Game.GenFlags[0x4c];
    Game.GenFlags[0x4c] = 0;
    Fn = (LoadingBgFn *)dofn;
    Exit = 0;
    Done = 0;
    AlmostFinished = 0;
    PendingStage = 0;
    Hold = 0;
    Outro = 0;
    UnlockType = 0;
    WindowsClosed = 0;
    DAT_00651738 = theGuiMaker->FindWindow("CustomFade", 1);
    if (DAT_00651738 != NULL) {
        DAT_00651738->Activate(0);
    }
    DAT_0065173c = 0.0f;
    if (multithreaded == 0) {
        LoadingScreenLoop_NoBgLoad((LoadingBgFn *)dofn, total);
        Game.GenFlags[0x72] = 1;
        return;
    }
    if (Game.GenFlags[0x72] == 0) {
        LoadingScreenLoop_MainIntro((LoadingBgFn *)dofn, total);
        goto Finish;
    }
    if (Game.GenFlags[0xa4] != 0) {
        LoadingScreenLoop((LoadingBgFn *)dofn, total);
        return;
    }
    if (DAT_00651918 == 1 && Game.GenFlags[0xa7] != 0) {
        LoadingScreenLoop_NewStatus((LoadingBgFn *)dofn, total);
        return;
    }
    LoadingCam = NuCameraCreate();
    if (LoadingCam != NULL) {
        NuMtxSetIdentity(&LoadingCam->mtx);
        LoadingCam->scale.x = 1.0f;
        LoadingCam->aspect = 0.75f;
        LoadingCam->farclip = 3000.0f;
        LoadingCam->nearclip = 0.3f;
        LoadingCam->fov = 0.5f;
        LoadingCam->mtx._00 = 1.0f;
        LoadingCam->mtx._01 = 0.0f;
        LoadingCam->mtx._02 = 0.0f;
        LoadingCam->mtx._10 = 0.0f;
        LoadingCam->mtx._11 = 1.0f;
        LoadingCam->mtx._12 = 0.0f;
        LoadingCam->mtx._20 = 0.0f;
        LoadingCam->mtx._21 = 0.0f;
        LoadingCam->mtx._22 = 1.0f;
        LoadingCam->mtx._30 = 0.0f;
        LoadingCam->mtx._31 = 0.0f;
        LoadingCam->mtx._32 = -5.0f;
    }
    NuCameraSet(LoadingCam);
    Game.LoadingScreenCurrentSlotA = 0;
    Game.LoadingScreenCurrentSlotB = 0;
    SfxId1 = -1;
    SfxId2 = -1;
    SfxId3 = -1;
    SfxId4 = -1;
    SfxId5 = -1;
    SfxId6 = -1;
    if (Game.NoMemCardCheckRequired == 0) {
        TheProfile.OkToCheckHardware = 1;
    }
    if (DAT_00651918 == 0) {
        slot = Game.LevelSlotToLoad;
        if (slot > -1) {
            slot = Game.LevelsAvailable->LevelTypeSlot[Game.LevelSlotToLoad];
            zone = Game.LevelsAvailable->LevelSetSlot[Game.LevelSlotToLoad] - 1;
            if (zone > 0 && zone < 8) {
                Name = LoadScreens[zone][slot];
            } else if (zone == 8) {
                if (slot < 0 || slot > 2) {
                    slot = 0;
                }
                Name = LoadScreens[8][slot];
            } else if (zone == 0 && slot == 3) {
                Name = LoadScreens[9][NuRandInt() & 1];
            } else {
                Name = LoadScreens[0][NuRandInt() % 6];
            }
        } else {
            Name = LoadScreens[0][NuRandInt() % 6];
        }
        Game.LoadLoadingScreen1(Name, (int)DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, 0x200000);
        if (Game.GenFlags[0x2c] != 0) {
            Game.LoadLoadingScreen(&PegiScreenName, Game.LoadingScreenMtl, Game.LoadingScreenTexId, 1, (int)DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, 1, &Game.LoadingScreenBufferStart, &Game.LoadingScreenBufferEnd, &Game.LoadingMasksPntr);
            UnlockType = 1;
            Hold = 1;
        }
    } else if (Game.GenFlags[0x57] != 0) {
        DAT_00651918 = 0;
        // STRING: BIONICLE 0x5d46fc
        sprintf(acBuf, "gui\\gfx\\SplashScreen\\outro_splash_%s.pnt", theGuiMaker->GetCurrentLanguageString());
        Game.LoadLoadingScreen1(acBuf, (int)DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, 0x200000);
        Outro = 1;
        Game.ScriptPrint = 1;
        Hold = 1;
    } else {
        char StatusBack[] = "gui\\gfx\\Unlock\\status_back.pnt";
        rnd = NuRandInt() % 6;
        if (Game.LastLevelCompleted != 0) {
            Name = StatusBack;
        } else if (rnd > 0 && rnd < 6) {
            Name = LoadScreens[0][0] + rnd;
        } else {
            Name = LoadScreens[0][0];
        }
        Game.LoadLoadingScreen1(Name, (int)DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, 0x289800);
        Game.LoadLoadingMasks((int)DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc, 0);
        if (DAT_00651918 == 1) {
            Hold = 1;
            if (Game.GenFlags[0x98] != 0 && theSoundManager != NULL) {
                // STRING: BIONICLE 0x5d46ec
                i = theSoundManager->FindStreamByName("Level_complete");
                theSoundManager->ResetLevelMusic();
                theSoundManager->SetMusicOverride((short)i);
            }
        } else {
            Hold = 0;
        }
    }
    DAT_00652558 = total;
    Game.Field438 = 1;
    LoadingProgress = 0;
    DAT_0065183c = 0;
    for (i = 0; i < 21; i++) {
        StatWindow[i] = NULL;
    }
    if (Game.LoadingScreenMtl[0] != NULL) {
        // STRING: BIONICLE 0x5d46e4
        StatWindow[0] = theGuiMaker->FindWindow("Loading", 1);
    }
    StatWindow[2] = theGuiMaker->FindWindow("LoadingInfo", 1);
    StatWindow[9] = theGuiMaker->FindWindow("StatusLoadingBar", 1);
    StatWindow[19] = NULL;
    StatusScreenFinished = 0;
    DAT_00651920 = 0;
    if (DAT_00651918 == 1) {
        zone = Game.LevelsAvailable->LevelType[Game.LastLevelPlayed];
        zone = ZonePirakaType(zone);
        i = TheProfile.IsPirakaPending(zone + -6);
        if (i != 0) {
            UnlockPiraka3DStage = 0;
        }
        StatWindow[2] = theGuiMaker->FindWindow("LoadingInfo", 1);
        if (Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed] == 0) {
            StatWindow[4] = theGuiMaker->FindWindow("LoadingStatusMaskUnlock", 1);
        }
        if (Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed] == 0) {
            StatWindow[5] = theGuiMaker->FindWindow("LoadingStatusCharacterUnlock", 1);
        }
        if (Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed] == 0) {
            // STRING: BIONICLE 0x5d46cc
            StatWindow[6] = theGuiMaker->FindWindow("LoadingStatusAcheive", 1);
        }
        StatWindow[7] = theGuiMaker->FindWindow("StatusLevel", 1);
        StatWindow[3] = theGuiMaker->FindWindow("StatusCompleted", 1);
        StatWindow[11] = theGuiMaker->FindWindow("StatusLoadingUnlockCharacter", 1);
        StatWindow[12] = theGuiMaker->FindWindow("StatusLoadingUnlockMask", 1);
        StatWindow[13] = theGuiMaker->FindWindow("StatusLoadingUnlockLevel", 1);
        // STRING: BIONICLE 0x5d46b0
        StatWindow[14] = theGuiMaker->FindWindow("StatusLoadingUnlockLevChar", 1);
        StatWindow[15] = theGuiMaker->FindWindow("StatusLoadingUnlockPiraka", 1);
        if (Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed] == 0) {
            StatWindow[16] = theGuiMaker->FindWindow("StatusLoadingLegoCount", 1);
        } else {
            // STRING: BIONICLE 0x5d4694
            StatWindow[17] = theGuiMaker->FindWindow("BonusStatusLoadingLegoCount", 1);
        }
        StatWindow[18] = theGuiMaker->FindWindow("StatusLoadingUnlockAchievment", 1);
        StatWindow[10] = theGuiMaker->FindWindow("StatusLoadingDone", 1);
        StatWindow[20] = theGuiMaker->FindWindow("StatusLoadingUnlockPiraka3d", 1);
        TheProfile.GetNextPending(-1);
        ItemTimer = 1.0f;
        i = Game.LevelsAvailable->BonusStage[Game.LastLevelPlayed];
        if (i != 0 && Game.LastLevelCompleted != 0 && LastDeadCount > TheProfile.BonusKills[i - 1]) {
            TheProfile.BonusKills[i - 1] = LastDeadCount;
        }
    } else {
        StatusScreenFinished = 1;
        if (Hold != 0) {
            // STRING: BIONICLE 0x5d4688
            StatWindow[10] = theGuiMaker->FindWindow("LoadingDone", 1);
        }
    }
    if (Outro != 0) {
        StatWindow[10] = NULL;
        StatWindow[9] = NULL;
    }
    theGuiMaker->CloseAllWindowsImmediately(NULL);
    if (NOLOADINGSCREENGFX != 0) {
        for (i = 0; i < 21; i++) {
            StatWindow[i] = NULL;
        }
    }
    if (StatWindow[16] != NULL) {
        StatWindow[16]->Activate(1);
    }
    if (StatWindow[17] != NULL) {
        StatWindow[17]->Activate(1);
    }
    if (StatWindow[0] != NULL) {
        StatWindow[0]->Activate(1);
    }
    if (StatWindow[2] != NULL) {
        StatWindow[2]->Activate(1);
    }
    if (StatWindow[8] != NULL) {
        StatWindow[8]->Activate(1);
    }
    if (StatWindow[3] != NULL) {
        StatWindow[3]->Activate(1);
    }
    if (StatWindow[4] != NULL) {
        StatWindow[4]->Activate(1);
    }
    if (StatWindow[5] != NULL) {
        StatWindow[5]->Activate(1);
    }
    if (StatWindow[6] != NULL) {
        StatWindow[6]->Activate(1);
    }
    if (StatWindow[9] != NULL) {
        StatWindow[9]->Activate(1);
    }
    bgPostRequest((bgprocdofn *)Fn, (bgprocackfn *)LoadingScreenAck, NULL, 0);
    if (UnlockType != 0) {
        // STRING: BIONICLE 0x5d4680
        theGuiMaker->ActivateWindow("esrb", 1);
    }
    do {
        Ready = 1;
        if (Game.GenFlags[0x6b] == 0 && RequestedAutoSave == 0 && DAT_00651918 == 1) {
            RequestedAutoSave = 1;
            TheProfile.PleaseAutoSaveGame = 1;
            TheProfile.SaveLoadInProgress = 1;
        }
        if (DAT_006518d8 >= 2 || DAT_0065183c != 0) {
            if (RequestedAutoSave == 0 && DAT_00651918 == 1) {
                RequestedAutoSave = 1;
                TheProfile.PleaseAutoSaveGame = 1;
                TheProfile.SaveLoadInProgress = 1;
            }
            AlmostFinished = 1;
        }
        if (UnlockPiraka3DStage != 0 && (WindowsClosed != 0 || (CanExit == 0 && (AlmostFinished == 0 || (jpad[0] != NULL && (jpad[0]->paddata & 0x40) != 0))))) {
            Ready = 0;
        }
        CanExit = Ready;
        if (((int(__fastcall *)(GameSystem *))NuZeroFolded)(&Game) != 0 || TheProfile.BlockingMenuInProgress() != 0) {
            CanExit = 0;
        }
        if (StatusScreenFinished == 0) {
            CanExit = 0;
        }
        if (StatWindow[9] != NULL) {
            StatWindow[9]->Activate(AlmostFinished == 0);
        }
        if (StatWindow[10] != NULL && CanExit != 0 && !StatWindow[10]->active && (UnlockPiraka3DStage == 0 || UnlockPiraka3DStage == 10 || UnlockPiraka3DStage == 4)) {
            StatWindow[10]->Activate(1);
        }
        if (DAT_00651918 == 1) {
            if (DAT_00651920 == 0 && PendingStage != 0 && (jpad[0]->paddata & 0x40) != 0) {
                DAT_00651920 = 1;
                PlaySfxById(SfxId1, NULL);
            }
            Game.IsOnStatusScreen = 1;
            if ((WindowsClosed == 0 || Hold != 0) && TheProfile.BlockingMenuInProgress() == 0) {
                if ((Stage == 0 || Stage == 10) && (UnlockPiraka3DStage == 0 || UnlockPiraka3DStage == 10) && StatWindow[7] != NULL) {
                    if (!StatWindow[7]->active && DAT_00651920 == 0) {
                        PlaySfxById(SfxId3, NULL);
                    }
                    StatWindow[7]->Activate(1);
                }
                if (UnlockPiraka3DStage >= 3 && UnlockPiraka3DStage != 10) {
                    PendingStage = 100;
                }
                if (ProcessTimer(ItemTimer) != 0 || DAT_00651920 != 0) {
                    if (PendingStage == 0) {
                        LegoSpeed = FRAMETIME * LEGOACTIONAPEEDDELTA + LegoSpeed;
                        if (LegoSpeed > LEGOACTIONSPEEDB) {
                            LegoSpeed = LEGOACTIONSPEEDB;
                        }
                        if (TheProfile.PendingLegoCollected > 0) {
                            TheProfile.ActionPendingLegoCount((int)LegoSpeed);
                        } else {
                            PendingStage = 1;
                        }
                    } else if (PendingStage < 4) {
                        if (PendingStage == 1) {
                            UnlockType = 0;
                        } else if (PendingStage == 2) {
                            UnlockType = 2;
                        } else if (PendingStage == 3) {
                            UnlockType = 1;
                        }
                        Pending = TheProfile.GetNextPending(UnlockType);
                        if (Pending == NULL) {
                            PendingStage++;
                        } else {
                            i = TheProfile.ActionPending(Pending, &NewUnlock, &Already);
                            if (Already == 0) {
                                ItemTimer = 1.5f;
                            }
                            if (i != 0) {
                                if (NewUnlock.UnlockType == 0) {
                                    Game.LastMaskUnlocked = NewUnlock.UnlockId;
                                    mtl = 12;
                                } else if (NewUnlock.UnlockType == 1) {
                                    mtl = 11;
                                } else {
                                    goto Skip;
                                }
                                if (StatWindow[mtl] != NULL && DAT_00651920 == 0) {
                                    ItemTimer = 2.5f;
                                    StatWindow[mtl]->Activate(1);
                                    PlaySfxById(SfxId3, NULL);
                                }
                            }
                        }
                    } else if (PendingStage == 5) {
                        if (Game.LastUnlockedChar < 0 || StatWindow[14] == NULL || Game.LevelsAvailable->LevelTypeSlot[Game.LastLevelPlayed] == 3 || StatWindow[14]->active || DAT_00651920 != 0) {
                            PendingStage = 6;
                        } else {
                            ItemTimer = 2.5f;
                            StatWindow[14]->Activate(1);
                            PendingStage = 6;
                            PlaySfxById(SfxId3, NULL);
                        }
                    } else if (PendingStage == 4) {
                        TheProfile.ActionPendingBionicle();
                        TheProfile.ActionPendingBionicleLevel();
                        PendingStage = 5;
                        ShowUnlockMessage(3);
                    } else if (PendingStage == 6) {
                        Game.LastAchievmentUnlocked = -1;
                        if (Game.NumAchievmentsUnlocked == 0) {
                            PendingStage = 7;
                        } else {
                            Game.NumAchievmentsUnlocked--;
                            Game.LastAchievmentUnlocked = Game.AchievmentsUnlocked[Game.NumAchievmentsUnlocked];
                            if (StatWindow[18] != NULL && DAT_00651920 == 0) {
                                ItemTimer = 2.5f;
                                StatWindow[18]->Activate(1);
                                PlaySfxById(SfxId3, NULL);
                            }
                            ShowUnlockMessage(0);
                        }
                    } else if (PendingStage == 7) {
                        ShowUnlockMessage(1);
                        PendingStage = 8;
                        StatusScreenFinished = 1;
                    }
                }
            }
        }
    Skip:
        if (Outro != 0 && ProcessTimer(OutroTimer) != 0) {
            Hold = 0;
        }
        if (UnlockPiraka3DStage == 1 && (jpad[0] == NULL || (jpad[0]->paddata & 0x40) == 0)) {
            UnlockPiraka3DStage = 2;
        }
        if (Stage == 1 && (jpad[0] == NULL || (jpad[0]->paddata & 0x40) == 0)) {
            Stage = 2;
        }
        if ((DAT_006518d8 >= 2 || UnlockPiraka3DStage == 2) && Hold == 0 && (Stage == 2 || UnlockPiraka3DStage == 2)) {
            for (i = 0; i < 21; i++) {
                if (StatWindow[i] != NULL && i != 0) {
                    StatWindow[i]->Activate(0);
                }
            }
            if (Stage == 2) {
                if (StatWindow[19] != NULL) {
                    StatWindow[19]->Activate(1);
                }
                Stage = 3;
            }
            if (UnlockPiraka3DStage == 2) {
                if (StatWindow[20] != NULL) {
                    StatWindow[20]->Activate(1);
                }
                UnlockPiraka3DStage = 3;
            }
        }
        if (Stage == 3 && (StatWindow[19] == NULL || !StatWindow[19]->active)) {
            Stage = 4;
        }
        if (UnlockPiraka3DStage == 3 && ProcessTimer(UnlockPiraka3DStageTimer) != 0) {
            UnlockPiraka3DStage = 4;
        }
        if (DAT_006518d8 >= 2 && UnlockPiraka3DStage >= 5 && Hold == 0 && (Stage >= 4 || UnlockPiraka3DStage == 5)) {
            if (Game.LoadingScreenMtl[0] == NULL) {
                DAT_006518d8 = 100;
            } else {
                if (StatWindow[0] != NULL) {
                    StatWindow[0]->Activate(0);
                }
                if (Game.LevelsAvailable->AllMem[Game.LevelsAvailable->CurrentLevelSlot] == 0) {
                    DAT_006518d8 = 50;
                } else if (StatWindow[0] == NULL || !StatWindow[0]->active) {
                    DAT_006518d8++;
                }
                if (StatWindow[2] != NULL) {
                    StatWindow[2]->Activate(0);
                }
            }
        }
        if (Stage == 4 && DAT_006518d8 >= 5) {
            Stage = 5;
        }
        if (UnlockPiraka3DStage == 5 && DAT_006518d8 >= 5) {
            UnlockPiraka3DStage = 6;
        }
        if (Outro != 0 && DAT_006518d8 >= 5 && UnlockPiraka3DStage >= 6) {
            if (Game.GenFlags[0x2c] != 0) {
                Game.ExitGame(0);
            }
            Game.ScriptPrint = 0;
        }
        if (Stage >= 5 && UnlockPiraka3DStage >= 6) {
            if (AlmostFinished != 0 && WindowsClosed == 0 && Hold == 0) {
                for (i = 0; i < 21; i++) {
                    if (StatWindow[i] != NULL) {
                        StatWindow[i]->Activate(0);
                    }
                }
                WindowsClosed = 1;
            }
            if (Done == 0) {
                if (WindowsClosed != 0 && Game.LoadingScreenMtl[0] == NULL) {
                    Ready = 1;
                    Done = 1;
                    for (i = 0; i < 21; i += 3) {
                        if (StatWindow[i] != NULL && StatWindow[i]->active) {
                            Ready = 0;
                        }
                        if (StatWindow[i + 1] != NULL && StatWindow[i + 1]->active) {
                            Ready = 0;
                        }
                        if (StatWindow[i + 2] != NULL && StatWindow[i + 2]->active) {
                            Ready = 0;
                        }
                    }
                    Done = Ready;
                    if (Ready != 0) {
                        theCutSceneManager->FadeIn(1);
                        goto Closed;
                    }
                }
            } else {
            Closed:
                if (DAT_0065183c != 0) {
                    Exit = 1;
                }
            }
        }
        ProcessInputs();
        ProcessBuildInfoStage(BuildInfoStage);
        if (Hold != 0) {
            if (CanExit != 0) {
                Game.InOptionsMenu = 1;
                goto Held;
            }
        } else {
        Held:
            if (CanExit != 0 && ((jpad[0] != NULL && (jpad[0]->paddata & 0x40) != 0) || StatWindow[10] == NULL)) {
                Hold = 0;
            }
        }
        if (UnlockPiraka3DStage >= 10 && Stage == 0 && Hold == 0) {
            Stage = 1;
        }
        if (UnlockPiraka3DStage == 0) {
            if (Hold == 0) {
                UnlockPiraka3DStage = 1;
            }
        } else if (UnlockPiraka3DStage == 4 && jpad[0] != NULL && (jpad[0]->paddata & 0x40) != 0) {
            UnlockPiraka3DStage = 5;
        }
        if (theGuiMaker != NULL) {
            theGuiMaker->Process(FRAMETIME);
        }
        ProcessSparkleSfx();
        NuFrameBegin();
        NuRndrBeginSceneEx(1, 2, 1);
        NuRndrClear(0xb00, 0, 1.0f);
        if (theGuiMaker != NULL) {
            wide = TheProfile.GetPrefWideScreen();
            theGuiMaker->m_Widescreen = wide;
            theGuiMaker->m_WideMultiplier = wide != 0 ? 0.75f : 1.0f;
            theGuiMaker->Render();
        }
        NuRndrEndScene();
        NuRndrBeginSceneEx(1, 2, 1);
        if (UnlockPiraka3DStage >= 3 && UnlockPiraka3DStage <= 4) {
            DrawLoadingPiraka();
        }
        {
            NUCAMERA Cam;
            NuCameraGet(&Cam);
            if (DAT_00652554 != 0 && ProcessTimer(SparkleTimer) == 0) {
                VuVec SparklePos;
                SparklePos.x = 0.0f;
                SparklePos.y = 0.0f;
                SparklePos.z = 0.0f;
                SparklePos.w = 1.0f;
                // STRING: BIONICLE 0x5d4670
                i = LookupDebrisEffectPage("gold_sparkles", 0);
                AddVariableShotDebrisEffectTimed3(i, (NUVEC *)&SparklePos, &nuvec_zero, 10, 1.0f, 0, 0);
                Debris(0);
                DebrisDraw(0, 0);
            }
        }
        if (Game.BlockingTrcMenu(0) == 0) {
            DrawMenu(0);
        }
        NuRndrEndScene();
        FRAMETIME = NuFrameEnd();
        CalcFrameTimes();
    } while (Exit == 0);
    if (LoadingCam != NULL) {
        NuCameraDestroy(LoadingCam);
        LoadingCam = NULL;
    }
    Game.Field438 = 0;
Finish:
    Game.GenFlags[0x72] = 1;
}
