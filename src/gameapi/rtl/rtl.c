#include "rtl.h"

#include "nuvec.h"
#include "nufile.h"
#include "nucamera.h"
#include "nufloat.h"
#include "nutrig.h"
#include "nurand.h"
#include "nutimebar.h"

#include <float.h>
#include <string.h>

/* gameapi/rtl/rtl.c: the real-time lighting module (RTL light sets, dynamic lights,
 * burnout sets and the in-game light editor). Names are the originals from the PS2
 * prototype's debug info.
 *
 * This file matches best with /Op (float consistency: intermediates go through memory)
 * in the gameapi flags in tools/build.py. The statics (InsertLight, rtlAntiLight,
 * rtlCalcLights, rtlNextLight, rtlApplySetScaleLoop, ...) are emitted because their
 * callers are written; rtlNextLight is __inline and the compiler inlines it at some of
 * its call sites only, as the original does. */

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* Empty in the PC build. */
static void NuError(char *msg) {
}

static void NuDebugMsg(char *msg) {
}

/* The pool of dynamic lights, its size and the number in use. */
// GLOBAL: BIONICLE 0x6c750c
static NULSTHDR *rtl_dynamic_pool;

// GLOBAL: BIONICLE 0x6c7510
static int rtl_dynamic_max;

// GLOBAL: BIONICLE 0x6c7514
static int rtl_dynamic_cnt;

// GLOBAL: BIONICLE 0x6c7520
int rtl_error;

// GLOBAL: BIONICLE 0x608cf8
static int rtl_dynamic_lights_enabled = 1;

// GLOBAL: BIONICLE 0x608cfc
static int curr_version = 5;

/* The values the modifier slots of a light's modifier chain scale by. */
// GLOBAL: BIONICLE 0x608d18
static float default_modifiers[1] = {1.0f};

// GLOBAL: BIONICLE 0x608d20
static float *modifiers = default_modifiers;

/* Shadow blend speed (per second) and the amount a flickering light's shadow jitters. */
// GLOBAL: BIONICLE 0x608d00
static float rtl_shadow_blend_rate = 2.0f;

// GLOBAL: BIONICLE 0x608d04
static NUVEC rtl_shadow_flicker = {0.1f, 0.1f, 0.1f};

// GLOBAL: BIONICLE 0x6c7528
static float rtl_frametime;

// GLOBAL: BIONICLE 0x608d10
static unsigned short rtl_uid = 1;

/* The light set being edited. */
// GLOBAL: BIONICLE 0x6c7440
static RTLSET *curr_set;

/* The debug view of the last light index used. */
// GLOBAL: BIONICLE 0x6c7530
static RTLINDEX *dbg_rtlindex;

/* How far the specular direction wobbles, and the wobble's time base. */
// GLOBAL: BIONICLE 0x608db0
float rtlwob = 0.05f;

// GLOBAL: BIONICLE 0x6c752c
int rtltimer1;

/* Puts a burnout set back to its defaults (no burns placed). */
// FUNCTION: BIONICLE 0x4ebd10
void edrtlInitBurnset(BURNSET *set) {
    int i;

    set->DefaultThreshold = 0.0f;
    set->DefaultIntensity = 0.0f;
    set->DefaultFlare = 0.0f;
    set->CurrentThreshold = 0.0f;
    set->CurrentIntensity = 0.0f;
    set->CurrentFlare = 0.0f;
    set->Overbright = 0;
    set->Overdark = 0;
    set->Settling = 0;
    set->FirstFrame = 1;
    set->NormalRate = 1.0f;
    set->OvershootRate = 4.0f;
    set->OvershootCutin = 0.2f;
    set->OvershootAmount = 0.5f;
    set->OverbrightCap = 1.9f;
    set->OverdarkCap = 0.0f;
    set->burns_used = 0;
    set->nearest_burn = -1;
    set->burn_radius = 1.0f;
    set->burn_falloff = 0.2f;
    set->dataloaded = 0;
    for (i = 0; i < 32; i++) {
        set->burn[i].active = 0;
    }
}

/* Returns the index of the light in a set that has the given user id, or -1. */
// FUNCTION: BIONICLE 0x4ebda0
int rtlFindByUserId(void *set, int uid) {
    int n;
    RTL *rtl;

    if (set != NULL) {
        rtl = ((RTLSET *)set)->rtls;
        for (n = 0; n < 128; n++, rtl++) {
            if (rtl->type != 0 && rtl->user_id == uid) {
                return n;
            }
        }
    }
    return -1;
}

/* Takes a light from the dynamic pool, initialised as an enabled white point light
 * with a unique id; returns its handle, or -1. */
// FUNCTION: BIONICLE 0x4ebde0
int rtlDynamicAlloc(void) {
    RTL *rtl;
    NUVEC *v;

    if (rtl_dynamic_pool == NULL) {
        return -1;
    }
    rtl = (RTL *)NuLstAllocTail(rtl_dynamic_pool);
    if (rtl != NULL) {
        v = &rtl->dir;
        rtl->r = 1.0f;
        rtl->hicol.r = 1.0f;
        rtl->hicol.g = 1.0f;
        rtl->hicol.b = 1.0f;
        rtl->locol.r = 0.5f;
        rtl->locol.g = 0.5f;
        rtl->locol.b = 0.5f;
        rtl->dir.z = 1.0f;
        rtl->multiplier = 1.0f;
        rtl->pos.x = rtl->pos.y = rtl->pos.z = 0.0f;
        rtl->fr = 2.0f;
        rtl->type = RTL_POINT;
        rtl->disable_flag = 0;
        rtl->assoc_id = 0;
        rtl->exclude_id = 0;
        rtl->t_hi = 0.1f;
        rtl->rt_hi = 0.1f;
        rtl->t_low = 0.1f;
        rtl->rt_low = 0.1f;
        rtl->timer = 0.0f;
        rtl->ax = 0;
        rtl->ay = 0;
        v->x = 0.0f;
        rtl->dir.y = 0.0f;
        rtl->targtime = 0.0f;
        rtl->prev_id = -1;
        rtl->next_id = -1;
        rtl->modifier_id = 0;
        rtl->owner_array = NULL;
        NuVecRotateX(v, v, 0);
        NuVecRotateY(v, v, rtl->ay);
        rtl->uid = rtl_uid++;
        if (rtl_uid == 0) {
            rtl_uid = 1;
        }
        rtl_dynamic_cnt++;
        return ((NULNKHDR *)rtl)[-1].id;
    }
    return -1;
}

