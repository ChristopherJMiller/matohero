#ifndef CUTSCN_H
#define CUTSCN_H

extern "C" {
#include "nutypes.h"
#include "numath.h"
#include "nugscn.h"
#include "nufpar.h"
#include "nustring.h"
#include "gcutscn.h"
#include "numemblk.h"
#include "nucamera.h"
#include <string.h>
}
#include "things.h"
#include "camera.h"
#include "DynoSDK/VuVec.h"

/* game/cutscn.cpp (PS2: Bionicle.ps2/cutscn.cpp): the cutscene manager. Names are the
 * PS2's (orig/ps2proto/stdump/types.h); the PC's manager is 0x60 smaller (its camera
 * object is), so every offset from CutCameraInUseCount on is the PS2's minus 0x60. */

struct Creature;
struct CreatureSet;
struct CreatureManager;
class GUIWindow;
struct bgprocinfo_s;
struct leveldata_s;
struct gamepad_s;
struct CutInfo;
struct CutSceneInfo;
struct CutSceneController;

/* The PS2's MemoryBuffer is lev.h's (and the editor library's own, different class): this
 * file only passes it around, so CutInfo keeps its four words raw. */
struct MemoryBuffer;
struct CutMemBuf {
    VARIPTR *MemPtr;
    VARIPTR *MemEnd;
    int Allocated;
    int Remaining;

    void Init(VARIPTR *ptr, VARIPTR *end) {
        MemPtr = ptr;
        MemEnd = end;
        Allocated = 0;
        Remaining = (int)(end->intaddr - ptr->intaddr);
    }
    VARIPTR *GetMemPtr() {
        return MemPtr;
    }
    VARIPTR *GetMemEnd() {
        return MemEnd;
    }
};

/* The editor's name for an instNUGCUTSCENE (gamesys.cpp's cutscene menus read it). */
typedef struct instNUGCUTSCENE_s CUTSCENE;

/* A scene a cutscene needs (PS2: SceneInfo, 0x24; the PC's is 0x20). */
struct SceneInfo {
    SceneInfo *next;
    SceneInfo *prev;
    char *name;
    char *file;
    short NoLoad : 1;
    bool Loaded; /* at 0x12 */
    VARIPTR *OverrideBuff;
    VARIPTR OverrideBuffEnd;
    NUGSCN *gscene;
};

/* A character a cutscene needs (PS2: CharacterInfo, 0x24). */
struct CharacterInfo {
    CharacterInfo *next;
    CharacterInfo *prev;
    char *name;
    char *file;
    bool loaded;
    NUHGOBJ *obj;
    NUANIMDATA2 *vtxanim;
    VARIPTR *OverrideBuff;
    VARIPTR OverrideBuffEnd;
};

/* One cutscene (PS2: CutSceneInfo, 0x48). */
struct CutSceneInfo {
    CutSceneInfo *next;
    CutSceneInfo *prev;
    char *name;
    char *file;
    float rate;
    short lastminutefixup : 1;
    short force_instanced : 1;
    short Loaded : 1;
    short CreatureType : 4;
    short unused : 9;
    char *search[3];
    char *replace[3];
    SceneInfo *sceneinfo;
    CharacterInfo *charinfo;
    NUGCUTSCENE *gcutscene;
    instNUGCUTSCENE *inst;
    VARIPTR *OverrideBuff;
    VARIPTR OverrideBuffEnd;

    CutSceneInfo() {
        if (this != NULL) {
            next = NULL;
            prev = NULL;
        }
    }
    instNUGCUTSCENE *GetLevelCutSceneInst(MemoryBuffer &Mem);
};

/* The PS2's CSListHdr<T>: a doubly linked list with a count. */
struct CSNode {
    CSNode *next;
    CSNode *prev;
};

/* The list header's untyped part: the one copy of the unlink every node type shares (0x41ee10). */
struct CSListRaw {
    CSNode *head;
    CSNode *tail;
    int m_count;

    void RemoveNode(CSNode *node);
};

