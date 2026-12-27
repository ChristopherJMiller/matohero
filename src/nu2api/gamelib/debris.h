#ifndef DEBRIS_H
#define DEBRIS_H

#include "numath.h"
#include "nutypes.h"
#include "nugscn.h"
#include "numtl.h"

/* The game's particle ("debris") system, gameapi/gamelib/debris.c and
 * gamelib/ps2/debris_ps.c on PS2: not decompiled yet. Declarations for the engine code
 * that uses it (cutscenes, rain); types and names are the PS2's, the stubs are in
 * gamelib_stubs.c. */

typedef struct {
    float t;
    float r;
    float g;
    float b;
} DEBRIS_OLD_COLOUR_SLOT;

typedef struct {
    float t;
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char pad;
} DEBRIS_COLOUR_SLOT;

typedef struct {
    float t;
    float a;
} DEBRIS_ALPHA_SLOT;

typedef struct {
    float t;
    float w;
} DEBRIS_WIDTH_SLOT;

typedef struct {
    float t;
    float h;
} DEBRIS_HEIGHT_SLOT;

typedef struct {
    float t;
    float r;
} DEBRIS_ROTATION_SLOT;

typedef struct {
    float t;
    float x;
} DEBRIS_JIBBER_X_SLOT;

typedef struct {
    float t;
    float y;
} DEBRIS_JIBBER_Y_SLOT;

typedef struct {
    float t;
    float r;
} DEBRIS_COLLISION_SPHERE_SLOT;

typedef struct {
    float t;
    float r;
} DEBRIS_COLLISION_TORUS_SLOT;

typedef struct {
    int id;
    int type;
    int delay;
} DEBRIS_SOUND;

/* A debris effect type (0x420 bytes). */
typedef struct {
    char id[16];
    char listid;
    char pageid;
    char csdisable;
    char disposallock;
    short debnum;
    short partspersec;
    float ival_offset;
    float ival_on;
    float ival_on_ran;
    float ival_off;
    float ival_off_ran;
    char gensort;
    char gencode;
    char mat;
    char efftab;
    float radius;
    float cuton;
    float cutoff;
    float drawcutoff;
    float soundcutoff;
    float camcutoff;
    float emitmag;
    NUVEC variable_emit;
    NUVEC variable_start;
    NUVEC start_velocity;
    float rsx, rsy, rsz;
    float osx, osy, osz;
    float rvx, rvy, rvz;
    float ovx, ovy, ovz;
    float grav;
    float etime;
    short uw;
    char frames;
    char rate;
    float uvanim;
    float jibxfreq;
    float jibxamp;
    float jibyfreq;
    float jibyamp;
    DEBRIS_COLOUR_SLOT colslot[8];
    DEBRIS_ALPHA_SLOT alpslot[8];
    float distortx;
    float distorty;
    float minsize;
    float maxsize;
    DEBRIS_WIDTH_SLOT wslot[8];
    DEBRIS_HEIGHT_SLOT hslot[8];
    float minrot;
    float maxrot;
    DEBRIS_ROTATION_SLOT rotslot[8];
    DEBRIS_JIBBER_X_SLOT jibxslot[8];
    DEBRIS_JIBBER_Y_SLOT jibyslot[8];
    float u1;
    float v1;
    float u2;
    float v2;
    void *DmaDebTypePointer; /* PartHeader * */
    float timeused;
    DEBRIS_COLLISION_SPHERE_SLOT sphereslot[8];
    char numspheres;
    char drawflag;
    unsigned char damageflags;
    char repeatflag;
    float maxthin;
    NUVEC repeatbox;
    float torusbaseradius1;
    float torusbaseradius2;
    float toruslife;
    DEBRIS_COLLISION_TORUS_SLOT torusradius1slot[8];
    DEBRIS_COLLISION_TORUS_SLOT torusradius2slot[8];
    DEBRIS_COLLISION_TORUS_SLOT torusradius3slot[8];
    short variable_key[8];
    DEBRIS_SOUND sounds[4];
    short numghosts;
    short starpoints;
    float ghosttime;
    float ramptime;
    float starratio;
} debinftype;