/* Gives a dynamic light back to the pool. */
// FUNCTION: BIONICLE 0x4ebed0
void rtlDynamicFree(int handle) {
    RTL *rtl;

    if (rtl_dynamic_pool != NULL && handle >= 0 && handle < rtl_dynamic_max) {
        rtl = (RTL *)NuLstGetByIdx(rtl_dynamic_pool, handle);
        if (rtl != NULL) {
            NuLstFree((NULNKHDR *)rtl);
            rtl_dynamic_cnt--;
        }
    }
}

/* Allocates a dynamic light as a copy of the set's light with the given user id; returns
 * the handle, or -1. */
// FUNCTION: BIONICLE 0x4ebf10
int rtlDynamicAllocTemplate(void *set, int uid) {
    int handle;
    int template_id;
    RTL *rtl;

    template_id = rtlFindByUserId(set, uid);
    if (template_id >= 0) {
        handle = rtlDynamicAlloc();
        if (handle >= 0) {
            rtl = (RTL *)NuLstGetByIdx(rtl_dynamic_pool, handle);
            *rtl = ((RTLSET *)set)->rtls[template_id];
            return handle;
        }
    }
    return -1;
}

/* Moves a dynamic light; returns 0 if the handle is bad. */
// FUNCTION: BIONICLE 0x4ebf70
int rtlDynamicSetPos(int handle, NUVEC *pos) {
    RTL *rtl;

    if (rtl_dynamic_pool != NULL && handle >= 0 && handle < rtl_dynamic_max) {
        rtl = (RTL *)NuLstGetByIdx(rtl_dynamic_pool, handle);
        if (rtl != NULL && pos != NULL) {
            rtl->pos = *pos;
            return 1;
        }
    }
    return 0;
}

/* Frees every dynamic light; returns the pool's capacity. */
// FUNCTION: BIONICLE 0x4ebfc0
int rtlResetDynamic(void) {
    RTL *rtl;
    RTL *nrtl;

    if (rtl_dynamic_pool != NULL) {
        rtl = (RTL *)NuLstGetNext(rtl_dynamic_pool, NULL);
        while (rtl != NULL) {
            nrtl = (RTL *)NuLstGetNext(rtl_dynamic_pool, (NULNKHDR *)rtl);
            NuLstFree((NULNKHDR *)rtl);
            rtl = nrtl;
        }
        rtl_dynamic_cnt = 0;
    }
    return rtl_dynamic_max;
}

/* Creates the pool of maxcnt dynamic lights in the buffer; returns maxcnt. */
// FUNCTION: BIONICLE 0x4ec010
int rtlInitDynamic(VARIPTR *ptr, VARIPTR end, int maxcnt) {
    rtl_dynamic_pool = NuLstCreateBuff(maxcnt, sizeof(RTL), ptr, end, 16);
    rtl_dynamic_max = maxcnt;
    rtl_dynamic_cnt = 0;
    return maxcnt;
}

/* Builds the spatial index for a light set in the buffer: a grid of at most 16 cells
 * along the longer side, each cell a byte list (count, then the indices) of the lights
 * that reach it. */
