#include "edgra.h"
#include "nuvec.h"
#include "numem.h"
#include "nuobject.h"
#include "nupad.h"
#include "nuwind.h"
#include "nurand.h"
#include <stdio.h>
#include <string.h>
#include "edtools/edcam.h"
#include "edtools/edfile.h"
#include "nutrig.h"
#include "nufloat.h"
#include "numtx.h"
#include "numtl.h"
#include "nufile.h"
#include "nurndr.h"
#include "nuqfnt.h"
#include "edtools/edui.h"
#include "gamelib/edptl.h"

/* The editor's grass: clumps of wind-blown, distance-faded grass objects, placed with
 * the pad and saved per page (gameapi/gamelib/edgra.c on the PS2). */

// STRING: BIONICLE 0x5ddc28
// __FILE__, passed to NuMemAlloc: ".\\gamelib\\edgra.c"

/* An editor's registration (gameapi/edtools/ed.c on the PS2; the type is the PS2's). */
typedef struct edreg_s EDREG;
struct edreg_s {
    EDREG *succ;
    EDREG *prev;
    char *name;
    void (*Init)(void);
    void (*Close)(void);
    void (*Enter)(void);
    void (*Leave)(void);
    void (*Apply)(void);
    void (*Write)(void);
    void (*Read)(void);
    int ckid;
    int (*Proc)(float frametime, NUPAD *ctlpad);
    void (*Render)(void);
    int disabled;
};

/* How many clumps/elements the game keeps (the editor keeps all). */
// GLOBAL: BIONICLE 0x609238
static int edgra_clumpthin = 1;

// GLOBAL: BIONICLE 0x60923c
static int edgra_elementthin = 1;

// GLOBAL: BIONICLE 0x609240
int edgra_editormode = 1;

// GLOBAL: BIONICLE 0x609244
int edgra_last_clump_in_buffer = -1;

// GLOBAL: BIONICLE 0x609248
int edgra_copy_source = -1;

// GLOBAL: BIONICLE 0x60924c
static int superscale = 1;

// GLOBAL: BIONICLE 0x35475e8
int edgra_nearest_instance;

// GLOBAL: BIONICLE 0x3547600
int edgra_page_used[8];

// GLOBAL: BIONICLE 0x3547620
int edgra_page_on[8];

// GLOBAL: BIONICLE 0x3547640
int edgra_instance_type;

// GLOBAL: BIONICLE 0x3547660
void *edgra_page_terrain[8];

// GLOBAL: BIONICLE 0x3547680
int edgra_nearest;

// GLOBAL: BIONICLE 0x3547684
int edgra_clump_size;

// GLOBAL: BIONICLE 0x3547688
int edgra_cam_ax;

// GLOBAL: BIONICLE 0x35476a0
NUMTX *edgra_page_matrix_stack[8];

// GLOBAL: BIONICLE 0x35476c0
int edgra_page_vectors_valid[8];

// GLOBAL: BIONICLE 0x35476e0
int edgra_cam_ay;

// GLOBAL: BIONICLE 0x35476e4
float edgra_size;

// GLOBAL: BIONICLE 0x3547700
NUGSCN *edgra_page_scene[8];

// GLOBAL: BIONICLE 0x3547720
NUMTL *edgra_mtl_zoff;

// GLOBAL: BIONICLE 0x3547730
NUVEC edgra_cam_pos;

// GLOBAL: BIONICLE 0x354773c
NUMTL *edgra_mtl;

// GLOBAL: BIONICLE 0x6c892c
EDUIMENU *edgra_active_menu;

// GLOBAL: BIONICLE 0x6c8930
EDUIMENU *edgra_options_menu;

// GLOBAL: BIONICLE 0x6c8934
EDUIMENU *edgra_instance_menu;

// GLOBAL: BIONICLE 0x6c8938
EDUIMENU *edgra_changeinstance_menu;

// GLOBAL: BIONICLE 0x6c893c
EDUIMENU *edgra_clumpproperties_menu;

// GLOBAL: BIONICLE 0x6c8940
EDUIMENU *edgra_clumpsizes_menu;

// GLOBAL: BIONICLE 0x6c8944
EDUIMENU *edgra_clumparea_menu;

// GLOBAL: BIONICLE 0x6c8948
EDUIMENU *edgra_clumpdist_menu;

// GLOBAL: BIONICLE 0x6c894c
EDUIMENU *edgra_clumpfade_menu;

// GLOBAL: BIONICLE 0x6c8950
EDUIMENU *edgra_clumpterrain_menu;

// GLOBAL: BIONICLE 0x6c8954
EDUIMENU *edgra_clumpmode_menu;

// GLOBAL: BIONICLE 0x6c8958
EDUIMENU *edgra_dpadmode_menu;

// GLOBAL: BIONICLE 0x6c895c
EDUIMENU *edgra_sscale_menu;

// GLOBAL: BIONICLE 0x6c8960
static EDUIITEM *fadeinitem;

// GLOBAL: BIONICLE 0x6c8964
static EDUIITEM *fadeoutitem;

// GLOBAL: BIONICLE 0x6c8968
static VARIPTR *gra_ptr;

// GLOBAL: BIONICLE 0x6c896c
int edgra_units_used;

// GLOBAL: BIONICLE 0x6c8970
int edgra_fadeunits_used;

// GLOBAL: BIONICLE 0x6c8974
int edgra_clumps_used;

// GLOBAL: BIONICLE 0x6c8978
int edgra_fadeclumps_used;

// GLOBAL: BIONICLE 0x6c897c
int edgra_pageid;

// GLOBAL: BIONICLE 0x6c8980
int edgra_rotz;

// GLOBAL: BIONICLE 0x6c8984
int edgra_roty;

// GLOBAL: BIONICLE 0x6c8988
int edgra_dpadmode;

// GLOBAL: BIONICLE 0x6c898c
int edgra_mode;

// GLOBAL: BIONICLE 0x6c8990
NUVEC *edgra_free_vecbuffer;

// GLOBAL: BIONICLE 0x6c8994
void *edgra_mtxbuffer;

// GLOBAL: BIONICLE 0x6c8998
void *edgra_vecbuffer;

// GLOBAL: BIONICLE 0x6c899c
int EDGRA_MAX_CLUMPS;

// GLOBAL: BIONICLE 0x6c89a0
int EDGRA_MAX_INDIVIDUAL_CLUMPS;

// GLOBAL: BIONICLE 0x6c89a4
int EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP;

// GLOBAL: BIONICLE 0x6c89a8
edgra_clump *GrassClumps;

// GLOBAL: BIONICLE 0x6c89ac
edgra_indclump **IndGrassClumps;

// GLOBAL: BIONICLE 0x6c89b0
int *IndGrassClumpsUsed;

// GLOBAL: BIONICLE 0x6c89b4
int edgra_ind_clumps_used;

/* Carves the clump arrays and the wind/fade pools out of buffer. */
// FUNCTION: BIONICLE 0x51c5e0
void edgraSetup(VARIPTR *buffer, VARIPTR buffer_end, int numclumps, int numindclumps, int numunitsperindclump) {
    EDGRA_MAX_INDIVIDUAL_CLUMPS = numindclumps;
    EDGRA_MAX_CLUMPS = numclumps;
    EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP = numunitsperindclump;
    if (numunitsperindclump == 0) {
        EDGRA_MAX_INDIVIDUAL_CLUMPS = 0;
    }
    buffer->intaddr = (buffer->intaddr + 15) & ~15;
    GrassClumps = buffer->voidptr;
    buffer->intaddr += EDGRA_MAX_CLUMPS * sizeof(edgra_clump);
    IndGrassClumps = buffer->voidptr;
    buffer->intaddr += EDGRA_MAX_INDIVIDUAL_CLUMPS * EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP * sizeof(edgra_indclump);
    IndGrassClumpsUsed = buffer->voidptr;
    buffer->intaddr += EDGRA_MAX_INDIVIDUAL_CLUMPS * sizeof(int);
    NuWindSetup(buffer, buffer_end, 2048, numclumps);
    NuFadeObjSetup(buffer, buffer_end, 2048, numclumps);
}

/* Fills a page's matrix stacks: places each clump's units by its area shape and height
 * distribution, then builds a matrix (and the terrain tilt vectors) for each unit. */
