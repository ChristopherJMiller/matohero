#include "numtl.h"

#include "folded.h"
#include "listman.h"
#include "nuanim.h"
#include "nufloat.h"
#include "nurndr.h"
#include "nutex.h"
#include "nutrig.h"

#include <string.h>

/* PC materials (PS2: nu3d/ps2/numtl.c): a static store of materials, one list per render
 * plane sorted by sort priority and texture, the PC's variants of a material (copies made
 * for each set of shader flags it is drawn with, for a forced material over scene
 * geometry of another vertex format), destruction, which takes the variants along, and
 * the frame's render passes and UV animation. Mostly in PC order. */

/* The PC layer (nucore/pc/pcapi_stubs.c, names ours). */
extern int pc_app_active;
extern int pc_unknown_3513db0;
extern int pc_render_flags;
void PCFrameLock(void);
void PCFrameUnlock(void);

/* A material's shader description (kept as ints in NUMTL, see numtl.h). */
#define MTLDESC(mtl) ((NUSHADERMTLDESC *)(mtl)->desc)

#define NUMTL_STORE 1800
#define NUMTL_RENDERPLANES 24
#define NUMTL_SORTPRIS 257

/* An entry of the per-frame render lists: something to draw with a material, sorted by
 * render plane and sort priority (PC; layout and name ours). */
typedef struct numtlrenderitem_s {
    struct numtlrenderitem_s *next;
    NURNDRITEM *item;
    float dist;
    NUMTL *mtl;
} NUMTLRENDERITEM;

// GLOBAL: BIONICLE 0x33a2be0
static NUMTL mtl_store[NUMTL_STORE];

// GLOBAL: BIONICLE 0x337d330
static NUMTL *smlist[NUMTL_RENDERPLANES];

// GLOBAL: BIONICLE 0x337d390
static unsigned char render_plane_order[NUMTL_RENDERPLANES];

// GLOBAL: BIONICLE 0x33803c8
static unsigned char render_plane_ix[NUMTL_RENDERPLANES];

// GLOBAL: BIONICLE 0x337ceb8
static float smtime[NUMTL_RENDERPLANES];

// GLOBAL: BIONICLE 0x348c888
static int initialised;

/* PC state NuMtlInit resets; nothing else references them directly (names ours). */
// GLOBAL: BIONICLE 0x348c894
static int unknown_348c894;

// GLOBAL: BIONICLE 0x348c898
static int unknown_348c898;

// GLOBAL: BIONICLE 0x348c89c
static int unknown_348c89c;

// GLOBAL: BIONICLE 0x348c8a0
static int unknown_348c8a0;

// GLOBAL: BIONICLE 0x348c884
int numtl_renderplane;

/* Materials in use (two counts on PC; names ours). */
// GLOBAL: BIONICLE 0x348c88c
int numtl_count;

// GLOBAL: BIONICLE 0x348c948
int numtl_nmtls;

/* The default materials (the third is PC only; name ours). */
// GLOBAL: BIONICLE 0x35e94a0
NUMTL *numtl_defaultmtl3d;

// GLOBAL: BIONICLE 0x35e94a8
NUMTL *numtl_defaultmtl2d;

// GLOBAL: BIONICLE 0x3601104
NUMTL *numtl_defaultmtl2dblend;

/* The highest store index used so far. */
// GLOBAL: BIONICLE 0x348c958
static int mtl_allocmax;

// GLOBAL: BIONICLE 0x616c10
static int mtl_animation_mask = 0xffffff;

// GLOBAL: BIONICLE 0x616c14
static float mtl_animation_speed_scale = 1.0f;

/* The time UV animations run on, and whether the next NuMtlAnimate clears the shader
 * layers' offsets instead (PC; names ours). */
// GLOBAL: BIONICLE 0x348c970
static float mtl_animation_time;

// GLOBAL: BIONICLE 0x616c38
static int mtl_animation_reset = 1;

/* Sine and cosine of a time in turns through NuTrigTable (65536 units a turn). */
#define ANIM_SIN(x) NuTrigTable[((int)((x) * 65536.0f) >> 1) & 0x7fff]
#define ANIM_COS(x) NuTrigTable[((0x4000 - (int)((x) * -65536.0f)) >> 1) & 0x7fff]

/* The render lists: first and last entry for each render plane and sort priority (the
 * sort priority clamped to -1..255, offset by one). */
// GLOBAL: BIONICLE 0x35f5040
static NUMTLRENDERITEM *rlist_head[NUMTL_RENDERPLANES][NUMTL_SORTPRIS];

// GLOBAL: BIONICLE 0x35fb0a0
static NUMTLRENDERITEM *rlist_tail[NUMTL_RENDERPLANES][NUMTL_SORTPRIS];

/* Render list entries left in the pool, refilled each frame (names ours). */
// GLOBAL: BIONICLE 0x616bc4
int numtl_rlist_nfree = 3000;

/* Set to 0x400 each frame and otherwise unused. */
// GLOBAL: BIONICLE 0x616bc8
static int unknown_616bc8 = 0x400;

/* Whether materials with the top bit of context set get their own passes (never
 * cleared). */
// GLOBAL: BIONICLE 0x616bc0
static int mtl_context_passes = 1;

/* Cleared each frame and otherwise unused. */
// GLOBAL: BIONICLE 0x348c8b0
static int unknown_348c8b0[NUMTL_RENDERPLANES];

/* Set by the item renderer once it has done its once-a-frame setup for an item with a
 * positive sort priority, and for one without; cleared each frame. */
// GLOBAL: BIONICLE 0x348c91c
int numtl_rndr_once_hi;

// GLOBAL: BIONICLE 0x348c920
int numtl_rndr_once_lo;

/* Debug text queued for render plane 16: its print calls are empty on PC, and nothing
 * queues any (PC; layout and names ours). */
typedef struct numtldebugtext_s {
    int x;
    int y;
    int colour;
    int colour2;
    int unknown_10;
    int scale;
    char text[64];
    int font;
} NUMTLDEBUGTEXT;

// GLOBAL: BIONICLE 0x33803e0
static NUMTLDEBUGTEXT debug_text[1]; /* size unknown */

// GLOBAL: BIONICLE 0x348c910
static int debug_ntext;