// FUNCTION: BIONICLE 0x4ec050
void IndexLights(RTLSET *set, VARIPTR *ptr, VARIPTR end) {
    RTL *rtl;
    float min_x;
    float max_x;
    float min_z;
    float max_z;
    float rng_x;
    float rng_z;
    char *bucket;
    int x;
    int z;
    int rtl_ix;
    VARIPTR start;
    RTLINDEX *index;

    start = *ptr;
    index = (RTLINDEX *)start.voidptr;
    ptr->u8 += sizeof(RTLINDEX);
    memset(index, 0, sizeof(RTLINDEX));
    min_x = FLT_MAX;
    max_x = -FLT_MAX;
    min_z = FLT_MAX;
    max_z = -FLT_MAX;
    for (rtl = set->rtls; rtl->type != RTL_INVALID; rtl++) {
        min_x = MIN(min_x, rtl->pos.x - rtl->fr);
        max_x = MAX(max_x, rtl->pos.x + rtl->fr);
        min_z = MIN(min_z, rtl->pos.z - rtl->fr);
        max_z = MAX(max_z, rtl->pos.z + rtl->fr);
    }
    if (min_x > max_x || min_z > max_z) {
        return;
    }
    index->offset_x = -min_x;
    index->offset_z = -min_z;
    rng_x = max_x - min_x;
    rng_z = max_z - min_z;
    if (rng_x <= 0.0f || rng_z <= 0.0f) {
        return;
    }
    if (rng_x > rng_z) {
        index->cnt_x = 16;
        z = (int)(rng_z * 16.0f / rng_x);
        z++;
        if (z > 16) {
            z = 16;
        }
        index->cnt_z = z;
        index->scale = 16.0f / rng_x;
    } else {
        index->cnt_z = 16;
        x = (int)(rng_x * 16.0f / rng_z);
        x++;
        if (x > 16) {
            x = 16;
        }
        index->cnt_x = x;
        index->scale = 16.0f / rng_z;
    }
    index->buckets = (unsigned char **)((ptr->intaddr + 3) & ~3);
    ptr->intaddr = (ptr->intaddr + 3) & ~3;
    ptr->u32 += index->cnt_x * index->cnt_z;
    for (z = 0; z < index->cnt_z; z++) {
        min_z = (float)z / index->scale - index->offset_z;
        max_z = (float)(z + 1) / index->scale - index->offset_z;
        for (x = 0; x < index->cnt_x; x++) {
            index->buckets[z * index->cnt_x + x] = ptr->u8;
            ptr->u8++;
            bucket = (char *)index->buckets[z * index->cnt_x + x];
            *bucket = 0;
            min_x = (float)x / index->scale - index->offset_x;
            max_x = (float)(x + 1) / index->scale - index->offset_x;
            rtl_ix = 0;
            for (rtl = set->rtls; rtl->type != RTL_INVALID; rtl++, rtl_ix++) {
                if (rtl->type == RTL_CAMDIR
                    || !(rtl->pos.x + rtl->fr < min_x || rtl->pos.x - rtl->fr > max_x
                         || rtl->pos.z + rtl->fr < min_z || rtl->pos.z - rtl->fr > max_z)) {
                    bucket[0]++;
                    bucket[bucket[0]] = rtl_ix;
                    ptr->u8++;
                }
            }
        }
    }
    index->valid = 1;
    NuDebugMsg("RTL index size %d bytes");
}

/* Loads a light set file into the buffer, upgrading older file versions to the current
 * layout and giving every light a fresh uid; returns the set. */
// FUNCTION: BIONICLE 0x4ec3c0
void *rtlLoadSet(char *fname, VARIPTR *ptr, VARIPTR end) {
    RTLSET *set;
    RTLSET_3 *old;
    int n;
    NUVEC *v;

    ptr->intaddr = (ptr->intaddr + 3) & ~3;
    set = (RTLSET *)ptr->voidptr;
    memset(set, 0, sizeof(RTLSET));
    NuFileLoadBuffer(fname, ptr->voidptr, end.intaddr - ptr->intaddr);
    switch (set->version) {
    case 1:
        NuError("rtlLoadSet - version 1 sets are not supported");
        break;
    case 2:
        old = (RTLSET_3 *)set;
        old->fogs[0].r = 10.0f;
        v = &old->fogs[0].pos;
        v->x = v->y = v->z = 0.0f;
        old->fogs[0].type = 1;
        for (n = 1; n < 32; n++) {
            old->fogs[n].type = 0;
        }
    case 3:
        old = (RTLSET_3 *)set;
        n = 32;
        while (n--) {
            set->fogs[n] = old->fogs[n];
        }
        for (n = 64; n < 128; n++) {
            set->rtls[n].type = 0;
        }
    case 4:
        for (n = 0; n < 128; n++) {
            set->rtls[n].next_id = -1;
            set->rtls[n].prev_id = -1;
            set->rtls[n].modifier_id = 0;
        }
    default:
        for (n = 0; n < 128; n++) {
            set->rtls[n].uid = rtl_uid++;
            if (rtl_uid == 0) {
                rtl_uid = 1;
            }
            if (set->rtls[n].multiplier < 1.0f) {
                set->rtls[n].multiplier = 1.0f;
            }
            set->rtls[n].owner_array = set->rtls;
        }
    }
    set->version = curr_version;
    ptr->intaddr += sizeof(RTLSET);
    IndexLights(set, ptr, end);
    return set;
}

/* Clears a light-data block to no lights, black colours and the default light direction;
 * all also forgets the shadow state. */
// FUNCTION: BIONICLE 0x4ec520
void rtlResetEx(RTLDATA *rd, int all) {
    NUCOLOUR3 black;
    int n;

    memset(&black, 0, sizeof(black));
    for (n = 0; n < 3; n++) {
        rd->lgt_ptr[n] = rd->amb_lgt_ptr[n] = NULL;
        rd->lgt_i[n] = rd->amb_lgt_i[n] = 0.0f;
    }
    rd->antilight_cnt = 0;
    rd->blend = 1.0f;
    rd->cols[0] = rd->cols[1] = rd->cols[2] = rd->amb = black;
    rd->dirs[0] = rd->dirs[1] = rd->dirs[2] = nuvec_x;
    rd->specular_dir.x = 1.0f;
    rd->specular_dir.y = 0.0f;
    rd->specular_dir.z = 0.0f;
    if (all) {
        rd->shadow_rtl = NULL;
        rd->shadow_i = 0.0f;
        rd->shadow_blend = 0.0f;
        rd->shadow_intensity = 0.0f;
        rd->shadow_uid = 0;
    }
}

/* Inserts a light into a block's three strongest lights (of its kind), shifting weaker
 * ones down; sets rtl_error if i is no stronger than all three. */
