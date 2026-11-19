#include "debris.h"
#include "nufloat.h"
#include "numtx.h"
#include "nurand.h"
#include "nuvec.h"
#include "nuportal.h"

/* The game's particle ("debris") effects: effect types, running effects (keys) and the
 * chunks of particles they emit (gameapi/gamelib/debris.c on the PS2). */

// GLOBAL: BIONICLE 0x608c70
static int render_debris_enabled = 1;

// GLOBAL: BIONICLE 0x608c74
int update_debris_enabled = 1;

// GLOBAL: BIONICLE 0x608c78
float timeincrement = 1.0f / 60.0f;

// GLOBAL: BIONICLE 0x608c7c
int debrischunks = 256;

// GLOBAL: BIONICLE 0x608c80
int debrischunksglass = 32;

// GLOBAL: BIONICLE 0x608c8c
static unsigned int debrisseed = 0x5c0999;

// GLOBAL: BIONICLE 0x6c6f8c
float globaltime;

// GLOBAL: BIONICLE 0x6c6f90
float panelglobaltime;

// GLOBAL: BIONICLE 0x6c6f94
float renderglobaltime;

// GLOBAL: BIONICLE 0x6c6f98
float renderpanelglobaltime;

// GLOBAL: BIONICLE 0x6c6fa8
short *freedebkeys;

// GLOBAL: BIONICLE 0x6c6fb8
int maxdebkeys;

// GLOBAL: BIONICLE 0x6c6fb4
PartHeader **DmaDebTypes;

// GLOBAL: BIONICLE 0x6c6fbc
int EDPP_MAX_TYPES;

// GLOBAL: BIONICLE 0x6c6fc0
debinftype **debtab;

// GLOBAL: BIONICLE 0x6c6fc8
debkeydatatype *debkeydata;

// GLOBAL: BIONICLE 0x6c6fcc
debkeydatatype *debris_keystack;

// GLOBAL: BIONICLE 0x3556ae0
int freedebkeyptr;

// GLOBAL: BIONICLE 0x3556af0
int freeDmaDebType;

// GLOBAL: BIONICLE 0x3556aec
DEBRIS_CHUNK_CONTROL **freechunkcontrols;

// GLOBAL: BIONICLE 0x3556af8
DEBRIS_CHUNK_CONTROL *debris_chunk_control_stack[2];

// GLOBAL: BIONICLE 0x3556b20
particlechunkrendertype *ParticleChunkRenderStack[5];

// GLOBAL: BIONICLE 0x3556b6c
int freechunkcontrolsptr;

// GLOBAL: BIONICLE 0x3556b80
particlechunkrendertype *ParticleChunkToRender;

#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* Takes a chunk off a render stack. */
// FUNCTION: BIONICLE 0x4e4e20
__inline void RemoveChunkFromRenderStack(particlechunkrendertype *chunk, particlechunkrendertype **stack) {
    if (*stack == chunk) {
        *stack = chunk->next;
        if (*stack != NULL) {
            (*stack)->prev = NULL;
        }
    } else if (chunk->prev != NULL) {
        chunk->prev->next = chunk->next;
        if (chunk->next != NULL) {
            chunk->next->prev = chunk->prev;
        }
    }
    chunk->prev = NULL;
    chunk->next = NULL;
}

/* Takes a free key and clears it. */
// FUNCTION: BIONICLE 0x4e4e70
int DebAlloc(void) {
    int key;
    int i;

    if (freedebkeyptr >= maxdebkeys) {
        return -1;
    }
    key = freedebkeys[freedebkeyptr++];
    for (i = 0; i < 32; i++) {
        debkeydata[key].chunk[i].pointer = NULL;
    }
    debkeydata[key].count = 0;
    debkeydata[key].pointer = 0;
    debkeydata[key].debcount = 0;
    debkeydata[key].reqcount = 0;
    debkeydata[key].reqdebcount = 0;
    debkeydata[key].disposed = 0;
    debkeydata[key].room_id = -1;
    debkeydata[key].gscene = NULL;
    debkeydata[key].status = 1;
    debkeydata[key].renderflag = 1;
    debkeydata[key].drawflag = 1;
    debkeydata[key].user_data.voidptr = NULL;
    debkeydata[key].index = key;
    return key;
}