/* The render list entry pool (PC). */
// GLOBAL: BIONICLE 0x35e94c0
static NUMTLRENDERITEM rlist_pool[3000];

/* Items of materials with fxid 0x90, kept for a later pass (PC; names ours). */
// GLOBAL: BIONICLE 0x3601120
static NUMTLRENDERITEM fx_items[1000];

// GLOBAL: BIONICLE 0x348c95c
int numtl_fx_nitems;

/* A record of the items added while capture_tag is set, linked in order: debug code,
 * nothing sets the tag on PC (names and layout ours). */
typedef struct numtlcapture_s {
    struct numtlcapture_s *next;
    NURNDRITEM *item;
    NUMTL *mtl;
    int tag;
} NUMTLCAPTURE;

// GLOBAL: BIONICLE 0x33803b8
static NUMTLCAPTURE capture[1]; /* size unknown */

// GLOBAL: BIONICLE 0x348c918
static int capture_count;

// GLOBAL: BIONICLE 0x348c940
static int capture_tag;

/* Whether materials cull only while the cull state flag (bit 3 of 0x34b6cdc) is set
 * (PC; PlayLevel sets it; name ours). */
// GLOBAL: BIONICLE 0x348c974
static int mtl_cull_option;

/* Forced z states over the material's, each with its own switch; nothing turns them on
 * (PC; names ours). */
// GLOBAL: BIONICLE 0x348c964
static int mtl_force_zenable;

// GLOBAL: BIONICLE 0x348c968
static int mtl_force_zwrite;

// GLOBAL: BIONICLE 0x348c96c
static int mtl_force_zfunc;

// GLOBAL: BIONICLE 0x616c2c
static int mtl_forced_zenable = 1;

// GLOBAL: BIONICLE 0x616c30
static int mtl_forced_zwrite = 1;

// GLOBAL: BIONICLE 0x616c34
static int mtl_forced_zfunc = 4; /* D3DCMP_LESSEQUAL */

/* The last material's alpha test, reference value (0-255) and fail mode; nothing reads
 * them on PC (names ours). */
// GLOBAL: BIONICLE 0x35e94a4
int numtl_atst;

// GLOBAL: BIONICLE 0x35e94ac
int numtl_aref;

// GLOBAL: BIONICLE 0x3601100
int numtl_afail;

// FUNCTION: BIONICLE 0x540d70
void NuMtlCountRelease(void) {
    numtl_nmtls--;
    numtl_count--;
}

/* Destroys every material in the render plane lists. */
// FUNCTION: BIONICLE 0x540d80
void NuMtlRelease(void) {
    NUMTL *next;
    NUMTL *sm;
    int n;

    for (n = 0; n < NUMTL_RENDERPLANES; n++) {
        sm = smlist[n];
        smlist[n] = NULL;
        while (sm != NULL) {
            next = sm->snext;
            NuMtlDestroy(sm);
            sm = next;
        }
    }
}

/* Puts a material into a render plane's list, before the first one with a higher sort
 * priority and texture. */
// FUNCTION: BIONICLE 0x540dc0
void NuMtlInsert(NUMTL *sm, int renderplane) {
    NUMTL *list;
    NUMTL *last;
    int sid;
    int lsid;

    list = smlist[renderplane];
    last = NULL;
    sm->renderplane = renderplane;
    sm->snext = NULL;
    sm->slast = NULL;
    sid = (sm->sort_pri << 16) + (sm->tid & 0x7fff);
    if (list != NULL) {
        do {
            lsid = (list->sort_pri << 16) + (list->tid & 0x7fff);
            if (lsid >= sid) {
                break;
            }
            last = list;
            list = list->snext;
        } while (list != NULL);
        if (last != NULL) {
            sm->slast = last;
            sm->snext = last->snext;
            last->snext = sm;
            goto linked;
        }
    }
    sm->snext = smlist[renderplane];
    smlist[renderplane] = sm;
linked:
    if (sm->snext != NULL) {
        sm->snext->slast = sm;
    }
}

/* Takes a material out of its render plane's list. */
// FUNCTION: BIONICLE 0x540e60
void NuMtlRemove(NUMTL *mtl) {
    int i;

    if (mtl->slast != NULL) {
        mtl->slast->snext = mtl->snext;
        if (mtl->snext != NULL) {
            mtl->snext->slast = mtl->slast;
        }
    } else {
        for (i = 0; i < NUMTL_RENDERPLANES; i++) {
            if (smlist[i] == mtl) {
                smlist[i] = smlist[i]->snext;
                if (smlist[i] != NULL) {
                    smlist[i]->slast = NULL;
                }
            }
        }
    }
}

/* Keeps an item for the fx pass, unless that is off (name ours). */
// FUNCTION: BIONICLE 0x540f20
void NuMtlAddFxItem(NUMTL *mtl, NURNDRITEM *item) {
    if (numtl_fx_nitems != 1000 && !NuRndrFxItemsDisabled()) {
        fx_items[numtl_fx_nitems].item = item;
        fx_items[numtl_fx_nitems].mtl = mtl;
        numtl_fx_nitems++;
    }
}

/* Adds a material to render plane 0 (the PS2 uses numtl_renderplane). */
// FUNCTION: BIONICLE 0x540f60
void NuMtlAdd(NUMTL *mtl) {
    mtl->next = NULL;
    NuMtlInsert(mtl, 0);
}

// FUNCTION: BIONICLE 0x540f80
void NuMtlAddEx(NUMTL *mtl, int renderplane) {
    mtl->next = NULL;
    mtl->fb_mask = mtl->attrib.fill ? 0 : 0xff000000;
    NuMtlInsert(mtl, renderplane);
}

/* Appends an entry to its material's render list (name ours). */
// FUNCTION: BIONICLE 0x540fc0
void NuMtlRenderListAdd(NUMTLRENDERITEM *item) {
    NUMTL *mtl;
    int pri;

    mtl = item->mtl;
    pri = mtl->sort_pri + 1;
    if (pri >= NUMTL_SORTPRIS) {
        pri = NUMTL_SORTPRIS - 1;
    } else if (pri < 0) {
        pri = 0;
    }
    if (rlist_head[mtl->renderplane][pri] != NULL) {
        rlist_tail[mtl->renderplane][pri]->next = item;
    } else {
        rlist_head[mtl->renderplane][pri] = item;
    }
    rlist_tail[mtl->renderplane][pri] = item;
    item->next = NULL;
}