// FUNCTION: BIONICLE 0x4ec630
static void InsertLight(RTL *r, RTLIDATA *l, float i) {
    int n;
    int m;

    switch (r->type) {
    case RTL_AMBIENT:
        for (n = 0; n < 3; n++) {
            if (i > l->amb_lgt_i[n]) {
                for (m = 2; m != n; m--) {
                    l->amb_lgt_ptr[m] = l->amb_lgt_ptr[m - 1];
                    l->amb_lgt_i[m] = l->amb_lgt_i[m - 1];
                }
                l->amb_lgt_ptr[n] = r;
                l->amb_lgt_i[n] = i;
                return;
            }
        }
        rtl_error = RTLERR_TOO_MANY_LIGHTS_IN_ONE_PLACE;
        break;
    default:
        for (n = 0; n < 3; n++) {
            if (i > l->lgt_i[n]) {
                for (m = 2; m != n; m--) {
                    l->lgt_ptr[m] = l->lgt_ptr[m - 1];
                    l->lgt_i[m] = l->lgt_i[m - 1];
                }
                l->lgt_ptr[n] = r;
                l->lgt_i[n] = i;
                return;
            }
        }
        rtl_error = RTLERR_TOO_MANY_LIGHTS_IN_ONE_PLACE;
        break;
    }
}

/* Scales i down by the strongest anti-light of the block that shares an assoc id with r
 * (or has none); (name ours: PS2 has this inlined in rtlCalcLights). */
// FUNCTION: BIONICLE 0x4ec6f0
static float rtlAntiLight(RTL *r, float i, RTLIDATA *l) {
    float strongest;
    int n;

    strongest = 0.0f;
    for (n = 0; n < l->antilight_cnt; n++) {
        if (l->algt_ptr[n]->assoc_id == 0 || (r->assoc_id & l->algt_ptr[n]->assoc_id) != 0) {
            strongest = MAX(strongest, l->algt_i[n]);
        }
    }
    i = (1.0f - strongest) * i;
    return i;
}

/* Sets the three directional lights and the ambient light from a block's current lights. */
// FUNCTION: BIONICLE 0x4ec850
void rtlSetLights(RTLDATA *rd) {
    NuRndrSetDirectionalLights(&rd->dirs[0], &rd->cols[0], &rd->dirs[1], &rd->cols[1], &rd->dirs[2], &rd->cols[2]);
    NuRndrSetAmbientLight((NUVEC *)&rd->amb);
}

/* Works out the block's three light colours and directions (pos is the lit point, rmtx
 * rotates the directions) and its ambient colour from the lights chosen for it, scaled. */
// FUNCTION: BIONICLE 0x4ec8a0
static void rtlCalcLights(NUVEC *pos, NUMTX *rmtx, float scale, RTLIDATA *l) {
    int n;
    int ignore;
    float l_i;
    NUCOLOUR3 black;
    RTL *rtl;

    memset(&black, 0, sizeof(black));
    for (n = 0; n < 3; n++) {
        rtl = l->lgt_ptr[n];
        if (rtl != NULL) {
            ignore = 0;
            switch (rtl->type) {
            case RTL_DIRECTIONAL:
                rtl->col = rtl->hicol;
                l->dirs[n] = rtl->dir;
                break;
            case RTL_POINT:
                if (pos == NULL) {
                    ignore = 1;
                    break;
                }
                rtl->col = rtl->hicol;
                NuVecSub(&l->dirs[n], &l->lgt_ptr[n]->pos, pos);
                NuVecNorm(&l->dirs[n], &l->dirs[n]);
                break;
            case RTL_POINTFLICKER:
            case RTL_POINTBLEND:
            case RTL_JONFLICKER:
                if (pos == NULL) {
                    ignore = 1;
                    break;
                }
                NuVecSub(&l->dirs[n], &l->lgt_ptr[n]->pos, pos);
                NuVecNorm(&l->dirs[n], &l->dirs[n]);
                break;
            default:
                rtl->col = rtl->hicol;
                l->dirs[n].x = 0.0f;
                l->dirs[n].y = 0.0f;
                l->dirs[n].z = 1.0f;
                NuVecRotateX(&l->dirs[n], &l->dirs[n], l->lgt_ptr[n]->ax);
                NuVecRotateY(&l->dirs[n], &l->dirs[n], l->lgt_ptr[n]->ay);
                NuVecMtxRotate(&l->dirs[n], &l->dirs[n], &global_camera.mtx);
                l->lgt_i[n] = 1.0f;
                break;
            }
            if (!ignore) {
                rtl = l->lgt_ptr[n];
                l_i = l->lgt_i[n] * rtl->multiplier;
                l_i = rtlAntiLight(rtl, l_i, l);
                l->cols[n].r = l_i * rtl->col.r;
                l->cols[n].g = l_i * rtl->col.g;
                l->cols[n].b = l_i * rtl->col.b;
            } else {
                l->cols[n] = black;
            }
        } else {
            l->cols[n] = black;
            l->dirs[n] = nuvec_y;
        }
        if (rmtx != NULL) {
            NuVecMtxRotate(&l->dirs[n], &l->dirs[n], rmtx);
        }
    }
    if (scale != 1.0f) {
        NuVecScale((NUVEC *)&l->cols[0], (NUVEC *)&l->cols[0], scale);
        NuVecScale((NUVEC *)&l->cols[1], (NUVEC *)&l->cols[1], scale);
        NuVecScale((NUVEC *)&l->cols[2], (NUVEC *)&l->cols[2], scale);
    }
    l->amb.r = l->amb.g = l->amb.b = 0.0f;
    for (n = 0; n < 3; n++) {
        if (l->amb_lgt_ptr[n] != NULL) {
            l_i = l->amb_lgt_ptr[n]->multiplier * l->amb_lgt_i[n];
            l_i = rtlAntiLight(l->amb_lgt_ptr[n], l_i, l);
            l->amb.r = MIN(1.0f, l->amb.r + l_i * l->amb_lgt_ptr[n]->hicol.r);
            l->amb.g = MIN(1.0f, l->amb.g + l_i * l->amb_lgt_ptr[n]->hicol.g);
            l->amb.b = MIN(1.0f, l->amb.b + l_i * l->amb_lgt_ptr[n]->hicol.b);
        }
    }
    if (scale != 1.0f) {
        NuVecScale((NUVEC *)&l->amb, (NUVEC *)&l->amb, scale);
    }
    NuVecNorm(&l->specular_dir, &l->specular_dir);
}