template <class T> struct CSListHdr {
    T *head;
    T *tail;
    int m_count;

    CSListHdr() {
        if (this != NULL) {
            head = NULL;
            tail = NULL;
            m_count = 0;
        }
    }
    /* The membership test callers make, then the unlink (0x41ee10, one copy for every T). */
    void Remove(T *node) {
        ((CSListRaw *)this)->RemoveNode((CSNode *)node);
    }
    void FreeAll();
    /* The unlink as the one caller that inlines it has it. */
    __forceinline void Unlink(T *node) {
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
};

/* A cutscene file set's scenes, characters and cutscenes (PS2: CutInfo, 0x38). */
struct CutInfo {
    CSListHdr<SceneInfo> sceneInfo;
    CSListHdr<CharacterInfo> characterInfo;
    CSListHdr<CutSceneInfo> cutSceneInfo;
    CutMemBuf Mem;
    int loaded;

    __forceinline CutInfo() {
        Mem.MemPtr = NULL;
        Mem.MemEnd = NULL;
    }
    CutSceneInfo *FindCutSceneInfo(char *name);
    NUGSCN *FindScene(char *file);
    NUHGOBJ *FindCharacter(char *name);
    NUGCUTSCENE *FindCutScene(char *name);
    instNUGCUTSCENE *FindCutSceneInst(char *name);
    void Release();
    void Reset();
};

/* A matrix with a constructor: the controllers' VuMtx array gets a vector constructor iterator
 * (the empty constructor 0x48b330, folded into VuVec's: see LoadMtx in LoadingScreen.cpp). */
struct CutCtrlMtx : VuMtx {
    CutCtrlMtx();
};
#pragma comment(linker, "/alternatename:??0CutCtrlMtx@@QAE@XZ=??0VuVec@@QAE@XZ")

/* The AI's handle on a cutscene (PS2: CutSceneController, 0x1b0). */
struct CutSceneController {
    float mfTimerInit;
    float mfTimer;
    float mfMessageVal;
    instNUGCUTSCENE *mpCutscene;
    instNUGCUTSCENE *mpCutsceneWait;
    CreatureSet *mpCreatureSet;
    char mcMessage[16];
    char mcUniqueName[16];
    union {
        struct {
            unsigned int bDBSetFullAndActive : 1;
            unsigned int bDBCutsceneFinished : 1;
        };
        unsigned int miAllFlags;
    };
    char pad_03c[4];
    CutCtrlMtx AIMagnetMtx[4];
    short AIMagnetLocIx[4];
    Creature *AIMagnetCreature[4];
    char pad_158[8];
    VuMtx AIQueryMtx;
    short AIQueryLocIx;
    char pad_1a2[0x1b0 - 0x1a2];

    CutSceneController() {
        Reset();
    }
    int Used() {
        return mpCutscene != NULL || mpCutsceneWait != NULL || NuStrLen(mcUniqueName) != 0;
    }
    void Process();
    void SetCutscene(char *pcCutscene, float fTimer);
    void SetCutsceneWait(char *pcCutsceneWait);
    void SetCreatureSet(int iSet);
    void SetMessage(char *pcMessage, float fVal);

    /* Drops the cutscene, its message and its creature set (the AI's magnets and query too). */
    void Reset() {
        int k;

        mpCreatureSet = NULL;
        mpCutscene = NULL;
        mpCutsceneWait = NULL;
        miAllFlags = 0;
        for (k = 0; k < 4; k++) {
            AIMagnetLocIx[k] = -1;
        }
        for (k = 0; k < 4; k++) {
            AIMagnetCreature[k] = NULL;
        }
        memset(mcMessage, 0, 16);
        memset(mcUniqueName, 0, 16);
        AIQueryLocIx = -1;
    }
};

/* A sound effect waiting for its cutscene to start (PS2: CutSfx, 0x20). */
struct CutSfx {
    CutSfx *next;
    CutSfx *prev;
    instNUGCUTSCENE *icut;
    int sfxid;
    VuVec pos;

    static NUMEMBLK *memblk;
};

/* A character the cutscenes use that the level's AI owns (PS2: cutcharproxy_s). */
struct cutcharproxy_s {
    Creature *c;
    NUHGOBJ *gobj;
    char *name;
    short used : 1;
    short warned_no_ai : 1;
    short unused : 14;
    short pad;
};
typedef cutcharproxy_s CUTCHARPROXY;

/* A cutscene that waits for its music to seek (PS2: preseek_cutscene_s). */
struct preseek_cutscene_s {
    instNUGCUTSCENE *icut;
    VuMtx *mtx;
    int forwards;
    int waitatend;
    int reset;
    int jump_to_end;
    int id;
    int streamed;
    int cut_none;
};
typedef preseek_cutscene_s PRESEEK_CUT;

/* The cutscene directory and the cutscene table the config files fill (PS2: preLoadCSInfo,
 * preLoadCSDir). */
struct preLoadCSInfo {
    char *CutRef;
    char *CutsceneName;
    char *CharacterName;
    char *SceneName;
    NUGCUTSCENE *CutPtr;
};

struct preLoadCSDir {
    char *Dir;
    preLoadCSDir *Next;
};

/* The cutscene manager (PS2: CutSceneManager, 0x1140; the PC's is 0x10c0). Play is the
 * PS2's Trigger(instNUGCUTSCENE *...) (0x420290), Func_420bc0 its by-name Trigger,
 * Func_405800 the inline CinematicInProgress, Find the PS2's GetLevelCutSceneInst(
 * CutSceneInfo *). */
// VTABLE: BIONICLE 0x5c93a8
struct CutSceneManager : Thing {
    CutSceneManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
    /* 0x08 */ bgprocinfo_s *bgProc;
    /* 0x0c */ CutInfo *LevelCutInfo;
    /* 0x10 */ BaseCamera CutCamera;
    union {
        /* 0xa0 */ int CutCameraInUseCount; /* a countdown while the cutscene fades */
        int Field0a0;
    };
    union {
        /* 0xa4 */ instNUGCUTSCENE *CutCameraScene; /* the playing cutscene */
        instNUGCUTSCENE *Field0a4;
    };
    /* 0xa8 */ char *CutCameraSceneName;
    union {
        /* 0xac */ PRESEEK_CUT m_PendingCutscene;
        instNUGCUTSCENE *Field0ac; /* m_PendingCutscene.icut */
    };
    /* 0xd0 */ float m_PreseekTimeout;
    /* 0xd4 */ int m_PreSeekFailed;
    /* 0xd8 */ float m_FadeTimer;
    /* 0xdc */ cutcharproxy_s proxys[32];
    /* 0x2dc */ int num_proxys;
    /* 0x2e0 */ int ConsoleId;
    /* 0x2e4 */ int bgLoadComplete;
    /* 0x2e8 */ int draw;
    /* 0x2ec */ short m_ShutterMode;
    /* 0x2f0 */ int m_ShutterOnSfx;
    /* 0x2f4 */ int m_ShutterOffSfx;
    /* 0x2f8 */ int m_CamPanning;
    /* 0x2fc */ GUIWindow *m_FadeinWin;
    /* 0x300 */ GUIWindow *m_FadeoutWin;
    /* 0x304 */ GUIWindow *m_FadeinShutterWin;
    /* 0x308 */ GUIWindow *m_FadeoutShutterWin;
    /* 0x30c */ GUIWindow *m_FadeoutEndWin;
    /* 0x310 */ CSListHdr<CutSfx> m_CutSfxList;
    /* 0x31c */ int usepakfile;
    /* 0x320 */ CutSceneController m_ControlledCutscenes[8];
    /* 0x10a0 */ int FirstCutsceneOfLevelPlayed;
    /* 0x10a4 */ int FirstCutsceneOfLevelTriggered;
    /* 0x10a8 */ float TimeInLevel;
    /* 0x10ac */ int CharacterSlot;
    /* 0x10b0 */ VARIPTR *TempBuffPtr;
    /* 0x10b4 */ VARIPTR *TempBuffEnd;
    char pad_10b8[0x10c0 - 0x10b8]; /* the original allocates 0x10c0 bytes (AddOnceOnlyThings) */

    static CutInfo *GlobalCutInfo;
    static CutInfo *WeaponCutInfo;
    static int nTotalCutscenes;
    static preLoadCSInfo *CutsceneArrayData;
    static preLoadCSDir *CutsceneDirData;

    CUTSCENE *Find(bh_uintptr_t Node);
    int Play(CUTSCENE *Cs, VuMtx *mtx, int forwards, int waitatend, int reset, int jump_to_end, char *audio_name, int sfxid, VuVec *sfxpos, int cut_none);
    instNUGCUTSCENE *FindCutSceneInst(char *name);
    int Func_46df70();
    int Func_420bc0(char *Name, VuMtx *Mtx, int Forwards, int WaitAtEnd, int Reset, int a, char *b);
    int Func_405800();

    void Initialise();
    bool LoadVFXCutscene(char *cutName);
    CutSceneInfo *AddCutsceneInfo(CutInfo *OverloadCutInfo, char *refname, char *cutpath, char *scene, char *character, VARIPTR *buff, VARIPTR *buffEnd);
    char *FindDirectory(int id);
    void LoadingGlobal(VARIPTR *ptr, VARIPTR *end, char Slot);
    int FindVFXCutsceneID(char *refName);
    cutcharproxy_s *FindProxy(char *name);
    int FixProxy(char *name, Creature *c);
    int RemoveProxy(Creature *c);
    void CheckProxies();
    void FadeIn(int on);
    void FadeOut(int on);
    void Triggered(instNUGCUTSCENE *icut);
    void Skip(instNUGCUTSCENE *icut);
    int Rewind(instNUGCUTSCENE *icut);
    int StartPlayingCutscene(instNUGCUTSCENE *icut, VuMtx *mtx, int forwards, int waitatend, int reset, int jump_to_end);
    int SetPreseekCutscene(instNUGCUTSCENE *icut, VuMtx *mtx, int forwards, int waitatend, int reset, int jump_to_end, int id, int streamed, int cut_none);
    CutSceneController *AllocController();
    CutSceneController *AllocUniqueController(char *pcUniqueName);
    CutSceneController *FindController(char *pcUniqueName);
    CutSceneController *FindController(instNUGCUTSCENE *pCut);
    CutSceneInfo *FindPlayerCutScene(char *name, char creat);
    CutSceneInfo *FindNonPlayerCutScene(char *name, char creat);
    bool RemoveWeaponCSI(CutSceneInfo *refcsi);
    NUGSCN *FindScene(char *name);
    NUGCUTSCENE *FindCutScene(char *name);
    void LoadScenes(CutInfo *info);
    bool ScenePresent(CutInfo *Info, SceneInfo *Scene);
    void LoadCharacters(CutInfo *info);
    void LoadCutScenes(CutInfo *info, int bgload, NUGSCN *levelscene);
    void LoadFunc(CutInfo *info, int bgload, NUGSCN *levelscene);
    static void xfnCutscene(NUFPAR *fp);
    static void xfnDir(NUFPAR *fp);
    static void xfnEnd(NUFPAR *fp);
    static void xfnCutsceneList(NUFPAR *fp);
    static NUFPCOMJMP CutList_com[3];

    virtual ~CutSceneManager();
    virtual void LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual int RemoveDependancies(int DepType, bh_intptr_t Id);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad);
    virtual void PostRender(int Param);
    virtual void Reset();
};

/* CutSceneManager::CinematicInProgress as the inline the PS2 has in UpdateSFX,
 * ProcessHealthPulse, ProcessFaceOn3D, MusicChangeAllowed and the boss files; the original's
 * out-of-line copy is Func_405800 (0x405800). */
static __forceinline int CinematicInProgress(CutSceneManager *m) {
    if ((m->Field0ac != NULL && m->Field0ac->cutscene->cameras != NULL) || m->Field0a0 != 0 || m->Field0a4 != NULL) {
        return 1;
    }
    return 0;
}

/* The cutscene camera is on (the PS2 inlines it: PickupManager::Process, ChooseOpponent). */
static __forceinline int CutCameraActive(CutSceneManager *m) {
    if (m->CutCameraInUseCount != 0 || m->CutCameraScene != NULL) {
        return 1;
    }
    return 0;
}

/* cutscn.cpp (PS2 name; was DAT_00648c50). */
extern CutSceneManager *theCutSceneManager;

#endif