/* Prints the queued debug text after render plane 16 (name ours). */
// FUNCTION: BIONICLE 0x541040
static void NuMtlRenderDebugText(int renderplane) {
    NUMTLDEBUGTEXT *t;
    int i;

    if (renderplane == 16) {
        for (i = 0; i < debug_ntext; i++) {
            t = &debug_text[i];
            NuEmptyFolded(t->font);
            NuEmptyFolded(t->colour, t->colour2);
            NuEmptyFolded(t->scale);
            NuEmptyFolded(t->x << 4, t->y << 3, t->unknown_10, t->text);
        }
        debug_ntext = 0;
    }
}

/* Animates the UV offsets of every material in the render plane lists: a shader
 * description's four layers, or the PS2-style fields of a material without one.
 * Effective: the loop's end, &smlist[24], names whichever global follows smlist. */
// FUNCTION: BIONICLE 0x5410b0
void NuMtlAnimate(float timestep) {
    NUSHADERLAYERANIM *anim;
    NUMTL *mtl;
    float t;
    float ou;
    float ov;
    int rp;
    int i;

    if (NuIsPaused()) {
        timestep = 0.0f;
    }
    mtl_animation_time += timestep;
    for (rp = 0; rp < NUMTL_RENDERPLANES; rp++) {
        for (mtl = smlist[rp]; mtl != NULL; mtl = mtl->snext) {
            if (mtl->unknown_b4) {
                if (mtl_animation_reset) {
                    for (i = 0; i < 4; i++) {
                        MTLDESC(mtl)->layer_uv[i][0] = 0.0f;
                        MTLDESC(mtl)->layer_uv[i][1] = 0.0f;
                    }
                } else {
                    for (i = 0; i < 4; i++) {
                        if (MTLDESC(mtl)->layer_tid[i] == -1) {
                            continue;
                        }
                        anim = &MTLDESC(mtl)->anim.layer[i];
                        switch (anim->uanmmode) {
                        case 2:
                            t = MTLDESC(mtl)->layer_uv[i][0] + timestep * anim->su;
                            MTLDESC(mtl)->layer_uv[i][0] = t;
                            MTLDESC(mtl)->layer_uv[i][0] = t - NuFloor(t);
                            break;
                        case 3:
                            MTLDESC(mtl)->layer_uv[i][0] = -(ANIM_SIN(mtl_animation_time * anim->su) * anim->du);
                            break;
                        case 4:
                            MTLDESC(mtl)->layer_uv[i][0] = -(ANIM_COS(mtl_animation_time * anim->su) * anim->du);
                            break;
                        case 1:
                            MTLDESC(mtl)->layer_uv[i][0] = anim->du;
                            break;
                        default:
                            MTLDESC(mtl)->layer_uv[i][0] = 0.0f;
                            break;
                        }
                        switch (anim->vanmmode) {
                        case 2:
                            t = MTLDESC(mtl)->layer_uv[i][1] + timestep * anim->sv;
                            MTLDESC(mtl)->layer_uv[i][1] = t;
                            MTLDESC(mtl)->layer_uv[i][1] = t - NuFloor(t);
                            break;
                        case 3:
                            MTLDESC(mtl)->layer_uv[i][1] = ANIM_SIN(mtl_animation_time * anim->sv) * anim->dv;
                            break;
                        case 4:
                            MTLDESC(mtl)->layer_uv[i][1] = ANIM_COS(mtl_animation_time * anim->sv) * anim->dv;
                            break;
                        case 1:
                            MTLDESC(mtl)->layer_uv[i][1] = anim->dv;
                            break;
                        default:
                            MTLDESC(mtl)->layer_uv[i][1] = 0.0f;
                            break;
                        }
                    }
                }
            } else {
                switch (mtl->uanmmode) {
                case 1:
                    mtl->uoffset = mtl->du;
                    break;
                case 2:
                    ou = mtl->du + timestep * mtl->su;
                    mtl->du = ou;
                    mtl->uoffset = mtl->du = ou - NuFloor(ou);
                    break;
                case 3:
                    mtl->uoffset = ANIM_SIN(mtl_animation_time * mtl->su) * mtl->du;
                    break;
                case 4:
                    mtl->uoffset = ANIM_COS(mtl_animation_time * mtl->su) * mtl->du;
                    break;
                default:
                    mtl->uoffset = mtl->du = 0.0f;
                    break;
                }
                switch (mtl->vanmmode) {
                case 1:
                    mtl->voffset = mtl->dv;
                    break;
                case 2:
                    ov = mtl->dv + timestep * mtl->sv;
                    mtl->dv = ov;
                    mtl->voffset = mtl->dv = ov - NuFloor(ov);
                    break;
                case 3:
                    mtl->voffset = ANIM_SIN(mtl_animation_time * mtl->sv) * mtl->dv;
                    break;
                case 4:
                    mtl->voffset = ANIM_COS(mtl_animation_time * mtl->sv) * mtl->dv;
                    break;
                default:
                    mtl->voffset = mtl->dv = 0.0f;
                    break;
                }
            }
        }
    }
    mtl_animation_reset = 0;
}

// FUNCTION: BIONICLE 0x5414d0
void NuMtlAnimateSetMask(int mask) {
    mtl_animation_mask = mask;
}

// FUNCTION: BIONICLE 0x5414e0
void NuMtlAnimateSetSpeedScale(float scale) {
    mtl_animation_speed_scale = scale;
}

/* Unhooks the material chained after host (the PC doesn't free it). */
// FUNCTION: BIONICLE 0x5414f0
void NuMtlDetachMtl(NUMTL *host) {
    host->next = host->next->next;
}

/* Sets the render plane new materials go to; returns the old one. */
// FUNCTION: BIONICLE 0x541500
int NuMtlSetCurrentRenderPlane(int renderplane) {
    int rv;

    rv = numtl_renderplane;
    numtl_renderplane = renderplane;
    return rv;
}

/* Sets Direct3D's alpha test from the material's PS2 test (attrib.atst: never, always,
 * less, less-equal, equal, greater-equal, greater, not-equal) and reference value
 * (name ours). */