/* The effect type everything starts as: debris.c's nulleffecttype, cl's 0x420 bytes of a debinftype, copied into t. Where
 * pointers are 8 bytes DmaDebTypePointer (cl's 0x2a8) is 8 bytes and the fields after it 4 further on, so the words
 * go field by field around it (docs/64bit.md 5, step 9). */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
typedef char check_debinftype_x64[__builtin_offsetof(debinftype, DmaDebTypePointer) == 0x2a8 &&
                                          __builtin_offsetof(debinftype, timeused) == 0x2b0 &&
                                          sizeof(debinftype) >= 0x2b0 + (0x420 - 0x2ac) ? 1 : -1];
static __inline void bh_debris_nulleffecttype(debinftype *t, const unsigned int *w) {
    __builtin_memcpy(t, w, __builtin_offsetof(debinftype, DmaDebTypePointer));
    t->DmaDebTypePointer = (void *)(bh_uintptr_t)w[0x2a8 / 4];
    __builtin_memcpy(&t->timeused, w + 0x2ac / 4, 0x420 - 0x2ac);
}
#define DEBRIS_NULLEFFECTTYPE(t, w) bh_debris_nulleffecttype(t, w)
#else
#define DEBRIS_NULLEFFECTTYPE(t, w) (*(t) = *(debinftype *)(w))
#endif

/* One quad of a DMA particle type: three corners and a colour. The PC's layout (0x28
 * bytes); the PS2's PartList is 0x20. */
typedef struct {
    NUVEC p0;
    NUVEC p1;
    NUVEC p2;
    unsigned int colour;
} PartList;

/* A DMA particle type's header: the PS2's PartHeader (0x890 bytes) reshaped for the PC
 * (0xa4c): the quads' texture coordinates, then 64 quads. */
typedef struct {
    int DmaHeader[4];
    float ZClip;
    float grav;
    int DmaBody[4];
    float u0;
    float v0;
    float u1;
    float v1;
    int pad[5];
    PartList Data[64];
} PartHeader;

/* One particle. */
typedef struct {
    float x;
    float y;
    float z;
    float time;
    float mx;
    float my;
    float mz;
    float etime;
} uv1deb;

/* A chunk of 32 particles, after the PS2's DMA header. */
typedef struct {
    int dmadata[2];
    int unpackdata[2];
    int giftaginfo[4];
    uv1deb debris[32];
    int mscnt;
    int pad[3];
} uv1debdata;

/* A chunk of 12 glass particles. */
typedef struct {
    int dmadata[2];
    int unpackdata[2];
    int giftaginfo[4];
    uv1deb debris[12];
    int mscnt;
    int pad[3];
} uv1debdatag;

typedef struct debrissphere_s {
    NUVEC pos;
    NUVEC mom;
    float t;
} debrissphere;

/* A running effect: its particles in up to 32 chunks. */
typedef struct debkeydatatype_s {
    NUMTX clipmtx;
    NUMTX rotmtx;
    NUMTX emitrotmtx;
    union {
        uv1debdata *normal;
        uv1debdatag *glass;
        int *pointer;
    } chunk[32];
    short count; /* chunks */
    short type;
    char active;
    char disposallock;
    short debcount;
    short disposed;
    short pointer; /* the next particle to emit */
    short reqcount;
    short reqdebcount;
    float x;
    float y;
    float z;
    float toffx;
    float toffy;
    float toffz;
    float toffmx;
    float toffmy;
    float toffmz;
    float emitmx;
    float emitmy;
    float emitmz;
    uv1deb *(*genptr)(struct debkeydatatype_s *current_deb_key, debinftype *debinfo, float emittime);
    void (*gencode)(struct debkeydatatype_s *current_deb_key, debinftype *debinfo, uv1deb *deb);
    struct debkeydatatype_s *next;
    struct debkeydatatype_s *prev;
    short rotory;
    short rotorz;
    int instances;
    short delay;
    char detail_levels;
    float prev_ontime;
    float ontime;
    float offtime;
    debrissphere spheres[8];
    short sphere_next;
    short sphere_offset;
    float sphere_next_emit;
    int trigger_type;
    int trigger_id;
    float trigger_var;
    short refrotz;
    short refroty;
    float refoff;
    float refbounce;
    short sound_next[4];
    short group_id;
    short room_id;
    char status;
    char sounds;
    char renderflag;
    char drawflag;
    char dynamic_priority;
    char created;
    void *gscene; /* NUGSCENE * */
    float cliprad;
    NUVEC clipminvec;
    NUVEC clipmaxvec;
    float camdist;
    float birth;
    float lastpart;
    unsigned short priority;
    short index;
    VARIPTR user_data;
} debkeydatatype;

