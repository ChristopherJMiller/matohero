#ifndef PART_H
#define PART_H

#include "numath.h"
#include "nuvec.h"
#include "numtx.h"
#include "nutypes.h"
#include "nugscn.h"
#include "rtl/rtl.h"

/* The part (particle object) system: gameapi/effects/objects/part.c on the PS2. Types and
 * names are the PS2's (a PART is a moving 3D object, a PART_TYPEDESC an effect type and a
 * PART_EMITDESC a running emitter of them). */

typedef void PartFn_Extra(struct PART_s *part);
typedef void PartFn_Deflect(struct PART_s *part);
typedef void PartFn_Impact(struct PART_s *part);
typedef void PartFn_Move(struct PART_s *part, float dt);
typedef void PartFn_Collide(struct PART_s *part);
typedef void PartFn_Kill(struct PART_s *part, int mode);
typedef void PartFn_Update(struct PART_s *part);
typedef void PartFn_Stop(struct PART_s *part);
typedef void PartFn_Stolen(struct PART_s *part);
typedef int PartFn_Draw(struct PART_s *part);

enum {
    KILLPART_NORMAL = 0,
    KILLPART_COLLISION = 1,
    KILLPART_COLLECTED = 2,
    KILLPART_MISC1 = 3,
    KILLPART_MISC2 = 4,
    KILLPART_MISC3 = 5
};

/* A live part (0x220 bytes). */
typedef struct PART_s {
    NUMTX mtx;
    NUMTX lastmtx;
    NUVEC mom;
    NUVEC min;
    NUVEC max;
    NUVEC impact_pos;
    NUVEC impact_norm;
    NUVEC target_pos;
    NUVEC start_pos;
    void *owner;
    void *target;
    float target_radius;
    float radius;
    float collide_radius;
    float gravity;
    float bounce;
    float height;
    float time;
    float scaletime;
    float life;
    float lifeleft;
    float maxlifeleft;
    unsigned int flags;
    int rotate_x;
    int rotate_y;
    int rotate_z;
    int rotate_variation_x;
    int rotate_variation_y;
    int rotate_variation_z;
    int rotate_speed_x;
    int rotate_speed_y;
    int rotate_speed_z;
    int rotate_speed[2];
    unsigned short xrot;
    unsigned short yrot;
    unsigned short zrot;
    short i_obj;
    short gdeb;
    unsigned char rotate_axis[2];
    unsigned int active : 1;
    unsigned int stopped : 1;
    unsigned int impact : 1;
    unsigned int lit : 1;
    unsigned int impacted_platform : 1;
    unsigned int scaledir : 2;
    unsigned int use_target_pos : 1;
    unsigned int doomed : 1;
    unsigned int on_screen : 1;
    unsigned int been_on_screen : 1;
    unsigned int damageGoodie : 1;
    unsigned int damageBaddie : 1;
    unsigned int tinted : 1;
    unsigned int misc1 : 1;
    NUHSPECIAL hspecial;
    NUHSPECIAL *ptr_hspecial;
    NUGOBJ *gobj;
    NUCOLOUR3 lcol[3];
    NUVEC ldir[3];
    NUVEC lamb;
    PartFn_Extra *ExtraFn;
    PartFn_Move *MoveFn;
    PartFn_Deflect *DeflectFn;
    PartFn_Impact *ImpactFn;
    PartFn_Collide *CollideFn;
    PartFn_Kill *KillFn;
    PartFn_Update *UpdateFn;
    PartFn_Stop *StopFn;
    PartFn_Stolen *StolenFn;
    PartFn_Draw *DrawFn;
    int local_gdeb_emitter;
    int *gdeb_emitter;
    int *gdeb_light;
    int gdeb_trail1;
    int gdeb_trail2;
    float gdeb_trail1_persec;
    float gdeb_trail2_persec;
    int gdeb_impact;
    int gdeb_die;
    int gpart_impact;
    int terrainId;
    unsigned short damage;
    signed char id;
    signed char ignoreId;
    char firstframe;
    signed char hit_tertype;
    unsigned char owner_flags;
    signed char player_id;
    float general_float;
    void *streak;
    float draw_scale;
    char pad_to_16b[8];
} PART;

/* What AddPart takes (0xc8 bytes). */
typedef struct ADDPART_s {
    NUMTX *mtx;
    NUVEC *pos;
    NUVEC *mom;
    void *owner;
    void *target;
    float radius;
    float collide_radius;
    float gravity;
    float bounce;
    NUHSPECIAL *hspecial;
    NUGOBJ *gobj;
    int i_obj;
    unsigned int flags;
    PartFn_Extra *ExtraFn;
    PartFn_Move *MoveFn;
    PartFn_Deflect *DeflectFn;
    PartFn_Impact *ImpactFn;
    PartFn_Collide *CollideFn;
    PartFn_Kill *KillFn;
    PartFn_Update *UpdateFn;
    PartFn_Stop *StopFn;
    PartFn_Stolen *StolenFn;
    PartFn_Draw *DrawFn;
    int make_emitter;
    int *emitter;
    int trail1;
    int trail2;
    float trail1_persec;
    float trail2_persec;
    int impact_debris;
    int impact_part;
    int die_debris;
    int *light;
    int light_id;
    float height;
    float frametime;
    int ignore_id;
    RTLDATA *rtl;
    NUVEC tint;
    float lifeleft;
    int rotate_x;
    int rotate_y;
    int rotate_z;
    int rotate_variation_x;
    int rotate_variation_y;
    int rotate_variation_z;
    float draw_scale;
    unsigned char owner_flags;
    unsigned char pad1;
    unsigned char pad2;
    unsigned char pad3;
} ADDPART;

