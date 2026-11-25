extern "C" {
#include "nustring.h"
#include "nuportal.h"
}
#include "creaturemgr.h"
#include "lev.h"
#include "gui/guimaker/guimaker.h"
#include "cutscn.h"
#include "gamesys.h"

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

// GLOBAL: BIONICLE 0x648bf8
CreatureManager *theCreatureManager;

// GLOBAL: BIONICLE 0x648b70
NUMTL *CreatureManager::m_CreatureHitMtl;

// GLOBAL: BIONICLE 0x648b78
NUMTL *CreatureManager::m_CreatureGlassMtlPool[32];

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
