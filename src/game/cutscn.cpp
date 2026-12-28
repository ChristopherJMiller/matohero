#include <new>
#include "cutscn.h"

extern "C" {
#include "nufile.h"
#include "nustring.h"
#include "nufpar.h"
#include "numemblk.h"
#include "gamelib/audio.h"
}
#include "gamesys.h"
#include <string.h>
#include "folded.h"
extern "C" {
#include "nuhgobj.h"
#include "nufile.h"
}
#include "lev.h"
#include "gui/guimaker/guimaker.h"
#include "soundmgr.h"
#include "levelmgr.h"
#include "creaturemgr.h"
#include "scenemgr.h"
#include "charsys/charbase.h"
#include "profile.h"
#include "download.h"
#include "effectsmgr.h"
extern "C" {
#include "nutrig.h"
}
#include "terrchar.h"
#include "player.h"
#include "gameai.h"
#include "camera.h"

#ifdef __clang__
/* cl 7.1 takes the explicit specialization below (FreeAll, 0x41ee50) after its first use
 * (ProcessEvenWhenPaused) and calls it there; clang needs it declared before that use. */
template <> void CSListHdr<CutSfx>::FreeAll();
#endif

/* game/cutscn.cpp (PS2: Bionicle.ps2/cutscn.cpp): 0x41dc40-0x4218b0. */

/* Placeholder globals of other game files. */
extern char *DAT_0064dc80;
extern char *DAT_006509e8;
extern LevelManager *DAT_006517c0;
extern float FRAMETIME;
extern float DEBUG_FRAMETIME;
extern VARIPTR *ParseBufferPtr;
void *Func_49f790(int Size, int Align);
// GLOBAL: BIONICLE 0x648c68
static int DAT_00648c68;
char *readcfgStringAlloc(char *String);
extern "C" int multithreaded;
extern GUIMaker *theGuiMaker;
void NuGScnRemoveEmpty(NUGSCN **ScenePtrPtr);
extern "C" char VFX_CutsceneUnloaded(char *name, NUGCUTSCENE *cut);
extern "C" char VFX_CutsceneLoaded(char *name, NUGCUTSCENE *cut);
extern "C" NUMTX cutscenecammtx;
extern "C" void *NuFilePakLoad(char *fname, VARIPTR *ptr, VARIPTR end, int alignment);
extern "C" int NuFilePakGetItem(void *fph, char *iname);
extern "C" int NuFilePakGetItemInfo(void *fph, int ihandle, void **addr, int *size);
extern "C" NUANIMDATA2 *NuAnimData2LoadBuff(char *file, VARIPTR *buff, VARIPTR *endbuff);
/* Set by NuGCutSceneFixUp: whether it changed anything (0x648c60), and whether to make instances even without a level scene (0x648c64). */
extern int DAT_00648c64;
CutSceneInfo *CreateCutSceneInfo(MemoryBuffer &Mem);
SceneInfo *CreateSceneInfo(MemoryBuffer &Mem);
CharacterInfo *CreateCharacterInfo(MemoryBuffer &Mem);
CutInfo *CreateCutInfo(MemoryBuffer &Mem);
extern "C" int sprintf(char *buffer, const char *format, ...);
extern VARIPTR *DAT_0064ecd0;
extern bh_uintptr_t DAT_0064eccc;
extern int DAT_0064e068;
extern GUIWindow *DAT_0064e06c;
extern int *DAT_0064dc44;
extern float DAT_0064dd28;
extern float DAT_0060106c;
extern FPSPlayer *DAT_00652cbc;
extern "C" void SmartTextSetWidescreen(int enabled);
void CUT_EvalCharacter(instNUGCUTSCENE *icutscene, NUGCUTSCENE *cutscene, instNUGCUTCHAR *icutchar, NUGCUTCHAR *cutchar, float current_frame);
void CUT_DrawCharacter(instNUGCUTSCENE *icutscene, NUGCUTSCENE *cutscene, instNUGCUTCHAR *icutchar, NUGCUTCHAR *cutchar, float current_frame, int paused);
void CUT_SFXUpdate(NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int lpaused);

struct AIMESSAGESYS_s;
extern "C" AIMESSAGE *SetAIMessage(AIMESSAGESYS_s *sys, char *name, float val, AIMESSAGE *message);
extern "C" float GetAIMessage(AIMESSAGESYS_s *sys, char *name, AIMESSAGE *message);

/* The game's AI system's message system (PS2: TheGameAI->MessageSys). */
#define AIMESSAGES (((GameAI *)DAT_0064dc80)->aimessagesys)
/* The level's "LevelComplete" message slot. */
#define LEVELCOMPLETEMSG (DAT_006517c0->m_LevelCompleteMsg)

/* The creature manager and creatures (other files' classes; only what cutscn.cpp calls). */

// GLOBAL: BIONICLE 0x648c50
CutSceneManager *theCutSceneManager;

// GLOBAL: BIONICLE 0x648c54
CutInfo *CutSceneManager::GlobalCutInfo;

// GLOBAL: BIONICLE 0x648c58
CutInfo *CutSceneManager::WeaponCutInfo;

// GLOBAL: BIONICLE 0x648c5c
NUMEMBLK *CutSfx::memblk;

// GLOBAL: BIONICLE 0x648c60
static int DAT_00648c60;

// GLOBAL: BIONICLE 0x648c6c
int CutSceneManager::nTotalCutscenes;

// GLOBAL: BIONICLE 0x648c70
preLoadCSInfo *CutSceneManager::CutsceneArrayData;

// GLOBAL: BIONICLE 0x648c74
preLoadCSDir *CutSceneManager::CutsceneDirData;

// GLOBAL: BIONICLE 0x64ccc8
static char DirBuf[256];

extern int DAT_0337a3b0;

/* The manager's destructor: the cutscene camera is a BaseCamera member (destroyed after the body),
 * its destructor body is 0x402a90. */
// SYNTHETIC: BIONICLE 0x41f050
// CutSceneManager::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x41e520
CutSceneManager::~CutSceneManager() {
    theCutSceneManager = NULL;
}

