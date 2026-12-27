#ifndef AIOBJ_H
#define AIOBJ_H

/* gameapi/ai/aisys (PS2: aisys.h): the AI's object (APIOBJECT), its per-creature packet (AIPACKET) with the
 * script processor (AISCRIPTPROCESS), a place on a path (AIPATHINFO) and a locator (AILOCATOR). aisys.h
 * includes this; so do the port builds' creature.h, gameai.h and aicreat.h, where Creature and GameAI hold
 * these types themselves (docs/64bit.md 5, step 8). The other AI types are pointed to by their tags, so a game file's partial
 * versions of them (aicreat.h) can stand beside it. */

#ifdef __cplusplus
extern "C" {
#endif
#include "nutypes.h"
#include "numath.h"
#include "nulist.h"
#include "nugscn.h"
#ifdef __cplusplus
}
#endif

typedef unsigned __int64 u64;

typedef struct APIOBJECT_s APIOBJECT;
typedef struct AIPACKET_s AIPACKET;

struct AIPATH_s;
struct AIPATHCNX_s;
struct AIPATHNODE_s;
struct AISCRIPT_s;
struct AISTATE_s;
struct AIREFSCRIPT_s;
struct AIGROUP_s;
struct AIAREA_s;
struct AILOCATOR_s;

typedef struct AIPATHINFO_s {
    struct AIPATH_s *path;
    struct AIPATHCNX_s *cnx;
    unsigned char dir;
    unsigned char pad;
    unsigned short gameflags;
    unsigned short nextcheck;
    unsigned short onpath : 1;
    unsigned short onpathlast : 1;
    unsigned short checkedroute : 1;
    unsigned short narrow_path : 1;
    float dist;
    float width;
} AIPATHINFO;

/* A named place on a path: where a creature spawns and respawns, or saw its opponent last (Creature holds two
 * in the port builds). */
typedef struct AILOCATOR_s {
    char name[16];
    NUVEC pos;
    NUANG roty;
    AIPATHINFO pathinfo;
    NUANG pathroty;
} AILOCATOR;

typedef struct AISCRIPTPROCESSSTACK_s {
    float complexparams[4];
    unsigned char firsttimestate;
    unsigned char forcecomplexeval;
} AISCRIPTPROCESSSTACK;

typedef struct AISCRIPTPROCESS_s {
    struct AISCRIPT_s *base_aiscript;
    struct AISCRIPT_s *aiscript;
    struct AISTATE_s *aistate;
    NULISTLNK *aiactionlnk;
    struct AISTATE_s *new_aistate;
    float scriptparams[4];
    float script_timer;
    AISCRIPTPROCESSSTACK paramstack[2];
    unsigned int firsttimeaction : 1;
    struct AIREFSCRIPT_s *active_refscripts[4];
    int nactive_refscripts;
    unsigned char action_data1;
    unsigned char action_data2;
    unsigned short action_data6;
    void *action_data3;
    float action_data4;
    float action_data5;
    NUVEC action_pos;
    AIPATHINFO action_pathinfo;
    float action_timer;
    unsigned char interrupt_priority;
    unsigned char interrupt_id;
    unsigned short action_data7;
    float interrupt_timer;
    struct AISTATE_s *interrupt_state;
    struct AISTATE_s *returnToState;
} AISCRIPTPROCESS;