// FUNCTION: BIONICLE 0x51c690
void edgraCalculatePage(char pageid, int shadowcast) {
    NUVEC4 pos[256];
    NUVEC bpos;
    int i;
    int j;
    float terroff;
    int terrflag;
    int tiltflag;
    NUMTX *matrix_stack;
    NUMTX *matrix;
    unsigned int seed;
    int nx;
    int nz;
    float dx;
    float dz;
    float r;
    float d;
    int a;
    NUVEC pvec;
    NUVEC svec;

    if (edgra_page_used[pageid] != 0 && edgra_page_scene[pageid] != 0 && edgra_page_matrix_stack[pageid] != 0 && edgra_page_on[pageid] == 0) {
        matrix_stack = edgra_page_matrix_stack[pageid];
        matrix = matrix_stack;
        for (i = 0; i < EDGRA_MAX_CLUMPS; i++) {
            if (GrassClumps[i].num != 0 && GrassClumps[i].pageid == pageid && GrassClumps[i].num > 0) {
                terroff = GrassClumps[i].terroff;
                terrflag = GrassClumps[i].terrflag;
                tiltflag = GrassClumps[i].tiltflag;
                if (GrassClumps[i].mode == 1) {
                    tiltflag = 0;
                }
                if (terrflag == 0) {
                    tiltflag = 0;
                }
                seed = GrassClumps[i].seed;
                for (j = 0; j < GrassClumps[i].num; j++) {
                    if (GrassClumps[i].mode == 3) {
                        *(NUVEC *)&pos[j] = IndGrassClumps[GrassClumps[i].indlist][j].pos;
                    } else {
                        switch (GrassClumps[i].area) {
                        case 1:
                            a = NuRandIntSeeded(&seed) & 0xffff;
                            d = NuRandFloatSeeded(&seed) * GrassClumps[i].size;
                            bpos.x = d * NU_SIN_LUT(a);
                            bpos.y = 0.0f;
                            bpos.z = d * NU_COS_LUT(a);
                            r = NuFsqrt(bpos.z * bpos.z + bpos.x * bpos.x);
                            pos[j].w = r;
                            r = r + 1.5f;
                            bpos.x = r * bpos.x;
                            bpos.z = r * bpos.z;
                            NuVecRotateZ(&bpos, &bpos, GrassClumps[i].rotz);
                            NuVecRotateY(&bpos, &bpos, GrassClumps[i].roty);
                            pos[j].x = bpos.x;
                            pos[j].y = bpos.y;
                            pos[j].z = bpos.z;
                            break;
                        case 2:
                            a = NuRandIntSeeded(&seed) & 0xffff;
                            d = NuRandFloatSeeded(&seed) * GrassClumps[i].size;
                            bpos.x = d * NU_SIN_LUT(a);
                            bpos.y = 0.0f;
                            bpos.z = d * NU_COS_LUT(a);
                            pos[j].w = NuFsqrt(bpos.z * bpos.z + bpos.x * bpos.x);
                            NuVecRotateZ(&bpos, &bpos, GrassClumps[i].rotz);
                            NuVecRotateY(&bpos, &bpos, GrassClumps[i].roty);
                            pos[j].x = bpos.x;
                            pos[j].y = bpos.y;
                            pos[j].z = bpos.z;
                            break;
                        case 3:
                            bpos.x = (NuRandFloatSeeded(&seed) * 2.0f - 1.0f) * GrassClumps[i].size;
                            bpos.y = 0.0f;
                            bpos.z = (NuRandFloatSeeded(&seed) * 2.0f - 1.0f) * GrassClumps[i].size;
                            pos[j].w = NuFsqrt(bpos.z * bpos.z + bpos.x * bpos.x);
                            NuVecRotateZ(&bpos, &bpos, GrassClumps[i].rotz);
                            NuVecRotateY(&bpos, &bpos, GrassClumps[i].roty);
                            pos[j].x = bpos.x;
                            pos[j].y = bpos.y;
                            pos[j].z = bpos.z;
                            break;
                        case 4:
                            nx = (int)NuFsqrt((float)GrassClumps[i].num);
                            nz = (GrassClumps[i].num + nx - 1) / nx;
                            dx = (GrassClumps[i].size * 2.0f) / (float)(nx - 1);
                            dz = (GrassClumps[i].size * 2.0f) / (float)(nz - 1);
                            bpos.x = (float)(j / nz) * dx - GrassClumps[i].size;
                            bpos.y = 0.0f;
                            bpos.z = (float)(j % nz) * dz - GrassClumps[i].size;
                            pos[j].w = NuFsqrt(bpos.z * bpos.z + bpos.x * bpos.x);
                            NuVecRotateZ(&bpos, &bpos, GrassClumps[i].rotz);
                            NuVecRotateY(&bpos, &bpos, GrassClumps[i].roty);
                            pos[j].x = bpos.x;
                            pos[j].y = bpos.y;
                            pos[j].z = bpos.z;
                            break;
                        }
                    }
                    pos[j].x += GrassClumps[i].centre.x;
                    pos[j].y += GrassClumps[i].centre.y;
                    pos[j].z += GrassClumps[i].centre.z;
                    if (GrassClumps[i].mode == 3) {
                        pos[j].w = (GrassClumps[i].maxheight - GrassClumps[i].minheight) * IndGrassClumps[GrassClumps[i].indlist][j].size + GrassClumps[i].minheight;
                    } else {
                        switch (GrassClumps[i].dist) {
                        case 1:
                            r = pos[j].w * 0.5f;
                            pos[j].w = r;
                            d = NuRandFloatSeeded(&seed) - 0.5f;
                            r = (d * d + (1.0f - r)) / 2.0f * GrassClumps[i].maxheight;
                            pos[j].w = r;
                            if (r < GrassClumps[i].minheight) {
                                pos[j].w = GrassClumps[i].minheight;
                            }
                            break;
                        case 2:
                            pos[j].w = NuRandFloatSeeded(&seed) * (GrassClumps[i].maxheight - GrassClumps[i].minheight) + GrassClumps[i].minheight;
                            break;
                        case 3:
                            r = pos[j].w < GrassClumps[i].size ? pos[j].w : GrassClumps[i].size;
                            pos[j].w = GrassClumps[i].maxheight - (GrassClumps[i].maxheight - GrassClumps[i].minheight) * (r / GrassClumps[i].size);
                            break;
                        case 4:
                            r = pos[j].w < GrassClumps[i].size ? pos[j].w : GrassClumps[i].size;
                            a = (int)(r / GrassClumps[i].size * 10430.378f);
                            pos[j].w = (GrassClumps[i].maxheight - GrassClumps[i].minheight) * NU_SIN_LUT(0x4000 - a) + GrassClumps[i].minheight;
                            break;
                        }
                    }
                }
                seed = GrassClumps[i].seed;
                for (j = 0; j < GrassClumps[i].num; j++) {
                    pvec.x = pos[j].x;
                    pvec.y = pos[j].y;
                    pvec.z = pos[j].z;
                    svec.x = svec.y = svec.z = pos[j].w;
                    if (GrassClumps[i].mode == 3) {
                        if (terrflag != 0 && shadowcast != 0) {
                            GrassClumps[i].vector_stack[j] = NuFadeObjGetAngleTerrainValues(&pvec);
                        }
                        NuMtxSetIdentity(&matrix[j]);
                        NuMtxRotateZ(&matrix[j], IndGrassClumps[GrassClumps[i].indlist][j].rotz);
                        NuMtxRotateY(&matrix[j], IndGrassClumps[GrassClumps[i].indlist][j].roty);
                        if (tiltflag != 0) {
                            NuMtxRotateZ(&matrix[j], (int)GrassClumps[i].vector_stack[j].z);
                            NuMtxRotateX(&matrix[j], (int)GrassClumps[i].vector_stack[j].x);
                        }
                        NuMtxScale(&matrix[j], &svec);
                        if (terrflag != 0) {
                            pvec.y = terroff + GrassClumps[i].vector_stack[j].y;
                        }
                        NuMtxTranslate(&matrix[j], &pvec);
                    } else {
                        if (terrflag != 0 && shadowcast != 0) {
                            GrassClumps[i].vector_stack[j] = NuFadeObjGetAngleTerrainValues(&pvec);
                        }
                        NuMtxSetIdentity(&matrix[j]);
                        NuMtxPreRotateY(&matrix[j], NuRandIntSeeded(&seed) & 0xffff);
                        if (tiltflag != 0) {
                            NuMtxRotateZ(&matrix[j], (int)GrassClumps[i].vector_stack[j].z);
                            NuMtxRotateX(&matrix[j], (int)GrassClumps[i].vector_stack[j].x);
                        }
                        NuMtxScale(&matrix[j], &svec);
                        if (terrflag != 0) {
                            pvec.y = terroff + GrassClumps[i].vector_stack[j].y;
                        }
                        NuMtxTranslate(&matrix[j], &pvec);
                        if (GrassClumps[i].mode == 1) {
                            matrix[j]._33 = GrassClumps[i].wind * pos[j].w;
                        }
                    }
                }
                GrassClumps[i].matrix_stack = matrix;
                matrix += GrassClumps[i].num;
            }
        }
    }
}

/* Starts a page: builds its vectors if needed and creates the wind and fade groups of its
 * clumps. */
// FUNCTION: BIONICLE 0x51d010
void edgraStartPage(char pageid) {
    NUHSPECIAL thing;
    int i;
    int num;
    void *terrainstore;

    if (edgra_page_used[pageid] != 0 && edgra_page_scene[pageid] != 0 && edgra_page_on[pageid] == 0) {
        terrainstore = TerrainGetCur();
        TerrainSetCur(edgra_page_terrain[pageid]);
        if (edgra_page_vectors_valid[pageid] == 0) {
            edgraCalculatePage(pageid, 1);
            edgra_page_vectors_valid[pageid] = 1;
        }
        for (i = 0; i < EDGRA_MAX_CLUMPS; i++) {
            if (GrassClumps[i].num != 0 && GrassClumps[i].pageid == pageid) {
                num = GrassClumps[i].num;
                if (edgra_units_used + num > 4096) {
                    num = 4096 - edgra_units_used;
                }
                if (num > 0) {
                    thing.scene = edgra_page_scene[pageid];
                    if (thing.scene->display_list == 0) {
                        thing.special = &thing.scene->specials[GrassClumps[i].id];
                        thing.special_obj = 0;
                    } else {
                        thing.special = 0;
                        thing.special_obj = &thing.scene->display_list->specials[GrassClumps[i].id];
                    }
                    if (GrassClumps[i].mode != 2 && GrassClumps[i].mode != 3) {
                        NuWindCreateMtx(&thing, GrassClumps[i].matrix_stack, num, GrassClumps[i].wind, GrassClumps[i].bendheight, GrassClumps[i].reactive, GrassClumps[i].fadein, GrassClumps[i].fadeout);
                    } else {
                        NuFadeObjCreateMtx(&thing, GrassClumps[i].matrix_stack, num, GrassClumps[i].fadein, GrassClumps[i].fadeout, GrassClumps[i].reactive);
                    }
                    edgra_units_used += num;
                }
            }
        }
        edgra_page_on[pageid] = 1;
        TerrainSetCur(terrainstore);
    }
}

/* Switches a page off and rebuilds the wind groups of the pages still on. */
// FUNCTION: BIONICLE 0x51d1c0
void edgraStopPage(char pageid) {
    int i;

    if (edgra_page_on[pageid] != 0) {
        edgra_page_on[pageid] = 0;
        edgra_units_used = 0;
        NuWindInit();
        NuFadeObjInit();
        for (i = 0; i < 8; i++) {
            if (edgra_page_on[i] != 0) {
                edgra_page_on[i] = 0;
                edgraStartPage(i);
            }
        }
    }
}

/* Switches every page off, then starts the used ones again. */
// FUNCTION: BIONICLE 0x51d220
void edgraInitAllClumps(void) {
    int i;

    edgra_units_used = 0;
    NuWindInit();
    NuFadeObjInit();
    for (i = 0; i < 8; i++) {
        edgra_page_on[i] = 0;
    }
    for (i = 0; i < 8; i++) {
        if (edgra_page_used[i] != 0) {
            edgra_page_vectors_valid[i] = 0;
            edgraStartPage(i);
        }
    }
}

/* The base instance (the object type new clumps are made of) is chosen in the menu. */
// FUNCTION: BIONICLE 0x51d290
static void edgracbSetInstanceType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edgra_instance_type = item->uval;
}

/* Changes the nearest clump's instance. */
// FUNCTION: BIONICLE 0x51d2a0
static void edgracbChangeInstanceType(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].id = item->uval;
        edgraInitAllClumps();
    }
}

// FUNCTION: BIONICLE 0x51d2d0
static void edgracbSetClumpWind(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].wind = ((EDUIITEM_SLIDER *)item)->actval;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51d300
static void edgracbSetClumpMinHeight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].minheight = ((EDUIITEM_SLIDER *)item)->actval;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51d330
static void edgracbSetClumpMaxHeight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].maxheight = ((EDUIITEM_SLIDER *)item)->actval;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51d360
static void edgracbSetClumpHeight(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].bendheight = ((EDUIITEM_SLIDER *)item)->actval;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51d390
static void edgracbToggleClumpReactive(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].reactive = item->highlight;
    }
}

// FUNCTION: BIONICLE 0x51d3c0
static void edgracbCancelInstanceMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_instance_menu);
    edgra_instance_menu = NULL;
}

/* A menu with a check item per instance of the base scene. */
// FUNCTION: BIONICLE 0x51d3e0
static void edgracbInstanceMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    int sel;
    int found;

    // STRING: BIONICLE 0x5dd978
    edgra_instance_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edgracbCancelInstanceMenu, "Base Instance Select");
    if (edgra_instance_menu != NULL && edbits_base_scene != NULL) {
        found = 0;
        for (i = 0; i < edbits_base_scene->numspecial; i++) {
            sel = (edgra_instance_type == i);
            eduiMenuAddItem(edgra_instance_menu, eduiItemCheckCreate(i, &edblack, sel, 1, edgracbSetInstanceType, (char *)edbits_base_scene->specials[i].name));
            if (sel == 1) {
                edgra_instance_menu->curr = edui_last_item;
                found = sel;
            }
        }
        eduiMenuAddItemFirst(edgra_instance_menu, eduiItemCheckCreate(-1, &edblack, edgra_instance_type == -1, 1, edgracbSetInstanceType, "None"));
        eduiMenuAttach(menu, edgra_instance_menu);
        edgra_instance_menu->x = menu->x + 10;
        edgra_instance_menu->y = menu->y + 40;
        if (found) {
            edgra_instance_menu->top = edgra_instance_menu->curr;
        }
    }
}