// FUNCTION: BIONICLE 0x541510
void NuMtlSetAlphaTest(NUMTL *mtl) {
    if (mtl->attrib.atst != 1) {
        d3dSetRenderState(15, 1); /* D3DRS_ALPHATESTENABLE */
        if (mtl->attrib.atst == 1) {
            d3dSetRenderState(25, 8); /* D3DRS_ALPHAFUNC, D3DCMP_ALWAYS */
        } else if (mtl->attrib.atst == 0) {
            d3dSetRenderState(25, 1);
        } else if (mtl->attrib.atst == 3) {
            d3dSetRenderState(25, 4);
        } else if (mtl->attrib.atst == 4) {
            d3dSetRenderState(25, 3);
        } else if (mtl->attrib.atst == 5) {
            d3dSetRenderState(25, 7);
        } else if (mtl->attrib.atst == 6) {
            d3dSetRenderState(25, 5);
        } else if (mtl->attrib.atst == 7) {
            d3dSetRenderState(25, 6);
        } else if (mtl->attrib.atst == 2) {
            d3dSetRenderState(25, 2);
        }
        d3dSetRenderState(24, mtl->attrib.aref * 2); /* D3DRS_ALPHAREF */
    } else {
        d3dSetRenderState(15, 0);
    }
}

/* Sets up the pass for the pixels that fail the alpha test: the inverse comparison, and
 * which buffers they still write (attrib.afail: keep, frame buffer only, z only, colour
 * only; name ours). */
// FUNCTION: BIONICLE 0x5415b0
void NuMtlSetAlphaFail(NUMTL *mtl) {
    if (mtl->attrib.atst == 1) {
        return;
    }
    if (mtl->attrib.atst == 0) {
        d3dSetRenderState(25, 8);
    } else if (mtl->attrib.atst == 3) {
        d3dSetRenderState(25, 5);
    } else if (mtl->attrib.atst == 4) {
        d3dSetRenderState(25, 6);
    } else if (mtl->attrib.atst == 5) {
        d3dSetRenderState(25, 2);
    } else if (mtl->attrib.atst == 6) {
        d3dSetRenderState(25, 4);
    } else if (mtl->attrib.atst == 7) {
        d3dSetRenderState(25, 3);
    } else if (mtl->attrib.atst == 2) {
        d3dSetRenderState(25, 7);
    }
    if (mtl->attrib.afail == 0) {
        d3dSetRenderState(168, 0); /* D3DRS_COLORWRITEENABLE */
        d3dSetRenderState(14, 0); /* D3DRS_ZWRITEENABLE */
    } else if (mtl->attrib.afail == 1) {
        d3dSetRenderState(14, 0);
    } else if (mtl->attrib.afail == 2) {
        d3dSetRenderState(168, 0);
        d3dSetRenderState(14, 1);
    } else if (mtl->attrib.afail == 3) {
        d3dSetRenderState(168, 7);
        d3dSetRenderState(14, 0);
    }
}

/* Sets the Direct3D render states for drawing with a material: blending from
 * attrib.alpha (fog goes black for the additive modes), culling, the z test and the
 * alpha test values. NULL sets plain opaque drawing (name ours). */
// FUNCTION: BIONICLE 0x541a20
void NuMtlSetRenderStates(NUMTL *mtl) {
    if (mtl == NULL) {
        d3dSetRenderState(27, 0); /* D3DRS_ALPHABLENDENABLE */
        d3dSetRenderState(15, 0); /* D3DRS_ALPHATESTENABLE */
        d3dSetRenderState(7, 1); /* D3DRS_ZENABLE */
        d3dSetRenderState(14, 1); /* D3DRS_ZWRITEENABLE */
        d3dSetRenderState(23, 4); /* D3DRS_ZFUNC, D3DCMP_LESSEQUAL */
        return;
    }
    /* D3DRS_SRCBLEND (19), D3DRS_DESTBLEND (20) and D3DRS_BLENDOP (171) */
    if (mtl->attrib.alpha == 0) {
        d3dSetRenderState(27, 0);
        d3dSetRenderState(19, 2); /* D3DBLEND_ONE */
        d3dSetRenderState(20, 1); /* D3DBLEND_ZERO */
        NuRndrFogRestore();
    } else if (mtl->attrib.alpha == 1) {
        d3dSetRenderState(27, 1);
        d3dSetRenderState(171, 1); /* D3DBLENDOP_ADD */
        d3dSetRenderState(19, 5); /* D3DBLEND_SRCALPHA */
        d3dSetRenderState(20, 6); /* D3DBLEND_INVSRCALPHA */
        NuRndrFogRestore();
    } else if (mtl->attrib.alpha == 2) {
        d3dSetRenderState(27, 1);
        d3dSetRenderState(171, 1);
        d3dSetRenderState(19, 5);
        d3dSetRenderState(20, 2);
        NuRndrFogBlack();
    } else if (mtl->attrib.alpha == 3) {
        d3dSetRenderState(27, 1);
        d3dSetRenderState(171, 3); /* D3DBLENDOP_REVSUBTRACT */
        d3dSetRenderState(19, 5);
        d3dSetRenderState(20, 2);
        NuRndrFogBlack();
    } else if (mtl->attrib.alpha == 6) {
        d3dSetRenderState(27, 1);
        d3dSetRenderState(171, 1);
        d3dSetRenderState(19, 9); /* D3DBLEND_DESTCOLOR */
        d3dSetRenderState(20, 5);
        NuRndrFogBlack();
    } else if (mtl->attrib.alpha == 5) {
        d3dSetRenderState(27, 1);
        d3dSetRenderState(171, 3);
        d3dSetRenderState(19, 1);
        d3dSetRenderState(20, 6);
        NuRndrFogBlack();
    } else if (mtl->attrib.alpha == 4) {
        d3dSetRenderState(27, 1);
        d3dSetRenderState(171, 1);
        d3dSetRenderState(19, 5);
        d3dSetRenderState(20, 2);
        NuRndrFogBlack();
    } else if (mtl->attrib.alpha == 10) {
        d3dSetRenderState(27, 0);
        d3dSetRenderState(19, 2);
        d3dSetRenderState(20, 1);
        NuRndrFogRestore();
    } else if (mtl->attrib.alpha == 13) {
        d3dSetRenderState(27, 1);
        d3dSetRenderState(171, 1);
        d3dSetRenderState(19, 2);
        d3dSetRenderState(20, 2);
        NuRndrFogBlack();
    }
    d3dSetRenderState(15, 0);
    /* D3DRS_CULLMODE (22): D3DCULL_NONE, CW, CCW */
    if (mtl_cull_option) {
        if (mtl->attrib.cull != 2 && (pc_render_flags & 8)) {
            if (mtl->attrib.cull == 1) {
                d3dSetRenderState(22, 2);
            } else {
                d3dSetRenderState(22, 3);
            }
        } else {
            d3dSetRenderState(22, 1);
        }
    } else if (mtl->attrib.cull == 0) {
        d3dSetRenderState(22, 3);
    } else if (mtl->attrib.cull == 1) {
        d3dSetRenderState(22, 2);
    } else {
        d3dSetRenderState(22, 1);
    }
    if (mtl->attrib.zmode == 0) {
        d3dSetRenderState(7, 1);
        d3dSetRenderState(14, 1);
        d3dSetRenderState(23, 4);
    } else if (mtl->attrib.zmode == 1) {
        d3dSetRenderState(7, 1);
        d3dSetRenderState(14, 0);
        d3dSetRenderState(23, 4);
    } else if (mtl->attrib.zmode == 2) {
        d3dSetRenderState(7, 1);
        d3dSetRenderState(14, 1);
        d3dSetRenderState(23, 8); /* D3DCMP_ALWAYS */
    } else if (mtl->attrib.zmode == 3) {
        d3dSetRenderState(7, 0);
        d3dSetRenderState(14, 0);
        d3dSetRenderState(23, 8);
    }
    if (mtl_force_zenable) {
        d3dSetRenderState(7, mtl_forced_zenable);
    }
    if (mtl_force_zwrite) {
        d3dSetRenderState(14, mtl_forced_zwrite);
    }
    if (mtl_force_zfunc) {
        d3dSetRenderState(23, mtl_forced_zfunc);
    }
    numtl_atst = mtl->attrib.atst;
    numtl_aref = mtl->attrib.aref * 2;
    numtl_afail = mtl->attrib.afail;
}

