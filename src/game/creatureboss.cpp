/* game/creatureboss.cpp (PC 0x412230): what the boss files of creature.cpp's tail share. */

#include "creatureboss.h"

// FUNCTION: BIONICLE 0x412230
void BossDamageMessage() {
    float count;

    // STRING: BIONICLE 0x5c8768
    count = GetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossDamage", NULL);
    count++;
    SetAIMessage(GAMEAI_MSGSYS(DAT_0064dc80), "BossDamage", count, NULL);
}
