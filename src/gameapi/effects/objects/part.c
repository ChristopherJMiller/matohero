#include "part.h"
#include "debris.h"
#include "nufloat.h"
#include "numem.h"
#include "nurand.h"
#include "nurndr.h"
#include "nuspecial.h"
#include "nustring.h"
#include "nutrig.h"
#include "gamelib/audio.h"
#include "gamelib/edbits.h"
#include "gamelib/NewTerrain.h"
#include <string.h>

/* The part system: objects (instances of specials or game objects) that move, bounce and
 * are drawn, and the emitters that throw them out (PS2: gameapi/effects/objects/part.c). */

// GLOBAL: BIONICLE 0x609038
ADDPART Default_ADDPART = {
    NULL, NULL, NULL, NULL, NULL,
    0.1f, 0.1f, -5.0f, 0.75f,
    NULL, NULL, -1, 0,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    -1, NULL, -1, -1, 60.0f, 60.0f, -1, -1, -1, NULL, -1,
    2000000.0f, 1.0f / 60.0f, -1, NULL,
    {1.0f, 1.0f, 1.0f},
    0.0f, 0, 0, 0, 0, 0, 0, 1.0f, 0, 0, 0, 0
};

// GLOBAL: BIONICLE 0x609100
int MAXPARTS = 32;

// GLOBAL: BIONICLE 0x609104
int i_part = -1;

// GLOBAL: BIONICLE 0x609108
static float PARTTIME = 0.1f;

// GLOBAL: BIONICLE 0x60910c
static float STOPBOUNCEMOMENTUM = 0.1f;

// GLOBAL: BIONICLE 0x609110
float PARTSCALEUPTIME = 0.5f;

// GLOBAL: BIONICLE 0x609114
unsigned int partseed = 0x5c0999;

// GLOBAL: BIONICLE 0x6c7e80
void *PartRTL;

// GLOBAL: BIONICLE 0x6c7e84
float partglobaltime;

// GLOBAL: BIONICLE 0x6c7e88
int part_types_used;

// GLOBAL: BIONICLE 0x6c7e8c
int part_emits_used;

// GLOBAL: BIONICLE 0x3552220
int part_page_on[8];

// GLOBAL: BIONICLE 0x3552240
PART_TYPEDESC part_types[MAX_PART_TYPES];

// GLOBAL: BIONICLE 0x3555940
PART *Part;

// GLOBAL: BIONICLE 0x3555960
NUGSCN *part_page_scene[8];

// GLOBAL: BIONICLE 0x3555980
int part_platimpactcnt;

// GLOBAL: BIONICLE 0x35559a0
PART_EMITDESC part_emits[MAX_PART_EMITS];

// GLOBAL: BIONICLE 0x3556a80
int part_page_used[8];

// GLOBAL: BIONICLE 0x3556aa0
short part_platimpactlist[4];

/* Clears every part. */
// FUNCTION: BIONICLE 0x4ff8e0
void ResetParts(void) {
    if (Part != NULL) {
        memset(Part, 0, MAXPARTS * sizeof(PART));
    }
    i_part = 0;
}

/* Sets up the part array in the buffer and clears the types and emitters. */
// FUNCTION: BIONICLE 0x4ff920
void InitParts(int maxparts, VARIPTR *ptr, VARIPTR *endptr) {
    int i;
    int j;

    MAXPARTS = maxparts;
    ptr->intaddr = (ptr->intaddr + 15) & ~15;
    Part = (PART *)ptr->intaddr;
    ptr->intaddr += MAXPARTS * sizeof(PART);
    if (Part != NULL) {
        memset(Part, 0, MAXPARTS * sizeof(PART));
    }
    i_part = 0;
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
}

/* Gives a part two random axes to spin about and their speeds. */
// FUNCTION: BIONICLE 0x4ffa50
void NewPartRotation(PART *part) {
    int i;

    for (i = 0; i < 2; i++) {
        do {
            part->rotate_axis[i] = (NuRandIntSeeded(&partseed) % 0xffff) / 0x5555 + 1;
        } while (i == 1 && part->rotate_axis[1] == part->rotate_axis[0]);
        part->rotate_speed[i] = (int)((NuRandFloatSeeded(&partseed) * 2.0f - 1.0f) * 65536.0f);
    }
}

/* Gives a part random spin speeds about all three axes. */
// FUNCTION: BIONICLE 0x4ffad0
void NewPartOrderedRotation(PART *part) {
    part->rotate_speed_x = (int)((NuRandFloatSeeded(&partseed) * 2.0f - 1.0f) * (float)part->rotate_variation_x) + part->rotate_x;
    part->rotate_speed_y = (int)((NuRandFloatSeeded(&partseed) * 2.0f - 1.0f) * (float)part->rotate_variation_y) + part->rotate_y;
    part->rotate_speed_z = (int)((NuRandFloatSeeded(&partseed) * 2.0f - 1.0f) * (float)part->rotate_variation_z) + part->rotate_z;
}

/* Winds the emitters' times back so partglobaltime stays small. */
// FUNCTION: BIONICLE 0x4ffb70
void PartTimeSlip(void) {
    int i;

    for (i = 0; i < MAX_PART_EMITS; i++) {
        if (part_emits[i].type != -1) {
            part_emits[i].lastemit -= 800.0f;
            part_emits[i].ontime -= 800.0f;
            part_emits[i].offtime -= 800.0f;
        }
    }
    partglobaltime -= 800.0f;
}