/* Puts a chunk control in a stack, sorted by time. */
// FUNCTION: BIONICLE 0x4e4f80
__inline void AddChunkControlToStack(DEBRIS_CHUNK_CONTROL *chunk, DEBRIS_CHUNK_CONTROL **stack) {
    DEBRIS_CHUNK_CONTROL **current;

    current = stack;
    while (*current != NULL && chunk->time > (*current)->time) {
        current = &(*current)->next;
    }
    chunk->next = *current;
    *current = chunk;
}

/* Takes a chunk control out of a stack. */
// FUNCTION: BIONICLE 0x4e4fc0
__inline void RemoveChunkControlFromStack(DEBRIS_CHUNK_CONTROL *chunk, DEBRIS_CHUNK_CONTROL **stack) {
    DEBRIS_CHUNK_CONTROL **current;

    for (current = stack; *current != NULL; current = &(*current)->next) {
        if (*current == chunk) {
            *current = chunk->next;
            break;
        }
    }
    chunk->next = NULL;
}

/* Cancels every pending control on a chunk. */
// FUNCTION: BIONICLE 0x4e5000
void RemoveAnyChunkControls(int *whichchunk) {
    DEBRIS_CHUNK_CONTROL *checkingnow;
    DEBRIS_CHUNK_CONTROL *checkingnext;
    int index;

    for (index = 0; index < 2; index++) {
        checkingnow = debris_chunk_control_stack[index];
        while (checkingnow != NULL) {
            checkingnext = checkingnow->next;
            if (checkingnow->chunk.pointer == whichchunk) {
                RemoveChunkControlFromStack(checkingnow, &debris_chunk_control_stack[index]);
                freechunkcontrols[--freechunkcontrolsptr] = checkingnow;
                checkingnow->chunk.pointer = NULL;
            }
            checkingnow = checkingnext;
        }
    }
}

// FUNCTION: BIONICLE 0x4e5070
void DebrisStatusAlwaysOff(int *key) {
    if (*key != -1) {
        debkeydata[*key].status = 0;
    }
}

/* (PS2 name DebrisStatusNormal; name ours for the address pairing) */
// FUNCTION: BIONICLE 0x4e5090
void DebrisStatusNormal(int *key) {
    if (*key != -1) {
        debkeydata[*key].status = 1;
    }
}

/* Frees an effect's chunks at once, queueing them to be sorted for drawing. */
// FUNCTION: BIONICLE 0x4e50b0
void DebFreeChunksInstantly(int *key) {
    debinftype *debinfo;
    int i;
    int list;

    if (debkeydata[*key].type == 0) {
        return;
    }
    debinfo = debtab[debkeydata[*key].type];
    if (debkeydata[*key].count == 0) {
        return;
    }
    for (i = 0; i < debkeydata[*key].count; i++) {
        RemoveAnyChunkControls(debkeydata[*key].chunk[i].pointer);
        freechunkcontrols[freechunkcontrolsptr]->chunk.pointer = debkeydata[*key].chunk[i].pointer;
        if (debinfo->mat == 7) {
            freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_SORT_DMA_GLASS;
        } else {
            freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_SORT_DMA;
        }
        freechunkcontrols[freechunkcontrolsptr]->owner = NULL;
        if (debinfo->drawflag == 4) {
            freechunkcontrols[freechunkcontrolsptr]->time = panelglobaltime;
            list = 1;
        } else {
            freechunkcontrols[freechunkcontrolsptr]->time = globaltime;
            list = 0;
        }
        AddChunkControlToStack(freechunkcontrols[freechunkcontrolsptr], &debris_chunk_control_stack[list]);
        freechunkcontrolsptr++;
    }
    for (i = 0; i < debrischunks + debrischunksglass; i++) {
        if (ParticleChunkToRender[i].chunk.pointer == debkeydata[*key].chunk[0].pointer) {
            if (debkeydata[*key].renderflag != 0) {
                RemoveChunkFromRenderStack(&ParticleChunkToRender[i], &ParticleChunkRenderStack[debinfo->drawflag]);
            }
            ParticleChunkToRender[i].chunk.pointer = NULL;
            ParticleChunkToRender[i].debinfo = NULL;
        }
    }
    for (i = 0; i < debkeydata[*key].count; i++) {
        debkeydata[*key].chunk[i].pointer = NULL;
    }
    debkeydata[*key].debcount = 0;
    debkeydata[*key].count = 0;
}

