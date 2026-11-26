#ifndef AICREAT_H
#define AICREAT_H

/* Only for game files that do not include gameapi/ai/aisys/aisys.h (creature.cpp,
 * creaturemgr.cpp): the full types clash with these names. */
#include "nutypes.h"

/* The AI system's creature list entry (gameapi/ai/aisys's AICREATURE, 0xa4 bytes; that
 * header can't be included next to the game headers' forward declarations). The PC's has
 * four more bytes before the spacings than aisys.h's. */
struct AICREATURE {
    /* 0x00 */ char name[16];
    /* 0x10 */ char scriptname[16];
    /* 0x20 */ NUVEC pos;
    /* 0x2c */ int roty;
    /* 0x30 */ char pathinfo[0x18]; /* AIPATHINFO */
    /* 0x48 */ int flags;
    /* 0x4c */ unsigned char set;
    char pad_4d;
    /* 0x4e */ short aitype;
    char pad_50[0x5c - 0x50];
    /* 0x5c */ float xspacing;
    /* 0x60 */ float zspacing;
    char pad_64[0x74 - 0x64];
    /* 0x74 */ char *activate_area; /* AIAREA * */
    /* 0x78 */ void *area;
    /* 0x7c */ void *locator;
    /* 0x80 */ void *respawn_locator;
    char pad_84;
    /* 0x85 */ char min_n_respawns;
    /* 0x86 */ char max_n_respawns;
    /* 0x87 */ unsigned char activate_type;
    /* 0x88 */ float min_t_respawn;
    /* 0x8c */ float max_t_respawn;
    /* 0x90 */ float stagger_start;
    /* 0x94 */ float viewdistance;
    /* 0x98 */ float heardistance;
    /* 0x9c */ float maxviewheight;
    /* 0xa0 */ float minviewheight;
};

/* An AI locator (AILOCATOR, 0x3c bytes): where a creature (re)spawns. */
struct AILOCATOR {
    /* 0x00 */ char name[16];
    /* 0x10 */ NUVEC pos;
    /* 0x1c */ int roty;
    /* 0x20 */ char pathinfo[0x18]; /* AIPATHINFO */
    /* 0x38 */ int pathroty;
};

#endif
