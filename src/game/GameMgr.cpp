#include "gamemgr.h"
#include "gamesys.h"
#include "profile.h"

/* game/GameMgr.cpp (PC 0x44b020-0x44b390; PS2: Bionicle.ps2/GameMgr.cpp): the game manager Thing,
 * which keeps the table of unlocked levels. */

// GLOBAL: BIONICLE 0x64dd20
GameManager *TheGameManager;

// FUNCTION: BIONICLE 0x44b020
GameManager::~GameManager() {
    if (TheGameManager == this) {
        TheGameManager = NULL;
    }
}

/* The level of a set (the PS2's inline): its slot in the available levels, or -1. */
// FUNCTION: BIONICLE 0x44b040
int GameManager::FindLevelSlot(int Set, int TypeSlot) {
    LEVELSAVAIL *la = Game.LevelsAvailable;
    LEVELSET *MySet = &la->LevelSet[Set];
    int End;
    int i;

    if (Set >= la->NumLevelSets - 1) {
        End = la->NumLevelsAvail;
    } else {
        End = la->LevelSet[Set + 1].Indx;
    }
    for (i = MySet->Indx; i < End; i++) {
        if (la->LevelSetSlot[i] == Set && la->LevelTypeSlot[i] == TypeSlot) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x44b0a0
void GameManager::UnlockLevel(int Set, int TypeSlot) {
    int LevelIdx = FindLevelSlot(Set, TypeSlot);

    if (LevelIdx != -1) {
        Game.LevelsAvailable->Unlocked[LevelIdx] = 1;
    }
}

// FUNCTION: BIONICLE 0x44b0d0
LEVELSET *GameManager::FindLevelSetByIndex(int LevelIdx) {
    int i;
    LEVELSET *MySet;

    if (LevelIdx < Game.LevelsAvailable->NumLevelsAvail) {
        for (i = 0; i < 30; i++) {
            MySet = &Game.LevelsAvailable->LevelSet[i];
            if (MySet->Indx <= LevelIdx && MySet->Indx + MySet->NumLevels > LevelIdx) {
                return MySet;
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x44b120
void GameManager::ExitLevel(leveldata_s *Lev, int Completed) {
    LEVELSET *MySet;
    int LevelIdx;
    int Done;
    int i;

    if (Completed != 0) {
        MySet = FindLevelSetByIndex(Game.LevelsAvailable->CurrentLevelSlot);
        if (MySet->LevType == 1) {
            LevelIdx = FindLevelSlot(3, 0);
            if (LevelIdx != -1) {
                Game.LevelsAvailable->Unlocked[LevelIdx] = 1;
            }
        }
        if (MySet->LevType == 3 && Game.LevelsAvailable->LevelTypeSlot[Game.LevelsAvailable->CurrentLevelSlot] == 0) {
            LevelIdx = FindLevelSlot(7, 0);
            if (LevelIdx != -1) {
                Game.LevelsAvailable->Unlocked[LevelIdx] = 1;
            }
            LevelIdx = FindLevelSlot(4, 0);
            if (LevelIdx != -1) {
                Game.LevelsAvailable->Unlocked[LevelIdx] = 1;
            }
            LevelIdx = FindLevelSlot(6, 0);
            if (LevelIdx != -1) {
                Game.LevelsAvailable->Unlocked[LevelIdx] = 1;
            }
            LevelIdx = FindLevelSlot(5, 0);
            if (LevelIdx != -1) {
                Game.LevelsAvailable->Unlocked[LevelIdx] = 1;
            }
            LevelIdx = FindLevelSlot(8, 0);
            if (LevelIdx != -1) {
                Game.LevelsAvailable->Unlocked[LevelIdx] = 1;
            }
        }
        if (MySet->LevType >= 3 && MySet->LevType <= 8 &&
            Game.LevelsAvailable->LevelTypeSlot[Game.LevelsAvailable->CurrentLevelSlot] < MySet->NumLevels - 1) {
            UnlockLevel(Game.LevelsAvailable->LevelSetSlot[Game.LevelsAvailable->CurrentLevelSlot],
                        Game.LevelsAvailable->LevelTypeSlot[Game.LevelsAvailable->CurrentLevelSlot] + 1);
        }
        LevelIdx = FindLevelSlot(9, 0);
        if (LevelIdx != -1 && Game.LevelsAvailable->Unlocked[LevelIdx] != 0) {
            Done = 1;
            for (i = 3; i <= 8; i++) {
                LevelIdx = FindLevelSlot(i, Game.LevelsAvailable->LevelSet[i].NumLevels - 1);
                if (LevelIdx == -1 || Game.LevelsAvailable->Unlocked[LevelIdx] == 0) {
                    Done = 0;
                }
            }
            if (Done != 0) {
                LevelIdx = FindLevelSlot(9, 0);
                if (LevelIdx != -1) {
                    Game.LevelsAvailable->Unlocked[LevelIdx] = 1;
                }
            }
        }
    }
    Game.PadIdleTimer = 0.0f;
}

// FUNCTION: BIONICLE 0x44b2e0
void GameManager::ResetGame() {
    int i;

    for (i = 0; i < Game.LevelsAvailable->NumLevelsAvail; i++) {
        Game.LevelsAvailable->Unlocked[i] = Game.LevelsAvailable->InitUnlocked[i];
    }
}

// FUNCTION: BIONICLE 0x44b320
GameManager::GameManager(VARIPTR *Buffer, VARIPTR *BufferEnd) {
    Type = TT_GAMEMANAGER;
    TheGameManager = this;
    TheProfile.NewGame();
}
