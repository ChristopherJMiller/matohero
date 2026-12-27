extern "C" {
#include "nustring.h"
#include "numemblk.h"
#include "numem.h"
int LookupDebrisEffectPage(char *name, char pageid);

#include "nuportal.h"
#include "nufloat.h"
#include "nurand.h"
#include "nucamera.h"
#include "nuqfnt.h"
#include <math.h>
}
#include "creaturemgr.h"
#include "lev.h"
#include "gui/guimaker/guimaker.h"
#include "cutscn.h"
#include "gamesys.h"
#include "terrchar.h"
#include "gameai.h"
#include "scenemgr.h"
#include "scenemgr_raycast.h"
#include "support.h"
#include "Engine/DynoScene.h"
#include "Geoms/KdTerrain.h"
#include "nuvec.h"
#include "aicreat.h"
extern "C" {
#include "gamelib/audio.h"
}
/* The plugin hook points (docs/plugins.md 2.6): empty unless the port build has BH_PLUGINS=ON. */
#include "../plugin/bh_hooks.h"

/* game/creaturemgr.cpp (PC 0x419ad0-0x41d330; PS2: Bionicle.ps2/creaturemgr.cpp). */

/* The path system's nodes (AIPATHSYS, AIPATH, AIPATHNODE of gameai/aisys): the LOS checks
 * walk them. */
struct LOSPATHNODE {
    char pad_00[4];
    NUVEC p;
    char pad_10[0x29 - 0x10];
    unsigned char appflags; /* bit 1: out of the player's line of sight */
    char pad_2a[0x58 - 0x2a];
};
struct LOSPATH {
    char pad_00[0x10];
    unsigned char nnodes;
    char pad_11[0x7c - 0x11];
    LOSPATHNODE *nodes;
};
struct LOSPATHSYS {
    unsigned char npaths;
    char pad_01[3];
    LOSPATH **paths;
};
/* An AI locator (AILOCATOR): only the position. */
struct LOSLOCATOR {
    char name[16];
    NUVEC pos;
};

extern "C" int sprintf(char *buffer, const char *format, ...);

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern char *DAT_0064dc80;

void InitBossHearts();
typedef void NUMTLCREATEVARIANTS3(NUMTL *forced, unsigned int *shaders, int n);
struct FPSPlayer;
struct LevelManager;
extern LevelManager *DAT_006517c0;
extern NUQFNT *DAT_006524f0;
extern int gui_input_blocked_65251c;
void DbgPrint(int x, int y, int origin, unsigned int colour, char *fmt, ...);
extern FPSPlayer *DAT_00652cbc;
extern "C" void AISysProcess(AISYS_s *aisys, void *player, void *player2);
extern "C" void AISysCreatureInteraction2D(AISYS_s *aisys, int nobjs, void **apiobjs, int *dontpush, float _FRAMETIME);
extern CreatureData CData;
extern VuVecData v010;
extern VARIPTR *DAT_0064ecd0;
extern int DAT_0063fd10;
extern float FRAMETIME;

extern "C" void *SetAIMessage(void *sys, char *name, float val, void *message);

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

/* Whether the player (its slot in the 64-bit area mask at AIAREA + 0x30) stands in an area. */
#define PLAYER_IN_AREA(area) \
    (((unsigned __int64)1 << DAT_00652cbc->ApiId) & *(unsigned __int64 *)((char *)(area) + 0x30))

// GLOBAL: BIONICLE 0x608f10
int DAT_00608f10 = 0x10;

/* How many line-of-sight rays the three LOS passes may cast per frame. */
// GLOBAL: BIONICLE 0x5fa378
int LOSChecksPerFrame = 2;

// GLOBAL: BIONICLE 0x648b70
NUMTL *CreatureManager::m_CreatureHitMtl;

/* The debris effect pages the constructor looks up ("BDust2", "Backfire"). */
// GLOBAL: BIONICLE 0x648b74
int DAT_00648b74;

// GLOBAL: BIONICLE 0x648b78
NUMTL *CreatureManager::m_CreatureGlassMtlPool[32];

// GLOBAL: BIONICLE 0x648bf8
CreatureManager *theCreatureManager;

// GLOBAL: BIONICLE 0x648bfc
int DAT_00648bfc;

// GLOBAL: BIONICLE 0x648c18
int DAT_00648c18;
// GLOBAL: BIONICLE 0x648c1c
int DAT_00648c1c;

// FUNCTION: BIONICLE 0x419e80
int CreatureManager::RemoveDependancies(int DepType, bh_intptr_t Id) {
    if (DepType == 2 && BossCreature == (Creature *)Id) {
        BossCreature = NULL;
        // STRING: BIONICLE 0x5c91f4
        theGuiMaker->ActivateWindow("boss_health", 0);
        BossMaskIcon = NULL;
    }
    return m_Creatures.RemoveDependancies(DepType, Id);
}

/* The vector from a creature's position to a point raised by half a unit (the LOS rays aim
 * at the middle of the node), the way the original's inlined subtraction returns it. */
static __forceinline VuVec SubRaised(const VuVec &a, const VuVec &b) {
    VuVec r;
    r.y = a.y + 0.5f;
    r.x = a.x - b.x;
    r.y = r.y - b.y;
    r.z = a.z - b.z;
    return r;
}

// FUNCTION: BIONICLE 0x419ed0
void CreatureManager::ProcessNodeLOS() {
    VuVec dv;
    AISYS_s *aisys = ((GameAI *)DAT_0064dc80)->aisys;
    Creature *cr0;
    LOSPATHNODE *node;
    VuVec dir;
    VuVec p;
    int num_checks = LOSChecksPerFrame;

    if (aisys->aipathsys != NULL && aisys->aipathsys->npaths != 0 && aisys->aipathsys->paths[0]->nnodes != 0 && DAT_00652cbc != NULL) {
        if (m_LOSPath >= aisys->aipathsys->npaths) {
            m_LOSPath = 0;
            m_LOSNode = 0;
        }
        if (m_LOSNode >= aisys->aipathsys->paths[m_LOSPath]->nnodes) {
            m_LOSNode = 0;
        }
        if (DAT_00652cbc != NULL) {
            cr0 = FPSPLAYER_CREATURE(DAT_00652cbc);
        } else {
            cr0 = NULL;
        }
        if (num_checks != 0) {
            do {
                node = &aisys->aipathsys->paths[m_LOSPath]->nodes[m_LOSNode];
                if (node != NULL) {
                    *(NUVEC *)&p = node->p;
                    dv = SubRaised(p, cr0->GetPos());
                    VuVec v;
                    v = dv;
                    float fMagSqr = dv.x * dv.x + (dv.y * dv.y + dv.z * dv.z);
                    if (fMagSqr < 10000.0f) {
                        float fMag;
                        /* The original keeps the magnitude's pointer in ecx (0x41a057, stored to
                         * [esp+0x24] for the asm) and passes it as operator*'s this at 0x41a0a3
                         * with no second lea: a pointer local (round 70's kind). */
                        VuVec *pv = &v;
                        VU_MAGNITUDE(*pv, fMag)
                        float Tofi = fMag;
                        dir = *pv * (1.0f / fMag);
                        if (SceneMgr->RayCast(cr0->GetPos(), dir, Tofi, 6, NULL) != NULL) {
                            node->appflags |= 2;
                        } else {
                            node->appflags &= ~2;
                        }
                        num_checks--;
                    } else {
                        node->appflags |= 2;
                    }
                }
                m_LOSNode++;
                if (m_LOSNode >= aisys->aipathsys->paths[m_LOSPath]->nnodes) {
                    m_LOSPath++;
                    m_LOSNode = 0;
                    if (m_LOSPath >= aisys->aipathsys->npaths) {
                        m_LOSPath = 0;
                        return;
                    }
                }
            } while (num_checks != 0);
        }
    }
}

