#include "rtl.h"

#include "nuvec.h"
#include "nufile.h"
#include "edtools/edfile.h"
#include "numem.h"
#include "numtl.h"
#include "nucamera.h"
#include "nucamera.h"
#include "nufloat.h"
#include "nutrig.h"
#include "nurand.h"
#include "nutimebar.h"
#include "nuqfnt.h"
#include "edtools/edui.h"
#include "edtools/edcam.h"
#include "gamelib/edptl.h"

#include <float.h>
#include <stdio.h>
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
#define CLAMP(v, lo, hi) (MIN(hi, v) < (lo) ? (lo) : ((hi) < (v) ? (hi) : (v)))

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

/* The light editor. */
// GLOBAL: BIONICLE 0x608d14
float edrtl_text_scale = 1.0f;

/* Names of the modifier slots (a light's modifier_id picks one). */
// GLOBAL: BIONICLE 0x608d1c
static char *default_modifier_names[1] = {"default"};

// GLOBAL: BIONICLE 0x608d24
static char **modifier_names = default_modifier_names;

// GLOBAL: BIONICLE 0x608d28
static int modifier_cnt = 1;

// GLOBAL: BIONICLE 0x608d2c
static int curFogLoc = -1;

// GLOBAL: BIONICLE 0x608d30
static char *camdir_id_names[16] = {"ID 0", "ID 1", "ID 2", "ID 3", "ID 4", "ID 5", "ID 6", "ID 7",
                                    "ID 8", "ID 9", "ID 10", "ID 11", "ID 12", "ID 13", "ID 14", "ID 15"};

// GLOBAL: BIONICLE 0x608d70
static char *userid_names[16] = {"NO ID", "ID 1", "ID 2", "ID 3", "ID 4", "ID 5", "ID 6", "ID 7",
                                 "ID 8", "ID 9", "ID 10", "ID 11", "ID 12", "ID 13", "ID 14", "ID 15"};

// GLOBAL: BIONICLE 0x608db4
float rtltimer1adv = 2500.0f;

// GLOBAL: BIONICLE 0x608db8
static int ctl[2][8] = {{0x80, 0x10, 0x40, 0x1000, 0x100, 0x20, 0x8000, 0x2000},
                        {0x40, 0x10, 0x20, 0x1000, 0x80, 0x100, 0x4, 0x8}};

// GLOBAL: BIONICLE 0x608df8
static int ctl_ix = 1;

// GLOBAL: BIONICLE 0x608dfc
static float scale_rate = 0.1f;

// GLOBAL: BIONICLE 0x608e00
static float camscale_factor = 0.1f;

// GLOBAL: BIONICLE 0x608e04
static float min_r = 1.0f;

// GLOBAL: BIONICLE 0x608e08
static float def_fr = 2.0f;

/* The help text shown for each control layout and mode. */
// GLOBAL: BIONICLE 0x608e18
static char *help_txt[2][6] = {
    {NULL, "SQR=ADD, O=SELECT",
     "L-UP/DOWN=ADJ FALLOFF, L-LEFT/RIGHT=ADJ INNER RADIUS\nL-STICK=MOVE, R-STICK=ADJ DIR",
     "SQR=ADD, TRI=DEL, L-UP=LOCK, X=ADJUST, O=SELECT\n",
     "X=ADD, TRI=DEL,L-UP=LOCK,O=ADJUST, SELECT=SELECT\nL-LEFT=EDIT ALTERNATES", "L-LEFT=PREV, L-RIGHT=NEXT"},
    {NULL, "X=ADD, SELECT=SELECT",
     "L-UP/DOWN=ADJ FALLOFF, L-LEFT/RIGHT=ADJ INNER RADIUS\nL-STICK=MOVE, R-STICK=ADJ DIR",
     "X=ADD, TRI=DEL,L-UP=LOCK,O=ADJUST, SELECT=SELECT\nL-DOWN=FOG EDITOR L-LEFT=EDIT / ADD ALTERNATE SETTINGS",
     "X=ADD, TRI=DEL,L-UP=LOCK,O=ADJUST, SELECT=SELECT\nL-DOWN=FOG EDITOR L-LEFT=EXIT ALTERNATE SETTINGS MODE",
     "L1-PREV, R1-NEXT"}};

/* Zero-initialised editor state. */
// GLOBAL: BIONICLE 0x6c73c4
static RTL *curr_rtl;

// GLOBAL: BIONICLE 0x6c73b8
static RTL *base_rtl;

// GLOBAL: BIONICLE 0x6c7558
static RTL *rtl_locked;

// GLOBAL: BIONICLE 0x6c73a8
static FOGSET *curr_fog;

// GLOBAL: BIONICLE 0x6c7454
static RTL *rtl_undo;

// GLOBAL: BIONICLE 0x6c7168
static RTL **curr_rtl_undo;

// GLOBAL: BIONICLE 0x6c7068
static RTL **rtl_locked_undo;

// GLOBAL: BIONICLE 0x6c7464
static RTL **base_rtl_undo;

// GLOBAL: BIONICLE 0x6c7028
static NUVEC *curpos_undo;

// GLOBAL: BIONICLE 0x6c755c
static int maxundo;

// GLOBAL: BIONICLE 0x6c7560
static int rtl_undo_cnt;

// GLOBAL: BIONICLE 0x6c7564
static int rtl_undo_maxcnt;

// GLOBAL: BIONICLE 0x6c7568
static unsigned int rtl_undo_ix;

// GLOBAL: BIONICLE 0x6c72a8
static RTL clipboard_light;

// GLOBAL: BIONICLE 0x6c71d0
static FOGSET clipboard_fog;

// GLOBAL: BIONICLE 0x6c70d8
static RTL menu_undo;

// GLOBAL: BIONICLE 0x6c7010
static NUVEC pcpos;

// GLOBAL: BIONICLE 0x6c708c
static int hide_types[9];

// GLOBAL: BIONICLE 0x6c7544
static int rtl_zoff;

// GLOBAL: BIONICLE 0x6c7030
static float game_farclip;

// GLOBAL: BIONICLE 0x6c7034
static float game_nearclip;

// GLOBAL: BIONICLE 0x6c753c
static int rtled_menu_active;

/* External, as the PS2 lists it: edrtlProcRTL loads delete_menu->items after storing it
 * (0x4f1684-0x4f168e); static, MSVC hoists the load above the store. */
// GLOBAL: BIONICLE 0x6c7540
int delete_menu_active;

/* The burnout editor's state. */
// GLOBAL: BIONICLE 0x6c74f0
EDUIMENU *edrtl_active_menu;
// GLOBAL: BIONICLE 0x6c74f4
EDUIMENU *edrtl_burn_main_menu;
// GLOBAL: BIONICLE 0x6c74f8
EDUIMENU *edrtl_burn_defaults_menu;
// GLOBAL: BIONICLE 0x6c74fc
EDUIMENU *edrtl_burn_radius_menu;
// GLOBAL: BIONICLE 0x6c7500
EDUIMENU *edrtl_burn_set_menu;
// GLOBAL: BIONICLE 0x6c7504
EDUIMENU *edrtl_burn_transitions_menu;
// GLOBAL: BIONICLE 0x6c7508
BURNSET *edrtl_edit_burnset;

/* The editor's menus. */
// GLOBAL: BIONICLE 0x6c7334
static EDUIMENU *main_menu;
// GLOBAL: BIONICLE 0x6c73a4
static EDUIMENU *type_menu;
// GLOBAL: BIONICLE 0x6c71bc
static EDUIMENU *flicker_menu;
// GLOBAL: BIONICLE 0x6c7048
static EDUIMENU *jonflicker_menu;
// GLOBAL: BIONICLE 0x6c7458
static EDUIMENU *prop_menu;
// GLOBAL: BIONICLE 0x6c716c
static EDUIMENU *hide_menu;
// GLOBAL: BIONICLE 0x6c7164
static EDUIMENU *associd_menu;
// GLOBAL: BIONICLE 0x6c73bc
static EDUIMENU *excludeid_menu;
// GLOBAL: BIONICLE 0x6c7350
static EDUIMENU *userid_menu;
// GLOBAL: BIONICLE 0x6c7338
static EDUIMENU *delete_menu;
// GLOBAL: BIONICLE 0x6c704c
static EDUIMENU *load_confirm_menu;
// GLOBAL: BIONICLE 0x6c70b4
static EDUIMENU *global_confirm_menu;
// GLOBAL: BIONICLE 0x6c70c8
static EDUIMENU *global_menu;
// GLOBAL: BIONICLE 0x6c73d0
static EDUIMENU *modifier_menu;
// GLOBAL: BIONICLE 0x6c73d4
static EDUIMENU *modifier_adj_menu;
// GLOBAL: BIONICLE 0x6c70bc
static EDUIMENU *fog_main_menu;
// GLOBAL: BIONICLE 0x6c7430
static EDUIMENU *fog_menu;