/* A menu with a check item per instance, to change the nearest clump's. */
// FUNCTION: BIONICLE 0x51d510
static void edgracbChangeInstanceMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    int i;
    int sel;
    int found;

    // STRING: BIONICLE 0x5dd990
    edgra_changeinstance_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edgracbCancelInstanceMenu, "Change Instance");
    if (edgra_changeinstance_menu != NULL && edbits_base_scene != NULL) {
        found = 0;
        for (i = 0; i < edbits_base_scene->numspecial; i++) {
            sel = (GrassClumps[edgra_nearest].id == i);
            eduiMenuAddItem(edgra_changeinstance_menu, eduiItemCheckCreate(i, &edblack, sel, 1, edgracbChangeInstanceType, (char *)edbits_base_scene->specials[i].name));
            if (sel == 1) {
                edgra_changeinstance_menu->curr = edui_last_item;
                found = sel;
            }
        }
        eduiMenuAttach(menu, edgra_changeinstance_menu);
        edgra_changeinstance_menu->x = menu->x + 10;
        edgra_changeinstance_menu->y = menu->y + 40;
        if (found) {
            edgra_changeinstance_menu->top = edgra_changeinstance_menu->curr;
        }
    }
}

// FUNCTION: BIONICLE 0x51d620
static void edgracbCancelClumpSizesMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_clumpsizes_menu);
    edgra_clumpsizes_menu = NULL;
}

/* A menu with sliders for the nearest clump's model sizes. */
// FUNCTION: BIONICLE 0x51d640
static void edgracbClumpSizesMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edgra_nearest != -1 && GrassClumps[edgra_nearest].num != 0) {
        // STRING: BIONICLE 0x5dd9cc
        edgra_clumpsizes_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edgracbCancelClumpSizesMenu, "Clump Sizes");
        if (edgra_clumpsizes_menu != NULL) {
            // STRING: BIONICLE 0x5dd9bc
            eduiMenuAddItem(edgra_clumpsizes_menu, eduiItemSliderCreate(0, &attr, 0, edgracbSetClumpMinHeight, 0.0f, 5.0f, GrassClumps[edgra_nearest].minheight, "Min Model Size"));
            // STRING: BIONICLE 0x5dd9ac
            eduiMenuAddItem(edgra_clumpsizes_menu, eduiItemSliderCreate(0, &attr, 0, edgracbSetClumpMaxHeight, 0.0f, 5.0f, GrassClumps[edgra_nearest].maxheight, "Max Model Size"));
            if (GrassClumps[edgra_nearest].mode == 1) {
                // STRING: BIONICLE 0x5dd9a0
                eduiMenuAddItem(edgra_clumpsizes_menu, eduiItemSliderCreate(0, &attr, 0, edgracbSetClumpHeight, 0.1f, 9.9f, GrassClumps[edgra_nearest].bendheight, "Bend Height"));
            }
            eduiMenuAttach(menu, edgra_clumpsizes_menu);
            edgra_clumpsizes_menu->x = menu->x + 10;
            edgra_clumpsizes_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x51d7d0
static void edgracbSetClumpArea(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].area = item->uval;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51d800
static void edgracbCancelClumpAreaMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_clumparea_menu);
    edgra_clumparea_menu = NULL;
}

/* A menu to pick the nearest clump's area shape. */
// FUNCTION: BIONICLE 0x51d820
static void edgracbClumpAreaMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edgra_nearest != -1 && GrassClumps[edgra_nearest].num != 0) {
        // STRING: BIONICLE 0x5dd9e8
        edgra_clumparea_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edgracbCancelClumpAreaMenu, "Clump Area Type");
        if (edgra_clumparea_menu != NULL) {
            // STRING: BIONICLE 0x5dd9e0
            eduiMenuAddItem(edgra_clumparea_menu, eduiItemCheckCreate(1, &attr, GrassClumps[edgra_nearest].area == 1, 1, edgracbSetClumpArea, "Legacy"));
            // STRING: BIONICLE 0x5da81c
            eduiMenuAddItem(edgra_clumparea_menu, eduiItemCheckCreate(2, &attr, GrassClumps[edgra_nearest].area == 2, 1, edgracbSetClumpArea, "Circle"));
            // STRING: BIONICLE 0x5dbdfc
            eduiMenuAddItem(edgra_clumparea_menu, eduiItemCheckCreate(3, &attr, GrassClumps[edgra_nearest].area == 3, 1, edgracbSetClumpArea, "Square"));
            // STRING: BIONICLE 0x5dd9d8
            eduiMenuAddItem(edgra_clumparea_menu, eduiItemCheckCreate(4, &attr, GrassClumps[edgra_nearest].area == 4, 1, edgracbSetClumpArea, "Grid"));
            eduiMenuAttach(menu, edgra_clumparea_menu);
            edgra_clumparea_menu->x = menu->x + 10;
            edgra_clumparea_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x51d9f0
static void edgracbSetClumpDist(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].dist = item->uval;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51da20
static void edgracbCancelClumpDistMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_clumpdist_menu);
    edgra_clumpdist_menu = NULL;
}

/* A menu to pick the nearest clump's height distribution. */
// FUNCTION: BIONICLE 0x51da40
static void edgracbClumpDistMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edgra_nearest != -1 && GrassClumps[edgra_nearest].num != 0) {
        // STRING: BIONICLE 0x5dda0c
        edgra_clumpdist_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edgracbCancelClumpDistMenu, "Clump Distribution");
        if (edgra_clumpdist_menu != NULL) {
            eduiMenuAddItem(edgra_clumpdist_menu, eduiItemCheckCreate(1, &attr, GrassClumps[edgra_nearest].dist == 1, 1, edgracbSetClumpDist, "Legacy"));
            // STRING: BIONICLE 0x5dab3c
            eduiMenuAddItem(edgra_clumpdist_menu, eduiItemCheckCreate(2, &attr, GrassClumps[edgra_nearest].dist == 2, 1, edgracbSetClumpDist, "Random"));
            // STRING: BIONICLE 0x5dda04
            eduiMenuAddItem(edgra_clumpdist_menu, eduiItemCheckCreate(3, &attr, GrassClumps[edgra_nearest].dist == 3, 1, edgracbSetClumpDist, "Linear"));
            // STRING: BIONICLE 0x5dd9f8
            eduiMenuAddItem(edgra_clumpdist_menu, eduiItemCheckCreate(4, &attr, GrassClumps[edgra_nearest].dist == 4, 1, edgracbSetClumpDist, "Bell Curve"));
            eduiMenuAttach(menu, edgra_clumpdist_menu);
            edgra_clumpdist_menu->x = menu->x + 10;
            edgra_clumpdist_menu->y = menu->y + 40;
        }
    }
}

/* Moves the fade-out slider along when the fade starts after it ends. */
// FUNCTION: BIONICLE 0x51dc10
static void edgracbSetClumpFadeIn(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_SLIDER *sl2;

    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].fadein = ((EDUIITEM_SLIDER *)item)->actval;
        if (((EDUIITEM_SLIDER *)item)->actval > GrassClumps[edgra_nearest].fadeout) {
            GrassClumps[edgra_nearest].fadeout = ((EDUIITEM_SLIDER *)item)->actval;
            sl2 = (EDUIITEM_SLIDER *)fadeoutitem;
            sl2->val = ((sl2->actval = ((EDUIITEM_SLIDER *)item)->actval) - sl2->start) / sl2->rng;
        }
    }
    edgraInitAllClumps();
}

/* Moves the fade-in slider along when the fade ends before it starts. */
// FUNCTION: BIONICLE 0x51dc80
static void edgracbSetClumpFadeOut(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIITEM_SLIDER *sl2;

    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].fadeout = ((EDUIITEM_SLIDER *)item)->actval;
        if (((EDUIITEM_SLIDER *)item)->actval < GrassClumps[edgra_nearest].fadein) {
            GrassClumps[edgra_nearest].fadein = ((EDUIITEM_SLIDER *)item)->actval;
            sl2 = (EDUIITEM_SLIDER *)fadeinitem;
            sl2->val = ((sl2->actval = ((EDUIITEM_SLIDER *)item)->actval) - sl2->start) / sl2->rng;
        }
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51dcf0
static void edgracbCancelClumpFadeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_clumpfade_menu);
    edgra_clumpfade_menu = NULL;
    fadeoutitem = NULL;
    fadeinitem = NULL;
}

/* A menu with sliders for where the nearest clump fades in and out. */
// FUNCTION: BIONICLE 0x51dd10
static void edgracbClumpFadeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1 && GrassClumps[edgra_nearest].num != 0) {
        // STRING: BIONICLE 0x5dda3c
        edgra_clumpfade_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edgracbCancelClumpFadeMenu, "Clump Fading");
        if (edgra_clumpfade_menu != NULL) {
            // STRING: BIONICLE 0x5dda2c
            eduiMenuAddItem(edgra_clumpfade_menu, eduiItemSliderCreate(0, &edblack, 0, edgracbSetClumpFadeIn, 0.0f, (float)superscale * 100.0f, GrassClumps[edgra_nearest].fadein, "Start of Fade"));
            fadeinitem = edui_last_item;
            // STRING: BIONICLE 0x5dc548
            eduiItemSliderSetFmt(edui_last_item, "(%1.01f)");
            eduiItemSliderSetGranularity(edui_last_item, 0.1f);
            // STRING: BIONICLE 0x5dda20
            eduiMenuAddItem(edgra_clumpfade_menu, eduiItemSliderCreate(0, &edblack, 0, edgracbSetClumpFadeOut, 0.0f, (float)superscale * 100.0f, GrassClumps[edgra_nearest].fadeout, "End of Fade"));
            fadeoutitem = edui_last_item;
            eduiItemSliderSetFmt(edui_last_item, "(%1.01f)");
            eduiItemSliderSetGranularity(edui_last_item, 0.1f);
            eduiMenuAttach(menu, edgra_clumpfade_menu);
            edgra_clumpfade_menu->x = menu->x + 10;
            edgra_clumpfade_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x51dea0
static void edgracbToggleClumpTerrain(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].terrflag = item->highlight;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51ded0
static void edgracbToggleClumpTilt(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].tiltflag = item->highlight;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51df00
static void edgracbSetClumpTerrainOffset(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].terroff = ((EDUIITEM_SLIDER *)item)->actval;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51df30
static void edgracbCancelClumpTerrainMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_clumpterrain_menu);
    edgra_clumpterrain_menu = NULL;
}

/* A menu to switch the nearest clump's terrain following, tilting and offset. */
// FUNCTION: BIONICLE 0x51df50
static void edgracbClumpTerrainMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    if (edgra_nearest != -1 && GrassClumps[edgra_nearest].num != 0) {
        // STRING: BIONICLE 0x5dda70
        edgra_clumpterrain_menu = eduiMenuCreate(70, 70, 250, 250, ed_fnt, edgracbCancelClumpTerrainMenu, "Clump Terraining");
        if (edgra_clumpterrain_menu != NULL) {
            eduiMenuAddItem(edgra_clumpterrain_menu, eduiItemToggleCreate(0, &edblack, GrassClumps[edgra_nearest].terrflag, 1, edgracbToggleClumpTerrain, "Clump Terraining"));
            if (GrassClumps[edgra_nearest].mode != 1) {
                // STRING: BIONICLE 0x5dda60
                eduiMenuAddItem(edgra_clumpterrain_menu, eduiItemToggleCreate(0, &edblack, GrassClumps[edgra_nearest].tiltflag, 2, edgracbToggleClumpTilt, "Clump Tilting"));
            }
            // STRING: BIONICLE 0x5dda4c
            eduiMenuAddItem(edgra_clumpterrain_menu, eduiItemSliderCreate(0, &edblack, 0, edgracbSetClumpTerrainOffset, -1.0f, 2.0f, GrassClumps[edgra_nearest].terroff, "Terraining Offset"));
            eduiMenuAttach(menu, edgra_clumpterrain_menu);
            edgra_clumpterrain_menu->x = menu->x + 10;
            edgra_clumpterrain_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x51e0b0
static void edgracbCancelClumpPropertiesMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_clumpproperties_menu);
    edgra_clumpproperties_menu = NULL;
}

