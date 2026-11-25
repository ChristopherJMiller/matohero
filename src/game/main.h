#ifndef MAIN_H
#define MAIN_H

/* game/main.cpp: the game's main loop and start-up (PS2: Bionicle.ps2/main.cpp; PC
 * 0x486240-0x489be0). */

struct NUPAD_;

#include "nutypes.h"

void InitLevelObj(VARIPTR *Ptr, VARIPTR End);
void ProcessInputs();
void SummonPauseMenu();

#endif
