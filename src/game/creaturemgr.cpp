extern "C" {
#include "nustring.h"
#include "numemblk.h"
int LookupDebrisEffectPage(char *name, char pageid);

#include "nuportal.h"
}
#include "creaturemgr.h"
#include "lev.h"
#include "gui/guimaker/guimaker.h"
#include "cutscn.h"
#include "gamesys.h"
#include "terrchar.h"

/* game/creaturemgr.cpp (PC 0x419ad0-0x41d330; PS2: Bionicle.ps2/creaturemgr.cpp). */

/* The AI system's creature list (gameapi/ai/aisys, not includable next to the game headers'
 * forward declarations of AIMESSAGE and AIAREA): only what this file reads. */
struct AICREATURE {
    char name[16];
    char scriptname[16];
    NUVEC pos;
    char pad_2c[0xa4 - 0x2c];
};
struct AISYS_s {
    char pad_000[0x10];
    int ncreatures;
    AICREATURE *creatures;
    char pad_018[0x137a - 0x18];
    unsigned short done_reset : 1;
};

extern "C" int sprintf(char *buffer, const char *format, ...);

/* Placeholder globals of other game files. */
extern char *DAT_006509e8;
extern char *DAT_0064dc80;
extern int DAT_0063fd18;
extern float DAT_0064ebb4;

void InitBossHearts();
typedef void NUMTLCREATEVARIANTS3(NUMTL *forced, unsigned int *shaders, int n);
struct FPSPlayer;
struct LevelManager;
extern LevelManager *DAT_006517c0;
extern char *DAT_0064e1f8;
extern FPSPlayer *DAT_00652cbc;
extern "C" void AISysProcess(AISYS_s *aisys, void *player, void *player2);
extern "C" void AISysCreatureInteraction2D(AISYS_s *aisys, int nobjs, void **apiobjs, int *dontpush, float _FRAMETIME);
extern CreatureData CData;
extern VARIPTR *DAT_0064ecd0;
extern int DAT_0064e470;
extern int DAT_0063fd10;
extern float FRAMETIME;

extern "C" void *SetAIMessage(void *sys, char *name, float val, void *message);

/* Whether the player (its slot in the 64-bit area mask at AIAREA + 0x30) stands in an area. */
#define PLAYER_IN_AREA(area) \
    (((unsigned __int64)1 << *(unsigned char *)((char *)DAT_00652cbc + 0xa3)) & *(unsigned __int64 *)((char *)(area) + 0x30))