/* The nearest clump's properties: a menu of sub-menus. */
// FUNCTION: BIONICLE 0x51e0d0
static void edgracbClumpPropertiesMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    if (edgra_nearest != -1 && GrassClumps[edgra_nearest].num != 0) {
        // STRING: BIONICLE 0x5ddb00
        edgra_clumpproperties_menu = eduiMenuCreate(70, 70, 220, 250, ed_fnt, edgracbCancelClumpPropertiesMenu, "Clump Properties");
        if (edgra_clumpproperties_menu != NULL) {
            // STRING: BIONICLE 0x5ddaf0
            eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemSelCreate(1, &attr, 0, 0, edgracbClumpSizesMenu, "Clump Sizes..."));
            if (GrassClumps[edgra_nearest].mode == 3) {
                // STRING: BIONICLE 0x5ddadc
                eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Clump Area Type..."));
                // STRING: BIONICLE 0x5ddac4
                eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Clump Distribution..."));
            } else {
                eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemSelCreate(1, &attr, 0, 0, edgracbClumpAreaMenu, "Clump Area Type..."));
                eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemSelCreate(1, &attr, 0, 0, edgracbClumpDistMenu, "Clump Distribution..."));
            }
            // STRING: BIONICLE 0x5ddab4
            eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemSelCreate(1, &attr, 0, 0, edgracbClumpFadeMenu, "Clump Fading..."));
            // STRING: BIONICLE 0x5ddaa0
            eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemSelCreate(1, &attr, 0, 0, edgracbClumpTerrainMenu, "Clump Terraining..."));
            if (GrassClumps[edgra_nearest].mode == 1) {
                // STRING: BIONICLE 0x5dda98
                eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemSliderCreate(0, &attr, 0, edgracbSetClumpWind, 0.01f, 1.99f, GrassClumps[edgra_nearest].wind, "Wind"));
            }
            // STRING: BIONICLE 0x5dda84
            eduiMenuAddItem(edgra_clumpproperties_menu, eduiItemToggleCreate(0, &attr, GrassClumps[edgra_nearest].reactive, 1, edgracbToggleClumpReactive, "Collide with Player"));
            eduiMenuAttach(menu, edgra_clumpproperties_menu);
            edgra_clumpproperties_menu->x = menu->x + 10;
            edgra_clumpproperties_menu->y = menu->y + 40;
        }
    }
}

// FUNCTION: BIONICLE 0x51e340
static void edgracbSetClumpMode(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edgra_editormode = item->uval;
    if (edgra_nearest != -1) {
        GrassClumps[edgra_nearest].mode = item->uval;
    }
    edgraInitAllClumps();
}

// FUNCTION: BIONICLE 0x51e370
static void edgracbCancelClumpModeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_clumpmode_menu);
    edgra_clumpmode_menu = NULL;
}

/* A menu to pick the editor's mode (and the nearest clump's, if it can change). */
// FUNCTION: BIONICLE 0x51e390
static void edgracbClumpModeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    // STRING: BIONICLE 0x5ddb48
    edgra_clumpmode_menu = eduiMenuCreate(70, 70, 200, 250, ed_fnt, edgracbCancelClumpModeMenu, "Clump Mode");
    if (edgra_clumpmode_menu != NULL) {
        if (edgra_nearest != -1 && GrassClumps[edgra_nearest].mode == 3) {
            // STRING: BIONICLE 0x5ddb3c
            eduiMenuAddItem(edgra_clumpmode_menu, eduiItemSelCreate(1, &edgrey, edgra_editormode == 1, 0, NULL, "Wind Mode"));
            // STRING: BIONICLE 0x5ddb28
            eduiMenuAddItem(edgra_clumpmode_menu, eduiItemSelCreate(2, &edgrey, edgra_editormode == 2, 0, NULL, "Faded Static Mode"));
        } else {
            eduiMenuAddItem(edgra_clumpmode_menu, eduiItemCheckCreate(1, &edblack, edgra_editormode == 1, 1, edgracbSetClumpMode, "Wind Mode"));
            eduiMenuAddItem(edgra_clumpmode_menu, eduiItemCheckCreate(2, &edblack, edgra_editormode == 2, 1, edgracbSetClumpMode, "Faded Static Mode"));
        }
        if (edgra_nearest != -1 && GrassClumps[edgra_nearest].mode != 3) {
            // STRING: BIONICLE 0x5ddb14
            eduiMenuAddItem(edgra_clumpmode_menu, eduiItemSelCreate(3, &edgrey, edgra_editormode == 3, 0, NULL, "Individual FS Mode"));
        } else {
            eduiMenuAddItem(edgra_clumpmode_menu, eduiItemCheckCreate(3, &edblack, edgra_editormode == 3, 1, edgracbSetClumpMode, "Individual FS Mode"));
        }
        eduiMenuAttach(menu, edgra_clumpmode_menu);
        edgra_clumpmode_menu->x = menu->x + 10;
        edgra_clumpmode_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x51e560
static void edgracbSetDpadMode(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    edgra_dpadmode = item->uval;
}

// FUNCTION: BIONICLE 0x51e570
static void edgracbCancelDpadModeMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_dpadmode_menu);
    edgra_dpadmode_menu = NULL;
}

/* A menu to pick what the d-pad does: resize or tilt. */
// FUNCTION: BIONICLE 0x51e590
static void edgracbDpadModeMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIATTR attr;

    attr.acol[0] = 0x80000000;
    attr.acol[1] = 0x80ff0000;
    attr.bcol[0] = 0x80808080;
    attr.bcol[1] = 0x80404040;
    edgra_dpadmode_menu = eduiMenuCreate(70, 70, 180, 250, ed_fnt, edgracbCancelDpadModeMenu, "Dpad Mode");
    if (edgra_dpadmode_menu != NULL) {
        // STRING: BIONICLE 0x5ddb60
        eduiMenuAddItem(edgra_dpadmode_menu, eduiItemCheckCreate(0, &attr, edgra_dpadmode == 0, 1, edgracbSetDpadMode, "Clump Size"));
        // STRING: BIONICLE 0x5ddb54
        eduiMenuAddItem(edgra_dpadmode_menu, eduiItemCheckCreate(1, &attr, edgra_dpadmode == 1, 1, edgracbSetDpadMode, "Clump Tilt"));
        eduiMenuAttach(menu, edgra_dpadmode_menu);
        edgra_dpadmode_menu->x = menu->x + 10;
        edgra_dpadmode_menu->y = menu->y + 40;
    }
}

/* Forgets every clump and page. */
// FUNCTION: BIONICLE 0x51e690
void edgraClumpsReset(void) {
    int i;

    for (i = 0; i < EDGRA_MAX_CLUMPS; i++) {
        GrassClumps[i].num = 0;
    }
    for (i = 0; i < 8; i++) {
        edgra_page_used[i] = 0;
        edgra_page_scene[i] = 0;
        edgra_page_on[i] = 0;
    }
    edgra_clumps_used = 0;
    for (i = 0; i < EDGRA_MAX_INDIVIDUAL_CLUMPS; i++) {
        IndGrassClumpsUsed[i] = 0;
    }
    edgra_ind_clumps_used = 0;
}

/* Closes the options menu. */
// FUNCTION: BIONICLE 0x51e780
static void edgraClose(void) {
    if (edgra_options_menu != NULL) {
        eduiMenuDestroy(edgra_options_menu);
        edgra_options_menu = NULL;
    }
}

/* Starts with nothing selected and the default sizes. */
// FUNCTION: BIONICLE 0x51e7a0
static void edgraEnter(void) {
    edgra_nearest = -1;
    edgra_size = 0.5f;
    edgra_clump_size = 64;
}

/* Finds the unit of the nearest individual clump that is nearest the cursor. */
// FUNCTION: BIONICLE 0x51e7c0
void edgraDetermineNearestInstance(float ndist) {
    float dist;
    int i;
    NUVEC distv;
    int index;

    if (edgra_nearest == -1) {
        edgra_nearest_instance = -1;
        return;
    }
    index = GrassClumps[edgra_nearest].indlist;
    if (edgra_nearest_instance != -1) {
        NuVecAdd(&distv, &GrassClumps[edgra_nearest].centre, &IndGrassClumps[index][edgra_nearest_instance].pos);
        NuVecSub(&distv, &edgra_cam_pos, &distv);
        dist = distv.x * distv.x + distv.y * distv.y + distv.z * distv.z;
        if (dist == 0.0f) {
            return;
        }
    }
    edgra_nearest_instance = -1;
    for (i = 0; i < GrassClumps[edgra_nearest].num; i++) {
        NuVecAdd(&distv, &GrassClumps[edgra_nearest].centre, &IndGrassClumps[index][i].pos);
        NuVecSub(&distv, &edgra_cam_pos, &distv);
        dist = distv.x * distv.x + distv.y * distv.y + distv.z * distv.z;
        if (ndist < 0.0f || dist < ndist) {
            edgra_nearest_instance = i;
            ndist = dist;
        }
    }
}

/* Puts clump sel at pos with the current size and rotation. */
// FUNCTION: BIONICLE 0x51e940
void edgraClumpPlace(int sel, NUVEC *pos) {
    GrassClumps[sel].centre = *pos;
    GrassClumps[sel].size = edgra_size;
    GrassClumps[sel].rotz = edgra_rotz;
    GrassClumps[sel].roty = edgra_roty;
    if (edgra_editormode != 3) {
        if (edgra_clump_size - GrassClumps[sel].num + edgra_units_used <= 4096) {
            GrassClumps[sel].num = edgra_clump_size;
        }
    }
    edgra_free_vecbuffer = GrassClumps[sel].vector_stack + GrassClumps[sel].num;
    edgraInitAllClumps();
}

/* Puts unit sel of the nearest clump at pos (relative to the clump's centre). */
// FUNCTION: BIONICLE 0x51e9f0
void edgraInstancePlace(int sel, NUVEC *pos) {
    IndGrassClumps[GrassClumps[edgra_nearest].indlist][sel].pos.x = pos->x - GrassClumps[edgra_nearest].centre.x;
    IndGrassClumps[GrassClumps[edgra_nearest].indlist][sel].pos.y = pos->y - GrassClumps[edgra_nearest].centre.y;
    IndGrassClumps[GrassClumps[edgra_nearest].indlist][sel].pos.z = pos->z - GrassClumps[edgra_nearest].centre.z;
    IndGrassClumps[GrassClumps[edgra_nearest].indlist][sel].size = 1.0f;
    IndGrassClumps[GrassClumps[edgra_nearest].indlist][sel].rotz = edgra_rotz;
    IndGrassClumps[GrassClumps[edgra_nearest].indlist][sel].roty = edgra_roty;
    edgraInitAllClumps();
}

/* Makes a clump at pos on the current page (a copy of the copy source's properties, or the
 * editor's defaults); returns its index, or -1 when there is no room. */