/* A chunk waiting in the render stack of its draw type (0x64 bytes). */
typedef struct particlechunkrendertype_s {
    union {
        uv1debdata *normal;
        uv1debdatag *glass;
        int *pointer;
    } chunk;
    debinftype *debinfo;
    debkeydatatype *debdata;
    NUMTX rotmtx;
    float x;
    float y;
    float z;
    struct particlechunkrendertype_s *prev;
    struct particlechunkrendertype_s *next;
    unsigned short priority;
} particlechunkrendertype;

enum {
    DEBRIS_CHUNK_CONTROL_FREE = 0,
    DEBRIS_CHUNK_CONTROL_FREE_AND_UNLINK = 1,
    DEBRIS_CHUNK_CONTROL_SORT_DMA = 2,
    DEBRIS_CHUNK_CONTROL_RETURN_TO_STACK = 3,
    DEBRIS_CHUNK_CONTROL_CHANGE_COLOUR = 4,
    DEBRIS_CHUNK_CONTROL_DO_BOUNCEY = 5,
    DEBRIS_CHUNK_CONTROL_DO_BOUNCEXZ = 6,
    DEBRIS_CHUNK_CONTROL_FREE_GLASS = 7,
    DEBRIS_CHUNK_CONTROL_RETURN_TO_STACK_GLASS = 8,
    DEBRIS_CHUNK_CONTROL_SORT_DMA_GLASS = 9
};

/* A deferred action on a chunk (0x2c bytes). */
typedef struct debris_chunk_control_s {
    union {
        uv1debdata *normal;
        uv1debdatag *glass;
        int *pointer;
    } chunk;
    float time;
    int action;
    debkeydatatype *owner;
    struct debris_chunk_control_s *next;
    int ivariable;
    float fvariable;
    short type;
    short refrotz;
    short refroty;
    float refoff;
    float refbounce;
} DEBRIS_CHUNK_CONTROL;

extern float globaltime;
extern float panelglobaltime;
extern int globalframes;
extern float renderglobaltime;
extern float renderpanelglobaltime;
extern float timeincrement;
extern debinftype **debtab;
extern debkeydatatype *debkeydata;
extern PartHeader **DmaDebTypes;
extern int freeDmaDebType;
extern int EDPP_MAX_DMADEBTYPES;

extern int edpp_page_used[8];
extern unsigned char object_switches[128];
extern NUVEC *CutoffCameraVec;
extern float debris_thinning_level;
extern int debris_detail_level;
extern int forced_debris_thinning;
extern int debris_render_group;
typedef uv1deb *(*DEBGENFN)(struct debkeydatatype_s *current_deb_key, debinftype *debinfo, float emittime);
typedef void (*DEBGENCODEFN)(struct debkeydatatype_s *current_deb_key, debinftype *debinfo, uv1deb *deb);
extern DEBGENFN gensorttab[13];
extern DEBGENCODEFN gencodetab[7];

