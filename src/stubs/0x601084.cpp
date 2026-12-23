#include "gamesys.h"
#include "gui/guimaker/guimaker.h"

struct PARAMENTRY {
    char *name;
    float *ptr;
};
// GLOBAL: BIONICLE 0x601084
PARAMENTRY GameParamTable[4] = {
    {"BurnoutIntensity", &Game.BurnoutIntensity},
    {"BurnoutThreshold", &Game.BurnoutThreshold},
    {"CameraShake", &Game.CameraShake},
    {0, 0},
};