/* Frees the chunks left on screen by effects that no longer exist. */
// FUNCTION: BIONICLE 0x4e5370
void DebFreeOrphansInstantly(debinftype *dt) {
    int i;
    int list;

    for (i = 0; i < debrischunks + debrischunksglass; i++) {
        if (ParticleChunkToRender[i].debdata == NULL && ParticleChunkToRender[i].debinfo == dt) {
            RemoveAnyChunkControls(ParticleChunkToRender[i].chunk.pointer);
            freechunkcontrols[freechunkcontrolsptr]->chunk.pointer = ParticleChunkToRender[i].chunk.pointer;
            if (dt->mat == 7) {
                freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_SORT_DMA_GLASS;
            } else {
                freechunkcontrols[freechunkcontrolsptr]->action = DEBRIS_CHUNK_CONTROL_SORT_DMA;
            }
            freechunkcontrols[freechunkcontrolsptr]->owner = NULL;
            if (dt->drawflag == 4) {
                freechunkcontrols[freechunkcontrolsptr]->time = panelglobaltime;
                list = 1;
            } else {
                freechunkcontrols[freechunkcontrolsptr]->time = globaltime;
                list = 0;
            }
            AddChunkControlToStack(freechunkcontrols[freechunkcontrolsptr], &debris_chunk_control_stack[list]);
            freechunkcontrolsptr++;
            RemoveChunkFromRenderStack(&ParticleChunkToRender[i], &ParticleChunkRenderStack[dt->drawflag]);
            ParticleChunkToRender[i].chunk.pointer = NULL;
            ParticleChunkToRender[i].debinfo = NULL;
        }
    }
}

// FUNCTION: BIONICLE 0x4e5520
void DebFreeAllChunksInstantly(void) {
    int i;
    int key;

    for (i = 0; i < maxdebkeys; i++) {
        if (debkeydata[i].type != 0) {
            key = i;
            DebFreeChunksInstantly(&key);
        }
    }
}