/* The editor's menu items. */
// GLOBAL: BIONICLE 0x6c73d8
static EDUIITEM *prop_item;
// GLOBAL: BIONICLE 0x6c73dc
static EDUIITEM *multiplier_item;
// GLOBAL: BIONICLE 0x6c73e4
static EDUIITEM *groupid_item;
// GLOBAL: BIONICLE 0x6c7008
static EDUIITEM *modifierid_item;
// GLOBAL: BIONICLE 0x6c7434
static EDUIITEM *colour_item;
// GLOBAL: BIONICLE 0x6c745c
static EDUIITEM *flicker_item;
// GLOBAL: BIONICLE 0x6c7438
static EDUIITEM *associd_item;
// GLOBAL: BIONICLE 0x6c7020
static EDUIITEM *castshadow_item;
// GLOBAL: BIONICLE 0x6c70cc
static EDUIITEM *hasspecular_item;
// GLOBAL: BIONICLE 0x6c7360
static EDUIITEM *associd_items[16];
// GLOBAL: BIONICLE 0x6c73f0
static EDUIITEM *excludeid_items[16];
// GLOBAL: BIONICLE 0x6c7170
static EDUIITEM *userid_items[16];
// GLOBAL: BIONICLE 0x6c7220
static EDUIITEM *modifier_items[32];
// GLOBAL: BIONICLE 0x6c7470
static EDUIITEM *modifier_adj_items[32];
// GLOBAL: BIONICLE 0x6c7354
static EDUIITEM *point_item;
// GLOBAL: BIONICLE 0x6c7064
static EDUIITEM *jonflicker_item;
// GLOBAL: BIONICLE 0x6c700c
static EDUIITEM *pointflicker_item;
// GLOBAL: BIONICLE 0x6c71c0
static EDUIITEM *pointblend_item;
// GLOBAL: BIONICLE 0x6c7348
static EDUIITEM *ambient_item;
// GLOBAL: BIONICLE 0x6c7024
static EDUIITEM *directional_item;
// GLOBAL: BIONICLE 0x6c70d0
static EDUIITEM *antilight_item;
// GLOBAL: BIONICLE 0x6c70b0
static EDUIITEM *camdir_item;
// GLOBAL: BIONICLE 0x6c7460
static EDUIITEM *copy_item;
// GLOBAL: BIONICLE 0x6c73a0
static EDUIITEM *paste_item;
// GLOBAL: BIONICLE 0x6c73cc
static EDUIITEM *pasteinto_item;
// GLOBAL: BIONICLE 0x6c70c0
static EDUIITEM *copytogroup_item;
// GLOBAL: BIONICLE 0x6c7358
static EDUIITEM *undo_item;
// GLOBAL: BIONICLE 0x6c7088
static EDUIITEM *redo_item;
// GLOBAL: BIONICLE 0x6c70b8
static EDUIITEM *global_scale_item;
// GLOBAL: BIONICLE 0x6c73e0
static EDUIITEM *fog_item;
// GLOBAL: BIONICLE 0x6c71c4
static EDUIITEM *fog_copy_item;
// GLOBAL: BIONICLE 0x6c71c8
static EDUIITEM *fog_paste_item;
// GLOBAL: BIONICLE 0x6c702c
static EDUIITEM *fog_pasteinto_item;
// GLOBAL: BIONICLE 0x6c7040
static EDUIITEM *hide_point_item;
// GLOBAL: BIONICLE 0x6c7080
static EDUIITEM *hide_pointflicker_item;
// GLOBAL: BIONICLE 0x6c73c0
static EDUIITEM *hide_pointblend_item;
// GLOBAL: BIONICLE 0x6c735c
static EDUIITEM *hide_ambient_item;
// GLOBAL: BIONICLE 0x6c7078
static EDUIITEM *hide_directional_item;
// GLOBAL: BIONICLE 0x6c734c
static EDUIITEM *hide_antilight_item;
// GLOBAL: BIONICLE 0x6c7084
static EDUIITEM *hide_camdir_item;
// GLOBAL: BIONICLE 0x6c703c
static EDUIITEM *t_hi_item;
// GLOBAL: BIONICLE 0x6c7038
static EDUIITEM *rt_hi_item;
// GLOBAL: BIONICLE 0x6c7074
static EDUIITEM *t_low_item;
// GLOBAL: BIONICLE 0x6c6ff8
static EDUIITEM *rt_low_item;
// GLOBAL: BIONICLE 0x6c73e8
static EDUIITEM *jon_t_hi_item;
// GLOBAL: BIONICLE 0x6c72a0
static EDUIITEM *jon_rt_hi_item;
// GLOBAL: BIONICLE 0x6c743c
static EDUIITEM *jon_t_low_item;
// GLOBAL: BIONICLE 0x6c701c
static EDUIITEM *fogcol_item;
// GLOBAL: BIONICLE 0x6c7444
static EDUIITEM *fogalpha_item;
// GLOBAL: BIONICLE 0x6c744c
static EDUIITEM *fogdensity_item;
// GLOBAL: BIONICLE 0x6c7070
static EDUIITEM *fogstart_item;
// GLOBAL: BIONICLE 0x6c7448
static EDUIITEM *fogend_item;
// GLOBAL: BIONICLE 0x6c70c4
static EDUIITEM *fogstartpsp_item;
// GLOBAL: BIONICLE 0x6c706c
static EDUIITEM *fogendpsp_item;
// GLOBAL: BIONICLE 0x6c7054
static EDUIITEM *fogadjrng_item;
// GLOBAL: BIONICLE 0x6c7534
static EDUIITEM *fogadjnear_item;
// GLOBAL: BIONICLE 0x6c7538
static EDUIITEM *fogadjfar_item;
// GLOBAL: BIONICLE 0x6c7468
static EDUIITEM *dof_fstop_item;
// GLOBAL: BIONICLE 0x6c7450
static EDUIITEM *hazecol_item;
// GLOBAL: BIONICLE 0x6c73c8
static EDUIITEM *hazedensity_item;
// GLOBAL: BIONICLE 0x6c746c
static EDUIITEM *blurdensity_item;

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
    int x;
    RTL *rtl;
    float min_x;
    float max_x;
    float min_z;
    float max_z;
    float rng_x;
    float rng_z;
    char *bucket;
    int z;
    int rtl_ix;
    VARIPTR start;
    RTLINDEX *index;

    start = *ptr;
    ptr->u8 += sizeof(RTLINDEX);
    index = (RTLINDEX *)start.voidptr;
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
    /* The cell counts truncate the quotient straight off the x87 stack, unrounded (0x4ec1d2-0x4ec1e7,
     * 0x4ec206-0x4ec21b): no float local in between. IndexLights runs on the loader thread, at more
     * than single precision. MSVC writes the + 1 as 1 - (int)(rng * -16.0f / rng2), the same value. */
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
    /* Past the cells' list pointers: cl's `ptr->u32 += cnt_x * cnt_z`, 4 bytes a pointer. By their size, the same
     * code under cl and room for 8-byte pointers, where the u32 step laid the first cells' lists over the last
     * cells' pointers (docs/64bit.md 5, step 17). */
    ptr->u8 += index->cnt_z * index->cnt_x * sizeof(*index->buckets);
    for (z = 0; z < index->cnt_z; z++) {
        min_z = (float)z / index->scale - index->offset_z;
        max_z = (float)(z + 1) / index->scale - index->offset_z;
        for (x = 0; x < index->cnt_x; x++) {
            index->buckets[z * index->cnt_x + x] = ptr->u8;
            ptr->u8++;
            bucket = (char *)index->buckets[index->cnt_x * z + x];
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

#ifdef __clang__
/* The light sets' converting loader (docs/64bit.md 5, step 5). A light in a .rtl file is cl's i686 RTL, 0x8c bytes:
 * its owner_array, a stale editor pointer the loader overwrites, is a 32-bit slot at 0x7c, and the fields before it
 * hold no pointer (so they lie at the same offsets on every target). The port builds load the file after the set
 * and copy it in, light by light; the original loads it into the set and upgrades versions 2 and 3 there, in their
 * own layout (64 lights, the fogs after them), which RtlLoadFile does on the file's bytes first. On i686 the set is
 * the original's byte for byte; with BH_DAT_CHECK=FILE, RtlCheckSet compares it with the original's in-place load
 * of a copy of the file and appends the set's lights and fogs to FILE. */
#include <stdlib.h>

#define RTL_FILE_LIGHT 0x8c
#define RTL_FILE_OWNER 0x7c
#define RTL_FILE_LIGHTS 4
#define RTL_FILE_FOGS3 (RTL_FILE_LIGHTS + 64 * RTL_FILE_LIGHT)
#define RTL_FILE_FOGS (RTL_FILE_LIGHTS + 128 * RTL_FILE_LIGHT)
#define RTL_FILE_SIZE (RTL_FILE_FOGS + 32 * (int)sizeof(FOGSET))

typedef char rtl_chk_owner[__builtin_offsetof(RTL, owner_array) >= RTL_FILE_OWNER ? 1 : -1];
typedef char rtl_chk_fogset[sizeof(FOGSET) == 0x4c ? 1 : -1];
typedef char rtl_chk_i686[sizeof(void *) != 4 || (sizeof(RTL) == RTL_FILE_LIGHT && sizeof(RTLSET) == RTL_FILE_SIZE &&
                                                  __builtin_offsetof(RTL, owner_array) == RTL_FILE_OWNER &&
                                                  __builtin_offsetof(RTLSET_3, fogs) == RTL_FILE_FOGS3)
                              ? 1
                              : -1];

/* the file as read, for the check */
static unsigned char *rtl_check_raw;
static int rtl_check_size;

static void RtlLoadFile(char *fname, RTLSET *set, VARIPTR end) {
    unsigned char *file = (unsigned char *)(((bh_uintptr_t)(set + 1) + 15) & ~(bh_uintptr_t)15);
    unsigned char *heap = NULL;
    unsigned char *src;
    FOGSET *fogs;
    unsigned int version;
    int limit;
    int size;
    int n;

    /* The original needs only the set in the caller's buffer: where the rest is short of a whole file, the file
     * goes into a heap block, freed once it is copied in. */
    if (end.intaddr < (bh_uintptr_t)file || end.intaddr - (bh_uintptr_t)file < (bh_uintptr_t)RTL_FILE_SIZE) {
        fprintf(stderr, "bh: light set %s: the buffer is short of the file after the set; %d bytes from the heap\n",
                fname, (int)RTL_FILE_SIZE);
        if ((heap = (unsigned char *)malloc(RTL_FILE_SIZE)) == NULL) {
            fprintf(stderr, "bh: light set %s: no memory; not loaded\n", fname);
            return;
        }
        file = heap;
        limit = RTL_FILE_SIZE;
    } else {
        limit = (int)(end.intaddr - (bh_uintptr_t)file);
    }
    /* as in the original's set, the bytes past the file's end are 0 */
    memset(file, 0, RTL_FILE_SIZE);
    size = NuFileLoadBuffer(fname, file, limit);
    free(rtl_check_raw);
    rtl_check_raw = NULL;
    if (getenv("BH_DAT_CHECK") != NULL && size > 0 && (rtl_check_raw = (unsigned char *)malloc(size)) != NULL) {
        memcpy(rtl_check_raw, file, size);
        rtl_check_size = size;
    }
    version = *(unsigned int *)file;
    if (version == 2) {
        fogs = (FOGSET *)(file + RTL_FILE_FOGS3);
        fogs[0].r = 10.0f;
        fogs[0].pos.x = fogs[0].pos.y = fogs[0].pos.z = 0.0f;
        fogs[0].type = 1;
        for (n = 1; n < 32; n++) {
            fogs[n].type = 0;
        }
    }
    if (version == 2 || version == 3) {
        n = 32;
        while (n--) {
            memcpy(file + RTL_FILE_FOGS + n * sizeof(FOGSET), file + RTL_FILE_FOGS3 + n * sizeof(FOGSET), sizeof(FOGSET));
        }
        for (n = 64; n < 128; n++) {
            file[RTL_FILE_LIGHTS + n * RTL_FILE_LIGHT + __builtin_offsetof(RTL, type)] = 0;
        }
    }
    set->version = version;
    for (n = 0; n < 128; n++) {
        src = file + RTL_FILE_LIGHTS + n * RTL_FILE_LIGHT;
        memcpy(&set->rtls[n], src, RTL_FILE_OWNER);
        set->rtls[n].owner_array = (RTL *)(bh_uintptr_t) * (unsigned int *)(src + RTL_FILE_OWNER);
        memcpy(set->rtls[n].rffe, src + RTL_FILE_OWNER + 4, sizeof(set->rtls[n].rffe));
    }
    memcpy(set->fogs, file + RTL_FILE_FOGS, sizeof(set->fogs));
    free(heap);
}

/* The check: the original's load (cl's rtlLoadSet: the file into a zeroed set, the upgrades in place) of a copy
 * of the file, on i686, with the converted set's uids; then the set's lights and fogs in use, appended to
 * BH_DAT_CHECK's file. */
static void RtlCheckSet(char *fname, RTLSET *set) {
    const char *out = getenv("BH_DAT_CHECK");
    RTLSET *ip = NULL;
    RTLSET_3 *old;
    unsigned int version;
    FILE *f;
    int lights = 0;
    int nfogs = 0;
    int bad = 0;
    int n;

    if (out == NULL || *out == '\0' || rtl_check_raw == NULL || (f = fopen(out, "a")) == NULL) {
        return;
    }
    version = *(unsigned int *)rtl_check_raw;
    if (sizeof(void *) == 4 && (ip = (RTLSET *)malloc(sizeof(RTLSET))) != NULL) {
        memset(ip, 0, sizeof(RTLSET));
        memcpy(ip, rtl_check_raw, rtl_check_size < (int)sizeof(RTLSET) ? rtl_check_size : (int)sizeof(RTLSET));
        switch (ip->version) {
        case 1:
            break;
        case 2:
            old = (RTLSET_3 *)ip;
            old->fogs[0].r = 10.0f;
            old->fogs[0].pos.x = old->fogs[0].pos.y = old->fogs[0].pos.z = 0.0f;
            old->fogs[0].type = 1;
            for (n = 1; n < 32; n++) {
                old->fogs[n].type = 0;
            }
        case 3:
            old = (RTLSET_3 *)ip;
            n = 32;
            while (n--) {
                ip->fogs[n] = old->fogs[n];
            }
            for (n = 64; n < 128; n++) {
                ip->rtls[n].type = 0;
            }
        case 4:
            for (n = 0; n < 128; n++) {
                ip->rtls[n].next_id = -1;
                ip->rtls[n].prev_id = -1;
                ip->rtls[n].modifier_id = 0;
            }
        default:
            for (n = 0; n < 128; n++) {
                ip->rtls[n].uid = set->rtls[n].uid;
                if (ip->rtls[n].multiplier < 1.0f) {
                    ip->rtls[n].multiplier = 1.0f;
                }
                ip->rtls[n].owner_array = ip->rtls;
            }
        }
        ip->version = curr_version;
    }
    for (n = 0; n < 128; n++) {
        RTL *r = &set->rtls[n];
        int lbad = version != 1 && r->owner_array != set->rtls;

        if (ip != NULL) {
            RTL *q = &ip->rtls[n];

            lbad |= memcmp(r, q, __builtin_offsetof(RTL, owner_array)) != 0;
            lbad |= memcmp(r->rffe, q->rffe, sizeof(r->rffe)) != 0;
            lbad |= version == 1 && r->owner_array != q->owner_array;
        }
        bad |= lbad;
        if (r->type != 0 || lbad) {
            lights++;
            fprintf(f, "R light %d: type %d group %d next %d prev %d modifier %d multiplier %g r %g pos %g %g %g col %g %g %g%s\n",
                    n, r->type, r->group_id, r->next_id, r->prev_id, r->modifier_id, r->multiplier, r->r, r->pos.x, r->pos.y,
                    r->pos.z, r->col.r, r->col.g, r->col.b, ip == NULL ? "" : lbad ? "; FAIL" : "; OK");
        }
    }
    for (n = 0; n < 32; n++) {
        int fbad = ip != NULL && memcmp(&set->fogs[n], &ip->fogs[n], sizeof(FOGSET)) != 0;

        bad |= fbad;
        if (set->fogs[n].type != 0 || fbad) {
            nfogs++;
            fprintf(f, "R fog %d: type %d start %g end %g colour %#x r %g pos %g %g %g%s\n", n, set->fogs[n].type,
                    set->fogs[n].start, set->fogs[n].end, set->fogs[n].colour, set->fogs[n].r, set->fogs[n].pos.x,
                    set->fogs[n].pos.y, set->fogs[n].pos.z, ip == NULL ? "" : fbad ? "; FAIL" : "; OK");
        }
    }
    fprintf(f, "R %s: version %u, %d bytes, %d lights and %d fogs in use; %s\n", fname, version, rtl_check_size, lights,
            nfogs, ip == NULL ? "no in-place load to compare with on this target" : bad ? "FAIL" : "OK");
    fclose(f);
    free(ip);
    free(rtl_check_raw);
    rtl_check_raw = NULL;
}
#endif

/* Loads a light set file into the buffer, upgrading older file versions to the current
 * layout and giving every light a fresh uid; returns the set. */
// FUNCTION: BIONICLE 0x4ec3c0
void *rtlLoadSet(char *fname, VARIPTR *ptr, VARIPTR end) {
    RTLSET *set;
#ifndef __clang__
    RTLSET_3 *old;
#endif
    int n;
#ifndef __clang__
    NUVEC *v;
#endif

    ptr->intaddr = (ptr->intaddr + 3) & ~3;
    set = (RTLSET *)ptr->voidptr;
    memset(set, 0, sizeof(RTLSET));
#ifdef __clang__
    /* the file's lights into the set, versions 2 and 3 moved to version 4's layout (docs/64bit.md 5) */
    RtlLoadFile(fname, set, end);
#else
    NuFileLoadBuffer(fname, ptr->voidptr, (int)(end.intaddr - ptr->intaddr));
#endif
    switch (set->version) {
    case 1:
        NuError("rtlLoadSet - version 1 sets are not supported");
        break;
    case 2:
#ifndef __clang__
        old = (RTLSET_3 *)set;
        old->fogs[0].r = 10.0f;
        v = &old->fogs[0].pos;
        v->x = v->y = v->z = 0.0f;
        old->fogs[0].type = 1;
        for (n = 1; n < 32; n++) {
            old->fogs[n].type = 0;
        }
#endif
    case 3:
#ifndef __clang__
        old = (RTLSET_3 *)set;
        n = 32;
        while (n--) {
            set->fogs[n] = old->fogs[n];
        }
        for (n = 64; n < 128; n++) {
            set->rtls[n].type = 0;
        }
#endif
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
#ifdef __clang__
    RtlCheckSet(fname, set);
#endif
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

    black.r = 0.0f;
    black.g = 0.0f;
    black.b = 0.0f;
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
    NUCOLOUR3 *amb;

    memset(&black, 0, sizeof(black));
    for (n = 0; n < 3; n++) {
        rtl = l->lgt_ptr[n];
        if (rtl != NULL) {
            ignore = 0;
            switch (rtl->type) {
            case RTL_DIRECTIONAL:
                rtl->col = rtl->hicol;
                l->dirs[n] = l->lgt_ptr[n]->dir;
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
            if (ignore) {
                l->cols[n] = black;
            } else {
                rtl = l->lgt_ptr[n];
                l_i = l->lgt_i[n] * rtl->multiplier;
                l_i = rtlAntiLight(rtl, l_i, l);
                l->cols[n].r = l_i * rtl->col.r;
                l->cols[n].g = l_i * rtl->col.g;
                l->cols[n].b = l_i * rtl->col.b;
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
    amb = &l->amb;
    amb->r = amb->g = amb->b = 0.0f;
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
    float dy, dz;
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
                    dz = pos->z - rtl->pos.z;
                    dy = pos->y - rtl->pos.y;
                    d = pos->x - rtl->pos.x;
                    d = (d * d + dy * dy) + dz * dz;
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
    if (!(NULL != rtl->owner_array && rtl->next_id != -1)) {
        return;
    }
    rtl->hicol = black;
    rtl->locol = black;
    v = &rtl->dir;
    v->x = v->y = v->z = 0.0f;
    r = &rtl->owner_array[rtl->next_id];
    rmod = modifiers[r->modifier_id];
    rtl->hicol.r += rmod * r->hicol.r;
    rtl->hicol.g += rmod * r->hicol.g;
    rtl->hicol.b += r->hicol.b * rmod;
    rtl->locol.r += rmod * r->locol.r;
    rtl->locol.g += rmod * r->locol.g;
    rtl->locol.b += rmod * r->locol.b;
    rtl->dir.x += rmod * r->dir.x;
    rtl->dir.y += rmod * r->dir.y;
    rtl->dir.z += rmod * r->dir.z;
    while (r->next_id != -1) {
        r = &rtl->owner_array[r->next_id];
        rmod = modifiers[r->modifier_id];
        rtl->hicol.r += rmod * r->hicol.r;
        rtl->hicol.g += rmod * r->hicol.g;
        rtl->hicol.b += rmod * r->hicol.b;
        rtl->locol.r += rmod * r->locol.r;
        rtl->locol.g += rmod * r->locol.g;
        rtl->locol.b += rmod * r->locol.b;
        rtl->dir.x += rmod * r->dir.x;
        rtl->dir.y += rmod * r->dir.y;
        rtl->dir.z += rmod * r->dir.z;
    }
    NuVecNorm(v, v);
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
                rtl->targtime = -rtl->t_low - NuRandFloat() * rtl->rt_low;
                rtl->timer = 0.0f;
            }
        } else {
            rtl->timer -= frametime;
            t = MIN(1.0f, MAX(0.0f, rtl->timer / rtl->targtime));
            rtl->col.r = (1.0f - t) * rtl->hicol.r + t * rtl->locol.r;
            rtl->col.g = (1.0f - t) * rtl->hicol.g + t * rtl->locol.g;
            rtl->col.b = (1.0f - t) * rtl->hicol.b + t * rtl->locol.b;
            if (rtl->timer <= rtl->targtime) {
                rtl->targtime = NuRandFloat() * rtl->rt_hi + rtl->t_hi;
                rtl->timer = 0.0f;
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

/* Pushes the light set (and the camera position) onto the undo ring. */
// FUNCTION: BIONICLE 0x4ede50
void edrtlSaveUndo(void) {
    if (maxundo != 0 && curr_set != NULL) {
        NuMemMove(rtl_undo + rtl_undo_ix * 128, curr_set->rtls, sizeof(RTL) * 128);
        edcamGetPosAng(&curpos_undo[rtl_undo_ix], NULL, NULL);
        curr_rtl_undo[rtl_undo_ix] = curr_rtl;
        rtl_locked_undo[rtl_undo_ix] = rtl_locked;
        base_rtl_undo[rtl_undo_ix] = base_rtl;
        rtl_undo_ix = (rtl_undo_ix + 1) & (maxundo - 1);
        rtl_undo_cnt = MIN(rtl_undo_cnt + 1, maxundo - 1);
        rtl_undo_maxcnt = rtl_undo_cnt;
        undo_item->disabled = 0;
        redo_item->disabled = 1;
    }
}

/* Nonzero if two lights differ in any of the properties the editor can change. */
// FUNCTION: BIONICLE 0x4edf20
static int rtlCmp(RTL *a, RTL *b) {
    int v;

    v = memcmp(&a->pos, &b->pos, sizeof(NUVEC)) | memcmp(&a->dir, &b->dir, sizeof(NUVEC))
        | memcmp(&a->hicol, &b->hicol, sizeof(NUCOLOUR3)) | memcmp(&a->locol, &b->locol, sizeof(NUCOLOUR3));
    v |= (a->r == b->r) ? 0 : 1;
    v |= (a->fr == b->fr) ? 0 : 1;
    v |= (a->t_hi == b->t_hi) ? 0 : 1;
    v |= (a->rt_hi == b->rt_hi) ? 0 : 1;
    v |= (a->t_low == b->t_low) ? 0 : 1;
    v |= (a->rt_low == b->rt_low) ? 0 : 1;
    v |= a->disable_flag != b->disable_flag;
    v |= a->user_id != b->user_id;
    v |= a->exclude_id != b->exclude_id;
    v |= a->assoc_id != b->assoc_id;
    v |= a->ay != b->ay;
    v |= a->ax != b->ax;
    v |= a->type != b->type;
    v |= (a->multiplier == b->multiplier) ? 0 : 1;
    return v;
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
    ix = (int)(rtl - curr_set->rtls);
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
__inline FOGSET *fogAlloc(void) {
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

/* Returns the index of the smallest fog in the set whose radius contains pos, or NULL
 * for none. */
// FUNCTION: BIONICLE 0x4ee2a0
FOGSET *rtlGetFogSet(void *set, NUVEC *pos) {
    int n;
    int bestix;
    float d;

    bestix = -1;
    if (set != NULL) {
        for (n = 0; n < 32; n++) {
            if (((RTLSET *)set)->fogs[n].type != 0) {
                /* The terms' parentheses steer MSVC's regrouping of the sum in its eight unrolled
                 * copies: (dx2 + dz2) + dy2 in copy 0 (0x4ee2ee-0x4ee30a) and (dx2 + dy2) + dz2 in
                 * copies 1-7, as the original's; unparenthesised, copies 0 and 5 group otherwise. */
                d = (((pos->x - ((RTLSET *)set)->fogs[n].pos.x) * (pos->x - ((RTLSET *)set)->fogs[n].pos.x))) +
                    ((pos->y - ((RTLSET *)set)->fogs[n].pos.y) * (pos->y - ((RTLSET *)set)->fogs[n].pos.y)) +
                    ((pos->z - ((RTLSET *)set)->fogs[n].pos.z) * (pos->z - ((RTLSET *)set)->fogs[n].pos.z));
                if (d < ((RTLSET *)set)->fogs[n].r * ((RTLSET *)set)->fogs[n].r) {
                    if (bestix == -1) {
                        bestix = n;
                    } else if (((RTLSET *)set)->fogs[n].r < ((RTLSET *)set)->fogs[bestix].r) {
                        bestix = n;
                    }
                }
            }
        }
        if (bestix != -1) {
            return &((RTLSET *)set)->fogs[bestix];
        }
    }
    return NULL;
}

/* Menu callbacks: closing the editor's menus. */
// FUNCTION: BIONICLE 0x4ee760
static void cbCancelMenu(EDUIMENU *menu, EDUIMENU *parent) {
    rtled_menu_active = 0;
}

// FUNCTION: BIONICLE 0x4ee770
static void cbCancelDeleteMenu(EDUIMENU *menu, EDUIMENU *parent) {
    delete_menu_active = 0;
}

/* Deletes the selected light and closes the confirmation menu. */
// FUNCTION: BIONICLE 0x4ee780
static void cbDeleteYes(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        edrtlSaveUndo();
        rtlFree(curr_rtl);
        rtl_locked = NULL;
    }
    delete_menu_active = 0;
    item->highlight = 0;
}

// FUNCTION: BIONICLE 0x4ee7c0
static void cbDeleteNo(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    delete_menu_active = 0;
    item->highlight = 0;
}

/* Brings every menu item up to date with the selected light and fog. */
// FUNCTION: BIONICLE 0x4ee7e0
static void RefreshUI(void) {
    int n;

    NuQFntPushCoordinateSystem(NUQFNT_CSMODE_PS2);
    NuQFntSetScale(system_qfont, edrtl_text_scale, edrtl_text_scale);
    prop_item->disabled = 1;
    copy_item->disabled = 1;
    flicker_item->disabled = 1;
    paste_item->disabled = clipboard_light.type == 0;
    pasteinto_item->disabled = clipboard_light.type == 0 || curr_rtl == NULL;
    if (curr_rtl == NULL) {
        copytogroup_item->disabled = 1;
    } else {
        if (curr_rtl->group_id == 0) {
            copytogroup_item->disabled = 1;
        } else {
            copytogroup_item->disabled = 0;
        }
        prop_item->disabled = 0;
        copy_item->disabled = 0;
        if (curr_rtl->next_id == -1 || curr_rtl->prev_id != -1) {
            colour_item->disabled = 0;
        } else {
            colour_item->disabled = 1;
        }
        switch (curr_rtl->type) {
        case RTL_AMBIENT:
            eduiMenuHighlight(type_menu, ambient_item);
            break;
        case RTL_POINT:
            eduiMenuHighlight(type_menu, point_item);
            break;
        case RTL_POINTFLICKER:
            eduiMenuHighlight(type_menu, pointflicker_item);
            flicker_item->uval = (bh_uintptr_t)flicker_menu;
            flicker_item->disabled = 0;
            break;
        case RTL_POINTBLEND:
            eduiMenuHighlight(type_menu, pointblend_item);
            flicker_item->uval = (bh_uintptr_t)flicker_menu;
            flicker_item->disabled = 0;
            break;
        case RTL_DIRECTIONAL:
            eduiMenuHighlight(type_menu, directional_item);
            break;
        case RTL_ANTILIGHT:
            eduiMenuHighlight(type_menu, antilight_item);
            break;
        case RTL_CAMDIR:
            eduiMenuHighlight(type_menu, camdir_item);
            break;
        case RTL_JONFLICKER:
            eduiMenuHighlight(type_menu, jonflicker_item);
            flicker_item->uval = (bh_uintptr_t)jonflicker_menu;
            flicker_item->disabled = 0;
            break;
        }
        castshadow_item->highlight = curr_rtl->cast_shadow;
        hasspecular_item->highlight = curr_rtl->has_specular;
        n = curr_rtl->modifier_id;
        if (modifier_cnt - 1 < n) {
            n = modifier_cnt - 1;
        }
        eduiMenuHighlight(modifier_menu, modifier_items[n]);
        for (n = 0; n < 16; n++) {
            if (((curr_rtl->assoc_id & (1 << n)) != 0) ^ associd_items[n]->highlight) {
                eduiMenuHighlight(associd_menu, associd_items[n]);
            }
        }
        for (n = 0; n < 16; n++) {
            if (((curr_rtl->exclude_id & (1 << n)) != 0) ^ excludeid_items[n]->highlight) {
                eduiMenuHighlight(excludeid_menu, excludeid_items[n]);
            }
        }
        for (n = 0; n < 16; n++) {
            if (n == curr_rtl->user_id) {
                eduiMenuHighlight(userid_menu, userid_items[n]);
            }
        }
        eduiItemSliderSetValEx(multiplier_item, curr_rtl->multiplier, 0, 0);
        eduiItemSliderSetValEx(groupid_item, (float)curr_rtl->group_id, 0, 0);
        eduiItemSliderSetValEx(t_hi_item, curr_rtl->t_hi, 0, 0);
        eduiItemSliderSetValEx(rt_hi_item, curr_rtl->rt_hi, 0, 0);
        eduiItemSliderSetValEx(t_low_item, curr_rtl->t_low, 0, 0);
        eduiItemSliderSetValEx(rt_low_item, curr_rtl->rt_low, 0, 0);
        eduiItemSliderSetValEx(jon_t_hi_item, curr_rtl->t_hi, 0, 0);
        eduiItemSliderSetValEx(jon_rt_hi_item, curr_rtl->rt_hi, 0, 0);
        eduiItemSliderSetValEx(jon_t_low_item, curr_rtl->t_low, 0, 0);
    }
    if (clipboard_light.type != 0) {
        pasteinto_item->attr.bcol[0] = paste_item->attr.bcol[0] =
            (((((char)0x80 << 8) | ((int)(clipboard_light.hicol.b * 255.0f) & 0xff)) << 8
              | ((int)(clipboard_light.hicol.g * 255.0f) & 0xff))
             << 8)
            | ((int)(clipboard_light.hicol.r * 255.0f) & 0xff);
    }
    fog_copy_item->disabled = 1;
    fog_paste_item->disabled = clipboard_fog.type == 0;
    fog_pasteinto_item->disabled = clipboard_fog.type == 0 || curr_fog == NULL;
    fog_item->disabled = 1;
    if (curr_fog != NULL) {
        eduiItemSliderSetValEx(fogalpha_item, (float)(curr_fog->colour >> 24), 0, 0);
        eduiItemSliderSetValEx(fogdensity_item, curr_fog->fog_density, 0, 0);
        eduiItemSliderSetValEx(fogstartpsp_item, curr_fog->psp_start, 0, 0);
        eduiItemSliderSetValEx(fogendpsp_item, curr_fog->psp_end, 0, 0);
        eduiItemSliderSetValEx(fogstart_item, curr_fog->start, 0, 0);
        eduiItemSliderSetValEx(fogend_item, curr_fog->end, 0, 0);
        eduiItemSliderSetValEx(dof_fstop_item, (float)curr_fog->dof_fstop / 10.0f, 0, 0);
        eduiItemSliderSetValEx(hazedensity_item, (float)(curr_fog->haze >> 24), 0, 0);
        eduiItemSliderSetValEx(blurdensity_item, (float)curr_fog->blur * 0.0078125f, 0, 0);
        fog_item->disabled = 0;
        fog_copy_item->disabled = 0;
    }
    for (n = 0; n < modifier_cnt; n++) {
        eduiItemSliderSetValEx(modifier_adj_items[n], modifiers[n], 0, 0);
    }
    NuQFntPopCoordinateSystem();
}

/* The stded colour picker and sub-menu callbacks (gameapi/stded/stded.c). */
void AddColourPick(EDUIMENU *menu, EDUIITEM *item, float *r, float *g, float *b, unsigned int *rgba);
void CreateColourPicker(void);
void cbTriggerSubMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
void cbCancelSubMenu(EDUIMENU *menu, EDUIMENU *parent);
void cbNearClipAtCursor(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons);
char *rtlGetEnvPath(void);
char *rtlGetEnvSceneName(void);

/* Loads the level's light set file over the one being edited. */
// FUNCTION: BIONICLE 0x4eee50
static void cbLoad(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    VARIPTR ptr;
    VARIPTR end;
    char fname[256];

    end.intaddr = 0x7fffffff;
    ptr.voidptr = curr_set;
    // STRING: BIONICLE 0x5db0f4
    sprintf(fname, "%s%s.rtl", rtlGetEnvPath(), rtlGetEnvSceneName());
    curr_set = (RTLSET *)rtlLoadSet(fname, &ptr, end);
    curr_rtl = NULL;
    base_rtl = NULL;
    rtl_undo_cnt = 0;
    rtl_undo_maxcnt = 0;
    rtl_undo_ix = 0;
    undo_item->disabled = 1;
    redo_item->disabled = 1;
    RefreshUI();
}

/* Writes the light set to the level's light set file. */
// FUNCTION: BIONICLE 0x4eef00
static void cbSave(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    NUFILE fh;
    char fname[256];
    RTLSET *set;

    sprintf(fname, "%s%s.rtl", rtlGetEnvPath(), rtlGetEnvSceneName());
    set = curr_set;
    fh = NuFileOpen(fname, NUFILE_WRITE);
    if (fh != 0) {
        NuFileWrite(fh, set, sizeof(RTLSET));
        NuFileClose(fh);
    }
}

/* Slider and toggle callbacks for the selected light's properties. */
// FUNCTION: BIONICLE 0x4eef80
static void cbMultiplier(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->multiplier = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4eefa0
static void cbGroupID(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->group_id = (int)((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4eefc0
static void cbModifierType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->modifier_id = item->uval;
        RefreshUI();
    }
}

// FUNCTION: BIONICLE 0x4eefe0
static void cbModifierAdjust(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        modifiers[item->uval] = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef000
static void cbToggleCastShadow(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    curr_rtl->cast_shadow = item->highlight;
}

// FUNCTION: BIONICLE 0x4ef020
static void cbToggleHasSpecular(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    curr_rtl->has_specular = item->highlight;
}

// FUNCTION: BIONICLE 0x4ef040
static void cbHighColour(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        AddColourPick(menu, item, &curr_rtl->hicol.r, &curr_rtl->hicol.g, &curr_rtl->hicol.b, NULL);
    }
}

// FUNCTION: BIONICLE 0x4ef070
static void cbLowColour(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        AddColourPick(menu, item, &curr_rtl->locol.r, &curr_rtl->locol.g, &curr_rtl->locol.b, NULL);
    }
}

// FUNCTION: BIONICLE 0x4ef0a0
static void cbHighTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->t_hi = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef0c0
static void cbRHighTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->rt_hi = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef0e0
static void cbLowTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->t_low = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef100
static void cbRLowTime(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->rt_low = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef120
static void cbLightType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->type = item->uval;
        RefreshUI();
    }
}

/* Toggling an id item sets or clears its bit in the light's mask, and clears the same
 * bit in the other mask (a light can't both associate with and exclude an id). */
// FUNCTION: BIONICLE 0x4ef140
static void cbAssocID(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->assoc_id &= ~(1 << item->uval);
        if (item->highlight) {
            curr_rtl->assoc_id |= 1 << item->uval;
        }
        curr_rtl->exclude_id &= ~curr_rtl->assoc_id;
        RefreshUI();
    }
}

// FUNCTION: BIONICLE 0x4ef190
static void cbExcludeID(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->exclude_id &= ~(1 << item->uval);
        if (item->highlight) {
            curr_rtl->exclude_id |= 1 << item->uval;
        }
        curr_rtl->assoc_id &= ~curr_rtl->exclude_id;
        RefreshUI();
    }
}

// FUNCTION: BIONICLE 0x4ef1e0
static void cbUserID(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        curr_rtl->user_id = item->uval;
        RefreshUI();
    }
}

/* Fog callbacks. */
// FUNCTION: BIONICLE 0x4ef200
static void cbFogColour(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        AddColourPick(menu, item, NULL, NULL, NULL, &curr_fog->colour);
    }
}

// FUNCTION: BIONICLE 0x4ef230
static void cbHazeColour(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        AddColourPick(menu, item, NULL, NULL, NULL, &curr_fog->haze);
    }
}

// FUNCTION: BIONICLE 0x4ef260
static void cbFogAlpha(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        ((unsigned char *)&curr_fog->colour)[3] = 0;
        curr_fog->colour |= (int)((EDUIITEM_SLIDER *)item)->actval << 24;
    }
}

// FUNCTION: BIONICLE 0x4ef290
static void cbFogDensity(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        curr_fog->fog_density = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef2b0
static void cbHazeDensity(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        ((unsigned char *)&curr_fog->haze)[3] = 0;
        curr_fog->haze |= (int)((EDUIITEM_SLIDER *)item)->actval << 24;
    }
}

// FUNCTION: BIONICLE 0x4ef2e0
static void cbBlurDensity(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        curr_fog->blur = (int)(((EDUIITEM_SLIDER *)item)->actval * 128.0f);
    }
}

// FUNCTION: BIONICLE 0x4ef310
static void cbFogStartPSP(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        curr_fog->psp_start = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef330
static void cbFogEndPSP(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        curr_fog->psp_end = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef350
static void cbFogStart(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        curr_fog->start = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

// FUNCTION: BIONICLE 0x4ef370
static void cbFogEnd(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        curr_fog->end = ((EDUIITEM_SLIDER *)item)->actval;
    }
}

/* Sets the range of all four fog distance sliders at once. */
// FUNCTION: BIONICLE 0x4ef390
static void cbFogAdjRng(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    float rng;

    rng = ((EDUIITEM_SLIDER *)item)->actval;
    if (fogstart_item != NULL) {
        ((EDUIITEM_SLIDER *)fogstart_item)->rng = rng;
        eduiItemSliderSetValEx(fogstart_item, ((EDUIITEM_SLIDER *)fogstart_item)->actval, 0, 0);
    }
    if (fogend_item != NULL) {
        ((EDUIITEM_SLIDER *)fogend_item)->rng = rng;
        eduiItemSliderSetValEx(fogend_item, ((EDUIITEM_SLIDER *)fogend_item)->actval, 0, 0);
    }
    if (fogstartpsp_item != NULL) {
        ((EDUIITEM_SLIDER *)fogstartpsp_item)->rng = rng;
        eduiItemSliderSetValEx(fogstartpsp_item, ((EDUIITEM_SLIDER *)fogstartpsp_item)->actval, 0, 0);
    }
    if (fogendpsp_item != NULL) {
        ((EDUIITEM_SLIDER *)fogendpsp_item)->rng = rng;
        eduiItemSliderSetValEx(fogendpsp_item, ((EDUIITEM_SLIDER *)fogendpsp_item)->actval, 0, 0);
    }
}

// FUNCTION: BIONICLE 0x4ef410
static void cbFogAdjNear(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    float t;

    game_nearclip = ((EDUIITEM_SLIDER *)item)->actval;
    if (fogadjfar_item != NULL) {
        ((EDUIITEM_SLIDER *)fogadjfar_item)->start = game_nearclip + game_nearclip;
        t = game_nearclip + 1.0f;
        if (!(game_farclip > t)) {
            game_farclip = t;
        }
        eduiItemSliderSetValEx(fogadjfar_item, game_farclip, 0, 0);
    }
}

// FUNCTION: BIONICLE 0x4ef480
static void cbFogAdjFar(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    game_farclip = ((EDUIITEM_SLIDER *)item)->actval;
    if (fogadjnear_item != NULL) {
        ((EDUIITEM_SLIDER *)fogadjnear_item)->rng = game_farclip - ((EDUIITEM_SLIDER *)fogadjnear_item)->start;
        if (game_farclip < game_nearclip) {
            game_nearclip = game_farclip;
        }
        eduiItemSliderSetValEx(fogadjnear_item, game_nearclip, 0, 0);
    }
}

// FUNCTION: BIONICLE 0x4ef4e0
static void cbDOFFStop(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        curr_fog->dof_fstop = (int)(((EDUIITEM_SLIDER *)item)->actval * 10.0f);
    }
}

/* Light clipboard. */
// FUNCTION: BIONICLE 0x4ef510
static void cbCopyLight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_rtl != NULL) {
        clipboard_light = *curr_rtl;
    }
}

/* Pastes the clipboard light as a new light at the cursor, chained after the light being
 * edited if it is part of a modifier chain. */
// FUNCTION: BIONICLE 0x4ef530
static void cbPasteLight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (clipboard_light.type != 0) {
        edrtlSaveUndo();
        curr_rtl = rtlAlloc();
        if (curr_rtl != NULL) {
            *curr_rtl = clipboard_light;
            if (base_rtl != NULL) {
                curr_rtl->next_id = base_rtl->next_id;
                if (curr_rtl->next_id != -1) {
                    curr_set->rtls[curr_rtl->next_id].prev_id = curr_rtl - curr_set->rtls;
                }
                curr_rtl->prev_id = base_rtl - curr_set->rtls;
                base_rtl->next_id = curr_rtl - curr_set->rtls;
            } else {
                curr_rtl->next_id = curr_rtl->prev_id = -1;
            }
            curr_rtl->pos = pcpos;
        }
    }
}

