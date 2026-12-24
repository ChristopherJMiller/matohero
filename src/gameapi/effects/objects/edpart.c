#include "part.h"
#include "debris.h"
#include "numtx.h"
#include "nucamera.h"
#include "nuspecial.h"
#include "nustring.h"
#include "nuthread.h"
#include "folded.h"
#include "edtools/edcam.h"
#include "numtl.h"
#include "gamelib/edptl.h"
#include "gamelib/edbits.h"
#include "gamelib/audio.h"
#include "edtools/edfile.h"
#include "edtools/edui.h"
#include <stdio.h>
#include "nufloat.h"
#include "nurndr.h"
#include "nuqfnt.h"
#include "nuvec.h"
#include <string.h>

/* The part (moving 3D object) effects editor (gameapi/effects/objects/edpart.c on the PS2;
 * names are the PS2's). The editor's menus, page loading and saving, cursor input and
 * registration, and the cursor's drawing. */

/* The editor's state (PS2 names where known; the emitters are part_emits, which the editor
 * runs over 512 entries, as its debris-editor ancestor did). */
#define EDPART_MAX_INSTANCES 512

void edpartDrawCursor(void);

// GLOBAL: BIONICLE 0x6c7fcc
int edpart_instances_used;

// GLOBAL: BIONICLE 0x6c7fd8
int edpart_copy_source_count;

// GLOBAL: BIONICLE 0x35521c0
int edpart_copy_source[8];

// GLOBAL: BIONICLE 0x35521a0
NUVEC edpart_copy_source_vec;

// GLOBAL: BIONICLE 0x3552180
NUVEC edpart_cam_pos;

// GLOBAL: BIONICLE 0x6c8084
int edpart_emitrotz;

// GLOBAL: BIONICLE 0x6c8088
int edpart_emitroty;

// GLOBAL: BIONICLE 0x6c808c
int edpart_emitrotx;

// GLOBAL: BIONICLE 0x6c7fdc
int edpart_num_orphans;

// GLOBAL: BIONICLE 0x6c7ff0
int edpart_readout;

// GLOBAL: BIONICLE 0x6c80a4
int edpart_copyrotz;

// GLOBAL: BIONICLE 0x6c80a8
int edpart_copyroty;

// GLOBAL: BIONICLE 0x609120
float edpart_copy_size = 0.2f;

// GLOBAL: BIONICLE 0x60911c
int edpart_create_type = -1;

// GLOBAL: BIONICLE 0x609140
static int edpart_superscale = 1;

// GLOBAL: BIONICLE 0x6c7fc0
PART_EMITDESC *edpart_nearest_emit;

// GLOBAL: BIONICLE 0x6c7fc4
PART_TYPEDESC *edpart_nearest_type;

// GLOBAL: BIONICLE 0x6c7fc8
char edpart_effect_list;

// GLOBAL: BIONICLE 0x6c7fd0
int edpart_copy_mode;

// GLOBAL: BIONICLE 0x6c7fd4
int edpart_copy_enclosed;

// GLOBAL: BIONICLE 0x6c7ff4
EDUIMENU *edpart_active_menu;

// GLOBAL: BIONICLE 0x6c7ffc
EDUIMENU *edpart_type_menu;

// GLOBAL: BIONICLE 0x6c8000
EDUIMENU *edpart_generaltype_menu;

// GLOBAL: BIONICLE 0x6c8004
EDUIMENU *edpart_leveltype_menu;

// GLOBAL: BIONICLE 0x6c8048
EDUIMENU *edpart_tint_menu;

// GLOBAL: BIONICLE 0x6c804c
EDUIMENU *edpart_switch_menu;

// GLOBAL: BIONICLE 0x6c8050
EDUIMENU *edpart_switchtype_menu;

// GLOBAL: BIONICLE 0x3552160
NUMTL *edpart_mtl;

// GLOBAL: BIONICLE 0x3552170
EDUIMENU *edpart_message_menu;

// GLOBAL: BIONICLE 0x35521e4
EDUIMENU *edpart_changename_menu;

// GLOBAL: BIONICLE 0x35521f4
EDUIMENU *edpart_emitrate_menu;

// GLOBAL: BIONICLE 0x355218c
EDUIMENU *edpart_maxlife_menu;

// GLOBAL: BIONICLE 0x60912c
int edpart_which_scene = 1;

// GLOBAL: BIONICLE 0x609130
char edpart_filter_string[16] = "PART";

// GLOBAL: BIONICLE 0x6c7fe8
int edpart_filter;

// GLOBAL: BIONICLE 0x6c800c
EDUIMENU *edpart_worldinstance_menu;

// GLOBAL: BIONICLE 0x6c8010
EDUIMENU *edpart_thingsinstance_menu;

// GLOBAL: BIONICLE 0x6c80fc
static EDUIITEM *edpart_nullobject_highlight; // original: not extern-visible, store scheduled after the listid load (0x507d59-0x507d6d)

// GLOBAL: BIONICLE 0x6c8008
EDUIMENU *edpart_instance_menu;

// GLOBAL: BIONICLE 0x6c801c
EDUIMENU *edpart_instorient_menu;

// GLOBAL: BIONICLE 0x6c8054
EDUIMENU *edpart_sounds_menu;

// GLOBAL: BIONICLE 0x6c8058
EDUIMENU *edpart_soundx_menu;

// GLOBAL: BIONICLE 0x6c805c
EDUIMENU *edpart_soundid_menu;

// GLOBAL: BIONICLE 0x6c8060
EDUIMENU *edpart_soundcontrol_menu;

// GLOBAL: BIONICLE 0x355216c
EDUIMENU *edpart_cutoff_menu;

// GLOBAL: BIONICLE 0x3552204
EDUIMENU *edpart_varemit_menu;

// GLOBAL: BIONICLE 0x3552158
EDUIMENU *edpart_varstart_menu;

// GLOBAL: BIONICLE 0x35521e0
EDUIMENU *edpart_scaleeffect_menu;

// GLOBAL: BIONICLE 0x3552168
EDUIMENU *edpart_emittime_menu;

// GLOBAL: BIONICLE 0x35521f8
EDUIMENU *edpart_emitvel_menu;

// GLOBAL: BIONICLE 0x3552200
EDUIMENU *edpart_grav_menu;

// GLOBAL: BIONICLE 0x6c8018
EDUIMENU *edpart_instanceflags_menu;

// GLOBAL: BIONICLE 0x3552208
EDUIMENU *edpart_data_menu;

// GLOBAL: BIONICLE 0x609118
int edpart_set_part = 5;

// GLOBAL: BIONICLE 0x6c7fbc
int edpart_set_debris;

// GLOBAL: BIONICLE 0x6c7fe0
int edpart_particle_list;

// GLOBAL: BIONICLE 0x6c7fe4
int edpart_part_list;

// GLOBAL: BIONICLE 0x6c7fec
int edpart_dpad_mode;

// GLOBAL: BIONICLE 0x6c7ff8
EDUIMENU *edpart_opt_menu;

// GLOBAL: BIONICLE 0x6c8014
EDUIMENU *edpart_instancesettings_menu;

// GLOBAL: BIONICLE 0x6c8020
EDUIMENU *edpart_emit_menu;

// GLOBAL: BIONICLE 0x6c8024
EDUIMENU *edpart_debrissettings_menu;

// GLOBAL: BIONICLE 0x6c8028
EDUIMENU *edpart_trail1debris_menu;

// GLOBAL: BIONICLE 0x6c802c
EDUIMENU *edpart_trail2debris_menu;

// GLOBAL: BIONICLE 0x6c8030
EDUIMENU *edpart_emitterdebris_menu;

// GLOBAL: BIONICLE 0x6c8034
EDUIMENU *edpart_impactdebris_menu;

// GLOBAL: BIONICLE 0x6c8038
EDUIMENU *edpart_impactpart_menu;

// GLOBAL: BIONICLE 0x6c803c
EDUIMENU *edpart_diedebris_menu;

// GLOBAL: BIONICLE 0x6c8040
EDUIMENU *edpart_debrisindex_menu;

// GLOBAL: BIONICLE 0x6c8044
EDUIMENU *edpart_partindex_menu;

// GLOBAL: BIONICLE 0x6c8090
int edpart_rotz;

// GLOBAL: BIONICLE 0x6c8094
int edpart_roty;

// GLOBAL: BIONICLE 0x6c8098
float edpart_offset;

// GLOBAL: BIONICLE 0x6c809c
int edpart_refrotz;

// GLOBAL: BIONICLE 0x6c80a0
int edpart_refroty;

// GLOBAL: BIONICLE 0x6c80ac
int edpart_count;

// GLOBAL: BIONICLE 0x355215c
NUMTL *edpart_boxmtl;

// GLOBAL: BIONICLE 0x3552164
int edpart_nearest;

// GLOBAL: BIONICLE 0x3552190
int edpart_snap_enabled;

// GLOBAL: BIONICLE 0x35521f0
int edpart_cam_ax;

// GLOBAL: BIONICLE 0x35521fc
int edpart_cam_ay;

/* Where the editor was entered from. */
// GLOBAL: BIONICLE 0x6c7fb0
NUVEC edpart_entry_position;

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

/* Frees an emitter's slot. */
// FUNCTION: BIONICLE 0x504b50
__inline void edpartDestroy(int sel) {
    NuEmptyFolded();
    if (part_emits[sel].type != -1) {
        part_emits[sel].type = -1;
        part_emits_used--;
    }
    NuEmptyFolded();
}

/* Starts a copy of emitter source at pos; the index, or -1. */
// FUNCTION: BIONICLE 0x504b80
int edpartCreateCopy(NUVEC *pos, int source) {
    int ix;

    ix = 0;
    if (edpart_instances_used == EDPART_MAX_INSTANCES) {
        return -1;
    }
    while (part_emits[ix].handle != -1) {
        ix++;
    }
    AddDebrisEffect(&part_emits[ix].handle, part_emits[source].type, pos->x, pos->y, pos->z);
    if (part_emits[ix].handle != -1) {
        part_emits[ix].group_id = part_emits[source].group_id;
        part_emits[ix].pageid = part_emits[source].pageid;
        part_emits[ix].refoff = part_emits[source].refoff;
        part_emits[ix].refbounce = part_emits[source].refbounce;
        part_emits[ix].pos = *pos;
        part_emits[ix].type = part_emits[source].type;
        part_emits[ix].rotz = part_emits[source].rotz;
        part_emits[ix].roty = part_emits[source].roty;
        part_emits[ix].emitrotz = part_emits[source].emitrotz;
        part_emits[ix].emitroty = part_emits[source].emitroty;
        part_emits[ix].offset = part_emits[source].offset;
        part_emits[ix].trigger_type = part_emits[source].trigger_type;
        part_emits[ix].trigger_id = part_emits[source].trigger_id;
        part_emits[ix].trigger_var = part_emits[source].trigger_var;
        strcpy(part_emits[ix].type_name, debtab[part_emits[ix].type]->id);
        DebrisOrientation(part_emits[ix].handle, part_emits[ix].rotz, part_emits[ix].roty);
        DebrisEmitterOrientation(part_emits[ix].handle, part_emits[ix].emitrotz, part_emits[ix].emitroty,
                                 part_emits[ix].emitrotx);
        DebrisStartOffset(part_emits[ix].handle, part_emits[ix].offset);
        DebrisReflectionOrientation(part_emits[ix].handle, part_emits[ix].refrotz, part_emits[ix].refroty,
                                    part_emits[ix].refoff, part_emits[ix].refbounce);
        DebrisSetGroupID(part_emits[ix].handle, part_emits[ix].group_id);
        DebrisSetRoomID(part_emits[ix].handle, part_page_scene[part_emits[ix].pageid]);
        edpart_instances_used++;
        return ix;
    }
    return -1;
}

/* Moves an emitter to pos and gives it the editor's current emitter orientation. */
// FUNCTION: BIONICLE 0x504db0
int edpartPlace(int sel, NUVEC *pos) {
    part_emits[sel].pos = *pos;
    part_emits[sel].emitrotz = edpart_emitrotz;
    part_emits[sel].emitroty = edpart_emitroty;
    part_emits[sel].emitrotx = edpart_emitrotx;
    return sel;
}

/* Picks the emitters within the copy cube around the cursor as copy sources. */
// FUNCTION: BIONICLE 0x504e10
void edpartMultipleCopyCopy(void) {
    int i;
    NUVEC distv;

    edpart_copy_source_count = 0;
    for (i = 0; i < EDPART_MAX_INSTANCES; i++) {
        if (part_emits[i].handle != -1 && part_emits[i].handle != 99999) {
            NuVecSub(&distv, &edpart_cam_pos, &part_emits[i].pos);
            if (NuFabs(distv.x) <= edpart_copy_size && NuFabs(distv.y) <= edpart_copy_size &&
                NuFabs(distv.z) <= edpart_copy_size) {
                edpart_copy_source[edpart_copy_source_count++] = i;
                if (edpart_copy_source_count == 8) {
                    break;
                }
            }
        }
    }
    edpart_copy_source_vec = edpart_cam_pos;
    edpart_copyroty = 0;
}

/* Pastes the copy sources around the cursor, turned by the copy angle. */
// FUNCTION: BIONICLE 0x504f10
void edpartMultipleCopyPaste(void) {
    int i;
    NUVEC offset_vec;
    NUVEC new_pos;
    int newid;

    if (edpart_copy_source_count != 0) {
        for (i = 0; i < edpart_copy_source_count; i++) {
            NuVecSub(&offset_vec, &part_emits[edpart_copy_source[i]].pos, &edpart_copy_source_vec);
            NuVecRotateY(&offset_vec, &offset_vec, edpart_copyroty);
            NuVecAdd(&new_pos, &edpart_cam_pos, &offset_vec);
            newid = edpartCreateCopy(&new_pos, edpart_copy_source[i]);
            if (newid != -1) {
                part_emits[newid].emitroty += edpart_copyroty;
                DebrisEmitterOrientation(part_emits[newid].handle, part_emits[newid].emitrotz,
                                         part_emits[newid].emitroty, part_emits[newid].emitrotx);
            }
        }
    }
}