/* Ends a part: frees its debris and light and calls its kill function. */
// FUNCTION: BIONICLE 0x4ffde0
void KillPart(PART *part, int mode) {
    int key;

    if (part->active) {
        part->active = 0;
        if ((part->flags & 0x20000) && part->gdeb_emitter != NULL) {
            DebFreeInstantly(part->gdeb_emitter);
        }
        if (part->gdeb_light != NULL) {
            rtlDynamicFree(*part->gdeb_light);
            *part->gdeb_light = -1;
        }
        if (part->gdeb_die != -1) {
            key = -1;
            AddFiniteShotDebrisEffect(&key, part->gdeb_die, (NUVEC *)&part->mtx._30, 1);
        }
        if (part->KillFn != NULL) {
            part->KillFn(part, mode);
        }
    }
}

/* Moves an emitter to a random point in its on/off cycle (plus an offset). */
// FUNCTION: BIONICLE 0x4ffe80
void PARTStartOffset(int key, float offset) {
    PART_TYPEDESC *pt;
    PART_EMITDESC *pe;
    float looptime;
    float lastloop;
    float emitival;

    if (key == -1) {
        return;
    }
    pe = &part_emits[key];
    if (pe->type == -1) {
        return;
    }
    pt = &part_types[pe->type];
    if (pt->ival_on_ran == 0.0f && pt->ival_off_ran == 0.0f) {
        looptime = pt->ival_on + pt->ival_off;
        looptime = (float)(int)(partglobaltime / looptime) * looptime;
        looptime = looptime + offset;
        pe->ontime = looptime;
        pe->offtime = looptime + pt->ival_on;
        if (partglobaltime > looptime) {
            do {
                if (!(partglobaltime > pe->offtime)) {
                    break;
                }
                if (pe->ontime >= pe->offtime) {
                    pe->offtime = pt->ival_on + pe->ontime;
                } else {
                    pe->ontime = pt->ival_off + pe->offtime;
                }
            } while (partglobaltime > pe->ontime);
        }
    } else {
        pe->ontime = partglobaltime;
        pe->offtime = NuRandFloatSeeded(&partseed) * pt->ival_on_ran + pt->ival_on + pe->ontime;
    }
    emitival = 1.0f / pt->persec;
    if (pe->offtime < partglobaltime) {
        pe->lastemit = pe->ontime - emitival;
    } else {
        pe->lastemit = (float)(int)(partglobaltime / emitival) * emitival;
    }
    pe->birth = partglobaltime;
}

/* The index of the effect type with this name (-1 if none). */
// FUNCTION: BIONICLE 0x500010
int PARTLookupType(char *name) {
    int i;

    if (name == NULL || name[0] == 0) {
        return -1;
    }
    for (i = 0; i < MAX_PART_TYPES; i++) {
        if (NuStrNICmp(name, part_types[i].id, 16) == 0) {
            return i;
        }
    }
    return -1;
}