// FUNCTION: BIONICLE 0x4ef610
static void cbPasteIntoLight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    NUVEC tmp;

    if (clipboard_light.type != 0) {
        edrtlSaveUndo();
        if (curr_rtl != NULL) {
            tmp = curr_rtl->pos;
            *curr_rtl = clipboard_light;
            if (base_rtl != NULL) {
                curr_rtl->next_id = base_rtl->next_id;
                if (curr_rtl->next_id != -1) {
                    curr_set->rtls[curr_rtl->next_id].prev_id = curr_rtl - curr_set->rtls;
                }
                curr_rtl->prev_id = base_rtl - curr_set->rtls;
                base_rtl->next_id = curr_rtl - curr_set->rtls;
            } else {
                curr_rtl->next_id = curr_rtl->prev_id = -1;
            }
            curr_rtl->pos = tmp;
        } else {
            cbPasteLight(menu, item, buttons);
        }
    }
}

/* Copies the selected light over every other light in its group, keeping their positions
 * and ids. */
// FUNCTION: BIONICLE 0x4ef710
static void cbCopyToGroup(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    NUVEC tmp;
    int t_uid;
    int t_user_id;
    int n;
    int first_one;

    first_one = 1;
    if (curr_rtl != NULL && curr_rtl->group_id != 0) {
        for (n = 0; n < 128; n++) {
            if (&curr_set->rtls[n] != curr_rtl && curr_set->rtls[n].type != 0
                && curr_set->rtls[n].group_id == curr_rtl->group_id) {
                if (first_one) {
                    edrtlSaveUndo();
                    first_one = 0;
                }
                tmp = curr_set->rtls[n].pos;
                t_uid = curr_set->rtls[n].uid;
                t_user_id = curr_set->rtls[n].user_id;
                curr_set->rtls[n] = *curr_rtl;
                curr_set->rtls[n].pos = tmp;
                curr_set->rtls[n].uid = t_uid;
                curr_set->rtls[n].user_id = t_user_id;
            }
        }
    }
}

/* Fog clipboard. */
// FUNCTION: BIONICLE 0x4ef800
static void cbCopyFog(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (curr_fog != NULL) {
        clipboard_fog = *curr_fog;
    }
}

// FUNCTION: BIONICLE 0x4ef820
static void cbPasteFog(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (clipboard_fog.type != 0) {
        curr_fog = fogAlloc();
        if (curr_fog != NULL) {
            *curr_fog = clipboard_fog;
            curr_fog->pos = pcpos;
        }
    }
}

// FUNCTION: BIONICLE 0x4ef8a0
static void cbPasteIntoFog(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    NUVEC tmp;

    if (clipboard_fog.type != 0) {
        if (curr_fog != NULL) {
            tmp = curr_fog->pos;
            *curr_fog = clipboard_fog;
            curr_fog->pos = tmp;
        } else {
            cbPasteFog(menu, item, buttons);
        }
    }
}

// FUNCTION: BIONICLE 0x4ef8f0
static void cbHideType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    hide_types[item->uval] = item->highlight;
}

// FUNCTION: BIONICLE 0x4ef910
static void cbNoZBuffer(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    rtl_zoff = item->highlight;
}

/* Opens the light properties menu, remembering the light so Cancel can restore it. */
// FUNCTION: BIONICLE 0x4ef930
static void cbLightProperties(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    menu_undo = *curr_rtl;
    cbTriggerSubMenu(menu, item, buttons);
}

/* Closing the properties menu with changes saves an undo step first. */
// FUNCTION: BIONICLE 0x4ef950
static void cbCancelLightProperties(EDUIMENU *menu, EDUIMENU *parent) {
    RTL tmp;

    if (rtlCmp(curr_rtl, &menu_undo)) {
        tmp = *curr_rtl;
        *curr_rtl = menu_undo;
        edrtlSaveUndo();
        *curr_rtl = tmp;
    }
    eduiMenuDetach(menu);
}

// FUNCTION: BIONICLE 0x4ef9c0
static void cbSetControls(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    ctl_ix = (int)item->uval;
}

/* Scales every light's multiplier by the global scale amount. */
// FUNCTION: BIONICLE 0x4ef9d0
static void cbScaleAllMultipliersUp(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int n;

    edrtlSaveUndo();
    for (n = 0; n < 128; n++) {
        curr_set->rtls[n].multiplier *= ((EDUIITEM_SLIDER *)global_scale_item)->actval;
    }
    eduiMenuAttach(menu, global_confirm_menu);
    global_confirm_menu->x = menu->x + 10;
    global_confirm_menu->y = menu->y + 10;
    RefreshUI();
}

// FUNCTION: BIONICLE 0x4efab0
static void cbScaleAllMultipliersDown(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int n;

    edrtlSaveUndo();
    for (n = 0; n < 128; n++) {
        curr_set->rtls[n].multiplier /= ((EDUIITEM_SLIDER *)global_scale_item)->actval;
    }
    eduiMenuAttach(menu, global_confirm_menu);
    global_confirm_menu->x = menu->x + 10;
    global_confirm_menu->y = menu->y + 10;
    RefreshUI();
}

/* Steps back through the undo ring, saving the current state for redo first. */
// FUNCTION: BIONICLE 0x4f38d0
static void edrtlUndo(void) {
    if (maxundo != 0 && curr_set != NULL && rtl_undo_cnt != 0) {
        NuMemMove(rtl_undo + rtl_undo_ix * 128, curr_set->rtls, sizeof(RTL) * 128);
        edcamGetPosAng(&curpos_undo[rtl_undo_ix], NULL, NULL);
        curr_rtl_undo[rtl_undo_ix] = curr_rtl;
        rtl_locked_undo[rtl_undo_ix] = rtl_locked;
        base_rtl_undo[rtl_undo_ix] = base_rtl;
        rtl_undo_ix = (rtl_undo_ix - 1) & (maxundo - 1);
        rtl_undo_cnt--;
        NuMemMove(curr_set->rtls, rtl_undo + rtl_undo_ix * 128, sizeof(RTL) * 128);
        edcamSetPos(&curpos_undo[rtl_undo_ix]);
        pcpos = curpos_undo[rtl_undo_ix];
        curr_rtl = curr_rtl_undo[rtl_undo_ix];
        rtl_locked = rtl_locked_undo[rtl_undo_ix];
        base_rtl = base_rtl_undo[rtl_undo_ix];
        redo_item->disabled = 0;
        if (rtl_undo_cnt == 0) {
            undo_item->disabled = 1;
        }
        RefreshUI();
    }
}