// GLOBAL: BIONICLE 0x608f10
int DAT_00608f10 = 0x10;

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
int CreatureManager::RemoveDependancies(int DepType, int Id) {
    if (DepType == 2 && BossCreature == (Creature *)Id) {
        BossCreature = NULL;
        // STRING: BIONICLE 0x5c91f4
        theGuiMaker->ActivateWindow("boss_health", 0);
        BossMaskIcon = NULL;
    }
    return m_Creatures.RemoveDependancies(DepType, Id);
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
            info->RoomId = (char)NuPortalWhichRoom(*(NUGSCN **)(DAT_006509e8 + 0xc), &aicreat->pos);
            info->NumRespawn = 0;
            info->Health = 0;
            info->NextCheckTime = 0.0f;
            info->cr = NULL;
        }
        aisys->done_reset = 0;
    }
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
        v = (int)*(float *)((char *)Message + 0x28);
    } else if (Shootable != NULL) {
        v = *(short *)((char *)Shootable + 0x100) != 0;
    } else if (Puzzle != NULL) {
        v = (unsigned char)~*(unsigned char *)(*(char **)Puzzle + 0x1e0) & 1;
    } else if (Context != NULL) {
        if (*(int *)((char *)DAT_00652cbc + 0x1444) != 0 && Context == *(contextmovedata_s **)((char *)DAT_006517c0 + 0x934)) {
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
    unsigned int bState1 = 0;
    unsigned int bState2 = 0;
    int bSuccess = 0;

    if (DAT_00652cbc != NULL) {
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
    bPrevState2 = bState2;
    bPrevState1 = bState1;
    bStickyState1 = bState1;
    bStickyState2 = bState2;
    if (bSuccess) {
        SetAIMessage(*(void **)(DAT_0064dc80 + 0x1564), mcMessage, 1.0f, NULL);
    }
}

// FUNCTION: BIONICLE 0x41bf80
void CreatureSet::Update() {
    int avail;

    if (State == 0 && ActivationSwitch.GetState()) {
        State = 1;
    }
    if (State == 1) {
        if (DeactivationSwitch.GetState()) {
            State = 2;
        }
        if (MaxRespawn > 0) {
            int left = MaxRespawn - NumRespawn;
            avail = NumWaiting < left ? NumWaiting : left;
        } else {
            avail = NumWaiting;
        }
        if (NumAlive + avail == 0 && !RespawnOnEmpty) {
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
        if (sw->Puzzle != NULL && *((char *)sw->Puzzle + 0x4c) == 7) {
            if (*(char *)(DAT_0064e1f8 + 0x86) != 0 && NumAlive == 0) {
                *(unsigned char *)((char *)DAT_006517c0 + 0x988) |= 8;
            }
            if (*(int *)((char *)DAT_00652cbc + 0x1164) != 0 || *(int *)((char *)DAT_00652cbc + 0x1168) != 0) {
                Respawn = 0;
            }
        }
        SHOOTABLE *sh = sw->Shootable;
        int hp;
        if (sh != NULL && (*(unsigned char *)((char *)sh + 0x11c) & 1) != 0 && (hp = *(short *)((char *)sh + 0xfc)) >= 0 &&
            hp < (int)*(float *)((char *)DAT_00652cbc + 0x1338)) {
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
        NuStrNCpy(name, *(char **)((char *)Shootable + 0xdc), len);
    } else if (Puzzle != NULL) {
        NuStrNCpy(name, *(char **)((char *)Puzzle + 4), len);
    } else if (SetId > 0) {
        sprintf(name, "%d", SetId);
    } else {
        NuStrNCpy(name, "none", len);
    }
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
void CreatureManager::SetAttackStatus(Creature *cre, int AmAttacking) {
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
            AICREATURE *aicreat = &(*(AISYS_s **)(DAT_0064dc80 + 0x10))->creatures[cr->AiIndex];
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
    Game.RemoveDependancies(1, (int)cr->Target);
    Game.RemoveDependancies(2, (int)cr);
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
    if (cr->cdata != NULL && cr->HasSetAttackMode) {
        m_SharedInfo[cr->cdata->id].NumAttacking--;
        cr->HasSetAttackMode = 0;
    }
    m_Creatures.Unlink(cr);
    cr->~Creature();
    NuMemBlkFree(CreatureList::memblk, cr);
}

// FUNCTION: BIONICLE 0x41d020
void CreatureManager::Reset() {
    int i;

    BossCreature = NULL;
    BossMaskIcon = NULL;
    Creature *cr;
    for (cr = m_Creatures.head; cr != NULL; cr = m_Creatures.head) {
        RemoveCreature(cr);
    }
    KamikazeeActive = 0;
    KamikazeeTime = 0.0f;
    InitAICreatures(*(AISYS_s **)(DAT_0064dc80 + 0x10));
    DAT_0063fd18 = 0;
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

/* The PC's material fields that aren't placed in NUMTL yet, by offset (the shader description
 * at 0xb8 is initialised to 0xb8..0xfc, then touched by offset). */
#define MTL_I(off) (*(unsigned int *)((char *)mtl + (off)))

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
    NuShaderMtlDescInit((NUSHADERMTLDESC *)mtl->desc);
    MTL_I(0xb8) = 0;
    MTL_I(0xcc) = 0xffffffff;
    MTL_I(0xd8) = 0xff000000;
    MTL_I(0xd4) = 0xff000000;
    MTL_I(0xd0) = 0xff000000;
    MTL_I(0xc8) = 0xffffffff;
    MTL_I(0xc4) = 0xffffffff;
    MTL_I(0xc0) = 0xffffffff;
    MTL_I(0xbc) = 0xffffffff;
    MTL_I(0xe8) = 0x3f800000;
    MTL_I(0xe4) = 0x3f800000;
    MTL_I(0xe0) = 0x3f800000;
    MTL_I(0xdc) = 0x3f800000;
    MTL_I(0xf8) = 0x3f800000;
    MTL_I(0xf4) = 0x3f800000;
    MTL_I(0xf0) = 0x3f800000;
    MTL_I(0xec) = 0x3f800000;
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
        NuShaderMtlDescInit((NUSHADERMTLDESC *)mtl->desc);
        mtl->fxid = 0x9d;
        MTL_I(0xb8) = 0x40428;
        MTL_I(0xcc) = 0xffffffff;
        MTL_I(0xdc) = 0x3ca3d70a;
        MTL_I(0x12c) = 0xffffffff;
        MTL_I(0xd8) = 0xff000000;
        MTL_I(0xd4) = 0xff000000;
        MTL_I(0xd0) = 0xff000000;
        MTL_I(0xc8) = 0xffffffff;
        MTL_I(0xc4) = 0xffffffff;
        MTL_I(0xc0) = 0xffffffff;
        MTL_I(0xbc) = 0xffffffff;
        MTL_I(0x10c) = 0xffffffff;
        MTL_I(0x104) = 0xffffffff;
        MTL_I(0x108) = 0xffffffff;
        MTL_I(0x100) = 0xffffffff;
        MTL_I(0xe8) = 0x3f800000;
        MTL_I(0xe4) = 0x3f800000;
        MTL_I(0xe0) = 0x3f800000;
        MTL_I(0xf8) = 0x3f800000;
        MTL_I(0xf4) = 0x3f800000;
        MTL_I(0xf0) = 0x3f800000;
        MTL_I(0xec) = 0x3f800000;
        MTL_I(0x130) = 0x3fc00000;
        MTL_I(0x134) = 0x41c80000;
        MTL_I(0x140) = 0x3f000000;
        MTL_I(0x144) = 0x3f800000;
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
    DAT_0063fd18 = 0;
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

// FUNCTION: BIONICLE 0x41b0a0
CreatureManager::~CreatureManager() {
    Creature *chr;

    for (chr = m_Creatures.head; chr != NULL; chr = m_Creatures.head) {
        m_Creatures.Unlink(chr);
        chr->~Creature();
        NuMemBlkFree(CreatureList::memblk, chr);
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
    if (DAT_0064e470 == 0) {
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
        if (DAT_0064e1f8[0x95] == 0) {
            KamikazeeCreatures();
        }
        ClearTerrColliders();
        AISysProcess(*(AISYS_s **)(DAT_0064dc80 + 0x10), (char *)DAT_00652cbc + 0x38, NULL);
        ManageAICreatures(*(AISYS_s **)(DAT_0064dc80 + 0x10));
        ProcessCreatureLOS();
        ProcessNodeLOS();
        ProcessLocatorLOS();
        DAT_0063fd10 = 0;
        m_Creatures.ProcessBegin();
        m_Creatures.ProcessAi();
        nobjs = 0;
        chr = m_Creatures.head;
        while (chr != NULL && nobjs < 48) {
            apiobjs[nobjs] = (char *)chr + 0x28;
            chr = chr->next;
            nobjs++;
        }
        memset(dontpush, 0, sizeof(dontpush));
        AISysCreatureInteraction2D(*(AISYS_s **)(DAT_0064dc80 + 0x10), nobjs, apiobjs, dontpush, FRAMETIME);
        m_Creatures.ProcessMove();
        if (DAT_00648c18 != 0) {
            ProcessPush();
        }
        DAT_00648c1c = 0;
    }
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
        KamikazeeTime = 20 + DAT_0064ebb4;
    }
    if (KamikazeeTime != 0.0f && KamikazeeTime < DAT_0064ebb4) {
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