void NuPartDrawChunk(void *chunk, PartHeader *hdr, NUMTL *mtl, float ltime, NUMTX *mtx, int mode, float distortx, float distorty, float cutoff, float camcutoff);
uv1deb *NuPartDrawBatch(int qwc, void *start, PartHeader *hdr, NUMTL *mtl, float ltime, NUMTX *mtx, float distortx, float distorty, int mode, float camcutoff);
void NuPartSetRepeatBox(NUVEC *box);

/* The PC's queue of particle batches (gamelib/pc/debris_pc.c fills it, NuRndrFlushPrims in
 * debris_d3d.cpp draws it; names ours): quad vertices, then per batch a copy of the
 * material, where its vertices start and how many there are, whether it is glass (fxid
 * 0x82, drawn after the rest against a copy of the back buffer) and the distortion it was
 * built with. */
typedef struct debrisvtx_s {
    NUVEC pos;
    unsigned int diffuse;
    float u;
    float v;
} DEBRISVTX;

typedef struct debrisbatch_s {
    NUMTL mtl;
    int start;
    int nverts;
    char glass;
    char pad[3];
    float distortx;
    float distorty;
} DEBRISBATCH;

#ifdef __cplusplus
extern "C" {
#endif
#ifdef __clang__
/* The whole pools there (debris_pc.c), of unknown bound here. */
extern DEBRISVTX debris_verts[];
extern DEBRISBATCH debris_batches[];
#else
extern DEBRISVTX debris_verts[1];
extern DEBRISBATCH debris_batches[1];
#endif
extern int debris_nverts;
extern int debris_nbatches;
extern char debris_glass_used;
extern float ed_camera_plane[4];
#ifdef __cplusplus
}
#endif

void DebrisDraw(int pause, int which);
void DebrisRenderToTarget(void);
void *DebrisInitChunk(void *buffer, int *size);
void *DebrisInitDmaDebType(void *buffer, int *size);
void RemoveChunkFromRenderStack(particlechunkrendertype *chunk, particlechunkrendertype **stack);
void AddChunkToRenderStack(particlechunkrendertype *chunk, particlechunkrendertype **stack);
void LinkDmaParticalSets(int **table, int count);
VARIPTR vpDmaTag_End(VARIPTR ptr);
VARIPTR vpDmaTag_EndEx(VARIPTR ptr, unsigned int d0, unsigned int d1);
int SolveQuadratic(float a, float b, float c, float *t1, float *t2);
int DebAlloc(void);
void AddChunkControlToStack(DEBRIS_CHUNK_CONTROL *chunk, DEBRIS_CHUNK_CONTROL **stack);
void RemoveChunkControlFromStack(DEBRIS_CHUNK_CONTROL *chunk, DEBRIS_CHUNK_CONTROL **stack);
void RemoveAnyChunkControls(int *whichchunk);
void DebrisStatusAlwaysOff(int *key);
void DebrisStatusNormal(int *key);
void DebFreeChunksInstantly(int *key);
void DebFreeOrphansInstantly(debinftype *dt);
void DebFreeAllChunksInstantly(void);
void DebReAlloc(debkeydatatype *debkey, int newdebcount);
void DebReAlloc2(debkeydatatype *debkey);
void DebFree(int *key);
void DebFreeInstantly(int *key);
int LookupDebrisEffectPage(char *name, char pageid);
int LookupDebrisEffectPageOnly(char *name, char pageid);
void GenericDebinfoDmaTypeUpdate(debinftype *debinfo);
void DebrisSetup(VARIPTR *buffer, VARIPTR buffer_end, char *texturename, int numchunks, int numkeys, int numtypes);
void DebrisSetup2(VARIPTR *buffer, VARIPTR buffer_end, VARIPTR *trashbuffer, VARIPTR trashend, char *texturename,
                  int numchunks, int numkeys, int numtypes);