enum {
    PART_SOUND_OFF = 0,
    PART_SOUND_ONEDGE = 1,
    PART_SOUND_OFFEDGE = 2,
    PART_SOUND_PERPART = 3,
    PART_SOUND_CONTINUOUS = 4,
    PART_SOUND_REGULAR = 5
};

/* A part effect type (0xdc bytes). */
typedef struct part_typedesc_s {
    char id[16];
    short object[8];
    char objectscene[8];
    char objectcount;
    char objectdistribution;
    char pageid;
    char listid;
    float maxlife;
    float ranmaxlife;
    float speed;
    float grav;
    float persec;
    float bounce;
    NUVEC varstart;
    NUVEC varemit;
    float ival_on;
    float ival_on_ran;
    float ival_off;
    float ival_off_ran;
    int instancerotx;
    int instanceroty;
    int instancerotz;
    int instancevarrotx;
    int instancevarroty;
    int instancevarrotz;
    unsigned int flags;
    int trail1_debris;
    int trail2_debris;
    float trail1_debris_persec;
    float trail2_debris_persec;
    int emitter_debris;
    int impact_debris;
    int impact_part;
    char impact_part_name[16];
    int die_debris;
    int sound_id[4];
    char sound_type[4];
    float cutoff;
    float tintr;
    float tintg;
    float tintb;
} PART_TYPEDESC;

/* A running emitter (0x6c bytes). */
typedef struct part_emitdesc_s {
    NUVEC pos;
    int type;
    char type_name[16];
    float lastemit;
    float ontime;
    float offtime;
    short emitrotz;
    short emitroty;
    short emitrotx;
    char pageid;
    char objectcounter;
    int repeats;
    float birth;
    char sounds;
    char active;
    float camdist;
    short trigger_type;
    short trigger_id;
    int handle;
    short rotz;
    short roty;
    float offset;
    float trigger_var;
    short refrotz;
    short refroty;
    float refoff;
    float refbounce;
    short group_id;
    unsigned short priority;
    char dynamic_priority;
} PART_EMITDESC;

enum {
    PARTAXIS_X = 1,
    PARTAXIS_Y = 2,
    PARTAXIS_Z = 3
};

#define MAX_PART_TYPES 64
#define MAX_PART_EMITS 40

extern int MAXPARTS;
extern float PARTSCALEUPTIME;
extern void *PartRTL;
extern unsigned int partseed;
extern float partglobaltime;
extern int part_types_used;
extern int part_emits_used;
extern int part_page_used[8];
extern int part_page_on[8];
extern NUGSCN *part_page_scene[8];
extern PART_TYPEDESC part_types[MAX_PART_TYPES];
extern PART_EMITDESC part_emits[MAX_PART_EMITS];
extern short part_platimpactlist[4];
extern int part_platimpactcnt;
extern PART *Part;
extern ADDPART Default_ADDPART;

void ResetParts(void);
void InitParts(int maxparts, VARIPTR *ptr, VARIPTR *endptr);
void NewPartRotation(PART *part);
void NewPartOrderedRotation(PART *part);
void PartTimeSlip(void);
void KillPart(PART *part, int mode);
void PARTStartOffset(int key, float offset);
int PARTLookupType(char *name);
int PARTLookupTypePageOnly(char *name, int page);
int GetMaxPartTypes(void);
char *GetPartName(int type);
float PARTGetTotalOnTime(int type);
float PARTGetTotalOffTime(int type);
int AddPARTEffect(int type, NUVEC *pos);
void RemovePARTEffect(int key);
void PARTEmitterPos(int key, float x, float y, float z);
int AddFiniteShotPART(int type, NUVEC *pos, int repeats);
PART *AddPart(ADDPART *ap);
void UpdatePartEmits(float frametime);
void UpdateParts(float frametime);
void DrawParts(int paused);

/* edpart.c: the effect pages (levels load theirs). */
int edpartLoadPage(char *file, char list, NUGSCN *base_scene);
void edpartStartPage(char pageid);
void edpartStopPage(char pageid);
void edpartClearPage(char pageid);

/* PS2: another file's (collision against terrain), not decompiled yet. */
void CastPart(PART *part, float time);

/* gamelib/debris.c's `__inline` camera distance. */
float CameraEmitterDistance(NUVEC *pos);

#endif