// FUNCTION: BIONICLE 0x51eb10
int edgraClumpCreate(NUVEC *pos) {
    int ix;
    int ix2;

    ix = 0;
    ix2 = 0;
    if (edgra_clumps_used == EDGRA_MAX_CLUMPS) {
        return -1;
    }
    if (edgra_copy_source == -1 && edgra_editormode == 3) {
        if (edgra_units_used == 4096) {
            return -1;
        }
        if (edgra_ind_clumps_used == EDGRA_MAX_INDIVIDUAL_CLUMPS) {
            return -1;
        }
    } else if (edgra_clump_size + edgra_units_used > 4096) {
        return -1;
    }
    while (GrassClumps[ix].num != 0) {
        ix++;
    }
    if (edgra_copy_source != -1) {
        GrassClumps[ix].id = GrassClumps[edgra_copy_source].id;
        GrassClumps[ix].num = edgra_clump_size;
        GrassClumps[ix].wind = GrassClumps[edgra_copy_source].wind;
        GrassClumps[ix].reactive = GrassClumps[edgra_copy_source].reactive;
        GrassClumps[ix].bendheight = GrassClumps[edgra_copy_source].bendheight;
        GrassClumps[ix].pageid = edgra_pageid;
        GrassClumps[ix].seed = NuRand(0);
        GrassClumps[ix].area = GrassClumps[edgra_copy_source].area;
        GrassClumps[ix].dist = GrassClumps[edgra_copy_source].dist;
        GrassClumps[ix].mode = GrassClumps[edgra_copy_source].mode;
        GrassClumps[ix].minheight = GrassClumps[edgra_copy_source].minheight;
        GrassClumps[ix].maxheight = GrassClumps[edgra_copy_source].maxheight;
        GrassClumps[ix].fadein = GrassClumps[edgra_copy_source].fadein;
        GrassClumps[ix].fadeout = GrassClumps[edgra_copy_source].fadeout;
        GrassClumps[ix].terrflag = GrassClumps[edgra_copy_source].terrflag;
        GrassClumps[ix].terroff = GrassClumps[edgra_copy_source].terroff;
        GrassClumps[ix].tiltflag = GrassClumps[edgra_copy_source].tiltflag;
    } else {
        GrassClumps[ix].id = edgra_instance_type;
        if (edgra_editormode == 3) {
            GrassClumps[ix].num = 1;
        } else {
            GrassClumps[ix].num = edgra_clump_size;
        }
        GrassClumps[ix].wind = 0.2f;
        GrassClumps[ix].reactive = 1;
        GrassClumps[ix].bendheight = 1.0f;
        GrassClumps[ix].pageid = edgra_pageid;
        GrassClumps[ix].seed = NuRand(0);
        GrassClumps[ix].area = 1;
        GrassClumps[ix].dist = 1;
        GrassClumps[ix].mode = edgra_editormode;
        GrassClumps[ix].minheight = 0.0f;
        GrassClumps[ix].maxheight = 1.0f;
        GrassClumps[ix].fadein = 15.0f;
        GrassClumps[ix].fadeout = 25.0f;
        GrassClumps[ix].terrflag = 1;
        GrassClumps[ix].terroff = 0.0f;
        GrassClumps[ix].tiltflag = 1;
    }
    if (GrassClumps[ix].mode == 3) {
        while (IndGrassClumpsUsed[ix2] != 0) {
            ix2++;
        }
        GrassClumps[ix].indlist = ix2;
        IndGrassClumpsUsed[ix2] = 1;
        IndGrassClumps[ix2][0].pos.x = 0.0f;
        IndGrassClumps[ix2][0].pos.y = 0.0f;
        IndGrassClumps[ix2][0].pos.z = 0.0f;
        IndGrassClumps[ix2][0].size = 1.0f;
        IndGrassClumps[ix2][0].rotz = edgra_rotz;
        IndGrassClumps[ix2][0].roty = edgra_roty;
        edgra_ind_clumps_used++;
    } else {
        GrassClumps[ix].indlist = -1;
    }
    edgra_clumps_used++;
    if (edgra_page_used[edgra_pageid] == 0) {
        edgra_page_scene[edgra_pageid] = edbits_base_scene;
        edgra_page_used[edgra_pageid] = 1;
        edgra_page_terrain[edgra_pageid] = edbits_base_terrain;
        edgra_page_matrix_stack[edgra_pageid] = edgra_mtxbuffer;
    }
    GrassClumps[ix].vector_stack = edgra_free_vecbuffer;
    edgra_last_clump_in_buffer = ix;
    edgraClumpPlace(ix, pos);
    return ix;
}

/* Adds a unit at pos to the nearest clump, if it has room. */
// FUNCTION: BIONICLE 0x51ef20
void edgraInstanceCreate(NUVEC *pos) {
    if (edgra_nearest != -1) {
        if (GrassClumps[edgra_nearest].num != EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP) {
            edgraInstancePlace(GrassClumps[edgra_nearest].num++, pos);
        }
    }
}

/* Frees clump sel's slot and vectors. */
// FUNCTION: BIONICLE 0x51ef60
void edgraClumpDestroy(int sel) {
    GrassClumps[sel].num = 0;
    edgra_free_vecbuffer = GrassClumps[sel].vector_stack;
    GrassClumps[sel].vector_stack = 0;
    edgra_clumps_used--;
    if (GrassClumps[sel].mode == 3) {
        IndGrassClumpsUsed[GrassClumps[sel].indlist] = 0;
        edgra_ind_clumps_used--;
    }
    edgraInitAllClumps();
}

/* Removes unit sel from the nearest clump, shifting the later ones down. */
// FUNCTION: BIONICLE 0x51efc0
void edgraInstanceDestroy(int sel) {
    int i;

    if (edgra_nearest != -1) {
        if (GrassClumps[edgra_nearest].num != 1) {
            if (sel != GrassClumps[edgra_nearest].num - 1) {
                for (i = sel; i < GrassClumps[edgra_nearest].num - 1; i++) {
                    IndGrassClumps[GrassClumps[edgra_nearest].indlist][i].pos = IndGrassClumps[GrassClumps[edgra_nearest].indlist][i + 1].pos;
                    IndGrassClumps[GrassClumps[edgra_nearest].indlist][i].size = IndGrassClumps[GrassClumps[edgra_nearest].indlist][i + 1].size;
                    IndGrassClumps[GrassClumps[edgra_nearest].indlist][i].rotz = IndGrassClumps[GrassClumps[edgra_nearest].indlist][i + 1].rotz;
                    IndGrassClumps[GrassClumps[edgra_nearest].indlist][i].roty = IndGrassClumps[GrassClumps[edgra_nearest].indlist][i + 1].roty;
                }
            }
            GrassClumps[edgra_nearest].num--;
        }
    }
    edgraInitAllClumps();
}

/* Writes every clump to a file; returns 0 if the file can't be opened. */
// FUNCTION: BIONICLE 0x51f100
int edgraFileSave(char *file) {
    int i;
    int j;
    char tname[20];
    int numclumps;
    int numunits;

    numclumps = 0;
    numunits = 0;
    for (i = 0; i < EDGRA_MAX_CLUMPS; i++) {
        if (GrassClumps[i].num != 0) {
            numclumps++;
            numunits += GrassClumps[i].num;
        }
    }
    EdFileSetMedia(1);
    if (EdFileOpen(file, NUFILE_WRITE)) {
        EdFileSetReadWrongEndianess(1);
        EdFileWriteInt(8);
        EdFileWriteInt(numclumps);
        EdFileWriteInt(numunits);
        for (i = 0; i < EDGRA_MAX_CLUMPS; i++) {
            if (GrassClumps[i].num != 0) {
                strncpy(tname, edbits_base_scene->specials[GrassClumps[i].id].name, 20);
                tname[19] = 0;
                EdFileWrite(tname, 20);
                EdFileWriteInt(GrassClumps[i].num);
                EdFileWriteNuVec(&GrassClumps[i].centre);
                EdFileWriteFloat(GrassClumps[i].size);
                EdFileWriteFloat(GrassClumps[i].wind);
                EdFileWriteInt(GrassClumps[i].reactive);
                EdFileWriteFloat(GrassClumps[i].bendheight);
                EdFileWriteUnsignedChar(GrassClumps[i].area);
                EdFileWriteUnsignedChar(GrassClumps[i].dist);
                EdFileWriteUnsignedChar(GrassClumps[i].mode);
                EdFileWriteInt(GrassClumps[i].seed);
                EdFileWriteFloat(GrassClumps[i].minheight);
                EdFileWriteFloat(GrassClumps[i].maxheight);
                EdFileWriteShort(GrassClumps[i].rotz);
                EdFileWriteShort(GrassClumps[i].roty);
                EdFileWriteFloat(GrassClumps[i].fadein);
                EdFileWriteFloat(GrassClumps[i].fadeout);
                EdFileWriteUnsignedChar(GrassClumps[i].terrflag);
                EdFileWriteUnsignedChar(GrassClumps[i].tiltflag);
                EdFileWriteFloat(GrassClumps[i].terroff);
                if (GrassClumps[i].mode == 3) {
                    for (j = 0; j < GrassClumps[i].num; j++) {
                        EdFileWriteNuVec(&IndGrassClumps[GrassClumps[i].indlist][j].pos);
                        EdFileWriteFloat(IndGrassClumps[GrassClumps[i].indlist][j].size);
                        EdFileWriteShort(IndGrassClumps[GrassClumps[i].indlist][j].rotz);
                        EdFileWriteShort(IndGrassClumps[GrassClumps[i].indlist][j].roty);
                    }
                }
                for (j = 0; j < GrassClumps[i].num; j++) {
                    EdFileWriteNuVec(&GrassClumps[i].vector_stack[j]);
                }
            }
        }
        EdFileSetReadWrongEndianess(0);
        EdFileClose();
        return 1;
    }
    return 0;
}

/* Saves the page under the editor's save directory, name and extension. */
// FUNCTION: BIONICLE 0x51f440
static void edgracbFileSave(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char fullname[256];
    char level_save_directory[256];
    char level_save_name[256];
    char level_save_extension[256];

    if (edbits_level_save_directory[0] == 0) {
        sprintf(level_save_directory, ".");
    } else {
        strcpy(level_save_directory, edbits_level_save_directory);
    }
    if (edbits_level_save_name[0] == 0) {
        // STRING: BIONICLE 0x5ddb70
        sprintf(level_save_name, "grass");
    } else {
        strcpy(level_save_name, edbits_level_save_name);
    }
    if (edbits_level_save_extension[0] == 0) {
        // STRING: BIONICLE 0x5ddb6c
        sprintf(level_save_extension, "gra");
    } else {
        strcpy(level_save_extension, edbits_level_save_extension);
    }
    // STRING: BIONICLE 0x5db214
    sprintf(fullname, "%s\\%s.%s", level_save_directory, level_save_name, level_save_extension);
    if (edgraFileSave(fullname)) {
        // STRING: BIONICLE 0x5db208
        eduiCreateMessageMenu(menu, "Saved OK", 1);
    } else {
        // STRING: BIONICLE 0x5db1f8
        eduiCreateMessageMenu(menu, "File Save Error", 0);
    }
}

