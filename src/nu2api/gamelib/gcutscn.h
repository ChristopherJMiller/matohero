#ifndef GCUTSCN_H
#define GCUTSCN_H

/* PS2: gamelib/gcutscn.c. Cutscenes: animated cameras, rigid objects, characters and
 * locators played from a .cu2 file (layouts from the PS2 prototype; only the parts the
 * decompiled code uses are typed). */

#include "nuanim.h"
#include "nucamera.h"
#include "nuanimbuffer.h"
#include "nuanimv3.h"
#include "nugscn.h"
#include "nuhgobj.h"
#include "numtl.h"
#include "numath.h"
#include "nutypes.h"

typedef struct NUSTATEANIM_s {
    int nchanges;
    float *frames;
    unsigned char *states;
} NUSTATEANIM;

typedef struct NUGCUTCAMTGT_s {
    NUVEC *tgt;
    float frame;
    float nframes;
    char camid;
    char pad[3];
} NUGCUTCAMTGT;

typedef struct NUGCUTCAM_s {
    NUMTX mtx;
    unsigned char flags;
    unsigned char id;
    unsigned char anim_ix;
    unsigned char CamAnimFlags;
    unsigned char pad[12];
} NUGCUTCAM;

typedef struct instNUGCUTCAM_s {
    unsigned char flags;
    unsigned char tgt_ix;
    char pad[2];
} instNUGCUTCAM;

typedef struct NUGCUTCAMSYS_s {
    unsigned int ncutcams;
    NUGCUTCAM *cutcams;
    NUANIMDATA2 *camanim;
    NUSTATEANIM *camchanges;
    char initial_camid;
    char remap_table[10];
    unsigned char pad;
    NUANIMDATA2 *camanim2;
    NUSTATEANIM *camfocuschanges;
    int Unused[2];
} NUGCUTCAMSYS;

typedef enum {
    LOCATOR_NO_DIRECTION = 0,
    LOCATOR_UP = 1,
    LOCATOR_DOWN = 2,
    LOCATOR_X = 3,
    LOCATOR_NEGX = 4,
    LOCATOR_Y = 5,
    LOCATOR_NEGY = 6,
    LOCATOR_Z = 7,
    LOCATOR_NEGZ = 8
} LOCATORDIRECTION;

typedef struct NUGCUTLOCATOR_s {
    NUMTX mtx;
    NUVEC pivot;
    float rate;
    NUANIMDATA2 *anim;
    LOCATORDIRECTION direction;
    unsigned char flags;
    unsigned char locator_type;
    unsigned char joint_ix;
    unsigned char CharID;
    float param1;
    float param2;
} NUGCUTLOCATOR;

/* Locator flags. */
enum { LOCATOR_CHARACTER = 1 };
enum { LOCATOR_RIGID = 2 };
enum { LOCATOR_GOT_PIVOT = 4 };
enum { LOCATOR_IS_VISIBLE = 8 };
enum { LOCATOR_FINITE_DEBRIS = 16 };
enum { LOCATOR_DEBRIS_FOLLOW_LOCATOR = 32 };

typedef struct instNUGCUTLOCATOR_s {
    float timer;
    void *data;
} instNUGCUTLOCATOR;

typedef struct instNUGCUTLOCATORSYS_s {
    instNUGCUTLOCATOR *ilocators;
} instNUGCUTLOCATORSYS;

/* A lookat locator's instance data: the character's eye and blink materials. */
typedef struct instNUGCUTLOOKAT_s {
    NUHGOBJ *hgobj;
    float BlinkFrame;
    unsigned short CharInstNum;
    unsigned short BlinkMtlNum;
    unsigned short BlinkAnimIndx;
    unsigned short LEyeMtlNum;
    unsigned short REyeMtlNum;
    unsigned short HeadJointNum;
    NUGCUTLOCATOR *locator;
} instNUGCUTLOOKAT;

typedef struct instNUGCUTSFX_s {
    NUVEC p;
    int been_played : 1;
} instNUGCUTSFX;