/* One creature's AI state. */
struct AIPACKET_s {
    AISCRIPTPROCESS processor;
    APIOBJECT *apiobj;
    APIOBJECT *nearest_opponent;
    float nearest_opponent_range;
    APIOBJECT *working_nearest_opponent;
    float working_nearest_opponent_range;
    APIOBJECT *opponent;
    float opponent_rng;
    APIOBJECT *working_opponent;
    float working_opponent_rng;
    u64 knows_about;
    NUVEC goalp;
    float goalr;
    NUVEC movep;
    float mover;
    short insidenodeix;
    short anim_override[2];
    u64 typemask;
    unsigned char creatdataix;
    unsigned char jumpmode;
    unsigned short routesavailable;
    unsigned char current_route;
    unsigned char next_route;
    unsigned char state;
    unsigned char speed;
    unsigned char control_system;
    unsigned char pad1;
    unsigned char pad2;
    unsigned char pad3;
    u64 dont_avoid_mask;
    struct AIGROUP_s *group;
    unsigned char groupix;
    unsigned char column;
    unsigned char row;
    unsigned char nextdir;
    struct AIAREA_s *area;
    struct AILOCATOR_s *locator;
    NUVEC aipos;
    AIPATHINFO pathinfo;
    NUVEC pathpos;
    struct AIPATHNODE_s *goalnode;
    float goalrange;
    struct AIPATHNODE_s *jumptonode;
    struct AIPATHCNX_s *nextcnx;
    float antinode_timer;
    struct AIPATHCNX_s *icnx_from;
    struct AIPATHCNX_s *icnx_to;
    NUVEC intersection_left;
    NUVEC intersection_right;
    struct AILOCATOR_s *respawn_locator;
    NUVEC dest_pos;
    float dest_radius;
    float dest_goalrange;
    AIPATHINFO dest_pathinfo;
    NUVEC *facepos;
    unsigned int movemode : 3;
    unsigned int ignore_speed : 1;
    unsigned int intersection_clockwise : 1;
    unsigned int intersection_left_valid : 1;
    unsigned int intersection_right_valid : 1;
    unsigned int ignore_wallsplines : 1;
    unsigned int check_wallsplines : 1;
    unsigned int clockwise : 1;
    unsigned int circling : 1;
    unsigned int opponent_is_threat : 1;
    unsigned int working_opponent_is_threat : 1;
    unsigned int can_be_opponent : 1;
    unsigned int been_spotted : 1;
    unsigned int antinode_clockwise : 1;
    unsigned int started_processing : 1;
    unsigned int requires_los : 1;
    unsigned int zero_acceleration : 1;
    unsigned int no_min_speed : 1;
    unsigned int special_route_cannot_reach_destination : 1;
    unsigned int stuck_not_got_capability : 1;
    unsigned int stuck_path_cnx_blocked : 1;
    unsigned int stuck_dont_jump_now : 1;
    unsigned int commander : 1;
    unsigned int dont_do_path_check : 1;
    unsigned int move_range_type : 2;
    unsigned int move_range_returning : 1;
    unsigned int can_teleport : 1;
    unsigned int pre_special_move : 1;
    unsigned int mid_special_move : 1;
    unsigned int going_to_special_move_cnx : 1;
    float move_range;
    unsigned int capabilities;
    unsigned int stuck_cnx_flags;
    unsigned int n_times_spawned;
    float spawn_timer;
    float speed_override;
    float time_off_path;
};

/* An object the AI moves around (one of the game's characters). */
struct APIOBJECT_s {
    int id;
    char *name;
    void *objptr;
    AIPACKET *ai;
    float RADIUS;
    NUVEC pos;
    NUVEC min;
    NUVEC max;
    NUHSPECIAL ignore_platforms_antinodes;
    float stuck_time;
    unsigned int flags;
    unsigned int used : 1;
    unsigned int dontpush : 1;
    unsigned int stopped : 1;
    unsigned int shadow_terrain : 1;
    unsigned int flat_terrain : 1;
    unsigned int no_terrain : 1;
    unsigned int dont_use_shadow_terrain : 1;
    unsigned int player_control : 1;
    unsigned int ai_override_control : 1;
    unsigned int dont_range_check_los : 1;
    unsigned int dont_check_los : 1;
    unsigned int can_see_behind : 1;
    unsigned int on : 1;
    unsigned int got_lastsafepathpos : 1;
    unsigned int is_jumping : 1;
    unsigned int forceflag : 1;
    unsigned int terrupdatemom : 1;
    unsigned int ignore_antinodes : 1;
    unsigned int interacting_with_antinode : 1;
    unsigned int full_path_search_off : 1;
    float xz_vel;
    float viewdistance;
    float heardistance;
    float maxviewheight;
    float minviewheight;
    unsigned short yrot;
    short platform;
    signed char player_id;
    signed char ground;
    signed char dead;
    unsigned char objid;
    unsigned short push_priority;
    unsigned short priority_pushed_by;
    APIOBJECT *no_collision_obj;
    u64 no_collision_mask;
};

#endif