/* Draws the cursor (axes, arrows, the emitter's direction or the copy cube) and the info box. */
// FUNCTION: BIONICLE 0x504ff0
void edpartDrawCursor(void) {
    NUVTX_TC1 p[2];
    NUVEC orient;
    int cursor_rotz;
    int cursor_roty;

    if (edpart_copy_mode != 0) {
        cursor_rotz = edpart_copyrotz;
        cursor_roty = edpart_copyroty;
    } else {
        cursor_rotz = edpart_rotz;
        cursor_roty = edpart_roty;
    }
    orient.x = 0.5f;
    orient.y = 0.0f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x - orient.x;
    p[0].pnt.y = edpart_cam_pos.y - orient.y;
    p[0].pnt.z = edpart_cam_pos.z - orient.z;
    p[0].diffuse = -1;
    p[1].pnt.x = edpart_cam_pos.x;
    p[1].pnt.y = edpart_cam_pos.y;
    p[1].pnt.z = edpart_cam_pos.z;
    p[1].diffuse = -1;
    NuRndrLine3d(p, edpart_mtl, NULL);
    p[0].pnt.x = edpart_cam_pos.x;
    p[0].pnt.y = edpart_cam_pos.y;
    p[0].pnt.z = edpart_cam_pos.z;
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.0f;
    orient.y = 0.5f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x - orient.x;
    p[0].pnt.y = edpart_cam_pos.y - orient.y;
    p[0].pnt.z = edpart_cam_pos.z - orient.z;
    p[0].diffuse = -1;
    p[1].pnt.x = edpart_cam_pos.x;
    p[1].pnt.y = edpart_cam_pos.y;
    p[1].pnt.z = edpart_cam_pos.z;
    p[1].diffuse = -1;
    NuRndrLine3d(p, edpart_mtl, NULL);
    p[0].pnt.x = edpart_cam_pos.x;
    p[0].pnt.y = edpart_cam_pos.y;
    p[0].pnt.z = edpart_cam_pos.z;
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.0f;
    orient.y = 0.0f;
    orient.z = 0.5f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x - orient.x;
    p[0].pnt.y = edpart_cam_pos.y - orient.y;
    p[0].pnt.z = edpart_cam_pos.z - orient.z;
    p[0].diffuse = -1;
    p[1].pnt.x = edpart_cam_pos.x;
    p[1].pnt.y = edpart_cam_pos.y;
    p[1].pnt.z = edpart_cam_pos.z;
    p[1].diffuse = -1;
    NuRndrLine3d(p, edpart_mtl, NULL);
    p[0].pnt.x = edpart_cam_pos.x;
    p[0].pnt.y = edpart_cam_pos.y;
    p[0].pnt.z = edpart_cam_pos.z;
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.55f;
    orient.y = 0.05f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x + orient.x;
    p[0].pnt.y = edpart_cam_pos.y + orient.y;
    p[0].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    orient.x = 0.6f;
    orient.y = -0.05f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.6f;
    orient.y = 0.05f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x + orient.x;
    p[0].pnt.y = edpart_cam_pos.y + orient.y;
    p[0].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    orient.x = 0.55f;
    orient.y = -0.05f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.0f;
    orient.y = 0.65f;
    orient.z = -0.025f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x + orient.x;
    p[0].pnt.y = edpart_cam_pos.y + orient.y;
    p[0].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    orient.x = 0.0f;
    orient.y = 0.6f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.0f;
    orient.y = 0.65f;
    orient.z = 0.025f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x + orient.x;
    p[0].pnt.y = edpart_cam_pos.y + orient.y;
    p[0].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    orient.x = 0.0f;
    orient.y = 0.6f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.0f;
    orient.y = 0.6f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x + orient.x;
    p[0].pnt.y = edpart_cam_pos.y + orient.y;
    p[0].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    orient.x = 0.0f;
    orient.y = 0.55f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.0f;
    orient.y = 0.05f;
    orient.z = 0.55f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x + orient.x;
    p[0].pnt.y = edpart_cam_pos.y + orient.y;
    p[0].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    orient.x = 0.0f;
    orient.y = 0.05f;
    orient.z = 0.6f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.0f;
    orient.y = 0.05f;
    orient.z = 0.6f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x + orient.x;
    p[0].pnt.y = edpart_cam_pos.y + orient.y;
    p[0].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    orient.x = 0.0f;
    orient.y = -0.05f;
    orient.z = 0.55f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    orient.x = 0.0f;
    orient.y = -0.05f;
    orient.z = 0.55f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[0].pnt.x = edpart_cam_pos.x + orient.x;
    p[0].pnt.y = edpart_cam_pos.y + orient.y;
    p[0].pnt.z = edpart_cam_pos.z + orient.z;
    p[0].diffuse = 0xff00ff00;
    orient.x = 0.0f;
    orient.y = -0.05f;
    orient.z = 0.6f;
    NuVecRotateZ(&orient, &orient, cursor_rotz);
    NuVecRotateY(&orient, &orient, cursor_roty);
    p[1].pnt.x = edpart_cam_pos.x + orient.x;
    p[1].pnt.y = edpart_cam_pos.y + orient.y;
    p[1].pnt.z = edpart_cam_pos.z + orient.z;
    p[1].diffuse = 0xff00ff00;
    NuRndrLine3d(p, edpart_mtl, NULL);
    if (edpart_copy_mode != 0) {
        edbitsDrawCube(edpart_cam_pos.x, edpart_cam_pos.y, edpart_cam_pos.z, edpart_copy_size, edpart_copy_size,
                       edpart_copy_size, 0, 0, 0, 0, 0, -1, edpart_mtl);
    } else {
        orient.x = 0.0f;
        orient.y = 0.375f;
        orient.z = 0.0f;
        NuVecRotateZ(&orient, &orient, edpart_emitrotz);
        NuVecRotateY(&orient, &orient, edpart_emitroty);
        NuVecRotateX(&orient, &orient, edpart_emitrotx);
        NuVecRotateZ(&orient, &orient, cursor_rotz);
        NuVecRotateY(&orient, &orient, cursor_roty);
        p[0].pnt.x = edpart_cam_pos.x;
        p[0].pnt.y = edpart_cam_pos.y;
        p[0].pnt.z = edpart_cam_pos.z;
        p[1].pnt.x = edpart_cam_pos.x + orient.x;
        p[1].pnt.y = edpart_cam_pos.y + orient.y;
        p[1].pnt.z = edpart_cam_pos.z + orient.z;
        p[0].diffuse = 0xff0000ff;
        p[1].diffuse = 0xff0000ff;
        NuRndrLine3d(p, edpart_mtl, NULL);
        orient.x = 0.0f;
        orient.y = 0.375f;
        orient.z = 0.125f;
        NuVecRotateZ(&orient, &orient, edpart_emitrotz);
        NuVecRotateY(&orient, &orient, edpart_emitroty);
        NuVecRotateX(&orient, &orient, edpart_emitrotx);
        NuVecRotateZ(&orient, &orient, cursor_rotz);
        NuVecRotateY(&orient, &orient, cursor_roty);
        p[0].pnt.x = edpart_cam_pos.x + orient.x;
        p[0].pnt.y = edpart_cam_pos.y + orient.y;
        p[0].pnt.z = edpart_cam_pos.z + orient.z;
        p[0].diffuse = 0xff0000ff;
        NuRndrLine3d(p, edpart_mtl, NULL);
        if (edpart_dpad_mode == 3) {
            orient.x = 0.0f;
            orient.y = 0.25f;
            orient.z = 0.0f;
            NuVecRotateZ(&orient, &orient, edpart_refrotz);
            NuVecRotateY(&orient, &orient, edpart_refroty);
            NuVecRotateZ(&orient, &orient, cursor_rotz);
            NuVecRotateY(&orient, &orient, cursor_roty);
            p[0].pnt.x = edpart_cam_pos.x;
            p[0].pnt.y = edpart_cam_pos.y;
            p[0].pnt.z = edpart_cam_pos.z;
            p[1].pnt.x = edpart_cam_pos.x + orient.x;
            p[1].pnt.y = edpart_cam_pos.y + orient.y;
            p[1].pnt.z = edpart_cam_pos.z + orient.z;
            p[0].diffuse = 0xffff0000;
            p[1].diffuse = 0xffff0000;
            NuRndrLine3d(p, edpart_mtl, NULL);
            if (edpart_curr != -1) {
                orient.x = 0.0f;
                orient.y = part_emits[edpart_curr].refoff;
                orient.z = 0.0f;
                NuVecRotateZ(&orient, &orient, edpart_refrotz);
                NuVecRotateY(&orient, &orient, edpart_refroty);
                NuVecRotateZ(&orient, &orient, cursor_rotz);
                NuVecRotateY(&orient, &orient, cursor_roty);
                edbitsDrawCube(edpart_cam_pos.x + orient.x, edpart_cam_pos.y + orient.y, edpart_cam_pos.z + orient.z,
                               0.25f, 0.0f, 0.25f, edpart_refrotz, edpart_refroty, 0, cursor_rotz, cursor_roty,
                               0xffff0000, edpart_mtl);
            }
        }
    }
    NuRndrRect2di(0x1720, 0x9b0, 0xf00, 0x410, 0x80808080, edpart_boxmtl);
    NuRndrRect2di(0x1710, 0x8f0, 0xf20, 0xc0, 0x80000000, edpart_boxmtl);
    NuRndrLine2di(0x1710, 0x9b0, 0x1710, 0xdc8, 0x80000000, edpart_boxmtl);
    NuRndrLine2di(0x2630, 0x9b0, 0x2630, 0xdc8, 0x80000000, edpart_boxmtl);
    NuRndrLine2di(0x1710, 0xdc8, 0x2630, 0xdc8, 0x80000000, edpart_boxmtl);
    NuQFntPushPrintMode(2);
    NuQFntPushCoordinateSystem(1);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, 0x80808080);
    NuQFntPrintEx(system_qfont, 0x17c0, 0x988, 0, "Info Box");
    if (edpart_readout == 0) {
        if (edpart_num_orphans > 0) {
            NuQFntSetColour(system_qfont, 0x80202080);
            // STRING: BIONICLE 0x5dc1cc
            NuQFntPrintEx(system_qfont, 0x17c0, 0x988, 0, "WARNING: %d Orphans", edpart_num_orphans);
        } else {
            NuQFntSetColour(system_qfont, 0x80808080);
            NuQFntPrintEx(system_qfont, 0x17c0, 0x988, 0, "Info Box");
        }
    } else if (edpart_readout == 1) {
        NuQFntSetColour(system_qfont, 0x80808080);
        NuQFntPrintEx(system_qfont, 0x17c0, 0x988, 0, "Co-ordinates");
    }
    NuQFntSetColour(system_qfont, 0x80000000);
    if (edpart_readout == 0) {
        if (edpart_copy_mode == 0) {
            if (edpart_create_type == -1) {
                NuQFntPrintEx(system_qfont, 0x17c0, 0xa50, 0, "Current Type: <none>");
            } else {
                NuQFntPrintEx(system_qfont, 0x17c0, 0xa50, 0, "Current Type: %s", part_types[edpart_create_type].id);
            }
            if (edpart_create_type == -1) {
                // STRING: BIONICLE 0x5dc178
                NuQFntPrintEx(system_qfont, 0x17c0, 0xaf0, 0, "Current List: <none>");
            } else if (edpart_effect_list == 1) {
                NuQFntPrintEx(system_qfont, 0x17c0, 0xaf0, 0, "Current List: Level");
            } else if (edpart_effect_list == 0) {
                NuQFntPrintEx(system_qfont, 0x17c0, 0xaf0, 0, "Current List: General");
            }
        }
        if (edpart_copy_mode != 0) {
            if (edpart_copy_enclosed > 8) {
                NuQFntSetColour(system_qfont, 0x80000080);
            }
            NuQFntPrintEx(system_qfont, 0x17c0, 0xc30, 0, "Enclosed: %d", edpart_copy_enclosed);
            NuQFntSetColour(system_qfont, 0x80000000);
        } else {
            if (edpart_curr == -1) {
                NuQFntPrintEx(system_qfont, 0x17c0, 0xc30, 0, "Highlight: <none>");
            } else {
                edbitsDrawCube(edpart_cam_pos.x, edpart_cam_pos.y, edpart_cam_pos.z, edpart_nearest_type->varstart.x,
                               edpart_nearest_type->varstart.y, edpart_nearest_type->varstart.z, edpart_emitrotz,
                               edpart_emitroty, edpart_emitrotx, cursor_rotz, cursor_roty, 0xff0000ff, edpart_mtl);
                NuQFntSet(system_qfont);
                NuQFntSetColour(system_qfont, 0x80000000);
                NuQFntPrintEx(system_qfont, 0x17c0, 0xc30, 0, "Highlight: %s", edpart_nearest_type);
                // STRING: BIONICLE 0x5dc104
                NuQFntPrintEx(system_qfont, 0x1860, 0xcd0, 0, "Instances: %d of %d", edpart_nearest_type->objectcount, 8);
            }
        }
        // STRING: BIONICLE 0x5dc0e8
        NuQFntPrintEx(system_qfont, 0x17c0, 0xd70, 0, "Types: %d/%d; Emits: %d/%d", part_types_used, MAX_PART_TYPES,
                      part_emits_used, 0x28);
        NuQFntPopPrintMode();
        NuQFntPopCoordinateSystem();
        return;
    } else if (edpart_readout == 1) {
        if (edpart_curr == -1) {
            NuQFntPrintEx(system_qfont, 0x17c0, 0xa50, 0, "Highlight: <none>");
            NuQFntPopPrintMode();
            NuQFntPopCoordinateSystem();
            return;
        }
        NuQFntPrintEx(system_qfont, 0x17c0, 0xa50, 0, "Highlight: %s", edpart_nearest_type);
        NuQFntPrintEx(system_qfont, 0x17c0, 0xaf0, 0, "XYZ: %0.2f %0.2f %0.2f", edpart_nearest_emit->pos.x,
                      edpart_nearest_emit->pos.y, edpart_nearest_emit->pos.z);
        NuQFntPrintEx(system_qfont, 0x17c0, 0xb90, 0, "RotZ: %d", edpart_nearest_emit->rotz);
        NuQFntPrintEx(system_qfont, 0x17c0, 0xc30, 0, "RotY: %d", edpart_nearest_emit->roty);
        NuQFntPrintEx(system_qfont, 0x17c0, 0xcd0, 0, "EmitRotZ: %d", edpart_nearest_emit->emitrotz);
        NuQFntPrintEx(system_qfont, 0x17c0, 0xd70, 0, "EmitRotY: %d", edpart_nearest_emit->emitroty);
    }
    NuQFntPopPrintMode();
    NuQFntPopCoordinateSystem();
}

/* Makes the emitter nearest the cursor the current one (and its type the current type). */
// FUNCTION: BIONICLE 0x506250
void edpartDetermineNearest(float ndist) {
    float dist;
    int n;
    NUVEC distv;

    if (edpart_curr != -1 && part_emits[edpart_curr].type != -1) {
        NuVecSub(&distv, &edpart_cam_pos, &part_emits[edpart_curr].pos);
        dist = distv.x * distv.x + distv.y * distv.y + distv.z * distv.z;
        if (dist == 0.0f) {
            return;
        }
    }
    edpart_curr = -1;
    for (n = 0; n < MAX_PART_EMITS; n++) {
        if (part_emits[n].type != -1) {
            NuVecSub(&distv, &edpart_cam_pos, &part_emits[n].pos);
            dist = distv.x * distv.x + distv.y * distv.y + distv.z * distv.z;
            if (ndist < 0.0f || dist < ndist) {
                edpart_curr = n;
                ndist = dist;
            }
        }
    }
    edpart_nearest_emit = NULL;
    edpart_nearest_type = NULL;
    if (edpart_curr != -1) {
        edpart_nearest_emit = &part_emits[edpart_curr];
        if (edpart_nearest_emit->type != -1) {
            edpart_nearest_type = &part_types[edpart_nearest_emit->type];
        }
    }
}

/* Outlines the copy cube's contents, or the current emitter. */
// FUNCTION: BIONICLE 0x506390
void edpartHighlightNearest(void) {
    int i;
    NUVEC distv;
    NUVEC offset_vec;
    NUVEC new_pos;

    if (edpart_copy_mode != 0) {
        edpart_copy_enclosed = 0;
        for (i = 0; i < EDPART_MAX_INSTANCES; i++) {
            if (part_emits[i].handle != -1 && part_emits[i].handle != 99999) {
                NuVecSub(&distv, &edpart_cam_pos, &part_emits[i].pos);
                if (NuFabs(distv.x) <= edpart_copy_size && NuFabs(distv.y) <= edpart_copy_size &&
                    NuFabs(distv.z) <= edpart_copy_size) {
                    edpart_copy_enclosed++;
                    edbitsDrawDiagonalCross(part_emits[i].pos.x, part_emits[i].pos.y, part_emits[i].pos.z, 0.05f, -1,
                                            edpart_mtl);
                }
            }
        }
        if (edpart_copy_source_count > 0) {
            for (i = 0; i < edpart_copy_source_count; i++) {
                NuVecSub(&offset_vec, &part_emits[edpart_copy_source[i]].pos, &edpart_copy_source_vec);
                NuVecRotateY(&offset_vec, &offset_vec, edpart_copyroty);
                NuVecAdd(&new_pos, &edpart_cam_pos, &offset_vec);
                edbitsDrawDiagonalCross(new_pos.x, new_pos.y, new_pos.z, 0.05f, 0xff808080, edpart_mtl);
            }
        }
    } else if (edpart_curr != -1) {
        edbitsDrawCube(part_emits[edpart_curr].pos.x, part_emits[edpart_curr].pos.y, part_emits[edpart_curr].pos.z,
                       0.5f, 0.5f, 0.5f, 0, 0, 0, 0, 0, -1, edpart_mtl);
    }
}

/* Draws the editor: camera, cursor, highlights, then the active menu. */
// FUNCTION: BIONICLE 0x506560
void edpartRender(void) {
    edcamSet();
    edpartDrawCursor();
    edpartHighlightNearest();
    if (edpart_active_menu != NULL) {
        eduiMenuRender(edpart_active_menu);
    }
}

/* The name box of the type being created: renames the type and its emitters. */
// FUNCTION: BIONICLE 0x506580
void edpartChangeName(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;

    if (edpart_create_type != -1) {
        NuStrNCpy(part_types[edpart_create_type].id, ((EDUIITEM_TEXTPICK *)item)->buff, 16);
        for (i = 0; i < MAX_PART_EMITS; i++) {
            if (part_emits[i].type == edpart_create_type) {
                NuStrNCpy(part_emits[i].type_name, ((EDUIITEM_TEXTPICK *)item)->buff, 16);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x5065e0
void edpartCancelChangeNameMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_changename_menu);
    edpart_changename_menu = NULL;
}

/* A menu with one text box: the name of the type being created. */
// FUNCTION: BIONICLE 0x506600
void edpartChangeNameMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    PART_TYPEDESC *pt;

    if (edpart_create_type != -1) {
        pt = &part_types[edpart_create_type];
        edpart_changename_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edpartCancelChangeNameMenu, "Type Name");
        if (edpart_changename_menu != NULL) {
            // STRING: BIONICLE 0x5dc1ec
            eduiMenuAddItem(edpart_changename_menu, eduiItemTextPickCreate(0, &edblack, edpartChangeName, "Name: "));
            strcpy(((EDUIITEM_TEXTPICK *)edui_last_item)->buff, pt->id);
            ((EDUIITEM_TEXTPICK *)edui_last_item)->maxlen = 15;
            eduiMenuAttach(menu, edpart_changename_menu);
            edpart_changename_menu->x = menu->x + 10;
            edpart_changename_menu->y = menu->y + 40;
        }
    }
}

/* Deletes the type being created, with its emitters. */
// FUNCTION: BIONICLE 0x5066d0
void edpartDeleteType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;
    int i;

    parent = NULL;
    if (edpart_nearest_type == &part_types[edpart_create_type]) {
        edpart_curr = -1;
        edpart_nearest_emit = NULL;
        edpart_nearest_type = NULL;
    }
    for (i = 0; i < MAX_PART_EMITS; i++) {
        if (part_emits[i].type == edpart_create_type) {
            edpartDestroy(i);
        }
    }
    edpartDetermineNearest(1.0f);
    part_types[edpart_create_type].id[0] = '\0';
    part_types[edpart_create_type].object[0] = -1;
    part_types_used--;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
    edpart_create_type = -1;
}

/* Gives a type its defaults. */
// FUNCTION: BIONICLE 0x5067b0
void edpartInitType(int id) {
    int i;

    for (i = 0; i < 8; i++) {
        part_types[id].object[i] = -1;
        part_types[id].objectscene[i] = 1;
    }
    part_types[id].speed = 1.0f;
    part_types[id].persec = 1.0f;
    part_types[id].ival_on = 1.0f;
    part_types[id].objectcount = 0;
    part_types[id].maxlife = 0.0f;
    part_types[id].grav = 0.0f;
    part_types[id].ival_on_ran = 0.0f;
    part_types[id].ival_off = 0.0f;
    part_types[id].ival_off_ran = 0.0f;
    part_types[id].instancerotx = 0;
    part_types[id].instanceroty = 0;
    part_types[id].instancerotz = 0;
    part_types[id].flags = 0;
    part_types[id].trail1_debris = -1;
    part_types[id].trail2_debris = -1;
    part_types[id].emitter_debris = -1;
    part_types[id].die_debris = -1;
    part_types[id].impact_debris = -1;
    part_types[id].impact_part = -1;
    for (i = 0; i < 4; i++) {
        part_types[id].sound_id[i] = -1;
        part_types[id].sound_type[i] = 0;
    }
}

