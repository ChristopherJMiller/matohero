#ifndef AISYS_H
#define AISYS_H

/* PS2: gameapi/ai/aisys/aisys.c. The AI system: the level's path network (paths of nodes
 * joined by connections), locators and areas, the groups of creatures that move in
 * formation, the antinodes that push creatures apart, and the per-creature packet
 * (AIPACKET) the scripts drive. Layouts from the PS2 prototype. */

#include "nutypes.h"
#include "numath.h"
#include "nulist.h"
#include "nugscn.h"
#include "nuvu0.h"

typedef unsigned __int64 u64;

/* gameapi/ai/aieditor: the AI editor (0xa4d90 bytes on PS2); only its start so far. */
typedef struct AIEDITOR_s {
    void *gameaieditor;
    struct eduimenu_s *main_menu;
    NUGSCN *scene;
    void *terrain;
    NUVEC real_cam_pos;
    NUVEC real_cam_dp;
    NUVEC cam_pos;
    int cam_ax;
    int cam_ay;
    char pad_3c[0x24c74 - 0x3c];
    int over_selected : 1;
    int active : 1; /* the editor is open: the creatures draw their debug sets */
    int dont_move_cursor : 1;
} AIEDITOR;
typedef char check_AIEDITOR_flags[BH_LAYOUT32(sizeof(AIEDITOR) == 0x24c78) ? 1 : -1];

/* aisys.c: the AI editor while it's open. */
extern AIEDITOR *aieditor;

/* aidraw.c */
void AiRndrLine3dDbg(float x0, float y0, float z0, float x1, float y1, float z1, unsigned int colour);

typedef struct AISCRIPT_s AISCRIPT;
typedef struct AIREFSCRIPT_s AIREFSCRIPT;

typedef struct AISTATE_s {
    NULISTLNK lnk;
    NULISTHDR conditions;
    NULISTHDR actions;
    char *name;
    NULISTHDR refscripts;
} AISTATE;

typedef struct APIOBJECT_s APIOBJECT;
typedef struct AIPACKET_s AIPACKET;

/* One connection between two nodes of a path. */
typedef struct AIPATHCNX_s {
    unsigned int flags[2];
    unsigned int orig_flags[2];
    unsigned char ix[2];
    short roty;
    unsigned short routes;
    char open;
    unsigned char last_checksum;
    float dist;
    float xzdist;
    float max_xzdist;
} AIPATHCNX;

typedef struct AIROUTE_s {
    char *name;
    unsigned char *remap_full2reduced;
    unsigned char *remap_reduced2full;
    unsigned char *exitnodes;
    unsigned char nnodes;
    unsigned char nexits;
    char pad[2];
    unsigned char **routes;
    u64 users;
    u64 original_users;
} AIROUTE;

typedef struct AIPATHNODE_s {
    char *name;
    NUVEC p;
    float r;
    float r2;
    float miny;
    float dminy;
    float maxy;
    float dmaxy;
    unsigned char ncnx;
    unsigned char appflags;
    unsigned char on_platform;
    unsigned char flags;
    unsigned short levelcnx;
    unsigned char distance_ixs[2];
    AIPATHCNX **cnxs;
    float distances[2];
    NUHSPECIAL platform;
    NUVEC spos;
    unsigned short routes;
    unsigned short routeaccess;
} AIPATHNODE;

enum {
    AIANTINODE_CIRCLE = 0,
    AIANTINODE_ELLIPSE = 1,
    AIANTINODE_RECTANGLE = 2,
    AIANTINODE_NUMTYPES = 3
};

typedef struct AIANTINODE_s {
    NUVEC p;
    float r;
    float miny;
    float dminy;
    float maxy;
    float dmaxy;
    NUHSPECIAL platform;
    NUVEC spos;
    NUANG roty;
    NUANG sroty;
    float rx;
    float rz;
    unsigned char used;
    unsigned char flags;
    unsigned char type;
    unsigned char on_platform;
    u64 ignore_mask;
} AIANTINODE;

