#ifndef CHARBASE_H
#define CHARBASE_H

extern "C" {
#include "numath.h"
#include "nutypes.h"
#include "nuanim.h"
#include "nuhgobj.h"
#include "nuanimbuffer.h"
#include "nufpar.h"
#include "listman.h"
}

/* gameapi/charsys/charbase.cpp: the character system's base (character definitions from
 * the .cha text files, animation states, instances). Names and layouts are the PS2
 * prototype's debug info. */

struct charpoidef_s {
    short name;
    short id;
};
typedef charpoidef_s CHARPOIDEF;

struct charjointdef_s {
    short name;
    short id;
};
typedef charjointdef_s CHARJOINTDEF;

struct charanim_s {
    short anim_name;
    unsigned char bsa : 1;
    unsigned char noload : 1;
    unsigned char Pad;
    NUANIMDATA2 *anim;
    NUANIMDATAHDR *animhdr;
};
typedef charanim_s CHARANIM;

struct charanimnext_s {
    short group_name;
    short entry_name;
    short next_group_name;
    short group;
    short next_group;
    short entry;
    float if_cycle_ge;
    float if_cycle_le;
    float entry_time;
    float blend_time;
    float vel_sin_scale;
    float vel_sin_offset;
    float lock_before_time;
    char vel_sin_apply;
    unsigned char match_cycle : 1;
    unsigned char use_blend_vel : 1;
    unsigned char use_run_vel : 1;
    unsigned char freeze_current : 1;
    unsigned char autoselect : 1;
    unsigned char autoalways : 1;
    unsigned char use_frames : 1;
    unsigned char hold : 1;
    char after;
    char pad[5];
    NUVEC blend_vel;
    NUVEC run_vel;
};
typedef charanimnext_s CHARANIMNEXT;

struct charanimflag_s {
    float base_from;
    float base_to;
    float from;
    float to;
    unsigned int bit_mask;
    unsigned char use_frames : 1;
    unsigned char pad[3];
};
typedef charanimflag_s CHARANIMFLAG;

struct charanimsem_s {
    void *data;
    float base_from;
    float base_to;
    float from;
    float to;
    char state_id;
    char entry_id;
    char handler_id;
    unsigned char debounce : 1;
    unsigned char frames : 1;
};
typedef charanimsem_s CHARANIMSEM;

typedef void charbasesemfn(struct charinst_s *i, struct charanimsem_s *sem, void *data);
struct charanimsem_s;
typedef void charbasesemparsefn(NUFPAR *fp, struct charanimsem_s *sem);

struct charanimsemhandler_s {
    char *name;
    charbasesemfn *EventFn;
    charbasesemparsefn *ParseFn;
};
typedef charanimsemhandler_s CHARANIMSEMHANDLER;

typedef void charpoifn(struct charinst_s *i, NUMTX *mtx, void *data, struct charanimpoiinfo_s *poi);
typedef void charbasepoidataparsefn(NUFPAR *fp, struct charanimpoiinfo_s *poi);

struct charanimpoidatahandler_s {
    char *name;
    charbasepoidataparsefn *ParseFn;
    charpoifn *ChannelFn;
};
typedef charanimpoidatahandler_s CHARANIMPOIDATAHANDLER;

struct charanimpoiinfo_s {
    short handler;
    short datatype;
    void *data;
    float base_from;
    float base_to;
    float from;
    float to;
    char id;
    char state_id;
    char entry_id;
    unsigned char debounce : 1;
    unsigned char frames : 1;
    unsigned char first_call : 1;
};
typedef charanimpoiinfo_s CHARANIMPOIINFO;

struct charanimsfx_s {
    int id;
    float time;
};
typedef charanimsfx_s CHARANIMSFX;

struct charanimlayerinfo_s {
    unsigned short layer_mask[2];
    float from;
    float to;
};
typedef charanimlayerinfo_s CHARANIMLAYERINFO;

