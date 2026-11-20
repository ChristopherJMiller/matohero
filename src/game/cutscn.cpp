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

/* game/cutscn.cpp (PS2: Bionicle.ps2/cutscn.cpp): 0x41dc40-0x4218b0. */

/* Placeholder globals of other game files. */
extern char *DAT_0064dc80;
extern char *DAT_006509e8;
extern LevelManager *DAT_006517c0;
extern float FRAMETIME;
char *readcfgStringAlloc(char *String);
extern CreatureManager *theCreatureManager;
extern char *DAT_0064d410;
extern "C" int multithreaded;
extern GUIMaker *theGuiMaker;

struct AIMESSAGESYS_s;
extern "C" AIMESSAGE *SetAIMessage(AIMESSAGESYS_s *sys, char *name, float val, AIMESSAGE *message);
extern "C" float GetAIMessage(AIMESSAGESYS_s *sys, char *name, AIMESSAGE *message);

/* The game's AI system's message system (PS2: TheGameAI->MessageSys). */
#define AIMESSAGES (*(AIMESSAGESYS_s **)(DAT_0064dc80 + 0x1564))
/* The level's "LevelComplete" message slot (a LevelManager field). */
#define LEVELCOMPLETEMSG (*(AIMESSAGE **)((char *)DAT_006517c0 + 0x8e0))

/* The creature manager and creatures (other files' classes; only what cutscn.cpp calls). */
struct CreatureManager {
    Creature *FindNamedCreature(char *name);
};
struct Creature {
    void MagnetiseToPoint(VuMtx *Mtx);
};

/* The AI system's creature lookup by name (PS2: GameAI::FindAIByName, 0x439ec0). */
struct GameAI {
    char *FindAIByName(char *name);
};

// GLOBAL: BIONICLE 0x648c50
CutSceneManager *theCutSceneManager;

// GLOBAL: BIONICLE 0x648c54
CutInfo *CutSceneManager::GlobalCutInfo;

// GLOBAL: BIONICLE 0x648c58
CutInfo *CutSceneManager::WeaponCutInfo;

// GLOBAL: BIONICLE 0x648c5c
NUMEMBLK *CutSfx::memblk;

// GLOBAL: BIONICLE 0x648c6c
int CutSceneManager::nTotalCutscenes;

// GLOBAL: BIONICLE 0x648c70
preLoadCSInfo *CutSceneManager::CutsceneArrayData;

// GLOBAL: BIONICLE 0x648c74
preLoadCSDir *CutSceneManager::CutsceneDirData;

// GLOBAL: BIONICLE 0x64ccc8
static char DirBuf[256];

static int ScenePresent(CutInfo *Info, SceneInfo *Scene);
extern int DAT_0337a3b0;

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

