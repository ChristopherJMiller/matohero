#include "edptl.h"
#include "nufloat.h"
#include "numtx.h"
#include "nuvec.h"
#include <stdio.h>
#include <string.h>
#include "edtools/edcam.h"

/* The particle-effect editor: places effect instances in the level, edits the effect
 * types (gameapi/gamelib/edptl.c on the PS2). */

/* .data */

// GLOBAL: BIONICLE 0x609190
int edpp_create_type = -1;

// GLOBAL: BIONICLE 0x609194
float edpp_copy_size = 0.2f;

// GLOBAL: BIONICLE 0x609198
float edpp_scale_factor = 1.0f;

// GLOBAL: BIONICLE 0x60919c
int edptl_repeatboxxzlock = 1;

// GLOBAL: BIONICLE 0x6091a0
static int superscale = 1;

// GLOBAL: BIONICLE 0x6091a4
int edptl_clipboard_entry = -1;

/* Zero-initialised globals (commons). */

// GLOBAL: BIONICLE 0x6c810c
int edpp_types_used;

// GLOBAL: BIONICLE 0x6c8110
int edpp_usememcard;

// GLOBAL: BIONICLE 0x6c8114
int edpp_instances_used;

// GLOBAL: BIONICLE 0x6c8118
int edpp_copy_mode;

// GLOBAL: BIONICLE 0x6c811c
int edpp_copy_enclosed;

// GLOBAL: BIONICLE 0x6c8120
int edpp_copy_source_count;

// GLOBAL: BIONICLE 0x6c8124
int edpp_num_orphans;

// GLOBAL: BIONICLE 0x6c8128
int edpp_dpad_mode;

// GLOBAL: BIONICLE 0x6c812c
int edpp_readout;

// GLOBAL: BIONICLE 0x6c8100
static NUVEC entry_position;

// GLOBAL: BIONICLE 0x6c8130
EDUIMENU *edptl_switch_menu;

// GLOBAL: BIONICLE 0x6c8134
EDUIMENU *edptl_switchtype_menu;

// GLOBAL: BIONICLE 0x6c814c
EDUIMENU *edptl_group_menu;

// GLOBAL: BIONICLE 0x6c8148
EDUIMENU *edptl_bounce_menu;

// GLOBAL: BIONICLE 0x6c8150
EDUIMENU *edptl_ghost_menu;

// GLOBAL: BIONICLE 0x6c8154
EDUIMENU *edptl_star_menu;

// GLOBAL: BIONICLE 0x6c8158
EDUIMENU *edptl_page_menu;

// GLOBAL: BIONICLE 0x6c815c
EDUIMENU *edptl_drawflag_menu;

// GLOBAL: BIONICLE 0x6c8164
EDUIMENU *edptl_orphanlist_menu;

// GLOBAL: BIONICLE 0x6c816c
EDUIMENU *edptl_detail_menu;

// GLOBAL: BIONICLE 0x6c8170
EDUIMENU *edptl_testdetail_menu;

// GLOBAL: BIONICLE 0x6c8174
int edpp_emitrotz;

// GLOBAL: BIONICLE 0x6c8178
int edpp_emitroty;

// GLOBAL: BIONICLE 0x6c817c
int edpp_emitrotx;

// GLOBAL: BIONICLE 0x6c8180
int edpp_rotz;

// GLOBAL: BIONICLE 0x6c8184
int edpp_roty;

// GLOBAL: BIONICLE 0x6c8188
float edpp_offset;

// GLOBAL: BIONICLE 0x6c818c
int edpp_refrotz;

// GLOBAL: BIONICLE 0x6c8190
int edpp_refroty;

// GLOBAL: BIONICLE 0x6c8194
int edpp_copyrotz;

// GLOBAL: BIONICLE 0x6c8198
int edpp_copyroty;

// GLOBAL: BIONICLE 0x6c81a0
static EDUIITEM *grad_item;

// GLOBAL: BIONICLE 0x6c81a4
static EDUIITEM *grad_alpha_item;

// GLOBAL: BIONICLE 0x6c81a8
static EDUIITEM *grad_size_w_item;

// GLOBAL: BIONICLE 0x6c81ac
static EDUIITEM *grad_size_h_item;

// GLOBAL: BIONICLE 0x6c81b0
static EDUIITEM *grad_size_min_item;

// GLOBAL: BIONICLE 0x6c81b4
static EDUIITEM *grad_size_max_item;

// GLOBAL: BIONICLE 0x6c81b8
static EDUIITEM *grad_rot_item;

// GLOBAL: BIONICLE 0x6c81bc
static EDUIITEM *grad_rot_min_item;

// GLOBAL: BIONICLE 0x6c81c0
static EDUIITEM *grad_rot_max_item;

// GLOBAL: BIONICLE 0x6c81c4
static EDUIITEM *grad_jib_x_freq_item;

// GLOBAL: BIONICLE 0x6c81c8
static EDUIITEM *grad_jib_x_amp_item;

// GLOBAL: BIONICLE 0x6c81cc
static EDUIITEM *grad_jib_y_freq_item;

// GLOBAL: BIONICLE 0x6c81d0
static EDUIITEM *grad_jib_y_amp_item;

// GLOBAL: BIONICLE 0x6c81d4
static EDUIITEM *coll_env_item;

// GLOBAL: BIONICLE 0x35477c0
EDUIMENU *etimemenu;

// GLOBAL: BIONICLE 0x3547800
EDUIMENU *ptlcolmenu;

// GLOBAL: BIONICLE 0x35477d0
NUVEC edpp_cam_pos;

// GLOBAL: BIONICLE 0x3547810
int edpp_curr;

// GLOBAL: BIONICLE 0x3547820
int edpp_copy_source[8];

// GLOBAL: BIONICLE 0x3547840
EDUIMENU *effectlistmenu;

// GLOBAL: BIONICLE 0x3547860
int edpp_page_used[8];

// GLOBAL: BIONICLE 0x3547888
EDUIMENU *ptlvaremitmenu;

// GLOBAL: BIONICLE 0x35477e8
EDUIMENU *ptlstartvelmenu;

// GLOBAL: BIONICLE 0x35520c0
EDUIMENU *ptlvarstartmenu;

// GLOBAL: BIONICLE 0x35478a0
EDPP_PTLDESC edpp_ptls[512];

// GLOBAL: BIONICLE 0x35520d0
NUVEC edpp_copy_source_vec;

// GLOBAL: BIONICLE 0x35520a8
EDUIMENU *messagemenu;

// GLOBAL: BIONICLE 0x35520b0
char edpp_effect_list;

// GLOBAL: BIONICLE 0x35520ac
EDUIMENU *edptl_quickdel_menu;

// GLOBAL: BIONICLE 0x35520b4
EDUIMENU *ptltypemenu;

// GLOBAL: BIONICLE 0x35520bc
EDUIMENU *dpadmodemenu;

// GLOBAL: BIONICLE 0x35520e0
NUGSCN *edpp_page_scene[8];

// GLOBAL: BIONICLE 0x3552108
EDUIMENU *edpp_active_menu;

// GLOBAL: BIONICLE 0x3552118
EDUIMENU *changegenratemenu;

// GLOBAL: BIONICLE 0x3552148
EDUIMENU *ptljibmenu;

// GLOBAL: BIONICLE 0x355210c
NUMTL *edpp_mtl;

// GLOBAL: BIONICLE 0x3552120
int edpp_page_on[8];

/* Frees an instance's effect and its slot. */
// FUNCTION: BIONICLE 0x50d250
__inline void edppPtlDestroy(int ix) {
    if (edpp_ptls[ix].handle != -1) {
        if (edpp_ptls[ix].handle != 99999) {
            DebFreeInstantly(&edpp_ptls[ix].handle);
        }
        edpp_ptls[ix].handle = -1;
        edpp_instances_used--;
    }
}

