#ifndef EDPTL_H
#define EDPTL_H

#include "nutypes.h"
#include "numath.h"
#include "numtl.h"
#include "nugscn.h"
#include "nupad.h"
#include "debris.h"
#include "edtools/edui.h"

/* The particle-effect editor (gameapi/gamelib/edptl.c on the PS2; types and names are
 * the PS2's): placed effect instances, the effect-type editing menus, saving/loading
 * of effect pages. */

enum {
    EDPP_DPAD_MODE_EMITROT = 0,
    EDPP_DPAD_MODE_GRAVROT = 1,
    EDPP_DPAD_MODE_CNT = 2
};

/* One placed instance of an effect type (0x54 bytes). */
typedef struct edpp_ptldesc_s {
    NUVEC pos;
    int type;
    int handle;
    short rotz;
    short roty;
    short emitrotz;
    short emitroty;
    short emitrotx;
    float offset;
    char name[16];
    int trigger_type;
    int trigger_id;
    float trigger_var;
    short refrotz;
    short refroty;
    float refoff;
    float refbounce;
    short group_id;
    unsigned short priority;
    char dynamic_priority;
    char pageid;
    char detail_levels;
} EDPP_PTLDESC;

extern int edpp_instances_used;
extern int edpp_types_used;
extern int edpp_create_type;
extern int edpp_copy_mode;
extern float edpp_copy_size;
extern int edpp_copy_enclosed;
extern int edpp_copy_source_count;
extern int edpp_copy_source[8];
extern NUVEC edpp_copy_source_vec;
extern EDPP_PTLDESC edpp_ptls[512];
extern NUVEC edpp_cam_pos;
extern NUMTL *edpp_mtl;
extern int edpp_curr;
extern int edpp_emitrotz;
extern int edpp_emitroty;
extern int edpp_emitrotx;
extern int edpp_rotz;
extern int edpp_roty;
extern int edpp_refrotz;
extern int edpp_refroty;
extern int edpp_copyrotz;
extern int edpp_copyroty;
extern float edpp_offset;
extern EDUIMENU *edpp_active_menu;
extern NUFNT *ed_fnt;
extern EDUIATTR edblack;
extern EDUIATTR eddarkred;
extern char edpp_effect_list;

/* gameapi/gamelib/debris.c: the effect types' storage (PS2 name). */
extern debinftype *effecttypes;
extern int maxdebkeys;
extern int EDPP_MAX_TYPES;

void edppPtlDestroy(int ix);
int edppPtlCreate(NUVEC *pos, int type);
int edppPtlCreateCopy(NUVEC *pos, int source);
int edppPtlPlace(int sel, NUVEC *pos);
void edppMultipleCopyCopy(void);
void edppMultipleCopyPaste(void);
void edppDrawSpheres(debinftype *dt, int handle);
void edppDrawTorus(debinftype *dt, int handle);
void edppDetermineNearest(float ndist);
void edppHighlightNearest(void);
void edppRender(void);
void edppDrawCursor(void);
void edppDeleteEffect(int effectid);

/* gameapi/gamelib/debris.c / debris_pc.c functions the editor calls (PS2 names). */
void DebrisOrientation(int key, short rotz, short roty);
void DebrisEmitterOrientation(int key, short emitrotz, short emitroty, short emitrotx);
int LookupDebrisEffectPageIgnore(char *name, char pageid, int ignoreid);

/* gameapi/gamelib/edbits.c (PS2 names; not decompiled yet). */
extern int edbits_particle_level_page;
extern NUGSCN *edbits_base_scene;
void edbitsDrawCube(float cx, float cy, float cz, float dx, float dy, float dz, int rot1z, int rot1y, int rot1x,
                    int rot2z, int rot2y, int diffuse, NUMTL *mtl);
void edbitsDrawCross(float cx, float cy, float cz, float d, unsigned int diffuse, NUMTL *mtl);
void edbitsDrawTorus(NUVEC *pos, float r1, float r2, float r3, unsigned int color, NUMTL *mtl);
void edbitsDrawSphere(NUVEC *pos, float r, unsigned int colour, NUMTL *mtl);

#endif
