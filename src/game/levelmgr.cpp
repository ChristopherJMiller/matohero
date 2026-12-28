#include "levelmgr.h"
#include "aicreat.h"
#include "edshootable.h"
#include "gamesys.h"
#include "lev.h"
#include "profile.h"
#include "download.h"
#include "jiggy.h"
#include "creaturemgr.h"
#include "gui/guimaker/guimaker.h"
#include "cutscn.h"
#include "scenemgr.h"
#include "scenemgr_raycast.h"
#include "target.h"
#include "creature.h"
#include "pickup.h"
#include "terrchar.h"
#include "WeaponManager.h"
#include "camera.h"
#include "frontend.h"
#include "support.h"
#include "Geoms/Geom.h"
#include "Entities/RigidBody.h"
#include "Engine/DynoScene.h"
#include "Engine/RigidMass.h"
#include "Entities/SpecialObj.h"
#include "edlevel/edobject.h"
#include "edlevel/edspecialobj.h"
#include "edlevel/edsplinedata.h"
#include "Editor/DynoEditor.h"
#include "Geoms/BoxGeom.h"
#include "Geoms/SphereGeom.h"

extern "C" {
#include <stdio.h>
#include <string.h>
#include "numtx.h"
#include "nuvu0.h"
#include "nuportal.h"
#include "folded.h"
#include "numem.h"
#include "numemblk.h"
#include "debris.h"
#include "nustring.h"
#include "nurndr.h"
#include "nuqfnt.h"
#include "nuvec.h"
#include "nutrig.h"
#include "nufloat.h"
#include "gcutscn.h"
#include "rtl/rtl.h"
#include "vfx/vfx_sys.h"
#include "gamelib/audio.h"
#include "effects/objects/part.h"
#include "../plugin/bh_hooks.h"
float instCutSceneTimeElapsed(struct instNUGCUTSCENE_s *icutscene);
void PlaySfxById(int id, NUVEC *pos);
float GetAIMessage(void *sys, char *name, void *message);
void *CheckAIMessage(void *sys, char *name, void *message);
void *SetAIMessage(void *sys, char *name, float val, void *message);
}

/* game/levelmgr.cpp (PC 0x46dff0-0x47f420; PS2: Bionicle.ps2/levelmgr.cpp). */

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern float FRAMETIME;
extern int DAT_006517d0;
extern char *DAT_0063a2cc;
extern char DAT_00651740[128];
extern char *DAT_0064dc80;
extern FPSPlayer *DAT_00652cbc;
extern GUIMaker *theGuiMaker;
extern int DAT_006517c4;
extern int DAT_00604a70;
extern float DAT_00604a74;
extern float DAT_00604a98;
extern DynoScene *GlobalDynoScene; /* the game's Dyno scene */
extern NUPAD *jpad[2];
// GLOBAL: BIONICLE 0x6517c8
static int DAT_006517c8;
extern int DAT_006517d8;
extern int DAT_006517dc;
extern int *DAT_0064dc44;
struct VuVecData;
extern VuVecData v010;
#define V010 (*(VuVec *)&v010)
#define DrawDebugSphere ((void (*)(VuVec *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
#pragma comment(linker, "/alternatename:?DebugDraw@TargetInfo@@QAEXXZ=_NuEmptyFolded")
#pragma comment(linker, "/alternatename:?DebugDraw@PUZZLESEGMENT@@QAEXXZ=_NuEmptyFolded")
extern LevelManager *DAT_006517c0;
extern NUMEMBLK *DAT_006517cc;
extern float DAT_006517f8;
extern float DAT_00651824;
extern float DAT_00651828;
extern float DAT_0065173c;
extern GUIWindow *DAT_00651738;
extern int DAT_0065069c;
// GLOBAL: BIONICLE 0x6517e4
static int DAT_006517e4;
// GLOBAL: BIONICLE 0x6517e8
static int DAT_006517e8;
extern CreatureData CData;
extern TargetManager *TheTargetManager;
extern int DAT_006517e0;
extern NUQFNT *DAT_006524f0;
void DbgPrint(int x, int y, int z, unsigned int colour, char *fmt, ...);
extern int gui_input_blocked_65251c;

/* CutSceneManager's vtable slot 6, called through a view of the object (never constructed). */
struct CsmVtable {
#if defined(_MSC_VER)
    virtual void Slot0();
#else
    /* Thing's first virtual is its destructor: one slot in MSVC's ABI, two in the Itanium ABI of the Linux
     * build, where a plain Slot0 made slot 6 (ProcessEvenWhenPaused) Process (docs/linux.md 1.19). */
    virtual ~CsmVtable();
#endif
    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual void Slot5();
    virtual void Slot6(int a, int b);
};
#define CSM_Slot6(mgr, a, b) ((CsmVtable *)(mgr))->Slot6(a, b)
/* VuVec::Magnitude expanded in place (the SSE code with a pointer local; see ContactPoint.h). */
#ifdef __clang__
#define VU_MAGNITUDE(vec, result) { (result) = bh_vu_magnitude(&(vec)); } /* the asm below in C (VuVec.h) */
#else
#define VU_MAGNITUDE(vec, result) \
    { \
        VuVec *vp_ = &(vec); \
        __asm mov eax, vp_ \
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

/* The original copies a VuMtx word by word (the PS2's VuMtx has a member-wise operator=). */
#define MTX_COPY(d, s) \
    do { \
        float *_d = &(d).m[0][0]; \
        const float *_s = &(s).m[0][0]; \
        _d[0] = _s[0]; \
        _d[1] = _s[1]; \
        _d[2] = _s[2]; \
        _d[3] = _s[3]; \
        _d[4] = _s[4]; \
        _d[5] = _s[5]; \
        _d[6] = _s[6]; \
        _d[7] = _s[7]; \
        _d[8] = _s[8]; \
        _d[9] = _s[9]; \
        _d[10] = _s[10]; \
        _d[11] = _s[11]; \
        _d[12] = _s[12]; \
        _d[13] = _s[13]; \
        _d[14] = _s[14]; \
        _d[15] = _s[15]; \
    } while (0)
inline void *operator new(size_t, void *p) throw() {
    return p;
}
#define LEV ((leveldata_s *)DAT_006509e8)
#define GF(off) (Game.GenFlags[off])
#define AISYS ((void *)((GameAI *)DAT_0064dc80)->aimessagesys)
#include "gameai.h"
extern VuVecData v0m10;
// FUNCTION: BIONICLE 0x46df70
int CutSceneManager::Func_46df70() {
    if (Field0ac != NULL && Field0ac->cutscene->cameras != NULL && Field0a0 == 0 && Field0a4 == 0) {
        return 1;
    }
    return 0;
}

/* Which Toa ability a trigger's name gives (register arguments: it is a static). */
// FUNCTION: BIONICLE 0x472da0
static int GetAbilityType(char *Name) {
    if (NuStrIStr(Name, "Red") == NULL && NuStrIStr(Name, "Fire") == NULL) {
        if (NuStrIStr(Name, "Blue") == NULL && NuStrIStr(Name, "Water") == NULL) {
            if (NuStrIStr(Name, "Green") == NULL && NuStrIStr(Name, "Jump") == NULL) {
                if (NuStrIStr(Name, "Black") == NULL && NuStrIStr(Name, "Climb") == NULL) {
                    return 0;
                }
                return 6;
            }
            return 3;
        }
        return 2;
    }
    return 1;
}

extern float CALCPOW_0_2f;

// FUNCTION: BIONICLE 0x472e50
int LevelManager::GetClimbStrafeMtx(VuMtx &PlayerMtx, ABILITYTRIGGER *Trigger, int ClimbStrafeMode, float LookAhead, VuMtx &StrafeMtx) {
    VuVec LeftPos;
    VuVec RightPos;
    VuVec LeftPosAhead;
    VuVec RightPosAhead;
    VuVec Dir;
    float DotLeft;
    float DotRight;
    int ClosestAlgorithm;
    float KValLeft;
    float KValRight;
    VuVec *Up;
    VuVec *Side;

    if (ClimbStrafeMode != 3 && ClimbStrafeMode != 4) {
        if (ClimbStrafeMode == 1) {
            *(VuVec *)&StrafeMtx.m[2][0] = *(VuVec *)&v010;
        } else if (ClimbStrafeMode == 2) {
            *(VuVec *)&StrafeMtx.m[2][0] = *(VuVec *)&v0m10;
        } else {
            *(VuVec *)&StrafeMtx.m[2][0] = *(VuVec *)&v010;
        }
        NuVecCross((NUVEC *)&StrafeMtx.m[0][0], (NUVEC *)&PlayerMtx.m[1][0], (NUVEC *)&StrafeMtx.m[2][0]);
        NuVecNorm((NUVEC *)&StrafeMtx.m[0][0], (NUVEC *)&StrafeMtx.m[0][0]);
        StrafeMtx.m[0][3] = 1.0f;
        NuVecCross((NUVEC *)&StrafeMtx.m[1][0], (NUVEC *)&StrafeMtx.m[2][0], (NUVEC *)&StrafeMtx.m[0][0]);
        return 1;
    }
    if (Trigger == NULL) {
        return 0;
    }
    ClosestAlgorithm = 0;
    if (ClimbStrafeMode == 4) {
        ClosestAlgorithm = 1;
    }
    KValLeft = FindBestSplineKVal(Trigger->ClimbStrafeSpline[0], (VuVec *)&PlayerMtx.m[3][0], &PlayerMtx, 3.0f, 1, ClosestAlgorithm);
    KValRight = FindBestSplineKVal(Trigger->ClimbStrafeSpline[1], (VuVec *)&PlayerMtx.m[3][0], &PlayerMtx, 3.0f, 1, ClosestAlgorithm);
    FindBestSplinePoint(Trigger->ClimbStrafeSpline[0], KValLeft + LookAhead, &LeftPosAhead, 0);
    FindBestSplinePoint(Trigger->ClimbStrafeSpline[1], KValRight + LookAhead, &RightPosAhead, 0);
    FindBestSplinePoint(Trigger->ClimbStrafeSpline[0], KValLeft, &LeftPos, 0);
    FindBestSplinePoint(Trigger->ClimbStrafeSpline[1], KValRight, &RightPos, 0);
    Dir.x = RightPosAhead.x - LeftPosAhead.x;
    Dir.y = RightPosAhead.y - LeftPosAhead.y;
    Dir.z = RightPosAhead.z - LeftPosAhead.z;
    Up = (VuVec *)&PlayerMtx.m[1][0];
    VuVecScaleAccum(&Dir, Up, -(Up->x * StrafeMtx.m[0][0] + Up->y * StrafeMtx.m[0][1] + Up->z * StrafeMtx.m[0][2]));
    NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
    Dir.w = 1.0f;
    NewSeekHalfLife((VuVec *)&StrafeMtx.m[0][0], &Dir, CALCPOW_0_2f);
    NuVecNorm((NUVEC *)&StrafeMtx.m[0][0], (NUVEC *)&StrafeMtx.m[0][0]);
    StrafeMtx.m[0][3] = 1.0f;
    NuVecCross((NUVEC *)&StrafeMtx.m[2][0], (NUVEC *)&StrafeMtx.m[0][0], (NUVEC *)Up);
    Side = (VuVec *)&StrafeMtx.m[2][0];
    NuVecNorm((NUVEC *)Side, (NUVEC *)Side);
    Side->w = 1.0f;
    NuVecCross((NUVEC *)&StrafeMtx.m[1][0], (NUVEC *)Side, (NUVEC *)&StrafeMtx.m[0][0]);
    DotLeft = VuVecDotRel((VuVec *)&StrafeMtx.m[0][0], &LeftPos, (VuVec *)&PlayerMtx.m[3][0]);
    DotRight = VuVecDotRel((VuVec *)&StrafeMtx.m[0][0], &RightPos, (VuVec *)&PlayerMtx.m[3][0]);
    if (DotLeft > 0.0f) {
        VuVecScaleAccum((VuVec *)&PlayerMtx.m[3][0], (VuVec *)&StrafeMtx.m[0][0], DotLeft);
    } else if (DotRight < 0.0f) {
        VuVecScaleAccum((VuVec *)&PlayerMtx.m[3][0], (VuVec *)&StrafeMtx.m[0][0], DotRight);
    } else {
        *(VuVec *)&StrafeMtx.m[3][0] = *(VuVec *)&PlayerMtx.m[3][0];
    }
    if (Game.GenFlags[0xe] != 0) {
        DrawDebugLine(&LeftPos, (VuVec *)&PlayerMtx.m[3][0], 0xffffff, 0, 2, 2500.0f);
        DrawDebugLine(&RightPos, (VuVec *)&PlayerMtx.m[3][0], 0xffffff, 0, 2, 2500.0f);
        DrawDebugLine(&LeftPosAhead, (VuVec *)&PlayerMtx.m[3][0], 0xff, 0, 2, 2500.0f);
        DrawDebugLine(&RightPosAhead, (VuVec *)&PlayerMtx.m[3][0], 0xff00, 0, 2, 2500.0f);
        DrawDebugSphere((VuVec *)&StrafeMtx.m[0][0], 1.0f, 0xff0000, 0, 2, 2500.0f);
        DrawSpline(Trigger->ClimbStrafeSpline[0], 0.2f, 0xff0000, 0xff0000, 0, 2, 2500.0f);
        DrawSpline(Trigger->ClimbStrafeSpline[1], 0.2f, 0xff0000, 0xff0000, 0, 2, 2500.0f);
    }
    return 1;
}

/* Not equal (non-inlined; at 0x46df30 the original has one copy of it). Declared inline: the
 * compiler then generates it after its callers and doesn't know its register use, so a caller
 * keeps its argument out of ecx across the call (SetCurrentProgressPos). */
// FUNCTION: BIONICLE 0x46df30
inline int VuVec::operator!=(const VuVec &v) const {
    if (x == v.x && y == v.y && z == v.z) {
        return 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x46dfb0
void FindSpecialRooms(NUGSCN *Scene, NUHSPECIAL *Special, short *RoomInfo, int Num) {
    for (; Num > 0; Num--, Special++, RoomInfo++) {
        *RoomInfo = NuPortalWhichRoom(Scene, NuSpecialGetPos(Special));
    }
}

// FUNCTION: BIONICLE 0x46dff0
void SortRoomInfo(void *ObjListVoid, int ObjSize, short *RoomInfo, int NumObj, unsigned short *RoomIndexList, VARIPTR TempBuffer, VARIPTR *BufferEnd) {
    short *RoomList[61];
    short *BackupRoomInfo;
    int NumInRoom[60];
    int Indx;
    int Count;
    char *BackupObjListVoid;
    char *Dst;
    int MemSize;
    int i;

    MemSize = ObjSize * NumObj;
    BackupObjListVoid = (char *)((TempBuffer.intaddr + 15) & ~15);
    TempBuffer.intaddr = (TempBuffer.intaddr + 15) & ~15;
    TempBuffer.intaddr += MemSize;
    BackupRoomInfo = (short *)((TempBuffer.intaddr + 3) & ~3);
    TempBuffer.intaddr = (TempBuffer.intaddr + 3) & ~3;
    TempBuffer.intaddr += NumObj * 2;
    NuMemMove(BackupObjListVoid, ObjListVoid, MemSize);
    for (i = 0; i < 61; i++) {
        RoomList[i] = (short *)((TempBuffer.intaddr + 3) & ~3);
        TempBuffer.intaddr = (TempBuffer.intaddr + 3) & ~3;
        TempBuffer.intaddr += 2000;
    }
    NuMemMove(BackupRoomInfo, RoomInfo, NumObj * 2);
    for (i = 0; i < Game.NumPortalRooms + 1; i++) {
        NumInRoom[i] = 0;
    }
    for (i = 0; i < NumObj; i++) {
        Indx = RoomInfo[i] + 1;
        RoomList[Indx][NumInRoom[Indx]] = (short)i;
        NumInRoom[Indx]++;
    }
    Count = 0;
    Dst = (char *)ObjListVoid;
    for (i = 0; i < Game.NumPortalRooms + 1; i++) {
        for (Indx = 0; Indx < NumInRoom[i]; Indx++, Count++, Dst += ObjSize) {
            NuMemMove(Dst, BackupObjListVoid + RoomList[i][Indx] * ObjSize, ObjSize);
            RoomInfo[Count] = BackupRoomInfo[RoomList[i][Indx]];
        }
        RoomIndexList[i] = (unsigned short)Count;
    }
}

// FUNCTION: BIONICLE 0x46e660
int DayNightStuff::IsNightTime() {
    if (State >= 3 && State <= 5) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x46f4d0
void LevelManager::SetDefaultComplexShadows() {
    NuRndrShadowDirCol((NUVEC *)&DefaultShadowLightDir, DefaultShadowColour, DefaultShadowFadeDist, DefaultShadowFadeFar);
}

// GLOBAL: BIONICLE 0x604b30
static float ShadowDir[4] = {-2.0f, 0.0f, -5.0f, 1.0f};

/* The shadow light's height: divided at run time (25 / 4). */
// GLOBAL: BIONICLE 0x604aa0
static float ShadowHeightDiv = 4.0f;
// GLOBAL: BIONICLE 0x604aa4
static float ShadowHeightNum = 25.0f;

// FUNCTION: BIONICLE 0x46f500
void LevelManager::ProcessComplexShadows() {
    float Height;

    Height = ShadowHeightNum / ShadowHeightDiv;
    ComplexShadowsActive = GF(0x46) == 0;
    DefaultShadowLightDir = *(VuVec *)ShadowDir;
    DefaultShadowColour = 0x17000000;
    DefaultShadowFadeDist = 25.0f;
    DefaultShadowFadeFar = 40.0f;
    DefaultShadowLightDir.y = -Height;
    NuRndrShadowDirCol((NUVEC *)&DefaultShadowLightDir, DefaultShadowColour, DefaultShadowFadeDist, DefaultShadowFadeFar);
    NuRndrShadowOnOff(ComplexShadowsActive);
}

// FUNCTION: BIONICLE 0x46f990
char *rtlGetEnvPath() {
    int len;

    NuStrCpy(DAT_00651740, LEV->Path);
    len = NuStrLen(DAT_00651740);
    if (DAT_00651740[len] != '/' && DAT_00651740[len] != '\\') {
        // STRING: BIONICLE 0x5d3834
        NuStrCat(DAT_00651740, "/");
    }
    return DAT_00651740;
}

// FUNCTION: BIONICLE 0x46f9e0
char *rtlGetEnvSceneName() {
    return LEV->SceneName;
}

// FUNCTION: BIONICLE 0x46f9f0
void *rtlGetEnvSet() {
    return DAT_006517c0->rtl;
}

// FUNCTION: BIONICLE 0x46fa00
void SetLights(NUCOLOUR3 *vCOL0, NUVEC *vDIR0, NUCOLOUR3 *vCOL1, NUVEC *vDIR1, NUCOLOUR3 *vCOL2, NUVEC *vDIR2, NUVEC *vAMB, NUVEC *vSPEC, float SpecIntensity) {
    NUCOLOUR4 Spec;

    NuRndrSetDirectionalLights(vDIR0, vCOL0, vDIR1, vCOL1, vDIR2, vCOL2);
    NuRndrSetAmbientLight(vAMB);
    if (vSPEC != NULL && DAT_006517d0 != 0) {
        if (DAT_006517d0 == 2) {
            Spec.r = 0.577f;
            Spec.g = 0.577f;
            Spec.b = 0.577f;
            Spec.a = SpecIntensity;
            NuRndrSetSpecularLight(vSPEC, &Spec);
            return;
        }
        NuRndrSetSpecularLight(vSPEC, NULL);
        return;
    }
    NuRndrSetSpecularLight(vDIR0, NULL);
}

// FUNCTION: BIONICLE 0x46faa0
void LevelManager::SetLights(NUCOLOUR3 *vCOL0, NUVEC *vDIR0, NUCOLOUR3 *vCOL1, NUVEC *vDIR1, NUCOLOUR3 *vCOL2, NUVEC *vDIR2, NUVEC *vAMB, NUVEC *vSPEC, float SpecIntensity) {
    NUCOLOUR4 Spec;

    NuRndrSetDirectionalLights(vDIR0, vCOL0, vDIR1, vCOL1, vDIR2, vCOL2);
    NuRndrSetAmbientLight(vAMB);
    if (vSPEC != NULL && DAT_006517d0 != 0) {
        if (DAT_006517d0 == 2) {
            Spec.r = 0.577f;
            Spec.g = 0.577f;
            Spec.b = 0.577f;
            Spec.a = SpecIntensity;
            NuRndrSetSpecularLight(vSPEC, &Spec);
            return;
        }
        NuRndrSetSpecularLight(vSPEC, NULL);
        return;
    }
    NuRndrSetSpecularLight(vDIR0, NULL);
}

// FUNCTION: BIONICLE 0x46fe40
int LevelManager::LevelComplete(VuVec *Vec, int FromPlayer, int IgnoreCinematic) {
    if (IgnoreCinematic == 0 && theCutSceneManager != NULL && CinematicInProgress(theCutSceneManager)) {
        if (theCutSceneManager->Func_46df70() != 0) {
            if (CutscenePendingSafetyTimer < 4.0f) {
                CutscenePendingSafetyTimer += FRAMETIME;
                return 0;
            }
        } else if (LevelCompleteSafetyTimer < 60.0f) {
            LevelCompleteSafetyTimer += FRAMETIME;
            return 0;
        }
    }
    CutscenePendingSafetyTimer = 0.0f;
    LevelCompleteSafetyTimer = 0.0f;
    if (GF(0x4b) == 0 && GF(0x91) == 0) {
        if (Vec != NULL && LevelCompleteBounds != NULL && InsideSpline(LevelCompleteBounds, Vec) != 0) {
            return 1;
        }
        // STRING: BIONICLE 0x5c93f4
        if (!(GetAIMessage(AISYS, "LevelComplete", m_LevelCompleteMsg) > 0.0f)) {
            return 0;
        }
    } else if (FromPlayer != 0) {
        GF(0x4b) = 0;
    }
    return 1;
}

// FUNCTION: BIONICLE 0x46fb50
void LevelManager::InitSkydome() {
    NUHSPECIAL Temp[30];
    int i;
    int Num;

    NUGSCN *Scene = LEV->Scene;
    numSkyObj = 0;
    // STRING: BIONICLE 0x5d3840
    numSkyObj += NuSpecialFindMulti(Scene, skyObj, "skyDome", 30, 0);
    // STRING: BIONICLE 0x5d3838
    numSkyObj += NuSpecialFindMulti(LEV->Scene, &skyObj[numSkyObj], "horizon", 30 - numSkyObj, 0);
    numSkyEd = numSkyObj;
    numSkyScale = numSkyObj;
    for (i = 0; i < numSkyObj; i++) {
        NuSpecialSetVisibility(&skyObj[i], 0);
        NuSpecialNumMtls(&skyObj[i]);
    }
    if (LEV->Skydome != NULL) {
        Num = NuSpecialFindMulti(LEV->Scene, Temp, "skyDome", 30, 0);
        for (i = 0; i < Num; i++) {
            NuSpecialSetVisibility(&Temp[i], 0);
        }
    }
}

// FUNCTION: BIONICLE 0x46fc50
int LevelManager::InsideAutoPickup(VuVec *Pos) {
    int i;

    if (AutoPickupMessage == NULL) {
        // STRING: BIONICLE 0x5d3848
        AutoPickupMessage = (AIMESSAGE *)CheckAIMessage(AISYS, "AutoPickup", NULL);
    }
    if (AutoPickupMessage != NULL) {
        if (AutoPickupMessage->val > 0.0f) {
            return 1;
        }
        if (AutoPickupMessage->val < 0.0f) {
            return 0;
        }
    }
    for (i = 0; i < AutoPickupCount; i++) {
        if (InsideSpline(AutoPickupBounds[i], Pos) != 0) {
            VuVec *Self = &DAT_00652cbc->GetPos();
            if (InsideSpline(AutoPickupBounds[i], Self) == 0) {
                return 1;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x46fd30
void LevelManager::FindAutoPickup(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline[256];
    int i;

    AutoPickupCount = GenSplineFindAllBeg(LEV->Scene, "AutoPickup", Spline, 256);
    AutoPickupBounds = (BIOSPLINE **)((Buffer->intaddr + 3) & ~3);
    Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
    Buffer->intaddr += AutoPickupCount * (int)sizeof(BIOSPLINE *);
    for (i = 0; i < AutoPickupCount; i++) {
        AutoPickupBounds[i] = GenerateBioSpline(&Spline[i], 0, 1, 0, 0.0f, Buffer, BufferEnd);
    }
}

// FUNCTION: BIONICLE 0x46fde0
void LevelManager::FindLevelComplete(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline;

    if (GenSplineFind(LEV->Scene, "LevelComplete", &Spline) != 0) {
        LevelCompleteBounds = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
    }
    m_LevelCompleteMsg = NULL;
}

// FUNCTION: BIONICLE 0x46ff80
void LevelManager::FindCutsceneTriggerSplines(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline[32];
    int i;

    // STRING: BIONICLE 0x5cc5cc
    CutsceneTriggerCount = GenSplineFindAllBeg(LEV->Scene, "cutscene", Spline, 31);
    for (i = 0; i < CutsceneTriggerCount; i++) {
        CutsceneTriggerBounds[i] = GenerateBioSpline(&Spline[i], 0, 1, 0, 0.0f, Buffer, BufferEnd);
        CutsceneTriggerNames[i] = CutsceneTriggerBounds[i]->Name + 8;
        CutsceneTriggerFlag[i] = 0;
    }
}

// FUNCTION: BIONICLE 0x470030
int LevelManager::TestCutsceneTriggerSplines(VuVec *Vec) {
    int i;
    int Hit;

    Hit = 0;
    for (i = 0; i < CutsceneTriggerCount; i++) {
        if (CutsceneTriggerBounds[i] != NULL && CutsceneTriggerFlag[i] == 0 && InsideSpline(CutsceneTriggerBounds[i], Vec) != 0) {
            if (theCutSceneManager->Func_420bc0(CutsceneTriggerNames[i], NULL, 1, 0, 1, 0, 0) != 0) {
                CutsceneTriggerFlag[i] = 1;
            }
            Hit = 1;
        }
    }
    return Hit;
}

// FUNCTION: BIONICLE 0x4700c0
void LevelManager::DisableCutsceneTriggerSplines(char *pcDisable) {
    int i;

    for (i = 0; i < CutsceneTriggerCount; i++) {
        if (CutsceneTriggerNames[i] != NULL && NuStrICmp(CutsceneTriggerNames[i], pcDisable) == 0) {
            CutsceneTriggerFlag[i] = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x470120
void LevelManager::ResetCutsceneTriggerSplines() {
    int i;

    for (i = 0; i < CutsceneTriggerCount; i++) {
        if (CutsceneTriggerNames[i] != NULL) {
            CutsceneTriggerFlag[i] = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x470160
void LevelManager::RenderCutsceneTriggerSplines() {
    int i;

    if (GF(0x9a) != 0) {
        for (i = 0; i < CutsceneTriggerCount; i++) {
            // STRING: BIONICLE 0x5c756c
            if (CutsceneTriggerNames[i] != NULL && NuStrIStr(CutsceneTriggerNames[i], "CamPan") != NULL) {
                DrawSpline(CutsceneTriggerBounds[i], 0.2f, 0xff0000, 0xff0000, 1, 3, 90000.0f);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x470290
void LevelManager::FindColSplineMessages() {
    int i;

    for (i = 0; i < NumEdgeCollisionSplines; i++) {
        if (EdgeCollisionSpline[i]->Message != NULL) {
            if (NuStrICmp(EdgeCollisionSpline[i]->Name + 0xc, ((AIMESSAGE *)EdgeCollisionSpline[i]->Message)->name) != 0) {
                EdgeCollisionSpline[i]->Message = NULL;
                EdgeCollisionSpline[i]->Message = SetAIMessage(AISYS, EdgeCollisionSpline[i]->Name + 0xc, 0.0f, NULL);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x470330
void LevelManager::FindNoRadarSplines(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline[256];
    int i;

    NoRadarSplines = NULL;
    NoRadarWindow = NULL;
    // STRING: BIONICLE 0x5cd5fc
    NumNoRadarSplines = GenSplineFindAllBeg(LEV->Scene, "NoRadar", Spline, 256);
    if (NumNoRadarSplines != 0) {
        NoRadarSplines = (BIOSPLINE **)((Buffer->intaddr + 3) & ~3);
        Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
        Buffer->intaddr += NumNoRadarSplines * (int)sizeof(BIOSPLINE *);
        for (i = 0; i < NumNoRadarSplines; i++) {
            NoRadarSplines[i] = GenerateBioSpline(&Spline[i], 0, 1, 0, 0.0f, Buffer, BufferEnd);
        }
    }
}

// FUNCTION: BIONICLE 0x4703f0
void LevelManager::ProcessNoRadarSplines() {

    int i;
    if (NumNoRadarSplines == 0) {
        return;
    }
    if (NoRadarWindow == NULL) {
        if (theGuiMaker != NULL) {
            // STRING: BIONICLE 0x5d3858
            NoRadarWindow = theGuiMaker->FindWindow("radar", 1);
        }
        if (NoRadarWindow == NULL) {
            return;
        }
    }
    VuVec Pos = DAT_00652cbc->GetPos();
    NoRadarSplinesWasInside = NoRadarSplinesInside;
    NoRadarSplinesInside = 0;
    for (i = 0; i < NumNoRadarSplines; i++) {
        if (InsideSpline(NoRadarSplines[i], &Pos) != 0) {
            NoRadarSplinesInside = 1;
            if (!NoRadarSplinesWasInside) {
                NoRadarSplinesPrevState = NoRadarWindow->active;
            }
            break;
        }
    }
    if (NoRadarSplinesInside) {
        if (NoRadarWindow->active) {
            NoRadarWindow->Activate(0);
        }
    } else if (NoRadarSplinesWasInside && (unsigned short)((unsigned short)NoRadarSplinesPrevState ^ NoRadarWindow->active)) {
        NoRadarWindow->Activate(NoRadarSplinesPrevState);
    }
    
}

// FUNCTION: BIONICLE 0x470540
void LevelManager::FindGUIOffSplines(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline[256];
    char name[32];
    int i;
    int j;

    GuiOffSplines[0].Splines = NULL;
    GuiOffSplines[0].GUIOffWindow = NULL;
    GuiOffSplines[1].Splines = NULL;
    GuiOffSplines[1].GUIOffWindow = NULL;
    GuiOffSplines[2].Splines = NULL;
    GuiOffSplines[2].GUIOffWindow = NULL;
    // STRING: BIONICLE 0x5d386c
    GenSplineFindAllBeg(LEV->Scene, "GUIOFF", Spline, 256);
    for (i = 0; i < 3; i++) {
        j = 0;
        if (NuStrLen(GuiOffSplines[i].Name) != 0) {
            // STRING: BIONICLE 0x5d3860
            sprintf(name, "GUIOFF_%s", GuiOffSplines[i].Name);
            GuiOffSplines[i].NumSplines = GenSplineFindAllBeg(LEV->Scene, name, Spline, 256);
            GuiOffSplines[i].Splines = (BIOSPLINE **)((Buffer->intaddr + 3) & ~3);
            Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
            Buffer->intaddr += GuiOffSplines[i].NumSplines * (int)sizeof(BIOSPLINE *);
            for (j = 0; j < GuiOffSplines[i].NumSplines; j++) {
                GuiOffSplines[i].Splines[j] = GenerateBioSpline(&Spline[j], 0, 1, 0, 10.0f, Buffer, BufferEnd);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x470690
void LevelManager::ProcessGUIOffSplines() {
    int i;
    int j;

    for (i = 0; i < 3; i++) {
        if (GuiOffSplines[i].NumSplines != 0) {
            if (GuiOffSplines[i].GUIOffWindow == NULL) {
                if (theGuiMaker != NULL) {
                    GuiOffSplines[i].GUIOffWindow = theGuiMaker->FindWindow(GuiOffSplines[i].Name, 0);
                }
                if (GuiOffSplines[i].GUIOffWindow == NULL) {
                    continue;
                }
            }
            VuVec Pos = DAT_00652cbc->GetPos();
            GuiOffSplines[i].WasInside = GuiOffSplines[i].Inside;
            GuiOffSplines[i].Inside = 0;
            for (j = 0; j < GuiOffSplines[i].NumSplines; j++) {
                if (GuiOffSplines[i].Splines != NULL && InsideSpline(GuiOffSplines[i].Splines[j], &Pos) != 0) {
                    GuiOffSplines[i].Inside = 1;
                    if (!GuiOffSplines[i].WasInside) {
                        GuiOffSplines[i].PrevState = GuiOffSplines[i].GUIOffWindow->active;
                    }
                    break;
                }
            }
            if (GuiOffSplines[i].Inside) {
                if (GuiOffSplines[i].GUIOffWindow->active) {
                    GuiOffSplines[i].GUIOffWindow->Activate(0);
                }
            } else if (GuiOffSplines[i].WasInside) {
                if ((GuiOffSplines[i].PrevState ^ GuiOffSplines[i].GUIOffWindow->active) && !GuiOffSplines[i].GUIOffWindow->active) {
                    GuiOffSplines[i].GUIOffWindow->Activate(GuiOffSplines[i].PrevState);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4707c0
int LevelManager::GUIOffCanIActivate(char *name) {
    int i;

    for (i = 0; i < 3; i++) {
        if (NuStrICmp(GuiOffSplines[i].Name, name) == 0) {
            if (GuiOffSplines[i].Inside) {
                return 0;
            }
            break;
        }
    }
    return 1;
}

// FUNCTION: BIONICLE 0x470810
CONTEXTMOVEDATA *LevelManager::FindContextMovementByName(char *name) {
    int i;

    for (i = 0; i < NumContextMove; i++) {
        if (NuStrICmp(name, ContextMoveData[i].Name) == 0) {
            return &ContextMoveData[i];
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x470880
void LevelManager::ResetContextMovement() {
    int i;

    for (i = 0; i < NumContextMove; i++) {
        ContextMoveData[i].Active = ContextMoveData[i].InitialActive;
        ContextMoveData[i].ConditionsMetTimer = 0.0f;
    }
    if (CurrentContextMoveArea != NULL && CurrentContextMoveArea->Init->SetMessageName != NULL) {
        SetAIMessage(AISYS, CurrentContextMoveArea->Init->SetMessageName, 0.0f, CurrentContextMoveArea->SetMessage);
    }
    NextCheckContextMoveAreaId = 0;
    CurrentContextMoveArea = NULL;
    CurrentContextMoveAreaFullyEntered = 0.0f;
    CurrentContextMoveAreaId = -1;
}

/* Moves the player (Mtx) along the current context movement area and puts the matrix the
 * movement wants in StraffeMtx. Type 0: between the front and back splines (the way is the
 * line between the points both give for one position along them); type 1: the same with a
 * centre spline the player is pulled to; type 2: the player is walked to a point (or to the
 * interest point). Returns 1 when it set StraffeMtx. */
// FUNCTION: BIONICLE 0x470a80
int LevelManager::CollideWithContextMovement(VuMtx &Mtx, VuMtx &StraffeMtx) {
    VuVec *Dir;
    VuVec *Up;
    VuVec *Point;

    if (CurrentContextMoveArea != NULL) {
        if (CurrentContextMoveArea->Type == 1 && Game.GenFlags[0x11] == 0) {
            CurrentContextMoveArea->Type = 0;
        } else if (CurrentContextMoveArea->CentreSpline != NULL) {
            CurrentContextMoveArea->Type = 1;
        }
        switch (CurrentContextMoveArea->Type) {
        case 0: {
            VuVec B;
            VuVec A;
            VuVec C;
            float fNum;
            float Half;
            float K1;
            float K2;
            float Diff;
            float K;
            float Dot;
            float Dot2;

            fNum = (float)CurrentContextMoveArea->FrontSpline->NumPoints;
            Half = fNum * 0.5f;
            K1 = FindBestSplineKVal(CurrentContextMoveArea->FrontSpline, (&Mtx[3]), 0);
            K2 = FindBestSplineKVal(CurrentContextMoveArea->BackSpline, (&Mtx[3]), 0);
            Diff = K2 - K1;
            if (Diff > Half) {
                Diff = Diff - fNum;
            } else if (Diff < -Half) {
                Diff = Diff + fNum;
            }
            K = Diff + K1;
            if (K >= fNum) {
                K = K - fNum;
            } else if (K < 0.0f) {
                K = K + fNum;
            }
            FindBestSplinePoint(CurrentContextMoveArea->FrontSpline, K, &A, 0);
            FindBestSplinePoint(CurrentContextMoveArea->BackSpline, K, &B, 0);
            if (Game.GenFlags[0xe] != 0) {
                DrawDebugLine(&A, (&Mtx[3]), 0xff, 0, 2, 2500.0f);
                DrawDebugLine(&B, (&Mtx[3]), 0xff00, 0, 2, 2500.0f);
            }
            C.x = A.x - B.x;
            C.y = A.y - B.y;
            C.z = A.z - B.z;
            NuVecNorm((NUVEC *)&StraffeMtx.m[2][0], (NUVEC *)&C);
            Dir = (VuVec *)&StraffeMtx.m[2][0];
            Dir->w = 1.0f;
            Up = (VuVec *)&StraffeMtx.m[1][0];
            Up->x = V010.x;
            Up->y = V010.y;
            Up->z = V010.z;
            Up->w = V010.w;
            NuVecCross((NUVEC *)&StraffeMtx.m[0][0], (NUVEC *)Up, (NUVEC *)Dir);
            Dot = VuVecDotRel((VuVec *)&StraffeMtx.m[2][0], (&Mtx[3]), &B);
            if (Dot < 0.0f) {
                if (CurrentContextMoveAreaFullyEntered != 0.0f) {
                    StraffeMtx.m[3][0] = B.x;
                    StraffeMtx.m[3][1] = B.y;
                    StraffeMtx.m[3][2] = B.z;
                    StraffeMtx.m[3][3] = B.w;
                    return 1;
                }
                FindSplineMtx_90(CurrentContextMoveArea->BackSpline, K2, &V010, &StraffeMtx, 0);
                return 1;
            }
            Dot2 = VuVecDotRel((VuVec *)&StraffeMtx.m[2][0], (&Mtx[3]), &A);
            if (Dot2 > 0.0f) {
                if (CurrentContextMoveAreaFullyEntered != 0.0f) {
                    StraffeMtx.m[3][0] = A.x;
                    StraffeMtx.m[3][1] = A.y;
                    StraffeMtx.m[3][2] = A.z;
                    StraffeMtx.m[3][3] = A.w;
                    return 1;
                }
                FindSplineMtx_90(CurrentContextMoveArea->FrontSpline, K1, &V010, &StraffeMtx, 0);
                return 1;
            }
            VuVecAddScale((VuVec *)&StraffeMtx.m[3][0], &B, (VuVec *)&StraffeMtx.m[2][0], Dot);
            CurrentContextMoveAreaFullyEntered = FRAMETIME + CurrentContextMoveAreaFullyEntered;
            if (CurrentContextMoveAreaFullyEntered > 1.0f) {
                CurrentContextMoveAreaFullyEntered = 1.0f;
            }
            return 1;
        }
        case 1: {
            VuVec B;
            VuVec A;
            VuVec D;
            VuVec C;
            float fNum;
            float Half;
            float K1;
            float K2;
            float Diff;
            float K;
            float Dot;

            fNum = (float)CurrentContextMoveArea->FrontSpline->NumPoints;
            Half = fNum * 0.5f;
            K1 = FindBestSplineKVal(CurrentContextMoveArea->FrontSpline, (&Mtx[3]), 0);
            K2 = FindBestSplineKVal(CurrentContextMoveArea->BackSpline, (&Mtx[3]), 0);
            Diff = K2 - K1;
            if (Diff > Half) {
                Diff = Diff - fNum;
            } else if (Diff < -Half) {
                Diff = Diff + fNum;
            }
            K = Diff + K1;
            if (K >= fNum) {
                K = K - fNum;
            } else if (K < 0.0f) {
                K = K + fNum;
            }
            FindBestSplinePoint(CurrentContextMoveArea->FrontSpline, K, &A, 0);
            FindBestSplinePoint(CurrentContextMoveArea->BackSpline, K, &B, 0);
            D.x = A.x - B.x;
            D.y = A.y - B.y;
            D.z = A.z - B.z;
            NuVecNorm((NUVEC *)&StraffeMtx.m[2][0], (NUVEC *)&D);
            Dir = (VuVec *)&StraffeMtx.m[2][0];
            Dir->w = 1.0f;
            Up = (VuVec *)&StraffeMtx.m[1][0];
            Up->x = V010.x;
            Up->y = V010.y;
            Up->z = V010.z;
            Up->w = V010.w;
            NuVecCross((NUVEC *)&StraffeMtx.m[0][0], (NUVEC *)Up, (NUVEC *)Dir);
            float KC = FindBestSplineKVal(CurrentContextMoveArea->CentreSpline, (&Mtx[3]), 0);
            FindBestSplinePoint(CurrentContextMoveArea->CentreSpline, KC, &C, 0);
            if (CurrentContextMoveAreaFullyEntered == 0.0f) {
                FindSplineMtx_90(CurrentContextMoveArea->CentreSpline, KC, &V010, &StraffeMtx, 0);
            }
            Dot = VuVecDotRel((VuVec *)&StraffeMtx.m[2][0], (&Mtx[3]), &C);
            if (CurrentContextMoveAreaFullyEntered != 0.0f) {
                VuVecAddScale((VuVec *)&StraffeMtx.m[3][0], &C, (VuVec *)&StraffeMtx.m[2][0], (1.0f - CurrentContextMoveAreaFullyEntered) * Dot);
            }
            if (Dot >= 0.0f) {
                CurrentContextMoveAreaFullyEntered = FRAMETIME + CurrentContextMoveAreaFullyEntered;
                if (CurrentContextMoveAreaFullyEntered > 1.0f) {
                    CurrentContextMoveAreaFullyEntered = 1.0f;
                }
            }
            if (Game.GenFlags[0xe] != 0) {
                DrawDebugLine(&A, (&Mtx[3]), 0xff, 0, 2, 2500.0f);
                DrawDebugLine(&B, (&Mtx[3]), 0xff00, 0, 2, 2500.0f);
                DrawDebugLine(&C, (&Mtx[3]), 0xff0000, 0, 2, 2500.0f);
            }
            return 1;
        }
        case 2: {
            if (CurrentContextMoveArea->ForcedExit != 0) {
                Point = &CurrentContextMoveArea->PointSpline->Points[1];
                CurrentContextMoveAreaFullyEntered = 0.0f;
            } else {
                Point = &CurrentContextMoveArea->PointSpline->Points[0];
            }
            VuVec D0 = *Point - *(&Mtx[3]);
            D0.y = 0.0f;
            if (CurrentContextMoveAreaFullyEntered == 0.0f && D0.x * D0.x + D0.z * D0.z > 0.09f) {
                if (CurrentContextMoveArea->Backoff != 0) {
                    D0.x = D0.x * -1.0f;
                    D0.y = D0.y * -1.0f;
                    D0.z = D0.z * -1.0f;
                }
                NuVecNorm((NUVEC *)&StraffeMtx.m[2][0], (NUVEC *)&D0);
                Dir = (VuVec *)&StraffeMtx.m[2][0];
                Dir->w = 1.0f;
                Up = (VuVec *)&StraffeMtx.m[1][0];
                Up->x = V010.x;
                Up->y = V010.y;
                Up->z = V010.z;
                Up->w = V010.w;
                NuVecCross((NUVEC *)&StraffeMtx.m[0][0], (NUVEC *)Up, (NUVEC *)Dir);
                *(VuVec *)&StraffeMtx.m[3][0] = *Point;
                return 1;
            }
            CurrentContextMoveAreaFullyEntered = FRAMETIME + CurrentContextMoveAreaFullyEntered;
            if (CurrentContextMoveAreaFullyEntered > 1.0f) {
                CurrentContextMoveAreaFullyEntered = 1.0f;
            }
            if (CurrentContextMoveArea->InterestSpline != NULL && CurrentContextMoveArea->ForcedInterestPoint != -1) {
                D0 = CurrentContextMoveArea->InterestSpline->Points[CurrentContextMoveArea->ForcedInterestPoint] - *(&Mtx[3]);
                if (0 != CurrentContextMoveArea->Backoff) {
                    D0.x = D0.x * -1.0f;
                    D0.y = D0.y * -1.0f;
                    D0.z = D0.z * -1.0f;
                }
                NuVecNorm((NUVEC *)&StraffeMtx.m[2][0], (NUVEC *)&D0);
                Dir = (VuVec *)&StraffeMtx.m[2][0];
                Dir->w = 1.0f;
                Up = (VuVec *)&StraffeMtx.m[1][0];
                Up->x = V010.x;
                Up->y = V010.y;
                Up->z = V010.z;
                Up->w = V010.w;
                NuVecCross((NUVEC *)&StraffeMtx.m[0][0], (NUVEC *)Up, (NUVEC *)Dir);
                *(VuVec *)&StraffeMtx.m[3][0] = *(&Mtx[3]);
                return 1;
            }
            NuMtxCopy((NUMTX *)&StraffeMtx, (NUMTX *)&Mtx);
            return 1;
        }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4715e0
void LevelManager::FindContextCamera(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline;
    CONTEXTCAMERAINIT *Init;
    CONTEXTCAMERADATA *Data;

    Init = LEV->LevelControl.ContextCameraInit;
    NumContextCamera = 0;
    for (; Init != NULL; Init = Init->Next) {
        NumContextCamera++;
    }
    Data = (CONTEXTCAMERADATA *)((Buffer->intaddr + 15) & ~15);
    ContextCameraData = Data;
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr += NumContextCamera * sizeof(CONTEXTCAMERADATA);
    Init = LEV->LevelControl.ContextCameraInit;
    NumContextCamera = 0;
    for (; Init != NULL; Init = Init->Next) {
        Data->Name = Init->Name;
        GenSplineFind(LEV->Scene, Init->BoundsName, &Spline);
        Data->Bounds = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
        GenSplineFind(LEV->Scene, Init->SplineName, &Spline);
        Data->Spline = GenerateBioSpline(&Spline, 0, Init->Closed, 0, 0.0f, Buffer, BufferEnd);
        Data->Init = Init;
        if (Data->Spline != NULL) {
            if (Data->Bounds != NULL) {
                Data->Type = 0;
                NumContextCamera++;
                Data++;
            }
        } else if (Data->Bounds != NULL) {
            Data->Type = 1;
            NumContextCamera++;
            Data++;
        }
    }
}

// FUNCTION: BIONICLE 0x471710
void LevelManager::RenderContextCamera() {
    CONTEXTCAMERADATA *Data;
    int i;

    if (DAT_006517c4 != 0) {
        Data = ContextCameraData;
        for (i = 0; i < NumContextCamera; i++, Data++) {
            DrawSpline(Data->Bounds, 0.2f, 0xffffff, 0xffffff, 1, 2, 2500.0f);
            DrawSpline(Data->Spline, 0.2f, 0xffff, 0xffff, 1, 2, 2500.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x471790
float LevelManager::ContextCameraCamDist() {
    if (CurrentContextCameraArea != NULL) {
        return CurrentContextCameraArea->Init->CamDist;
    }
    return 1.0f;
}

/* The debug ray draw (the empty function folded into 0x5af030). */
#define DrawDebugRay ((void (*)(VuVec *, VuVec *, float, int, int, int, float))NuEmptyFolded)

/* Walks up to MaxPoints+1 points along the camera area's spline from the camera's closest point
 * (stepping StepDist, the first step longer when the camera looks along the spline), pulls each
 * onto the first thing a ray along the camera's up axis hits, and returns how many came out in
 * RefPoints (-1: a first point with nothing under it; -2: the area's init disables it). */
// FUNCTION: BIONICLE 0x4717b0
int LevelManager::CollideWithContextCamera(VuMtx *Mtx, VuVec *RefPoints, int MaxPoints, float StepDist) {
    float KVal;
    int Count;
    VuVec Dir;
    VuVec *Point;
    VuVec BasePoint;
    VuVec Line;
    float KDelta;
    float fDot;
    float KValList[100];
    int i;
    int j;
    float length;

    if (CurrentContextCameraArea != NULL) {
        if (CurrentContextCameraArea->Init != NULL && CurrentContextCameraArea->Init->NoAuto != 0) {
            return -2;
        }
        if (CurrentContextCameraArea->Type == 0) {
            KVal = FindBestSplineKVal(CurrentContextCameraArea->Spline, (VuVec *)&Mtx->m[3][0], 0);
            FindSplineDirection(CurrentContextCameraArea->Spline, KVal, &Dir, 0);
            Dir.y = 0.0f;
            NuVecNorm((NUVEC *)&Dir, (NUVEC *)&Dir);
            KValList[0] = KVal;
            Count = MaxPoints + 1;
            KDelta = (float)Count * StepDist;
            fDot = (Dir.z * Mtx->m[2][2] + Dir.y * Mtx->m[2][1]) + Dir.x * Mtx->m[2][0];
            Dir.w = 1.0f;
            Line.x = -Mtx->m[1][0];
            Line.y = -Mtx->m[1][1];
            Line.z = -Mtx->m[1][2];
            KValList[1] = MoveAlongSpline(CurrentContextCameraArea->Spline, KVal,
                                          (fDot - 1.0f) * KDelta * 0.5f + StepDist);
            if (KValList[1] < 0.0f) {
                KValList[1] = 0.0f;
            }
            for (i = 1; i < MaxPoints; i++) {
                KValList[i + 1] = MoveAlongSpline(CurrentContextCameraArea->Spline, KValList[i], StepDist);
            }
            j = 0;
            Point = &BasePoint;
            for (i = 0; i < Count; i++) {
                if (KValList[i] > (float)CurrentContextCameraArea->Spline->NumPoints) {
                    break;
                }
                FindBestSplinePoint(CurrentContextCameraArea->Spline, KValList[i], Point, 0);
                if (DAT_00604a70 != 0) {
                    if (j == 0) {
                        DrawDebugRay(Point, &Line, 5.0f, 0xff00, 0, 2, 2500.0f);
                    } else {
                        DrawDebugRay(Point, &Line, 5.0f, 0xffff, 0, 2, 2500.0f);
                    }
                    length = 5.0f;
                    if (SceneMgr->RayCast(*Point, Line, length, 6, NULL) != NULL) {
                        VuVecScaleAccum(Point, &Line, length);
                    } else {
                        if (j == 0) {
                            return -1;
                        }
                        j--;
                    }
                }
                Point = &RefPoints[j];
                j++;
            }
            j--;
            if (DAT_006517c4 != 0) {
                DrawDebugSphere(&BasePoint, 0.5f, 0xff, 1, 2, 2500.0f);
                for (i = 0; i < j; i++) {
                    DrawDebugSphere(&RefPoints[i], 0.5f, 0xff0000, 1, 2, 2500.0f);
                }
            }
            return j;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x471ae0
void LevelManager::ProcessContextCamera() {
    int i;
    CONTEXTCAMERADATA *NextCheck;

    if (DAT_006517d8 != 0) {
        for (i = 0; i < NumContextCamera; i++) {
            DrawSpline(ContextCameraData[i].Bounds, 0.5f, 0xff0000, 0xff00, 0, 2, 2500.0f);
        }
    }
    if (NumContextCamera != 0) {
        if (CurrentContextCameraArea != NULL) {
            VuVec *Self = &DAT_00652cbc->GetPos();
            if (InsideSpline(CurrentContextCameraArea->Bounds, Self) == 0) {
                CurrentContextCameraAreaId = -1;
            }
        } else {
            NextCheck = &ContextCameraData[NextCheckContextCameraAreaId];
            VuVec *Self = &DAT_00652cbc->GetPos();
            if (InsideSpline(NextCheck->Bounds, Self) != 0) {
                CurrentContextCameraAreaId = NextCheckContextCameraAreaId;
            }
            NextCheckContextCameraAreaId++;
            if (NextCheckContextCameraAreaId >= NumContextCamera) {
                NextCheckContextCameraAreaId = 0;
            }
        }
        if (CurrentContextCameraAreaId == -1) {
            CurrentContextCameraArea = NULL;
            return;
        }
        CurrentContextCameraArea = &ContextCameraData[CurrentContextCameraAreaId];
    }
}

// FUNCTION: BIONICLE 0x471c10
void LevelManager::FindLevelProgress(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline[256];
    BIOSPLINE *Prog;
    int Num;
    int i;

    // STRING: BIONICLE 0x5d3888
    Num = GenSplineFindAllBeg(LEV->Scene, "ExcludeLevelProgress", Spline, 256);
    if (Num != 0) {
        LevelProgress.Exclusions = (BIOSPLINE **)((Buffer->intaddr + 3) & ~3);
        Buffer->intaddr = ((Buffer->intaddr + 3) & ~3) + Num * (int)sizeof(BIOSPLINE *);
        LevelProgress.NumExclusions = 0;
        for (i = 0; i < Num; i++) {
            Prog = GenerateBioSpline(&Spline[i], 0, 1, 0, 0.0f, Buffer, BufferEnd);
            if (Prog != NULL) {
                LevelProgress.Exclusions[LevelProgress.NumExclusions] = Prog;
                LevelProgress.NumExclusions++;
            }
        }
    } else {
        LevelProgress.Exclusions = NULL;
        LevelProgress.NumExclusions = 0;
    }
    // STRING: BIONICLE 0x5d3878
    Num = GenSplineFindAllBeg(LEV->Scene, "LevelProgress", Spline, 256);
    if (Num > 0) {
        GenSplineSort(Spline, Num);
        LevelProgress.Splines = (BIOSPLINE **)((Buffer->intaddr + 3) & ~3);
        Buffer->intaddr = ((Buffer->intaddr + 3) & ~3) + Num * (int)sizeof(BIOSPLINE *);
        LevelProgress.NumSplines = 0;
        LevelProgress.TotalNumPoints = 0;
        for (i = 0; i < Num; i++) {
            Prog = GenerateBioSpline(&Spline[i], 1, 0, 1, 0.0f, Buffer, BufferEnd);
            if (Prog != NULL) {
                LevelProgress.TotalNumPoints += Prog->NumPoints;
                LevelProgress.Splines[LevelProgress.NumSplines] = Prog;
                LevelProgress.NumSplines++;
            }
        }
    } else {
        LevelProgress.Splines = NULL;
        LevelProgress.NumSplines = 0;
    }
}

// FUNCTION: BIONICLE 0x471da0
int LevelManager::CalcIndxFromSplineAndIndx(int SplIndx, int Spline) {
    int Indx;
    int i;

    Indx = 0;
    if (SplIndx < 0) {
        return -1;
    }
    for (i = 0; i < Spline; i++) {
        if (LevelProgress.Splines[i] == NULL) {
            return Indx + SplIndx;
        }
        Indx += LevelProgress.Splines[i]->NumPoints;
    }
    return Indx + SplIndx;
}

// FUNCTION: BIONICLE 0x471de0
void LevelManager::CalcSplineAndIndx(int Indx, int *SplIndx, int *Spline) {
    *Spline = 0;
    *SplIndx = Indx;
    if (Indx >= 0) {
        if (*SplIndx >= LevelProgress.TotalNumPoints) {
            *SplIndx = LevelProgress.TotalNumPoints - 1;
        }
        while (LevelProgress.Splines[*Spline] != NULL) {
            if (*SplIndx < LevelProgress.Splines[*Spline]->NumPoints) {
                break;
            }
            *SplIndx -= LevelProgress.Splines[*Spline]->NumPoints;
            (*Spline)++;
        }
        if (LevelProgress.Splines[*Spline] == NULL) {
            *SplIndx = -1;
        }
    }
}

// FUNCTION: BIONICLE 0x471e60
void LevelManager::RenderLevelProgress() {
    int i;

    if (GF(0xb) != 0) {
        for (i = 0; i < LevelProgress.NumExclusions; i++) {
            DrawSpline(LevelProgress.Exclusions[i], 0.2f, 0xff, 0xffff, 1, 2, 2500.0f);
        }
        for (i = 0; i < LevelProgress.NumSplines; i++) {
            DrawSpline(LevelProgress.Splines[i], 0.2f, 0xff00ff, 0xffff00, 1, 2, 2500.0f);
            DrawDebugSphere(LevelProgress.Splines[i]->Points, 2.0f, 0xff00, 1, 2, 2500.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x471f20
void LevelManager::GetLevelProgressMtx(VuMtx *Mtx, int Indx) {
    int Spline;

    CalcSplineAndIndx(Indx, &Indx, &Spline);
    if (Indx < 0) {
        NuMtxCopy((NUMTX *)Mtx, (NUMTX *)&LEV->StartMtx);
        return;
    }
    FindSplineMtx(LevelProgress.Splines[Spline], (float)Indx, &V010, Mtx, 0);
}

// FUNCTION: BIONICLE 0x471f90
void LevelManager::FindSafeExclusions(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline[256];
    int i;

    // STRING: BIONICLE 0x5d38a0
    NumSafeExclusions = GenSplineFindAllBeg(LEV->Scene, "NoRespawn", Spline, 256);
    SafeExclusions = (BIOSPLINE **)((Buffer->intaddr + 3) & ~3);
    Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
    Buffer->intaddr += NumSafeExclusions * (int)sizeof(BIOSPLINE *);
    for (i = 0; i < NumSafeExclusions; i++) {
        SafeExclusions[i] = GenerateBioSpline(&Spline[i], 0, 1, 0, 0.0f, Buffer, BufferEnd);
    }
}

// FUNCTION: BIONICLE 0x472040
int LevelManager::InSafeExclusion(VuVec *Pos) {
    int i;

    for (i = 0; i < NumSafeExclusions; i++) {
        if (InsideSpline(SafeExclusions[i], Pos) != 0) {
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x472090
void LevelManager::RenderCheckpoints() {
    CHECKPOINTDATA *Check;
    int i;

    if (GF(0x16) != 0) {
        Check = CheckpointData;
        for (i = 0; i < NumCheckpoints; i++, Check++) {
            DrawSpline(Check->Bounds, 0.2f, 0xff00ff, 0xff00ff, 1, 3, 90000.0f);
            DrawDebugSphere((VuVec *)Check, 0.4f, 0xffff00, 1, 3, 90000.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x472110
int GetCheckpointDefaultMask(int Indx) {
    if (DAT_0064dc44 != NULL) {
        return 0;
    }
    if (DAT_006517c0 != NULL) {
        if (Indx == -1) {
            Indx = DAT_006517c0->BestCheckpointAreaId;
        }
        if (Indx >= 0) {
            return DAT_006517c0->CheckpointData[Indx].DefaultMask;
        }
    }
    return LEV->MaskCheckpointDefault[0];
}

// FUNCTION: BIONICLE 0x472160
int GetCheckpointInitialMasks(int Indx) {
    int i;

    if (DAT_0064dc44 != NULL) {
        if (GF(5) != 0 || GF(0x78) != 0) {
            return 63;
        }
        for (i = 0; i < 48; i++) {
            if (TheProfile.LevelsCompleted[i] != 0) {
                return 63;
            }
        }
        if (TheProfile.LevelCompletePending == 0 || TheProfile.LevelCompletePendingState == 0) {
            return 1;
        }
        return 63;
    }
    if (DAT_006517c0 != NULL) {
        if (Indx == -1) {
            Indx = DAT_006517c0->BestCheckpointAreaId;
        }
        if (Indx >= 0) {
            return DAT_006517c0->CheckpointData[Indx].InitialMasks;
        }
    }
    return LEV->MaskCheckpointInitial[0];
}

// FUNCTION: BIONICLE 0x4721f0
VuMtx *LevelManager::GetCheckpointMtx(int Indx) {
    if (Indx == -1) {
        Indx = BestCheckpointAreaId;
    }
    if (Indx != -1) {
        return &CheckpointData[Indx].Mtx;
    }
    return &LEV->StartMtx;
}

// FUNCTION: BIONICLE 0x472230
int LevelManager::GetBestCheckpointId() {
    return BestCheckpointAreaId == -1 ? -1 : BestCheckpointAreaId;
}

// FUNCTION: BIONICLE 0x472240
void LevelManager::SetCheckpointMessage(int Indx) {
    if (Indx != -1) {
        SetAIMessage(AISYS, CheckpointData[Indx].Bounds->Name, 1.0f, NULL);
    }
}

// FUNCTION: BIONICLE 0x472440
void LevelManager::FindCharDefAreas(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline;
    CHARDEFDOWNLOADDATA *Data;
    int i;

    NumCharDefAreas = LEV->NumCharAreas - 2;
    if (NumCharDefAreas < 0) {
        NumCharDefAreas = 0;
    }
    CharDefAreaData = (CHARDEFDOWNLOADDATA *)((Buffer->intaddr + 15) & ~15);
    Data = CharDefAreaData;
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr += NumCharDefAreas * sizeof(CHARDEFDOWNLOADDATA);
    CurrentCharDefArea = NULL;
    i = 1;
    if (NumCharDefAreas > 0) {
        do {
            Data->Name = LEV->CharAreaName[i];
            Data->DownloadId = i;
            GenSplineFind(LEV->Scene, Data->Name, &Spline);
            Data->Bounds = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
            i++;
            Data++;
        } while (i - 1 < NumCharDefAreas);
    }
}

// FUNCTION: BIONICLE 0x472520
void LevelManager::RenderCharDefAreas() {
    CHARDEFDOWNLOADDATA *Data;
    int i;

    if (Game.DebugCharacterLoading != 0) {
        Data = CharDefAreaData;
        for (i = 0; i < NumCharDefAreas; i++, Data++) {
            DrawSpline(Data->Bounds, 0.2f, 0xff00ff, 0xff00ff, 1, 2, 2500.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x472580
void LevelManager::ProcessCharDefAreas() {
    CHARDEFDOWNLOADDATA *NextCheck;

    if (NumCharDefAreas != 0) {
        if (CurrentCharDefArea != NULL) {
            VuVec *Self = &DAT_00652cbc->GetPos();
            if (InsideSpline(CurrentCharDefArea->Bounds, Self) == 0) {
                CurrentCharDefAreaId = -1;
            }
        } else {
            NextCheck = &CharDefAreaData[NextCheckCharDefAreaId];
            VuVec *Self = &DAT_00652cbc->GetPos();
            if (InsideSpline(NextCheck->Bounds, Self) != 0) {
                CurrentCharDefAreaId = NextCheckCharDefAreaId;
            }
            NextCheckCharDefAreaId++;
            if (NextCheckCharDefAreaId >= NumCharDefAreas) {
                NextCheckCharDefAreaId = 0;
            }
        }
        if (CurrentCharDefAreaId == -1) {
            CurrentCharDefArea = NULL;
        } else {
            CurrentCharDefArea = &CharDefAreaData[CurrentCharDefAreaId];
        }
        if (CurrentCharDefArea != NULL && TheDownloadManager != NULL) {
            TheDownloadManager->Character.RequestArea = CurrentCharDefArea->DownloadId;
        }
    }
}

// FUNCTION: BIONICLE 0x472670
void LevelManager::FindFaceOns3D(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    NUHSPECIAL TempFaceOn3D[1000];
    NUHSPECIAL *Obj;
    FACEON3D *Face;
    short RoomInfo[1000];
    int i;

    Obj = TempFaceOn3D;
    RoomFaceOn3dCounts = (unsigned short *)((Buffer->intaddr + 1) & ~1);
    Buffer->intaddr = (Buffer->intaddr + 1) & ~1;
    Buffer->intaddr += 2 + Game.NumPortalRooms * 2;
    // STRING: BIONICLE 0x5d38bc
    NumFaceOns3D = NuSpecialFindMulti(LEV->Scene, Obj, "FaceOn", 1000, 0);
    FaceOns3D = (FACEON3D *)((Buffer->intaddr + 15) & ~15);
    Face = FaceOns3D;
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr += NumFaceOns3D * sizeof(FACEON3D);
    FindSpecialRooms(LEV->Scene, Obj, RoomInfo, NumFaceOns3D);
    SortRoomInfo(Obj, sizeof(NUHSPECIAL), RoomInfo, NumFaceOns3D, RoomFaceOn3dCounts, *Buffer, BufferEnd);
    for (i = 0; i < NumFaceOns3D; i++, Face++, Obj++) {
        Face->Type = 0;
        // STRING: BIONICLE 0x5d38b4
        if (NuStrIStr(NuSpecialGetName(Obj), "Glint") != NULL) {
            Face->Type = 1;
        } else {
            // STRING: BIONICLE 0x5d38ac
            if (NuStrIStr(NuSpecialGetName(Obj), "Pulse") != NULL) {
                Face->Type = 2;
            }
        }
        Face->Data = 0;
        Face->Gfx = *Obj;
        Face->RoomId = (char)RoomInfo[i];
    }
}


// FUNCTION: BIONICLE 0x472810
void LevelManager::ProcessFaceOn3D(FACEON3D *FaceOn) {
    short DeltaAngZ;
    short Temp;
    VuMtx Mtx;
    VuVec Rel;
    VuMtx cutcam;
    float dot0;
    float dot1;
    float dot2;
    instNUGCUTSCENE *cut;

    Mtx = *(VuMtx *)NuSpecialGetDrawMtx(&FaceOn->Gfx);
    if ((theCutSceneManager->Field0a0 != 0 || 0 != theCutSceneManager->Field0a4) && theCutSceneManager->Field0a4 != 0) {
        cutcam = *(VuMtx *)&theCutSceneManager->Field0a4->cutscene->cameras->cutcams[theCutSceneManager->Field0a0].mtx;
        Rel.x = Mtx.m[3][0] - cutcam.m[3][0];
        Rel.y = Mtx.m[3][1] - cutcam.m[3][1];
        Rel.z = Mtx.m[3][2] - cutcam.m[3][2];
        Rel.w = 1.0f;
    } else {
        Rel.x = Mtx.m[3][0] - DAT_00652cbc->UseCamMtx.m[3][0];
        Rel.y = Mtx.m[3][1] - DAT_00652cbc->UseCamMtx.m[3][1];
        Rel.z = Mtx.m[3][2] - DAT_00652cbc->UseCamMtx.m[3][2];
    }
    switch (FaceOn->Type) {
    case 0:
        Rel.y = 0.0f;
        NuVecNorm((NUVEC *)&Rel, (NUVEC *)&Rel);
        Mtx.m[2][0] = Rel.x;
        Mtx.m[2][1] = Rel.y;
        Mtx.m[2][2] = Rel.z;
        Mtx.m[1][0] = V010.x;
        Mtx.m[1][1] = V010.y;
        Mtx.m[1][2] = V010.z;
        Mtx.m[1][3] = V010.w;
        Rel.w = 1.0f;
        Mtx.m[2][3] = 1.0f;
        NuVecCross((NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[2][0]);
        break;
    case 1:
        cut = theCutSceneManager->Field0ac;
        if (CinematicInProgress(theCutSceneManager)) {
            if (cut == NULL || cut->cutscene->cameras == NULL) {
                dot0 = (Rel.z * DAT_00652cbc->UseCamMtx.m[2][2] + Rel.y * DAT_00652cbc->UseCamMtx.m[2][1]) + Rel.x * DAT_00652cbc->UseCamMtx.m[2][0];
                dot1 = (Rel.z * DAT_00652cbc->UseCamMtx.m[0][2] + Rel.y * DAT_00652cbc->UseCamMtx.m[0][1]) + Rel.x * DAT_00652cbc->UseCamMtx.m[0][0];
                dot2 = (Rel.z * DAT_00652cbc->UseCamMtx.m[1][2] + Rel.y * DAT_00652cbc->UseCamMtx.m[1][1]) + Rel.x * DAT_00652cbc->UseCamMtx.m[1][0];
                Temp = NuAtan2D(dot2 + dot1, dot0);
            } else {
                cutcam = *(VuMtx *)&cut->cutscene->cameras->cutcams[cut->icameras->current_camera].mtx;
                dot0 = (cutcam.m[2][2] * Rel.z + cutcam.m[2][0] * Rel.x) + cutcam.m[2][1] * Rel.y;
                dot1 = (cutcam.m[0][2] * Rel.z + cutcam.m[0][0] * Rel.x) + cutcam.m[0][1] * Rel.y;
                dot2 = (cutcam.m[1][2] * Rel.z + cutcam.m[1][0] * Rel.x) + cutcam.m[1][1] * Rel.y;
                Temp = NuAtan2D(dot2 + dot1, dot0);
            }
        } else {
            dot0 = (Rel.z * DAT_00652cbc->UseCamMtx.m[2][2] + Rel.y * DAT_00652cbc->UseCamMtx.m[2][1]) + Rel.x * DAT_00652cbc->UseCamMtx.m[2][0];
            dot1 = (Rel.z * DAT_00652cbc->UseCamMtx.m[0][2] + Rel.y * DAT_00652cbc->UseCamMtx.m[0][1]) + Rel.x * DAT_00652cbc->UseCamMtx.m[0][0];
            dot2 = (Rel.y * DAT_00652cbc->UseCamMtx.m[1][1] + Rel.z * DAT_00652cbc->UseCamMtx.m[1][2]) + Rel.x * DAT_00652cbc->UseCamMtx.m[1][0];
            Temp = NuAtan2D(dot2 + dot1, dot0);
        }
        DeltaAngZ = Temp * -2 - FaceOn->Data;
        FaceOn->Data += DeltaAngZ;
        NuMtxPreRotateZ((NUMTX *)&Mtx, DeltaAngZ);
        NuVecNorm((NUVEC *)&Mtx.m[2][0], (NUVEC *)&Rel);
        Mtx.m[2][3] = 1.0f;
        NuVecCross((NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[2][0]);
        NuVecNorm((NUVEC *)&Mtx.m[0][0], (NUVEC *)&Mtx.m[0][0]);
        Mtx.m[0][3] = 1.0f;
        NuVecCross((NUVEC *)&Mtx.m[1][0], (NUVEC *)&Mtx.m[2][0], (NUVEC *)&Mtx.m[0][0]);
        break;
    }
    Mtx.m[0][3] = 0.0f;
    Mtx.m[1][3] = 0.0f;
    Mtx.m[2][3] = 0.0f;
    Mtx.m[3][3] = 1.0f;
    NuSpecialSetDrawMtx(&FaceOn->Gfx, (NUMTX *)&Mtx);
}

// FUNCTION: BIONICLE 0x472bf0
void LevelManager::ProcessFaceOns3D() {
    FACEON3D *Face;
    int i;
    int j;

    Face = FaceOns3D;
    i = 0;
    if (RoomFaceOn3dCounts[0] > 0) {
        do {
            ProcessFaceOn3D(Face);
            i++;
            Face++;
        } while (i < RoomFaceOn3dCounts[0]);
    }
    for (i = 0; i < Game.NumPortalRooms; i++) {
        if (Game.PortalRoomList[0][i] != 0 && RoomFaceOn3dCounts[i] != RoomFaceOn3dCounts[i + 1]) {
            Face = &FaceOns3D[RoomFaceOn3dCounts[i]];
            for (j = RoomFaceOn3dCounts[i]; j < RoomFaceOn3dCounts[i + 1]; j++, Face++) {
                ProcessFaceOn3D(Face);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x472cb0
void LevelManager::RenderFaceOns3D() {
    VuMtx Mtx;
    int RoomId;
    int i;
    FACEON3D *Face;

    Face = FaceOns3D;
    Mtx.m[0][0] = 0.0f;
    if (DAT_006517dc != 0) {
        i = 0;
        if (i < RoomFaceOn3dCounts[0]) {
            do {
                NuSpecialGetDrawMtx(&Face->Gfx);
                i++;
                Face++;
            } while (i < RoomFaceOn3dCounts[0]);
        }
        for (RoomId = 0; RoomId < Game.NumPortalRooms; RoomId++) {
            if (DAT_006517dc == 2 || (Game.PortalRoomList[0][RoomId] != 0 && RoomFaceOn3dCounts[RoomId] != RoomFaceOn3dCounts[RoomId + 1])) {
                Face = &FaceOns3D[RoomFaceOn3dCounts[RoomId]];
                for (i = RoomFaceOn3dCounts[RoomId]; i < RoomFaceOn3dCounts[RoomId + 1]; i++, Face++) {
                    NuSpecialGetDrawMtx(&Face->Gfx);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x473f80
int LevelManager::IsPuzzleCompleted(PUZZLE *Puzzle) {
    int Result;
    PUZZLESEGMENT *Seg;

    Result = 1;
    if (Puzzle != NULL && (Seg = Puzzle->PuzzleSegment) != NULL) {
        while (Seg->ICut == NULL || Seg->Completed) {
            Seg = Seg->Next;
            if (Seg == NULL) {
                return Result;
            }
        }
        Result = 0;
    }
    return Result;
}

// FUNCTION: BIONICLE 0x473fc0
void LevelManager::FindFootPrints() {
    // STRING: BIONICLE 0x5d38f0
    NuSpecialFind(TheEffectsManager->GeneralScene, &FootSpecials[0], "Halo1", 0);
    NuSpecialFind(TheEffectsManager->GeneralScene, &FootSpecials[1], "Halo1", 0);
    NuSpecialFind(TheEffectsManager->GeneralScene, &FootSpecials[2], "Halo1", 0);
    NuSpecialFind(TheEffectsManager->GeneralScene, &FootSpecials[3], "Halo1", 0);
}

// FUNCTION: BIONICLE 0x474cc0
PUZZLE *LevelManager::FindPuzzleByAccessId(int AccessId) {
    PUZZLE *Puzzle;

    Puzzle = LEV->LevelControl.PuzzleInit;
    while (Puzzle != NULL) {
        if (Puzzle == LEV->LevelControl.PuzzleRef) {
            return NULL;
        }
        if (Puzzle->LevelAccessId == AccessId) {
            return Puzzle;
        }
        Puzzle = Puzzle->Next;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x474fb0
int LevelManager::PuzzleSegmentNeedsButton(PUZZLESEGMENT *seg) {
    if (!seg->Automatic && !seg->NoPressButton) {
        if (seg->ICut == NULL || !seg->ICut->is_playing || seg->ICut->is_paused) {
            return 1;
        }
        if (seg->SegColour != 7) {
            if (!seg->NoHoldButton) {
                return 1;
            }
            if (seg->HoldDuration != 0.0f && !(instCutSceneTimeElapsed((struct instNUGCUTSCENE_s *)seg->ICut) > seg->HoldDuration)) {
                return 1;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4750b0
void LevelManager::ShutdownPuzzles() {
    PUZZLE *Puzzle;
    PUZZLESEGMENT *Seg;

    for (Puzzle = LEV->LevelControl.PuzzleInit; Puzzle != NULL; Puzzle = Puzzle->Next) {
        for (Seg = Puzzle->PuzzleSegment; Seg != NULL; Seg = Seg->Next) {
            Seg->ICut = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x4750f0
PUZZLE *LevelManager::FindRefPuzzleByName(char *Name) {
    PUZZLE *Puzzle;

    Puzzle = LEV->LevelControl.PuzzleRef;
    if (Name != NULL) {
        for (; Puzzle != NULL; Puzzle = Puzzle->Next) {
            if (NuStrICmp(Name, Puzzle->Name) == 0) {
                return Puzzle;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x475140
PUZZLE *LevelManager::FindPuzzleByName(char *Name) {
    PUZZLE *Puzzle;

    Puzzle = LEV->LevelControl.PuzzleInit;
    if (Name != NULL) {
        for (; Puzzle != NULL; Puzzle = Puzzle->Next) {
            if (NuStrICmp(Name, Puzzle->Name) == 0) {
                return Puzzle;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x475260
int LevelManager::CountSplineGrowables() {
    SPLINEHOLDER Spline[32];
    int Count;
    int i;

    memset(Spline, 0, sizeof(Spline));
    Count = 0;
    // STRING: BIONICLE 0x5d3a4c
    GenSplineFindAllBeg(LEV->Scene, "Grow_", Spline, 32);
    for (i = 0; i < 32; i++) {
        if (Spline[i].Data != NULL) {
            Count += ((EdBSpline *)Spline[i].Data)->numKnots;
        }
    }
    return Count;
}

// FUNCTION: BIONICLE 0x473720
int LevelManager::CollideAbilityTriggerExit(VuVec *Pos, int Type) {
    int i;
    char *Name;

    if (Type == 6 || Type == 2 || Type == 1) {
        for (i = 0; i < NumAbilityExitSplines; i++) {
            if (AbilityExitSpline[i] != NULL && InsideSpline(AbilityExitSpline[i], Pos) != 0) {
                Name = AbilityExitSpline[i]->Name;
                if (
                    // STRING: BIONICLE 0x5d38c4
                    (Type == 6 && NuStrIStr(Name, "Climb") != NULL) ||
                    // STRING: BIONICLE 0x5d3484
                    (Type == 2 && NuStrIStr(Name, "Water") != NULL) ||
                    // STRING: BIONICLE 0x5d38cc
                    (Type == 1 && NuStrIStr(Name, "Fire") != NULL)) {
                    return Type;
                }
            }
        }
    }
    return 0;
}

/* GetPointOfInterest's distance limits: squared range that counts as certainly visible
 * (no ray cast), and the squared range below which the ray cast is skipped. */
// GLOBAL: BIONICLE 0x604ad4
static float PoiNoCastSqr = 2500.0f;
// GLOBAL: BIONICLE 0x604ad8
static float PoiCastMinSqr = 4.0f;

/* GetPointOfInterest's static point: POINTOFINTEREST's layout without the VuVec constructor
 * (which would give the static an init guard). */
struct __declspec(align(16)) PoiVecHolder {
    float x, y, z, w;
    PoiVecHolder &operator=(const VuVec &v) {
        x = v.x;
        y = v.y;
        z = v.z;
        w = v.w;
        return *this;
    }
};
struct PoiHolder {
    PoiVecHolder Pos;
    unsigned short Active : 1;
    unsigned short Visible : 1;
    unsigned short NoRayCast : 1;
    unsigned short IgnoreHeightExtraCheck : 1;
    char RoomId;
    char Pad;
    char *Name;
    BIOSPLINE *AreaBounds;
    int P0;
};

/* The vector difference GetPointOfInterest inlines (the PS2 lists an inline's `result` there;
 * name ours). With reference parameters the row is one pointer, as the original has it (lea
 * edi, [eax + 0x30] at 0x4739bc, then [edi], [edi + 4], [edi + 8]), and the result is stored
 * straight into Line. */
static __forceinline void PoiSub(VuVec &r, const VuVec &a, const VuVec &b) {
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
}

// FUNCTION: BIONICLE 0x4738d0
POINTOFINTEREST *LevelManager::GetPointOfInterest(int First, VuMtx *Mtx) {
    // GLOBAL: BIONICLE 0x651820
    static int Indx;
    // GLOBAL: BIONICLE 0x651800
    static PoiHolder TempPoi;
    int i;
    int TempIndx;
    float fMagSqr;

    if (First != 0) {
        Indx = 0;
    }
    TempIndx = Indx;
    if (TempIndx < NumPointsOfInterest) {
        return &PointOfInterest[Indx++];
    }
    TempIndx -= NumPointsOfInterest;
    i = 0;
    VuVec Line;
    for (; i < 6; i++) {
        if (TempIndx < NumAbilityHelpPoints[i]) {
            *(_VUVEC *)&TempPoi.Pos = *(_VUVEC *)&AbilityHelpPoints[i][TempIndx];
            TempPoi.Active = 1;
            TempPoi.Visible = 1;
            TempPoi.NoRayCast = 0;
            Indx++;
            TempPoi.RoomId = ((char *)&AbilityHelpPoints[i][TempIndx])[12];
            TempPoi.IgnoreHeightExtraCheck = 1;
            if (Mtx != NULL) {
                PoiSub(Line, *(VuVec *)&TempPoi.Pos, (*Mtx)[3]);
                fMagSqr = Line.Dot(Line);
                if (fMagSqr >= PoiNoCastSqr) {
                    TempPoi.Visible = 0;
                    return (POINTOFINTEREST *)&TempPoi;
                }
                if (fMagSqr >= PoiCastMinSqr) {
                    float Dist;
                    Dist = NuFsqrt(fMagSqr);
                    float Inv = 1.0f / Dist;
                    Line *= Inv;
                    if (SceneMgr->RayCast(*(VuVec *)&Mtx->m[3][0], *(VuVec *)&Line, Dist, 6, NULL) != 0) {
                        TempPoi.Visible = 0;
                    }
                }
            }
            return (POINTOFINTEREST *)&TempPoi;
        }
        TempIndx -= NumAbilityHelpPoints[i];
    }
    Indx++;
    return NULL;
}

// FUNCTION: BIONICLE 0x473ab0
void LevelManager::FindPointsOfInterest(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    NUHSPECIAL Obj[1000];
    short RoomInfo[1000];
    SPLINEHOLDER Spline;
    POINTOFINTEREST *Poi;
    NUHSPECIAL *Spec;
    char *Found;
    int i;

    Spec = Obj;
    RoomPoiCounts = (unsigned short *)((Buffer->intaddr + 1) & ~1);
    Buffer->intaddr = (Buffer->intaddr + 1) & ~1;
    Buffer->intaddr += 2 + Game.NumPortalRooms * 2;
    // STRING: BIONICLE 0x5d38e8
    NumPointsOfInterest = NuSpecialFindMulti(LEV->Scene, Obj, "CamPoi", 1000, 0);
    FindSpecialRooms(LEV->Scene, Obj, RoomInfo, NumPointsOfInterest);
    SortRoomInfo(Obj, sizeof(NUHSPECIAL), RoomInfo, NumPointsOfInterest, RoomPoiCounts, *Buffer, BufferEnd);
    PointOfInterest = (POINTOFINTEREST *)((Buffer->intaddr + 15) & ~15);
    Poi = PointOfInterest;
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr += NumPointsOfInterest * sizeof(POINTOFINTEREST);
    memset(PointOfInterest, 0, NumPointsOfInterest * sizeof(POINTOFINTEREST));
    for (i = 0; i < NumPointsOfInterest; i++, Poi++, Spec++) {
        Poi->Name = NuSpecialGetName(Spec);
        // STRING: BIONICLE 0x5d38e0
        if (NuStrIStr(Poi->Name, "NoRay") != NULL) {
            Poi->NoRayCast = 1;
        }
        // STRING: BIONICLE 0x5d38d8
        Found = NuStrIStr(Poi->Name, "Area");
        if (Found != NULL) {
            GenSplineFind(LEV->Scene, Found + 4, &Spline);
            Poi->AreaBounds = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
        }
        *(NUVEC *)&Poi->Pos = *NuSpecialGetPos(Spec);
        Poi->Active = 1;
        Poi->Visible = 1;
        Poi->RoomId = (char)RoomInfo[i];
    }
}

// FUNCTION: BIONICLE 0x473cb0
void LevelManager::ResetPointsOfInterest() {
    POINTOFINTEREST *Poi;
    int i;

    NextPointOfInterestVisCheck = 0;
    Poi = PointOfInterest;
    for (i = 0; i < NumPointsOfInterest; i++) {
        Poi->Visible = Poi->Active;
        Poi++;
    }
}

// FUNCTION: BIONICLE 0x474380
void LevelManager::FindHalo() {
    int i;

    for (i = 0; i < 11; i++) {
        m_NewHaloOn[i] = 0;
        m_NewHaloAlpha[i] = 0.0f;
        m_NewHaloScaleX[i] = 1.0f;
        m_NewHaloScaleY[i] = 1.0f;
    }
    if (TheEffectsManager != NULL) {
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[0][0], "Halo1", 0);
        // STRING: BIONICLE 0x5d3a3c
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[0][1], "Halo2", 0);
        // STRING: BIONICLE 0x5d3a30
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[1][0], "Halo_Red1", 0);
        // STRING: BIONICLE 0x5d3a24
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[1][1], "Halo_Red2", 0);
        // STRING: BIONICLE 0x5d3a18
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[2][0], "Halo_Blue1", 0);
        // STRING: BIONICLE 0x5d3a0c
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[2][1], "Halo_Blue2", 0);
        // STRING: BIONICLE 0x5d3a00
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[3][0], "Halo_Green1", 0);
        // STRING: BIONICLE 0x5d39f4
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[3][1], "Halo_Green2", 0);
        // STRING: BIONICLE 0x5d39e8
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[4][0], "Halo_White1", 0);
        // STRING: BIONICLE 0x5d39dc
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[4][1], "Halo_White2", 0);
        // STRING: BIONICLE 0x5d39d0
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[5][0], "Halo_Brown1", 0);
        // STRING: BIONICLE 0x5d39c4
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[5][1], "Halo_Brown2", 0);
        // STRING: BIONICLE 0x5d39b8
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[6][0], "Halo_Black1", 0);
        // STRING: BIONICLE 0x5d39ac
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[6][1], "Halo_Black2", 0);
        // STRING: BIONICLE 0x5d399c
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[7][0], "Halo_BossMask1", 0);
        // STRING: BIONICLE 0x5d398c
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[7][1], "Halo_BossMask2", 0);
        // STRING: BIONICLE 0x5d3974
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[9][0], "HALO_canisterSilver1", 0);
        // STRING: BIONICLE 0x5d395c
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[9][1], "HALO_canisterSilver2", 0);
        // STRING: BIONICLE 0x5d3948
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[10][0], "HALO_canisterGold1", 0);
        // STRING: BIONICLE 0x5d3934
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[10][1], "HALO_canisterGold2", 0);
        // STRING: BIONICLE 0x5d391c
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[8][0], "HALO_bossVulnerable1", 0);
        // STRING: BIONICLE 0x5d3904
        NuSpecialFind(TheEffectsManager->GeneralScene, &m_NewHaloObj[8][1], "HALO_bossVulnerable2", 0);
    }
    // STRING: BIONICLE 0x5d38f8
    NuSpecialFind(TheEffectsManager->GeneralScene, &m_HaloLightObj, "LightShaft", 0);
    CurrentCriticalProgressSuppressed = 0;
    CurrentCriticalProgressSet = 0;
}

// FUNCTION: BIONICLE 0x4746a0
void LevelManager::ProcessHaloColumn() {
    int i;

    for (i = 0; i < 11; i++) {
        if (m_NewHaloOn[i] != 0) {
            m_NewHaloAlpha[i] += 0.08f;
        } else {
            m_NewHaloAlpha[i] -= 0.08f;
        }
        if (m_NewHaloAlpha[i] > 1.0f) {
            m_NewHaloAlpha[i] = 1.0f;
        } else if (m_NewHaloAlpha[i] < 0.0f) {
            m_NewHaloAlpha[i] = 0.0f;
        }
        m_NewHaloOn[i] = 0;
    }
}

// FUNCTION: BIONICLE 0x4762d0
GameProgress *LevelManager::GetCurrentProgressTask() {
    return CurrentCriticalProgressTask;
}

// FUNCTION: BIONICLE 0x476210
void LevelManager::SetCurrentProgressPos(VuVec *Pos) {
    char Changed;

    if (Pos != NULL && CurrentCriticalProgressSuppressed == 0 && CurrentCriticalProgressSet == 0) {
        CurrentCriticalProgressSet = 1;
        Changed = *Pos != CurrentCriticalProgressPos;
        if (Changed) {
            CurrentCriticalProgressPosOld = CurrentCriticalProgressPos;
            CurrentCriticalProgressScaleOld = CurrentCriticalProgressScale;
            CurrentCriticalProgressHaloAlphaOld = CurrentCriticalProgressHaloAlpha;
            CurrentCriticalProgressPos = *Pos;
            CurrentCriticalProgressHaloAlpha = 1.0f;
            CurrentCriticalProgressScale = 1.0f;
            CurrentCriticalProgressHaloTransition = 1.0f;
        }
    }
}

// FUNCTION: BIONICLE 0x475eb0
void LevelManager::FindReflectionBoxes(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    VuVec Min;
    VuVec Max;
    VuMtx Mtx;
    int i;

    ReflectionBoxes = (NUHSPECIAL *)((Buffer->intaddr + 3) & ~3);
    // STRING: BIONICLE 0x5d3a78
    NumReflectionBoxes = NuSpecialFindMulti(LEV->Scene, ReflectionBoxes, "ReflectionBox", 1024, 0);
    Buffer->intaddr = (bh_uintptr_t)ReflectionBoxes + NumReflectionBoxes * sizeof(NUHSPECIAL);
    ReflectionAAMin = (VuVec *)((Buffer->intaddr + 15) & ~15);
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr += NumReflectionBoxes * sizeof(VuVec);
    ReflectionAAMax = (VuVec *)((Buffer->intaddr + 15) & ~15);
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr += NumReflectionBoxes * sizeof(VuVec);
    for (i = 0; i < NumReflectionBoxes; i++) {
        Mtx = *(VuMtx *)NuSpecialGetDrawMtx(&ReflectionBoxes[i]);
        NuSpecialGetBounds(&ReflectionBoxes[i], (NUVEC *)&Min, (NUVEC *)&Max);
        VuVecWorldSpaceExtents(&ReflectionAAMin[i], &ReflectionAAMax[i], &Mtx, &Min, &Max);
    }
}

/* The box test both reflection lookups inline: the PS2 lists its v0, vmin, vmax and clip in
 * GetReflectionMtx and GetReflectionPos (a VU compare there). Strictly inside on all three axes. */
static __forceinline int VuVecInsideBox(VuVec *v0, VuVec *vmin, VuVec *vmax) {
    int clip = 0;

    if (v0->x > vmin->x && v0->x < vmax->x && v0->y > vmin->y && v0->y < vmax->y && v0->z > vmin->z && v0->z < vmax->z) {
        clip = 1;
    }
    return clip;
}

// FUNCTION: BIONICLE 0x476000
int LevelManager::GetReflectionMtx(VuVec &Pos, VuMtx &WorldMtx, VuMtx &ReflectionMtx) {
    int i;
    float FloorHeight;

    for (i = 0; i < NumReflectionBoxes; i++) {
        if (VuVecInsideBox(&Pos, &ReflectionAAMin[i], &ReflectionAAMax[i])) {
            FloorHeight = ReflectionAAMin[i].y;
            /* The PS2's member-wise VuMtx::operator= (mIn, pm0, pm1): four row copies here. */
            *(VuVec *)&ReflectionMtx.m[0][0] = *(VuVec *)&WorldMtx.m[0][0];
            *(VuVec *)&ReflectionMtx.m[1][0] = *(VuVec *)&WorldMtx.m[1][0];
            *(VuVec *)&ReflectionMtx.m[2][0] = *(VuVec *)&WorldMtx.m[2][0];
            *(VuVec *)&ReflectionMtx.m[3][0] = *(VuVec *)&WorldMtx.m[3][0];
            ReflectionMtx.m[0][1] = ReflectionMtx.m[0][1] * -1.0f;
            ReflectionMtx.m[1][1] = ReflectionMtx.m[1][1] * -1.0f;
            ReflectionMtx.m[2][1] = ReflectionMtx.m[2][1] * -1.0f;
            ReflectionMtx.m[3][1] = FloorHeight - (ReflectionMtx.m[3][1] - FloorHeight);
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x476140
int LevelManager::GetReflectionPos(VuVec &Pos, VuVec &ReflectionPos) {
    int i;
    float FloorHeight;

    for (i = 0; i < NumReflectionBoxes; i++) {
        if (VuVecInsideBox(&Pos, &ReflectionAAMin[i], &ReflectionAAMax[i])) {
            FloorHeight = ReflectionAAMin[i].y;
            ReflectionPos = Pos;
            /* Through the PS2's float &operator[] (its VuVec *this after the copy's): a direct .y lets MSVC
             * start the sum before the copy's last store (0x4761f1-0x4761f4 in the original). */
            ReflectionPos[1] = FloorHeight - (ReflectionPos[1] - FloorHeight);
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x474050
void LevelManager::ProcessFootPrints() {
    FOOTPRINT *Foot;
    int i;
    int j;

    Foot = FootPrints;
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 8; j++) {
            if (Foot[j].lifeSpan <= 0.0f) {
                Foot[j].active = 0;
            } else if (Foot[j].active) {
                Foot[j].lifeSpan -= FRAMETIME;
            }
        }
        Foot += 8;
    }
}

/* The masked-copy absolute value (the original's two-register form). */
static __inline float AbsCopy(float f) {
    int i = *(int *)&f & 0x7fffffff;
    return *(float *)&i;
}

/* AddJiggy's view cone: the sideways slope, the width scale and the far limit. */
// GLOBAL: BIONICLE 0x604af4
static float JiggyMaxSlope = 0.45f;
// GLOBAL: BIONICLE 0x604af8
static float JiggyWidthScale = 0.7f;
// GLOBAL: BIONICLE 0x604afc
static float JiggyFarZ = 50.0f;

// FUNCTION: BIONICLE 0x474280
void LevelManager::AddJiggy(PUZZLESEGMENT *Seg) {
    VuVec LocalPos;
    float Dist2DX;

    if (TheJiggyManager != NULL && !Seg->NoJiggy && Seg->Trigger.Mtx != NULL) {
        NuVecInvMtxTransform((NUVEC *)&LocalPos, (NUVEC *)&Seg->Trigger.Mtx->m[3][0], (NUMTX *)&DAT_00652cbc->UseCamMtx);
        if (LocalPos.z > 2.0f && LocalPos.z < JiggyFarZ) {
            Dist2DX = AbsCopy(LocalPos.x) / (JiggyWidthScale * LocalPos.z);
            if (Dist2DX < 1.0f) {
                if (AbsCopy(LocalPos.y / LocalPos.z) < JiggyMaxSlope) {
                    TheJiggyManager->AddJiggy(Seg, 1.0f - Dist2DX);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x475d80
void LevelManager::PlantPuzzle(SHOOTABLE *shoot) {
    float dist;
    VuVec down;
    VuVec start;

    if (shoot->ToPuzzle != NULL && !shoot->ToPuzzle->MovedToRoot) {
        down.Set(0.0f, -1.0f, 0.0f);
        dist = 10.0f;
        start = *(VuVec *)&shoot->Mtx.m[3][0];
if (start == *(VuVec *)&v000) {
            shoot->ToPuzzle->Progress = shoot->ToPuzzle->NumSegments;
            shoot->ToPuzzle->Complete = 1;
            return;
        }
        SceneMgr->RayCast(start, down, dist, 2, NULL);
        shoot->ToPuzzle->Pos = *(VuVec *)&shoot->Mtx.m[3][0];
        shoot->ToPuzzle->Pos.y -= dist;
        shoot->ToPuzzle->RootOffset = dist;
        shoot->ToPuzzle->MovedToRoot = 1;
    }
}

/* A footprint's life (the fade starts at half of it). */
// GLOBAL: BIONICLE 0x604af0
static float FootPrintLife = 5.0f;

// FUNCTION: BIONICLE 0x474210
void LevelManager::RenderFootPrints() {
    FOOTPRINT *Foot;
    NUHSPECIAL *Gfx;
    float Alpha;
    int i;

    Foot = FootPrints;
    for (i = 0; i < 64; i++) {
        if (Foot->active) {
            Gfx = &FootSpecials[Foot->type];
            Alpha = 1.0f;
            if (Foot->lifeSpan < FootPrintLife * 0.5f) {
                Alpha = Foot->lifeSpan / (FootPrintLife * 0.5f);
            }
            if (Gfx != NULL) {
                NuSpecialDrawAtAlpha(Gfx, &Foot->mtx, Alpha);
            }
        }
        Foot++;
    }
}

// FUNCTION: BIONICLE 0x4752e0
void InitShootableInit(SHOOTABLEINIT *ShootableInit, SHOOTABLEINIT *InitFrom, char *Name) {
    if (InitFrom != NULL) {
        NuMemMove(ShootableInit, InitFrom, sizeof(SHOOTABLEINIT));
        ShootableInit->Name = Name;
        return;
    }
    memset(ShootableInit, 0, sizeof(SHOOTABLEINIT));
    ShootableInit->bits |= 0x300;
    ShootableInit->NotVulnerable = 0;
    ShootableInit->HealthPickupChance = 0.0f;
    ShootableInit->CollRadius = 1.0f;
    ShootableInit->CollRadiusYScale = 1.0f;
    ShootableInit->Vulnerable = 0xe4007f;
    ShootableInit->WobbleScale = 1.0f;
    ShootableInit->LegoTarget = 100;
    ShootableInit->Name = Name;
}

// FUNCTION: BIONICLE 0x46e680
void DayNightStuff::FindSplines(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline;
    char name[32];
    int i;
    char *dead;

    for (i = 1; i < 10; i++) {
        if (LEV->TintSplines[i].Name != NULL) {
            /* Never read: it stands in for a dead use of the pointer in the original's source (round 64). The
             * store leaves no code, but it gives the pointer's common subexpression a third use before the
             * next call, so MSVC loads it into ecx and copies it to eax (mov eax,ecx at 0x46e6a5), as the original
             * does. The PS2 lists no such local. */
            dead = LEV->TintSplines[i].Name;
            // STRING: BIONICLE 0x5d3828
            sprintf(name, "TINT_%s_IN", LEV->TintSplines[i].Name);
            if (GenSplineFind(LEV->Scene, name, &Spline) != 0) {
                LEV->TintSplines[i].InSpline = GenerateBioSpline(&Spline, 0, 1, 0, 1.5f, Buffer, BufferEnd);
            }
            // STRING: BIONICLE 0x5d381c
            sprintf(name, "TINT_%s_OUT", LEV->TintSplines[i].Name);
            if (GenSplineFind(LEV->Scene, name, &Spline) != 0) {
                LEV->TintSplines[i].OutSpline = GenerateBioSpline(&Spline, 0, 1, 0, 1.5f, Buffer, BufferEnd);
            }
        }
    }
}

/* VuVec::operator- inlined (w left unset). */
static __forceinline VuVec VecSub(VuVec &a, VuVec &b) {
    VuVec r;

    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

// FUNCTION: BIONICLE 0x46e7a0
void DayNightStuff::CheckSplines() {
    VuVec Vec;
    int i;
    float KOut;
    float KIn;
    float fMag;
    float MagApart;
    float MagFromIn;
    VuVec InSplinePos;
    VuVec DistFromInPoint;
    VuVec DistApart;
    VuVec OutSplinePos;

    if (DAT_0063a2cc == NULL) {
        return;
    }
    if (LEV->TintSplines[0].Name != NULL) {
        LEV->TintSplines[0].Active = 1;
        Transition = 0.0f;
    }
    LEV->TintSplines[1].Active = 0;
    LEV->TintSplines[2].Active = 0;
    LEV->TintSplines[3].Active = 0;
    LEV->TintSplines[4].Active = 0;
    LEV->TintSplines[5].Active = 0;
    LEV->TintSplines[6].Active = 0;
    LEV->TintSplines[7].Active = 0;
    LEV->TintSplines[8].Active = 0;
    LEV->TintSplines[9].Active = 0;
    for (i = 1; i < 10; i++) {
        if (Game.DemoPan != 0) {
            *(NUVEC *)&Vec = *(NUVEC *)&((BaseCamera *)DAT_0063a2cc)->NuCam->mtx._30;
        } else {
            Vec = VuVec(DAT_00652cbc->GetPos().x, DAT_00652cbc->GetPos().y, DAT_00652cbc->GetPos().z, DAT_00652cbc->GetPos().w);
            Vec.y = Vec.y - DAT_00652cbc->TerrRadiusVecY;
        }
        if (LEV->TintSplines[i].InSpline != NULL && LEV->TintSplines[i].OutSpline != NULL) {
            if (InsideSpline(LEV->TintSplines[i].InSpline, &Vec) != 0) {
                LEV->TintSplines[i].Active = 1;
                LEV->TintSplines[0].Active = 0;
                Transition = 1.0f;
                return;
            }
            if (InsideSpline(LEV->TintSplines[i].OutSpline, &Vec) != 0) {
                KOut = FindBestSplineKVal(LEV->TintSplines[i].OutSpline, &Vec, 1);
                KIn = FindBestSplineKVal(LEV->TintSplines[i].InSpline, &Vec, 1);
                FindBestSplinePoint(LEV->TintSplines[i].OutSpline, KOut, &OutSplinePos, 1);
                FindBestSplinePoint(LEV->TintSplines[i].InSpline, KIn, &InSplinePos, 1);
                if (GF(0x56) != 0) {
                    DrawDebugSphere(&OutSplinePos, 0.1f, 0xff0000ff, 1, 3, 2500.0f);
                    DrawDebugSphere(&Vec, 0.1f, 0xff00ff00, 1, 3, 2500.0f);
                    DrawDebugSphere(&InSplinePos, 0.1f, 0xff00ff00, 1, 3, 2500.0f);
                }
                DistApart = VecSub(InSplinePos, OutSplinePos);
                DistFromInPoint = VecSub(Vec, InSplinePos);
                LEV->TintSplines[i].Active = 1;
                VU_MAGNITUDE(DistApart, MagApart)
                VU_MAGNITUDE(DistFromInPoint, MagFromIn)
                if (MagFromIn != 0.0f && MagApart != 0.0f) {
                    fMag = MagFromIn / MagApart;
                } else {
                    fMag = 0.0f;
                }
                Transition = 1.0f - fMag;
                if (Transition > 1.0f) {
                    Transition = 1.0f;
                }
                if (Transition < 0.0f) {
                    Transition = 0.0f;
                }
            } else {
                LEV->TintSplines[i].Active = 0;
            }
        }
    }
}



// FUNCTION: BIONICLE 0x46ec60
void DayNightStuff::Process() {
    int NextSection;
    VuVec Vec;
    int Section;
    float avgBurn;
    int j;
    int i;

    if (DAT_00652cbc != NULL && DAT_0064dc44 != NULL) {
        Vec = VuVec(DAT_00652cbc->GetPos().x, DAT_00652cbc->GetPos().y, DAT_00652cbc->GetPos().z, DAT_00652cbc->GetPos().w);
        Vec.y = Vec.y - DAT_00652cbc->TerrRadiusVecY;
        Section = State / 2;
        NextSection = (Section + 1) & 3;
        for (i = 0; i < 10; i++) {
            if (LEV->TintSplines[i].Name == NULL) {
                break;
            }
            for (j = 0; j < 4; j++) {
                LEV->TintSplines[i].Alphas[j] = 0.0f;
            }
            if (State & 1) {
                LEV->TintSplines[i].Alphas[Section] = StateTimers[State] / LEV->DayTransitions[State];
                LEV->TintSplines[i].Alphas[NextSection] = 1.0f - StateTimers[State] / LEV->DayTransitions[State];
            } else {
                LEV->TintSplines[i].Alphas[Section] = 1.0f;
            }
            if (StateTimers[0] == -1.0f) {
                LEV->TintSplines[i].Alphas[0] = 1.0f;
            }
        }
        avgBurn = 0.0f;
        for (i = 0; i < 10; i++) {
            if (NULL == LEV->TintSplines[i].Name) {
                break;
            }
            if (GF(0x56) != 0) {
                if (LEV->TintSplines[i].Active) {
                    DrawSpline(LEV->TintSplines[i].OutSpline, 0.2f, -1, -1, 1, 2, 2500.0f);
                    DrawSpline(LEV->TintSplines[i].InSpline, 0.2f, 0xff80, 0xff80, 1, 2, 2500.0f);
                }
                if (i == 1) {
                    DrawDebugSphere(&Vec, 1.5f, 0xff80, 1, 2, 100.0f);
                    DrawDebugLine((VuVec *)LEV->TintSplines[i].OutSpline, &LEV->TintSplines[i].OutSpline->Max, 0xff80, 1, 2, 5000.0f);
                    DrawDebugLine((VuVec *)LEV->TintSplines[i].InSpline, &LEV->TintSplines[i].InSpline->Max, 0xff80, 1, 2, 5000.0f);
                    DrawSpline(LEV->TintSplines[i].OutSpline, 0.2f, 0xff8080, 0xff8080, 1, 2, 2500.0f);
                    DrawSpline(LEV->TintSplines[i].InSpline, 0.2f, 0xff8080, 0xff8080, 1, 2, 2500.0f);
                }
            }
            for (j = 0; j < 4; j++) {
                if (LEV->TintSplines[i].Active && LEV->TintSplines[i].Alphas[j] > 0.0f) {
                    if (i == 0) {
                        if (LEV->TintSplines[0].TintColour[j] != NULL) {
                            avgBurn += (1.0f - Transition) * LEV->TintSplines[0].TintColour[j]->Burn * LEV->TintSplines[0].Alphas[j];
                        }
                    } else if (LEV->TintSplines[i].TintColour[j] != NULL) {
                        avgBurn += Transition * LEV->TintSplines[i].TintColour[j]->Burn * LEV->TintSplines[i].Alphas[j];
                    }
                }
            }
        }
        if (LEV->TintSplines[0].Name != NULL) {
            Game.BurnoutIntensity = avgBurn;
        }
        if (StateTimers[State] != -1.0f && ProcessTimer(StateTimers[State]) != 0) {
            State = (State + 1) & 7;
            if (State == 0) {
                for (j = 0; j < 8; j++) {
                    StateTimers[j] = LEV->DayTransitions[j];
                }
            }
        }
        if (Game.ForceDayNight > -1) {
            State = Game.ForceDayNight;
            StateTimers[State] = LEV->DayTransitions[State];
        }
    }
}

// FUNCTION: BIONICLE 0x46f210
void DayNightStuff::RenderTints() {
    float TestAlphaF[4];
    int TestAlpha[4];
    int i;
    int j;
    NUCOLOUR32 col;
    float AlphaF;
    int ALPHA;

    if (DAT_0064dc44 != NULL) {
        for (i = 0; i < 10; i++) {
            if (LEV->TintSplines[i].Name == NULL) {
                return;
            }
            for (j = 0; j < 4; j++) {
                if (LEV->TintSplines[i].Alphas[j] > 0.0f) {
                    if (LEV->TintSplines[i].TintColour[j] == NULL) {
                        break;
                    }
                    if (tint_mtl[j]->attrib.alpha != LEV->TintSplines[i].TintColour[j]->Mode) {
                        tint_mtl[j]->attrib.alpha = LEV->TintSplines[i].TintColour[j]->Mode;
                        NuMtlUpdate(tint_mtl[j]);
                    }
                    if (i == 0) {
                        AlphaF = (1.0f - DAT_006517c0->DayNight.Transition) * LEV->TintSplines[0].Alphas[j];
                    } else {
                        AlphaF = LEV->TintSplines[i].Alphas[j] * DAT_006517c0->DayNight.Transition;
                    }
                    if (AlphaF > 0.95f) {
                        AlphaF = 0.95f;
                    } else if (AlphaF < 0.05f) {
                        AlphaF = 0.05f;
                    }
                    col = LEV->TintSplines[i].TintColour[j]->Col;
                    ALPHA = (int)((float)((col >> 24) & 0xff) * AlphaF);
                    col = (col & 0xffffff) | (ALPHA << 24);
                    if (i == 0) {
                        TestAlpha[j] = ALPHA;
                        TestAlphaF[j] = AlphaF;
                    }
                    if (ALPHA != 0) {
                        NuRndrRect2di(0, 0, 0x2800, 0xe00, col, tint_mtl[j]);
                    }
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x46f3e0
void DayNightStuff::Render() {
    int Section;
    int NextSection;
    int i;
    int j;

    Section = State / 2;
    NextSection = (Section + 1) & 3;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            Alpha[j] = 0.0f;
        }
        if (State & 1) {
            Alpha[Section] = StateTimers[State] / LEV->DayTransitions[State];
            Alpha[NextSection] = 1.0f - StateTimers[State] / LEV->DayTransitions[State];
        } else {
            Alpha[Section] = 1.0f;
        }
    }
    for (i = 0; i < 10; i++) {
        if (Alpha[i] != 0.0f) {
            for (j = 0; j < NumObj[i]; j++) {
                NuSpecialDrawAtAlpha(&Obj[i][j], NuSpecialGetDrawMtx(&Obj[i][j]), Alpha[i]);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x476870
void LevelManager::FindActions(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER Spline[256];
    int i;
    char *PuzzleName;

    NumActions = GenSplineFindAllBeg(LEV->Scene, "Action", Spline, 256);
    Actions = (LEVACTION *)((Buffer->intaddr + 3) & ~3);
    Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
    Buffer->intaddr += NumActions * sizeof(LEVACTION);
    memset(Actions, 0, NumActions * sizeof(LEVACTION));
    for (i = 0; i < NumActions; i++) {
        Actions[i].Name = GenSplineGetName(&Spline[i]);
        Actions[i].Bounds = GenerateBioSpline(&Spline[i], 0, 1, 0, 0.0f, Buffer, BufferEnd);
        // STRING: BIONICLE 0x5d3ae4
        if (NuStrIStr(Actions[i].Name, "Dam") != NULL) {
            Actions[i].Action = 1;
        }
        // STRING: BIONICLE 0x5d3adc
        PuzzleName = NuStrIStr(Actions[i].Name, "Puzzle");
        if (PuzzleName != NULL) {
            Actions[i].Puzzle = FindPuzzleByName(PuzzleName + 6);
        }
    }
}

// GLOBAL: BIONICLE 0x604aa8
float CustomFadeMagnetSpeed = 3.0f;

// GLOBAL: BIONICLE 0x604aac
float CustomFadeInSpeed = 3.0f;

// GLOBAL: BIONICLE 0x604ab0
float CustomFadeOutSpeed = 2.0f;

// GLOBAL: BIONICLE 0x604ab4
float CustomFadeForce = -1.0f;

// FUNCTION: BIONICLE 0x46f5a0
void LevelManager::ProcessCustomFade() {
    int Paused;
    FrontEnd *FE;

    if (Game.Field3c0 == 0 && Game.DemoPan == 0) {
        Paused = 0;
    } else {
        Paused = 1;
    }
    if (DAT_006517c0 != NULL && !Paused) {
        if (DAT_006517c0->MagnetFadeMode == 1) {
            DAT_006517c0->MagnetFadeVal = FRAMETIME * CustomFadeMagnetSpeed + DAT_006517c0->MagnetFadeVal;
            if (DAT_006517c0->MagnetFadeVal >= 2.0f) {
                DAT_006517c0->MagnetFadeMode = 0;
            }
        }
        if (DAT_006517c0->MagnetFadeMode == 0) {
            DAT_006517c0->MagnetFadeVal = DAT_006517c0->MagnetFadeVal - FRAMETIME * CustomFadeMagnetSpeed;
            if (DAT_006517c0->MagnetFadeVal <= 0.0f) {
                DAT_006517c0->MagnetFadeVal = 0.0f;
            }
        }
    }
    if (DAT_00651738 == NULL) {
        return;
    }
    FE = (FrontEnd *)DAT_0064dc44;
    if (DAT_006517c0 != NULL) {
        if (FE == NULL) {
            if (DAT_006517c0->FadeOutLevelNow != 0) {
                DAT_0065173c = CustomFadeInSpeed * FRAMETIME + DAT_0065173c;
                if (DAT_0065173c > 1.0f) {
                    DAT_0065173c = 1.0f;
                }
            } else {
                DAT_0065173c = DAT_006517c0->MagnetFadeVal;
            }
        after_in:
            if (DAT_006517c0 == NULL || DAT_006517c0->WaitIntroCutscene == 0) {
                goto no_level;
            }
            goto full;
        }
    } else if (FE == NULL) {
        goto no_level;
    }
frontend:
    if ((Game.FrontEndEnterLocation == 3 || FE->MainHub == 0) && Game.LevelTime < 1.5f) {
        if (!(Game.LevelTime > 0.6f) && (FE->MainHub == 0 || !(Game.LevelTime > 0.25f))) {
            DAT_0065173c = 1.0f;
            goto done;
        }
    } else {
        if (FE == NULL || FE->MapRoom.AboutToPlayACutScene != 0 || DAT_006517c0->WaitIntroCutscene != 0 ||
            !(Game.LevelTime < 0.5f) || (!(Game.LevelTime > 0.1f) && Game.DemoPan == 0)) {
            goto after_in;
        }
        if (!(Game.LevelTime < 1.0f)) {
            goto done;
        }
    }
fade_out:
    DAT_0065173c -= CustomFadeOutSpeed * FRAMETIME;
    if (!(DAT_0065173c < 0.0f)) {
        goto done;
    }
    goto zero;
no_level:
    if (Game.LevelTime < 0.2f) {
        if (FE == NULL) {
            goto done;
        }
        if (FE->MainHub != 0) {
            goto full;
        }
    }
    if (FE == NULL) {
        goto done;
    }
    if (Game.DemoPan != 0 || Game.QuitFlag3c8 != 0) {
        goto fade_out;
    }
    if (FE->ChangingLevel != 0) {
        DAT_0065173c += CustomFadeInSpeed * FRAMETIME;
        goto done;
    }
zero:
    DAT_0065173c = 0.0f;
    goto done;
full:
    DAT_0065173c = 1.0f;
done:
    if (Game.Quitting != 0) {
        DAT_0065173c = Game.QuittingVal;
    }
    if (Game.HoldBlackAfterBlockingTimer != 0.0f) {
        DAT_0065173c = 1.0f;
    }
    if (Game.QuitBlackHoldTimer != 0.0f) {
        ProcessTimer(Game.QuitBlackHoldTimer);
        DAT_0065173c = 1.0f;
    }
    if (CustomFadeForce >= 0.0f) {
        DAT_0065173c = CustomFadeForce;
    }
    if (Game.GenFlags[0xa2] != 0) {
        DAT_0065173c = 0.0f;
    }
    if (DAT_0064dc44 != NULL && ((FrontEnd *)DAT_0064dc44)->MainHub != 0 && Game.AttractFadeOut != 0.0f) {
        DAT_0065173c = 2.0f - Game.AttractFadeOut;
    }
    if (DAT_0065173c <= 0.0f) {
        if (DAT_00651738->active) {
            DAT_00651738->Activate(0);
        }
    } else if (!DAT_00651738->active) {
        DAT_00651738->Activate(1);
    }
    if (DAT_0065173c >= 1.0f) {
        DAT_0065173c = 1.0f;
    }
}

// GLOBAL: BIONICLE 0x604ab8
float ACTIONDAMAGE = 10.0f;

// FUNCTION: BIONICLE 0x4769d0
void LevelManager::ProcessActions() {
    VuVec *Pos;
    int i;

    if (DAT_00652cbc != NULL) {
        Pos = &DAT_00652cbc->GetPos();
        for (i = 0; i < NumActions; i++) {
            if (InsideSpline(Actions[i].Bounds, Pos) != 0) {
                if (Actions[i].Puzzle == NULL || IsPuzzleCompleted(Actions[i].Puzzle) == 0) {
                    switch (Actions[i].Action) {
                    case 1:
                        DAT_00652cbc->SetHealth(DAT_00652cbc->PlayerHealth - ACTIONDAMAGE, 0);
                        break;
                    }
                }
            }
        }
    }
}

/* Makes the collision spline for an "EdgeA..." spline: the name must match PatternA (the
 * wildcard's part goes to WCName), and its partner is the spline PatternB names with that part. */
// FUNCTION: BIONICLE 0x4701e0
static COLLSPLINE *GenerateEdgeCollSpline(SPLINEHOLDER *Holder, char *PatternA, char *PatternB, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    char WCName[64];
    char MatchName[64];
    SPLINEHOLDER MatchSpline;

    if (NuStrICmpWC(PatternA, GenSplineGetName(Holder), WCName) == 0) {
        NuStrCpyWC(MatchName, PatternB, WCName);
        GenSplineFind(LEV->Scene, MatchName, &MatchSpline);
        return GenerateCollSpline(Holder, &MatchSpline, Buffer, BufferEnd);
    }
    return NULL;
}

/* Builds the edge collision splines from the scene's "EdgeA..." splines (damage, water, fire,
 * shoot, puzzle and message flags from the name), then the ability-entrance splines, then
 * the wall edges the climbing checks. */
// FUNCTION: BIONICLE 0x476a70
void LevelManager::FindEdgeCollision(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER GenSplines[256];
    char *Name;
    int Count;
    int NumWater;
    int NumFire;
    int i;
    char *SubName;

    DebugEdgeCollisionSpline = NULL;
    DebugEdgeCollisionSplineTimer = 0.0f;
    // STRING: BIONICLE 0x5d3b7c
    Count = GenSplineFindAllBeg(LEV->Scene, "EdgeA", GenSplines, 256);
    NumEdgeCollisionSplines = Count;
    // STRING: BIONICLE 0x5d3b68
    NumFire = GenSplineFindAllBeg(LEV->Scene, "EnterAbilityFire", GenSplines + NumEdgeCollisionSplines, 256 - NumEdgeCollisionSplines);
    // STRING: BIONICLE 0x5d3b54
    NumWater = GenSplineFindAllBeg(LEV->Scene, "EnterAbilityWater", GenSplines + NumEdgeCollisionSplines + NumFire, 256 - NumEdgeCollisionSplines - NumFire);
    EdgeCollisionSpline = (COLLSPLINE **)((Buffer->intaddr + 3) & ~3);
    Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
    Buffer->intaddr += (NumEdgeCollisionSplines + NumWater + NumFire) * (int)sizeof(COLLSPLINE *);
    Count = NumEdgeCollisionSplines;
    NumEdgeCollisionSplines = 0;
    for (i = 0; i < Count; i++) {
        EdgeCollisionSpline[NumEdgeCollisionSplines] = GenerateEdgeCollSpline(&GenSplines[i],
                                                                              // STRING: BIONICLE 0x5d3b44
                                                                              "EdgeA*",
                                                                              // STRING: BIONICLE 0x5d3b4c
                                                                              "EdgeB*", Buffer, BufferEnd);
        if (EdgeCollisionSpline[NumEdgeCollisionSplines] != NULL) {
            Name = GenSplineGetName(&GenSplines[i]);
            if (NuStrIStr(Name, "Damage") != NULL) {
                EdgeCollisionSpline[NumEdgeCollisionSplines]->Damage = 1;
            }
            // STRING: BIONICLE 0x5d3b38
            if (NuStrIStr(Name, "OnlyWater") != NULL) {
                EdgeCollisionSpline[NumEdgeCollisionSplines]->OnlyWater = 1;
            }
            // STRING: BIONICLE 0x5d3b2c
            if (NuStrIStr(Name, "OnlyFire") != NULL) {
                EdgeCollisionSpline[NumEdgeCollisionSplines]->OnlyFire = 1;
            }
            // STRING: BIONICLE 0x5d3b20
            if (NuStrIStr(Name, "NotWater") != NULL) {
                EdgeCollisionSpline[NumEdgeCollisionSplines]->NotWater = 1;
            }
            // STRING: BIONICLE 0x5d3b18
            if (NuStrIStr(Name, "NotFire") != NULL) {
                EdgeCollisionSpline[NumEdgeCollisionSplines]->NotFire = 1;
            }
            EdgeCollisionSpline[NumEdgeCollisionSplines]->Shootable = NULL;
            EdgeCollisionSpline[NumEdgeCollisionSplines]->Puzzle = NULL;
            EdgeCollisionSpline[NumEdgeCollisionSplines]->Message = NULL;
            EdgeCollisionSpline[NumEdgeCollisionSplines]->PuzzleTurnOn = 0;
            // STRING: BIONICLE 0x5d25e8
            SubName = NuStrIStr(GenSplineGetName(&GenSplines[i]), "Shoot");
            if (SubName != NULL) {
                EdgeCollisionSpline[NumEdgeCollisionSplines]->Shootable = FindShootableByName(SubName + 5);
            }
            // STRING: BIONICLE 0x5d3b0c
            SubName = NuStrIStr(GenSplineGetName(&GenSplines[i]), "OnPuzzle");
            if (SubName != NULL) {
                EdgeCollisionSpline[NumEdgeCollisionSplines]->Puzzle = FindPuzzleByName(SubName + 8);
                EdgeCollisionSpline[NumEdgeCollisionSplines]->PuzzleTurnOn = 1;
            } else {
                SubName = NuStrIStr(GenSplineGetName(&GenSplines[i]), "Puzzle");
                if (SubName != NULL) {
                    EdgeCollisionSpline[NumEdgeCollisionSplines]->Puzzle = FindPuzzleByName(SubName + 6);
                }
            }
            SubName = NuStrIStr(GenSplineGetName(&GenSplines[i]), "Message");
            if (SubName != NULL) {
                EdgeCollisionSpline[NumEdgeCollisionSplines]->Message = SetAIMessage(AISYS, SubName + 7, 0.0f, NULL);
            }
            NumEdgeCollisionSplines++;
        }
    }
    for (; i < Count + NumFire; i++) {
        EdgeCollisionSpline[NumEdgeCollisionSplines] = GenerateCollSpline(&GenSplines[i], NULL, Buffer, BufferEnd);
        if (EdgeCollisionSpline[NumEdgeCollisionSplines] != NULL) {
            EdgeCollisionSpline[NumEdgeCollisionSplines]->NotFire = 1;
            NumEdgeCollisionSplines++;
        }
    }
    for (; i < Count + NumFire + NumWater; i++) {
        EdgeCollisionSpline[NumEdgeCollisionSplines] = GenerateCollSpline(&GenSplines[i], NULL, Buffer, BufferEnd);
        if (EdgeCollisionSpline[NumEdgeCollisionSplines] != NULL) {
            EdgeCollisionSpline[NumEdgeCollisionSplines]->NotWater = 1;
            NumEdgeCollisionSplines++;
        }
    }
    // STRING: BIONICLE 0x5d3b00
    NumClimbEdgeCollisionSplines = GenSplineFindAllBeg(LEV->Scene, "WallEdgeA", GenSplines, 256);
    ClimbEdgeCollisionSpline = (COLLSPLINE **)((Buffer->intaddr + 3) & ~3);
    Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
    Buffer->intaddr += NumClimbEdgeCollisionSplines * (int)sizeof(COLLSPLINE *);
    {
        int i;

        for (i = 0; i < NumClimbEdgeCollisionSplines; i++) {
            ClimbEdgeCollisionSpline[i] = GenerateEdgeCollSpline(&GenSplines[i],
                                                                 // STRING: BIONICLE 0x5d3ae8
                                                                 "WallEdgeA*",
                                                                 // STRING: BIONICLE 0x5d3af4
                                                                 "WallEdgeB*", Buffer, BufferEnd);
            if (ClimbEdgeCollisionSpline[i] != NULL) {
                ClimbEdgeCollisionSpline[i]->OnlyClimb = 1;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x46e1a0
void DayNightStuff::Init(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    NUHSPECIAL LightFadeObj[1024];
    int NumLightFadeObj;
    int Indx;
    int i;

    // STRING: BIONICLE 0x5d3810
    NumLightFadeObj = NuSpecialFindMulti(LEV->Scene, LightFadeObj, "LightFade_", 1024, 0);
    for (i = 0; i < 10; i++) {
        NumObj[i] = 0;
    }
    for (i = 0; i < NumLightFadeObj; i++) {
        Indx = NuSpecialGetName(&LightFadeObj[i])[10] - '0';
        if (Indx >= 0 && Indx <= 9) {
            NumObj[Indx]++;
        }
    }
    for (i = 0; i < 10; i++) {
        Obj[i] = (NUHSPECIAL *)((Buffer->intaddr + 3) & ~3);
        Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
        Buffer->intaddr += NumObj[i] * sizeof(NUHSPECIAL);
        NumObj[i] = 0;
    }
    for (i = 0; i < NumLightFadeObj; i++) {
        Indx = NuSpecialGetName(&LightFadeObj[i])[10] - '0';
        if (Indx >= 0 && Indx <= 9) {
            Obj[Indx][NumObj[Indx]] = LightFadeObj[i];
            NumObj[Indx]++;
            NuSpecialSetVisibility(&LightFadeObj[i], 0);
            NuSpecialSetCollision(&LightFadeObj[i], 1);
        }
    }
    Transition = 0.0f;
    for (i = 0; i < 4; i++) {
        tint_mtl[i] = NuMtlCreate(1);
        tint_mtl[i]->tid = 0;
        tint_mtl[i]->attrib.utc = 1;
        tint_mtl[i]->attrib.vtc = 1;
        tint_mtl[i]->diffuse.r = 1.0f;
        tint_mtl[i]->diffuse.g = 1.0f;
        tint_mtl[i]->diffuse.b = 1.0f;
        tint_mtl[i]->alpha = 1.0f;
        tint_mtl[i]->attrib.lighting = 2;
        tint_mtl[i]->attrib.alpha = 1;
        tint_mtl[i]->attrib.zmode = 3;
        tint_mtl[i]->attrib.fx = 0;
        NuMtlUpdate(tint_mtl[i]);
    }
    for (i = 0; i < 10; i++) {
        Alpha[i] = 0.0f;
    }
    DayToNightTime = 0.0f;
    State = 0;
    for (i = 0; i < 8; i++) {
        if (LEV->DayTransitions[0] == 0.0f) {
            StateTimers[i] = -1.0f;
        } else {
            StateTimers[i] = LEV->DayTransitions[i];
        }
    }
}

// FUNCTION: BIONICLE 0x479d10
void LevelManager::FinishedProgressTask(void *task) {
    GameProgress *Prog;

    for (Prog = CriticalProgressList.head; Prog != NULL; Prog = Prog->next) {
        if (Prog->Task == task) {
            CurrentCriticalProgressTask = Prog->next;
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x479d40
PUZZLE *LevelManager::FindNextGoldConstraction() {
    GameProgress *Prog;
    PUZZLE *Puzzle;
    PUZZLESEGMENT *Seg;
    int i;

    for (Prog = CurrentCriticalProgressTask; Prog != NULL; Prog = Prog->next) {
        if (Prog->Type == 2) {
            Puzzle = (PUZZLE *)Prog->Task;
            Seg = Puzzle->PuzzleSegment;
            i = Puzzle->Progress - 1;
            if (i > 0) {
                do {
                    i--;
                    Seg = Seg->Next;
                } while (i != 0);
            }
            if (Seg != NULL && Seg->SegColour == 7) {
                return Puzzle;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x475190
void LevelManager::OrganisePuzzleList() {
    PUZZLE *puzz;
    PUZZLE *reflist;
    PUZZLE *startRef;
    PUZZLE *temp;

    puzz = LEV->LevelControl.PuzzleInit;
    reflist = puzz;
    if (puzz != NULL) {
        while (reflist->Next != NULL) {
            reflist = reflist->Next;
        }
        startRef = reflist;
        while (puzz != startRef) {
            if (puzz->Ref) {
                temp = puzz->Next;
                temp->Prev = puzz->Prev;
                if (puzz->Prev != NULL) {
                    puzz->Prev->Next = puzz->Next;
                }
                reflist->Next = puzz;
                puzz->Prev = reflist;
                puzz->Next = NULL;
                reflist = reflist->Next;
                reflist->Next = NULL;
                puzz = temp;
            } else {
                puzz = puzz->Next;
            }
        }
        puzz = startRef;
        while (puzz->Prev != NULL) {
            puzz = puzz->Prev;
        }
        LEV->LevelControl.PuzzleInit = puzz;
        if (!startRef->Ref && startRef->Next != NULL) {
            startRef = startRef->Next;
        } else if (!startRef->Ref && startRef->Next == NULL) {
            startRef = NULL;
        }
        LEV->LevelControl.PuzzleRef = startRef;
    }
}

// FUNCTION: BIONICLE 0x472280
void LevelManager::ProcessCheckpoints() {
    int bContextBlocked;
    int i;
    CHECKPOINTDATA *NextCheck;

    bContextBlocked = DAT_00652cbc->InsideContext;
    if (bContextBlocked != 0 && CurrentContextMoveArea != NULL && CurrentContextMoveArea->Init->AllowCheckpoint != 0) {
        CurrentCheckpointAreaId = -1;
        bContextBlocked = 0;
    } else {
        CurrentCheckpointAreaId = -1;
    }
    if (NumCheckpoints != 0 && bContextBlocked == 0 && (DAT_00652cbc->Flags2 & 0x10000000) == 0 && DAT_00652cbc->DeathTime == 0.0f &&
        DAT_00652cbc->CharacterDeathTime[DAT_00652cbc->CurrentCharacterSlot] == 0.0f) {
        for (i = 0; i < NumCheckpoints; i++) {
            NextCheck = &CheckpointData[i];
            if (InsideSpline(NextCheck->Bounds, &DAT_00652cbc->GetPos()) != 0) {
                CurrentCheckpointAreaId = i;
                if (i > BestCheckpointAreaId) {
                    BestCheckpointAreaId = i;
                    if (NextCheck->CutPan != NULL) {
                        theCutSceneManager->Play((CUTSCENE *)NextCheck->CutPan, 0, 1, 0, 0, 0, 0, -1, 0, 0);
                    }
                    m_RequestCheckPointWindow = 1;
                }
            }
        }
    }
    if (CurrentCheckpointAreaId == -1) {
        CurrentCheckpointArea = NULL;
    } else {
        CurrentCheckpointArea = &CheckpointData[CurrentCheckpointAreaId];
    }
    if (m_RequestCheckPointWindow != 0 && !CinematicInProgress(theCutSceneManager)) {
        m_RequestCheckPointWindow = 0;
        theGuiMaker->ActivateWindow("CheckPoint", 1);
        if (DAT_00652cbc != NULL) {
            PlaySfxById(DAT_00652cbc->SfxIdCheckpoint, NULL);
        }
    }
}

// FUNCTION: BIONICLE 0x479190
void LevelManager::AddShootableExtra() {
    SHOOTABLEEXTRA *Extra;
    SHOOTABLE *Shootable;

    for (Extra = LEV->LevelControl.ShootableExtra; Extra != NULL; Extra = Extra->Next) {
        Shootable = FindShootableByName(Extra->Name);
        if (Shootable != NULL) {
            Shootable->RespawnGoldPuzzleName = Extra->RespawnGoldPuzzleName;
        }
    }
}

// FUNCTION: BIONICLE 0x47b490
void LevelManager::ResetPuzzles() {
    PUZZLE *Puzzle;

    for (Puzzle = LEV->LevelControl.PuzzleInit; Puzzle != NULL; Puzzle = Puzzle->Next) {
        ResetPuzzle(Puzzle, -1);
    }
    if (theCutSceneManager != NULL) {
        CSM_Slot6(theCutSceneManager, 0, 0);
    }
}

/* Makes a rigid body for a special: a box or sphere of its bounds, at its matrix. `so` is a
 * SpecialObject (edcontrol.h, which can't be included here): its NUHSPECIAL follows the
 * EditorObject's fields, at +8. */
// FUNCTION: BIONICLE 0x475c20
Rigid *LevelManager::GenerateRigidObject(EditorObject *so, float mass) {
#define SO_SPECIAL ((NUHSPECIAL *)((char *)so + 8))
    Rigid *r;
    Geom *geom;

    r = (Rigid *)theRigidHelper.CreateObject();
    r->Mtx = *(VuMtx *)so->GetDrawMatrix();
    r->SetDrawMatrix((NUMTX *)&r->Mtx);
    r->Body->SetTransform(r->Mtx);
    r->Body->MyRigidMass->SetMass(mass);
    r->Body->SetSpecial(*SO_SPECIAL, true);
    geom = r->Body->Geometry;
    geom->Castable = 1;
    if (geom->Type == 4) {
        VuVec min;
        VuVec max;

        NuSpecialGetBounds(SO_SPECIAL, (NUVEC *)&min, (NUVEC *)&max);
        max.w = 1.0f;
        min.w = 1.0f;
        ((BoxGeom *)geom)->InitBox(max);
    }
    if (geom->Type == 5) {
        VuVec cntr;
        float radius;

        NuSpecialGetRadius(SO_SPECIAL, (NUVEC *)&cntr, &radius);
        ((SphereGeom *)geom)->InitSphere(radius);
    }
    r->Body->Sleep();
    r->Body->Hibernate();
    return r;
#undef SO_SPECIAL
}

// FUNCTION: BIONICLE 0x475be0
SHOOTABLEINIT *LevelManager::FindNamedShootableInit(char *Name) {
    SHOOTABLEINIT *Init;

    for (Init = LEV->LevelControl.ShootableInit; Init != NULL; Init = Init->Next) {
        if (NuStrICmp(Init->Name, Name) == 0) {
            return Init;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4766b0
void GameProgressList::Clear() {
    GameProgress *link;
    GameProgress *prev;

    link = head;
    while (link != NULL) {
        prev = link;
        link = link->next;
        NuMemBlkFree(DAT_006517cc, prev);
    }
    m_count = 0;
    head = NULL;
    tail = NULL;
}

// FUNCTION: BIONICLE 0x475d10
SHOOTABLE *LevelManager::FindShootableByName(char *Name) {
    int i;

    if (Name != NULL) {
        for (i = 0; i < NumShootable; i++) {
            if (NuStrICmp(ShootableData[i].Name, Name) == 0) {
                return &ShootableData[i];
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x47b4d0
void LevelManager::ResetPuzzlesForCheckpoint(int Indx) {
    PUZZLE *Puzzle;
    char *Name;

    Puzzle = LEV->LevelControl.PuzzleInit;
    if (Indx == -1) {
        Indx = BestCheckpointAreaId;
    }
    if (Indx < 0 || CheckpointData[Indx].Bounds == NULL) {
        Name = NULL;
    } else {
        Name = CheckpointData[Indx].Bounds->Name;
    }
    for (; Puzzle != NULL; Puzzle = Puzzle->Next) {
        if (Puzzle->ResetToCheckpointName != NULL && (Name == NULL || NuStrICmp(Name, Puzzle->ResetToCheckpointName) <= 0)) {
            ResetPuzzle(Puzzle, -1);
        }
    }
}

/* ShootableDamage's constants: the wobble scale and limit, and how long a hit flashes. */
// GLOBAL: BIONICLE 0x604a9c
static float ShootableFlashTime = 0.2f;
// GLOBAL: BIONICLE 0x604b18
static float ShootableWobbleScale = 0.1f;
// GLOBAL: BIONICLE 0x604b1c
static float ShootableWobbleMax = 0.5f;

// FUNCTION: BIONICLE 0x47c180
void LevelManager::ShootableDamage(SHOOTABLE *Shootable, int DamageAmount, int DamageType, int SubTargetId, TargetInfo *Aggressor, int Flags, VuVec *Impulse) {
    int KillAllType;
    float OldHits;
    float WobbleDelta;
    EditorObject *Obj;
    int TriggerVal;
    int j;

    BH_FILTER_SHOOTABLE_DAMAGE(Shootable, &DamageAmount, &DamageType, Aggressor, return);
    KillAllType = 0;
    OldHits = (float)Shootable->Hits;
    if ((DamageType & 0x80) != 0) {
        return;
    }
    if (Shootable->ReadyToGrow) {
        if (!(DamageType & 0x100000)) {
            return;
        }
    } else {
        if (Shootable->Init->NotVulnerable & DamageType) {
            return;
        }
        if (Shootable->Growing) {
            return;
        }
        if (!(Shootable->Init->Vulnerable & DamageType)) {
            return;
        }
    }
    if (Shootable->Hits > 0 && Shootable->Active != 0) {
        if (Shootable->OriginalObj != NULL) {
            Obj = *Shootable->OriginalObj;
            if (Obj->Type == 3 && Impulse != NULL) {
                /* The Rigid's body (Rigid::Body, +0x10). */
                ((Rigid *)Obj)->Body->WakeUp();
                if (((Rigid *)Obj)->Body->MyRigidMass != NULL) {
                    ((Rigid *)Obj)->Body->MyRigidMass->ApplyImpulseForce(*Impulse);
                }
            }
        }
        if (!Shootable->ReadyToGrow) {
            WobbleDelta = (float)DamageAmount * Shootable->Init->WobbleScale * ShootableWobbleScale;
            if (Shootable->WobbleTime != 0.0f) {
                Shootable->WobbleTime = WobbleDelta + Shootable->WobbleTime;
            } else {
                Shootable->WobbleTime = Game.LevelTime + FRAMETIME + WobbleDelta;
            }
            if (ShootableWobbleMax + Game.LevelTime < Shootable->WobbleTime) {
                Shootable->WobbleTime = ShootableWobbleMax + Game.LevelTime;
            }
            if (DAT_006517c8 == 0) {
                Shootable->Hits -= (short)DamageAmount;
            }
        } else {
            Shootable->Hits -= (short)DamageAmount;
        }
        if (Shootable->Hits <= 0) {
            if (Shootable->ReadyToGrow) {
                Shootable->ReadyToGrow = 0;
                Shootable->Growing = 1;
                Shootable->Hits = (short)Shootable->Init->InitialHits;
                Shootable->Timer = 0.0f;
            } else {
                Shootable->Init->CutTriggerCount++;
                TriggerVal = 1;
                if ((Shootable->Init->CutTriggerMode & 3) == 2) {
                    TriggerVal = Shootable->Init->CutTriggerVal;
                }
                if (Shootable->Init->CutTriggerCount >= TriggerVal) {
                    if (Shootable->Cutscene != NULL) {
                        theCutSceneManager->Play((CUTSCENE *)Shootable->Cutscene, NULL, 1, 0, 1, 0, NULL, Shootable->Init->CutsceneSFXId, (VuVec *)&Shootable->Mtx.m[3][0], 0);
                    }
                    if (Shootable->Init->CutTriggerMode & 4) {
                        SetAIMessage(AISYS, Shootable->Init->CutsceneName, 1.0f, NULL);
                    }
                    if (Shootable->Init->CutTriggerMode & 3) {
                        KillAllType = 1;
                    }
                }
                TriggerShootable(Shootable, Aggressor);
                if (Shootable->Init->GameCriticalProgress != 0 && Shootable->Init->CutTriggerCount >= TriggerVal) {
                    FinishedProgressTask(Shootable->Init);
                }
            }
        } else if (!(DamageType & 0x100000)) {
            ShootableSetManualDraw(Shootable, 1);
            Shootable->Flash = 1;
            Shootable->FlashTimer = Game.GlobalTime + ShootableFlashTime;
        }
    }
    if (Shootable->Init->InitialHits != 0 && (float)Shootable->Hits != OldHits) {
        if (Shootable->ReadyToGrow) {
            TheTargetManager->RegisterTargetDamage(&Shootable->Target, OldHits, (float)Shootable->Hits, 1);
        } else {
            TheTargetManager->RegisterTargetDamage(&Shootable->Target, OldHits / (float)Shootable->Init->InitialHits, (float)Shootable->Hits / (float)Shootable->Init->InitialHits, 0);
        }
    }
    SHOOTABLE *Match;
    if (KillAllType != 0) {
        Match = ShootableData;
        for (j = 0; NumShootable > j; j++, Match++) {
            if (Shootable->Init == Match->Init && Match->Active != 0) {
                TriggerShootable(Match, NULL);
            }
        }
    }
}

/* GameProgress's constructor, inlined. */
static __forceinline GameProgress *GameProgressInit(GameProgress *g) {
    memset(g, 0, sizeof(GameProgress));
    return g;
}

// FUNCTION: BIONICLE 0x47c510
void LevelManager::AddProgressTask(SHOOTABLEINIT *task) {
    GameProgress *mem;

    mem = (GameProgress *)NuMemBlkAlloc(DAT_006517cc);
    if (mem != NULL) {
        mem = GameProgressInit(mem);
        mem->next = NULL;
        mem->prev = NULL;
        mem->Task = task;
        mem->Type = 0;
        mem->Order = (short)(task->GameCriticalProgress & 0xff);
        mem->next = NULL;
        mem->prev = CriticalProgressList.tail;
        if (CriticalProgressList.tail != NULL) {
            CriticalProgressList.tail->next = mem;
        }
        CriticalProgressList.tail = mem;
        if (CriticalProgressList.head == NULL) {
            CriticalProgressList.head = mem;
        }
        CriticalProgressList.m_count++;
    }
}

/* The pad rumble call (empty on PC, folded into 0x5af030). */
#define PadRumbleHit ((void (*)(NUPAD *, float, int, float, int))NuEmptyFolded)

/* What a destroyed shootable does: hides its objects and shows the replacements, plays its
 * sound and effects, hurts the player (contact damage), sends its message, blasts what is
 * in range, drops pickups, spawns critters, then grows its puzzle or ends. */
// FUNCTION: BIONICLE 0x4791d0
void LevelManager::TriggerShootable(SHOOTABLE *Shootable, TargetInfo *Agressor) {
    int i;
    DYNAMICPICKUPINIT InitPickups;
    EditorObject *Obj;
    RigidBody *Body;
    SHOOTABLEINIT *Init;
    VuVec *Pos;
    VuVec ReflectionPos;

    ShootableSetManualDraw(Shootable, 0);
    Shootable->Triggered = 1;
    if (Shootable->RespawnGoldPuzzle != NULL && !Shootable->RespawnGoldPuzzle->PuzzleSegment->Completed) {
        Shootable->RespawnTime = Game.LevelTime + Game.ShootableRespawnTime;
    }
    if (Shootable->RebuildCutscene != NULL) {
        if (Shootable->StopByPuzzle == NULL || (!Shootable->StopByPuzzle->PuzzleSegment->Completed && DAT_00652cbc->CanGoGold == 0)) {
            Init = Shootable->Init;
            Shootable->ReadyToGrow = 0;
            Shootable->Grown = 0;
            Shootable->SpawnTimer = (Init->RandomTimeMax - Init->RandomTimeMin) * NuRandFloat() + Init->RandomTimeMin;
        }
        if (Shootable->StopByPuzzle == NULL) {
            Shootable->Target.Mtx->m[3][1] = Shootable->Target.Mtx->m[3][1] - Shootable->Target.RadiusYScale * Shootable->Target.Radius;
            Shootable->Target.Radius = Shootable->Target.Radius * 0.1f;
        }
    }
    if (Shootable->Target.SniperTarget) {
        if (TheProfile.ToolTips[44] != 0) {
            TheProfile.ToolTips[44] = 0;
        }
        if (TheProfile.ToolTips[45] != 0) {
            TheProfile.ToolTips[45] = 0;
        }
    }
    for (i = 0; i < Shootable->NumOriginalObj; i++) {
        Obj = Shootable->OriginalObj[i];
        if (Obj != NULL) {
            Shootable->OriginalObj[i]->SetVisibility(0);
            Shootable->OriginalObj[i]->SetCollision(0);
            Obj = Shootable->OriginalObj[i];
            if (Obj->Type == 3) {
                Body = ((Rigid *)Obj)->Body;
                if (Body->InScene) {
                    GlobalDynoScene->RemoveBody(Body);
                }
            }
        }
    }
    for (i = 0; i < Shootable->NumReplacementObj; i++) {
        Obj = Shootable->ReplacementObj[i];
        if (Obj != NULL) {
            Shootable->ReplacementObj[i]->SetVisibility(1);
            Shootable->ReplacementObj[i]->SetCollision(1);
            Obj = Shootable->ReplacementObj[i];
            if (Obj->Type == 3) {
                Body = ((Rigid *)Obj)->Body;
                if (!Body->InScene) {
                    GlobalDynoScene->AddBody(Body);
                }
            }
        }
    }
    VFX_Trigger(Shootable->Init->EffectId, (NUMTX *)Shootable);
    Pos = (VuVec *)&Shootable->Mtx.m[3][0];
    PlaySfxById(Shootable->Init->DetonateSFXId, (NUVEC *)Pos);
    if ((Shootable->Init->bits & 0x200000) != 0 && Agressor == NULL) {
        DAT_00652cbc->Hurt = 1;
        VFX_TriggerByName("PLAYER_HIT", (NUMTX *)&DAT_00652cbc->TerrMtx());
        PadRumbleHit(jpad[0], 0.05f, 0x2d, 0.05f, 0);
        DAT_00652cbc->SetHealth(DAT_00652cbc->PlayerHealth - (float)Shootable->Init->ContactDamageAmount, 0);
    }
    Init = Shootable->Init;
    if (Init->MessageMode == 1 && Init->MessageName != NULL) {
        SetAIMessage(AISYS, Init->MessageName, Init->MessageVal, NULL);
    }
    if (Shootable->Init->MessageMode == 2 && Shootable->Init->MessageName != NULL) {
        float cur;

        cur = GetAIMessage(AISYS, Shootable->Init->MessageName, NULL);
        SetAIMessage(AISYS, Shootable->Init->MessageName, cur + Shootable->Init->MessageVal, NULL);
    }
    if (Shootable->Init->DetonatePartId != -1) {
        VuVec partvec = *Pos;
        TheEffectsManager->AddPartDebris(Shootable->Init->DetonatePartId, &partvec);
        if (GetReflectionPos(partvec, ReflectionPos) != 0) {
            TheEffectsManager->AddPartDebris(Shootable->Init->DetonatePartId, &ReflectionPos);
        }
    }
    for (i = 0; i < 3; i++) {
        if (Shootable->Init->DetonateParticleId[i] != -1) {
            int key;

            key = -1;
            AddFiniteShotDebrisEffect(&key, Shootable->Init->DetonateParticleId[i], (NUVEC *)Pos, 1);
        }
    }
    if (Shootable->Init->BlastRadius > 0.0f) {
        VuVec dv;
        TargetInfo **TargetList;
        TargetInfo *Target;
        int NumTargets;

        TargetList = TheTargetManager->Targets[1 - TheTargetManager->CurrentTargetList];
        NumTargets = TheTargetManager->NumTargets[1 - TheTargetManager->CurrentTargetList];
        for (i = 0; i < NumTargets; i++) {
            Target = TargetList[i];
            float dist;

            dist = VuVecDistSqr(Pos, (VuVec *)&Target->Mtx->m[3][0], &dv);
            if (dist < Shootable->Init->BlastRadius * Shootable->Init->BlastRadius) {
                VuVec Impulse = SubFwd(*(VuVec *)&Target->Mtx->m[3][0], *Pos);

                float Scale;
                int Flags;

                NuVecNorm((NUVEC *)&Impulse, (NUVEC *)&Impulse);
                Impulse.w = 1.0f;
                Scale = (float)Shootable->Init->BlastDamage;
                Impulse.x = Impulse.x * Scale;
                Impulse.y = Impulse.y * Scale;
                Impulse.z = Impulse.z * Scale;
                Flags = DamageGetSourceFlags(Agressor);
                if (Target->DamageFn != NULL) {
                    Target->DamageFn(Target, Shootable->Init->BlastDamage, Flags, -1, Agressor, 0, &Impulse);
                }
            }
        }
    }
    if (Shootable->RebuildCutscene == NULL || Shootable->RebuildCutsceneBank != NULL) {
        memset(&InitPickups, 0, sizeof(InitPickups));
        InitPickups.Mtx = Shootable->Target.Mtx;
        InitPickups.ImpScaleXZMin = 2.0f;
        InitPickups.ImpScaleXZMax = 4.0f;
        InitPickups.ImpScaleYMin = 3.0f;
        InitPickups.ImpScaleYMax = 5.0f;
        if (Shootable->Init->MinLegoPickups != 0) {
            InitPickups.NumRandomLego = RandomInt(Shootable->Init->MinLegoPickups, Shootable->Init->MaxLegoPickups);
        }
        InitPickups.Radius = Shootable->Target.Radius;
        InitPickups.RadiusYScale = Shootable->Target.RadiusYScale;
        InitPickups.BaseTime = DAT_00604a74;
        InitPickups.InstantCollect = 0;
        if (Shootable->Init->LegoMaskPickup != 0) {
            InitPickups.MaskType = Shootable->Init->LegoMaskPickup + 99;
        }
        if (Shootable->Init->HealthPickupChance != 0.0f && NuRandFloat() < Shootable->Init->HealthPickupChance) {
            if (NuRandFloat() < DAT_00604a98) {
                InitPickups.NumGoldHealth = 1;
            } else {
                InitPickups.NumHealth = 1;
            }
        }
        InitPickups.NumZamorSpheres[0] = Shootable->Init->NumZamorspheres[0];
        InitPickups.NumZamorSpheres[1] = Shootable->Init->NumZamorspheres[1];
        InitPickups.NumZamorSpheres[2] = Shootable->Init->NumZamorspheres[2];
        if (Shootable->Init->NumCanisters[1] != 0) {
            InitPickups.CanisterType = 0x13;
        } else if (Shootable->Init->NumCanisters[0] != 0) {
            InitPickups.CanisterType = 0x12;
        }
        ThePickupManager->GenerateDynamicEllipse(&InitPickups);
    }
    if (Shootable->Init->SpawnMax > 0 && Shootable->Init->SpawnCount > 0) {
        int NumCritters;

        Init = Shootable->Init;
        NumCritters = NuRandIntRange(Init->SpawnMin, Init->SpawnMax);
        for (; NumCritters > 0; NumCritters--) {
            int id;
            char *name;
            Init = Shootable->Init;
            name = Init->SpawnCritters[NuRandInt() % (unsigned int)Init->SpawnCount];
            id = CData.GetID(name);
            VuVec pos;
            pos.x = Pos->x;
            pos.y = Pos->y;
            pos.z = Pos->z;
            pos.w = Pos->w;
            pos.x = NuRandFloatRange(-0.5f, 0.5f) + pos.x;
            pos.y = NuRandFloatRange(-0.5f, 0.5f) + pos.y;
            pos.z = NuRandFloatRange(-0.5f, 0.5f) + pos.z;
            int flags = NuRandInt();
            theCreatureManager->AddDynamicCreature(id, pos, flags & 0x10000, name, NULL, NULL, 0, 0);
        }
    }
    if (Shootable->S2CLoop && Shootable->S2CLoopCnt <= Shootable->Init->S2CLoopMax) {
        if (Shootable->Init->S2CLoopMax != 0) {
            Shootable->S2CLoopCnt++;
        }
        Shootable->ToPuzzle->BecomeShootable = Shootable;
        PlantPuzzle(Shootable);
        Shootable->Active = 0;
        return;
    }
    if (Shootable->ToPuzzle != NULL) {
        if (NuRandFloatRange(0.0f, 1.0f) < Shootable->Init->SpawnPuzzleChance) {
            Shootable->ToPuzzle->BecomeShootable = NULL;
            PlantPuzzle(Shootable);
            Shootable->Active = 0;
            return;
        }
        Shootable->ToPuzzle->Complete = 1;
        Shootable->ToPuzzle->PuzzleSegment->ICut = NULL;
    }
    Shootable->Active = 0;
}

// FUNCTION: BIONICLE 0x479a40
void LevelManager::AddProgressTask(ABILITYTRIGGER *task) {
    GameProgress *mem;

    mem = (GameProgress *)NuMemBlkAlloc(DAT_006517cc);
    if (mem != NULL) {
        mem = GameProgressInit(mem);
        mem->next = NULL;
        mem->prev = NULL;
        mem->Task = task;
        mem->Type = 1;
        mem->Order = task->Init->GameCriticalProgress;
        mem->next = NULL;
        mem->prev = CriticalProgressList.tail;
        if (CriticalProgressList.tail != NULL) {
            CriticalProgressList.tail->next = mem;
        }
        CriticalProgressList.tail = mem;
        if (CriticalProgressList.head == NULL) {
            CriticalProgressList.head = mem;
        }
        CriticalProgressList.m_count++;
    }
}

// FUNCTION: BIONICLE 0x479ac0
void LevelManager::AddProgressTask(PUZZLE *task) {
    GameProgress *mem;

    mem = (GameProgress *)NuMemBlkAlloc(DAT_006517cc);
    if (mem != NULL) {
        mem = GameProgressInit(mem);
        mem->next = NULL;
        mem->prev = NULL;
        mem->Task = task;
        mem->Type = 2;
        mem->Order = task->GameCriticalProgress;
        mem->next = NULL;
        mem->prev = CriticalProgressList.tail;
        if (CriticalProgressList.tail != NULL) {
            CriticalProgressList.tail->next = mem;
        }
        CriticalProgressList.tail = mem;
        if (CriticalProgressList.head == NULL) {
            CriticalProgressList.head = mem;
        }
        CriticalProgressList.m_count++;
    }
}

// FUNCTION: BIONICLE 0x4763d0
void LevelManager::ProcessAnimRotate() {
    GenWeapon *Weapon;
    VuVec Vel;

    if (DAT_00652cbc == NULL) {
        return;
    }
    Vel = *(VuVec *)DAT_00652cbc->CameraMtx.m[2];
    DAT_00651824 = DAT_00651828;
    DAT_00651828 = (float)NuAtan2D(Vel.x, Vel.z) * 0.0054931640625f;
    anim_rotate = (FRAMETIME * 180.0f - (DAT_00651828 - DAT_00651824)) + anim_rotate;
    if (anim_rotate > 360.0f) {
        anim_rotate -= 360.0f;
    }
    if (DAT_0065069c != 0) {
        if (DAT_006517f8 < 1.0f) {
            DAT_006517f8 = FRAMETIME * 20.0f + DAT_006517f8;
        } else {
            DAT_006517f8 = 1.0f;
            goto skip;
        }
    } else {
        if (DAT_006517f8 > 0.0f) {
            DAT_006517f8 -= FRAMETIME * 0.5f;
        }
    }
    if (DAT_006517f8 < 0.0f) {
        DAT_006517f8 = 0.0f;
    }
skip:
    lego_anim_rotate = DAT_006517f8 * FRAMETIME * 720.0f + lego_anim_rotate;
    if (lego_anim_rotate > 360.0f) {
        lego_anim_rotate -= 360.0f;
    }
    anim_rotate2 = FRAMETIME * 180.0f + anim_rotate2;
    if (anim_rotate2 > 360.0f) {
        anim_rotate2 -= 360.0f;
    }
    Weapon = DAT_00652cbc->Weapon[DAT_00652cbc->CurrentCharacterSlot];
    if (Weapon == NULL || (Weapon->FirePressed != 0 && Weapon->Overheated == 0)) {
        anim_reticle = 0.0f;
    } else {
        if (anim_reticle < 1.0f) {
            anim_reticle = FRAMETIME * 3.3333333f + anim_reticle;
        }
        if (anim_reticle > 1.0f) {
            anim_reticle = 1.0f;
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x478520
void LevelManager::FindShootablesForPuzzles() {
    PUZZLE *Puzzle;
    PUZZLESEGMENT *Seg;

    for (Puzzle = LEV->LevelControl.PuzzleInit; Puzzle != NULL; Puzzle = Puzzle->Next) {
        if (Puzzle->FromRef == 0) {
            Puzzle->HiddenByShootable = FindShootableByName(Puzzle->HiddenByShootableName);
            for (Seg = Puzzle->PuzzleSegment; Seg != NULL; Seg = Seg->Next) {
                if (Seg->ICut == NULL) {
                    Seg->Shootable = FindShootableByName(Seg->CutsceneName);
                }
                if (Seg->Shootable != NULL) {
                    MTX_COPY(Seg->TriggerMtx, Seg->Shootable->Mtx);
                }
                Seg->HiddenByShootable = FindShootableByName(Seg->HiddenByShootableName);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4778c0
void LevelManager::FindFinalBossPositions() {
    SPLINEHOLDER Holder;
    VuVec Dir;
    int i;
    int j;
    int Active;

    // STRING: BIONICLE 0x5d3b84
    if (!(GenSplineFind(LEV->Scene, "FinalMask", &Holder) != 0 && GenSplineGetNumPoints(&Holder, 0) == 2)) {
        Active = 0;
    } else {
        Active = 1;
    }
    FinalBossPositionsActive = Active;
    if (Active != 0) {
        for (i = 0; i < 2; i++) {
            MTX_COPY(FinalBossPositions[i], *(VuMtx *)&numtx_identity);
            GenSplineGetPoint(&Holder, 0, i, (VuVec *)&FinalBossPositions[i].m[3][0]);
        }
        for (j = 0; j < 2; j++) {
            Dir.x = FinalBossPositions[1 - j].m[3][0] - FinalBossPositions[j].m[3][0];
            Dir.z = FinalBossPositions[1 - j].m[3][2] - FinalBossPositions[j].m[3][2];
            Dir.y = FinalBossPositions[1 - j].m[3][1] - FinalBossPositions[j].m[3][1];
            NuVecNorm((NUVEC *)&FinalBossPositions[j].m[2][0], (NUVEC *)&Dir);
            FinalBossPositions[j].m[2][3] = 1.0f;
            NuVecCross((NUVEC *)&FinalBossPositions[j].m[0][0], (NUVEC *)&V010, (NUVEC *)&FinalBossPositions[j].m[2][0]);
            NuVecNorm((NUVEC *)&FinalBossPositions[j].m[0][0], (NUVEC *)&FinalBossPositions[j].m[0][0]);
            FinalBossPositions[j].m[0][3] = 1.0f;
            NuVecCross((NUVEC *)&FinalBossPositions[j].m[2][0], (NUVEC *)&FinalBossPositions[j].m[0][0], (NUVEC *)&V010);
            TidyMtx(&FinalBossPositions[j]);
        }
    }
}

// FUNCTION: BIONICLE 0x475030
void LevelManager::ShutdownShootable() {
    int i;
    int j;
    SHOOTABLE *Data;

    Data = ShootableData;
    for (i = 0; i < NumShootable; i++, Data++) {
        if (Data->Init != NULL && Data->Init->SplineName != NULL) {
            for (j = 0; j < 12; j++) {
                if (Data->RebuildCutsceneBank->icut[j] != NULL) {
                    instNuGCutSceneDestroy(Data->RebuildCutsceneBank->icut[j]);
                    Data->RebuildCutsceneBank->icut[j] = NULL;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4763a0
void LevelManager::ExitLevel(leveldata_s *Lev, int Completed) {
    ShutdownPuzzles();
    ShutdownShootable();
    Game.BurnoutIntensity = 0.0f;
    Game.BurnoutThreshold = 0.0f;
}

// FUNCTION: BIONICLE 0x476640
void GameProgressList::InsertBefore(GameProgress *link, GameProgress *at) {
    if (at != NULL) {
        link->next = at;
        link->prev = at->prev;
        if (at->prev != NULL) {
            at->prev->next = link;
        } else {
            head = link;
        }
        at->prev = link;
    } else {
        link->next = head;
        link->prev = NULL;
        if (head != NULL) {
            head->prev = link;
        }
        if (tail == NULL) {
            tail = link;
        }
        head = link;
    }
    m_count++;
}

// FUNCTION: BIONICLE 0x479b40
void LevelManager::SortProgressList() {
    GameProgress *Prog;
    GameProgress *Next;
    GameProgress *New;
    ABILITYTRIGGER *Trigger;
    int Swapped;
    char Text[128];
    GameProgressList *List;

    List = &CriticalProgressList;
    do {
        Prog = List->head;
        Swapped = 0;
        if (Prog == NULL) {
            break;
        }
        do {
            Next = Prog->next;
            if (Next != NULL && Prog->Order > Next->Order) {
                if (Prog->next != NULL) {
                    Prog->next->prev = Prog->prev;
                } else {
                    List->tail = Prog->prev;
                }
                if (Prog->prev != NULL) {
                    Prog->prev->next = Prog->next;
                } else {
                    List->head = Prog->next;
                }
                Prog->next = NULL;
                Prog->prev = NULL;
                List->m_count--;
                Prog->prev = Next;
                Prog->next = Next->next;
                if (Next->next != NULL) {
                    Next->next->prev = Prog;
                } else {
                    List->tail = Prog;
                }
                Next->next = Prog;
                List->m_count++;
                Swapped = 1;
            }
            Prog = Next;
        } while (Next != NULL);
    } while (Swapped);
    CurrentCriticalProgressTask = CriticalProgressList.head;
    for (Prog = CriticalProgressList.head; Prog != NULL; Prog = Prog->next) {
        if (Prog->Type == 1 && (Trigger = (ABILITYTRIGGER *)Prog->Task) != NULL && Trigger->HiddenByShootable != NULL &&
            *(char *)&Trigger->HiddenByShootable->Init->bits == 0) {
            New = (GameProgress *)NuMemBlkAlloc(DAT_006517cc);
            if (New != NULL) {
                New = GameProgressInit(New);
                New->next = NULL;
                New->prev = NULL;
            } else {
                New = NULL;
            }
            New->Type = 0;
            New->Task = Trigger->HiddenByShootable->Init;
            New->Order = Prog->Order;
            *(char *)&Trigger->HiddenByShootable->Init->bits = 1;
            CriticalProgressList.InsertBefore(New, Prog);
        }
    }
    for (Prog = CriticalProgressList.head; Prog != NULL; Prog = Prog->next) {
        // STRING: BIONICLE 0x5d3bc0
        sprintf(Text, "%d : %s", (int)Prog->Order,
                // STRING: BIONICLE 0x5d3bc8
                "unknown");
        switch (Prog->Type) {
        case 0:
            sprintf(Text, "%d : %s", (int)Prog->Order, ((SHOOTABLEINIT *)Prog->Task)->Name);
            break;
        case 1:
            sprintf(Text, "%d : %s", (int)Prog->Order, ((ABILITYTRIGGER *)Prog->Task)->Init->Name);
            break;
        case 2:
            sprintf(Text, "%d : %s", (int)Prog->Order, ((PUZZLE *)Prog->Task)->Name);
            break;
        }
    }
}

// FUNCTION: BIONICLE 0x4762e0
void LevelManager::CalcCanistersCollected() {
    int LevelUnlockId;
    int X;
    int Y;
    int i;

    CollCannisters = 0;
    CollBonCannisters = 0;
    PendingCanisterCol[0] = 0;
    PendingCanisterCol[1] = 0;
    LevelUnlockId = Game.LevelsAvailable->UnlockBonusId[Game.LevelsAvailable->CurrentLevelSlot];
    if (LevelUnlockId != -1) {
        Y = LevelUnlockId / 6;
        X = LevelUnlockId - Y * 6;
        for (i = 0; i < 5; i++) {
            if (TheProfile.GetRequirement(1, Y, X, i)) {
                CollCannisters++;
            }
        }
    }
    for (i = 0; i < 4; i++) {
        Y = Game.LevelMaskIds[i] / 10;
        X = Game.LevelMaskIds[i] - Y * 10;
        if (TheProfile.GetRequirement(0, Y, X, 0)) {
            CollBonCannisters++;
        }
    }
}

/* The pool's element is sizeof(GameProgress): cl's 0x10; larger where pointers are 8 bytes (docs/64bit.md step 10). */
typedef char check_GameProgress_pool_size[BH_LAYOUT32(sizeof(GameProgress) == 0x10) ? 1 : -1];

// FUNCTION: BIONICLE 0x47f310
LevelManager::LevelManager(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    int memsize;

    Type = TT_LEVELMANAGER;
    DAT_006517c0 = this;
    memsize = NuMemBlkSize(sizeof(GameProgress), 0x40, 0xf);
    Buffer->intaddr = (Buffer->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
    DAT_006517cc = NuMemBlkCreateEx(sizeof(GameProgress), 0x40, 0xf, (void *)Buffer->intaddr);
    Buffer->intaddr += memsize;
    pickup_scale.z = 4.0f;
    pickup_scale.y = 4.0f;
    pickup_scale.x = 4.0f;
    ConsoleId = -1;
    special_object_count = 0;
    pickup_rotation = 0;
    pickup_bob = 0.0f;
    Initialise(0, Buffer, BufferEnd);
}

// FUNCTION: BIONICLE 0x47f3f0
void LevelManager::Reset() {
    Initialise(1, NULL, NULL);
    pickup_rotation = 0;
    pickup_bob = 0.0f;
    CalcCanistersCollected();
}

// FUNCTION: BIONICLE 0x470920
void LevelManager::RenderContextMovement() {
    CONTEXTMOVEDATA *Data;
    int i;

    if (Game.GenFlags[0xe] != 0) {
        Data = ContextMoveData;
        for (i = 0; i < NumContextMove; i++, Data++) {
            if (Data->Active != 0) {
                DrawSpline(Data->Bounds, 0.2f, 0xff0000, 0xff0000, 1, 2, 2500.0f);
                DrawSpline(Data->PointSpline, 0.2f, 0xff8080, 0xff8080, 1, 2, 2500.0f);
                DrawSpline(Data->InterestSpline, 0.2f, 0x80ff00, 0xff80, 1, 2, 2500.0f);
                DrawSpline(Data->FrontSpline, 0.2f, 0xff, 0xff, 1, 2, 2500.0f);
                DrawSpline(Data->BackSpline, 0.2f, 0xff00, 0xff00, 1, 2, 2500.0f);
                DrawSpline(Data->CentreSpline, 0.2f, 0xffffff, 0xff00ff, 1, 2, 2500.0f);
                DrawSpline(Data->EdgeSpline, 0.2f, 0xff00ff, 0xff00ff, 1, 2);
                DrawSpline(Data->TargetSpline, 0.2f, 0xff0ff, 0xffff, 1, 2, 2500.0f);
            }
        }
    }
}

/* The other debug draw call shapes (the same empty function, folded into 0x5af030). */
#define DrawDebugScene ((void (*)(void *))NuEmptyFolded)
#define DrawDebugMtx ((void (*)(VuMtx *, float, int, int, int, float))NuEmptyFolded)
#define DrawDebugLine ((void (*)(VuVec *, VuVec *, int, int, int, float))NuEmptyFolded)
#pragma comment(linker, "/alternatename:?DebugDraw@TargetInfo@@QAEXXZ=_NuEmptyFolded")
#pragma comment(linker, "/alternatename:?DebugDraw@PUZZLESEGMENT@@QAEXXZ=_NuEmptyFolded")

/* The PS2's file-local WHATSPLINES: draw the debug scene once. */
// GLOBAL: BIONICLE 0x604b20
static int DAT_00604b20 = 1;

// FUNCTION: BIONICLE 0x4737d0
void LevelManager::RenderAbilityTrigger() {
    ABILITYTRIGGER *Trigger;
    int i;

    Trigger = AbilityTrigger;
    if (Game.GenFlags[0x1d] != 0) {
        for (i = 0; i < NumAbilityTriggers; i++, Trigger++) {
            if ((Trigger->HiddenByShootable == NULL || Trigger->HiddenByShootable->Active == 0) &&
                (Trigger->HiddenByPuzzle == NULL || Trigger->HiddenByPuzzle->Progress > Trigger->HiddenByPuzzle->NumSegments)) {
                if (Trigger->Bounds != NULL) {
                    DrawSpline(Trigger->Bounds, 0.2f, 0xff00ff, 0xffff00, 1, 2, 2500.0f);
                    if (Trigger->Type == 6 || Trigger->Type == 3) {
                        DrawDebugSphere((VuVec *)Trigger, 1.5f, 0xff00ff, 1, 2, 2500.0f);
                    }
                } else {
                    DrawDebugSphere((VuVec *)Trigger, 1.5f, 0xffffff, 1, 2, 2500.0f);
                    DrawDebugSphere((VuVec *)Trigger, 1.5f, 0xffffff, 1, 2, 2500.0f);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x479f70
void LevelManager::Render(int Param) {
    DayNight.Render();
    RenderSkydome();
    RenderContextMovement();
    RenderContextCamera();
    RenderCutsceneTriggerSplines();
    RenderAbilityTrigger();
    RenderCharDefAreas();
    RenderCheckpoints();
    RenderLevelProgress();
    RenderFaceOns3D();
    RenderHalo(m_NewHaloMtx[0], m_NewHaloAlpha[0], 0);
    RenderHaloColumn();
    RenderShootable();
    if (Game.GenFlags[0x6c] == 0) {
        RenderPuzzle();
    }
    RenderPuzzleSfx();
    RenderFootPrints();
}

// FUNCTION: BIONICLE 0x4765f0
void LevelManager::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    ProcessPuzzleSfx();
    if (Game.GenFlags[0x55] == 0) {
        AmbSfx.ProcessEvenWhenPaused();
    }
    if (Game.Field3c0 == 0 || Game.DemoPan != 0) {
        DayNight.CheckSplines();
        DayNight.Process();
    }
    ProcessCustomFade();
}

// SYNTHETIC: BIONICLE 0x47a010
// LevelManager::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x4766f0
LevelManager::~LevelManager() {
    int i;

    rtlResetDynamic();
    ShutdownPuzzles();
    if (DAT_006517c0 == this) {
        DAT_006517c0 = NULL;
    }
    Game.BurnoutIntensity = 0.0f;
    Game.PlayerTint = 0;
    for (i = 0; i < 4; i++) {
        NuMtlDestroy(DayNight.tint_mtl[i]);
    }
}

static inline void Copy3(NUVEC *d, NUVEC *s) {
    d->x = s->x;
    d->y = s->y;
    d->z = s->z;
}
static inline void Copy4(VuVec *d, VuVec *s) {
    d->x = s->x;
    d->y = s->y;
    d->z = s->z;
    d->w = s->w;
}

// FUNCTION: BIONICLE 0x476750
void LevelManager::RenderSkydome() {
    VuMtx mtx;
    VuMtx smtx;
    int i;
    int cnt;

    if (VFX_DisableLevelDrawRequested() == 0) {
        if (gui_input_blocked_65251c != 0) {
            cnt = numSkyEd;
        } else {
            cnt = numSkyObj;
        }
        NuMtxCopy((NUMTX *)&mtx, &numtx_identity);
        if (theCutSceneManager != NULL && (theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != 0)) {
            *(NUVEC *)&mtx.m[3][0] = *(NUVEC *)&theCutSceneManager->CutCamera.NuCam->mtx._30;
        } else {
            *(V128 *)&mtx.m[3][0] = *(V128 *)&DAT_00652cbc->GetPos();
        }
        NuMtxCopy((NUMTX *)&smtx, (NUMTX *)&mtx);
        smtx.m[0][0] = 1.0f;
        smtx.m[1][1] = 1.0f;
        smtx.m[2][2] = 1.0f;
        smtx.m[3][3] = 1.0f;
        for (i = 0; i < cnt; i++) {
            NuSpecialDrawAt(&skyObj[i], i < numSkyScale ? (NUMTX *)&smtx : (NUMTX *)&mtx);
        }
    }
}

// FUNCTION: BIONICLE 0x47efc0
void LevelManager::Initialise(int SoftReset, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    char rtl_file[128];
    ABILITYTRIGGER *Trig;
    int i;

    if (SoftReset == 0) {
        // STRING: BIONICLE 0x5caabc
        HubUnlockSfx = GetSfxId("Hub_head_key_unlock");
        CriticalProgressList.Clear();
        CurrentCriticalProgressTask = NULL;
        ComplexShadowsActive = 0;
        ProcessComplexShadows();
        DayNight.Init(Buffer, BufferEnd);
        if (GF(0x55) == 0) {
            AmbSfx.Init(Buffer, BufferEnd);
        }
        FindPuzzles(Buffer, BufferEnd);
        FindPuzzleCutscenes(Buffer, BufferEnd);
        FindShootable(Buffer, BufferEnd);
        FindShootablesForPuzzles();
        FindAutoPickup(Buffer, BufferEnd);
        FindLevelComplete(Buffer, BufferEnd);
        FindContextCamera(Buffer, BufferEnd);
        FindCheckpoints(Buffer, BufferEnd);
        FindFinalBossPositions();
        FindSafeExclusions(Buffer, BufferEnd);
        FindLevelProgress(Buffer, BufferEnd);
        FindCutsceneTriggerSplines(Buffer, BufferEnd);
        FindPointsOfInterest(Buffer, BufferEnd);
        FindFaceOns3D(Buffer, BufferEnd);
        FindReflectionBoxes(Buffer, BufferEnd);
        FindContextMovement(Buffer, BufferEnd);
        FindCharDefAreas(Buffer, BufferEnd);
        FindAbilityTrigger(Buffer, BufferEnd);
        FindHalo();
        FindFootPrints();
        AddShootableExtra();
        CurrentGameCriticalProgress = 1;
        SortProgressList();
        DayNight.FindSplines(Buffer, BufferEnd);
        if (GF(0x55) == 0) {
            AmbSfx.FindSplines(Buffer, BufferEnd);
        }
        rtl = NULL;
        if (rtlInitDynamic(Buffer, *BufferEnd, 8) != 0) {
            // STRING: BIONICLE 0x5d3d20
            sprintf(rtl_file, "%s/%s.rtl", LEV->Path, LEV->SceneName);
            rtl = rtlLoadSet(rtl_file, Buffer, *BufferEnd);
        }
        // STRING: BIONICLE 0x5d3d10
        sprintf(rtl_file, "%s/level.bur", LEV->Path);
        burnset = edrtlBurnoutLoad(rtl_file, Buffer, *BufferEnd);
    }
    if (ThePickupManager != NULL) {
        ThePickupManager->PickupBossMask = 0;
    }
    ConstractionCollisionActive = 0;
    lego_anim_rotate = 0.0f;
    anim_rotate = 0.0f;
    anim_rotate2 = 0.0f;
    anim_reticle = 0.0f;
    ResetContextMovement();
    CurrentContextCameraAreaId = -1;
    NextCheckContextCameraAreaId = 0;
    CurrentContextCameraArea = NULL;
    CurrentCheckpointAreaId = -1;
    NextCheckCheckpointAreaId = 0;
    CurrentCheckpointArea = NULL;
    BestCheckpointAreaId = -1;
    ResetPointsOfInterest();
    ResetShootable();
    ResetPuzzles();
    CurrentCharDefAreaId = -1;
    NextCheckCharDefAreaId = 0;
    CurrentCharDefArea = NULL;
    Trig = AbilityTrigger;
    for (i = 0; i < NumAbilityTriggers; i++, Trig++) {
        Trig->Triggered = 0;
    }
    for (i = 0; i < 64; i++) {
        FootPrints[i].active = 0;
    }
    CurrentCriticalProgressTask = CriticalProgressList.head;
    ResetCutsceneTriggerSplines();
    m_RequestCheckPointWindow = 0;
    LevelCompleteSafetyTimer = 0.0f;
    if (DAT_0064dc44 != NULL) {
        if (DAT_00651738 != NULL) {
            DAT_00651738->Activate(1);
        }
        DAT_0065173c = 1.5f;
    } else {
        if (DAT_00651738 != NULL) {
            DAT_00651738->Activate(0);
        }
        DAT_0065173c = 0.0f;
    }
    if (DAT_0064dc44 == NULL && LEV->WaitIntroCutscene != 0) {
        WaitIntroCutscene = 1;
    }
}

// FUNCTION: BIONICLE 0x47e560
void LevelManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    pickup_rotation += (int)(FRAMETIME * 32768.0f);
    vortex_pulsate = NuTrigTable[(pickup_rotation >> 1) & 0x7fff];
    pickup_bob = NuTrigTable[((pickup_rotation * 2) >> 1) & 0x7fff];
    fast_pulsate = NuTrigTable[((pickup_rotation * 3) >> 1) & 0x7fff];
    if (ProcessTimer(DebugEdgeCollisionSplineTimer) != 0) {
        DebugEdgeCollisionSpline = NULL;
    }
    if (Game.GenFlags[0x55] == 0) {
        AmbSfx.Process();
    }
    ProcessAnimRotate();
    ProcessComplexShadows();
    ProcessHaloColumn();
    ProcessActions();
    ProcessContextMovement();
    ProcessContextCamera();
    ProcessCheckpoints();
    ProcessCharDefAreas();
    ProcessPointsOfInterest();
    ProcessFaceOns3D();
    ProcessShootable();
    ProcessPuzzles(GamePad);
    ProcessNoRadarSplines();
    ProcessGUIOffSplines();
    ProcessFootPrints();
    ProcessMagnet();
    if (rtl != NULL) {
        rtlProcessLights(rtl, FRAMETIME);
    }
    if (DAT_00604b20 != 0) {
        DAT_00604b20 = 0;
        DrawDebugScene(LEV->Scene);
    }
}

/* The custom fade's GUI window, found at BeginLevel (placeholder name). */
// GLOBAL: BIONICLE 0x651738
GUIWindow *DAT_00651738;

// FUNCTION: BIONICLE 0x479d90
void LevelManager::BeginLevel(leveldata_s *Lev, VARIPTR *Buffer, VARIPTR *BufferEnd) {
    char name[32];

    // STRING: BIONICLE 0x5d3c14
    NuStrCpy(name, "maskgreen");
    if (NuSpecialFind(LEV->Scene, &special_object_handle[0], name, 1) != 0) {
        special_object_count++;
    }
    if (DAT_0064dc44 != NULL && ((FrontEnd *)DAT_0064dc44)->MainHub != 0 && Game.FrontEndEnterLocation == 2 && Game.QuitFlag3c8 == 0) {
        WaitIntroCutscene = 1;
    } else {
        WaitIntroCutscene = 0;
    }
    Game.Fog = Lev->FogAlpha;
    Game.FogColour = Lev->FogColour;
    Game.FogNearest = Lev->FogNear;
    Game.FogFarthest = Lev->FogFar;
    Game.TintScreenOverride = -1;
    Game.ForceDayNight = -1;
    Game.TintScreenNum[0] = 0;
    Game.TintScreenNum[1] = 0;
    Game.TintStrength[0] = 0;
    Game.TintStrength[1] = 0;
    Game.BurnoutIntensity = Lev->BurnoutIntensity;
    Game.BurnoutThreshold = Lev->BurnoutThreshold;
    InitSkydome();
    InitShootable();
    // STRING: BIONICLE 0x5d3c04
    Game.MemWatchStart("Edge splines");
    FindEdgeCollision(Buffer, BufferEnd);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d3bfc
    Game.MemWatchStart("Actions");
    FindActions(Buffer, BufferEnd);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d3bec
    Game.MemWatchStart("NoRadar splines");
    FindNoRadarSplines(Buffer, BufferEnd);
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5d3bdc
    Game.MemWatchStart("GuiOff splines");
    FindGUIOffSplines(Buffer, BufferEnd);
    Game.MemWatchStop();
    Reset();
    // STRING: BIONICLE 0x5d3bd0
    DAT_00651738 = theGuiMaker->FindWindow("CustomFade", 1);
    FadeOutLevelNow = 0;
    Game.GenFlags[0x91] = 0;
}

/* The PS2's locals: NewIndx holds the first search's result and NewIndx2 the next spline's.
 * The debug block has its own pair: the original spills SplineIndx + 1 into SplineIndx's slot
 * (0x477788) on paths that go on with the old value in edi, and copies the slot to itself on
 * success (0x4777a1), so nothing after reads that variable again; the second
 * CalcSplineAndIndx (0x477824) fills other variables packed into the same two slots. */
// FUNCTION: BIONICLE 0x4776d0
int LevelManager::CalcLevelProgress(VuVec *Pos, int Indx) {
    int i;
    int SubIndx;
    int SplineIndx;
    VuMtx Mtx;
    int NewIndx;
    int NewIndx2;

    if (LevelProgress.Splines != NULL && LevelProgress.Splines[0] != NULL) {
        for (i = 0; i < LevelProgress.NumExclusions; i++) {
            if (InsideSpline(LevelProgress.Exclusions[i], Pos) != 0) {
                return Indx;
            }
        }
        CalcSplineAndIndx(Indx, &SubIndx, &SplineIndx);
        NewIndx = FindBestSplineIndxForwards(LevelProgress.Splines[SplineIndx], Pos, SubIndx);
        if (NewIndx >= 0) {
            if (LevelProgress.Splines[SplineIndx] != NULL && NewIndx >= LevelProgress.Splines[SplineIndx]->NumPoints - 1 &&
                SplineIndx + 1 < LevelProgress.NumSplines) {
                NewIndx2 = FindBestSplineIndxForwards(LevelProgress.Splines[SplineIndx + 1], Pos, -1);
                if (NewIndx2 >= 0) {
                    SplineIndx++;
                    NewIndx = NewIndx2;
                }
            }
            Indx = CalcIndxFromSplineAndIndx(NewIndx, SplineIndx);
        }
        if (Game.GenFlags[0xb] != 0 && LevelProgress.Splines[0] != NULL) {
            int BackSubIndx;
            int BackSplineIndx;

            GetLevelProgressMtx(&Mtx, Indx);
            DrawDebugMtx(&Mtx, 1.0f, 0xff00, 0, 2, 2500.0f);
            DrawDebugLine((VuVec *)&Mtx.m[3][0], Pos, 0xff00, 0, 2, 2500.0f);
            CalcSplineAndIndx(Indx, &BackSubIndx, &BackSplineIndx);
            BackSubIndx -= 3;
            if (BackSubIndx < 0) {
                BackSubIndx = 0;
            }
            GetLevelProgressMtx(&Mtx, CalcIndxFromSplineAndIndx(BackSubIndx, BackSplineIndx));
            DrawDebugMtx(&Mtx, 1.0f, 0xff0000, 0, 2, 2500.0f);
            DrawDebugLine((VuVec *)&Mtx.m[3][0], Pos, 0xff0000, 0, 2, 2500.0f);
        }
        return Indx;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x475370
void LevelManager::ShootableResetDrawPos(SHOOTABLE *Data) {
    int i;
    EditorObject *Obj;
    NUVEC *Pos;

    for (i = 0; i < Data->NumOriginalObj; i++) {
        Obj = Data->OriginalObj[i];
        if (Obj != NULL) {
            Pos = Obj->GetPosition();
            VuVec DrawPos;
            DrawPos = VuVec(Pos->x, Pos->y, Pos->z);
            Obj->SetDrawPosition((NUVEC *)&DrawPos);
        }
    }
    Data->WobbleTime = 0.0f;
}

// FUNCTION: BIONICLE 0x4758e0
int LevelManager::ShootableIsGeomMine(SHOOTABLE *Shoot, Geom *Geo) {
    SpecialObj *Special;
    int i;

    if (Shoot != NULL && Geo != NULL) {
        if (Geo->Body != NULL && (Special = Geo->Body->MySpecial) != NULL) {
            for (i = 0; i < Shoot->NumOriginalObj; i++) {
                if (Shoot->OriginalObj[i] != NULL && CompareNuSpecialObj(Shoot->OriginalObj[i]->GetNuHSpecial(), &Special->Handle) != 0) {
                    return 1;
                }
            }
        }
        return 0;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x475960
void LevelManager::ShootableSetManualDraw(SHOOTABLE *Shoot, int ManualDraw) {
    int i;
    int j;
    int NumMtls;
    int Ok;

    if (ManualDraw != 0) {
        if (!Shoot->ManualDraw) {
            Shoot->ManualDraw = 1;
            for (i = 0; i < Shoot->NumOriginalObj; i++) {
                if (Shoot->OriginalObj[i] != NULL) {
                    Ok = 1;
                    NumMtls = Shoot->OriginalObj[i]->GetNumMtls();
                    for (j = 0; j < NumMtls; j++) {
                        if (Shoot->OriginalObj[i]->GetMtl(j)->attrib.lighting == 2) {
                            Ok = 0;
                        }
                    }
                    if (Ok) {
                        Shoot->OriginalObj[i]->SetVisibility(0);
                        Shoot->OriginalObj[i]->SetCollision(1);
                    }
                }
            }
        }
    } else if (Shoot->ManualDraw) {
        Shoot->ManualDraw = 0;
        for (i = 0; i < Shoot->NumOriginalObj; i++) {
            if (Shoot->OriginalObj[i] != NULL) {
                Shoot->OriginalObj[i]->SetVisibility(1);
            }
        }
    }
}

/* The default specular intensity of the manual draw lighting (placeholder name). */
// GLOBAL: BIONICLE 0x604b10
float DAT_00604b10 = 1.0f;

// FUNCTION: BIONICLE 0x475a70
void LevelManager::ShootableManualDraw(SHOOTABLE *Shoot) {
    RTLDATA rd;
    int i;

    rtlResetEx(&rd, 1);
    rd.specular_intensity = DAT_00604b10;
    rd.amb.r = 2.0f;
    rd.amb.g = 2.0f;
    rd.amb.b = 2.0f;
    rd.cols[0].r = rd.cols[0].g = rd.cols[0].b = 0.0f;
    rd.cols[1].r = rd.cols[1].g = rd.cols[1].b = 0.0f;
    rd.cols[2].r = rd.cols[2].g = rd.cols[2].b = 0.0f;
    DAT_006517c0->SetLights(&rd.cols[0], &rd.dirs[0], &rd.cols[1], &rd.dirs[1], &rd.cols[2], &rd.dirs[2], (NUVEC *)&rd.amb, &rd.specular_dir, rd.specular_intensity);
    NuSpecialForceMtl(TheEffectsManager->EffectMtl[0]);
    for (i = 0; i < Shoot->NumOriginalObj; i++) {
        if (Shoot->OriginalObj[i] != NULL && Shoot->OriginalObj[i]->GetVisibility() == 0) {
            Shoot->OriginalObj[i]->Render();
        }
    }
    NuSpecialForceMtl(NULL);
}

// FUNCTION: BIONICLE 0x477a70
void LevelManager::FindCheckpoints(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SPLINEHOLDER GenSplines[256];
    char Name2[64];
    char Name[64];
    SPLINEHOLDER TempSpline;
    NUHSPECIAL Special;
    CHECKPOINTDATA *Data;
    char *UniqueName;
    int i;
    int j;
    int Indx;

    // STRING: BIONICLE 0x5d3ba8
    NumCheckpoints = GenSplineFindAllBeg(LEV->Scene, "Checkpoint", GenSplines, 256);
    CheckpointData = (CHECKPOINTDATA *)((Buffer->intaddr + 15) & ~15);
    Data = CheckpointData;
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr = NumCheckpoints * sizeof(CHECKPOINTDATA) + Buffer->intaddr;
    GenSplineSort(GenSplines, NumCheckpoints);
    for (i = 0; i < NumCheckpoints; i++, Data++) {
        Data->Bounds = GenerateBioSpline(&GenSplines[i], 0, 0, 0, 5.0f, Buffer, BufferEnd);
        // STRING: BIONICLE 0x5d3b9c
        sprintf(Name2, "%s_CamPan", Data->Bounds->Name);
        Data->CutPan = theCutSceneManager->FindCutSceneInst(Name2);
        if (Data->Bounds != NULL) {
            UniqueName = Data->Bounds->Name + 10;
            // STRING: BIONICLE 0x5d3b90
            sprintf(Name, "StartPos%s", UniqueName);
            if (NuSpecialFind(LEV->Scene, &Special, UniqueName, 0) != 0) {
                Data->Mtx = *(VuMtx *)NuSpecialGetMtx(&Special);
            } else if (GenSplineFind(LEV->Scene, Name, &TempSpline) != 0) {
                GenSplineGetDirMtx(&TempSpline, &V010, &Data->Mtx);
            } else {
                NuMtxCopy((NUMTX *)&Data->Mtx, &numtx_identity);
                VuVecAverage2((VuVec *)&Data->Mtx.m[3][0], &Data->Bounds->Min, &Data->Bounds->Max);
            }
            if (NuStrICmp(Game.DefaultStartPos, Data->Bounds->Name) == 0) {
                GenSplineGetDirMtx(&TempSpline, &V010, &LEV->StartMtx);
            }
            Indx = 0;
            for (j = 1; j < LEV->NumMaskCheckpoints; j++) {
                if (NuStrICmp(LEV->MaskCheckPointNames[j], Data->Bounds->Name) == 0) {
                    Indx = j;
                    break;
                }
            }
            Data->DefaultMask = LEV->MaskCheckpointDefault[Indx];
            Data->InitialMasks = LEV->MaskCheckpointInitial[Indx];
        }
    }
}

// FUNCTION: BIONICLE 0x478d00
void LevelManager::ResetShootable(SHOOTABLE *Data) {
    NUHSPECIAL Special;
    int i;
    char *dead;

    if (Data->Init != NULL) {
        ShootableSetManualDraw(Data, 0);
        Data->Triggered = 0;
        Data->FlashTimer = 0.0f;
        Data->Flash = 0;
        Data->Target.DebugDraw();
        Data->RespawnTime = 0.0f;
        Data->Hits = (short)Data->Init->InitialHits;
        Data->Active = Data->Init->InitialActive;
        Data->Timer = 0.0f;
        Data->ReadyToGrow = Data->Init->Grow;
        Data->Grown = 0;
        Data->Rebuilding = 0;
        Data->ReadyToGrow = 0;
        Data->Growing = 0;
        if (Data->Init->SplineName != NULL) {
            Data->SpawnTimer = -1.0f;
            Data->RebuildCutsceneBank->started = 0;
        }
        Data->Target.LegoTarget = Data->Init->LegoTarget;
        Data->Constract = 0;
        Data->Target.Shootable = Data;
        Data->Rebuilding = 0;
        Data->S2CLoop = Data->Init->S2CLoop;
        if (GF(0x7f) != 0 && Data->RespawnGoldPuzzleName != NULL) {
            Data->RespawnGoldPuzzle = DAT_006517c0->FindPuzzleByName(Data->RespawnGoldPuzzleName);
        }
        if (Data->Init->HiddenByShootableName != NULL) {
            Data->Init->HiddenByShootable = FindShootableByName(Data->Init->HiddenByShootableName);
        }
        if (Data->Init->HiddenByPuzzleName != NULL) {
            Data->Init->HiddenByPuzzle = FindPuzzleByName(Data->Init->HiddenByPuzzleName);
        }
        if (Data->Init->TargetHiddenByShootableName != NULL) {
            Data->Init->TargetHiddenByShootable = FindShootableByName(Data->Init->TargetHiddenByShootableName);
        }
        for (i = 0; i < Data->NumReplacementObj; i++) {
            if (&Data->ReplacementObj[i] != NULL && Data->ReplacementObj[i] != NULL) {
                Data->ReplacementObj[i]->SetVisibility(0);
            }
        }
        for (i = 0; i < Data->NumOriginalObj; i++) {
            if (&Data->OriginalObj[i] != NULL && Data->OriginalObj[i] != NULL) {
                Data->OriginalObj[i]->SetVisibility((bool)(Data->ReadyToGrow == 0 && Data->RebuildCutsceneBank == NULL && Data->FromPuzzle == NULL));
            }
        }
        ShootableResetDrawPos(Data);
        if (Data->Active != 0 && Data->Init->ForceFieldName != NULL) {
            /* Never read: it stands in for a dead use of the pointer in the original's source (round 64's
             * form, as in AmbSfxMgr::FindSplines). The store leaves no code, but it gives the pointer's common
             * subexpression a third use before the next call, so MSVC loads it into ecx and copies it to eax
             * (mov ecx,[eax+0xf4] at 0x478f60; cmp ecx,ebx with ebx zero; je; mov eax,ecx at 0x478f70), as the
             * original does. The PS2 lists no such local. */
            dead = Data->Init->ForceFieldName;
            if (NuSpecialFind(LEV->Scene, &Special, Data->Init->ForceFieldName, 0) != 0) {
                NuSpecialSetVisibility(&Special, 1);
            }
        }
        Data->SpecialCase = !(Data->ReadyToGrow == 0 && (Data->Init->Vulnerable & 0x7f) != 8 && Data->RebuildCutscene == NULL && (Data->ToPuzzle == NULL || Data->S2CLoop != 0));
    }
}

// FUNCTION: BIONICLE 0x478ff0
void LevelManager::ResetShootable() {
    SHOOTABLE *Data;
    SHOOTABLEINIT *Init;
    int i;

    Data = ShootableData;
    for (Init = LEV->LevelControl.ShootableInit; Init != NULL; Init = Init->Next) {
        Init->CutTriggerCount = 0;
    }
    for (i = 0; i < NumShootable; i++, Data++) {
        ResetShootable(Data);
    }
}

// FUNCTION: BIONICLE 0x4788b0
void LevelManager::RenderShootable() {
    SHOOTABLE *Data;
    int i;
    int j;
    int k;
    int Visible;
    instNUGCUTSCENE_s *icut;
    NUHSPECIAL *Special;

    Data = ShootableData;
    if (TheTargetManager == NULL) {
        return;
    }
    i = 0;
    while (i < NumShootable) {
        if (Data->Active != 0 && Data->Triggered == 0) {
            if (Data->SpecialCase != 0) {
                Visible = 1;
                if (Data->Init->HiddenByShootable != NULL && Data->Init->HiddenByShootable->Active != 0) {
                    Visible = 0;
                }
                if (Data->Init->HiddenByPuzzle != NULL && Data->Init->HiddenByPuzzle->Complete == 0) {
                    Visible = 0;
                }
                if (Data->Init->SplineName != NULL && Data->SpawnTimer != 0.0f) {
                    Visible = 0;
                }
                if ((Data->RoomId < 0 || Game.PortalRoomList[0][Data->RoomId] != 0) && Visible) {
                    if (!(Data->FromPuzzle == NULL || Data->S2CLoop != 0)) {
                        icut = Data->FromPuzzle->PuzzleSegment->InstCutScenes->RefCuts[1];
                        if (icut != NULL) {
                            RTLDATA rdB;
                            VuMtx MtxB;
                            VuVec trans;
                            Special = &icut->irigids->irigids->special;
                            for (k = 0; k < icut->cutscene->rigids->nrigids; k++, Special = (NUHSPECIAL *)((char *)Special + sizeof(*icut->irigids->irigids))) {
                                NuGCutRigidCalcMtx(&icut->cutscene->rigids->rigids[k], icut->cutscene->nframes, (NUMTX *)&MtxB);
                                trans = *(VuVec *)&Data->Mtx.m[3][0];
                                *(VuVec *)&MtxB.m[3][0] += trans;
                                if (DAT_006517c0 != NULL) {
                                    rtlResetEx(&rdB, 1);
                                    rtlApplySetScale(DAT_006517c0->rtl, &rdB, (NUVEC *)&MtxB.m[3][0], NULL, -1, 1.0f);
                                    DAT_006517c0->SetLights(&rdB.cols[0], &rdB.dirs[0], &rdB.cols[1], &rdB.dirs[1], &rdB.cols[2], &rdB.dirs[2], (NUVEC *)&rdB.amb, &rdB.specular_dir, rdB.specular_intensity);
                                }
                                NuSpecialDrawAt(Special, (NUMTX *)&MtxB);
                            }
                        }
                    } else {
                        icut = Data->RebuildCutscene;
                        if (icut != NULL && Data->Grown != 0 && Data->RebuildCutsceneBank != NULL) {
                            RTLDATA rdA;
                            VuMtx MtxA;
                            VuVec trans;
                            Special = &icut->irigids->irigids->special;
                            j = 0;
                            if (j < icut->cutscene->rigids->nrigids) {
                                do {
                                    NuMtxCopy((NUMTX *)&MtxA, (NUMTX *)&Data->RebuildCutsceneBank->EndMtx[j]);
                                    trans = *(VuVec *)&Data->Mtx.m[3][0];
                                    *(VuVec *)&MtxA.m[3][0] += trans;
                                    if (DAT_006517c0 != NULL) {
                                        rtlResetEx(&rdA, 1);
                                        rtlApplySetScale(DAT_006517c0->rtl, &rdA, (NUVEC *)&MtxA.m[3][0], NULL, -1, 1.0f);
                                        DAT_006517c0->SetLights(&rdA.cols[0], &rdA.dirs[0], &rdA.cols[1], &rdA.dirs[1], &rdA.cols[2], &rdA.dirs[2], (NUVEC *)&rdA.amb, &rdA.specular_dir, rdA.specular_intensity);
                                    }
                                    NuSpecialDrawAt(Special, (NUMTX *)&MtxA);
                                    j++;
                                    Special = (NUHSPECIAL *)((char *)Special + sizeof(*icut->irigids->irigids));
                                } while (j < icut->cutscene->rigids->nrigids);
                            }
                        }
                    }
                }
            }
            if (Data->ManualDraw != 0) {
                ShootableManualDraw(Data);
            }
        }
        i++, Data++;
    }
    
}

// FUNCTION: BIONICLE 0x479050
void LevelManager::ShootableUpdateMtx(SHOOTABLE *Data, VuVec *Position) {
    VuMtx Mtx;

    if (Position != NULL) {
        NuMtxCopy((NUMTX *)&Data->Mtx, &numtx_identity);
        *(VuVec *)&Data->Mtx.m[3][0] = *Position;
        Data->Mtx.m[3][3] = 1.0f;
    } else if (Data->NumOriginalObj != 0 && Data->OriginalObj[Data->TargetObjIndx] != NULL) {
        NuMtxCopy((NUMTX *)&Mtx, Data->OriginalObj[Data->TargetObjIndx]->GetDrawMatrix());
        NuMtxCopy((NUMTX *)&Data->Mtx, (NUMTX *)&Mtx);
    }
    if (Data->Init->UseCollRadiusVec) {
        VuVecWorldSpaceExtents(Data->Target.Min, Data->Target.Max, Data->Target.Mtx, Data->Target.RadiusVec = &Data->Init->CollRadiusVec);
        return;
    }
    Data->TargetMin = VuVec(Data->Mtx.m[3][0] - Data->Init->CollRadius, Data->Mtx.m[3][1] - Data->Init->CollRadiusYScale * Data->Init->CollRadius,
                            Data->Mtx.m[3][2] - Data->Init->CollRadius);
    Data->TargetMax = VuVec(Data->Init->CollRadius + Data->Mtx.m[3][0], Data->Init->CollRadiusYScale * Data->Init->CollRadius + Data->Mtx.m[3][1],
                            Data->Init->CollRadius + Data->Mtx.m[3][2]);
}

// FUNCTION: BIONICLE 0x47b0c0
void LevelManager::ResetPuzzle(PUZZLE *puzz, int stage) {
    PUZZLESEGMENT *seg;
    PUZZLESEGMENT *endSeg;
    int completed;
    int i;
    instNUGCUTSCENE_s *icut;
    instNUGCUTRIGID *rig;

    if (stage <= 0) {
        puzz->Progress = 0xff;
        puzz->SuppressLego = 0;
    } else {
        puzz->SuppressLego = 1;
        puzz->Progress = (short)stage;
    }
    puzz->RepeatCount = puzz->RepeatCountInit;
    puzz->RepeatTimer = 0.0f;
    puzz->NumRepeats = 0;
    puzz->Complete = 0;
    completed = 0;
    if (puzz->CompletedByUnlockY >= 0) {
        completed = TheProfile.SavedPuzzle[puzz->CompletedByUnlockY][puzz->CompletedByUnlockX];
    }
    endSeg = puzz->PuzzleSegment;
    if (endSeg != NULL) {
        for (seg = endSeg->Next; seg != NULL; seg = seg->Next) {
            endSeg = seg;
        }
    }
    seg = endSeg;
    if (endSeg != NULL) {
        do {
            if (seg->Stage >= stage) {
                seg->HoldComplete = 0;
                seg->bPickupDelayComp = 0;
                seg->MagnetMode = 0;
                seg->DebugDraw();
                seg->Completed = 0;
                seg->bPickupDelayComp = 0;
                seg->FailTime = 0.0f;
                seg->WaitMessage = NULL;
                if (seg->Stage < puzz->Progress) {
                    puzz->Progress = seg->Stage;
                }
                if (seg->ICut != NULL && seg->ResetFirst) {
                    instNuGCutSceneReset(seg->ICut);
                    ResetPuzzleSegmentLocators(seg);
                }
                if (seg->ICut != NULL && seg->ResetToFrame > -1 && theCutSceneManager != NULL) {
                    theCutSceneManager->Play((CUTSCENE *)seg->ICut, NULL, 1, 0, 1, 0, NULL, -1, NULL, 0);
                    int j = 1;
                    if (seg->ResetToFrame >= 1) {
                        j = seg->ResetToFrame;
                    }
                    seg->ICut->cframe = (float)j;
                    seg->ICut->is_paused = 1;
                }
                seg->Trigger.MaxTargetRange = seg->TriggerRadius - 1.0f;
                seg->Trigger.Mtx = &seg->TriggerMtx;
                seg->Trigger.Radius = 2.0f;
                seg->Trigger.RadiusSqr = 4.0f;
                seg->Trigger.RadiusYScale = 1.0f;
                seg->Trigger.Constraction = seg;
                seg->Trigger.Lockable = 1;
                seg->Trigger.Targetable = 1;
                seg->Trigger.AbilityTarget = 1;
                seg->Trigger.LookIndirectlyAt = 1;
                if (seg->Repeat != 0) {
                    seg->Repeat = 1;
                }
                seg->CritterSpawned = 0;
            }
            seg = seg->Prev;
        } while (seg != NULL);
    }
    for (seg = endSeg; seg != NULL; seg = seg->Prev) {
        if (seg->Stage >= stage) {
            if (seg->ICut != NULL && !seg->ResetFirst) {
                instNuGCutSceneReset(seg->ICut);
                if (!puzz->FromRef) {
                    ResetPuzzleSegmentLocators(seg);
                } else {
                    if (seg->InstCutScenes->CurOwner[0] == seg) {
                        seg->InstCutScenes->CurOwner[0] = NULL;
                    }
                    if (seg->InstCutScenes->CurOwner[1] == seg) {
                        seg->InstCutScenes->CurOwner[1] = NULL;
                    }
                    if (seg->InstCutScenes->CurOwner[2] == seg) {
                        seg->InstCutScenes->CurOwner[2] = NULL;
                    }
                    if (seg->InstCutScenes->CurOwner[3] == seg) {
                        seg->InstCutScenes->CurOwner[3] = NULL;
                    }
                    if (seg->InstCutScenes->CurOwner[4] == seg) {
                        seg->InstCutScenes->CurOwner[4] = NULL;
                    }
                    if (seg->InstCutScenes->CurOwner[5] == seg) {
                        seg->InstCutScenes->CurOwner[5] = NULL;
                    }
                }
            }
            if (seg->ICut != NULL && seg->ResetToFrame > -1 && theCutSceneManager != NULL) {
                theCutSceneManager->Play((CUTSCENE *)seg->ICut, NULL, 1, 0, 1, 0, NULL, -1, NULL, 0);
                int j = 1;
                if (seg->ResetToFrame >= 1) {
                    j = seg->ResetToFrame;
                }
                seg->ICut->cframe = (float)j;
                seg->ICut->is_paused = 1;
            }
            if (seg->ICut != NULL && seg->HideEntireCutscene) {
                instNuGCutSceneDisable(seg->ICut);
            }
            if (completed != 0) {
                instNuGCutSceneJumpToEnd(seg->ICut);
                seg->Completed = 1;
                puzz->Progress = puzz->NumSegments + 1;
                puzz->Complete = 1;
                if (seg->ExplodePartName != NULL && (icut = seg->ICut) != NULL && !puzz->FromRef) {
                    for (i = 0, rig = icut->irigids->irigids; i < icut->cutscene->rigids->nrigids; i++, rig++) {
                        NuSpecialSetVisibility(&rig->special, 0);
                    }
                }
            }
        }
    }
    if (ThePickupManager != NULL) {
        for (seg = endSeg; seg != NULL; seg = seg->Prev) {
            if (seg->CanisterHiddenId != -1) {
                ThePickupManager->SetStaticPickupHidden(seg->CanisterHiddenId, !seg->Completed);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x47b550
void LevelManager::FindPuzzles(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    PUZZLE *puzz;
    PUZZLE *Found;
    PUZZLESEGMENT *seg;
    SPLINEHOLDER Spline;
    char *Name;

    for (puzz = LEV->LevelControl.PuzzleInit; puzz != NULL; puzz = puzz->Next) {
        Name = puzz->HiddenByPuzzleName;
        Found = LEV->LevelControl.PuzzleInit;
        if (Name != NULL) {
            for (; Found != NULL; Found = Found->Next) {
                if (NuStrICmp(Name, Found->Name) == 0) {
                    goto FoundPuzzle;
                }
            }
        }
        Found = NULL;
    FoundPuzzle:
        puzz->HiddenByPuzzle = Found;
        puzz->HiddenByShootable = FindShootableByName(puzz->HiddenByShootableName);
        for (seg = puzz->PuzzleSegment; seg != NULL; seg = seg->Next) {
            seg->SfxId = GetSfxId(seg->SfxName);
            seg->HiddenByShootable = FindShootableByName(seg->HiddenByShootableName);
            if (seg->ExplodePartName != NULL) {
                seg->ExplodePart = PARTLookupType(seg->ExplodePartName);
            }
            if (seg->GoldAmountRequired[0] == 0) {
                seg->GoldAmountRequired[0] = 650;
            }
            if (seg->GoldAmountsStored == 0) {
                seg->GoldAmountsStored = 1;
            }
            if (seg->SegColour < 0) {
                if (puzz->Colour >= 0) {
                    seg->SegColour = puzz->Colour;
                    seg->SegColourUpgrade = puzz->ColourUpgrade;
                    if (seg->SegColour == 7) {
                        seg->PickupDelay = 100.0f;
                        seg->bPickupDelayComp = 0;
                        seg->bPickupDelay = 1;
                    }
                } else {
                    seg->SegColourUpgrade = 0;
                    seg->SegColour = 4;
                }
            }
            if (seg->ConstractCollisionSplineName == NULL) {
                seg->ConstractCollisionSpline = NULL;
            } else if (GenSplineFind(LEV->Scene, seg->ConstractCollisionSplineName, &Spline) != 0) {
                // STRING: BIONICLE 0x5d30f8
                if (NuStrIStr(seg->ConstractCollisionSplineName, "Closed")) {
                    seg->ConstractCollisionSpline = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
                } else {
                    seg->ConstractCollisionSpline = GenerateBioSpline(&Spline, 0, 0, 0, 0.0f, Buffer, BufferEnd);
                }
            }
            if (seg->TriggerBoundsName == NULL || GenSplineFind(LEV->Scene, seg->TriggerBoundsName, &Spline) == 0) {
                seg->TriggerBounds = NULL;
            } else {
                seg->TriggerBounds = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
            }
        }
        if (puzz->GameCriticalProgress != 0) {
            AddProgressTask(puzz);
        }
    }
    // STRING: BIONICLE 0x5d3cbc
    ConstrStartSFX = GetSfxId("constr_start");
    ConstrLoopSFX = GetSfxId("constr_loop");
    // STRING: BIONICLE 0x5d3ca8
    ConstrInterruptSFX = GetSfxId("constr_interrupt");
    ConstrDestructSFX = GetSfxId("constr_destr_end");
}

/* How far from a puzzle segment its sound is requested. */
// GLOBAL: BIONICLE 0x604b40
static float puzzle_sfx_range = 30.0f;

// FUNCTION: BIONICLE 0x474d00
void LevelManager::ProcessPuzzleSfx() {
    PUZZLE *puzz;
    PUZZLESEGMENT *seg;
    float seg_range;
    VuVec range;
    VuVec v;
    VuVec p;

    for (puzz = LEV->LevelControl.PuzzleInit; puzz != NULL; puzz = puzz->Next) {
        for (seg = puzz->PuzzleSegment; seg != NULL; seg = seg->Next) {
            if (seg->ICut != NULL && seg->SfxId >= 0 && seg->Completed == 0) {
                if (seg->ICut->is_playing != 0) {
                    seg->SfxRequested = 1;
                } else if (seg->Stage == puzz->Progress || seg->Stage == puzz->Progress + 1) {
                    p = *(VuVec *)&seg->Trigger.Mtx->m[3][0];
                    range = DAT_00652cbc->GetPos() - p;
                    v = range;
                    seg_range = AbsCopy(v.x + v.z);
                    if (seg_range < puzzle_sfx_range) {
                        seg->SfxRequested = 1;
                    } else if (seg_range > puzzle_sfx_range + 20.0f) {
                        seg->SfxRequested = 0;
                    }
                } else {
                    seg->SfxRequested = 0;
                }
                if (seg->SfxRequested != 0 && puzzle_sfx_range > 0.0f) {
                    SetSfxBit_On(seg->SfxId);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x474ea0
void LevelManager::RenderPuzzleSfx() {
    PUZZLE *puzz;
    PUZZLESEGMENT *seg;
    int dy;
    int y;

    if (GF(0x58) != 0) {
        puzz = LEV->LevelControl.PuzzleInit;
        NuQFntPushPrintMode(2);
        NuQFntPushCoordinateSystem((NUQFNT_CSMODE)1);
        NuQFntSet(DAT_006524f0);
        NuQFntSetScale(DAT_006524f0, 0.8f, 0.8f);
        NuQFntSetColour(DAT_006524f0, 0x80808080);
        dy = (int)NuQFntHeight(DAT_006524f0);
        y = 20;
        for (; puzz != NULL; puzz = puzz->Next) {
            for (seg = puzz->PuzzleSegment; seg != NULL; seg = seg->Next) {
                if (seg->SfxId >= 0 && SfxBit(seg->SfxId) != 0) {
                    // STRING: BIONICLE 0x5d3a44
                    DbgPrint(20, y, 0, 0x40000000, "%s = %s", seg->CutsceneName, seg->SfxName);
                    y += dy;
                }
            }
        }
        NuQFntSetScale(DAT_006524f0, 1.0f, 1.0f);
        NuQFntPopCoordinateSystem();
        NuQFntPopPrintMode();
    }
}

/* The critical progress halo: nearer than MagnetNear it is hidden, then it fades in over
 * MagnetRange. */
// GLOBAL: BIONICLE 0x604b5c
static float MagnetNear = 12.0f;
// GLOBAL: BIONICLE 0x604b60
static float MagnetRange = 20.0f;

// FUNCTION: BIONICLE 0x477d10
void LevelManager::ProcessMagnet() {
    float Dist;

    if (CurrentCriticalProgressHaloTransition > 0.0f) {
        CurrentCriticalProgressHaloTransition -= FRAMETIME;
    }
    VuVec Diff = CurrentCriticalProgressPos - DAT_00652cbc->GetPos();
    Diff.y = 0.0f;
    {
        // GLOBAL: BIONICLE 0x65182c
        static float InvRange = 1.0f / MagnetRange;

        VU_MAGNITUDE(Diff, Dist)
        if (Dist < MagnetNear) {
            CurrentCriticalProgressHaloAlpha = 0.0f;
        } else if (Dist > MagnetNear + MagnetRange) {
            CurrentCriticalProgressHaloAlpha = 1.0f;
        } else {
            CurrentCriticalProgressHaloAlpha = (Dist - MagnetNear) * InvRange;
        }
    }
    CurrentCriticalProgressSuppressed = 0;
    if (CurrentCriticalProgressSet == 0) {
        VuVec Pos;

        Pos.x = 0.0f;
        Pos.y = -10000.0f;
        Pos.z = 0.0f;
        Pos.w = 1.0f;
        SetCurrentProgressPos(&Pos);
        CurrentCriticalProgressSuppressed = 0;
    }
    CurrentCriticalProgressSet = 0;
}

// FUNCTION: BIONICLE 0x474710
void LevelManager::RenderHalo(VuMtx &HaloMtx, float HaloAlpha, int HaloIndx) {
    VuMtx TempMtx;
    float Scale;

    if ((theCutSceneManager == NULL || !CinematicInProgress(theCutSceneManager)) && HaloAlpha > 0.0f) {
        if (NuSpecialExistsFn(&m_NewHaloObj[HaloIndx][0]) != 0 && NuSpecialExistsFn(&m_NewHaloObj[HaloIndx][1]) != 0) {
            NuMtxCopy((NUMTX *)&TempMtx, (NUMTX *)&HaloMtx);
            TempMtx.m[2][0] = DAT_00652cbc->UseCamMtx.m[3][0] - HaloMtx.m[3][0];
            TempMtx.m[2][1] = DAT_00652cbc->UseCamMtx.m[3][1] - HaloMtx.m[3][1];
            TempMtx.m[2][2] = DAT_00652cbc->UseCamMtx.m[3][2] - HaloMtx.m[3][2];
            NuVecNorm((NUVEC *)TempMtx.m[2], (NUVEC *)TempMtx.m[2]);
            TempMtx.m[2][3] = 1.0f;
            NuVecCross((NUVEC *)TempMtx.m[0], (NUVEC *)DAT_00652cbc->UseCamMtx.m[1], (NUVEC *)TempMtx.m[2]);
            NuVecNorm((NUVEC *)TempMtx.m[0], (NUVEC *)TempMtx.m[0]);
            TempMtx.m[0][3] = 1.0f;
            NuVecCross((NUVEC *)TempMtx.m[1], (NUVEC *)TempMtx.m[2], (NUVEC *)TempMtx.m[0]);
            TempMtx.m[3][0] = HaloMtx.m[3][0];
            TempMtx.m[3][1] = HaloMtx.m[3][1];
            TempMtx.m[3][2] = HaloMtx.m[3][2];
            if (Game.OverrideHaloScale != 0) {
                m_NewHaloScaleX[HaloIndx] = Game.OverrideHaloScaleX;
                m_NewHaloScaleY[HaloIndx] = Game.OverrideHaloScaleY;
            }
            Scale = m_NewHaloScaleX[HaloIndx] * 3.0f;
            TempMtx.m[0][3] = 0.0f;
            TempMtx.m[1][3] = 0.0f;
            TempMtx.m[2][3] = 0.0f;
            TempMtx.m[3][3] = 1.0f;
            TempMtx.m[0][0] *= Scale;
            TempMtx.m[0][1] *= Scale;
            TempMtx.m[0][2] *= Scale;
            Scale = m_NewHaloScaleY[HaloIndx] * 3.0f;
            TempMtx.m[1][0] *= Scale;
            TempMtx.m[1][1] *= Scale;
            TempMtx.m[1][2] *= Scale;
            NuMtxCopy((NUMTX *)&HaloMtx, (NUMTX *)&TempMtx);
            NuSpecialForceMtl(NULL);
            NuSpecialDrawAtAlpha(&m_NewHaloObj[HaloIndx][0], (NUMTX *)&HaloMtx, HaloAlpha);
            NuSpecialDrawAtAlpha(&m_NewHaloObj[HaloIndx][1], (NUMTX *)&HaloMtx, HaloAlpha);
        }
    }
}

/* The point-of-interest visibility limits: squared distances, how steep a look still counts,
 * and the debug draw's highlighted point and radius. */
// GLOBAL: BIONICLE 0x604adc
static float PoiFarSqr = 250000.0f;
// GLOBAL: BIONICLE 0x604ae0
static float PoiNearSqr = 4.0f;
// GLOBAL: BIONICLE 0x604ae4
static int PoiDebugIndex = -1;
// GLOBAL: BIONICLE 0x604ae8
static float PoiDebugRadius = 10.0f;
// GLOBAL: BIONICLE 0x604aec
static float PoiMaxSlope = 0.25f;

// FUNCTION: BIONICLE 0x473d00
void LevelManager::ProcessPointsOfInterest() {
    POINTOFINTEREST *Poi;
    int Colour;
    int i;

    if (NumPointsOfInterest != 0) {
        Poi = &PointOfInterest[NextPointOfInterestVisCheck];
        if (Poi->Active == 0 || (DAT_006517e0 == 0 && Poi->RoomId >= 0 && Game.PortalRoomList[0][Poi->RoomId] == 0)) {
            Poi->Visible = 0;
        } else {
            VuVec Rel;
            float RelY;
            float fMagSqr;

            Rel.x = DAT_00652cbc->OldPreZoomCameraMtx.m[3][0] - Poi->Pos.x;
            Rel.y = DAT_00652cbc->OldPreZoomCameraMtx.m[3][1] - Poi->Pos.y;
            Rel.z = DAT_00652cbc->OldPreZoomCameraMtx.m[3][2] - Poi->Pos.z;
            RelY = Rel.y * Rel.y;
            fMagSqr = Rel.x * Rel.x + Rel.z * Rel.z + RelY;
            Poi->Visible = fMagSqr < PoiFarSqr && fMagSqr > PoiNearSqr;
            if (Poi->Visible != 0 && RelY / fMagSqr > PoiMaxSlope) {
                Poi->Visible = 0;
            }
            if (Poi->Visible != 0 && Poi->NoRayCast == 0) {
                VuVec Line;
                VuVec Dir;
                float fMag;

                Line.x = Poi->Pos.x - DAT_00652cbc->OldPreZoomCameraMtx.m[3][0];
                Line.y = Poi->Pos.y - DAT_00652cbc->OldPreZoomCameraMtx.m[3][1];
                Line.z = Poi->Pos.z - DAT_00652cbc->OldPreZoomCameraMtx.m[3][2];
                fMag = Line.Magnitude();
                Dir = Line * (1.0f / fMag);
                if (SceneMgr->RayCast(*(VuVec *)&DAT_00652cbc->OldPreZoomCameraMtx.m[3][0], Dir, fMag, 2, NULL) != 0) {
                    Poi->Visible = 0;
                }
            }
            if (Poi->Visible != 0 && Poi->AreaBounds != NULL && InsideSpline(Poi->AreaBounds, &DAT_00652cbc->GetPos()) == 0) {
                Poi->Visible = 0;
            }
        }
        NextPointOfInterestVisCheck++;
        if (NextPointOfInterestVisCheck >= NumPointsOfInterest) {
            NextPointOfInterestVisCheck = 0;
        }
        if (GF(0x20) != 0 && GameDebug.DrawEnabled != 0) {
            Poi = PointOfInterest;
            for (i = 0; i < NumPointsOfInterest; i++, Poi++) {
                if (Poi->Active != 0) {
                    Colour = Poi->Visible != 0 ? 0xff00 : 0xff;
                    if (i == PoiDebugIndex) {
                        Colour = 0xffffff;
                    }
                    DrawDebugSphere((VuVec *)Poi, PoiDebugRadius, Colour, 0, 2, 2500.0f);
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x475400
void LevelManager::RenderPuzzle() {
    int k;
    PUZZLE *cpuzz;
    PUZZLE *puzz;
    PUZZLESEGMENT *seg;
    instNUGCUTSCENE_s *Ref;
    instNUGCUTRIGID *rig;
    int i;
    int j;
    int CompletionId;
    NUGCUTLOCATOR *loc;
    VuMtx mtx;
    VuMtx Mtx;
    NUHSPECIAL *sp;
    int ZoneMaskIndex;
    int indx;

    if (DAT_0064dc44 != NULL) {
        NUANIMTIME atime;

        puzz = LEV->LevelControl.PuzzleInit;
        if (puzz != NULL && puzz != LEV->LevelControl.PuzzleRef) {
            do {
                if (puzz->LevelAccessId != 0) {
                    CompletionId = Game.LevelsAvailable->CompletionId[puzz->LevelAccessId];
                    if (TheProfile.GetLevelUnlocked(CompletionId) != 0 && TheProfile.LevelsCompleted[CompletionId] == 0 && (seg = puzz->PuzzleSegment) != NULL &&
                        seg->BossMaskLocIx != -1 && seg->Completed == 0) {
                        loc = &seg->ICut->cutscene->locators->locators[seg->BossMaskLocIx];
                        if (loc != NULL && loc->anim != NULL) {
                            NuAnimData2CalcTime(loc->anim, seg->ICut->eval_frame, &atime);
                            NuGCutLocatorCalcMtx(loc, seg->ICut->eval_frame, (NUMTX *)&Mtx, &atime);
                            if (DAT_0064dc44 != NULL && -1 < ((FrontEnd *)DAT_0064dc44)->MapRoom.ChosenZone) {
                                ZoneMaskIndex = Game.LevelsAvailable->LevelSetSlot[puzz->LevelAccessId];
                                indx = Game.LevelsAvailable->LevelTypeSlot[puzz->LevelAccessId] == 2;
                                sp = &((FrontEnd *)DAT_0064dc44)->MapRoom.VortexMasks[ZoneMaskIndex][indx];
                                if (indx == 0) {
                                    NuMtxPreScaleUVU0((NUMTX *)&Mtx, 3.0f);
                                } else {
                                    NuMtxPreScaleUVU0((NUMTX *)&Mtx, 3.0f);
                                }
                                if (NuSpecialExistsFn(sp) != 0) {
                                    NuSpecialDrawAt(sp, (NUMTX *)&Mtx);
                                }
                            }
                        }
                    }
                }
                puzz = puzz->Next;
            } while (puzz != NULL && puzz != LEV->LevelControl.PuzzleRef);
        }
    }
    if (GF(0x6c) == 0) {
        VuVec trans;

        for (puzz = LEV->LevelControl.PuzzleRef; puzz != NULL;) {
            if (puzz->Ref == 0) {
                puzz = puzz->Next;
            } else {
                for (i = 0; 50 > i; i++) {
                    if (!((puzz->RoomId < 0 || Game.PortalRoomList[0][puzz->RoomId] != 0) && (cpuzz = puzz->Child->child[i]) != NULL &&
                        (cpuzz->HiddenByShootable == NULL || 0 == cpuzz->HiddenByShootable->Active))) {
                        continue;
                    }
                    seg = cpuzz->PuzzleSegment;
                    while (seg != NULL) {
                        Ref = seg->InstCutScenes->RefCuts[0];
                        if (seg->ICut == Ref && Ref != NULL) {
                            rig = Ref->irigids->irigids;
                            k = 0;
                            while (k < seg->ICut->cutscene->rigids->nrigids) {
                                j = 0;
                                if (j < 50) {
                                    do {
                                        cpuzz = puzz->Child->child[j];
                                        if (cpuzz != NULL && (cpuzz->HiddenByShootable == NULL || cpuzz->HiddenByShootable->Active == 0 || cpuzz->HiddenByShootable == NULL) &&
                                            cpuzz->PuzzleSegment->InstCutScenes->RefCuts[0] == cpuzz->PuzzleSegment->ICut &&
                                            cpuzz->PuzzleSegment->bJiggying == 0) {
                                            mtx = *(VuMtx *)NuSpecialGetMtx(&rig->special);
                                            trans = puzz->Child->child[j]->Pos;
                                            mtx.m[3][0] += trans.x;
                                            mtx.m[3][1] += trans.y;
                                            mtx.m[3][2] += trans.z;
                                            NuSpecialDrawAt(&rig->special, (NUMTX *)&mtx);
                                        }
                                        j++;
                                    } while (j < 50);
                                }
                                k++, rig++;
                            }
                        }
                        seg = seg->Next;
                    }
                }
                puzz = puzz->Next;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4757c0
void LevelManager::InitShootable() {
    SHOOTABLEINIT *Init;
    SHOOTABLEINIT *edShootableInit;
    int i;

    for (Init = LEV->LevelControl.ShootableInit; Init != NULL; Init = Init->Next) {
        Init->DetonatePartId = TheEffectsManager->GetPartDebris(Init->DetonatePartName);
        for (i = 0; i < 3; i++) {
            if (Init->DetonateParticleName[i] != NULL) {
                Init->DetonateParticleId[i] = LookupDebrisEffectPage(Init->DetonateParticleName[i], 0);
            }
        }
        if (Init->DetonateSFXName != NULL) {
            Init->DetonateSFXId = GetSfxId(Init->DetonateSFXName);
        } else {
            // STRING: BIONICLE 0x5d3a64
            Init->DetonateSFXId = GetSfxId("struc_dest_small");
        }
        if (Init->CutsceneSfxName != NULL) {
            Init->CutsceneSFXId = GetSfxId(Init->CutsceneSfxName);
        } else {
            Init->CutsceneSFXId = -1;
        }
        Init->EffectId = VFX_GetByName(Init->EffectName);
    }
    for (edShootableInit = (SHOOTABLEINIT *)edShootableHelper.GetNextObject(NULL); edShootableInit != NULL;
         edShootableInit = (SHOOTABLEINIT *)edShootableHelper.GetNextObject(edShootableInit)) {
        edShootableInit->DetonatePartId = TheEffectsManager->GetPartDebris(edShootableInit->DetonatePartName);
    }
    // STRING: BIONICLE 0x5d3a54
    sniper_particle = LookupDebrisEffectPage("sniper_glint", 0);
}

// GLOBAL: BIONICLE 0x604b64
static float column_alpha = 0.6f;

// FUNCTION: BIONICLE 0x477ea0
void LevelManager::RenderHaloColumn() {
    float length;
    float alpha;
    VuVec ray;
    VuMtx TempMtx;

    if (NuSpecialExistsFn(&m_HaloLightObj) != 0) {
        NuMtxCopy((NUMTX *)&TempMtx, &numtx_identity);
        TempMtx.m[0][0] *= CurrentCriticalProgressScale;
        *(VuVec *)TempMtx.m[3] = CurrentCriticalProgressPos;
        TempMtx.m[1][1] = CurrentCriticalProgressScale * 4.0f;
        TempMtx.m[2][2] *= CurrentCriticalProgressScale;
        ray.x = 0.0f;
        ray.y = -1.0f;
        ray.z = 0.0f;
        ray.w = 1.0f;
        length = 100.0f;
        SceneMgr->RayCast(*(VuVec *)TempMtx.m[3], ray, length, 2, NULL);
        if (length != 100.0f) {
            TempMtx.m[3][1] = (25.0f - length) + TempMtx.m[3][1];
        }
        alpha = 1.0f < ((pickup_bob * 0.05f + column_alpha) * CurrentCriticalProgressHaloAlpha) * (1.0f - CurrentCriticalProgressHaloTransition) ? 1.0f : ((pickup_bob * 0.05f + column_alpha) * CurrentCriticalProgressHaloAlpha) * (1.0f - CurrentCriticalProgressHaloTransition);
        NuSpecialDrawAtAlpha(&m_HaloLightObj, (NUMTX *)&TempMtx, alpha);
        if (CurrentCriticalProgressHaloTransition > 0.0f) {
            NuMtxCopy((NUMTX *)&TempMtx, &numtx_identity);
            TempMtx.m[0][0] *= CurrentCriticalProgressScaleOld;
            *(VuVec *)TempMtx.m[3] = CurrentCriticalProgressPosOld;
            TempMtx.m[1][1] *= (CurrentCriticalProgressScaleOld * 4.0f);
            TempMtx.m[2][2] *= CurrentCriticalProgressScaleOld;
            length = 100.0f;
            SceneMgr->RayCast(*(VuVec *)TempMtx.m[3], ray, length, 2, NULL);
            if (length != 100.0f) {
                TempMtx.m[3][1] = (25.0f - length) + TempMtx.m[3][1];
            }
            alpha = 1.0f < (pickup_bob * 0.05f + column_alpha) * CurrentCriticalProgressHaloAlphaOld * CurrentCriticalProgressHaloTransition ? 1.0f : (pickup_bob * 0.05f + column_alpha) * CurrentCriticalProgressHaloAlphaOld * CurrentCriticalProgressHaloTransition;
            NuSpecialDrawAtAlpha(&m_HaloLightObj, (NUMTX *)&TempMtx, alpha);
        }
    }
}

// FUNCTION: BIONICLE 0x4712b0
void LevelManager::ProcessContextMovement() {
    CONTEXTMOVEDATA *NextCheck;
    int Valid;
    int i;

    if (NumContextMove != 0) {
        if (CurrentContextMoveArea != NULL) {
            if (CurrentContextMoveArea->Active == 0 || InsideSpline(CurrentContextMoveArea->Bounds, &DAT_00652cbc->GetPos()) == 0) {
                CurrentContextMoveAreaId = -1;
            }
        } else {
            NextCheck = &ContextMoveData[NextCheckContextMoveAreaId];
            CurrentContextMoveAreaFullyEntered = 0.0f;
            if (NextCheck->Active != 0 && InsideSpline(NextCheck->Bounds, &DAT_00652cbc->GetPos()) != 0) {
                CurrentContextMoveAreaId = NextCheckContextMoveAreaId;
            }
            NextCheckContextMoveAreaId++;
            if (NextCheckContextMoveAreaId >= NumContextMove) {
                NextCheckContextMoveAreaId = 0;
            }
        }
        if (CurrentContextMoveAreaId == -1) {
            CurrentContextMoveAreaFullyEntered = 0.0f;
            CurrentContextMoveArea = NULL;
        } else {
            CurrentContextMoveArea = &ContextMoveData[CurrentContextMoveAreaId];
        }
    }
    if (CurrentContextMoveArea != NULL && CurrentContextMoveArea->Init->WaitStartMessageName != NULL) {
        if ((int)GetAIMessage(AISYS, CurrentContextMoveArea->Init->WaitStartMessageName, CurrentContextMoveArea->WaitStartMessage) !=
            CurrentContextMoveArea->Init->WaitStartMessageVal) {
            if (CurrentContextMoveArea->Init->SetMessageName != NULL) {
                SetAIMessage(AISYS, CurrentContextMoveArea->Init->SetMessageName, 0.0f, CurrentContextMoveArea->SetMessage);
            }
            CurrentContextMoveArea = NULL;
            CurrentContextMoveAreaId = -1;
            CurrentContextMoveAreaFullyEntered = 0.0f;
        }
    }
    if (CurrentContextMoveArea == NULL) {
        return;
    }
    int Completed;
    Completed = 0;
    Valid = 1;
    if (CurrentContextMoveArea->Init->WaitEndMessageName != NULL) {
        if ((int)GetAIMessage(AISYS, CurrentContextMoveArea->Init->WaitEndMessageName, CurrentContextMoveArea->WaitEndMessage) ==
            CurrentContextMoveArea->Init->WaitEndMessageVal) {
            Completed = 1;
            CurrentContextMoveArea->ConditionsMetTimer = 1.0f;
        }
    }
    if (CurrentContextMoveArea->Type >= 0 && CurrentContextMoveArea->Type <= 1 && CurrentContextMoveArea->Init->WaitEndMessageName == NULL) {
        if (CurrentContextMoveArea->TargetShootable != NULL) {
            if (CurrentContextMoveArea->TargetShootable->Active == 0) {
                Completed = 1;
            }
        } else if (TheTargetManager->NumTargetsWithinBounds(CurrentContextMoveArea->Bounds, 1) == 0 &&
                   (CurrentContextMoveArea->TargetSpline == NULL || TheTargetManager->NumTargetsWithinBounds(CurrentContextMoveArea->TargetSpline, 1) == 0)) {
            Completed = 1;
        }
    }
    if (Completed) {
        CurrentContextMoveArea->ConditionsMetTimer = FRAMETIME + CurrentContextMoveArea->ConditionsMetTimer;
        if (CurrentContextMoveArea->ConditionsMetTimer >= 1.0f) {
            Valid = 0;
            CurrentContextMoveArea->Active = 0;
        }
    } else {
        CurrentContextMoveArea->ConditionsMetTimer = 0.0f;
    }
    if (CurrentContextMoveArea->Init->SetMessageName != NULL) {
        if (Valid != 0) {
            SetAIMessage(AISYS, CurrentContextMoveArea->Init->SetMessageName, (float)CurrentContextMoveArea->Init->SetMessageVal, CurrentContextMoveArea->SetMessage);
        } else {
            SetAIMessage(AISYS, CurrentContextMoveArea->Init->SetMessageName, 0.0f, CurrentContextMoveArea->SetMessage);
            return;
        }
    }
    if (Valid != 0 && CurrentContextMoveArea->TargetHolder != NULL && CurrentContextMoveArea->DisableTargets == 0) {
        for (i = 0; i < CurrentContextMoveArea->NumTargets; i++) {
            TheTargetManager->RegisterTarget((TargetInfo *)&((TARGETHOLDER *)CurrentContextMoveArea->TargetHolder)[i]);
            DrawDebugSphere((VuVec *)&((TARGETHOLDER *)CurrentContextMoveArea->TargetHolder)[i].Mtx0.m[3][0], 1.0f, 0xffffff, 0, 2, 2500.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x47d500
void LevelManager::ProcessPuzzles(gamepad_s *GamePad) {
    PUZZLE *puzz;
    PUZZLESEGMENT *seg;
    int CompletionId;
    VuVec origin;

    puzz = LEV->LevelControl.PuzzleInit;
    GoldPuzzleActive = 0;
    ConstractionCollisionActive = 0;
    for (; puzz != NULL && puzz != LEV->LevelControl.PuzzleRef; puzz = puzz->Next) {
        if (puzz->Complete != 0 && puzz->RepeatTime == 0.0f) {
            continue;
        }
        if (puzz->HiddenByPuzzle != NULL && puzz->HiddenByPuzzle->Progress <= puzz->HiddenByPuzzle->NumSegments) {
            continue;
        }
        if (puzz->HiddenByShootable != NULL && puzz->HiddenByShootable->Active != 0) {
            continue;
        }
        if (puzz->HiddenByUnlockY >= 0 && TheProfile.GoodieLocks[puzz->HiddenByUnlockY][puzz->HiddenByUnlockX] == 0) {
            continue;
        }
        if (puzz->HiddenByUnlockCutY >= 0 && TheProfile.SavedPuzzle[puzz->HiddenByUnlockCutY][puzz->HiddenByUnlockCutX] == 0) {
            continue;
        }
        if (puzz->LevelAccessId != 0) {
            CompletionId = Game.LevelsAvailable->CompletionId[puzz->LevelAccessId];
            if (TheProfile.GetLevelUnlocked(CompletionId) == 0 || TheProfile.LevelsCompleted[CompletionId] != 0) {
                continue;
            }
        }
        if (puzz->RepeatTimer != 0.0f) {
            puzz->RepeatTimer = puzz->RepeatTimer - FRAMETIME;
            if (puzz->RepeatTimer <= 0.0f) {
                puzz->RepeatTimer = 0.0f;
                ResetPuzzle(puzz, -1);
            }
        }
        for (seg = puzz->PuzzleSegment; seg != NULL; seg = seg->Next) {
            seg->bJiggying = 0;
            if (seg->CanisterHiddenId != -1 && theRadar != NULL) {
                theRadar->AddBlip(seg);
            }
            if (seg->Completed == 0) {
                if (seg->ICut != NULL && instNuGCutSceneIsFinished(seg->ICut) != 0) {
                    PuzzleSegmentCompleted(puzz, seg);
                } else if (seg->ICut != NULL && seg->ICut->is_playing != 0 && seg->ICut->is_paused == 0) {
                    PuzzleSegmentInProgress(puzz, seg, GamePad);
                    if (seg->SegColour == 7 && seg->Automatic == 0) {
                        GoldPuzzleActive = 1;
                    }
                } else if (seg->Stage <= puzz->Progress + (seg->HideHotSpot == 0) && (seg->HiddenByShootable == NULL || seg->HiddenByShootable->Active == 0)) {
                    PuzzleSegmentWaitingToStart(puzz, seg, GamePad);
                }
            }
        }
    }
    DAT_006517e4 = 0;
    if (ConstractionCollisionActive == 0) {
        ConstractionCollisionRadius2D = 0.0f;
    }
}

/* The PS2 lists an inline's `NUMTX &mIn` at each of ResetPuzzleSegmentLocators' three matrix copies (a
 * VuMtx assignment from an NUMTX). As an inline that copies through its destination pointer MSVC computes
 * the source first and takes the destination from the still-live segment register (mov eax,[ebx]; add
 * eax,edi; lea edi,[esi+0x60]; mov esi,eax at 0x478247); a plain struct assignment reloads the segment. */
static __forceinline void VuMtxSetNuMtx(VuMtx *d, NUMTX &mIn) {
    memcpy(d, &mIn, sizeof(NUMTX));
}

// FUNCTION: BIONICLE 0x478110
void LevelManager::ResetPuzzleSegmentLocators(PUZZLESEGMENT *seg) {
    NUGCUTLOCATORSYS *locs;
    int CritterLocator;
    CutSceneController *cutScnControl;
    VuMtx mtx;
    float avg;
    int i;
    int j;

    CritterLocator = 0;
    seg->BossMaskLocIx = -1;
    if (seg->ICut != NULL && seg->ICut->cutscene != NULL) {
        seg->TargetLocIx = -1;
        locs = seg->ICut->cutscene->locators;
        if (locs != NULL) {
            if (0 != seg->Parent->LevelAccessId) {
                for (j = 0; j < locs->nlocators; j++) {
                    // STRING: BIONICLE 0x5d3530
                    if (NuStrIStr(locs->locator_types[locs->locators[j].locator_type].name, "Boss") != NULL) {
                        seg->BossMaskLocIx = (char)j;
                    }
                }
                if (seg->BossMaskLocIx == -1) {
                    for (j = 0; j < locs->nlocators; j++) {
                        // STRING: BIONICLE 0x5c9388
                        if (NuStrIStr(locs->locator_types[locs->locators[j].locator_type].name, "puzzleTrigger") != NULL) {
                            seg->BossMaskLocIx = (char)j;
                        }
                    }
                }
            }
            for (j = 0; j < locs->nlocators; j++) {
                if (NuStrIStr(locs->locator_types[locs->locators[j].locator_type].name, "puzzleTrigger") != NULL) {
                    VuMtxSetNuMtx(&seg->TriggerMtx, locs->locators[j].mtx);
                    seg->TargetLocIx = (char)j;
                } else {
                    // STRING: BIONICLE 0x5c9440
                    if (NuStrIStr(locs->locator_types[locs->locators[j].locator_type].name, "aiQuery") != NULL) {
                        cutScnControl = theCutSceneManager->FindController(seg->ICut);
                        if (cutScnControl != NULL) {
                            VuMtxSetNuMtx(&cutScnControl->AIQueryMtx, locs->locators[j].mtx);
                            cutScnControl->AIQueryLocIx = (short)j;
                        }
                    } else {
                        // STRING: BIONICLE 0x5c937c
                        if (NuStrIStr(locs->locator_types[locs->locators[j].locator_type].name, "playerLock") != NULL) {
                            if (seg->NoMagnet == 0) {
                                VuMtxSetNuMtx(&seg->MagnetMtx, locs->locators[j].mtx);
                                seg->MagnetLocIx = (char)j;
                            }
                        } else {
                            // STRING: BIONICLE 0x5c935c
                            if (NuStrIStr(locs->locator_types[locs->locators[j].locator_type].name, "halo") != NULL) {
                                *(NUVEC *)&seg->HaloPos = *(NUVEC *)&locs->locators[j].mtx._30;
                            } else {
                                // STRING: BIONICLE 0x5d3bb8
                                if (NuStrIStr(locs->locator_types[locs->locators[j].locator_type].name, "critter") == NULL) {
                                    continue;
                                }
                                *(NUVEC *)&seg->CritterPos = *(NUVEC *)&locs->locators[j].mtx._30;
                                CritterLocator = 1;
                            }
                        }
                    }
                }
            }
        }
        if (seg->TargetLocIx < 0 && seg->ICut != NULL && seg->ICut->cutscene != NULL && seg->ICut->cutscene->rigids != NULL && seg->ICut->cutscene->rigids->nrigids != 0) {
            avg = 1.0f / (float)seg->ICut->cutscene->rigids->nrigids;
            NuMtxCopy((NUMTX *)&mtx, &numtx_identity);
            for (i = 0; i < seg->ICut->cutscene->rigids->nrigids; i++) {
                mtx.m[3][0] += seg->ICut->cutscene->rigids->rigids[i].mtx._30;
                mtx.m[3][1] += seg->ICut->cutscene->rigids->rigids[i].mtx._31;
                mtx.m[3][2] += seg->ICut->cutscene->rigids->rigids[i].mtx._32;
            }
            mtx.m[3][0] *= avg;
            mtx.m[3][1] *= avg;
            mtx.m[3][2] *= avg;
            NuMtxCopy((NUMTX *)&seg->TriggerMtx, (NUMTX *)&mtx);
        }
        if (seg->HaloPos.x == 0.0f && seg->HaloPos.y == 0.0f && seg->HaloPos.z == 0.0f) {
            Copy4(&seg->HaloPos, (VuVec *)&seg->TriggerMtx.m[3][0]);
        }
        if (CritterLocator == 0) {
            Copy4(&seg->CritterPos, &seg->HaloPos);
        }
    }
}

typedef char chk_rate[BH_LAYOUT32((int)&((instNUGCUTSCENE_s *)0)->rate == 0x98) ? 1 : -1];
/* A reference segment's cutscenes: the original carves and clears 0x28 bytes, up to CurOwner[4] (the PS2's struct),
 * and the PC reads and writes six owners, the last two past the carve: on i686 in the 8 bytes the next carve's
 * 16-byte alignment skips, on x86_64 (0x50 of 0x60) over the next cutscene instance's next and prev. The port builds
 * carve and clear the whole struct; on i686 the next carve starts where it did (docs/linux.md 1.32, docs/64bit.md 5,
 * step 13). */
#ifdef __clang__
#define REFCUTS_CARVE sizeof(PUZZLEREFCUTSCENES)
#else
#define REFCUTS_CARVE (offsetof(PUZZLEREFCUTSCENES, CurOwner) + 4 * sizeof(PUZZLESEGMENT *))
typedef char chk_refcuts[BH_LAYOUT32(REFCUTS_CARVE == 0x28) ? 1 : -1];
#endif
typedef char chk_refcuts_size[BH_LAYOUT32(sizeof(PUZZLEREFCUTSCENES) == 0x30) ? 1 : -1];

// FUNCTION: BIONICLE 0x478640
void LevelManager::FindPuzzleCutscenes(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    PUZZLE *puzz;
    PUZZLESEGMENT *seg;
    int j;
    int i;

    for (puzz = LEV->LevelControl.PuzzleInit; puzz != NULL; puzz = puzz->Next) {
        for (seg = puzz->PuzzleSegment; seg != NULL; seg = seg->Next) {
            seg->MagnetLocIx = -1;
            seg->TargetLocIx = -1;
            if (puzz->Ref == 0) {
                seg->ICut = theCutSceneManager->FindCutSceneInst(seg->CutsceneName);
            } else {
                seg->InstCutScenes = (PUZZLEREFCUTSCENES *)((Buffer->intaddr + 15) & ~15);
                Buffer->intaddr = ((Buffer->intaddr + 15) & ~15) + REFCUTS_CARVE;
                memset(seg->InstCutScenes, 0, REFCUTS_CARVE);
                seg->InstCutScenes->RefCuts[0] = theCutSceneManager->FindCutSceneInst(seg->CutsceneName);
                if (seg->InstCutScenes->RefCuts[0] == NULL && puzz->RefCutScene != NULL) {
                    puzz->PuzzleSegment->InstCutScenes->RefCuts[0] = instNuGCutSceneCreate(puzz->RefCutScene, NULL, NULL, puzz->PuzzleSegment->CutsceneName, Buffer, 0);
                    puzz->PuzzleSegment->InstCutScenes->RefCuts[0]->rate = 30.0f;
                }
                seg->ICut = seg->InstCutScenes->RefCuts[0];
            }
            if (seg->ICut != NULL) {
                instNuGCutSceneReset(seg->ICut);
                if (seg->PlayRate != 0.0f) {
                    seg->ICut->rate = seg->PlayRate;
                }
                if (puzz->Ref != 0) {
                    puzz->RefCutScene = theCutSceneManager->FindCutScene(seg->CutsceneName);
                    puzz->Ref = 1;
                    for (j = 1; j < 6; j++) {
                        seg->InstCutScenes->RefCuts[j] = instNuGCutSceneCreate(puzz->RefCutScene, NULL, NULL, seg->CutsceneName, Buffer, 0);
                        seg->InstCutScenes->RefCuts[j]->rate = seg->PlayRate;
                        seg->InstCutScenes->CurOwner[j] = NULL;
                        for (i = 0; i < puzz->RefCutScene->rigids->nrigids; i++) {
                            puzz->RefCutScene->rigids->rigids[i].flags |= 2;
                            puzz->RefCutScene->rigids->rigids[i].flags |= 4;
                        }
                    }
                    instNuGCutSceneJumpToEnd(seg->InstCutScenes->RefCuts[1]);
                }
                ResetPuzzleSegmentLocators(seg);
            } else {
                NuStrICmp(seg->CutsceneName, "dummy");
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4772c0
void LevelManager::FindContextMovement(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    TARGETHOLDER *TargetH;
    SPLINEHOLDER Spline;
    CONTEXTMOVEDATA *Data;
    int MemSize;
    VuVec *Point;
    int i;

    CONTEXTMOVEINIT *Init;
    Init = LEV->LevelControl.ContextMoveInit;
    NumContextMove = 0;
    while (Init != NULL) {
        NumContextMove++;
        Init = Init->Next;
    }
    MemSize = NumContextMove;
    Data = (CONTEXTMOVEDATA *)((Buffer->intaddr + 15) & ~15);
    ContextMoveData = Data;
    Buffer->intaddr = ((Buffer->intaddr + 15) & ~15) + MemSize * sizeof(CONTEXTMOVEDATA);
    memset(ContextMoveData, 0, MemSize * sizeof(CONTEXTMOVEDATA));
    for (Init = LEV->LevelControl.ContextMoveInit; Init != NULL; Init = Init->Next, Data++) {
        Data->Name = Init->Name;
        GenSplineFind(LEV->Scene, Init->BoundsName, &Spline);
        Data->Bounds = GenerateBioSpline(&Spline, 0, 1, 0, 2.0f, Buffer, BufferEnd);
        GenSplineFind(LEV->Scene, Init->PointName, &Spline);
        Data->PointSpline = GenerateBioSpline(&Spline, 0, 0, 0, 0.0f, Buffer, BufferEnd);
        GenSplineFind(LEV->Scene, Init->InterestName, &Spline);
        Data->InterestSpline = GenerateBioSpline(&Spline, 0, 0, 0, 0.0f, Buffer, BufferEnd);
        GenSplineFind(LEV->Scene, Init->FrontName, &Spline);
        Data->FrontSpline = GenerateBioSpline(&Spline, 0, Init->Closed, 0, 0.0f, Buffer, BufferEnd);
        GenSplineFind(LEV->Scene, Init->BackName, &Spline);
        Data->BackSpline = GenerateBioSpline(&Spline, 0, Init->Closed, 0, 0.0f, Buffer, BufferEnd);
        GenSplineFind(LEV->Scene, Init->CentreName, &Spline);
        Data->CentreSpline = GenerateBioSpline(&Spline, 0, Init->Closed, 0, 0.0f, Buffer, BufferEnd);
        GenSplineFind(LEV->Scene, Init->TargetName, &Spline);
        Data->TargetSpline = GenerateBioSpline(&Spline, 0, 1, 0, 0.0f, Buffer, BufferEnd);
        GenSplineFind(LEV->Scene, Init->EdgeName, &Spline);
        Data->EdgeSpline = GenerateCollSpline(&Spline, NULL, Buffer, BufferEnd);
        Data->TargetShootable = FindShootableByName(Init->TargetShootableName);
        Data->ForcedInterestPoint = -1;
        if (Data->Bounds != NULL && Init->PointName != NULL) {
            Data->Type = 2;
            if (Data->PointSpline == NULL) {
                Data->InitialActive = 0;
            } else {
                Data->InitialActive = Init->InitActive;
            }
        } else {
            if (Data->Bounds != NULL && Data->FrontSpline != NULL && Data->BackSpline != NULL) {
                Data->Type = 0;
                Data->InitialActive = Init->InitActive;
            }
            if (Init->CentreName != NULL) {
                Data->Type = 1;
                if (NULL == Data->CentreSpline) {
                    Data->InitialActive = 0;
                }
            }
        }
        if (NULL != Data->InterestSpline) {
            Point = Data->InterestSpline->Points + 1;
            Data->NumTargets = Data->InterestSpline->NumPoints - 1;
            TargetH = (TARGETHOLDER *)((Buffer->intaddr + 15) & ~15);
            MemSize = Data->NumTargets * sizeof(TARGETHOLDER);
            Data->TargetHolder = TargetH;
            Buffer->intaddr = ((Buffer->intaddr + 15) & ~15) + MemSize;
            memset(Data->TargetHolder, 0, MemSize);
            i = 0;
            while (i < Data->NumTargets) {
                TargetH->Radius = 1.0f;
                TargetH->RadiusSqr = 1.0f;
                TargetH->RadiusYScale = 1.0f;
                TargetH->MaxTargetRange = 160.0f;
                TargetH->NumSubTargets = 0;
                TargetH->pMax = &TargetH->Max;
                TargetH->Mtx = &TargetH->Mtx0;
                TargetH->Targetable = 1;
                TargetH->Pickup = 1;
                TargetH->ContextInterest = 1;
                TargetH->DamageFn = NULL;
                TargetH->DamageFnDataParent = NULL;
                TargetH->pMin = &TargetH->Min;
                TargetH->Min.x = Point->x - v111.x;
                TargetH->Min.y = Point->y - v111.y;
                TargetH->Min.z = Point->z - v111.z;
                TargetH->pMax->x = v111.x + Point->x;
                TargetH->pMax->y = v111.y + Point->y;
                TargetH->pMax->z = v111.z + Point->z;
                Copy4((VuVec *)&TargetH->Mtx0.m[3][0], Point);
                TargetH->Mtx0.m[3][3] = 1.0f;
                Point++;
                TargetH++;
                i++;
            }
        }
        Data->Active = Data->InitialActive;
        Data->Init = Init;
    }
}

// GLOBAL: BIONICLE 0x604b0c
// STRING: BIONICLE 0x5d3804
char *DefaultPuzzleShootableName = "Default*";

// FUNCTION: BIONICLE 0x47e9f0
void LevelManager::FindShootable(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    SHOOTABLEINIT *Init;
    SHOOTABLE *Data;
    int i;
    PUZZLE *Puzz;
    PUZZLESEGMENT *seg;
    SHOOTABLEINIT *edShootableInit;
    SHOOTABLEINIT *Cur;
    int InList;
    int j;
    int cnt;
    SHOOTABLE *Shoot;
    SHOOTABLE *UnusedShoot;
    char *Name;

    OrganisePuzzleList();
    {
    int Counts[3][2];
    Init = &DefaultPuzzleShootableInit;
    NumShootable = 0;
    ShootableCount = 0;
    S2CCount = 0;
    memset(Init, 0, sizeof(SHOOTABLEINIT));
    Init->CollRadius = 1.0f;
    Init->CollRadiusYScale = 1.0f;
    Init->WobbleScale = 1.0f;
    Init->Name = DefaultPuzzleShootableName;
    Init->Vulnerable = 0xe4007f;
    Init->NotVulnerable = 0;
    Init->InitialActive = 1;
    Init->Targetable = 1;
    Init->HealthPickupChance = 0.0f;
    Init->LegoTarget = 100;
    DefaultPuzzleShootableInit.InitialActive = 0;
    DefaultPuzzleShootableInit.RefOnly = 1;
    DefaultPuzzleShootableInit.InitialHits = 25;
    // STRING: BIONICLE 0x5d3d00
    DefaultPuzzleShootableInit.DetonatePartName = "GenericEffectA";
    DefaultPuzzleShootableInit.MinLegoPickups = 10;
    DefaultPuzzleShootableInit.MaxLegoPickups = 20;
    Init = LEV->LevelControl.ShootableInit;
    InList = 0;
    for (i = 0; i < 3; i++) {
        Counts[i][0] = 0;
        Counts[i][1] = 0;
    }
    Cur = Init;
    if (Init != NULL) {
        do {
            if (InList) {
                goto counted;
            }
            if (&DefaultPuzzleShootableInit == Init) {
                InList = 1;
            }
            Cur = Cur->Next;
        } while (Cur != NULL);
        if (InList) {
            goto counted;
        }
    }
    DefaultPuzzleShootableInit.Next = Init;
    LEV->LevelControl.ShootableInit = &DefaultPuzzleShootableInit;
counted:
    for (Init = LEV->LevelControl.ShootableInit; Init != NULL; Init = Init->Next) {
        if (!Init->RefOnly && Init->Amend == NULL) {
            if (Init->Objs[0].Name != NULL) {
                Counts[0][0] += NuSpecialFindMultiWC(LEV->Scene, NULL, NULL, Init->Objs[0].Name, 100, 0);
                cnt = NuSpecialFindMultiWC(LEV->Scene, NULL, NULL, Init->Objs[0].Name, 100, 0);
                NumShootable += cnt;
                if (Init->SpawnPuzzleName != NULL) {
                    NumShootable += cnt;
                }
            }
            if ((char)Init->bits != 0) {
                AddProgressTask(Init);
            }
        }
    }
    edShootableHelper.GetNumObjects();
    NumShootable += edShootableHelper.GetNumObjects();
    NumShootable += CountSplineGrowables();
    for (Puzz = LEV->LevelControl.PuzzleInit; Puzz != NULL; Puzz = Puzz->Next) {
        for (seg = Puzz->PuzzleSegment; seg != NULL; seg = seg->Next) {
            if (seg->BecomeShootableType != NULL) {
                NumShootable++;
                Counts[2][0]++;
            }
        }
    }
    }
    Data = (SHOOTABLE *)((Buffer->intaddr + 15) & ~15);
    ShootableData = Data;
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr += NumShootable * sizeof(SHOOTABLE);
    memset(Data, 0, NumShootable * sizeof(SHOOTABLE));
    for (Init = LEV->LevelControl.ShootableInit; Init != NULL; Init = Init->Next) {
        if (!Init->RefOnly && Init->SplineName == NULL) {
            Data = RegisterShootable(Init, Buffer, BufferEnd, Data, NULL);
        }
    }
    for (Puzz = LEV->LevelControl.PuzzleInit; Puzz != NULL; Puzz = Puzz->Next) {
        for (seg = Puzz->PuzzleSegment; seg != NULL; seg = seg->Next) {
            char *BecomeType = seg->BecomeShootableType;
            if (BecomeType != NULL) {
                for (Init = LEV->LevelControl.ShootableInit; Init != NULL; Init = Init->Next) {
                    if (NuStrICmp(Init->Name, BecomeType) == 0) {
                        seg->BecomeShootable = Data;
                        RegisterShootableSingle(Init, seg->BecomeShootableName, seg, Buffer, BufferEnd, Data, NULL);
                        Data++;
                        break;
                    }
                }
            }
        }
    }
    for (Init = LEV->LevelControl.ShootableInit; Init != NULL; Init = Init->Next) {
        if (Init->SplineName != NULL) {
            Data = FindSplineGrowables(Init->SplineName, Data, Init, Buffer, BufferEnd);
        }
    }
    edShootableInit = (SHOOTABLEINIT *)edShootableHelper.GetNextObject(NULL);
    if (edShootableInit != NULL) {
        edShootableInit->NumCombinedObjs = 0;
        do {
            for (j = 0; j < 8; j++) {
                if (NuStrLen(edShootableInit->Objs[j].Name) > 0) {
                    edShootableInit->NumCombinedObjs++;
                }
            }
            Data = RegisterShootable(edShootableInit, Buffer, BufferEnd, Data, EDSHOOTABLE_POS(edShootableInit));
            edShootableInit = (SHOOTABLEINIT *)edShootableHelper.GetNextObject(edShootableInit);
        } while (edShootableInit != NULL);
    }
    UnusedShoot = Data;
    memset(ShootableLists, 0, sizeof(ShootableLists));
    Shoot = ShootableData;
    for (i = 0; i < NumShootable; i++, Shoot++) {
        if (Shoot->Init != NULL && Shoot->Init->AiTarget) {
            ShootableLists[0].Size++;
        }
    }
    if (ShootableLists[0].Size != 0) {
        ShootableLists[0].Shootables = (SHOOTABLE **)((Buffer->intaddr + 15) & ~15);
        Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr += ShootableLists[0].Size * (int)sizeof(SHOOTABLE *);
        ShootableLists[0].Size = 0;
    }
    if (ShootableLists[1].Size != 0) {
        ShootableLists[1].Shootables = (SHOOTABLE **)((Buffer->intaddr + 15) & ~15);
        Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
        Buffer->intaddr += ShootableLists[1].Size * (int)sizeof(SHOOTABLE *);
        ShootableLists[1].Size = 0;
    }
    Shoot = ShootableData;
    for (i = 0; i < NumShootable; i++, Shoot++) {
        if (Shoot->Init != NULL && Shoot->Init->AiTarget) {
            ShootableLists[0].Shootables[ShootableLists[0].Size] = Shoot;
            ShootableLists[0].Size++;
        }
        if (Shoot->Init != NULL && (Name = Shoot->Init->SpawnPuzzleName) != NULL) {
            VuVec pos;
            *(NUVEC *)&pos = *(NUVEC *)&Shoot->Mtx.m[3][0];
            if (GF(0x6c) == 0) {
                Shoot->ToPuzzle = CreateInstPuzzleByName(Name, &pos, Shoot, Buffer, BufferEnd, UnusedShoot);
                UnusedShoot++;
            }
        }
    }
}

extern NAMEID ColourList[18];

/* NuMtxCopy as the original inlined it here (the header's `static` one is never inlined). */
static __forceinline void NuMtxCopyInl(NUMTX *dst, NUMTX *src) {
    dst->_00 = src->_00;
    dst->_01 = src->_01;
    dst->_02 = src->_02;
    dst->_03 = src->_03;
    dst->_10 = src->_10;
    dst->_11 = src->_11;
    dst->_12 = src->_12;
    dst->_13 = src->_13;
    dst->_20 = src->_20;
    dst->_21 = src->_21;
    dst->_22 = src->_22;
    dst->_23 = src->_23;
    dst->_30 = src->_30;
    dst->_31 = src->_31;
    dst->_32 = src->_32;
    dst->_33 = src->_33;
}

/* A trigger's target is carved and cleared by sizeof: cl's 0x58 (docs/64bit.md 5, step 11). */
typedef char chk_trigger_target[BH_LAYOUT32(sizeof(TargetInfo) == 0x58) ? 1 : -1];
/* FrontEnd::InitSlots (frontend.cpp) carves three FENDMEMSLOTs by sizeof, cl's 0x3c bytes. The check is here: a
 * typedef in frontend.cpp moves two loads in cl's MapRoomStuff::Initialise (docs/matching.md's header hazard). */
typedef char chk_fend_memslot[BH_LAYOUT32(sizeof(FENDMEMSLOT) == 0x14) ? 1 : -1];

// GLOBAL: BIONICLE 0x604ac8
static float AbilityTargetExtraWidth = 0.1f;

// FUNCTION: BIONICLE 0x47a020
void LevelManager::FindAbilityTrigger(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    NUHSPECIAL TempObj[1000];
    NUHSPECIAL *Obj;
    ABILITYTRIGGER *Trigger;
    char TempName[64];
    SPLINEHOLDER GenSplines[256];
    SPLINEHOLDER Spline;
    SPLINEHOLDER TempSpline;
    SPLINEHOLDER TempSplineB;
    ABILITYINIT *Init;
    ABILITYINIT *Init_stored;
    int Found;
    int NumAbilityTriggerObj;
    int Valid;
    int Num;
    VuVec *Upwards;
    VuVec TriggerPos;
    int TriggerFound;
    int NumInSpline;
    int i;
    int NumSplines;
    int j;
    int k;
    int NumPts;

    TriggerPos = *(VuVec *)&v000;
    // STRING: BIONICLE 0x5d3ca0
    AbilityParticleId[0] = LookupDebrisEffectPage("ray_red", 0);
    // STRING: BIONICLE 0x5d3c94
    AbilityParticleId[1] = LookupDebrisEffectPage("ray_blue", 0);
    // STRING: BIONICLE 0x5d3c88
    AbilityParticleId[2] = LookupDebrisEffectPage("ray_green", 0);
    // STRING: BIONICLE 0x5d3c7c
    AbilityParticleId[3] = LookupDebrisEffectPage("ray_white", 0);
    // STRING: BIONICLE 0x5d3c70
    AbilityParticleId[4] = LookupDebrisEffectPage("ray_brown", 0);
    // STRING: BIONICLE 0x5d3c64
    AbilityParticleId[5] = LookupDebrisEffectPage("ray_black", 0);
    AbilityParticleId[6] = -1;
    for (i = 0; i < 6; i++) {
        if (i == 5) {
            NumAbilityHelpPoints[5] = 0;
            AbilityHelpPoints[5] = (VuVec *)((Buffer->intaddr + 15) & ~15);
            Buffer->intaddr = ((Buffer->intaddr + 15) & ~15) + 0x80;
        } else {
            // STRING: BIONICLE 0x5d3c54
            sprintf(TempName, "HelpAbility%s", ConvertIdToName(ColourList, i));
            NumSplines = GenSplineFindAllBeg(LEV->Scene, TempName, GenSplines, 256);
            NumAbilityHelpPoints[i] = 0;
            for (j = 0; j < NumSplines; j++) {
                NumAbilityHelpPoints[i] += GenSplineGetNumPoints(&GenSplines[j], 0);
            }
            AbilityHelpPoints[i] = (VuVec *)((Buffer->intaddr + 15) & ~15);
            Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
            Buffer->intaddr += NumAbilityHelpPoints[i] * 16;
            NumAbilityHelpPoints[i] = 0;
            for (j = 0; j < NumSplines; j++) {
                NumPts = GenSplineGetNumPoints(&GenSplines[j], 0);
                for (k = 0; k < NumPts; k++) {
                    GenSplineGetPoint(&GenSplines[j], 0, k, &AbilityHelpPoints[i][NumAbilityHelpPoints[i]]);
                    *(int *)&AbilityHelpPoints[i][NumAbilityHelpPoints[i]][3] = NuPortalWhichRoom(LEV->Scene, (NUVEC *)&AbilityHelpPoints[i][NumAbilityHelpPoints[i]]);
                    NumAbilityHelpPoints[i]++;
                }
            }
        }
    }
    // STRING: BIONICLE 0x5d3c4c
    NumAbilityTriggerObj = NuSpecialFindMulti(LEV->Scene, TempObj, "Ability", 1000, 0);
    // STRING: BIONICLE 0x5d3c3c
    NumInSpline = GenSplineFindAllBeg(LEV->Scene, "EnterAbility", GenSplines, 256);
    NumAbilityTriggers = NumAbilityTriggers + NumInSpline + NumAbilityTriggerObj;
    Trigger = (ABILITYTRIGGER *)((Buffer->intaddr + 15) & ~15);
    AbilityTrigger = Trigger;
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    Buffer->intaddr += NumAbilityTriggers * sizeof(ABILITYTRIGGER);
    memset(AbilityTrigger, 0, NumAbilityTriggers * sizeof(ABILITYTRIGGER));
    Num = NumAbilityTriggers;
    NumAbilityTriggers = 0;
    for (i = 0; i < Num; i++) {
        TriggerFound = 0;
        Valid = 1;
        if (i < NumAbilityTriggerObj) {
            Obj = &TempObj[i];
            Trigger->Bounds = NULL;
            *(NUMTX *)&Trigger->Mtx = *NuSpecialGetMtx(Obj);
            NuMtxPreRotateY((NUMTX *)&Trigger->Mtx, 0x8000);
            Trigger->Name = NuSpecialGetName(Obj);
            Trigger->Type = GetAbilityType(Trigger->Name);
        } else {
            Spline = GenSplines[i - NumAbilityTriggerObj];
            Trigger->Name = GenSplineGetName(&Spline);
            Trigger->Type = GetAbilityType(Trigger->Name);
            Upwards = NULL;
            Trigger->Bounds = GenerateBioSpline(&Spline, 0, 1, 0, 3.0f, Buffer, BufferEnd);
            Obj = NULL;
            // STRING: BIONICLE 0x5d3c2c
            sprintf(TempName, "AbilityDir%s", Trigger->Bounds->Name + 12);
            if (Trigger->Type != 3 && Trigger->Type != 6) {
                Upwards = (VuVec *)&v010;
            }
            if (GenSplineFind(LEV->Scene, TempName, &TempSpline) != 0) {
                GenSplineGetDirMtx(&TempSpline, Upwards, &Trigger->Mtx);
                GenSplineGetPoint(&TempSpline, 0, 2, &TriggerPos);
                if (TriggerPos.x != 0.0f || TriggerPos.y != 0.0f || TriggerPos.z != 0.0f) {
                    TriggerFound = 1;
                }
            } else {
                NuMtxCopyInl((NUMTX *)&Trigger->Mtx, &numtx_identity);
                VuVecAverage2((VuVec *)&Trigger->Mtx.m[3][0], (VuVec *)Trigger->Bounds, &Trigger->Bounds->Max);
            }
        }
        if (Trigger->Type == 3 && Obj != NULL) {
            Valid = 0;
        }
        Found = 0;
        Init_stored = NULL;
        Init = LEV->LevelControl.AbilityInit;
        if (Init != NULL) {
            do {
                if (Found) {
                    break;
                }
                Found = NuStrICmp(Trigger->Name, Init->Name) == 0;
                if (Found) {
                    Trigger->Init = Init;
                    Init_stored = Init;
                }
                Init = Init->Next;
            } while (Init != NULL);
            if (Init_stored != NULL && Init_stored->HiddenByShootableName != NULL) {
                Trigger->HiddenByShootable = FindShootableByName(Init_stored->HiddenByShootableName);
                if (Trigger->HiddenByShootable == NULL) {
                    Trigger->HiddenByPuzzle = FindPuzzleByName(Init_stored->HiddenByShootableName);
                }
            }
        }
        if (Valid) {
            if (Trigger->Init != NULL && Trigger->Init->GameCriticalProgress != 0) {
                AddProgressTask(Trigger);
            }
            Init = Trigger->Init;
            if (Init != NULL && Trigger->Type == 6 && (Init->ClimbStrafeMode == 3 || Init->ClimbStrafeMode == 4) && GenSplineFind(LEV->Scene, Init->ClimbStrafeSplineName[0], &TempSpline) != 0 && GenSplineFind(LEV->Scene, Trigger->Init->ClimbStrafeSplineName[1], &TempSplineB) != 0) {
                Trigger->ClimbStrafeSpline[0] = GenerateBioSpline(&TempSpline, 1, 0, 0, 0.0f, Buffer, BufferEnd);
                Trigger->ClimbStrafeSpline[1] = GenerateBioSpline(&TempSplineB, 1, 0, 0, 0.0f, Buffer, BufferEnd);
                if (Trigger->ClimbStrafeSpline[0] == NULL || Trigger->ClimbStrafeSpline[1] == NULL) {
                    Trigger->Init->ClimbStrafeMode = 0;
                }
            }
            if (Trigger->Type == 3) {
                Trigger->Target = (TargetInfo *)((Buffer->intaddr + 3) & ~3);
                Buffer->intaddr = ((Buffer->intaddr + 3) & ~3) + sizeof(TargetInfo);
                memset(Trigger->Target, 0, sizeof(TargetInfo));
                Trigger->Target->Radius = 1.0f;
                Trigger->Target->RadiusSqr = 1.0f;
                Trigger->Target->RadiusYScale = 1.0f;
                Trigger->Target->MaxTargetRange = 300.0f;
                Trigger->Target->NumSubTargets = 0;
                Trigger->Target->Min = NULL;
                Trigger->Target->Max = NULL;
                Trigger->Target->Mtx = &Trigger->Mtx;
                Trigger->Target->Targetable = 1;
                Trigger->Target->AbilityTarget = 1;
                Trigger->Target->AbilityJump = 1;
                Trigger->Target->NoLineSightReq = 1;
                Trigger->Target->LookIndirectlyAt = 1;
                Trigger->Target->ExtraWidth = AbilityTargetExtraWidth;
                Trigger->Target->DamageFn = NULL;
                Trigger->Target->DamageFnDataParent = Trigger;
            } else if (Trigger->Type == 6) {
                Trigger->TargetMtx = Trigger->Mtx;
                if (TriggerFound) {
                    *(VuVec *)&Trigger->TargetMtx.m[3][0] = TriggerPos;
                } else {
                    Trigger->TargetMtx.m[3][1] = Trigger->TargetMtx.m[3][1] + 1.0f;
                }
            }
            Trigger++;
            NumAbilityTriggers++;
        }
    }
    // STRING: BIONICLE 0x5d3c20
    NumAbilityExitSplines = GenSplineFindAllBeg(LEV->Scene, "ExitAbility", GenSplines, 256);
    AbilityExitSpline = (BIOSPLINE **)((Buffer->intaddr + 3) & ~3);
    Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
    Buffer->intaddr += NumAbilityExitSplines * (int)sizeof(BIOSPLINE *);
    for (i = 0; i < NumAbilityExitSplines; i++) {
        AbilityExitSpline[i] = GenerateBioSpline(&GenSplines[i], 0, 1, 0, 3.0f, Buffer, BufferEnd);
    }
}

// FUNCTION: BIONICLE 0x47a9c0
void LevelManager::PuzzleSegmentInProgress(PUZZLE *puzz, PUZZLESEGMENT *seg, gamepad_s *GamePad) {
    float elapsed;
    float FailTime;
    NUANIMTIME atime;
    NUGCUTLOCATOR *loc;
    int UseFlag;

    elapsed = instCutSceneTimeElapsed(seg->ICut);
    if (elapsed < 0.0f) {
        elapsed = 0.0f;
    }
    instNuGCutSceneSetPos(seg->ICut, (NUVEC *)&puzz->Pos);
    if (TheJiggyManager != NULL) {
        TheJiggyManager->RemoveJiggy(seg);
    }
    CurrentCriticalProgressSuppressed = 1;
    if (theRadar != NULL) {
        theRadar->AddBlip(seg);
    }
    if (DAT_006517e8 == 0) {
        if (seg->MagnetLocIx >= 0) {
            PlaySfxById(seg->SfxId, (NUVEC *)&seg->MagnetMtx.m[3][0]);
        } else {
            PlaySfxById(seg->SfxId, (NUVEC *)&seg->TriggerMtx.m[3][0]);
        }
    }
    if (seg->Automatic == 0 && seg->MagnetLocIx == -1 && elapsed < seg->HoldDuration) {
        PlaySfxById(ConstrLoopSFX, (NUVEC *)&seg->TriggerMtx.m[3][0]);
    }
    if (seg->NoMagnet == 0 && seg->MagnetLocIx >= 0 && seg->Stage <= puzz->Progress) {
        loc = &seg->ICut->cutscene->locators->locators[seg->MagnetLocIx];
        if (loc != NULL && loc->anim != NULL) {
            NuAnimData2CalcTime(loc->anim, seg->ICut->eval_frame, &atime);
            NuGCutLocatorCalcMtx(loc, seg->ICut->eval_frame, (NUMTX *)&seg->MagnetMtx, &atime);
        }
        (FPSPLAYER_CREATURE(DAT_00652cbc))->MagnetiseToPoint(&seg->MagnetMtx);
        if (seg->MagnetShake != 0) {
            Game.CameraShake = 0.1f;
        }
        loc = &seg->ICut->cutscene->locators->locators[seg->TargetLocIx];
        if (seg->LockCamera != 0 && loc != NULL) {
            NuAnimData2CalcTime(loc->anim, seg->ICut->eval_frame, &atime);
            NuGCutLocatorCalcMtx(loc, seg->ICut->eval_frame, (NUMTX *)seg->Trigger.Mtx, &atime);
            DAT_00652cbc->ForceLookAtTarget((bh_intptr_t)seg);
        }
    } else if (seg->TargetLocIx >= 0) {
        loc = &seg->ICut->cutscene->locators->locators[seg->TargetLocIx];
        if (loc != NULL && loc->anim != NULL) {
            NuAnimData2CalcTime(loc->anim, seg->ICut->eval_frame, &atime);
            if (puzz->FromRef == 0) {
                NuGCutLocatorCalcMtx(loc, seg->ICut->eval_frame, (NUMTX *)&seg->TriggerMtx, &atime);
            }
        }
        if ((seg->ConstractCollision2D != 0.0f || seg->ConstractCollisionSpline != NULL) && ConstractionCollisionActive == 0) {
            ConstractionCollisionActive = 1;
            ConstractionCollisionSpline = seg->ConstractCollisionSpline;
            ConstractionCollisionPos = (VuVec *)&seg->TriggerMtx.m[3][0];
            NewSeekLinear(&ConstractionCollisionRadius2D, seg->ConstractCollision2D, 5.0f, 5.0f);
        }
        UseFlag = 0;
        if (IsGamePadAbilityDB(GamePad, seg, 1) != 0) {
            if (seg->SegColour > 7 && DAT_00652cbc->CurrentCharacterSlot == 6) {
                UseFlag = 1;
            }
            if (DAT_00652cbc->CurrentCharacterSlot == seg->SegColour) {
                UseFlag = 1;
            }
        }
        if (seg->SegColour == 7 && (elapsed < seg->HoldDuration || seg->HoldDuration == 0.0f)) {
            UseFlag = seg->NoLockCamera == 0;
        }
        if (UseFlag != 0) {
            if (puzz->FromRef == 0) {
                DAT_00652cbc->ForceLookAtTarget((bh_intptr_t)seg);
            }
            TheDownloadManager->Toy.toyAnmBeginConstract(DAT_00652cbc->MoveState);
            DAT_00652cbc->InhibitCharacterChange = 2;
            if (seg->SegColour == 4) {
                if (TheProfile.ToolTips[22] != 0) {
                    TheProfile.ToolTips[22] = 0;
                }
                if (TheProfile.ToolTips[23] != 0) {
                    TheProfile.ToolTips[23] = 0;
                }
            }
        }
    }
    if (seg->HoldDuration != 0.0f && elapsed >= seg->HoldDuration && puzz->GameCriticalProgress != 0) {
        DAT_006517c0->FinishedProgressTask(puzz);
    }
    if (IsGamePadAbilityDB(GamePad, seg, 1) != 0 && seg->NoHoldButton == 0) {
        DAT_00652cbc->InhibitCharacterChange = 2;
    }
    if (seg->MessageMode == 7 && elapsed > seg->MessageTime) {
        SetAIMessage(AISYS, seg->MessageName, seg->MessageVal, NULL);
        seg->MessageMode = 8;
    }
    FailTime = seg->FailTime;
    if (FailTime == 0.0f) {
        if (instNuGCutSceneTotalTime(seg->ICut) * 0.5f > 0.5f) {
            FailTime = 0.5f;
        } else {
            FailTime = instNuGCutSceneTotalTime(seg->ICut) * 0.5f;
        }
    }
    if (seg->bPickupDelay != 0 && seg->bPickupDelayComp == 0 && seg->Repeat <= 1 && elapsed >= seg->PickupDelay && seg->PickupDelay != 100.0f) {
        SpawnPuzzlePickups(seg);
    }
    if (seg->HoldComplete == 0 || seg->SegColour != 7) {
        TheTargetManager->RegisterTarget(&seg->Trigger);
    }
    if (seg->NoHoldButton == 0 || !(elapsed >= seg->HoldDuration) || seg->HoldComplete != 0 || seg->SegColour == 7 || seg->HoldDuration == 0.0f) {
        if ((seg->Stage > puzz->Progress && elapsed > FailTime) || ((seg->NoHoldButton == 0 || !(elapsed >= seg->HoldDuration)) && seg->Automatic == 0 && IsGamePadAbilityDB(GamePad, seg, 0) != 0 && seg->SegColour != 7)) {
            theCutSceneManager->Rewind(seg->ICut);
            if (DAT_006517e8 == 0) {
                PlaySfxById(ConstrInterruptSFX, (NUVEC *)&seg->TriggerMtx.m[3][0]);
                DAT_006517e8 = 1;
            }
        }
    } else {
        if (seg->Repeat <= 1 && seg->bPickupDelay == 0 && seg->bPickupDelayComp == 0) {
            SpawnPuzzlePickups(seg);
        }
        Game.CameraShake = 0.3f;
        seg->HoldComplete = 1;
    }
    if (seg->ICut->rate < 0.0f && IsGamePadAbility(GamePad, seg, 1) != 0) {
        if (DAT_00652cbc->CurrentCharacterSlot == seg->SegColour || (DAT_00652cbc->CurrentCharacterSlot == 6 && seg->SegColour > 7)) {
            theCutSceneManager->Play((CUTSCENE *)seg->ICut, NULL, 1, 0, 0, 0, NULL, -1, NULL, 0);
            DAT_006517e8 = 0;
            PlaySfxById(ConstrStartSFX, (NUVEC *)&seg->TriggerMtx.m[3][0]);
        }
    }
}

// FUNCTION: BIONICLE 0x47c5d0
void LevelManager::PuzzleSegmentCompleted(PUZZLE *puzz, PUZZLESEGMENT *seg) {
    int i;
    int can_progress;
    int puzzle_complete;
    PUZZLESEGMENT *seg1;
    int j;

    if (seg->Automatic == 0) {
        memset(&TheProfile.ToolTips[2], 0, 8);
    }
    if (puzz->SuppressLego == 0 && ((seg->bPickupDelay != 0 && seg->PickupDelay == 100.0f && seg->Repeat <= 1) || seg->SegColour == 7 || (seg->HoldDuration == 0.0f && seg->bPickupDelay == 0))) {
        SpawnPuzzlePickups(seg);
    }
    if (seg->Stage != puzz->Progress) {
        return;
    }
    seg->Completed = 1;
    if (seg->CanisterHiddenId != -1) {
        ThePickupManager->SetStaticPickupHidden(seg->CanisterHiddenId, !seg->Completed);
    }
    if (seg->Shootable != NULL) {
        TriggerShootable(seg->Shootable, NULL);
    }
    if (puzz->BecomeShootable == NULL && seg->BecomeShootable != NULL) {
        if (seg->BecomeShootable->Triggered == 0) {
            seg->BecomeShootable->Active = 1;
        }
        ShootableUpdateMtx(seg->BecomeShootable, NULL);
        if (puzz->FromRef != 0) {
            *(VuVec *)&seg->BecomeShootable->Mtx.m[3][0] += puzz->Pos;
            if (puzz->MovedToRoot != 0) {
                VuVec down;
                VuVec start;
                float Tofi;
                *(VuVec *)&seg->BecomeShootable->Mtx.m[3][0] = puzz->Pos;
                Tofi = 10.0f;
                seg->BecomeShootable->Mtx.m[3][1] = puzz->RootOffset + seg->BecomeShootable->Mtx.m[3][1];
                *(V128 *)&start = *(V128 *)&seg->BecomeShootable->Mtx.m[3][0];
                down.x = 0.0f;
                down.y = -1.0f;
                down.z = 0.0f;
                down.w = 1.0f;
                SceneMgr->RayCast(start, down, Tofi, 2, NULL);
                seg->BecomeShootable->Mtx.m[3][1] = seg->BecomeShootable->Mtx.m[3][1] - Tofi;
            }
            *seg->BecomeShootable->Target.Min += puzz->Pos;
            *seg->BecomeShootable->Target.Max += puzz->Pos;
            seg->BecomeShootable->SpecialCase = 1;
            if (0 == seg->BecomeShootable->S2CLoop) {
                seg->BecomeShootable = NULL;
            }
        }
    }
    if (seg->ExplodePart != 0) {
        instNUGCUTSCENE_s *icut;
        instNUGCUTRIGID *rig;
        AddFiniteShotPART(seg->ExplodePart, (NUVEC *)&seg->TriggerMtx.m[3][0], 1);
        icut = seg->ICut;
        if (icut != NULL && puzz->FromRef == 0) {
            rig = icut->irigids->irigids;
            for (int j = 0; j < icut->cutscene->rigids->nrigids; j++) {
                NuSpecialSetVisibility(&rig->special, 0);
                rig++;
            }
        }
    }
    can_progress = 1;
    puzzle_complete = 1;
    if (seg->MessageName != NULL) {
        if (seg->MessageMode == 1 || seg->MessageMode == 5) {
            DAT_00652cbc->ResetToCheckpoint(seg->MessageName, 0);
            SetAIMessage(AISYS, seg->MessageName, seg->MessageVal, NULL);
        }
        if (seg->MessageMode == 2 || seg->MessageMode == 6) {
            SetAIMessage(AISYS, seg->MessageName, GetAIMessage(AISYS, seg->MessageName, NULL) + seg->MessageVal, NULL);
        }
    }
    if (puzz->SuppressLego == 0 && seg->SpawnMode == 1 && seg->CritterSpawned == 0 && seg->SpawnMax > 0 && seg->SpawnCount > 0) {
        int count = NuRandIntRange(seg->SpawnMin, seg->SpawnMax);
        int id;
        char *name;
        VuVec pos;
        int roty;
        if (count > 0) {
            do {
                j = NuRandInt();
                name = seg->SpawnCritters[(unsigned int)j % (unsigned int)seg->SpawnCount];
                id = CData.GetID(name);
                pos.x = seg->CritterPos.x;
                pos.y = seg->CritterPos.y;
                pos.z = seg->CritterPos.z;
                pos.w = seg->CritterPos.w;
                pos.x = NuRandFloatRange(-0.5f, 0.5f) + pos.x;
                pos.y = NuRandFloatRange(-0.5f, 0.5f) + pos.y;
                pos.z = NuRandFloatRange(-0.5f, 0.5f) + pos.z;
                roty = NuRandInt() & 0x10000;
                theCreatureManager->AddDynamicCreature(id, pos, roty, name, NULL, NULL, 0, 0);
                count--;
            } while (count != 0);
        }
        seg->CritterSpawned = 1;
    }
    seg1 = puzz->PuzzleSegment;
    if (seg1 != NULL) {
        do {
            if (seg1->Completed == 0) {
                if (seg1->Stage <= puzz->Progress) {
                    can_progress = 0;
                }
                puzzle_complete = 0;
            }
            seg1 = seg1->Next;
        } while (seg1 != NULL);
        if (can_progress == 0) {
            goto done;
        }
    }
    if (seg->Repeat != 0) {
        seg->Repeat++;
        if (seg->Repeat > 16) {
            seg->Repeat = 16;
        }
        instNuGCutSceneReset(seg->ICut);
        seg->Completed = 0;
        if (seg->SegColour == 7) {
            DAT_00652cbc->GoldMode = 0;
            DAT_00652cbc->CurrentLegoCount = -0.1f;
        }
    } else {
        if (seg->ResetToStage != 0) {
            ResetPuzzle(puzz, seg->ResetToStageNumber);
            return;
        }
        puzz->Progress++;
    }
done:
    if (puzzle_complete == 0) {
        return;
    }
    puzz->Complete = 1;
    if (puzz->CompletedByUnlockY >= 0) {
        TheProfile.SavedPuzzle[puzz->CompletedByUnlockY][puzz->CompletedByUnlockX] = 1;
    }
    if (puzz->RepeatTime != 0.0f) {
        puzz->RepeatTimer = puzz->RepeatTime;
    }
    if (puzz->RepeatCount != 0) {
        i = puzz->RepeatCount;
        j = puzz->NumRepeats;
        ResetPuzzle(puzz, -1);
        puzz->RepeatCount = i;
        puzz->NumRepeats = j + 1;
        if (seg->SegColour == 7) {
            DAT_00652cbc->GoldMode = 0;
            DAT_00652cbc->CurrentLegoCount = -0.1f;
        }
        if (puzz->RepeatCount > 0) {
            puzz->RepeatCount--;
        }
    }
    if (puzz->GameCriticalProgress != 0) {
        FinishedProgressTask(puzz);
    }
    if (puzz->BecomeShootable != NULL && puzz->BecomeShootable->S2CLoop != 0) {
        puzz->BecomeShootable->Active = 1;
        ShootableUpdateMtx(puzz->BecomeShootable, NULL);
        ResetShootable(puzz->BecomeShootable);
        ResetPuzzle(puzz, -1);
    }
    if (puzz->FromRef != 0) {
        seg->ICut = seg->InstCutScenes->RefCuts[1];
        seg->InstCutScenes->CurOwner[seg->RefPuzzleLink] = NULL;
        seg->RefPuzzleLink = 0;
    }
    
}

extern float DAT_00604a74;

// FUNCTION: BIONICLE 0x474940
void LevelManager::SpawnPuzzlePickups(PUZZLESEGMENT *seg) {
    DYNAMICPICKUPINIT InitPickups;

    memset(&InitPickups, 0, sizeof(InitPickups));
    InitPickups.ImpScaleXZMin = 2.0f;
    InitPickups.ImpScaleXZMax = 4.0f;
    InitPickups.ImpScaleYMin = 3.0f;
    InitPickups.ImpScaleYMax = 5.0f;
    InitPickups.Mtx = seg->Trigger.Mtx;
    InitPickups.NumRandomLego = RandomInt(seg->MinLegoPickups, seg->MaxLegoPickups);
    InitPickups.Radius = seg->Trigger.Radius;
    InitPickups.RadiusYScale = seg->Trigger.RadiusYScale;
    InitPickups.BaseTime = DAT_00604a74;
    InitPickups.InstantCollect = 0;
    if (seg->LegoMaskPickup != 0) {
        InitPickups.MaskType = seg->LegoMaskPickup + 99;
    }
    InitPickups.NumZamorSpheres[0] = seg->NumZamorspheres[0];
    InitPickups.NumZamorSpheres[1] = seg->NumZamorspheres[1];
    InitPickups.NumZamorSpheres[2] = seg->NumZamorspheres[2];
    if (seg->NumCanisters[1] != 0) {
        InitPickups.CanisterType = 0x13;
    } else if (seg->NumCanisters[0] != 0) {
        InitPickups.CanisterType = 0x12;
    }
    ThePickupManager->GenerateDynamicEllipse(&InitPickups);
    seg->bPickupDelayComp = 1;
    if (seg->Automatic == 0) {
        PlaySfxById(ConstrDestructSFX, (NUVEC *)&seg->TriggerMtx.m[3][0]);
    }
}

// FUNCTION: BIONICLE 0x474a60
int LevelManager::IsGamePadAbility(gamepad_s *GamePad, PUZZLESEGMENT *Seg, int RequiredState) {
    int UseFlag;

    UseFlag = GamePad->SpecialAbilityDB;
    if (Seg != NULL && Seg->MagnetLocIx != -1) {
        if (Seg->MagnetMode == 0 && DAT_00652cbc->AbilityTargetId == (bh_intptr_t)Seg && UseFlag != 0 &&
            DAT_00652cbc->CurrentCharacterSlot == Seg->SegColour) {
            MagnetFadeMode = 1;
            Seg->MagnetMode = 1;
        }
        UseFlag = 0;
        if (Seg->MagnetMode != 0) {
            if (Seg->MagnetMode < 3) {
                DAT_00652cbc->ForcedTargetId = (bh_intptr_t)Seg;
                if (DAT_00652cbc->AbilityTargetId == (bh_intptr_t)Seg) {
                    DAT_00652cbc->InhibitCharacterChange = 2;
                } else {
                    Seg->MagnetMode = 0;
                }
            }
            if (Seg->MagnetMode == 1 && (MagnetFadeVal >= 1.5f || MagnetFadeMode == 0)) {
                Seg->MagnetMode = 2;
            }
            if (Seg->MagnetMode == 2) {
                UseFlag = 1;
                Seg->MagnetMode = 3;
            }
            if (Seg->MagnetMode == 3 && (Seg->ICut == NULL || Seg->ICut->is_playing == 0)) {
                Seg->MagnetMode = 0;
            }
        }
    }
    if (RequiredState != 0) {
        return UseFlag;
    }
    return UseFlag == 0;
}

// FUNCTION: BIONICLE 0x474b90
int LevelManager::IsGamePadAbilityDB(gamepad_s *GamePad, PUZZLESEGMENT *Seg, int RequiredState) {
    int UseFlag;

    UseFlag = GamePad->SpecialAbility;
    if (Seg != NULL && Seg->MagnetLocIx != -1) {
        if (Seg->MagnetMode == 0 && DAT_00652cbc->AbilityTargetId == (bh_intptr_t)Seg && GamePad->SpecialAbilityDB != 0 &&
            DAT_00652cbc->CurrentCharacterSlot == Seg->SegColour) {
            MagnetFadeMode = 1;
            Seg->MagnetMode = 1;
        }
        UseFlag = 0;
        if (Seg->MagnetMode != 0) {
            if (Seg->MagnetMode < 3) {
                DAT_00652cbc->ForcedTargetId = (bh_intptr_t)Seg;
                if (DAT_00652cbc->AbilityTargetId == (bh_intptr_t)Seg) {
                    DAT_00652cbc->InhibitCharacterChange = 2;
                } else {
                    Seg->MagnetMode = 0;
                }
            }
            if (Seg->MagnetMode == 1 && (MagnetFadeVal >= 1.5f || MagnetFadeMode == 0)) {
                Seg->MagnetMode = 2;
            }
            if (Seg->MagnetMode >= 2) {
                UseFlag = 1;
                Seg->MagnetMode = 3;
            }
            if (Seg->MagnetMode == 3 && (Seg->ICut == NULL || Seg->ICut->is_playing == 0)) {
                Seg->MagnetMode = 0;
            }
        }
    }
    if (RequiredState != 0) {
        return UseFlag;
    }
    return UseFlag == 0;
}

/* The damage function every shootable's TargetInfo gets: hands the hit to ShootableDamage
 * (the shootable is the target's data parent). */
// FUNCTION: BIONICLE 0x47c590
static void ShootableDamageFn(TargetInfo *Target, int DamageAmount, int DamageType, int SubTargetId, TargetInfo *Aggressor, int Flags, VuVec *Impulse) {
    DAT_006517c0->ShootableDamage((SHOOTABLE *)Target->DamageFnDataParent, DamageAmount, DamageType, SubTargetId, Aggressor, Flags, Impulse);
}

/* The shootable is solid (PS2: set when its dyno mass is above zero), the debug override. */
// GLOBAL: BIONICLE 0x604b14
int DAT_00604b14 = 1;

/* Counts of the shootables registered, of amended ones and of ones with an amend (debug counters; names
 * and linkage from the PS2: static TESTCOUNT, external AMENDED and AMEND). AMENDED and AMEND are probably
 * volatile in the original, unproven (tools/volatile-allow.txt, tools/assumed.csv): each is incremented by an
 * adjacent load/inc/store in an arm of its own, the register dead after (0x47d7f7, 0x47d807), where a plain
 * write-only counter compiles to inc [mem] in the original too (0x490ee7 and seven more). */
// GLOBAL: BIONICLE 0x6517ec
static int TESTCOUNT;
// GLOBAL: BIONICLE 0x6517f0
volatile int AMENDED;
// GLOBAL: BIONICLE 0x6517f4
volatile int AMEND;

/* Sets up one shootable in Data from its init: the objects it replaces and the ones that
 * replace them (the level's specials by name, or the rigids of a cutscene), its target, its
 * flags and its room. */
// FUNCTION: BIONICLE 0x47d770
void LevelManager::RegisterShootableSingle(SHOOTABLEINIT *Init, char *MatchName, PUZZLESEGMENT *Seg, VARIPTR *Buffer, VARIPTR *BufferEnd, SHOOTABLE *Data, VuVec *position) {
    NUGCUTRIGIDSYS *RigidSys;
    instNUGCUTRIGIDSYS *IRigidSys;
    int i;
    instNUGCUTSCENE *ICut;
    char Name[64];
    char _MatchName[64];
    EditorObject *ReplacementObj[100];
    EditorObject *OriginalObj[100];
    instNUGCUTRIGID *IRigid;
    char *RigidName;
    int j;
    int NumBits;
    Rigid *r;
    EditorObject *Obj;
    PUZZLE *puzz;

    ShootableCount++;
    TESTCOUNT = TESTCOUNT + 1;
    if (Init->Amended != 0) {
        AMENDED = AMENDED + 1;
    }
    if (Init->Amend != NULL) {
        AMEND = AMEND + 1;
    }
    Data->Init = Init;
    Data->NumOriginalObj = 0;
    Data->NumReplacementObj = 0;
    if (Init->RespawnGoldPuzzleName != NULL) {
        Data->RespawnGoldPuzzleName = Init->RespawnGoldPuzzleName;
    }
    Data->TargetObjIndx = -1;
    if (Init->Amend != NULL) {
        MatchName = _MatchName;
        NuStrICmpWC(Init->Amend->Name, Init->Name, MatchName);
    }
    NuStrCpyWC((char *)Buffer->intaddr, Init->Name, MatchName);
    Data->Name = (char *)Buffer->intaddr;
    Buffer->intaddr = Buffer->intaddr + NuStrLen(Data->Name) + 1;
    if (Seg != NULL) {
        Data->FromPuzzle = Seg->Parent;
        if (Seg->ICut != NULL) {
            RigidSys = Seg->ICut->cutscene->rigids;
            NumBits = RigidSys->nrigids;
            IRigidSys = Seg->ICut->irigids;
            if (NumBits > 0) {
                i = 0;
                while (i < NumBits) {
                    IRigid = &IRigidSys->irigids[i];
                    if (NuSpecialExistsFn(&IRigid->special) != 0) {
                        RigidName = NuSpecialGetName(&IRigid->special);
                        // STRING: BIONICLE 0x5d3cf8
                        if (NuStrIStr(RigidName, "NoShoot") == NULL) {
                            // STRING: BIONICLE 0x5d3cec
                            if (NuStrIStr(RigidName, "TargetMe") != NULL) {
                                Data->TargetObjIndx = Data->NumOriginalObj;
                            }
                            OriginalObj[Data->NumOriginalObj] = new(*Buffer) SpecialObject(IRigid->special);
                            Data->NumOriginalObj++;
                        }
                    }
                    i++;
                }
            }
        }
    
    } else {
        if (Data->Init->SplineName != NULL && Data->Init->RebuildCutsceneName != NULL && (ICut = theCutSceneManager->FindCutSceneInst(Data->Init->RebuildCutsceneName)) != NULL) {
            instNUGCUTRIGIDSYS *IRigidSys2;
            RigidSys = ICut->cutscene->rigids;
            IRigidSys2 = ICut->irigids;
            NumBits = RigidSys->nrigids;
            if (NumBits > 0) {
                for (i = 0; i < NumBits; i++) {
                    IRigid = &IRigidSys2->irigids[i];
                    if (NuSpecialExistsFn(&IRigid->special) == 0) {
                        continue;
                    }
                    RigidName = NuSpecialGetName(&IRigid->special);
                    if (NuStrIStr(RigidName, "NoShoot") == NULL) {
                        if (NuStrIStr(RigidName, "TargetMe") != NULL) {
                            Data->TargetObjIndx = Data->NumOriginalObj;
                        }
                        OriginalObj[Data->NumOriginalObj] = new(*Buffer) SpecialObject(IRigid->special);
                        Data->NumOriginalObj++;
                    }
                }
            }
        }
    }
    for (i = 0; i < Data->Init->NumCombinedObjs; i++) {
        if (Init->Objs[i].Name != NULL) {
            NuStrCpyWC(Name, Init->Objs[i].Name, MatchName);
            Obj = theEditorObjectHelper.FindObject(Name);
            OriginalObj[Data->NumOriginalObj] = Obj;
            if (Obj != NULL) {
                if (1 == Obj->Type) {
                    if (Init->DynoMass > 0.0f && DAT_00604b14 != 0) {
                        r = GenerateRigidObject(Obj, Init->DynoMass);
                        GlobalDynoScene->AddBody(r->Body);
                        OriginalObj[Data->NumOriginalObj] = r;
                        Obj->SetVisibility(0);
                        Obj->SetCollision(0);
                    } else {
                        OriginalObj[Data->NumOriginalObj] = new(*Buffer) SpecialObject((SpecialObject *)OriginalObj[Data->NumOriginalObj]);
                    }
                }
                if (Data->TargetObjIndx == -1) {
                    Data->TargetObjIndx = Data->NumOriginalObj;
                }
                Data->NumOriginalObj++;
            }
        }
        if (Init->Objs[i].OtherName != NULL) {
            NuStrCpyWC(Name, Init->Objs[i].OtherName, MatchName);
            Obj = theEditorObjectHelper.FindObject(Name);
            ReplacementObj[Data->NumReplacementObj] = Obj;
            if (Obj != NULL) {
                if (Obj->Type == 1) {
                    if (Init->DynoMass > 0.0f && DAT_00604b14 != 0) {
                        r = GenerateRigidObject(Obj, Init->DynoMass);
                        ReplacementObj[Data->NumReplacementObj] = r;
                        Obj->SetVisibility(0);
                        Obj->SetCollision(0);
                    } else {
                        ReplacementObj[Data->NumReplacementObj] = new(*Buffer) SpecialObject((SpecialObject *)ReplacementObj[Data->NumReplacementObj]);
                    }
                }
                Data->NumReplacementObj++;
            }
        }
    }
    if (Data->TargetObjIndx == -1) {
        Data->TargetObjIndx = 0;
    }
    if (0 < Data->NumOriginalObj) {
        Data->OriginalObj = (EditorObject **)((Buffer->intaddr + 3) & ~3);
        Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
        Buffer->intaddr += (int)sizeof(EditorObject *) * Data->NumOriginalObj;
        for (i = 0; i < Data->NumOriginalObj; i++) {
            Data->OriginalObj[i] = OriginalObj[i];
        }
    } else {
        Data->OriginalObj = NULL;
    }
    if (Data->NumReplacementObj != 0) {
        Data->ReplacementObj = (EditorObject **)((Buffer->intaddr + 3) & ~3);
        Buffer->intaddr = (Buffer->intaddr + 3) & ~3;
        Buffer->intaddr += (int)sizeof(EditorObject *) * Data->NumReplacementObj;
        i = 0;
        while (i < Data->NumReplacementObj) {
            Data->ReplacementObj[i] = ReplacementObj[i];
            i++;
        }
    } else {
        Data->ReplacementObj = NULL;
    }
    if (Init->CutsceneName != NULL) {
        Data->Cutscene = theCutSceneManager->FindCutSceneInst(Init->CutsceneName);
    }
    if (Init->RebuildCutsceneName != NULL) {
        Data->RebuildCutscene = theCutSceneManager->FindCutSceneInst(Init->RebuildCutsceneName);
    }
    RigidName = Init->StopOnPuzzleName;
    if (RigidName != NULL) {
        for (puzz = LEV->LevelControl.PuzzleInit; puzz != NULL; puzz = puzz->Next) {
            if (NuStrICmp(RigidName, puzz->Name) == 0) {
                goto FoundStopPuzzle;
            }
        }
        puzz = NULL;
    FoundStopPuzzle:
        Data->StopByPuzzle = puzz;
    }
    if (Data->NumOriginalObj != 0 && position == NULL) {
        Data->RoomId = NuPortalWhichRoom(LEV->Scene, (NUVEC *)Data->OriginalObj[0]->GetPosition());
    } else if (position != NULL) {
        Data->RoomId = NuPortalWhichRoom(LEV->Scene, (NUVEC *)position);
    }
    Data->Hits = Init->InitialHits;
    Data->Active = Init->InitialActive;
    Data->Target.type = 3;
    Data->Target.Mtx = &Data->Mtx;
    Data->Target.Velocity = NULL;
    float Radius;
    Radius = Init->CollRadius;
    Data->Target.Radius = Radius;
    Data->Target.RadiusSqr = Radius * Radius;
    Data->Target.RadiusYScale = Init->CollRadiusYScale;
    Data->Target.Min = &Data->TargetMin;
    Data->Target.Max = &Data->TargetMax;
    Data->Target.ContactDamage = Init->ContactDamage;
    Data->Target.ContactDamageAmount = Init->ContactDamageAmount;
    ShootableUpdateMtx(Data, position);
    Data->Target.DamageFn = ShootableDamageFn;
    Data->Target.DamageFnDataParent = Data;
    Data->Target.SubTargetFn = NULL;
    Data->Target.NumSubTargets = 0;
    Data->Target.SubTargetOffsets = NULL;
    Data->Target.Targetable = Init->Targetable;
    Data->Target.Lockable = Init->Targetable && !Init->NotLockable;
    Data->Target.MaxTargetRange = Init->MaxTargetRange;
    Data->SmartBomb = Init->SmartBomb;
    Data->ParticleKey = -1;
    Data->Target.LegoTarget = Init->LegoTarget;
    if (DAT_006517c8 != 0) {
        Data->Target.Lockable = Init->Targetable;
    }
    Data->Target.Lockable = 0;
    if (!Init->Targetable) {
        Data->Target.LowPriority = 1;
    }
    if (!Init->ReallyNotTargetable) {
        Data->Target.Targetable = 1;
    }
    if (Init->HighPriority) {
        Data->Target.HighPriority = 1;
    }
    if (Data->Target.HighPriority) {
        Data->Target.LowPriority = 0;
    }
    if ((Data->Init->Vulnerable & 0x7f) == 8) {
        Data->Target.SniperTarget = 1;
    } else {
        Data->Target.SniperTarget = 0;
    }
}

// FUNCTION: BIONICLE 0x47e0e0
SHOOTABLE *LevelManager::RegisterShootable(SHOOTABLEINIT *Init, VARIPTR *Buffer, VARIPTR *BufferEnd, SHOOTABLE *Data, VuVec *position) {
    SHOOTABLEINIT *BaseInit;
    SHOOTABLEINIT *AmendMatch;
    char WCMatchNames[100][20];
    int Num;
    int Count;
    char InstanceName[64];

    if (Init->Amend != NULL) {
        Num = 1;
        WCMatchNames[0][0] = '\0';
    } else {
        if (Init->Objs[0].Name != NULL) {
            Num = NuSpecialFindMultiWC(LEV->Scene, NULL, WCMatchNames, Init->Objs[0].Name, 100, 1);
        } else {
            Num = 0;
        }
    }
    Init->CutTriggerVal = (char)Num;
    Init->CutTriggerCount = 0;
    for (Count = 0; Count < Num; Count++, Data++) {
        if (ShootableCount >= NumShootable) {
            break;
        }
        AmendMatch = NULL;
        if (Init->Amended != 0) {
            NuStrCpyWC(InstanceName, Init->Name, WCMatchNames[Count]);
            for (BaseInit = LEV->LevelControl.ShootableInit; BaseInit != NULL && BaseInit->Amend == NULL && AmendMatch == NULL; BaseInit = BaseInit->Next) {
                if (BaseInit->Amend == Init) {
                    AmendMatch = BaseInit;
                }
            }
        }
        if (AmendMatch == NULL) {
            RegisterShootableSingle(Init, WCMatchNames[Count], NULL, Buffer, BufferEnd, Data, NULL);
        }
    }
    return Data;
}

// GLOBAL: BIONICLE 0x604b00
float DAT_00604b00 = 0.15f;

// GLOBAL: BIONICLE 0x604b04
static float DAT_00604b04 = 0.5f;

// GLOBAL: BIONICLE 0x604b08
float DAT_00604b08 = 0.5f;

// GLOBAL: BIONICLE 0x604b68
int DAT_00604b68 = 1;

/* PS2 FindNextConstraction (0x3f8bb8): the first critical progress task of type 2, as its puzzle. */
inline PUZZLE *LevelManager::FindNextConstraction() {
    GameProgress *p;

    for (p = CurrentCriticalProgressTask; p != NULL; p = p->next) {
        if (p->Type == 2) {
            return (PUZZLE *)p->Task;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x47b7e0
void LevelManager::ProcessShootable() {
    PUZZLE *nextPuzzle;
    SHOOTABLE *Data;
    int grow;
    int i;
    int active;
    int hidden;
    EditorObject *Obj;
    VuVec Delta;
    VuVec Temp;
    float WobbleTime;
    float WobbleScale;
    float x;
    float y;
    float z;
    NUVEC *Pos;
    int finished;
    int j;

    Data = ShootableData;
    nextPuzzle = FindNextConstraction();
    if (TheTargetManager != NULL) {
        for (i = 0; i < NumShootable; i++, Data++) {
            if (Data->Init != NULL && Data->Init->SplineName != NULL) {
                grow = 0;
                if (GF(0x86) != 0) {
                    if (Data->Grown == 0 && Data->StopByPuzzle == nextPuzzle && (TriggerGrowable & 1) != 0) {
                        grow = 1;
                    }
                } else if (Data->Grown == 0 && Data->StopByPuzzle == nextPuzzle) {
                    grow = 1;
                }
                if (grow != 0) {
                    if (Data->RebuildCutsceneBank == NULL || Data->RebuildCutsceneBank->started != 2) {
                        /* the player's Pos (GetPos() reorders the call's two address loads) */
                        if (nextPuzzle != NULL && (VuVecDistSqr(CREATURE_TERRPOS(DAT_00652cbc), (VuVec *)&nextPuzzle->PuzzleSegment->TriggerMtx.m[3][0]) < 4000.0f ||
                                                   Data->RebuildCutsceneBank->started == 1)) {
                            if (Data->SpawnTimer < 0.0f) {
                                Data->SpawnTimer = (Data->Init->RandomTimeMax - Data->Init->RandomTimeMin) * NuRandFloat() + Data->Init->RandomTimeMin;
                                if (GF(0x86) == 0) {
                                    Data->SpawnTimer = Data->SpawnTimer + Data->Init->SpawnDelay;
                                }
                                Data->Rebuilding = 0;
                                Data->ReadyToGrow = 0;
                                Data->Growing = 0;
                                Data->Grown = 0;
                                continue;
                            }
                            finished = ProcessTimer(Data->SpawnTimer);
                            if ((finished != 0 && Data->StopByPuzzle != NULL && Data->StopByPuzzle->PuzzleSegment->Completed == 0 && DAT_00652cbc->CanGoGold == 0 &&
                                 DAT_00652cbc->GoldMode == 0 && Data->ReadyToGrow == 0) ||
                                Data->StopByPuzzle == NULL) {
                                Data->Rebuilding = 1;
                                Data->ReadyToGrow = 1;
                            }
                            if (Data->ReadyToGrow != 0 && Data->Growing == 0) {
                                if (Data->RebuildCutsceneBank->location >= 12) {
                                    Data->RebuildCutsceneBank->location = 0;
                                }
                                Data->RebuildCutscene = Data->RebuildCutsceneBank->icut[Data->RebuildCutsceneBank->location++];
                                instNuGCutSceneSetPos(Data->RebuildCutscene, (NUVEC *)&Data->Mtx.m[3][0]);
                                theCutSceneManager->Play((CUTSCENE *)Data->RebuildCutscene, &Data->Mtx, 1, 0, 1, 0, NULL, -1, NULL, 0);
                                Data->ReadyToGrow = 0;
                                Data->Growing = 1;
                                Data->Grown = 0;
                                Data->RebuildCutsceneBank->started = 1;
                                Data->Active = 0;
                            }
                            if (DAT_00652cbc->GoldMode != 0 || Data->StopByPuzzle->PuzzleSegment->Completed != 0) {
                                Data->RebuildCutsceneBank->started = 2;
                                if (GF(0x86) != 0) {
                                    TriggerGrowable = 0;
                                }
                            }
                        }
                    } else {
                        continue;
                    }
                } else if (Data->Grown == 0) {
                    Data->Active = 0;
                }
            }
            if (Data->Active != 0) {
                Obj = NULL;
                if (Data->OriginalObj != NULL && (Obj = Data->OriginalObj[0]) != NULL && Obj->Type == 3 &&
                    ((Rigid *)Obj)->Body->InScene && !((Rigid *)Obj)->Body->Sleeping) {
                    ShootableUpdateMtx(Data, NULL);
                }
                active = 1;
                hidden = 0;
                if (Data->Init->HiddenByShootable != NULL || Data->Init->HiddenByPuzzle != NULL || Data->StopByPuzzle != NULL) {
                    if (Data->Init->HiddenByShootable != NULL && Data->Init->HiddenByShootable->Active != 0) {
                        active = 0;
                        hidden = 1;
                    } else if (Data->Init->HiddenByPuzzle == NULL || Data->Init->HiddenByPuzzle->Complete != 0) {
                        if (Data->StopByPuzzle == NULL || Data->StopByPuzzle->Complete == 0) {
                            if (Data->SpawnTimer > 0.0f) {
                                hidden = 1;
                                active = 0;
                            } else {
                                if (Data->ReadyToGrow == 0 && Data->FromPuzzle == NULL && Data->RebuildCutsceneBank == NULL && Data->OriginalObj != NULL &&
                                    Data->OriginalObj[0] != NULL && Data->OriginalObj[0]->GetVisibility() == 0) {
                                    for (j = 0; j < Data->NumOriginalObj; j++) {
                                        if (Data->OriginalObj[j] != NULL) {
                                            Data->OriginalObj[j]->SetVisibility(1);
                                        }
                                    }
                                }
                            }
                        } else {
                            hidden = 0;
                            active = 0;
                        }
                    } else {
                        active = 0;
                        hidden = 1;
                    }
                }
                if (Data->FromPuzzle != NULL && Data->FromPuzzle->Complete == 0) {
                    active = 0;
                    hidden = 1;
                }
                if ((Data->RoomId < 0 || Game.PortalRoomList[0][Data->RoomId] != 0) && active != 0) {
                    if (DAT_00604b68 != 0) {
                        Data->SfxRequested = 1.0f;
                    }
                    if (Data->FlashTimer != 0.0f) {
                        if (Data->FlashTimer > Game.GlobalTime) {
                            ShootableSetManualDraw(Data, 1);
                            Data->Flash = 1;
                        } else {
                            ShootableSetManualDraw(Data, 0);
                            Data->FlashTimer = 0.0f;
                            Data->Flash = 0;
                        }
                    }
                    if (Data->Init->TargetHiddenByShootable != NULL) {
                        if (Data->Init->TargetHiddenByShootable->Active != 0) {
                            Data->Target.Targetable = 0;
                        } else {
                            Data->Target.Targetable = 1;
                        }
                    }
                    if (Data->SpecialCase != 0 && (Data->Init->Vulnerable & 0x7f) == 8 && Data->ParticleKey == -1) {
                        AddDebrisEffect(&Data->ParticleKey, sniper_particle, Data->Mtx.m[3][0], Data->Mtx.m[3][1], Data->Mtx.m[3][2]);
                    }
                    if (Data->WobbleTime != 0.0f) {
                        WobbleTime = Data->WobbleTime - Game.LevelTime;
                        if (WobbleTime > 0.0f) {
                            WobbleScale = WobbleTime * DAT_00604b00;
                            z = (NuRandFloat() - 0.5f) * WobbleScale;
                            y = (NuRandFloat() - 0.5f) * WobbleScale;
                            x = (NuRandFloat() - 0.5f) * WobbleScale;
                            Delta.Set(x, y, z);
                            for (j = 0; j < Data->NumOriginalObj; j++) {
                                Obj = Data->OriginalObj[j];
                                if (Obj != NULL) {
                                    Pos = Obj->GetPosition();
                                    Temp.Set(Pos->x + Delta.x, Pos->y + Delta.y, Pos->z + Delta.z);
                                    Obj->SetDrawPosition((NUVEC *)&Temp);
                                }
                            }
                        } else {
                            ShootableResetDrawPos(Data);
                        }
                    }
                }
                if (hidden == 0) {
                    if (theRadar != NULL) {
                        theRadar->AddBlip(Data);
                    }
                    if (Data->RoomId < 0 || Game.PortalRoomList[0][Data->RoomId] != 0) {
                        Data->Target.AbilityTarget = 0;
                        TheTargetManager->RegisterTarget(&Data->Target);
                    }
                }
            } else {
                if (Data->SpecialCase != 0 && (Data->Init->Vulnerable & 0x7f) == 8 && Data->ParticleKey != -1) {
                    DebFree(&Data->ParticleKey);
                }
                if (Data->Init != NULL && Data->Init->RebuildCutsceneName != NULL) {
                    if (Data->Rebuilding == 0 || Data->Grown != 0) {
                        if (Data->Cutscene != NULL && instNuGCutSceneIsFinished(Data->Cutscene) != 0) {
                            Data->Target.AbilityTarget = 1;
                            if (Data->Init->RebuildCutsceneDir > 0) {
                                Data->Target.Targetable = 1;
                            } else {
                                Data->Target.Targetable = 0;
                            }
                            Data->Target.Lockable = 0;
                            TheTargetManager->RegisterTarget(&Data->Target);
                        }
                    } else if (Data->RebuildCutscene != NULL) {
                        if (Data->Init->RebuildCutsceneDir != 0) {
                            finished = instNuGCutSceneIsFinished(Data->RebuildCutscene);
                        } else {
                            finished = (Data->RebuildCutscene->cframe > 1.0f) ? 0 : 1;
                        }
                        if (finished != 0) {
                            if (Data->StopByPuzzle == NULL && Data->Rebuilding != 0) {
                                Data->Target.Radius = Data->Target.Radius * 10.0f;
                                Data->Target.Mtx->m[3][1] = Data->Target.Mtx->m[3][1] + Data->Target.Radius * Data->Target.RadiusYScale;
                            }
                            ResetShootable(Data);
                            Data->Grown = 1;
                            if (Data->RebuildCutsceneBank != NULL) {
                                Data->RebuildCutsceneBank->started = 1;
                            }
                            Data->SpawnTimer = 0.0f;
                            Data->Rebuilding = 0;
                        }
                    }
                    if (DAT_00652cbc->AbilityTargetInfo == &Data->Target && Data->SpawnTimer == 0.0f) {
                        DAT_006517c0->m_NewHaloOn[0] = 1;
                        DAT_006517c0->m_NewHaloScaleX[0] = DAT_00604b04;
                        DAT_006517c0->m_NewHaloScaleY[0] = DAT_00604b08;
                        *(VuVec *)&DAT_006517c0->m_NewHaloMtx[0].m[3][0] = *(VuVec *)&Data->Mtx.m[3][0];
                        if (Data->Constract != 0) {
                            theCutSceneManager->Play((CUTSCENE *)Data->RebuildCutscene, &Data->Mtx, 1, 0, 1, 0, NULL, -1, NULL, 0);
                            Data->Rebuilding = 1;
                        }
                    }
                }
                if (Data->RespawnTime != 0.0f && Data->RespawnTime < Game.LevelTime) {
                    ResetShootable(Data);
                }
            }
            if (Data->SfxRequested > 0.0f) {
                Data->SfxRequested = Data->SfxRequested - FRAMETIME;
                if (Data->SfxRequested < 0.0f) {
                    Data->SfxRequested = 0.0f;
                }
                if (Data->SfxRequested > 0.0f) {
                    if (Data->Init->CutsceneSFXId >= 0) {
                        SetSfxBit_On(Data->Init->CutsceneSFXId);
                    }
                    if (Data->Init->DetonateSFXId >= 0) {
                        SetSfxBit_On(Data->Init->DetonateSFXId);
                    }
                }
            }
        }
    }
}

/* VuVec::MagnitudeSqr (an out-of-line copy; VuVec has no member for it). */
// FUNCTION: BIONICLE 0x4055f0
float __fastcall VuVecMagnitudeSqr(VuVec *v) {
    return v->x * v->x + v->y * v->y + v->z * v->z;
}

// FUNCTION: BIONICLE 0x47ccc0
void LevelManager::PuzzleSegmentWaitingToStart(PUZZLE *puzz, PUZZLESEGMENT *seg, gamepad_s *GamePad) {
    int i;
    int k;
    char triggered;
    char within_spline;
    int CanDo;
    VuVec range;
    int NumCritters;
    int id;
    char *name;

    if (puzz->FromRef != 0 && seg->RefPuzzleLink != 0) {
        seg->ICut = seg->InstCutScenes->RefCuts[0];
        seg->InstCutScenes->CurOwner[seg->RefPuzzleLink] = NULL;
        seg->RefPuzzleLink = 0;
    }
    if (seg->WaitMessageName != NULL && seg->WaitMessage == NULL) {
        seg->WaitMessage = (AIMESSAGE *)CheckAIMessage(AISYS, seg->WaitMessageName, NULL);
    }
    if (seg->WaitMessage != NULL && GetAIMessage(AISYS, seg->WaitMessageName, seg->WaitMessage) != seg->WaitMessageVal) {
        return;
    }
    triggered = 0;
    within_spline = 0;
    if (seg->ICut != NULL && seg->HiddenByShootable != NULL && seg->HideEntireCutscene != 0) {
        instNuGCutSceneEnable(seg->ICut);
    }
    if (seg->Automatic == 0) {
        if (InsideSpline(seg->TriggerBounds, &DAT_00652cbc->GetPos()) != 0) {
            within_spline = 1;
        }
        if (seg->TriggerBounds != NULL && !within_spline) {
            if (puzz->FromRef != 0) {
                seg->ICut = seg->InstCutScenes->RefCuts[0];
            }
        } else {
            TheTargetManager->RegisterTarget(&seg->Trigger);
            if (puzz->FromRef != 0) {
                seg->ICut = seg->InstCutScenes->RefCuts[0];
            }
            AddJiggy(seg);
        }
        if (theRadar != NULL) {
            theRadar->AddBlip(seg);
        }
    }
    if ((seg->Automatic != 0 && seg->Stage == puzz->Progress) ||
        (seg->NoPressButton != 0 && seg->Stage == puzz->Progress && (seg->TriggerBounds == NULL || within_spline))) {
        triggered = 1;
    } else if (&seg->Trigger == DAT_00652cbc->AbilityTargetInfo && seg->NoPressButton == 0) {
        CanDo = 1;
        m_NewHaloOn[0] = 1;
        m_NewHaloScaleX[0] = seg->HaloX;
        m_NewHaloScaleY[0] = seg->HaloY;
        ((VuMtxAt *)&m_NewHaloMtx[0])->SetIdentityAt(seg->HaloPos);
        if (seg->SegColour >= 14) {
            if (DAT_00652cbc->CharacterDeathTime[6] != 0.0f || DAT_00652cbc->CurrentCharacterSlot != 6 || TheDownloadManager->Toy.PirakaCharacterIndx != 12) {
                CanDo = 0;
            }
        } else if (seg->SegColour >= 8) {
            if (DAT_00652cbc->CharacterDeathTime[6] != 0.0f || DAT_00652cbc->CurrentCharacterSlot != 6) {
                CanDo = 0;
            }
        } else if (seg->SegColour == 7) {
            CanDo = DAT_00652cbc->GoldMode;
        } else {
            if (GF(0xf) == 0 && DAT_00652cbc->CurrentCharacterSlot != seg->SegColour) {
                CanDo = 0;
            }
            if (DAT_00652cbc->CharacterDeathTime[seg->SegColour] != 0.0f) {
                CanDo = 0;
            }
            if (DAT_00652cbc->CurrentCharacterSlot != seg->SegColour) {
                CanDo = 0;
            }
            if (seg->SegColourUpgrade != 0 && TheProfile.GetToaAbilityLevel(seg->SegColour) == 0) {
                CanDo = 0;
            }
        }
        range = *(VuVec *)&seg->Trigger.Mtx->m[3][0];
        range = DAT_00652cbc->GetPos() - range;
        if (IsGamePadAbility(GamePad, seg, 1) != 0 && CanDo != 0 && VuVecMagnitudeSqr(&range) < seg->TriggerRadius * seg->TriggerRadius) {
            GamePad->SpecialAbilityDB = 0;
            triggered = 1;
        }
        if (IsGamePadAbilityDB(GamePad, seg, 1) != 0 && CanDo != 0 && seg->Shootable != NULL) {
            triggered = 1;
        }
    }
    if (DAT_006517e4 == 0 && !triggered) {
        return;
    }
    if (puzz->FromRef != 0) {
        for (i = 0; i < 4; i++) {
            if (seg->InstCutScenes->CurOwner[i] == seg) {
                if (seg->ICut != seg->InstCutScenes->RefCuts[i + 2]) {
                    seg->ICut = seg->InstCutScenes->RefCuts[i + 2];
                }
                break;
            }
        }
        if (i == 4) {
            for (i = 0; i < 4; i++) {
                if (seg->InstCutScenes->CurOwner[i] == NULL) {
                    break;
                }
            }
            seg->ICut = seg->InstCutScenes->RefCuts[i + 1];
            if (seg->ICut != NULL) {
                seg->InstCutScenes->CurOwner[i] = seg;
                seg->RefPuzzleLink = i;
                instNuGCutSceneReset(seg->ICut);
                instNuGCutSceneEnable(seg->ICut);
            }
        }
        if (seg->ICut != NULL) {
            instNuGCutSceneSetPos(seg->ICut, (NUVEC *)&puzz->Pos);
        }
    }
    if (seg->MessageName != NULL) {
        if (seg->MessageMode == 3 || seg->MessageMode == 5) {
            SetAIMessage(AISYS, seg->MessageName, seg->MessageVal, NULL);
        }
        if (seg->MessageMode == 4 || seg->MessageMode == 6) {
            SetAIMessage(AISYS, seg->MessageName, GetAIMessage(AISYS, seg->MessageName, NULL) + seg->MessageVal, NULL);
        }
    }
    if (seg->SpawnMode == 0 && seg->CritterSpawned == 0 && seg->SpawnMax > 0 && seg->SpawnCount > 0) {
        VuVec pos;
        int roty;
        NumCritters = NuRandIntRange(seg->SpawnMin, seg->SpawnMax);
        if (NumCritters > 0) {
            do {
                k = NuRandInt();
                name = seg->SpawnCritters[(unsigned int)k % seg->SpawnCount];
                id = CData.GetID(name);
                pos = seg->CritterPos;
                pos.x = NuRandFloatRange(-0.5f, 0.5f) + pos.x;
                pos.y = NuRandFloatRange(-0.5f, 0.5f) + pos.y;
                pos.z = NuRandFloatRange(-0.5f, 0.5f) + pos.z;
                roty = NuRandInt() & 0x10000;
                theCreatureManager->AddDynamicCreature(id, pos, roty, name, NULL, NULL, 0, 0);
                NumCritters--;
            } while (NumCritters != 0);
        }
        seg->CritterSpawned = 1;
    }
    if (seg->ICut != NULL) {
        if (seg->MessageMode == 8) {
            seg->MessageMode = 7;
        }
        if (puzz->FromRef == 0) {
            instNuGCutSceneEnable(seg->ICut);
        }
        if (seg->ResetToFrame != -1) {
            instNuGCutSceneReset(seg->ICut);
        }
        instNuGCutScenePause(seg->ICut, 0);
        instNuGCutScenePlay(seg->ICut, 1);
        DAT_006517e8 = 0;
        PlaySfxById(ConstrStartSFX, (NUVEC *)&seg->TriggerMtx.m[3][0]);
    } else {
        if (seg->Shootable != NULL) {
            if (seg->FailTime < 3.0f) {
                Game.CameraShake = seg->FailTime * 0.1f;
            }
            if (seg->NoLockCamera == 0) {
                DAT_00652cbc->ForceLookAtTarget((bh_intptr_t)seg);
                TheDownloadManager->Toy.toyAnmBeginConstract(DAT_00652cbc->MoveState);
            }
            if (!(seg->FailTime >= seg->HoldDuration)) {
                seg->FailTime = FRAMETIME + seg->FailTime;
                goto done;
            }
        }
        PuzzleSegmentCompleted(puzz, seg);
    }
done:
    if (seg->ShockwaveName != NULL) {
        SceneMgr->AddShockWave(seg->ShockwaveName, DAT_00652cbc->GetPos(), CREATURE_TARGET(DAT_00652cbc), 0);
    }
    if (seg->ShockwaveVFX != NULL) {
        VFX_TriggerByName(seg->ShockwaveVFX, (NUMTX *)&seg->TriggerMtx);
    }
    if ((seg->SegColour == 7 || seg->SegColour == 15) && seg->NoGoldShockwave == 0 && seg->Automatic == 0) {
        if (seg->ShockwaveName == NULL) {
            // STRING: BIONICLE 0x5d3ce0
            SceneMgr->AddShockWave("Goldwave", DAT_00652cbc->GetPos(), CREATURE_TARGET(DAT_00652cbc), 0);
        }
        if (seg->ShockwaveVFX == NULL) {
            // STRING: BIONICLE 0x5d3cd0
            VFX_TriggerByName("GOLD_SHOCKWAVE", (NUMTX *)&seg->TriggerMtx);
        }
    }
}

// GLOBAL: BIONICLE 0x604acc
static float AbilityTriggerNearSqr = 4.0f;

// GLOBAL: BIONICLE 0x604ad0
static float AbilityTriggerHelpSqr = 900.0f;

/* SceneManager::RayCast (0x405840) without its write-back of the hit time, inlined where the original
 * inlined it (PS2: CollideAbilityTrigger lists the inlined member's SceneManager *this, Ray and Result).
 * The member's this is a parameter: bound at the call, it gives the original's ray stores, MaxTime before
 * the Scene loads and Length after them (0x47369f, 0x4736a6-0x4736ac, 0x4736b6). */
static __forceinline Geom *InlineRayCastNoOut(SceneManager *sm, VuVec &Origin, VuVec &Dir, float Tofi, int Flags,
                                              RayResult *Result) {
    RayResult tmp;
    DynoRay ray;

    if (Result == NULL) {
        Result = &tmp;
    }
    ray.Origin = Origin;
    ray.Normal = Dir;
    ray.Length = Tofi;
    ray.MinTime = 0.0f;
    ray.MaxTime = ray.Length;
    return sm->Scene->RayCast(ray, *Result, (RayFlags)0, (unsigned short)Flags);
}

// FUNCTION: BIONICLE 0x473230
ABILITYTRIGGER *LevelManager::CollideAbilityTrigger(VuVec *Pos, VuVec **HelpPoints) {
    ABILITYTRIGGER *Trigger;
    ABILITYTRIGGER *Found;
    VuVec Rel;
    float FabsDist2DX;
    float Dist2DY;
    float FabsDist2DY;
    VuVec *BestPoints[16];
    VuVec Dir;
    float BestPointVals[16];
    float Dist;
    float Best;
    int i;
    int j;
    int n;
    int Slot;
    int BestIdx;

    Trigger = AbilityTrigger;
    Found = NULL;
    NumAbilityHelpPoints[5] = 0;
    for (i = 0; i < NumAbilityTriggers; i++, Trigger++) {
        if ((Trigger->HiddenByShootable == NULL || Trigger->HiddenByShootable->Active == 0) &&
            (Trigger->HiddenByPuzzle == NULL || Trigger->HiddenByPuzzle->Progress > Trigger->HiddenByPuzzle->NumSegments)) {
            if (theRadar != NULL) {
                theRadar->AddBlip(Trigger);
            }
            if (Trigger->Type == 6) {
                float Dist6;
                VuVec *TP = (VuVec *)&Trigger->Mtx.m[3][0];
                float dx = TP->x - Pos->x;
                float dy = TP->y - Pos->y;
                float dz = TP->z - Pos->z;
                Dist6 = dx * dx + dy * dy + dz * dz;
                if (Trigger->Bounds != NULL) {
                    if (InsideSpline(Trigger->Bounds, Pos) != 0) {
                        Found = Trigger;
                    }
                } else if (Dist6 < AbilityTriggerNearSqr) {
                    Found = Trigger;
                }
                if (Dist6 < AbilityTriggerHelpSqr && NumAbilityHelpPoints[5] < 8) {
                    VuVec *Pts = AbilityHelpPoints[5] + NumAbilityHelpPoints[5];
                    NumAbilityHelpPoints[5]++;
                    *Pts = *(VuVec *)&Trigger->TargetMtx.m[3][0];
                }
            } else if (Trigger->Bounds != NULL && InsideSpline(Trigger->Bounds, Pos) != 0) {
                if (Trigger->Target == NULL) {
                    Found = Trigger;
                } else if (TheTargetManager != NULL) {
                    TheTargetManager->RegisterTarget(Trigger->Target);
                }
            }
        }
    }
    for (Slot = 0; Slot < 6; Slot++) {
        HelpPoints[Slot] = NULL;
        n = 0;
        for (j = 0; j < NumAbilityHelpPoints[Slot]; j++) {
            if ((Slot == 5 || Game.PortalRoomList[0][*(int *)((char *)&AbilityHelpPoints[Slot][j] + 0xc)] != 0)) {
                NuVecInvMtxTransform((NUVEC *)&Rel, (NUVEC *)&AbilityHelpPoints[Slot][j], (NUMTX *)&DAT_00652cbc->UseCamMtx);
                if (Rel.z <= 30.0f && Rel.z > 0.3f) {
                    FabsDist2DX = AbsCopy(Rel.x);
                    Dist2DY = AbsCopy(Rel.y * (1.0f / Rel.z));
                    if (FabsDist2DX * (1.0f / Rel.z) < 0.6f && Dist2DY < 0.45f && n < 16) {
                        FabsDist2DY = AbsCopy(Rel.y);
                        BestPointVals[n] = FabsDist2DY * 0.5f + FabsDist2DX;
                        BestPoints[n] = &AbilityHelpPoints[Slot][j];
                        n++;
                    }
                }
            }
        }
        while (1) {
            BestIdx = -1;
            j = 0;
            Best = 10000.0f;
            if (n >= 4) {
                do {
                    if (BestPointVals[j] < Best) {
                        Best = BestPointVals[j];
                        BestIdx = j;
                    }
                    if (BestPointVals[j + 1] < Best) {
                        BestIdx = j + 1;
                        Best = BestPointVals[j + 1];
                    }
                    if (BestPointVals[j + 2] < Best) {
                        BestIdx = j + 2;
                        Best = BestPointVals[j + 2];
                    }
                    if (BestPointVals[j + 3] < Best) {
                        BestIdx = j + 3;
                        Best = BestPointVals[j + 3];
                    }
                    j += 4;
                } while (j < n - 3);
            }
            for (; j < n; j++) {
                if (BestPointVals[j] < Best) {
                    Best = BestPointVals[j];
                    BestIdx = j;
                }
            }
            if (BestIdx == -1) {
                break;
            }
            /* Through the PS2's float &operator[]: with direct .x/.y/.z stores here MSVC folds the last scaled
             * component below to fmul [mem] (round 69's kept-live scale; the original has fld; fmul st(2); fstp
             * for y and z and pops the scale at 0x47366b). */
            Dir[0] = BestPoints[BestIdx]->x - DAT_00652cbc->UseCamMtx.m[3][0];
            Dir[1] = BestPoints[BestIdx]->y - DAT_00652cbc->UseCamMtx.m[3][1];
            Dir[2] = BestPoints[BestIdx]->z - DAT_00652cbc->UseCamMtx.m[3][2];
            VU_MAGNITUDE(Dir, Dist);
            if (Dist > 1.0f) {
                float Inv = 1.0f / Dist;
                Dir.x *= Inv;
                Dir.y *= Inv;
                Dir.z *= Inv;
                if (InlineRayCastNoOut(SceneMgr, *(VuVec *)&DAT_00652cbc->UseCamMtx.m[3][0], Dir, Dist, 6, NULL) != NULL) {
                    BestPointVals[BestIdx] = 10000000.0f;
                    continue;
                }
            }
            HelpPoints[Slot] = BestPoints[BestIdx];
            break;
        }
    }
    return Found;
}

// FUNCTION: BIONICLE 0x47e6c0
SHOOTABLE *LevelManager::FindSplineGrowables(char *SplineName, SHOOTABLE *Data, SHOOTABLEINIT *init, VARIPTR *buff, VARIPTR *buffEnd) {
    SPLINEHOLDER GrowSpline;
    EdBSpline *CurSplineData; /* a knot's first control point is its position */
    int i;
    VuVec Pos;
    NUGCUTSCENE *cutscene;
    SPLINEGROWABLE *rebuildBank;
    int j;
    float dist;
    VuVec down;
    VuVec start;

    cutscene = theCutSceneManager->FindCutScene(init->RebuildCutsceneName);
    rebuildBank = NULL;
    GenSplineFind(LEV->Scene, SplineName, &GrowSpline);
    CurSplineData = (EdBSpline *)GrowSpline.Data;
    if (CurSplineData != NULL && cutscene != NULL) {
        for (i = 0; i < CurSplineData->numKnots; i++, Data++) {
            if (rebuildBank == NULL) {
                rebuildBank = (SPLINEGROWABLE *)buff->voidptr;
                buff->intaddr += sizeof(SPLINEGROWABLE);
                rebuildBank->location = 0;
                for (j = 0; j < 12; j++) {
                    rebuildBank->icut[j] = (instNUGCUTSCENE_s *)instNuGCutSceneCreate(cutscene, LEV->Scene, NULL, init->RebuildCutsceneName, buff, 0);
                    if (rebuildBank->icut[j] != NULL) {
                        rebuildBank->icut[j]->rate = 30.0f;
                    }
                }
                rebuildBank->EndMtx = (VuMtx *)((buff->intaddr + 15) & ~15);
                buff->intaddr = (buff->intaddr + 15) & ~15;
                buff->intaddr += cutscene->rigids->nrigids * sizeof(VuMtx);
                rebuildBank->EndMtx = (VuMtx *)((buff->intaddr + 15) & ~15);
                buff->intaddr = (buff->intaddr + 15) & ~15;
                buff->intaddr += cutscene->rigids->nrigids * sizeof(VuMtx);
                if (rebuildBank->EndMtx != NULL) {
                    memset(rebuildBank->EndMtx, 0, (int)cutscene->nframes * sizeof(VuMtx));
                    for (j = 0; j < cutscene->rigids->nrigids; j++) {
                        NuGCutRigidCalcMtx(&cutscene->rigids->rigids[j], cutscene->nframes - 1.0f, (NUMTX *)&rebuildBank->EndMtx[j]);
                    }
                }
            }
            Pos = CurSplineData->knots[i].cp[0];
            if (init->NoRayCast == 0) {
                start = CurSplineData->knots[i].cp[0];
                down = VuVec(0.0f, -1.0f, 0.0f);
                /* The PS2 lists SceneManager::RayCast's this, Ray and Result here as an inline's. */
                dist = 10.0f;
                SceneMgr->RayCast(start, down, dist, 2, NULL);
                Pos.y = Pos.y - dist;
            }
            RegisterShootableSingle(init, NULL, NULL, buff, buffEnd, Data, &Pos);
            Data->SpawnTimer = -1.0f;
            Data->RebuildCutsceneBank = rebuildBank;
        }
    }
    return Data;
}

/* CreateInstPuzzleByName 0x47e240 lives in levelmgr_puzzle.cpp: defined in this file it changes
 * FindShootable's register allocation. */

extern int DAT_006517d4;

/* terrchar.cpp's box overlap test (the original's copy at 0x4a8e80, registers for arguments: the
 * original's linker folded this file's copy into terrchar.cpp's, so the two are the same code, with
 * the first argument the lower bound that the second, a maximum, is tested against:
 * 0x4a8e80 `fld [ecx]; fcomp [edx]`, called at 0x47711d with edx = Min and ecx = the spline's Max). */
static int BoxesOverlap(VuVec *bmin, VuVec *amax, VuVec *bmax, VuVec *amin) {
    if (amax->x < bmin->x || amax->y < bmin->y || amax->z < bmin->z || bmax->x < amin->x || bmax->y < amin->y || bmax->z < amin->z) {
        return 0;
    }
    return 1;
}

// GLOBAL: BIONICLE 0x604abc
int DAT_00604abc = 1;

// GLOBAL: BIONICLE 0x604ac0
int DAT_00604ac0 = -1;

// GLOBAL: BIONICLE 0x604ac4
int DAT_00604ac4 = 22;

// GLOBAL: BIONICLE 0x604b44
int CLIMBCOLS[6] = {0xffff, 0xffff00, 0xff00ff, 0xff0000, 0xff00, 0xff};

// FUNCTION: BIONICLE 0x476f90
void LevelManager::AddEdgeCollisionToTerrSeg(VuVec *Min, VuVec *Max, TerrainCharacter *Char) {
    int Draw;
    int RandCol;
    int Colour;
    int i;
    int k;

    Draw = GF(0x1e) == 0 || GameDebug.DrawEnabled == 0 ? 0 : 1;
    RandCol = RandomInt(0, 0xffffff);
    if (DAT_006517d4 == 0) {
        if (Char->ClimbWallMode == 0) {
            for (i = 0; i < NumEdgeCollisionSplines; i++) {
                if (EdgeCollisionSpline[i] != NULL && (!EdgeCollisionSpline[i]->NotWater || Char->WalkWaterMode == 0) && (!EdgeCollisionSpline[i]->NotFire || Char->WalkFireMode == 0) &&
                    (!EdgeCollisionSpline[i]->OnlyWater || Char->WalkWaterMode != 0) && (!EdgeCollisionSpline[i]->OnlyFire || Char->WalkFireMode != 0) &&
                    (EdgeCollisionSpline[i]->Shootable == NULL || ((SHOOTABLE *)EdgeCollisionSpline[i]->Shootable)->Active != 0) &&
                    (EdgeCollisionSpline[i]->Puzzle == NULL ||
                     ((EdgeCollisionSpline[i]->PuzzleTurnOn || IsPuzzleCompleted((PUZZLE *)EdgeCollisionSpline[i]->Puzzle) == 0) && (!EdgeCollisionSpline[i]->PuzzleTurnOn || IsPuzzleCompleted((PUZZLE *)EdgeCollisionSpline[i]->Puzzle) != 0))) &&
                    (EdgeCollisionSpline[i]->Message == NULL || ((AIMESSAGE *)EdgeCollisionSpline[i]->Message)->val == 0.0f)) {
                    Colour = 0xff00ff;
                    if (DebugEdgeCollisionSpline == EdgeCollisionSpline[i]) {
                        Colour = RandCol;
                    }
                    if (i == DAT_00604ac4) {
                        Colour = 0xffff00;
                    }
                    AddTerrSegmentsFromSpline(EdgeCollisionSpline[i], Min, Max);
                    if (Draw != 0 && BoxesOverlap(Min, &EdgeCollisionSpline[i]->Max, Max, &EdgeCollisionSpline[i]->Min) != 0) {
                        DrawSpline(EdgeCollisionSpline[i], 0.2f, Colour, Colour, 0, 3);
                    }
                }
            }
        } else if (DAT_00604abc != 0) {
            if (DAT_00604ac0 != -1 && Draw != 0) {
                DrawSpline(ClimbEdgeCollisionSpline[DAT_00604ac0], 0.2f, CLIMBCOLS[DAT_00604ac0], CLIMBCOLS[DAT_00604ac0], 0, 2);
            }
            i = 0;
            k = 0;
            while (i < NumClimbEdgeCollisionSplines) {
                AddTerrSegmentsFromSpline(ClimbEdgeCollisionSpline[i], Min, Max);
                if (DAT_00604ac0 == -1 && Draw != 0) {
                    if (k >= 6) {
                        k = 0;
                    }
                    Colour = DebugEdgeCollisionSpline == ClimbEdgeCollisionSpline[i] ? RandCol : CLIMBCOLS[i];
                    DrawSpline(ClimbEdgeCollisionSpline[i], 0.2f, Colour, CLIMBCOLS[i], 0, 2);
                }
                i++;
                k++;
            }
        }
        if (CurrentContextMoveArea != NULL && CurrentContextMoveArea->EdgeSpline != NULL) {
            AddTerrSegmentsFromSpline(CurrentContextMoveArea->EdgeSpline, Min, Max);
            if (Draw != 0 && BoxesOverlap(Min, &CurrentContextMoveArea->EdgeSpline->Max, Max, &CurrentContextMoveArea->EdgeSpline->Min) != 0) {
                Colour = DebugEdgeCollisionSpline == CurrentContextMoveArea->EdgeSpline ? RandCol : 0xffff00;
                DrawSpline(CurrentContextMoveArea->EdgeSpline, 0.2f, Colour, 0xffff00, 0, 2);
            }
        }
    }
}