/* Starts a new instance of an effect type at pos; the index, or -1 when none is free. */
// FUNCTION: BIONICLE 0x50d290
int edppPtlCreate(NUVEC *pos, int type) {
    int ix;

    ix = 0;
    if (edpp_instances_used == 512) {
        return -1;
    }
    while (edpp_ptls[ix].handle != -1) {
        ix++;
    }
    AddDebrisEffect(&edpp_ptls[ix].handle, type, pos->x, pos->y, pos->z);
    if (edpp_ptls[ix].handle != -1) {
    debkeydata[edpp_ptls[ix].handle].created = 0;
    edpp_ptls[ix].group_id = 0;
    edpp_ptls[ix].refoff = 0.0f;
    edpp_ptls[ix].refbounce = 0.9f;
    edpp_ptls[ix].pos = *pos;
    edpp_ptls[ix].rotz = edpp_rotz;
    edpp_ptls[ix].roty = edpp_roty;
    edpp_ptls[ix].emitrotz = edpp_emitrotz;
    edpp_ptls[ix].emitroty = edpp_emitroty;
    edpp_ptls[ix].emitrotx = edpp_emitrotx;
    edpp_ptls[ix].offset = edpp_offset;
    edpp_ptls[ix].type = type;
    edpp_ptls[ix].trigger_type = 0;
    edpp_ptls[ix].trigger_id = -1;
    edpp_ptls[ix].trigger_var = 0.0f;
    edpp_ptls[ix].pageid = edbits_particle_level_page;
    edpp_ptls[ix].detail_levels = 7;
    if (debtab[type]->mat == 2) {
        edpp_ptls[ix].priority = 50000;
    } else if (debtab[type]->mat == 3) {
        edpp_ptls[ix].priority = 40000;
    } else if (debtab[type]->mat == 0) {
        edpp_ptls[ix].priority = 30000;
    } else if (debtab[type]->mat == 7) {
        edpp_ptls[ix].priority = 20000;
    }
    edpp_ptls[ix].dynamic_priority = 0;
    strcpy(edpp_ptls[ix].name, debtab[type]->id);
    DebrisOrientation(edpp_ptls[ix].handle, edpp_ptls[ix].rotz, edpp_ptls[ix].roty);
    DebrisEmitterOrientation(edpp_ptls[ix].handle, edpp_ptls[ix].emitrotz, edpp_ptls[ix].emitroty,
                             edpp_ptls[ix].emitrotx);
    DebrisStartOffset(edpp_ptls[ix].handle, edpp_ptls[ix].offset);
    DebrisReflectionOrientation(edpp_ptls[ix].handle, edpp_ptls[ix].refrotz, edpp_ptls[ix].refroty,
                                edpp_ptls[ix].refoff, edpp_ptls[ix].refbounce);
    DebrisSetGroupID(edpp_ptls[ix].handle, edpp_ptls[ix].group_id);
    DebrisSetPriority(edpp_ptls[ix].handle, edpp_ptls[ix].priority, edpp_ptls[ix].dynamic_priority);
    DebrisSetRoomID(edpp_ptls[ix].handle, NULL);
    DebrisSetDetailLevels(edpp_ptls[ix].handle, edpp_ptls[ix].detail_levels);
    edpp_page_used[edbits_particle_level_page] = 1;
    edpp_page_on[edbits_particle_level_page] = 1;
    edpp_instances_used++;
    if (edpp_page_scene[edbits_particle_level_page] == NULL) {
        edpp_page_scene[edbits_particle_level_page] = edbits_base_scene;
    }
    return ix;
    }
    return -1;
}

/* Starts a copy of instance source at pos; the index, or -1. */
// FUNCTION: BIONICLE 0x50d540
int edppPtlCreateCopy(NUVEC *pos, int source) {
    int ix;

    ix = 0;
    if (edpp_instances_used == 512) {
        return -1;
    }
    while (edpp_ptls[ix].handle != -1) {
        ix++;
    }
    AddDebrisEffect(&edpp_ptls[ix].handle, edpp_ptls[source].type, pos->x, pos->y, pos->z);
    if (edpp_ptls[ix].handle != -1) {
    debkeydata[edpp_ptls[ix].handle].created = 0;
    edpp_ptls[ix].group_id = edpp_ptls[source].group_id;
    edpp_ptls[ix].pageid = edpp_ptls[source].pageid;
    edpp_ptls[ix].refoff = edpp_ptls[source].refoff;
    edpp_ptls[ix].refbounce = edpp_ptls[source].refbounce;
    edpp_ptls[ix].pos = *pos;
    edpp_ptls[ix].type = edpp_ptls[source].type;
    edpp_ptls[ix].rotz = edpp_ptls[source].rotz;
    edpp_ptls[ix].roty = edpp_ptls[source].roty;
    edpp_ptls[ix].emitrotz = edpp_ptls[source].emitrotz;
    edpp_ptls[ix].emitroty = edpp_ptls[source].emitroty;
    edpp_ptls[ix].offset = edpp_ptls[source].offset;
    edpp_ptls[ix].trigger_type = edpp_ptls[source].trigger_type;
    edpp_ptls[ix].trigger_id = edpp_ptls[source].trigger_id;
    edpp_ptls[ix].trigger_var = edpp_ptls[source].trigger_var;
    edpp_ptls[ix].detail_levels = edpp_ptls[source].detail_levels;
    strcpy(edpp_ptls[ix].name, debtab[edpp_ptls[ix].type]->id);
    DebrisOrientation(edpp_ptls[ix].handle, edpp_ptls[ix].rotz, edpp_ptls[ix].roty);
    DebrisEmitterOrientation(edpp_ptls[ix].handle, edpp_ptls[ix].emitrotz, edpp_ptls[ix].emitroty,
                             edpp_ptls[ix].emitrotx);
    DebrisStartOffset(edpp_ptls[ix].handle, edpp_ptls[ix].offset);
    DebrisReflectionOrientation(edpp_ptls[ix].handle, edpp_ptls[ix].refrotz, edpp_ptls[ix].refroty,
                                edpp_ptls[ix].refoff, edpp_ptls[ix].refbounce);
    DebrisSetGroupID(edpp_ptls[ix].handle, edpp_ptls[ix].group_id);
    DebrisSetRoomID(edpp_ptls[ix].handle, edpp_page_scene[edpp_ptls[ix].pageid]);
    DebrisSetDetailLevels(edpp_ptls[ix].handle, edpp_ptls[ix].detail_levels);
    edpp_instances_used++;
    return ix;
    }
    return -1;
}

/* Moves an instance to pos and gives it the editor's current orientation. */
// FUNCTION: BIONICLE 0x50d790
int edppPtlPlace(int sel, NUVEC *pos) {
    DebrisEmitterPos(edpp_ptls[sel].handle, pos->x, pos->y, pos->z);
    DebrisOrientation(edpp_ptls[sel].handle, edpp_rotz, edpp_roty);
    DebrisEmitterOrientation(edpp_ptls[sel].handle, edpp_emitrotz, edpp_emitroty, edpp_emitrotx);
    DebrisReflectionOrientation(edpp_ptls[sel].handle, edpp_refrotz, edpp_refroty, edpp_ptls[sel].refoff,
                                edpp_ptls[sel].refbounce);
    edpp_ptls[sel].pos = *pos;
    edpp_ptls[sel].emitrotz = edpp_emitrotz;
    edpp_ptls[sel].emitroty = edpp_emitroty;
    edpp_ptls[sel].emitrotx = edpp_emitrotx;
    edpp_ptls[sel].rotz = edpp_rotz;
    edpp_ptls[sel].refroty = edpp_refroty;
    edpp_ptls[sel].roty = edpp_roty;
    edpp_ptls[sel].refrotz = edpp_refrotz;
    return sel;
}

/* Picks the instances within the copy cube around the cursor as copy sources. */
// FUNCTION: BIONICLE 0x50d8b0
void edppMultipleCopyCopy(void) {
    int i;
    NUVEC distv;

    edpp_copy_source_count = 0;
    for (i = 0; i < 512; i++) {
        if (edpp_ptls[i].handle != -1 && edpp_ptls[i].handle != 99999) {
            NuVecSub(&distv, &edpp_cam_pos, &edpp_ptls[i].pos);
            if (NuFabs(distv.x) <= edpp_copy_size && NuFabs(distv.y) <= edpp_copy_size &&
                NuFabs(distv.z) <= edpp_copy_size) {
                edpp_copy_source[edpp_copy_source_count++] = i;
                if (edpp_copy_source_count == 8) {
                    break;
                }
            }
        }
    }
    edpp_copy_source_vec = edpp_cam_pos;
    edpp_copyroty = 0;
}

/* Pastes the copy sources around the cursor, turned by the copy angle. */
// FUNCTION: BIONICLE 0x50d9b0
void edppMultipleCopyPaste(void) {
    int i;
    NUVEC offset_vec;
    NUVEC new_pos;
    int newid;

    if (edpp_copy_source_count != 0) {
        for (i = 0; i < edpp_copy_source_count; i++) {
            NuVecSub(&offset_vec, &edpp_ptls[edpp_copy_source[i]].pos, &edpp_copy_source_vec);
            NuVecRotateY(&offset_vec, &offset_vec, edpp_copyroty);
            NuVecAdd(&new_pos, &edpp_cam_pos, &offset_vec);
            newid = edppPtlCreateCopy(&new_pos, edpp_copy_source[i]);
            if (newid != -1) {
                edpp_ptls[newid].emitroty += edpp_copyroty;
                DebrisEmitterOrientation(edpp_ptls[newid].handle, edpp_ptls[newid].emitrotz,
                                         edpp_ptls[newid].emitroty, edpp_ptls[newid].emitrotx);
            }
        }
    }
}

/* Marks the spheres of an effect's collision envelope that are alive now. */
// FUNCTION: BIONICLE 0x50da90
void edppDrawSpheres(debinftype *dt, int handle) {
    int i;
    int j;
    float ttime;
    float dtime;
    NUVEC tvec;

    if (dt->numspheres != 0) {
        for (i = 0; i < dt->numspheres; i++) {
            ttime = globaltime - debkeydata[handle].spheres[i].t;
            if (ttime >= 0.0f && ttime <= dt->etime) {
                tvec.x = ttime * debkeydata[handle].spheres[i].mom.x;
                tvec.y = ttime * debkeydata[handle].spheres[i].mom.y;
                tvec.z = ttime * debkeydata[handle].spheres[i].mom.z;
                tvec.y += (ttime * ttime) * dt->grav;
                tvec.x += debkeydata[handle].spheres[i].pos.x;
                tvec.y += debkeydata[handle].spheres[i].pos.y;
                tvec.z += debkeydata[handle].spheres[i].pos.z;
                ttime = ttime / dt->etime;
                for (j = 0; j < 7; j++) {
                    if (dt->sphereslot[j].t <= ttime && dt->sphereslot[j + 1].t >= ttime) {
                        break;
                    }
                }
                dtime = dt->sphereslot[j + 1].t - dt->sphereslot[j].t;
                ttime = ttime - dt->sphereslot[j].t;
                ttime = (dt->sphereslot[j + 1].r - dt->sphereslot[j].r) * (ttime / dtime) + dt->sphereslot[j].r;
                edbitsDrawSphere(&tvec, ttime, 0xffff0000, edpp_mtl);
            }
        }
    }
}