/* The next light after rtl: in the dynamic pool if set is NULL, else in the set, either
 * the next index in the bucket's list or (no bucket) simply the next array entry; NULL at
 * the end of a bucket. (name ours: PS2 inlines this iteration in its callers) */
// FUNCTION: BIONICLE 0x4ecbd0
static __inline RTL *rtlNextLight(RTL *rtl, RTLSET *set, char *bucket, int *bucket_ix) {
    RTL *next;

    if (set != NULL) {
        if (bucket != NULL && bucket_ix != NULL) {
            if (*bucket_ix >= bucket[0]) {
                next = NULL;
            } else {
                (*bucket_ix)++;
                next = &set->rtls[bucket[*bucket_ix]];
            }
        } else {
            next = rtl + 1;
        }
    } else {
        next = (RTL *)NuLstGetNext(rtl_dynamic_pool, (NULNKHDR *)rtl);
    }
    return next;
}

/* Walks a light set (or the dynamic pool if set is NULL) and picks the strongest lights
 * for the block l at pos: point-like lights and ambient lights go through InsertLight,
 * anti-lights are kept separately, and the shadow caster and specular direction are
 * accumulated. identity is -1 or an association id (bit 4 set: only lights that have an
 * assoc id). */
// FUNCTION: BIONICLE 0x4ecc20
static void rtlApplySetScaleLoop(void *set, RTLIDATA *l, NUVEC *pos, int identity) {
    int ident_exclusive;
    RTL *rtl;
    char *bucket;
    float d;
    float root_d;
    float i;
    RTLINDEX *rtlindex;
    int bucket_ix;
    int bix_x;
    int bix_z;

    bucket = NULL;
    l->specular_intensity = 0.0f;
    if (set != NULL) {
        rtl = ((RTLSET *)set)->rtls;
        rtlindex = (RTLINDEX *)((RTLSET *)set + 1);
        dbg_rtlindex = rtlindex;
        if (rtlindex->valid != 0 && pos != NULL) {
            bix_x = (int)((pos->x + rtlindex->offset_x) * rtlindex->scale);
            if (bix_x < rtlindex->cnt_x && bix_x >= 0) {
                bix_z = (int)((pos->z + rtlindex->offset_z) * rtlindex->scale);
                if (bix_z < rtlindex->cnt_z && bix_z >= 0) {
                    bucket = (char *)rtlindex->buckets[bix_z * rtlindex->cnt_x + bix_x];
                    bucket_ix = 0;
                    rtl = rtlNextLight(rtl, (RTLSET *)set, bucket, &bucket_ix);
                }
            }
        }
    } else {
        rtl = (RTL *)NuLstGetNext(rtl_dynamic_pool, NULL);
    }
    if (identity < 0) {
        ident_exclusive = 0;
    } else {
        ident_exclusive = (identity & 0x10) != 0;
        identity &= 0xf;
    }
    while (rtl != NULL) {
        if (rtl->type == RTL_INVALID) {
            break;
        }
        if (rtl->prev_id != -1) {
            rtl = rtlNextLight(rtl, (RTLSET *)set, bucket, &bucket_ix);
            continue;
        }
        if (identity >= 0 && rtl->type != RTL_ANTILIGHT) {
            if (((1 << identity) & rtl->exclude_id) != 0) {
                rtl = rtlNextLight(rtl, (RTLSET *)set, bucket, &bucket_ix);
                continue;
            }
            if ((rtl->assoc_id != 0 && rtl->type == RTL_CAMDIR
                 && (identity == -1 || ((1 << identity) & rtl->assoc_id) == 0))
                || (ident_exclusive && rtl->assoc_id == 0)) {
                rtl = rtlNextLight(rtl, (RTLSET *)set, bucket, &bucket_ix);
                continue;
            }
        }
        if (!rtl->disable_flag) {
            switch (rtl->type) {
            case RTL_AMBIENT:
                if (pos != NULL) {
                    d = (pos->x - rtl->pos.x) * (pos->x - rtl->pos.x)
                        + (pos->y - rtl->pos.y) * (pos->y - rtl->pos.y)
                        + (pos->z - rtl->pos.z) * (pos->z - rtl->pos.z);
                } else {
                    d = 0.0f;
                }
                if (d < rtl->fr * rtl->fr) {
                    if (rtl->fr <= rtl->r) {
                        i = 1.0f;
                    } else {
                        root_d = NuFsqrt(d);
                        i = 1.0f - MAX(0.0f, MIN(1.0f, (root_d - rtl->r) / (rtl->fr - rtl->r)));
                        if (i == 0.0f) {
                            break;
                        }
                    }
                    if (i >= l->amb_lgt_i[2]) {
                        InsertLight(rtl, l, i);
                    }
                }
                break;
            case RTL_POINT:
            case RTL_POINTFLICKER:
            case RTL_DIRECTIONAL:
            case RTL_POINTBLEND:
            case RTL_JONFLICKER:
                if (pos != NULL) {
                    d = (pos->x - rtl->pos.x) * (pos->x - rtl->pos.x)
                        + (pos->y - rtl->pos.y) * (pos->y - rtl->pos.y)
                        + (pos->z - rtl->pos.z) * (pos->z - rtl->pos.z);
                } else {
                    d = 0.0f;
                }
                if (d < rtl->fr * rtl->fr) {
                    if (rtl->fr <= rtl->r) {
                        i = 1.0f;
                    } else {
                        root_d = NuFsqrt(d);
                        i = 1.0f - MAX(0.0f, MIN(1.0f, (root_d - rtl->r) / (rtl->fr - rtl->r)));
                    }
                    if (i != 0.0f) {
                        if (i >= l->lgt_i[2]
                            && (rtl->hicol.r != 0.0f || rtl->hicol.g != 0.0f
                                || rtl->hicol.b != 0.0f)) {
                            InsertLight(rtl, l, i);
                        }
                    }
                    if (pos != NULL) {
                        if (rtl->has_specular) {
                            l->specular_dir.x += i * rtl->dir.x;
                            l->specular_dir.y += i * rtl->dir.y;
                            l->specular_dir.z += i * rtl->dir.z;
                            l->specular_intensity += i;
                            if (rtl->multiplier > 16.0f) {
                                l->specular_dir.x += (float)((int)rtl->multiplier & 0xf)
                                                     * NU_SIN_LUT(rtltimer1 * ((int)rtl->multiplier >> 4))
                                                     * rtlwob * i;
                                l->specular_dir.y += (float)((int)rtl->multiplier & 0xf)
                                                     * NU_COS_LUT(rtltimer1 * ((int)rtl->multiplier >> 4))
                                                     * rtlwob * i;
                                l->specular_dir.z += (float)((int)rtl->multiplier & 0xf)
                                                     * NU_COS_LUT(rtltimer1 * ((int)rtl->multiplier >> 4))
                                                     * rtlwob * i;
                            }
                        }
                        if (rtl->cast_shadow) {
                            if (rtl != l->shadow_rtl) {
                                if (i != 0.0f && i > l->shadow_i) {
                                    l->shadow_rtl = rtl;
                                    l->shadow_uid = rtl->uid;
                                    l->shadow_i = i;
                                    if (rtl->type == RTL_DIRECTIONAL) {
                                        NuVecScale(&l->shadow_d, &rtl->dir, -1.0f);
                                        l->shadow_blend = 1.0f;
                                    } else {
                                        NuVecSub(&l->shadow_d, pos, &rtl->pos);
                                        l->shadow_blend = 1.0f;
                                    }
                                }
                            } else {
                                l->shadow_i = i;
                                if (rtl->type == RTL_DIRECTIONAL) {
                                    NuVecScale(&l->shadow_d, &rtl->dir, -1.0f);
                                } else {
                                    NuVecSub(&l->shadow_d, pos, &rtl->pos);
                                }
                            }
                        }
                    }
                } else if (l->shadow_rtl == rtl) {
                    l->shadow_i = 1e-7f;
                }
                break;
            case RTL_ANTILIGHT:
                if (pos != NULL) {
                    d = (pos->x - rtl->pos.x) * (pos->x - rtl->pos.x)
                        + (pos->y - rtl->pos.y) * (pos->y - rtl->pos.y)
                        + (pos->z - rtl->pos.z) * (pos->z - rtl->pos.z);
                    if (d < rtl->fr * rtl->fr) {
                        if (rtl->fr <= rtl->r) {
                            i = 1.0f;
                        } else {
                            root_d = NuFsqrt(d);
                            i = 1.0f - MAX(0.0f, MIN(1.0f, (root_d - rtl->r) / (rtl->fr - rtl->r)));
                            if (i == 0.0f) {
                                break;
                            }
                        }
                        if (l->antilight_cnt < 3) {
                            l->algt_ptr[l->antilight_cnt] = rtl;
                            l->algt_i[l->antilight_cnt] = i;
                            l->antilight_cnt++;
                        }
                    }
                }
                break;
            case RTL_CAMDIR:
                i = 2.0f;
                InsertLight(rtl, l, i);
                break;
            }
        }
        rtl = rtlNextLight(rtl, (RTLSET *)set, bucket, &bucket_ix);
    }
    if (l->specular_intensity != 0.0f) {
        NuVecNorm(&l->specular_dir, &l->specular_dir);
    }
}

