#ifndef EDGRA_H
#define EDGRA_H

#include "nutypes.h"
#include "numath.h"
#include "nugscn.h"
#include "nupad.h"

typedef struct eduimenu_s EDUIMENU;

/* The editor's grass clumps (gameapi/gamelib/edgra.c on the PS2; types are the PS2's). */

/* One clump of grass: a centre, a pool of units (individual clump) or vectors
 * (random clump) and the properties the editor menus change. */
typedef struct edgra_clump_s {
    int id;
    int num;
    NUVEC centre;
    float size;
    float wind;
    int reactive;
    float bendheight;
    char pageid;
    char area;
    char dist;
    char mode;
    int seed;
    float minheight;
    float maxheight;
    short rotz;
    short roty;
    float fadein;
    float fadeout;
    short indlist;
    char terrflag;
    char tiltflag;
    float terroff;
    NUMTX *matrix_stack;
    NUVEC *vector_stack;
} edgra_clump;

/* One unit of an individual clump. */
typedef struct edgra_indclump_s {
    NUVEC pos;
    float size;
    short rotz;
    short roty;
    NUVEC terrain_data;
} edgra_indclump;

enum {
    EDGRA_DPAD_MODE_SIZE = 0,
    EDGRA_DPAD_MODE_TILT = 1
};

enum {
    EDGRA_EDITOR_MODE_NORMAL = 0,
    EDGRA_EDITOR_MODE_PLACE = 1
};

extern EDUIMENU *edgra_active_menu;
extern EDUIMENU *edgra_options_menu;
extern int edgra_units_used;
extern int edgra_fadeunits_used;
extern int edgra_clumps_used;
extern int edgra_fadeclumps_used;
extern int edgra_pageid;
extern int edgra_rotz;
extern int edgra_roty;
extern int edgra_mode;
extern int edgra_dpadmode;
extern int edgra_editormode;
extern int edgra_last_clump_in_buffer;
extern NUVEC *edgra_free_vecbuffer;
extern void *edgra_mtxbuffer;
extern void *edgra_vecbuffer;
extern int edgra_copy_source;
extern int EDGRA_MAX_CLUMPS;
extern int EDGRA_MAX_INDIVIDUAL_CLUMPS;
extern int EDGRA_MAX_UNITS_PER_INDIVIDUAL_CLUMP;
extern edgra_clump *GrassClumps;
extern edgra_indclump **IndGrassClumps;
extern int *IndGrassClumpsUsed;
extern int edgra_ind_clumps_used;
extern NUVEC edgra_cam_pos;
extern int edgra_cam_ax;
extern int edgra_cam_ay;
extern float edgra_size;
extern int edgra_nearest;
extern int edgra_nearest_instance;
extern int edgra_instance_type;
extern int edgra_clump_size;
extern int edgra_page_used[8];
extern int edgra_page_on[8];
extern void *edgra_page_terrain[8];
extern NUMTX *edgra_page_matrix_stack[8];
extern int edgra_page_vectors_valid[8];
extern NUGSCN *edgra_page_scene[8];

/* gameapi/gamelib/edbits.c's registered scene and terrain (PS2 names). */
extern NUGSCN *edbits_base_scene;
extern void *edbits_base_terrain;
extern int edbits_editmode;
int edbitsLookupInstance(char *name, NUGSCN *base_scene);

/* gameapi/gamelib/NewTerrain.c */
void TerrainSetCur(void *CurrentScene);
void *TerrainGetCur(void);


/* static in edgra.c; a stub stands in for it */
void edgraInitOptMenu(void);

void edgraSetup(VARIPTR *buffer, VARIPTR buffer_end, int numclumps, int numindclumps, int numunitsperindclump);
void edgraCalculatePage(char pageid, int shadowcast);
void edgraStartPage(char pageid);
void edgraStopPage(char pageid);
void edgraInitAllClumps(void);
void edgraClumpsReset(void);
void edgraDetermineNearestInstance(float ndist);
void edgraClumpPlace(int sel, NUVEC *pos);
void edgraInstancePlace(int sel, NUVEC *pos);
int edgraClumpCreate(NUVEC *pos);
void edgraInstanceCreate(NUVEC *pos);
void edgraClumpDestroy(int sel);
void edgraInstanceDestroy(int sel);
int edgraFileSave(char *file);
int edgraLoadPage(char *file, NUGSCN *base_scene, void *terrain, VARIPTR *ptr, VARIPTR *endptr);
void edgraDoInput(NUPAD *pad);
void edgraSortVectorBuffer(int ix);
void edgraDetermineNearestClump(float ndist);

#endif
