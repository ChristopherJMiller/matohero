#include "lev.h"

/* The handlers (game/lev.cpp). */
void xEndShootableExtra(NUFPAR *Fp);
void xShootableExtraRespawnGoldPuzzle(NUFPAR *Fp);

// GLOBAL: BIONICLE 0x604450
NUFPCOMJMP cfgtab_ShootableExtra[3] = {
    {"END", xEndShootableExtra},
    {"RESPAWNGOLDPUZZLE", xShootableExtraRespawnGoldPuzzle},
    {0, 0},
};