/* Settles the block's shadow direction and intensity: flickers the shadow of a flickering
 * light, normalises it, and blends from the previous direction over time. */
// FUNCTION: BIONICLE 0x4ed570
static void rtlCalcShadow(RTLIDATA *l) {
    float t;

    if (l->shadow_rtl != NULL && rtl_frametime != 0.0f
        && (l->shadow_rtl->type == RTL_POINTFLICKER || l->shadow_rtl->type == RTL_JONFLICKER)) {
        l->shadow_d.x += (NuRandFloat() - 0.5f) * rtl_shadow_flicker.x;
        l->shadow_d.y += (NuRandFloat() - 0.5f) * rtl_shadow_flicker.y;
        l->shadow_d.z += (NuRandFloat() - 0.5f) * rtl_shadow_flicker.z;
    }
    if (l->shadow_i != 0.0f) {
        NuVecNorm(&l->shadow_d, &l->shadow_d);
    }
    if (l->shadow_blend != 0.0f) {
        if (l->shadow_blend == 1.0f) {
            l->old_shadow_d = l->shadow_dir;
            l->old_shadow_i = l->shadow_intensity;
            l->shadow_blend = 0.999f;
        }
        if (l->old_shadow_d.x == l->old_shadow_d.y == l->old_shadow_d.z == 0.0f) {
            l->shadow_dir = l->shadow_d;
        } else {
            NuVecLerp(&l->shadow_dir, &l->old_shadow_d, &l->shadow_d, l->shadow_blend);
        }
        NuVecNorm(&l->shadow_dir, &l->shadow_dir);
        l->shadow_intensity = l->old_shadow_i * l->shadow_blend + (1.0f - l->shadow_blend) * l->shadow_i;
        t = l->shadow_blend - rtl_shadow_blend_rate * rtl_frametime;
        l->shadow_blend = MAX(0.0f, t);
    } else {
        l->shadow_dir = l->shadow_d;
        l->shadow_intensity = l->shadow_i;
    }
}