struct charanimentry_s {
    short name;
    short anim;
    short bsa;
    short next;
    short sems;
    short activepois;
    short sfxs;
    short layers;
    short layers_on;
    short layers_off;
    short anim_flags;
    NUVEC blend_vel;
    NUVEC run_vel;
    NUVEC terr_off;
    NUVEC tbrscale;
    float rate;
    float ratecontrol_scale;
    float ratecontrol_min;
    float ratecontrol_max;
    float blend_time;
    float blend_out_time;
    float speedrate;
    float vel_sin_scale;
    float vel_sin_offset;
    float vel_from;
    float vel_to;
    float lock_before_time;
    float terr_r;
    float terr_sy;
    float exit_time;
    float loop_time;
    short ratecontrol_id;
    short exit_frame;
    short loop_frame;
    unsigned short anim_attr;
    unsigned char ratecontrol_x : 1;
    unsigned char ratecontrol_y : 1;
    unsigned char ratecontrol_z : 1;
    unsigned char ratecontrol_anim : 1;
    unsigned char loop_at_end : 1;
    unsigned char hold_at_end : 1;
    unsigned char speedrate_cycle : 1;
    unsigned char track_root : 1;
    unsigned char backwards : 1;
    char vel_sin_apply;
    char next_cnt;
    char sem_cnt;
    char anim_flag_cnt;
    char activepoicnt;
    char sfxcnt;
    char layer_cnt;
    char layer_on_cnt;
    char layer_off_cnt;
    char blend_pri;
};
typedef charanimentry_s CHARANIMENTRY;

struct charanimgroup_s {
    short name;
    short entry_cnt;
    short cutanimid;
    short entries;
};
typedef charanimgroup_s CHARANIMGROUP;

struct chardef_s {
    short name;
    short obj_name;
    short data_path;
    short refcnt;
    short used : 1;
    float friction;
    NUVEC tbrscale;
    NUHGOBJ *obj;
    void *appdata;
    float terr_r;
    float terr_sy;
    NUVEC terr_off;
    short global_poi_cnt;
    VARIPTR start;
    VARIPTR end;
    char *text_base;
    CHARANIMGROUP *anim_groups;
    CHARANIMENTRY *anim_entries;
    CHARANIM *anims;
    CHARPOIDEF *poidefs;
    CHARJOINTDEF *jointdefs;
    CHARANIMPOIINFO *activepoi_base;
    CHARANIMSEM *sem_base;
    CHARANIMFLAG *animflag_base;
    CHARANIMNEXT *animnext_base;
    CHARANIMSFX *animsfx_base;
    CHARANIMLAYERINFO *animlayer_base;
    short text_size;
    short anim_group_cnt;
    short anim_entry_cnt;
    short anim_cnt;
    short poi_def_cnt;
    short joint_def_cnt;
    short active_poi_cnt;
    short sem_cnt;
    short animflag_cnt;
    short animnext_cnt;
    short animsfx_cnt;
    short animlayer_cnt;
    VARIPTR def_start;
    VARIPTR def_end;
    chardef_s *prev;
    chardef_s *succ;
};
typedef chardef_s CHARDEF;

struct charanimstate_s {
    int state;
    CHARANIMGROUP *group;
    CHARANIMENTRY *entry;
    float realtime;
    float time;
    float cycle_time;
    float rate;
    NUVEC root_trans;
    NUVEC run_vel;
    float vel_sin_scale;
    float vel_sin_offset;
    int vel_sin_apply;
    NUVEC blend_vel;
    float blend_time;
    float lock_before_time;
    int frozen : 1;
    int hold_at_end : 1;
    int loopcnt;
    unsigned int sem_db;
    unsigned int poi_db;
};
typedef charanimstate_s CHARANIMSTATE;

struct charpoireq_s {
    charpoireq_s *succ;
    charpoireq_s *prev;
    CHARANIMPOIINFO *poi;
    int id;
    charpoifn *Fn;
    void *data;
};
typedef charpoireq_s CHARPOIREQ;

typedef void charjointfn(void);

struct charjointreq_s {
    charjointreq_s *succ;
    charjointreq_s *prev;
    int id;
    charjointfn *Fn;
    void *data;
};
typedef charjointreq_s CHARJOINTREQ;

typedef void charpostrndrfn(struct charinst_s *i, NUMTX *mtx_array);

