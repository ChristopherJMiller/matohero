#ifndef GCUTSCN_H
#define GCUTSCN_H

/* PS2: gamelib/gcutscn.c. Cutscenes: animated cameras, rigid objects, characters and
 * locators played from a .cu2 file (layouts from the PS2 prototype; only the parts the
 * decompiled code uses are typed). */

#include "nucamera.h"
#include "numath.h"
#include "nutypes.h"

typedef struct NUGCUTBBOX_s {
    NUVEC min;
    NUVEC max;
} NUGCUTBBOX;

typedef struct NUGCUTSCENE_s {
    int version;
    int address_offset;
    float nframes;
    char *name_table;
    struct NUGCUTCAMSYS_s *cameras;
    struct NUGCUTRIGIDSYS_s *rigids;
    struct NUGCUTCHARSYS_s *chars;
    struct NUGCUTLOCATORSYS_s *locators;
    NUGCUTBBOX *bbox;
    struct NUGCUTTRIGGERSYS_s *triggersys;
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
    struct NUTRIGGERSYS_s *nutriggersys;
    int header_size;
    struct NUGCUTCHAR_EXTRA_s *chars_extra;
    short *FocusRemapTable;
    int FileSize;
    int Unused2;
    int Unused3;
    int Unused4;
    int Unused5;
    int Unused6;
} NUGCUTSCENE;

typedef struct instNUGCUTCAMSYS_s {
    struct NUGCUTCAMTGT_s *tgts;
    struct instNUGCUTCAM_s *icutcams;
    unsigned char next_switch;
    char current_camera;
    unsigned char next_tgt_ix;
    unsigned char tgtarraysize;
    unsigned char ntgts;
    unsigned char next_focusswitch;
    char current_focusid;
    char pad[1];
} instNUGCUTCAMSYS;

typedef void NUCUTSCENEFINISHEDCALLBACKFN(void);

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

extern char set_cutscenecammtx;
extern char CutSceneCameraCTRL;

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

/* Game code, not decompiled yet (gamelib_stubs.c). */
float SlowButSafeDiv(float Numerator, float Denominator);

#endif