/* Remembers the nearest clump as the one to copy, then closes the options menu. */
// FUNCTION: BIONICLE 0x51f560
static void edgracbCopyClump(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;

    edgra_copy_source = edgra_nearest;
    parent = NULL;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

/* Forgets the copy source, then closes the options menu. */
// FUNCTION: BIONICLE 0x51f5a0
static void edgracbDiscardCopy(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    EDUIMENU *parent;

    edgra_copy_source = -1;
    parent = NULL;
    if (menu->parent != NULL) {
        parent = menu->parent;
        eduiMenuDetach(menu);
    }
    if (menu->OnCancel != NULL) {
        menu->OnCancel(menu, parent);
    }
}

// FUNCTION: BIONICLE 0x51f5e0
static void edgracbChangeSScale(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    superscale = (int)((EDUIITEM_SLIDER *)item)->actval;
}

// FUNCTION: BIONICLE 0x51f600
static void edgracbCancelSScaleMenu(EDUIMENU *menu, EDUIMENU *parent) {
    eduiMenuDestroy(edgra_sscale_menu);
    edgra_sscale_menu = NULL;
}

/* A menu with a slider for the super scale (how far the fade sliders go). */
// FUNCTION: BIONICLE 0x51f620
static void edgracbSScaleMenu(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    // STRING: BIONICLE 0x5dc5bc
    edgra_sscale_menu = eduiMenuCreate(70, 70, 180, 300, ed_fnt, edgracbCancelSScaleMenu, "Super Scale");
    if (edgra_sscale_menu != NULL) {
        eduiMenuAddItem(edgra_sscale_menu, eduiItemSliderCreateInt(0, &edblack, 0, edgracbChangeSScale, 1, 99, superscale, "Super Scale"));
        eduiMenuAttach(menu, edgra_sscale_menu);
        edgra_sscale_menu->x = menu->x + 10;
        edgra_sscale_menu->y = menu->y + 40;
    }
}

// FUNCTION: BIONICLE 0x51f6c0
static void edgracbCancelOptMenu(EDUIMENU *menu, EDUIMENU *parent) {
    edgra_active_menu = NULL;
    if (edgra_options_menu != NULL) {
        eduiMenuDestroy(edgra_options_menu);
        edgra_options_menu = NULL;
    }
}

/* Draws the cursor: axes, the tilt direction, the clump's area and the info box. */
// FUNCTION: BIONICLE 0x51f6f0
void edgraDrawCursor(void) {
    NUVTX_TC1 p[2];
    NUVEC orient;

    p[0].pnt.x = edgra_cam_pos.x - 0.5f;
    p[0].pnt.y = edgra_cam_pos.y;
    p[0].pnt.z = edgra_cam_pos.z;
    p[1].pnt.x = edgra_cam_pos.x + 0.5f;
    p[1].pnt.y = edgra_cam_pos.y;
    p[1].pnt.z = edgra_cam_pos.z;
    p[0].diffuse = -1;
    p[1].diffuse = -1;
    NuRndrLine3d(p, edgra_mtl, NULL);
    p[0].pnt.x = edgra_cam_pos.x;
    p[0].pnt.y = edgra_cam_pos.y - 0.5f;
    p[0].pnt.z = edgra_cam_pos.z;
    p[1].pnt.x = edgra_cam_pos.x;
    p[1].pnt.y = edgra_cam_pos.y + 0.5f;
    p[1].pnt.z = edgra_cam_pos.z;
    p[0].diffuse = -1;
    p[1].diffuse = -1;
    NuRndrLine3d(p, edgra_mtl, NULL);
    p[0].pnt.x = edgra_cam_pos.x;
    p[0].pnt.y = edgra_cam_pos.y;
    p[0].pnt.z = edgra_cam_pos.z - 0.5f;
    p[1].pnt.x = edgra_cam_pos.x;
    p[1].pnt.y = edgra_cam_pos.y;
    p[1].pnt.z = edgra_cam_pos.z + 0.5f;
    p[0].diffuse = -1;
    p[1].diffuse = -1;
    NuRndrLine3d(p, edgra_mtl, NULL);
    orient.x = 0.0f;
    orient.y = 0.5f;
    orient.z = 0.0f;
    NuVecRotateZ(&orient, &orient, edgra_rotz);
    NuVecRotateY(&orient, &orient, edgra_roty);
    p[0].pnt.x = edgra_cam_pos.x;
    p[0].pnt.y = edgra_cam_pos.y;
    p[0].pnt.z = edgra_cam_pos.z;
    p[1].pnt.x = edgra_cam_pos.x + orient.x;
    p[1].pnt.y = edgra_cam_pos.y + orient.y;
    p[1].pnt.z = edgra_cam_pos.z + orient.z;
    p[0].diffuse = 0xff0000ff;
    p[1].diffuse = 0xff0000ff;
    NuRndrLine3d(p, edgra_mtl, NULL);
    if (edgra_nearest == -1) {
        edbitsDrawCircleTilted(&edgra_cam_pos, edgra_size, 0xff0000ff, edgra_mtl, edgra_rotz, edgra_roty);
    } else if (GrassClumps[edgra_nearest].mode == 3) {
        edbitsDrawCircleTilted(&edgra_cam_pos, 0.5f, 0xff0000ff, edgra_mtl, edgra_rotz, edgra_roty);
    } else if (GrassClumps[edgra_nearest].area != 3 && GrassClumps[edgra_nearest].area != 4) {
        edbitsDrawCircleTilted(&edgra_cam_pos, edgra_size, 0xff0000ff, edgra_mtl, edgra_rotz, edgra_roty);
    } else {
        edbitsDrawCube(edgra_cam_pos.x, edgra_cam_pos.y, edgra_cam_pos.z, edgra_size, 0.0f, edgra_size, 0, 0, 0, edgra_rotz, edgra_roty, 0xff0000ff, edgra_mtl);
    }
    NuRndrRect2di(0x1720, 0x9b0, 0xdc0, 0x410, 0x80808080, edgra_mtl_zoff);
    NuRndrRect2di(0x1710, 0x8f0, 0xde0, 0xc0, 0x80000000, edgra_mtl_zoff);
    NuRndrLine2di(0x1710, 0x9b0, 0x1710, 0xdc8, 0x80000000, edgra_mtl_zoff);
    NuRndrLine2di(0x24f0, 0x9b0, 0x24f0, 0xdc8, 0x80000000, edgra_mtl_zoff);
    NuRndrLine2di(0x1710, 0xdc8, 0x24f0, 0xdc8, 0x80000000, edgra_mtl_zoff);
    NuQFntPushPrintMode(2);
    NuQFntPushCoordinateSystem(1);
    NuQFntSet(system_qfont);
    NuQFntSetColour(system_qfont, 0xe0e0e0e0);
    // STRING: BIONICLE 0x5dc1e0
    NuQFntPrintEx(system_qfont, 0x17c0, 0x988, 0, "Info Box");
    NuQFntSetColour(system_qfont, 0x80000000);
    if (edgra_copy_source != -1) {
        // STRING: BIONICLE 0x5ddc18
        NuQFntPrintEx(system_qfont, 0x17c0, 0xa50, 0, "Copy Clump Mode");
    } else if (edgra_instance_type == -1) {
        // STRING: BIONICLE 0x5ddc04
        NuQFntPrintEx(system_qfont, 0x17c0, 0xa50, 0, "Curr Inst: <none>");
    } else {
        // STRING: BIONICLE 0x5ddbf4
        NuQFntPrintEx(system_qfont, 0x17c0, 0xa50, 0, "Curr Inst: %s", edbits_base_scene->specials[edgra_instance_type].name);
    }
    if (edgra_editormode == 3) {
        if (edgra_nearest != -1) {
            // STRING: BIONICLE 0x5ddbe0
            NuQFntPrintEx(system_qfont, 0x17c0, 0xb90, 0, "Clump Size: %d/%d", GrassClumps[edgra_nearest].num, EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP);
        } else {
            // STRING: BIONICLE 0x5ddbd0
            NuQFntPrintEx(system_qfont, 0x17c0, 0xb90, 0, "Clump Size: -");
        }
    } else {
        // STRING: BIONICLE 0x5ddbbc
        NuQFntPrintEx(system_qfont, 0x17c0, 0xaf0, 0, "Base Size: %0.2f", edgra_size);
        // STRING: BIONICLE 0x5ddbac
        NuQFntPrintEx(system_qfont, 0x17c0, 0xb90, 0, "Clump Size: %d", edgra_clump_size);
    }
    // STRING: BIONICLE 0x5ddb98
    NuQFntPrintEx(system_qfont, 0x17c0, 0xc30, 0, "Used: %d/%d,%d/%d", edgra_units_used, 4096, edgra_clumps_used, EDGRA_MAX_CLUMPS);
    if (edgra_dpadmode == 0) {
        // STRING: BIONICLE 0x5ddb88
        NuQFntPrintEx(system_qfont, 0x17c0, 0xcd0, 0, "Dpad Mode: Size");
    } else if (edgra_dpadmode == 1) {
        // STRING: BIONICLE 0x5ddb78
        NuQFntPrintEx(system_qfont, 0x17c0, 0xcd0, 0, "Dpad Mode: Tilt");
    }
    // STRING: BIONICLE 0x5dadd4
    NuQFntPrintEx(system_qfont, 0x17c0, 0xd70, 0, "%5.2f", edgra_cam_pos.x);
    NuQFntPrintEx(system_qfont, 0x1c20, 0xd70, 0, "%5.2f", edgra_cam_pos.y);
    NuQFntPrintEx(system_qfont, 0x2080, 0xd70, 0, "%5.2f", edgra_cam_pos.z);
    NuQFntPopPrintMode();
    NuQFntPopCoordinateSystem();
}

/* Draws the cursor and the marks of the nearest clump or instance, then the menu. */
// FUNCTION: BIONICLE 0x51fd10
static void edgraRender(void) {
    edcamSet();
    edgraDrawCursor();
    if (edgra_nearest != -1) {
        if (GrassClumps[edgra_nearest].mode == 3) {
            if (edgra_mode == 1) {
                edbitsDrawDiagonalCross(GrassClumps[edgra_nearest].centre.x, GrassClumps[edgra_nearest].centre.y, GrassClumps[edgra_nearest].centre.z, 0.125f, 0xffff0000, edgra_mtl_zoff);
                if (edgra_nearest_instance != -1) {
                    edbitsDrawCross(GrassClumps[edgra_nearest].centre.x + IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].pos.x,
                                            IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].pos.y + GrassClumps[edgra_nearest].centre.y,
                                            IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].pos.z + GrassClumps[edgra_nearest].centre.z,
                                            0.125f, 0xff80ffff, edgra_mtl_zoff);
                }
            } else {
                edbitsDrawDiagonalCross(GrassClumps[edgra_nearest].centre.x, GrassClumps[edgra_nearest].centre.y, GrassClumps[edgra_nearest].centre.z, 0.125f, 0xff80ffff, edgra_mtl_zoff);
            }
        } else {
            edbitsDrawDiagonalCross(GrassClumps[edgra_nearest].centre.x, GrassClumps[edgra_nearest].centre.y, GrassClumps[edgra_nearest].centre.z, 0.125f, 0xff80ffff, edgra_mtl_zoff);
            if (GrassClumps[edgra_nearest].area != 3 && GrassClumps[edgra_nearest].area != 4) {
                edbitsDrawCircleTilted(&GrassClumps[edgra_nearest].centre, GrassClumps[edgra_nearest].size, 0xff80ffff, edgra_mtl, GrassClumps[edgra_nearest].rotz, GrassClumps[edgra_nearest].roty);
            } else {
                edbitsDrawCube(GrassClumps[edgra_nearest].centre.x, GrassClumps[edgra_nearest].centre.y, GrassClumps[edgra_nearest].centre.z, GrassClumps[edgra_nearest].size, 0.0f, GrassClumps[edgra_nearest].size, 0, 0, 0, GrassClumps[edgra_nearest].rotz, GrassClumps[edgra_nearest].roty, 0xff80ffff, edgra_mtl);
            }
        }
    }
    if (edgra_active_menu != NULL) {
        eduiMenuRender(edgra_active_menu);
    }
}