/* Makes a copy of the type being created, named after it plus its slot number. */
// FUNCTION: BIONICLE 0x506880
void edpartCopyType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;
    int i;
    char tname[16];

    parent = NULL;
    if (part_types_used < MAX_PART_TYPES && edpart_create_type != -1) {
        for (i = 0; i < MAX_PART_TYPES; i++) {
            if (part_types[i].id[0] == '\0') {
                part_types[i] = part_types[edpart_create_type];
                if (strlen(part_types[edpart_create_type].id) <= 12) {
                    sprintf(part_types[i].id, "%s%03d", part_types[edpart_create_type].id, i);
                } else {
                    sprintf(tname, "%s", part_types[edpart_create_type].id);
                    tname[12] = '\0';
                    sprintf(part_types[i].id, "%s%03d", tname, i);
                }
                part_types_used++;
                edpart_create_type = i;
                break;
            }
        }
    }
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

// FUNCTION: BIONICLE 0x5069a0
void edpartChangeCutOff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->cutoff = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x5069c0
void edpartChangeEmitRate(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_SLIDER *s;

    s = (EDUIITEM_SLIDER *)item;
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->persec = (float)(int)s->actval;
    }
}

// FUNCTION: BIONICLE 0x5069f0
void edpartCancelEmitRateMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_emitrate_menu);
    edpart_emitrate_menu = NULL;
}

/* A menu with one slider: how many times a second the type emits. */
// FUNCTION: BIONICLE 0x506a10
void edpartEmitRateMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        // STRING: BIONICLE 0x5dc20c
        edpart_emitrate_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelEmitRateMenu, "Emits per Second");
        if (edpart_emitrate_menu != NULL) {
            eduiMenuAddItem(edpart_emitrate_menu,
                            eduiItemSliderCreateInt(0, &edblack, 0, edpartChangeEmitRate, 0,
                                                    (int)(edpart_superscale * 1200.0f),
                                                    (int)edpart_nearest_type->persec, "Emits per Second"));
            eduiMenuAttach(menu, edpart_emitrate_menu);
            edpart_emitrate_menu->x = menu->x + 10;
            edpart_emitrate_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x506ae0
void edpartChangeMaxLife(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->maxlife = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x506b00
void edpartChangeRanMaxLife(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->ranmaxlife = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x506b20
void edpartCancelMaxLifeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_maxlife_menu);
    edpart_maxlife_menu = NULL;
}

/* Two sliders: how long a part lives, and a random addition to that. */
// FUNCTION: BIONICLE 0x506b40
void edpartMaxLifeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        // STRING: BIONICLE 0x5dc240
        edpart_maxlife_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelMaxLifeMenu, "Max Instance Life");
        if (edpart_maxlife_menu != NULL) {
            eduiMenuAddItem(edpart_maxlife_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeMaxLife, 0.0f, edpart_superscale * 10.0f,
                                                 // STRING: BIONICLE 0x5dc230
                                                 edpart_nearest_type->maxlife, "Base Max Life"));
            eduiMenuAddItem(edpart_maxlife_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeRanMaxLife, 0.0f, edpart_superscale * 10.0f,
                                                 // STRING: BIONICLE 0x5dc220
                                                 edpart_nearest_type->ranmaxlife, "Random Max Life"));
            eduiMenuAttach(menu, edpart_maxlife_menu);
            edpart_maxlife_menu->x = menu->x + 10;
            edpart_maxlife_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x506c50
void edpartChangeTintR(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->tintr = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x506c70
void edpartChangeTintG(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->tintg = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x506c90
void edpartChangeTintB(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->tintb = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x506cb0
void edpartCancelTintMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_tint_menu);
    edpart_tint_menu = NULL;
}

/* Three sliders: the tint the type's parts are drawn with. */
// FUNCTION: BIONICLE 0x506cd0
void edpartTintMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        // STRING: BIONICLE 0x5dc278
        edpart_tint_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelTintMenu, "Instance Tint");
        if (edpart_tint_menu != NULL) {
            eduiMenuAddItem(edpart_tint_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeTintR, 0.0f, 2.0f,
                                                 // STRING: BIONICLE 0x5dc26c
                                                 edpart_nearest_type->tintr, "Red Tint"));
            eduiMenuAddItem(edpart_tint_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeTintG, 0.0f, 2.0f,
                                                 // STRING: BIONICLE 0x5dc260
                                                 edpart_nearest_type->tintg, "Green Tint"));
            eduiMenuAddItem(edpart_tint_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeTintB, 0.0f, 2.0f,
                                                 // STRING: BIONICLE 0x5dc254
                                                 edpart_nearest_type->tintb, "Blue Tint"));
            eduiMenuAttach(menu, edpart_tint_menu);
            edpart_tint_menu->x = menu->x + 10;
            edpart_tint_menu->y = menu->y + 40;
        }
    }
}

/* Picks the type to edit from a list. */
// FUNCTION: BIONICLE 0x506df0
void edpartSelType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_type_menu = NULL;
    edpart_active_menu = NULL;
    edpart_create_type = (int)item->uval;
    edpart_effect_list = part_types[edpart_create_type].listid;
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

// FUNCTION: BIONICLE 0x506e30
void edpartCancelMessageMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_message_menu);
    edpart_message_menu = NULL;
}

/* A one-line message box under parent: green for flag 1, blue otherwise (name ours). */
// FUNCTION: BIONICLE 0x506e50
static void edpartMessageMenu(int flag, EDUIMENU *parent, char *message) {
    EDUIATTR attr;

    attr.acol[0] = 0x800000c0;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (flag == 1) {
        attr.acol[0] = 0x8000c000;
    }
    edpart_message_menu = eduiMenuCreate(70, 70, 300, 250, ed_fnt, edpartCancelMessageMenu, "Message");
    if (edpart_message_menu != NULL) {
        eduiMenuAddItem(edpart_message_menu, eduiItemSelCreate(1, &attr, 0, 0, NULL, message));
        eduiMenuAttach(parent, edpart_message_menu);
        edpart_message_menu->x = parent->x + 10;
        edpart_message_menu->y = parent->y + 40;
    }
}

// FUNCTION: BIONICLE 0x506f10
void edpartSetSwitchType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_switchtype_menu = NULL;
    if (edpart_nearest_emit != NULL) {
        edpart_nearest_emit->trigger_type = item->uval;
        if (edpart_nearest_emit->trigger_type == 0) {
            edpart_nearest_emit->active = 1;
        }
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

// FUNCTION: BIONICLE 0x506f60
void edpartSetSwitchId(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_emit != NULL) {
        edpart_nearest_emit->trigger_id = (short)((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x506f80
void edpartCancelSwitchTypeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_switchtype_menu);
    edpart_switchtype_menu = NULL;
}

/* Picks what kind of switch triggers the current emitter. */
// FUNCTION: BIONICLE 0x506fa0
void edpartSwitchTypeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_switchtype_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edpartCancelSwitchTypeMenu, "Switch Type");
    if (edpart_switchtype_menu != NULL) {
        eduiMenuAddItem(edpart_switchtype_menu,
                        eduiItemCheckCreate(0, &edblack, part_emits[edpart_curr].trigger_type == 0, 1,
                                            edpartSetSwitchType, "None"));
        eduiMenuAddItem(edpart_switchtype_menu,
                        eduiItemCheckCreate(1, &edblack, part_emits[edpart_curr].trigger_type == 1, 1,
                                            edpartSetSwitchType, "Global Switch"));
        eduiMenuAttach(menu, edpart_switchtype_menu);
        edpart_switchtype_menu->x = menu->x + 10;
        edpart_switchtype_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x507080
void edpartCancelSwitchMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_switch_menu);
    edpart_switch_menu = NULL;
}

/* The emitter's switch: type and id. */
// FUNCTION: BIONICLE 0x5070a0
void edpartSwitchMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_curr != -1 && part_emits[edpart_curr].handle != -1) {
        edpart_switch_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edpartCancelSwitchMenu, "Switch Menu");
        if (edpart_switch_menu != NULL) {
            eduiMenuAddItem(edpart_switch_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartSwitchTypeMenu, "Switch Type..."));
            eduiMenuAddItem(edpart_switch_menu,
                            eduiItemSliderCreateInt(0, &edblack, 0, edpartSetSwitchId, 0, 128,
                                                    part_emits[edpart_curr].trigger_id, "Switch ID"));
            eduiMenuAttach(menu, edpart_switch_menu);
            edpart_switch_menu->x = menu->x + 10;
            edpart_switch_menu->y = menu->y + 40;
        }
    }
}

/* Adds a new type to the general list and makes it the current one. */
// FUNCTION: BIONICLE 0x507190
void edpartAddGeneralType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;
    int i;
    int j;

    parent = NULL;
    if (part_types_used < MAX_PART_TYPES) {
        for (i = 0; i < MAX_PART_TYPES; i++) {
            if (part_types[i].id[0] == '\0') {
                sprintf(part_types[i].id, "New%d", i);
                edpartInitType(i);
                part_page_on[0] = 1;
                part_page_used[0] = 1;
                part_types_used++;
                part_page_scene[0] = edbits_things_scene;
                part_types[i].listid = 0;
                part_types[i].pageid = 0;
                edpart_create_type = i;
                for (j = 0; j < 8; j++) {
                    part_types[i].object[j] = -1;
                    part_types[i].objectscene[j] = -1;
                }
                part_types[i].tintr = 1.0f;
                part_types[i].tintg = 1.0f;
                part_types[i].tintb = 1.0f;
                break;
            }
        }
    }
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

// FUNCTION: BIONICLE 0x507290
void edpartCancelGeneralTypeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_generaltype_menu);
    edpart_generaltype_menu = NULL;
}

/* The types of the general list, and "Add Type". */
// FUNCTION: BIONICLE 0x5072b0
void edpartGeneralTypeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    int checked;

    // STRING: BIONICLE 0x5dc2e0
    edpart_generaltype_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelGeneralTypeMenu, "Emitter Type (General)");
    if (edpart_generaltype_menu != NULL) {
        if (part_types_used < MAX_PART_TYPES) {
            eduiMenuAddItem(edpart_generaltype_menu,
                            // STRING: BIONICLE 0x5dc2d4
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartAddGeneralType, "Add Type"));
        } else {
            eduiMenuAddItem(edpart_generaltype_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Add Type"));
        }
        for (i = 0; i < MAX_PART_TYPES; i++) {
            if (part_types[i].id[0] != '\0' && part_types[i].listid == 0) {
                checked = edpart_create_type == i;
                eduiMenuAddItem(edpart_generaltype_menu,
                                eduiItemCheckCreate(i, &edblack, checked, 1, edpartSelType, (char *)&part_types[i]));
                if (checked == 1) {
                    edpart_generaltype_menu->curr = edui_last_item;
                }
            }
        }
        eduiMenuAttach(menu, edpart_generaltype_menu);
        edpart_generaltype_menu->x = menu->x + 10;
        edpart_generaltype_menu->y = menu->y + 40;
    }
}

/* Adds a new type to the level list and makes it the current one. */
// FUNCTION: BIONICLE 0x5073e0
void edpartAddLevelType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;
    int i;
    int j;

    parent = NULL;
    if (part_types_used < MAX_PART_TYPES) {
        for (i = 0; i < MAX_PART_TYPES; i++) {
            if (part_types[i].id[0] == '\0') {
                sprintf(part_types[i].id, "New%d", i);
                edpartInitType(i);
                part_types[i].listid = 1;
                part_types[i].pageid = 1;
                part_page_on[1] = 1;
                part_page_used[1] = 1;
                part_types_used++;
                part_page_scene[1] = edbits_base_scene;
                edpart_create_type = i;
                for (j = 0; j < 8; j++) {
                    part_types[i].object[j] = -1;
                    part_types[i].objectscene[j] = -1;
                }
                part_types[i].tintr = 1.0f;
                part_types[i].tintg = 1.0f;
                part_types[i].tintb = 1.0f;
                break;
            }
        }
    }
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

// FUNCTION: BIONICLE 0x5074e0
void edpartCancelLevelTypeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_leveltype_menu);
    edpart_leveltype_menu = NULL;
}

/* The types of the level list, and "Add Type". */
// FUNCTION: BIONICLE 0x507500
void edpartLevelTypeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    int checked;

    // STRING: BIONICLE 0x5dc2f8
    edpart_leveltype_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelLevelTypeMenu, "Emitter Type (Level)");
    if (edpart_leveltype_menu != NULL) {
        if (part_types_used < MAX_PART_TYPES) {
            eduiMenuAddItem(edpart_leveltype_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartAddLevelType, "Add Type"));
        } else {
            eduiMenuAddItem(edpart_leveltype_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Add Type"));
        }
        for (i = 0; i < MAX_PART_TYPES; i++) {
            if (part_types[i].id[0] != '\0' && part_types[i].listid == 1) {
                checked = edpart_create_type == i;
                eduiMenuAddItem(edpart_leveltype_menu,
                                eduiItemCheckCreate(i, &edblack, checked, 1, edpartSelType, (char *)&part_types[i]));
                if (checked == 1) {
                    edpart_leveltype_menu->curr = edui_last_item;
                }
            }
        }
        eduiMenuAttach(menu, edpart_leveltype_menu);
        edpart_leveltype_menu->x = menu->x + 10;
        edpart_leveltype_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x507630
void edpartCancelTypeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_type_menu);
    edpart_type_menu = NULL;
}

/* Which list of types to pick from. */
// FUNCTION: BIONICLE 0x507650
void edpartTypeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    // STRING: BIONICLE 0x5dc330
    edpart_type_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelTypeMenu, "Emitter Type");
    if (edpart_type_menu != NULL) {
        // STRING: BIONICLE 0x5dc320
        eduiMenuAddItem(edpart_type_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartGeneralTypeMenu, "General List..."));
        // STRING: BIONICLE 0x5dc310
        eduiMenuAddItem(edpart_type_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartLevelTypeMenu, "Level List..."));
        eduiMenuAttach(menu, edpart_type_menu);
        edpart_type_menu->x = menu->x + 10;
        edpart_type_menu->y = menu->y + 40;
    }
}

/* Toggles an object of the scene in the type's object list ("NULL instance" clears it). */
// FUNCTION: BIONICLE 0x507710
void edpartSetInstanceType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    int j;

    if (edpart_nearest_type != NULL) {
        if (item->uval == 9999) {
            for (i = 0; i < 8; i++) {
                edpart_nearest_type->object[i] = -1;
                edpart_nearest_type->objectscene[i] = 1;
            }
            if (item->highlight) {
                edpart_nearest_type->object[0] = 9999;
            }
            edpart_nearest_type->flags |= 0x10;
            edpart_nearest_type->objectcount = 0;
            return;
        }
        edpart_nullobject_highlight->highlight = 0;
        if (item->highlight) {
            if (edpart_nearest_type->objectcount < 8) {
                edpart_nearest_type->object[edpart_nearest_type->objectcount] = item->uval;
                edpart_nearest_type->objectscene[edpart_nearest_type->objectcount] = edpart_which_scene;
                edpart_nearest_type->objectcount++;
            } else {
                item->highlight = 0;
            }
        } else {
            for (i = 0; i < 8; i++) {
                if (edpart_nearest_type->object[i] == item->uval) {
                    for (j = i; j < 7; j++) {
                        edpart_nearest_type->object[j] = edpart_nearest_type->object[j + 1];
                        edpart_nearest_type->objectscene[j] = edpart_nearest_type->objectscene[j + 1];
                    }
                    edpart_nearest_type->object[7] = -1;
                    edpart_nearest_type->objectscene[7] = -1;
                    edpart_nearest_type->objectcount--;
                    break;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x507860
void edpartCancelWorldInstanceMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_worldinstance_menu);
    edpart_worldinstance_menu = NULL;
}

/* The specials of the world scene, to toggle in the type's object list. */
// FUNCTION: BIONICLE 0x507880
void edpartWorldInstanceMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    NUHSPECIAL spec;
    char *name;
    int mxgroup;
    int curr_set;
    int present;
    int hl;
    int n;
    int i;
    int j;

    curr_set = 0;
    edpart_which_scene = 0;
    edpart_worldinstance_menu =
        eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelWorldInstanceMenu,
                       // STRING: BIONICLE 0x5dc364
                       edpart_filter ? "World Scene (Filtered)" :
                       // STRING: BIONICLE 0x5dc358
                       "World Scene");
    if (edpart_worldinstance_menu != NULL && edbits_base_scene != NULL && edpart_nearest_type != NULL) {
        mxgroup = 1;
        n = NuGScnNumSpecials(edbits_base_scene);
        for (i = 0; i < n; i++) {
            present = 0;
            name = NULL;
            hl = 0;
            NuGScnGetSpecial(&spec, edbits_base_scene, i);
            if (NuSpecialExistsFn(&spec) != 0) {
                name = NuSpecialGetName(&spec);
            }
            for (j = 0; j < edpart_nearest_type->objectcount; j++) {
                if (edpart_nearest_type->object[j] == i && edpart_nearest_type->objectscene[j] == 0) {
                    hl = 1;
                    present = 1;
                }
            }
            if (edpart_filter == 0) {
                present = 1;
            } else if (NuStrNCmp(edpart_filter_string, name, NuStrLen(edpart_filter_string)) == 0) {
                present = 1;
            }
            if (present) {
                eduiMenuAddItem(edpart_worldinstance_menu,
                                eduiItemToggleCreate(i, &edblack, hl, mxgroup, edpartSetInstanceType, name));
                mxgroup++;
                if (hl != 0 && curr_set == 0) {
                    curr_set = 1;
                    edpart_worldinstance_menu->curr = edui_last_item;
                }
            }
        }
        if (mxgroup == 1) {
            eduiMenuAddItem(edpart_worldinstance_menu,
                            // STRING: BIONICLE 0x5dc340
                            eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "All Instances Filtered"));
        }
        eduiMenuAttach(menu, edpart_worldinstance_menu);
        edpart_worldinstance_menu->x = menu->x + 10;
        edpart_worldinstance_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x507a80
void edpartCancelThingsInstanceMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_thingsinstance_menu);
    edpart_thingsinstance_menu = NULL;
}