/* Draws the torus of an effect's collision envelope at its current size. */
// FUNCTION: BIONICLE 0x50dc30
void edppDrawTorus(debinftype *dt, int handle) {
    int k;
    float ttime;
    float dtime;
    float tt;
    float tr1;
    float tr2;
    float tr3;
    NUVEC tvec;

    if (dt->toruslife != 0.0f) {
        tr1 = 0.0f;
        tr2 = 0.0f;
        tr3 = 0.0f;
        if (globaltime > debkeydata[handle].ontime) {
            ttime = globaltime - debkeydata[handle].ontime;
        } else {
            ttime = globaltime - debkeydata[handle].prev_ontime;
        }
        if (ttime > 0.0f && ttime < dt->toruslife) {
            ttime = ttime / dt->toruslife;
            for (k = 0; k < 7; k++) {
                if (dt->torusradius1slot[k].t <= ttime && dt->torusradius1slot[k + 1].t >= ttime) {
                    dtime = dt->torusradius1slot[k + 1].t - dt->torusradius1slot[k].t;
                    tt = ttime - dt->torusradius1slot[k].t;
                    tr1 = (dt->torusradius1slot[k + 1].r - dt->torusradius1slot[k].r) * (tt / dtime) +
                          dt->torusradius1slot[k].r;
                    break;
                }
            }
            for (k = 0; k < 7; k++) {
                if (dt->torusradius2slot[k].t <= ttime && dt->torusradius2slot[k + 1].t >= ttime) {
                    dtime = dt->torusradius2slot[k + 1].t - dt->torusradius2slot[k].t;
                    tt = ttime - dt->torusradius2slot[k].t;
                    tr2 = (dt->torusradius2slot[k + 1].r - dt->torusradius2slot[k].r) * (tt / dtime) +
                          dt->torusradius2slot[k].r;
                    break;
                }
            }
            for (k = 0; k < 7; k++) {
                if (dt->torusradius3slot[k].t <= ttime && dt->torusradius3slot[k + 1].t >= ttime) {
                    dtime = dt->torusradius3slot[k + 1].t - dt->torusradius3slot[k].t;
                    tt = ttime - dt->torusradius3slot[k].t;
                    tr3 = (dt->torusradius3slot[k + 1].r - dt->torusradius3slot[k].r) * (tt / dtime) +
                          dt->torusradius3slot[k].r;
                    break;
                }
            }
            tr1 *= dt->torusbaseradius1;
            tr2 *= dt->torusbaseradius2;
            tr3 *= dt->torusbaseradius2;
            tvec.x = debkeydata[handle].x;
            tvec.y = debkeydata[handle].y;
            tvec.z = debkeydata[handle].z;
            edbitsDrawTorus(&tvec, tr1, tr2, tr3, 0xffff0000, edpp_mtl);
        }
    }
}

/* Makes the instance nearest the cursor the current one. */
// FUNCTION: BIONICLE 0x50f330
void edppDetermineNearest(float ndist) {
    float dist;
    int n;
    NUVEC distv;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1 && edpp_ptls[edpp_curr].handle != 99999) {
        NuVecSub(&distv, &edpp_cam_pos, &edpp_ptls[edpp_curr].pos);
        dist = distv.x * distv.x + distv.y * distv.y + distv.z * distv.z;
        if (dist == 0.0f) {
            return;
        }
    }
    edpp_curr = -1;
    for (n = 0; n < 512; n++) {
        if (edpp_ptls[n].handle != -1 && edpp_ptls[n].handle != 99999) {
            NuVecSub(&distv, &edpp_cam_pos, &edpp_ptls[n].pos);
            dist = distv.x * distv.x + distv.y * distv.y + distv.z * distv.z;
            if (ndist < 0.0f || dist < ndist) {
                edpp_curr = n;
                ndist = dist;
            }
        }
    }
}

/* Outlines the copy cube's contents, or the current instance. */
// FUNCTION: BIONICLE 0x50f440
void edppHighlightNearest(void) {
    int i;
    NUVEC distv;
    NUVEC offset_vec;
    NUVEC new_pos;

    if (edpp_copy_mode != 0) {
        edpp_copy_enclosed = 0;
        for (i = 0; i < 512; i++) {
            if (edpp_ptls[i].handle != -1 && edpp_ptls[i].handle != 99999) {
                NuVecSub(&distv, &edpp_cam_pos, &edpp_ptls[i].pos);
                if (NuFabs(distv.x) <= edpp_copy_size && NuFabs(distv.y) <= edpp_copy_size &&
                    NuFabs(distv.z) <= edpp_copy_size) {
                    edpp_copy_enclosed++;
                    edbitsDrawDiagonalCross(edpp_ptls[i].pos.x, edpp_ptls[i].pos.y, edpp_ptls[i].pos.z, 0.05f, -1, edpp_mtl);
                }
            }
        }
        if (edpp_copy_source_count > 0) {
            for (i = 0; i < edpp_copy_source_count; i++) {
                NuVecSub(&offset_vec, &edpp_ptls[edpp_copy_source[i]].pos, &edpp_copy_source_vec);
                NuVecRotateY(&offset_vec, &offset_vec, edpp_copyroty);
                NuVecAdd(&new_pos, &edpp_cam_pos, &offset_vec);
                edbitsDrawDiagonalCross(new_pos.x, new_pos.y, new_pos.z, 0.05f, 0xff808080, edpp_mtl);
            }
        }
    } else if (edpp_curr != -1) {
        edbitsDrawCube(edpp_ptls[edpp_curr].pos.x, edpp_ptls[edpp_curr].pos.y, edpp_ptls[edpp_curr].pos.z, 0.5f, 0.5f,
                       0.5f, 0, 0, 0, 0, 0, -1, edpp_mtl);
    }
}

/* Draws the editor: camera, cursor, highlights, then the active menu. */
// FUNCTION: BIONICLE 0x50f610
void edppRender(void) {
    edcamSet();
    edppDrawCursor();
    edppHighlightNearest();
    if (edpp_active_menu != NULL) {
        eduiMenuRender(edpp_active_menu);
    }
}

/* The effect type of the current instance. */
#define CURR_DEBINFO debtab[debkeydata[edpp_ptls[edpp_curr].handle].type]

/* The editor's callbacks below are static on the PS2; they are not referenced from this
 * part of the file, so they stay external until the menus that use them are in. */

/* Writes the colour and alpha gradients into the current effect type. */
// FUNCTION: BIONICLE 0x50f630
void cbPtlApplyGrad(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIGPDATA graddata[8];
    int output;
    debinftype *di;
    int i;

    if (grad_item != NULL) {
        output = eduiGradPickRead(grad_item, graddata, 8);
        if (output >= 2 && output <= 8 && edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
            di = CURR_DEBINFO;
            for (i = 0; i < output; i++) {
                di->colslot[i].t = graddata[i].pos;
                di->colslot[i].r = (unsigned char)(graddata[i].r * 255.0f);
                di->colslot[i].g = (unsigned char)(graddata[i].g * 255.0f);
                di->colslot[i].b = (unsigned char)(graddata[i].b * 255.0f);
            }
            GenericDebinfoDmaTypeUpdate(di);
        }
    }
    if (grad_alpha_item != NULL) {
        output = eduiGradPickRead(grad_alpha_item, graddata, 8);
        if (output >= 2 && output <= 8 && edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
            di = CURR_DEBINFO;
            for (i = 0; i < output; i++) {
                di->alpslot[i].t = graddata[i].pos;
                di->alpslot[i].a = graddata[i].r * 255.0f;
            }
            GenericDebinfoDmaTypeUpdate(di);
        }
    }
}

// FUNCTION: BIONICLE 0x50f820
void edptlcbChangeDistortX(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->distortx = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x50f870
void edptlcbChangeDistortY(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->distorty = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x50f8c0
void cbPtlChangeGrav(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->grav = ((EDUIITEM_SLIDER *)item)->actval;
        GenericDebinfoDmaTypeUpdate(CURR_DEBINFO);
    }
}

/* Renames the effect type being created. */
// FUNCTION: BIONICLE 0x50f940
void cbChangeNameMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_create_type != -1 && debtab[edpp_create_type] != NULL) {
        strcpy(debtab[edpp_create_type]->id, ((EDUIITEM_TEXTPICK *)item)->buff);
    }
}