void DebFreeAllCreatedEffects(void);
void DebrisOrientation(int key, short rotz, short roty);
void DebrisEmitterOrientation(int key, short emitrotz, short emitroty, short emitrotx);
void DebrisProcessTriggers(void);
void DebrisProcessGeneration(void);
void DebrisProcessControlChunks(int index);
void DebrisReAllocPending(void);
void Debris(int pause);
void AddFiniteShotDebrisEffect(int *key, int type, NUVEC *pos, int repeats);
void AddDebrisEffect(int *keyptr, int type, float x, float y, float z);
void DebrisPopulateInstance(int key, float time);
void AddVariableShotDebrisEffectTimed1(int type, NUVEC *pos, int partspersec, float timeincrement, short emitrotz,
                                       short emitroty, NUMTX *rotmtx);
void AddVariableShotDebrisEffect(int type, NUVEC *pos, int numdeb, short emitrotz, short emitroty);
void AddVariableShotDebrisEffectTimed3(int type, NUVEC *pos, NUVEC *mom, int partspersec, float timeincrement,
                                       NUMTX *emitrotmtx, NUMTX *rotmtx);
void DebrisOrientationMtx(int key, NUMTX *rotmtx);
void DebrisPosOrientationMtx(int key, NUMTX *posrotmtx);
void DebrisEmitterOrientationMtx(int key, NUMTX *emitrotmtx);
void DebrisEmitterPos(int key, float x, float y, float z);
void DebrisReflectionOrientation(int key, short refrotz, short refroty, float refoff, float refbounce);
int DebrisGetParticleCount(int key);
void DebrisStartOffsetEx(debkeydatatype *dkey, float offset);
void DebrisStartOffset(int key, float offset);
void DebrisSetTrigger(int key, int trigger_type, int trigger_id, float trigger_var);
void DebrisSetGroupID(int key, short group_id);
void DebrisSetPriority(int key, unsigned short priority, char dynamic_priority);
unsigned short DebrisQueryPriority(int type);
void DebrisSetRoomID(int key, NUGSCN *scene);
void DebrisSetDetailLevels(int key, int levels);
void RemoveDebrisEffectFromStack(debkeydatatype *effect);
void AddVariableShotDebrisEffectMtx3(int type, NUVEC *pos, NUVEC *mom, int numdeb, NUMTX *emitrotmtx, NUMTX *rotmtx);
void AddVariableShotDebrisEffectTimed5(int type, NUVEC *pos, NUVEC *mom, NUVEC *emitmom, int partspersec,
                                       float timeincrement, NUMTX *emitrotmtx, NUMTX *rotmtx,
                                       unsigned short priority, int dynamic_priority);
void DebrisDrawCalculateClipBoxes(debinftype *dt, debkeydatatype *dk);
void DebrisSetTimeIncrement(float ti);
void DebrisTimeSlip(int whichtimer);
void DebrisProcessTimeSlip(void);
void DebrisCleanUpDmaDebTypeTables(void);
void DebrisReScale(int type, float scale);
char *DebrisGetName(int type);
float DebrisGetDuration(int type);
int LookupDebrisEffectPageIgnore(char *name, char pageid, int ignoreid);
int LookupDebrisEffect(char *name);
void DebrisRegisterCutoffCameraVec(NUVEC *vec);
float CameraEmitterDistance(NUVEC *pos);
void DebrisGlassInit(void);
void DebrisSetSeed(unsigned int seed);
void DebrisSetThinningLevel(float level);
void DebrisSetForcedThinning(int forced);
uv1deb *GenDebIndex(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime);
uv1deb *GenDebIndexRadial(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime);
uv1deb *GenDebIndexRadialRotor(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime);
uv1deb *GenDebIndexImprovedRadial(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime);
uv1deb *GenDebIndexRadialStar(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime);
uv1deb *GenDebIndexSpheroid(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime);
uv1deb *GenDebIndexBounceY(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime);
uv1deb *GenDebIndexBounceXZ(debkeydatatype *current_deb_key, debinftype *debinfo, float emittime);
void DebrisProcessSpheres(uv1deb *deb, float nextemit, debinftype *debinfo, debkeydatatype *current_deb_key,
                          int offsetting);

#endif