/* The specials of the things scene, to toggle in the type's object list. */
// FUNCTION: BIONICLE 0x507aa0
void edpartThingsInstanceMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    int n;
    NUHSPECIAL spec;
    char *name;
    int present;
    int hl;
    int curr_set;
    int mxgroup;
    int j;

    curr_set = 0;
    edpart_which_scene = 1;
    edpart_thingsinstance_menu =
        eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelThingsInstanceMenu,
                       // STRING: BIONICLE 0x5dc38c
                       edpart_filter ? "Things Scene (Filtered)" :
                       // STRING: BIONICLE 0x5dc37c
                       "Things Scene");
    if (edpart_thingsinstance_menu != NULL && edbits_things_scene != NULL && NULL != edpart_nearest_type) {
        mxgroup = 1;
        n = NuGScnNumSpecials(edbits_things_scene);
        for (i = 0; i < n; i++) {
            present = 0;
            name = NULL;
            hl = 0;
            NuGScnGetSpecial(&spec, edbits_things_scene, i);
            if (NuSpecialExistsFn(&spec) != 0) {
                name = NuSpecialGetName(&spec);
            }
            for (j = 0; j < edpart_nearest_type->objectcount; j++) {
                if (edpart_nearest_type->object[j] == i && edpart_nearest_type->objectscene[j] == 1) {
                    hl = 1;
                    present = 1;
                }
            }
            if (edpart_filter == 0) {
                present = 1;
            } else if (NuStrNCmp(edpart_filter_string, name, NuStrLen(edpart_filter_string)) == 0) {
                present = 1;
            }
            if (present) {
                eduiMenuAddItem(edpart_thingsinstance_menu,
                                eduiItemToggleCreate(i, &edblack, hl, mxgroup, edpartSetInstanceType, name));
                mxgroup++;
                if (hl != 0 && curr_set == 0) {
                    curr_set = 1;
                    edpart_thingsinstance_menu->curr = edui_last_item;
                }
            }
        }
        if (mxgroup == 1) {
            eduiMenuAddItem(edpart_thingsinstance_menu,
                            eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "All Instances Filtered"));
        }
        eduiMenuAttach(menu, edpart_thingsinstance_menu);
        edpart_thingsinstance_menu->x = menu->x + 10;
        edpart_thingsinstance_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x507ca0
void edpartSetObjectDistribution(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->objectdistribution = (char)item->uval;
    }
}

// FUNCTION: BIONICLE 0x507cc0
void edpartCancelInstanceMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_instance_menu);
    edpart_instance_menu = NULL;
    edpart_nullobject_highlight = NULL;
}

/* Which objects a type draws: NULL, world or things scene specials, and their distribution. */
// FUNCTION: BIONICLE 0x507ce0
void edpartInstanceMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int is_null;

    is_null = 0;
    // STRING: BIONICLE 0x5dc3f0
    edpart_instance_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelInstanceMenu, "Instance Select");
    if (edpart_instance_menu != NULL && edpart_nearest_type != NULL) {
        if (edpart_nearest_type->object[0] == 9999) {
            is_null = 1;
        }
        eduiMenuAddItem(edpart_instance_menu,
                        eduiItemToggleCreate(9999, &edblack, is_null, 2, edpartSetInstanceType, "NULL instance"));
        edpart_nullobject_highlight = edui_last_item;
        if (edpart_nearest_type->listid == 1) {
            eduiMenuAddItem(edpart_instance_menu,
                            // STRING: BIONICLE 0x5dc3e0
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartWorldInstanceMenu, "World Scene..."));
        } else {
            eduiMenuAddItem(edpart_instance_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "World Scene..."));
        }
        eduiMenuAddItem(edpart_instance_menu,
                        // STRING: BIONICLE 0x5dc3d0
                        eduiItemSelCreate(1, &edblack, 0, 0, edpartThingsInstanceMenu, "Things Scene..."));
        eduiMenuAddItem(edpart_instance_menu,
                        eduiItemCheckCreate(0, &edblack, edpart_nearest_type->objectdistribution == 0, 1,
                                            // STRING: BIONICLE 0x5dc3bc
                                            edpartSetObjectDistribution, "Random Distribution"));
        eduiMenuAddItem(edpart_instance_menu,
                        eduiItemCheckCreate(1, &edblack, edpart_nearest_type->objectdistribution == 1, 1,
                                            // STRING: BIONICLE 0x5dc3a4
                                            edpartSetObjectDistribution, "Sequential Distribution"));
        eduiMenuAttach(menu, edpart_instance_menu);
        edpart_instance_menu->x = menu->x + 10;
        edpart_instance_menu->y = menu->y + 40;
    }
}

/* Picks the sound for one of the current type's four sound slots, then refreshes which
 * emitters of the type have a sound. */
// FUNCTION: BIONICLE 0x507e90
void edpartSetSoundID(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    unsigned int slot;
    int id;
    int i;
    int j;

    edpart_soundid_menu = NULL;
    slot = (unsigned int)(item->uval >> 16);
    id = (int)(item->uval - (slot << 16));
    if (id == 9999) {
        id = -1;
    }
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->sound_id[slot] = id;
    }
    for (i = 0; i < MAX_PART_EMITS; i++) {
        if (part_emits[i].type == edpart_nearest_emit->type) {
            part_emits[i].sounds = 0;
            for (j = 0; i < 4; j++) {
                if (part_types[part_emits[i].type].sound_id[j] != -1 &&
                    part_types[part_emits[i].type].sound_type[j] != 0) {
                    part_emits[i].sounds = 1;
                    break;
                }
            }
        }
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

/* Sets how one sound slot is triggered, then refreshes which emitters of the type have a sound. */
// FUNCTION: BIONICLE 0x507f40
void edpartSetSoundControl(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    unsigned int slot;
    int control;
    int i;
    int j;

    edpart_soundcontrol_menu = NULL;
    slot = (unsigned int)(item->uval >> 16);
    control = (int)(item->uval - (slot << 16));
    if (edpart_nearest_type != NULL) {
        if (control == 9999) {
            edpart_nearest_type->sound_type[slot] = -1;
        } else {
            edpart_nearest_type->sound_type[slot] = control;
        }
    }
    for (i = 0; i < MAX_PART_EMITS; i++) {
        if (part_emits[i].type == edpart_nearest_emit->type) {
            part_emits[i].sounds = 0;
            for (j = 0; i < 4; j++) {
                if (part_types[part_emits[i].type].sound_id[j] != -1 &&
                    part_types[part_emits[i].type].sound_type[j] != 0) {
                    part_emits[i].sounds = 1;
                    break;
                }
            }
        }
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

// FUNCTION: BIONICLE 0x507ff0
void edpartCancelSoundIDMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_soundid_menu);
    edpart_soundid_menu = NULL;
}

/* Lists the sounds a sound slot can play. */
// FUNCTION: BIONICLE 0x508010
void edpartSoundIDMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    int sel;

    if (edpart_nearest_type != NULL) {
        edpart_soundid_menu = eduiMenuCreate(70, 70, 250, 200, ed_fnt, edpartCancelSoundIDMenu, "Sound ID");
        if (edpart_soundid_menu != NULL) {
            eduiMenuAddItem(edpart_soundid_menu,
                            eduiItemCheckCreate((item->uval << 16) + 9999, &edblack,
                                                edpart_nearest_type->sound_id[item->uval] == -1, 0, edpartSetSoundID,
                                                "NONE"));
            for (i = 0; i < 1020; i++) {
                if (g_soundInfo[i].name != NULL) {
                    sel = edpart_nearest_type->sound_id[item->uval] == i;
                    eduiMenuAddItem(edpart_soundid_menu,
                                    eduiItemCheckCreate((item->uval << 16) + i, &edblack, sel, 1, edpartSetSoundID,
                                                        g_soundInfo[i].name));
                    if (sel == 1) {
                        edpart_soundid_menu->curr = edui_last_item;
                    }
                }
            }
            eduiMenuAttach(menu, edpart_soundid_menu);
            edpart_soundid_menu->x = menu->x + 10;
            edpart_soundid_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x508150
void edpartCancelSoundControlMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_soundcontrol_menu);
    edpart_soundcontrol_menu = NULL;
}

/* How the sound slot is triggered. */
// FUNCTION: BIONICLE 0x508170
void edpartSoundControlMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_soundcontrol_menu =
            eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelSoundControlMenu, "Sound Control");
        if (edpart_soundcontrol_menu != NULL) {
            eduiMenuAddItem(edpart_soundcontrol_menu,
                            eduiItemCheckCreate(item->uval << 16, &edblack,
                                                edpart_nearest_type->sound_type[item->uval] == 0, 1,
                                                edpartSetSoundControl, "Off"));
            if (edui_last_item->highlight & 1) {
                edpart_soundcontrol_menu->curr = edui_last_item;
            }
            eduiMenuAddItem(edpart_soundcontrol_menu,
                            eduiItemCheckCreate((item->uval << 16) + 1, &edblack,
                                                edpart_nearest_type->sound_type[item->uval] == 1, 1,
                                                edpartSetSoundControl, "On Edge"));
            if (edui_last_item->highlight & 1) {
                edpart_soundcontrol_menu->curr = edui_last_item;
            }
            eduiMenuAddItem(edpart_soundcontrol_menu,
                            eduiItemCheckCreate((item->uval << 16) + 2, &edblack,
                                                edpart_nearest_type->sound_type[item->uval] == 2, 1,
                                                edpartSetSoundControl, "Off Edge"));
            if (edui_last_item->highlight & 1) {
                edpart_soundcontrol_menu->curr = edui_last_item;
            }
            eduiMenuAddItem(edpart_soundcontrol_menu,
                            eduiItemCheckCreate((item->uval << 16) + 3, &edblack,
                                                edpart_nearest_type->sound_type[item->uval] == 3, 1,
                                                // STRING: BIONICLE 0x5dc418
                                                edpartSetSoundControl, "Per PART"));
            if (edui_last_item->highlight & 1) {
                edpart_soundcontrol_menu->curr = edui_last_item;
            }
            eduiMenuAddItem(edpart_soundcontrol_menu,
                            eduiItemCheckCreate((item->uval << 16) + 4, &edblack,
                                                edpart_nearest_type->sound_type[item->uval] == 4, 1,
                                                edpartSetSoundControl, "Continuous"));
            if (edui_last_item->highlight & 1) {
                edpart_soundcontrol_menu->curr = edui_last_item;
            }
            eduiMenuAttach(menu, edpart_soundcontrol_menu);
            edpart_soundcontrol_menu->x = menu->x + 10;
            edpart_soundcontrol_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x5083a0
void edpartCancelSoundXMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_soundx_menu);
    edpart_soundx_menu = NULL;
}

/* One sound slot's sound and control. */
// FUNCTION: BIONICLE 0x5083c0
void edpartSoundXMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char title[16];

    if (edpart_nearest_type != NULL) {
        sprintf(title, "Sound %d Menu", (int)(item->uval + 1));
        edpart_soundx_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelSoundXMenu, title);
        if (edpart_soundx_menu != NULL) {
            eduiMenuAddItem(edpart_soundx_menu, eduiItemSelCreate(item->uval, &edblack, 0, 0, edpartSoundIDMenu, "Sound ID..."));
            eduiMenuAddItem(edpart_soundx_menu,
                            eduiItemSelCreate(item->uval, &edblack, 0, 0, edpartSoundControlMenu, "Sound Control..."));
            eduiMenuAttach(menu, edpart_soundx_menu);
            edpart_soundx_menu->x = menu->x + 10;
            edpart_soundx_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x5084c0
void edpartCancelSoundsMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_sounds_menu);
    edpart_sounds_menu = NULL;
}

/* The four sound slots of the current type. */
// FUNCTION: BIONICLE 0x5084e0
void edpartSoundsMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char title[16];
    int i;

    if (edpart_nearest_type != NULL) {
        edpart_sounds_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelSoundsMenu, "Attached Sounds");
        if (edpart_sounds_menu != NULL) {
            for (i = 0; i < 4; i++) {
                sprintf(title, "Sound %d...", i + 1);
                eduiMenuAddItem(edpart_sounds_menu, eduiItemSelCreate(i, &edblack, 0, 0, edpartSoundXMenu, title));
            }
            eduiMenuAttach(menu, edpart_sounds_menu);
            edpart_sounds_menu->x = menu->x + 10;
            edpart_sounds_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x5085c0
void edpartCancelCutOffMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_cutoff_menu);
    edpart_cutoff_menu = NULL;
}

/* One slider: the radius within which the type's parts are drawn. */
// FUNCTION: BIONICLE 0x5085e0
void edpartCutOffMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        // STRING: BIONICLE 0x5dc4a0
        edpart_cutoff_menu = eduiMenuCreate(70, 70, 250, 200, ed_fnt, edpartCancelCutOffMenu, "Radii");
        if (edpart_cutoff_menu != NULL) {
            eduiMenuAddItem(edpart_cutoff_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeCutOff, 0.0f, edpart_superscale * 25.0f,
                                                 edpart_nearest_type->cutoff, "CutOff Rad"));
            eduiMenuAttach(menu, edpart_cutoff_menu);
            edpart_cutoff_menu->x = menu->x + 10;
            edpart_cutoff_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x5086a0
void edpartChangeVarEmit(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        if (item->uval == 0) {
            edpart_nearest_type->varemit.x = ((EDUIITEM_SLIDER *)item)->actval;
        } else if (item->uval == 1) {
            edpart_nearest_type->varemit.y = ((EDUIITEM_SLIDER *)item)->actval;
        } else if (item->uval == 2) {
            edpart_nearest_type->varemit.z = ((EDUIITEM_SLIDER *)item)->actval;
        }
    }
}

// FUNCTION: BIONICLE 0x5086e0
void edpartCancelVarEmitMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_varemit_menu);
    edpart_varemit_menu = NULL;
}

/* Three sliders: the random variation of where parts are emitted. */
// FUNCTION: BIONICLE 0x508700
void edpartVarEmitMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_varemit_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelVarEmitMenu, "Emitter Variation");
        if (edpart_varemit_menu != NULL) {
            eduiMenuAddItem(edpart_varemit_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeVarEmit, 0.0f, edpart_superscale * 5.0f,
                                                 edpart_nearest_type->varemit.x, "Rand Emit X"));
            eduiMenuAddItem(edpart_varemit_menu,
                            eduiItemSliderCreate(1, &edblack, 0, edpartChangeVarEmit, 0.0f, edpart_superscale * 5.0f,
                                                 edpart_nearest_type->varemit.y, "Rand Emit Y"));
            eduiMenuAddItem(edpart_varemit_menu,
                            eduiItemSliderCreate(2, &edblack, 0, edpartChangeVarEmit, 0.0f, edpart_superscale * 5.0f,
                                                 edpart_nearest_type->varemit.z, "Rand Emit Z"));
            eduiMenuAttach(menu, edpart_varemit_menu);
            edpart_varemit_menu->x = menu->x + 10;
            edpart_varemit_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x508860