/* Works out a block's lighting at pos from a light set plus the dynamic lights (rd is
 * NULL for a throwaway block); rmtx rotates the light directions and scale scales the
 * colours. identity is an association id (-1 for none). */
// FUNCTION: BIONICLE 0x4ed760
void rtlApplySetScale(void *set, RTLDATA *rd, NUVEC *pos, NUMTX *rmtx, int identity, float scale) {
    RTLIDATA light;
    RTLIDATA *l;

    // STRING: BIONICLE 0x5db0e8
    _NuTimeBarSlotBegin(0, 6, "RTL srch");
    if (rd == NULL) {
        l = &light;
        rtlResetEx((RTLDATA *)l, 1);
    } else {
        l = (RTLIDATA *)rd;
        rtlResetEx(rd, 0);
        if (l->shadow_rtl != NULL && l->shadow_rtl->uid != l->shadow_uid) {
            l->shadow_rtl = NULL;
            l->shadow_uid = 0;
            l->shadow_i = 0.0f;
        }
    }
    if (rtl_dynamic_pool != NULL && rtl_dynamic_lights_enabled != 0) {
        rtlApplySetScaleLoop(NULL, l, pos, identity);
    }
    if (set != NULL) {
        rtlApplySetScaleLoop(set, l, pos, identity);
    }
    rtlCalcLights(pos, rmtx, scale, l);
    rtlCalcShadow(l);
    _NuTimeBarSlotEnd(0, 6);
}

/* Rebuilds the colours and direction of a light that heads a modifier chain, as the
 * sum of the chain's lights each scaled by its modifier's value. */
// FUNCTION: BIONICLE 0x4ed840
static void rtlApplyModifiers(RTL *rtl) {
    NUCOLOUR3 black;
    RTL *r;
    float rmod;
    NUVEC *v;

    black.r = 0.0f;
    black.g = 0.0f;
    black.b = 0.0f;
    if (rtl->owner_array != NULL && rtl->next_id != -1) {
        rtl->hicol = black;
        rtl->locol = black;
        v = &rtl->dir;
        v->x = v->y = v->z = 0.0f;
        r = &rtl->owner_array[rtl->next_id];
        rmod = modifiers[r->modifier_id];
        rtl->hicol.r += rmod * r->hicol.r;
        rtl->hicol.g += rmod * r->hicol.g;
        rtl->hicol.b += rmod * r->hicol.b;
        rtl->locol.r += rmod * r->locol.r;
        rtl->locol.g += rmod * r->locol.g;
        rtl->locol.b += rmod * r->locol.b;
        v->x += rmod * r->dir.x;
        v->y += rmod * r->dir.y;
        v->z += rmod * r->dir.z;
        while (r->next_id != -1) {
            r = &rtl->owner_array[r->next_id];
            rmod = modifiers[r->modifier_id];
            rtl->hicol.r += rmod * r->hicol.r;
            rtl->hicol.g += rmod * r->hicol.g;
            rtl->hicol.b += rmod * r->hicol.b;
            rtl->locol.r += rmod * r->locol.r;
            rtl->locol.g += rmod * r->locol.g;
            rtl->locol.b += rmod * r->locol.b;
            v->x += rmod * r->dir.x;
            v->y += rmod * r->dir.y;
            v->z += rmod * r->dir.z;
        }
        NuVecNorm(v, v);
    }
}

/* Steps one light's flicker or blend by frametime, setting its current colour (and
 * rolling the next on/off or blend interval from its random ranges). */
