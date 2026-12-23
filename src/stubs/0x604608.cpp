#include "lev.h"

/* The handlers (game/lev.cpp). */
void xEndForceField(NUFPAR *Fp);
void xForceFieldDeactivateTriggerName_(NUFPAR *Fp);
void xForceFieldDeactiveTime(NUFPAR *Fp);
void xForceFieldDrawObjName_(NUFPAR *Fp);
void xForceFieldMessageName_(NUFPAR *Fp);
void xForceFieldReactivateReset(NUFPAR *Fp);

// GLOBAL: BIONICLE 0x604608
NUFPCOMJMP cfgtab_ForceField[7] = {
    {"END", xEndForceField},
    {"OBJ", xForceFieldDrawObjName_},
    {"DEACTIVETIME", xForceFieldDeactiveTime},
    {"DEACTIVETRIGGER", xForceFieldDeactivateTriggerName_},
    {"REACTIVATERESET", xForceFieldReactivateReset},
    {"DEACTIVEMESSAGE", xForceFieldMessageName_},
    {0, 0},
};