void edpartApplyInstanceRot(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        if (item->uval == 0) {
            edpart_nearest_type->instancerotx = (int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
        } else if (item->uval == 1) {
            edpart_nearest_type->instanceroty = (int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
        } else if (item->uval == 2) {
            edpart_nearest_type->instancerotz = (int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
        }
    }
}

// FUNCTION: BIONICLE 0x5088c0
void edpartApplyInstanceVarRot(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        if (item->uval == 0) {
            edpart_nearest_type->instancevarrotx = (int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
        } else if (item->uval == 1) {
            edpart_nearest_type->instancevarroty = (int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
        } else if (item->uval == 2) {
            edpart_nearest_type->instancevarrotz = (int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
        }
    }
}

// FUNCTION: BIONICLE 0x508920
void edpartCancelInstanceOrientMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_instorient_menu);
    edpart_instorient_menu = NULL;
}

/* Six sliders: the base rotation of an instance and its random variation, in degrees. */
// FUNCTION: BIONICLE 0x508940
void edpartInstanceOrientMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_instorient_menu =
            // STRING: BIONICLE 0x5dc564
            eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelInstanceOrientMenu, "Instance Orientation");
        if (edpart_instorient_menu != NULL) {
            eduiMenuAddItem(edpart_instorient_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartApplyInstanceRot, edpart_superscale * -180.0f,
                                                 edpart_superscale * 360.0f,
                                                 edpart_nearest_type->instancerotx * 0.0054931640625f,
                                                 // STRING: BIONICLE 0x5dc554
                                                 "Base Rotation X"));
            eduiItemSliderSetFmt(edui_last_item, "(%1.01f)");
            eduiItemSliderSetGranularity(edui_last_item, 0.1f);
            eduiMenuAddItem(edpart_instorient_menu,
                            eduiItemSliderCreate(1, &edblack, 0, edpartApplyInstanceRot, edpart_superscale * -180.0f,
                                                 edpart_superscale * 360.0f,
                                                 edpart_nearest_type->instanceroty * 0.0054931640625f,
                                                 // STRING: BIONICLE 0x5dc538
                                                 "Base Rotation Y"));
            eduiItemSliderSetFmt(edui_last_item, "(%1.01f)");
            eduiItemSliderSetGranularity(edui_last_item, 0.1f);
            eduiMenuAddItem(edpart_instorient_menu,
                            eduiItemSliderCreate(2, &edblack, 0, edpartApplyInstanceRot, edpart_superscale * -180.0f,
                                                 edpart_superscale * 360.0f,
                                                 edpart_nearest_type->instancerotz * 0.0054931640625f,
                                                 // STRING: BIONICLE 0x5dc528
                                                 "Base Rotation Z"));
            eduiItemSliderSetFmt(edui_last_item, "(%1.01f)");
            eduiItemSliderSetGranularity(edui_last_item, 0.1f);
            eduiMenuAddItem(edpart_instorient_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartApplyInstanceVarRot, 0.0f,
                                                 edpart_superscale * 180.0f,
                                                 edpart_nearest_type->instancevarrotx * 0.0054931640625f,
                                                 // STRING: BIONICLE 0x5dc510
                                                 "Rotation Variation X"));
            eduiItemSliderSetFmt(edui_last_item, "(%1.01f)");
            eduiItemSliderSetGranularity(edui_last_item, 0.1f);
            eduiMenuAddItem(edpart_instorient_menu,
                            eduiItemSliderCreate(1, &edblack, 0, edpartApplyInstanceVarRot, 0.0f,
                                                 edpart_superscale * 180.0f,
                                                 edpart_nearest_type->instancevarroty * 0.0054931640625f,
                                                 // STRING: BIONICLE 0x5dc4f8
                                                 "Rotation Variation Y"));
            eduiItemSliderSetFmt(edui_last_item, "(%1.01f)");
            eduiItemSliderSetGranularity(edui_last_item, 0.1f);
            eduiMenuAddItem(edpart_instorient_menu,
                            eduiItemSliderCreate(2, &edblack, 0, edpartApplyInstanceVarRot, 0.0f,
                                                 edpart_superscale * 180.0f,
                                                 edpart_nearest_type->instancevarrotz * 0.0054931640625f,
                                                 // STRING: BIONICLE 0x5dc4e0
                                                 "Rotation Variation Z"));
            eduiItemSliderSetFmt(edui_last_item, "(%1.01f)");
            eduiItemSliderSetGranularity(edui_last_item, 0.1f);
            eduiMenuAttach(menu, edpart_instorient_menu);
            edpart_instorient_menu->x = menu->x + 10;
            edpart_instorient_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x508ce0
void edpartChangeVarStart(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        if (item->uval == 0) {
            edpart_nearest_type->varstart.x = ((EDUIITEM_SLIDER *)item)->actval;
        } else if (item->uval == 1) {
            edpart_nearest_type->varstart.y = ((EDUIITEM_SLIDER *)item)->actval;
        } else if (item->uval == 2) {
            edpart_nearest_type->varstart.z = ((EDUIITEM_SLIDER *)item)->actval;
        }
    }
}

// FUNCTION: BIONICLE 0x508d20
void edpartCancelVarStartMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_varstart_menu);
    edpart_varstart_menu = NULL;
}

/* Three sliders: the random variation of where parts start. */
// FUNCTION: BIONICLE 0x508d40
void edpartVarStartMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_varstart_menu = eduiMenuCreate(70, 70, 180, 300, ed_fnt, edpartCancelVarStartMenu, "Random Start");
        if (edpart_varstart_menu != NULL) {
            eduiMenuAddItem(edpart_varstart_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeVarStart, 0.0f, edpart_superscale * 5.0f,
                                                 edpart_nearest_type->varstart.x, "Rand Start X"));
            eduiMenuAddItem(edpart_varstart_menu,
                            eduiItemSliderCreate(1, &edblack, 0, edpartChangeVarStart, 0.0f, edpart_superscale * 5.0f,
                                                 edpart_nearest_type->varstart.y, "Rand Start Y"));
            eduiMenuAddItem(edpart_varstart_menu,
                            eduiItemSliderCreate(2, &edblack, 0, edpartChangeVarStart, 0.0f, edpart_superscale * 5.0f,
                                                 edpart_nearest_type->varstart.z, "Rand Start Z"));
            eduiMenuAttach(menu, edpart_varstart_menu);
            edpart_varstart_menu->x = menu->x + 10;
            edpart_varstart_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x508ea0
void edpartSetSuperScale(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_superscale = (int)((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x508ec0
void edpartCancelScaleEffectMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_scaleeffect_menu);
    edpart_scaleeffect_menu = NULL;
}

/* One slider: the scale the other menus' sliders work at. */
// FUNCTION: BIONICLE 0x508ee0
void edpartScaleEffectMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_scaleeffect_menu = eduiMenuCreate(70, 70, 180, 300, ed_fnt, edpartCancelScaleEffectMenu, "Super Scale");
    if (edpart_scaleeffect_menu != NULL) {
        eduiMenuAddItem(edpart_scaleeffect_menu,
                        eduiItemSliderCreateInt(0, &edblack, 0, edpartSetSuperScale, 1, 99, edpart_superscale,
                                                "Super Scale"));
        eduiMenuAttach(menu, edpart_scaleeffect_menu);
        edpart_scaleeffect_menu->x = menu->x + 10;
        edpart_scaleeffect_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x508f80
void edpartSetFlag(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        if (item->highlight & 1) {
            edpart_nearest_type->flags |= item->uval;
        } else {
            edpart_nearest_type->flags &= ~item->uval;
        }
    }
}

// FUNCTION: BIONICLE 0x508fc0
void edpartChangeOnTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->ival_on = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x508fe0
void edpartChangeRandomOnTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->ival_on_ran = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x509000
void edpartChangeOffTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->ival_off = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x509020
void edpartChangeRandomOffTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->ival_off_ran = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x509040
void edpartCancelEmitTimeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_emittime_menu);
    edpart_emittime_menu = NULL;
}

/* The emitter's on and off times. */
// FUNCTION: BIONICLE 0x509060
void edpartEmitTimeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_emittime_menu = eduiMenuCreate(70, 70, 260, 300, ed_fnt, edpartCancelEmitTimeMenu, "Emitter Timing");
        if (edpart_emittime_menu != NULL) {
            eduiMenuAddItem(edpart_emittime_menu,
                            eduiItemToggleCreate(0x400000, &edblack, (edpart_nearest_type->flags >> 22) & 1, 1,
                                                 // STRING: BIONICLE 0x5dc5fc
                                                 edpartSetFlag, "Trigger effect inside cutoff"));
            eduiMenuAddItem(edpart_emittime_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeOnTime, 0.01f, edpart_superscale * 5.0f,
                                                 edpart_nearest_type->ival_on, "On Time"));
            eduiMenuAddItem(edpart_emittime_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeRandomOnTime, 0.0f,
                                                 edpart_superscale * 5.0f, edpart_nearest_type->ival_on_ran,
                                                 "Random On Time"));
            eduiMenuAddItem(edpart_emittime_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeOffTime, 0.0f, edpart_superscale * 5.0f,
                                                 edpart_nearest_type->ival_off, "Off Time"));
            eduiMenuAddItem(edpart_emittime_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeRandomOffTime, 0.0f,
                                                 edpart_superscale * 5.0f, edpart_nearest_type->ival_off_ran,
                                                 "Random Off Time"));
            eduiMenuAttach(menu, edpart_emittime_menu);
            edpart_emittime_menu->x = menu->x + 10;
            edpart_emittime_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x509240
void edpartChangeEmitVel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->speed = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x509260
void edpartCancelEmitVelMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_emitvel_menu);
    edpart_emitvel_menu = NULL;
}

/* One slider: the speed parts leave the emitter at. */
// FUNCTION: BIONICLE 0x509280
void edpartEmitVelMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_emitvel_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edpartCancelEmitVelMenu, "Emitter Vel");
        if (edpart_emitvel_menu != NULL) {
            eduiMenuAddItem(edpart_emitvel_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeEmitVel, -(edpart_superscale * 10.0f),
                                                 edpart_superscale * 20.0f, edpart_nearest_type->speed,
                                                 "Emitter Vel"));
            eduiMenuAttach(menu, edpart_emitvel_menu);
            edpart_emitvel_menu->x = menu->x + 10;
            edpart_emitvel_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x509350
void edpartChangeGrav(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->grav = ((EDUIITEM_SLIDER *)item)->actval * 2.0f;
    }
}

// FUNCTION: BIONICLE 0x509370
void edpartChangeBounce(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_nearest_type->bounce = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x509390
void edpartCancelGravMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_grav_menu);
    edpart_grav_menu = NULL;
}

/* Two sliders: gravity and bounce. */
// FUNCTION: BIONICLE 0x5093b0
void edpartGravMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_grav_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edpartCancelGravMenu, "Gravity");
        if (edpart_grav_menu != NULL) {
            eduiMenuAddItem(edpart_grav_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeGrav, edpart_superscale * -10.0f,
                                                 edpart_superscale * 20.0f, edpart_nearest_type->grav / 2.0f,
                                                 "Gravity"));
            eduiMenuAddItem(edpart_grav_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edpartChangeBounce, 0.0f, (float)edpart_superscale,
                                                 // STRING: BIONICLE 0x5dc638
                                                 edpart_nearest_type->bounce, "Bounce"));
            eduiMenuAttach(menu, edpart_grav_menu);
            edpart_grav_menu->x = menu->x + 10;
            edpart_grav_menu->y = menu->y + 40;
        }
    }
}

/* Saves a list of types (and, for the level list, the emitters) to a file; 1 when it opened. */
// FUNCTION: BIONICLE 0x5094d0
int edpartSaveEffects(char *file, char list) {
    char empty[16];
    NUHSPECIAL spec;
    int ecount;
    int count;
    int i;
    int j;

    ecount = 0;
    count = 0;
    memset(empty, 0, 16);
    for (i = 0; i < MAX_PART_TYPES; i++) {
        if (part_types[i].id[0] != '\0' && part_types[i].listid == list) {
            count++;
        }
    }
    EdFileSetMedia(1);
    if (EdFileOpen(file, 1)) {
        EdFileWriteInt(0xf);
        EdFileWriteInt(count);
        for (i = 0; i < MAX_PART_TYPES; i++) {
            if (part_types[i].id[0] != '\0' && part_types[i].listid == list) {
                EdFileWrite(&part_types[i], 16);
                for (j = 0; j < 8; j++) {
                    EdFileWriteUnsignedChar(part_types[i].objectscene[j]);
                }
                for (j = 0; j < 8; j++) {
                    if (part_types[i].object[j] != -1) {
                        if (part_types[i].object[j] == 9999) {
                            EdFileWrite("NULL instance", 16);
                        } else if (part_types[i].objectscene[j] == 0) {
                            NuGScnGetSpecial(&spec, edbits_base_scene, part_types[i].object[j]);
                            EdFileWrite(NuSpecialGetName(&spec), 16);
                        } else if (part_types[i].objectscene[j] == 1) {
                            NuGScnGetSpecial(&spec, edbits_things_scene, part_types[i].object[j]);
                            EdFileWrite(NuSpecialGetName(&spec), 16);
                        } else {
                            EdFileWrite(empty, 16);
                        }
                    } else {
                        EdFileWrite(empty, 16);
                    }
                }
                EdFileWriteUnsignedChar(part_types[i].objectdistribution);
                EdFileWriteFloat(part_types[i].maxlife);
                EdFileWriteFloat(part_types[i].ranmaxlife);
                EdFileWriteFloat(part_types[i].speed);
                EdFileWriteFloat(part_types[i].grav);
                EdFileWriteFloat(part_types[i].persec);
                EdFileWriteFloat(part_types[i].bounce);
                EdFileWrite(&part_types[i].varstart, 12);
                EdFileWrite(&part_types[i].varemit, 12);
                EdFileWriteFloat(part_types[i].ival_on);
                EdFileWriteFloat(part_types[i].ival_on_ran);
                EdFileWriteFloat(part_types[i].ival_off);
                EdFileWriteFloat(part_types[i].ival_off_ran);
                EdFileWriteInt(part_types[i].instancerotx);
                EdFileWriteInt(part_types[i].instanceroty);
                EdFileWriteInt(part_types[i].instancerotz);
                EdFileWriteInt(part_types[i].instancevarrotx);
                EdFileWriteInt(part_types[i].instancevarroty);
                EdFileWriteInt(part_types[i].instancevarrotz);
                EdFileWriteInt(part_types[i].flags);
                if (part_types[i].trail1_debris != -1) {
                    EdFileWrite(debtab[part_types[i].trail1_debris], 16);
                } else {
                    EdFileWrite(empty, 16);
                }
                if (part_types[i].trail2_debris != -1) {
                    EdFileWrite(debtab[part_types[i].trail2_debris], 16);
                } else {
                    EdFileWrite(empty, 16);
                }
                if (part_types[i].emitter_debris != -1) {
                    EdFileWrite(debtab[part_types[i].emitter_debris], 16);
                } else {
                    EdFileWrite(empty, 16);
                }
                EdFileWriteFloat(part_types[i].trail1_debris_persec);
                EdFileWriteFloat(part_types[i].trail2_debris_persec);
                if (part_types[i].die_debris != -1) {
                    EdFileWrite(debtab[part_types[i].die_debris], 16);
                } else {
                    EdFileWrite(empty, 16);
                }
                if (part_types[i].impact_debris != -1) {
                    EdFileWrite(debtab[part_types[i].impact_debris], 16);
                } else {
                    EdFileWrite(empty, 16);
                }
                if (part_types[i].impact_part != -1) {
                    EdFileWrite(&part_types[part_types[i].impact_part], 16);
                } else {
                    EdFileWrite(empty, 16);
                }
                for (j = 0; j < 4; j++) {
                    if (part_types[i].sound_id[j] != -1) {
                        EdFileWrite(g_soundInfo[part_types[i].sound_id[j]].name, 16);
                    } else {
                        EdFileWrite(empty, 16);
                    }
                }
                for (j = 0; j < 4; j++) {
                    EdFileWriteUnsignedChar(part_types[i].sound_type[j]);
                }
                EdFileWriteFloat(part_types[i].cutoff);
                EdFileWriteFloat(part_types[i].tintr);
                EdFileWriteFloat(part_types[i].tintg);
                EdFileWriteFloat(part_types[i].tintb);
            }
        }
        if (list == 1) {
            for (i = 0; i < MAX_PART_EMITS; i++) {
                if (part_emits[i].type != -1 && part_emits[i].repeats == 0) {
                    ecount++;
                }
            }
            EdFileWriteInt(ecount);
            for (i = 0; i < MAX_PART_EMITS; i++) {
                if (part_emits[i].type != -1) {
                    EdFileWrite(&part_emits[i].pos, 12);
                    EdFileWrite(part_emits[i].type_name, 16);
                    EdFileWriteUnsignedShort(part_emits[i].emitrotx);
                    EdFileWriteUnsignedShort(part_emits[i].emitroty);
                    EdFileWriteUnsignedShort(part_emits[i].emitrotz);
                    EdFileWriteUnsignedShort(part_emits[i].trigger_type);
                    EdFileWriteUnsignedShort(part_emits[i].trigger_id);
                }
            }
        } else {
            EdFileWriteInt(0);
        }
        EdFileClose();
        return 1;
    }
    return 0;
}

/* Saves both lists to their files, with a backup of each file first. */
// FUNCTION: BIONICLE 0x509a00
void edpartFileSaveEffects(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char dir_a[256];
    char ext_a[256];
    char name_a[256];
    char dir_b[256];
    char ext_b[256];
    char name_b[256];
    char fullname[256];
    char bakname[256];
    int general_ok;
    int level_ok;
    int backup_a;
    int backup_b;

    backup_a = 1;
    backup_b = 1;
    if (edbits_general_save_directory[0] == '\0') {
        sprintf(dir_a, ".");
    } else {
        strcpy(dir_a, edbits_general_save_directory);
    }
    if (edbits_general_save_name[0] == '\0') {
        // STRING: BIONICLE 0x5dc700
        sprintf(name_a, "part");
    } else {
        strcpy(name_a, edbits_general_save_name);
    }
    if (edbits_general_save_extension[0] == '\0') {
        // STRING: BIONICLE 0x5dc6fc
        sprintf(ext_a, "par");
    } else {
        strcpy(ext_a, edbits_general_save_extension);
    }
    if (edbits_level_save_directory[0] == '\0') {
        sprintf(dir_b, ".");
    } else {
        strcpy(dir_b, edbits_level_save_directory);
    }
    if (edbits_level_save_name[0] == '\0') {
        sprintf(name_b, "part");
    } else {
        strcpy(name_b, edbits_level_save_name);
    }
    if (edbits_level_save_extension[0] == '\0') {
        sprintf(ext_b, "par");
    } else {
        strcpy(ext_b, edbits_level_save_extension);
    }
    sprintf(fullname, "%s\\%s.%s", dir_a, name_a, ext_a);
    sprintf(bakname, "%s\\%s.%s.bak", dir_a, name_a, ext_a);
    if (edbits_override_backups == 0) {
        backup_a = EdFileBackup(fullname, bakname);
    }
    general_ok = edpartSaveEffects(fullname, 0);
    sprintf(fullname, "%s\\%s.%s", dir_b, name_b, ext_b);
    sprintf(bakname, "%s\\%s.%s.bak", dir_b, name_b, ext_b);
    if (edbits_override_backups == 0) {
        backup_b = EdFileBackup(fullname, bakname);
    }
    level_ok = edpartSaveEffects(fullname, 1);
    if (general_ok) {
        if (backup_a && level_ok == 0) {
            // STRING: BIONICLE 0x5dc674
            edpartMessageMenu(0, menu, "Level Save Failed");
        } else if (backup_a && level_ok && backup_b) {
            edpartMessageMenu(1, menu, "Saved OK");
        } else if (level_ok) {
            if (backup_a) {
                // STRING: BIONICLE 0x5dc6cc
                edpartMessageMenu(0, menu, "Saved OK - Level Backup Failed");
            } else if (backup_b) {
                // STRING: BIONICLE 0x5dc6a8
                edpartMessageMenu(0, menu, "Saved OK - General Backup Failed");
            } else {
                // STRING: BIONICLE 0x5dc688
                edpartMessageMenu(0, menu, "Saved OK - Both Backups Failed");
            }
        } else {
            edpartMessageMenu(0, menu, "Level Save Failed");
        }
    } else if (level_ok) {
        // STRING: BIONICLE 0x5dc660
        edpartMessageMenu(0, menu, "General Save Failed");
    } else {
        // STRING: BIONICLE 0x5dc64c
        edpartMessageMenu(0, menu, "Both Saves Failed");
    }
}