/* Draws the render list entries from first to last (flat indices into the lists:
 * render plane * 257 + sort priority), then empties them, all but the last. A material
 * with the top bit of its context set gets its own pass when context & 3 is 0 (no alpha
 * test, z writes from bit 2) or 1 (its alpha test, z writes on); the rest draw with
 * their alpha test, then again for the pixels that failed it (name ours). 95%: the
 * original masks bit 2 before shifting it down, where ours shifts then masks
 * (docs/matching.md, open questions). Round 69: a signed char operand with `!= 0`
 * keeps the mask first (`and eax,edi; shr eax,2` at 0x541d96); what is left is three
 * `and r,0x700000` that reccmp names as an address. */
// FUNCTION: BIONICLE 0x541d00
void NuMtlRenderSorted(int first, int last) {
    NUMTLRENDERITEM *item;
    int saved;
    int saved2;
    int pass;
    int i;

    if (pc_app_active) {
        for (i = first; i <= last; i++) {
            for (item = rlist_head[0][i]; item != NULL; item = item->next) {
                if (mtl_context_passes && (item->mtl->context & 0x80)) {
                    pass = item->mtl->context & 3;
                } else {
                    pass = -1;
                }
                if (pass == 0) {
                    NuMtlSetRenderStates(item->mtl);
                    NuTexSetMtl(item->mtl);
                    d3dSetRenderState(15, 0); /* D3DRS_ALPHATESTENABLE */
                    d3dGetRenderState(14, &saved); /* D3DRS_ZWRITEENABLE */
                    d3dSetRenderState(14, (item->mtl->context & 4) != 0);
                    NuRndrItem(item->item);
                    d3dSetRenderState(14, saved);
                    continue;
                }
                if (pass == 1) {
                    NuMtlSetRenderStates(item->mtl);
                    NuTexSetMtl(item->mtl);
                    NuMtlSetAlphaTest(item->mtl);
                    d3dSetRenderState(24, item->mtl->attrib.aref); /* D3DRS_ALPHAREF */
                    d3dGetRenderState(14, &saved);
                    d3dSetRenderState(14, 1);
                    NuRndrItem(item->item);
                    d3dSetRenderState(14, saved);
                    continue;
                }
                NuMtlSetRenderStates(item->mtl);
                NuTexSetMtl(item->mtl);
                if (item->mtl->attrib.atst != 1 && item->item->type != 4) {
                    NuMtlSetAlphaTest(item->mtl);
                }
                if (item->mtl->attrib.alpha == 10) {
                    if (item->mtl->attrib.atst == 1) {
                        d3dSetRenderState(15, 1);
                        d3dSetRenderState(25, 7); /* D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL */
                        d3dSetRenderState(24, 0x80);
                    }
                    d3dGetRenderState(14, &saved);
                    d3dSetRenderState(14, 1);
                    NuRndrItem(item->item);
                    d3dSetRenderState(14, saved);
                } else {
                    NuRndrItem(item->item);
                    if (item->mtl->attrib.atst != 1 && item->item->type != 4) {
                        d3dGetRenderState(168, &saved); /* D3DRS_COLORWRITEENABLE */
                        d3dGetRenderState(14, &saved2);
                        NuMtlSetAlphaFail(item->mtl);
                        NuRndrItem(item->item);
                        d3dSetRenderState(168, saved);
                        d3dSetRenderState(14, saved2);
                    }
                }
            }
        }
    }
    for (i = first; i < last; i++) {
        rlist_head[0][i] = NULL;
    }
}

/* Draws the render items each material of a render plane holds itself, and empties
 * their lists (name ours). */
// FUNCTION: BIONICLE 0x542320
void NuMtlRenderItems(int renderplane) {
    NURNDRITEM *item;
    NUMTL *mtl;

    d3dSetRenderState(15, 0); /* D3DRS_ALPHATESTENABLE */
    d3dSetRenderState(7, 1); /* D3DRS_ZENABLE */
    d3dSetRenderState(14, 1); /* D3DRS_ZWRITEENABLE */
    for (mtl = smlist[renderplane]; mtl != NULL; mtl = mtl->snext) {
        if (mtl->rs != NULL) {
            item = mtl->rs;
            NuTexSetMtl(mtl);
            NuMtlSetRenderStates(mtl);
            while (item != NULL) {
                NuRndrItem(item);
                item = item->next;
            }
            mtl->rs = NULL;
        }
    }
}