/* Makes the materials and the matrix and vector buffers. */
// FUNCTION: BIONICLE 0x51fed0
static void edgraInit(void) {
    int i;

    edgraClumpsReset();
    edgra_mtl = NuMtlCreate(1);
    edgra_mtl->diffuse.r = 0.5f;
    edgra_mtl->diffuse.g = 0.5f;
    edgra_mtl->diffuse.b = 0.5f;
    edgra_mtl->attrib.cull = 2;
    edgra_mtl->attrib.zmode = 0;
    edgra_mtl->alpha = 1.0f;
    edgra_mtl->attrib.alpha = 0;
    NuMtlUpdate(edgra_mtl);
    edgra_mtl_zoff = NuMtlCreate(1);
    edgra_mtl_zoff->diffuse.r = 0.5f;
    edgra_mtl_zoff->diffuse.g = 0.5f;
    edgra_mtl_zoff->diffuse.b = 0.5f;
    edgra_mtl_zoff->attrib.cull = 2;
    edgra_mtl_zoff->attrib.zmode = 3;
    edgra_mtl_zoff->alpha = 1.0f;
    edgra_mtl_zoff->attrib.alpha = 0;
    NuMtlUpdate(edgra_mtl_zoff);
    if (gra_ptr == NULL) {
        edgra_mtxbuffer = NuMemAllocAt(0x40080, 0xac6);
        edgra_vecbuffer = NuMemAllocAt(0xc000, 0xac8);
    } else {
        edgra_mtxbuffer = (void *)((gra_ptr->intaddr + 15) & ~15);
        gra_ptr->intaddr = ((gra_ptr->intaddr + 15) & ~15) + 0x40080;
        edgra_vecbuffer = (void *)((gra_ptr->intaddr + 15) & ~15);
        gra_ptr->intaddr = ((gra_ptr->intaddr + 15) & ~15) + 0xc000;
    }
    for (i = 0; i < EDGRA_MAX_CLUMPS; i++) {
        GrassClumps[i].vector_stack = NULL;
    }
    edgra_free_vecbuffer = edgra_vecbuffer;
    edgra_instance_type = -1;
}

/* Moves clump ix's vectors to the end of the vector buffer (the buffer is a stack). */
// FUNCTION: BIONICLE 0x520080
void edgraSortVectorBuffer(int ix) {
    NUVEC temp_stack[256];
    void *next;
    int size;
    int i;

    if (ix != -1 && ix != edgra_last_clump_in_buffer) {
        if (GrassClumps[ix].vector_stack != 0) {
            size = GrassClumps[ix].num * sizeof(NUVEC);
            NuMemMove(temp_stack, GrassClumps[ix].vector_stack, size);
            next = GrassClumps[ix].vector_stack + GrassClumps[ix].num;
            NuMemMove(GrassClumps[ix].vector_stack, next, (char *)edgra_free_vecbuffer - (char *)next);
            NuMemMove((char *)edgra_free_vecbuffer - size, temp_stack, size);
            edgra_last_clump_in_buffer = ix;
            for (i = 0; i < EDGRA_MAX_CLUMPS; i++) {
                if (i != ix && GrassClumps[i].num != 0 && GrassClumps[i].vector_stack > GrassClumps[ix].vector_stack) {
                    GrassClumps[i].vector_stack = (NUVEC *)((unsigned int)GrassClumps[i].vector_stack - size);
                }
            }
            GrassClumps[ix].vector_stack = (NUVEC *)((char *)edgra_free_vecbuffer - size);
            edgraInitAllClumps();
        }
    }
}

/* Finds the clump nearest the cursor (ndist: the best distance so far, negative for none). */
// FUNCTION: BIONICLE 0x520180
void edgraDetermineNearestClump(float ndist) {
    float dist;
    int i;
    NUVEC distv;

    if (edgra_nearest != -1) {
        NuVecSub(&distv, &edgra_cam_pos, &GrassClumps[edgra_nearest].centre);
        dist = distv.x * distv.x + distv.y * distv.y + distv.z * distv.z;
        if (dist == 0.0f) {
            return;
        }
    }
    edgra_nearest = -1;
    for (i = 0; i < EDGRA_MAX_CLUMPS; i++) {
        if (GrassClumps[i].num != 0) {
            NuVecSub(&distv, &edgra_cam_pos, &GrassClumps[i].centre);
            dist = distv.x * distv.x + distv.y * distv.y + distv.z * distv.z;
            if (ndist < 0.0f || dist < ndist) {
                edgra_nearest = i;
                ndist = dist;
            }
        }
    }
    if (edgra_nearest != -1) {
        edgraSortVectorBuffer(edgra_nearest);
    }
}

/* Loads a saved page of clumps into the first free page slot, taking its matrices and
 * vectors from ptr (or the editor's buffers); returns the page, or -1. */
// FUNCTION: BIONICLE 0x5202a0
int edgraLoadPage(char *file, NUGSCN *base_scene, void *terrain, VARIPTR *ptr, VARIPTR *endptr) {
    int i;
    int j;
    int version;
    int numclumps;
    int numunits;
    int numdummyreads;
    char tname[20];
    int maxversion;
    int pageid;
    int ix;
    int ix2;
    void *mtxbuffer;
    void *vecbuffer;
    edgra_clump *ReadClump;

    maxversion = 8;
    pageid = -1;
    for (i = 0; i < 8; i++) {
        if (edgra_page_used[i] == 0) {
            pageid = i;
            break;
        }
    }
    if (pageid == -1) {
        return pageid;
    }
    if (edbits_editmode == 1 && edgra_mtxbuffer != 0) {
        mtxbuffer = edgra_mtxbuffer;
    } else {
        mtxbuffer = ptr->voidptr;
    }
    mtxbuffer = (void *)(((unsigned int)mtxbuffer + 15) & ~15);
    edgra_page_matrix_stack[pageid] = mtxbuffer;
    EdFileSetMedia(1);
    if (EdFileOpen(file, NUFILE_READ) != 0) {
        EdFileSetReadWrongEndianess(1);
        version = EdFileReadInt();
        if (version > maxversion || version < 1) {
            EdFileSetReadWrongEndianess(0);
            EdFileClose();
            return -1;
        }
        numclumps = EdFileReadInt();
        if (edgra_clumps_used + numclumps > EDGRA_MAX_CLUMPS) {
            numclumps = EDGRA_MAX_CLUMPS - edgra_clumps_used;
        }
        if (version >= 8) {
            numunits = EdFileReadInt();
        } else {
            numunits = 4096;
        }
        if (edbits_editmode == 1 && edgra_vecbuffer != 0) {
            vecbuffer = edgra_vecbuffer;
        } else {
            vecbuffer = (char *)mtxbuffer + numunits * sizeof(NUMTX);
        }
        ix = 0;
        for (i = 0; i < numclumps; i++) {
            while (GrassClumps[ix].num != 0 && ix < EDGRA_MAX_CLUMPS) {
                ix++;
            }
            ReadClump = &GrassClumps[ix];
            EdFileRead(tname, 20);
            ReadClump->id = edbitsLookupInstance(tname, base_scene);
            ReadClump->num = EdFileReadInt();
            if (ReadClump->num < 4) {
                ReadClump->num = 4;
            }
            if (ReadClump->id == -1) {
                ReadClump->num = 0;
            }
            ReadClump->centre.x = EdFileReadFloat();
            ReadClump->centre.y = EdFileReadFloat();
            ReadClump->centre.z = EdFileReadFloat();
            ReadClump->size = EdFileReadFloat();
            ReadClump->wind = EdFileReadFloat();
            if (version >= 2) {
                ReadClump->reactive = EdFileReadInt();
            } else {
                ReadClump->reactive = 1;
            }
            if (version >= 3) {
                ReadClump->bendheight = EdFileReadFloat();
            } else {
                ReadClump->bendheight = 1.0f;
            }
            ReadClump->pageid = pageid;
            if (version >= 5) {
                ReadClump->area = EdFileReadChar();
                ReadClump->dist = EdFileReadChar();
            } else {
                ReadClump->area = 1;
                ReadClump->dist = 1;
            }
            if (version >= 6) {
                ReadClump->mode = EdFileReadChar();
            } else {
                ReadClump->mode = 1;
            }
            if (version >= 4) {
                ReadClump->seed = EdFileReadInt();
                ReadClump->minheight = EdFileReadFloat();
                ReadClump->maxheight = EdFileReadFloat();
            } else {
                ReadClump->seed = 0;
                ReadClump->minheight = 0.2f;
                ReadClump->maxheight = 1.7625f;
            }
            if (version >= 5) {
                ReadClump->rotz = EdFileReadShort();
                ReadClump->roty = EdFileReadShort();
            } else {
                ReadClump->rotz = 0;
                ReadClump->roty = 0;
            }
            if (version >= 6) {
                ReadClump->fadein = EdFileReadFloat();
                ReadClump->fadeout = EdFileReadFloat();
            } else {
                ReadClump->fadein = 15.0f;
                ReadClump->fadeout = 25.0f;
            }
            if (version >= 7) {
                ReadClump->terrflag = EdFileReadChar();
                ReadClump->tiltflag = EdFileReadChar();
                ReadClump->terroff = EdFileReadFloat();
            } else if (ReadClump->mode == 1) {
                ReadClump->fadein = 20.0f;
                ReadClump->fadeout = 20.0f;
                ReadClump->terrflag = 0;
                ReadClump->tiltflag = 0;
                ReadClump->terroff = 0.0f;
            } else if (ReadClump->mode == 2) {
                ReadClump->terrflag = 1;
                ReadClump->tiltflag = 1;
                ReadClump->terroff = 0.05f;
            } else if (ReadClump->mode == 3) {
                ReadClump->terrflag = 0;
                ReadClump->tiltflag = 0;
                ReadClump->terroff = 0.0f;
            }
            if (version >= 6 && ReadClump->mode == 3) {
                numdummyreads = 0;
                ix2 = 0;
                if (edgra_ind_clumps_used == EDGRA_MAX_INDIVIDUAL_CLUMPS) {
                    numdummyreads = ReadClump->num;
                    ReadClump->num = 0;
                } else {
                    while (IndGrassClumpsUsed[ix2] != 0) {
                        ix2++;
                    }
                    ReadClump->indlist = ix2;
                    IndGrassClumpsUsed[ix2] = 1;
                    if (ReadClump->num > EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP) {
                        numdummyreads = ReadClump->num - EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP;
                        ReadClump->num = EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP;
                    }
                }
                for (j = 0; j < ReadClump->num; j++) {
                    IndGrassClumps[ix2][j].pos.x = EdFileReadFloat();
                    IndGrassClumps[ix2][j].pos.y = EdFileReadFloat();
                    IndGrassClumps[ix2][j].pos.z = EdFileReadFloat();
                    IndGrassClumps[ix2][j].size = EdFileReadFloat();
                    IndGrassClumps[ix2][j].rotz = EdFileReadShort();
                    IndGrassClumps[ix2][j].roty = EdFileReadShort();
                }
                for (j = 0; j < numdummyreads; j++) {
                    EdFileReadFloat();
                    EdFileReadFloat();
                    EdFileReadFloat();
                    EdFileReadFloat();
                    EdFileReadShort();
                    EdFileReadShort();
                }
            }
            ReadClump->vector_stack = vecbuffer;
            if (version >= 8) {
                edgra_page_vectors_valid[pageid] = 1;
                for (j = 0; j < ReadClump->num; j++) {
                    ReadClump->vector_stack[j].x = EdFileReadFloat();
                    ReadClump->vector_stack[j].y = EdFileReadFloat();
                    ReadClump->vector_stack[j].z = EdFileReadFloat();
                }
            } else {
                edgra_page_vectors_valid[pageid] = 0;
            }
            vecbuffer = (NUVEC *)vecbuffer + ReadClump->num;
            edgra_last_clump_in_buffer = ix;
            edgra_free_vecbuffer = vecbuffer;
            if (i % edgra_clumpthin != 0 && edbits_editmode == 0) {
                ReadClump->num = 0;
            } else if (edgra_elementthin != 1 && edbits_editmode == 0) {
                ReadClump->num = (ReadClump->num + edgra_elementthin - 1) / edgra_elementthin;
            }
            if (ReadClump->num > 0) {
                edgra_clumps_used++;
            }
        }
        EdFileSetReadWrongEndianess(0);
        EdFileClose();
        edgra_nearest = -1;
        edgraDetermineNearestClump(1.0f);
        edgra_page_scene[pageid] = base_scene;
        edgra_page_used[pageid] = 1;
        edgra_page_terrain[pageid] = terrain;
        if (edgra_page_vectors_valid[pageid] != 0) {
            edgraCalculatePage(pageid, 0);
        }
        if (edbits_editmode == 1 && edgra_vecbuffer != 0) {
        } else {
            ptr->voidptr = vecbuffer;
        }
        return pageid;
    }
    return -1;
}

