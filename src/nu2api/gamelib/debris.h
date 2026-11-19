#ifndef DEBRIS_H
#define DEBRIS_H

#include "numath.h"
#include "nutypes.h"

/* The game's particle ("debris") system, gameapi/gamelib/debris.c and
 * gamelib/ps2/debris_ps.c on PS2: not decompiled yet. Declarations for the engine code
 * that uses it (cutscenes, rain); types and names are the PS2's, the stubs are in
 * gamelib_stubs.c. */

/* A debris effect type (only the start of the PS2's 0x420 bytes). */
typedef struct {
    char id[16];
    char listid;
    char pageid;
    char csdisable;
    char disposallock;
    short debnum;
    short partspersec;
} debinftype;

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
        void *glass; /* uv1debdatag * */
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
    void *genptr;
    void *gencode;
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

extern float globaltime;
extern float timeincrement;
extern debinftype **debtab;
extern debkeydatatype *debkeydata;

int DebAlloc(void);
void DebReAlloc(debkeydatatype *debkey, int newdebcount);
void DebReAlloc2(debkeydatatype *debkey);
void DebFreeInstantly(int *key);
int LookupDebrisEffectPage(char *name, char pageid);
int LookupDebrisEffectPageOnly(char *name, char pageid);
unsigned short DebrisQueryPriority(int type);
char *DebrisGetName(int type);
void GenericDebinfoDmaTypeUpdate(debinftype *debinfo);
void AddFiniteShotDebrisEffect(int *key, int type, NUVEC *pos, int repeats);
void AddDebrisEffect(int *keyptr, int type, float x, float y, float z);
void DebrisPopulateInstance(int key, float time);
void AddVariableShotDebrisEffectTimed3(int type, NUVEC *pos, NUVEC *mom, int partspersec, float timeincrement,
                                       NUMTX *emitrotmtx, NUMTX *rotmtx);
void DebrisOrientationMtx(int key, NUMTX *rotmtx);
void DebrisPosOrientationMtx(int key, NUMTX *posrotmtx);
void DebrisEmitterOrientationMtx(int key, NUMTX *emitrotmtx);
void DebrisEmitterPos(int key, float x, float y, float z);

#endif