/* Draws the frame's materials, render planes 0 to 15, then the PC's end-of-scene passes,
 * and resets the render lists (name ours; PS2 NuRndrEndScene builds its render list with
 * NuMtlBuildRenderList instead). */
// FUNCTION: BIONICLE 0x542390
void NuMtlRender(void) {
    int fog;
    int rp;
    int i;

    for (i = 0; i < 8; i++) {
        d3dSetSamplerState(i, 1, 3); /* D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP */
        d3dSetSamplerState(i, 2, 3); /* D3DSAMP_ADDRESSV */
        d3dSetSamplerState(i, 5, 2); /* D3DSAMP_MAGFILTER, D3DTEXF_LINEAR */
        d3dSetSamplerState(i, 6, 2); /* D3DSAMP_MINFILTER */
        d3dSetSamplerState(i, 7, 2); /* D3DSAMP_MIPFILTER */
    }
    NuRndrFlushVerts();
    NuRndrUpdateEnvRotation();
    for (rp = 0; rp < 16; rp++) {
        NuMtlRenderItems(rp);
        NuMtlRenderSorted(rp * NUMTL_SORTPRIS, rp * NUMTL_SORTPRIS + NUMTL_SORTPRIS - 1);
        NuMtlRenderDebugText(rp);
    }
    fog = NuRndrFogEnable(0);
    PCFrameLock();
    NuRndrQueueDraw();
    NuRndrStencilShadows();
    NuRndrFogEnable(fog);
    NuRndrFlushPrims();
    fog = NuRndrFogEnable(0);
    NuEmptyFolded();
    NuRndrQueueDrawScreen();
    PCFrameUnlock();
    NuRndrFogEnable(fog);
    memset(unknown_348c8b0, 0, sizeof(unknown_348c8b0));
    memset(rlist_head, 0, sizeof(rlist_head));
    unknown_616bc8 = 0x400;
    numtl_rlist_nfree = 3000;
    numtl_rndr_once_hi = 0;
    numtl_rndr_once_lo = 0;
}

/* A material in a caller's buffer, outside the store (only one; cnt and buffend aren't
 * used on PC). */
// FUNCTION: BIONICLE 0x541f70
NUMTL *NuMtlCreateBuff(int cnt, VARIPTR *buff, VARIPTR buffend) {
    NUMTL *mtl;

    mtl = (NUMTL *)((buff->intaddr + 15) & ~15);
    buff->intaddr = ((buff->intaddr + 15) & ~15) + sizeof(NUMTL);
    memset(mtl, 0, sizeof(NUMTL));
    mtl->intalloc = 0;
    mtl->attrib.afail = 3;
    mtl->attrib.shade = 1;
    mtl->attrib.filter = 1;
    mtl->attrib.fill = 0;
    mtl->attrib.atst = 5;
    mtl->attrib.aref = 127;
    mtl->alpha = 1.0f;
    mtl->K = -90;
    mtl->L = 0;
    mtl->du = 0.0f;
    mtl->dv = 0.0f;
    mtl->su = 0.0f;
    mtl->sv = 0.0f;
    mtl->sort_pri = 0x7fff;
    mtl->fb_mask = 0xff000000;
    mtl->fxid = 0;
    mtl->special_id = 0;
    mtl->next = NULL;
    NuMtlInsert(mtl, 0);
    NuMtlShaderDescInit(mtl, 0);
    return mtl;
}

/* Clears the store and the render plane lists (destroying what's left on a second
 * call), restores the render plane order and makes the default materials. 59%: the
 * original zeroes smlist from a fresh register where ours reuses the memset's eax
 * (docs/matching.md, open questions). Round 69: the second loop's counter is zeroed
 * before the first loop, which has its own counter (the PS2 has one loop and one n):
 * eax stays live from 0x542192 to 0x5422d0, so both zero stores take fresh registers
 * (xor ecx,ecx; xor edx,edx at 0x5421a0). */
// FUNCTION: BIONICLE 0x542180
void NuMtlInit(void) {
    int n;
    int i;

    if (initialised) {
        NuMtlRelease();
    }
    memset(mtl_store, 0, sizeof(mtl_store));
    n = 0;
    for (i = 0; i < NUMTL_RENDERPLANES; i++) {
        smlist[i] = NULL;
        smtime[i] = 0.0f;
    }
    numtl_nmtls = 0;
    for (; n < NUMTL_RENDERPLANES; n++) {
        render_plane_order[n] = n;
        render_plane_ix[n] = n;
    }
    initialised = 1;
    unknown_348c89c = 0;
    unknown_348c8a0 = 0;
    NuMtlCreateDefault();
    memset(rlist_head, 0, sizeof(rlist_head));
    unknown_348c894 = 0;
    unknown_348c898 = 0;
}

/* Sets up a material's shader description: from its texture, or from its diffuse colour
 * (PS2 scale, 128 = 1.0) when it has none (name ours). */
// FUNCTION: BIONICLE 0x541680
void NuMtlShaderDescInit(NUMTL *mtl, int flags) {
    if (mtl->unknown_b4) {
        NuShaderMtlDescInit(MTLDESC(mtl));
        if (mtl->tid != 0) {
            MTLDESC(mtl)->unknown_004 = 1;
            MTLDESC(mtl)->unknown_0a8 = 1;
            mtl->shader_flags = (mtl->shader_flags & ~0x3000) | 0x800;
        } else {
            MTLDESC(mtl)->unknown_014 = ((((0xffffff00 | (unsigned char)(int)(mtl->diffuse.b * 128.0f)) << 8) | (unsigned char)(int)(mtl->diffuse.g * 128.0f)) << 8) | (unsigned char)(int)(mtl->diffuse.r * 128.0f);
        }
        if (!flags) {
            mtl->shader_flags |= 0x40000;
        }
    }
}