/* Saves the general list to its file, with a backup of the file first. */
// FUNCTION: BIONICLE 0x509d30
void edpartFileSaveEffectsGeneral(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char dir_a[256];
    char ext_a[256];
    char name_a[256];
    char fullname[256];
    char bakname[256];
    int backup;

    backup = 1;
    if (edbits_general_save_directory[0] == '\0') {
        sprintf(dir_a, ".");
    } else {
        strcpy(dir_a, edbits_general_save_directory);
    }
    if (edbits_general_save_name[0] == '\0') {
        sprintf(name_a, "part");
    } else {
        strcpy(name_a, edbits_general_save_name);
    }
    if (edbits_general_save_extension[0] == '\0') {
        sprintf(ext_a, "par");
    } else {
        strcpy(ext_a, edbits_general_save_extension);
    }
    sprintf(fullname, "%s\\%s.%s", dir_a, name_a, ext_a);
    sprintf(bakname, "%s\\%s.%s.bak", dir_a, name_a, ext_a);
    if (edbits_override_backups == 0) {
        backup = EdFileBackup(fullname, bakname);
    }
    if (edpartSaveEffects(fullname, 0)) {
        if (backup) {
            edpartMessageMenu(1, menu, "Saved OK");
        } else {
            edpartMessageMenu(0, menu, "Saved OK - Backup Failed");
        }
    } else {
        // STRING: BIONICLE 0x5dc708
        edpartMessageMenu(0, menu, "Save Failed");
    }
}

/* Saves the level list to its file, with a backup of the file first. */
// FUNCTION: BIONICLE 0x509ec0
void edpartFileSaveEffectsLevel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char dir_b[256];
    char ext_b[256];
    char name_b[256];
    char fullname[256];
    char bakname[256];
    int backup;

    backup = 1;
    if (edbits_level_save_directory[0] == '\0') {
        sprintf(dir_b, ".");
    } else {
        strcpy(dir_b, edbits_level_save_directory);
    }
    if (edbits_level_save_name[0] == '\0') {
        sprintf(name_b, "part");
    } else {
        strcpy(name_b, edbits_level_save_name);
    }
    if (edbits_level_save_extension[0] == '\0') {
        sprintf(ext_b, "par");
    } else {
        strcpy(ext_b, edbits_level_save_extension);
    }
    sprintf(fullname, "%s\\%s.%s", dir_b, name_b, ext_b);
    sprintf(bakname, "%s\\%s.%s.bak", dir_b, name_b, ext_b);
    if (edbits_override_backups == 0) {
        backup = EdFileBackup(fullname, bakname);
    }
    if (edpartSaveEffects(fullname, 1)) {
        if (backup) {
            edpartMessageMenu(1, menu, "Saved OK");
        } else {
            edpartMessageMenu(0, menu, "Saved OK - Backup Failed");
        }
    } else {
        edpartMessageMenu(0, menu, "Save Failed");
    }
}

/* Reads one type from the file, filling in what older file versions lack. */
// FUNCTION: BIONICLE 0x50a110
void edpartLoadSingleType(PART_TYPEDESC *pt, int version, NUGSCN *base_scene) {
    int j;
    char name[16];
    char type;

    EdFileRead(pt, 16);
    if (version >= 6) {
        for (j = 0; j < 8; j++) {
            pt->objectscene[j] = EdFileReadChar();
        }
    } else if (version >= 2) {
        pt->objectscene[0] = EdFileReadChar();
        for (j = 1; j < 8; j++) {
            pt->objectscene[j] = -1;
        }
    } else {
        pt->objectscene[0] = 0;
        for (j = 1; j < 8; j++) {
            pt->objectscene[j] = -1;
        }
    }
    if (version >= 6) {
        for (j = 0; j < 8; j++) {
            EdFileRead(name, 16);
            if (pt->objectscene[j] == 0) {
                pt->object[j] = edpartLookupObjectInScene(name, base_scene);
            } else if (pt->objectscene[j] == 1) {
                pt->object[j] = edpartLookupObjectInScene(name, edbits_things_scene);
            } else {
                pt->object[j] = -1;
            }
        }
    } else {
        EdFileRead(name, 16);
        if (pt->objectscene[0] == 0) {
            pt->object[0] = edpartLookupObjectInScene(name, base_scene);
        } else if (pt->objectscene[0] == 1) {
            pt->object[0] = edpartLookupObjectInScene(name, edbits_things_scene);
        } else {
            pt->object[0] = -1;
        }
    }
    pt->objectcount = 0;
    for (j = 0; j < 8; j++) {
        if (pt->object[j] != -1 && pt->object[j] != 9999) {
            pt->objectcount++;
        }
    }
    if (version >= 6) {
        pt->objectdistribution = EdFileReadChar();
    } else {
        pt->objectdistribution = 0;
    }
    pt->maxlife = EdFileReadFloat();
    if (version >= 14) {
        pt->ranmaxlife = EdFileReadFloat();
    } else {
        pt->ranmaxlife = 0.0f;
    }
    pt->speed = EdFileReadFloat();
    pt->grav = EdFileReadFloat();
    pt->persec = EdFileReadFloat();
    if (version >= 8) {
        pt->bounce = EdFileReadFloat();
    } else {
        pt->bounce = 0.75f;
    }
    pt->varstart.x = EdFileReadFloat();
    pt->varstart.y = EdFileReadFloat();
    pt->varstart.z = EdFileReadFloat();
    pt->varemit.x = EdFileReadFloat();
    pt->varemit.y = EdFileReadFloat();
    pt->varemit.z = EdFileReadFloat();
    pt->ival_on = EdFileReadFloat();
    pt->ival_on_ran = EdFileReadFloat();
    pt->ival_off = EdFileReadFloat();
    pt->ival_off_ran = EdFileReadFloat();
    if (version >= 13) {
        pt->instancerotx = EdFileReadInt();
        pt->instanceroty = EdFileReadInt();
        pt->instancerotz = EdFileReadInt();
        pt->instancevarrotx = EdFileReadInt();
        pt->instancevarroty = EdFileReadInt();
        pt->instancevarrotz = EdFileReadInt();
    } else {
        pt->instancerotx = EdFileReadShort();
        pt->instanceroty = EdFileReadShort();
        pt->instancerotz = EdFileReadShort();
        pt->instancevarrotx = EdFileReadShort();
        pt->instancevarroty = EdFileReadShort();
        pt->instancevarrotz = EdFileReadShort();
    }
    pt->flags = EdFileReadInt();
    if (pt->object[0] == 9999) {
        pt->flags |= 0x10;
    }
    if (version >= 9) {
        EdFileRead(name, 16);
        pt->trail1_debris = LookupDebrisEffect(name);
        EdFileRead(name, 16);
        pt->trail2_debris = LookupDebrisEffect(name);
        EdFileRead(name, 16);
        pt->emitter_debris = LookupDebrisEffect(name);
        pt->trail1_debris_persec = EdFileReadFloat();
        pt->trail2_debris_persec = EdFileReadFloat();
    } else if (version >= 5) {
        EdFileRead(name, 16);
        pt->trail1_debris = LookupDebrisEffect(name);
        pt->trail2_debris = -1;
        EdFileRead(name, 16);
        pt->emitter_debris = LookupDebrisEffect(name);
        pt->trail1_debris_persec = EdFileReadFloat();
        pt->trail2_debris_persec = 60.0f;
    } else if (version >= 3) {
        pt->trail1_debris = -1;
        pt->trail2_debris = -1;
        pt->emitter_debris = -1;
        type = EdFileReadChar();
        EdFileRead(name, 16);
        if (type == 0) {
            pt->trail1_debris = LookupDebrisEffect(name);
        } else if (type == 1) {
            pt->emitter_debris = LookupDebrisEffect(name);
        }
        pt->trail1_debris_persec = EdFileReadFloat();
        pt->trail2_debris_persec = 60.0f;
    } else {
        pt->trail1_debris = -1;
        pt->trail2_debris = -1;
        pt->emitter_debris = -1;
        pt->trail1_debris_persec = 60.0f;
        pt->trail2_debris_persec = 60.0f;
    }
    if (version >= 4) {
        EdFileRead(name, 16);
        pt->die_debris = LookupDebrisEffect(name);
        EdFileRead(name, 16);
        pt->impact_debris = LookupDebrisEffect(name);
    } else {
        pt->impact_debris = -1;
        pt->die_debris = -1;
    }
    if (version >= 12) {
        EdFileRead(pt->impact_part_name, 16);
        pt->impact_part = PARTLookupType(pt->impact_part_name);
    } else {
        pt->impact_part_name[0] = '\0';
        pt->impact_part = -1;
    }
    if (version >= 7) {
        for (j = 0; j < 4; j++) {
            EdFileRead(name, 16);
            pt->sound_id[j] = GetSfxIdN(name, 16);
        }
        for (j = 0; j < 4; j++) {
            pt->sound_type[j] = EdFileReadChar();
        }
    } else {
        for (j = 0; j < 4; j++) {
            pt->sound_id[j] = -1;
            pt->sound_type[j] = 0;
        }
    }
    if (version >= 10) {
        pt->cutoff = EdFileReadFloat();
    } else {
        pt->cutoff = 25.0f;
    }
    if (version >= 15) {
        pt->tintr = EdFileReadFloat();
        pt->tintg = EdFileReadFloat();
        pt->tintb = EdFileReadFloat();
    } else {
        pt->tintr = 1.0f;
        pt->tintg = 1.0f;
        pt->tintb = 1.0f;
    }
}

/* The first page nothing is loaded into, or -1 (name ours). */
static __inline int edpartFindFreePage(void) {
    int i;

    for (i = 1; i < 8; i++) {
        if (part_page_used[i] == 0) {
            return i;
        }
    }
    return -1;
}

/* Loads a file of types (and, for the level list, emitters) into a free page; the page, or -1. */
// FUNCTION: BIONICLE 0x50a710
int edpartLoadPage(char *file, char list, NUGSCN *base_scene) {
    int page;
    int version;
    int count;
    int skipped;
    int i;
    int j;
    int ecount;
    PART_TYPEDESC tmp;

    if (list == 0) {
        page = 0;
    } else {
        page = edpartFindFreePage();
        if (page == -1) {
            return -1;
        }
    }
    EdFileSetMedia(1);
    if (EdFileOpen(file, 0)) {
        EdFileSetReadWrongEndianess(1);
        version = EdFileReadInt();
        if (version < 1 || version > 15) {
            EdFileClose();
            return -1;
        }
        count = EdFileReadInt();
        i = 0;
        skipped = 0;
        if (part_types_used + count > MAX_PART_TYPES) {
            skipped = part_types_used + count - MAX_PART_TYPES;
            count -= skipped;
        }
        for (; count > 0; count--) {
            while (part_types[i].id[0] != '\0') {
                i++;
            }
            edpartLoadSingleType(&part_types[i], version, base_scene);
            if (part_types[i].id[0] != '\0') {
                part_types[i].pageid = page;
                part_types[i].listid = list;
                part_types_used++;
            }
        }
        for (; skipped > 0; skipped--) {
            edpartLoadSingleType(&tmp, version, base_scene);
        }
        ecount = EdFileReadInt();
        i = 0;
        if (part_emits_used + ecount > MAX_PART_EMITS) {
            ecount = MAX_PART_EMITS - part_emits_used;
        }
        NuEmptyFolded();
        for (; ecount > 0; ecount--) {
            while (part_emits[i].type != -1) {
                i++;
            }
            part_emits[i].pos.x = EdFileReadFloat();
            part_emits[i].pos.y = EdFileReadFloat();
            part_emits[i].pos.z = EdFileReadFloat();
            EdFileRead(part_emits[i].type_name, 16);
            part_emits[i].type = PARTLookupTypePageOnly(part_emits[i].type_name, page);
            part_emits[i].emitrotx = EdFileReadShort();
            part_emits[i].emitroty = EdFileReadShort();
            part_emits[i].emitrotz = EdFileReadShort();
            if (version >= 11) {
                part_emits[i].trigger_type = EdFileReadShort();
                part_emits[i].trigger_id = EdFileReadShort();
            } else {
                part_emits[i].trigger_type = 0;
                part_emits[i].trigger_id = 0;
            }
            part_emits[i].pageid = page;
            part_emits[i].sounds = 0;
            for (j = 0; j < 4; j++) {
                if (part_types[part_emits[i].type].sound_id[j] != -1 && part_types[part_emits[i].type].sound_type[j] != 0) {
                    part_emits[i].sounds = 1;
                    break;
                }
            }
            if (part_emits[i].type != -1) {
                part_emits_used++;
                PARTStartOffset(i, 0.0f);
                part_emits[i].active = 1;
            }
        }
        NuEmptyFolded();
        EdFileSetReadWrongEndianess(0);
        EdFileClose();
        edpartDetermineNearest(1.0f);
        part_page_used[page] = 1;
        if (page == 0) {
            part_page_on[0] = 1;
        }
        part_page_scene[page] = base_scene;
        if (list == 0) {
            edbits_part_general_page = page;
        } else if (list == 1) {
            edbits_anim_page = page;
        }
        return page;
    }
    return -1;
}

/* Clears every type, emitter and page, then loads the general and level lists from their files. */
// FUNCTION: BIONICLE 0x50abb0
void edpartFileLoadEffects(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char dir_a[256];
    char ext_a[256];
    char name_a[256];
    char fullname[256];
    char dir_b[256];
    char ext_b[256];
    char name_b[256];
    int i;
    int j;
    char pageid;

    ResetParts();
    memset(part_types, 0, sizeof(part_types));
    for (i = 0; i < MAX_PART_TYPES; i++) {
        for (j = 0; j < 8; j++) {
            part_types[i].object[j] = -1;
            part_types[i].objectscene[j] = -1;
        }
    }
    memset(part_emits, 0, sizeof(part_emits));
    part_types_used = 0;
    for (i = 0; i < MAX_PART_EMITS; i++) {
        part_emits[i].type = -1;
    }
    part_emits_used = 0;
    for (i = 0; i < 8; i++) {
        part_page_used[i] = 0;
        part_page_on[i] = 0;
    }
    part_platimpactcnt = 0;
    if (edbits_general_save_directory[0] == '\0') {
        sprintf(dir_a, ".");
    } else {
        strcpy(dir_a, edbits_general_save_directory);
    }
    if (edbits_general_save_name[0] == '\0') {
        sprintf(name_a, "part");
    } else {
        strcpy(name_a, edbits_general_save_name);
    }
    if (edbits_general_save_extension[0] == '\0') {
        sprintf(ext_a, "par");
    } else {
        strcpy(ext_a, edbits_general_save_extension);
    }
    if (edbits_level_save_directory[0] == '\0') {
        sprintf(dir_b, ".");
    } else {
        strcpy(dir_b, edbits_level_save_directory);
    }
    if (edbits_level_save_name[0] == '\0') {
        sprintf(name_b, "part");
    } else {
        strcpy(name_b, edbits_level_save_name);
    }
    if (edbits_level_save_extension[0] == '\0') {
        sprintf(ext_b, "par");
    } else {
        strcpy(ext_b, edbits_level_save_extension);
    }
    sprintf(fullname, "%s\\%s.%s", dir_a, name_a, ext_a);
    if (NuFileExists(fullname)) {
        edpartLoadPage(fullname, 0, edbits_things_scene);
    }
    sprintf(fullname, "%s\\%s.%s", dir_b, name_b, ext_b);
    if (NuFileExists(fullname)) {
        pageid = edpartLoadPage(fullname, 1, edbits_base_scene);
        for (i = 0; i < MAX_PART_EMITS; i++) {
            if (part_emits[i].type != -1 && part_emits[i].pageid == pageid) {
                part_emits[i].camdist = 9999.9f;
            }
        }
        part_page_on[pageid] = 1;
    }
    edpartMessageMenu(1, menu, "Loaded OK");
}

/* Moves the type being created between the general and level lists. */
// FUNCTION: BIONICLE 0x50af20
void edpartSwitchList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;

    parent = NULL;
    if (part_types[edpart_create_type].listid == 0) {
        part_types[edpart_create_type].listid = 1;
        part_types[edpart_create_type].pageid = 1;
    } else {
        part_types[edpart_create_type].listid = 0;
        part_types[edpart_create_type].pageid = 0;
    }
    edpart_effect_list = part_types[edpart_create_type].listid;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

// FUNCTION: BIONICLE 0x50af90
void edpartCancelDataMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_data_menu);
    edpart_data_menu = NULL;
}

