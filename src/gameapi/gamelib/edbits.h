#ifndef EDBITS_H
#define EDBITS_H

#include "nutypes.h"
#include "numath.h"
#include "numtl.h"
#include "nugscn.h"
#include "edtools/edui.h"

/* gameapi/gamelib/edbits.c: the editor's helpers (save paths, registered scenes, debug
 * drawing, instance lookup). PS2 names; a few are ours (see the source). */

extern char edbits_general_save_directory[256];
extern char edbits_general_save_name[256];
extern char edbits_general_save_extension[256];
extern char edbits_level_save_directory[256];
extern char edbits_level_save_name[256];
extern char edbits_level_save_extension[256];
extern NUGSCN *edbits_base_scene;
extern NUGSCN *edbits_things_scene;
extern void *edbits_base_terrain;
extern int edbits_particle_general_page;
extern int edbits_part_general_page;
extern int edbits_particle_char_page;
extern int edbits_particle_level_page;
extern int edbits_override_backups;
extern int edbits_types_error;
extern int edbits_anim_page;
extern int edbits_editmode;
extern int *edbits_editor_enabled;
extern EDUIATTR edblack;
extern EDUIATTR edgrey;
extern EDUIATTR eddarkred;
extern EDUIATTR edred;
extern unsigned char object_switches[128];

void edbitsRegisterSaveFormat(char *general_save_directory, char *general_save_name, char *general_save_extension,
                              char *level_save_directory, char *level_save_name, char *level_save_extension);
void edbitsRegisterBaseScene(NUGSCN *scn);
void edbitsRegisterThingsScene(NUGSCN *scn);
void edbitsRegisterBaseTerrain(void *ter);
void edbitsDrawCube(float cx, float cy, float cz, float dx, float dy, float dz, int rot1z, int rot1y, int rot1x,
                    int rot2z, int rot2y, int diffuse, NUMTL *mtl);
void edbitsDrawDiagonalCross(float cx, float cy, float cz, float d, unsigned int diffuse, NUMTL *mtl);
void edbitsDrawCross(float cx, float cy, float cz, float d, unsigned int diffuse, NUMTL *mtl);
void edbitsDrawOvalTilted(NUVEC *pos, float rx, float rz, unsigned int color, NUMTL *mtl, int rotz, int roty);
void edbitsDrawCircleTilted(NUVEC *pos, float rad, unsigned int color, NUMTL *mtl, int rotz, int roty);
void edbitsDrawTorus(NUVEC *pos, float r1, float r2, float r3, unsigned int color, NUMTL *mtl);
void edbitsDrawSphere(NUVEC *pos, float r, unsigned int colour, NUMTL *mtl);
int edbitsLookupInstance(char *name, NUGSCN *base_scene);

#endif
