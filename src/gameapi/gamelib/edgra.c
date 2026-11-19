#include "edgra.h"
#include "nuvec.h"
#include "numem.h"
#include "nuobject.h"
#include "nupad.h"
#include "nuwind.h"
#include "nurand.h"
#include <string.h>
#include "edtools/edcam.h"
#include "edtools/edfile.h"

/* The editor's grass: clumps of wind-blown, distance-faded grass objects, placed with
 * the pad and saved per page (gameapi/gamelib/edgra.c on the PS2). */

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

// GLOBAL: BIONICLE 0x3547730
NUVEC edgra_cam_pos;

// GLOBAL: BIONICLE 0x6c892c
EDUIMENU *edgra_active_menu;

// GLOBAL: BIONICLE 0x6c8930
EDUIMENU *edgra_options_menu;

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