/* Edit the name, copy, delete or move the current type; save and load the lists. */
// FUNCTION: BIONICLE 0x50afb0
void edpartDataMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_data_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelDataMenu, "Data Menu");
    if (edpart_data_menu != NULL) {
        if (edpart_create_type != -1) {
            eduiMenuAddItem(edpart_data_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartChangeNameMenu, "Type Name..."));
        } else {
            eduiMenuAddItem(edpart_data_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Type Name..."));
        }
        if (edpart_create_type != -1) {
            // STRING: BIONICLE 0x5dc7ac
            eduiMenuAddItem(edpart_data_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartCopyType, "Copy Type"));
            // STRING: BIONICLE 0x5dc7a0
            eduiMenuAddItem(edpart_data_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDeleteType, "Delete Type"));
            if (part_types[edpart_create_type].listid == 0) {
                eduiMenuAddItem(edpart_data_menu,
                                // STRING: BIONICLE 0x5dc788
                                eduiItemSelCreate(1, &edblack, 0, 0, edpartSwitchList, "Move Type to Level List"));
            } else {
                eduiMenuAddItem(edpart_data_menu,
                                // STRING: BIONICLE 0x5dc76c
                                eduiItemSelCreate(1, &edblack, 0, 0, edpartSwitchList, "Move Type to General List"));
            }
        } else {
            eduiMenuAddItem(edpart_data_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Copy Type"));
            eduiMenuAddItem(edpart_data_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Delete Type"));
            // STRING: BIONICLE 0x5dc760
            eduiMenuAddItem(edpart_data_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Move Type"));
        }
        eduiMenuAddItem(edpart_data_menu,
                        // STRING: BIONICLE 0x5dc74c
                        eduiItemSelCreate(1, &edblack, 0, 0, edpartFileSaveEffectsGeneral, "Save General List"));
        eduiMenuAddItem(edpart_data_menu,
                        // STRING: BIONICLE 0x5dc73c
                        eduiItemSelCreate(1, &edblack, 0, 0, edpartFileSaveEffectsLevel, "Save Level List"));
        // STRING: BIONICLE 0x5dc730
        eduiMenuAddItem(edpart_data_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartFileSaveEffects, "Save All"));
        // STRING: BIONICLE 0x5c9994
        eduiMenuAddItem(edpart_data_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartFileLoadEffects, "Load All"));
        eduiMenuAttach(menu, edpart_data_menu);
        edpart_data_menu->x = menu->x + 10;
        edpart_data_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50b230
void edpartCancelInstanceFlagsMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_instanceflags_menu);
    edpart_instanceflags_menu = NULL;
}

/* A toggle for each of the type's flag bits. */
// FUNCTION: BIONICLE 0x50b250
void edpartInstanceFlagsMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int ix;

    if (edpart_nearest_type != NULL) {
        edpart_instanceflags_menu =
            // STRING: BIONICLE 0x5dc92c
            eduiMenuCreate(70, 70, 300, 250, ed_fnt, edpartCancelInstanceFlagsMenu, "Instance Flags");
        if (edpart_instanceflags_menu != NULL) {
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(1, &edblack, edpart_nearest_type->flags & 1, 1, edpartSetFlag,
                                                 // STRING: BIONICLE 0x5dc918
                                                 "Die when stopped"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(2, &edblack, (edpart_nearest_type->flags >> 1) & 1, 2, edpartSetFlag,
                                                 // STRING: BIONICLE 0x5dc900
                                                 "Collide with Characters"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(4, &edblack, (edpart_nearest_type->flags >> 2) & 1, 3, edpartSetFlag,
                                                 // STRING: BIONICLE 0x5dc8e0
                                                 "Interact only with Active Chars"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(8, &edblack, (edpart_nearest_type->flags >> 3) & 1, 4, edpartSetFlag,
                                                 // STRING: BIONICLE 0x5dc8cc
                                                 "Damage Characters"));
            ix = 5;
            if (edpart_nearest_type->object[0] != 9999) {
                eduiMenuAddItem(edpart_instanceflags_menu,
                                eduiItemToggleCreate(0x10, &edblack, (edpart_nearest_type->flags >> 4) & 1, ix,
                                                     // STRING: BIONICLE 0x5dc8b0
                                                     edpartSetFlag, "Don't die when off-screen"));
                ix++;
            }
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x40, &edblack, (edpart_nearest_type->flags >> 6) & 1, ix,
                                                 // STRING: BIONICLE 0x5dc89c
                                                 edpartSetFlag, "Is a Collectible"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x80, &edblack, (edpart_nearest_type->flags >> 7) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc88c
                                                 edpartSetFlag, "Rotate Randomly"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x100000, &edblack, (edpart_nearest_type->flags >> 20) & 1,
                                                 // STRING: BIONICLE 0x5dc874
                                                 ++ix, edpartSetFlag, "Ordered Rotate Randomly"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x100, &edblack, (edpart_nearest_type->flags >> 8) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc868
                                                 edpartSetFlag, "No Bounce"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x200, &edblack, (edpart_nearest_type->flags >> 9) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc850
                                                 edpartSetFlag, "Slot Cannot be Stolen"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x400, &edblack, (edpart_nearest_type->flags >> 10) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc840
                                                 edpartSetFlag, "Ignore Terrain"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x800, &edblack, (edpart_nearest_type->flags >> 11) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc824
                                                 edpartSetFlag, "Face Direction of Movement"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x1000, &edblack, (edpart_nearest_type->flags >> 12) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc814
                                                 edpartSetFlag, "Disable Draw"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x2000, &edblack, (edpart_nearest_type->flags >> 13) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc800
                                                 edpartSetFlag, "Real Time Lighting"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x4000, &edblack, (edpart_nearest_type->flags >> 14) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc7f0
                                                 edpartSetFlag, "Ignore Creature"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x8000, &edblack, (edpart_nearest_type->flags >> 15) & 1, ++ix,
                                                 // STRING: BIONICLE 0x5dc7e8
                                                 edpartSetFlag, "Thrown"));
            eduiMenuAddItem(edpart_instanceflags_menu,
                            eduiItemToggleCreate(0x10000, &edblack, (unsigned char)(edpart_nearest_type->flags >> 16) & 1,
                                                 // STRING: BIONICLE 0x5dc7d4
                                                 ix++ + 1, edpartSetFlag, "Can Damage Owner"));
        }
        eduiMenuAttach(menu, edpart_instanceflags_menu);
        edpart_instanceflags_menu->x = menu->x + 10;
        edpart_instanceflags_menu->y = menu->y + 40;
    }
}

/* Remembers the debris type a slot is set to (which slot: edpart_set_debris). */
// FUNCTION: BIONICLE 0x50b6c0
void edpartSetDebris(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        if (edpart_set_debris == 0) {
            edpart_nearest_type->trail1_debris = (int)item->uval;
        } else if (edpart_set_debris == 1) {
            edpart_nearest_type->trail2_debris = (int)item->uval;
        } else if (edpart_set_debris == 2) {
            edpart_nearest_type->emitter_debris = (int)item->uval;
        } else if (edpart_set_debris == 3) {
            edpart_nearest_type->impact_debris = (int)item->uval;
        } else if (edpart_set_debris == 4) {
            edpart_nearest_type->die_debris = (int)item->uval;
        }
    }
}

// FUNCTION: BIONICLE 0x50b730
void edpartCancelDebrisIndexMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_debrisindex_menu);
    edpart_debrisindex_menu = NULL;
}

/* The debris types of one list, to pick the slot's debris from. */
// FUNCTION: BIONICLE 0x50b750
static void edpartDebrisIndexMenu(EDUIMENU *menu) {
    int i;
    int sel;
    int checked;
    int found;

    // STRING: BIONICLE 0x5dc93c
    edpart_debrisindex_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelDebrisIndexMenu, "Debris Type");
    if (edpart_debrisindex_menu != NULL && edpart_nearest_type != NULL) {
        sel = -1;
        if (edpart_set_debris == 0) {
            sel = edpart_nearest_type->trail1_debris;
        } else if (edpart_set_debris == 1) {
            sel = edpart_nearest_type->trail2_debris;
        } else if (edpart_set_debris == 2) {
            sel = edpart_nearest_type->emitter_debris;
        } else if (edpart_set_debris == 3) {
            sel = edpart_nearest_type->impact_debris;
        } else if (edpart_set_debris == 4) {
            sel = edpart_nearest_type->die_debris;
        }
        /* The original clears found after the chain picks sel (0x50b7e8). */
        found = 0;
        for (i = 1; i < EDPP_MAX_TYPES; i++) {
            if (debtab[i] != NULL && debtab[i]->listid == edpart_particle_list) {
                checked = sel == i;
                eduiMenuAddItem(edpart_debrisindex_menu,
                                eduiItemCheckCreate(i, &edblack, checked, 1, edpartSetDebris, (char *)debtab[i]));
                if (checked == 1) {
                    edpart_debrisindex_menu->curr = edui_last_item;
                    found = checked;
                }
            }
        }
        eduiMenuSortItemsByTxt(edpart_debrisindex_menu);
        eduiMenuAddItemFirst(edpart_debrisindex_menu,
                             eduiItemCheckCreate(-1, &edblack, sel == -1, 1, edpartSetDebris, "None"));
        eduiMenuAttach(menu, edpart_debrisindex_menu);
        edpart_debrisindex_menu->x = menu->x + 10;
        edpart_debrisindex_menu->y = menu->y + 40;
        if (found) {
            edpart_debrisindex_menu->top = edpart_debrisindex_menu->curr;
        }
    }
}

// FUNCTION: BIONICLE 0x50b8e0
void edpartDebrisGeneralList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_particle_list = 0;
    edpartDebrisIndexMenu(menu);
}

// FUNCTION: BIONICLE 0x50b900
void edpartDebrisLevelList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_particle_list = 1;
    edpartDebrisIndexMenu(menu);
}

// FUNCTION: BIONICLE 0x50b920
void edpartSetPart(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL && edpart_set_part == 5) {
        edpart_nearest_type->impact_part = (int)item->uval;
    }
}

// FUNCTION: BIONICLE 0x50b940
void edpartCancelPartIndexMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_partindex_menu);
    edpart_partindex_menu = NULL;
}

/* The part types of one list, to pick the impact part from. */
// FUNCTION: BIONICLE 0x50b960
static void edpartPartIndexMenu(EDUIMENU *menu) {
    int i;
    int sel;
    int checked;

    // STRING: BIONICLE 0x5dc948
    edpart_partindex_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edpartCancelPartIndexMenu, "Part Type");
    if (edpart_partindex_menu != NULL && edpart_nearest_type != NULL) {
        sel = -1;
        if (edpart_set_part == 3) {
            sel = edpart_nearest_type->impact_part;
        }
        eduiMenuAddItem(edpart_partindex_menu,
                        eduiItemCheckCreate(-1, &edblack, sel == -1, 1, edpartSetPart, "None"));
        for (i = 0; i < MAX_PART_TYPES; i++) {
            if (part_types[i].id[0] != '\0' && part_types[i].listid == edpart_part_list) {
                checked = sel == i;
                if (i == edpart_nearest_emit->type) {
                    eduiMenuAddItem(edpart_partindex_menu,
                                    eduiItemCheckCreate(i, &edgrey, 0, 0, NULL, (char *)&part_types[i]));
                } else {
                    eduiMenuAddItem(edpart_partindex_menu,
                                    eduiItemCheckCreate(i, &edblack, checked, 1, edpartSetPart, (char *)&part_types[i]));
                }
                if (checked == 1) {
                    edpart_partindex_menu->curr = edui_last_item;
                }
            }
        }
        eduiMenuAttach(menu, edpart_partindex_menu);
        edpart_partindex_menu->x = menu->x + 10;
        edpart_partindex_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50bab0
void edpartPartGeneralList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_part_list = 0;
    edpartPartIndexMenu(menu);
}

// FUNCTION: BIONICLE 0x50bad0
void edpartPartLevelList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_part_list = 1;
    edpartPartIndexMenu(menu);
}

// FUNCTION: BIONICLE 0x50baf0
void edpartChangeTrailPerSec(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_SLIDER *s;

    s = (EDUIITEM_SLIDER *)item;
    if (edpart_nearest_type != NULL) {
        if (edpart_set_debris == 0) {
            edpart_nearest_type->trail1_debris_persec = (float)(int)s->actval;
        } else if (edpart_set_debris == 1) {
            edpart_nearest_type->trail2_debris_persec = (float)(int)s->actval;
        }
    }
}

// FUNCTION: BIONICLE 0x50bb50
void edpartCancelInstanceSettingsMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_instancesettings_menu);
    edpart_instancesettings_menu = NULL;
}

/* Entries for the instance's life, orientation, flags and tint. */
// FUNCTION: BIONICLE 0x50bb70
void edpartInstanceSettingsMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_instancesettings_menu =
            eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelInstanceSettingsMenu, "Instance Settings");
        if (edpart_instancesettings_menu != NULL) {
            eduiMenuAddItem(edpart_instancesettings_menu,
                            // STRING: BIONICLE 0x5dc994
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartMaxLifeMenu, "Max Instance Life..."));
            eduiMenuAddItem(edpart_instancesettings_menu,
                            // STRING: BIONICLE 0x5dc97c
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartInstanceOrientMenu, "Instance Orientation..."));
            eduiMenuAddItem(edpart_instancesettings_menu,
                            // STRING: BIONICLE 0x5dc968
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartInstanceFlagsMenu, "Instance Flags..."));
            eduiMenuAddItem(edpart_instancesettings_menu,
                            // STRING: BIONICLE 0x5dc954
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartTintMenu, "Instance Tint..."));
        }
        eduiMenuAttach(menu, edpart_instancesettings_menu);
        edpart_instancesettings_menu->x = menu->x + 10;
        edpart_instancesettings_menu->y = menu->y + 40;
    }
}


// FUNCTION: BIONICLE 0x50bc90
void edpartCancelTrail1DebrisMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_trail1debris_menu);
    edpart_trail1debris_menu = NULL;
}

// FUNCTION: BIONICLE 0x50bcb0
void edpartTrail1DebrisMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_set_debris = 0;
        // STRING: BIONICLE 0x5dc9e0
        edpart_trail1debris_menu = eduiMenuCreate(70, 70, 300, 300, ed_fnt, edpartCancelTrail1DebrisMenu, "Trail 1 Debris");
        if (edpart_trail1debris_menu != NULL) {
            eduiMenuAddItem(edpart_trail1debris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisGeneralList, "General List..."));
            if (edpart_nearest_type->listid == 1) {
                eduiMenuAddItem(edpart_trail1debris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisLevelList, "Level List..."));
            } else {
                eduiMenuAddItem(edpart_trail1debris_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Level List..."));
            }
            eduiMenuAddItem(edpart_trail1debris_menu,
                            eduiItemSliderCreateInt(0, &edblack, 0, edpartChangeTrailPerSec, 0,
                                                    (int)(edpart_superscale * 1200.0f),
                                                    (int)edpart_nearest_type->trail1_debris_persec,
                                                    // STRING: BIONICLE 0x5dc9c0
                                                    "Trail 1 particles per second"));
        }
        eduiMenuAttach(menu, edpart_trail1debris_menu);
        edpart_trail1debris_menu->x = menu->x + 10;
        edpart_trail1debris_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50be10
void edpartCancelTrail2DebrisMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_trail2debris_menu);
    edpart_trail2debris_menu = NULL;
}

// FUNCTION: BIONICLE 0x50be30
void edpartTrail2DebrisMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_set_debris = 1;
        // STRING: BIONICLE 0x5dca10
        edpart_trail2debris_menu = eduiMenuCreate(70, 70, 300, 300, ed_fnt, edpartCancelTrail2DebrisMenu, "Trail 2 Debris");
        if (edpart_trail2debris_menu != NULL) {
            eduiMenuAddItem(edpart_trail2debris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisGeneralList, "General List..."));
            if (edpart_nearest_type->listid == 1) {
                eduiMenuAddItem(edpart_trail2debris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisLevelList, "Level List..."));
            } else {
                eduiMenuAddItem(edpart_trail2debris_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Level List..."));
            }
            eduiMenuAddItem(edpart_trail2debris_menu,
                            eduiItemSliderCreateInt(0, &edblack, 0, edpartChangeTrailPerSec, 0,
                                                    (int)(edpart_superscale * 1200.0f),
                                                    (int)edpart_nearest_type->trail2_debris_persec,
                                                    // STRING: BIONICLE 0x5dc9f0
                                                    "Trail 2 particles per second"));
        }
        eduiMenuAttach(menu, edpart_trail2debris_menu);
        edpart_trail2debris_menu->x = menu->x + 10;
        edpart_trail2debris_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50bf90
void edpartCancelEmitterDebrisMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_emitterdebris_menu);
    edpart_emitterdebris_menu = NULL;
}

// FUNCTION: BIONICLE 0x50bfb0
void edpartEmitterDebrisMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_set_debris = 2;
        // STRING: BIONICLE 0x5dca20
        edpart_emitterdebris_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelEmitterDebrisMenu, "Emitter Debris");
        if (edpart_emitterdebris_menu != NULL) {
            eduiMenuAddItem(edpart_emitterdebris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisGeneralList, "General List..."));
            if (edpart_nearest_type->listid == 1) {
                eduiMenuAddItem(edpart_emitterdebris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisLevelList, "Level List..."));
            } else {
                eduiMenuAddItem(edpart_emitterdebris_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Level List..."));
            }
        }
        eduiMenuAttach(menu, edpart_emitterdebris_menu);
        edpart_emitterdebris_menu->x = menu->x + 10;
        edpart_emitterdebris_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50c0b0
void edpartCancelImpactDebrisMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_impactdebris_menu);
    edpart_impactdebris_menu = NULL;
}

