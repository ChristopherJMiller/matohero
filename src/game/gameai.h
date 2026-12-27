#ifndef GAMEAI_H
#define GAMEAI_H

#include "things.h"
#ifdef __clang__
#include "ai/aisys/aiobj.h"
#endif

/* game/gameai.cpp (PS2: Bionicle.ps2/gameai.cpp): the game's AI object (global GameAI,
 * 0x64dc80) and its locator groups. Only what other game files touch is declared so far. */
struct AISYS_s;
struct AIAREA_s;
struct AIPATH_s;
struct AIPATHCNXCONTROLSYS_s;
struct AIMESSAGESYS_s;
struct Creature;
struct creaturedata_s;
struct BIOSPLINE;
struct AiLocatorGroup;
struct AILOCATOR_s;
struct AiLocatorGroup {
    /* 0x000 */ char name[16];
    /* 0x010 */ AILOCATOR_s *locators[96];
    /* 0x190 */ Creature *assigned[96];
    /* 0x310 */ char flags[96];
    /* 0x370 */ int nlocators;
    /* 0x374 */ int requires_los;

    /* The members the AI actions call (gameai.cpp will define them). */
    int AddLocator(AILOCATOR_s *locator);
    void AddLocators(AISYS_s *aisys, char *Name);
    void AssignLocator(AISYS_s *aisys, Creature *cr, float min_range, float max_range, int player_range, float off_screen_radius, int los_check, int nofallback);
    void AssignRandomLocator(AISYS_s *aisys, Creature *cr, float min_range, float max_range, int player_range, float off_screen_radius, int los_check);
};

struct AiLocatorGroupSys {
    /* 0x0000 */ AiLocatorGroup groups[16];
    /* 0x3780 */ int ngroups;
    AiLocatorGroup *CreateLocatorGroup(char *Name);
    AiLocatorGroup *FindLocatorGroup(char *Name);
    static int GetLocatorGroupId(char *Name);
    AiLocatorGroup *GetLocatorGroup(int id);
    void Reset(AISYS_s *aisys);
    void AddLocatorGroup(AISYS_s *aisys, char *Name, int always_create);
    AiLocatorGroup *GetLocatorGroup(char *Name);
    void ReleaseLocator(Creature *cr);
};

typedef char AiLocatorGroupCheck[BH_LAYOUT32(sizeof(AiLocatorGroup) == 0x378) ? 1 : -1];
typedef char AiLocatorGroupSysCheck[BH_LAYOUT32(sizeof(AiLocatorGroupSys) == 0x3784) ? 1 : -1];

// VTABLE: BIONICLE 0x5cb220
struct GameAI : Thing {
    /* 0x08:0 */ unsigned int m_UseTeams : 1;
    /* 0x0c */ int no_ai;
    /* 0x10 */ AISYS_s *aisys;
    /* 0x14 */ AiLocatorGroupSys *LocatorGroups;
    /* 0x18 */ int nprocessors;
#ifdef __clang__
    /* The types themselves in the port builds (docs/64bit.md 5, step 8); cl's char arrays fit i686 only. */
    /* 0x1c */ AISCRIPTPROCESS processors[8];
    /* 0x5a0 */ AIPACKET ai[8];
#else
    /* 0x1c */ char processors[8][0xb0]; /* AISCRIPTPROCESS */
    char pad_59c[4];
    /* 0x5a0 */ char ai[8][0x1f8]; /* AIPACKET */
#endif
    /* 0x1560 */ AIPATHCNXCONTROLSYS_s *aipathcnxcontrolsys;
    /* 0x1564 */ AIMESSAGESYS_s *aimessagesys;
    /* 0x1568 */ BIOSPLINE **AiSplines;
    /* 0x156c */ int NumAiSplines;