// FUNCTION: BIONICLE 0x41a170
void CreatureManager::ProcessLocatorLOS() {
    Creature *cr0;
    AiLocatorGroupSys *lgsys = ((GameAI *)DAT_0064dc80)->LocatorGroups;
    AiLocatorGroup *lg;
    LOSLOCATOR *loc;
    VuVec dir;
    VuVec dv;
    VuVec p;
    int num_checks = LOSChecksPerFrame;

    if (DAT_00652cbc != NULL) {
        if (m_LOSLocatorGroup >= lgsys->ngroups) {
            m_LOSLocatorGroup = 0;
            m_LOSLocatorIx = 0;
        }
        if (m_LOSLocatorIx >= lgsys->groups[m_LOSLocatorGroup].nlocators) {
            m_LOSLocatorIx = 0;
        }
        if (DAT_00652cbc != NULL) {
            cr0 = FPSPLAYER_CREATURE(DAT_00652cbc);
        } else {
            cr0 = NULL;
        }
        if (num_checks != 0) {
            do {
                lg = &lgsys->groups[m_LOSLocatorGroup];
                loc = (LOSLOCATOR *)lgsys->groups[m_LOSLocatorGroup].locators[m_LOSLocatorIx];
                if (loc != NULL) {
                    *(NUVEC *)&p = loc->pos;
                    dv = SubRaised(p, cr0->GetPos());
                    VuVec v;
                    v = dv;
                    float fMagSqr = dv.z * dv.z + dv.y * dv.y + dv.x * dv.x;
                    if (fMagSqr < 10000.0f) {
                        float fMag;
                        VU_MAGNITUDE(v, fMag)
                        dir = v * (1.0f / fMag);
                        DynoRay Ray;
                        RayResult Result;
                        Ray.Origin = cr0->GetPos();
                        Ray.Normal = dir;
                        Ray.Length = fMag;
                        Ray.MinTime = 0.0f;
                        Ray.MaxTime = fMag;
                        if (SceneMgr->Scene->RayCast(Ray, Result, (RayFlags)0, 6) != NULL) {
                            lg->flags[m_LOSLocatorIx] |= 2;
                        } else {
                            lg->flags[m_LOSLocatorIx] &= ~2;
                        }
                        num_checks--;
                    } else {
                        lg->flags[m_LOSLocatorIx] |= 2;
                    }
                }
                m_LOSLocatorIx++;
                if (m_LOSLocatorIx >= lgsys->groups[m_LOSLocatorGroup].nlocators) {
                    m_LOSLocatorGroup++;
                    m_LOSLocatorIx = 0;
                    if (m_LOSLocatorGroup >= lgsys->ngroups) {
                        m_LOSLocatorGroup = 0;
                        return;
                    }
                }
            } while (num_checks != 0);
        }
    }
}

/* The AI editor's flags word (aisys.h's AIEDITOR; it can't be included here, this file has its
 * own AISYS_s): bit 1 is `active`. */
extern "C" char *aieditor;
#define AIEDITOR_ACTIVE() ((*(unsigned char *)(aieditor + 0x24c74) & 2) != 0)