/* Destroys every instance whose effect type is gone. */
// FUNCTION: BIONICLE 0x50f970
void edptlcbDeleteOrphans(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    EDUIMENU *parent;

    for (i = 0; i < 512; i++) {
        if (edpp_ptls[i].type == -1) {
            edppPtlDestroy(i);
        }
    }
    edpp_num_orphans = 0;
    parent = NULL;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

/* Deletes an effect type: its instances go too, or move to the next type of that name. */
// FUNCTION: BIONICLE 0x50f9f0
void edppDeleteEffect(int effectid) {
    int i;
    int newtype;
    int key;

    if (edpp_ptls[edpp_curr].type == effectid) {
        edpp_curr = -1;
    }
    DebFreeOrphansInstantly(debtab[effectid]);
    newtype = LookupDebrisEffectPageIgnore(debtab[effectid]->id, 1, effectid);
    for (i = 0; i < 512; i++) {
        if (edpp_ptls[i].type == effectid) {
            if (newtype == -1) {
                edppPtlDestroy(i);
            } else {
                if (edpp_ptls[i].handle != -1 && edpp_ptls[i].handle != 99999) {
                    debkeydata[edpp_ptls[i].handle].type = newtype;
                }
                edpp_ptls[i].type = newtype;
            }
        }
    }
    for (i = 0; i < maxdebkeys; i++) {
        if (debkeydata[i].type == effectid) {
            if (newtype == -1) {
                key = i;
                DebFreeInstantly(&key);
            } else {
                debkeydata[i].type = newtype;
            }
        }
    }
    debtab[effectid] = NULL;
    edpp_types_used--;
    edppDetermineNearest(1.0f);
}

// FUNCTION: BIONICLE 0x50fb20
void cbPtlDeleteEffect(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;

    parent = NULL;
    edppDeleteEffect(edpp_create_type);
    edpp_create_type = -1;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

// FUNCTION: BIONICLE 0x50fb70
void cbPtlQuickDeleteType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;

    parent = NULL;
    edppDeleteEffect(item->uval);
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

/* Makes a copy of the effect type being created, named after it plus its slot number. */
// FUNCTION: BIONICLE 0x50fbb0
void cbPtlCopyEffect(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;
    int i;
    char tname[16];

    parent = NULL;
    if (edpp_types_used < EDPP_MAX_TYPES && edpp_create_type != -1) {
        for (i = 1; i < EDPP_MAX_TYPES; i++) {
            if (debtab[i] == NULL) {
                debtab[i] = &effecttypes[i];
                *debtab[i] = *debtab[edpp_create_type];
                debtab[i]->DmaDebTypePointer = NULL;
                debtab[i]->timeused = 0.0f;
                if (strlen(debtab[edpp_create_type]->id) <= 12) {
                    // STRING: BIONICLE 0x5dc200
                    sprintf(debtab[i]->id, "%s%03d", debtab[edpp_create_type]->id, i);
                } else {
                    sprintf(tname, "%s", debtab[edpp_create_type]->id);
                    tname[12] = '\0';
                    sprintf(debtab[i]->id, "%s%03d", tname, i);
                }
                edpp_types_used++;
                edpp_create_type = i;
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

/* Deletes the effect type in the clipboard. */
// FUNCTION: BIONICLE 0x50fd20
void edptlcbEmptyClipboard(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;
    int old;

    old = edpp_create_type;
    edpp_create_type = edptl_clipboard_entry;
    parent = NULL;
    edppDeleteEffect(edptl_clipboard_entry);
    edpp_create_type = -1;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
    edpp_create_type = old;
    edptl_clipboard_entry = -1;
}

/* Moves the clipboard's effect type into the current list. */
// FUNCTION: BIONICLE 0x50fd80
void edptlcbPasteClipboard(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;

    debtab[edptl_clipboard_entry]->listid = edpp_effect_list;
    edptl_clipboard_entry = -1;
    parent = NULL;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

/* Moves the effect type being created into the clipboard (list 4). */
// FUNCTION: BIONICLE 0x50fdd0
void edptlcbCutClipboard(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;

    debtab[edpp_create_type]->listid = 4;
    edptl_clipboard_entry = edpp_create_type;
    parent = NULL;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

// FUNCTION: BIONICLE 0x50fe20
void edptlcbApplyBounceOffset(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        edpp_ptls[edpp_curr].refoff = ((EDUIITEM_SLIDER *)item)->actval;
        debkeydata[edpp_ptls[edpp_curr].handle].refoff = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x50fe60
void edptlcbApplyBounceFactor(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        edpp_ptls[edpp_curr].refbounce = ((EDUIITEM_SLIDER *)item)->actval;
        debkeydata[edpp_ptls[edpp_curr].handle].refbounce = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x50fea0
void edptlcbApplyGhostTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->ghosttime = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x50fef0
void edptlcbApplyStarPoints(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->starpoints = (short)((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x50ff40
void edptlcbApplyStarRatio(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->starratio = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x50ff90
void edptlcbChangeRampTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->ramptime = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x50ffe0
void cbPtlChangeEmitVel(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->emitmag = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* One slider of the variable-emit, variable-start and start-velocity menus: x. */
// FUNCTION: BIONICLE 0x510020
void cbPtlChangeX(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_SLIDER *sl;
    debinftype *dt;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        sl = (EDUIITEM_SLIDER *)item;
        if (menu != NULL) {
            if (menu == ptlvaremitmenu) {
                dt->variable_emit.x = sl->actval;
            } else if (menu == ptlvarstartmenu) {
                dt->variable_start.x = sl->actval;
            } else if (menu == ptlstartvelmenu) {
                dt->start_velocity.x = sl->actval;
            }
        }
    }
}

/* y: a length, or an angle (in 65536ths of a turn) for the rotating generators. */
// FUNCTION: BIONICLE 0x5100a0
void cbPtlChangeY(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        if (menu != NULL) {
            if (menu == ptlvaremitmenu) {
                if (dt->gensort == 0 || dt->gensort == 8 || dt->gensort == 9 || dt->gensort == 10) {
                    dt->variable_emit.y = ((EDUIITEM_SLIDER *)item)->actval;
                } else if (dt->gensort == 6 || dt->gensort == 7 || dt->gensort == 11 || dt->gensort == 12) {
                    dt->variable_emit.y = (float)(int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
                }
            } else if (menu == ptlvarstartmenu) {
                if (dt->gensort == 0 || dt->gensort == 8 || dt->gensort == 9 || dt->gensort == 10) {
                    dt->variable_start.y = ((EDUIITEM_SLIDER *)item)->actval;
                } else if (dt->gensort == 6 || dt->gensort == 7 || dt->gensort == 11 || dt->gensort == 12) {
                    dt->variable_start.y = (float)(int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
                }
            } else if (menu == ptlstartvelmenu) {
                if (dt->gensort == 0 || dt->gensort == 8 || dt->gensort == 9 || dt->gensort == 10) {
                    dt->start_velocity.y = ((EDUIITEM_SLIDER *)item)->actval;
                } else if (dt->gensort == 6 || dt->gensort == 7 || dt->gensort == 11 || dt->gensort == 12) {
                    dt->start_velocity.y = (float)(int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
                }
            }
        }
    }
}

/* z: as y, and for the cone generator (11) the start angle is kept within the half
 * turn's room left by the emit angle. */
// FUNCTION: BIONICLE 0x5101f0
void cbPtlChangeZ(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        if (menu != NULL) {
            if (menu == ptlvaremitmenu) {
                if (dt->gensort == 0 || dt->gensort == 8 || dt->gensort == 9 || dt->gensort == 10) {
                    dt->variable_emit.z = ((EDUIITEM_SLIDER *)item)->actval;
                } else if (dt->gensort == 6 || dt->gensort == 7 || dt->gensort == 12) {
                    dt->variable_emit.z = (float)(int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
                } else if (dt->gensort == 11) {
                    dt->variable_emit.z = (float)(int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
                    dt->variable_start.z = MIN(dt->variable_start.z, 16384.0f - dt->variable_emit.z);
                    dt->variable_start.z = MAX(dt->variable_start.z, -(16384.0f - dt->variable_emit.z));
                }
            } else if (menu == ptlvarstartmenu) {
                if (dt->gensort == 0 || dt->gensort == 8 || dt->gensort == 9 || dt->gensort == 10) {
                    dt->variable_start.z = ((EDUIITEM_SLIDER *)item)->actval;
                } else if (dt->gensort == 6 || dt->gensort == 7 || dt->gensort == 12) {
                    dt->variable_start.z = (float)(int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
                } else if (dt->gensort == 11) {
                    dt->variable_start.z = (float)(int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
                    dt->variable_emit.z = MIN(dt->variable_emit.z, 16384.0f - dt->variable_start.z);
                    dt->variable_emit.z = MAX(dt->variable_emit.z, -(16384.0f - dt->variable_start.z));
                }
            } else if (menu == ptlstartvelmenu) {
                if (dt->gensort == 0 || dt->gensort == 8 || dt->gensort == 9 || dt->gensort == 10) {
                    dt->start_velocity.z = ((EDUIITEM_SLIDER *)item)->actval;
                } else if (dt->gensort == 6 || dt->gensort == 7 || dt->gensort == 11 || dt->gensort == 12) {
                    dt->start_velocity.z = (float)(int)(((EDUIITEM_SLIDER *)item)->actval * 182.04445f);
                }
            }
        }
    }
}

/* The cut-off sliders keep cuton <= cutoff. */
// FUNCTION: BIONICLE 0x510480
void cbPtlChangeCutOff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;
    float val;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        val = ((EDUIITEM_SLIDER *)item)->actval;
        dt->cutoff = val;
        if (val < dt->cuton) {
            dt->cuton = val;
        }
    }
}

// FUNCTION: BIONICLE 0x5104e0
void cbPtlChangeCutOn(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;
    float val;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        val = ((EDUIITEM_SLIDER *)item)->actval;
        dt->cuton = val;
        if (val > dt->cutoff) {
            dt->cutoff = val;
        }
    }
}

// FUNCTION: BIONICLE 0x510540
void cbPtlChangeDrawCutOff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->drawcutoff = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x510580
void cbPtlChangeSoundCutOff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->soundcutoff = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x5105c0
void cbPtlChangeCameraCutOff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->camcutoff = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

/* Works out how many particles a type holds in all, from its rate and its on/off cycle,
 * and resizes the running effects of that type. */
static void UpdateTotalPtls(debinftype *dt) {
    float on_time;
    float elapsed_time;
    float remaining_time;
    float ratio;
    int i;

    ratio = 0.0f;
    elapsed_time = 0.0f;
    while (elapsed_time < dt->etime) {
        on_time = dt->ival_on_ran + dt->ival_on;
        remaining_time = dt->etime - elapsed_time;
        if (remaining_time < on_time) {
            ratio += remaining_time;
            elapsed_time += remaining_time;
        } else {
            ratio += on_time;
            elapsed_time += on_time;
        }
        remaining_time = dt->etime - elapsed_time;
        if (remaining_time < dt->ival_off) {
            elapsed_time += remaining_time;
        } else {
            elapsed_time += dt->ival_off;
        }
    }
    ratio = ratio / elapsed_time;
    dt->debnum = (short)((float)dt->partspersec * ratio * dt->etime);
    if (dt->debnum < 1) {
        dt->debnum = 1;
    }
    dt->debnum = (dt->numghosts + 1) * dt->debnum;
    for (i = 0; i < 512; i++) {
        if (edpp_ptls[i].handle != -1 && edpp_ptls[i].handle != 99999 &&
            debtab[debkeydata[edpp_ptls[i].handle].type] == dt) {
            DebReAlloc(&debkeydata[edpp_ptls[i].handle], dt->debnum);
        }
    }
}

// FUNCTION: BIONICLE 0x510760
void cbPtlChangeGenRate(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        dt->partspersec = (short)((EDUIITEM_SLIDER *)item)->actval;
        UpdateTotalPtls(dt);
    }
}

// FUNCTION: BIONICLE 0x5107b0
void cbCancelChangeGenRateMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(changegenratemenu);
    changegenratemenu = NULL;
}

/* A menu with one slider: the type's particles per second. */
// FUNCTION: BIONICLE 0x5107d0
void cbChangeGenRateMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;
    debinftype *dt;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        // STRING: BIONICLE 0x5dcd4c
        changegenratemenu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, cbCancelChangeGenRateMenu, "Particles per Second");
        if (changegenratemenu != NULL) {
            eduiMenuAddItem(changegenratemenu,
                            eduiItemSliderCreateInt(0, &attr, 0, cbPtlChangeGenRate, 0, (int)(superscale * 1200.0f),
                                                    dt->partspersec, "Particles per Second"));
            eduiMenuAttach(menu, changegenratemenu);
            changegenratemenu->x = menu->x + 10;
            changegenratemenu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x5108e0
void cbPtlChangeETime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        dt->etime = ((EDUIITEM_SLIDER *)item)->actval;
        UpdateTotalPtls(dt);
    }
}

// FUNCTION: BIONICLE 0x510930
void cbCancelChangeETimeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(etimemenu);
    etimemenu = NULL;
}

/* A menu with one slider: the particles' life. */
// FUNCTION: BIONICLE 0x510950
void cbChangeETimeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;
    debinftype *dt;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        // STRING: BIONICLE 0x5dcd64
        etimemenu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, cbCancelChangeETimeMenu, "Particle Life");
        if (etimemenu != NULL) {
            eduiMenuAddItem(etimemenu, eduiItemSliderCreate(0, &attr, 0, cbPtlChangeETime, 0.0f, 10.0f, dt->etime,
                                                            "Particle Life"));
            eduiMenuAttach(menu, etimemenu);
            etimemenu->x = menu->x + 10;
            etimemenu->y = menu->y + 40;
        }
    }
}

/* Applies the jibber sliders to the current type. */
// FUNCTION: BIONICLE 0x510a50
void cbPtlApplyJib(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        if (grad_jib_x_freq_item != NULL) {
            dt->jibxfreq = ((EDUIITEM_SLIDER *)grad_jib_x_freq_item)->actval;
        }
        if (grad_jib_x_amp_item != NULL) {
            dt->jibxamp = ((EDUIITEM_SLIDER *)grad_jib_x_amp_item)->actval;
        }
        if (grad_jib_y_freq_item != NULL) {
            dt->jibyfreq = ((EDUIITEM_SLIDER *)grad_jib_y_freq_item)->actval;
        }
        if (grad_jib_y_amp_item != NULL) {
            dt->jibyamp = ((EDUIITEM_SLIDER *)grad_jib_y_amp_item)->actval;
        }
        GenericDebinfoDmaTypeUpdate(dt);
    }
}

/* Copies the width gradient to the height one (item 1) or back. */
// FUNCTION: BIONICLE 0x510ae0
void cbPtlCopySize(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;
    EDUIITEM *gi;
    float tval;
    int i;

    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        for (i = 0; i < 8; i++) {
            if (item->uval == 1) {
                dt->hslot[i].t = dt->wslot[i].t;
                dt->hslot[i].h = dt->wslot[i].w;
            } else {
                dt->wslot[i].t = dt->hslot[i].t;
                dt->wslot[i].w = dt->hslot[i].h;
            }
        }
        if (item->uval == 1) {
            gi = grad_size_h_item;
        } else {
            gi = grad_size_w_item;
        }
        while (((EDUIITEM_GRADPICK *)gi)->stages != NULL) {
            eduiGradStageDelete(gi, ((EDUIITEM_GRADPICK *)gi)->stages);
        }
        for (i = 0; i < 8; i++) {
            if (item->uval == 1) {
                tval = (dt->hslot[i].h - dt->minsize) / (dt->maxsize - dt->minsize);
                eduiGradStageAddRGB(grad_size_h_item, dt->hslot[i].t, tval, tval, tval);
                if (dt->hslot[i].t == 1.0f) {
                    break;
                }
            } else {
                tval = (dt->wslot[i].w - dt->minsize) / (dt->maxsize - dt->minsize);
                eduiGradStageAddRGB(grad_size_w_item, dt->wslot[i].t, tval, tval, tval);
                if (dt->wslot[i].t == 1.0f) {
                    break;
                }
            }
        }
        GenericDebinfoDmaTypeUpdate(dt);
    }
}

/* Writes the width and height gradients and their range into the current type. */
// FUNCTION: BIONICLE 0x510dd0
void cbPtlApplySize(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIGPDATA graddata[8];
    int output;
    float minval;
    float maxval;
    debinftype *di;
    int i;

    if (grad_size_min_item != NULL && grad_size_max_item != NULL && grad_size_h_item != NULL &&
        grad_size_w_item != NULL) {
        output = eduiGradPickRead(grad_size_w_item, graddata, 8);
        minval = ((EDUIITEM_SLIDER *)grad_size_min_item)->actval;
        maxval = ((EDUIITEM_SLIDER *)grad_size_max_item)->actval;
        if (output >= 2 && output <= 8 && edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
            di = CURR_DEBINFO;
            for (i = 0; i < output; i++) {
                di->wslot[i].t = graddata[i].pos;
                di->wslot[i].w = (maxval - minval) * graddata[i].r + minval;
            }
            di->minsize = minval;
            di->maxsize = maxval;
            GenericDebinfoDmaTypeUpdate(di);
        }
        output = eduiGradPickRead(grad_size_h_item, graddata, 8);
        if (output >= 2 && output <= 8 && edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
            di = CURR_DEBINFO;
            for (i = 0; i < output; i++) {
                di->hslot[i].t = graddata[i].pos;
                di->hslot[i].h = (maxval - minval) * graddata[i].r + minval;
            }
            di->minsize = minval;
            di->maxsize = maxval;
            GenericDebinfoDmaTypeUpdate(di);
        }
    }
}

/* Writes the rotation gradient and its range (angles in 65536ths of a turn). */
// FUNCTION: BIONICLE 0x5110d0
void cbPtlApplyRot(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIGPDATA graddata[8];
    int output;
    float minval;
    float maxval;
    debinftype *di;
    int i;

    if (grad_rot_min_item != NULL && grad_rot_max_item != NULL && grad_rot_item != NULL) {
        output = eduiGradPickRead(grad_rot_item, graddata, 8);
        minval = ((EDUIITEM_SLIDER *)grad_rot_min_item)->actval;
        maxval = ((EDUIITEM_SLIDER *)grad_rot_max_item)->actval;
        if (minval == maxval) {
            maxval += 0.1f;
        }
        if (output >= 2 && output <= 8 && edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
            di = CURR_DEBINFO;
            for (i = 0; i < output; i++) {
                di->rotslot[i].t = graddata[i].pos;
                di->rotslot[i].r = (float)(int)(((maxval - minval) * graddata[i].r + minval) * 182.04445f);
            }
            di->minrot = minval;
            di->maxrot = maxval;
            GenericDebinfoDmaTypeUpdate(di);
        }
    }
}

// FUNCTION: BIONICLE 0x511210
void cbPtlSelType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    ptltypemenu = NULL;
    edpp_active_menu = NULL;
    edpp_create_type = item->uval;
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
}

/* Changes the type's generator sort; the angles of the cone generators are rescaled. */
// FUNCTION: BIONICLE 0x511240
void cbPtlSelGSort(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;

    eduiMenuDetach(menu);
    edpp_active_menu = NULL;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        if (dt->gensort != item->uval) {
            if (dt->gensort == 6 && item->uval == 11) {
                dt->variable_emit.z /= 2.0f;
                dt->variable_start.z /= 2.0f;
                dt->start_velocity.z /= 2.0f;
            } else if (dt->gensort == 11 && item->uval == 6) {
                dt->variable_emit.z *= 2.0f;
                dt->variable_start.z *= 2.0f;
                dt->start_velocity.z *= 2.0f;
            } else if (dt->gensort == 6 && item->uval == 12) {
            } else if (dt->gensort == 12 && item->uval == 6) {
            } else {
                dt->variable_emit.x = 0.0f;
                dt->variable_emit.y = 0.0f;
                dt->variable_emit.z = 0.0f;
                dt->variable_start.x = 0.0f;
                dt->variable_start.y = 0.0f;
                dt->variable_start.z = 0.0f;
                dt->start_velocity.x = 0.0f;
                dt->start_velocity.y = 0.0f;
                dt->start_velocity.z = 0.0f;
                dt->numghosts = 0;
                dt->ramptime = 0.0f;
            }
        }
        dt->gensort = item->uval;
        debkeydata[edpp_ptls[edpp_curr].handle].genptr = gensorttab[item->uval];
    }
}

/* Changes the type's generator code. */
// FUNCTION: BIONICLE 0x511380
void cbPtlSelGCode(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    eduiMenuDetach(menu);
    edpp_active_menu = NULL;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->gencode = item->uval - 1;
        debkeydata[edpp_ptls[edpp_curr].handle].gencode = gencodetab[item->uval];
    }
}

// FUNCTION: BIONICLE 0x511410
void cbCancelMessageMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(messagemenu);
    messagemenu = NULL;
}

/* A one-line message box under parent: green for flag 1, blue otherwise (name ours). */
// FUNCTION: BIONICLE 0x511430
static void edppMessageMenu(int flag, EDUIMENU *parent, char *message) {
    EDUIATTR attr;

    attr.acol[0] = 0x800000c0;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (flag == 1) {
        attr.acol[0] = 0x8000c000;
    }
    messagemenu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, cbCancelMessageMenu, "Message");
    if (messagemenu != NULL) {
        eduiMenuAddItem(messagemenu, eduiItemSelCreate(1, &attr, 0, 0, NULL, message));
        eduiMenuAttach(parent, messagemenu);
        messagemenu->x = parent->x + 10;
        messagemenu->y = parent->y + 40;
    }
}

/* Chooses which effect list is shown and its first type. */
// FUNCTION: BIONICLE 0x5114f0
void cbSelEffectList(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;
    int i;

    parent = NULL;
    if (item->uval != edpp_effect_list) {
        edpp_effect_list = item->uval;
        edpp_create_type = -1;
        for (i = 1; i < EDPP_MAX_TYPES; i++) {
            if (debtab[i] != NULL && debtab[i]->listid == edpp_effect_list) {
                edpp_create_type = i;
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

// FUNCTION: BIONICLE 0x511580
void cbCancelEffectListMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(effectlistmenu);
    effectlistmenu = NULL;
}

/* The effect list menu: general, level and character lists. */
// FUNCTION: BIONICLE 0x5115a0
void cbEffectListMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    // STRING: BIONICLE 0x5dcd7c
    effectlistmenu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, cbCancelEffectListMenu, "Effect List");
    if (effectlistmenu != NULL) {
        // STRING: BIONICLE 0x5dcd74
        eduiMenuAddItem(effectlistmenu, eduiItemCheckCreate(0, &attr, edpp_effect_list == 0, 1, cbSelEffectList, "General"));
        // STRING: BIONICLE 0x5ca0a0
        eduiMenuAddItem(effectlistmenu, eduiItemCheckCreate(1, &attr, edpp_effect_list == 1, 1, cbSelEffectList, "Level"));
        // STRING: BIONICLE 0x5dc058
        eduiMenuAddItem(effectlistmenu, eduiItemCheckCreate(5, &attr, edpp_effect_list == 5, 1, cbSelEffectList, "Char"));
        eduiMenuAttach(menu, effectlistmenu);
        effectlistmenu->x = menu->x + 10;
        effectlistmenu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x5116d0
void edptlcbSetSwitchType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        edpp_ptls[edpp_curr].trigger_type = item->uval;
        debkeydata[edpp_ptls[edpp_curr].handle].trigger_type = item->uval;
    }
    eduiMenuDetach(menu);
    eduiMenuDestroy(menu);
    edptl_switchtype_menu = NULL;
}

// FUNCTION: BIONICLE 0x511730
void edptlcbSetSwitchId(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        edpp_ptls[edpp_curr].trigger_id = (int)((EDUIITEM_SLIDER *)item)->actval;
        debkeydata[edpp_ptls[edpp_curr].handle].trigger_id = (int)((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x511780
void edptlcbSetSwitchVar(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        edpp_ptls[edpp_curr].trigger_var = ((EDUIITEM_SLIDER *)item)->actval;
        debkeydata[edpp_ptls[edpp_curr].handle].trigger_var = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x5117c0
void edptlcbCancelSwitchTypeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_switchtype_menu);
    edptl_switchtype_menu = NULL;
}

/* Picks what kind of switch triggers the current instance. */
// FUNCTION: BIONICLE 0x5117e0
void edptlcbSwitchTypeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    // STRING: BIONICLE 0x5dc298
    edptl_switchtype_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edptlcbCancelSwitchTypeMenu, "Switch Type");
    if (edptl_switchtype_menu != NULL) {
        eduiMenuAddItem(edptl_switchtype_menu,
                        eduiItemCheckCreate(0, &attr, edpp_ptls[edpp_curr].trigger_type == 0, 1, edptlcbSetSwitchType,
                                            // STRING: BIONICLE 0x5c8708
                                            "None"));
        eduiMenuAddItem(edptl_switchtype_menu,
                        eduiItemCheckCreate(1, &attr, edpp_ptls[edpp_curr].trigger_type == 1, 1, edptlcbSetSwitchType,
                                            // STRING: BIONICLE 0x5dc288
                                            "Global Switch"));
        eduiMenuAttach(menu, edptl_switchtype_menu);
        edptl_switchtype_menu->x = menu->x + 10;
        edptl_switchtype_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x5118f0
void edptlcbCancelSwitchMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_switch_menu);
    edptl_switch_menu = NULL;
}

/* The instance's switch: type, id and variable. */
// FUNCTION: BIONICLE 0x511910
void edptlcbSwitchMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        // STRING: BIONICLE 0x5dc2c0
        edptl_switch_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edptlcbCancelSwitchMenu, "Switch Menu");
        if (edptl_switch_menu != NULL) {
            // STRING: BIONICLE 0x5dc2b0
            eduiMenuAddItem(edptl_switch_menu, eduiItemSelCreate(1, &attr, 0, 0, edptlcbSwitchTypeMenu, "Switch Type..."));
            eduiMenuAddItem(edptl_switch_menu,
                            eduiItemSliderCreateInt(0, &attr, 0, edptlcbSetSwitchId, -1, 129,
                                                    // STRING: BIONICLE 0x5dc2a4
                                                    edpp_ptls[edpp_curr].trigger_id, "Switch ID"));
            eduiMenuAddItem(edptl_switch_menu,
                            eduiItemSliderCreate(0, &attr, 0, edptlcbSetSwitchVar, 0.0f, 20.0f,
                                                 // STRING: BIONICLE 0x5dcd88
                                                 edpp_ptls[edpp_curr].trigger_var, "Switch Var"));
            eduiMenuAttach(menu, edptl_switch_menu);
            edptl_switch_menu->x = menu->x + 10;
            edptl_switch_menu->y = menu->y + 40;
        }
    }
}