// FUNCTION: BIONICLE 0x41e570
int CutSceneManager::FindVFXCutsceneID(char *refName) {
    int i;

    for (i = 0; i < nTotalCutscenes; i++) {
        if (NuStrCmp(refName, CutsceneArrayData[i].CutRef) == 0) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x41e5c0
char *CutSceneManager::FindDirectory(int id) {
    preLoadCSDir *dir;

    if (id < 0) {
        return NULL;
    }
    DirBuf[0] = 0;
    for (dir = CutsceneDirData; dir != NULL; dir = dir->Next) {
        NuStrCpy(DirBuf, dir->Dir);
        NuStrCat(DirBuf, CutsceneArrayData[id].CutsceneName);
        if (NuFileExists(DirBuf) != 0) {
            return dir->Dir;
        }
    }
    DirBuf[0] = 0;
    return DirBuf;
}

// FUNCTION: BIONICLE 0x41e640
void CutSceneManager::LoadingGlobal(VARIPTR *ptr, VARIPTR *end, char Slot) {
    CharacterSlot = Slot;
    TempBuffPtr = ptr;
    TempBuffEnd = end;
}

// FUNCTION: BIONICLE 0x41e670
cutcharproxy_s *CutSceneManager::FindProxy(char *name) {
    CUTCHARPROXY *p;

    for (p = &proxys[num_proxys]; p != &proxys[0];) {
        p--;
        if (NuStrICmp(p->name, name) == 0) {
            return p;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41e6c0
int CutSceneManager::FixProxy(char *name, Creature *c) {
    CUTCHARPROXY *p;

    for (p = &proxys[num_proxys]; p != &proxys[0];) {
        p--;
        if (NuStrICmp(p->name, name) == 0) {
            if (c->cdata->CharDef->obj == NULL) {
                return 0;
            }
            p->c = c;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41e730
int CutSceneManager::RemoveProxy(Creature *c) {
    CUTCHARPROXY *p;

    for (p = &proxys[num_proxys]; p != &proxys[0];) {
        p--;
        if (p->c == c) {
            p->c = NULL;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41e7b0
void CutSceneManager::FadeIn(int on) {
    if (m_ShutterMode != 0 && m_FadeinShutterWin != NULL) {
        m_FadeinShutterWin->Activate(0);
        if (on != 0) {
            PlaySfxById(m_ShutterOnSfx, NULL);
        }
        m_ShutterMode = 0;
    } else {
        if (m_FadeinWin != NULL) {
            m_FadeinWin->Activate(on);
        }
        if (m_FadeoutWin != NULL) {
            m_FadeoutWin->ActivateWithoutAnim(0);
        }
    }
}

// FUNCTION: BIONICLE 0x41e820
void CutSceneManager::FadeOut(int on) {
    if (m_ShutterMode != 0 && m_FadeoutShutterWin != NULL) {
        m_FadeinShutterWin->Activate(on);
        if (on != 0) {
            PlaySfxById(m_ShutterOffSfx, NULL);
        }
    } else {
        if (m_FadeinWin != NULL) {
            m_FadeinWin->ActivateWithoutAnim(0);
        }
        if (m_FadeoutWin != NULL) {
            m_FadeoutWin->Activate(on);
        }
    }
}

// FUNCTION: BIONICLE 0x41e900
void CutSceneManager::Triggered(instNUGCUTSCENE *icut) {
    if (icut != NULL && icut->icameras != NULL) {
        if (CutCameraScene != NULL) {
            instNuGCutSceneStop(CutCameraScene);
        }
        CutCameraScene = icut;
        if (NuStrLen(icut->name) != 0) {
            CutCameraSceneName = icut->name;
        }
    }
}

// FUNCTION: BIONICLE 0x41e950
void CutSceneManager::Skip(instNUGCUTSCENE *icut) {
    instNuGCutSceneEnd(icut);
    if (icut == CutCameraScene) {
        if (theSoundManager != NULL) {
            theSoundManager->ClearCutAudio();
        }
        if (GetAIMessage(AIMESSAGES, "LevelComplete", LEVELCOMPLETEMSG) > 0.0f && m_FadeoutEndWin != NULL) {
            m_FadeoutEndWin->Activate(1);
        }
        SetAIMessage(AIMESSAGES, CutCameraSceneName, 2.0f, NULL);
        CutCameraInUseCount = 3;
        CutCameraScene = NULL;
        CutCameraSceneName = NULL;
    }
}

// FUNCTION: BIONICLE 0x41ea10
void CutSceneManager::PostRender(int Param) {
    if (DAT_00648c68 == 0 && bgProc == NULL && bgLoadComplete == 0 && LevelCutInfo != NULL && draw != 0) {
        SetSceneLights();
        NuGCutSceneSysRender(Game.Field3c0);
    }
}

// FUNCTION: BIONICLE 0x41ea50
CutSceneController *CutSceneManager::AllocController() {
    int i;

    for (i = 0; i < 8; i++) {
        if (m_ControlledCutscenes[i].mpCutscene == NULL && m_ControlledCutscenes[i].mpCutsceneWait == NULL &&
            NuStrLen(m_ControlledCutscenes[i].mcUniqueName) == 0) {
            return &m_ControlledCutscenes[i];
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41fbc0
int CutSceneManager::Rewind(instNUGCUTSCENE *icut) {
    if (icut != NULL) {
        instNuGCutScenePlay(icut, 0);
        Triggered(icut);
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41fbf0
void CutSceneManager::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    if (Game.Field3c0 != 0) {
        m_CutSfxList.FreeAll();
    }
    if (draw != 0) {
#if defined(__clang__) && !defined(BH_NO_CUTSCENE_STEP_CAP)
        /* Port builds (docs/linux.md 1.26): the original steps every cutscene by the raw frame time, uncapped (this
         * is the only call that steps them), so one long frame takes a short cutscene past its end in one update.
         * At Stronghold2's start a frame of more than about 2.2 s ends 01_liftArrives (66 frames) at once and drops
         * the player out of the level, whose world is then not drawn. The step is capped at 0.5 s, the cap that
         * CalcFrameTimes puts on FRAMETIME in play: a frame longer than that leaves the cutscenes behind their sound
         * by the rest. BH_NO_CUTSCENE_STEP_CAP (a scratch build's -D) keeps the original's step. */
        NuGCutSceneSysUpdate(Game.Field3c0, 0, DEBUG_FRAMETIME > 0.5f ? 0.5f : DEBUG_FRAMETIME);
#else
        NuGCutSceneSysUpdate(Game.Field3c0, 0, DEBUG_FRAMETIME);
#endif
    }
}

// FUNCTION: BIONICLE 0x41fc30
void CutSceneManager::ExitLevel(leveldata_s *Lev, int Completed) {
    PUZZLE *puzz;
    PUZZLESEGMENT *seg;
    int i;
    int j;

    m_PendingCutscene.icut = NULL;
    m_PendingCutscene.mtx = NULL;
    m_PendingCutscene.forwards = 1;
    m_PendingCutscene.jump_to_end = 0;
    m_PendingCutscene.reset = 0;
    m_PendingCutscene.waitatend = 0;
    if (((leveldata_s *)DAT_006509e8)->LevelCutscenes != NULL) {
        ((leveldata_s *)DAT_006509e8)->LevelCutscenes->Release();
    }
    for (i = 0; i < 8; i++) {
        m_ControlledCutscenes[i].Reset();
    }
    if (Game.GenFlags[0x6c] == 0) {
        PUZZLE *first = ((leveldata_s *)DAT_006509e8)->LevelControl.PuzzleRef;
        if (first != NULL) {
            puzz = first;
            do {
                seg = puzz->PuzzleSegment;
                if (seg != NULL) {
                    do {
                        for (j = 0; j < 6; j++) {
                            if (seg->InstCutScenes->RefCuts[j] != NULL) {
                                ClearLinkedCutSceneMusic((instNUGCUTSCENE *)seg->InstCutScenes->RefCuts[j]);
                                instNuGCutSceneDestroy((instNUGCUTSCENE *)seg->InstCutScenes->RefCuts[j]);
                                seg->InstCutScenes->RefCuts[j] = NULL;
                            }
                        }
                        seg->ICut = NULL;
                        seg = seg->Next;
                    } while (seg != NULL);
                }
                if (puzz->RefCutScene != NULL) {
                    NuGCutSceneDestroy(puzz->RefCutScene);
                }
                puzz->RefCutScene = NULL;
                puzz = puzz->Next;
            } while (puzz != NULL);
        }
    }
    LevelCutInfo = NULL;
    ((leveldata_s *)DAT_006509e8)->LevelCutscenes = NULL;
    CutCameraScene = NULL;
    CutCameraSceneName = NULL;
}

// FUNCTION: BIONICLE 0x41fda0
void CutSceneManager::Reset() {
    int i;

    set_cutscenecammtx = 0;
    if (((leveldata_s *)DAT_006509e8)->LevelCutscenes != NULL) {
        ((leveldata_s *)DAT_006509e8)->LevelCutscenes->Reset();
    }
    for (i = 0; i < 8; i++) {
        m_ControlledCutscenes[i].Reset();
    }
}

// FUNCTION: BIONICLE 0x41ec00
void CutSceneController::SetCreatureSet(int iSet) {
    mpCreatureSet = iSet > 0 && iSet < 33 ? &theCreatureManager->m_CreatureSets[iSet] : NULL;
}

// FUNCTION: BIONICLE 0x41ec30
void CutSceneController::SetMessage(char *pcMessage, float fVal) {
    NuStrNCpy(mcMessage, pcMessage, 15);
    mfMessageVal = fVal;
}

// FUNCTION: BIONICLE 0x41e890
int CutSceneManager::SetPreseekCutscene(instNUGCUTSCENE *icut, VuMtx *mtx, int forwards, int waitatend, int reset, int jump_to_end, int id, int streamed, int cut_none) {
    m_PendingCutscene.icut = icut;
    m_PendingCutscene.mtx = mtx;
    m_PendingCutscene.forwards = forwards;
    m_PendingCutscene.waitatend = waitatend;
    m_PendingCutscene.reset = reset;
    m_PendingCutscene.jump_to_end = jump_to_end;
    m_PendingCutscene.id = id;
    m_PendingCutscene.streamed = streamed;
    m_PendingCutscene.cut_none = cut_none;
    return 1;
}

// FUNCTION: BIONICLE 0x41eaa0
CutSceneController *CutSceneManager::FindController(char *pcUniqueName) {
    int i;

    for (i = 0; i < 8; i++) {
        if (m_ControlledCutscenes[i].Used() && NuStrICmp(m_ControlledCutscenes[i].mcUniqueName, pcUniqueName) == 0) {
            return &m_ControlledCutscenes[i];
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41eb10
CutSceneController *CutSceneManager::FindController(instNUGCUTSCENE *pCut) {
    int i;

    for (i = 0; i < 8; i++) {
        if (m_ControlledCutscenes[i].Used() && m_ControlledCutscenes[i].mpCutscene == pCut) {
            return &m_ControlledCutscenes[i];
        }
    }
    return NULL;
}

static inline char *CutsceneRefName(int id) {
    if (id >= 0 && id <= CutSceneManager::nTotalCutscenes) {
        return CutSceneManager::CutsceneArrayData[id].CutRef;
    }
    return NULL;
}

static inline NUGCUTSCENE *CutscenePtr(int id) {
    if (id >= 0 && id <= CutSceneManager::nTotalCutscenes) {
        return CutSceneManager::CutsceneArrayData[id].CutPtr;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41eb70
void fnGetCutsceneInfo(int id, char **name, bh_intptr_t *info) {
    *name = (id >= 0 && id <= CutSceneManager::nTotalCutscenes) ? CutSceneManager::CutsceneArrayData[id].CutRef : NULL;
    *info = (bh_intptr_t)CutscenePtr(id);
}

// FUNCTION: BIONICLE 0x41ebc0
void fnGetCutsceneName(int id, char **name) {
    *name = CutsceneRefName(id);
}

// FUNCTION: BIONICLE 0x41ebf0
int fnGetNumCutscenes() {
    return CutSceneManager::nTotalCutscenes;
}

// FUNCTION: BIONICLE 0x4216d0
char fnRequestCutscene(char *name) {
    return theCutSceneManager->LoadVFXCutscene(name);
}

// FUNCTION: BIONICLE 0x41fe30
CutSceneController *CutSceneManager::AllocUniqueController(char *pcUniqueName) {
    CutSceneController *pCont;
    int i;

    for (i = 0; i < 8; i++) {
        if (m_ControlledCutscenes[i].Used() && NuStrLen(m_ControlledCutscenes[i].mcUniqueName) != 0 &&
            NuStrICmp(m_ControlledCutscenes[i].mcUniqueName, pcUniqueName) == 0) {
            return &m_ControlledCutscenes[i];
        }
    }
    pCont = AllocController();
    if (pCont != NULL) {
        NuStrNCpy(pCont->mcUniqueName, pcUniqueName, 15);
        return pCont;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41ee90
CutSceneInfo *CutInfo::FindCutSceneInfo(char *name) {
    CutSceneInfo *csi;

    for (csi = cutSceneInfo.head; csi != NULL; csi = csi->next) {
        if (NuStrICmp(name, csi->name) == 0) {
            return csi;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41eed0
NUGSCN *CutInfo::FindScene(char *file) {
    SceneInfo *si;

    for (si = sceneInfo.head; si != NULL; si = si->next) {
        if (NuStrICmp(file, si->file) == 0) {
            return si->gscene;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41ef10
NUHGOBJ *CutInfo::FindCharacter(char *name) {
    CharacterInfo *ci;

    for (ci = characterInfo.head; ci != NULL; ci = ci->next) {
        if (NuStrICmp(name, ci->name) == 0) {
            return ci->obj;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41ef50
NUGCUTSCENE *CutInfo::FindCutScene(char *name) {
    CutSceneInfo *csi;

    for (csi = cutSceneInfo.head; csi != NULL; csi = csi->next) {
        if (NuStrICmp(name, csi->name) == 0) {
            return csi->gcutscene;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41f020
void CutInfo::Reset() {
    CutSceneInfo *csi;

    for (csi = cutSceneInfo.head; csi != NULL; csi = csi->next) {
        if (csi->gcutscene != NULL && csi->inst != NULL) {
            instNuGCutSceneReset(csi->inst);
        }
    }
}

// FUNCTION: BIONICLE 0x41f9e0
NUGSCN *CutSceneManager::FindScene(char *name) {
    NUGSCN *scene;

    scene = NULL;
    if (GlobalCutInfo != NULL && GlobalCutInfo->loaded != 0) {
        scene = GlobalCutInfo->FindScene(name);
        if (scene != NULL) {
            return scene;
        }
    }
    if (LevelCutInfo != NULL && LevelCutInfo->loaded != 0) {
        scene = LevelCutInfo->FindScene(name);
        if (scene != NULL) {
            return scene;
        }
    }
    if (WeaponCutInfo->loaded != 0) {
        scene = WeaponCutInfo->FindScene(name);
    }
    return scene;
}

// FUNCTION: BIONICLE 0x41fa40
NUGCUTSCENE *CutSceneManager::FindCutScene(char *name) {
    NUGCUTSCENE *cut;

    cut = NULL;
    if (GlobalCutInfo != NULL && GlobalCutInfo->loaded != 0) {
        cut = GlobalCutInfo->FindCutScene(name);
        if (cut != NULL) {
            return cut;
        }
    }
    if (LevelCutInfo != NULL && LevelCutInfo->loaded != 0) {
        cut = LevelCutInfo->FindCutScene(name);
        if (cut != NULL) {
            return cut;
        }
    }
    if (WeaponCutInfo != NULL && LevelCutInfo->loaded != 0) {
        cut = WeaponCutInfo->FindCutScene(name);
    }
    return cut;
}

// FUNCTION: BIONICLE 0x41fae0
int CutSceneManager::StartPlayingCutscene(instNUGCUTSCENE *icut, VuMtx *mtx, int forwards, int waitatend, int reset, int jump_to_end) {
    if (icut != NULL) {
        if (reset != 0) {
            instNuGCutSceneReset(icut);
        }
        if ((forwards == 0 && reset != 0) || jump_to_end != 0) {
            instNuGCutSceneJumpToEnd(icut);
            if (jump_to_end != 0) {
                return 1;
            }
        }
        FirstCutsceneOfLevelTriggered = 1;
        instNuGCutSceneWaitAtEnd(icut, waitatend);
        instNuGCutScenePlay(icut, forwards);
        Triggered(icut);
        if (icut->cutscene->cameras != NULL) {
            DAT_006517c0->WaitIntroCutscene = 0;
            theGuiMaker->CloseAllWindowsImmediately(m_FadeinShutterWin);
            FadeIn(1);
            if (theSoundManager != NULL && MusicState() == 11) {
                theSoundManager->PreSeekMusicForAfterCutscene();
            }
        }
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41e4a0
instNUGCUTSCENE *CutSceneInfo::GetLevelCutSceneInst(MemoryBuffer &Mem) {
    NUGSCN *scene;
    int debris;
    VARIPTR *buff;

    if (gcutscene != NULL) {
        if (inst != NULL) {
            return inst;
        }
        if (lastminutefixup) {
            scene = NULL;
            if (sceneinfo != NULL) {
                scene = sceneinfo->gscene;
            }
            if (TheEffectsManager != NULL) {
                debris = TheEffectsManager->ParticlePage;
            } else {
                debris = 0;
            }
            if (scene == NULL) {
                scene = ((leveldata_s *)DAT_006509e8)->Scene;
            }
            NuGCutSceneFixUp(gcutscene, scene, NULL, debris);
            buff = Mem.MemPtr;
            inst = instNuGCutSceneCreate(gcutscene, NULL, NULL, name, buff, multithreaded);
            return inst;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41e780
CUTSCENE *CutSceneManager::Find(bh_uintptr_t Node) {
    if (LevelCutInfo != NULL && LevelCutInfo->loaded != 0) {
        return (CUTSCENE *)((CutSceneInfo *)Node)->GetLevelCutSceneInst((MemoryBuffer &)LevelCutInfo->Mem);
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41faa0
instNUGCUTSCENE *CutSceneManager::FindCutSceneInst(char *name) {
    CutSceneInfo *csi;

    if (LevelCutInfo != NULL && LevelCutInfo->loaded != 0) {
        csi = LevelCutInfo->FindCutSceneInfo(name);
        if (csi != NULL) {
            return csi->GetLevelCutSceneInst((MemoryBuffer &)LevelCutInfo->Mem);
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x420290
int CutSceneManager::Play(CUTSCENE *Cs, VuMtx *mtx, int forwards, int waitatend, int reset, int jump_to_end, char *audio_name, int sfxid, VuVec *sfxpos, int cut_none) {
    instNUGCUTSCENE *icut;
    int id;
    int streamed;
    CutSfx *sfx;

    icut = (instNUGCUTSCENE *)Cs;
    if (icut != NULL) {
        m_ShutterMode = 0;
        m_FadeTimer = 0.0f;
        m_PreseekTimeout = 0.0f;
        m_CamPanning = 0;
        id = -1;
        streamed = 0;
        ((LevelManager *)DAT_006517c0)->DisableCutsceneTriggerSplines(icut->name);
        if (icut->cutscene->cameras != NULL && jump_to_end == 0) {
            if (Func_405800() != 0) {
                return 0;
            }
            // STRING: BIONICLE 0x5c9470
            if (NuStrIStr(icut->name, "campan") != 0) {
                m_ShutterMode = 1;
                m_FadeTimer = 0.5f;
                m_CamPanning = 1;
            } else {
                if (FirstCutsceneOfLevelPlayed != 0) {
                    m_FadeTimer = 0.3f;
                }
            }
            FadeOut(1);
        }
        if (audio_name != NULL && theSoundManager != NULL && jump_to_end == 0) {
            id = GetSfxId(audio_name);
            if (id >= 0) {
                streamed = 0;
                m_FadeTimer = 0.01f;
            } else {
                id = theSoundManager->FindStreamByName(audio_name);
                if (id >= 0) {
                    streamed = 1;
                    m_PreseekTimeout = 9.0f;
                    if (MusicState() != 4 && MusicState() != 0) {
                        SoundStopMusic();
                    }
                    SetPreSeekStartPoint(0.0f);
                    MusicPreSeek(id);
                }
            }
        }
        if (sfxid >= 0 && sfxpos != NULL) {
            sfx = (CutSfx *)NuMemBlkAlloc(CutSfx::memblk);
            if (sfx != NULL) {
                memset(sfx, 0, sizeof(CutSfx));
                sfx->next = NULL;
                sfx->prev = NULL;
                sfx->icut = icut;
                sfx->sfxid = sfxid;
                sfx->pos = *sfxpos;
                sfx->next = NULL;
                sfx->prev = m_CutSfxList.tail;
                if (m_CutSfxList.tail != NULL) {
                    m_CutSfxList.tail->next = sfx;
                }
                m_CutSfxList.tail = sfx;
                if (m_CutSfxList.head == NULL) {
                    m_CutSfxList.head = sfx;
                }
                m_CutSfxList.m_count++;
            }
        }
        if (!(m_FadeTimer > 0.0f) && !(m_PreseekTimeout > 0.0f)) {
            StartPlayingCutscene(icut, mtx, forwards, waitatend, reset, jump_to_end);
            return 1;
        }
        SetPreseekCutscene(icut, mtx, forwards, waitatend, reset, jump_to_end, id, streamed, cut_none);
        return 0;
    } else {
        return 0;
    }
}

// FUNCTION: BIONICLE 0x420bc0
int CutSceneManager::Func_420bc0(char *Name, VuMtx *Mtx, int Forwards, int WaitAtEnd, int Reset, int a, char *b) {
    CutSceneInfo *csi;
    instNUGCUTSCENE *icut;

    if (Name != NULL) {
        CutInfo *&info = theCutSceneManager->LevelCutInfo;

        if (info != NULL && info->loaded != 0) {
            csi = info->FindCutSceneInfo(Name);
            if (csi != NULL) {
                icut = csi->GetLevelCutSceneInst((MemoryBuffer &)info->Mem);
                if (icut != NULL) {
                    return Play((CUTSCENE *)icut, Mtx, Forwards, WaitAtEnd, Reset, a, b, -1, NULL, 0);
                }
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41f720
int CutSceneManager::RemoveDependancies(int DepType, bh_intptr_t Id) {
    if (DepType == 2) {
        return RemoveProxy((Creature *)Id);
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41f740
CutSceneInfo *CutSceneManager::FindPlayerCutScene(char *name, char creat) {
    CutSceneInfo *csi;

    if (WeaponCutInfo != NULL) {
        for (csi = WeaponCutInfo->cutSceneInfo.head; csi != NULL; csi = csi->next) {
            if (NuStrCmp(csi->name, name) == 0 && creat == csi->CreatureType) {
                return csi;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41f7a0
CutSceneInfo *CutSceneManager::FindNonPlayerCutScene(char *name, char creat) {
    CutSceneInfo *csi;

    if (WeaponCutInfo != NULL) {
        for (csi = WeaponCutInfo->cutSceneInfo.head; csi != NULL; csi = csi->next) {
            if (NuStrCmp(csi->name, name) == 0 && creat != csi->CreatureType) {
                return csi;
            }
        }
    }
    if (GlobalCutInfo != NULL) {
        for (csi = GlobalCutInfo->cutSceneInfo.head; csi != NULL; csi = csi->next) {
            if (NuStrCmp(csi->name, name) == 0 && creat != csi->CreatureType) {
                return csi;
            }
        }
    }
    if (LevelCutInfo != NULL) {
        for (csi = LevelCutInfo->cutSceneInfo.head; csi != NULL; csi = csi->next) {
            if (NuStrCmp(csi->name, name) == 0 && creat != csi->CreatureType) {
                return csi;
            }
        }
    }
    return NULL;
}

/* PS2 member 0x402190 (inline on PC): the AI's creature's hgobj, or NULL. */
static __inline NUHGOBJ *FindCharacterFromAIName(char *name) {
    NUHGOBJ *hgobj;
    creaturedata_s *c;

    hgobj = NULL;
    if (DAT_0064dc80 != NULL) {
        c = ((GameAI *)DAT_0064dc80)->FindAIByName(name);
        if (c != NULL) {
            hgobj = c->CharDef->obj;
        }
    }
    return hgobj;
}

// FUNCTION: BIONICLE 0x41f990
void CutSceneManager::CheckProxies() {
    CUTCHARPROXY *p;

    for (p = &proxys[num_proxys]; p != &proxys[0];) {
        p--;
        p->gobj = FindCharacterFromAIName(p->name);
    }
}

// FUNCTION: BIONICLE 0x41fed0
void CutSceneController::SetCutscene(char *pcCutscene, float fTimer) {
    CutInfo *&info = theCutSceneManager->LevelCutInfo;
    CutSceneInfo *csi;
    instNUGCUTSCENE *icut;
    NUGCUTLOCATORSYS *locsys;
    char *type;
    int i;
    int j;

    if (info == NULL || info->loaded == 0 || (csi = info->FindCutSceneInfo(pcCutscene)) == NULL) {
        icut = NULL;
    } else {
        icut = csi->GetLevelCutSceneInst((MemoryBuffer &)info->Mem);
    }
    mpCutscene = icut;
    mfTimerInit = fTimer;
    if (icut != NULL && icut->cutscene != NULL) {
        locsys = icut->cutscene->locators;
        if (locsys != NULL) {
            for (i = 0; i < locsys->nlocators; i++) {
                type = *(char **)&locsys->locator_types[locsys->locators[i].locator_type];
                // STRING: BIONICLE 0x5c9448
                if (NuStrIStr(type, "aiLock") != 0) {
                    for (j = 0; j < 4; j++) {
                        if (AIMagnetLocIx[j] == -1) {
                            (VuMtx &)AIMagnetMtx[j] = *(VuMtx *)&locsys->locators[i];
                            AIMagnetLocIx[j] = i;
                            break;
                        }
                    }
                } else if (NuStrIStr(type, "aiQuery") != 0) {
                    AIQueryMtx = *(VuMtx *)&locsys->locators[i];
                    AIQueryLocIx = i;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x420010
void CutSceneController::SetCutsceneWait(char *pcCutsceneWait) {
    CutInfo *&info = theCutSceneManager->LevelCutInfo;
    CutSceneInfo *csi;

    mpCutsceneWait = (info != NULL && info->loaded != 0 && (csi = info->FindCutSceneInfo(pcCutsceneWait)) != NULL)
                         ? csi->GetLevelCutSceneInst((MemoryBuffer &)info->Mem)
                         : NULL;
}

/* A preload folder's record: 8 bytes where pointers are 4 (the original's literal). Where they are 8 its Next went
 * over the first 8 bytes of the folder's name, carved next (docs/64bit.md 13). */
typedef char check_preLoadCSDir_size[BH_LAYOUT32(sizeof(preLoadCSDir) == 8) ? 1 : -1];

// FUNCTION: BIONICLE 0x41ec60
void CutSceneManager::xfnDir(NUFPAR *fp) {
    preLoadCSDir *curDir;

    curDir = (preLoadCSDir *)Func_49f790(sizeof(preLoadCSDir), 16);
    NuFParGetWord(fp);
    curDir->Dir = readcfgStringAlloc(fp->wbuff);
    curDir->Next = CutsceneDirData;
    CutsceneDirData = curDir;
}

/* The "END" of the list: folded with CShopRoom::End (0x434670). */
void CutSceneManager::xfnEnd(NUFPAR *fp) {
    NuFParPopCom(fp);
}

// FUNCTION: BIONICLE 0x41eca0
void CutSceneManager::xfnCutscene(NUFPAR *fp) {
    int scanning;

    scanning = 2;
    NuFParGetWord(fp);
    CutsceneArrayData[nTotalCutscenes].CutRef = readcfgStringAlloc(fp->wbuff);
    do {
        NuFParGetWord(fp);
        if (NuStrIStr(fp->wbuff, ".cu2") != 0) {
            CutsceneArrayData[nTotalCutscenes].CutsceneName = readcfgStringAlloc(fp->wbuff);
        } else if (NuStrIStr(fp->wbuff, ".ghg") != 0) {
            CutsceneArrayData[nTotalCutscenes].CharacterName = readcfgStringAlloc(fp->wbuff);
        } else if (NuStrIStr(fp->wbuff, ".gsc") != 0) {
            CutsceneArrayData[nTotalCutscenes].SceneName = readcfgStringAlloc(fp->wbuff);
        } else if (*fp->wbuff == '\0') {
            scanning--;
        }
    } while (scanning != 0);
    nTotalCutscenes++;
}

/* The table holds 0x100 cutscenes: cl's 0x1400 bytes, more where pointers are 8 bytes (docs/64bit.md 5, step 11). */
typedef char check_preLoadCSInfo_size[BH_LAYOUT32(sizeof(preLoadCSInfo) == 0x14) ? 1 : -1];

// FUNCTION: BIONICLE 0x41edb0
void CutSceneManager::xfnCutsceneList(NUFPAR *fp) {
    if (CutsceneArrayData == NULL) {
        CutsceneArrayData = (preLoadCSInfo *)((ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf);
        ParseBufferPtr->intaddr = (ParseBufferPtr->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
        ParseBufferPtr->intaddr += 0x100 * sizeof(preLoadCSInfo);
        memset(CutsceneArrayData, 0, 0x100 * sizeof(preLoadCSInfo));
        nTotalCutscenes = 0;
        NuFParPushCom(fp, CutList_com);
    }
}

/* The CUTSCENELIST block's keywords. */
// GLOBAL: BIONICLE 0x5fa474
NUFPCOMJMP CutSceneManager::CutList_com[3] = {
    // STRING: BIONICLE 0x5c9348
    {"DIR", CutSceneManager::xfnDir},
    {"CUTSCENE", CutSceneManager::xfnCutscene},
    {"END", CutSceneManager::xfnEnd},
};

// FUNCTION: BIONICLE 0x4201e0
void CutSceneManager::LoadFunc(CutInfo *info, int bgload, NUGSCN *levelscene) {
    int bMemWatch;

    bMemWatch = 1;
    info->loaded = 1;
    if (Game.MemoryWatchCurrent == NULL || Game.MemoryWatchCurrent->MemUsed != -1) {
        bMemWatch = 0;
    }
    if (bMemWatch) {
        // STRING: BIONICLE 0x5c9468
        Game.MemWatchStart("Scenes");
    }
    LoadScenes(info);
    if (bMemWatch) {
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5c945c
        Game.MemWatchStart("Characters");
    }
    LoadCharacters(info);
    if (bMemWatch) {
        Game.MemWatchStop();
        // STRING: BIONICLE 0x5c9450
        Game.MemWatchStart("CutScenes");
    }
    LoadCutScenes(info, bgload, levelscene);
    if (bMemWatch) {
        Game.MemWatchStop();
    }
}

/* Whether a loaded cutscene set already has this scene's file (0x41f060: it also takes the loaded scene). */
// FUNCTION: BIONICLE 0x41f060
bool CutSceneManager::ScenePresent(CutInfo *Info, SceneInfo *Scene) {
    SceneInfo *si;

    if (Info != NULL && Scene != NULL) {
        for (si = Info->sceneInfo.head; si != NULL; si = si->next) {
            if (si->Loaded != 0 && NuStrCmp(si->file, Scene->file) == 0) {
                Scene->gscene = si->gscene;
                Scene->Loaded = 1;
                return true;
            }
        }
        return false;
    }
    return false;
}

// FUNCTION: BIONICLE 0x41f200
void CutSceneManager::LoadCharacters(CutInfo *info) {
    CharacterInfo *ci;

    for (ci = info->characterInfo.head; ci != NULL; ci = ci->next) {
        if (ci->loaded == 0) {
            if (ci->OverrideBuff != NULL) {
                ci->obj = NuGHGRead(ci->file, ci->OverrideBuff, ci->OverrideBuffEnd);
            } else {
                ci->obj = NuGHGRead(ci->file, info->Mem.MemPtr, *info->Mem.MemEnd);
            }
            ci->loaded = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x41f0c0
void CutSceneManager::LoadScenes(CutInfo *info) {
    SceneInfo *si;
    int bMemWatch;
    int old;

    si = info->sceneInfo.head;
    if (!(Game.MemoryWatchCurrent == NULL || Game.MemoryWatchCurrent->MemUsed != -1)) {
        bMemWatch = 1;
    } else {
        bMemWatch = 0;
    }
    for (; si != NULL; si = si->next) {
        if (!(si->Loaded == 0 &&
            (info == GlobalCutInfo || info == WeaponCutInfo || Game.GenFlags[0x6c] != 0 ||
             (!ScenePresent(WeaponCutInfo, si) && !ScenePresent(GlobalCutInfo, si) && !ScenePresent(LevelCutInfo, si))))) {
            continue;
        }
        if (bMemWatch) {
            Game.MemWatchStart(si->file);
        }
        if (si->NoLoad == 0) {
            if (si->OverrideBuff != NULL) {
                si->gscene = NuGScnRead(si->OverrideBuff, si->OverrideBuffEnd, si->file);
            } else {
                si->gscene = NuGScnRead(info->Mem.GetMemPtr(), *info->Mem.GetMemEnd(), si->file);
            }
            if (si->gscene == NULL) {
                NuFileSize(si->file);
            }
            old = DAT_0337a3b0;
            DAT_0337a3b0 = 1;
            ((void (*)(NUGSCN *))NuEmptyFolded)(si->gscene);
            DAT_0337a3b0 = old;
            si->Loaded = 1;
        }
        if (!bMemWatch) {
            continue;
        }
        Game.MemWatchStop();
    }
}

/* A node out of a list (0x41ee10: one copy for the three node types). */
// FUNCTION: BIONICLE 0x41ee10
void CSListRaw::RemoveNode(CSNode *node) {
    if (node->next != NULL) {
        node->next->prev = node->prev;
    } else {
        tail = node->prev;
    }
    if (node->prev != NULL) {
        node->prev->next = node->next;
    } else {
        head = node->next;
    }
    node->next = NULL;
    node->prev = NULL;
    m_count--;
}

// FUNCTION: BIONICLE 0x41ee50
template <> void CSListHdr<CutSfx>::FreeAll() {
    CutSfx *node;
    CutSfx *cur;

    node = head;
    while (node != NULL) {
        cur = node;
        node = node->next;
        NuMemBlkFree(CutSfx::memblk, cur);
    }
    m_count = 0;
    head = NULL;
    tail = NULL;
}

// FUNCTION: BIONICLE 0x41ef90
void CutInfo::Release() {
    SceneInfo *si;
    CharacterInfo *ci;
    CutSceneInfo *csi;

    for (si = sceneInfo.head; si != NULL; si = si->next) {
        NuGScnRemoveEmpty(&si->gscene);
        si->gscene = NULL;
    }
    for (ci = characterInfo.head; ci != NULL; ci = ci->next) {
        if (ci->obj != NULL) {
            NuHGobjDestroy(ci->obj);
        }
        ci->obj = NULL;
    }
    for (csi = cutSceneInfo.head; csi != NULL; csi = csi->next) {
        if (csi->gcutscene != NULL) {
            VFX_CutsceneUnloaded(csi->name, csi->gcutscene);
            NuGCutSceneDestroy(csi->gcutscene);
            csi->gcutscene = NULL;
            if (csi->inst != NULL) {
                instNuGCutSceneDestroy(csi->inst);
            }
            csi->inst = NULL;
        }
    }
    loaded = 0;
}

// FUNCTION: BIONICLE 0x41f880
bool CutSceneManager::RemoveWeaponCSI(CutSceneInfo *refcsi) {
    CharacterInfo *ci;
    SceneInfo *si;

    if (WeaponCutInfo == NULL) {
        return false;
    }
    VFX_CutsceneUnloaded(refcsi->name, refcsi->gcutscene);
    if (refcsi->gcutscene != NULL) {
        NuGCutSceneDestroy(refcsi->gcutscene);
    }
    if (refcsi->next != NULL || refcsi->prev != NULL || WeaponCutInfo->cutSceneInfo.head == refcsi) {
        WeaponCutInfo->cutSceneInfo.Unlink(refcsi);
    }
    ci = refcsi->charinfo;
    if (ci != NULL) {
        if (ci->next != NULL || ci->prev != NULL || WeaponCutInfo->characterInfo.head == ci) {
            WeaponCutInfo->characterInfo.Remove(ci);
        }
        if (refcsi->charinfo->obj != NULL) {
            NuHGobjDestroy(refcsi->charinfo->obj);
        }
    }
    if (refcsi->sceneinfo != NULL) {
        if (refcsi->sceneinfo->gscene != NULL) {
            NuGScnRemove(refcsi->sceneinfo->gscene);
        }
        si = refcsi->sceneinfo;
        if (si->next != NULL || si->prev != NULL || WeaponCutInfo->sceneInfo.head == si) {
            WeaponCutInfo->sceneInfo.Remove(si);
        }
    }
    return true;
}

// FUNCTION: BIONICLE 0x421230
void CutSceneManager::LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End) {
    CutInfo *info;
    NUGSCN *levelscene;

    num_proxys = 0;
    memset(proxys, 0, sizeof(proxys));
    m_CutSfxList.FreeAll();
    if (((leveldata_s *)DAT_006509e8)->LevelCutscenes != NULL) {
        usepakfile = 1;
        // STRING: BIONICLE 0x5c9488
        Game.MemWatchStart("Level Cutscenes");
        ((leveldata_s *)DAT_006509e8)->LevelCutscenes->Mem.Init(DAT_0064ecd0, (VARIPTR *)&DAT_0064eccc);
        levelscene = Lev->Scene;
        LoadFunc(LevelCutInfo = Lev->LevelCutscenes, 0, levelscene);
        Game.MemWatchStop();
        usepakfile = 0;
    }
    FirstCutsceneOfLevelPlayed = 0;
    FirstCutsceneOfLevelTriggered = 0;
    TimeInLevel = 0.0f;
}

// FUNCTION: BIONICLE 0x420500
void CutSceneController::Process() {
    int bState;
    int bTimerKick;
    NUANIMTIME atime;
    NUGCUTLOCATOR *loc;
    Creature *cr;
    int j;
    char cBuffer[16];

    bTimerKick = 0;
    if (mfTimerInit != 0.0f && mfTimer == 0.0f) {
        if (mpCutsceneWait != NULL) {
            bState = mpCutsceneWait->is_finished;
            if (bState && !bDBCutsceneFinished) {
                bTimerKick = 1;
            }
            bDBCutsceneFinished = bState;
        } else if (mpCreatureSet != NULL) {
            bState = mpCreatureSet->NumAlive == mpCreatureSet->TotalMembers && mpCreatureSet->State == 1 ? 1 : 0;
            if (bState && !bDBSetFullAndActive) {
                bTimerKick = 1;
            }
            bDBSetFullAndActive = bState;
        }
        if (bTimerKick) {
            mfTimer = mfTimerInit;
        }
    }
    if (mfTimer != 0.0f) {
        mfTimer = mfTimer - FRAMETIME > 0.0f ? mfTimer - FRAMETIME : 0.0f;
        if (mfTimer <= 0.0f) {
            memset(AIMagnetCreature, 0, sizeof(AIMagnetCreature));
            if (NuStrLen(mcMessage) != 0) {
                SetAIMessage(AIMESSAGES, mcMessage, mfMessageVal, NULL);
            }
            if (mpCutscene != NULL) {
                theCutSceneManager->Play((CUTSCENE *)mpCutscene, NULL, 1, 0, 1, 0, NULL, -1, NULL, 0);
            }
        }
    }
    if (mpCutscene != NULL && mpCutscene->is_playing) {
        for (j = 0; j < 4; j++) {
            if (AIMagnetLocIx[j] >= 0) {
                loc = &mpCutscene->cutscene->locators->locators[AIMagnetLocIx[j]];
                if (loc != NULL && loc->anim != NULL) {
                    NuAnimData2CalcTime(loc->anim, mpCutscene->eval_frame, &atime);
                    NuGCutLocatorCalcMtx(loc, mpCutscene->eval_frame, (NUMTX *)&AIMagnetMtx[j], &atime);
                }
                if ((cr = AIMagnetCreature[j]) == NULL) {
                    // STRING: BIONICLE 0x5c9478
                    sprintf(cBuffer, "aiLock_%x", j + 1);
                    AIMagnetCreature[j] = theCreatureManager->FindNamedCreature(cBuffer);
                    cr = AIMagnetCreature[j];
                    if (cr == NULL) {
                        continue;
                    }
                }
                cr->MagnetiseToPoint(&AIMagnetMtx[j]);
            }
        }
        if (AIQueryLocIx >= 0) {
            loc = &mpCutscene->cutscene->locators->locators[AIQueryLocIx];
            if (loc != NULL && loc->anim != NULL) {
                NuAnimData2CalcTime(loc->anim, mpCutscene->eval_frame, &atime);
                NuGCutLocatorCalcMtx(loc, mpCutscene->eval_frame, (NUMTX *)&AIQueryMtx, &atime);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x41d960
char *MemoryBuffer::MemAllocString(char *String) {
    unsigned int size;
    char *p;

    size = NuStrLen(String) + 1;
    p = NULL;
    if (size < MemEnd->intaddr - MemPtr->intaddr) {
        p = MemPtr->s8;
        MemPtr->intaddr += size;
        memset(p, 0, size);
        Allocated += size;
        Remaining -= size;
        if (p != NULL) {
            NuStrCpy(p, String);
        }
    }
    return p;
}

// FUNCTION: BIONICLE 0x4207c0
CutSceneInfo *CreateCutSceneInfo(MemoryBuffer &Mem) {
    CutSceneInfo *p;
    CutSceneInfo *obj;

    p = NULL;
    if (sizeof(CutSceneInfo) < Mem.MemEnd->intaddr - Mem.MemPtr->intaddr) {
        Mem.MemPtr->intaddr = (Mem.MemPtr->intaddr + 15) & ~15;
        obj = (CutSceneInfo *)Mem.MemPtr->s8;
        Mem.MemPtr->intaddr += sizeof(CutSceneInfo);
        memset(obj, 0, sizeof(CutSceneInfo));
        Mem.Allocated += sizeof(CutSceneInfo);
        Mem.Remaining -= sizeof(CutSceneInfo);
        if (obj != NULL) {
            obj->next = NULL;
            obj->prev = NULL;
            p = obj;
        }
    }
    return p;
}

// FUNCTION: BIONICLE 0x420830
SceneInfo *CreateSceneInfo(MemoryBuffer &Mem) {
    SceneInfo *p;
    SceneInfo *obj;

    p = NULL;
    if (sizeof(SceneInfo) < Mem.MemEnd->intaddr - Mem.MemPtr->intaddr) {
        Mem.MemPtr->intaddr = (Mem.MemPtr->intaddr + 15) & ~15;
        obj = (SceneInfo *)Mem.MemPtr->s8;
        Mem.MemPtr->intaddr += sizeof(SceneInfo);
        memset(obj, 0, sizeof(SceneInfo));
        Mem.Allocated += sizeof(SceneInfo);
        Mem.Remaining -= sizeof(SceneInfo);
        if (obj != NULL) {
            obj->next = NULL;
            obj->prev = NULL;
            p = obj;
        }
    }
    return p;
}

// FUNCTION: BIONICLE 0x4208a0
CharacterInfo *CreateCharacterInfo(MemoryBuffer &Mem) {
    CharacterInfo *p;
    CharacterInfo *obj;

    p = NULL;
    if (sizeof(CharacterInfo) < Mem.MemEnd->intaddr - Mem.MemPtr->intaddr) {
        Mem.MemPtr->intaddr = (Mem.MemPtr->intaddr + 15) & ~15;
        obj = (CharacterInfo *)Mem.MemPtr->s8;
        Mem.MemPtr->intaddr += sizeof(CharacterInfo);
        memset(obj, 0, sizeof(CharacterInfo));
        Mem.Allocated += sizeof(CharacterInfo);
        Mem.Remaining -= sizeof(CharacterInfo);
        if (obj != NULL) {
            obj->next = NULL;
            obj->prev = NULL;
            p = obj;
        }
    }
    return p;
}

// FUNCTION: BIONICLE 0x4216f0
CutInfo *CreateCutInfo(MemoryBuffer &Mem) {
    CutInfo *p;
    CutInfo *obj;

    p = NULL;
    if (sizeof(CutInfo) < Mem.MemEnd->intaddr - Mem.MemPtr->intaddr) {
        Mem.MemPtr->intaddr = (Mem.MemPtr->intaddr + 15) & ~15;
        obj = (CutInfo *)Mem.MemPtr->s8;
        Mem.MemPtr->intaddr += sizeof(CutInfo);
        memset(obj, 0, sizeof(CutInfo));
        Mem.Allocated += sizeof(CutInfo);
        Mem.Remaining -= sizeof(CutInfo);
        if (obj != NULL) {
            new (obj) CutInfo;
            p = obj;
        }
    }
    return p;
}

// FUNCTION: BIONICLE 0x420910
CutSceneInfo *CutSceneManager::AddCutsceneInfo(CutInfo *OverloadCutInfo, char *refname, char *cutpath, char *scene, char *character, VARIPTR *buff, VARIPTR *buffEnd) {
    char tmp[256];
    CutSceneInfo *csi;
    SceneInfo *si;
    CharacterInfo *ci;

    if (refname != NULL && cutpath != NULL) {
        CutMemBuf CMem;
        MemoryBuffer &Mem = (MemoryBuffer &)CMem;
        if (buff != NULL) {
            CMem.Init(buff, buffEnd);
        } else {
            CMem = OverloadCutInfo->Mem;
        }
        if (Mem.Remaining >= 0x38) {
            csi = CreateCutSceneInfo(Mem);
            csi->next = NULL;
            csi->prev = OverloadCutInfo->cutSceneInfo.tail;
            if (OverloadCutInfo->cutSceneInfo.tail != NULL) {
                OverloadCutInfo->cutSceneInfo.tail->next = csi;
            }
            OverloadCutInfo->cutSceneInfo.tail = csi;
            if (OverloadCutInfo->cutSceneInfo.head == NULL) {
                OverloadCutInfo->cutSceneInfo.head = csi;
            }
            OverloadCutInfo->cutSceneInfo.m_count++;
            csi->name = Mem.MemAllocString(refname);
            if (*cutpath != '\0') {
                NuStrCpy(tmp, cutpath);
                csi->file = readcfgStringAlloc(tmp);
                csi->rate = 30.0f;
                csi->force_instanced = 0;
                csi->gcutscene = NULL;
                csi->inst = NULL;
            }
            if (scene != NULL && *scene != '\0') {
                for (si = OverloadCutInfo->sceneInfo.head; si != NULL; si = si->next) {
                    if (NuStrICmp(scene, si->file) == 0) {
                        break;
                    }
                }
                if (si == NULL) {
                    si = CreateSceneInfo(Mem);
                    si->next = NULL;
                    si->prev = OverloadCutInfo->sceneInfo.tail;
                    if (OverloadCutInfo->sceneInfo.tail != NULL) {
                        OverloadCutInfo->sceneInfo.tail->next = si;
                    }
                    OverloadCutInfo->sceneInfo.tail = si;
                    if (OverloadCutInfo->sceneInfo.head == NULL) {
                        OverloadCutInfo->sceneInfo.head = si;
                    }
                    OverloadCutInfo->sceneInfo.m_count++;
                    si->file = Mem.MemAllocString(scene);
                }
                if (buff != NULL) {
                    si->OverrideBuff = buff;
                    si->OverrideBuffEnd = *buffEnd;
                }
                csi->sceneinfo = si;
            }
            if (character != NULL && *character != '\0') {
                for (ci = OverloadCutInfo->characterInfo.head; ci != NULL; ci = ci->next) {
                    if (NuStrICmp(character, ci->file) == 0) {
                        break;
                    }
                }
                if (ci == NULL) {
                    ci = CreateCharacterInfo(Mem);
                    ci->next = NULL;
                    ci->prev = OverloadCutInfo->characterInfo.tail;
                    if (OverloadCutInfo->characterInfo.tail != NULL) {
                        OverloadCutInfo->characterInfo.tail->next = ci;
                    }
                    OverloadCutInfo->characterInfo.tail = ci;
                    if (OverloadCutInfo->characterInfo.head == NULL) {
                        OverloadCutInfo->characterInfo.head = ci;
                    }
                    OverloadCutInfo->characterInfo.m_count++;
                    ci->name = Mem.MemAllocString(csi->name);
                    ci->file = Mem.MemAllocString(character);
                }
                if (buff != NULL) {
                    ci->OverrideBuff = buff;
                    ci->OverrideBuffEnd = *buffEnd;
                }
                csi->charinfo = ci;
            }
            OverloadCutInfo->loaded = 0;
            if (buff != NULL) {
                csi->OverrideBuff = buff;
                csi->OverrideBuffEnd = *buffEnd;
            }
            csi->CreatureType = CharacterSlot;
            return csi;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x421500
bool CutSceneManager::LoadVFXCutscene(char *cutName) {
    int id;
    char *dir;
    char cutpath[256];
    char scene[256];
    char character[256];

    if (cutName == NULL) {
        return false;
    }
    id = FindVFXCutsceneID(cutName);
    dir = FindDirectory(id);
    if (id >= 0 && dir != NULL) {
        cutpath[0] = 0;
        character[0] = 0;
        scene[0] = 0;
        if (CutsceneArrayData[id].CutsceneName != NULL) {
            NuStrCpy(cutpath, dir);
            NuStrCat(cutpath, CutsceneArrayData[id].CutsceneName);
        }
        if (CutsceneArrayData[id].SceneName != NULL) {
            NuStrCpy(scene, dir);
            NuStrCat(scene, CutsceneArrayData[id].SceneName);
        }
        if (CutsceneArrayData[id].CharacterName != NULL) {
            NuStrCpy(character, dir);
            NuStrCat(character, CutsceneArrayData[id].CharacterName);
        }
        if (TempBuffPtr != NULL && WeaponCutInfo != NULL) {
            theCutSceneManager->AddCutsceneInfo(WeaponCutInfo, CutsceneArrayData[id].CutRef, cutpath, scene, character, TempBuffPtr, TempBuffEnd);
            theCutSceneManager->LoadFunc(WeaponCutInfo, 1, NULL);
        } else {
            theCutSceneManager->AddCutsceneInfo(LevelCutInfo, CutsceneArrayData[id].CutRef, cutpath, scene, character, NULL, NULL);
            theCutSceneManager->LoadFunc(LevelCutInfo, 1, NULL);
        }
    }
    return true;
}

// FUNCTION: BIONICLE 0x420060
static void CUT_FindCharacters(NUGCUTSCENE *cutscene) {
    NUGCUTCHARSYS *charsys;
    NUGCUTCHAR *cutchar;
    int i;
    CUTCHARPROXY *p;
    NUHGOBJ *obj;
    CHARDEF *cd;
    int isChar;
    char *name;

    charsys = cutscene->chars;
    for (i = 0; i < charsys->nchars; i++) {
        cutchar = &charsys->chars[i];
        /* Held in edi across the calls (0x42008e); the proxy's name below is read from cutchar again (0x420156). */
        name = cutchar->name;
        isChar = cutchar->flags & 2;
        if (((theCutSceneManager->LevelCutInfo == NULL || theCutSceneManager->LevelCutInfo->loaded == 0) ||
             (obj = theCutSceneManager->LevelCutInfo->FindCharacter(name)) == NULL) &&
            ((CutSceneManager::WeaponCutInfo == NULL || CutSceneManager::WeaponCutInfo->loaded == 0) ||
             (obj = CutSceneManager::WeaponCutInfo->FindCharacter(name)) == NULL)) {
            if (isChar == 0 || (cd = charbaseFindCharDef(name)) == NULL) {
                obj = NULL;
            } else {
                obj = cd->obj;
            }
        }
        cutchar->character = obj;
        if (obj != NULL) {
            cutchar->type = 1;
        } else {
            cutchar->type = 2;
            p = theCutSceneManager->FindProxy(cutchar->name);
            if (p == NULL) {
                p = &theCutSceneManager->proxys[theCutSceneManager->num_proxys];
                theCutSceneManager->proxys[theCutSceneManager->num_proxys].c = NULL;
                theCutSceneManager->proxys[theCutSceneManager->num_proxys].gobj = NULL;
                theCutSceneManager->proxys[theCutSceneManager->num_proxys].name = cutchar->name;
                theCutSceneManager->proxys[theCutSceneManager->num_proxys].used = 1;
                theCutSceneManager->proxys[theCutSceneManager->num_proxys].warned_no_ai = 0;
                theCutSceneManager->num_proxys++;
            }
            cutchar->character = p;
        }
    }
}

// FUNCTION: BIONICLE 0x41d9d0
static void CUT_CreateCharacterInstance(NUGCUTCHAR *cutchar, instNUGCUTCHAR *icutchar, VARIPTR *buff) {
    if (cutchar->type > 0 && cutchar->type <= 2) {
        icutchar->character = cutchar->character;
    }
}

// FUNCTION: BIONICLE 0x41d9f0
static void CUT_ResetCharacters(instNUGCUTSCENE *icutscene) {
    NUGCUTSCENE *cutscene;
    NUGCUTCHARSYS *charsys;
    instNUGCUTCHARSYS *icharsys;
    instNUGCUTCHAR *icutchar;
    NUGCUTCHAR *cutchar;
    int i;
    VuMtx mtx;
    VuMtx wm;
    int is_visible;
    int layerbits;
    float animrate;
    float blendframes;
    float startframe;
    unsigned int animix;

    cutscene = icutscene->cutscene;
    charsys = cutscene->chars;
    icharsys = icutscene->ichars;
    layerbits = -1;
    for (i = 0; i < charsys->nchars; i++) {
        cutchar = &charsys->chars[i];
        icutchar = &icharsys->ichars[i];
        icutchar->blend = 0.0f;
        icutchar->flags = 0;
        icutchar->prev_animix = 0xff;
        NuGCutCharAnimProcess(cutchar, 1.0f, (NUMTX *)&mtx, &is_visible, &animix, &animrate, &blendframes, &startframe, &layerbits);
        if (icutscene->has_mtx) {
            NuMtxMul((NUMTX *)&wm, (NUMTX *)&mtx, &icutscene->mtx);
        } else {
            wm = mtx;
        }
        switch (cutchar->type) {
        case 2:
            icutchar->frame1 = 1.0f;
            break;
        }
    }
}

// FUNCTION: BIONICLE 0x41db20
void CUT_EvalCharacter(instNUGCUTSCENE *icutscene, NUGCUTSCENE *cutscene, instNUGCUTCHAR *icutchar, NUGCUTCHAR *cutchar, float current_frame) {
    int is_visible;
    VuMtx mtx;
    Creature *cr;
    CUTCHARPROXY *p;
    TerrainCharacter *tc;
    NUVEC *pos;

    NuGCutCharAnimProcess(cutchar, current_frame, (NUMTX *)&mtx, &is_visible, NULL, NULL, NULL, NULL, NULL);
    if (icutscene->has_mtx) {
        NuMtxMul((NUMTX *)&mtx, (NUMTX *)&mtx, &icutscene->mtx);
    }
    switch (cutchar->type) {
    case 2:
        if ((cutchar->flags & 2) == 0) {
            p = (CUTCHARPROXY *)icutchar->character;
            cr = p->c;
            if (cr != NULL) {
                cr->ApiPos = *(NUVEC *)&mtx.m[3][0];
                tc = CREATURE_TERRCHAR(cr);
                NuMtxCopy((NUMTX *)&tc->Mtx, (NUMTX *)&mtx);
                tc->Mtx.m[3][1] += 1.0f;
                pos = (NUVEC *)&tc->Mtx.m[3][0];
                cr->ApiPos = *pos;
            }
        }
        break;
    }
}

/* A matrix product with the right-hand matrix in a register (PS2: VuMtx's operator*). */
// FUNCTION: BIONICLE 0x41d750
static void MulMtx(VuMtx *a, VuMtx *b, VuMtx *dst) {
    VuMtx r;
    r.m[0][3] = 0.0f;
    r.m[1][3] = 0.0f;
    {float x = a->m[0][0] * b->m[0][0]; float y = a->m[0][2] * b->m[2][0]; r.m[0][0] = (x + y) + b->m[1][0] * a->m[0][1];}
    r.m[0][1] = (a->m[0][2] * b->m[2][1] + b->m[1][1] * a->m[0][1]) + b->m[0][1] * a->m[0][0];
    r.m[0][2] = (b->m[2][2] * a->m[0][2] + b->m[1][2] * a->m[0][1]) + a->m[0][0] * b->m[0][2];
    {float x = a->m[1][2] * b->m[2][0]; float y = a->m[1][0] * b->m[0][0]; float z = a->m[1][1] * b->m[1][0]; r.m[1][0] = x + y + z;}
    {float x = a->m[1][2] * b->m[2][1]; float y = a->m[1][1] * b->m[1][1]; float z = b->m[0][1] * a->m[1][0]; r.m[1][1] = x + y + z;}
    r.m[1][2] = (a->m[1][1] * b->m[1][2] + a->m[1][0] * b->m[0][2]) + a->m[1][2] * b->m[2][2];
    {float x = a->m[2][2] * b->m[2][0]; float y = a->m[2][0] * b->m[0][0]; r.m[2][0] = (x + y) + b->m[1][0] * a->m[2][1];}
    r.m[2][1] = (a->m[2][2] * b->m[2][1] + b->m[0][1] * a->m[2][0]) + b->m[1][1] * a->m[2][1];
    {float x = b->m[1][2] * a->m[2][1]; float y = a->m[2][0] * b->m[0][2]; r.m[2][2] = (x + y) + a->m[2][2] * b->m[2][2];}
    r.m[3][0] = ((a->m[3][1] * b->m[1][0] + a->m[3][2] * b->m[2][0]) + a->m[3][0] * b->m[0][0]) + b->m[3][0];
    r.m[3][1] = ((a->m[3][1] * b->m[1][1] + a->m[3][0] * b->m[0][1]) + a->m[3][2] * b->m[2][1]) + b->m[3][1];
    r.m[3][2] = ((a->m[3][0] * b->m[0][2] + b->m[2][2] * a->m[3][2]) + b->m[1][2] * a->m[3][1]) + b->m[3][2];
    r.m[2][3] = 0.0f;
    r.m[3][3] = 1.0f;
    NuMtxCopy((NUMTX *)dst, (NUMTX *)&r);
}

/* Cutscene character data (cutscn.o's .data and .bss before CutLocatorFns). */
// GLOBAL: BIONICLE 0x5fa3d8
static float DAT_005fa3d8 = 0.75f;
// GLOBAL: BIONICLE 0x5fa3dc
static short DAT_005fa3dc = 1;
// GLOBAL: BIONICLE 0x5fa3e0
static int DAT_005fa3e0 = 2;
// GLOBAL: BIONICLE 0x5fa3e4
static int DAT_005fa3e4 = 3;
// GLOBAL: BIONICLE 0x648c80
static VuMtx CutMtxArray[256];

struct PoiMtxHolder : VuMtx {
    PoiMtxHolder() {
    }
};

/* The point of interest's matrix of a character's object (PS2: CalcPoiMtx). */
// FUNCTION: BIONICLE 0x41dbe0
VuMtx *CalcPoiMtx(NUHGOBJ *GObj, VuMtx *MtxArray, int Id) {
    if (Id >= 0 && Id < GObj->num_poi_ixs) {
        // GLOBAL: BIONICLE 0x64cc80
        static PoiMtxHolder PoiMtx;

        NuHGobjPOILocalMtxFromIX(GObj, GObj->poi_ixs[Id], (NUMTX *)MtxArray, (NUMTX *)&PoiMtx);
        return &PoiMtx;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41dc40
void CUT_DrawCharacter(instNUGCUTSCENE *icutscene, NUGCUTSCENE *cutscene, instNUGCUTCHAR *icutchar, NUGCUTCHAR *cutchar, float current_frame, int paused) {
    short layerlist[32];
    VuMtx WeaponMtx;
    VuMtx HeadMtx;
    VuMtx mtx;
    VuMtx wm;
    NUHGOBJ *obj;
    NUANIMDATA2 *anim;
    NUANIMDATA2 *anim_bsa;
    DEFORMERWEIGHTSARRAY **dwa;
    unsigned int animix;
    float animrate;
    float blendframes;
    float startframe;
    int i;
    int is_visible;
    int layerbits;
    int numlayers;
    CUTCHARPROXY *p;
    NUMTX *xmtx;
    short xid[16];
    short xcnt;
    int seg;
    int Slot;
    VuMtx *PoiWeaponMtx;
    VuMtx *PoiHeadMtx;
    NUVEC dir;
    CHARINST *Inst;
    int plasma;

    dwa = NULL;
    layerbits = -1;
    xmtx = NULL;
    xcnt = 0;
    if (DAT_005fa3dc != 0 && TheEffectsManager != NULL) {
        plasma = TheEffectsManager->PlasMgr.IsPlasmaCutscene((instNUGCUTSCENE_s *)icutscene);
        if (plasma > 0 && NULL != icutchar->character) {
            xcnt = TheEffectsManager->PlasMgr.GetPlasmaJointMatrices(plasma - 1, ((NUHGOBJ *)icutchar->character)->num_joints, &xmtx);
            for (i = 0; i < xcnt; i++) {
                xid[i] = i;
            }
        }
    }
    NuGCutCharAnimProcess(cutchar, current_frame, (NUMTX *)&mtx, &is_visible, &animix, &animrate, &blendframes, &startframe, &layerbits);
    if (paused != 0) {
        animrate = 0.0f;
    }
    if (icutscene->has_mtx) {
        NuMtxMul((NUMTX *)&wm, (NUMTX *)&mtx, &icutscene->mtx);
    } else {
        wm = mtx;
    }
    if (is_visible == 0) {
        return;
    }
    numlayers = 0;
    seg = 0;
    while (layerbits != 0 && numlayers < 32) {
        if (layerbits & 1) {
            layerlist[numlayers] = seg;
            numlayers++;
        }
        layerbits >>= 1;
        seg++;
    }
    switch (cutchar->type) {
    case 1:
        anim = cutchar->joint_anim;
        obj = (NUHGOBJ *)icutchar->character;
        anim_bsa = cutchar->face_anim;
        icutchar->frame1 = current_frame;
        if (NULL != anim_bsa) {
            dwa = NuHGobjEvalDwa2(numlayers, layerlist, anim_bsa, current_frame);
        }
        if (TheDownloadManager != NULL && TheDownloadManager->Toy.BodyCharInst[0] != NULL && TheDownloadManager->Toy.BodyCharInst[0]->cd != NULL && obj == TheDownloadManager->Toy.BodyCharInst[0]->cd->obj) {
            Slot = 0;
            if (DAT_00652cbc != NULL && DAT_00652cbc->CurrentCharacterSlot < 6) {
                Slot = DAT_00652cbc->CurrentCharacterSlot;
            }
            NuHGobjEvalAnim2X(obj, xmtx, xid, xcnt, anim, current_frame, (NUMTX *)CutMtxArray, NULL, NULL);
            PoiHeadMtx = CalcPoiMtx(obj, CutMtxArray, DAT_005fa3e0);
            if (PoiHeadMtx != NULL) {
                MulMtx(PoiHeadMtx, &wm, &HeadMtx);
            }
            PoiWeaponMtx = CalcPoiMtx(obj, CutMtxArray, DAT_005fa3e4);
            if (PoiWeaponMtx != NULL) {
                MulMtx(PoiWeaponMtx, &wm, &WeaponMtx);
            }
            NuSpecialForceMtl(TheDownloadManager->Toy.BodyMtl[Slot]);
            NuHGobjRndrMtxDwa(obj, (NUMTX *)&wm, numlayers, layerlist, (NUMTX *)CutMtxArray, dwa, 1);
            NuSpecialForceMtl(NULL);
            if (PoiHeadMtx != NULL) {
                Inst = TheDownloadManager->Face.CharInst[Slot];
                if (NULL != Inst) {
                    *(VuMtx *)Inst = HeadMtx;
                    charbaseRenderInst(Inst, NULL, NULL, NULL, 0);
                }
            }
            if (PoiWeaponMtx != NULL) {
                Inst = TheDownloadManager->Weapon.PermWeap[Slot].CharInst;
                if (Inst != NULL) {
                    *(VuMtx *)Inst = WeaponMtx;
                    charbaseRenderInst(Inst, NULL, NULL, NULL, 0);
                }
            }
        } else {
            NuHGobjEvalAnim2X(obj, xmtx, xid, xcnt, anim, current_frame, (NUMTX *)CutMtxArray, NULL, NULL);
            NuHGobjRndrMtxDwa(obj, (NUMTX *)&wm, numlayers, layerlist, (NUMTX *)CutMtxArray, dwa, 1);
        }
        break;
    case 2:
        p = (CUTCHARPROXY *)icutchar->character;
        if (p != NULL) {
            obj = p->gobj;
            if (p->c != NULL) {
                obj = p->c->cdata->CharDef->obj;
                dir = *(NUVEC *)&((NUMTX *)&wm)->_20;
                NuAtan2(dir.x, dir.z);
                p->c->ApiPos = *(NUVEC *)&wm.m[3][0];
                NuMtxCopy((NUMTX *)&CREATURE_TERRCHAR(p->c)->Mtx, (NUMTX *)&wm);
                p->c->CutsceneControl = 1;
                rtlApplySetScale(DAT_006517c0->rtl, CREATURE_RTL(p->c), (NUVEC *)&wm.m[3][0], NULL, -1, 1.0f);
                rtlSetLights(CREATURE_RTL(p->c));
            } else {
                if (p->warned_no_ai == 0) {
                    p->warned_no_ai = 1;
                }
            }
            if (obj != NULL) {
                anim_bsa = cutchar->face_anim;
                anim = cutchar->joint_anim;
                icutchar->frame1 = current_frame;
                if (anim_bsa != NULL) {
                    dwa = NuHGobjEvalDwa2(numlayers, layerlist, anim_bsa, current_frame);
                }
                NuHGobjEvalAnim2X(obj, xmtx, xid, xcnt, anim, current_frame, (NUMTX *)CutMtxArray, NULL, NULL);
                NuHGobjRndrMtxDwa(obj, (NUMTX *)&wm, numlayers, layerlist, (NUMTX *)CutMtxArray, dwa, 1);
            }
        }
        break;
    }
    NuSpecialMtlMap(0, NULL);
}

// FUNCTION: BIONICLE 0x41e130
int CUT_GetSFXID(char *name) {
    int iID;

    iID = GetSfxId(name);
    if (iID != -1 && theSoundManager != NULL) {
        theSoundManager->SFXAddSoundByID(iID);
    }
    return iID;
}

// FUNCTION: BIONICLE 0x41e160
void CUT_SFXUpdate(NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int lpaused) {
    NUGCUTLOCATORTYPE *loctypes;
    NUANIMTIME atime;
    unsigned short sfx_type;
    instNUGCUTSFX *icutsfx;
    NUMTX mtx;

    loctypes = locatorsys->locator_types;
    sfx_type = loctypes[locator->locator_type].ix;
    if (sfx_type != 0xffff) {
        if (locator->anim != NULL) {
            NuAnimData2CalcTime(locator->anim, current_frame, &atime);
        }
        icutsfx = (instNUGCUTSFX *)ilocator->data;
        if (NuGCutLocatorIsVisble(locator, current_frame, &atime, NULL) == 0) {
            icutsfx->been_played = 0;
            return;
        }
        if (IsSfxLooping(sfx_type) != 0 || (icutsfx->been_played == 0 && lpaused == 0)) {
            NuGCutLocatorCalcMtx(locator, current_frame, &mtx, &atime);
            if (locator->flags & LOCATOR_GOT_PIVOT) {
                NuMtxPreTranslate(&mtx, &locator->pivot);
            }
            if (wm != NULL) {
                NuMtxMul(&mtx, &mtx, wm);
            }
            icutsfx->p = *(NUVEC *)&mtx._30;
            PlaySfxById(sfx_type, &icutsfx->p);
            icutsfx->been_played = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x41e270
static void shakeBig(instNUGCUTSCENE *icutscene, NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int l_paused) {
    VuMtx mtx;
    NUANIMTIME atime;
    float rate;
    int draw;

    if (locator->anim != NULL) {
        NuAnimData2CalcTime(locator->anim, current_frame, &atime);
        draw = NuGCutLocatorIsVisble(locator, current_frame, &atime, &rate);
        NuGCutLocatorCalcMtx(locator, current_frame, (NUMTX *)&mtx, &atime);
    } else {
        mtx = *(VuMtx *)locator;
    }
    if (wm != NULL) {
        NuMtxMul((NUMTX *)&mtx, (NUMTX *)&mtx, wm);
    }
    if (SceneMgr != NULL && draw) {
        SceneMgr->AddTremor(1.0f, 1.0f, 30.0f, *(VuVec *)&((NUMTX *)&mtx)->_30);
    }
}

// FUNCTION: BIONICLE 0x41e320
static void shakeSmall(instNUGCUTSCENE *icutscene, NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int l_paused) {
    VuMtx mtx;
    NUANIMTIME atime;
    float rate;
    int draw;

    if (locator->anim != NULL) {
        NuAnimData2CalcTime(locator->anim, current_frame, &atime);
        draw = NuGCutLocatorIsVisble(locator, current_frame, &atime, &rate);
        NuGCutLocatorCalcMtx(locator, current_frame, (NUMTX *)&mtx, &atime);
    } else {
        mtx = *(VuMtx *)locator;
    }
    if (wm != NULL) {
        NuMtxMul((NUMTX *)&mtx, (NUMTX *)&mtx, wm);
    }
    if (SceneMgr != NULL && draw) {
        SceneMgr->AddTremor(0.5f, 1.0f, 20.0f, *(VuVec *)&((NUMTX *)&mtx)->_30);
    }
}

// FUNCTION: BIONICLE 0x41e3d0
static void deathShockWave(instNUGCUTSCENE *icutscene, NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int l_paused) {
    VuMtx mtx;
    NUANIMTIME atime;
    float rate;
    int draw;

    if (locator->anim != NULL) {
        NuAnimData2CalcTime(locator->anim, current_frame, &atime);
        draw = NuGCutLocatorIsVisble(locator, current_frame, &atime, &rate);
        NuGCutLocatorCalcMtx(locator, current_frame, (NUMTX *)&mtx, &atime);
    } else {
        mtx = *(VuMtx *)locator;
    }
    if (wm != NULL) {
        NuMtxMul((NUMTX *)&mtx, (NUMTX *)&mtx, wm);
    }
    if (SceneMgr != NULL && draw) {
        // STRING: BIONICLE 0x5c934c
        SetAIMessage(AIMESSAGES, "deathshockwave", 1.0f, NULL);
        // STRING: BIONICLE 0x5c9398
        SceneMgr->AddShockWave("KillAllAI", *(VuVec *)&((NUMTX *)&mtx)->_30, NULL, 0);
    }
}

/* The cutscene system's locator types (the folded empty function is the puzzle ones' update). */
// GLOBAL: BIONICLE 0x5fa3e8
static NUGCUTLOCFNDATA CutLocatorFns[7] = {
    {"puzzleTrigger", NULL, NULL, NULL, (NUGCUTLOC_UPDATEFN *)NuEmptyFolded},
    {"playerLock", NULL, NULL, NULL, (NUGCUTLOC_UPDATEFN *)NuEmptyFolded},
    {"shakeBig", NULL, NULL, NULL, shakeBig},
    {"shakeSmall", NULL, NULL, NULL, shakeSmall},
    {"halo", NULL, NULL, NULL, (NUGCUTLOC_UPDATEFN *)NuEmptyFolded},
    {"deathshockwave", NULL, NULL, NULL, deathShockWave},
    {NULL, NULL, NULL, NULL, NULL},
};

/* The pool's element is sizeof(CutSfx): cl's 0x20; larger where pointers are 8 bytes (docs/64bit.md step 10). */
typedef char check_CutSfx_pool_size[BH_LAYOUT32(sizeof(CutSfx) == 0x20) ? 1 : -1];

// FUNCTION: BIONICLE 0x421780
CutSceneManager::CutSceneManager(VARIPTR *Buffer, VARIPTR *BufferEnd) : CutCamera(NULL, NULL) {
    int size;

    theCutSceneManager = this;
    Type = (thingtype)5;
    size = NuMemBlkSize(sizeof(CutSfx), 0x14, 0xf);
    Buffer->intaddr = (Buffer->intaddr + 0xf) & ~(bh_uintptr_t)0xf;
    CutSfx::memblk = NuMemBlkCreateEx(sizeof(CutSfx), 0x14, 0xf, Buffer->voidptr);
    Buffer->intaddr += size;
    Initialise();
}

// FUNCTION: BIONICLE 0x4218b0
bh_intptr_t LoadWeaponCutscenes(VARIPTR *Buffer, VARIPTR End) {
    VARIPTR start = *Buffer;
    if ((unsigned int)(End.intaddr - start.intaddr) < sizeof(CutInfo)) {
        CutSceneManager::WeaponCutInfo = NULL;
        return 0;
    }
    MemoryBuffer Mem;
    Mem.Initialise(Buffer, &End);
    CutSceneManager::WeaponCutInfo = CreateCutInfo(Mem);
    return (bh_intptr_t)CutSceneManager::WeaponCutInfo;
}

// FUNCTION: BIONICLE 0x4212f0
void CutSceneManager::Initialise() {
    CharacterSlot = -1;
    ConsoleId = -1;
    num_proxys = 0;
    memset(proxys, 0, sizeof(proxys));
    m_PendingCutscene.icut = NULL;
    m_PendingCutscene.mtx = NULL;
    m_PendingCutscene.forwards = 1;
    m_PendingCutscene.jump_to_end = 0;
    m_PendingCutscene.reset = 0;
    m_PendingCutscene.waitatend = 0;
    NuGCutSceneSysInit(CutLocatorFns);
    NuSetCutSceneFindCharactersFn(CUT_FindCharacters);
    NuSetCutSceneCharacterCreateDataFn(CUT_CreateCharacterInstance);
    NuSetCutSceneResetCharactersFn((NUCUTSCENERESETCHARACTERS *)CUT_ResetCharacters);
    NuSetCutSceneCharacterEvalFn(CUT_EvalCharacter);
    NuSetCutSceneCharacterRenderFn(CUT_DrawCharacter);
    NuSetCutSceneSFXFixUpFn(CUT_GetSFXID);
    NuSetCutSceneSFXUpdateFn(CUT_SFXUpdate);
    if (GlobalCutInfo != NULL) {
        // STRING: BIONICLE 0x5c950c
        Game.MemWatchStart("Global Cut Info");
        CutMemBuf *gmem = &GlobalCutInfo->Mem;
        gmem->MemPtr = DAT_0064ecd0;
        gmem->MemEnd = (VARIPTR *)&DAT_0064eccc;
        gmem->Allocated = 0;
        gmem->Remaining = (int)(DAT_0064eccc - gmem->MemPtr->intaddr);
        CutInfo *ci = GlobalCutInfo;
        LevelCutInfo = ci;
        LoadFunc(ci, 0, NULL);
        Game.MemWatchStop();
    }
    if (WeaponCutInfo != NULL) {
        // STRING: BIONICLE 0x5c94fc
        Game.MemWatchStart("Weapon Cut Info");
        CutInfo *wi = WeaponCutInfo;
        LevelCutInfo = wi;
        LoadFunc(wi, 0, NULL);
        Game.MemWatchStop();
        bgLoadComplete = 1;
    }
    m_PreSeekFailed = 0;
    m_ShutterMode = 0;
    // STRING: BIONICLE 0x5c94ec
    m_ShutterOnSfx = GetSfxId("shutter_close");
    // STRING: BIONICLE 0x5c94dc
    m_ShutterOffSfx = GetSfxId("shutter_open");
    CutCameraInUseCount = 0;
    CutCameraSceneName = NULL;
    draw = 1;
    if (theGuiMaker != NULL) {
        // STRING: BIONICLE 0x5c94cc
        m_FadeinWin = theGuiMaker->FindWindow("Fadein_cutscene", 1);
        // STRING: BIONICLE 0x5c94b8
        m_FadeoutWin = theGuiMaker->FindWindow("Fadeout_cutscene", 1);
        // STRING: BIONICLE 0x5c94a8
        m_FadeinShutterWin = theGuiMaker->FindWindow("Fadein_shutter", 1);
        // STRING: BIONICLE 0x5c9498
        m_FadeoutShutterWin = theGuiMaker->FindWindow("Fadeout_shutter", 1);
        m_FadeoutEndWin = theGuiMaker->FindWindow("Fadeout", 1);
    }
    m_CutSfxList.FreeAll();
}

// FUNCTION: BIONICLE 0x420c40
void CutSceneManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    int i;
    int seeking;
    CutSfx *sfx;
    CutSfx *rem;
    float total;
    float ltotal;
    float elapsed;
    float vol;

    if (bgLoadComplete != 0 && bgProc == NULL) {
        bgLoadComplete = 0;
        NuGCutSceneSysPostBackgroundLoad();
    }
    TimeInLevel = FRAMETIME + TimeInLevel;
    if (TimeInLevel > 2.0f && FirstCutsceneOfLevelTriggered == 0) {
        FirstCutsceneOfLevelPlayed = 1;
    }
    for (i = 0; i < 8; i++) {
        m_ControlledCutscenes[i].Process();
    }
    if (m_FadeTimer > 0.0f) {
        m_FadeTimer = m_FadeTimer - FRAMETIME;
        if (m_FadeTimer <= 0.0f) {
            m_FadeTimer = 0.0f;
        }
    }
    if (m_PreseekTimeout > 0.0f) {
        m_PreseekTimeout = m_PreseekTimeout - FRAMETIME;
        if (m_PreseekTimeout <= 0.0f) {
            m_PreseekTimeout = 0.0f;
        }
    }
    if (m_PendingCutscene.icut != NULL) {
        seeking = MusicSeeking();
        if (!(m_FadeTimer <= 0.0f)) {
            return;
        }
        if (MusicState() == 0xb) {
            return;
        }
        if (MusicState() == 0xc) {
            return;
        }
        if (m_PendingCutscene.id != -1 && !(m_PreseekTimeout <= 0.0f) && seeking != 0) {
            return;
        }
        if (m_PendingCutscene.streamed != 0 && m_PreSeekFailed == 0 && (seeking == 0 || !(m_PreseekTimeout <= 0.0f)) && theSoundManager != NULL &&
            theSoundManager->PlayCutAudio(m_PendingCutscene.id, (m_PendingCutscene.cut_none != 0) + 11, m_PendingCutscene.icut) != 0) {
            m_PreSeekFailed = 1;
            return;
        }
        StartPlayingCutscene(m_PendingCutscene.icut, m_PendingCutscene.mtx, m_PendingCutscene.forwards, m_PendingCutscene.waitatend, m_PendingCutscene.reset, m_PendingCutscene.jump_to_end);
        m_PreSeekFailed = 0;
        m_PendingCutscene.icut = NULL;
        m_PendingCutscene.mtx = NULL;
        m_PendingCutscene.forwards = 1;
        m_PendingCutscene.jump_to_end = 0;
        m_PendingCutscene.reset = 0;
        m_PendingCutscene.waitatend = 0;
    }
    rem = NULL;
    sfx = m_CutSfxList.head;
    while (sfx != NULL) {
        ltotal = instNuGCutSceneTotalTime(sfx->icut);
        elapsed = instCutSceneTimeElapsed(sfx->icut);
        if (elapsed >= ltotal) {
            rem = sfx;
        } else {
            SetSfxBit_On(sfx->sfxid);
            PlaySfxById(sfx->sfxid, (NUVEC *)&sfx->pos);
        }
        sfx = sfx->next;
        if (rem != NULL) {
            m_CutSfxList.Unlink(rem);
            NuMemBlkFree(CutSfx::memblk, rem);
            rem = NULL;
        }
    }
    if (set_cutscenecammtx != 0) {
        *(NUMTX *)CutCamera.NuCam = cutscenecammtx;
        if (DAT_006509e8 != NULL) {
            if (((leveldata_s *)DAT_006509e8)->FarPlane > 0.0f) {
                CutCamera.NuCam->farclip = ((leveldata_s *)DAT_006509e8)->FarPlane;
            }
            if (((leveldata_s *)DAT_006509e8)->NearPlane > 0.0f) {
                CutCamera.NuCam->nearclip = ((leveldata_s *)DAT_006509e8)->NearPlane;
            }
        }
        if (TheProfile.GetPrefWideScreen() != 0) {
            CutCamera.NuCam->aspect = 0.5625f;
            CutCamera.NuCam->fov = ((float)(DAT_005fa3d8 * 0.75f) + DAT_005fa3d8) * 0.5f;
        } else {
            CutCamera.NuCam->aspect = 0.75f;
            CutCamera.NuCam->fov = DAT_005fa3d8;
        }
        SmartTextSetWidescreen(TheProfile.GetPrefWideScreen());
        if (CutCameraInUseCount == 0) {
            if (DAT_00652cbc != NULL) {
                SetAIMessage(AIMESSAGES, CutCameraSceneName, 1.0f, NULL);
            }
        } else {
            DAT_00652cbc->ActivateLetterbox(1);
            TheDownloadManager->Toy.ResetIdleTimer();
            vol = 1.0f;
            total = instNuGCutSceneTotalTime(CutCameraScene);
            elapsed = instCutSceneTimeElapsed(CutCameraScene);
            if (elapsed > total - 0.35f) {
                if (CutCameraScene != NULL && GetAIMessage(AIMESSAGES, "LevelComplete", LEVELCOMPLETEMSG) > 0.0f) {
                    if (m_FadeoutEndWin != NULL) {
                        m_FadeoutEndWin->Activate(1);
                    }
                } else {
                    FadeOut(1);
                }
                vol = 1.0f < (total - elapsed) * 3.0f ? 1.0f : (total - elapsed) * 3.0f;
            }
            if (m_PendingCutscene.id >= 0 && m_PendingCutscene.streamed == 0) {
                PlaySfxByIdAndSetVolume(m_PendingCutscene.id, NULL, vol);
            }
        }
        CutCameraInUseCount = 3;
        set_cutscenecammtx = 0;
        return;
    }
    if (CutCameraInUseCount == 3) {
        m_ShutterMode = 0;
        if (DAT_00652cbc != NULL) {
            SetAIMessage(AIMESSAGES, CutCameraSceneName, 2.0f, NULL);
        }
        if (m_ShutterMode == 0 || m_FadeoutShutterWin == NULL) {
            if (m_FadeinWin != NULL) {
                m_FadeinWin->ActivateWithoutAnim(0);
            }
            if (m_FadeoutWin != NULL) {
                m_FadeoutWin->Activate(0);
            }
        } else {
            m_FadeinShutterWin->Activate(0);
        }
        if (FirstCutsceneOfLevelPlayed == 0 && DAT_0064dc44 == NULL && DAT_0064e068 == 0) {
            DAT_0064e068 = 1;
            DAT_0064dd28 = DAT_0060106c;
            if (DAT_0064e06c != NULL) {
                DAT_0064e06c->Activate(1);
            }
            FirstCutsceneOfLevelPlayed = 1;
        } else {
            theGuiMaker->ActivateWindow("Fadein", 1);
        }
        if (theSoundManager != NULL) {
            theSoundManager->ClearCutAudio();
        }
        CutCameraScene = NULL;
        CutCameraSceneName = NULL;
        m_CamPanning = 0;
    }
    if (CutCameraInUseCount > 0) {
        CutCameraInUseCount--;
    }
}

// FUNCTION: BIONICLE 0x41f260
void CutSceneManager::LoadCutScenes(CutInfo *info, int bgload, NUGSCN *levelscene) {
    void *pak;
    CutSceneInfo *csi;
    NUGSCN *scene;
    char path[256];
    int bMemWatch;
    void *data;
    int size;
    int item;
    int len;
    int k;
    int j;
    char *p;
    VARIPTR *buff;
    VARIPTR *end;
    int debris;

    csi = info->cutSceneInfo.head;
    scene = NULL;
    bMemWatch = 0;
    if (Game.MemoryWatchCurrent != NULL && Game.MemoryWatchCurrent->MemUsed == -1) {
        bMemWatch = 1;
    }
    if (usepakfile != 0) {
        // STRING: BIONICLE 0x5c942c
        sprintf(path, "%s/cutscene_cu2.pak", ((leveldata_s *)DAT_006509e8)->Path);
        pak = NuFilePakLoad(path, info->Mem.MemPtr, *info->Mem.MemEnd, 16);
        if (!pak) {
            // STRING: BIONICLE 0x5c941c
            sprintf(path, "%s/cutscene.pak", ((leveldata_s *)DAT_006509e8)->Path);
            pak = NuFilePakLoad(path, info->Mem.MemPtr, *info->Mem.MemEnd, 16);
            if (!pak) {
                usepakfile = 0;
            }
        }
    }
    if (csi != NULL) {
        do {
            if (csi->Loaded) {
                csi = csi->next;
                continue;
            }
            if (bMemWatch) {
                Game.MemWatchStart(csi->name);
            }
            NuStrCpy(path, csi->file);
            if (bMemWatch) {
                Game.MemWatchStart(path);
            }
            if (usepakfile == 0) {
                csi->gcutscene = NuGCutSceneLoad(path, csi->OverrideBuff == NULL ? info->Mem.MemPtr : csi->OverrideBuff, csi->OverrideBuff == NULL ? info->Mem.MemEnd : &csi->OverrideBuffEnd, 0);
            } else {
                len = NuStrLen(((leveldata_s *)DAT_006509e8)->Path);
                item = NuFilePakGetItem(pak, path + len + 1);
                if (item != 0) {
                    NuFilePakGetItemInfo(pak, item, &data, &size);
                    if (size > 0) {
                        csi->gcutscene = NuGCutSceneLoadAddr(path + len + 1, data, size, info->Mem.MemPtr, info->Mem.MemEnd, 0);
                    }
                }
            }
            if (bMemWatch) {
                Game.MemWatchStop();
            }
            if (csi->gcutscene == NULL) {
                NuStrICmp(path, "dummy");
            } else {
                if (csi->sceneinfo != NULL) {
                    scene = csi->sceneinfo->gscene;
                    if (scene == NULL && levelscene != NULL) {
                        scene = levelscene;
                    }
                }
                if (DAT_006509e8 != NULL && scene == NULL) {
                    scene = ((leveldata_s *)DAT_006509e8)->Scene;
                }
                j = FindVFXCutsceneID(csi->name);
                if (j >= 0 && j <= nTotalCutscenes) {
                    CutsceneArrayData[j].CutPtr = csi->gcutscene;
                }
                if (csi->gcutscene->chars != NULL) {
                    for (k = 0; k < csi->gcutscene->chars->nchars; k++) {
                        if (csi->force_instanced) {
                            csi->gcutscene->chars->chars[k].flags |= 2;
                        }
                        j = 0;
                        while (j < 3) {
                            if (csi->search && csi->replace && NuStrICmp(csi->search[j], csi->gcutscene->chars->chars[k].name) == 0) {
                                csi->gcutscene->chars->chars[k].name = csi->replace[j];
                            }
                            j++;
                        }
                    }
                }
                csi->lastminutefixup = 1;
                DAT_00648c60 = 0;
                if (TheEffectsManager != NULL) {
                    debris = TheEffectsManager->ParticlePage;
                } else {
                    debris = 0;
                }
                NuGCutSceneFixUp(csi->gcutscene, scene, NULL, debris);
                if (DAT_00648c60 != 0) {
                    csi->lastminutefixup = 1;
                }
                if (NULL != csi->gcutscene->chars) {
                    k = 0;
                    while (k < csi->gcutscene->chars->nchars) {
                        NuStrCpy(path, csi->file);
                        p = NuStrRChr(path, '\\');
                        if (p == NULL) {
                            p = NuStrRChr(path, '/');
                        }
                        p[1] = 0;
                        NuStrCat(path, csi->gcutscene->chars->chars[k].name);
                        NuStrCat(path, ".bsa");
                        if (NuFileExists(path) != 0) {
                            if (bMemWatch) {
                                Game.MemWatchStart(path);
                            }
                            if (csi->OverrideBuff == NULL) {
                                buff = info->Mem.MemPtr;
                                end = info->Mem.MemEnd;
                            } else {
                                buff = csi->OverrideBuff;
                                end = &csi->OverrideBuffEnd;
                            }
                            csi->gcutscene->chars->chars[k].face_anim = NuAnimData2LoadBuff(path, buff, end);
                            if (bMemWatch) {
                                Game.MemWatchStop();
                            }
                        }
                        k++;
                    }
                }
                if (NULL != levelscene || DAT_00648c64 != 0) {
                    buff = csi->OverrideBuff;
                    if (buff == NULL) {
                        buff = info->Mem.MemPtr;
                    }
                    csi->inst = instNuGCutSceneCreate(csi->gcutscene, NULL, NULL, csi->name, buff, bgload);
                    csi->inst->rate = csi->rate;
                }
                csi->Loaded = 1;
                VFX_CutsceneLoaded(csi->name, csi->gcutscene);
            }
            csi = csi->next;
            if (bMemWatch) {
                Game.MemWatchStop();
            }
        } while (csi != NULL);
    }
}