// FUNCTION: BIONICLE 0x4f3a40
static void edrtlRedo(void) {
    if (maxundo != 0 && curr_set != NULL && rtl_undo_cnt < rtl_undo_maxcnt) {
        rtl_undo_ix = (rtl_undo_ix + 1) & (maxundo - 1);
        rtl_undo_cnt++;
        NuMemMove(curr_set->rtls, rtl_undo + rtl_undo_ix * 128, sizeof(RTL) * 128);
        edcamSetPos(&curpos_undo[rtl_undo_ix]);
        pcpos = curpos_undo[rtl_undo_ix];
        curr_rtl = curr_rtl_undo[rtl_undo_ix];
        rtl_locked = rtl_locked_undo[rtl_undo_ix];
        base_rtl = base_rtl_undo[rtl_undo_ix];
        undo_item->disabled = 0;
        if (rtl_undo_cnt == rtl_undo_maxcnt) {
            redo_item->disabled = 1;
        }
        RefreshUI();
    }
}

// FUNCTION: BIONICLE 0x4f3b40
static void cbUndoLight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtlUndo();
}

// FUNCTION: BIONICLE 0x4f3b50
static void cbRedoLight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtlRedo();
}

/* Builds every menu of the light and fog editors, once. */
// FUNCTION: BIONICLE 0x4f3b60
void InitUI(void) {
    EDUIATTR attr;
    // GLOBAL: BIONICLE 0x6c756c
    static int initialised;
    int n;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x800000ff;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80f0f0f0;
    if (!initialised) {
        NuQFntPushCoordinateSystem(NUQFNT_CSMODE_PS2);
        NuQFntSetScale(system_qfont, edrtl_text_scale, edrtl_text_scale);
        initialised = 1;
        CreateColourPicker();
        // STRING: BIONICLE 0x5db9d8
        associd_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Assoc ID");
        for (n = 0; n < 16; n++) {
            associd_items[n] = eduiMenuAddItem(
                associd_menu, eduiItemToggleCreate(n, &attr, 0, n + 1, cbAssocID, camdir_id_names[n]));
        }
        eduiMenuFitWidth(associd_menu, 5);
        // STRING: BIONICLE 0x5db9cc
        excludeid_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Exclude ID");
        for (n = 0; n < 16; n++) {
            excludeid_items[n] = eduiMenuAddItem(
                excludeid_menu, eduiItemToggleCreate(n, &attr, 0, n + 1, cbExcludeID, camdir_id_names[n]));
        }
        eduiMenuFitWidth(excludeid_menu, 5);
        // STRING: BIONICLE 0x5db9c4
        userid_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "User ID");
        for (n = 0; n < 16; n++) {
            userid_items[n] =
                eduiMenuAddItem(userid_menu, eduiItemCheckCreate(n, &attr, 0, 1, cbUserID, userid_names[n]));
        }
        // STRING: BIONICLE 0x5db9b8
        type_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Light Type");
        // STRING: BIONICLE 0x5d3164
        point_item = eduiMenuAddItem(type_menu, eduiItemCheckCreate(RTL_POINT, &attr, 0, 2, cbLightType, "Point"));
        jonflicker_item =
            // STRING: BIONICLE 0x5db9ac
            eduiMenuAddItem(type_menu, eduiItemCheckCreate(RTL_JONFLICKER, &attr, 0, 2, cbLightType, "Jon Flicker"));
        pointflicker_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db99c
            type_menu, eduiItemCheckCreate(RTL_POINTFLICKER, &attr, 0, 2, cbLightType, "Point Flicker"));
        pointblend_item =
            // STRING: BIONICLE 0x5db990
            eduiMenuAddItem(type_menu, eduiItemCheckCreate(RTL_POINTBLEND, &attr, 0, 2, cbLightType, "Point Blend"));
        ambient_item =
            // STRING: BIONICLE 0x5db988
            eduiMenuAddItem(type_menu, eduiItemCheckCreate(RTL_AMBIENT, &attr, 0, 2, cbLightType, "Ambient"));
        directional_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db97c
            type_menu, eduiItemCheckCreate(RTL_DIRECTIONAL, &attr, 0, 2, cbLightType, "Directional"));
        antilight_item =
            // STRING: BIONICLE 0x5db970
            eduiMenuAddItem(type_menu, eduiItemCheckCreate(RTL_ANTILIGHT, &attr, 0, 2, cbLightType, "Antilight"));
        // STRING: BIONICLE 0x5db968
        camdir_item = eduiMenuAddItem(type_menu, eduiItemCheckCreate(RTL_CAMDIR, &attr, 0, 2, cbLightType, "Camdir"));
        eduiMenuFitWidth(type_menu, 5);
        // STRING: BIONICLE 0x5db95c
        modifier_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Modifiers");
        for (n = 0; n < modifier_cnt; n++) {
            modifier_items[n] = eduiMenuAddItem(
                modifier_menu, eduiItemCheckCreate(n, &attr, 0, 2, cbModifierType, modifier_names[n]));
        }
        eduiMenuFitWidth(modifier_menu, 5);
        // STRING: BIONICLE 0x5db948
        modifier_adj_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Adjust Modifiers");
        for (n = 0; n < modifier_cnt; n++) {
            modifier_adj_items[n] = eduiMenuAddItem(
                modifier_adj_menu,
                eduiItemSliderCreate(n, &attr, 0, cbModifierAdjust, 0.0f, 1.0f, 1.0f, modifier_names[n]));
            eduiItemSliderSetGranularity(modifier_adj_items[n], 0.1f);
        }
        eduiMenuFitWidth(modifier_adj_menu, 5);
        // STRING: BIONICLE 0x5db930
        flicker_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Flicker Light Options");
        // STRING: BIONICLE 0x5db920
        eduiMenuAddItem(flicker_menu, eduiItemSelCreate(0, &attr, 0, 1, cbLowColour, "Low Colour..."));
        t_hi_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db914
            flicker_menu, eduiItemSliderCreate(0, &attr, 0, cbHighTime, 0.0f, 4.0f, 4.0f, "High Time"));
        rt_hi_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db900
            flicker_menu, eduiItemSliderCreate(0, &attr, 0, cbRHighTime, 0.0f, 4.0f, 4.0f, "Random High Time"));
        t_low_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db8f4
            flicker_menu, eduiItemSliderCreate(0, &attr, 0, cbLowTime, 0.0f, 4.0f, 4.0f, "Low Time"));
        rt_low_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db8e4
            flicker_menu, eduiItemSliderCreate(0, &attr, 0, cbRLowTime, 0.0f, 4.0f, 4.0f, "Random Low Time"));
        eduiMenuFitWidth(flicker_menu, 5);
        jonflicker_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Flicker Light Options");
        eduiMenuAddItem(jonflicker_menu, eduiItemSelCreate(0, &attr, 0, 1, cbLowColour, "Low Colour..."));
        jon_t_hi_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db8dc
            jonflicker_menu, eduiItemSliderCreate(0, &attr, 0, cbHighTime, 0.0f, 10.0f, 4.0f, "Step"));
        jon_rt_hi_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db8d0
            jonflicker_menu, eduiItemSliderCreate(0, &attr, 0, cbRHighTime, 0.0f, 10.0f, 4.0f, "Random Step"));
        jon_t_low_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db8c4
            jonflicker_menu, eduiItemSliderCreate(0, &attr, 0, cbLowTime, 0.0f, 4.0f, 4.0f, "Duration"));
        eduiMenuFitWidth(jonflicker_menu, 5);
        // STRING: BIONICLE 0x5db8b0
        prop_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelLightProperties, "Light Properties");
        eduiMenuAddItem(prop_menu,
                        // STRING: BIONICLE 0x5db8a8
                        eduiItemSelCreate((bh_uintptr_t)type_menu, &attr, 0, 1, cbTriggerSubMenu, "Type..."));
        colour_item =
            // STRING: BIONICLE 0x5db89c
            eduiMenuAddItem(prop_menu, eduiItemSelCreate(0, &attr, 0, 1, cbHighColour, "Colour..."));
        flicker_item = eduiMenuAddItem(
            prop_menu,
            // STRING: BIONICLE 0x5db880
            eduiItemSelCreate((bh_uintptr_t)flicker_menu, &attr, 0, 1, cbTriggerSubMenu, "Flicker Light Options..."));
        associd_item = eduiMenuAddItem(
            prop_menu,
            // STRING: BIONICLE 0x5db86c
            eduiItemSelCreate((bh_uintptr_t)associd_menu, &attr, 0, 1, cbTriggerSubMenu, "Associate ID(s)..."));
        eduiMenuAddItem(prop_menu, eduiItemSelCreate((bh_uintptr_t)excludeid_menu, &attr, 0, 1, cbTriggerSubMenu,
                                                     // STRING: BIONICLE 0x5db858
                                                     "Exclude ID(s)..."));
        eduiMenuAddItem(prop_menu,
                        // STRING: BIONICLE 0x5db84c
                        eduiItemSelCreate((bh_uintptr_t)userid_menu, &attr, 0, 1, cbTriggerSubMenu, "User ID..."));
        multiplier_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db840
            prop_menu, eduiItemSliderCreate(0, &attr, 0, cbMultiplier, 0.5f, 127.0f, 1.0f, "Multiplier"));
        eduiItemSliderSetGranularity(multiplier_item, 0.1f);
        // STRING: BIONICLE 0x5db838
        eduiItemSliderSetFmt(multiplier_item, "%.1f");
        groupid_item =
            // STRING: BIONICLE 0x5db82c
            eduiMenuAddItem(prop_menu, eduiItemSliderCreateInt(0, &attr, 0, cbGroupID, 0, 255, 0, "Group ID"));
        modifierid_item = eduiMenuAddItem(
            prop_menu,
            // STRING: BIONICLE 0x5db820
            eduiItemSelCreate((bh_uintptr_t)modifier_menu, &attr, 0, 1, cbTriggerSubMenu, "Modifier..."));
        castshadow_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db814
            prop_menu, eduiItemToggleCreate(0, &attr, 0, 2, cbToggleCastShadow, "Cast Shadow"));
        hasspecular_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db804
            prop_menu, eduiItemToggleCreate(0, &attr, 0, 3, cbToggleHasSpecular, "Has Specular"));
        eduiMenuFitWidth(prop_menu, 5);
        // STRING: BIONICLE 0x5db7f8
        hide_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Hide Lights");
        hide_point_item =
            eduiMenuAddItem(hide_menu, eduiItemToggleCreate(RTL_POINT, &attr, 0, 1, cbHideType, "Point"));
        hide_pointflicker_item = eduiMenuAddItem(
            hide_menu, eduiItemToggleCreate(RTL_POINTFLICKER, &attr, 0, 2, cbHideType, "Point Flicker"));
        hide_pointblend_item = eduiMenuAddItem(
            hide_menu, eduiItemToggleCreate(RTL_POINTBLEND, &attr, 0, 2, cbHideType, "Point Blend"));
        hide_ambient_item =
            eduiMenuAddItem(hide_menu, eduiItemToggleCreate(RTL_AMBIENT, &attr, 0, 3, cbHideType, "Ambient"));
        hide_directional_item = eduiMenuAddItem(
            hide_menu, eduiItemToggleCreate(RTL_DIRECTIONAL, &attr, 0, 4, cbHideType, "Directional"));
        hide_antilight_item =
            eduiMenuAddItem(hide_menu, eduiItemToggleCreate(RTL_ANTILIGHT, &attr, 0, 4, cbHideType, "Antilight"));
        hide_camdir_item =
            eduiMenuAddItem(hide_menu, eduiItemToggleCreate(RTL_CAMDIR, &attr, 0, 4, cbHideType, "Camdir"));
        eduiMenuFitWidth(hide_menu, 5);
        // STRING: BIONICLE 0x5db7e8
        delete_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelDeleteMenu, "Delete Light?");
        // STRING: BIONICLE 0x5db7e4
        eduiMenuAddItem(delete_menu, eduiItemSelCreate(0, &attr, 0, 1, cbDeleteYes, "Yes"));
        // STRING: BIONICLE 0x5cf88c
        eduiMenuAddItem(delete_menu, eduiItemSelCreate(0, &attr, 0, 1, cbDeleteNo, "No"));
        eduiMenuFitWidth(delete_menu, 5);
        global_confirm_menu =
            // STRING: BIONICLE 0x5db7cc
            eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelDeleteMenu, "Global Change Applied");
        eduiMenuAddItem(global_confirm_menu,
                        // STRING: BIONICLE 0x5db7c4
                        eduiItemSelCreate(0, &attr, 0, 1, (eduicb *)cbCancelSubMenu, "Okay"));
        eduiMenuFitWidth(global_confirm_menu, 5);
        // STRING: BIONICLE 0x5db7b0
        global_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Global Adjustments");
        global_scale_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db7a0
            global_menu, eduiItemSliderCreate(0, &attr, 0, NULL, 2.0f, 8.0f, 2.0f, "Scale Amount"));
        eduiItemSliderSetGranularity(global_scale_item, 1.0f);
        // STRING: BIONICLE 0x5db798
        eduiItemSliderSetFmt(global_scale_item, "%.0f");
        eduiMenuAddItem(global_menu,
                        // STRING: BIONICLE 0x5db77c
                        eduiItemSelCreate(0, &attr, 0, 1, cbScaleAllMultipliersUp, "Scale All Multipliers Up"));
        eduiMenuAddItem(global_menu,
                        // STRING: BIONICLE 0x5db760
                        eduiItemSelCreate(0, &attr, 0, 1, cbScaleAllMultipliersDown, "Scale All Multipliers Down"));
        eduiMenuFitWidth(global_menu, 5);
        // STRING: BIONICLE 0x5db750
        load_confirm_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Load lights?");
        eduiMenuAddItem(load_confirm_menu, eduiItemSelCreate(0, &attr, 0, 1, cbLoad, "Yes"));
        eduiMenuAddItem(load_confirm_menu, eduiItemSelCreate(0, &attr, 0, 1, (eduicb *)cbCancelSubMenu, "No"));
        eduiMenuFitWidth(delete_menu, 5);
        // STRING: BIONICLE 0x5db738
        main_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelMenu, "Light Editor Options");
        prop_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db724
            main_menu, eduiItemSelCreate((bh_uintptr_t)prop_menu, &attr, 0, 1, cbLightProperties, "Light Properties..."));
        copy_item = eduiMenuAddItem(main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbCopyLight, "Copy"));
        // STRING: BIONICLE 0x5db710
        paste_item = eduiMenuAddItem(main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbPasteLight, "Paste New"));
        pasteinto_item =
            // STRING: BIONICLE 0x5db704
            eduiMenuAddItem(main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbPasteIntoLight, "Paste Into"));
        copytogroup_item =
            // STRING: BIONICLE 0x5db6f4
            eduiMenuAddItem(main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbCopyToGroup, "Copy To Group"));
        // STRING: BIONICLE 0x5db6ec
        undo_item = eduiMenuAddItem(main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbUndoLight, "Undo"));
        // STRING: BIONICLE 0x5db6e4
        redo_item = eduiMenuAddItem(main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbRedoLight, "Redo"));
        undo_item->disabled = 1;
        redo_item->disabled = 1;
        // STRING: BIONICLE 0x5db6d8
        eduiMenuAddItem(main_menu, eduiItemToggleCreate(0, &attr, 0, 2, cbNoZBuffer, "No Z Buffer"));
        // STRING: BIONICLE 0x5db6c4
        eduiMenuAddItem(main_menu, eduiItemToggleCreate(0, &attr, 0, 3, cbNearClipAtCursor, "Near Clip At Cursor"));
        eduiMenuAddItem(main_menu,
                        eduiItemSelCreate((bh_uintptr_t)modifier_adj_menu, &attr, 0, 1, cbTriggerSubMenu,
                                          // STRING: BIONICLE 0x5db6b0
                                          "Adjust Modifiers..."));
        eduiMenuAddItem(main_menu,
                        // STRING: BIONICLE 0x5db6a0
                        eduiItemSelCreate((bh_uintptr_t)hide_menu, &attr, 0, 1, cbTriggerSubMenu, "Hide Lights..."));
        eduiMenuAddItem(main_menu, eduiItemSelCreate((bh_uintptr_t)global_menu, &attr, 0, 1, cbTriggerSubMenu,
                                                     // STRING: BIONICLE 0x5db688
                                                     "Global Adjustments..."));
        // STRING: BIONICLE 0x5db678
        eduiMenuAddItem(main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbSave, "Save Lights/Fog"));
        eduiMenuAddItem(main_menu, eduiItemSelCreate((bh_uintptr_t)load_confirm_menu, &attr, 0, 1, cbTriggerSubMenu,
                                                     // STRING: BIONICLE 0x5db668
                                                     "Load Lights/Fog"));
        // STRING: BIONICLE 0x5db658
        eduiMenuAddItem(main_menu, eduiItemCheckCreate(1, &attr, 1, 4, cbSetControls, "Ralph Controls"));
        // STRING: BIONICLE 0x5db648
        eduiMenuAddItem(main_menu, eduiItemCheckCreate(0, &attr, 0, 4, cbSetControls, "Steve Controls"));
        eduiMenuFitWidth(main_menu, 5);
        // STRING: BIONICLE 0x5db638
        fog_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelSubMenu, "Fog Settings");
        // STRING: BIONICLE 0x5db628
        fogcol_item = eduiMenuAddItem(fog_menu, eduiItemSelCreate(0, &attr, 0, 1, cbFogColour, "Fog Colour..."));
        fogalpha_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db614
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogAlpha, 0.0f, 128.0f, 1.0f, "Fog Density (alpha)"));
        fogdensity_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db600
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogDensity, 0.0f, 4.0f, 1.0f, "Fog Density (new)"));
        ((EDUIITEM_SLIDER *)fogdensity_item)->granularity = 0.00002f;
        fogstart_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db5f0
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogStart, 0.0f, 2000.0f, 4.0f, "Fog Start (PS2)"));
        fogend_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db5e0
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogEnd, 0.0f, 2000.0f, 4.0f, "Fog End (PS2)"));
        fogstartpsp_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db5d0
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogStartPSP, 0.0f, 2000.0f, 4.0f, "Fog Start (PSP)"));
        fogendpsp_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db5c0
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogEndPSP, 0.0f, 2000.0f, 4.0f, "Fog End (PSP)"));
        ((EDUIITEM_SLIDER *)fogstart_item)->granularity = 0.125f;
        ((EDUIITEM_SLIDER *)fogend_item)->granularity = 10.0f;
        ((EDUIITEM_SLIDER *)fogstartpsp_item)->granularity = 0.125f;
        ((EDUIITEM_SLIDER *)fogendpsp_item)->granularity = 10.0f;
        // STRING: BIONICLE 0x5db5b0
        hazecol_item = eduiMenuAddItem(fog_menu, eduiItemSelCreate(0, &attr, 0, 1, cbHazeColour, "Haze Colour..."));
        hazedensity_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db5a0
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbHazeDensity, 0.0f, 128.0f, 1.0f, "Haze Density"));
        blurdensity_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db590
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbBlurDensity, 0.0f, 1.0f, 1.0f, "Blur Density"));
        fogadjrng_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db57c
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogAdjRng, 0.0f, 2000.0f, 1000.0f, "Fog Distance Range"));
        fogadjnear_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db564
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogAdjNear, 0.001f, 2000.0f, 0.1f, "Near Clip (editor only)"));
        fogadjfar_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db54c
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbFogAdjFar, 0.001f, 5000.0f, 1000.0f, "Far Clip (editor only)"));
        dof_fstop_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db53c
            fog_menu, eduiItemSliderCreate(0, &attr, 0, cbDOFFStop, 1.0f, 21.0f, 1.0f, "DOF - F-Stop"));
        ((EDUIITEM_SLIDER *)dof_fstop_item)->granularity = 0.1f;
        eduiMenuFitWidth(fog_menu, 5);
        // STRING: BIONICLE 0x5db528
        fog_main_menu = eduiMenuCreate(100, 70, 180, 300, NULL, cbCancelMenu, "Fog Editor Options");
        fog_item = eduiMenuAddItem(
            // STRING: BIONICLE 0x5db518
            fog_main_menu, eduiItemSelCreate((bh_uintptr_t)fog_menu, &attr, 0, 1, cbTriggerSubMenu, "Fog Settings..."));
        fog_copy_item = eduiMenuAddItem(fog_main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbCopyFog, "Copy"));
        fog_paste_item = eduiMenuAddItem(fog_main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbPasteFog, "Paste New"));
        fog_pasteinto_item =
            eduiMenuAddItem(fog_main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbPasteIntoFog, "Paste Into"));
        eduiMenuAddItem(fog_main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbSave, "Save Lights/Fog"));
        eduiMenuAddItem(fog_main_menu, eduiItemSelCreate(0, &attr, 0, 1, cbLoad, "Load Lights/Fog"));
        eduiMenuAddItem(fog_main_menu, eduiItemCheckCreate(1, &attr, 1, 4, cbSetControls, "Ralph Controls"));
        eduiMenuAddItem(fog_main_menu, eduiItemCheckCreate(0, &attr, 0, 4, cbSetControls, "Steve Controls"));
        eduiMenuFitWidth(fog_main_menu, 5);
        NuQFntPopCoordinateSystem();
    }
}