/* (name ours) */
// FUNCTION: BIONICLE 0x511a60
void edptlcbSetDebrisRenderGroup(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debris_render_group = (int)((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x511a80
void edptlcbSetGroup(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        edpp_ptls[edpp_curr].group_id = (short)((EDUIITEM_SLIDER *)item)->actval;
        debkeydata[edpp_ptls[edpp_curr].handle].group_id = (short)((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x511ae0
void edptlcbCancelDrawflagMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_drawflag_menu);
    edptl_drawflag_menu = NULL;
}

// FUNCTION: BIONICLE 0x511b00
void edptlcbChangeCSDisable(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->csdisable = item->highlight & 1;
    }
}

// FUNCTION: BIONICLE 0x511b50
void edptlcbCancelGroupMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_group_menu);
    edptl_group_menu = NULL;
}

// FUNCTION: BIONICLE 0x511b70
void edptlcbSetDebrisThinning(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debris_thinning_level = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x511b80
void edptlcbSetDebrisDetail(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debris_detail_level = item->uval;
}

// FUNCTION: BIONICLE 0x511b90
void edptlcbCancelTestDetailMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_testdetail_menu);
    edptl_testdetail_menu = NULL;
}

/* Tries the debris detail and thinning levels. */
// FUNCTION: BIONICLE 0x511bb0
void edptlcbTestDetailMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    // STRING: BIONICLE 0x5dcdcc
    edptl_testdetail_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edptlcbCancelTestDetailMenu, "Detail Level Test");
    if (edptl_testdetail_menu != NULL) {
        eduiMenuAddItem(edptl_testdetail_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edptlcbSetDebrisThinning, 1.0f, 9.0f,
                                             // STRING: BIONICLE 0x5dcdbc
                                             debris_thinning_level, "Thinning Level"));
        eduiMenuAddItem(edptl_testdetail_menu,
                        eduiItemCheckCreate(4, &edblack, debris_detail_level == 4, 1, edptlcbSetDebrisDetail,
                                            // STRING: BIONICLE 0x5dcdb0
                                            "High Detail"));
        eduiMenuAddItem(edptl_testdetail_menu,
                        eduiItemCheckCreate(2, &edblack, debris_detail_level == 2, 1, edptlcbSetDebrisDetail,
                                            // STRING: BIONICLE 0x5dcda0
                                            "Medium Detail"));
        eduiMenuAddItem(edptl_testdetail_menu,
                        eduiItemCheckCreate(1, &edblack, debris_detail_level == 1, 1, edptlcbSetDebrisDetail,
                                            // STRING: BIONICLE 0x5dcd94
                                            "Low Detail"));
        eduiMenuAttach(menu, edptl_testdetail_menu);
        edptl_testdetail_menu->x = menu->x + 10;
        edptl_testdetail_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x511cf0
