#include "scenemgr.h"

/* The rigid bodies' editor class (PS2: gameapi/DynoSDK/Editor/DynoEditor.cpp). The pool the
 * scene manager keeps (TheBodyPool, scenemgr.h) is the editor's RigidHelper: this is its
 * ClearAll (pc-names.csv has it as SetDynoScene). */

/* Forgets the list of bodies. */
// FUNCTION: BIONICLE 0x59ea90
void RigidBodyPool::Clear() {
    Head = NULL;
    Tail = NULL;
}
