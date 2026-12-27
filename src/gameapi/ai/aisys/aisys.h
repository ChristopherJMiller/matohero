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

/* The AI object, its packet and processor, the path info (also the port's Creature and GameAI). */
#include "aiobj.h"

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
