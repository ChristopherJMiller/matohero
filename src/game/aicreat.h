#ifndef AICREAT_H
#define AICREAT_H

/* Only for game files that do not include gameapi/ai/aisys/aisys.h (creature.cpp,
 * creaturemgr.cpp, levelmgr.cpp, player.cpp): the full header clashes with the game headers' names.
 *
 * The port builds take the real types from ai/aisys/aiobj.h (aisys.h's, moved there): AISYS_s, AICREATURE, the
 * path system (AIPATHSYS_s, AIPATH_s, AIPATHNODE_s, AIPATHCNX_s), AIAREA_s, AIGROUP_s and its AIROW_s, AISTATE_s,
 * AIACTION_s, AIPATHINFO, AILOCATOR, AIPACKET and AIEDITOR, so the game reads them where aisys.c lays them out
 * on either pointer size (docs/64bit.md 5, step 9d). cl keeps the partial views below, at its offsets: the same
 * tags and member names, so the game's text is the same for both. */
#include "nutypes.h"
#include "nulist.h"
#ifdef __clang__
#include "ai/aisys/aiobj.h"
/* cl's offsets and sizes, which hold on i686 (on x86_64 the fields follow the pointers). */
typedef char AICREATURECheck_flags[BH_LAYOUT32(__builtin_offsetof(AICREATURE, flags) == 0x48) ? 1 : -1];
typedef char AICREATURECheck_activate_area[BH_LAYOUT32(__builtin_offsetof(AICREATURE, activate_area) == 0x74) ? 1 : -1];
typedef char AICREATURECheck_size[BH_LAYOUT32(sizeof(AICREATURE) == 0xa4) ? 1 : -1];
typedef char AISYSCheck_aipathsys[BH_LAYOUT32(__builtin_offsetof(AISYS_s, aipathsys) == 0xc) ? 1 : -1];
typedef char AISYSCheck_creatures[BH_LAYOUT32(__builtin_offsetof(AISYS_s, creatures) == 0x14) ? 1 : -1];
typedef char AISYSCheck_goody_ix[BH_LAYOUT32(__builtin_offsetof(AISYS_s, goody_ix) == 0x1379) ? 1 : -1];
typedef char AISYSCheck_size[BH_LAYOUT32(sizeof(AISYS_s) == 0x138c) ? 1 : -1];
typedef char AIPATHSYSCheck_paths[BH_LAYOUT32(__builtin_offsetof(AIPATHSYS_s, paths) == 4) ? 1 : -1];
typedef char AIPATHCheck_nnodes[__builtin_offsetof(AIPATH_s, nnodes) == 0x10 ? 1 : -1];
typedef char AIPATHCheck_nodes[BH_LAYOUT32(__builtin_offsetof(AIPATH_s, nodes) == 0x7c) ? 1 : -1];
typedef char AIPATHCheck_routes[BH_LAYOUT32(__builtin_offsetof(AIPATH_s, routes) == 0x84) ? 1 : -1];
typedef char AIPATHNODECheck_p[BH_LAYOUT32(__builtin_offsetof(AIPATHNODE_s, p) == 4) ? 1 : -1];
typedef char AIPATHNODECheck_miny[BH_LAYOUT32(__builtin_offsetof(AIPATHNODE_s, miny) == 0x18) ? 1 : -1];
typedef char AIPATHNODECheck_maxy[BH_LAYOUT32(__builtin_offsetof(AIPATHNODE_s, maxy) == 0x20) ? 1 : -1];
typedef char AIPATHNODECheck_appflags[BH_LAYOUT32(__builtin_offsetof(AIPATHNODE_s, appflags) == 0x29) ? 1 : -1];
typedef char AIPATHNODECheck_size[BH_LAYOUT32(sizeof(AIPATHNODE_s) == 0x58) ? 1 : -1];
typedef char AIPATHCNXCheck_ix[__builtin_offsetof(AIPATHCNX_s, ix) == 0x10 ? 1 : -1];
typedef char AIAREACheck_checks[__builtin_offsetof(AIAREA_s, checks) == 0x30 ? 1 : -1];
typedef char AIGROUPCheck_members[BH_LAYOUT32(__builtin_offsetof(AIGROUP_s, members) == 0xc) ? 1 : -1];
typedef char AIGROUPCheck_alive[BH_LAYOUT32(__builtin_offsetof(AIGROUP_s, alive) == 0x4c) ? 1 : -1];
typedef char AIGROUPCheck_rows[BH_LAYOUT32(__builtin_offsetof(AIGROUP_s, rows) == 0x54) ? 1 : -1];
typedef char AIROWCheck_alive[BH_LAYOUT32(__builtin_offsetof(AIROW_s, alive) == 0x2d) ? 1 : -1];
typedef char AIROWCheck_size[BH_LAYOUT32(sizeof(AIROW_s) == 0x34) ? 1 : -1];
typedef char AISTATECheck_name[BH_LAYOUT32(__builtin_offsetof(AISTATE_s, name) == 0x18) ? 1 : -1];
typedef char AIACTIONCheck_actiondef[BH_LAYOUT32(__builtin_offsetof(AIACTION_s, actiondef) == 0x10) ? 1 : -1];
typedef char AIEDITORCheck_size[BH_LAYOUT32(sizeof(AIEDITOR) == 0x24c78) ? 1 : -1];
#else