// FUNCTION: BIONICLE 0x41e6c0
int CutSceneManager::FixProxy(char *name, Creature *c) {
    CUTCHARPROXY *p;

    for (p = &proxys[num_proxys]; p != &proxys[0];) {
        p--;
        if (NuStrICmp(p->name, name) == 0) {
            if (*(int *)(*(char **)(*(char **)((char *)c + 0x20) + 0x560) + 0x1c) == 0) {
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

// FUNCTION: BIONICLE 0x41ec00
void CutSceneController::SetCreatureSet(int iSet) {
    mpCreatureSet = iSet > 0 && iSet < 33 ? (CreatureSet *)((char *)theCreatureManager + iSet * 100 + 0x14) : NULL;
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
            *(int *)((char *)DAT_006517c0 + 0x21f8) = 0;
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
            if (DAT_0064d410 != NULL) {
                debris = *(int *)(DAT_0064d410 + 0x1ce0);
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
CUTSCENE *CutSceneManager::Find(unsigned int Node) {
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

// FUNCTION: BIONICLE 0x41f990
void CutSceneManager::CheckProxies() {
    CUTCHARPROXY *p;
    NUHGOBJ *gobj;
    char *c;

    for (p = &proxys[num_proxys]; p != &proxys[0];) {
        p--;
        gobj = NULL;
        if (DAT_0064dc80 != NULL) {
            c = ((GameAI *)DAT_0064dc80)->FindAIByName(p->name);
            if (c != NULL) {
                gobj = *(NUHGOBJ **)(*(char **)(c + 0x560) + 0x1c);
            }
        }
        p->gobj = gobj;
    }
}

// FUNCTION: BIONICLE 0x41fed0
void CutSceneController::SetCutscene(char *pcCutscene, float fTimer) {
    CutInfo *&info = theCutSceneManager->LevelCutInfo;
    CutSceneInfo *csi;
    instNUGCUTSCENE *icut;
    NUGCUTLOCATORSYS *locsys;
    NUGCUTLOCATOR *loc;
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
                loc = &locsys->locators[i];
                type = *(char **)&locsys->locator_types[loc->locator_type];
                if (NuStrIStr(type, "aiLock") != 0) {
                    for (j = 0; j < 4; j++) {
                        if (AIMagnetLocIx[j] == -1) {
                            AIMagnetMtx[j] = *(VuMtx *)loc;
                            AIMagnetLocIx[j] = i;
                            break;
                        }
                    }
                } else if (NuStrIStr(type, "aiQuery") != 0) {
                    AIQueryMtx = *(VuMtx *)loc;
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

    if (info != NULL && info->loaded != 0 && (csi = info->FindCutSceneInfo(pcCutsceneWait)) != NULL) {
        mpCutsceneWait = csi->GetLevelCutSceneInst((MemoryBuffer &)info->Mem);
        return;
    }
    mpCutsceneWait = NULL;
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

// FUNCTION: BIONICLE 0x4201e0
void CutSceneManager::LoadFunc(CutInfo *info, int bgload, NUGSCN *levelscene) {
    int bMemWatch;

    bMemWatch = 1;
    info->loaded = 1;
    if (Game.MemoryWatchCurrent == NULL || Game.MemoryWatchCurrent->MemUsed != -1) {
        bMemWatch = 0;
    } else {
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
static int ScenePresent(CutInfo *Info, SceneInfo *Scene) {
    SceneInfo *si;

    if (Info != NULL && Scene != NULL) {
        for (si = Info->sceneInfo.head; si != NULL; si = si->next) {
            if (si->Loaded != 0 && NuStrCmp(si->file, Scene->file) == 0) {
                Scene->gscene = si->gscene;
                Scene->Loaded = 1;
                return 1;
            }
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41f200
void CutSceneManager::LoadCharacters(CutInfo *info) {
    CharacterInfo *ci;
    VARIPTR *buff;
    VARIPTR end;

    for (ci = info->characterInfo.head; ci != NULL; ci = ci->next) {
        if (ci->loaded == 0) {
            if (ci->OverrideBuff == NULL) {
                buff = info->Mem.MemPtr;
                end = *info->Mem.MemEnd;
            } else {
                buff = ci->OverrideBuff;
                end = ci->OverrideBuffEnd;
            }
            ci->obj = NuGHGRead(ci->file, buff, end);
            ci->loaded = 1;
        }
    }
}

// FUNCTION: BIONICLE 0x41f0c0
void CutSceneManager::LoadScenes(CutInfo *info) {
    SceneInfo *si;
    VARIPTR *buff;
    VARIPTR end;
    int bMemWatch;
    int bMemWatch2;
    int old;

    if (Game.MemoryWatchCurrent == NULL || Game.MemoryWatchCurrent->MemUsed != -1) {
        bMemWatch = 0;
        bMemWatch2 = 0;
    } else {
        bMemWatch = 1;
        bMemWatch2 = 1;
    }
    for (si = info->sceneInfo.head; si != NULL; si = si->next) {
        if (si->Loaded == 0 &&
            (info == GlobalCutInfo || info == WeaponCutInfo || Game.GenFlags[0x6c] != 0 ||
             (!ScenePresent(WeaponCutInfo, si) && !ScenePresent(GlobalCutInfo, si) && !ScenePresent(LevelCutInfo, si)))) {
            if (bMemWatch) {
                Game.MemWatchStart(si->file);
            }
            if (si->NoLoad == 0) {
                if (si->OverrideBuff == NULL) {
                    buff = info->Mem.MemPtr;
                    end = *info->Mem.MemEnd;
                } else {
                    buff = si->OverrideBuff;
                    end = si->OverrideBuffEnd;
                }
                si->gscene = NuGScnRead(buff, end, si->file);
                if (si->gscene == NULL) {
                    NuFileSize(si->file);
                }
                old = DAT_0337a3b0;
                DAT_0337a3b0 = 1;
                ((void (*)(NUGSCN *))NuEmptyFolded)(si->gscene);
                DAT_0337a3b0 = old;
                si->Loaded = 1;
                bMemWatch = bMemWatch2;
            }
            if (bMemWatch) {
                Game.MemWatchStop();
            }
        }
    }
}
