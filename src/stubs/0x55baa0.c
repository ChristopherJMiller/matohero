#include "ai/aisys/aisys.h"

/* The original's 0x55baa0 is `mov eax, 1; ret`: the linker's shared copy of every `return 1` function (it is
 * also a default in vtables across the game). The "Print" (0x600e5c) and "OverrideAnimation" (0x608774)
 * action entries both point at it, so the action finishes at once: a 0 here would hold AIScriptProcess on the
 * action every frame. Kept a stub, since folding leaves the address's owner unclear. */
// STUB: BIONICLE 0x55baa0
int Action_OverrideAnimation(AISYS *aisys, AISCRIPTPROCESS *processor, AIPACKET *ai, char **params, int nparams, int init, float dt) {
    return 1;
}