/* The AI system's creature list entry (gameapi/ai/aisys's AICREATURE, 0xa4 bytes; that
 * header can't be included next to the game headers' forward declarations). */
struct AIAREA_s;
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
    /* 0x74 */ char *activate_area; /* AIAREA_s * */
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

/* A node of an AI path (AIPATHNODE, 0x58 bytes): what the flying height, hidden-node and LOS code read. */
struct AIPATHNODE_s {
    /* 0x00 */ char *name;
    /* 0x04 */ NUVEC p;
    char pad_10[0x18 - 0x10];
    /* 0x18 */ float miny;
    char pad_1c[4];
    /* 0x20 */ float maxy;
    char pad_24[0x29 - 0x24];
    /* 0x29 */ unsigned char appflags; /* bit 1: out of the player's line of sight */
    char pad_2a[0x58 - 0x2a];
};

/* A connection of two nodes (AIPATHCNX, 0x24 bytes): the node indices at 0x10. */
struct AIPATHCNX_s {
    /* 0x00 */ unsigned int flags[2];
    /* 0x08 */ unsigned int orig_flags[2];
    /* 0x10 */ unsigned char ix[2];
    char pad_12[0x24 - 0x12];
};

/* An AI path (AIPATH): its node count, its nodes and its route table (per connection, per node: the hidden-node
 * search's, -1 when not hidden). */
struct AIPATH_s {
    /* 0x00 */ char name[16];
    /* 0x10 */ unsigned char nnodes;
    char pad_11[0x7c - 0x11];
    /* 0x7c */ AIPATHNODE_s *nodes;
    /* 0x80 */ AIPATHCNX_s *cnxs;
    /* 0x84 */ char **routes; /* unsigned char ** in aisys.h */
};

/* The path system (AIPATHSYS): its paths. */
struct AIPATHSYS_s {
    /* 0x00 */ unsigned char npaths;
    char pad_01[3];
    /* 0x04 */ AIPATH_s **paths;
};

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
/* A row of a group's formation (AIROW, 0x34 bytes): where the row's leader is and what path it is on. */
struct AIROW_s {
    /* 0x00 */ AIPATHINFO_s pathinfo;
    /* 0x18 */ NUVEC p;
    /* 0x24 */ int roty;
    /* 0x28 */ AIPATHCNX_s *nextcnx;
    /* 0x2c */ unsigned char nextdir;
    /* 0x2d */ unsigned char alive; /* a bit per member of the row */
    char pad[2];
    /* 0x30 */ unsigned int clockwise : 1;
    unsigned int turning : 1;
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
    /* 0x50 */ unsigned int used : 1;
    unsigned int can_respawn : 1;
    unsigned int reversed : 1;
    unsigned int in_formation : 1;
    unsigned int row_turning : 1;
    /* 0x54 */ AIROW_s rows[4];
};
/* A creature's AI packet (aisys.h's AIPACKET): the path it is on. */
struct AIPACKET_s {
    char pad_000[0x144];
    /* 0x144 */ AIPATHINFO_s pathinfo;
    /* 0x15c */ NUVEC pathpos;
};
/* The AI system (aisys.h's AISYS): its path system, its creature list and the reset flag. */
struct AISYS_s {
    char pad_000[0xc];
    /* 0x00c */ AIPATHSYS_s *aipathsys;
    /* 0x010 */ int ncreatures;
    /* 0x014 */ AICREATURE *creatures;
    char pad_018[0x137a - 0x18];
    /* 0x137a */ unsigned short done_reset : 1;
};
#endif
/* A named value the scripts and the game pass to each other (aisys.h's AIMESSAGE_s). */
struct AIMESSAGE {
    NULISTLNK lnk;
    char name[32];
    /* 0x28 */ float val;
};

#endif