/* Locator type flags. */
enum { CUTLOCATOR_DEBRIS = 1 };
enum { CUTLOCATOR_FN = 2 };
enum { CUTLOCATOR_SOUNDFX = 4 };
enum { CUTLOCATOR_LOOKAT = 8 };

typedef struct NUGCUTLOCATORTYPE_s {
    char *name;
    unsigned char flags;
    unsigned short ix;
    char pad;
} NUGCUTLOCATORTYPE;

typedef struct NUGCUTLOCATORSYS_s {
    NUGCUTLOCATOR *locators;
    NUGCUTLOCATORTYPE *locator_types;
    unsigned char nlocators;
    unsigned char ntypes;
    char pad[2];
} NUGCUTLOCATORSYS;

typedef struct NUHSPECIAL_NUGCUTRIGID_s {
    struct nugscn_s *scene;
    void *special;
} NUHSPECIAL_NUGCUTRIGID;

typedef struct NUGCUTRIGID_s {
    NUMTX mtx;
    char *name;
    NUHSPECIAL_NUGCUTRIGID special;
    NUANIMDATA2 *anim;
    NUSTATEANIM *visibiltyanim;
    NUGCUTLOCATOR *locators;
    unsigned char flags;
    unsigned char nlocators;
    unsigned char first_locator;
    char pad;
} NUGCUTRIGID;

/* Rigid flags. */
enum { CUTRIGID_IS_VISIBLE = 1 };
enum { CUTRIGID_IS_INSTANCE = 2 };
enum { CUTRIGID_IS_SOURCED = 4 };
enum { CUTRIGID_SHADOW = 8 };
enum { CUTRIGID_REFLECTION = 16 };

typedef struct NUGCUTRIGIDSYS_s {
    NUGCUTRIGID *rigids;
    unsigned short nrigids;
    char pad[2];
} NUGCUTRIGIDSYS;

typedef struct instNUGCUTRIGID_s {
    NUHSPECIAL special;
    char visibleframeix;
    char visible;
} instNUGCUTRIGID;

typedef struct instNUGCUTRIGIDSYS_s {
    instNUGCUTRIGID *irigids;
} instNUGCUTRIGIDSYS;

typedef struct NUGCUTCHAR_s {
    NUMTX mtx;
    char *name;
    NUANIMDATA2 *char_anim;
    NUANIMDATA2 *joint_anim;
    NUANIMDATA2 *face_anim;
    void *character;
    NUGCUTLOCATOR *locators;
    float animrate;
    unsigned char flags;
    unsigned char animix;
    unsigned char nlocators;
    unsigned char type;
    unsigned char first_locator;
    unsigned char blendframes;
    char ownerix;
    char startframe;
} NUGCUTCHAR;

typedef struct NUGCUTCHARSYS_s {
    NUGCUTCHAR *chars;
    unsigned short nchars;
    char pad[2];
} NUGCUTCHARSYS;

typedef struct instNUGCUTCHAR_s {
    void *character;
    float blend;
    float mtxblend;
    float frame1;
    float frame2;
    char flags;
    unsigned char prev_animix;
    unsigned char current_animix;
    unsigned char blendto_animix;
} instNUGCUTCHAR;

typedef struct instNUGCUTCHARSYS_s {
    instNUGCUTCHAR *ichars;
} instNUGCUTCHARSYS;

typedef struct NUGCUTTRIGGER_s {
    short ix;
    short pad;
    char *triggername;
    NUSTATEANIM *enableflag1anim;
} NUGCUTTRIGGER;

typedef struct NUGCUTTRIGGERSYS_s {
    int ntriggers;
    NUGCUTTRIGGER *triggers;
} NUGCUTTRIGGERSYS;

typedef struct instNUGCUTTRIGGER_s {
    char next_ix;
    char pad[3];
} instNUGCUTTRIGGER;

/* The scene trigger system's instance (nutrigger; only the parts used here are typed). */
typedef struct instNUTRIGGER_s {
    short hitpoints;
    unsigned char enableflags;
    char flags;
} instNUTRIGGER;