/* edtools/edfile.c, the editor's save paths and the engine's near and far clip. */
extern EDUIATTR edgrey;
extern char edbits_level_save_directory[256];
extern char edbits_level_save_name[256];
extern char edbits_level_save_extension[256];
void *rtlGetEnvSet(void);

/* Writes a burnout set to a file; returns whether it was written. */
// FUNCTION: BIONICLE 0x4efb90
int edrtlBurnoutSave(char *file, BURNSET *set) {
    int numburns;
    int i;

    numburns = 0;
    if (set != NULL) {
        for (i = 0; i < 32; i++) {
            if (set->burn[i].active) {
                numburns++;
            }
        }
        EdFileSetMedia(1);
        if (EdFileOpen(file, NUFILE_WRITE)) {
            EdFileWriteInt(4);
            EdFileWriteInt(numburns);
            EdFileWriteFloat(set->DefaultThreshold);
            EdFileWriteFloat(set->DefaultIntensity);
            EdFileWriteFloat(set->DefaultFlare);
            EdFileWriteFloat(set->NormalRate);
            EdFileWriteFloat(set->OvershootRate);
            EdFileWriteFloat(set->OvershootCutin);
            EdFileWriteFloat(set->OvershootAmount);
            EdFileWriteFloat(set->OverbrightCap);
            EdFileWriteFloat(set->OverdarkCap);
            for (i = 0; i < 32; i++) {
                if (set->burn[i].active) {
                    EdFileWrite(&set->burn[i].pos, sizeof(NUVEC));
                    EdFileWriteFloat(set->burn[i].threshold);
                    EdFileWriteFloat(set->burn[i].intensity);
                    EdFileWriteFloat(set->burn[i].flare);
                    EdFileWriteFloat(set->burn[i].radius);
                    EdFileWriteFloat(set->burn[i].falloff);
                }
            }
            EdFileClose();
            return 1;
        }
    }
    return 0;
}

/* Adds a burn at pos with the set's defaults; returns its index, or -1 if full. */
// FUNCTION: BIONICLE 0x4efcb0
int edrtlAddBurnout(NUVEC *pos) {
    int ix;

    ix = 0;
    if (edrtl_edit_burnset->burns_used < 32) {
        while (edrtl_edit_burnset->burn[ix].active) {
            ix++;
        }
        edrtl_edit_burnset->burn[ix].active = 1;
        edrtl_edit_burnset->burn[ix].pos = *pos;
        edrtl_edit_burnset->burn[ix].radius = edrtl_edit_burnset->burn_radius;
        edrtl_edit_burnset->burn[ix].falloff = edrtl_edit_burnset->burn_falloff;
        edrtl_edit_burnset->burn[ix].threshold = edrtl_edit_burnset->DefaultThreshold;
        edrtl_edit_burnset->burn[ix].intensity = edrtl_edit_burnset->DefaultIntensity;
        edrtl_edit_burnset->burn[ix].flare = edrtl_edit_burnset->DefaultFlare;
        edrtl_edit_burnset->burns_used++;
        return ix;
    }
    return -1;
}

/* Clears a burnout set's burns. The PS2 has this out of line (0x2daa00, before edrtlRemoveBurnout); the PC
 * has no copy and expands it in edrtlBurnoutFileLoad (0x4f52cb), where the PS2's entry lists its `set` and
 * `i` as locals. */
__inline void edrtlResetBurnset(BURNSET *set) {
    int i;

    if (set != NULL) {
        for (i = 0; i < 32; i++) {
            set->burn[i].active = 0;
        }
        set->burns_used = 0;
        set->nearest_burn = -1;
    }
}

// FUNCTION: BIONICLE 0x4efd70
void edrtlRemoveBurnout(int ix) {
    if (edrtl_edit_burnset->burn[ix].active) {
        edrtl_edit_burnset->burn[ix].active = 0;
        edrtl_edit_burnset->burns_used--;
        edrtl_edit_burnset->nearest_burn = -1;
    }
}

// FUNCTION: BIONICLE 0x4efdb0
void edrtlPlaceBurnout(int ix, NUVEC *pos) {
    if (edrtl_edit_burnset->burn[ix].active) {
        edrtl_edit_burnset->burn[ix].pos = *pos;
    }
}

// FUNCTION: BIONICLE 0x4efde0
static void edrtlSetBurnoutThreshold(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->DefaultThreshold = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4efdf0
static void edrtlSetBurnoutIntensity(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->DefaultIntensity = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4efe10
static void edrtlSetBurnoutFlare(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->DefaultFlare = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4efe30
static void edrtlCancelBurnDefaultsMenu(EDUIMENU *menu, EDUIMENU *parent) {
    if (edrtl_burn_defaults_menu != NULL) {
        eduiMenuDestroy(edrtl_burn_defaults_menu);
        edrtl_burn_defaults_menu = NULL;
    }
}

/* The burnout set's default threshold, intensity and flare. */
// FUNCTION: BIONICLE 0x4efe50
void edrtlBurnDefaultsMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_burn_defaults_menu =
        // STRING: BIONICLE 0x5db120
        eduiMenuCreate(70, 70, 220, 300, ed_fnt, edrtlCancelBurnDefaultsMenu, "Level Defaults");
    if (edrtl_burn_defaults_menu != NULL) {
        eduiMenuAddItem(edrtl_burn_defaults_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutThreshold, 0.0f, 2.0f,
                                             // STRING: BIONICLE 0x5db114
                                             edrtl_edit_burnset->DefaultThreshold, "Threshold"));
        eduiMenuAddItem(edrtl_burn_defaults_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutIntensity, 0.0f, 2.0f,
                                             // STRING: BIONICLE 0x5db108
                                             edrtl_edit_burnset->DefaultIntensity, "Intensity"));
        eduiMenuAddItem(edrtl_burn_defaults_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutFlare, 0.0f, 2.0f,
                                             // STRING: BIONICLE 0x5db100
                                             edrtl_edit_burnset->DefaultFlare, "Flare"));
        eduiMenuAttach(menu, edrtl_burn_defaults_menu);
        edrtl_burn_defaults_menu->x = menu->x + 10;
        edrtl_burn_defaults_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x4eff60
static void edrtlSetBurnoutNormalRate(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->NormalRate = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4eff80
static void edrtlSetBurnoutOvershootRate(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->OvershootRate = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4effa0
static void edrtlSetBurnoutOvershootCutin(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->OvershootCutin = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4effc0
static void edrtlSetBurnoutOvershootAmount(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->OvershootAmount = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4effe0
static void edrtlSetBurnoutOverbrightCap(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->OverbrightCap = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f0000
static void edrtlSetBurnoutOverdarkCap(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->OverdarkCap = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f0020
static void edrtlCancelBurnTransitionsMenu(EDUIMENU *menu, EDUIMENU *parent) {
    if (edrtl_burn_transitions_menu != NULL) {
        eduiMenuDestroy(edrtl_burn_transitions_menu);
        edrtl_burn_transitions_menu = NULL;
    }
}

/* How fast the burnout reacts, and its overshoot. */
// FUNCTION: BIONICLE 0x4f0040
void edrtlBurnTransitionsMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_burn_transitions_menu =
        // STRING: BIONICLE 0x5db1b8
        eduiMenuCreate(70, 70, 250, 300, ed_fnt, edrtlCancelBurnTransitionsMenu, "Transitions");
    if (edrtl_burn_transitions_menu != NULL) {
        eduiMenuAddItem(edrtl_burn_transitions_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutNormalRate, 0.01f, 4.99f,
                                             // STRING: BIONICLE 0x5db1ac
                                             edrtl_edit_burnset->NormalRate, "Normal Rate"));
        eduiMenuAddItem(edrtl_burn_transitions_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutOvershootRate, 0.01f, 4.99f,
                                             // STRING: BIONICLE 0x5db19c
                                             edrtl_edit_burnset->OvershootRate, "Overshoot Rate"));
        eduiMenuAddItem(edrtl_burn_transitions_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutOvershootCutin, 0.0f, 2.0f,
                                             // STRING: BIONICLE 0x5db18c
                                             edrtl_edit_burnset->OvershootCutin, "Overshoot Cutin"));
        eduiMenuAddItem(edrtl_burn_transitions_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutOvershootAmount, 0.0f, 2.0f,
                                             // STRING: BIONICLE 0x5db178
                                             edrtl_edit_burnset->OvershootAmount, "Overshoot Amount"));
        eduiMenuAddItem(edrtl_burn_transitions_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutOverbrightCap, 0.0f, 2.0f,
                                             edrtl_edit_burnset->OverbrightCap,
                                             // STRING: BIONICLE 0x5db154
                                             "edrtl_edit_burnset->Overbright Cap"));
        eduiMenuAddItem(edrtl_burn_transitions_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnoutOverdarkCap, 0.0f, 2.0f,
                                             // STRING: BIONICLE 0x5db130
                                             edrtl_edit_burnset->OverdarkCap, "edrtl_edit_burnset->Overdark Cap"));
        eduiMenuAttach(menu, edrtl_burn_transitions_menu);
        edrtl_burn_transitions_menu->x = menu->x + 10;
        edrtl_burn_transitions_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x4f0200
static void edrtlSetBurnRadius(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->burn_radius = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f0220
static void edrtlSetBurnFalloff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->burn_falloff = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f0240
static void edrtlCancelBurnRadiusMenu(EDUIMENU *menu, EDUIMENU *parent) {
    if (edrtl_burn_radius_menu != NULL) {
        eduiMenuDestroy(edrtl_burn_radius_menu);
        edrtl_burn_radius_menu = NULL;
    }
}

/* The radius and falloff new burns get. */
// FUNCTION: BIONICLE 0x4f0260
void edrtlBurnRadiusMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    // STRING: BIONICLE 0x5db1d4
    edrtl_burn_radius_menu = eduiMenuCreate(70, 70, 220, 300, ed_fnt, edrtlCancelBurnRadiusMenu, "Radius Defaults");
    if (edrtl_burn_radius_menu != NULL) {
        eduiMenuAddItem(edrtl_burn_radius_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnRadius, 0.2f, 19.8f,
                                             // STRING: BIONICLE 0x5db1cc
                                             edrtl_edit_burnset->burn_radius, "Radius"));
        eduiMenuAddItem(edrtl_burn_radius_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnFalloff, 0.0f, 10.0f,
                                             // STRING: BIONICLE 0x5db1c4
                                             edrtl_edit_burnset->burn_falloff, "Falloff"));
        eduiMenuAttach(menu, edrtl_burn_radius_menu);
        edrtl_burn_radius_menu->x = menu->x + 10;
        edrtl_burn_radius_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x4f0340
static void edrtlSetBurnsetThreshold(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].threshold = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f0360
static void edrtlSetBurnsetIntensity(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].intensity = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f0380
static void edrtlSetBurnsetFlare(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].flare = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f03a0
static void edrtlSetBurnsetRadius(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].radius = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f03c0
static void edrtlSetBurnsetFalloff(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].falloff = ((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x4f03e0
static void edrtlCancelBurnSetMenu(EDUIMENU *menu, EDUIMENU *parent) {
    if (edrtl_burn_set_menu != NULL) {
        eduiMenuDestroy(edrtl_burn_set_menu);
        edrtl_burn_set_menu = NULL;
    }
}

/* The properties of the nearest burn. */
// FUNCTION: BIONICLE 0x4f0400
void edrtlBurnSetMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    // STRING: BIONICLE 0x5db1e4
    edrtl_burn_set_menu = eduiMenuCreate(70, 70, 220, 300, ed_fnt, edrtlCancelBurnSetMenu, "Burnset Properties");
    if (edrtl_burn_set_menu != NULL) {
        eduiMenuAddItem(edrtl_burn_set_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnsetThreshold, 0.0f, 2.0f,
                                             edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].threshold,
                                             "Threshold"));
        eduiMenuAddItem(edrtl_burn_set_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnsetIntensity, 0.0f, 2.0f,
                                             edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].intensity,
                                             "Intensity"));
        eduiMenuAddItem(edrtl_burn_set_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnsetFlare, 0.0f, 2.0f,
                                             edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].flare,
                                             "Flare"));
        eduiMenuAddItem(edrtl_burn_set_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnsetRadius, 0.2f, 19.8f,
                                             edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].radius,
                                             "Radius"));
        eduiMenuAddItem(edrtl_burn_set_menu,
                        eduiItemSliderCreate(0, &edblack, 0, edrtlSetBurnsetFalloff, 0.0f, 10.0f,
                                             edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].falloff,
                                             "Falloff"));
        eduiMenuAttach(menu, edrtl_burn_set_menu);
        edrtl_burn_set_menu->x = menu->x + 10;
        edrtl_burn_set_menu->y = menu->y + 40;
    }
}

/* Saves the burnout set under the editor's save path and says whether that worked. */
// FUNCTION: BIONICLE 0x4f05b0
void edrtlBurnoutFileSave(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char fullname[256];
    char level_save_directory[256];
    char level_save_name[256];
    char level_save_extension[256];

    if (edbits_level_save_directory[0] == '\0') {
        sprintf(level_save_directory, ".");
    } else {
        strcpy(level_save_directory, edbits_level_save_directory);
    }
    if (edbits_level_save_name[0] == '\0') {
        // STRING: BIONICLE 0x5db224
        sprintf(level_save_name, "burnout");
    } else {
        strcpy(level_save_name, edbits_level_save_name);
    }
    if (edbits_level_save_extension[0] == '\0') {
        // STRING: BIONICLE 0x5db220
        sprintf(level_save_extension, "bur");
    } else {
        strcpy(level_save_extension, edbits_level_save_extension);
    }
    sprintf(fullname, "%s\\%s.%s", level_save_directory, level_save_name, level_save_extension);
    if (edrtlBurnoutSave(fullname, edrtl_edit_burnset)) {
        eduiCreateMessageMenu(menu, "Saved OK", 1);
    } else {
        eduiCreateMessageMenu(menu, "File Save Error", 0);
    }
}

// FUNCTION: BIONICLE 0x4f06e0
static void edrtlCancelBurnMainMenu(EDUIMENU *menu, EDUIMENU *parent) {
    edrtl_active_menu = NULL;
    if (edrtl_burn_main_menu != NULL) {
        eduiMenuDestroy(edrtl_burn_main_menu);
        edrtl_burn_main_menu = NULL;
    }
}

/* Moves the nearest-burn marker onto the closest burn that is not already it, or
 * keeps it if the position hasn't changed. */
// FUNCTION: BIONICLE 0x4f2030
void edrtlDetermineNearestBurn(float ndist, BURNSET *set) {
    NUVEC v;
    float d;
    int n;

    if (set->nearest_burn == -1
        || (NuVecSub(&v, &pcpos, &set->burn[set->nearest_burn].pos), d = v.x * v.x + v.y * v.y + v.z * v.z, d != 0.0f)) {
        set->nearest_burn = -1;
        for (n = 0; n < 32; n++) {
            if (set->burn[n].active) {
                NuVecSub(&v, &pcpos, &set->burn[n].pos);
                d = v.x * v.x + v.y * v.y + v.z * v.z;
                if (ndist < 0.0f || d < ndist) {
                    set->nearest_burn = n;
                    ndist = d;
                }
            }
        }
    }
}

/* Reads a burnout set from a file (versions up to 4), adding its burns to the set. */
// FUNCTION: BIONICLE 0x4f5010
int edrtlBurnoutLoadSet(char *file, BURNSET *set) {
    int i;
    int version;
    int numburns;
    int ix;

    if (set != NULL) {
        EdFileSetMedia(1);
        if (EdFileOpen(file, NUFILE_READ)) {
            version = EdFileReadInt();
            if (version > 4) {
                EdFileClose();
                return 0;
            }
            numburns = EdFileReadInt();
            set->DefaultThreshold = EdFileReadFloat();
            set->DefaultIntensity = EdFileReadFloat();
            set->DefaultFlare = EdFileReadFloat();
            if (version >= 2) {
                set->NormalRate = EdFileReadFloat();
                set->OvershootRate = EdFileReadFloat();
                set->OvershootCutin = EdFileReadFloat();
                set->OvershootAmount = EdFileReadFloat();
                if (version == 2) {
                    set->OvershootAmount -= 1.0f;
                }
                set->OverbrightCap = EdFileReadFloat();
                set->OverdarkCap = EdFileReadFloat();
            } else {
                set->NormalRate = 1.0f;
                set->OvershootRate = 4.0f;
                set->OvershootCutin = 0.2f;
                set->OvershootAmount = 0.5f;
                set->OverbrightCap = 1.9f;
                set->OverdarkCap = 0.0f;
            }
            if (set->burns_used + numburns > 32) {
                numburns = 32 - set->burns_used;
            }
            ix = 0;
            for (i = 0; i < numburns; i++) {
                while (set->burn[ix].active) {
                    if (ix >= 32) {
                        break;
                    }
                    ix++;
                }
                if (ix < 32) {
                    set->burn[ix].active = 1;
                    EdFileRead(&set->burn[ix].pos, sizeof(NUVEC));
                    set->burn[ix].threshold = EdFileReadFloat();
                    set->burn[ix].intensity = EdFileReadFloat();
                    set->burn[ix].flare = EdFileReadFloat();
                    set->burn[ix].radius = EdFileReadFloat();
                    set->burn[ix].falloff = EdFileReadFloat();
                    set->burns_used++;
                }
            }
            EdFileClose();
            set->nearest_burn = -1;
            edrtlDetermineNearestBurn(1.0f, set);
            set->FirstFrame = 1;
            return 1;
        }
    }
    return 0;
}

/* Allocates a burnout set at ptr and loads it from a file. */
// FUNCTION: BIONICLE 0x4f51b0
BURNSET *edrtlBurnoutLoad(char *file, VARIPTR *ptr, VARIPTR end) {
    BURNSET *set;

    ptr->intaddr = (ptr->intaddr + 3) & ~3;
    set = (BURNSET *)ptr->voidptr;
    edrtlInitBurnset(set);
    set->dataloaded = edrtlBurnoutLoadSet(file, set);
    edrtl_edit_burnset = set;
    ptr->intaddr += sizeof(BURNSET);
    return set;
}