struct tbrinfo_s {
    NUVEC offset;
    NUVEC scale;
    float pad;
    int orientation;
    int handle;
    int timebaserender : 1;
    int inhibit : 1;
    int promoted : 1;
    int tbr_begun : 1;
    int clipflag;
    NUVEC min;
    NUVEC max;
    NUVEC cs;
    short update_time;
    short sortix;
};
typedef tbrinfo_s TBRINFO;

struct charinst_s {
    NUMTX mtx;
    CHARDEF *cd;
    CHARANIMSTATE cur_state;
    CHARANIMSTATE next_state;
    float blend_val;
    NUVEC anim_vel;
    float ratecontrols[8];
    NUVEC lastpos;
    int state_cache;
    int flag_cache;
    float terr_r;
    float terr_sy;
    float terr_yoff;
    NUVEC terr_off;
    CHARPOIREQ *poilist_head;
    CHARPOIREQ *poilist_tail;
    CHARJOINTREQ *jointlist_head;
    CHARJOINTREQ *jointlist_tail;
    charpostrndrfn *post_rfn;
    void *post_rdata;
    TBRINFO tbrinfo;
    void *poi_channel_data;
    nuhgobjevalanimblendrootfn *rootfn;
    void *rootdata;
    int anim_pair : 1;
    int disable_shadow : 1;
    float speedscale;
    void *sem_data;
    unsigned short layer_on_mask;
    unsigned short layer_off_mask;
    unsigned int anim_flags;
    unsigned int anim_flags_on;
    unsigned int anim_flags_off;
};
typedef charinst_s CHARINST;

struct chariteratepoi_s {
    short global_ix;
    short group_ix;
    short entry_ix;
    short item_ix;
};
typedef chariteratepoi_s CHARITERATOR;

typedef void (*CHARBASEMODULEINIT)(int id, VARIPTR *ptr, VARIPTR end);
typedef void (*CHARBASEMODULEFN)(CHARINST *i, void *data);

struct charmodulefuncs_s {
    char *name;
    int datasize;
    int dataalign;
    CHARBASEMODULEINIT initialise;
    CHARBASEMODULEFN create;
    CHARBASEMODULEFN destroy;
    CHARBASEMODULEFN process;
    CHARBASEMODULEFN render;
};
typedef charmodulefuncs_s CHARMODULE;

struct charmoduleinfo_s {
    CHARMODULE module;
    int offset;
};
typedef charmoduleinfo_s CHARMODULEINFO;

enum {
    TBR_PORTRAIT = 0,
    TBR_LANDSCAPE = 1
};

typedef void *charbaseappdataallocfn(void);
typedef void charbaseappdatafreefn(void *data);
typedef void charbaseappdataparsefn(NUFPAR *fp, CHARDEF *cd);
typedef void *charbaseallocfn(int size, int align);
typedef char *charbasestringallocfn(char *txt);
typedef void charbasesfxplayfn(int id, NUVEC *pos, float vol);
typedef int charbasesfxlookupfn(char *pname);

extern charbaseappdataallocfn *charbaseAppDataAlloc;
extern charbaseappdatafreefn *charbaseAppDataFree;
extern charbaseallocfn *charbaseAlloc;
extern charbasestringallocfn *charbaseStringAlloc;
extern charbasesfxplayfn *charbaseSFXPlay;
extern charbasesfxlookupfn *charbaseSFXLookUp;

void charbaseAddPOIDataHandler(char *name, charbasepoidataparsefn *parsefn, charpoifn *channelfn);
int charbaseAddAnimFlag(char *name);
extern CHARMODULEINFO char_modules[32];
extern NULSTHDR *charinst_pool;
void charbaseModuleFree(CHARINST *i);
void charbaseFreeInst(CHARINST *ci);
int charbaseUpdateInst(CHARINST *i, float time_inc);
int charbaseSetAnim(CHARINST *i, int state, int flags);
int charbaseRenderInst(CHARINST *i, NUMTX *altmtx, NUMTX *mtx_array, unsigned short *layer_mask, int simple_eval);
int charbaseEvalInst(CHARINST *i, NUMTX *altmtx, NUMTX *mtx_array, unsigned short *layer_mask, int simple_eval);
void charbaseModuleAlloc(CHARINST *i);
CHARINST *charbaseAllocInstByCharDef(CHARDEF *cd);
void charbaseModuleUpdate(CHARINST *i);
int charbaseAddModule(CHARMODULE *module, VARIPTR *ptr, VARIPTR end);