typedef struct AIPATH_s {
    char name[16];
    unsigned char nnodes;
    unsigned char flags;
    unsigned short ncnxs;
    unsigned char nspecialroutes;
    unsigned char pad[3];
    unsigned char updatedpos[32];
    unsigned char occupied[32];
    unsigned char current_occupied[32];
    unsigned char search_checksum;
    unsigned char search_resetnode;
    unsigned char pad1;
    unsigned char pad2;
    AIPATHNODE *nodes;
    AIPATHCNX *cnxs;
    unsigned char **routes;
    AIROUTE *specialroutes;
} AIPATH;

typedef struct AIPATHSYS_s {
    unsigned char npaths;
    unsigned char pad1;
    unsigned char pad2;
    unsigned char pad3;
    AIPATH **paths;
    AIPATH *levelpath;
} AIPATHSYS;

typedef struct AIPATHINFO_s {
    AIPATH *path;
    AIPATHCNX *cnx;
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

typedef struct AILOCATOR_s {
    char name[16];
    NUVEC pos;
    NUANG roty;
    AIPATHINFO pathinfo;
    NUANG pathroty;
} AILOCATOR;

typedef struct AIAREA_s {
    char name[16];
    NUVEC pos;
    NUVEC size;
    short roty;
    char flags;
    char pad;
    u64 checks;
} AIAREA;

typedef struct AISCRIPTPROCESSSTACK_s {
    float complexparams[4];
    unsigned char firsttimestate;
    unsigned char forcecomplexeval;
} AISCRIPTPROCESSSTACK;

typedef struct AISCRIPTPROCESS_s {
    AISCRIPT *base_aiscript;
    AISCRIPT *aiscript;
    AISTATE *aistate;
    NULISTLNK *aiactionlnk;
    AISTATE *new_aistate;
    float scriptparams[4];
    float script_timer;
    AISCRIPTPROCESSSTACK paramstack[2];
    unsigned int firsttimeaction : 1;
    AIREFSCRIPT *active_refscripts[4];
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
    AISTATE *interrupt_state;
    AISTATE *returnToState;
} AISCRIPTPROCESS;

/* aiscript.c: the parsed form of an AI script. */
typedef struct AISCRIPTCONDITIONDEF_s AICONDITIONDEF;
typedef struct AISCRIPTACTIONDEF_s AIACTIONDEF;

struct AIREFSCRIPT_s {
    NULISTLNK lnk;
    char *name;
    AISCRIPT *script;
    char *returnstatename;
    AISTATE *returnstate;
    unsigned int checkglobalscripts : 1;
    unsigned int checklevelscripts : 1;
    NULISTHDR conditions;
};

typedef struct AICONDITION_s AICONDITION;
struct AICONDITION_s {
    NULISTLNK lnk;
    float param;
    char type;
    char paramix;
    unsigned short _and : 1;
    unsigned short useparamix : 1;
    unsigned short complexparam : 1;
    char *paramarg;
    char *arg;
    void *varg;
    AICONDITIONDEF *conditiondef;
    char *nextstatename;
    AISTATE *nextstate;
    AICONDITION *paramCondition;
};

typedef struct AIACTION_s {
    NULISTLNK lnk;
    char **params;
    int nparams;
    AIACTIONDEF *actiondef;
} AIACTION;

typedef struct AICONDITIONMACRO_s {
    NULISTLNK lnk;
    char *name;
    NULISTHDR conditions;
} AICONDITIONMACRO;

typedef struct AIACTIONMACRO_s {
    NULISTLNK lnk;
    char *name;
    NULISTHDR actions;
} AIACTIONMACRO;

typedef struct AISCRIPTPARAMS_s {
    char *name;
    float default_value;
} AISCRIPTPARAMS;

typedef struct AICONSTPARAMS_s {
    char name[32];
    float default_value;
} AICONSTPARAMS;

struct AISCRIPT_s {
    NULISTLNK lnk;
    char *name;
    char *derived_from;
    NULISTHDR states;
    AISCRIPTPARAMS scriptparams[4];
    AISTATE *base;
    unsigned int levelscript : 1;
    unsigned int needs_deriving : 1;
    unsigned int derived_from_level_script : 1;
    NULISTHDR refscripts;
    NULISTHDR conditionmacros;
    NULISTHDR actionmacros;
};

typedef struct AIROW_s {
    AIPATHINFO pathinfo;
    NUVEC p;
    NUANG roty;
    AIPATHCNX *nextcnx;
    unsigned char nextdir;
    unsigned char alive;
    char pad[2];
    unsigned int clockwise : 1;
    unsigned int turning : 1;
} AIROW;

typedef struct AIGROUP_s {
    APIOBJECT *leader;
    short rotspeed;
    unsigned char nrows;
    unsigned char nmembers;
    unsigned char nacross;
    unsigned char pad[3];
    APIOBJECT *members[16];
    int alive;
    unsigned int used : 1;
    unsigned int can_respawn : 1;
    unsigned int reversed : 1;
    unsigned int in_formation : 1;
    unsigned int row_turning : 1;
    AIROW rows[4];
    float r;
    float xspacing;
    float zspacing;
    float maxspeed;
} AIGROUP;

typedef struct AICREATURE_s {
    char name[16];
    char scriptname[16];
    NUVEC pos;
    NUANG roty;
    AIPATHINFO pathinfo;
    int flags;
    unsigned char set;
    short aitype;
    unsigned char ngroup;
    unsigned char nacross;
    char pad1;
    char pad2;
    char pad3;
    unsigned int validpos;
    float xspacing;
    float zspacing;
    float scriptparams[4];
    AIAREA *activate_area;
    AIAREA *area;
    AILOCATOR *locator;
    AILOCATOR *respawn_locator;
    unsigned char activate_difficulty;
    char min_n_respawns;
    char max_n_respawns;
    unsigned char activate_type;
    float min_t_respawn;
    float max_t_respawn;
    float stagger_start;
    float viewdistance;
    float heardistance;
    float maxviewheight;
    float minviewheight;
} AICREATURE;

typedef struct AISYS_s {
    VARIPTR buff;
    VARIPTR endbuff;
    int buffsize;
    AIPATHSYS *aipathsys;
    int ncreatures;
    AICREATURE *creatures;
    NULISTHDR aiscripts;
    int nlocators;
    AILOCATOR *locators;
    int nareas;
    AIAREA *areas;
    AIGROUP groups[16];
    int nantinodes;
    AIANTINODE *antinodes;
    unsigned char nextareacheck;
    unsigned char goody_ix;
    short done_reset : 1;
    short set_some_baddy_working_opponents : 1;
    void *gameaisys;
    APIOBJECT *player;
    APIOBJECT *player2;
    NUGSCN *scene;
} AISYS;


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
    AIGROUP *group;
    unsigned char groupix;
    unsigned char column;
    unsigned char row;
    unsigned char nextdir;
    AIAREA *area;
    AILOCATOR *locator;
    NUVEC aipos;
    AIPATHINFO pathinfo;
    NUVEC pathpos;
    AIPATHNODE *goalnode;
    float goalrange;
    AIPATHNODE *jumptonode;
    AIPATHCNX *nextcnx;
    float antinode_timer;
    AIPATHCNX *icnx_from;
    AIPATHCNX *icnx_to;
    NUVEC intersection_left;
    NUVEC intersection_right;
    AILOCATOR *respawn_locator;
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

/* A named value the scripts and the game pass to each other. */
typedef struct AIMESSAGE_s {
    NULISTLNK lnk;
    char name[32];
    float val;
} AIMESSAGE;

typedef struct AIMESSAGESYS_s {
    int nmessages;
    AIMESSAGE *message_array;
    NULISTHDR free_messages;
    NULISTHDR used_messages;
} AIMESSAGESYS;

/* A path connection a game object (cutscene, shootable, puzzle or message) opens and closes
 * (game/gameai.cpp's AIPathCnxController*; 0xb4 bytes). */
typedef struct AIPATHCNXCONTROLLER_s {
    /* 0x00 */ NULISTLNK lnk;
    /* 0x08 */ AIPATHCNX *cnx;
    /* 0x0c */ NUHSPECIAL hspecial;
    /* 0x18 */ struct instNUGCUTSCENE_s *cutscene;
    /* 0x1c */ void *shootable;
    /* 0x20 */ void *puzzle;
    /* 0x24 */ AIMESSAGE *message;
    /* 0x28 */ unsigned int on_flags;
    /* 0x2c */ unsigned int off_flags;
    /* 0x30 */ unsigned int bitfield[32];
    /* 0xb0:0 */ unsigned int dir : 1;
    /* 0xb0:1 */ unsigned int bothways : 1;
    /* 0xb0:2 */ unsigned int checkvisible : 1;
    /* 0xb0:3 */ unsigned int on_open : 1;
    /* 0xb0:4 */ unsigned int off_open : 1;
} AIPATHCNXCONTROLLER;
typedef char OffsetCheckCnxCtl[BH_LAYOUT32(sizeof(AIPATHCNXCONTROLLER) == 0xb4) ? 1 : -1];

typedef struct AIPATHCNXCONTROLSYS_s {
    int ncontrollers;
    AIPATHCNXCONTROLLER *controllers;
    NULISTHDR free_controllers;
    NULISTHDR used_controllers;
} AIPATHCNXCONTROLSYS;

typedef void CHECKANTINODEFN(APIOBJECT *apiobj, AIANTINODE *antinode, NUVEC *dp, float min_dist_apart);

/* Callbacks the game registers (PS2 typedefs have unknown parameters). */
typedef unsigned char LEVELCHARACTERTYPEID();
typedef char *LEVELCHARACTERNAME();
typedef unsigned char LEVELCHARACTERGLOBALID();
typedef int GLOBALCHARACTERTYPEID();
typedef char *GLOBALCHARACTERNAME();
typedef void GLOBALCHARACTERRENDER();
typedef void *GLOBALCHARACTERHGOBJ();
typedef float GETCHARACTERGOALSPEED();
typedef float GETVIEWRANGEFN();
typedef float GETHEARDISTANCEFN();
typedef float GETMAXVIEWHEIGHTFN();
typedef float GETMINVIEWHEIGHTFN();
typedef int FINDALTERNATIVESPECIALOBJECT();
typedef int AIACTIONPARSESPEED();
typedef void SCRIPTPROCESSFIRSTTIMEACTION(struct AISYS_s *aisys, AIPACKET *ai, AISCRIPTPROCESS *processor);
typedef int AIRESPAWNONPATH();
typedef int AIBIGJUMPTODESTINATION(APIOBJECT *apiobj, NUVEC *dest);
typedef void GAMEAILOAD();
typedef int GAMEPARAMTOFLOAT();
typedef int PREPARINGFORSPECIALMOVE();
typedef int MIDSPECIALMOVE();
typedef APIOBJECT *GETNAMEDAPIOBJECT(struct AISYS_s *aisys, char *name);

void AiSysUsePackFile(int b);
void AiSysOnlyUsePakFile(int b);
void AiSysSetStateDebugee(AISCRIPTPROCESS *pProc);
void InitFn_LevelCharacterTypeID(LEVELCHARACTERTYPEID *fn);
void InitFn_LevelCharacterName(LEVELCHARACTERNAME *fn);
void InitFn_LevelCharacterGlobalID(LEVELCHARACTERGLOBALID *fn);
void InitFn_GlobalCharacterTypeID(GLOBALCHARACTERTYPEID *fn);
void InitFn_GlobalCharacterName(GLOBALCHARACTERNAME *fn);
void InitFn_GlobalCharacterRender(GLOBALCHARACTERRENDER *fn);
void InitFn_GlobalCharacterHGobj(GLOBALCHARACTERHGOBJ *fn);
void InitFn_GetCharacterGoalSpeedFn(GETCHARACTERGOALSPEED *fn);
void InitFn_FindAlternativeSpecialObjectFn(FINDALTERNATIVESPECIALOBJECT *fn);
void InitFn_GameAILoad(GAMEAILOAD *fn);
void InitFn_GameParamToFloat(GAMEPARAMTOFLOAT *fn);
void InitFn_AIActionParseSpeed(AIACTIONPARSESPEED *fn);
void InitFn_AIRespawnOnPath(AIRESPAWNONPATH *fn);
void InitFn_GetViewRange(GETVIEWRANGEFN *fn);
void InitFn_GetHearDistance(GETHEARDISTANCEFN *fn);
void InitFn_GlobalGetMaxViewHeight(GETMAXVIEWHEIGHTFN *fn);
void InitFn_GlobalGetMinViewHeight(GETMINVIEWHEIGHTFN *fn);
void AISetPathHeightTol(float height);
int AIScriptSetInterrupt(AISCRIPTPROCESS *pProcessor, unsigned char uPriority, unsigned char uID, char *pcStateName, float fTime);
void AIScriptClearInterrupt(AISCRIPTPROCESS *pProcessor, char *pcStateName);
void *AISysBufferAlloc(VARIPTR *buff, VARIPTR *endbuff, int size);
int AISysSetLevelPath(AISYS *aisys, char *pathname);
AIGROUP *CreateAIGroup(AISYS *aisys, int nacross, float xspacing, float zspacing, float maxspeed);
void DestroyAIGroup(AIGROUP *group);
void AISysProcess(AISYS *aisys, APIOBJECT *player, APIOBJECT *player2);
void AISysCreatureInteraction2D(AISYS *aisys, int nobjs, APIOBJECT **apiobjs, int *dontpush, float _FRAMETIME);
void AISysCreatureAntinodeInteraction(AISYS *aisys, int nobjs, APIOBJECT **apiobjs, int *dontpush);
void AISysGetLocatorPathPos(AISYS *aisys, AILOCATOR *locator, int numchecks, int ground);
void AISysCharacterSetPath(AIPACKET *ai, AIPATH *path);
float AIPathNodeDistanceToPathNode(AIPATH *path, int fromix, int toix, int sroute_ix, int forbidden_mask);
AILOCATOR *AIPathFindLocator(AISYS *aisys, char *name);
AIAREA *AISysFindArea(AISYS *aisys, char *name);
AIPATH *AISysFindPath(AISYS *aisys, char *name);
AIPATHNODE *AIPathFindNode(AISYS *aisys, AIPATH *path, char *name);
AIPATHCNX *AIPAthFindPathCnx(AISYS *aisys, AIPATH *path, char *from, char *to, int *dir);
void AIPathNodeUpdatePos(AISYS *aisys, AIPATH *path, AIPATHNODE *node1);
void AISysCharacterSetPathCnx(AIPACKET *ai, NUVEC *pos, AIPATHCNX *cnx, int dir);
void AISysGetPathPos(AISYS *aisys, NUVEC *pos, AIPATHINFO *pathinfo, AIPATH *aipath, int numchecks);
void AIMoveToDestination(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground);
void AIMoveToDestinationAvoidingCamera(AISYS *sys, AIPACKET *ai, APIOBJECT *apiobj, int ground);
void AICircle(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground);
void AIWander(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground);
void AIMoveDirectlyToDestination(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground);
void AISysGetCharacterPathPos(AISYS *aisys, APIOBJECT *apiobj, AIPACKET *ai, int numchecks, int ground);
void AIMoveInstruction(AIPACKET *ai, NUVEC *p, float r, AIPATHINFO *pathinfo, int mode, float goalrange);
void AIFormationFollow(AIPACKET *ai);
void AIRetreatFromDestination2(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground);
void AIRetreatFromDestination(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground);
void AISysProcessCharacter(AISYS *aisys, APIOBJECT *apiobj, AIPACKET *ai, int ground, float _FRAMETIME, int move_3d, int full_process);
void AISysCharacterMovement(AISYS *aisys, AIPACKET *ai, APIOBJECT *apiobj, int ground);
AIMESSAGESYS *CreateAIMessageSys(VARIPTR *buff, VARIPTR *endbuff, int nmessages);
AIMESSAGE *SetAIMessage(AIMESSAGESYS *sys, char *name, float val, AIMESSAGE *message);
float GetAIMessage(AIMESSAGESYS *sys, char *name, AIMESSAGE *message);
void ResetAIMessageSys(AIMESSAGESYS *sys);
void ClearAIMessageSys(AIMESSAGESYS *sys);
AIMESSAGE *CheckAIMessage(AIMESSAGESYS *sys, char *name, AIMESSAGE *message);
AIMESSAGE *QueryAIMessage(AIMESSAGESYS *sys, AIMESSAGE *message);
void InitFn_PreparingForSpecialMove(PREPARINGFORSPECIALMOVE *fn);
void InitFn_MidSpecialMove(MIDSPECIALMOVE *fn);
void InitFn_GetNamedAPIObject(GETNAMEDAPIOBJECT *fn);

/* Game code (inline on PS2): a / b, or 0 when either is 0 (gamelib). */
float SlowButSafeDiv(float Numerator, float Denominator);

AISYS *AISysLoadPakFile(void *pakfile, VARIPTR *buff, VARIPTR *endbuff, int buffsize, NUGSCN *scene, char *levpath, char *levname, char *foldername);
AISYS *AISysLoad(VARIPTR *buff, VARIPTR *endbuff, int buffsize, NUGSCN *scene, char *levpath, char *levname, char *foldername);

/* aiscript.c */
enum {
    AIMOVE_NONE = 0,
    AIMOVE_TOWARDS = 1,
    AIMOVE_RETREAT = 2,
    AIMOVE_CIRCLE = 3,
    AIMOVE_WANDER = 4,
    AIMOVE_FORMATION = 5,
    AIMOVE_TOWARDS_AVOIDCAMERA = 6,
    AIMOVE_DIRECTLYTOWARDS = 7
};

typedef float AICONDITIONFN(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char *arg, void *varg);
typedef void *AICONDITIONINITFN(AISYS *aisys, char *arg);
typedef int AIACTIONFN(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char **params, int nparams, int init, float dt);

struct AISCRIPTCONDITIONDEF_s {
    char *name;
    AICONDITIONFN *fn;
    AICONDITIONINITFN *init;
};

struct AISCRIPTACTIONDEF_s {
    char *name;
    AIACTIONFN *fn;
};

extern NULISTHDR global_aiscripts;
extern GAMEPARAMTOFLOAT *GameParamToFloatFn;
extern AIBIGJUMPTODESTINATION *AIBigJumpToDestinationFn;
extern SCRIPTPROCESSFIRSTTIMEACTION *ScriptProcessFirstTimeActionFn;
extern AIACTIONPARSESPEED *AIActionParseSpeedFn;
extern GETNAMEDAPIOBJECT *GetNamedAPIObjectFn;
extern float ai_moveradius;
extern int ai_usepackfile;
extern GETVIEWRANGEFN *GetViewRangeFn;
extern GETHEARDISTANCEFN *GetHearDistanceFn;
extern GETMAXVIEWHEIGHTFN *GetMaxViewHeightFn;
extern GETMINVIEWHEIGHTFN *GetMinViewHeightFn;
void RegisterAIScriptActions(AIACTIONDEF *def);
void RegisterAIScriptConditions(AICONDITIONDEF *def);
void *Condition_TriggerAreaInit(AISYS *aisys, char *arg); /* also the game's NumInArea initializer */
AISCRIPT *AIScriptFind(AISYS *aisys, char *name, int can_use_default, int look_on_level_list, int look_on_global_list);
void AIScriptInitConditions(AISYS *aisys);
void AIScriptProcessorInit(AISYS *aisys, AIPACKET *ai, AISCRIPTPROCESS *processor, AICREATURE *aicreat, char *scriptname, char *startstatename, int can_use_default_script, AISCRIPT *aiscript, AISTATE *startstate);
void AIScriptLoadAll(char *path, VARIPTR *endbuff, VARIPTR *buff, AISYS *aisys);
int AIScriptSetBaseScriptStateByName(AISCRIPTPROCESS *processor, char *name);
float AIParamToFloat(AISCRIPTPROCESS *processor, char *param);
float AIParamToFloatEx(AIPACKET *ai, AISCRIPTPROCESS *processor, char *param);
void FollowAPIObject(APIOBJECT *apiobj, APIOBJECT *tgtobj, unsigned char flags, float goalrange);
AISTATE *AIStateFind(char *name, AISCRIPT *aiscript);
void AIScriptLoadAllPakFile(void *pakfile, char *path, VARIPTR *buff, VARIPTR *endbuff, AISYS *aisys);
int AIScriptSetStateByName(AISCRIPTPROCESS *processor, char *name);
void AIScriptSetState(AISCRIPTPROCESS *processor, AISTATE *aistate);
void AIScriptProcess(AISYS *aisys, APIOBJECT *apiobj, AIPACKET *ai, AISCRIPTPROCESS *processor, float dt);

#endif