/* The editor's drawing functions (the info screens are not decompiled yet; stubs). */
void edrtlDrawRTLInfo(void);
void RndrOSphere(NUVEC *pos, float r, unsigned int col, int segs, NUMTL *mtl);
void RndrOSquare(NUVEC *pos, float r, unsigned int col, NUMTL *mtl);
void edmainExtCamera(NUCAMERA *cam);

/* The stded rendering helpers use these numbers of segments; the materials the editor draws
 * its lights with (the zoff one is used when "No Z Buffer" is set). */
// GLOBAL: BIONICLE 0x608e54
static int numsegs = 16;

// GLOBAL: BIONICLE 0x608e50
static float cursor_size = 1.0f;

// GLOBAL: BIONICLE 0x608e4c
static float lockflash_rate = 0.7f;

// GLOBAL: BIONICLE 0x6c7580
static float lockflash;

// GLOBAL: BIONICLE 0x608e58
static int help_line = 190;

// GLOBAL: BIONICLE 0x6c71b0
static NUMTL *mtls[3];

/* Whether the light editor lists the first ten lights' ids and links on screen. */
// GLOBAL: BIONICLE 0x6c7584
static int rtl_debug;

// GLOBAL: BIONICLE 0x6c7548
static NUCAMERA *usr_cam;

// GLOBAL: BIONICLE 0x6c754c
static int rtl_near_clip_at_cursor;

// GLOBAL: BIONICLE 0x6c7550
static int ed_just_entered;

// GLOBAL: BIONICLE 0x6c7554
static int menu_cancelled;

// GLOBAL: BIONICLE 0x6c7570
int RTL_EditorActive;

// GLOBAL: BIONICLE 0x6c7574
static int helpmode;

// GLOBAL: BIONICLE 0x6c7518
static int edrtl_mode;

// GLOBAL: BIONICLE 0x6c751c
static int fogmode;

// GLOBAL: BIONICLE 0x6c7524
int fog_editor_active;

// GLOBAL: BIONICLE 0x6c721c
static int peay;

// GLOBAL: BIONICLE 0x6c707c
static int peax;

// GLOBAL: BIONICLE 0x608e48
static int dragundo = 1;

/* Returns the light nearest pos (within its radius unless nobound), among the lights
 * being shown. */
// FUNCTION: BIONICLE 0x4f0820
static RTL *FindNearestRTL(NUVEC *pos, int nobound) {
    int n;
    float neard;
    int nearix;
    float d;

    nearix = -1;
    neard = FLT_MAX;
    if (base_rtl != NULL) {
        n = base_rtl->next_id;
        if (n == -1) {
            return NULL;
        }
        do {
            d = ((curr_set->rtls[n].pos.x - pos->x) * (curr_set->rtls[n].pos.x - pos->x)
                     + (curr_set->rtls[n].pos.y - pos->y) * (curr_set->rtls[n].pos.y - pos->y))
                    + (curr_set->rtls[n].pos.z - pos->z) * (curr_set->rtls[n].pos.z - pos->z);
            if ((nobound != 0 || d < curr_set->rtls[n].fr * curr_set->rtls[n].fr) && d < neard) {
                neard = d;
                nearix = n;
            }
            n = curr_set->rtls[n].next_id;
        } while (n != -1);
    } else {
        for (n = 0; n < 128; n++) {
            if (hide_types[curr_set->rtls[n].type] == 0 && curr_set->rtls[n].prev_id == -1) {
                d = ((curr_set->rtls[n].pos.x - pos->x) * (curr_set->rtls[n].pos.x - pos->x)
                         + (curr_set->rtls[n].pos.y - pos->y) * (curr_set->rtls[n].pos.y - pos->y))
                        + (curr_set->rtls[n].pos.z - pos->z) * (curr_set->rtls[n].pos.z - pos->z);
                if ((nobound != 0 || d < curr_set->rtls[n].fr * curr_set->rtls[n].fr) && d < neard) {
                    neard = d;
                    nearix = n;
                }
            }
        }
    }
    if (nearix != -1) {
        return &curr_set->rtls[nearix];
    }
    return NULL;
}