/* Loads the page from the editor's save directory, name and extension. */
// FUNCTION: BIONICLE 0x520890
static void edgracbFileLoad(EDUIMENU *menu, EDUIITEM *item, unsigned int buttons) {
    char fullname[256];
    char level_save_directory[256];
    char level_save_name[256];
    char level_save_extension[256];

    if (edbits_level_save_directory[0] == 0) {
        sprintf(level_save_directory, ".");
    } else {
        strcpy(level_save_directory, edbits_level_save_directory);
    }
    if (edbits_level_save_name[0] == 0) {
        sprintf(level_save_name, "grass");
    } else {
        strcpy(level_save_name, edbits_level_save_name);
    }
    if (edbits_level_save_extension[0] == 0) {
        sprintf(level_save_extension, "gra");
    } else {
        strcpy(level_save_extension, edbits_level_save_extension);
    }
    sprintf(fullname, "%s\\%s.%s", level_save_directory, level_save_name, level_save_extension);
    edgraClumpsReset();
    if (NuFileExists(fullname)) {
        edgraLoadPage(fullname, edbits_base_scene, edbits_base_terrain, NULL, NULL);
    }
    edgraInitAllClumps();
    // STRING: BIONICLE 0x5db9e4
    eduiCreateMessageMenu(menu, "Loaded OK", 1);
}

/* The options menu: the editor's sub-menus and the save and load commands. */
// FUNCTION: BIONICLE 0x5209d0
static void edgraInitOptMenu(void) {
    // STRING: BIONICLE 0x5dbaa0
    edgra_options_menu = eduiMenuCreate(70, 70, 220, 300, ed_fnt, edgracbCancelOptMenu, "Options");
    if (edgra_options_menu != NULL) {
        // STRING: BIONICLE 0x5ddca8
        eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbInstanceMenu, "Base Instance Select..."));
        if (edgra_nearest == -1) {
            // STRING: BIONICLE 0x5ddc94
            eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Change Instance..."));
        } else {
            eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbChangeInstanceMenu, "Change Instance..."));
        }
        // STRING: BIONICLE 0x5ddc84
        eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbClumpModeMenu, "Clump Mode..."));
        if (edgra_nearest == -1) {
            // STRING: BIONICLE 0x5ddc70
            eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Clump Properties..."));
        } else {
            eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbClumpPropertiesMenu, "Clump Properties..."));
        }
        // STRING: BIONICLE 0x5dd858
        eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbDpadModeMenu, "Dpad Mode..."));
        if (edgra_nearest == -1) {
            // STRING: BIONICLE 0x5ddc64
            eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Copy Clump"));
        } else {
            eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbCopyClump, "Copy Clump"));
        }
        if (edgra_copy_source == -1) {
            // STRING: BIONICLE 0x5ddc54
            eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edgrey, 0, 0, NULL, "Discard Copy"));
        } else {
            eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbDiscardCopy, "Discard Copy"));
        }
        // STRING: BIONICLE 0x5ddc48
        eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbFileSave, "Save Grass"));
        // STRING: BIONICLE 0x5ddc3c
        eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbFileLoad, "Load Grass"));
        // STRING: BIONICLE 0x5dcb9c
        eduiMenuAddItem(edgra_options_menu, eduiItemSelCreate(1, &edblack, 0, 0, edgracbSScaleMenu, "Super Scale..."));
    }
}

/* The cursor's pad input: picks clumps and units, places, creates and destroys them, and
 * resizes or tilts them with the d-pad. */
// FUNCTION: BIONICLE 0x520c40
void edgraDoInput(NUPAD *pad) {
    int i;
    NUVEC tvec;
    int index;

    if ((pad->paddata & 0x100) == 0) {
        edcamMove(pad);
    }
    if (pad->paddata & 0x100) {
        if ((pad->paddata_db & 0x20) && edgra_nearest != -1) {
            i = edgra_nearest;
            GrassClumps[i].seed = NuRand(0);
            edgraInitAllClumps();
        }
        if ((pad->paddata_db & 0x40) && edgra_nearest != -1) {
            if (edgra_mode == 1) {
                edgra_mode = 0;
            } else if (edgra_editormode == 3) {
                edgra_mode = 1;
            }
        }
        if (edgra_mode == 1) {
            if (edgra_nearest_instance == -1) {
                edgraDetermineNearestInstance(-1.0f);
            } else {
                if (pad->paddata_db & 0x8) {
                    edgra_nearest_instance++;
                    if (edgra_nearest_instance == GrassClumps[edgra_nearest].num) {
                        edgra_nearest_instance = 0;
                    }
                }
                if (pad->paddata_db & 0x2) {
                    edgra_nearest_instance--;
                    if (edgra_nearest_instance == -1) {
                        edgra_nearest_instance = GrassClumps[edgra_nearest].num - 1;
                    }
                }
            }
        } else if (edgra_nearest == -1) {
            edgraDetermineNearestClump(-1.0f);
        } else {
            if (pad->paddata_db & 0x8) {
                do {
                    edgra_nearest++;
                    if (edgra_nearest == EDGRA_MAX_CLUMPS) {
                        edgra_nearest = 0;
                    }
                } while (GrassClumps[edgra_nearest].num == 0);
                edgraSortVectorBuffer(edgra_nearest);
            }
            if (pad->paddata_db & 0x2) {
                do {
                    edgra_nearest--;
                    if (edgra_nearest == -1) {
                        edgra_nearest = EDGRA_MAX_CLUMPS - 1;
                    }
                } while (GrassClumps[edgra_nearest].num == 0);
                edgraSortVectorBuffer(edgra_nearest);
            }
        }
        if (edgra_mode == 1) {
            if (edgra_nearest != -1 && edgra_nearest_instance != -1) {
                index = GrassClumps[edgra_nearest].indlist;
                NuVecAdd(&tvec, &GrassClumps[edgra_nearest].centre, &IndGrassClumps[index][edgra_nearest_instance].pos);
                edcamSetPos(&tvec);
                edgra_rotz = IndGrassClumps[index][edgra_nearest_instance].rotz;
                edgra_roty = IndGrassClumps[index][edgra_nearest_instance].roty;
            }
        } else if (edgra_nearest != -1) {
            edcamSetPos(&GrassClumps[edgra_nearest].centre);
            edgra_editormode = GrassClumps[edgra_nearest].mode;
            edgra_instance_type = GrassClumps[edgra_nearest].id;
            if (edgra_editormode != 3) {
                edgra_size = GrassClumps[edgra_nearest].size;
                edgra_clump_size = GrassClumps[edgra_nearest].num;
                edgra_rotz = GrassClumps[edgra_nearest].rotz;
                edgra_roty = GrassClumps[edgra_nearest].roty;
            }
        }
    }
    edcamGetPosAng(&edgra_cam_pos, &edgra_cam_ax, &edgra_cam_ay);
    if ((pad->paddata & 0x100) == 0) {
        if (pad->paddata_db & 0x80) {
            edgraInitOptMenu();
            edgra_active_menu = edgra_options_menu;
        }
        if (pad->paddata_db & 0x40) {
            if (edgra_mode == 1) {
                edgraInstanceCreate(&edgra_cam_pos);
            } else if (edgra_instance_type != -1) {
                edgraClumpCreate(&edgra_cam_pos);
            }
        }
        if (pad->paddata & 0x20) {
            if (edgra_mode == 1) {
                if (edgra_nearest_instance != -1) {
                    edgraInstancePlace(edgra_nearest_instance, &edgra_cam_pos);
                }
            } else if (edgra_nearest != -1) {
                edgraClumpPlace(edgra_nearest, &edgra_cam_pos);
            }
        }
        if (pad->paddata_db & 0x10) {
            if (edgra_mode == 1) {
                if (edgra_nearest_instance != -1) {
                    edgraInstanceDestroy(edgra_nearest_instance);
                }
                edgra_nearest_instance = -1;
            } else {
                if (edgra_nearest != -1) {
                    edgraClumpDestroy(edgra_nearest);
                }
                edgra_nearest = -1;
            }
        }
    }
    if (edgra_dpadmode == 0) {
        if (edgra_editormode == 3) {
            if (edgra_nearest != -1 && edgra_nearest_instance != -1) {
                IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].size += (float)pad->l_algpad_u / 5000.0f;
                IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].size -= (float)pad->l_algpad_d / 5000.0f;
                if (IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].size > 1.0f) {
                    IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].size = 1.0f;
                }
                if (IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].size < 0.1f) {
                    IndGrassClumps[GrassClumps[edgra_nearest].indlist][edgra_nearest_instance].size = 0.1f;
                }
            }
            if (pad->l_algpad_u != 0 || pad->l_algpad_d != 0) {
                edgraInitAllClumps();
            }
        } else {
            edgra_size += (float)pad->l_algpad_u / 5000.0f;
            edgra_size -= (float)pad->l_algpad_d / 5000.0f;
            if (edgra_size < 0.1f) {
                edgra_size = 0.1f;
            } else if (edgra_size > 10.0f) {
                edgra_size = 10.0f;
            }
            if (pad->l_algpad_l == 255 || (pad->paddata_db & 0x8000)) {
                edgra_clump_size--;
            }
            if (pad->l_algpad_r == 255 || (pad->paddata_db & 0x2000)) {
                edgra_clump_size++;
            }
            if (edgra_clump_size < 4) {
                edgra_clump_size = 4;
            } else if (edgra_clump_size > 256) {
                edgra_clump_size = 256;
            }
        }
    } else if (edgra_dpadmode == 1) {
        edgra_roty += pad->l_algpad_r;
        edgra_roty -= pad->l_algpad_l;
        edgra_rotz += pad->l_algpad_u;
        if (edgra_rotz > 32768) {
            edgra_rotz = 32768;
        }
        edgra_rotz -= pad->l_algpad_d;
        if (edgra_rotz < -32768) {
            edgra_rotz = -32768;
        }
    }
}

/* Lets the menu process input if one is open; otherwise takes the pad and finds what
 * is nearest to the cursor. Returns whether the editor is left. */
// FUNCTION: BIONICLE 0x5212b0
static int edgraProc(float frametime, NUPAD *ctlpad) {
    if (edgra_active_menu != NULL) {
        eduiMenuProcess(edgra_active_menu, frametime, ctlpad);
        return 0;
    }
    edgraDoInput(ctlpad);
    if (edgra_mode == 1) {
        edgraDetermineNearestInstance(1.0f);
    } else {
        edgraDetermineNearestClump(1.0f);
    }
    return (ctlpad->paddata_db >> 11) & 1;
}

// GLOBAL: BIONICLE 0x609250
EDREG edgradesc = {NULL, NULL, "Grass Editor", edgraInit, edgraClose, edgraEnter, NULL, NULL, NULL, NULL, 0x73617267, edgraProc, edgraRender, 0};