    GameAI();
    virtual ~GameAI();
    virtual void LoadLevelData(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void BeginLevel(leveldata_s *Lev, VARIPTR *Pntr, VARIPTR *End);
    virtual void ExitLevel(leveldata_s *Lev, int Completed);
    virtual void Process(gamepad_s *GamePad, NUPAD **Pad);
    virtual void Reset();
    virtual void Display();
    void GameAISysInit();
    void GameAISysReset(AISYS_s *aisys);
    void GameAISysStartFrame(AISYS_s *aisys);
    void InitSplinePaths(VARIPTR *MemPtr, VARIPTR *MemEnd);
    void CheckAIArea(AIAREA_s *area, int justplayer);
    int RemapCreatureId(int Id);
    int AssignSplinePath(Creature *cr, char *name, float range);
    creaturedata_s *FindAIByName(char *name);
    void FindDamageAreas();
    int GetAllSplinePaths(char *name, BIOSPLINE **ppSplines, int maxsplines);
};

/* The terrain (PS2: TERRSET; DAT_006c89f4, a char * set by the terrain code, not yet in the source) and its moving
 * platforms (TERRPLATTYPE, 0x6c bytes on i686), which an APIOBJECT's platform indexes: the special's instance of a
 * platform. The PS2's types in the port builds, as far as the platforms (orig/ps2proto); cl's offsets under cl. */
#ifdef __clang__
struct TERRPLATTYPE_s {
    /* 0x00 */ NUMTX oldmtx;
    /* 0x40 */ NUMTX *curmtx;
    /* 0x44 */ NUMTX *invmtx;
    /* 0x48 */ short terrno;
    /* 0x4a */ short instance;
    /* 0x4c */ unsigned int status; /* PLATATTRIB: bit fields */
    /* 0x50 */ short hitcnt;
    /* 0x52 */ short pad;
    /* 0x54 */ float plrgrav;
    /* 0x58 */ float ypos;
    /* 0x5c */ float yvel;
    /* 0x60 */ float tension;
    /* 0x64 */ float damp;
    /* 0x68 */ void *flgptr; /* NUINSTFLAGS * */
};
struct TERRSET_s {
    /* 0x00 */ void *terr; /* terrsitu * */
    /* 0x04 */ short terrprelist[48];
    /* 0x64 */ int terrprecnt;
    /* 0x68 */ TERRPLATTYPE_s *platdata;
};
typedef char TerrPlatCheck_size[BH_LAYOUT32(sizeof(TERRPLATTYPE_s) == 0x6c) ? 1 : -1];
typedef char TerrPlatCheck_instance[BH_LAYOUT32(__builtin_offsetof(TERRPLATTYPE_s, instance) == 0x4a) ? 1 : -1];
typedef char TerrSetCheck_platdata[BH_LAYOUT32(__builtin_offsetof(TERRSET_s, platdata) == 0x68) ? 1 : -1];
#define TERR_PLAT_INSTANCE(terr, ix) (((TERRSET_s *)(terr))->platdata[ix].instance)
#else
#define TERR_PLAT_INSTANCE(terr, ix) (*(short *)(*(char **)((terr) + 0x68) + (ix) * 0x6c + 0x4a))
#endif

typedef char GameAISizeCheck[BH_LAYOUT32(sizeof(GameAI) == 0x1570) ? 1 : -1];
typedef char GameAICheck[BH_LAYOUT32((int)&((GameAI *)0)->aipathcnxcontrolsys == 0x1560) ? 1 : -1];
#ifdef __clang__
typedef char GameAICheck_ai[BH_LAYOUT32((int)&((GameAI *)0)->ai == 0x5a0) ? 1 : -1];
typedef char GameAICheck_aisys[BH_LAYOUT32((int)&((GameAI *)0)->aisys == 0x10) ? 1 : -1];
typedef char GameAICheck_aimessagesys[BH_LAYOUT32((int)&((GameAI *)0)->aimessagesys == 0x1564) ? 1 : -1];
#endif

/* game/gameai.cpp: the path connection controllers (0x43aeb0, 0x43b170). */
struct AIPATHCNXCONTROLLER_s;
struct AIPATH_s;
AIPATHCNXCONTROLLER_s *AIPathCnxControllerCreate(AIPATHCNXCONTROLSYS_s *sys, AISYS_s *aisys, AIPATH_s *path, char *fromnode, char *tonode, char *objname, char *cutscenename);
void AIPathCnxControllerSetOnRange(AIPATHCNXCONTROLLER_s *controller, int from, int to);
void AIPathCnxControlSysReset(AIPATHCNXCONTROLSYS_s *sys);
void AIPathCnxControlSysUpdate(AIPATHCNXCONTROLSYS_s *sys);
AIPATHCNXCONTROLSYS_s *AIPathCnxControlSysCreate(VARIPTR *buff, VARIPTR *endbuff, int ncontrollers);

#endif
