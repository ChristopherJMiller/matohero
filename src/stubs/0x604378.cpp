#include "lev.h"

/* The handlers (game/lev.cpp). */
void xContextMoveAllowAbilityTarget(NUFPAR *Fp);
void xContextMoveAllowCheckpoint(NUFPAR *Fp);
void xContextMoveBack(NUFPAR *Fp);
void xContextMoveBounds(NUFPAR *Fp);
void xContextMoveCentre(NUFPAR *Fp);
void xContextMoveClosed(NUFPAR *Fp);
void xContextMoveEdge(NUFPAR *Fp);
void xContextMoveFront(NUFPAR *Fp);
void xContextMoveInactive(NUFPAR *Fp);
void xContextMoveInterest(NUFPAR *Fp);
void xContextMovePoint(NUFPAR *Fp);
void xContextMoveSetMessage(NUFPAR *Fp);
void xContextMoveTarget(NUFPAR *Fp);
void xContextMoveTargetShootable(NUFPAR *Fp);
void xContextMoveTargetWidth(NUFPAR *Fp);
void xContextMoveWaitEndMessage(NUFPAR *Fp);
void xContextMoveWaitStartMessage(NUFPAR *Fp);
void xEndContextMove(NUFPAR *Fp);

// GLOBAL: BIONICLE 0x604378
NUFPCOMJMP cfgtab_ContextMovement[19] = {
    {"END", xEndContextMove},
    {"Bounds", xContextMoveBounds},
    {"Point", xContextMovePoint},
    {"Interest", xContextMoveInterest},
    {"Front", xContextMoveFront},
    {"Back", xContextMoveBack},
    {"Centre", xContextMoveCentre},
    {"Target", xContextMoveTarget},
    {"TargetShootable", xContextMoveTargetShootable},
    {"Edge", xContextMoveEdge},
    {"Inactive", xContextMoveInactive},
    {"SetMessage", xContextMoveSetMessage},
    {"WaitStartMessage", xContextMoveWaitStartMessage},
    {"WaitEndMessage", xContextMoveWaitEndMessage},
    {"Closed", xContextMoveClosed},
    {"AllowCheckpoint", xContextMoveAllowCheckpoint},
    {"AllowAbilityTarget", xContextMoveAllowAbilityTarget},
    {"TargetWidth", xContextMoveTargetWidth},
    {0, 0},
};