/* Selects the next light (or, in a chain, the next link). */
// FUNCTION: BIONICLE 0x4f0e20
static void SelectNextRTL(void) {
    RTL *next;
    int cnt;

    if (base_rtl != NULL) {
        if (curr_rtl->next_id != -1) {
            curr_rtl = &curr_set->rtls[curr_rtl->next_id];
            return;
        }
        next = curr_rtl;
        if (next->prev_id != -1) {
            do {
                curr_rtl = next;
                next = &curr_set->rtls[next->prev_id];
            } while (next->prev_id != -1);
        }
    } else {
        for (cnt = 0; cnt < 128; cnt++) {
            curr_rtl++;
            if (curr_rtl >= &curr_set->rtls[128]) {
                curr_rtl = curr_set->rtls;
            }
            if (curr_rtl->type != 0 && curr_rtl->prev_id == -1) {
                break;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4f0f10
static void SelectPrevRTL(void) {
    RTL *next;
    int cnt;
    char ix;

    if (base_rtl != NULL) {
        next = &curr_set->rtls[curr_rtl->prev_id];
        if (next->prev_id == -1) {
            ix = curr_rtl->next_id;
            if (ix == -1) {
                return;
            }
            do {
                curr_rtl = &curr_set->rtls[ix];
                ix = curr_rtl->next_id;
            } while (ix != -1);
            return;
        }
    } else {
        next = curr_rtl;
        for (cnt = 0; cnt < 128; cnt++) {
            next = next - 1;
            if (next < curr_set->rtls) {
                next = &curr_set->rtls[127];
            }
            if (next->type != 0 && next->prev_id == -1) {
                break;
            }
        }
    }
    curr_rtl = next;
}

/* The light editor's per-frame input: moving the cursor, placing, dragging, deleting and
 * selecting lights. Returns 1 to leave the editor. */
// FUNCTION: BIONICLE 0x4f1000
static int edrtlProcRTL(float frametime, NUPAD *ctlpad) {
    // GLOBAL: BIONICLE 0x6c7058
    static NUVEC dragstart;
    // GLOBAL: BIONICLE 0x6c733c
    static NUVEC dragoff;
    // GLOBAL: BIONICLE 0x6c7044
    static RTL *drag_rtl;
    // GLOBAL: BIONICLE 0x6c7578
    static int dragging;
    short olday;
    short oldax;
    float camscale;
    float result;
    NUVEC oldpos;
    RTL tmp_rtl;
    int n;

    helpmode = 0;
    if (delete_menu_active != 0) {
        eduiMenuProcess(delete_menu, frametime, ctlpad);
        return 0;
    }
    if (rtled_menu_active) {
        eduiMenuProcess(main_menu, frametime, ctlpad);
        if (rtled_menu_active == 0) {
            menu_cancelled = 1;
            dragging = 0;
            return 0;
        }
    } else {
        if (ctlpad->paddata_db & ctl[ctl_ix][4]) {
            rtled_menu_active = 1;
            RefreshUI();
            return 0;
        }
        if (ctlpad->paddata & ctl[ctl_ix][5]) {
            helpmode = 5;
            edcamGetPosAng(&pcpos, &peax, &peay);
            if (curr_rtl != NULL) {
                edcamSetPos(&curr_rtl->pos);
                if (ctlpad->paddata_db & ctl[ctl_ix][7]) {
                    SelectNextRTL();
                } else if (ctl[ctl_ix][6] & ctlpad->paddata_db) {
                    SelectPrevRTL();
                }
            } else {
                curr_rtl = FindNearestRTL(&pcpos, 1);
            }
            if (rtl_locked != NULL) {
                rtl_locked = curr_rtl;
                return 0;
            }
        } else {
            edcamGetPosAng(&oldpos, NULL, NULL);
            edcamGetDist();
            edcamMoveEx(ctlpad, frametime);
            olday = peay;
            oldax = peax;
            edcamGetPosAng(&pcpos, &peax, &peay);
            camscale = camscale_factor * NuFabs(edcamGetDist());
            result = 1.0f > camscale ? 1.0f : camscale;
            camscale = result;
            if ((menu_cancelled == 0 || ctlpad->paddata == 0)
                && (menu_cancelled = 0, ed_just_entered == 0 || ctlpad->paddata == 0)) {
                ed_just_entered = 0;
                if (ctlpad->paddata_db & 0x800) {
                    return 1;
                }
                helpmode = 1;
                if (dragging != 0) {
                    helpmode = 2;
                    if ((ctlpad->paddata & ctl[ctl_ix][2]) == 0) {
                        dragging = 0;
                        return 0;
                    }
                    tmp_rtl = *drag_rtl;
                    NuVecSub(&dragoff, &pcpos, &dragstart);
                    NuVecAdd(&tmp_rtl.pos, &tmp_rtl.pos, &dragoff);
                    dragstart = pcpos;
                    tmp_rtl.ax += (short)peax - oldax;
                    tmp_rtl.ay += (short)peay - olday;
                    edcamSetAng(oldax, olday);
                    peax = oldax;
                    peay = olday;
                    tmp_rtl.dir.x = 0.0f;
                    tmp_rtl.dir.y = 0.0f;
                    tmp_rtl.dir.z = 1.0f;
                    NuVecRotateX(&tmp_rtl.dir, &tmp_rtl.dir, tmp_rtl.ax);
                    NuVecRotateY(&tmp_rtl.dir, &tmp_rtl.dir, tmp_rtl.ay);
                    tmp_rtl.r = (float)(ctlpad->l_algpad_r - ctlpad->l_algpad_l) * scale_rate * camscale * frametime
                                + tmp_rtl.r;
                    tmp_rtl.fr = (float)(ctlpad->l_algpad_u - ctlpad->l_algpad_d) * scale_rate * camscale * frametime
                                 + tmp_rtl.fr;
                    if (min_r > tmp_rtl.r) {
                        tmp_rtl.r = min_r;
                    }
                    if (tmp_rtl.r > tmp_rtl.fr) {
                        tmp_rtl.fr = tmp_rtl.r;
                    }
                    if (dragundo != 0 && rtlCmp(&tmp_rtl, drag_rtl)) {
                        edrtlSaveUndo();
                        dragundo = 0;
                    }
                    *drag_rtl = tmp_rtl;
                    return 0;
                }
                curr_rtl = rtl_locked == NULL ? FindNearestRTL(&pcpos, 0) : rtl_locked;
                if (base_rtl == NULL || (ctlpad->paddata_db & 0x8000) == 0) {
                    if (ctl[ctl_ix][0] & ctlpad->paddata_db) {
                        edrtlSaveUndo();
                        curr_rtl = rtlAlloc();
                        if (curr_rtl != NULL) {
                            curr_rtl->pos = pcpos;
                            curr_rtl->r = min_r;
                            curr_rtl->locol.r = 0.5f;
                            curr_rtl->locol.g = 0.5f;
                            curr_rtl->locol.b = 0.5f;
                            curr_rtl->t_hi = 0.1f;
                            curr_rtl->rt_hi = 0.1f;
                            curr_rtl->t_low = 0.1f;
                            curr_rtl->rt_low = 0.1f;
                            curr_rtl->fr = def_fr;
                            rtl_locked = NULL;
                            curr_rtl->hicol.r = 1.0f;
                            curr_rtl->hicol.g = 1.0f;
                            curr_rtl->hicol.b = 1.0f;
                            curr_rtl->type = RTL_POINT;
                            curr_rtl->disable_flag = 0;
                            curr_rtl->assoc_id = 0;
                            curr_rtl->exclude_id = 0;
                            curr_rtl->timer = 0.0f;
                            curr_rtl->ax = 0;
                            curr_rtl->ay = 0;
                            curr_rtl->dir.x = 0.0f;
                            curr_rtl->dir.y = 0.0f;
                            curr_rtl->dir.z = 1.0f;
                            curr_rtl->targtime = 0.0f;
                            NuVecRotateX(&curr_rtl->dir, &curr_rtl->dir, 0);
                            NuVecRotateY(&curr_rtl->dir, &curr_rtl->dir, curr_rtl->ay);
                            curr_rtl->owner_array = curr_set->rtls;
                            curr_rtl->next_id = -1;
                            curr_rtl->prev_id = -1;
                            curr_rtl->modifier_id = 0;
                            if (base_rtl != NULL) {
                                *curr_rtl = *base_rtl;
                                curr_rtl->next_id = base_rtl->next_id;
                                if (curr_rtl->next_id != -1) {
                                    curr_set->rtls[curr_rtl->next_id].prev_id = curr_rtl - curr_set->rtls;
                                }
                                curr_rtl->prev_id = base_rtl - curr_set->rtls;
                                base_rtl->next_id = curr_rtl - curr_set->rtls;
                            }
                        }
                    } else {
                        if (curr_rtl != NULL) {
                            helpmode = (curr_rtl->prev_id != -1) + 3;
                            if (ctl[ctl_ix][2] & ctlpad->paddata_db) {
                                dragging = 1;
                                dragundo = 1;
                                dragstart = pcpos;
                                drag_rtl = curr_rtl;
                            } else if (ctl[ctl_ix][1] & ctlpad->paddata_db) {
                                delete_menu_active = 1;
                                delete_menu->curr = delete_menu->items;
                            } else if (ctl[ctl_ix][3] & ctlpad->paddata_db) {
                                rtl_locked = (RTL *)(((rtl_locked != NULL) - 1) & (bh_uintptr_t)curr_rtl);
                            } else if (ctlpad->paddata_db & 0x8000) {
                                if (base_rtl == NULL) {
                                    base_rtl = curr_rtl;
                                }
                                rtl_locked = NULL;
                            }
                        }
                    }
                } else {
                    edcamSetPos(&base_rtl->pos);
                    base_rtl = NULL;
                    rtl_locked = NULL;
                }
                if (ctlpad->paddata_db & 0x4000) {
                    curr_fog = NULL;
                    edrtl_mode = 2;
                }
            }
        }
    }
    return 0;
}

/* Returns the fog nearest pos whose radius contains it (and remembers its index in
 * curFogLoc), or NULL. */
// FUNCTION: BIONICLE 0x4f16e0
static FOGSET *FindNearestFog(NUVEC *pos) {
    int n;
    int nearix;
    float neard;
    float d;

    nearix = -1;
    neard = FLT_MAX;
    for (n = 0; n < 32; n++) {
        if (hide_types[curr_set->rtls[n].type] == 0) {
            d = (curr_set->fogs[n].pos.y - pos->y) * (curr_set->fogs[n].pos.y - pos->y)
                + (curr_set->fogs[n].pos.z - pos->z) * (curr_set->fogs[n].pos.z - pos->z)
                + (curr_set->fogs[n].pos.x - pos->x) * (curr_set->fogs[n].pos.x - pos->x);
            if (d < curr_set->fogs[n].r * curr_set->fogs[n].r && d < neard) {
                nearix = n;
                neard = d;
            }
        }
    }
    if (nearix != -1) {
        curFogLoc = nearix;
        return &curr_set->fogs[nearix];
    }
    return NULL;
}

/* The fog being edited: the selected one, or the nearest while hovering. */
// FUNCTION: BIONICLE 0x4f1bb0
FOGSET *edrtlGetFogSet(void) {
    if (fogmode == 0) {
        return curr_fog;
    }
    return FindNearestFog((NUVEC *)&global_camera.mtx._30);
}

/* Selects the previous fog, wrapping round. (name ours) */
// FUNCTION: BIONICLE 0x4f1bd0
static FOGSET *SelectPrevFog(void) {
    int ix;
    int cnt;

    ix = curFogLoc - 1;
    cnt = 0;
    if (ix < 0) {
        ix = 32;
    }
    if (curr_set != NULL) {
        for (; ix != curFogLoc; ix--) {
            if (curr_set->fogs[ix].type != 0) {
                curFogLoc = ix;
                return &curr_set->fogs[ix];
            }
            if (ix == 0) {
                ix = 32;
            }
            cnt++;
            if (cnt >= 32) {
                return NULL;
            }
        }
    }
    return NULL;
}

/* Selects the next fog, wrapping round. (name ours) */
// FUNCTION: BIONICLE 0x4f1c40
static FOGSET *SelectNextFog(void) {
    int ix;
    int cnt;

    cnt = 0;
    if (curFogLoc == -1 || curFogLoc == 31) {
        ix = 0;
    } else {
        ix = curFogLoc + 1;
    }
    if (curr_set != NULL) {
        for (; ix != curFogLoc; ix++) {
            if (curr_set->fogs[ix].type != 0) {
                curFogLoc = ix;
                return &curr_set->fogs[ix];
            }
            if (ix >= 32) {
                ix = -1;
            }
            cnt++;
            if (cnt >= 32) {
                return NULL;
            }
        }
    }
    return NULL;
}

/* The fog editor's per-frame input. */
// FUNCTION: BIONICLE 0x4f1cb0
static int edrtlProcFog(float frametime, NUPAD *ctlpad) {
    // GLOBAL: BIONICLE 0x6c73ac
    static NUVEC dragstart;
    // GLOBAL: BIONICLE 0x6c6ffc
    static NUVEC dragoff;
    // GLOBAL: BIONICLE 0x6c7050
    static FOGSET *drag_fog;
    // GLOBAL: BIONICLE 0x6c757c
    static int dragging;
    float camscale;
    float result;

    fog_editor_active = 1;
    if (ctlpad->paddata_db & ctl[ctl_ix][4]) {
        rtled_menu_active = 1;
        RefreshUI();
    }
    if (rtled_menu_active) {
        eduiMenuProcess(fog_main_menu, frametime, ctlpad);
        if (rtled_menu_active == 0) {
            menu_cancelled = 1;
            dragging = 0;
            return 0;
        }
    } else {
        if (ctlpad->paddata & ctl[ctl_ix][5]) {
            if (curr_fog != NULL) {
                edcamSetPos(&curr_fog->pos);
            }
            if (ctl[ctl_ix][7] & ctlpad->paddata_db) {
                curr_fog = SelectNextFog();
                if (curr_fog != NULL) {
                    edcamSetPos(&curr_fog->pos);
                    return 0;
                }
            } else if (ctl[ctl_ix][6] & ctlpad->paddata_db) {
                curr_fog = SelectPrevFog();
                if (curr_fog != NULL) {
                    edcamSetPos(&curr_fog->pos);
                }
            }
        } else {
            edcamMoveEx(ctlpad, frametime);
            edcamGetPosAng(&pcpos, &peax, &peay);
            camscale = camscale_factor * NuFabs(edcamGetDist());
            result = 1.0f > camscale ? 1.0f : camscale;
            camscale = result;
            if ((menu_cancelled == 0 || ctlpad->paddata == 0)
                && (menu_cancelled = 0, ed_just_entered == 0 || ctlpad->paddata == 0)) {
                ed_just_entered = 0;
                if (ctlpad->paddata_db & 0x800) {
                    return 1;
                }
                if (dragging != 0) {
                    if ((ctlpad->paddata & ctl[ctl_ix][2]) == 0) {
                        dragging = 0;
                        return 0;
                    }
                    NuVecSub(&dragoff, &pcpos, &dragstart);
                    NuVecAdd(&drag_fog->pos, &drag_fog->pos, &dragoff);
                    dragstart = pcpos;
                    curr_fog->r = (float)(ctlpad->l_algpad_r - ctlpad->l_algpad_l) * scale_rate * camscale * frametime
                                  + curr_fog->r;
                    curr_fog->r = min_r > curr_fog->r ? min_r : curr_fog->r;
                    return 0;
                }
                curr_fog = FindNearestFog(&pcpos);
                if (ctl[ctl_ix][0] & ctlpad->paddata_db) {
                    curr_fog = fogAlloc();
                    if (curr_fog != NULL) {
                        curr_fog->type = 1;
                        curr_fog->pos = pcpos;
                        curr_fog->r = min_r;
                        curr_fog->start = 10.0f;
                        curr_fog->end = 100.0f;
                        curr_fog->psp_start = 10.0f;
                        curr_fog->psp_end = 100.0f;
                        curr_fog->colour = 0x80808080;
                        curr_fog->blur = 0;
                        curr_fog->haze = 0;
                        curr_fog->fog_density = 0.0f;
                        curr_fog->dof_fstop = 1;
                    }
                } else {
                    if (curr_fog != NULL) {
                        if (ctl[ctl_ix][2] & ctlpad->paddata_db) {
                            dragging = 1;
                            dragstart = pcpos;
                            drag_fog = curr_fog;
                        } else {
                            if ((ctl[ctl_ix][1] & ctlpad->paddata_db) != 0) {
                                fogFree(curr_fog);
                            }
                        }
                    }
                }
                if (ctlpad->paddata_db & 0x4000) {
                    edrtl_mode = 1;
                }
                if (ctlpad->paddata_db & 0x1000) {
                    fogmode = 1 - fogmode;
                }
            }
        }
    }
    return 0;
}

/* Loads the burnout set from the editor's save path (clearing its burns first). */
// FUNCTION: BIONICLE 0x4f51f0
void edrtlBurnoutFileLoad(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char fullname[256];
    char level_save_directory[256];
    char level_save_name[256];
    char level_save_extension[256];

    if (edbits_level_save_directory[0] == '\0') {
        sprintf(level_save_directory, ".");
    } else {
        strcpy(level_save_directory, edbits_level_save_directory);
    }
    if (edbits_level_save_name[0] == '\0') {
        sprintf(level_save_name, "burnout");
    } else {
        strcpy(level_save_name, edbits_level_save_name);
    }
    if (edbits_level_save_extension[0] == '\0') {
        sprintf(level_save_extension, "bur");
    } else {
        strcpy(level_save_extension, edbits_level_save_extension);
    }
    sprintf(fullname, "%s\\%s.%s", level_save_directory, level_save_name, level_save_extension);
    edrtlResetBurnset(edrtl_edit_burnset);
    if (NuFileExists(fullname)) {
        edrtlBurnoutLoadSet(fullname, edrtl_edit_burnset);
    }
    eduiCreateMessageMenu(menu, "Loaded OK", 1);
}

/* The burnout editor's main menu. */
// FUNCTION: BIONICLE 0x4f5360
void edrtlBurnMainMenu(void) {
    // STRING: BIONICLE 0x5dba60
    edrtl_burn_main_menu = eduiMenuCreate(70, 70, 220, 300, ed_fnt, edrtlCancelBurnMainMenu, "Burnout Menu");
    if (edrtl_burn_main_menu != NULL) {
        eduiMenuAddItem(edrtl_burn_main_menu,
                        // STRING: BIONICLE 0x5dba4c
                        eduiItemSelCreate(1, &edblack, 0, 0, edrtlBurnDefaultsMenu, "Level Defaults..."));
        eduiMenuAddItem(edrtl_burn_main_menu,
                        // STRING: BIONICLE 0x5dba38
                        eduiItemSelCreate(1, &edblack, 0, 0, edrtlBurnRadiusMenu, "Radius Defaults..."));
        if (edrtl_edit_burnset->nearest_burn != -1) {
            eduiMenuAddItem(edrtl_burn_main_menu,
                            // STRING: BIONICLE 0x5dba20
                            eduiItemSelCreate(1, &edblack, 0, 0, edrtlBurnSetMenu, "Burnset Properties..."));
        } else {
            eduiMenuAddItem(edrtl_burn_main_menu,
                            eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Burnset Properties..."));
        }
        eduiMenuAddItem(edrtl_burn_main_menu,
                        // STRING: BIONICLE 0x5dba10
                        eduiItemSelCreate(1, &edblack, 0, 0, edrtlBurnTransitionsMenu, "Transitions..."));
        eduiMenuAddItem(edrtl_burn_main_menu,
                        // STRING: BIONICLE 0x5dba00
                        eduiItemSelCreate(1, &edblack, 0, 0, edrtlBurnoutFileSave, "Save Burnouts"));
        eduiMenuAddItem(edrtl_burn_main_menu,
                        // STRING: BIONICLE 0x5db9f0
                        eduiItemSelCreate(1, &edblack, 0, 0, edrtlBurnoutFileLoad, "Load Burnouts"));
    }
}

/* Creates the editor's camera and materials, and builds the menus. */
// FUNCTION: BIONICLE 0x4f54c0
void edrtlInit(void) {
    usr_cam = NuCameraCreate();
    clipboard_light.type = 0;
    mtls[0] = NuMtlCreate(1);
    if (mtls[0] != NULL) {
        mtls[0]->attrib.zmode = 0;
        mtls[0]->attrib.alpha = 0;
        NuMtlUpdate(mtls[0]);
    }
    mtls[1] = NuMtlCreate(1);
    if (mtls[1] != NULL) {
        mtls[1]->attrib.zmode = 3;
        mtls[1]->attrib.alpha = 0;
        NuMtlUpdate(mtls[1]);
    }
    mtls[2] = NuMtlCreate(1);
    if (mtls[2] != NULL) {
        mtls[2]->attrib.zmode = 3;
        mtls[2]->attrib.alpha = 1;
        NuMtlUpdate(mtls[2]);
    }
    InitUI();
}

/* The burnout editor's per-frame input. */
// FUNCTION: BIONICLE 0x4f5580
static int edrtlProcBurn(float frametime, NUPAD *ctlpad) {
    if (edrtl_edit_burnset == NULL) {
        // STRING: BIONICLE 0x5dba70
        edrtl_edit_burnset = (BURNSET *)NuMemAllocFn(sizeof(BURNSET), ".\\rtl\\rtl.c", 5184);
        edrtlInitBurnset(edrtl_edit_burnset);
    }
    if (edrtl_active_menu != NULL) {
        eduiMenuProcess(edrtl_active_menu, frametime, ctlpad);
    } else {
        if ((ctlpad->paddata & 0x100) == 0) {
            edcamMoveEx(ctlpad, frametime);
        }
        edcamGetPosAng(&pcpos, &peax, &peay);
        if (ctlpad->paddata_db & 0x80) {
            edrtlBurnMainMenu();
            edrtl_active_menu = edrtl_burn_main_menu;
        }
        if (ctlpad->paddata & 0x100) {
            if (edrtl_edit_burnset->nearest_burn != -1) {
                if (ctlpad->paddata_db & 0x8) {
                    do {
                        edrtl_edit_burnset->nearest_burn++;
                        if (edrtl_edit_burnset->nearest_burn == 32) {
                            edrtl_edit_burnset->nearest_burn = 0;
                        }
                    } while (!edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].active);
                }
                if (ctlpad->paddata_db & 0x2) {
                    do {
                        edrtl_edit_burnset->nearest_burn--;
                        if (edrtl_edit_burnset->nearest_burn == -1) {
                            edrtl_edit_burnset->nearest_burn = 31;
                        }
                    } while (!edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].active);
                }
            } else {
                edrtlDetermineNearestBurn(-1.0f, edrtl_edit_burnset);
            }
            if (edrtl_edit_burnset->nearest_burn != -1) {
                edcamSetPos(&edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].pos);
                edrtl_edit_burnset->burn_radius = edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].radius;
                edrtl_edit_burnset->burn_falloff = edrtl_edit_burnset->burn[edrtl_edit_burnset->nearest_burn].falloff;
            }
        }
        edcamGetPosAng(&pcpos, &peax, &peay);
        if (ctlpad->paddata_db & 0x4000) {
            edrtl_mode = 0;
        }
        if (ctlpad->paddata_db & 0x40) {
            edrtlAddBurnout(&pcpos);
        }
        if ((ctlpad->paddata & 0x20) && edrtl_edit_burnset->nearest_burn != -1) {
            edrtlPlaceBurnout(edrtl_edit_burnset->nearest_burn, &pcpos);
        }
        if ((ctlpad->paddata_db & 0x10) && edrtl_edit_burnset->nearest_burn != -1) {
            edrtlRemoveBurnout(edrtl_edit_burnset->nearest_burn);
        }
    }
    edrtlDetermineNearestBurn(-1.0f, edrtl_edit_burnset);
    return (ctlpad->paddata_db >> 11) & 1;
}

/* The light editor's per-frame entry point: ticks the lock flash and hands over to the
 * current mode's input handler. */
// FUNCTION: BIONICLE 0x4f57a0
int edrtlProc(float frametime, NUPAD *ctlpad) {
    lockflash -= frametime;
    if (lockflash < 0.0f) {
        lockflash += lockflash_rate;
    }
    if (edrtl_mode == 0) {
        return edrtlProcRTL(frametime, ctlpad);
    }
    if (edrtl_mode == 2) {
        return edrtlProcFog(frametime, ctlpad);
    }
    if (edrtl_mode == 1) {
        return edrtlProcBurn(frametime, ctlpad);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4f0710
void edrtlEnter(void) {
    RTL_EditorActive = 1;
    ed_just_entered = 1;
    edmainExtCamera(usr_cam);
    curr_set = (RTLSET *)rtlGetEnvSet();
    *(int *)((char *)curr_set + sizeof(RTLSET)) = 0;
    rtl_locked = NULL;
    rtled_menu_active = 0;
    delete_menu_active = 0;
    curr_fog = NULL;
    curr_rtl = NULL;
    base_rtl = NULL;
    game_nearclip = global_camera.nearclip;
    game_farclip = global_camera.farclip;
    if (fogadjfar_item != NULL) {
        ((EDUIITEM_SLIDER *)fogadjfar_item)->start = game_nearclip;
        ((EDUIITEM_SLIDER *)fogadjfar_item)->rng = game_farclip + game_farclip;
        eduiItemSliderSetValEx(fogadjfar_item, game_farclip, 0, 0);
    }
    if (fogadjnear_item != NULL) {
        ((EDUIITEM_SLIDER *)fogadjnear_item)->rng = game_farclip - ((EDUIITEM_SLIDER *)fogadjnear_item)->start;
        eduiItemSliderSetValEx(fogadjnear_item, game_nearclip, 0, 0);
    }
    undo_item->disabled = 1;
    redo_item->disabled = 1;
    rtl_undo_cnt = 0;
    rtl_undo_maxcnt = 0;
    rtl_undo_ix = 0;
}

// FUNCTION: BIONICLE 0x4f0800
void edrtlLeave(void) {
    edmainExtCamera(NULL);
    RTL_EditorActive = 0;
}

/* Works out the burnout threshold/intensity/flare at pos from the nearest active burn
 * source, easing the current values toward them. */
// FUNCTION: BIONICLE 0x4f2120
void edrtlCalculateBurnout(BURNSET *set, float *threshold, float *intensity, float *flare, NUVEC *pos, float frametime) {
    float target_intensity;
    float target_flare;
    float dist;
    int i;
    int nearest;
    float ndist;
    float target_threshold;
    float change;
    float new_target;

    ndist = -1.0f;
    nearest = -1;
    if (set == NULL) {
        set = edrtl_edit_burnset;
        if (NULL == set) {
            *threshold = 0.0f;
            *intensity = 0.0f;
            *flare = 0.0f;
            return;
        }
    }
    for (i = 0; 32 > i; i++) {
        if (!set->burn[i].active) {
            continue;
        }
        dist = NuVecDist(pos, &set->burn[i].pos, NULL);
        if (!(dist < set->burn[i].radius + set->burn[i].falloff && (ndist < 0.0f || dist < ndist))) {
            continue;
        }
        nearest = i;
        ndist = dist;
    }
    if (nearest != -1) {
        if (ndist > set->burn[nearest].radius) {
            ndist = (ndist - set->burn[nearest].radius) / set->burn[nearest].falloff;
            change = 1.0f - ndist;
            target_threshold = set->burn[nearest].threshold * change + ndist * set->DefaultThreshold;
            target_intensity = change * set->burn[nearest].intensity + ndist * set->DefaultIntensity;
            target_flare = ndist * set->DefaultFlare + change * set->burn[nearest].flare;
        } else {
            target_threshold = set->burn[nearest].threshold;
            target_intensity = set->burn[nearest].intensity;
            target_flare = set->burn[nearest].flare;
        }
    } else {
        target_threshold = set->DefaultThreshold;
        target_intensity = set->DefaultIntensity;
        target_flare = set->DefaultFlare;
    }
    if (set->FirstFrame) {
        set->CurrentThreshold = target_threshold;
        *threshold = target_threshold;
        set->CurrentIntensity = target_intensity;
        *intensity = target_intensity;
        set->CurrentFlare = target_flare;
        *flare = target_flare;
        set->FirstFrame = 0;
        return;
    }
    change = frametime * set->NormalRate;
    if (target_threshold > set->CurrentThreshold) {
        new_target = change + set->CurrentThreshold;
        if (!(target_threshold < new_target)) {
            target_threshold = new_target;
        }
        set->CurrentThreshold = target_threshold;
    } else if (target_threshold < set->CurrentThreshold) {
        new_target = set->CurrentThreshold - change;
        if (!(target_threshold > new_target)) {
            target_threshold = new_target;
        }
        set->CurrentThreshold = target_threshold;
    }
    if (target_flare > set->CurrentFlare) {
        new_target = change + set->CurrentFlare;
        if (!(target_flare > new_target)) {
            target_flare = new_target;
        }
        set->CurrentFlare = target_flare;
    } else if (target_flare < set->CurrentFlare) {
        new_target = set->CurrentFlare - change;
        if (!(target_flare < new_target)) {
            target_flare = new_target;
        }
        set->CurrentFlare = target_flare;
    }
    if (set->Settling == 0 && set->Overbright == 0 && set->Overdark == 0) {
        if (set->CurrentIntensity + set->OvershootCutin <= target_intensity) {
            set->Overbright = 1;
        } else if (set->CurrentIntensity - set->OvershootCutin >= target_intensity) {
            set->Overdark = 1;
        }
    }
    if (set->Overbright || set->Overdark) {
        change = frametime * set->OvershootRate;
        if (set->Overbright) {
            new_target = target_intensity + set->OvershootAmount;
            if (new_target > set->OverbrightCap) {
                new_target = target_intensity > set->OverbrightCap ? target_intensity : set->OverbrightCap;
            }
        } else {
            new_target = target_intensity - set->OvershootAmount;
            if (new_target < set->OverdarkCap) {
                new_target = target_intensity < set->OverdarkCap ? target_intensity : set->OverdarkCap;
            }
        }
        target_intensity = new_target;
    }
    if (target_intensity > set->CurrentIntensity) {
        new_target = change + set->CurrentIntensity;
        set->CurrentIntensity = !(target_intensity < new_target) ? new_target : target_intensity;
    } else if (target_intensity < set->CurrentIntensity) {
        new_target = set->CurrentIntensity - change;
        set->CurrentIntensity = target_intensity > new_target ? target_intensity : new_target;
    }
    if (set->Settling && target_intensity == set->CurrentIntensity) {
        set->Settling = 0;
    }
    if ((set->Overbright || set->Overdark) && target_intensity == set->CurrentIntensity) {
        set->Overbright = 0;
        set->Overdark = 0;
        set->Settling = 1;
    }
    *threshold = set->CurrentThreshold;
    *intensity = set->CurrentIntensity;
    *flare = set->CurrentFlare;
}

/* The line the editor draws with: the engine's 3d line, folded into the empty function (it
 * takes the two ends and a colour). */
typedef void EDLINEFN(float x0, float y0, float z0, float x1, float y1, float z1, unsigned int colour);
#define EDLINE ((EDLINEFN *)NuEmptyFolded)

/* RndrDebugLine's body (stded.c), inlined here with the editor's line. */
static __forceinline void EdDebugLine(NUMTX *mtx, NUVTX_TC1 *p) {
    _VUVEC p1;
    _VUVEC p2;
    _VUMTX *pm0;
    _VUMTX vmtx;

    p1.v = p[0].pnt;
    p2.v = p[1].pnt;
    if (mtx) {
        pm0 = (_VUMTX *)mtx;
        if ((bh_uintptr_t)pm0 & 15) {
            vmtx = *pm0;
            pm0 = &vmtx;
        }
        NuVecMtxTransform(&p1.v, &p1.v, &pm0->m);
        NuVecMtxTransform(&p2.v, &p2.v, &pm0->m);
    }
    EDLINE(p1.x, p1.y, p1.z, p2.x, p2.y, p2.z, p[0].diffuse);
}

/* A white cross at the cursor. */
// FUNCTION: BIONICLE 0x4f24e0
static void edrtlDrawCursor(void) {
    NUVTX_TC1 p[3];

    p[0].pnt.x = pcpos.x - cursor_size;
    p[0].pnt.y = pcpos.y;
    p[0].pnt.z = pcpos.z;
    p[1].pnt.x = cursor_size + pcpos.x;
    p[1].pnt.y = pcpos.y;
    p[1].pnt.z = pcpos.z;
    p[0].diffuse = 0xffffffff;
    p[1].diffuse = 0xffffffff;
    EdDebugLine(NULL, p);
    p[0].pnt.x = pcpos.x;
    p[0].pnt.y = pcpos.y - cursor_size;
    p[0].pnt.z = pcpos.z;
    p[1].pnt.x = pcpos.x;
    p[1].pnt.y = cursor_size + pcpos.y;
    p[1].pnt.z = pcpos.z;
    EdDebugLine(NULL, p);
    p[0].pnt.x = pcpos.x;
    p[0].pnt.y = pcpos.y;
    p[0].pnt.z = pcpos.z - cursor_size;
    p[1].pnt.x = pcpos.x;
    p[1].pnt.y = pcpos.y;
    p[1].pnt.z = cursor_size + pcpos.z;
    EdDebugLine(NULL, p);
}

/* Draws one light: a sphere for its radius (and falloff radius), with a line for the
 * direction of a spot or directional light and a box round the selected one. */
// FUNCTION: BIONICLE 0x4f2620
static void edrtlDrawLight(int n) {
    unsigned int col;
    NUVTX_TC1 p[2];

    col = (((((char)0x80 << 8) | ((int)(curr_set->rtls[n].hicol.b * 255.0f) & 0xff)) << 8 | ((int)(curr_set->rtls[n].hicol.g * 255.0f) & 0xff)) << 8)
          | ((int)(curr_set->rtls[n].hicol.r * 255.0f) & 0xff);
    switch (curr_set->rtls[n].type) {
    default:
        return;
    case 4:
        p[0].pnt = curr_set->rtls[n].pos;
        p[1].diffuse = col;
        p[0].diffuse = col;
        NuVecScale(&p[1].pnt, &curr_set->rtls[n].dir, curr_set->rtls[n].fr);
        NuVecSub(&p[1].pnt, &p[0].pnt, &p[1].pnt);
        {
            _VUVEC p1, p2;
            NUMTX *mtx = NULL;
            p1.v = p[0].pnt;
            p2.v = p[1].pnt;
            if (mtx) {
                NuVecMtxTransform(&p1.v, &p1.v, mtx);
                NuVecMtxTransform(&p2.v, &p2.v, mtx);
            }
            EDLINE(p1.x, p1.y, p1.z, p2.x, p2.y, p2.z, p[0].diffuse);
        }
        RndrOSphere(&curr_set->rtls[n].pos, curr_set->rtls[n].r, col, numsegs, mtls[rtl_zoff != 0]);
        break;
    case 5:
        p[0].pnt = curr_set->rtls[n].pos;
        p[1].diffuse = col;
        p[0].diffuse = col;
        NuVecScale(&p[1].pnt, &curr_set->rtls[n].dir, 2.0f);
        NuVecMtxRotate(&p[1].pnt, &p[1].pnt, &global_camera.mtx);
        NuVecSub(&p[1].pnt, &p[0].pnt, &p[1].pnt);
        {
            _VUVEC p1, p2;
            NUMTX *mtx = NULL;
            p1.v = p[0].pnt;
            p2.v = p[1].pnt;
            if (mtx) {
                NuVecMtxTransform(&p1.v, &p1.v, mtx);
                NuVecMtxTransform(&p2.v, &p2.v, mtx);
            }
            EDLINE(p1.x, p1.y, p1.z, p2.x, p2.y, p2.z, p[0].diffuse);
        }
        RndrOSphere(&curr_set->rtls[n].pos, 2.0f, col, numsegs, mtls[rtl_zoff != 0]);
        if (&curr_set->rtls[n] == curr_rtl) {
            RndrOSquare(&curr_set->rtls[n].pos, 2.0f, 0xffffffff, mtls[rtl_zoff != 0]);
        }
        return;
    case 1:
    case 2:
    case 3:
    case 6:
    case 7:
    case 8:
        RndrOSphere(&curr_set->rtls[n].pos, curr_set->rtls[n].r, col, numsegs, mtls[rtl_zoff != 0]);
        break;
    }
    if (curr_set->rtls[n].fr > curr_set->rtls[n].r) {
        RndrOSphere(&curr_set->rtls[n].pos, curr_set->rtls[n].fr, col, numsegs, mtls[rtl_zoff != 0]);
    }
    if (&curr_set->rtls[n] == curr_rtl) {
        RndrOSquare(&curr_set->rtls[n].pos, curr_set->rtls[n].fr, 0xffffffff, mtls[rtl_zoff != 0]);
    }
}

/* Draws the shown lights: every chain head, or just the chain being edited. */
// FUNCTION: BIONICLE 0x4f2970
static void edrtlDrawLights(void) {
    int n;

    if (base_rtl != NULL) {
        n = base_rtl->next_id;
        while (n != -1) {
            edrtlDrawLight(n);
            n = curr_set->rtls[n].next_id;
        }
    } else {
        for (n = 0; n < 128; n++) {
            if (hide_types[curr_set->rtls[n].type] == 0 && curr_set->rtls[n].prev_id == -1) {
                edrtlDrawLight(n);
            }
        }
    }
}

/* Draws every fog as a sphere, with a box round the selected one. */
// FUNCTION: BIONICLE 0x4f29f0
static void edrtlDrawFogs(void) {
    int n;

    for (n = 0; n < 32; n++) {
        switch (curr_set->fogs[n].type) {
        case 1:
            RndrOSphere(&curr_set->fogs[n].pos, curr_set->fogs[n].r, (curr_set->fogs[n].colour & 0xffffff) | 0x80000000,
                        numsegs, NULL);
            if (&curr_set->fogs[n] == curr_fog) {
                RndrOSquare(&curr_set->fogs[n].pos, curr_set->fogs[n].r, 0xffffffff, NULL);
            }
            break;
        }
    }
}

/* Draws every burn's radius (and falloff) as spheres; the nearest one brighter and finer. */
// FUNCTION: BIONICLE 0x4f2a90
static void edrtlDrawBurnouts(void) {
    int n;
    unsigned int col;
    int segs;

    for (n = 0; n < 32; n++) {
        if (n == edrtl_edit_burnset->nearest_burn) {
            col = 0xf0f0f0f0;
            segs = 48;
        } else {
            col = 0x60606060;
            segs = 16;
        }
        if (edrtl_edit_burnset->burn[n].active) {
            RndrOSphere(&edrtl_edit_burnset->burn[n].pos, edrtl_edit_burnset->burn[n].radius, col, segs, NULL);
            if (edrtl_edit_burnset->burn[n].falloff > 0.0f) {
                RndrOSphere(&edrtl_edit_burnset->burn[n].pos,
                            edrtl_edit_burnset->burn[n].radius + edrtl_edit_burnset->burn[n].falloff, col, segs, NULL);
            }
        }
    }
}

/* Prints the fog editor's mode and the selected fog's (or the cursor's) position, type and radius. */
// FUNCTION: BIONICLE 0x4f33b0
static void edrtlDrawFogInfo(void) {
    char *type_names[3];
    /* The PS2 sets y first (0x2d829c, before NuQFntHeight) and steps it before each line; with
     * y the older of the two MSVC adds it into h for the last line (0x4f3535, 0x4f35f7). */
    int y = 0x200;
    int h;

    // STRING: BIONICLE 0x5db464
    type_names[0] = "INVALID";
    // STRING: BIONICLE 0x5db4a0
    type_names[1] = "SPHERICAL";
    // STRING: BIONICLE 0x5db404
    type_names[2] = "ALSO INVALID";
    NuQFntSet(system_qfont);
    NuQFntSetScale(system_qfont, edrtl_text_scale, edrtl_text_scale);
    NuQFntSetColour(system_qfont, 0x80ffffff);
    h = (int)NuQFntHeight(system_qfont);
    if (curr_fog != NULL) {
        NuRndrRect2di(0x80, y - h, 0x12c0, 0x5a0, 0x20000080, mtls[2]);
        NuQFntSet(system_qfont);
        // STRING: BIONICLE 0x5db494
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "Fog Editor");
        y += h;
        if (fogmode == 0) {
            // STRING: BIONICLE 0x5db480
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "FOGMODE: SELECTION");
        } else {
            // STRING: BIONICLE 0x5db46c
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "FOGMODE: CAMERA POS");
        }
        y += h;
        // STRING: BIONICLE 0x5db344
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "POS: %.03f %.03f %.03f", curr_fog->pos.x, curr_fog->pos.y, curr_fog->pos.z);
        y += h;
        // STRING: BIONICLE 0x5db338
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "TYPE: %s", type_names[curr_fog->type]);
        y += h;
        // STRING: BIONICLE 0x5db328
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "RADIUS: %.03f", curr_fog->r);
        return;
    }
    NuRndrRect2di(0x80, y - h, 0x12c0, (h * 5) / 2, 0x20000080, mtls[2]);
    NuQFntSet(system_qfont);
    NuQFntPrintEx(system_qfont, 0x280, y, 0, "Fog Editor");
    y += h;
    if (fogmode == 0) {
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "FOGMODE: SELECTION");
    } else {
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "FOGMODE: CAMERA POS");
    }
    y += h;
    NuQFntPrintEx(system_qfont, 0x280, y, 0, "POS: %.03f %.03f %.03f", pcpos.x, pcpos.y, pcpos.z);
}