void edptlcbSetMaxThin(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->maxthin = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

/* Sets or clears one detail level bit of the current instance. */
// FUNCTION: BIONICLE 0x511d40
void edptlcbSetDetail(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != 0) {
        if (item->highlight) {
            edpp_ptls[edpp_curr].detail_levels |= item->uval;
        } else {
            edpp_ptls[edpp_curr].detail_levels &= ~item->uval;
        }
        if (edpp_ptls[edpp_curr].handle != -1 && edpp_ptls[edpp_curr].handle != 99999) {
            DebrisSetDetailLevels(edpp_ptls[edpp_curr].handle, edpp_ptls[edpp_curr].detail_levels);
        }
    }
}

// FUNCTION: BIONICLE 0x511da0
void edptlcbCancelDetailMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_detail_menu);
    edptl_detail_menu = NULL;
}

/* Sets the maximum thinning and which detail levels the current instance is drawn at. */
// FUNCTION: BIONICLE 0x511dc0
void edptlcbDetailMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    // STRING: BIONICLE 0x5dce0c
    edptl_detail_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edptlcbCancelDetailMenu, "Detail Level Settings");
    if (edptl_detail_menu != NULL) {
        if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
            eduiMenuAddItem(edptl_detail_menu,
                            eduiItemSliderCreate(0, &edblack, 0, edptlcbSetMaxThin, 1.0f, 9.0f,
                                                 // STRING: BIONICLE 0x5dcdf8
                                                 CURR_DEBINFO->maxthin, "Maximum Thinning"));
            eduiMenuAddItem(edptl_detail_menu,
                            eduiItemToggleCreate(4, &edblack, ((unsigned char)edpp_ptls[edpp_curr].detail_levels & 4) >> 2, 1,
                                                 edptlcbSetDetail, "High Detail"));
            eduiMenuAddItem(edptl_detail_menu,
                            eduiItemToggleCreate(2, &edblack, ((unsigned char)edpp_ptls[edpp_curr].detail_levels & 2) >> 1, 1,
                                                 edptlcbSetDetail, "Medium Detail"));
            eduiMenuAddItem(edptl_detail_menu,
                            eduiItemToggleCreate(1, &edblack, (unsigned char)edpp_ptls[edpp_curr].detail_levels & 1, 1,
                                                 edptlcbSetDetail, "Low Detail"));
            eduiMenuAddItem(edptl_detail_menu,
                            // STRING: BIONICLE 0x5dcde0
                            eduiItemSelCreate(1, &edblack, 0, 0, edptlcbTestDetailMenu, "Detail Level Test..."));
        }
        eduiMenuAttach(menu, edptl_detail_menu);
        edptl_detail_menu->x = menu->x + 10;
        edptl_detail_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x511f80
void edptlcbCancelPageMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_page_menu);
    edptl_page_menu = NULL;
}

// FUNCTION: BIONICLE 0x511fa0
void edptlcbSetDpadMode(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edpp_dpad_mode = item->uval;
}

// FUNCTION: BIONICLE 0x511fb0
void edptlcbCancelDpadModeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(dpadmodemenu);
    dpadmodemenu = NULL;
}

/* What the pad's d-pad adjusts. */
// FUNCTION: BIONICLE 0x511fd0
void edptlcbDpadModeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    // STRING: BIONICLE 0x5dce58
    dpadmodemenu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edptlcbCancelDpadModeMenu, "Dpad Mode");
    if (dpadmodemenu != NULL) {
        eduiMenuAddItem(dpadmodemenu,
                        // STRING: BIONICLE 0x5dce48
                        eduiItemCheckCreate(0, &attr, edpp_dpad_mode == 0, 1, edptlcbSetDpadMode, "Emitter Rotate"));
        eduiMenuAddItem(dpadmodemenu,
                        // STRING: BIONICLE 0x5dce38
                        eduiItemCheckCreate(1, &attr, edpp_dpad_mode == 1, 1, edptlcbSetDpadMode, "Gravity Rotate"));
        eduiMenuAddItem(dpadmodemenu,
                        // STRING: BIONICLE 0x5dce30
                        eduiItemCheckCreate(2, &attr, edpp_dpad_mode == 2, 1, edptlcbSetDpadMode, "Offset"));
        eduiMenuAddItem(dpadmodemenu,
                        // STRING: BIONICLE 0x5dce24
                        eduiItemCheckCreate(3, &attr, edpp_dpad_mode == 3, 1, edptlcbSetDpadMode, "Reflections"));
        eduiMenuAttach(menu, dpadmodemenu);
        dpadmodemenu->x = menu->x + 10;
        dpadmodemenu->y = menu->y + 40;
    }
}

/* Moves the editor camera to where the game character was. */
// FUNCTION: BIONICLE 0x512130
void edptlcbJumpToGameLocation(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    item->highlight = 0;
    edcamSetPosAng(&entry_position, 0, 0);
}

// FUNCTION: BIONICLE 0x512160
void edptlcbCancelOrphanListMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_orphanlist_menu);
    edptl_orphanlist_menu = NULL;
}

/* Lists the instances whose effect type is gone. */
// FUNCTION: BIONICLE 0x512180
void edptlcbOrphanListMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;

    // STRING: BIONICLE 0x5dce64
    edptl_orphanlist_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edptlcbCancelOrphanListMenu, "Orphan List");
    if (edptl_orphanlist_menu != NULL) {
        for (i = 0; i < 512; i++) {
            if (edpp_ptls[i].type == -1) {
                eduiMenuAddItem(edptl_orphanlist_menu, eduiItemSelCreate(0, &edblack, 0, 0, NULL, edpp_ptls[i].name));
                edui_last_item->text_alignment = 0;
            }
        }
        eduiMenuAttach(menu, edptl_orphanlist_menu);
        edptl_orphanlist_menu->x = menu->x + 10;
        edptl_orphanlist_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x512230
void cbPtlCancelTypeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(ptltypemenu);
    ptltypemenu = NULL;
}

// FUNCTION: BIONICLE 0x512250
void cbPtlCancelQuickDeleteMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_quickdel_menu);
    edptl_quickdel_menu = NULL;
}

/* Lists the effect types of the current list, to delete one. */
// FUNCTION: BIONICLE 0x512270
void cbPtlQuickDeleteMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    int j;

    // STRING: BIONICLE 0x5dce70
    edptl_quickdel_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, cbPtlCancelQuickDeleteMenu, "Quick Delete");
    if (edptl_quickdel_menu != NULL) {
        for (i = 1; i < EDPP_MAX_TYPES; i++) {
            if (debtab[i] != NULL && debtab[i]->listid == edpp_effect_list) {
                for (j = 0; j < 512; j++) {
                    if (edpp_ptls[j].handle != -1 && edpp_ptls[j].handle != 99999 && edpp_ptls[j].type == i) {
                        eduiMenuAddItem(edptl_quickdel_menu,
                                        eduiItemSelCreate(i, &edblack, 0, 1, cbPtlQuickDeleteType, (char *)debtab[i]));
                        goto next;
                    }
                }
                eduiMenuAddItem(edptl_quickdel_menu,
                                eduiItemSelCreate(i, &eddarkred, 0, 1, cbPtlQuickDeleteType, (char *)debtab[i]));
            }
        next:;
        }
        eduiMenuAttach(menu, edptl_quickdel_menu);
        edptl_quickdel_menu->x = menu->x + 10;
        edptl_quickdel_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x512370
void cbPtlCancelColMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(ptlcolmenu);
    ptlcolmenu = NULL;
    grad_item = NULL;
    grad_alpha_item = NULL;
}

