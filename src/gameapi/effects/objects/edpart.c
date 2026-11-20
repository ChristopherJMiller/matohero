#include "part.h"
#include "debris.h"
#include "numtx.h"
#include "nucamera.h"
#include "nuspecial.h"
#include "nustring.h"
#include "nuthread.h"
#include "folded.h"
#include "edtools/edcam.h"
#include "gamelib/edptl.h"

/* The part (moving 3D object) effects editor (gameapi/effects/objects/edpart.c on the PS2;
 * names are the PS2's). Only the page and entry helpers so far. */

/* Where the editor was entered from. */
// GLOBAL: BIONICLE 0x6c7fb0
static NUVEC edpart_entry_position;

// GLOBAL: BIONICLE 0x35521e8
int edpart_first_time_this_level;

// GLOBAL: BIONICLE 0x35521ec
int edpart_curr;

/* The index of the special called `name` in the scene (9999 for "NULL instance", -1 when not
 * found). */
// FUNCTION: BIONICLE 0x50a050
int edpartLookupObjectInScene(char *name, NUGSCN *scene) {
    int i;
    int n;
    NUHSPECIAL spec;
    char *specname;

    if (name[0] == '\0') {
        return -1;
    }
    // STRING: BIONICLE 0x609148
    if (NuStrNCmp(name, "NULL instance", 16) == 0) {
        return 9999;
    }
    if (scene == NULL) {
        return -1;
    }
    n = NuGScnNumSpecials(scene);
    for (i = 0; i < n; i++) {
        NuGScnGetSpecial(&spec, scene, i);
        if (NuSpecialExistsFn(&spec) != 0) {
            specname = NuSpecialGetName(&spec);
            if (NuStrNCmp(name, specname, 16) == 0) {
                return i;
            }
        }
    }
    return -1;
}

/* Switches a page on: its emitters start again. */
// FUNCTION: BIONICLE 0x50aab0
void edpartStartPage(char pageid) {
    int i;

    for (i = 0; i < MAX_PART_EMITS; i++) {
        if (part_emits[i].type != -1 && part_emits[i].pageid == pageid) {
            part_emits[i].camdist = 9999.9f;
        }
    }
    part_page_on[pageid] = 1;
}

/* Switches a page off (name ours). */
// FUNCTION: BIONICLE 0x50aaf0
void edpartStopPage(char pageid) {
    part_page_on[pageid] = 0;
}

/* Removes a page's types and emitters. */
// FUNCTION: BIONICLE 0x50ab10
void edpartClearPage(char pageid) {
    int i;

    (*NuThreadDisableThreadSwap)();
    NuEmptyFolded();
    if (part_page_on[pageid] != 0) {
        part_page_on[pageid] = 0;
    }
    for (i = 0; i < MAX_PART_TYPES; i++) {
        if (part_types[i].pageid == pageid && part_types[i].id[0] != '\0') {
            part_types[i].id[0] = '\0';
            part_types[i].object[0] = -1;
            part_types_used--;
        }
    }
    for (i = 0; i < MAX_PART_EMITS; i++) {
        if (part_emits[i].pageid == pageid && part_emits[i].type != -1) {
            part_emits[i].type = -1;
            part_emits_used--;
        }
    }
    NuEmptyFolded();
    (*NuThreadEnableThreadSwap)();
    part_page_used[pageid] = 0;
}

/* Entering the editor: remembers where the game's character is (else the camera) and points
 * the camera there. */
// FUNCTION: BIONICLE 0x50cbf0
static void edpartEnter(void) {
    NUVEC zero;

    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    if (edmainQueryLocVec() != NULL) {
        edpart_entry_position = *edmainQueryLocVec();
    } else {
        edpart_entry_position = *(NUVEC *)&global_camera.mtx._30;
    }
    if (edpart_first_time_this_level != 0) {
        if (edmainQueryLocVec() != NULL) {
            edcamSetPosAng(edmainQueryLocVec(), 0, 0);
        } else {
            edcamSetPosAng(&zero, 0, 0);
        }
        edpart_first_time_this_level = 0;
    }
    edpart_curr = -1;
}