/* charbaseInit's tag list (a 0-terminated list of tag, value pairs). Only
 * CB_CHARMAXANIMFLAGS is a name from the original (a string in xSetAnimFlag); the rest
 * are ours, after the globals each one sets. */
enum {
    CB_END = 0,
    CB_CHARMAXCHARDEFS = 1,
    CB_CHARMAXANIMS = 2,
    CB_CHARMAXANIMNEXTS = 3,
    CB_CHARMAXANIMSEMS = 4,
    CB_CHARMAXANIMENTRYS = 5,
    CB_CHARMAXANIMGROUPS = 6,
    CB_CHARMAXINSTS = 7,
    CB_CHARMAXPOIDEFS = 8,
    CB_CHARMAXPOIREQS = 9,
    CB_CHARMAXANIMPOIS = 10,
    CB_CHARMAXJOINTDEFS = 11,
    CB_CHARMAXJOINTREQS = 12,
    CB_STRINGALLOC = 13,
    CB_APPDATAALLOC = 14,
    CB_APPDATAFREE = 15,
    CB_APPDATAPARSE = 16,
    CB_USEPAKFILE = 17,
    CB_DONTUSEPAKFILE = 18,
    CB_CHARMAXANIMLAYERS = 19,
    CB_CHARMAXPOIDATAHANDLERS = 20,
    CB_CHARMAXSEMHANDLERS = 21,
    CB_CHARMAXANIMSFXS = 22,
    CB_SFXPLAY = 23,
    CB_SFXLOOKUP = 24,
    CB_MODULE = 25,
    CB_ALLOC = 26,
    CB_CHARMAXANIMFLAGS = 27
};
void charbaseInit(VARIPTR *ptr, VARIPTR end, ...);
int charbaseIteratePOIData(CHARDEF *cd, charpoifn *handler, CHARITERATOR *i, void **rv);
int charbaseGetTotalModuleDataSize(void);
int charbaseIterateAnimEntries(CHARDEF *cd, CHARITERATOR *i, CHARANIMENTRY **rv);
void charbaseProcessAnimFlags(CHARINST *i);
int charbaseFindPOI(CHARINST *i, char *name);
int charbaseGetPOIMtx(CHARINST *i, NUMTX *mtx_array, char *poiname, NUMTX *mtx);
int charbaseFindPOIByDef(CHARDEF *cd, char *name);
void charbaseFlushPOIList(CHARINST *i);
int charbaseFindJoint(CHARINST *i, char *name);
int charbaseFindJointByDef(CHARDEF *cd, char *name);
int charbaseRequestJoint(CHARINST *i, int id, charjointfn *Fn, void *data);
int charbaseProcessJointList(CHARINST *i, void **joint_data, int *joints, int size);
void charbaseRelocateCharDef(CHARDEF *cd, VARIPTR *ptr, VARIPTR end);
CHARDEF *charbaseDefineCharacterByName(NUFPAR *fp, char *name, VARIPTR *ptr, VARIPTR end);
CHARDEF *charbaseFindCharDef(char *name);
CHARDEF *charbaseGetCharDef(CHARDEF *cd);
int charbaseCloseCharDef(CHARDEF *cd);
void charbaseLoadAnimationStateId(CHARDEF *cd, int state, VARIPTR *buffer, VARIPTR end);
void charbaseUnloadAnimationStateId(CHARDEF *cd, int state);
void charbaseUnloadAnimations(CHARDEF *cd);
int charbaseFindAnimState(CHARINST *i, char *name);
int charbaseFindAnimStateByDef(CHARDEF *cd, char *name);
CHARANIMNEXT *EvalNextAnim(CHARINST *i, CHARANIMSTATE *st, CHARANIMENTRY *en, int nextstate);

/* The other charsys modules' level-load fixups (charsfx, charptl, charvfx; not decompiled yet). */
void charsfxSetConsoleId(int id);
void charsfxFixup(void);
void charptlFixup(void);
void charvfxFixup(void);

#endif