// FUNCTION: BIONICLE 0x50c0d0
void edpartImpactDebrisMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_set_debris = 3;
        // STRING: BIONICLE 0x5dca30
        edpart_impactdebris_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelImpactDebrisMenu, "Impact Debris");
        if (edpart_impactdebris_menu != NULL) {
            eduiMenuAddItem(edpart_impactdebris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisGeneralList, "General List..."));
            if (edpart_nearest_type->listid == 1) {
                eduiMenuAddItem(edpart_impactdebris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisLevelList, "Level List..."));
            } else {
                eduiMenuAddItem(edpart_impactdebris_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Level List..."));
            }
        }
        eduiMenuAttach(menu, edpart_impactdebris_menu);
        edpart_impactdebris_menu->x = menu->x + 10;
        edpart_impactdebris_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50c1d0
void edpartCancelImpactPartMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_impactpart_menu);
    edpart_impactpart_menu = NULL;
}

// FUNCTION: BIONICLE 0x50c1f0
void edpartImpactPartMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_set_debris = 5;
        // STRING: BIONICLE 0x5dca40
        edpart_impactpart_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelImpactPartMenu, "Impact Part");
        if (edpart_impactpart_menu != NULL) {
            eduiMenuAddItem(edpart_impactpart_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartPartGeneralList, "General List..."));
            if (edpart_nearest_type->listid == 1) {
                eduiMenuAddItem(edpart_impactpart_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartPartLevelList, "Level List..."));
            } else {
                eduiMenuAddItem(edpart_impactpart_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Level List..."));
            }
        }
        eduiMenuAttach(menu, edpart_impactpart_menu);
        edpart_impactpart_menu->x = menu->x + 10;
        edpart_impactpart_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50c2f0
void edpartCancelDieDebrisMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_diedebris_menu);
    edpart_diedebris_menu = NULL;
}

// FUNCTION: BIONICLE 0x50c310
void edpartDieDebrisMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_set_debris = 4;
        // STRING: BIONICLE 0x5dca4c
        edpart_diedebris_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelDieDebrisMenu, "Die Debris");
        if (edpart_diedebris_menu != NULL) {
            eduiMenuAddItem(edpart_diedebris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisGeneralList, "General List..."));
            if (edpart_nearest_type->listid == 1) {
                eduiMenuAddItem(edpart_diedebris_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisLevelList, "Level List..."));
            } else {
                eduiMenuAddItem(edpart_diedebris_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Level List..."));
            }
        }
        eduiMenuAttach(menu, edpart_diedebris_menu);
        edpart_diedebris_menu->x = menu->x + 10;
        edpart_diedebris_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50c410
void edpartCancelDebrisSettingsMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_debrissettings_menu);
    edpart_debrissettings_menu = NULL;
}

/* Entries for the type's debris slots and part. */
// FUNCTION: BIONICLE 0x50c430
void edpartDebrisSettingsMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_debrissettings_menu =
            // STRING: BIONICLE 0x5dcae8
            eduiMenuCreate(70, 70, 300, 300, ed_fnt, edpartCancelDebrisSettingsMenu, "Debris Settings");
        if (edpart_debrissettings_menu != NULL) {
            eduiMenuAddItem(edpart_debrissettings_menu,
                            // STRING: BIONICLE 0x5dcad4
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartTrail1DebrisMenu, "Trail 1 Debris..."));
            eduiMenuAddItem(edpart_debrissettings_menu,
                            // STRING: BIONICLE 0x5dcac0
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartTrail2DebrisMenu, "Trail 2 Debris..."));
            eduiMenuAddItem(edpart_debrissettings_menu,
                            // STRING: BIONICLE 0x5dcaac
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartEmitterDebrisMenu, "Emitter Debris..."));
            eduiMenuAddItem(edpart_debrissettings_menu,
                            // STRING: BIONICLE 0x5dca98
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartImpactDebrisMenu, "Impact Debris..."));
            eduiMenuAddItem(edpart_debrissettings_menu,
                            // STRING: BIONICLE 0x5dca88
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartDieDebrisMenu, "Die Debris..."));
            eduiMenuAddItem(edpart_debrissettings_menu,
                            // STRING: BIONICLE 0x5dca78
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartImpactPartMenu, "Impact Part..."));
            eduiMenuAddItem(edpart_debrissettings_menu,
                            eduiItemToggleCreate(0x200000, &edblack, (edpart_nearest_type->flags >> 21) & 1, 1,
                                                 // STRING: BIONICLE 0x5dca58
                                                 edpartSetFlag, "Debris stops when Part stops"));
        }
        eduiMenuAttach(menu, edpart_debrissettings_menu);
        edpart_debrissettings_menu->x = menu->x + 10;
        edpart_debrissettings_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50c5e0
void edpartCancelEmitMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edpart_emit_menu);
    edpart_emit_menu = NULL;
}

/* Entries for the emitter's velocity, gravity, randomness, rate, timing and radii. */
// FUNCTION: BIONICLE 0x50c600
void edpartEmitMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpart_nearest_type != NULL) {
        edpart_emit_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelEmitMenu, "Emitter Settings");
        if (edpart_emit_menu != NULL) {
            eduiMenuAddItem(edpart_emit_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartEmitVelMenu, "Emitter Vel..."));
            eduiMenuAddItem(edpart_emit_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartGravMenu, "Gravity..."));
            eduiMenuAddItem(edpart_emit_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartVarStartMenu, "Random Start..."));
            eduiMenuAddItem(edpart_emit_menu,
                            // STRING: BIONICLE 0x5dcb2c
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartVarEmitMenu, "Random Emit..."));
            eduiMenuAddItem(edpart_emit_menu,
                            // STRING: BIONICLE 0x5dcb18
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartEmitRateMenu, "Emits per Sec..."));
            eduiMenuAddItem(edpart_emit_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartEmitTimeMenu, "Emitter Timing..."));
            // STRING: BIONICLE 0x5dcaf8
            eduiMenuAddItem(edpart_emit_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartCutOffMenu, "Radii..."));
        }
        eduiMenuAttach(menu, edpart_emit_menu);
        edpart_emit_menu->x = menu->x + 10;
        edpart_emit_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x50c790
void edpartChangeFilter(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpart_filter = item->highlight & 1;
}

// FUNCTION: BIONICLE 0x50c7b0
void edpartChangeFilterString(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    NuStrNCpy(edpart_filter_string, ((EDUIITEM_TEXTPICK *)item)->buff, 16);
}

// FUNCTION: BIONICLE 0x50c7d0
void edpartCancelOptMenu(EDUIMENU *menu, EDUIMENU *parent) {
    edpart_active_menu = NULL;
    edpart_opt_menu = NULL;
}

/* The editor's main menu. */
// FUNCTION: BIONICLE 0x50c7e0
static void edpartOptMenu(void) {
    // STRING: BIONICLE 0x5dc08c
    edpart_opt_menu = eduiMenuCreate(70, 70, 250, 300, ed_fnt, edpartCancelOptMenu, "PART Editor");
    if (edpart_opt_menu != NULL) {
        // STRING: BIONICLE 0x5dcc34
        eduiMenuAddItem(edpart_opt_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartTypeMenu, "Emitter Type..."));
        if (edpart_curr != -1) {
            eduiMenuAddItem(edpart_opt_menu,
                            // STRING: BIONICLE 0x5dcc20
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartInstanceMenu, "Instance Select..."));
            eduiMenuAddItem(edpart_opt_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartInstanceSettingsMenu, "Instance Settings..."));
            eduiMenuAddItem(edpart_opt_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartEmitMenu, "Emitter Settings..."));
            eduiMenuAddItem(edpart_opt_menu,
                            // STRING: BIONICLE 0x5dcbe0
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartDebrisSettingsMenu, "Debris Settings..."));
            eduiMenuAddItem(edpart_opt_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartSoundsMenu, "Attached Sounds..."));
            eduiMenuAddItem(edpart_opt_menu,
                            eduiItemSelCreate(1, &edblack, 0, 0, edpartSwitchMenu, "Switch Menu..."));
        } else {
            eduiMenuAddItem(edpart_opt_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Instance Select..."));
            eduiMenuAddItem(edpart_opt_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Instance Settings..."));
            eduiMenuAddItem(edpart_opt_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Emitter Settings..."));
            eduiMenuAddItem(edpart_opt_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Debris Settings..."));
            eduiMenuAddItem(edpart_opt_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Attached Sounds..."));
            eduiMenuAddItem(edpart_opt_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Switch Menu..."));
        }
        eduiMenuAddItem(edpart_opt_menu, eduiItemSelCreate(1, &edblack, 0, 0, edpartDataMenu, "Data Menu..."));
        eduiMenuAddItem(edpart_opt_menu,
                        eduiItemSelCreate(1, &edblack, 0, 0, edpartScaleEffectMenu, "Super Scale..."));
        eduiMenuAddItem(edpart_opt_menu,
                        // STRING: BIONICLE 0x5dcb8c
                        eduiItemToggleCreate(1, &edblack, edpart_filter, 1, edpartChangeFilter, "Instance Filter"));
        // STRING: BIONICLE 0x5dcb7c
        eduiMenuAddItem(edpart_opt_menu, eduiItemTextPickCreate(0, &edblack, edpartChangeFilterString, "Filter String: "));
        strcpy(((EDUIITEM_TEXTPICK *)edui_last_item)->buff, edpart_filter_string);
        ((EDUIITEM_TEXTPICK *)edui_last_item)->maxlen = 15;
    }
}

/* Makes the editor's two materials and resets its state. */
// FUNCTION: BIONICLE 0x50cad0
static void edpartInit(void) {
    edpart_first_time_this_level = 1;
    edpart_mtl = NuMtlCreate(1);
    edpart_mtl->diffuse.r = 0.5f;
    edpart_mtl->diffuse.g = 0.5f;
    edpart_mtl->diffuse.b = 0.5f;
    edpart_mtl->attrib.cull = 2;
    edpart_mtl->attrib.zmode = 0;
    edpart_mtl->alpha = 1.0f;
    edpart_mtl->attrib.alpha = 0;
    NuMtlUpdate(edpart_mtl);
    edpart_boxmtl = NuMtlCreate(1);
    edpart_boxmtl->diffuse.r = 0.5f;
    edpart_boxmtl->diffuse.g = 0.5f;
    edpart_boxmtl->diffuse.b = 0.5f;
    edpart_boxmtl->attrib.cull = 2;
    edpart_boxmtl->attrib.zmode = 3;
    edpart_boxmtl->alpha = 1.0f;
    edpart_boxmtl->attrib.alpha = 0;
    NuMtlUpdate(edpart_boxmtl);
    edpart_curr = -1;
    edpart_nearest = -1;
    edpart_create_type = -1;
    edpart_effect_list = 0;
    edpart_emitrotz = 0;
    edpart_emitroty = 0;
    edpart_emitrotx = 0;
}

/* Leaving the editor (name ours): closes its main menu. */
// FUNCTION: BIONICLE 0x50cbe0
static void edpartClose(void) {
    eduiMenuDestroy(edpart_opt_menu);
}


#pragma inline_depth(0)

/* The cursor's pad input: picks and moves emitters, places, creates and destroys them, and
 * adjusts the rotation or offset with the d-pad. */
// FUNCTION: BIONICLE 0x50cc90
void edpartDoInput(NUPAD *pad) {
    int n;

    if ((pad->paddata & 0x100) == 0) {
        edcamMove(pad);
    }
    if (pad->paddata & 0x100) {
        if (pad->paddata_db & 0x20) {
            if (edpart_copy_mode != 0) {
                edpart_copy_mode = 0;
            } else {
                edpart_copy_mode = 1;
                edpart_copy_source_count = 0;
            }
        }
        if (edpart_curr != -1) {
            n = edpart_curr;
            if (pad->paddata_db & 0x8) {
                do {
                    n++;
                    if (n == MAX_PART_EMITS) {
                        n = 0;
                    }
                } while (part_emits[n].type == -1);
                edpart_curr = n;
            }
            if (pad->paddata_db & 0x2) {
                do {
                    n--;
                    if (n == -1) {
                        n = MAX_PART_EMITS - 1;
                    }
                } while (part_emits[n].type == -1);
                edpart_curr = n;
            }
        } else {
            edpartDetermineNearest(-1.0f);
            n = edpart_curr;
        }
        if (n != -1) {
            edcamSetPos(&part_emits[edpart_curr].pos);
            edpart_rotz = part_emits[edpart_curr].rotz;
            edpart_roty = part_emits[edpart_curr].roty;
            edpart_emitrotz = part_emits[edpart_curr].emitrotz;
            edpart_emitroty = part_emits[edpart_curr].emitroty;
            edpart_emitrotx = part_emits[edpart_curr].emitrotx;
            edpart_offset = part_emits[edpart_curr].offset;
            edpart_create_type = part_emits[edpart_curr].type;
            edpart_effect_list = part_types[edpart_create_type].listid;
            edpart_nearest_emit = &part_emits[edpart_curr];
            if (edpart_nearest_emit->type != -1) {
                edpart_nearest_type = &part_types[edpart_nearest_emit->type];
            }
        }
    }
    if (edpart_snap_enabled != 0) {
        edcamGetPosAngSnap(&edpart_cam_pos, &edpart_cam_ax, &edpart_cam_ay);
    } else {
        edcamGetPosAng(&edpart_cam_pos, &edpart_cam_ax, &edpart_cam_ay);
    }
    if ((pad->paddata & 0x100) == 0) {
        if (pad->paddata_db & 0x80) {
            edpartOptMenu();
            edpart_active_menu = edpart_opt_menu;
        }
        if (pad->paddata_db & 0x40) {
            if (edpart_copy_mode != 0) {
                edpartMultipleCopyPaste();
            } else if (edpart_create_type != -1) {
                AddPARTEffect(edpart_create_type, &edpart_cam_pos);
            }
        }
        if (pad->paddata & 0x20) {
            if (edpart_copy_mode != 0) {
                edpartMultipleCopyCopy();
            } else if (edpart_curr != -1) {
                edpartPlace(edpart_curr, &edpart_cam_pos);
            }
        }
        if ((pad->paddata & 0x400) && edpart_copy_mode == 0 && edpart_curr != -1) {
            edpartPlace(edpart_curr, &edpart_cam_pos);
        }
        if (pad->paddata_db & 0x10) {
            if (edpart_copy_mode != 0) {
                edpart_copy_source_count = 0;
                edpart_copyroty = 0;
            } else {
                if (edpart_curr != -1) {
                    edpartDestroy(edpart_curr);
                }
                edpart_curr = -1;
            }
        }
    }
    if (edpart_copy_mode != 0) {
        edpart_copy_size += (float)pad->l_algpad_u / 5000.0f;
        edpart_copy_size -= (float)pad->l_algpad_d / 5000.0f;
        if (edpart_copy_size < 0.05f) {
            edpart_copy_size = 0.05f;
        }
        if (edpart_copy_size > 2.0f) {
            edpart_copy_size = 2.0f;
        }
        edpart_copyroty += pad->l_algpad_r;
        edpart_copyroty -= pad->l_algpad_l;
        return;
    }
    if (edpart_dpad_mode == 1) {
        if (pad->paddata & 0x200) {
            edpart_rotz = 0;
            edpart_roty = 0;
        }
        edpart_roty += pad->l_algpad_r;
        edpart_roty -= pad->l_algpad_l;
        edpart_rotz += pad->l_algpad_u;
        if (edpart_rotz > 0) {
            edpart_rotz = 0;
        }
        edpart_rotz -= pad->l_algpad_d;
        if (edpart_rotz < -32768) {
            edpart_rotz = -32768;
        }
    } else if (edpart_dpad_mode == 0) {
        if (pad->paddata & 0x200) {
            edpart_emitrotz = 0;
            edpart_emitroty = 0;
            edpart_emitrotx = 0;
        }
        if (pad->paddata & 0x400) {
            edpart_emitrotx += pad->l_algpad_r;
            edpart_emitrotx -= pad->l_algpad_l;
        } else {
            edpart_emitroty += pad->l_algpad_r;
            edpart_emitroty -= pad->l_algpad_l;
            edpart_emitrotz += pad->l_algpad_u;
            if (edpart_emitrotz > 32768) {
                edpart_emitrotz = 32768;
            }
            edpart_emitrotz -= pad->l_algpad_d;
            if (edpart_emitrotz < -32768) {
                edpart_emitrotz = -32768;
            }
        }
    } else if (edpart_dpad_mode == 3) {
        edpart_refroty += pad->l_algpad_r;
        edpart_refroty -= pad->l_algpad_l;
        edpart_refrotz += pad->l_algpad_u;
        if (edpart_refrotz > 0) {
            edpart_refrotz = 0;
        }
        edpart_refrotz -= pad->l_algpad_d;
        if (edpart_refrotz < -32768) {
            edpart_refrotz = -32768;
        }
    } else if (edpart_dpad_mode == 2) {
        if (pad->l_algpad_u == 0xff || (pad->paddata_db & 0x1000)) {
            edpart_offset += 0.01f;
        }
        if (pad->l_algpad_d == 0xff || (pad->paddata_db & 0x4000)) {
            edpart_offset -= 0.01f;
        }
        if (edpart_offset < 0.0f) {
            edpart_offset = 0.0f;
        }
    }
}

#pragma inline_depth()

/* The editor's per-frame process: its menu if one is open, else the cursor. Returns whether to leave. */
// FUNCTION: BIONICLE 0x50d1f0
static int edpartProc(float frametime, NUPAD *ctlpad) {
    edpart_count = edpart_count + 5;
    if (edpart_active_menu != NULL) {
        eduiMenuProcess(edpart_active_menu, frametime, ctlpad);
        return 0;
    }
    edpartDoInput(ctlpad);
    edpartDetermineNearest(1.0f);
    return (ctlpad->paddata_db >> 11) & 1;
}

/* The editor's registration. */
// GLOBAL: BIONICLE 0x609158
EDREG edpartdesc = {NULL, NULL, "PART Editor", edpartInit, edpartClose, edpartEnter, NULL, NuEmptyFolded, NULL, NULL, 0x74726170, edpartProc, edpartRender, 0};