typedef struct instNUTRIGGERSYS_s {
    struct instNUTRIGGERSYS_s *next;
    struct instNUTRIGGERSYS_s *prev;
    struct NUTRIGGERSYS_s *triggersys;
    instNUTRIGGER *itriggers;
} instNUTRIGGERSYS;

typedef struct instNUGCUTTRIGGERSYS_s {
    struct instNUTRIGGERSYS_s *itriggersys;
    instNUGCUTTRIGGER *itriggers;
} instNUGCUTTRIGGERSYS;

/* The scene's trigger system (nutrigger; only the parts used here are typed). */
typedef struct NUTRIGGER_s {
    char *triggername;
    char unknown_04[0x34 - 4];
} NUTRIGGER;

typedef struct NUTRIGGERSYS_s {
    int version;
    int address_offset;
    int ntriggers;
    NUTRIGGER *triggers;
} NUTRIGGERSYS;

typedef void NUGCUTLOC_INITFN(); /* arguments not known yet */
typedef void NUGCUTLOC_RESETFN(struct instNUGCUTSCENE_s *icutscene, NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator);
typedef void NUGCUTLOC_DESTROYFN(); /* arguments not known yet */
typedef void NUGCUTLOC_UPDATEFN(struct instNUGCUTSCENE_s *icutscene, NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int paused);

/* A locator type's callbacks, looked up by name. */
typedef struct NUGCUTLOCFNDATA_s {
    char *name;
    NUGCUTLOC_INITFN *initfn;
    NUGCUTLOC_RESETFN *resetfn;
    NUGCUTLOC_DESTROYFN *destroyfn;
    NUGCUTLOC_UPDATEFN *updatefn;
} NUGCUTLOCFNDATA;

typedef struct NUGCUTCHAR_EXTRA_s {
    unsigned char CharId;
    unsigned char Pad1;
    unsigned char Pad2;
    unsigned char Pad3;
    int Unused1;
    int Unused2;
    int Unused3;
} NUGCUTCHAR_EXTRA;

typedef struct NUGCUTBBOX_s {
    NUVEC min;
    NUVEC max;
} NUGCUTBBOX;

typedef struct NUGCUTSCENE_s {
    int version;
    int address_offset;
    float nframes;
    char *name_table;
    NUGCUTCAMSYS *cameras;
    NUGCUTRIGIDSYS *rigids;
    NUGCUTCHARSYS *chars;
    NUGCUTLOCATORSYS *locators;
    NUGCUTBBOX *bbox;
    NUGCUTTRIGGERSYS *triggersys;
    int anim_address_offset;
    char *filename;
    unsigned char *streambuff[2];
    unsigned int is_streaming : 1;
    unsigned int doublebuff : 1;
    unsigned int hassfx : 1;
    unsigned int preload : 1;
    unsigned int bitpad : 28;
    unsigned int buffer_size;
    unsigned char nchunks;
    unsigned char pad;
    unsigned short NumFramesRemaining;
    struct nugscn_s *gscene;
    NUTRIGGERSYS *nutriggersys;
    int header_size;
    NUGCUTCHAR_EXTRA *chars_extra;
    short *FocusRemapTable;
    int FileSize;
    int Unused2;
    int Unused3;
    int Unused4;
    int Unused5;
    int Unused6;
} NUGCUTSCENE;

typedef struct instNUGCUTCAMSYS_s {
    NUGCUTCAMTGT *tgts;
    instNUGCUTCAM *icutcams;
    unsigned char next_switch;
    char current_camera;
    unsigned char next_tgt_ix;
    unsigned char tgtarraysize;
    unsigned char ntgts;
    unsigned char next_focusswitch;
    char current_focusid;
    char pad[1];
} instNUGCUTCAMSYS;

typedef void NUCUTSCENEFINISHEDCALLBACKFN(struct instNUGCUTSCENE_s *icutscene);

