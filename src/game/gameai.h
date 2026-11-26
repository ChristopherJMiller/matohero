#ifndef GAMEAI_H
#define GAMEAI_H

/* game/gameai.cpp (PS2: Bionicle.ps2/gameai.cpp): the game's AI object (global GameAI,
 * 0x64dc80) and its locator groups. Only what other game files touch is declared so far. */
struct AISYS_s;
struct Creature;
struct BIOSPLINE;
struct AiLocatorGroup;
struct AiLocatorGroup {
    /* Partial: the members the AI actions call (gameai.cpp will give it its data). */
    void AssignLocator(AISYS_s *aisys, Creature *cr, float min_range, float max_range, int player_range, float off_screen_radius, int los_check, int nofallback);
    void AssignRandomLocator(AISYS_s *aisys, Creature *cr, float min_range, float max_range, int player_range, float off_screen_radius, int los_check);
};

struct AiLocatorGroupSys {
    void AddLocatorGroup(AISYS_s *aisys, char *Name, int always_create);
    AiLocatorGroup *GetLocatorGroup(char *Name);
    void ReleaseLocator(Creature *cr);
};

struct GameAI {
    char pad_000[0x10];
    /* 0x10 */ AISYS_s *aisys;
    /* 0x14 */ AiLocatorGroupSys *LocatorGroups;

    void AssignSplinePath(Creature *cr, char *name, float range);
    int GetAllSplinePaths(char *name, BIOSPLINE **ppSplines, int maxsplines);
};

#endif
