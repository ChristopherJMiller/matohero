#ifndef VFX_SYS_H
#define VFX_SYS_H

/* PS2: gameapi/vfx/vfx_sys.c. The visual-effects system: a VFX is a timeline of keys
 * (particles, parts, sounds, other VFX, cutscenes, specials, parameters, callbacks) read
 * from a script, with up to 40 playing at once. Layouts from the PS2 prototype (VuMtx is
 * NUMTX on PC). */

#include "nufpar.h"
#include "nuvec.h"
#include "numtx.h"
#include "numemblk.h"
#include "nutypes.h"
#include "nugscn.h"
#include "gcutscn.h"
#include "numtl.h"
#include "nuqfnt.h"

typedef enum {
    VFX_PARTICLE = 0,
    VFX_PART = 1,
    VFX_SFX = 2,
    VFX_VFX = 3,
    VFX_CUTSCENE = 4,
    VFX_SPECIAL = 5,
    VFX_PARAM = 6,
    VFX_CALLBACK = 7,
    NUM_VFX_TYPES = 8
} VFX_KEY_TYPE;

enum {
    VFX_KEY_FLAG_HIDE = 1,
    VFX_KEY_FLAG_BACKWARDS = 2,
    VFX_KEY_FLAG_FACEON = 4,
    VFX_KEY_FLAG_REQUESTED = 8,
    VFX_KEY_FLAG_FULLLOADED = 16,
    VFX_KEY_FLAG_GLASS = 32,
    VFX_KEY_FLAG_ALL = 255
};

enum {
    VFX_FLAG_FACEON = 1,
    VFX_FLAG_LOOPING = 2,
    VFX_FLAG_TOBEDELETED = 4,
    VFX_FLAG_ALL = 255
};

typedef struct VFX_KEY_EXTRA_SPECIAL_s {
    float scale_start;
    float scale_end;
    float rot_x_start;
    float rot_x_end;
    float rot_y_start;
    float rot_y_end;
    float rot_z_start;
    float rot_z_end;
    float move_x_start;
    float move_x_end;
    float move_y_start;
    float move_y_end;
    float move_z_start;
    float move_z_end;
    float scale_x_start;
    float scale_x_end;
    float scale_y_start;
    float scale_y_end;
    float scale_z_start;
    float scale_z_end;
} VFX_KEY_EXTRA_SPECIAL;

typedef __declspec(align(16)) struct VFX_KEY_s {
    NUMTX mtx;
    char type;
    char flags;
    bh_intptr_t handle;
    float parameter1;
    union {
        float alpha;
        unsigned int priority;
    };
    float fadein;
    float fadeout;
    float time;
    char *notfound;
    int CutId;
    void *extra;
} VFX_KEY;

typedef struct VFX_DESC_s {
    VFX_KEY *key;
    char name[32];
    char key_count;
    float duration;
    unsigned char flags;
} VFX_DESC;

typedef __declspec(align(16)) struct VFX_INSTANCE_s {
    NUMTX mtx;
    int handle;
    float time;
    short is_playing : 1;
    short is_persistent : 1;
    short mtx_changed : 1;
    short unused : 5;
    short frames_since_last_touched : 8;
    instNUGCUTSCENE *icut[16];
    char icut_key[16];
    int debris[16];
    char debris_key[16];
    int part[16];
    char part_key[16];
    NUHSPECIAL *special[16];
    char special_key[16];
} VFX_INSTANCE;

typedef enum {
    VFX_CB_GETNUMCUTSCENES = 0,
    VFX_CB_GETCUTSCENEINFO = 1,
    VFX_CB_GETCUTSCENENAME = 2,
    VFX_CB_GETNUMPARAMS = 3,
    VFX_CB_GETPARAMINFO = 4,
    VFX_CB_GETNUMGAMEFUNCS = 5,
    VFX_CB_GETGAMEFUNCINFO = 6,
    VFX_CB_EDSTART = 7,
    VFX_CB_EDEXIT = 8,
    VFX_CB_COUNT = 9,
    VFX_CB_REQUESTCUTSCENE = 10
} VFX_CALLBACK_TYPE;

typedef void vfxgamefunc();
typedef int vfxgetnumberfn();
typedef int vfxEditor();
typedef char vfxRequestCutscenefn(char *name);
typedef void vfxgetcutsceneinfofn();
typedef void vfxgetcutscenenamefn();
typedef void vfxgetparaminfofn();
typedef void vfxgetgamefuncinfofn();