typedef struct instNUGCUTSCENE_s {
    struct instNUGCUTSCENE_s *next;
    struct instNUGCUTSCENE_s *prev;
    char name[16];
    NUMTX mtx;
    NUGCUTSCENE *cutscene;
    NUGCUTSCENE *Firstcutscene;
    NUVEC centre;
    NUVEC sboxmin;
    NUVEC sboxmax;
    float maxdistsqr;
    int played_first_frame : 1;
    int is_playing : 1;
    int is_paused : 1;
    int looping : 1;
    int oscillate : 1;
    int dont_stop_at_start : 1;
    int autostart : 1;
    int has_mtx : 1;
    int checkbboxclip : 1;
    int checkmaxdist : 1;
    int is_visible : 1;
    int is_disabled : 1;
    int is_finished : 1;
    int repeat : 5;
    int inverted : 1;
    int synchro_counter : 8;
    int next_loaded : 1;
    int doublebuff : 1;
    int is_streaming : 1;
    int waitsoundstream : 1;
    int waitsoundtimer : 4;
    int can_quit : 1;
    int got_soundbox : 1;
    int wait_at_end : 1;
    int load_in_progress : 1;
    int disable_loading : 1;
    int lock_player : 1;
    int is_quitting : 1;
    int release_sound : 1;
    int camera_change : 1;
    float cframe;
    float eval_frame;
    float rate;
    instNUGCUTCAMSYS *icameras;
    struct instNUGCUTRIGIDSYS_s *irigids;
    struct instNUGCUTCHARSYS_s *ichars;
    struct instNUGCUTLOCATORSYS_s *ilocators;
    struct instNUGCUTTRIGGERSYS_s *itriggersys;
    struct instNUGCUTSCENE_s *next_to_play;
    NUCUTSCENEFINISHEDCALLBACKFN *endfn;
    char *next_file;
    VARIPTR streambuff[2];
    struct nugscn_s *gscene;
    struct instNUTRIGGERSYS_s *triggersys;
    char *SoundName;
    char *SoundNameR;
    short SoundPitch;
    short SoundFlags;
    short SoundStreamId;
    short SoundStreamIdR;
    short pads;
    char SoundStream;
    unsigned char chain_index;
    float gframe;
    float FrameTime;
    float alpha;
    VARIPTR load_buffer;
    int MemSize;
    struct instNUGCUTSCENE_s *next_preload;
} instNUGCUTSCENE;

/* The game's cutscene callbacks (set through NuSetCutScene...Fn). */
typedef NUHGOBJ *NUCUTSCENEGETHGOBJ(instNUGCUTSCENE *icutscene, int ix);
typedef int NUCUTSCENESFXFIXUP(char *name);
typedef void NUCUTSCENECHARACTERRENDER(instNUGCUTSCENE *icutscene, NUGCUTSCENE *cutscene, instNUGCUTCHAR *icutchar, NUGCUTCHAR *cutchar, float current_frame, int paused);
typedef void NUCUTSCENECHARACTERRELEASE(instNUGCUTCHAR *icutchar, NUGCUTCHAR *cutchar);
typedef void NUCUTSCENECHARACTEREVAL(instNUGCUTSCENE *icutscene, NUGCUTSCENE *cutscene, instNUGCUTCHAR *icutchar, NUGCUTCHAR *cutchar, float current_frame);
typedef void NUCUTSCENECHARACTERCREATEDATA(NUGCUTCHAR *cutchar, instNUGCUTCHAR *icutchar, VARIPTR *buff);
typedef void NUCUTSCENECHARACTERDESTROYDATA(NUGCUTCHAR *cutchar, instNUGCUTCHAR *icutchar);
typedef void NUCUTSCENEFINDCHARACTERS(NUGCUTSCENE *cutscene);
typedef void NUCUTSCENERIGIDCOLLISIONCHECK(NUGCUTRIGID *rigid, NUMTX *mtx);
typedef void NUCUTSCENERIGIDPOSTRENDER(NUGCUTRIGID *rigid, instNUGCUTRIGID *irigid, NUMTX *mtx);
typedef void NUCUTSCENEDESTROYCHARACTERS(NUGCUTSCENE *cutscene);
typedef void NUCUTSCENERESETCHARACTERS(); /* arguments not known yet */
typedef void NUCUTSCENEREQUESTSFX(instNUGCUTSCENE *icutscene);
typedef void NUCUTSCENESFXUPDATE(NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int paused);

