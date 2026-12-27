#ifndef AICREAT_H
#define AICREAT_H

/* Only for game files that do not include gameapi/ai/aisys/aisys.h (creature.cpp,
 * creaturemgr.cpp): the full types clash with these names. */
#include "nutypes.h"
#include "nulist.h"
#ifdef __clang__
/* The port builds: the real AIPATHINFO, AILOCATOR, AIPACKET and APIOBJECT (aisys.h's), which creature.h's Creature
 * holds and AICREATURE's pathinfo is. */
#include "ai/aisys/aiobj.h"
#endif

/* The AI system's creature list entry (gameapi/ai/aisys's AICREATURE, 0xa4 bytes; that
 * header can't be included next to the game headers' forward declarations). The PC's has
 * four more bytes before the spacings than aisys.h's. */
struct AICREATURE {
    /* 0x00 */ char name[16];
    /* 0x10 */ char scriptname[16];
    /* 0x20 */ NUVEC pos;
    /* 0x2c */ int roty;
#ifdef __clang__
    /* 0x30 */ AIPATHINFO pathinfo; /* the type itself in the port builds: 0x18 bytes on i686, 0x20 on x86_64 */
#else
    /* 0x30 */ char pathinfo[0x18]; /* AIPATHINFO */
#endif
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
#ifdef __clang__
/* cl's offsets and size, which hold on i686 (on x86_64 the fields follow AIPATHINFO, as aisys.h's do). */
typedef char AICREATURECheck_flags[BH_LAYOUT32(__builtin_offsetof(AICREATURE, flags) == 0x48) ? 1 : -1];
typedef char AICREATURECheck_activate_area[BH_LAYOUT32(__builtin_offsetof(AICREATURE, activate_area) == 0x74) ? 1 : -1];
typedef char AICREATURECheck_size[BH_LAYOUT32(sizeof(AICREATURE) == 0xa4) ? 1 : -1];
#endif

#ifndef __clang__
/* An AI locator (AILOCATOR, 0x3c bytes): where a creature (re)spawns. The port builds have aisys.h's own
 * (ai/aisys/aiobj.h, below). */
struct AILOCATOR {
    /* 0x00 */ char name[16];
    /* 0x10 */ NUVEC pos;
    /* 0x1c */ int roty;
    /* 0x20 */ char pathinfo[0x18]; /* AIPATHINFO */
    /* 0x38 */ int pathroty;
};
#endif

/* A node of an AI path (AIPATHNODE, 0x58 bytes): what the flying height code reads. */
struct AIPATHNODE_s {
    char pad_00[0x18];
    /* 0x18 */ float miny;
    char pad_1c[4];
    /* 0x20 */ float maxy;
    char pad_24[0x29 - 0x24];
    /* 0x29 */ unsigned char appflags; /* bit 1: out of the player's line of sight */
    char pad_2a[0x58 - 0x2a];
};

/* A connection of two nodes (AIPATHCNX): the node indices at 0x10. */
struct AIPATHCNX_s {
    char pad_00[0x10];
    /* 0x10 */ unsigned char ix[2];
    char pad_12[0x2c - 0x12];
};

/* An AI path (AIPATH): its nodes at 0x7c. */
struct AIPATH_s {
    char pad_00[0x7c];
    /* 0x7c */ AIPATHNODE_s *nodes;
};

#ifndef __clang__
/* What a creature keeps of its place on a path (AIPATHINFO, 0x18 bytes; the port builds have aiobj.h's). */
struct AIPATHINFO_s {
    /* 0x00 */ AIPATH_s *path;
    /* 0x04 */ AIPATHCNX_s *cnx;
    /* 0x08 */ unsigned char dir;
    char pad_09;
    /* 0x0a */ unsigned short gameflags;
    /* 0x0c */ unsigned short nextcheck;
    /* 0x0e */ unsigned short onpath : 1;
    unsigned short onpathlast : 1;
    unsigned short checkedroute : 1;
    unsigned short narrow_path : 1;
    /* 0x10 */ float dist;
    /* 0x14 */ float width;
};
#endif

/* More of the AI system's types (gameapi/ai/aisys/aisys.h), their leading fields as far as creature.cpp,
 * creaturemgr.cpp, levelmgr.cpp and player.cpp read them. */
struct AISTATE_s {
    NULISTLNK lnk;
    NULISTHDR conditions;
    NULISTHDR actions;
    /* 0x18 */ char *name;
};
struct AISCRIPTACTIONDEF_s {
    /* 0x00 */ char *name;
};
struct AIACTION_s {
    NULISTLNK lnk;
    char **params;
    int nparams;
    /* 0x10 */ AISCRIPTACTIONDEF_s *actiondef;
};
struct AIGROUP_s {
    /* 0x00 */ void *leader; /* APIOBJECT * */
    /* 0x04 */ short rotspeed;
    /* 0x06 */ unsigned char nrows;
    /* 0x07 */ unsigned char nmembers;
    /* 0x08 */ unsigned char nacross;
    unsigned char pad[3];
    /* 0x0c */ void *members[16]; /* APIOBJECT * */
    /* 0x4c */ int alive; /* a bit per member */
};
#ifndef __clang__
/* A creature's AI packet (aisys.h's AIPACKET): the path it is on. */
struct AIPACKET_s {
    char pad_000[0x144];
    /* 0x144 */ AIPATHINFO_s pathinfo;
    /* 0x15c */ NUVEC pathpos;
};
#endif
/* The AI system (aisys.h's AISYS): its path system, its creature list and the reset flag. */
struct LOSPATHSYS; /* creaturemgr.cpp's view of aisys.h's AIPATHSYS */
struct AISYS_s {
    char pad_000[0xc];
    /* 0x00c */ LOSPATHSYS *aipathsys;
    /* 0x010 */ int ncreatures;
    /* 0x014 */ AICREATURE *creatures;
    char pad_018[0x137a - 0x18];
    /* 0x137a */ unsigned short done_reset : 1;
};
/* A named value the scripts and the game pass to each other (aisys.h's AIMESSAGE_s). */
struct AIMESSAGE {
    NULISTLNK lnk;
    char name[32];
    /* 0x28 */ float val;
};

#endif