/* The colour and alpha (or distortion) gradients of the current type. */
// FUNCTION: BIONICLE 0x512390
void cbPtlColMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;
    debinftype *dt;
    int i;
    float tval;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        // STRING: BIONICLE 0x5dced0
        ptlcolmenu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, cbPtlCancelColMenu, "Particle Colour");
        if (ptlcolmenu != NULL) {
            // STRING: BIONICLE 0x5dcec4
            eduiMenuAddItem(ptlcolmenu, eduiItemGradPickCreate(0, &attr, cbPtlApplyGrad, "Colour Grad"));
            grad_item = edui_last_item;
            for (i = 0; i < 8; i++) {
                eduiGradStageAddRGB(grad_item, dt->colslot[i].t, dt->colslot[i].r / 255.0f,
                                    dt->colslot[i].g / 255.0f, dt->colslot[i].b / 255.0f);
                if (dt->colslot[i].t == 1.0f) {
                    break;
                }
            }
            if (dt->mat == 7) {
                // STRING: BIONICLE 0x5dceb4
                eduiMenuAddItem(ptlcolmenu, eduiItemGreyGradPickCreate(0, &attr, cbPtlApplyGrad, "Distortion Grad"));
            } else {
                // STRING: BIONICLE 0x5dcea8
                eduiMenuAddItem(ptlcolmenu, eduiItemGreyGradPickCreate(0, &attr, cbPtlApplyGrad, "Alpha Grad"));
            }
            grad_alpha_item = edui_last_item;
            for (i = 0; i < 8; i++) {
                tval = dt->alpslot[i].a / 255.0f;
                eduiGradStageAddRGB(grad_alpha_item, dt->alpslot[i].t, tval, tval, tval);
                if (dt->alpslot[i].t == 1.0f) {
                    break;
                }
            }
            if (dt->mat == 7) {
                eduiMenuAddItem(ptlcolmenu, eduiItemSliderCreate(0, &attr, 0, edptlcbChangeDistortX, 0.0f, 1.0f,
                                                                 // STRING: BIONICLE 0x5dce94
                                                                 dt->distortx, "X-axis Distortion"));
                eduiMenuAddItem(ptlcolmenu, eduiItemSliderCreate(0, &attr, 0, edptlcbChangeDistortY, 0.0f, 1.0f,
                                                                 // STRING: BIONICLE 0x5dce80
                                                                 dt->distorty, "Y-axis Distortion"));
            }
        }
        eduiMenuAttach(menu, ptlcolmenu);
        ptlcolmenu->x = menu->x + 10;
        ptlcolmenu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x512640
void cbPtlCancelJibMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(ptljibmenu);
    ptljibmenu = NULL;
    grad_jib_x_freq_item = NULL;
    grad_jib_x_amp_item = NULL;
    grad_jib_y_freq_item = NULL;
    grad_jib_y_amp_item = NULL;
}

/* The four jibber sliders of the current type. */
// FUNCTION: BIONICLE 0x512670
void cbPtlJibMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;
    debinftype *dt;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        // STRING: BIONICLE 0x5dcf20
        ptljibmenu = eduiMenuCreate(70, 70, 180, 300, ed_fnt, cbPtlCancelJibMenu, "Particle Jibber");
        if (ptljibmenu != NULL) {
            eduiMenuAddItem(ptljibmenu, eduiItemSliderCreate(0, &attr, 0, cbPtlApplyJib, 0.0f, 32.0f, dt->jibxfreq,
                                                             // STRING: BIONICLE 0x5dcf10
                                                             "Jibber X Freq"));
            grad_jib_x_freq_item = edui_last_item;
            eduiMenuAddItem(ptljibmenu, eduiItemSliderCreate(0, &attr, 0, cbPtlApplyJib, 0.0f, 1000.0f, dt->jibxamp,
                                                             // STRING: BIONICLE 0x5dcf00
                                                             "Jibber X Amp"));
            grad_jib_x_amp_item = edui_last_item;
            eduiMenuAddItem(ptljibmenu, eduiItemSliderCreate(0, &attr, 0, cbPtlApplyJib, 0.0f, 32.0f, dt->jibyfreq,
                                                             // STRING: BIONICLE 0x5dcef0
                                                             "Jibber Y Freq"));
            grad_jib_y_freq_item = edui_last_item;
            eduiMenuAddItem(ptljibmenu, eduiItemSliderCreate(0, &attr, 0, cbPtlApplyJib, 0.0f, 1000.0f, dt->jibyamp,
                                                             // STRING: BIONICLE 0x5dcee0
                                                             "Jibber Y Amp"));
            grad_jib_y_amp_item = edui_last_item;
            eduiMenuAttach(menu, ptljibmenu);
            ptljibmenu->x = menu->x + 10;
            ptljibmenu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x512840
void edptlcbCancelBounceMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_bounce_menu);
    edptl_bounce_menu = NULL;
}

/* The bounce plane's offset and factor of the current instance. */
// FUNCTION: BIONICLE 0x512860
void edptlcbBounceMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;
    debkeydatatype *dk;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dk = &debkeydata[edpp_ptls[edpp_curr].handle];
        // STRING: BIONICLE 0x5dcf50
        edptl_bounce_menu = eduiMenuCreate(70, 70, 200, 300, ed_fnt, edptlcbCancelBounceMenu, "Particle Bounce");
        if (edptl_bounce_menu != NULL) {
            eduiMenuAddItem(edptl_bounce_menu,
                            eduiItemSliderCreate(0, &attr, 0, edptlcbApplyBounceOffset, (float)superscale * 4.0f,
                                                 // STRING: BIONICLE 0x5dcf40
                                                 (float)superscale * -2.0f, dk->refoff, "Plane Offset"));
            eduiMenuAddItem(edptl_bounce_menu, eduiItemSliderCreate(0, &attr, 0, edptlcbApplyBounceFactor, 0.0f, 2.0f,
                                                                    // STRING: BIONICLE 0x5dcf30
                                                                    dk->refbounce, "Bounce Factor"));
            eduiMenuAttach(menu, edptl_bounce_menu);
            edptl_bounce_menu->x = menu->x + 10;
            edptl_bounce_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x5129b0
void edptlcbCancelGhostMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_ghost_menu);
    edptl_ghost_menu = NULL;
}

// FUNCTION: BIONICLE 0x5129d0
void edptlcbCancelStarMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edptl_star_menu);
    edptl_star_menu = NULL;
}

/* The star effect's number of points and radius ratio. */
// FUNCTION: BIONICLE 0x5129f0
void edptlcbStarMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;
    debinftype *dt;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        // STRING: BIONICLE 0x5dcf84
        edptl_star_menu = eduiMenuCreate(70, 70, 200, 300, ed_fnt, edptlcbCancelStarMenu, "Star Settings");
        if (edptl_star_menu != NULL) {
            eduiMenuAddItem(edptl_star_menu, eduiItemSliderCreateInt(0, &attr, 0, edptlcbApplyStarPoints, 3, 17,
                                                                     // STRING: BIONICLE 0x5dcf70
                                                                     dt->starpoints, "Number of Points"));
            eduiMenuAddItem(edptl_star_menu, eduiItemSliderCreate(0, &attr, 0, edptlcbApplyStarRatio, 0.1f, 0.8f,
                                                                  // STRING: BIONICLE 0x5dcf60
                                                                  dt->starratio, "Radius Ratio"));
            eduiMenuAttach(menu, edptl_star_menu);
            edptl_star_menu->x = menu->x + 10;
            edptl_star_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x512b30
void cbChangeNumCollSpheres(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        CURR_DEBINFO->numspheres = (char)((EDUIITEM_SLIDER *)item)->actval;
    }
}

/* Gives the collision envelope the shape of the width gradient. */
// FUNCTION: BIONICLE 0x512b80
void cbPtlDefaultCollEnv(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    debinftype *dt;
    int i;
    EDUIMENU *parent;

    parent = NULL;
    if (edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
        dt = CURR_DEBINFO;
        for (i = 0; i < 8; i++) {
            dt->sphereslot[i].t = dt->wslot[i].t;
            dt->sphereslot[i].r = dt->wslot[i].w / 10000.0f;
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

/* Writes the collision envelope gradient into the current type. */
// FUNCTION: BIONICLE 0x512ce0
void cbPtlApplyCollEnv(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIGPDATA graddata[8];
    int output;
    float minval;
    float maxval;
    debinftype *di;
    int i;

    if (coll_env_item != NULL) {
        output = eduiGradPickRead(coll_env_item, graddata, 8);
        if (output >= 2 && output <= 8 && edpp_curr != -1 && edpp_ptls[edpp_curr].handle != -1) {
            di = CURR_DEBINFO;
            minval = di->minsize / 10000.0f;
            maxval = di->maxsize / 10000.0f;
            for (i = 0; i < output; i++) {
                di->sphereslot[i].t = graddata[i].pos;
                di->sphereslot[i].r = (maxval - minval) * graddata[i].r + minval;
            }
        }
    }
}