extern NUCUTSCENEGETHGOBJ *NuCutSceneGetHGObj;
extern NUCUTSCENECHARACTERRENDER *NuCutSceneCharacterRender;
extern NUCUTSCENECHARACTERRELEASE *NuCutSceneCharacterRelease;
extern NUCUTSCENECHARACTEREVAL *NuCutSceneCharacterEval;
extern NUCUTSCENEFINDCHARACTERS *NuCutSceneFindCharacters;
extern NUCUTSCENEDESTROYCHARACTERS *NuCutSceneDestroyCharacters;
extern NUCUTSCENERESETCHARACTERS *NuCutSceneResetCharactersFn;
extern NUCUTSCENECHARACTERCREATEDATA *NuCutSceneCharacterCreateData;
extern NUCUTSCENECHARACTERDESTROYDATA *NuCutSceneCharacterDestroyData;
extern NUCUTSCENERIGIDCOLLISIONCHECK *NuCutSceneRigidCollisionCheck;
extern NUCUTSCENERIGIDPOSTRENDER *NuCutSceneRigidPostRender;
extern NUCUTSCENESFXFIXUP *NuCutSceneSFXFixUp;
extern NUCUTSCENESFXUPDATE *NuCutSceneSFXUpdate;
extern int NumCommonStreamingBuffers;
extern instNUGCUTSCENE *cutscene_load_instance;
extern int cutscene_quit_prompt;
extern int cutscene_has_quit;
extern int cutscene_lock_player;
extern int termcutstream_hack;
extern NUCUTSCENEREQUESTSFX *NuCutSceneRequestSFX;
extern char set_cutscenecammtx;
extern NUGCUTLOCFNDATA *locatorfns;
extern char CutSceneCameraCTRL;