// FUNCTION: BIONICLE 0x4e5570
void DebrisEmitterPos(int key, float x, float y, float z) {
    if (key != -1) {
        debkeydata[key].x = x;
        debkeydata[key].y = y;
        debkeydata[key].z = z;
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4e55d0
void DebrisPosOrientationMtx(int key, NUMTX *posrotmtx) {
    if (key != -1) {
        debkeydata[key].rotmtx = *posrotmtx;
        debkeydata[key].x = posrotmtx->_30;
        debkeydata[key].y = posrotmtx->_31;
        debkeydata[key].z = posrotmtx->_32;
        debkeydata[key].rotmtx._30 = 0.0f;
        debkeydata[key].rotmtx._31 = 0.0f;
        debkeydata[key].rotmtx._32 = 0.0f;
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4e5660
void DebrisOrientationMtx(int key, NUMTX *rotmtx) {
    if (key != -1) {
        debkeydata[key].rotmtx = *rotmtx;
        debkeydata[key].rotmtx._30 = 0.0f;
        debkeydata[key].rotmtx._31 = 0.0f;
        debkeydata[key].rotmtx._32 = 0.0f;
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4e56c0
void DebrisEmitterOrientationMtx(int key, NUMTX *emitrotmtx) {
    if (key != -1) {
        debkeydata[key].emitrotmtx = *emitrotmtx;
        debkeydata[key].emitrotmtx._30 = 0.0f;
        debkeydata[key].emitrotmtx._31 = 0.0f;
        debkeydata[key].emitrotmtx._32 = 0.0f;
        debkeydata[key].cliprad = 0.0f;
    }
}

// FUNCTION: BIONICLE 0x4e5730
void DebrisReflectionOrientation(int key, short refrotz, short refroty, float refoff, float refbounce) {
    if (key != -1) {
        debkeydata[key].refrotz = refrotz;
        debkeydata[key].refroty = refroty;
        debkeydata[key].refoff = refoff;
        debkeydata[key].refbounce = refbounce;
    }
}

// FUNCTION: BIONICLE 0x4e5790
int DebrisGetParticleCount(int key) {
    if (key == -1) {
        return 0;
    }
    return debkeydata[key].count;
}

/* Moves an effect's on/off cycle so that it starts `offset` seconds in. */
// FUNCTION: BIONICLE 0x4e57c0
void DebrisStartOffsetEx(debkeydatatype *dkey, float offset) {
    debinftype *debinfo;
    float curtime;
    float cycle;
    float whole;
    int frames;
    int cycles;

    frames = (int)(offset * 60.0f);
    if (dkey != NULL) {
        debinfo = debtab[dkey->type];
        if (debinfo->drawflag == 4) {
            curtime = panelglobaltime;
        } else {
            curtime = globaltime;
        }
        if (debinfo->ival_on_ran == 0.0f && debinfo->ival_off_ran == 0.0f) {
            cycle = debinfo->ival_on + debinfo->ival_off;
            cycles = (int)(curtime / cycle);
            whole = (float)cycles * cycle;
            if (debinfo->gensort == 7 && debinfo->ival_off == 0.0f) {
                offset = (float)frames;
                dkey->rotory = (short)(offset * debinfo->variable_emit.y);
                dkey->rotorz = (short)(offset * debinfo->variable_emit.z);
                dkey->ontime = whole + cycle;
            } else {
                dkey->ontime = whole + cycle + offset;
            }
            while (dkey->ontime > curtime) {
                dkey->ontime -= cycle;
            }
        } else {
            dkey->ontime = curtime;
        }
        dkey->offtime = NuRandFloatSeeded(&debrisseed) * debinfo->ival_on_ran + debinfo->ival_on + dkey->ontime;
        dkey->prev_ontime = -10.0f;
    }
}

// FUNCTION: BIONICLE 0x4e5930
void DebrisStartOffset(int key, float offset) {
    DebrisStartOffsetEx(&debkeydata[key], offset);
}

// FUNCTION: BIONICLE 0x4e5950
void DebrisSetTrigger(int key, int trigger_type, int trigger_id, float trigger_var) {
    if (key != -1) {
        debkeydata[key].trigger_type = trigger_type;
        debkeydata[key].trigger_id = trigger_id;
        debkeydata[key].trigger_var = trigger_var;
    }
}

// FUNCTION: BIONICLE 0x4e59a0
void DebrisSetGroupID(int key, short group_id) {
    if (key != -1) {
        debkeydata[key].group_id = group_id;
    }
}

// FUNCTION: BIONICLE 0x4e59d0
void DebrisSetPriority(int key, unsigned short priority, char dynamic_priority) {
    if (key != -1) {
        debkeydata[key].dynamic_priority = dynamic_priority;
        if (dynamic_priority == 0) {
            debkeydata[key].priority = priority;
        }
    }
}

// FUNCTION: BIONICLE 0x4e5a10
unsigned short DebrisQueryPriority(int type) {
    if (type >= 0 && type < EDPP_MAX_TYPES && debtab[type] != NULL) {
        switch (debtab[type]->mat) {
        case 0:
            return 30000;
        case 2:
            return 50000;
        case 3:
            return 40000;
        case 7:
            return 20000;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4e5a80
void DebrisSetRoomID(int key, NUGSCN *scene) {
    if (scene != NULL) {
        debkeydata[key].room_id = NuPortalWhichRoom(scene, (NUVEC *)&debkeydata[key].x);
        debkeydata[key].gscene = debkeydata[key].room_id == -1 ? NULL : scene;
    } else {
        debkeydata[key].room_id = -1;
        debkeydata[key].gscene = NULL;
    }
}

// FUNCTION: BIONICLE 0x4e5b10
void DebrisSetDetailLevels(int key, int levels) {
    debkeydata[key].detail_levels = levels;
}

/* Takes an effect out of the key stack. */
// FUNCTION: BIONICLE 0x4e5b30
void RemoveDebrisEffectFromStack(debkeydatatype *effect) {
    if (effect->prev == NULL) {
        debris_keystack = effect->next;
        if (debris_keystack != NULL) {
            debris_keystack->prev = NULL;
        }
    } else {
        effect->prev->next = effect->next;
        if (effect->next != NULL) {
            effect->next->prev = effect->prev;
        }
    }
    effect->prev = NULL;
    effect->next = NULL;
}

/* Records where a particle is, for the effect's collision spheres. */
// FUNCTION: BIONICLE 0x4e5ba0
void DebrisProcessSpheres(uv1deb *deb, float nextemit, debinftype *debinfo, debkeydatatype *current_deb_key, int offsetting) {
    if (nextemit >= current_deb_key->sphere_next_emit) {
        if (current_deb_key->sphere_offset > 0) {
            current_deb_key->sphere_offset--;
        } else {
            current_deb_key->spheres[current_deb_key->sphere_next].t = nextemit;
            current_deb_key->spheres[current_deb_key->sphere_next].pos.x = current_deb_key->x + deb->x;
            current_deb_key->spheres[current_deb_key->sphere_next].pos.y = current_deb_key->y + deb->y;
            current_deb_key->spheres[current_deb_key->sphere_next].pos.z = current_deb_key->z + deb->z;
            current_deb_key->spheres[current_deb_key->sphere_next].mom = *(NUVEC *)&deb->mx;
            current_deb_key->sphere_next++;
            if (current_deb_key->sphere_next >= debinfo->numspheres) {
                current_deb_key->sphere_next = 0;
            }
            if (offsetting) {
                current_deb_key->sphere_offset = current_deb_key->sphere_next;
            }
            current_deb_key->sphere_next_emit = nextemit + debinfo->etime / (float)debinfo->numspheres;
        }
    }
}

/* The box (in the effect's own space) that the particles stay within, for clipping. The
 * original copies the matrices with the header-static NuMtxCopy (0x414140); a second user
 * of it breaks reccmp's mapping (docs/matching.md), so these are struct copies. */
// FUNCTION: BIONICLE 0x4e68f0
void DebrisDrawCalculateClipBoxes(debinftype *dt, debkeydatatype *dk) {
    NUMTX mtx;
    NUVEC minvec;
    NUVEC maxvec;
    float temp;

    mtx = dk->rotmtx;
    NuMtxTranslate(&mtx, (NUVEC *)&dk->x);
    maxvec.x = dt->variable_emit.x * dt->etime + (dt->ival_on_ran + dt->ival_on) * NuFabs(dt->start_velocity.x) +
               dt->variable_start.x;
    maxvec.y = (NuFabs(dt->emitmag) + dt->variable_emit.y) * dt->etime +
               (dt->ival_on_ran + dt->ival_on) * NuFabs(dt->start_velocity.y) + dt->variable_start.y;
    maxvec.z = dt->variable_emit.z * dt->etime + (dt->ival_on_ran + dt->ival_on) * NuFabs(dt->start_velocity.z) +
               dt->variable_start.z;
    NuVecMtxRotate(&maxvec, &maxvec, &dk->emitrotmtx);
    if (maxvec.x < 0.0f) {
        maxvec.x = -maxvec.x;
    }
    if (maxvec.y < 0.0f) {
        maxvec.y = -maxvec.y;
    }
    if (maxvec.z < 0.0f) {
        maxvec.z = -maxvec.z;
    }
    temp = dt->maxsize * 0.0001f;
    maxvec.x += temp;
    maxvec.y += temp;
    maxvec.z += temp;
    maxvec.x += 0.2f;
    maxvec.y += 0.2f;
    maxvec.z += 0.2f;
    minvec.x = -maxvec.x;
    minvec.y = -maxvec.y;
    minvec.z = -maxvec.z;
    if (dt->grav > 0.0f) {
        temp = dt->etime;
        maxvec.y += (temp * temp) * dt->grav;
    } else if (dt->grav < 0.0f) {
        temp = dt->etime;
        minvec.y += (temp * temp) * dt->grav;
    }
    dk->cliprad = MAX(MAX(maxvec.x, maxvec.z), MAX(maxvec.y, -minvec.y));
    dk->clipminvec = minvec;
    dk->clipmaxvec = maxvec;
    dk->clipmtx = mtx;
}

/* (name ours for the signature: the PS2 function of the same address is Timed3) */
// FUNCTION: BIONICLE 0x4e6800
void AddVariableShotDebrisEffectTimed3(int type, NUVEC *pos, NUVEC *mom, int partspersec, float timeincrement, NUMTX *emitrotmtx, NUMTX *rotmtx) {
    unsigned short priority;

    if (type >= 0 && debtab[type] != NULL) {
        switch (debtab[type]->mat) {
        case 2:
            priority = 50000;
            break;
        case 3:
            priority = 40000;
            break;
        case 7:
            priority = 20000;
            break;
        default:
            priority = 30000;
            break;
        }
        AddVariableShotDebrisEffectTimed5(type, pos, mom, NULL, partspersec, timeincrement, emitrotmtx, rotmtx,
                                          priority, 0);
    }
}

/* (PS2 name AddVariableShotDebrisEffectMtx3) */
// FUNCTION: BIONICLE 0x4e6870
void AddVariableShotDebrisEffectMtx3(int type, NUVEC *pos, NUVEC *mom, int numdeb, NUMTX *emitrotmtx, NUMTX *rotmtx) {
    unsigned short priority;

    if (type >= 0 && debtab[type] != NULL) {
        switch (debtab[type]->mat) {
        case 2:
            priority = 50000;
            break;
        case 3:
            priority = 40000;
            break;
        case 7:
            priority = 20000;
            break;
        default:
            priority = 30000;
            break;
        }
        AddVariableShotDebrisEffectTimed5(type, pos, mom, NULL, numdeb * 30, timeincrement, emitrotmtx, rotmtx,
                                          priority, 0);
    }
}

// FUNCTION: BIONICLE 0x4e73b0
void DebrisSetTimeIncrement(float ti) {
    timeincrement = ti;
}

/* Subtracts the 800 seconds the draw clock wrapped by from everything timed on it. */
// FUNCTION: BIONICLE 0x4e73c0
void DebrisTimeSlip(int whichtimer) {
    DEBRIS_CHUNK_CONTROL *control;
    int i;
    int j;
    int k;
    int glassflag;

    if (whichtimer == 0) {
        globaltime = renderglobaltime;
        for (control = debris_chunk_control_stack[0]; control != NULL; control = control->next) {
            control->time -= 800.0f;
        }
    } else if (whichtimer == 1) {
        panelglobaltime = renderpanelglobaltime;
        for (control = debris_chunk_control_stack[1]; control != NULL; control = control->next) {
            control->time -= 800.0f;
        }
    }
    for (i = 0; i < maxdebkeys; i++) {
        if ((debtab[debkeydata[i].type]->drawflag == 4 && whichtimer == 1) ||
            (debtab[debkeydata[i].type]->drawflag != 4 && whichtimer == 0)) {
            glassflag = debtab[debkeydata[i].type]->mat == 7;
            debkeydata[i].birth -= 800.0f;
            debkeydata[i].lastpart -= 800.0f;
            debkeydata[i].ontime -= 800.0f;
            debkeydata[i].prev_ontime -= 800.0f;
            debkeydata[i].offtime -= 800.0f;
            for (j = 0; j < 32; j++) {
                if (debkeydata[i].chunk[j].pointer != NULL) {
                    if (glassflag) {
                        for (k = 0; k < 12; k++) {
                            debkeydata[i].chunk[j].glass->debris[k].time -= 800.0f;
                        }
                    } else {
                        for (k = 0; k < 32; k++) {
                            debkeydata[i].chunk[j].normal->debris[k].time -= 800.0f;
                        }
                    }
                }
            }
        }
    }
    for (i = 1; i < EDPP_MAX_TYPES; i++) {
        if (debtab[i] != NULL) {
            if ((debtab[i]->drawflag == 4 && whichtimer == 1) || (debtab[i]->drawflag != 4 && whichtimer == 0)) {
                debtab[i]->timeused -= 800.0f;
                if (debtab[i]->DmaDebTypePointer != NULL) {
                    ((PartHeader *)debtab[i]->DmaDebTypePointer)->grav -= 800.0f;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4e77a0
void DebrisProcessTimeSlip(void) {
    if (globaltime - 1.0f > renderglobaltime) {
        DebrisTimeSlip(0);
    } else if (globaltime > 900.0f) {
        renderglobaltime -= 800.0f;
    }
    if (panelglobaltime - 1.0f > renderpanelglobaltime) {
        DebrisTimeSlip(1);
    } else if (panelglobaltime > 900.0f) {
        renderpanelglobaltime -= 800.0f;
    }
}

/* Hands back one idle DMA type per call. */
// FUNCTION: BIONICLE 0x4e7840
void DebrisCleanUpDmaDebTypeTables(void) {
    float whichtime;
    // GLOBAL: BIONICLE 0x6c6fe8
    static int count1 = 0;
    // GLOBAL: BIONICLE 0x608cf4
    static int count2 = 1;

    count1++;
    if (count1 > 5) {
        count1 = 0;
        if (debtab[count2] != NULL) {
            if (debtab[count2]->DmaDebTypePointer != NULL) {
                if (debtab[count2]->drawflag == 4) {
                    whichtime = panelglobaltime;
                } else {
                    whichtime = globaltime;
                }
                if (debtab[count2]->timeused + 5.0f < whichtime) {
                    DmaDebTypes[--freeDmaDebType] = debtab[count2]->DmaDebTypePointer;
                    debtab[count2]->DmaDebTypePointer = NULL;
                }
            }
        }
        count2++;
        if (count2 >= EDPP_MAX_TYPES) {
            count2 = 1;
        }
    }
}

/* Scales an effect type's sizes and emitter by `scale`. */
// FUNCTION: BIONICLE 0x4e7900
void DebrisReScale(int type, float scale) {
    int i;
    debinftype *dt;

    if (type >= 0 && type < EDPP_MAX_TYPES && debtab[type] != NULL) {
        dt = debtab[type];
        for (i = 0; i < 8; i++) {
            dt->wslot[i].w *= scale;
            dt->hslot[i].h *= scale;
        }
        dt->minsize *= scale;
        dt->maxsize *= scale;
        dt->emitmag *= scale;
        dt->grav *= scale;
        if (dt->gensort == 0 || dt->gensort == 8 || dt->gensort == 9 || dt->gensort == 10) {
            dt->variable_start.x *= scale;
            dt->variable_start.y *= scale;
            dt->variable_start.z *= scale;
            dt->variable_emit.x *= scale;
            dt->variable_emit.y *= scale;
            dt->variable_emit.z *= scale;
        } else if (dt->gensort == 6 || dt->gensort == 7 || dt->gensort == 11 || dt->gensort == 12) {
            dt->variable_start.x *= scale;
            dt->variable_emit.x *= scale;
        }
        dt->jibxamp *= scale;
        dt->jibyamp *= scale;
        GenericDebinfoDmaTypeUpdate(dt);
    }
}

// FUNCTION: BIONICLE 0x4e7b10
char *DebrisGetName(int type) {
    if (type >= 0 && type < EDPP_MAX_TYPES && debtab[type] != NULL) {
        return debtab[type]->id;
    }
    return NULL;
}