// FUNCTION: BIONICLE 0x4ed9d0
static void rtlProcessLight(RTL *rtl, float frametime) {
    float t;

    if (rtl->next_id != -1 && rtl->prev_id == -1) {
        rtlApplyModifiers(rtl);
    }
    switch (rtl->type) {
    case RTL_POINTFLICKER:
        if (rtl->timer >= 0.0f) {
            rtl->timer -= frametime;
            rtl->col = rtl->hicol;
            if (rtl->timer <= 0.0f) {
                rtl->timer = -rtl->t_low - NuRandFloat() * rtl->rt_low;
            }
        } else {
            rtl->timer += frametime;
            rtl->col = rtl->locol;
            if (rtl->timer >= 0.0f) {
                rtl->timer = NuRandFloat() * rtl->rt_hi + rtl->t_hi;
            }
        }
        break;
    case RTL_POINTBLEND:
        if (rtl->targtime == 0.0f) {
            rtl->col.r = rtl->hicol.r;
            rtl->col.g = rtl->hicol.g;
            rtl->col.b = rtl->hicol.b;
            return;
        }
        if (rtl->targtime > 0.0f) {
            rtl->timer += frametime;
            t = MIN(1.0f, MAX(0.0f, rtl->timer / rtl->targtime));
            rtl->col.r = (1.0f - t) * rtl->locol.r + t * rtl->hicol.r;
            rtl->col.g = (1.0f - t) * rtl->locol.g + t * rtl->hicol.g;
            rtl->col.b = (1.0f - t) * rtl->locol.b + t * rtl->hicol.b;
            if (rtl->timer >= rtl->targtime) {
                rtl->timer = 0.0f;
                rtl->targtime = -rtl->t_low - NuRandFloat() * rtl->rt_low;
            }
        } else {
            rtl->timer -= frametime;
            t = MIN(1.0f, MAX(0.0f, rtl->timer / rtl->targtime));
            rtl->col.r = (1.0f - t) * rtl->hicol.r + t * rtl->locol.r;
            rtl->col.g = (1.0f - t) * rtl->hicol.g + t * rtl->locol.g;
            rtl->col.b = (1.0f - t) * rtl->hicol.b + t * rtl->locol.b;
            if (rtl->timer <= rtl->targtime) {
                rtl->timer = 0.0f;
                rtl->targtime = NuRandFloat() * rtl->rt_hi + rtl->t_hi;
            }
        }
        break;
    case RTL_JONFLICKER:
        rtl->col.r = (1.0f - rtl->flicker_val) * rtl->hicol.r + rtl->locol.r * rtl->flicker_val;
        rtl->col.g = (1.0f - rtl->flicker_val) * rtl->hicol.g + rtl->locol.g * rtl->flicker_val;
        rtl->col.b = (1.0f - rtl->flicker_val) * rtl->hicol.b + rtl->locol.b * rtl->flicker_val;
        rtl->flicker_val += frametime * rtl->flicker_rate;
        rtl->flicker_val = MAX(0.0f, MIN(1.0f, rtl->flicker_val));
        rtl->timer -= frametime;
        if (rtl->timer <= 0.0f) {
            rtl->timer = rtl->t_low;
            if (rtl->flicker_rate >= 0.0f) {
                rtl->flicker_rate = -(NuRandFloat() * rtl->rt_hi + rtl->t_hi);
            } else {
                rtl->flicker_rate = NuRandFloat() * rtl->rt_hi + rtl->t_hi;
            }
        }
        break;
    case RTL_INVALID:
    case RTL_AMBIENT:
    case RTL_POINT:
    case RTL_DIRECTIONAL:
    case RTL_CAMDIR:
    case RTL_ANTILIGHT:
        return;
    }
}

/* Steps every dynamic light and every chain-head light of a set by frametime. */
// FUNCTION: BIONICLE 0x4eddd0
void rtlProcessLights(void *set, float frametime) {
    RTL *rtl;
    int n;

    rtl_frametime = frametime;
    if (rtl_dynamic_pool != NULL) {
        for (rtl = (RTL *)NuLstGetNext(rtl_dynamic_pool, NULL); rtl != NULL;
             rtl = (RTL *)NuLstGetNext(rtl_dynamic_pool, (NULNKHDR *)rtl)) {
            rtlProcessLight(rtl, frametime);
        }
    }
    if (set != NULL) {
        rtl = ((RTLSET *)set)->rtls;
        for (n = 0; n < 128; rtl++, n++) {
            if (rtl->type == RTL_INVALID) {
                break;
            }
            if (rtl->prev_id == -1) {
                rtlProcessLight(rtl, frametime);
            }
        }
    }
}

/* Returns the first unused light in the set being edited, or NULL if it is full. */
// FUNCTION: BIONICLE 0x4ee0d0
RTL *rtlAlloc(void) {
    int n;

    if (curr_set != NULL) {
        for (n = 0; n < 128; n++) {
            if (curr_set->rtls[n].type == RTL_INVALID) {
                return &curr_set->rtls[n];
            }
        }
    }
    return NULL;
}

/* Removes a light from the set being edited (and, if it heads a modifier chain, the
 * whole chain), closing the gap and renumbering the chain links. */
// FUNCTION: BIONICLE 0x4ee110
void rtlFree(RTL *rtl) {
    int ix;
    RTL *r;
    RTL *next;

    if (rtl->next_id != -1 && rtl->prev_id == -1) {
        while (rtl->next_id != -1) {
            rtlFree(&curr_set->rtls[rtl->next_id]);
        }
    }
    if (rtl->prev_id != -1) {
        curr_set->rtls[rtl->prev_id].next_id = rtl->next_id;
        if (rtl->next_id != -1) {
            curr_set->rtls[rtl->next_id].prev_id = rtl->prev_id;
        }
    }
    ix = rtl - curr_set->rtls;
    for (r = curr_set->rtls; r < &curr_set->rtls[128]; r++) {
        if (r->next_id >= ix) {
            r->next_id--;
        }
        if (r->prev_id >= ix) {
            r->prev_id--;
        }
    }
    next = rtl + 1;
    while (rtl < &curr_set->rtls[128]) {
        if (rtl->type == RTL_INVALID) {
            break;
        }
        *rtl = *next;
        rtl++;
        next++;
    }
    rtl[-1].type = RTL_INVALID;
}

/* Returns the first unused fog in the set being edited, or NULL if it is full. */
// FUNCTION: BIONICLE 0x4ee220
FOGSET *fogAlloc(void) {
    int n;

    if (curr_set != NULL) {
        for (n = 0; n < 32; n++) {
            if (curr_set->fogs[n].type == 0) {
                return &curr_set->fogs[n];
            }
        }
    }
    return NULL;
}

/* Removes a fog from the set being edited, closing the gap. */
// FUNCTION: BIONICLE 0x4ee250
void fogFree(FOGSET *fog) {
    FOGSET *next;

    next = fog + 1;
    while (fog < &curr_set->fogs[32] && fog->type != 0) {
        *fog = *next;
        fog++;
        next++;
    }
    fog[-1].type = 0;
}