// FUNCTION: BIONICLE 0x541670
void NuMtlSetCullOption(int enable) {
    mtl_cull_option = enable;
}

/* Rebuilds a material's PC shader from its description (name ours). */
// FUNCTION: BIONICLE 0x541740
void NuMtlShaderUpdate(NUMTL *mtl) {
    if (mtl->unknown_b4) {
        PCFrameLock();
        if (mtl->shader != 0) {
            NuPCShaderRelease(mtl->shader);
        }
        mtl->shader = NuPCShaderCreate(MTLDESC(mtl), mtl);
        mtl->unknown_210 = NuPCShaderLookup(mtl->shader_flags);
        PCFrameUnlock();
    }
}

/* Replaces the material's shader description, if it has one. */
// FUNCTION: BIONICLE 0x5417a0
void NuMtlSetShaderDescPS(NUMTL *mtl, NUSHADERMTLDESC *desc) {
    if (mtl->unknown_b4) {
        *MTLDESC(mtl) = *desc;
    }
}

/* Takes cnt materials from the store, each linked to the one made before it through
 * next, and returns the last. */
// FUNCTION: BIONICLE 0x5417d0
NUMTL *NuMtlCreateEx(int cnt, int renderplane) {
    NUMTL *sm;
    NUMTL *prev;
    int i;
    int ix;

    sm = NULL;
    prev = NULL;
    for (i = 0; i < cnt; i++) {
        for (ix = 0; ix < NUMTL_STORE; ix++) {
            if (!mtl_store[ix].used) {
                if (ix > mtl_allocmax) {
                    mtl_allocmax = ix;
                }
                goto init;
            }
        }
        ix = NUMTL_STORE;
    init:
        sm = &mtl_store[ix];
        memset(sm, 0, sizeof(NUMTL));
        sm->used = 1;
        sm->alpha = 1.0f;
        sm->attrib.filter = 2;
        sm->attrib.atst = 5;
        sm->attrib.aref = 127;
        sm->attrib.afail = 3;
        NuMtlInsert(sm, renderplane);
        sm->next = prev;
        prev = sm;
        numtl_count++;
        numtl_nmtls++;
        NuMtlShaderDescInit(sm, 0);
    }
    return sm;
}

// FUNCTION: BIONICLE 0x5418b0
NUMTL *NuMtlCreate(int cnt) {
    return NuMtlCreateEx(cnt, numtl_renderplane);
}

/* Re-sorts a material into its render plane's list and rebuilds its shader. */
// FUNCTION: BIONICLE 0x5418d0
void NuMtlUpdate(NUMTL *mtl) {
    NuMtlRemove(mtl);
    NuMtlInsert(mtl, mtl->renderplane);
    NuMtlShaderUpdate(mtl);
}

/* Queues an item to draw with a material: in the render list for its render plane and
 * sort priority, and in the fx list as well for fxid 0x90 (name ours). */
// FUNCTION: BIONICLE 0x541900
void NuMtlAddRndrItem(NUMTL *mtl, NURNDRITEM *item) {
    NUMTLRENDERITEM *entry;
    NUMTLCAPTURE *c;

    if (item->unknown_20 != NULL && item->unknown_20->mtl != mtl && item->unknown_34 != NULL) {
        item->unknown_34->mtl = mtl;
    } else {
        item->unknown_34->mtl = NULL;
    }
    if (pc_unknown_3513db0 && mtl->fxid == 0x90) {
        NuMtlAddFxItem(mtl, item);
    }
    if (capture_tag) {
        c = &capture[capture_count];
        c->item = item;
        c->mtl = mtl;
        c->tag = capture_tag;
        if (capture_count) {
            capture[capture_count - 1].next = c;
        }
        capture_count++;
    } else if (numtl_rlist_nfree) {
        numtl_rlist_nfree--;
        entry = &rlist_pool[numtl_rlist_nfree];
        entry->item = item;
        entry->mtl = mtl;
        entry->dist = NuRndrItemDistance(item);
        NuMtlRenderListAdd(entry);
    }
}

/* NuMtlAddRndrItem for items that take the material's two bytes at 0x24 (name ours). */
// FUNCTION: BIONICLE 0x5419c0
void NuMtlAddRndrItemEx(NUMTL *mtl, NURNDRITEM *item) {
    NUMTLRENDERITEM *entry;

    if (numtl_rlist_nfree) {
        item->unknown_18 = mtl->unknown_24;
        item->unknown_1a = mtl->unknown_25;
        numtl_rlist_nfree--;
        entry = &rlist_pool[numtl_rlist_nfree];
        entry->item = item;
        entry->mtl = mtl;
        entry->dist = NuRndrItemDistance(item);
        NuMtlRenderListAdd(entry);
    }
}

/* A variant (name and layout ours). */
typedef struct numtlvariant_s {
    NUMTL *mtl;
    NUMTL *forced;
    int shader;
} NUMTLVARIANT;

// GLOBAL: BIONICLE 0x348c978
static NULSTHDR *mtl_variants;

// FUNCTION: BIONICLE 0x542490
void NuMtlVariantsInit(int count, VARIPTR *buff, VARIPTR *buffend) {
    mtl_variants = NuLstCreateBuff(count, sizeof(NUMTLVARIANT), buff, *buffend, 16);
}

/* The variant of forced for a vertex shader, or NULL. */
// FUNCTION: BIONICLE 0x5424c0
NUMTL *NuMtlFindVariant(NUMTL *forced, unsigned int shader) {
    NUMTLVARIANT *v;

    for (v = (NUMTLVARIANT *)NuLstGetNext(mtl_variants, NULL); v != NULL; v = (NUMTLVARIANT *)NuLstGetNext(mtl_variants, (NULNKHDR *)v)) {
        if (v->forced == forced && v->mtl->shader_flags == shader) {
            return v->mtl;
        }
    }
    return NULL;
}

/* Makes the variants of forced for n vertex shaders that it doesn't have yet. Variadic:
 * the game's callers pass three arguments and NuMtlGetForcedVariant a fourth (the address
 * of its list cursor, 0x54262f-0x54263e), which nothing here reads. */