/* Prints the burnout editor's counts and current values. */
// FUNCTION: BIONICLE 0x4f3630
void edrtlDrawBurnInfo(void) {
    int h;
    int y;

    NuQFntSet(system_qfont);
    NuQFntSetScale(system_qfont, 1.2f, 1.2f);
    NuQFntSetColour(system_qfont, 0x80ffffff);
    h = (int)NuQFntHeight(system_qfont);
    NuRndrRect2di(0x80, 0x200 - h, 0x12c0, 0x5a0, 0x20000080, mtls[2]);
    NuQFntSet(system_qfont);
    NuQFntSetScale(system_qfont, 1.2f, 1.2f);
    // STRING: BIONICLE 0x5db508
    NuQFntPrintEx(system_qfont, 0x280, 0x200, 0, "Burnout Editor");
    y = h + 0x200;
    // STRING: BIONICLE 0x5db4f8
    NuQFntPrintEx(system_qfont, 0x280, y, 0, "Used: %d / %d", edrtl_edit_burnset->burns_used, 32);
    y += h;
    // STRING: BIONICLE 0x5db4e0
    NuQFntPrintEx(system_qfont, 0x280, y, 0, "Default Radius: %0.2f", edrtl_edit_burnset->burn_radius);
    y += h;
    // STRING: BIONICLE 0x5db4c8
    NuQFntPrintEx(system_qfont, 0x280, y, 0, "Default Falloff: %0.2f", edrtl_edit_burnset->burn_falloff);
    // STRING: BIONICLE 0x5db4ac
    NuQFntPrintEx(system_qfont, 0x280, y + 2 * h, 0, "Current Intensity: %0.2f", edrtl_edit_burnset->CurrentIntensity);
}

/* Prints the help text for the current controls and mode, line by line. */
// FUNCTION: BIONICLE 0x4f2b30
void edrtlDrawHelp(void) {
    char buff[512];
    char *txt;
    char *d;
    int y;

    NuQFntSet(system_qfont);
    NuQFntSetScale(system_qfont, edrtl_text_scale, edrtl_text_scale);
    NuQFntSetColour(system_qfont, 0x80ffffff);
    txt = help_txt[ctl_ix][helpmode];
    y = help_line << 4;
    if (txt != NULL) {
        while (*txt != '\0') {
            d = buff;
            while (*txt != '\0' && *txt != '\n') {
                *d = *txt;
                d++;
                txt++;
            }
            if (*txt != '\0') {
                txt++;
            }
            *d = '\0';
            NuQFntPrintEx(system_qfont, 0x280, y, 0, buff);
            y += (int)NuQFntHeight(system_qfont);
        }
    }
}

/* Prints the light editor's info screen: the light list (when debugging), the modifier
 * table, then the selected light's (or the cursor's) position and settings, one per line. */
// FUNCTION: BIONICLE 0x4f2c20
void edrtlDrawRTLInfo(void) {
    char *type_names[10];
    int h;
    int y;
    int n;
    int alt_cnt;
    int alt_ix;
    RTL *t;

    type_names[0] = "INVALID";
    type_names[1] = "AMBIENT";
    // STRING: BIONICLE 0x5db45c
    type_names[2] = "POINT";
    // STRING: BIONICLE 0x5db44c
    type_names[3] = "POINT FLICKER";
    // STRING: BIONICLE 0x5db440
    type_names[4] = "DIRECTIONAL";
    // STRING: BIONICLE 0x5db438
    type_names[5] = "CAMDIR";
    // STRING: BIONICLE 0x5db42c
    type_names[6] = "POINT BLEND";
    // STRING: BIONICLE 0x5db420
    type_names[7] = "ANTILIGHT";
    // STRING: BIONICLE 0x5db414
    type_names[8] = "JON FLICKER";
    type_names[9] = "ALSO INVALID";
    NuQFntSet(system_qfont);
    NuQFntSetScale(system_qfont, edrtl_text_scale, edrtl_text_scale);
    NuQFntSetColour(system_qfont, 0x80ffffff);
    h = (int)NuQFntHeight(system_qfont);
    if (rtl_debug) {
        // STRING: BIONICLE 0x5db3f0
        NuQFntPrintEx(system_qfont, 0x1540, 0x200, 0, "ix - ty - nx : pr");
        y = h + 0x200;
        for (n = 0; n < 10; n++) {
            NuQFntSet(system_qfont);
            // STRING: BIONICLE 0x5db3d4
            NuQFntPrintEx(system_qfont, 0x1540, y, 0, "%02d - %02d - %02d : %02d", n, curr_set->rtls[n].type,
                          curr_set->rtls[n].next_id, curr_set->rtls[n].prev_id);
            y += h;
        }
    }
    if (base_rtl != NULL) {
        y = 0x200;
        NuQFntSet(system_qfont);
        for (n = 0; n < modifier_cnt; n++) {
            // STRING: BIONICLE 0x5db3c8
            NuQFntPrintEx(system_qfont, 0x2580, y, 1, "%s = %.2f", modifier_names[n], (double)modifiers[n]);
            y += h;
        }
    }
    if (curr_rtl != NULL) {
        y = 8;
        if (curr_rtl->user_id != 0) {
            y = 9;
        }
        if (curr_rtl->type == 5 && curr_rtl->assoc_id != 0) {
            y++;
        }
        if (curr_rtl->exclude_id != 0) {
            y++;
        }
        if (curr_rtl->group_id != 0) {
            y++;
        }
        if (rtl_locked != NULL) {
            y++;
        }
        NuRndrRect2di(0x80, 0x200 - h, 0x1040, ((y + 1) * h * 2) >> 1, 0x20404040, mtls[2]);
        NuQFntSet(system_qfont);
        if (base_rtl != NULL) {
            // STRING: BIONICLE 0x5db3a8
            NuQFntPrintEx(system_qfont, 0x280, 0x200, 0, "RTL Editor %d/%d (Parent %d)", curr_rtl - curr_set->rtls, 128,
                          base_rtl - curr_set->rtls);
        } else {
            // STRING: BIONICLE 0x5db394
            NuQFntPrintEx(system_qfont, 0x280, 0x200, 0, "RTL Editor %d/%d", curr_rtl - curr_set->rtls, 128);
        }
        y = h + 0x200;
        NuQFntPrintEx(system_qfont, 0x280, y, 0, base_rtl != NULL ? "MODE: Alternate Set (DPAD Left to exit)" : "MODE: Normal");
        y += h;
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "POS: %.03f %.03f %.03f", curr_rtl->pos.x, curr_rtl->pos.y, curr_rtl->pos.z);
        y += h;
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "TYPE: %s", type_names[CLAMP(curr_rtl->type, 0, 9)]);
        y += h;
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "RADIUS: %.03f", curr_rtl->r);
        y += h;
        // STRING: BIONICLE 0x5db318
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "FALL OFF: %.03f", curr_rtl->fr);
        y += h;
        // STRING: BIONICLE 0x5db304
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "MULTIPLIER: %.0f", curr_rtl->multiplier);
        y += h;
        // STRING: BIONICLE 0x5db2f0
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "CAST SHADOW: %s", curr_rtl->cast_shadow ?
                      // STRING: BIONICLE 0x5db300
                      "YES" :
                      // STRING: BIONICLE 0x5cebe8
                      "NO");
        y += h;
        // STRING: BIONICLE 0x5db2e0
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "SPECULAR: %s", curr_rtl->has_specular ? "YES" : "NO");
        y += h;
        if (curr_rtl->user_id != 0) {
            // STRING: BIONICLE 0x5db2d0
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "USER ID: (%d)%s", curr_rtl->user_id, userid_names[curr_rtl->user_id]);
            y += h;
        }
        if (curr_rtl->prev_id != -1 || curr_rtl->next_id == -1) {
            // STRING: BIONICLE 0x5db2c0
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "MODIFIER: %s", modifier_names[CLAMP(curr_rtl->modifier_id, 0, modifier_cnt - 1)]);
            y += h;
        }
        if (curr_rtl->type == 5 && curr_rtl->assoc_id != 0) {
            // STRING: BIONICLE 0x5db2b0
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "[HAS ASSOCS]");
            y += h;
        }
        if (curr_rtl->exclude_id != 0) {
            // STRING: BIONICLE 0x5db29c
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "[HAS EXCLUSIONS]");
            y += h;
        }
        if (curr_rtl->group_id != 0) {
            // STRING: BIONICLE 0x5db28c
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "GROUP ID: (%d)", curr_rtl->group_id);
            y += h;
        }
        if (curr_rtl->next_id != -1 && curr_rtl->prev_id == -1) {
            alt_cnt = 0;
            t = curr_rtl;
            do {
                t = &t->owner_array[t->next_id];
                alt_cnt++;
            } while (t->next_id != -1);
            // STRING: BIONICLE 0x5db270
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "[HAS %d ALTERNATE SETTINGS]", alt_cnt);
            y += h;
        }
        if (curr_rtl->prev_id != -1) {
            alt_ix = 0;
            t = curr_rtl;
            do {
                t = &curr_set->rtls[t->prev_id];
                alt_ix++;
            } while (t->prev_id != -1);
            alt_cnt = 0;
            while (t->next_id != -1) {
                t = &curr_set->rtls[t->next_id];
                alt_cnt++;
            }
            // STRING: BIONICLE 0x5db254
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "[ALTERNATE SETTING %d/%d]", alt_ix, alt_cnt);
            /* The next line, **LOCKED**, goes below it (0x4f3253; the PS2's move $20 after the call). */
            y += h;
        }
        if (rtl_locked != NULL && lockflash_rate * 0.5f < lockflash) {
            // STRING: BIONICLE 0x5db248
            NuQFntPrintEx(system_qfont, 0x280, y, 0, "**LOCKED**");
        }
    } else {
        NuRndrRect2di(0x80, 0x200 - h, 0x1040, (h * 4) / 2, 0x20404040, mtls[2]);
        NuQFntSet(system_qfont);
        // STRING: BIONICLE 0x5db23c
        NuQFntPrintEx(system_qfont, 0x280, 0x200, 0, "RTL Editor");
        y = h + 0x200;
        NuQFntPrintEx(system_qfont, 0x280, y, 0, base_rtl != NULL ?
                      // STRING: BIONICLE 0x5db36c
                      "MODE: Alternate Set (DPAD Left to exit)" :
                      // STRING: BIONICLE 0x5db35c
                      "MODE: Normal");
        y += h;
        NuQFntPrintEx(system_qfont, 0x280, y, 0, "POS: %.03f %.03f %.03f", pcpos.x, pcpos.y, pcpos.z);
    }
    if (maxundo != 0) {
        // STRING: BIONICLE 0x5db22c
        NuQFntPrintEx(system_qfont, nurndr_pixel_width << 4, 0x200, 0, "UNDO %d/%d/%d", rtl_undo_cnt, rtl_undo_maxcnt, maxundo);
    }
    edrtlDrawHelp();
}

/* Draws the editor: the 3d overlay and info for the current mode, then its menus. */
// FUNCTION: BIONICLE 0x4f37a0
void edrtlRender(void) {
    NuQFntPushCoordinateSystem(NUQFNT_CSMODE_PS2);
    NuQFntPushPrintMode(2);
    if (rtl_near_clip_at_cursor) {
        usr_cam->nearclip = NuVecDist(&pcpos, (NUVEC *)&usr_cam->mtx._30, NULL) - 1.0f;
    } else {
        usr_cam->nearclip = game_nearclip;
    }
    usr_cam->farclip = game_farclip;
    edcamSet();
    if (edrtl_mode == 0) {
        edrtlDrawLights();
        edrtlDrawCursor();
        edrtlDrawRTLInfo();
        if (rtled_menu_active) {
            NuQFntSetScale(system_qfont, edrtl_text_scale, edrtl_text_scale);
            eduiMenuRender(main_menu);
        }
        if (delete_menu_active) {
            eduiMenuRender(delete_menu);
        }
    } else if (edrtl_mode == 2) {
        edrtlDrawFogs();
        edrtlDrawCursor();
        edrtlDrawFogInfo();
        if (rtled_menu_active) {
            eduiMenuRender(fog_main_menu);
        }
    } else if (edrtl_mode == 1) {
        edrtlDrawCursor();
        edrtlDrawBurnInfo();
        edrtlDrawBurnouts();
        if (edrtl_active_menu != NULL) {
            eduiMenuRender(edrtl_active_menu);
        }
    }
    NuQFntPopCoordinateSystem();
    NuQFntPopPrintMode();
}