/* The cutscene camera is on (the PS2 inlines it in Render and Slot30). */
static __forceinline int CutCamActive(CutSceneManager *m) {
    if (m->CutCameraInUseCount != 0 || m->CutCameraScene != NULL) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41a4d0
void CreatureManager::Render(int Param) {
    if (theCutSceneManager == NULL || !CutCamActive(theCutSceneManager) ||
        (CutCamActive(theCutSceneManager) && theCutSceneManager->m_CamPanning != 0)) {
        if (aieditor == NULL || !AIEDITOR_ACTIVE()) {
            m_Creatures.Render();
        }
        DAT_006517c0->SetDefaultComplexShadows();
    }
}

// FUNCTION: BIONICLE 0x41a530
void CreatureManager::PostRender(int Param) {
    if (theCutSceneManager == NULL || theCutSceneManager->CutCameraInUseCount != 3) {
        if (aieditor == NULL || !AIEDITOR_ACTIVE()) {
            m_Creatures.PostRender();
        }
    }
}

// FUNCTION: BIONICLE 0x41a560
void CreatureManager::PostFxRender(int Param) {
    if (theCutSceneManager == NULL || theCutSceneManager->CutCameraInUseCount != 3) {
        if (aieditor == NULL || !AIEDITOR_ACTIVE()) {
            m_Creatures.PostFxRender();
        }
    }
}

// FUNCTION: BIONICLE 0x41a590
void CreatureManager::Slot30() {
    if (theCutSceneManager == NULL || !CutCamActive(theCutSceneManager) ||
        (CutCamActive(theCutSceneManager) && theCutSceneManager->m_CamPanning != 0)) {
        if (aieditor == NULL || !AIEDITOR_ACTIVE()) {
            m_Creatures.Render();
        }
    }
}

// FUNCTION: BIONICLE 0x41a5f0
void CreatureManager::SetBossCreature(Creature *c) {
    if (c != NULL) {
        if (c->cdata->BossMask != NULL) {
            BossMaskIcon = theGuiMaker->FindIcon(c->cdata->BossMask);
        } else {
            BossMaskIcon = NULL;
        }
        InitBossHearts();
        theGuiMaker->ActivateWindow("boss_health", 1);
        c->Boss = 1;
    } else {
        theGuiMaker->ActivateWindow("boss_health", 0);
        BossMaskIcon = NULL;
        if (BossCreature != NULL) {
            BossCreature->Boss = 0;
        }
    }
    BossCreature = c;
}

// FUNCTION: BIONICLE 0x41a690
void CreatureManager::InitAICreatures(AISYS_s *aisys) {
    int i;

    KamikazeeActive = 0;
    KamikazeeTime = 0.0f;
    if (aisys != NULL) {
        for (i = 0; i < aisys->ncreatures; i++) {
            AICREATURE *aicreat = &aisys->creatures[i];
            CREATUREINFO *info = &m_CreatureInfo[i];
            info->Dead = 0;
            info->Suspended = 0;
            info->Group = 0;
            info->RoomId = (char)NuPortalWhichRoom(((leveldata_s *)DAT_006509e8)->Scene, &aicreat->pos);
            info->NumRespawn = 0;
            info->Health = 0;
            info->NextCheckTime = 0.0f;
            info->cr = NULL;
        }
        aisys->done_reset = 0;
    }
}

// FUNCTION: BIONICLE 0x41a710
void CreatureManager::ProcessOnPlayerDeath() {
    m_Creatures.ProcessOnPlayerDeath();
}

// FUNCTION: BIONICLE 0x41a720
int CreatureSwitch::GetState() {
    int v = 0;

    if (Area != NULL) {
        if (DAT_00652cbc != NULL) {
            if (PLAYER_IN_AREA(Area) != 0) {
                v = 1;
            }
        }
    } else if (Message != NULL) {
        v = (int)Message->val;
    } else if (Shootable != NULL) {
        v = Shootable->Active != 0;
    } else if (Puzzle != NULL) {
        v = (unsigned char)~*(unsigned char *)(*(char **)Puzzle + 0x1e0) & 1;
    } else if (Context != NULL) {
        if (DAT_00652cbc->InsideContext != 0 && Context == (contextmovedata_s *)DAT_006517c0->CurrentContextMoveArea) {
            v = 1;
        } else {
            v = 0;
        }
    } else if (SetId > 0) {
        v = theCreatureManager->CreatureSet_GetState(SetId);
    } else {
        return Val;
    }
    return v == Val;
}

// FUNCTION: BIONICLE 0x41a900
int CreatureSet::CanRespawn() {
    int ret = 0;

    if (Respawn) {
        ret = 1;
        if (MaxAlive > 0 && NumAlive >= MaxAlive) {
            ret = 0;
        }
        if (MaxRespawn > 0 && NumRespawn >= MaxRespawn) {
            ret = 0;
        }
    }
    return ret;
}

// FUNCTION: BIONICLE 0x41a930
int CreatureSet::GetNumAlive() {
    return NumAlive;
}

// FUNCTION: BIONICLE 0x41a960
void CreatureMsgCont::Process() {
    unsigned int bState1;
    bState1 = 0;
    unsigned int bState2 = 0;
    int bSuccess = 0;

    if (NULL != DAT_00652cbc) {
        if (mpArea1 != NULL && PLAYER_IN_AREA(mpArea1) != 0) {
            bState1 = 1;
        }
        if (mpArea2 != NULL && PLAYER_IN_AREA(mpArea2) != 0) {
            bState2 = 1;
        }
    }
    switch (iMode) {
    case 0:
        if ((bStickyState1 || bState1) && (bStickyState2 || bState2)) {
            bSuccess = 1;
        }
        break;
    case 1:
        if (bState1 || bState2) {
            bSuccess = 1;
        }
        break;
    case 2:
        if (bStickyState1 && bState2) {
            bSuccess = 1;
        }
        break;
    }
    bPrevState1 = bState1;
    bPrevState2 = bState2;
    bStickyState1 |= bState1;
    bStickyState2 |= bState2;
    if (bSuccess) {
        SetAIMessage(((GameAI *)DAT_0064dc80)->aimessagesys, mcMessage, 1.0f, NULL);
    }
}

/* The creatures alive plus those still to come: the waiting ones, limited by the respawns left. */
__inline int CreatureSet::GetNumCreatures() {
    if (MaxRespawn > 0) {
        int left = MaxRespawn - NumRespawn;
        return NumAlive + (NumWaiting < left ? NumWaiting : left);
    }
    return NumAlive + NumWaiting;
}

// FUNCTION: BIONICLE 0x41bf80
void CreatureSet::Update() {
    if (State == 0 && ActivationSwitch.GetState()) {
        State = 1;
    }
    if (State == 1) {
        if (DeactivationSwitch.GetState()) {
            State = 2;
        }
        if (GetNumCreatures() == 0 && !RespawnOnEmpty) {
            State = 2;
        }
        if (NumAlive == TotalMembers) {
            RespawnFilling = 0;
        } else if (NumAlive == 0) {
            RespawnFilling = 1;
        }
    }
    if (State == 1) {
        CreatureSwitch *sw = &RespawnSwitch;
        Respawn = sw->GetState();
        if (sw->Puzzle != NULL && sw->Puzzle->Colour == 7) {
            if (*(char *)(Game.GenFlags + 0x86) != 0 && NumAlive == 0) {
                DAT_006517c0->TriggerGrowable = 1;
            }
            if (DAT_00652cbc->GoldMode != 0 || DAT_00652cbc->CanGoGold != 0) {
                Respawn = 0;
            }
        }
        SHOOTABLE *sh = sw->Shootable;
        int hp;
        if (sh != NULL && sh->Vortex != 0 && (hp = sh->Hits) >= 0 &&
            hp < (int)DAT_00652cbc->CurrentLegoCount) {
            Respawn = 0;
            return;
        }
        if (RespawnOnEmpty && !RespawnFilling) {
            Respawn = 0;
        }
        return;
    }
    Respawn = 0;
}

// FUNCTION: BIONICLE 0x41a940
int CreatureSet::GetNumActive() {
    return NumActive;
}

// FUNCTION: BIONICLE 0x41a840
void CreatureSwitch::GetName(char *name, int len) {
    if (Area != NULL) {
        NuStrNCpy(name, (char *)Area, len);
    } else if (Message != NULL) {
        NuStrNCpy(name, (char *)Message + 8, len);
    } else if (Shootable != NULL) {
        NuStrNCpy(name, Shootable->Name, len);
    } else if (Puzzle != NULL) {
        NuStrNCpy(name, Puzzle->Name, len);
    } else if (SetId > 0) {
        sprintf(name, "%d", SetId);
    } else {
        NuStrNCpy(name, "none", len);
    }
}

// FUNCTION: BIONICLE 0x405710
inline PushVec &PushVec::operator-=(const VuVec &b) {
    x = x - b.x;
    y = y - b.y;
    z = z - b.z;
    return *this;
}

static __inline VuVec CrossVec(VuVec &a, VuVec &b) {
    VuVec r;
    NuVecCross((NUVEC *)&r, (NUVEC *)&a, (NUVEC *)&b);
    return r;
}

// FUNCTION: BIONICLE 0x41ab60
Creature *CreatureManager::NewCreature(int id) {
    int cdid = ((GameAI *)DAT_0064dc80)->RemapCreatureId(id);
    Creature *cr = new (1) Creature(cdid, 0);

    if (cr != NULL) {
        if (cr->m_ok == 0) {
            cr->~Creature();
            NuMemBlkFree(CreatureList::memblk, cr);
        } else {
            m_Creatures.Add(cr);
            BH_HOOK_CREATURE_SPAWNED(cr);
            return cr;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41ac30
Creature *CreatureManager::AddDynamicCreature(int id, VuVec &pos, int yrot, char *scriptname, AIPATHINFO_s *pathinfo, AIGROUP_s *group, int set_on_surface, int creature_set) {
    Creature *cr = NewCreature(id);

    if (cr == NULL) {
        return NULL;
    }
    cr->ResetDynamicCreature(pos, yrot, scriptname, pathinfo, group, NULL, set_on_surface, creature_set);
    return cr;
}

// FUNCTION: BIONICLE 0x41ac80
Creature *CreatureManager::AddDynamicSplineCreature(int id, char *scriptname, AIGROUP_s *group, BIOSPLINE *spline, VuVec *offset) {
    Creature *cr = NewCreature(id);
    VuVec vStart;
    VuVec vPointAlongSpline;
    VuVec vDir;
    VuVec vClosestPoint;

    if (cr == NULL) {
        return NULL;
    }
    TerrainCharacter *tc = CREATURE_TERRCHAR(cr);
    FindBestSplinePoint(spline, 0.0f, &vStart, 0);
    cr->ApiAngY = 0;
    cr->ApiPos = *(NUVEC *)&vStart;
    cr->ResetDynamicCreature(vStart, 0, scriptname, NULL, group, NULL, 0, 0);
    cr->FollowingSpline = spline;
    KdTerrain *terrain = SceneMgr->Scene->GetTerrain();
    float dist = terrain->SqrDistanceFromPoint(vStart, vClosestPoint, 2.0f);
    VuVec *m1;
    if (dist <= 4.0f) {
        VuVec n = vStart - vClosestPoint;
        m1 = (VuVec *)tc->Mtx.m[1];
        (*m1) = n;
        NuVecNorm((NUVEC *)&(*m1), (NUVEC *)&(*m1));
        (*m1).w = 1.0f;
    } else {
        m1 = (VuVec *)tc->Mtx.m[1];
        (*m1) = *(VuVec *)&v010;
    }
    tc->Upwards = (*m1);
    FindBestSplinePoint(spline, 0.1f, &vPointAlongSpline, 0);
    vDir = vStart - vPointAlongSpline;
    NuVecNorm((NUVEC *)&vDir, (NUVEC *)&vDir);
    vDir.w = 1.0f;
    VuVec c0 = CrossVec((*m1), vDir);
    VuVec *m0 = (VuVec *)tc->Mtx.m[0];
    (*m0) = c0;
    NuVecNorm((NUVEC *)m0, (NUVEC *)m0);
    (*m0).w = 1.0f;
    (*m1) = CrossVec(vDir, (*m0));
    (*(VuVec *)tc->Mtx.m[2]) = vDir;
    tc->CanWalkOnWalls = 1;
    tc->ClimbWallMode = 1;
    return cr;
}

// FUNCTION: BIONICLE 0x41af70
CreatureMsgCont *CreatureManager::GetMsgCont() {
    int i;

    for (i = 0; i < 8; i++) {
        if (m_MsgCont[i].mpArea1 == NULL && m_MsgCont[i].mpArea2 == NULL) {
            return &m_MsgCont[i];
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41afb0
NUMTL *CreatureManager::GetGlassMtl() {
    int i;

    for (i = 0; i < 32; i++) {
        if (m_CreatureGlassMtls[i].Used == 0) {
            m_CreatureGlassMtls[i].Used = 1;
            return m_CreatureGlassMtls[i].Mtl;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x41c2d0
Creature *CreatureManager::GetCreById(int id) {
    Creature *cr;

    for (cr = m_Creatures.head; cr != NULL; cr = cr->next) {
        if (cr->m_id == id) {
            break;
        }
    }
    return cr;
}

// FUNCTION: BIONICLE 0x41afe0
void CreatureManager::ReleaseGlassMtl(NUMTL *mtl) {
    int i;

    for (i = 0; i < 32; i++) {
        if (m_CreatureGlassMtls[i].Mtl == mtl) {
            m_CreatureGlassMtls[i].Used = 0;
            return;
        }
    }
}

// FUNCTION: BIONICLE 0x41b010
__inline void CreatureManager::SetAttackStatus(Creature *cre, int AmAttacking) {
    if (cre != NULL && cre->cdata != NULL) {
        int WasAttacking = cre->HasSetAttackMode;
        if (AmAttacking != WasAttacking) {
            if (AmAttacking) {
                m_SharedInfo[cre->cdata->id].NumAttacking++;
            } else {
                m_SharedInfo[cre->cdata->id].NumAttacking--;
            }
            cre->HasSetAttackMode = AmAttacking;
        }
    }
}

// FUNCTION: BIONICLE 0x41b070
int CreatureManager::GetNumAttackers(Creature *cre) {
    if (cre != NULL && cre->cdata != NULL) {
        return m_SharedInfo[cre->cdata->id].NumAttacking;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41c270
Creature *CreatureManager::FindNamedCreature(char *name) {
    Creature *cr;

    for (cr = m_Creatures.head; cr != NULL; cr = cr->next) {
        if (cr->AiIndex != 0xff) {
            AICREATURE *aicreat = &((GameAI *)DAT_0064dc80)->aisys->creatures[cr->AiIndex];
            if (aicreat != NULL && NuStrICmp(name, aicreat->name) == 0) {
                break;
            }
        }
    }
    return cr;
}

// FUNCTION: BIONICLE 0x41a950
int CreatureSet::GetNumRespawned() {
    return NumRespawn;
}

// FUNCTION: BIONICLE 0x419b40
int CreatureManager::CreatureSet_GetState(int set) {
    if (set > 0 && set < 33) {
        return m_CreatureSets[set].State;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x41c0f0
void CreatureManager::RemoveCreature(Creature *cr) {
    Creature *other = NULL;
    int i;

    theCutSceneManager->RemoveProxy(cr);
    if (m_LOSCreatures[0] == cr) {
        m_LOSCreatures[0] = cr->next;
        m_LOSCreatures[1] = NULL;
    }
    if (m_LOSCreatures[1] == cr) {
        m_LOSCreatures[1] = cr->next;
    }
    int mask = ~(1 << cr->m_id);
    for (i = 0; i < 48; i++) {
        m_LOSTable[i] &= mask;
    }
    m_LOSTable[cr->m_id] = 0;
    Game.RemoveDependancies(1, (bh_intptr_t)CREATURE_TARGET(cr));
    Game.RemoveDependancies(2, (bh_intptr_t)cr);
    for (other = m_Creatures.head; other != NULL; other = other->next) {
        if (other != cr) {
            if (cr == other->LastHitBy) {
                other->LastHitBy = NULL;
            }
            if (cr == other->Opponent) {
                other->Opponent = NULL;
                other->ai_opponent = NULL;
            }
            if ((other->m_KnowsAbout & ((unsigned __int64)1 << cr->m_id)) != 0) {
                other->m_KnowsAbout &= ~((unsigned __int64)1 << cr->m_id);
            }
        }
    }
    SetAttackStatus(cr, 0);
    BH_HOOK_CREATURE_REMOVED(cr);
    m_Creatures.Unlink(cr);
    cr->~Creature();
    NuMemBlkFree(CreatureList::memblk, cr);
}

/* A sorted list of the creatures that want to spawn this frame, fewest respawns first
 * (PS2: SpawnList, local to creaturemgr.cpp). */
struct SpawnList {
    struct {
        AICREATURE *creat;
        CREATUREINFO *info;
        int ix;
    } entries[16];
    int count;

    SpawnList() {
        count = 0;
    }
    void Add(AICREATURE *creat, CREATUREINFO *info, int ix);
};

// FUNCTION: BIONICLE 0x41aa80
void SpawnList::Add(AICREATURE *creat, CREATUREINFO *info, int ix) {
    int i;
    int j;

    for (i = 0; i < count; i++) {
        if (info->NumRespawn < entries[i].info->NumRespawn) {
            break;
        }
    }
    if (i < count) {
        if (count < 16) {
            count++;
        }
        for (j = count - 1; j > i; j--) {
            entries[j] = entries[j - 1];
        }
        entries[i].creat = creat;
        entries[i].info = info;
        entries[i].ix = ix;
    } else if (count < 16) {
        entries[count].creat = creat;
        entries[count].info = info;
        entries[count].ix = ix;
        count++;
    }
}

/* The creature counts ManageAICreatures keeps (names ours): the creatures managed, and the
 * ones whose target flag at Target + 0x25 bit 1 is set. */
// GLOBAL: BIONICLE 0x648c20
int NumCreatures;
// GLOBAL: BIONICLE 0x648c24
int NumTargetFlagCreatures;

/* The creature's TargetInfo's AbilityTarget bit (0x200 of the word at 0x24): by member in the port builds. */
#ifdef __clang__
#define CREATURE_TARGET_FLAG(cr) (CREATURE_TARGET(cr)->AbilityTarget)
#else
#define CREATURE_TARGET_FLAG(cr) (*(unsigned int *)((cr)->Target + 0x24) & 0x200)
#endif

/* The creature set accessors ManageAICreatures has expanded in place (PS2: CreatureManager's
 * inline CreatureSet_*; out-of-range sets read as 0). */
static __forceinline int SetIsActive(CreatureManager *m, int set) {
    if (set > 0 && set < 33) {
        return m->m_CreatureSets[set].State == 1;
    }
    return 0;
}
static __forceinline float SetResumeRange(CreatureManager *m, int set) {
    if (set > 0 && set < 33) {
        return m->m_CreatureSets[set].fResumeRangeXZ;
    }
    return 0.0f;
}
static __forceinline int SetPortalCheck(CreatureManager *m, int set) {
    if (set > 0 && set < 33) {
        return m->m_CreatureSets[set].PortalCheck;
    }
    return 0;
}
static __forceinline int SetRespawnOffScreen(CreatureManager *m, int set) {
    if (set > 0 && set < 33) {
        return m->m_CreatureSets[set].bRespawnOffScreen;
    }
    return 0;
}
static __forceinline float SetRespawnOffScreenRangeXZ(CreatureManager *m, int set) {
    if (set > 0 && set < 33) {
        return m->m_CreatureSets[set].fRespawnOffScreenRangeXZ;
    }
    return 0.0f;
}
static __forceinline int SetCanRespawn(CreatureManager *m, int set) {
    if (set > 0 && set < 33) {
        CreatureSet *cs = &m->m_CreatureSets[set];
        int ret = 0;
        if (cs->Respawn) {
            ret = 1;
            if (cs->MaxAlive > 0 && cs->NumAlive >= cs->MaxAlive) {
                ret = 0;
            }
            if (cs->MaxRespawn > 0 && cs->NumRespawn >= cs->MaxRespawn) {
                ret = 0;
            }
        }
        return ret;
    }
    return 0;
}

extern float NextCheckHalf;

// FUNCTION: BIONICLE 0x41c5a0
void CreatureManager::ManageAICreatures(AISYS_s *aisys) {
    float d2;
    SpawnList spawnlist;
    AICREATURE *aicreat;
    Creature *next;
    CREATUREINFO *cinfo;
    Creature *cr;
    int i;
    int add;
    int remove;
    int clipremove;
    float d2_spawn;
    VuVec vPos;
    VuVec vMax;
    VuMtx Mtx;
    VuVec vMin;

    for (i = 0; i < 33; i++) {
        m_CreatureSets[i].NumAlive = 0;
        m_CreatureSets[i].NumActive = 0;
        m_CreatureSets[i].NumWaiting = 0;
        m_CreatureSets[i].TotalMembers = 0;
    }
    for (cr = m_Creatures.head; cr != NULL; cr = cr->next) {
        m_CreatureSets[cr->Set].NumAlive++;
        m_CreatureSets[cr->Set].NumActive++;
    }
    for (i = 0; i < aisys->ncreatures; i++) {
        aicreat = &aisys->creatures[i];
        cinfo = &m_CreatureInfo[i];
        if (aicreat->aitype == 0xff) {
            continue;
        }
        m_CreatureSets[aicreat->set].TotalMembers++;
        if (!cinfo->Dead && cinfo->cr == NULL) {
            if ((cinfo->NumRespawn > 0 && !cinfo->Suspended) || m_CreatureSets[aicreat->set].MaxAlive > 0) {
                m_CreatureSets[aicreat->set].NumWaiting++;
            } else {
                m_CreatureSets[aicreat->set].NumAlive++;
            }
        }
    }
    NumCreatures = 0;
    NumTargetFlagCreatures = 0;
    for (i = 0; i < 33; i++) {
        m_CreatureSets[i].Update();
    }
    for (i = 0; i < 8; i++) {
        m_MsgCont[i].Process();
    }
    for (cr = m_Creatures.head; cr != NULL; cr = next) {
        next = cr->next;
        unsigned char ix = cr->AiIndex;
        if (ix != 0xff) {
            cinfo = &m_CreatureInfo[ix];
            aicreat = &aisys->creatures[ix];
        } else {
            cinfo = NULL;
            aicreat = NULL;
        }
        remove = cr->ManageAiState();
        clipremove = 0;
        d2 = VuVecDistSqr(&cr->GetPos(), &DAT_00652cbc->GetPos());
        if (aicreat != NULL) {
            vPos = VuVec(&aicreat->pos.x);
            d2_spawn = VuVecDistSqr(&vPos, &DAT_00652cbc->GetPos());
            if (d2_spawn < d2) {
                d2 = d2_spawn;
            }
        }
        if (d2 > cr->cdata->SUSPENDDISTSQR) {
            if (cr->room_id == -1 || Game.PortalRoomList[0][cr->room_id] != 0) {
                goto check_resume;
            } else if (cinfo != NULL) {
                if (!(cinfo->RoomId != -1 && Game.PortalRoomList[0][cinfo->RoomId] == 0)) {
                check_resume:
                    float resumeRange = 0.0f;
                    if (aicreat != NULL && aicreat->set > 0) {
                        resumeRange = SetResumeRange(this, aicreat->set);
                    }
                    if (d2 > cr->cdata->SUSPENDDIST2SQR && d2 > resumeRange * resumeRange) {
                        clipremove = 1;
                    }
                } else {
                    clipremove = 1;
                }
            } else {
                clipremove = 1;
            }
        }
        if (aicreat != NULL && aicreat->activate_type > 0) {
            clipremove = 0;
        } else if (clipremove) {
            remove = 1;
        }
        if ((cr->Set > 0 && !SetIsActive(this, cr->Set)) || remove) {
            /* The original tests aicreat here (test ebx at 0x41c8b6), the pointer this arm reads. */
            if (aicreat != NULL) {
                if (!(clipremove && cr->ApiDead == 0)) {
                    int max;
                    if (aicreat->max_n_respawns == -1) {
                        max = cr->ai_n_times_spawned + 1;
                    } else {
                        max = (int)((1.0f - (float)Game.difficulty * 0.11111111f) * aicreat->min_n_respawns + aicreat->max_n_respawns * ((float)Game.difficulty * 0.11111111f));
                    }
                    if (cr->ai_n_times_spawned < max) {
                        float t;
                        cinfo->Dead = 0;
                        t = 1.0f - ((float)Game.difficulty - 1.0f) * 0.11111111f;
                        cinfo->NextCheckTime = aicreat->max_t_respawn * t + (1.0f - t) * aicreat->min_t_respawn + Game.LevelTime;
                    } else {
                        cinfo->Dead = 1;
                        cinfo->NextCheckTime = 0.0f;
                    }
                    cinfo->NumRespawn = (short)cr->ai_n_times_spawned;
                    cinfo->Suspended = 0;
                } else {
                    cinfo->Suspended = 1;
                    cinfo->Health = (short)cr->Health;
                    cinfo->Dead = 0;
                    cinfo->NextCheckTime = (NuRandFloat() + 1.0f) * NextCheckHalf + Game.LevelTime;
                }
                cinfo->cr = NULL;
            }
            RemoveCreature(cr);
        } else {
            NumCreatures++;
            if (CREATURE_TARGET_FLAG(cr)) {
                NumTargetFlagCreatures++;
            }
        }
    }
    for (i = 0; i < aisys->ncreatures; i++) {
        aicreat = &aisys->creatures[i];
        cinfo = &m_CreatureInfo[i];
        if (aicreat->aitype == 0xff || cinfo->Dead || cinfo->cr != NULL || !(cinfo->NextCheckTime < Game.LevelTime)) {
            continue;
        }
        add = 0;
        if (aicreat->activate_type == 0) {
            add = 1;
            if (aicreat->set != 0 && !SetPortalCheck(this, aicreat->set)) {
                goto distance_check;
            }
            if (!(cinfo->RoomId >= 0 && Game.PortalRoomList[0][cinfo->RoomId] == 0)) {
            distance_check:
                vPos = VuVec(&aicreat->pos.x);
                float d2 = VuVecDistSqr(&vPos, &DAT_00652cbc->GetPos());
                float resume;
                float rr;
                resume = (aicreat->set > 0 && (rr = SetResumeRange(this, aicreat->set)) > 0.0f) ? rr * rr : CData.GetCData(aicreat->aitype)->RESUMEDIST2SQR;
                if (d2 > resume) {
                    add = 0;
                } else if (aicreat->set > 0) {
                    if (SetIsActive(this, aicreat->set)) {
                        if (cinfo->Suspended || cinfo->NumRespawn <= 0) {
                            goto area_check;
                        }
                        if (SetCanRespawn(this, aicreat->set)) {
                            goto area_check;
                        }
                    }
                    add = 0;
                }
            } else {
                add = 0;
            }
        }
    area_check:
        if (aicreat->activate_area != NULL && DAT_00652cbc != NULL && PLAYER_IN_AREA(aicreat->activate_area)) {
            add = 1;
        }
        if ((Game.GenFlags[0x7b] == 0 || (DAT_00652cbc->GoldMode == 0 && DAT_006517c0->GoldPuzzleActive != 1)) && add) {
            if (aicreat->set == 0 || !SetRespawnOffScreen(this, aicreat->set)) {
                spawnlist.Add(aicreat, cinfo, i);
            } else {
                float d2xz;
                float dx = aicreat->pos.x - DAT_00652cbc->GetPos().x;
                float dz = aicreat->pos.z - DAT_00652cbc->GetPos().z;
                d2xz = dx * dx + dz * dz;
                float range = SetRespawnOffScreenRangeXZ(this, aicreat->set);
                if (!(d2xz < range * range)) {
                    float r = CData.GetCData(aicreat->aitype)->RADIUS;
                    vMax = VuVec(r, r, r);
                    Mtx.m[3][0] = aicreat->pos.x;
                    vMin = -vMax;
                    Mtx.m[3][1] = aicreat->pos.y;
                    Mtx.m[3][2] = aicreat->pos.z;
                    Mtx.m[0][0] = 1.0f;
                    Mtx.m[0][1] = 0.0f;
                    Mtx.m[0][2] = 0.0f;
                    Mtx.m[0][3] = 0.0f;
                    Mtx.m[1][0] = 0.0f;
                    Mtx.m[1][1] = 1.0f;
                    Mtx.m[1][2] = 0.0f;
                    Mtx.m[1][3] = 0.0f;
                    Mtx.m[2][0] = 0.0f;
                    Mtx.m[2][1] = 0.0f;
                    Mtx.m[2][2] = 1.0f;
                    Mtx.m[2][3] = 0.0f;
                    Mtx.m[3][3] = 1.0f;
                    if (NuCameraClipTestExtents((NUVEC *)&vMin, (NUVEC *)&vMax, (NUMTX *)&Mtx, 0.0f, 0) == 0) {
                        spawnlist.Add(aicreat, cinfo, i);
                        continue;
                    }
                }
                cinfo->NextCheckTime = (NuRandFloat() + 1.0f) * NextCheckHalf + Game.LevelTime;
            }
        }
    }
    for (i = 0; i < spawnlist.count; i++) {
        aicreat = spawnlist.entries[i].creat;
        cinfo = spawnlist.entries[i].info;
        add = 1;
        if (m_CreatureSets[aicreat->set].MaxAlive > 0 && m_CreatureSets[aicreat->set].NumAlive >= m_CreatureSets[aicreat->set].MaxAlive) {
            add = 0;
        }
        if (!(DAT_006517c0->GoldPuzzleActive == 0 && add && (cr = NewCreature(aicreat->aitype)) != NULL)) {
            continue;
        }
        cinfo->cr = cr;
        cr->ApiFlags &= ~0x1000;
        cr->AiIndex = (unsigned char)spawnlist.entries[i].ix;
        cr->ApiFlags0 |= 0x400;
        /* Each read before the next store through cr, in the original's order (0x41cf3f-0x41cf67). */
        cr->ai_area = aicreat->area;
        cr->ai_locator = aicreat->locator;
        cr->ai_respawn_locator = aicreat->respawn_locator;
        cr->ai_n_times_spawned = cinfo->NumRespawn;
        cr->ResetAICreature(aisys);
        if (cinfo->Suspended) {
            cr->Health = cinfo->Health;
        }
        NumCreatures++;
        if (CREATURE_TARGET_FLAG(cr)) {
            NumTargetFlagCreatures++;
        }
        if (aicreat->set > 0 && (cinfo->NumRespawn > 0 || m_CreatureSets[aicreat->set].MaxAlive > 0)) {
            m_CreatureSets[aicreat->set].NumRespawn++;
            m_CreatureSets[cr->Set].NumAlive++;
        }
        theCutSceneManager->FixProxy(aicreat->name, cr);
    }
}

// FUNCTION: BIONICLE 0x41d020
void CreatureManager::Reset() {
    int i;

    BossCreature = NULL;
    BossMaskIcon = NULL;
    Creature *cr;
removeNext:
    cr = m_Creatures.head;
    while (cr != NULL) {
        RemoveCreature(cr);
        goto removeNext;
    }
    KamikazeeActive = 0;
    KamikazeeTime = 0.0f;
    InitAICreatures(((GameAI *)DAT_0064dc80)->aisys);
    CurrentBoss = NULL;
    m_LOSCreatures[0] = NULL;
    m_LOSCreatures[1] = NULL;
    m_LOSPath = 0;
    m_LOSNode = 0;
    memset(m_SharedInfo, 0, sizeof(m_SharedInfo));
    for (i = 0; i < 33; i++) {
        m_CreatureSets[i].Reset();
    }
    for (i = 0; i < 8; i++) {
        m_MsgCont[i].Reset();
    }
}


// FUNCTION: BIONICLE 0x4059e0
int CreatureManager::GotLOS(Creature *a, Creature *b) {
    if ((m_LOSTable[a->m_id] & ((unsigned __int64)1 << b->m_id)) != 0) {
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x419b60
void CreatureManager::SetLOS(Creature *cr0, Creature *cr1, int b) {
    if (b) {
        m_LOSTable[cr0->m_id] |= (unsigned __int64)1 << cr1->m_id;
    } else {
        m_LOSTable[cr0->m_id] &= ~((unsigned __int64)1 << cr1->m_id);
    }
}

// FUNCTION: BIONICLE 0x419be0
void CreatureManager::Initialise(VARIPTR *Buffer, VARIPTR BufferEnd) {
    NUMTL *mtl;
    int i;
    unsigned int shaders[6];

    mtl = NuMtlCreateBuff(1, Buffer, BufferEnd);
    mtl->diffuse.r = 2.0f;
    mtl->diffuse.g = 2.0f;
    mtl->diffuse.b = 2.0f;
    mtl->unknown_b4 = 1;
    NuShaderMtlDescInit(MTLDESC(mtl));
    mtl->desc.flags = 0;
    mtl->desc.layer_diffuse[0] = 0xffffffff;
    mtl->desc.layer_diffuse[3] = 0xff000000;
    mtl->desc.layer_diffuse[2] = 0xff000000;
    mtl->desc.layer_diffuse[1] = 0xff000000;
    mtl->desc.layer_tex[3] = -1;
    mtl->desc.layer_tex[2] = -1;
    mtl->desc.layer_tex[1] = -1;
    mtl->desc.layer_tex[0] = -1;
    mtl->desc.layer_alpha[3] = 1.0f;
    mtl->desc.layer_alpha[2] = 1.0f;
    mtl->desc.layer_alpha[1] = 1.0f;
    mtl->desc.layer_alpha[0] = 1.0f;
    mtl->desc.layer_k_diffuse[3] = 1.0f;
    mtl->desc.layer_k_diffuse[2] = 1.0f;
    mtl->desc.layer_k_diffuse[1] = 1.0f;
    mtl->desc.layer_k_diffuse[0] = 1.0f;
    NuMtlUpdate(mtl);
    m_CreatureHitMtl = mtl;
    shaders[0] = mtl->shader_flags | 0x28000;
    shaders[1] = 0x28f09;
    shaders[2] = 0x28f29;
    ((NUMTLCREATEVARIANTS3 *)NuMtlCreateVariants)(mtl, shaders, 3);
    for (i = 0; i < 32; i++) {
        mtl = NuMtlCreateBuff(1, Buffer, BufferEnd);
        mtl->attrib.alpha = 1;
        mtl->fxid = 0x82;
        mtl->power = 0.0625f;
        mtl->diffuse.r = 1.0f;
        mtl->diffuse.g = 1.0f;
        mtl->diffuse.b = 1.0f;
        mtl->sort_pri = 10;
        mtl->unknown_b4 = 1;
        NuShaderMtlDescInit(MTLDESC(mtl));
        mtl->fxid = 0x9d;
        mtl->desc.flags = 0x40428;
        mtl->desc.layer_diffuse[0] = 0xffffffff;
        mtl->desc.layer_alpha[0] = 0.02f;
        mtl->desc.specular_colour = 0xffffffff;
        mtl->desc.layer_diffuse[3] = 0xff000000;
        mtl->desc.layer_diffuse[2] = 0xff000000;
        mtl->desc.layer_diffuse[1] = 0xff000000;
        mtl->desc.layer_tex[3] = -1;
        mtl->desc.layer_tex[2] = -1;
        mtl->desc.layer_tex[1] = -1;
        mtl->desc.layer_tex[0] = -1;
        mtl->desc.shinemap_tex = -1;
        mtl->desc.surface_tex = -1;
        mtl->desc.envmap_tex = -1;
        mtl->desc.specular_tex = -1;
        mtl->desc.layer_alpha[3] = 1.0f;
        mtl->desc.layer_alpha[2] = 1.0f;
        mtl->desc.layer_alpha[1] = 1.0f;
        mtl->desc.layer_k_diffuse[3] = 1.0f;
        mtl->desc.layer_k_diffuse[2] = 1.0f;
        mtl->desc.layer_k_diffuse[1] = 1.0f;
        mtl->desc.layer_k_diffuse[0] = 1.0f;
        mtl->desc.specular_k_specular = 1.5f;
        mtl->desc.specular_k_cos_power = 25.0f;
        mtl->desc.envmap_factor = 0.5f;
        mtl->desc.envmap_lighting = 1.0f;
        mtl->shader_flags = mtl->shader_flags & 0xffffcfff | 0x28808;
        NuMtlUpdate(mtl);
        shaders[0] = mtl->shader_flags | 0x28000;
        shaders[1] = 0x28f09;
        shaders[2] = 0x28f29;
        ((NUMTLCREATEVARIANTS3 *)NuMtlCreateVariants)(mtl, shaders, 3);
        m_CreatureGlassMtlPool[i] = mtl;
        shaders[3] = mtl->shader_flags | 0x20;
        shaders[4] = 0x28f09;
        shaders[5] = 0x28f29;
        ((NUMTLCREATEVARIANTS3 *)NuMtlCreateVariants)(mtl, shaders + 3, 3);
    }
}

// FUNCTION: BIONICLE 0x41c2f0
CreatureManager::CreatureManager() {
    int i;
    VARIPTR *Buffer;
    int size;

    DAT_00608f10 = 0x20;
    KamikazeeActive = 0;
    KamikazeeTime = 0.0f;
    CurrentBoss = NULL;
    Type = TT_CHARACTERMANAGER;
    theCreatureManager = this;
    // STRING: BIONICLE 0x5c9298
    Game.MemWatchStart("Creature MaxAlloc");
    Buffer = DAT_0064ecd0;
    size = NuMemBlkSize(0xf40, 0x30, 0xf);
    Buffer->intaddr = (Buffer->intaddr + 15) & ~15;
    CreatureList::memblk = NuMemBlkCreateEx(0xf40, 0x30, 0xf, Buffer->voidptr);
    Buffer->intaddr += size;
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5c9290
    Game.MemWatchStart("Load");
    CData.LoadLevelCreatures();
    Game.MemWatchStop();
    // STRING: BIONICLE 0x5c9288
    DAT_00648b74 = LookupDebrisEffectPage("BDust2", 0);
    // STRING: BIONICLE 0x5c927c
    DAT_00648bfc = LookupDebrisEffectPage("Backfire", 0);
    for (i = 0; i < 32; i++) {
        m_CreatureGlassMtls[i].Mtl = m_CreatureGlassMtlPool[i];
        m_CreatureGlassMtls[i].Used = 0;
    }
}

// SYNTHETIC: BIONICLE 0x41c590
// CreatureManager::`scalar deleting destructor'

// FUNCTION: BIONICLE 0x41b0a0
CreatureManager::~CreatureManager() {
    Creature *chr;

next:
    chr = m_Creatures.head;
    while (chr != NULL) {
        m_Creatures.Unlink(chr);
        chr->~Creature();
        NuMemBlkFree(CreatureList::memblk, chr);
        goto next;
    }
    CData.ReleaseLevelCreatures();
    theCreatureManager = NULL;
}

// FUNCTION: BIONICLE 0x41d150
void CreatureManager::Process(gamepad_s *GamePad, NUPAD **Pad) {
    void *apiobjs[48];
    int dontpush[48];
    int nobjs;
    Creature *chr;

    if (theCreatureManager->FrameCreatureDeaths > 0) {
        theCreatureManager->FrameCreatureDeaths--;
    }
    if (Game.NoAiCreatures == 0) {
        if (theCutSceneManager != NULL && (theCutSceneManager->Field0a0 != 0 || theCutSceneManager->Field0a4 != NULL)) {
            for (chr = m_Creatures.head; chr != NULL; chr = chr->next) {
                chr->UpdateShield();
            }
            if (theCutSceneManager->Field0a0 == 0 && theCutSceneManager->Field0a4 == NULL) {
                return;
            }
            if (theCutSceneManager->m_CamPanning == 0) {
                return;
            }
        }
        if (Game.GenFlags[0x95] == 0) {
            KamikazeeCreatures();
        }
        ClearTerrColliders();
        AISysProcess(((GameAI *)DAT_0064dc80)->aisys, CREATURE_APIOBJ(FPSPLAYER_CREATURE(DAT_00652cbc)), NULL);
        ManageAICreatures(((GameAI *)DAT_0064dc80)->aisys);
        ProcessCreatureLOS();
        ProcessNodeLOS();
        ProcessLocatorLOS();
        DAT_0063fd10 = 0;
        m_Creatures.ProcessBegin();
        m_Creatures.ProcessAi();
        nobjs = 0;
        chr = m_Creatures.head;
        while (chr != NULL && nobjs < 48) {
            apiobjs[nobjs] = CREATURE_APIOBJ(chr);
            chr = chr->next;
            nobjs++;
        }
        memset(dontpush, 0, sizeof(dontpush));
        AISysCreatureInteraction2D(((GameAI *)DAT_0064dc80)->aisys, nobjs, apiobjs, dontpush, FRAMETIME);
        m_Creatures.ProcessMove();
        if (DAT_00648c18 != 0) {
            ProcessPush();
        }
        DAT_00648c1c = 0;
    }
}

// FUNCTION: BIONICLE 0x41b150
void CreatureManager::ProcessPush() {
    Creature *creature1;
    Creature *creature2;
    VuVec dv;
    VuVec total_vel;
    float d;
    float d2;
    float mindist;
    float move;
    float h1;
    float h2;
    float total_rspeed;
    Creature *player = DAT_00652cbc != NULL ? FPSPLAYER_CREATURE(DAT_00652cbc) : NULL;

    for (creature1 = m_Creatures.head; creature1 != NULL; creature1 = creature1->next) {
        if ((player->ApiFlags & 0x1000) && player->ApiDead == 0 && (creature1->ApiFlags & 0x1000) && creature1->ApiDead == 0) {
            TerrainCharacter *ptc;
            ptc = CREATURE_TERRCHAR(player);
            TerrainCharacter *ctc = CREATURE_TERRCHAR(creature1);
            VuVec &ppos = player->GetPos();
            VuVec &cpos = creature1->GetPos();
            h1 = ptc->RadiusVec.y;
            h2 = ctc->RadiusVec.y;
            if (h1 + ppos.y > cpos.y - h2 && ppos.y - h1 < h2 + cpos.y) {
                dv = ppos - cpos;
                dv.y = 0.0f;
                d2 = dv[0] * dv[0] + dv[2] * dv[2];
                mindist = ctc->Radius + ptc->Radius;
                mindist += mindist;
                if (d2 < mindist * mindist) {
                    d = NuFsqrt(d2);
                    NuVecNorm((NUVEC *)&dv, (NUVEC *)&dv);
                    dv.w = 1.0f;
                    move = mindist - d;
                    dv *= move;
                    if (player->ApiPushPriority < creature1->ApiPushPriority) {
                        total_vel = ptc->Velocity + ctc->Velocity;
                        total_rspeed = total_vel.Magnitude();
                        if (total_rspeed > 0.0f) {
                            total_rspeed = 1.0f / total_rspeed;
                        }
                        float pmag = ptc->Velocity.Magnitude();
                        float cmag = ctc->Velocity.Magnitude();
                        if (player->Pushable) {
                            player->PushVel += dv * (pmag * total_rspeed);
                        }
                        if (creature1->Pushable) {
                            creature1->PushVel -= dv * (cmag * total_rspeed);
                        }
                    } else if (creature1->Pushable) {
                        creature1->PushVel -= dv;
                    }
                    if (player->ContactDamage != NULL) {
                        creature1->ApplyContactDamage(player, player->ContactDamage);
                    }
                    if (creature1->ContactDamage != NULL) {
                        player->ApplyContactDamage(creature1, creature1->ContactDamage);
                    }
                    player->LastTouched = creature1;
                    creature1->LastTouched = player;
                }
            }
        }
    }
    for (creature1 = m_Creatures.head; creature1 != NULL; creature1 = creature1->next) {
        for (creature2 = creature1->next; creature2 != NULL; creature2 = creature2->next) {
            if ((creature1->ApiFlags & 0x1000) && creature1->ApiDead == 0 && (creature2->ApiFlags & 0x1000) && creature2->ApiDead == 0) {
                h1 = CREATURE_TERRCHAR(creature1)->RadiusVec.y;
                h2 = CREATURE_TERRCHAR(creature2)->RadiusVec.y;
                if (h1 + creature1->GetPos().y > creature2->GetPos().y - h2 && creature1->GetPos().y - h1 < h2 + creature2->GetPos().y) {
                    dv = creature1->GetPos() - creature2->GetPos();
                    dv.y = 0.0f;
                    d2 = dv[0] * dv[0] + dv[2] * dv[2];
                    mindist = CREATURE_TERRCHAR(creature2)->Radius + CREATURE_TERRCHAR(creature1)->Radius;
                    mindist += mindist;
                    if (d2 < mindist * mindist) {
                        d = NuFsqrt(d2);
                        NuVecNorm((NUVEC *)&dv, (NUVEC *)&dv);
                        dv.w = 1.0f;
                        move = mindist - d;
                        dv.x *= move;
                    dv.y *= move;
                    dv.z *= move;
                        if (creature1->ApiPushPriority < creature2->ApiPushPriority) {
                            if (creature1->Pushable) {
                                creature1->PushVel += dv;
                            }
                        } else if (creature2->Pushable) {
                            creature2->PushVel -= dv;
                        }
                        if (creature1->ContactDamage != NULL) {
                            creature2->ApplyContactDamage(creature1, creature1->ContactDamage);
                        }
                        if (creature2->ContactDamage != NULL) {
                            creature1->ApplyContactDamage(creature2, creature2->ContactDamage);
                        }
                        creature1->LastTouched = creature2;
                        creature2->LastTouched = creature1;
                    }
                }
            }
        }
    }
}

/* a - (b raised by off), the original's inlined subtraction. */
static __forceinline VuVec SubOffsY(const VuVec &a, const VuVec &b, float off) {
    VuVec r;
    float ty = a.y + off;
    r.x = b.x - a.x;
    r.y = b.y - ty;
    r.z = b.z - a.z;
    return r;
}

// FUNCTION: BIONICLE 0x41b670
void CreatureManager::ProcessCreatureLOS() {
    Creature *cr0;
    Creature *cr1;
    int num_checks = LOSChecksPerFrame;
    int cr0_inviewrange;
    int cr1_inviewrange;
    float cr0_viewdistance;
    float cr1_viewdistance;
    VuVec dv;
    VuVec dir;

    if (m_LOSCreatures[0] == NULL) {
        m_LOSCreatures[0] = m_Creatures.head;
        m_LOSCreatures[1] = NULL;
    }
    m_LOSCreatures[1] = DAT_00652cbc != NULL ? FPSPLAYER_CREATURE(DAT_00652cbc) : NULL;
    if (num_checks != 0) {
        while (true) {
            cr0 = m_LOSCreatures[0];
            cr1 = m_LOSCreatures[1];
            if (cr0 == NULL || cr1 == NULL) {
                break;
            }
            if (cr0->TeamId != cr1->TeamId) {
                VuVec vStart = cr0->GetPos();
                VuVec r = SubOffsY(vStart, cr1->GetPos(), CREATURE_TERRCHAR(cr0)->RadiusVec.y);
                dv = r;
                VuVec v;
                v = dv;
                v.y = v.y + CREATURE_TERRCHAR(cr1)->RadiusVec.y;
                cr0_viewdistance = cr0->cdata->VIEWDISTANCE;
                cr1_viewdistance = cr1->cdata->VIEWDISTANCE;
                float fMagSqr = v.y * v.y + v.z * v.z + v.x * v.x;
                if (fMagSqr < cr0_viewdistance * cr0_viewdistance && v.y < cr0->cdata->MAX_VIEWHEIGHT && v.y > cr0->cdata->MIN_VIEWHEIGHT) {
                    cr0_inviewrange = 1;
                } else {
                    cr0_inviewrange = 0;
                }
                if (fMagSqr < cr1_viewdistance * cr1_viewdistance && v.y < cr1->cdata->MAX_VIEWHEIGHT && v.y > cr1->cdata->MIN_VIEWHEIGHT) {
                    cr1_inviewrange = 1;
                } else {
                    cr1_inviewrange = 0;
                }
                if (cr0_inviewrange == 0 && cr1_inviewrange == 0) {
                    m_LOSTable[cr0->m_id] &= ~((unsigned __int64)1 << cr1->m_id);
                    m_LOSTable[cr1->m_id] &= ~((unsigned __int64)1 << cr0->m_id);
                } else {
                    float fMag;
                    VU_MAGNITUDE(v, fMag)
                    dir = v * (1.0f / fMag);
                    DynoRay Ray;
                    RayResult Result;
                    Ray.Origin = cr0->GetPos();
                    Ray.Normal = dir;
                    Ray.Length = fMag;
                    Ray.MinTime = 0.0f;
                    Ray.MaxTime = fMag;
                    if (SceneMgr->Scene->RayCast(Ray, Result, (RayFlags)0, 6) != NULL) {
                        m_LOSTable[cr0->m_id] &= ~((unsigned __int64)1 << cr1->m_id);
                        m_LOSTable[cr1->m_id] &= ~((unsigned __int64)1 << cr0->m_id);
                    } else {
                        SetLOS(cr0, cr1, cr0_inviewrange);
                        SetLOS(cr1, cr0, cr1_inviewrange);
                    }
                    num_checks--;
                }
            }
            m_LOSCreatures[0] = m_LOSCreatures[0]->next;
            if (!(m_LOSCreatures[0] == NULL || 0 == num_checks)) {
                continue;
            }
            return;
        }
    }
}

// GLOBAL: BIONICLE 0x5fa37c
int KAMIKAZEETIME = 20;

/* How far from the player a creature type's sounds are loaded. */
// GLOBAL: BIONICLE 0x5fa3d0
static float creature_sfx_range = 80.0f;

// FUNCTION: BIONICLE 0x41ba90
void CreatureManager::ProcessCreatureSFX(AISYS_s *aisys) {
    VuVec range_min;
    VuVec range_max;
    CREATUREINFO *cinfo;
    AICREATURE *aicreat;
    CREATUREDATA *cdata;
    CHARDEF *nearby_types[32];
    int i;
    int t;
    int num_nearby_types;
    Creature *cr;

    num_nearby_types = 0;
    {
        VuVec *P = &DAT_00652cbc->GetPos();
        VuVec vPos;
        vPos.x = P->x;
        vPos.y = P->y;
        vPos.z = P->z;
        range_min.x = vPos.x - creature_sfx_range;
        range_min.z = vPos.z - creature_sfx_range;
        range_min.y = vPos.y - creature_sfx_range;
    }
    {
        VuVec *P = &DAT_00652cbc->GetPos();
        VuVec vPos;
        vPos.x = P->x;
        vPos.y = P->y;
        vPos.z = P->z;
        range_max.x = creature_sfx_range + vPos.x;
        range_max.z = creature_sfx_range + vPos.z;
        range_max.y = creature_sfx_range + vPos.y;
    }
    for (cr = m_Creatures.head; cr != NULL;) {
        VuVec *p = CREATURE_TERRPOS(cr);

        if (p->x > range_min.x && p->x < range_max.x && p->y > range_min.y && p->y < range_max.y && p->z > range_min.z &&
            p->z < range_max.z) {
            for (t = 0; t < num_nearby_types; t++) {
                if (cr != NULL && nearby_types[t] == cr->cdata->CharDef) {
                    cr = cr->next;
                    t = -1;
                    break;
                }
            }
            if (cr == NULL) {
                break;
            }
            if (t >= 0) {
                nearby_types[num_nearby_types++] = cr->cdata->CharDef;
            }
        }
        if (cr != NULL) {
            cr = cr->next;
        }
    }
    if (aisys != NULL) {
        for (i = 0; i < aisys->ncreatures; i++) {
            aicreat = &aisys->creatures[i];
            cinfo = &m_CreatureInfo[i];
            if (aicreat->aitype != 0xff && cinfo->Dead == 0 && cinfo->cr == NULL) {
                VuVec vPos;
                vPos = VuVec(&aicreat->pos.x);
                if (vPos.x > range_min.x && vPos.x < range_max.x && vPos.y > range_min.y &&
                    vPos.y < range_max.y && vPos.z > range_min.z && vPos.z < range_max.z &&
                    (cdata = CData.GetCData(aicreat->aitype)) != NULL) {
                    for (t = 0; t < num_nearby_types; t++) {
                        if (nearby_types[t] == cdata->CharDef) {
                            t = -1;
                            break;
                        }
                    }
                    if (t >= 0) {
                        nearby_types[num_nearby_types++] = cdata->CharDef;
                    }
                }
            }
        }
    }
    for (t = 0; t < num_nearby_types; t++) {
        if (nearby_types[t]->appdata != NULL) {
            ((CREATUREAPPDATA *)nearby_types[t]->appdata)->m_sounds.LoadSounds();
        }
    }
}

// FUNCTION: BIONICLE 0x41bd30
void CreatureManager::ProcessEvenWhenPaused(gamepad_s *GamePad, NUPAD **Pad) {
    ProcessCreatureSFX(((GameAI *)DAT_0064dc80)->aisys);
}

// FUNCTION: BIONICLE 0x41bd50
void CreatureManager::KamikazeeCreatures() {
    int KamActive;
    Creature *Cre;

    KamikazeeActive--;
    if (KamikazeeActive < 0) {
        KamikazeeActive = 0;
        KamikazeeTime = 0.0f;
    } else if (KamikazeeTime == 0.0f) {
        KamikazeeTime = KAMIKAZEETIME + Game.LevelTime;
    }
    if (KamikazeeTime != 0.0f && KamikazeeTime < Game.LevelTime) {
        KamActive = 1;
    } else {
        KamActive = 0;
    }
    for (Cre = theCreatureManager->m_Creatures.head; Cre != NULL; Cre = Cre->next) {
        if ((Cre->ApiFlags & 0x1000) != 0) {
            if (Cre->cdata->BossKamikazee != 0) {
                KamikazeeActive = 1;
            }
            if (KamActive && Cre->cdata->DiffRemapIndxA >= 0 && Cre->cdata->DiffRemapIndxA < 3) {
                Cre->Kamikazee();
            }
        }
    }
}

// GLOBAL: BIONICLE 0x5fa380
float SetDbgScale = 0.75f;

// GLOBAL: BIONICLE 0x5fa384
int SetDbgX = 350;

// GLOBAL: BIONICLE 0x5fa388
int SetDbgY = 50;

// GLOBAL: BIONICLE 0x5fa38c
float NextCheckHalf = 0.5f;

// FUNCTION: BIONICLE 0x41be20
void CreatureManager::Display() {
    int dy;
    int x;
    int y;
    int respawn;
    char activation_name[64];
    char deactivation_name[64];
    char respawn_name[64];
    int i;

    if (gui_input_blocked_65251c == 0) {
        m_Creatures.Display();
        if (Game.GenFlags[0x17] != 0) {
            NuQFntPushPrintMode(2);
            NuQFntPushCoordinateSystem((NUQFNT_CSMODE)1);
            NuQFntSet(DAT_006524f0);
            NuQFntSetScale(DAT_006524f0, SetDbgScale, SetDbgScale);
            NuQFntSetColour(DAT_006524f0, 0x80808080);
            dy = (int)NuQFntHeight(DAT_006524f0);
            x = SetDbgX;
            y = SetDbgY;
            for (i = 0; i < 33; i++) {
                if (m_CreatureSets[i].State == 1) {
                    respawn = m_CreatureSets[i].Respawn;
                    m_CreatureSets[i].ActivationSwitch.GetName(activation_name, 64);
                    m_CreatureSets[i].DeactivationSwitch.GetName(deactivation_name, 64);
                    m_CreatureSets[i].RespawnSwitch.GetName(respawn_name, 64);
                    // STRING: BIONICLE 0x5c925c
                    DbgPrint(x, y, 0, 0x40000000, "Set %d - a(%s), d(%s), r(%s)=%d", i, activation_name, deactivation_name,
                             respawn_name, respawn);
                    y += dy;
                }
            }
            NuQFntPopCoordinateSystem();
            NuQFntPopPrintMode();
        }
    }
}

// FUNCTION: BIONICLE 0x41d2e0
void CreatureSounds::AttachSounds(short *SoundIds, short NumSoundIds, VARIPTR *Mem, VARIPTR End) {
    NumSounds = NumSoundIds;
    Sounds = (short *)((Mem->intaddr + 3) & ~3);
    Mem->intaddr = (Mem->intaddr + 3) & ~3;
    Mem->intaddr += NumSounds * 4;
#ifdef __clang__
    /* The ids are shorts: the original copies twice their size, past the end of CreatureSFX (32 shorts) for more
     * than 16 sounds, into a half of the block that nothing reads (LoadSounds reads the first NumSounds shorts;
     * docs/linux.md 1.29) */
    NuMemMove(Sounds, SoundIds, NumSounds * sizeof(short));
#else
    NuMemMove(Sounds, SoundIds, NumSounds * 4);
#endif
}

// FUNCTION: BIONICLE 0x41d330
void CreatureSounds::LoadSounds() {
    int s;

    for (s = 0; s < NumSounds; s++) {
        if (Sounds[s] != -1) {
            SetSoundBitsBySingleId(Sounds[s], SetSfxBit_On);
        }
    }
}

#ifndef _MSC_VER
/* Linux: cl emits an inline function out of line wherever it doesn't inline a call, and other
 * files call that copy (the declarations they see aren't inline); clang keeps a copy only when
 * asked. These are the ones other files call (docs/linux.md 1.11). */
static void (CreatureManager::*const bh_keep_SetAttackStatus)(Creature *, int) __attribute__((used)) =
    &CreatureManager::SetAttackStatus;
static PushVec &(PushVec::*const bh_keep_PushVec_sub)(const VuVec &) __attribute__((used)) = &PushVec::operator-=;
#endif
