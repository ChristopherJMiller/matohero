#ifndef CREATURE_H
#define CREATURE_H

extern "C" {
#include "nutypes.h"
#include "numemblk.h"
}
#include "DynoSDK/VuVec.h"

/* game/creature.cpp (PS2: Bionicle.ps2/creature.cpp): the creature class. Only what
 * creaturemgr.cpp touches is spelled out; the PC's layout is the PS2's up to 0x2c0-ish and
 * then differs (the flags word at PS2 0xf10 is at 0xf20 on the PC; Boss is bit 2 of the
 * word at 0xf24). */

struct creaturedata_s;

struct Creature {
    /* 0x000 */ Creature *next;
    /* 0x004 */ Creature *prev;
    /* 0x008 */ int m_ok;
    /* 0x00c */ int m_id;
    /* 0x010 */ int m_IsPlayer;
    char pad_014[4];
    /* 0x018 */ unsigned __int64 m_KnowsAbout;
    /* 0x020 */ creaturedata_s *cdata;
    char pad_024[0x74 - 0x24];
    /* 0x074 */ unsigned int ApiFlags; /* the APIOBJECT's flags */
    char pad_078[0x16c - 0x78];
    /* 0x16c */ void *ai_opponent; /* in the AI packet; cleared with Opponent */
    char pad_170[0x1b8 - 0x170];
    /* 0x1b8 */ unsigned char AiIndex; /* into the AI system's creatures; 0xff for none */
    char pad_1b9[0x880 - 0x1b9];
    /* 0x880 */ char Target[0x60]; /* TargetInfo */
    char pad_8e0[0x928 - 0x8e0];
    /* 0x928 */ Creature *LastHitBy;
    char pad_92c[0xde4 - 0x92c];
    /* 0xde4 */ Creature *Opponent;
    char pad_de8[0xf20 - 0xde8];
    /* 0xf20:7 is HasSetAttackMode (PS2 0xf10), 0xf24:2 Boss (PS2 0xf14) */
    /* 0xf20 */ unsigned int Flags0 : 7;
    unsigned int HasSetAttackMode : 1;
    unsigned int Flags0Rest : 24;
    /* 0xf24 */ unsigned int Flags1 : 2;
    unsigned int Boss : 1;
    unsigned int Flags1Rest : 29;

    ~Creature();
    void MagnetiseToPoint(VuMtx *Mtx);
    void Kamikazee();
};

/* The creature list (PS2: CreatureList, a CSListHeader<Creature>). */
struct CreatureList {
    /* 0x0 */ Creature *head;
    /* 0x4 */ Creature *tail;
    /* 0x8 */ int m_count;

    static NUMEMBLK *memblk;

    int RemoveDependancies(int DepType, int Id);

    /* CSListHeader<Creature>::Unlink, inlined. */
    void Unlink(Creature *link) {
        if (link->next != NULL) {
            link->next->prev = link->prev;
        } else {
            tail = link->prev;
        }
        if (link->prev != NULL) {
            link->prev->next = link->next;
        } else {
            head = link->next;
        }
        link->next = NULL;
        link->prev = NULL;
        m_count--;
    }
};

#endif