// FUNCTION: BIONICLE 0x542510
void NuMtlCreateVariants(NUMTL *forced, unsigned int *shaders, int n, ...) {
    NUMTLVARIANT *v;
    NUMTL *snext;
    NUMTL *slast;

    for (; n > 0; n--, shaders++) {
        if (NuMtlFindVariant(forced, *shaders) == NULL) {
            v = (NUMTLVARIANT *)NuLstAlloc(mtl_variants);
            v->mtl = NuMtlCreate(1);
            v->forced = forced;
            v->shader = *shaders;
            slast = v->mtl->slast;
            snext = v->mtl->snext;
            *v->mtl = *forced;
            v->mtl->shader = 0;
            v->mtl->slast = slast;
            v->mtl->snext = snext;
            v->mtl->used = 1;
            v->mtl->shader_flags = *shaders;
            v->mtl->unknown_210 = NuPCShaderLookup(v->mtl->shader_flags);
            NuMtlUpdate(v->mtl);
        }
    }
}

/* The variant of forced for mtl's vertex shader, made if needed. The original stores
 * the loop variable to its stack slot after each NuLstGetNext (0x5425fd, 0x542629), since
 * its address is passed to NuMtlCreateVariants afterwards: through the ellipsis, so MSVC
 * cannot tell that the callee never reads it (with a named fourth parameter it sees the
 * body in this file and drops the stores). */
// FUNCTION: BIONICLE 0x5425e0
NUMTL *NuMtlGetForcedVariant(NUMTL *mtl, NUMTL *forced) {
    NUMTLVARIANT *v;

    for (v = (NUMTLVARIANT *)NuLstGetNext(mtl_variants, NULL); v != NULL; v = (NUMTLVARIANT *)NuLstGetNext(mtl_variants, (NULNKHDR *)v)) {
        if (v->forced == forced && v->mtl->shader_flags == mtl->shader_flags) {
            return v->mtl;
        }
    }
    NuMtlCreateVariants(forced, &mtl->shader_flags, 1, &v);
    return NuMtlFindVariant(forced, mtl->shader_flags);
}

/* The variant of forced for a vertex shader, or forced itself. */
// FUNCTION: BIONICLE 0x542660
NUMTL *NuMtlGetVariant(NUMTL *forced, unsigned int shader) {
    NUMTLVARIANT *v;

    for (v = (NUMTLVARIANT *)NuLstGetNext(mtl_variants, NULL); v != NULL; v = (NUMTLVARIANT *)NuLstGetNext(mtl_variants, (NULNKHDR *)v)) {
        if (v->forced == forced && v->mtl->shader_flags == shader) {
            return v->mtl;
        }
    }
    return forced;
}

/* Releases one material: its texture, its geometry and its place in the material list
 * (the PS2's NuMtlDestroy; name ours). */
// FUNCTION: BIONICLE 0x5426b0
static void MtlDestroy(NUMTL *mtl) {
    NUMTLGEOMREF *ref;

    if (mtl->tid != 0) {
        NuTexUnRef(mtl->tid);
    }
    if (mtl->unknown_08 != NULL) {
        NuPCGeomRelease(mtl->unknown_08->geom);
    }
    if (mtl->unknown_0c != NULL) {
        NuPCGeomRelease(mtl->unknown_0c->geom);
    }
    for (ref = mtl->unknown_10; ref != NULL; ref = ref->next) {
        NuPCGeomRelease(ref->geom);
    }
    NuMtlRemove(mtl);
    mtl->used = 0;
    NuMtlCountRelease();
}

/* Destroys a material and its variants. */
// FUNCTION: BIONICLE 0x542720
void NuMtlDestroy(NUMTL *mtl) {
    NUMTLVARIANT *v;
    NUMTLVARIANT *next;

    MtlDestroy(mtl);
    for (v = (NUMTLVARIANT *)NuLstGetNext(mtl_variants, NULL); v != NULL; v = next) {
        next = (NUMTLVARIANT *)NuLstGetNext(mtl_variants, (NULNKHDR *)v);
        if (v->forced == mtl) {
            MtlDestroy(v->mtl);
            NuLstFree((NULNKHDR *)v);
        }
    }
}

/* The default materials: 3D in white, 2D in black without culling or z writes, and a
 * blended 2D one that ignores z (PS2 colours and modes differ). The second block sets
 * the 3D material's K and L again rather than the 2D one's. */
// FUNCTION: BIONICLE 0x542020
void NuMtlCreateDefault(void) {
    numtl_defaultmtl3d = NuMtlCreateEx(1, numtl_renderplane);
    numtl_defaultmtl3d->diffuse.r = 1.0f;
    numtl_defaultmtl3d->diffuse.g = 1.0f;
    numtl_defaultmtl3d->diffuse.b = 1.0f;
    numtl_defaultmtl3d->attrib.zmode = 0;
    numtl_defaultmtl3d->alpha = 1.0f;
    numtl_defaultmtl3d->attrib.alpha = 0;
    numtl_defaultmtl3d->K = -100;
    numtl_defaultmtl3d->L = 0;
    numtl_defaultmtl2d = NuMtlCreateEx(1, numtl_renderplane);
    numtl_defaultmtl2d->diffuse.r = 0.0f;
    numtl_defaultmtl2d->diffuse.g = 0.0f;
    numtl_defaultmtl2d->diffuse.b = 0.0f;
    numtl_defaultmtl2d->attrib.cull = 2;
    numtl_defaultmtl2d->attrib.zmode = 1;
    numtl_defaultmtl2d->alpha = 1.0f;
    numtl_defaultmtl2d->attrib.alpha = 0;
    numtl_defaultmtl3d->K = -100;
    numtl_defaultmtl3d->L = 0;
    numtl_defaultmtl2dblend = NuMtlCreateEx(1, numtl_renderplane);
    numtl_defaultmtl2dblend->diffuse.r = 0.0f;
    numtl_defaultmtl2dblend->diffuse.g = 0.0f;
    numtl_defaultmtl2dblend->diffuse.b = 0.0f;
    numtl_defaultmtl2dblend->attrib.cull = 2;
    numtl_defaultmtl2dblend->attrib.zmode = 3;
    numtl_defaultmtl2dblend->alpha = 1.0f;
    numtl_defaultmtl2dblend->attrib.alpha = 1;
    numtl_defaultmtl2dblend->K = -100;
    numtl_defaultmtl2dblend->L = 0;
}