typedef struct VFX_DATA_s {
    VFX_DESC *VFXList;
    short VFXCount;
    NUHSPECIAL Specials[350];
    short SpecialCount;
    VFX_KEY_EXTRA_SPECIAL *VFXExtraSpecials;
    short VFXExtraSpecialCount;
    NUMEMBLK *icut_buffer_memblk;
    unsigned int icut_buffer_size;
    int icut_buffer_count;
    int VFXcutscene_count;
    NUGSCN *VFXSpecialScene;
    char *notfound_start;
    char *notfound_buffer;
    short flag_editmode : 1;
    short flag_unused : 15;
    char failsafe_timeout;
    VFX_INSTANCE ActiveVFX[40];
    vfxgetnumberfn *GetNumCutScenes;
    vfxgetnumberfn *GetNumParams;
    vfxgetnumberfn *GetNumGameFuncs;
    vfxEditor *EnterEd;
    vfxEditor *ExitEd;
    vfxRequestCutscenefn *RequestCutscene;
    vfxgetcutsceneinfofn *GetCutSceneInfo;
    vfxgetcutscenenamefn *GetCutsceneName;
    vfxgetparaminfofn *GetParamInfo;
    vfxgetgamefuncinfofn *GetGameFuncInfo;
} VFX_DATA;

extern VFX_DATA *vfx_data;
extern int editing_vfx_timeline; /* PS2: vfx_ed.c */
extern VFX_DESC *editing_vfx; /* the VFX open in the editor (PS2: vfx_ed.c) */
extern NUQFNT *vfx_qfont; /* the editor's font (PS2: vfx_ed.c) */
extern int disable_level_draw;
extern NUMTL *numtl_vfx_alpha; /* the editor's alpha material (PS2: vfx_ed.c); VFX_Init creates it here on PC */

int PARTLookupType(char *name);
char *GetPartName(int type);
void RemovePARTEffect(int key); /* effects/objects/part.c */

char *FindCutSceneNameById(int id);
int FindCutSceneID(char *cutname);
int AddCutsceneToList(char *cutname);
void RequestCutscenes(VFX_DESC *desc, char force_reload);
void VFX_RequestCutscenes(int vfx_id, char force_reload);
void VFX_SetSfxBits(int vfx_id);
char *VFX_GetCutsceneNamesForVFX(int vfx_id);
char VFX_CutsceneLoaded(char *name, NUGCUTSCENE *cut);
char VFX_CutsceneUnloaded(char *name, NUGCUTSCENE *cut);
void VFX_SetFailsafeTimeout(char frame_count);
void VFX_RegisterCallback(VFX_CALLBACK_TYPE type, void *func);
void VFX_RegisterScene(NUGSCN *scene);
void VFX_Init(VARIPTR *buff, VARIPTR buffend, int count, int size, int editmode);
VFX_DESC *VFX_CreateEmpty(char *name);
int VFX_CheckKeyForGlass(VFX_KEY *key);
void FindVFXSpecialByName(char *name, NUHSPECIAL **obj, VFX_KEY_EXTRA_SPECIAL **extra);
int VFX_LoadData(char *filename, VARIPTR *buff, VARIPTR buffend, int alloc_edit_space);
char *VFX_GetKeyName(VFX_KEY *key);
int VFX_SaveData(char *filename);
void VFX_RotateMtxToFaceOn(NUMTX *pmtx);
void VFX_Stop(int id);
void VFX_Process(float dt);
void VFX_UpdateSystems(float dt);
void VFX_Render(int paused);
char *VFX_GetCutsceneName(NUGCUTSCENE *cutscene);
char *VFX_GetParamName(float *param);
char *VFX_GetGameFuncName(void *gamefunc);
void VFX_UpdateMtx(int id, NUMTX *mtx);
void VFX_UpdatePos(int id, NUVEC *pos);
void VFX_OffsetPos(int id, NUVEC *pos);
void VFX_GetMtx(int id, NUMTX *mtx);
int VFX_IsPlaying(int id);
void VFX_Release(int id);
int VFX_GetCount(void);
char *VFX_GetName(int id);
VFX_DESC *VFX_GetByNum(int id);
int VFX_TriggerByName(char *vfx_name, NUMTX *mtx);
int VFX_Trigger(int vfx_id, NUMTX *mtx);

int VFX_GetByName(char *vfx_name);
instNUGCUTSCENE *VFX_GetIcut(int handle, int slot);
void VFX_Reset(void);
int VFX_UsingEditor(void);
int VFX_DisableLevelDrawRequested(void);

#endif