void NewCopyAnims(instNUGCUTSCENE *icutscene);
void NuGCutSceneSysPostBackgroundLoad(void);
int instNuGCutSceneIsFinished(instNUGCUTSCENE *icutscene);
float instNuGCutSceneTimeLeft(instNUGCUTSCENE *icutscene);
float instCutSceneTimeElapsed(instNUGCUTSCENE *icutscene);
float instNuGCutSceneTotalTime(instNUGCUTSCENE *icutscene);
void instNuGCutScenePause(instNUGCUTSCENE *icutscene, int pause);
void instNuGCutSceneEndButNotSystems(instNUGCUTSCENE *icutscene);
void instNuGCutSceneEnable(instNUGCUTSCENE *icutscene);
void instNuGCutSceneDisable(instNUGCUTSCENE *icutscene);
void instNuGCutSceneWaitAtEnd(instNUGCUTSCENE *icutscene, int wait);
void NuGCutSetCutAudioStream(int stream);
int FindMtlInHGObj(NUHGOBJ *hgobj, int MtlId);
int FindTexAnimFromMtl(NUHGOBJ *hgobj, NUMTL *mtl);
void instGetLookAtLocatorInfo(instNUGCUTSCENE *icutscene, instNUGCUTLOOKAT *instLookAt);
void EvaluateJointOrientationMtx(NUHGOBJ *hgobj, int JointNum, NUMTX *Mtx);
void NuGCutRigidCalcMtx_3(NUGCUTRIGID *rigid, float current_frame, NUMTX *mtx);
void NuGCutRigidCalcMtx(NUGCUTRIGID *rigid, float current_frame, NUMTX *mtx);
void NuGCutCharAnimProcess_3(NUGCUTCHAR *cutchar, float current_frame, NUMTX *mtx, int *is_visible, unsigned int *animix, float *animrate, float *blendframes, float *startframe, int *layerbits);
void NuGCutCharAnimProcess(NUGCUTCHAR *cutchar, float current_frame, NUMTX *mtx, int *is_visible, unsigned int *animix, float *animrate, float *blendframes, float *startframe, int *layerbits);
void NuSetCutSceneCharacterRenderFn(NUCUTSCENECHARACTERRENDER *fn);
void NuSetCutSceneCharacterEvalFn(NUCUTSCENECHARACTEREVAL *fn);
void NuSetCutSceneFindCharactersFn(NUCUTSCENEFINDCHARACTERS *fn);
void NuSetCutSceneResetCharactersFn(NUCUTSCENERESETCHARACTERS *fn);
void NuSetCutSceneCharacterCreateDataFn(NUCUTSCENECHARACTERCREATEDATA *fn);
void NuSetCutSceneSFXFixUpFn(NUCUTSCENESFXFIXUP *fn);
void NuSetCutSceneSFXUpdateFn(NUCUTSCENESFXUPDATE *fn);
void NuGCutSceneDestroy(NUGCUTSCENE *cutscene);
void NuGCutSceneRemapFocusIdToLocaterNum(NUGCUTSCENE *cutscene, VARIPTR *buff);
NUGCUTSCENE *NuGCutSceneLoad(char *fname, VARIPTR *buff, VARIPTR *endbuff, int streamed_load);
NUGCUTSCENE *NuGCutSceneLoadAddr(char *fname, void *data, int fsize, VARIPTR *buff, VARIPTR *endbuff, int streamed_load);
instNUGCUTSCENE *instNuGCutSceneCreate(NUGCUTSCENE *cutscene, NUGSCN *gscene, struct instNUTRIGGERSYS_s *itriggersys, char *name, VARIPTR *buff, int background_load);
void instNuGCutSceneStop(instNUGCUTSCENE *icutscene);
void instNuGCutSceneStart(instNUGCUTSCENE *icutscene);
void instNuGCutScenePlay(instNUGCUTSCENE *icutscene, int forward);
void instNuGCutSceneSetPos(instNUGCUTSCENE *icutscene, NUVEC *p);
void instNuGCutSceneSetMtx(instNUGCUTSCENE *icutscene, NUMTX *mtx);
void instNuGCutSceneReset(instNUGCUTSCENE *icutscene);
void instNuGCutSceneEnd(instNUGCUTSCENE *icutscene);
void instNuGCutSceneEndFirstFrame(instNUGCUTSCENE *icutscene);
void instNuGCutSceneJumpToEnd(instNUGCUTSCENE *icutscene);
void instNuGCutSceneDestroy(instNUGCUTSCENE *icutscene);
void NuGCutSceneSysInit(NUGCUTLOCFNDATA *l_locatorfns);
void NuGCutSceneSysUpdate(int paused, int quit, float _FRAMETIME);
void NuGCutSceneSysRender(int paused);
void instNuGCutLocatorUpdate(instNUGCUTSCENE *icutscene, NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int paused);
void NuGCutSceneFixUp(NUGCUTSCENE *cutscene, NUGSCN *scene, NUTRIGGERSYS *triggersys, int debris_page);
float *NuGCutLocatorCalcMtx_3(NUGCUTLOCATOR *locator, NUMTX *mtx, float current_frame);
float *NuGCutLocatorCalcMtx(NUGCUTLOCATOR *locator, float current_frame, NUMTX *mtx, NUANIMTIME *atime);
int NuGCutLocatorIsVisble_3(NUGCUTLOCATOR *locator, float current_frame, float *rate);
int NuGCutLocatorIsVisble(NUGCUTLOCATOR *locator, float current_frame, NUANIMTIME *atime, float *rate);

/* Game code, not decompiled yet (gamelib_stubs.c). */
float SlowButSafeDiv(float Numerator, float Denominator);
int LookupDebrisEffectPageOnly(char *name, char pageid);
void DebFreeInstantly(int *key);

/* A debris effect type (game code, gamelib/debris.c; only the start of the PS2's 0x420
 * bytes). */
typedef struct {
    char id[16];
    char listid;
    char pageid;
    char csdisable;
    char disposallock;
    short debnum;
    short partspersec;
} debinftype;

extern debinftype **debtab;
extern float timeincrement;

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
