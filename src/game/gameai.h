#ifndef GAMEAI_H
#define GAMEAI_H

#include "things.h"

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
    /* 0x1c */ char processors[8][0xb0]; /* AISCRIPTPROCESS */
    char pad_59c[4];
    /* 0x5a0 */ char ai[8][0x1f8]; /* AIPACKET */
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

typedef char GameAISizeCheck[BH_LAYOUT32(sizeof(GameAI) == 0x1570) ? 1 : -1];
typedef char GameAICheck[BH_LAYOUT32((int)&((GameAI *)0)->aipathcnxcontrolsys == 0x1560) ? 1 : -1];

/* game/gameai.cpp: the path connection controllers (0x43aeb0, 0x43b170). */
struct AIPATHCNXCONTROLLER_s;
struct AIPATH_s;
AIPATHCNXCONTROLLER_s *AIPathCnxControllerCreate(AIPATHCNXCONTROLSYS_s *sys, AISYS_s *aisys, AIPATH_s *path, char *fromnode, char *tonode, char *objname, char *cutscenename);
void AIPathCnxControllerSetOnRange(AIPATHCNXCONTROLLER_s *controller, int from, int to);
void AIPathCnxControlSysReset(AIPATHCNXCONTROLSYS_s *sys);
void AIPathCnxControlSysUpdate(AIPATHCNXCONTROLSYS_s *sys);
AIPATHCNXCONTROLSYS_s *AIPathCnxControlSysCreate(VARIPTR *buff, VARIPTR *endbuff, int ncontrollers);

#endif
