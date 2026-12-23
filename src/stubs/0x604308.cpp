#include "lev.h"

/* The handlers (game/lev.cpp). */
void xAbilityGeneric(NUFPAR *Fp);
void xAbilityJump(NUFPAR *Fp);
void xContextCamera(NUFPAR *Fp);
void xContextMove(NUFPAR *Fp);
void xEndLevelControl(NUFPAR *Fp);
void xForceField(NUFPAR *Fp);
void xPuzzle(NUFPAR *Fp);
void xShootable(NUFPAR *Fp);
void xShootableAmend(NUFPAR *Fp);
void xShootableExtra(NUFPAR *Fp);

// GLOBAL: BIONICLE 0x604308
NUFPCOMJMP cfgtab_LevelControl[14] = {
    {"ENDCONTROL", xEndLevelControl},
    {"CONTEXTMOVE", xContextMove},
    {"CONTEXTCAMERA", xContextCamera},
    {"SHOOTABLEEXTRA", xShootableExtra},
    {"SHOOTABLE", xShootable},
    {"SHOOTABLEAMEND", xShootableAmend},
    {"FORCEFIELD", xForceField},
    {"PUZZLE", xPuzzle},
    {"ABILITYJUMP", xAbilityJump},
    {"ABILITYCLIMB", xAbilityGeneric},
    {"ABILITYFIREWALK", xAbilityGeneric},
    {"ABILITYWATERWALK", xAbilityGeneric},
    {"TRIGGERAREA", xAbilityGeneric},
    {0, 0},
};
