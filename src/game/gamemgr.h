#ifndef GAMEMGR_H
#define GAMEMGR_H

#include "things.h"

/* game/GameMgr.cpp (PS2: Bionicle.ps2/GameMgr.cpp): the game manager (TT_GAMEMANAGER), a
 * Thing with no members of its own. Only the constructor is declared so far. */
struct GameManager : Thing {
    GameManager(VARIPTR *Buffer, VARIPTR *BufferEnd);
};

typedef char check_GameManager_size[sizeof(GameManager) == 0x8 ? 1 : -1];

#endif