/* Like PARTLookupType, but only among the types of one page (or the shared page 0). */
// FUNCTION: BIONICLE 0x500060
int PARTLookupTypePageOnly(char *name, int page) {
    int i;

    if (name == NULL || name[0] == 0) {
        return -1;
    }
    if (page >= 1 && page < 8) {
        for (i = 0; i < MAX_PART_TYPES; i++) {
            if (part_types[i].pageid == page && NuStrNICmp(name, part_types[i].id, 16) == 0) {
                return i;
            }
        }
    }
    for (i = 0; i < MAX_PART_TYPES; i++) {
        if (part_types[i].pageid == 0 && NuStrNCmp(name, part_types[i].id, 16) == 0) {
            return i;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x500100
int GetMaxPartTypes(void) {
    return MAX_PART_TYPES;
}

// FUNCTION: BIONICLE 0x500110
char *GetPartName(int type) {
    if (part_types[type].id[0] != 0) {
        return part_types[type].id;
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x500130
float PARTGetTotalOnTime(int type) {
    if (type >= 0) {
        return part_types[type].ival_on + part_types[type].ival_on_ran;
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x500160
float PARTGetTotalOffTime(int type) {
    if (type >= 0) {
        return part_types[type].ival_off + part_types[type].ival_off_ran;
    }
    return 0.0f;
}

/* Starts an emitter of the type at the position; the emitter's index, or -1. */
// FUNCTION: BIONICLE 0x500190
int AddPARTEffect(int type, NUVEC *pos) {
    int i;

    if (part_emits_used == MAX_PART_EMITS) {
        return -1;
    }
    if (part_types[type].object[0] == -1) {
        return -1;
    }
    {
        for (i = 0; i < MAX_PART_EMITS; i++) {
            if (part_emits[i].type == -1) {
                part_emits[i].pos = *pos;
                part_emits[i].type = type;
                NuStrNCpy(part_emits[i].type_name, part_types[type].id, 16);
                PARTStartOffset(i, 0.0f);
                part_emits[i].pageid = edbits_anim_page;
                part_page_used[edbits_anim_page] = 1;
                part_page_on[edbits_anim_page] = 1;
                part_emits[i].active = 1;
                part_emits[i].emitrotx = 0;
                part_emits[i].emitroty = 0;
                part_emits[i].emitrotz = 0;
                part_emits[i].repeats = 0;
                part_emits[i].objectcounter = 0;
                part_emits[i].camdist = 9999.9f;
                part_emits[i].trigger_type = 0;
                part_emits[i].trigger_id = 0;
                part_emits_used++;
                if (part_page_scene[edbits_anim_page] == NULL) {
                    part_page_scene[edbits_anim_page] = edbits_base_scene;
                }
                return i;
            }
        }
    }
    return -1;
}

/* Stops an emitter. */
// FUNCTION: BIONICLE 0x5002b0
__inline void RemovePARTEffect(int key) {
    if (key != -1 && part_emits[key].type != -1) {
        part_emits[key].type = -1;
        part_emits_used--;
    }
}

// FUNCTION: BIONICLE 0x5002e0
void PARTEmitterPos(int key, float x, float y, float z) {
    if (key != -1 && part_emits[key].type != -1) {
        part_emits[key].pos.x = x;
        part_emits[key].pos.y = y;
        part_emits[key].pos.z = z;
    }
}

/* Starts an emitter that runs for a number of on-periods. */
// FUNCTION: BIONICLE 0x500320
int AddFiniteShotPART(int type, NUVEC *pos, int repeats) {
    int ix;

    if (type == -1) {
        return -1;
    }
    if (part_types[type].object[0] == -1) {
        return -1;
    }
    ix = AddPARTEffect(type, pos);
    if (ix != -1) {
        part_emits[ix].repeats = repeats;
        part_emits[ix].ontime = partglobaltime;
        part_emits[ix].offtime = NuRandFloatSeeded(&partseed) * part_types[type].ival_on_ran + part_types[type].ival_on + partglobaltime;
        part_emits[ix].lastemit = partglobaltime - 1.0f / part_types[type].persec;
    }
    return ix;
}

/* Makes a part from the description; NULL if there is no room or no object for it. */
// FUNCTION: BIONICLE 0x5003c0
PART *AddPart(ADDPART *ap) {
    PART *part;
    NUMTX lmtx;
    NUVEC vec;
    int count;
    int i;

    vec.x = 0.0f;
    vec.y = 0.0f;
    vec.z = -1.0f;
    if ((ap->gobj == NULL && ap->hspecial == NULL && ap->i_obj != -1 && ap->i_obj != 9999)
        || (NULL != ap->hspecial && NuSpecialExistsFn(ap->hspecial) == 0)) {
        return NULL;
    }
    part = &Part[i_part];
    count = 0;
    while (part->active && (part->flags & 0x200) && count < MAXPARTS) {
        i_part++;
        if (i_part == MAXPARTS) {
            i_part = 0;
        }
        part = &Part[i_part];
        count++;
    }
    if (count != MAXPARTS) {
        part = &Part[i_part];
        if (part->active) {
            if (NULL != part->StolenFn) {
                part->StolenFn(part);
            }
            KillPart(part, 0);
        }
        if (ap->mtx != NULL) {
            part->mtx = *ap->mtx;
            lmtx = *ap->mtx;
            NuVecMtxRotate(&vec, &vec, &lmtx);
            part->yrot = NuAtan2D(vec.x, vec.z);
            NuVecRotateY(&vec, &vec, -part->yrot);
            part->xrot = -NuAtan2D(vec.y, vec.z);
        } else {
            if (ap->pos == NULL) {
                return NULL;
            }
            NuMtxSetTranslation(&part->mtx, ap->pos);
        }
        part->owner = ap->owner;
        part->start_pos = *(NUVEC *)&part->mtx._30;
        part->target = ap->target;
        part->owner_flags = ap->owner_flags;
        part->mom = *ap->mom;
        part->maxlifeleft = part->lifeleft = ap->lifeleft;
        part->id = -1;
        part->player_id = -1;
        part->scaletime = ap->frametime;
        part->scaledir = 1;
        part->target_radius = ap->radius;
        part->radius = (part->scaletime / PARTSCALEUPTIME) * part->target_radius;
        part->collide_radius = ap->collide_radius;
        part->draw_scale = ap->draw_scale;
        part->gravity = ap->gravity;
        part->bounce = ap->bounce;
        part->height = ap->height;
        part->i_obj = ap->i_obj;
        part->active = 1;
        part->stopped = 0;
        part->flags = ap->flags;
        part->misc1 = 0;
        if (ap->rtl != NULL) {
            part->lcol[0] = ap->rtl->cols[0];
            part->ldir[0] = ap->rtl->dirs[0];
            part->lcol[1] = ap->rtl->cols[1];
            part->ldir[1] = ap->rtl->dirs[1];
            part->lcol[2] = ap->rtl->cols[2];
            part->ldir[2] = ap->rtl->dirs[2];
            part->lamb = *(NUVEC *)&ap->rtl->amb;
            part->lit = 1;
        } else {
            part->lit = 0;
            if (ap->tint.x == 1.0f && ap->tint.y == 1.0f && ap->tint.z == 1.0f) {
                part->tinted = 0;
            } else {
                part->lamb = ap->tint;
                part->tinted = 1;
            }
        }
        part->ptr_hspecial = ap->hspecial;
        if (part->ptr_hspecial != NULL) {
            part->hspecial = *part->ptr_hspecial;
        } else {
            memset(&part->hspecial, 0, sizeof(part->hspecial));
        }
        part->gobj = ap->gobj;
        part->time = 0.0f;
        part->min.x = part->mtx._30 - part->target_radius;
        part->impact = 0;
        part->impacted_platform = 0;
        part->max.x = part->mtx._30 + part->target_radius;
        part->min.y = part->mtx._31 - part->target_radius;
        part->max.y = part->mtx._31 + part->target_radius;
        part->min.z = part->mtx._32 - part->target_radius;
        part->max.z = part->mtx._32 + part->target_radius;
        part->ExtraFn = ap->ExtraFn;
        part->MoveFn = ap->MoveFn;
        part->DeflectFn = ap->DeflectFn;
        part->ImpactFn = ap->ImpactFn;
        part->CollideFn = ap->CollideFn;
        part->KillFn = ap->KillFn;
        part->UpdateFn = ap->UpdateFn;
        part->StopFn = ap->StopFn;
        part->StolenFn = ap->StolenFn;
        part->DrawFn = ap->DrawFn;
        part->rotate_x = ap->rotate_x;
        part->rotate_y = ap->rotate_y;
        part->rotate_z = ap->rotate_z;
        part->rotate_variation_x = ap->rotate_variation_x;
        part->rotate_variation_y = ap->rotate_variation_y;
        part->rotate_variation_z = ap->rotate_variation_z;
        part->rotate_speed_x = 0;
        part->rotate_speed_y = 0;
        part->rotate_speed_z = 0;
        part->rotate_speed[0] = 0;
        part->rotate_speed[1] = 0;
        if (part->flags & 0x80) {
            NewPartRotation(part);
        }
        if (part->flags & 0x100000) {
            NewPartOrderedRotation(part);
        }
        if (ap->make_emitter != -1) {
            part->local_gdeb_emitter = -1;
            part->gdeb_emitter = &part->local_gdeb_emitter;
            AddDebrisEffect(part->gdeb_emitter, ap->make_emitter, part->mtx._30, part->mtx._31, part->mtx._32);
            DebrisPopulateInstance(*part->gdeb_emitter, 0.0f);
        } else {
            part->gdeb_emitter = ap->emitter;
        }
        part->gdeb_trail1 = ap->trail1;
        part->gdeb_trail1_persec = ap->trail1_persec;
        part->gdeb_trail2 = ap->trail2;
        part->gdeb_trail2_persec = ap->trail2_persec;
        part->gdeb_impact = ap->impact_debris;
        part->gpart_impact = ap->impact_part;
        part->gdeb_die = ap->die_debris;
        part->lastmtx = part->mtx;
        part->streak = NULL;
        part->firstframe = 1;
        part->ignoreId = ap->ignore_id;
        part->damage = 1;
        part->damageGoodie = 1;
        part->damageBaddie = 1;
        if ((part->flags & 0x2000) && ap->light != NULL && PartRTL != NULL) {
            part->gdeb_light = ap->light;
            *ap->light = rtlDynamicAllocTemplate(PartRTL, ap->light_id);
        }
        i_part++;
        if (i_part == MAXPARTS) {
            i_part = 0;
        }
        return part;
    }
    return NULL;
}

/* Runs the emitters: switches them on and off and throws out the parts due this frame. */
// FUNCTION: BIONICLE 0x500aa0
void UpdatePartEmits(float frametime) {
    NUHSPECIAL hspecial;
    int j;
    float lastcamdist;
    ADDPART ap;
    float nextemit;
    int i;
    PART_TYPEDESC *pt;
    PART_EMITDESC *pe;
    int iterations;
    float emitival;
    NUVEC mom;
    NUVEC pos;
    NUMTX orient;
    int whichobject;
    int setswitch[32][2];
    int setswitchptr;
    short rx;
    short ry;
    short rz;

    setswitchptr = -1;
    for (i = 0; i < MAX_PART_EMITS; i++) {
        if (part_page_on[part_emits[i].pageid] == 0 || part_emits[i].type == -1) {
            continue;
        }
        pt = &part_types[part_emits[i].type];
        if (pt->object[0] == -1) {
            continue;
        }
        emitival = 1.0f / pt->persec;
        pe = &part_emits[i];
        if (pe->trigger_type == 1 && pe->active != 2) {
            if (pe->trigger_id != -1) {
                switch (object_switches[pe->trigger_id]) {
                case 0:
                    pe->active = 0;
                    break;
                case 1:
                    pe->active = 1;
                    break;
                case 2:
                    pe->active = 2;
                    setswitchptr = (setswitchptr + 1) & 31;
                    setswitch[setswitchptr][1] = 4;
                    setswitch[setswitchptr][0] = pe->trigger_id;
                    break;
                case 3:
                    pe->active = 2;
                case 4:
                    setswitchptr = (setswitchptr + 1) & 31;
                    setswitch[setswitchptr][1] = 0;
                    setswitch[setswitchptr][0] = pe->trigger_id;
                    break;
                }
            }
            if (2 == pe->active) {
                float diff;

                PARTStartOffset(i, 0.0f);
                diff = pe->ontime - partglobaltime;
                pe->ontime = pe->ontime - diff;
                pe->offtime = pe->offtime - diff;
                pe->lastemit = partglobaltime - emitival;
            }
        }
        lastcamdist = pe->camdist;
        pe->camdist = CameraEmitterDistance(&pe->pos);
        if (0 != pe->sounds) {
            j = 0;
            while (j < 4) {
                if (pt->sound_id[j] != -1) {
                    SetSfxBit_On(pt->sound_id[j]);
                    if (pt->sound_type[j] == PART_SOUND_CONTINUOUS) {
                        PlaySfxById(pt->sound_id[j], &pe->pos);
                    }
                }
                j++;
            }
        }
        iterations = 0;
        if (pt->flags & 0x400000) {
            if (!(pe->camdist < pt->cutoff) || !(lastcamdist >= pt->cutoff)) {
                if (pe->ontime > pe->offtime) {
                    pe->offtime = frametime + pe->offtime;
                    pe->ontime = frametime + pe->ontime;
                    pe->lastemit = frametime + pe->lastemit;
                }
            } else {
                pe->ontime = partglobaltime;
                pe->lastemit = partglobaltime - emitival + 0.001f;
                pe->offtime = pe->ontime - 1.0f;
            }
        }
        nextemit = emitival + pe->lastemit;
        if (partglobaltime + frametime > nextemit) {
            do {
                if (iterations++ >= 100) {
                    break;
                }
                if (nextemit >= pe->offtime) {
                    do {
                        if (!(nextemit > pe->ontime && partglobaltime + frametime > nextemit)) {
                            break;
                        }
                        if (pe->ontime >= pe->offtime) {
                            float r = NuRandFloatSeeded(&partseed);
                            char hadsounds = pe->sounds;

                            pe->offtime = r * pt->ival_on_ran + (pt->ival_on + pe->ontime);
                            if (0 != hadsounds && pe->active != 0) {
                                for (j = 0; j < 4; j++) {
                                    if (!(pt->sound_id[j] != -1 && pt->sound_type[j] == PART_SOUND_ONEDGE)) {
                                        continue;
                                    }
                                    PlaySfxById(pt->sound_id[j], &pe->pos);
                                }
                            }
                            if (pe->repeats != 0 && --pe->repeats == 0) {
                                RemovePARTEffect(i);
                                nextemit = partglobaltime + 99999.9f;
                            }
                        
                        } else {
                            float r = NuRandFloatSeeded(&partseed);
                            char wasactive;
                            float t = (r * pt->ival_off_ran + pt->ival_off) + pe->offtime;
                            wasactive = pe->active;

                            nextemit = t + 0.001f;
                            pe->ontime = t;
                            pe->lastemit = (nextemit - emitival) + 0.001f;
                            if (wasactive == 2) {
                                pe->active = 0;
                            }
                            if (pe->sounds != 0 && pe->active != 0) {
                                for (j = 0; 4 > j; j++) {
                                    if (!(pt->sound_id[j] != -1 && pt->sound_type[j] == PART_SOUND_OFFEDGE)) {
                                        continue;
                                    }
                                    PlaySfxById(pt->sound_id[j], &pe->pos);
                                }
                            }
                        }
                    } while (nextemit >= pe->offtime);
                }
                if (nextemit < partglobaltime + frametime) {
                    if (0 != pe->active && (pt->cutoff == 0.0f || pe->camdist < pt->cutoff)) {
                        ap = Default_ADDPART;
                        mom.x = 0.0f;
                        mom.y = 0.0f;
                        mom.z = 0.0f;
                        pos.x = NuRandFloatSeeded(&partseed) * pt->varstart.x * 2.0f - pt->varstart.x;
                        pos.y = NuRandFloatSeeded(&partseed) * pt->varstart.y * 2.0f - pt->varstart.y;
                        pos.z = NuRandFloatSeeded(&partseed) * pt->varstart.z * 2.0f - pt->varstart.z;
                        NuVecRotateZ(&pos, &pos, pe->emitrotz);
                        NuVecRotateY(&pos, &pos, pe->emitroty);
                        NuVecRotateX(&pos, &pos, pe->emitrotx);
                        NuVecAdd(&pos, &pos, &pe->pos);
                        mom.z = 0.0f;
                        mom.x = 0.0f;
                        mom.y = pt->speed;
                        ap.pos = &pos;
                        mom.x = NuRandFloatSeeded(&partseed) * pt->varemit.x * 2.0f - pt->varemit.x + mom.x;
                        mom.y = NuRandFloatSeeded(&partseed) * pt->varemit.y * 2.0f - pt->varemit.y + mom.y;
                        mom.z = NuRandFloatSeeded(&partseed) * pt->varemit.z * 2.0f - pt->varemit.z + mom.z;
                        NuVecRotateZ(&mom, &mom, pe->emitrotz);
                        NuVecRotateY(&mom, &mom, pe->emitroty);
                        NuVecRotateX(&mom, &mom, pe->emitrotx);
                        ap.bounce = pt->bounce;
                        ap.gravity = pt->grav;
                        ap.mom = &mom;
                        if (pt->objectcount == 0) {
                            whichobject = 0;
                        } else if (pt->objectdistribution == 0) {
                            whichobject = (int)(NuRandFloatSeeded(&partseed) * 65535.0f) % pt->objectcount;
                        } else if (pt->objectdistribution == 1) {
                            if (++pe->objectcounter >= pt->objectcount) {
                                pe->objectcounter = 0;
                            }
                            whichobject = pe->objectcounter;
                        } else {
                            whichobject = 0;
                        }
                        ap.i_obj = pt->object[whichobject];
                        if (pt->object[whichobject] == 9999) {
                            ap.gobj = NULL;
                        } else if (pt->object[whichobject] != -1) {
                            NUGSCN *scene;

                            if (pt->objectscene[whichobject] != 0) {
                                scene = edbits_things_scene;
                                if (pt->objectscene[whichobject] != 1) {
                                    break;
                                }
                            } else {
                                scene = part_page_scene[pt->pageid];
                            }
                            ap.hspecial = &hspecial;
                            NuGScnGetSpecial(&hspecial, scene, pt->object[whichobject]);
                        }
                        ap.lifeleft = NuRandFloatSeeded(&partseed) * pt->ranmaxlife + pt->maxlife;
                        NuMtxSetIdentity(&orient);
                        rx = (int)((float)pt->instancevarrotx * NuRandFloatSeeded(&partseed) * 2.0f + (float)pt->instancerotx - (float)pt->instancevarrotx);
                        ry = (int)((float)pt->instancevarroty * NuRandFloatSeeded(&partseed) * 2.0f + (float)pt->instanceroty - (float)pt->instancevarroty);
                        rz = (int)((float)pt->instancevarrotz * NuRandFloatSeeded(&partseed) * 2.0f + (float)pt->instancerotz - (float)pt->instancevarrotz);
                        ap.rotate_y = pt->instanceroty;
                        ap.rotate_variation_x = pt->instancevarrotx;
                        ap.rotate_x = pt->instancerotx;
                        ap.rotate_variation_y = pt->instancevarroty;
                        ap.rotate_z = pt->instancerotz;
                        ap.rotate_variation_z = pt->instancevarrotz;
                        NuMtxRotateX(&orient, rx);
                        NuMtxRotateY(&orient, ry);
                        NuMtxRotateZ(&orient, rz);
                        orient._31 = pos.y;
                        orient._30 = pos.x;
                        orient._32 = pos.z;
                        ap.flags = pt->flags & ~0x60000;
                        ap.mtx = &orient;
                        if (pt->trail1_debris != -1) {
                            ap.flags |= 0x40000;
                            ap.trail1 = pt->trail1_debris;
                        }
                        if (pt->trail2_debris != -1) {
                            ap.flags |= 0x40000;
                            ap.trail2 = pt->trail2_debris;
                        }
                        if (pt->emitter_debris != -1) {
                            ap.flags |= 0x20000;
                            ap.make_emitter = pt->emitter_debris;
                        }
                        ap.die_debris = pt->die_debris;
                        ap.trail1_persec = pt->trail1_debris_persec;
                        ap.trail2_persec = pt->trail2_debris_persec;
                        if (pt->impact_part == -1 && pt->impact_part_name[0] != 0) {
                            pt->impact_part = PARTLookupType(pt->impact_part_name);
                        }
                        ap.impact_debris = pt->impact_debris;
                        ap.impact_part = pt->impact_part;
                        ap.tint.x = pt->tintr;
                        ap.tint.z = pt->tintb;
                        ap.tint.y = pt->tintg;
                        AddPart(&ap);
                        if (pe->sounds != 0) {
                            j = 0;
                            while (4 > j) {
                                if (pt->sound_id[j] != -1 && pt->sound_type[j] == PART_SOUND_PERPART) {
                                    PlaySfxById(pt->sound_id[j], &pe->pos);
                                }
                                j++;
                            }
                        }
                    }
                    pe->lastemit = nextemit;
                    nextemit += emitival;
                }
            } while (nextemit < partglobaltime + frametime);
        }
    }
    i = 0;
    if (!(i <= setswitchptr)) {
        return;
    }
    do {
        object_switches[setswitch[i][0]] = (char)setswitch[i][1];
        i++;
    } while (i <= setswitchptr);
    
}

/* An inline matrix copy, member by member (the header's NuMtxCopy stays a call). */
__inline static void PartMtxCopy(NUMTX *dst, NUMTX *src) {
    dst->_00 = src->_00;
    dst->_01 = src->_01;
    dst->_02 = src->_02;
    dst->_03 = src->_03;
    dst->_10 = src->_10;
    dst->_11 = src->_11;
    dst->_12 = src->_12;
    dst->_13 = src->_13;
    dst->_20 = src->_20;
    dst->_21 = src->_21;
    dst->_22 = src->_22;
    dst->_23 = src->_23;
    dst->_30 = src->_30;
    dst->_31 = src->_31;
    dst->_32 = src->_32;
    dst->_33 = src->_33;
}

/* Moves every part a frame: gravity, bouncing, spinning, debris trails, and the emitters. */
// FUNCTION: BIONICLE 0x5014f0
void UpdateParts(float frametime) {
    PART *part;
    int i;
    int j;
    int ang;
    float dt;

    partglobaltime += frametime;
    if (partglobaltime > 900.0f) {
        PartTimeSlip();
    }
    part_platimpactcnt = 0;
    UpdatePartEmits(frametime);
    part = Part;
    for (i = 0; i < MAXPARTS; i++, part++) {
        if (!part->active) {
            continue;
        }
        PartMtxCopy(&part->lastmtx, &part->mtx);
        part->life += frametime;
        if (!part->stopped) {
            dt = frametime;
            if (!(part->flags & 0x400)) {
                if (part->time <= frametime) {
                    if (part->radius < part->target_radius) {
                        part->scaledir = 1;
                    } else {
                        part->scaledir = 0;
                    }
                    if (part->impact) {
                        if ((part->flags & 0x80000) && part->impacted_platform && part_platimpactcnt < 4) {
                            part_platimpactlist[part_platimpactcnt] = (short)part->terrainId;
                            part_platimpactcnt++;
                        }
                        if (part->flags & 0x100) {
                            part->stopped = 1;
                            if (part->StopFn != NULL) {
                                part->StopFn(part);
                            }
                            if ((part->flags & 1) || part->impacted_platform) {
                                KillPart(part, 0);
                            }
                        } else {
                            dt = frametime - part->time;
                            part->mtx._30 = part->impact_pos.x;
                            part->mtx._31 = part->impact_pos.y;
                            part->mtx._32 = part->impact_pos.z;
                            FullReflect(&part->impact_norm, &part->mom, &part->mom);
                            if (part->flags & 0x80) {
                                NewPartRotation(part);
                            }
                            if (part->flags & 0x100000) {
                                NewPartOrderedRotation(part);
                            }
                            part->mom.x = part->bounce * part->mom.x;
                            part->mom.z = part->bounce * part->mom.z;
                            if (part->impact_norm.y > 0.5f) {
                                part->mom.y = part->bounce * part->mom.y;
                                if (part->mom.x * part->mom.x + part->mom.z * part->mom.z + part->mom.y * part->mom.y < STOPBOUNCEMOMENTUM) {
                                    part->stopped = 1;
                                    if (part->StopFn != NULL) {
                                        part->StopFn(part);
                                    }
                                    if ((part->flags & 1) || part->impacted_platform || part->doomed) {
                                        KillPart(part, 0);
                                    }
                                } else if (part->doomed) {
                                    KillPart(part, 0);
                                }
                            }
                        }
                        if (part->gdeb_impact != -1) {
                            NUMTX orient;
                            int key;

                            key = -1;
                            NuMtxCopy(&orient, &numtx_identity);
                            NuMtxAlignY(&orient, &part->impact_norm);
                            AddFiniteShotDebrisEffect(&key, part->gdeb_impact, &part->impact_pos, 1);
                            DebrisOrientationMtx(key, &orient);
                        }
                        if (part->gpart_impact != -1) {
                            AddFiniteShotPART(part->gpart_impact, &part->impact_pos, 1);
                        }
                        if (part->ImpactFn != NULL) {
                            part->ImpactFn(part);
                        }
                    }
                    CastPart(part, PARTTIME);
                    if (part->impact && part->time <= dt) {
                        dt = 0.0f;
                    }
                }
                part->time = part->time - dt;
            }
            if (dt > 0.0f) {
                if (part->MoveFn != NULL) {
                    part->MoveFn(part, dt);
                } else {
                    part->mtx._30 = dt * part->mom.x + part->mtx._30;
                    part->mtx._31 = dt * part->mom.y + part->mtx._31;
                    part->mom.y = dt * part->gravity + part->mom.y;
                    part->mtx._32 = dt * part->mom.z + part->mtx._32;
                }
            }
            if (!part->doomed && part->height != 2000000.0f && part->mtx._31 < part->height) {
                part->doomed = 1;
            }
            part->min.x = part->mtx._30 - part->target_radius;
            part->max.x = part->mtx._30 + part->target_radius;
            part->min.y = part->mtx._31 - part->target_radius;
            part->max.y = part->mtx._31 + part->target_radius;
            part->min.z = part->mtx._32 - part->target_radius;
            part->max.z = part->mtx._32 + part->target_radius;
            if (part->scaledir == 1) {
                part->scaletime = frametime + part->scaletime;
                part->radius = (part->scaletime / PARTSCALEUPTIME) * part->target_radius;
                if (part->radius > part->target_radius) {
                    part->radius = part->target_radius;
                    part->scaledir = 0;
                }
            } else if (part->scaledir == 2) {
                part->scaletime = part->scaletime - frametime;
                if (part->scaletime <= 0.0f) {
                    KillPart(part, 0);
                } else {
                    part->radius = (part->scaletime / PARTSCALEUPTIME) * part->target_radius;
                }
            }
            if (part->flags & 0x80) {
                for (j = 0; j < 2; j++) {
                    ang = (int)((float)part->rotate_speed[j] * frametime);
                    switch (part->rotate_axis[j]) {
                    case PARTAXIS_X:
                        NuMtxPreRotateX(&part->mtx, ang);
                        break;
                    case PARTAXIS_Y:
                        NuMtxPreRotateY(&part->mtx, ang);
                        break;
                    case PARTAXIS_Z:
                        NuMtxPreRotateZ(&part->mtx, ang);
                        break;
                    }
                }
            }
            if (part->flags & 0x100000) {
                if (part->rotate_speed_x != 0) {
                    NuMtxPreRotateX(&part->mtx, (int)((float)part->rotate_speed_x * frametime));
                }
                if (part->rotate_speed_y != 0) {
                    NuMtxPreRotateY(&part->mtx, (int)((float)part->rotate_speed_y * frametime));
                }
                if (part->rotate_speed_z != 0) {
                    NuMtxPreRotateZ(&part->mtx, (int)((float)part->rotate_speed_z * frametime));
                }
            }
            if (part->flags & 0x800) {
                NUMTX m;
                NUVEC v;

                v.x = -part->mom.x;
                v.y = -part->mom.y;
                v.z = -part->mom.z;
                PartMtxCopy(&m, &numtx_identity);
                NuMtxLookAtZ(&m, &v);
                NuMemMove(part, &m, 0x30);
            }
        }
        if (part->active) {
            if ((part->flags & 2) && part->CollideFn != NULL) {
                part->CollideFn(part);
            }
            if (part->active) {
                if (part->UpdateFn != NULL) {
                    part->UpdateFn(part);
                }
                if (part->lifeleft > 0.0f) {
                    part->lifeleft = part->lifeleft - frametime;
                    if (part->lifeleft <= 0.0f) {
                        KillPart(part, 0);
                    }
                }
            }
        }
        if ((part->flags & 0x20000) && part->gdeb_emitter != NULL) {
            NUMTX m;
            NUVEC v;

            PartMtxCopy(&m, &numtx_identity);
            v = part->mom;
            v.x = -v.x;
            v.y = -v.y;
            v.z = -v.z;
            NuMtxLookAtY(&m, &v);
            DebrisOrientationMtx(*part->gdeb_emitter, &m);
            DebrisEmitterPos(*part->gdeb_emitter, part->mtx._30, part->mtx._31, part->mtx._32);
            if (((part->flags & 0x200000) && part->stopped) || (part->flags & 0x1000)) {
                DebrisStatusAlwaysOff(part->gdeb_emitter);
            }
        }
        if ((part->flags & 0x40000) && part->gdeb_trail1 != -1 && (!(part->flags & 0x200000) || !part->stopped)
            && !(part->flags & 0x1000)) {
            AddVariableShotDebrisEffectTimed1(part->gdeb_trail1, (NUVEC *)&part->mtx._30,
                                              (int)part->gdeb_trail1_persec, frametime, 0, 0, NULL);
        }
        if ((part->flags & 0x40000) && part->gdeb_trail2 != -1 && (!(part->flags & 0x200000) || !part->stopped)
            && !(part->flags & 0x1000)) {
            AddVariableShotDebrisEffectTimed1(part->gdeb_trail2, (NUVEC *)&part->mtx._30,
                                              (int)part->gdeb_trail2_persec, frametime, 0, 0, NULL);
        }
        if (part->gdeb_light != NULL) {
            if (!(part->flags & 0x1000)) {
                rtlDynamicSetPos(*part->gdeb_light, (NUVEC *)&part->mtx._30);
            } else {
                NUVEC v;

                v.x = 10000.0f;
                v.y = 10000.0f;
                v.z = 10000.0f;
                rtlDynamicSetPos(*part->gdeb_light, &v);
            }
        }
        if (part->ExtraFn != NULL) {
            part->ExtraFn(part);
        }
        part->firstframe = 0;
        if (!part->active) {
            KillPart(part, 0);
            memset(part, 0, sizeof(PART));
        }
    }
}

/* Draws every part that is on and not hidden; ones that are off screen may be killed. */
// FUNCTION: BIONICLE 0x501fe0
void DrawParts(int paused) {
    PART *part;
    int i;
    NUMTX mtx;
    NUMTX *m;
    NUVEC s;
    int drawn;

    part = Part;
    for (i = 0; i < MAXPARTS; i++, part++) {
        if (part->active && !(part->flags & 0x1000) && (part->DrawFn == NULL || part->DrawFn(part) != 0)) {
            if (part->lit) {
                NuRndrSetDirectionalLights(&part->ldir[0], &part->lcol[0], &part->ldir[1], &part->lcol[1], &part->ldir[2], &part->lcol[2]);
                NuRndrSetAmbientLight(&part->lamb);
            } else if (part->tinted) {
                NuRndrSetAmbientLight(&part->lamb);
            }
            part->on_screen = 0;
            m = &part->mtx;
            if (part->draw_scale != 1.0f) {
                NuMtxCopy(&mtx, &part->mtx);
                m = &mtx;
                if (part->draw_scale != 1.0f) {
                    s.x = s.y = s.z = part->draw_scale;
                    NuMtxPreScale(m, &s);
                }
            }
            drawn = 0;
            if (part->ptr_hspecial != NULL) {
                drawn = NuSpecialDrawAt(&part->hspecial, m);
                if (drawn != 0) {
                    part->on_screen = 1;
                    part->been_on_screen = 1;
                    continue;
                }
            } else if (part->gobj != NULL) {
                drawn = NuRndrGScnObj(part->gobj, m);
                if (drawn != 0) {
                    part->on_screen = 1;
                    part->been_on_screen = 1;
                    continue;
                }
            }
            if (paused == 0 && (!(part->flags & 0x10) || part->doomed)) {
                KillPart(part, 0);
            }
        }
    }
}
