#ifndef GAMEAI_H
#define GAMEAI_H

/* game/gameai.cpp (PS2: Bionicle.ps2/gameai.cpp): the game's AI object (global GameAI,
 * 0x64dc80) and its locator groups. Only what other game files touch is declared so far. */
struct AISYS_s;
struct AIPATHCNXCONTROLSYS_s;
struct AIMESSAGESYS_s;
struct Creature;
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
    void AssignLocator(AISYS_s *aisys, Creature *cr, float min_range, float max_range, int player_range, float off_screen_radius, int los_check, int nofallback);
    void AssignRandomLocator(AISYS_s *aisys, Creature *cr, float min_range, float max_range, int player_range, float off_screen_radius, int los_check);
};

struct AiLocatorGroupSys {
    /* 0x0000 */ AiLocatorGroup groups[16];
    /* 0x3780 */ int ngroups;
    void AddLocatorGroup(AISYS_s *aisys, char *Name, int always_create);
    AiLocatorGroup *GetLocatorGroup(char *Name);
    void ReleaseLocator(Creature *cr);
};

typedef char AiLocatorGroupCheck[sizeof(AiLocatorGroup) == 0x378 ? 1 : -1];
typedef char AiLocatorGroupSysCheck[sizeof(AiLocatorGroupSys) == 0x3784 ? 1 : -1];

struct GameAI {
    char pad_000[0x10];
    /* 0x10 */ AISYS_s *aisys;
    /* 0x14 */ AiLocatorGroupSys *LocatorGroups;
    char pad_018[0x1560 - 0x18];
    /* 0x1560 */ struct AIPATHCNXCONTROLSYS_s *aipathcnxcontrolsys;
    /* 0x1564 */ struct AIMESSAGESYS_s *aimessagesys;
    /* 0x1568 */ BIOSPLINE **AiSplines;
    /* 0x156c */ int NumAiSplines;

    int RemapCreatureId(int Id);
    void AssignSplinePath(Creature *cr, char *name, float range);
    int GetAllSplinePaths(char *name, BIOSPLINE **ppSplines, int maxsplines);
};

typedef char GameAICheck[(int)&((GameAI *)0)->aipathcnxcontrolsys == 0x1560 ? 1 : -1];

/* game/gameai.cpp: the path connection controllers (0x43aeb0, 0x43b170). */
struct AIPATHCNXCONTROLLER_s;
struct AIPATH_s;
AIPATHCNXCONTROLLER_s *AIPathCnxControllerCreate(AIPATHCNXCONTROLSYS_s *sys, AISYS_s *aisys, AIPATH_s *path, char *fromnode, char *tonode, char *objname, char *cutscenename);
void AIPathCnxControllerSetOnRange(AIPATHCNXCONTROLLER_s *controller, int from, int to);

#endif
