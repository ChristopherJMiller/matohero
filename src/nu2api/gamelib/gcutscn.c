#include "gcutscn.h"

#include "nufile.h"
#include "nufloat.h"
#include "numtl.h"
#include "nuquat.h"
#include "nurndr.h"
#include "nuspecial.h"
#include "nuthread.h"
#include "nuvec.h"
#include "nustring.h"
#ifdef __clang__
#include "../../../port/loaders/bh_loaders.h"
#endif
#include "nutexanim.h"
#include "nutrig.h"
#include "nuvu0.h"

#include <float.h>
#include <stdio.h>
#include <string.h>

/* |f| through a masked copy of its bits. The original's code differs from NuFabs's
 * in-place mask (two registers, both stores to one slot); name ours. */
static __inline float GCutFabs(float f) {
    int i;

    i = *(int *)&f & 0x7fffffff;
    return *(float *)&i;
}

/* Cutscenes (PS2: gamelib/gcutscn.c). Instances are created into one of two lists:
 * active ones, and ones still loading in the background. */

/* Streaming cutscenes share this many load buffers (2: each gets one of its own). */
// GLOBAL: BIONICLE 0x617120
int NumCommonStreamingBuffers = 2;

// GLOBAL: BIONICLE 0x617140
int NuGCutAudioStream = -1;

/* The curves NuGCutLocatorIsVisble_3 extracts: the visibility curve of a 4-curve
 * (sound) locator, or the rate and visibility curves of a full one. */
// GLOBAL: BIONICLE 0x617144
signed char CurveFilterSFX[2] = {3, -1};

// GLOBAL: BIONICLE 0x617148
signed char CurveFilterLOCATOR[3] = {6, 7, -1};

// GLOBAL: BIONICLE 0x34b6cf0
static instNUGCUTSCENE *background_cutscene_instances;

// GLOBAL: BIONICLE 0x34b6cf4
static instNUGCUTSCENE *active_cutscene_instances;

// GLOBAL: BIONICLE 0x34b6d34
NUCUTSCENEGETHGOBJ *NuCutSceneGetHGObj;

// GLOBAL: BIONICLE 0x34b6d38
NUCUTSCENECHARACTERRENDER *NuCutSceneCharacterRender;

// GLOBAL: BIONICLE 0x34b6d3c
NUCUTSCENECHARACTERRELEASE *NuCutSceneCharacterRelease;

// GLOBAL: BIONICLE 0x34b6d40
NUCUTSCENECHARACTEREVAL *NuCutSceneCharacterEval;

// GLOBAL: BIONICLE 0x34b6d44
NUCUTSCENEFINDCHARACTERS *NuCutSceneFindCharacters;

// GLOBAL: BIONICLE 0x34b6d48
NUCUTSCENEDESTROYCHARACTERS *NuCutSceneDestroyCharacters;

// GLOBAL: BIONICLE 0x34b6d4c
NUCUTSCENERESETCHARACTERS *NuCutSceneResetCharactersFn;

// GLOBAL: BIONICLE 0x34b6d50
NUCUTSCENECHARACTERCREATEDATA *NuCutSceneCharacterCreateData;

// GLOBAL: BIONICLE 0x34b6d54
NUCUTSCENECHARACTERDESTROYDATA *NuCutSceneCharacterDestroyData;

// GLOBAL: BIONICLE 0x34b6d58
NUCUTSCENERIGIDCOLLISIONCHECK *NuCutSceneRigidCollisionCheck;

// GLOBAL: BIONICLE 0x34b6d5c
NUCUTSCENERIGIDPOSTRENDER *NuCutSceneRigidPostRender;

// GLOBAL: BIONICLE 0x34b6d60
NUCUTSCENESFXFIXUP *NuCutSceneSFXFixUp;

// GLOBAL: BIONICLE 0x34b6d64
NUCUTSCENESFXUPDATE *NuCutSceneSFXUpdate;

// GLOBAL: BIONICLE 0x34b6d6c
NUGCUTLOCFNDATA *locatorfns;

/* Debug: the size of the axis arrows drawn on following debris locators (0: none), and
 * which of the debris emitter's position and orientation those locators set. */
// GLOBAL: BIONICLE 0x34b6d78
float glyntestha;

// GLOBAL: BIONICLE 0x34b6d7c
int processdeb;

/* The streamed instance whose next chunk is loading (one at a time). */
// GLOBAL: BIONICLE 0x34b6d28
instNUGCUTSCENE *cutscene_load_instance;

// GLOBAL: BIONICLE 0x617124
static int do_cameras = 1;

// GLOBAL: BIONICLE 0x617128
static int do_rigids = 1;

// GLOBAL: BIONICLE 0x61712c
static int do_chars = 1;

// GLOBAL: BIONICLE 0x617130
static int do_locator = 1;

// GLOBAL: BIONICLE 0x34b6cfc
static int cutscene_synchro_counter;

/* Set when the player asks to skip and a skippable cutscene should prompt, or has quit. */
// GLOBAL: BIONICLE 0x34b6d20
int cutscene_quit_prompt;

// GLOBAL: BIONICLE 0x34b6d24
int cutscene_has_quit;

// GLOBAL: BIONICLE 0x34b6d2c
int cutscene_lock_player;

// GLOBAL: BIONICLE 0x34b6d30
int termcutstream_hack;

// GLOBAL: BIONICLE 0x34b6d68
NUCUTSCENEREQUESTSFX *NuCutSceneRequestSFX;

// GLOBAL: BIONICLE 0x34b6d04
char set_cutscenecammtx;

/* The cutscene camera, for the game's camera code: its matrix, depth-of-field settings and
 * the point it focuses on. */
// GLOBAL: BIONICLE 0x3607b00
NUMTX cutscenecammtx;

// GLOBAL: BIONICLE 0x34b6d08
int CameraDOFHack;

// GLOBAL: BIONICLE 0x34b6d0c
float cutscenecam_focalLength;

// GLOBAL: BIONICLE 0x34b6d10
float cutscenecam_focusDistance;

// GLOBAL: BIONICLE 0x34b6d14
char cutscenecam_usefocusloc;

// GLOBAL: BIONICLE 0x34b6d18
float cutscenecam_fstop;

// GLOBAL: BIONICLE 0x34b6d1c
int cutscenecamchange;

// GLOBAL: BIONICLE 0x3607b40
NUVEC cutscenecam_focusloc;

// GLOBAL: BIONICLE 0x34b6d05
char CutSceneCameraCTRL;

/* Empties the instance lists and sets the game's locator types. */
// FUNCTION: BIONICLE 0x55d630
void NuGCutSceneSysInit(NUGCUTLOCFNDATA *l_locatorfns) {
    background_cutscene_instances = NULL;
    active_cutscene_instances = NULL;
    locatorfns = l_locatorfns;
}

/* Lists the lookat locators' indices after the cutscene, for camera focus changes,
 * which number only those. */
// FUNCTION: BIONICLE 0x55d650
void NuGCutSceneRemapFocusIdToLocaterNum(NUGCUTSCENE *cutscene, VARIPTR *buff) {
    int a;
    short *LocatorList;
    NUGCUTLOCATORTYPE *loctype;
    NUGCUTLOCATOR *locator;

    if ((cutscene->version & 0xff) >= 5 && cutscene->cameras != NULL && cutscene->cameras->camfocuschanges != NULL &&
        cutscene->locators != NULL) {
        locator = cutscene->locators->locators;
        buff->intaddr = (buff->intaddr + 1) & ~1;
        LocatorList = buff->s16;
        cutscene->FocusRemapTable = LocatorList;
        for (a = 0; a < cutscene->locators->nlocators; locator++, a++) {
            loctype = &cutscene->locators->locator_types[locator->locator_type];
            if (loctype->flags & CUTLOCATOR_LOOKAT) {
                LocatorList = buff->s16++;
                *LocatorList = a;
            }
        }
    }
}

/* Moves the instances that finished loading in the background to the active list. */
// FUNCTION: BIONICLE 0x55d6e0
void NuGCutSceneSysPostBackgroundLoad(void) {
    instNUGCUTSCENE *icutscene;

    while (background_cutscene_instances != NULL) {
        icutscene = background_cutscene_instances;
        background_cutscene_instances = icutscene->next;
        icutscene->next = active_cutscene_instances;
        if (active_cutscene_instances != NULL) {
            active_cutscene_instances->prev = icutscene;
        }
        icutscene->prev = NULL;
        active_cutscene_instances = icutscene;
    }
}

// FUNCTION: BIONICLE 0x55d720
int instNuGCutSceneIsFinished(instNUGCUTSCENE *icutscene) {
    return icutscene->is_finished;
}

/* Seconds left to play: FLT_MAX for a streaming cutscene that hasn't counted its frames
 * or a stopped one. */
// FUNCTION: BIONICLE 0x55d740
float instNuGCutSceneTimeLeft(instNUGCUTSCENE *icutscene) {
    float time;

    if (icutscene != NULL && icutscene->cutscene != NULL) {
        if (icutscene->cutscene->version >= 10) {
            time = (float)icutscene->cutscene->NumFramesRemaining - icutscene->cframe;
        } else {
            if (icutscene->cutscene->version >= 2 && icutscene->cutscene->is_streaming &&
                icutscene->cutscene->nchunks != 0) {
                return FLT_MAX;
            }
            time = icutscene->cutscene->nframes - 1.0f - icutscene->cframe;
        }
        if (time > 0.0f) {
            if (icutscene->rate == 0.0f) {
                return FLT_MAX;
            }
            return SlowButSafeDiv(time, icutscene->rate);
        }
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x55d7d0
float instCutSceneTimeElapsed(instNUGCUTSCENE *icutscene) {
    if (icutscene != NULL && icutscene->cutscene != NULL && icutscene->rate != 0.0f) {
        return SlowButSafeDiv(icutscene->gframe + icutscene->cframe - 1.0f, icutscene->rate);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x55d830
float instNuGCutSceneTotalTime(instNUGCUTSCENE *icutscene) {
    if (icutscene != NULL && icutscene->cutscene != NULL && icutscene->cutscene->version >= 10 &&
        icutscene->rate != 0.0f) {
        return SlowButSafeDiv((float)icutscene->Firstcutscene->NumFramesRemaining, icutscene->rate);
    }
    return 0.0f;
}

// FUNCTION: BIONICLE 0x55d890
void instNuGCutScenePause(instNUGCUTSCENE *icutscene, int pause) {
    icutscene->is_paused = pause;
}

/* Gives the camera back if the cutscene had it (inline). */
static __inline void instNuGCutSceneResetCamLock(instNUGCUTSCENE *icutscene) {
    if (icutscene->icameras != NULL && icutscene->icameras->current_camera >= 0) {
        CutSceneCameraCTRL = 0;
    }
}

/* Points the instance at the stream buffer just loaded and fills it in from the first
 * chunk: everything but each object's animations (name as saga's). */
// FUNCTION: BIONICLE 0x55d9e0
void NewCopyAnims(instNUGCUTSCENE *icutscene) {
    NUGCUTSCENE *cutscene;
    NUGCUTSCENE *first;
    NUGCUTLOCATORSYS *locatorsys;
    NUGCUTLOCATORSYS *firstlocatorsys;
    NUGCUTRIGIDSYS *rigidsys;
    NUGCUTRIGIDSYS *firstrigidsys;
    NUGCUTCHARSYS *charsys;
    NUGCUTCHARSYS *firstcharsys;
    NUGCUTTRIGGERSYS *triggersys;
    NUANIMDATA2 *anim;
    NUANIMDATA2 *anim2;
    NUANIMDATA2 *anim3;
    NUSTATEANIM *stateanim;
    NUGCUTLOCATOR *locators;
    NUGCUTTRIGGER *trigger;
    NUGCUTTRIGGER *firsttrigger;
    int i;
    NUSTATEANIM *enableanim;

    first = icutscene->Firstcutscene;
    cutscene = icutscene->streambuff[icutscene->doublebuff & 1].voidptr;
    icutscene->cutscene = cutscene;
    cutscene->filename = first->filename;
    cutscene->streambuff[0] = first->streambuff[0];
    cutscene->streambuff[1] = first->streambuff[1];
    cutscene->doublebuff = first->doublebuff;
    firstlocatorsys = first->locators;
    locatorsys = cutscene->locators;
    if (locatorsys != NULL) {
        for (i = 0; i < locatorsys->nlocators; i++) {
            anim = locatorsys->locators[i].anim;
            locatorsys->locators[i] = firstlocatorsys->locators[i];
            locatorsys->locators[i].anim = anim;
        }
        locatorsys->locator_types = firstlocatorsys->locator_types;
    }
    firstrigidsys = first->rigids;
    rigidsys = cutscene->rigids;
    if (rigidsys != NULL && rigidsys->rigids != NULL) {
        for (i = 0; i < rigidsys->nrigids; i++) {
            anim = rigidsys->rigids[i].anim;
            stateanim = rigidsys->rigids[i].visibiltyanim;
            rigidsys->rigids[i] = firstrigidsys->rigids[i];
            rigidsys->rigids[i].anim = anim;
            rigidsys->rigids[i].visibiltyanim = stateanim;
            if (rigidsys->rigids[i].locators != NULL && rigidsys->rigids[i].nlocators != 0 &&
                rigidsys->rigids[i].first_locator != 0xff) {
                rigidsys->rigids[i].locators = &cutscene->locators->locators[rigidsys->rigids[i].first_locator];
            }
        }
    }
    firstcharsys = first->chars;
    charsys = cutscene->chars;
    if (charsys != NULL) {
        for (i = 0; i < charsys->nchars; i++) {
            anim = charsys->chars[i].char_anim;
            anim2 = charsys->chars[i].joint_anim;
            anim3 = charsys->chars[i].face_anim;
            locators = charsys->chars[i].locators;
            charsys->chars[i] = firstcharsys->chars[i];
            charsys->chars[i].char_anim = anim;
            charsys->chars[i].joint_anim = anim2;
            charsys->chars[i].face_anim = anim3;
            if (locators != NULL && charsys->chars[i].nlocators != 0 && charsys->chars[i].first_locator != 0xff) {
                charsys->chars[i].locators = &cutscene->locators->locators[charsys->chars[i].first_locator];
            }
        }
    }
    triggersys = cutscene->triggersys;
    if (triggersys != NULL) {
        firsttrigger = first->triggersys->triggers;
        trigger = triggersys->triggers;
        for (i = 0; i < triggersys->ntriggers; i++) {
            enableanim = trigger[i].enableflag1anim;
            trigger[i] = firsttrigger[i];
            trigger[i].enableflag1anim = enableanim;
        }
    }
}

/* Takes cutscene2's animations (from the next stream buffer) into cutscene1 (static on PS2;
 * the PC passes its arguments on the stack). */
// FUNCTION: BIONICLE 0x55dc40
void copyAnims(NUGCUTSCENE *cutscene1, NUGCUTSCENE *cutscene2) {
    int i;
    NUGCUTCAMSYS *camsys1;
    NUGCUTCAMSYS *camsys2;
    NUGCUTLOCATORSYS *locatorsys1;
    NUGCUTLOCATORSYS *locatorsys2;
    NUGCUTLOCATOR *locator2;
    NUGCUTRIGIDSYS *rigidsys1;
    NUGCUTRIGIDSYS *rigidsys2;
    NUGCUTRIGID *rigid1;
    NUGCUTRIGID *rigid2;
    NUGCUTCHARSYS *charsys1;
    NUGCUTCHARSYS *charsys2;
    NUGCUTCHAR *cutchar1;
    NUGCUTCHAR *cutchar2;
    NUGCUTTRIGGERSYS *triggersys1;
    NUGCUTTRIGGERSYS *triggersys2;

    camsys1 = cutscene1->cameras;
    camsys2 = cutscene2->cameras;
    if ((cutscene1->version & 0xff) >= 5) {
        camsys1->camanim2 = camsys2->camanim2;
        camsys1->camfocuschanges = camsys2->camfocuschanges;
    }
    if (camsys2->camanim != NULL) {
        camsys1->camanim = camsys2->camanim;
    }
    camsys1->camchanges = camsys2->camchanges;
    locatorsys2 = cutscene2->locators;
    if (locatorsys2 != NULL) {
        locatorsys1 = cutscene1->locators;
        if (locatorsys2->locators != NULL) {
            for (i = 0; i < locatorsys2->nlocators; i++) {
                locator2 = &locatorsys2->locators[i];
                if (locator2->anim != NULL) {
                    locatorsys1->locators[i].anim = locator2->anim;
                }
            }
        }
    }
    rigidsys2 = cutscene2->rigids;
    if (rigidsys2 != NULL) {
        rigidsys1 = cutscene1->rigids;
        if (rigidsys2->rigids != NULL) {
            for (i = 0; i < rigidsys2->nrigids; i++) {
                rigid2 = &rigidsys2->rigids[i];
                rigid1 = &rigidsys1->rigids[i];
                if (rigid2->anim != NULL) {
                    rigid1->anim = rigid2->anim;
                }
                rigid1->visibiltyanim = rigid2->visibiltyanim;
            }
        }
    }
    charsys2 = cutscene2->chars;
    if (charsys2 != NULL) {
        charsys1 = cutscene1->chars;
        if (charsys2->chars != NULL) {
            for (i = 0; i < charsys2->nchars; i++) {
                cutchar2 = &charsys2->chars[i];
                cutchar1 = &charsys1->chars[i];
                if (cutchar2->char_anim != NULL) {
                    cutchar1->char_anim = cutchar2->char_anim;
                }
                if (cutchar2->joint_anim != NULL) {
                    cutchar1->joint_anim = cutchar2->joint_anim;
                }
                if (cutchar2->face_anim != NULL) {
                    cutchar1->face_anim = cutchar2->face_anim;
                }
            }
        }
    }
    triggersys2 = cutscene2->triggersys;
    if (triggersys2 != NULL) {
        triggersys1 = cutscene1->triggersys;
        if (triggersys2->triggers != NULL) {
            for (i = 0; i < triggersys2->ntriggers; i++) {
                triggersys1->triggers[i].enableflag1anim = triggersys2->triggers[i].enableflag1anim;
            }
        }
    }
    cutscene1->nframes = cutscene2->nframes;
}

/* Puts the instance on its last frame, finished (inline on PS2; names as saga's). */
// FUNCTION: BIONICLE 0x55d8c0
void instNuGCutSceneEndButNotSystems(instNUGCUTSCENE *icutscene) {
    icutscene->cframe = icutscene->cutscene->nframes;
    icutscene->eval_frame = icutscene->cutscene->nframes;
    icutscene->is_playing = 0;
    icutscene->is_finished = 1;
    icutscene->wait_at_end = 0;
    instNuGCutSceneResetCamLock(icutscene);
}

// FUNCTION: BIONICLE 0x55d920
void instNuGCutSceneEnable(instNUGCUTSCENE *icutscene) {
    icutscene->is_disabled = 0;
}

// FUNCTION: BIONICLE 0x55d930
void instNuGCutSceneDisable(instNUGCUTSCENE *icutscene) {
    icutscene->is_disabled = 1;
}

// FUNCTION: BIONICLE 0x55d940
void instNuGCutSceneWaitAtEnd(instNUGCUTSCENE *icutscene, int wait) {
    icutscene->wait_at_end = wait;
}

/* Visible unless too far from the camera or its bounding box is off screen (name as
 * saga's). */
// FUNCTION: BIONICLE 0x55d960
static void instNuGCutSceneClipTest(instNUGCUTSCENE *icutscene) {
    NUGCUTSCENE *cutscene;

    icutscene->is_visible = 1;
    cutscene = icutscene->cutscene;
    if (cutscene->bbox != NULL) {
        if (icutscene->checkmaxdist && NuCameraDistSqr(&icutscene->centre) > icutscene->maxdistsqr) {
            icutscene->is_visible = 0;
        } else if (icutscene->checkbboxclip) {
            if (icutscene->has_mtx) {
                if (!NuCameraClipTestExtents(&cutscene->bbox->min, &cutscene->bbox->max, &icutscene->mtx, 0.0f, 0)) {
                    icutscene->is_visible = 0;
                }
            } else if (!NuCameraClipTestExtents(&cutscene->bbox->min, &cutscene->bbox->max, &numtx_identity, 0.0f, 0)) {
                icutscene->is_visible = 0;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x55ddc0
void NuGCutSetCutAudioStream(int stream) {
    NuGCutAudioStream = stream;
}

/* The centre of the cutscene's bounding box, through mtx if there is one (inlined into
 * instNuGCutSceneInit, called elsewhere). */
// FUNCTION: BIONICLE 0x55ddd0
static __inline void instNuGCutSceneCalculateCentre(instNUGCUTSCENE *icutscene, NUMTX *mtx) {
    NUGCUTSCENE *cutscene;

    cutscene = icutscene->cutscene;
    if (cutscene->bbox != NULL) {
        icutscene->centre.x = (cutscene->bbox->max.x + cutscene->bbox->min.x) * 0.5f;
        icutscene->centre.y = (cutscene->bbox->max.y + cutscene->bbox->min.y) * 0.5f;
        icutscene->centre.z = (cutscene->bbox->max.z + cutscene->bbox->min.z) * 0.5f;
    } else {
        icutscene->centre.x = 0.0f;
        icutscene->centre.y = 0.0f;
        icutscene->centre.z = 0.0f;
    }
    if (mtx != NULL) {
        NuVecMtxTransform(&icutscene->centre, &icutscene->centre, mtx);
    }
}

// FUNCTION: BIONICLE 0x55de40
static instNUGCUTCAMSYS *instNuCGutCamSysCreate(NUGCUTCAMSYS *cameras, VARIPTR *buff) {
    instNUGCUTCAMSYS *icameras;

    icameras = NULL;
    if (cameras != NULL && cameras->ncutcams != 0 && buff != NULL) {
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        icameras = (instNUGCUTCAMSYS *)buff->intaddr;
        buff->intaddr += sizeof(instNUGCUTCAMSYS);
        memset(icameras, 0, sizeof(instNUGCUTCAMSYS));
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        icameras->icutcams = buff->voidptr;
        buff->intaddr += cameras->ncutcams * sizeof(instNUGCUTCAM);
        memset(icameras->icutcams, 0, cameras->ncutcams * sizeof(instNUGCUTCAM));
    }
    return icameras;
}

// FUNCTION: BIONICLE 0x55deb0
static void instNuGCutCamSysStart(instNUGCUTCAMSYS *icamsys, NUGCUTCAMSYS *camsys) {
    int i;
    instNUGCUTCAM *icutcam;

    icamsys->next_switch = 0;
    icamsys->current_camera = camsys->initial_camid;
    icamsys->next_tgt_ix = 0;
    for (i = 0; i < camsys->ncutcams; i++) {
        icutcam = &icamsys->icutcams[i];
        icutcam->flags &= ~2;
        icutcam->tgt_ix = 0;
    }
}

/* Turns the locator system's offsets into pointers: names into the name table, or
 * relocated with the file. */
// FUNCTION: BIONICLE 0x55def0
static void NuGCutLocatorSysFixPtrs(NUGCUTSCENE *cutscene, int address_offset, int anim_address_offset, int RelocateFlag) {
    NUGCUTLOCATORSYS *locsys;
    NUGCUTLOCATOR *locator;
    NUGCUTLOCATORTYPE *loctype;
    int i;

    if (cutscene->locators != NULL) {
        cutscene->locators = (NUGCUTLOCATORSYS *)((bh_intptr_t)cutscene->locators + address_offset);
        locsys = cutscene->locators;
        locsys->locators = locsys->locators != NULL ? (NUGCUTLOCATOR *)((bh_intptr_t)locsys->locators + address_offset) : NULL;
        if (locsys->locators != NULL && anim_address_offset != 0) {
            for (i = 0; i < locsys->nlocators; i++) {
                locator = &locsys->locators[i];
                if (locator->anim != NULL) {
                    locator->anim = NuAnimData2FixPtrs(locator->anim, anim_address_offset, RelocateFlag);
                }
            }
        }
        locsys->locator_types = locsys->locator_types != NULL ? (NUGCUTLOCATORTYPE *)((bh_intptr_t)locsys->locator_types + address_offset) : NULL;
        if (locsys->locator_types != NULL) {
            for (i = 0; i < locsys->ntypes; i++) {
                loctype = &locsys->locator_types[i];
                if (loctype->name != NULL) {
                    if (RelocateFlag == 0) {
                        loctype->name = cutscene->name_table + (int)(bh_intptr_t)loctype->name - 1;
                    } else {
                        loctype->name += address_offset;
                    }
                }
            }
        }
    }
}

/* Flips a locator matrix from the exporter's handedness. */
#define GCUT_FLIPMTX(m)       \
    {                         \
        (m)->_02 = -(m)->_02; \
        (m)->_12 = -(m)->_12; \
        (m)->_20 = -(m)->_20; \
        (m)->_21 = -(m)->_21; \
        (m)->_23 = -(m)->_23; \
        (m)->_32 = -(m)->_32; \
    }

/* A locator's matrix from 'ANI4'/'ANI5' curves: rotation (curves 3-5, radians),
 * translation (0-2), then the locator's own offset. */
// FUNCTION: BIONICLE 0x55dfc0
float *NuGCutLocatorCalcMtx_3(NUGCUTLOCATOR *locator, NUMTX *mtx, float current_frame) {
    float *CurveResults;
    NUVEC t;
    NUVEC r;
    NUANGVEC rf;

    CurveResults = NuAnimCurveExtractAllNodeCurves_3((ANI3_ANIMHEADER *)locator->anim, 0, current_frame, NULL);
    if (ANI3_PTR((ANI3_ANIMHEADER *)locator->anim, curvesetflags, unsigned char *)[0] & 1) {
        r.x = CurveResults[3];
        r.y = CurveResults[4];
        r.z = CurveResults[5];
        rf.x = (int)(r.x * 10430.378f);
        rf.y = (int)(r.y * 10430.378f);
        rf.z = (int)(r.z * 10430.378f);
        NuMtxSetRotateXYZ(mtx, &rf);
    } else {
        NuMtxSetIdentity(mtx);
    }
    t.x = CurveResults[0];
    t.y = CurveResults[1];
    t.z = CurveResults[2];
    NuMtxTranslate(mtx, &t);
    GCUT_FLIPMTX(mtx);
    NuMtxTranslate(mtx, (NUVEC *)&locator->mtx._30);
    return CurveResults;
}

// FUNCTION: BIONICLE 0x55e0c0
float *NuGCutLocatorCalcMtx(NUGCUTLOCATOR *locator, float current_frame, NUMTX *mtx, NUANIMTIME *atime) {
    NUANIMCURVE2 *curves;
    char *curveflags;
    NUVEC t;
    NUVEC r;
    NUANGVEC rf;

    if (locator->anim != NULL) {
        if (*(int *)locator->anim >= 0x414e4934 && *(int *)locator->anim <= 0x414e4935) {
            return NuGCutLocatorCalcMtx_3(locator, mtx, current_frame);
        }
        curves = locator->anim->curves;
        curveflags = locator->anim->curveflags;
        if (*locator->anim->curvesetflags & 1) {
            if (curveflags[3] == 0) {
                r.x = curves[3].data.constant;
            } else {
                r.x = NuAnimCurve2CalcValEx(&curves[3], atime, curveflags[3]);
            }
            if (curveflags[4] == 0) {
                r.y = curves[4].data.constant;
            } else {
                r.y = NuAnimCurve2CalcValEx(&curves[4], atime, curveflags[4]);
            }
            if (curveflags[5] == 0) {
                r.z = curves[5].data.constant;
            } else {
                r.z = NuAnimCurve2CalcValEx(&curves[5], atime, curveflags[5]);
            }
            rf.x = (int)(r.x * 10430.378f);
            rf.y = (int)(r.y * 10430.378f);
            rf.z = (int)(r.z * 10430.378f);
            NuMtxSetRotateXYZ(mtx, &rf);
        } else {
            NuMtxSetIdentity(mtx);
        }
        if (curveflags[0] == 0) {
            t.x = curves[0].data.constant;
        } else {
            t.x = NuAnimCurve2CalcValEx(&curves[0], atime, curveflags[0]);
        }
        if (curveflags[1] == 0) {
            t.y = curves[1].data.constant;
        } else {
            t.y = NuAnimCurve2CalcValEx(&curves[1], atime, curveflags[1]);
        }
        if (curveflags[2] == 0) {
            t.z = curves[2].data.constant;
        } else {
            t.z = NuAnimCurve2CalcValEx(&curves[2], atime, curveflags[2]);
        }
        NuMtxTranslate(mtx, &t);
        GCUT_FLIPMTX(mtx);
        NuMtxTranslate(mtx, (NUVEC *)&locator->mtx._30);
        return NULL;
    }
    *mtx = locator->mtx;
    return NULL;
}

/* Rounds to the nearest int, halves away from zero. */
#define GCUT_ROUND(v) ((v) < 0.0f ? (int)((v) - 0.5f) : (int)((v) + 0.5f))

// FUNCTION: BIONICLE 0x55e2b0
int NuGCutLocatorIsVisble_3(NUGCUTLOCATOR *locator, float current_frame, float *rate) {
    float *CurveResults;
    int is_visible;
    signed char *VisCurve;

    VisCurve = ((ANI3_ANIMHEADER *)locator->anim)->NumCurves == 4 ? CurveFilterSFX : CurveFilterLOCATOR;
    CurveResults = NuAnimCurveExtractAllNodeCurves_3((ANI3_ANIMHEADER *)locator->anim, 0, current_frame, VisCurve);
    if (((ANI3_ANIMHEADER *)locator->anim)->NumCurves == 4) {
        return GCUT_ROUND(CurveResults[3]);
    }
    is_visible = GCUT_ROUND(CurveResults[7]);
    if (is_visible && rate != NULL) {
        *rate = CurveResults[6];
    }
    return is_visible;
}

// FUNCTION: BIONICLE 0x55e350
int NuGCutLocatorIsVisble(NUGCUTLOCATOR *locator, float current_frame, NUANIMTIME *atime, float *rate) {
    int is_visible;
    NUANIMCURVE2 *curves;
    char *curveflags;

    if (locator->anim != NULL) {
        if (*(int *)locator->anim >= 0x414e4934 && *(int *)locator->anim <= 0x414e4935) {
            return NuGCutLocatorIsVisble_3(locator, current_frame, rate);
        }
        curves = locator->anim->curves;
        curveflags = locator->anim->curveflags;
        if (locator->anim->ncurves == 4) {
            is_visible = (int)(curveflags[3] == 0 ? curves[3].data.constant : NuAnimCurve2CalcValEx(&curves[3], atime, curveflags[3]));
        } else {
            is_visible = (int)(curveflags[7] == 0 ? curves[7].data.constant : NuAnimCurve2CalcValEx(&curves[7], atime, curveflags[7]));
            if (is_visible && rate != NULL) {
                *rate = curveflags[6] == 0 ? curves[6].data.constant : NuAnimCurve2CalcValEx(&curves[6], atime, curveflags[6]);
            }
        }
    } else {
        is_visible = locator->flags & 8;
        if (is_visible && rate != NULL) {
            *rate = locator->rate;
        }
    }
    return is_visible;
}

/* The index of the locator callbacks called name, or -1 (inline in saga; name ours). */
// FUNCTION: BIONICLE 0x55e460
static int FindLocatorFn(char *name) {
    int i;

    i = 0;
    if (locatorfns != NULL && locatorfns[0].name != NULL) {
        do {
            if (NuStrICmp(name, locatorfns[i].name) == 0) {
                return i;
            }
            i++;
        } while (locatorfns[i].name != NULL);
    }
    return -1;
}

/* 1 + the index of the object's material with special id MtlId, or 0. */
// FUNCTION: BIONICLE 0x55e4b0
int FindMtlInHGObj(NUHGOBJ *hgobj, int MtlId) {
    int i;

    for (i = 0; i < hgobj->nummtl; i++) {
        if (((NUMTL *)hgobj->mtls[i])->special_id == MtlId) {
            return i + 1;
        }
    }
    return 0;
}

/* 1 + the index of the object's texture animation on mtl, or 0. */
// FUNCTION: BIONICLE 0x55e4e0
int FindTexAnimFromMtl(NUHGOBJ *hgobj, NUMTL *mtl) {
    int i;

    for (i = 0; i < hgobj->numtexanims; i++) {
        if (hgobj->texanims[i].mtl == mtl) {
            return i + 1;
        }
    }
    return 0;
}

/* Finds a lookat locator's character, once: its object, head joint and the blink and eye
 * materials, whose special ids are the bytes of the locator's param1. */
// FUNCTION: BIONICLE 0x55e520
void instGetLookAtLocatorInfo(instNUGCUTSCENE *icutscene, instNUGCUTLOOKAT *instLookAt) {
    int j;
    int ID;
    NUGCUTSCENE *cutscene;
    NUGCUTCHAR_EXTRA *chars_extra;
    NUGCUTCHARSYS *charsys;
    NUHGOBJ *hgobj;
    unsigned char *p;

    if (instLookAt->locator != NULL && NuCutSceneGetHGObj != NULL) {
        ID = instLookAt->locator->CharID;
        p = (unsigned char *)&instLookAt->locator->param1;
        instLookAt->locator = NULL;
        cutscene = icutscene->cutscene;
        chars_extra = cutscene->chars_extra;
        charsys = cutscene->chars;
        for (j = 0; j < charsys->nchars; j++) {
            if (chars_extra[j].CharId == ID) {
                instLookAt->CharInstNum = j + 1;
                break;
            }
        }
        if (instLookAt->CharInstNum != 0) {
            hgobj = NuCutSceneGetHGObj(icutscene, instLookAt->CharInstNum - 1);
            instLookAt->hgobj = hgobj;
            if (hgobj != NULL) {
                j = p[0];
                if (j >= 0 && j < hgobj->num_joint_ixs) {
                    instLookAt->HeadJointNum = hgobj->joint_ixs[j] + 1;
                }
                instLookAt->BlinkMtlNum = FindMtlInHGObj(hgobj, p[1]);
                if (instLookAt->BlinkMtlNum != 0) {
                    instLookAt->BlinkAnimIndx =
                        FindTexAnimFromMtl(hgobj, hgobj->mtls[instLookAt->BlinkMtlNum - 1]);
                }
                instLookAt->LEyeMtlNum = FindMtlInHGObj(hgobj, p[2]);
                instLookAt->REyeMtlNum = FindMtlInHGObj(hgobj, p[3]);
            }
        }
    }
}

/* Allocates the locators' instance data from buff: debris keys, and the lookat and sound
 * locators' data. */
// FUNCTION: BIONICLE 0x55e610
static instNUGCUTLOCATORSYS *NuCGutLocatorSysCreateInst(NUGCUTLOCATORSYS *locators, VARIPTR *buff) {
    instNUGCUTLOCATORSYS *ilocatorsys;
    NUGCUTLOCATORTYPE *loctype;
    NUGCUTLOCATOR *locator;
    instNUGCUTLOCATOR *ilocator;
    instNUGCUTLOOKAT *instLookAt;
    int i;

    ilocatorsys = NULL;
    if (locators != NULL && locators->nlocators != 0 && buff != NULL) {
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        ilocatorsys = (instNUGCUTLOCATORSYS *)buff->intaddr;
        buff->intaddr += sizeof(instNUGCUTLOCATORSYS);
        ilocatorsys->ilocators = NULL;
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        ilocatorsys->ilocators = buff->voidptr;
        buff->intaddr += locators->nlocators * sizeof(instNUGCUTLOCATOR);
        memset(ilocatorsys->ilocators, 0, locators->nlocators * sizeof(instNUGCUTLOCATOR));
        for (i = 0; i < locators->nlocators; i++) {
            locator = &locators->locators[i];
            ilocator = &ilocatorsys->ilocators[i];
            loctype = &locators->locator_types[locator->locator_type];
            if (loctype->flags & CUTLOCATOR_DEBRIS) {
                if (locator->flags & LOCATOR_DEBRIS_FOLLOW_LOCATOR) {
                    ilocator->data = (void *)-1;
                }
            } else if (!(loctype->flags & CUTLOCATOR_FN)) {
                if (loctype->flags & CUTLOCATOR_LOOKAT) {
                    buff->intaddr = (buff->intaddr + 3) & ~3;
                    ilocator->data = buff->voidptr;
                    buff->intaddr += sizeof(instNUGCUTLOOKAT);
                    memset(ilocator->data, 0, sizeof(instNUGCUTLOOKAT));
                    if (locator->CharID != 0) {
                        instLookAt = ilocator->data;
                        instLookAt->locator = locator;
                    }
                } else if (loctype->flags & CUTLOCATOR_SOUNDFX) {
                    buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
                    ilocator->data = buff->voidptr;
                    buff->intaddr += sizeof(instNUGCUTSFX);
                    memset(ilocator->data, 0, sizeof(instNUGCUTSFX));
                }
            }
        }
    }
    return ilocatorsys;
}

/* Calls each callback locator's reset function. */
// FUNCTION: BIONICLE 0x55e750
static void instNuGCutLocatorSysReset(instNUGCUTSCENE *icutscene) {
    NUGCUTLOCATORSYS *locatorsys;
    instNUGCUTLOCATORSYS *ilocatorsys;
    unsigned int i;
    instNUGCUTLOCATOR *ilocator;
    NUGCUTLOCATOR *locator;
    NUGCUTLOCATORTYPE *loctype;

    locatorsys = icutscene->cutscene->locators;
    ilocatorsys = icutscene->ilocators;
    for (i = 0; i < locatorsys->nlocators; i++) {
        locator = &locatorsys->locators[i];
        loctype = &locatorsys->locator_types[locator->locator_type];
        if ((loctype->flags & CUTLOCATOR_FN) && loctype->ix != 0xffff && locatorfns[loctype->ix].resetfn != NULL) {
            ilocator = &ilocatorsys->ilocators[i];
            locatorfns[loctype->ix].resetfn(icutscene, locatorsys, ilocator, locator);
        }
    }
}

/* Looks up each locator type: its debris effect, callbacks or sound. */
// FUNCTION: BIONICLE 0x55e7d0
static void NuGCutLocatorSysFixUp(NUGCUTSCENE *cutscene, char debris_page) {
    NUGCUTLOCATORSYS *locatorsys;
    NUGCUTLOCATORTYPE *loctype;
    unsigned int i;

    locatorsys = cutscene->locators;
    for (i = 0; i < locatorsys->ntypes; i++) {
        loctype = &locatorsys->locator_types[i];
        if (loctype->flags & CUTLOCATOR_DEBRIS) {
            loctype->ix = LookupDebrisEffectPageOnly(loctype->name, debris_page);
        } else if (loctype->flags & CUTLOCATOR_FN) {
            loctype->ix = FindLocatorFn(loctype->name);
        } else if ((loctype->flags & CUTLOCATOR_SOUNDFX) && NuCutSceneSFXFixUp != NULL) {
            loctype->ix = NuCutSceneSFXFixUp(loctype->name);
            if (loctype->ix != 0xffff) {
                cutscene->hassfx = 1;
            }
        }
    }
}

/* Clears the eye and blink offsets of lookat locators and frees following debris. */
// FUNCTION: BIONICLE 0x55e870
static void instNuGCutLocatorSysEnd(instNUGCUTLOCATORSYS *ilocatorsys, NUGCUTLOCATORSYS *locatorsys, float current_frame) {
    NUGCUTLOCATOR *locator;
    NUGCUTLOCATORTYPE *loctype;
    instNUGCUTLOCATOR *ilocator;
    unsigned int i;
    instNUGCUTLOOKAT *iLookAt;
    NUMTL *mtl;
    NUHGOBJ *hgobj;

    for (i = 0; i < locatorsys->nlocators; i++) {
        ilocator = &ilocatorsys->ilocators[i];
        ilocator->timer = 0.0f;
        locator = &locatorsys->locators[i];
        loctype = &locatorsys->locator_types[locator->locator_type];
        if (loctype->flags & CUTLOCATOR_LOOKAT) {
            iLookAt = ilocator->data;
            if (iLookAt->CharInstNum != 0) {
                hgobj = iLookAt->hgobj;
                if (hgobj != NULL) {
                    if (iLookAt->LEyeMtlNum != 0) {
                        mtl = hgobj->mtls[iLookAt->LEyeMtlNum - 1];
                        mtl->du = 0.0f;
                        mtl->dv = 0.0f;
                    }
                    if (iLookAt->REyeMtlNum != 0) {
                        mtl = hgobj->mtls[iLookAt->REyeMtlNum - 1];
                        mtl->du = 0.0f;
                        mtl->dv = 0.0f;
                    }
                    if (iLookAt->BlinkMtlNum != 0) {
                        mtl = hgobj->mtls[iLookAt->BlinkMtlNum - 1];
                        mtl->du = 0.0f;
                        mtl->dv = 0.0f;
                    }
                }
            }
        } else if ((loctype->flags & CUTLOCATOR_DEBRIS) && (locator->flags & LOCATOR_DEBRIS_FOLLOW_LOCATOR) &&
                   (int)(bh_intptr_t)ilocator->data > -1) {
            DebFreeInstantly((int *)&ilocator->data);
        }
    }
}

/* The joint's orientation in object space: its and its parents' orientations, flipped
 * from the file's handedness and transposed. */
// FUNCTION: BIONICLE 0x55e960
void EvaluateJointOrientationMtx(NUHGOBJ *hgobj, int JointNum, NUMTX *Mtx) {
    NUJOINTDATA *Joints;

    Joints = &hgobj->joints[JointNum];
    *Mtx = numtx_identity;
    while (1) {
        if (Joints->orient._00 != 1.0f || Joints->orient._11 != 1.0f || Joints->orient._22 != 1.0f) {
            NuMtxMulVU0(Mtx, &Joints->orient, Mtx);
        }
        if (Joints->parent_ix == 0xff) {
            break;
        }
        Joints = &hgobj->joints[Joints->parent_ix];
    }
    GCUT_FLIPMTX(Mtx);
    NuMtxTransposeR(Mtx, Mtx);
}

/* Emits a debris locator's effect while it is visible: once for finite debris, as a
 * following emitter, or as a stream at the locator's rate. */
// FUNCTION: BIONICLE 0x55ea30
static void instNuGCutDebrisLocatorUpdate(NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm) {
    NUMTX mtx;
    float rate;
    NUGCUTLOCATORTYPE *loctypes;
    unsigned short debtype;
    int updated;
    NUANIMTIME atime;

    updated = 0;
    loctypes = locatorsys->locator_types;
    debtype = loctypes[locator->locator_type].ix;
    if (debtype == 0xffff) {
        return;
    }
    if (locator->anim != NULL) {
        NuAnimData2CalcTime(locator->anim, current_frame, &atime);
    }
    if (NuGCutLocatorIsVisble(locator, current_frame, &atime, &rate)) {
        if (rate < -0.5f && !(locator->flags & LOCATOR_FINITE_DEBRIS)) {
            rate = debtab[debtype]->partspersec;
        }
        if (rate > 0.1f) {
            updated = 1;
            if ((locator->flags & LOCATOR_FINITE_DEBRIS) && ilocator->data != NULL) {
                return;
            }
            NuGCutLocatorCalcMtx(locator, current_frame, &mtx, &atime);
            if (locator->flags & LOCATOR_GOT_PIVOT) {
                NuMtxPreTranslate(&mtx, &locator->pivot);
            }
            if (wm != NULL) {
                NuMtxMul(&mtx, &mtx, wm);
            }
            if (locator->flags & LOCATOR_FINITE_DEBRIS) {
                int key;

                key = -1;
                AddFiniteShotDebrisEffect(&key, debtype, (NUVEC *)&mtx._30, 1);
                DebrisEmitterOrientationMtx(key, &mtx);
                ilocator->data = (void *)(bh_intptr_t)updated;
            } else if (locator->flags & LOCATOR_DEBRIS_FOLLOW_LOCATOR) {
                if ((int)(bh_intptr_t)ilocator->data == -1) {
                    AddDebrisEffect((int *)&ilocator->data, debtype, mtx._30, mtx._31, mtx._32);
                    DebrisPopulateInstance((int)(bh_intptr_t)ilocator->data, 0.0f);
                }
                if ((int)(bh_intptr_t)ilocator->data > -1) {
                    if (processdeb == 1) {
                        DebrisEmitterPos((int)(bh_intptr_t)ilocator->data, mtx._30, mtx._31, mtx._32);
                    } else if (processdeb == 2) {
                        DebrisOrientationMtx((int)(bh_intptr_t)ilocator->data, &mtx);
                    } else {
                        DebrisPosOrientationMtx((int)(bh_intptr_t)ilocator->data, &mtx);
                    }
                }
                if (glyntestha > 0.0f) {
                    NuRndrAxisArrowsMtx(&mtx, glyntestha, NULL);
                }
            } else {
                AddVariableShotDebrisEffectTimed3(debtype, (NUVEC *)&mtx._30, &nuvec_zero, (int)rate, timeincrement,
                                                  &mtx, NULL);
            }
        }
    }
    if (!updated) {
        if (locator->flags & LOCATOR_DEBRIS_FOLLOW_LOCATOR) {
            if ((int)(bh_intptr_t)ilocator->data > -1) {
                DebFreeInstantly((int *)&ilocator->data);
            }
        } else {
            ilocator->data = NULL;
        }
        ilocator->timer = 0.0f;
    }
}

/* Finds each rigid's special in the scene and turns its locator index into a pointer. */
// FUNCTION: BIONICLE 0x55eca0
static void NuGCutRigidSysFixUp(NUGCUTSCENE *cutscene, NUGSCN *scene) {
    NUGCUTRIGIDSYS *rigidsys;
    NUGCUTLOCATORSYS *locator;
    NUGCUTRIGID *rigid;
    int i;
    NUHSPECIAL temp_special;

    rigidsys = cutscene->rigids;
    locator = cutscene->locators;
    if (scene != NULL) {
        for (i = 0; i < rigidsys->nrigids; i++) {
            rigid = &rigidsys->rigids[i];
            if (NuSpecialFind(scene, &temp_special, rigid->name, 1)) {
                rigid->flags |= CUTRIGID_IS_SOURCED;
                rigid->special.scene = temp_special.scene;
                if (temp_special.special_obj != NULL) {
                    rigid->special.special = temp_special.special_obj;
                } else {
                    rigid->special.special = temp_special.special;
                }
            }
            if (rigid->nlocators != 0 && (int)(bh_intptr_t)rigid->locators < 0xff) {
                rigid->first_locator = (int)(bh_intptr_t)rigid->locators;
                rigid->locators = &locator->locators[(int)(bh_intptr_t)rigid->locators];
            } else {
                rigid->first_locator = 0xff;
            }
        }
    }
}

/* Allocates the rigids' instance data from buff. A rigid from another scene is moved to
 * the same special in gscene. */
// FUNCTION: BIONICLE 0x55ed50
static instNUGCUTRIGIDSYS *instNuCGutRigidSysCreate(NUGCUTSCENE *cutscene, NUGSCN *gscene, VARIPTR *buff) {
    NUGCUTRIGIDSYS *rigids;
    instNUGCUTRIGIDSYS *irigids;
    NUGCUTRIGID *cutrigid;
    instNUGCUTRIGID *icutrigid;
    int i;

    rigids = cutscene->rigids;
    irigids = NULL;
    if (rigids != NULL && rigids->nrigids != 0 && buff != NULL) {
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        irigids = (instNUGCUTRIGIDSYS *)buff->intaddr;
        buff->intaddr += sizeof(instNUGCUTRIGIDSYS);
        irigids->irigids = NULL;
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        irigids->irigids = buff->voidptr;
        buff->intaddr += rigids->nrigids * sizeof(instNUGCUTRIGID);
        memset(irigids->irigids, 0, rigids->nrigids * sizeof(instNUGCUTRIGID));
        for (i = 0; i < rigids->nrigids; i++) {
            cutrigid = &rigids->rigids[i];
            icutrigid = &irigids->irigids[i];
            if (gscene == NULL || gscene == cutrigid->special.scene) {
                icutrigid->special.scene = cutrigid->special.scene;
                if (icutrigid->special.scene != NULL && icutrigid->special.scene->display_list != NULL) {
                    icutrigid->special.special = NULL;
                    icutrigid->special.special_obj = cutrigid->special.special;
                } else {
                    icutrigid->special.special = cutrigid->special.special;
                    icutrigid->special.special_obj = NULL;
                }
            } else if (cutrigid->special.special != NULL) {
                icutrigid->special.scene = gscene;
                if (gscene->display_list != NULL) {
                    icutrigid->special.special_obj =
                        &gscene->display_list->specials[(NUSPECIALOBJECT *)cutrigid->special.special -
                                                        cutrigid->special.scene->display_list->specials];
                    icutrigid->special.special = NULL;
                } else {
                    icutrigid->special.special =
                        &gscene->specials[(NUSPECIAL *)cutrigid->special.special - cutrigid->special.scene->specials];
                    icutrigid->special.special_obj = NULL;
                }
                if (cutrigid->flags & CUTRIGID_IS_INSTANCE) {
                    icutrigid->visible = cutrigid->flags & CUTRIGID_IS_VISIBLE;
                }
            }
        }
    }
    return irigids;
}

/* A rigid's matrix at current_frame from a version 3 animation. */
// FUNCTION: BIONICLE 0x55eef0
void NuGCutRigidCalcMtx_3(NUGCUTRIGID *rigid, float current_frame, NUMTX *mtx) {
    float *CurveResults;
    int curvesetflags;
    NUVEC t;
    NUVEC r;
    NUANGVEC rf;
    NUVEC scale;

    CurveResults = NuAnimCurveExtractAllNodeCurves_3((ANI3_ANIMHEADER *)rigid->anim, 0, current_frame, NULL);
    curvesetflags = ANI3_PTR((ANI3_ANIMHEADER *)rigid->anim, curvesetflags, unsigned char *)[0];
    if (curvesetflags & 1) {
        r.x = CurveResults[3];
        r.y = CurveResults[4];
        r.z = CurveResults[5];
        rf.x = (int)(r.x * 10430.378f);
        rf.y = (int)(r.y * 10430.378f);
        rf.z = (int)(r.z * 10430.378f);
        NuMtxSetRotateXYZ(mtx, &rf);
    } else {
        NuMtxSetIdentity(mtx);
    }
    if (curvesetflags & 8) {
        scale.x = CurveResults[6];
        scale.y = CurveResults[7];
        scale.z = CurveResults[8];
        NuMtxPreScale(mtx, &scale);
    }
    t.x = CurveResults[0];
    t.y = CurveResults[1];
    t.z = CurveResults[2];
    NuMtxTranslate(mtx, &t);
    GCUT_FLIPMTX(mtx);
    NuMtxTranslate(mtx, (NUVEC *)&rigid->mtx._30);
}

/* A rigid's matrix at current_frame: its animation's rotation, scale and translation
 * from the file matrix's position, or the file matrix itself. */
// FUNCTION: BIONICLE 0x55f020
void NuGCutRigidCalcMtx(NUGCUTRIGID *rigid, float current_frame, NUMTX *mtx) {
    NUANIMCURVE2 *curves;
    char *curveflags;
    char curvesetflags;
    NUANIMTIME atime;
    NUVEC t;
    NUVEC r;
    NUANGVEC rf;
    NUVEC scale;

    if (rigid->anim != NULL) {
        if (*(int *)rigid->anim >= 0x414e4934 && *(int *)rigid->anim <= 0x414e4935) {
            NuGCutRigidCalcMtx_3(rigid, current_frame, mtx);
            return;
        }
        curves = rigid->anim->curves;
        curveflags = rigid->anim->curveflags;
        curvesetflags = *rigid->anim->curvesetflags;
        NuAnimData2CalcTime(rigid->anim, current_frame, &atime);
        if (curvesetflags & 1) {
            if (curveflags[3] == 0) {
                r.x = curves[3].data.constant;
            } else {
                r.x = NuAnimCurve2CalcValEx(&curves[3], &atime, curveflags[3]);
            }
            if (curveflags[4] == 0) {
                r.y = curves[4].data.constant;
            } else {
                r.y = NuAnimCurve2CalcValEx(&curves[4], &atime, curveflags[4]);
            }
            if (curveflags[5] == 0) {
                r.z = curves[5].data.constant;
            } else {
                r.z = NuAnimCurve2CalcValEx(&curves[5], &atime, curveflags[5]);
            }
            rf.x = (int)(r.x * 10430.378f);
            rf.y = (int)(r.y * 10430.378f);
            rf.z = (int)(r.z * 10430.378f);
            NuMtxSetRotateXYZ(mtx, &rf);
        } else {
            NuMtxSetIdentity(mtx);
        }
        if (curvesetflags & 8) {
            if (curveflags[6] == 0) {
                scale.x = curves[6].data.constant;
            } else {
                scale.x = NuAnimCurve2CalcValEx(&curves[6], &atime, curveflags[6]);
            }
            if (curveflags[7] == 0) {
                scale.y = curves[7].data.constant;
            } else {
                scale.y = NuAnimCurve2CalcValEx(&curves[7], &atime, curveflags[7]);
            }
            if (curveflags[8] == 0) {
                scale.z = curves[8].data.constant;
            } else {
                scale.z = NuAnimCurve2CalcValEx(&curves[8], &atime, curveflags[8]);
            }
            NuMtxPreScale(mtx, &scale);
        }
        if (curveflags[0] == 0) {
            t.x = curves[0].data.constant;
        } else {
            t.x = NuAnimCurve2CalcValEx(&curves[0], &atime, curveflags[0]);
        }
        if (curveflags[1] == 0) {
            t.y = curves[1].data.constant;
        } else {
            t.y = NuAnimCurve2CalcValEx(&curves[1], &atime, curveflags[1]);
        }
        if (curveflags[2] == 0) {
            t.z = curves[2].data.constant;
        } else {
            t.z = NuAnimCurve2CalcValEx(&curves[2], &atime, curveflags[2]);
        }
        NuMtxTranslate(mtx, &t);
        GCUT_FLIPMTX(mtx);
        NuMtxTranslate(mtx, (NUVEC *)&rigid->mtx._30);
        return;
    }
    *mtx = rigid->mtx;
}

/* Shows or hides each sourced rigid and puts it back on its file matrix. */
// FUNCTION: BIONICLE 0x55f2c0
static void instNuGCutRigidSysReset(instNUGCUTRIGIDSYS *irigidsys, NUGCUTRIGIDSYS *rigidsys) {
    unsigned int i;
    NUGCUTRIGID *rigid;
    instNUGCUTRIGID *irigid;

    for (i = 0; i < rigidsys->nrigids; i++) {
        rigid = &rigidsys->rigids[i];
        irigid = &irigidsys->irigids[i];
        irigid->visibleframeix = 0;
        if (rigid->flags & CUTRIGID_IS_SOURCED) {
            if (rigid->flags & CUTRIGID_IS_INSTANCE) {
                irigid->visible = rigid->flags & CUTRIGID_IS_VISIBLE;
            } else {
                if (rigid->flags & CUTRIGID_IS_VISIBLE) {
                    NuSpecialSetVisibility(&irigid->special, 1);
                } else {
                    NuSpecialSetVisibility(&irigid->special, 0);
                }
                NuSpecialSetDrawMtx(&irigid->special, &rigid->mtx);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x55f340
static void instNuGCutRigidSysStart(instNUGCUTRIGIDSYS *irigidsys, NUGCUTRIGIDSYS *rigidsys) {
    unsigned int i;
    instNUGCUTRIGID *irigid;
    NUGCUTRIGID *rigid;

    for (i = 0; i < rigidsys->nrigids; i++) {
        rigid = &rigidsys->rigids[i];
        irigid = &irigidsys->irigids[i];
        irigid->visibleframeix = 0;
        if ((rigid->flags & CUTRIGID_IS_SOURCED) && (rigid->flags & CUTRIGID_IS_INSTANCE)) {
            irigid->visible = rigid->flags & CUTRIGID_IS_VISIBLE;
        }
    }
}

/* Turns the character system's file offsets into pointers, with the animations and
 * names. */
// FUNCTION: BIONICLE 0x55f390
static void NuGCutCharSysFixPtrs(NUGCUTSCENE *cutscene, int address_offset, int anim_address_offset, int RelocateFlag) {
    NUGCUTCHARSYS *charsys;
    NUGCUTCHAR *cutchar;
    int i;

    if (cutscene->chars != NULL) {
        cutscene->chars = (NUGCUTCHARSYS *)((bh_intptr_t)cutscene->chars + address_offset);
        if ((cutscene->version & 0xff) >= 4) {
            cutscene->chars_extra = cutscene->chars_extra != NULL ? (NUGCUTCHAR_EXTRA *)((bh_intptr_t)cutscene->chars_extra + address_offset) : NULL;
        }
        charsys = cutscene->chars;
        charsys->chars = charsys->chars != NULL ? (NUGCUTCHAR *)((bh_intptr_t)charsys->chars + address_offset) : NULL;
        if (charsys->chars != NULL) {
            for (i = 0; i < charsys->nchars; i++) {
                cutchar = &charsys->chars[i];
                if (cutchar->name != NULL) {
                    if (RelocateFlag == 0) {
                        cutchar->name = cutscene->name_table + (int)(bh_intptr_t)cutchar->name - 1;
                    } else {
                        cutchar->name += address_offset;
                    }
                }
                if (anim_address_offset != 0) {
                    if (cutchar->char_anim != NULL) {
                        cutchar->char_anim = NuAnimData2FixPtrs(cutchar->char_anim, anim_address_offset, RelocateFlag);
                    }
                    if (cutchar->joint_anim != NULL) {
                        cutchar->joint_anim = NuAnimData2FixPtrs(cutchar->joint_anim, anim_address_offset, RelocateFlag);
                    }
                    if (cutchar->face_anim != NULL) {
                        cutchar->face_anim = NuAnimData2FixPtrs(cutchar->face_anim, anim_address_offset, RelocateFlag);
                    }
                }
            }
        }
    }
}

/* Allocates the characters' instance data from buff; the game creates its own
 * characters' data. */
// FUNCTION: BIONICLE 0x55f490
static instNUGCUTCHARSYS *instNuCGutCharSysCreate(NUGCUTSCENE *cutscene, VARIPTR *buff) {
    NUGCUTCHARSYS *chars;
    instNUGCUTCHARSYS *ichars;
    NUGCUTCHAR *cutchar;
    instNUGCUTCHAR *icutchar;
    int i;

    chars = cutscene->chars;
    ichars = NULL;
    if (chars != NULL && chars->nchars != 0 && buff != NULL) {
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        ichars = (instNUGCUTCHARSYS *)buff->intaddr;
        buff->intaddr += sizeof(instNUGCUTCHARSYS);
        ichars->ichars = NULL;
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        ichars->ichars = buff->voidptr;
        buff->intaddr += chars->nchars * sizeof(instNUGCUTCHAR);
        memset(ichars->ichars, 0, chars->nchars * sizeof(instNUGCUTCHAR));
        for (i = 0; i < chars->nchars; i++) {
            cutchar = &chars->chars[i];
            icutchar = &ichars->ichars[i];
            icutchar->current_animix = 0xff;
            icutchar->prev_animix = 0xff;
            if (cutchar->flags & 2) {
                if (NuCutSceneCharacterCreateData != NULL) {
                    NuCutSceneCharacterCreateData(cutchar, icutchar, buff);
                }
            } else {
                icutchar->character = cutchar->character;
            }
        }
    }
    return ichars;
}

// FUNCTION: BIONICLE 0x55f580
static void instNuCGutCharSysDestroy(instNUGCUTSCENE *icutscene) {
    NUGCUTSCENE *cutscene;
    NUGCUTCHARSYS *chars;
    instNUGCUTCHARSYS *ichars;
    NUGCUTCHAR *cutchar;
    instNUGCUTCHAR *icutchar;
    int i;

    cutscene = icutscene->cutscene;
    chars = cutscene->chars;
    ichars = icutscene->ichars;
    if (chars != NULL && chars->nchars != 0) {
        for (i = 0; i < chars->nchars; i++) {
            cutchar = &chars->chars[i];
            if ((cutchar->flags & 2) && NuCutSceneCharacterDestroyData != NULL) {
                icutchar = &ichars->ichars[i];
                NuCutSceneCharacterDestroyData(cutchar, icutchar);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x55f5f0
static void instNuGCutCharSysRender(instNUGCUTSCENE *icutscene, float current_frame, int paused) {
    NUGCUTSCENE *cutscene;
    NUGCUTCHARSYS *charsys;
    instNUGCUTCHARSYS *icharsys;
    NUGCUTCHAR *cutchar;
    instNUGCUTCHAR *icutchar;
    int i;

    cutscene = icutscene->cutscene;
    icharsys = icutscene->ichars;
    charsys = cutscene->chars;
    if (NuCutSceneCharacterRender != NULL) {
        for (i = 0; i < charsys->nchars; i++) {
            icutchar = &icharsys->ichars[i];
            if (icutchar->character != NULL) {
                cutchar = &charsys->chars[i];
                NuCutSceneCharacterRender(icutscene, cutscene, icutchar, cutchar, current_frame, paused);
            }
        }
    }
}

/* Evaluates the characters on the last frame and releases them (on the main thread). */
// FUNCTION: BIONICLE 0x55f680
static void instNuGCutCharSysEnd(instNUGCUTSCENE *icutscene, float current_frame) {
    NUGCUTSCENE *cutscene;
    NUGCUTCHARSYS *charsys;
    instNUGCUTCHARSYS *icharsys;
    NUGCUTCHAR *cutchar;
    instNUGCUTCHAR *icutchar;
    int i;

    cutscene = icutscene->cutscene;
    charsys = cutscene->chars;
    icharsys = icutscene->ichars;
    for (i = 0; i < charsys->nchars; i++) {
        cutchar = &charsys->chars[i];
        icutchar = &icharsys->ichars[i];
        if (icutchar->character != NULL) {
            if (!(cutchar->flags & 2) && NuCutSceneCharacterEval != NULL) {
                NuCutSceneCharacterEval(icutscene, cutscene, icutchar, cutchar, current_frame);
            }
            if (nu_current_thread_id == 0 && NuCutSceneCharacterRelease != NULL) {
                NuCutSceneCharacterRelease(icutchar, cutchar);
            }
        }
    }
}

// FUNCTION: BIONICLE 0x55f730
static void instNuGCutCharSysStop(instNUGCUTSCENE *icutscene, float current_frame) {
    NUGCUTSCENE *cutscene;
    NUGCUTCHARSYS *charsys;
    instNUGCUTCHARSYS *icharsys;
    NUGCUTCHAR *cutchar;
    instNUGCUTCHAR *icutchar;
    int i;

    cutscene = icutscene->cutscene;
    charsys = cutscene->chars;
    icharsys = icutscene->ichars;
    for (i = 0; i < charsys->nchars; i++) {
        icutchar = &icharsys->ichars[i];
        if (icutchar->character != NULL && NuCutSceneCharacterRelease != NULL) {
            cutchar = &charsys->chars[i];
            NuCutSceneCharacterRelease(icutchar, cutchar);
        }
    }
}

/* A character's root matrix and animation state at current_frame from a version 3
 * animation: visibility, animation index, rate, blend and start frames and layer bits
 * come from extra curves when the animation has them, else from the file. */
// FUNCTION: BIONICLE 0x55f790
void NuGCutCharAnimProcess_3(NUGCUTCHAR *cutchar, float current_frame, NUMTX *mtx, int *is_visible, unsigned int *animix, float *animrate, float *blendframes, float *startframe, int *layerbits) {
    float *CurveResults;
    ANI3_ANIMHEADER *animdata;
    int curvesetflags;
    NUANGVEC rf;
    NUVEC scale;

    animdata = (ANI3_ANIMHEADER *)cutchar->char_anim;
    CurveResults = NuAnimCurveExtractAllNodeCurves_3(animdata, 0, current_frame, NULL);
    curvesetflags = ANI3_PTR(animdata, curvesetflags, unsigned char *)[0];
    if (animdata->NumCurves > 6) {
        *is_visible = GCUT_ROUND(CurveResults[6]);
    } else {
        *is_visible = cutchar->flags & 1;
    }
    if (animix != NULL) {
        if (animdata->NumCurves > 7) {
            *animix = GCUT_ROUND(CurveResults[7]);
        } else {
            *animix = cutchar->animix;
        }
        if (startframe != NULL) {
            if (*animix != 0 && *animix != 0xff) {
                if (animdata->NumCurves > 10) {
                    *startframe = CurveResults[10];
                } else {
                    *startframe = cutchar->startframe;
                }
            } else {
                *startframe = 0.0f;
            }
        }
    } else if (startframe != NULL) {
        *startframe = 0.0f;
    }
    if (*is_visible) {
        if (layerbits != NULL) {
            if (animdata->NumCurves > 11) {
                *layerbits = GCUT_ROUND(CurveResults[11]);
            } else {
                *layerbits = -1;
            }
        }
        if (curvesetflags & 1) {
            rf.x = (int)(CurveResults[3] * 10430.378f);
            rf.y = (int)(CurveResults[4] * 10430.378f);
            rf.z = (int)(CurveResults[5] * 10430.378f);
            NuMtxSetRotateXYZ(mtx, &rf);
        } else {
            NuMtxSetIdentity(mtx);
        }
        NuMtxTranslate(mtx, (NUVEC *)CurveResults);
        GCUT_FLIPMTX(mtx);
        scale = NuMtxGetScale(&cutchar->mtx);
        NuMtxPreScale(mtx, &scale);
        if (animrate != NULL) {
            if (animdata->NumCurves > 9) {
                *animrate = CurveResults[9];
            } else {
                *animrate = cutchar->animrate;
            }
        }
        if (blendframes != NULL) {
            if (animdata->NumCurves > 8) {
                *blendframes = CurveResults[8];
            } else {
                *blendframes = cutchar->blendframes;
            }
        }
    }
}

/* NuGCutCharAnimProcess_3 for older animations, or the file's state without one. */
// FUNCTION: BIONICLE 0x55fa00
void NuGCutCharAnimProcess(NUGCUTCHAR *cutchar, float current_frame, NUMTX *mtx, int *is_visible, unsigned int *animix, float *animrate, float *blendframes, float *startframe, int *layerbits) {
    NUANIMTIME atime;
    NUVEC t;
    NUVEC r;
    NUVEC scale;
    NUANGVEC rf;
    float fanimix;
    NUANIMCURVE2 *curves;
    char *curveflags;
    int curvesetflags;

    if (cutchar->char_anim != NULL) {
        if (*(int *)cutchar->char_anim >= 0x414e4934 && *(int *)cutchar->char_anim <= 0x414e4935) {
            NuGCutCharAnimProcess_3(cutchar, current_frame, mtx, is_visible, animix, animrate, blendframes, startframe, layerbits);
            return;
        }
        NuAnimData2CalcTime(cutchar->char_anim, current_frame, &atime);
        curves = cutchar->char_anim->curves;
        curveflags = cutchar->char_anim->curveflags;
        curvesetflags = *cutchar->char_anim->curvesetflags;
        if (cutchar->char_anim->ncurves > 6) {
            *is_visible = (int)(curveflags[6] == 0 ? curves[6].data.constant : NuAnimCurve2CalcValEx(&curves[6], &atime, curveflags[6]));
        } else {
            *is_visible = cutchar->flags & 1;
        }
        if (animix != NULL) {
            if (cutchar->char_anim->ncurves > 7) {
                fanimix = curveflags[7] == 0 ? curves[7].data.constant : NuAnimCurve2CalcValEx(&curves[7], &atime, curveflags[7]);
                if (fanimix < 0.0f) {
                    *animix = 0xff;
                } else {
                    *animix = (int)fanimix;
                }
            } else {
                *animix = cutchar->animix;
            }
            if (startframe != NULL) {
                if (*animix != 0 && *animix != 0xff) {
                    if (cutchar->char_anim->ncurves > 10) {
                        *startframe = curveflags[10] == 0 ? curves[10].data.constant : NuAnimCurve2CalcValEx(&curves[10], &atime, curveflags[10]);
                    } else {
                        *startframe = cutchar->startframe;
                    }
                } else {
                    *startframe = 0.0f;
                }
            }
        } else if (startframe != NULL) {
            *startframe = 0.0f;
        }
        if (*is_visible) {
            if (layerbits != NULL) {
                if (cutchar->char_anim->ncurves > 11) {
                    *layerbits = (int)(curveflags[11] == 0 ? curves[11].data.constant : NuAnimCurve2CalcValEx(&curves[11], &atime, curveflags[11]));
                } else {
                    *layerbits = -1;
                }
            }
            if (curvesetflags & 1) {
                if (curveflags[3] == 0) {
                    r.x = curves[3].data.constant;
                } else {
                    r.x = NuAnimCurve2CalcValEx(&curves[3], &atime, curveflags[3]);
                }
                if (curveflags[4] == 0) {
                    r.y = curves[4].data.constant;
                } else {
                    r.y = NuAnimCurve2CalcValEx(&curves[4], &atime, curveflags[4]);
                }
                if (curveflags[5] == 0) {
                    r.z = curves[5].data.constant;
                } else {
                    r.z = NuAnimCurve2CalcValEx(&curves[5], &atime, curveflags[5]);
                }
                rf.x = (int)(r.x * 10430.378f);
                rf.y = (int)(r.y * 10430.378f);
                rf.z = (int)(r.z * 10430.378f);
                NuMtxSetRotateXYZ(mtx, &rf);
            } else {
                NuMtxSetIdentity(mtx);
            }
            if (curveflags[0] == 0) {
                t.x = curves[0].data.constant;
            } else {
                t.x = NuAnimCurve2CalcValEx(&curves[0], &atime, curveflags[0]);
            }
            if (curveflags[1] == 0) {
                t.y = curves[1].data.constant;
            } else {
                t.y = NuAnimCurve2CalcValEx(&curves[1], &atime, curveflags[1]);
            }
            if (curveflags[2] == 0) {
                t.z = curves[2].data.constant;
            } else {
                t.z = NuAnimCurve2CalcValEx(&curves[2], &atime, curveflags[2]);
            }
            NuMtxTranslate(mtx, &t);
            GCUT_FLIPMTX(mtx);
            scale = NuMtxGetScale(&cutchar->mtx);
            NuMtxPreScale(mtx, &scale);
            if (animrate != NULL) {
                if (cutchar->char_anim->ncurves > 9) {
                    *animrate = curveflags[9] == 0 ? curves[9].data.constant : NuAnimCurve2CalcValEx(&curves[9], &atime, curveflags[9]);
                } else {
                    *animrate = cutchar->animrate;
                }
            }
            if (blendframes != NULL) {
                if (cutchar->char_anim->ncurves > 8) {
                    *blendframes = curveflags[8] == 0 ? curves[8].data.constant : NuAnimCurve2CalcValEx(&curves[8], &atime, curveflags[8]);
                } else {
                    *blendframes = cutchar->blendframes;
                }
            }
        }
    } else {
        *is_visible = cutchar->flags & 1;
        if (animix != NULL) {
            *animix = cutchar->animix;
        }
        *mtx = cutchar->mtx;
        if (animrate != NULL) {
            *animrate = cutchar->animrate;
        }
        if (blendframes != NULL) {
            *blendframes = cutchar->blendframes;
        }
    }
}

/* The game's callbacks (set once at startup). */
// FUNCTION: BIONICLE 0x55fec0
void NuSetCutSceneCharacterRenderFn(NUCUTSCENECHARACTERRENDER *fn) {
    NuCutSceneCharacterRender = fn;
}

// FUNCTION: BIONICLE 0x55fed0
void NuSetCutSceneCharacterEvalFn(NUCUTSCENECHARACTEREVAL *fn) {
    NuCutSceneCharacterEval = fn;
}

// FUNCTION: BIONICLE 0x55fee0
void NuSetCutSceneFindCharactersFn(NUCUTSCENEFINDCHARACTERS *fn) {
    NuCutSceneFindCharacters = fn;
}

// FUNCTION: BIONICLE 0x55fef0
void NuSetCutSceneResetCharactersFn(NUCUTSCENERESETCHARACTERS *fn) {
    NuCutSceneResetCharactersFn = fn;
}

// FUNCTION: BIONICLE 0x55ff00
void NuSetCutSceneCharacterCreateDataFn(NUCUTSCENECHARACTERCREATEDATA *fn) {
    NuCutSceneCharacterCreateData = fn;
}

// FUNCTION: BIONICLE 0x55ff10
void NuSetCutSceneSFXFixUpFn(NUCUTSCENESFXFIXUP *fn) {
    NuCutSceneSFXFixUp = fn;
}

// FUNCTION: BIONICLE 0x55ff20
void NuSetCutSceneSFXUpdateFn(NUCUTSCENESFXUPDATE *fn) {
    NuCutSceneSFXUpdate = fn;
}

/* Finds each cutscene trigger in the scene's trigger system by name (ix -1 if missing). */
// FUNCTION: BIONICLE 0x55ff30
static void NuGCutTriggerSysFixUp(NUGCUTSCENE *cutscene, NUTRIGGERSYS *triggersys) {
    int i;
    int j;
    NUGCUTTRIGGERSYS *cuttriggersys;
    NUGCUTTRIGGER *cuttrigger;

    cuttriggersys = cutscene->triggersys;
    for (i = 0; i < cuttriggersys->ntriggers; i++) {
        cuttrigger = &cuttriggersys->triggers[i];
        for (j = 0; j < triggersys->ntriggers; j++) {
            cuttrigger->ix = -1;
            if (NuStrICmp(cuttrigger->triggername, triggersys->triggers[j].triggername) == 0) {
                cuttrigger->ix = j;
                break;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x55ffd0
static instNUGCUTTRIGGERSYS *instNuCGutTriggerSysCreate(NUGCUTSCENE *cutscene, struct instNUTRIGGERSYS_s *itriggersys, VARIPTR *buff) {
    int ncuttrigs;
    instNUGCUTTRIGGERSYS *icuttriggersys;

    ncuttrigs = cutscene->triggersys->ntriggers;
    buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
    icuttriggersys = (instNUGCUTTRIGGERSYS *)buff->intaddr;
    buff->intaddr += sizeof(instNUGCUTTRIGGERSYS);
    memset(icuttriggersys, 0, sizeof(instNUGCUTTRIGGERSYS));
    icuttriggersys->itriggersys = itriggersys;
    icuttriggersys->itriggers = buff->voidptr;
    buff->intaddr += ncuttrigs * sizeof(instNUGCUTTRIGGER);
    memset(icuttriggersys->itriggers, 0, ncuttrigs * sizeof(instNUGCUTTRIGGER));
    return icuttriggersys;
}

/* Moves *lastix to frame, forwards or backwards, and sets *newstate to the state there.
 * Returns whether the state changed. */
// FUNCTION: BIONICLE 0x560020
static int StateAnimEvaluate(NUSTATEANIM *stateanim, unsigned char *lastix, unsigned char *newstate, float frame) {
    int statechanged;

    /* The forward loop is entered through its own test and the backward search is its else
     * arm: the flag is known at each exit (the original returns a register holding 1, or the
     * zero from the entry). Written as one loop and a later test on the flag, the original's
     * registers move (57.8% against 69.4%). */
    statechanged = 0;
    if (*lastix < stateanim->nchanges && frame >= stateanim->frames[*lastix]) {
        while (*lastix < stateanim->nchanges && frame >= stateanim->frames[*lastix]) {
            *newstate = stateanim->states[*lastix];
            (*lastix)++;
            statechanged = 1;
        }
    } else if (*lastix != 0 && frame < stateanim->frames[*lastix - 1]) {
        do {
            (*lastix)--;
            if (*lastix != 0) {
                *newstate = stateanim->states[*lastix - 1];
            } else {
                *newstate = stateanim->states[0];
            }
            statechanged = 1;
        } while (*lastix != 0 && frame < stateanim->frames[*lastix - 1]);
    }
    return statechanged;
}

/* Inlined in some callers, called by others. */
// FUNCTION: BIONICLE 0x5600f0
static __inline NUSTATEANIM *StateAnimFixPtrs(NUSTATEANIM *sanim, int address_offset) {
    sanim = sanim != NULL ? (NUSTATEANIM *)((bh_intptr_t)sanim + address_offset) : NULL;
    if (sanim != NULL) {
        sanim->frames = sanim->frames != NULL ? (float *)((bh_intptr_t)sanim->frames + address_offset) : NULL;
        sanim->states = sanim->states != NULL ? (unsigned char *)((bh_intptr_t)sanim->states + address_offset) : NULL;
    }
    return sanim;
}

// FUNCTION: BIONICLE 0x560120
void NuGCutSceneDestroy(NUGCUTSCENE *cutscene) {
    if (cutscene->chars != NULL && NuCutSceneDestroyCharacters != NULL) {
        NuCutSceneDestroyCharacters(cutscene);
    }
}

/* Connects a loaded cutscene to its scene: rigids to specials, characters, locator types
 * and triggers. */
// FUNCTION: BIONICLE 0x560140
void NuGCutSceneFixUp(NUGCUTSCENE *cutscene, NUGSCN *scene, NUTRIGGERSYS *triggersys, int debris_page) {
    if (cutscene != NULL) {
        if (cutscene->version >= 2) {
            cutscene->gscene = scene;
            cutscene->nutriggersys = triggersys;
        }
        if (cutscene->rigids != NULL) {
            NuGCutRigidSysFixUp(cutscene, scene);
        }
        if (cutscene->chars != NULL && NuCutSceneFindCharacters != NULL) {
            NuCutSceneFindCharacters(cutscene);
        }
        if (cutscene->locators != NULL) {
            NuGCutLocatorSysFixUp(cutscene, debris_page);
        }
        if (cutscene->triggersys != NULL && triggersys != NULL) {
            NuGCutTriggerSysFixUp(cutscene, triggersys);
        }
    }
}

/* Points a new instance at its cutscene and creates the systems' instance data
 * (inline on PS2, where only its locals survive; name ours). */
// FUNCTION: BIONICLE 0x5601c0
static void instNuGCutSceneInit(instNUGCUTSCENE *icutscene, NUGCUTSCENE *cutscene, NUGSCN *gscene, struct instNUTRIGGERSYS_s *itriggersys, char *name, VARIPTR *buff) {
    if (cutscene != NULL) {
        icutscene->cutscene = cutscene;
        icutscene->Firstcutscene = cutscene;
        if (name != NULL) {
            sprintf(icutscene->name, name);
        }
        if (cutscene->cameras != NULL) {
            icutscene->icameras = instNuCGutCamSysCreate(cutscene->cameras, buff);
        }
        if (cutscene->rigids != NULL) {
            icutscene->irigids = instNuCGutRigidSysCreate(cutscene, gscene, buff);
        }
        if (cutscene->chars != NULL) {
            icutscene->ichars = instNuCGutCharSysCreate(cutscene, buff);
        }
        if (cutscene->locators != NULL) {
            icutscene->ilocators = NuCGutLocatorSysCreateInst(cutscene->locators, buff);
        }
        if (cutscene->triggersys != NULL && itriggersys != NULL) {
            icutscene->itriggersys = instNuCGutTriggerSysCreate(cutscene, itriggersys, buff);
        }
        instNuGCutSceneCalculateCentre(icutscene, NULL);
        icutscene->rate = 1.0f;
    }
}

/* Allocates an instance of cutscene from buff, on the background list until it has
 * loaded or straight on the active one. */
// FUNCTION: BIONICLE 0x5602d0
instNUGCUTSCENE *instNuGCutSceneCreate(NUGCUTSCENE *cutscene, NUGSCN *gscene, struct instNUTRIGGERSYS_s *itriggersys, char *name, VARIPTR *buff, int background_load) {
    instNUGCUTSCENE *icutscene;

    icutscene = NULL;
    if (cutscene != NULL) {
        buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
        icutscene = (instNUGCUTSCENE *)buff->intaddr;
        buff->intaddr += sizeof(instNUGCUTSCENE);
        if (icutscene == NULL) {
            return NULL;
        }
        memset(icutscene, 0, sizeof(instNUGCUTSCENE));
        icutscene->gscene = gscene;
        icutscene->triggersys = itriggersys;
        icutscene->chain_index = 0;
        icutscene->alpha = 1.0f;
        if (cutscene->version >= 2 && cutscene->is_streaming) {
            icutscene->streambuff[0].voidptr = cutscene->streambuff[0];
            icutscene->streambuff[1].voidptr = cutscene->streambuff[1];
            icutscene->load_buffer.voidptr = cutscene->streambuff[1];
            icutscene->doublebuff = 0;
            icutscene->chain_index = 0;
        }
        if (cutscene->version >= 2 && (cutscene->is_streaming || cutscene->preload)) {
            icutscene->is_streaming = 1;
        } else {
            icutscene->is_streaming = 0;
        }
        instNuGCutSceneInit(icutscene, cutscene, gscene, itriggersys, name, buff);
        NuThreadDisableThreadSwap();
        if (background_load) {
            icutscene->next = background_cutscene_instances;
            if (background_cutscene_instances != NULL) {
                background_cutscene_instances->prev = icutscene;
            }
            background_cutscene_instances = icutscene;
        } else {
            icutscene->next = active_cutscene_instances;
            if (active_cutscene_instances != NULL) {
                active_cutscene_instances->prev = icutscene;
            }
            active_cutscene_instances = icutscene;
        }
        icutscene->MemSize = (int)(buff->intaddr - (bh_uintptr_t)icutscene);
        NuThreadEnableThreadSwap();
    }
    return icutscene;
}

// FUNCTION: BIONICLE 0x560400
void instNuGCutSceneStop(instNUGCUTSCENE *icutscene) {
    icutscene->is_playing = 0;
    icutscene->is_paused = 0;
    icutscene->is_finished = 0;
    if (icutscene->inverted) {
        if (icutscene->ichars != NULL) {
            instNuGCutCharSysStop(icutscene, icutscene->cutscene->nframes - icutscene->eval_frame);
        }
    } else if (icutscene->ichars != NULL) {
        instNuGCutCharSysStop(icutscene, icutscene->eval_frame);
    }
    instNuGCutSceneResetCamLock(icutscene);
}

static __inline void instNuGCutLocatorSysStart(instNUGCUTLOCATORSYS *ilocatorsys, NUGCUTLOCATORSYS *locatorsys) {
    unsigned int i;
    instNUGCUTLOCATOR *ilocator;

    for (i = 0; i < locatorsys->nlocators; i++) {
        ilocator = &ilocatorsys->ilocators[i];
        ilocator->timer = 0.0f;
    }
}

static __inline void instNuGCutTriggerSysStart(instNUGCUTSCENE *icutscene) {
    int i;
    instNUGCUTTRIGGERSYS *icuttrigsys;
    NUGCUTTRIGGERSYS *cuttrigsys;
    instNUGCUTTRIGGER *icuttrig;

    icuttrigsys = icutscene->itriggersys;
    cuttrigsys = icutscene->cutscene->triggersys;
    for (i = 0; i < cuttrigsys->ntriggers; i++) {
        icuttrig = &icuttrigsys->itriggers[i];
        icuttrig->next_ix = 0;
    }
}

/* Starts the instance from its first frame, forwards. */
// FUNCTION: BIONICLE 0x560450
void instNuGCutSceneStart(instNUGCUTSCENE *icutscene) {
    icutscene->cframe = 1.0f;
    icutscene->eval_frame = 1.0f;
    icutscene->played_first_frame = 0;
    icutscene->is_finished = 0;
    icutscene->is_playing = 1;
    icutscene->camera_change = 0;
    if (icutscene->rate < 0.0f) {
        icutscene->rate = -icutscene->rate;
    }
    if (icutscene->icameras != NULL) {
        instNuGCutCamSysStart(icutscene->icameras, icutscene->cutscene->cameras);
    }
    if (icutscene->irigids != NULL) {
        instNuGCutRigidSysStart(icutscene->irigids, icutscene->cutscene->rigids);
    }
    if (icutscene->ilocators != NULL) {
        instNuGCutLocatorSysStart(icutscene->ilocators, icutscene->cutscene->locators);
    }
    if (icutscene->itriggersys != NULL) {
        instNuGCutTriggerSysStart(icutscene);
    }
    if (icutscene->SoundStreamId != 0 && icutscene->chain_index == 0) {
        icutscene->waitsoundstream = 1;
        icutscene->waitsoundtimer = 10;
    }
}

/* Points the load buffer at the stream buffer not in use and flips doublebuff, unless a
 * load is already in progress or pending. Returns whether it did (inline on PC and PS2;
 * name as saga's). */
static __forceinline int instNuGCutSceneSwapBuffers(instNUGCUTSCENE *icutscene) {
    if (icutscene->load_in_progress) {
        return 0;
    }
    if (icutscene->load_buffer.voidptr != NULL) {
        return 0;
    }
    if (icutscene->doublebuff) {
        icutscene->doublebuff = 0;
        icutscene->load_buffer = icutscene->streambuff[1];
    } else {
        icutscene->doublebuff = 1;
        icutscene->load_buffer = icutscene->streambuff[0];
    }
    return 1;
}

/* Skips a streamed cutscene: jumps to its last chunk if that is next, or asks for the
 * last chunk to be loaded. */
// FUNCTION: BIONICLE 0x5606a0
static void quitStreamingCutscene(instNUGCUTSCENE *icutscene, float _FRAMETIME) {
    if (icutscene->chain_index == icutscene->Firstcutscene->nchunks) {
        icutscene->cframe = icutscene->cutscene->nframes - 1.0f;
    }
    icutscene->cframe -= _FRAMETIME * icutscene->rate;
    if (cutscene_load_instance != NULL) {
        return;
    }
    if (icutscene->chain_index == icutscene->Firstcutscene->nchunks - 1) {
        instNuGCutSceneSwapBuffers(icutscene);
        if (NumCommonStreamingBuffers < 2) {
            copyAnims(icutscene->cutscene, icutscene->streambuff[icutscene->doublebuff & 1].voidptr);
        } else {
            NewCopyAnims(icutscene);
        }
        icutscene->chain_index = icutscene->cutscene->nchunks;
        instNuGCutSceneStart(icutscene);
        icutscene->cframe = icutscene->cutscene->nframes - 1.0f;
    } else {
        icutscene->chain_index = icutscene->cutscene->nchunks - 1;
        if (icutscene->doublebuff) {
            icutscene->load_buffer = icutscene->streambuff[0];
        } else {
            icutscene->load_buffer = icutscene->streambuff[1];
        }
        cutscene_load_instance = icutscene;
    }
}

/* Plays forwards, or backwards from the end: reverses a playing instance's direction,
 * replays a finished one backwards or starts a stopped one forwards. */
// FUNCTION: BIONICLE 0x560570
void instNuGCutScenePlay(instNUGCUTSCENE *icutscene, int forward) {
    if (icutscene->is_playing) {
        if (forward) {
            if (icutscene->rate < 0.0f) {
                icutscene->rate = -icutscene->rate;
            }
        } else if (icutscene->rate > 0.0f) {
            icutscene->rate = -icutscene->rate;
        }
    } else if (icutscene->is_finished) {
        if (!forward) {
            icutscene->is_finished = 0;
            icutscene->is_playing = 1;
            icutscene->cframe = icutscene->cutscene->nframes - 1.0f;
            if (icutscene->rate > 0.0f) {
                icutscene->rate = -icutscene->rate;
            }
        }
    } else if (forward) {
        if (icutscene->rate < 0.0f) {
            icutscene->rate = -icutscene->rate;
        }
        instNuGCutSceneStart(icutscene);
    }
}

// FUNCTION: BIONICLE 0x560630
void instNuGCutSceneSetPos(instNUGCUTSCENE *icutscene, NUVEC *p) {
    icutscene->has_mtx = 1;
    NuMtxSetTranslation(&icutscene->mtx, p);
    instNuGCutSceneCalculateCentre(icutscene, &icutscene->mtx);
}

// FUNCTION: BIONICLE 0x560660
void instNuGCutSceneSetMtx(instNUGCUTSCENE *icutscene, NUMTX *mtx) {
    icutscene->has_mtx = 1;
    icutscene->mtx = *mtx;
    instNuGCutSceneCalculateCentre(icutscene, &icutscene->mtx);
}

/* Turns the camera system's file offsets into pointers, with its animations. */
// FUNCTION: BIONICLE 0x5607f0
static void NuGCutCamsSysFixPtrs(NUGCUTSCENE *cutscene, int address_offset, int anim_address_offset, int RelocateFlag) {
    NUGCUTCAMSYS *camsys;

    if (cutscene->cameras != NULL) {
        cutscene->cameras = (NUGCUTCAMSYS *)((bh_intptr_t)cutscene->cameras + address_offset);
        camsys = cutscene->cameras;
        camsys->cutcams = camsys->cutcams != NULL ? (NUGCUTCAM *)((bh_intptr_t)camsys->cutcams + address_offset) : NULL;
        if (anim_address_offset != 0) {
            if ((cutscene->version & 0xff) >= 5) {
                if (camsys->camanim2 != NULL) {
                    camsys->camanim2 = NuAnimData2FixPtrs(camsys->camanim2, anim_address_offset, RelocateFlag);
                }
                camsys->camfocuschanges = StateAnimFixPtrs(camsys->camfocuschanges, anim_address_offset);
            }
            if (camsys->camanim != NULL) {
                camsys->camanim = NuAnimData2FixPtrs(camsys->camanim, anim_address_offset, RelocateFlag);
            }
            camsys->camchanges = StateAnimFixPtrs(camsys->camchanges, anim_address_offset);
        }
    }
}

/* Turns the rigid system's file offsets into pointers, with the animations and names. */
// FUNCTION: BIONICLE 0x561300
static void NuGCutRigidSysFixPtrs(NUGCUTSCENE *cutscene, int address_offset, int anim_address_offset, int RelocateFlag) {
    NUGCUTRIGIDSYS *rigidsys;
    NUGCUTRIGID *rigid;
    int i;

    if (cutscene->rigids != NULL) {
        cutscene->rigids = (NUGCUTRIGIDSYS *)((bh_intptr_t)cutscene->rigids + address_offset);
        rigidsys = cutscene->rigids;
        rigidsys->rigids = rigidsys->rigids != NULL ? (NUGCUTRIGID *)((bh_intptr_t)rigidsys->rigids + address_offset) : NULL;
        if (rigidsys->rigids != NULL) {
            for (i = 0; i < rigidsys->nrigids; i++) {
                rigid = &rigidsys->rigids[i];
                if (rigid->name != NULL) {
                    if (RelocateFlag == 0) {
                        rigid->name = cutscene->name_table + (int)(bh_intptr_t)rigid->name - 1;
                    } else {
                        rigid->name += address_offset;
                    }
                }
                if (anim_address_offset != 0) {
                    if (rigid->anim != NULL) {
                        rigid->anim = NuAnimData2FixPtrs(rigid->anim, anim_address_offset, RelocateFlag);
                    }
                    rigid->visibiltyanim = StateAnimFixPtrs(rigid->visibiltyanim, anim_address_offset);
                }
            }
        }
    }
}

/* Shows or hides each sourced, non-instanced rigid by its visibility animation and puts
 * it on its matrix at current_frame. */
// FUNCTION: BIONICLE 0x5613f0
static void instNuGCutRigidSysEnd(instNUGCUTSCENE *icutscene, float current_frame) {
    NUGCUTSCENE *cutscene;
    NUGCUTRIGIDSYS *rigidsys;
    instNUGCUTRIGIDSYS *irigidsys;
    NUGCUTRIGID *rigid;
    instNUGCUTRIGID *irigid;
    int i;
    NUMTX mtx;
    unsigned char newvisibilitystate;

    cutscene = icutscene->cutscene;
    rigidsys = cutscene->rigids;
    irigidsys = icutscene->irigids;
    for (i = 0; i < rigidsys->nrigids; i++) {
        rigid = &rigidsys->rigids[i];
        irigid = &irigidsys->irigids[i];
        if ((rigid->flags & CUTRIGID_IS_SOURCED) && !(rigid->flags & CUTRIGID_IS_INSTANCE)) {
            if (rigid->visibiltyanim != NULL &&
                StateAnimEvaluate(rigid->visibiltyanim, (unsigned char *)&irigid->visibleframeix, &newvisibilitystate, current_frame)) {
                if (newvisibilitystate) {
                    NuSpecialSetVisibility(&irigid->special, 1);
                } else {
                    NuSpecialSetVisibility(&irigid->special, 0);
                }
            }
            if (NuSpecialGetVisibilityFn(&irigid->special)) {
                NuGCutRigidCalcMtx(rigid, current_frame, &mtx);
                if (icutscene->has_mtx) {
                    NuMtxMul(&mtx, &mtx, &icutscene->mtx);
                }
                NuSpecialSetDrawMtx(&irigid->special, &mtx);
            }
        }
    }
}

/* Turns the trigger system's file offsets into pointers. */
// FUNCTION: BIONICLE 0x561500
static void NuGCutTriggerSysFixPtrs(NUGCUTSCENE *cutscene, int address_offset, int RelocateFlag) {
    NUGCUTTRIGGERSYS *triggersys;
    NUGCUTTRIGGER *trigger;
    int i;

    if (cutscene->triggersys != NULL) {
        cutscene->triggersys = (NUGCUTTRIGGERSYS *)((bh_intptr_t)cutscene->triggersys + address_offset);
        triggersys = cutscene->triggersys;
        triggersys->triggers = triggersys->triggers != NULL ? (NUGCUTTRIGGER *)((bh_intptr_t)triggersys->triggers + address_offset) : NULL;
        if (triggersys->triggers != NULL) {
            for (i = 0; i < triggersys->ntriggers; i++) {
                trigger = &triggersys->triggers[i];
                trigger->triggername = trigger->triggername != NULL ? trigger->triggername + address_offset : NULL;
                trigger->enableflag1anim = StateAnimFixPtrs(trigger->enableflag1anim, address_offset);
            }
        }
    }
}

/* Sets each scene trigger's enable flag from its cutscene trigger's animation. */
// FUNCTION: BIONICLE 0x561590
static void instNuGCutTriggerSysUpdate(instNUGCUTSCENE *icutscene, float current_frame) {
    int i;
    instNUGCUTTRIGGERSYS *icuttrigsys;
    NUGCUTTRIGGERSYS *cuttrigsys;
    NUGCUTTRIGGER *cuttrig;
    unsigned char value;

    cuttrigsys = icutscene->cutscene->triggersys;
    icuttrigsys = icutscene->itriggersys;
    for (i = 0; i < cuttrigsys->ntriggers; i++) {
        cuttrig = &cuttrigsys->triggers[i];
        if (cuttrig->enableflag1anim != NULL &&
            StateAnimEvaluate(cuttrig->enableflag1anim, (unsigned char *)&icuttrigsys->itriggers[i].next_ix, &value, current_frame)) {
            if (value) {
                icuttrigsys->itriggersys->itriggers[cuttrig->ix].enableflags |= 1;
            } else {
                icuttrigsys->itriggersys->itriggers[cuttrig->ix].enableflags &= ~1;
            }
        }
    }
}

// FUNCTION: BIONICLE 0x561620
static void instNuGCutTriggerSysReset(instNUGCUTSCENE *icutscene) {
    int i;
    instNUGCUTTRIGGERSYS *icuttrigsys;
    NUGCUTTRIGGERSYS *cuttrigsys;
    NUGCUTTRIGGER *cuttrig;
    instNUGCUTTRIGGER *icuttrig;
    unsigned char value;

    icuttrigsys = icutscene->itriggersys;
    cuttrigsys = icutscene->cutscene->triggersys;
    for (i = 0; i < cuttrigsys->ntriggers; i++) {
        cuttrig = &cuttrigsys->triggers[i];
        icuttrig = &icuttrigsys->itriggers[i];
        icuttrig->next_ix = 0;
        if (StateAnimEvaluate(cuttrig->enableflag1anim, (unsigned char *)&icuttrig->next_ix, &value, 1.0f)) {
            if (value) {
                icuttrigsys->itriggersys->itriggers[cuttrig->ix].enableflags |= 1;
            } else {
                icuttrigsys->itriggersys->itriggers[cuttrig->ix].enableflags &= ~1;
            }
        }
    }
}

/* Turns a loaded cutscene's file offsets into pointers (inline on PS2; name ours). */
// FUNCTION: BIONICLE 0x5616b0
static void NuGCutSceneFixPtrs(NUGCUTSCENE *cutscene, int anim_address_offset, int RelocateFlag) {
    cutscene->name_table = cutscene->name_table != NULL ? cutscene->address_offset + cutscene->name_table : NULL;
    if (cutscene->cameras != NULL) {
        NuGCutCamsSysFixPtrs(cutscene, cutscene->address_offset, anim_address_offset, RelocateFlag);
    }
    if (cutscene->locators != NULL) {
        NuGCutLocatorSysFixPtrs(cutscene, cutscene->address_offset, anim_address_offset, RelocateFlag);
    }
    if (cutscene->rigids != NULL) {
        NuGCutRigidSysFixPtrs(cutscene, cutscene->address_offset, anim_address_offset, RelocateFlag);
    }
    if (cutscene->chars != NULL) {
        NuGCutCharSysFixPtrs(cutscene, cutscene->address_offset, anim_address_offset, RelocateFlag);
    }
    if (cutscene->triggersys != NULL) {
        NuGCutTriggerSysFixPtrs(cutscene, cutscene->address_offset, RelocateFlag);
    }
    cutscene->bbox = cutscene->bbox != NULL ? (NUGCUTBBOX *)(cutscene->address_offset + (bh_intptr_t)cutscene->bbox) : NULL;
}

/* Puts the cutscene camera on the current camera at current_frame: switches cameras and
 * focus points by their state animations, aims at targets (blending in and out), and
 * reads the depth of field from the second camera animation. */
// FUNCTION: BIONICLE 0x5608a0
static void instNuGCutCamSysUpdate(instNUGCUTSCENE *icutscene, float current_frame) {
    instNUGCUTCAMSYS *icamsys;
    NUGCUTCAMSYS *camsys;
    NUANIMTIME atime;
    NUGCUTCAM *cutcam;
    instNUGCUTCAM *icutcam;
    NUGCUTCAMTGT *cutcamtgt;
    NUMTX aim_mtx;
    float lerp_factor;
    float nframes;
    NUQUAT q_from;
    NUQUAT q_to;
    NUQUAT q_result;
    int lerp_out;
    NUVEC campos;
    unsigned char camchange;
    unsigned char focusid;
    float *Results;
    int locatornum;
    NUGCUTLOCATOR *locator;
    NUMTX tmtx;
    float f;

    camsys = icutscene->cutscene->cameras;
    icamsys = icutscene->icameras;
    cutscenecam_focalLength = 0.0f;
    cutscenecam_focusDistance = 0.0f;
    cutscenecam_fstop = 0.0f;
    cutscenecam_usefocusloc = 0;
    if ((icutscene->cutscene->version & 0xff) >= 5 && camsys->camfocuschanges != NULL &&
        StateAnimEvaluate(camsys->camfocuschanges, &icamsys->next_focusswitch, &focusid, current_frame)) {
        if (focusid != 0xff) {
            icamsys->current_focusid = (char)icutscene->cutscene->FocusRemapTable[focusid];
        } else {
            icamsys->current_focusid = -1;
        }
    }
    if (camsys->camchanges != NULL) {
        if (StateAnimEvaluate(camsys->camchanges, &icamsys->next_switch, &camchange, current_frame)) {
            icamsys->current_camera = camchange;
            icutscene->camera_change = 1;
            cutscenecamchange = 1;
        }
        if (icamsys->next_switch < camsys->camchanges->nchanges &&
            camsys->camchanges->frames[icamsys->next_switch] - current_frame < 1.0f &&
            camsys->camchanges->states[icamsys->next_switch] != icamsys->current_camera) {
            icutscene->eval_frame = f = camsys->camchanges->frames[icamsys->next_switch] - 1.0f;
            if (icutscene->inverted) {
                icutscene->eval_frame = icutscene->cutscene->nframes - f;
            }
            if (icutscene->eval_frame < 1.0f) {
                icutscene->eval_frame = 1.0f;
            }
        }
    }
    while (icamsys->next_tgt_ix < icamsys->ntgts && current_frame >= icamsys->tgts[icamsys->next_tgt_ix].frame) {
        cutcamtgt = &icamsys->tgts[icamsys->next_tgt_ix];
        icutcam = &icamsys->icutcams[camsys->remap_table[cutcamtgt->camid]];
        icutcam->flags |= 2;
        icutcam->tgt_ix = icamsys->next_tgt_ix;
        icamsys->next_tgt_ix++;
    }
    while (icamsys->next_tgt_ix > 0 && current_frame < icamsys->tgts[icamsys->next_tgt_ix - 1].frame) {
        icamsys->next_tgt_ix--;
        cutcamtgt = &icamsys->tgts[icamsys->next_tgt_ix];
        icutcam = &icamsys->icutcams[camsys->remap_table[cutcamtgt->camid]];
        icutcam->flags |= 2;
        icutcam->tgt_ix = icamsys->next_tgt_ix;
    }
    if (icamsys->current_camera >= 0) {
        CutSceneCameraCTRL = 1;
        CameraDOFHack = 2;
    } else {
        CutSceneCameraCTRL = 0;
    }
    if (icamsys->current_camera >= 0) {
        cutcam = &camsys->cutcams[icamsys->current_camera];
        icutcam = &icamsys->icutcams[icamsys->current_camera];
        if ((cutcam->flags & 1) && cutcam->anim_ix < NuAnimNumNodes(camsys->camanim)) {
            if ((icutscene->cutscene->version & 0xff) >= 5 && camsys->camanim2 != NULL &&
                *(int *)camsys->camanim2 >= 0x414e4934 && *(int *)camsys->camanim2 <= 0x414e4935) {
                Results = NuAnimCurveExtractAllNodeCurves_3((ANI3_ANIMHEADER *)camsys->camanim2, cutcam->anim_ix, icutscene->eval_frame, NULL);
                cutscenecam_fstop = Results[2];
                cutscenecam_focalLength = Results[0] * 1.3f;
                if (cutcam->CamAnimFlags & 2) {
                    cutscenecam_focusDistance = Results[1];
                } else if (camsys->camfocuschanges != NULL) {
                    locatornum = icamsys->current_focusid;
                    if (locatornum >= 0) {
                        locator = &icutscene->cutscene->locators->locators[locatornum];
                        if (locator->anim != NULL) {
                            NuGCutLocatorCalcMtx(locator, current_frame, &tmtx, NULL);
                            if (locator->flags & LOCATOR_GOT_PIVOT) {
                                NuMtxPreTranslate(&tmtx, &locator->pivot);
                            }
                            if (icutscene->has_mtx) {
                                NuMtxMul(&tmtx, &tmtx, &icutscene->mtx);
                            }
                            NuMtxGetTranslation(&tmtx, &cutscenecam_focusloc);
                            cutscenecam_usefocusloc = 1;
                        }
                    }
                }
            }
            if (*(int *)camsys->camanim >= 0x414e4934 && *(int *)camsys->camanim <= 0x414e4935) {
                NuAnimCurve2SetApplyToMatrix_3((ANI3_ANIMHEADER *)camsys->camanim, cutcam->anim_ix, icutscene->eval_frame, &cutscenecammtx);
            } else {
                NuAnimData2CalcTime(camsys->camanim, icutscene->eval_frame, &atime);
                NuAnimCurve2SetApplyToMatrix(&camsys->camanim->curves[camsys->camanim->ncurves * cutcam->anim_ix],
                                             &camsys->camanim->curveflags[camsys->camanim->ncurves * cutcam->anim_ix],
                                             camsys->camanim->curvesetflags[cutcam->anim_ix], &atime, &cutscenecammtx);
            }
        } else {
            cutscenecammtx = cutcam->mtx;
        }
        if (icutscene->has_mtx) {
            NuMtxMul(&cutscenecammtx, &cutscenecammtx, &icutscene->mtx);
        }
        set_cutscenecammtx = 1;
        if (icutcam->flags & 2) {
            cutcamtgt = &icamsys->tgts[icutcam->tgt_ix];
            nframes = GCutFabs(cutcamtgt->nframes);
            if (NuFsign(cutcamtgt->nframes) < 0.0f) {
                lerp_out = 1;
                if (cutcamtgt->frame + nframes <= current_frame) {
                    icutcam->flags &= ~2;
                    return;
                }
            } else {
                lerp_out = 0;
            }
            campos = *(NUVEC *)&cutscenecammtx._30;
            aim_mtx = cutscenecammtx;
            NuMtxLookAtZ(&aim_mtx, cutcamtgt->tgt);
            if (nframes > 0.01f) {
                lerp_factor = (current_frame - cutcamtgt->frame) / nframes;
                if (lerp_factor > 1.0f) {
                    lerp_out = 1;
                } else if (lerp_factor < 0.0f) {
                    lerp_out = 0;
                }
            } else {
                lerp_factor = 1.0f;
            }
            if (lerp_out) {
                lerp_factor = 1.0f - lerp_factor;
            }
            NuMtxToQuat(&aim_mtx, &q_to);
            NuMtxToQuat(&cutscenecammtx, &q_from);
            NuQuatSlerp(&q_result, &q_from, &q_to, lerp_factor);
            NuQuatToMtx(&q_result, &cutscenecammtx);
            *(NUVEC *)&cutscenecammtx._30 = campos;
        }
    }
}

/* Points a lookat locator's character's eyes at the locator and blinks it: the eye
 * materials' UV offsets follow the locator's direction in head space, and the blink
 * material steps through its texture animation. */
// FUNCTION: BIONICLE 0x560e60
static void instNuGCutLookAtLocatorUpdate(NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, instNUGCUTSCENE *icutscene) {
    float *CurveResults;
    int is_visible;
    NUMTL *mtl;
    NUVEC4 EyeDir;
    NUVEC4 Result;
    NUVEC4 NodeLoc;
    NUMTX HeadMat;
    NUMTX InvHeadMat;
    NUMTX OMtx;
    NUMTX tmtx[256];
    int MinBlinkFrame;
    float Targetushift;
    float Targetvshift;
    int BlinkState;
    int iBlinkFrame;
    float MVShift;
    instNUGCUTLOOKAT *iLookAt;
    NUHGOBJ *hgobj;
    NUMTX CharMtx;
    NUGCUTCHAR *cutchar;
    instNUGCUTCHAR *icutchar;
    int is_visible2;
    int layerbits;
    unsigned int animix;
    float animrate;
    float blendframes;
    float startframe;

    MinBlinkFrame = 0;
    Targetushift = 0.0f;
    Targetvshift = 0.0f;
    if (*(int *)locator->anim >= 0x414e4934 && *(int *)locator->anim <= 0x414e4935) {
        iLookAt = ilocator->data;
        instGetLookAtLocatorInfo(icutscene, iLookAt);
        if (iLookAt->CharInstNum != 0) {
            hgobj = iLookAt->hgobj;
            if (hgobj != NULL) {
                CurveResults = NuGCutLocatorCalcMtx(locator, current_frame, &tmtx[0], NULL);
                if (locator->flags & LOCATOR_GOT_PIVOT) {
                    NuMtxPreTranslate(&tmtx[0], &locator->pivot);
                }
                if (wm != NULL) {
                    NuMtxMul(&tmtx[0], &tmtx[0], wm);
                }
                NodeLoc.x = tmtx[0]._30;
                NodeLoc.y = tmtx[0]._31;
                NodeLoc.z = tmtx[0]._32;
                is_visible = GCUT_ROUND(CurveResults[3]);
                BlinkState = GCUT_ROUND(CurveResults[4]);
                if (iLookAt->LEyeMtlNum != 0) {
                    if (is_visible) {
                        cutchar = &icutscene->cutscene->chars->chars[iLookAt->CharInstNum - 1];
                        icutchar = &icutscene->ichars->ichars[iLookAt->CharInstNum - 1];
                        NuGCutCharAnimProcess(cutchar, icutchar->frame1, &CharMtx, &is_visible2, &animix, &animrate, &blendframes, &startframe, &layerbits);
                        if (!is_visible2) {
                            return;
                        }
                        NuHGobjEvalAnim2(hgobj, cutchar->joint_anim, icutchar->frame1, 0, NULL, tmtx);
                        EvaluateJointOrientationMtx(hgobj, iLookAt->HeadJointNum - 1, &OMtx);
                        NuMtxMulVU0(&HeadMat, &OMtx, &tmtx[iLookAt->HeadJointNum - 1]);
                        NuMtxMulVU0(&HeadMat, &HeadMat, &CharMtx);
                        EyeDir.x = HeadMat._30 - NodeLoc.x;
                        EyeDir.y = HeadMat._31 - NodeLoc.y;
                        EyeDir.z = HeadMat._32 - NodeLoc.z;
                        EyeDir.w = 0.0f;
                        NuMtxTranspose(&InvHeadMat, &HeadMat);
                        NuVec4MtxRotateVU0(&Result, &EyeDir, &InvHeadMat);
                        NuVecNorm((NUVEC *)&Result, (NUVEC *)&Result);
                        if (Result.z > 0.1f) {
                            Targetushift = Result.x * 0.5f;
                            Targetvshift = Result.y * 0.5f;
                        } else {
                            Targetushift = 0.0f;
                            Targetvshift = 0.0f;
                        }
                    }
                    mtl = hgobj->mtls[iLookAt->LEyeMtlNum - 1];
                    if (Targetushift > 0.24f) {
                        Targetushift = 0.24f;
                    }
                    if (Targetushift < -0.24f) {
                        Targetushift = -0.24f;
                    }
                    MVShift = (NU_COS_LUT((int)(GCutFabs(Targetushift) * 34133.336f)) - 0.7f) * 0.6f;
                    if (Targetvshift > MVShift) {
                        Targetvshift = MVShift;
                    }
                    MVShift = -MVShift;
                    if (Targetvshift < MVShift) {
                        Targetvshift = MVShift;
                    }
                    Targetvshift = -Targetvshift;
                    mtl->du += (Targetushift - mtl->du) * 0.125f;
                    mtl->dv += (Targetvshift - mtl->dv) * 0.125f;
                    if (mtl->dv < -0.15f) {
                        MinBlinkFrame = 1;
                    }
                }
                if (iLookAt->BlinkAnimIndx != 0) {
                    if (BlinkState) {
                        iLookAt->BlinkFrame += icutscene->FrameTime * 30.0f;
                        if (iLookAt->BlinkFrame > 3.0f) {
                            iLookAt->BlinkFrame = 3.0f;
                        }
                    } else {
                        iLookAt->BlinkFrame -= icutscene->FrameTime * 10.0f;
                        if (iLookAt->BlinkFrame < 0.0f) {
                            iLookAt->BlinkFrame = 0.0f;
                        }
                    }
                    iBlinkFrame = (int)(iLookAt->BlinkFrame + 0.5f);
                    if (iBlinkFrame < MinBlinkFrame) {
                        iBlinkFrame = MinBlinkFrame;
                    }
                    mtl = hgobj->mtls[iLookAt->BlinkMtlNum - 1];
                    if (iBlinkFrame < hgobj->texanims[iLookAt->BlinkAnimIndx - 1].numtids) {
                        mtl->tid = hgobj->texanims[iLookAt->BlinkAnimIndx - 1].tids[iBlinkFrame];
                        NuMtlUpdate(mtl);
                    }
                }
            }
        }
    }
}

/* Updates a locator by its type: debris, the game's callbacks, sound or lookat. */
// FUNCTION: BIONICLE 0x561d70
void instNuGCutLocatorUpdate(instNUGCUTSCENE *icutscene, NUGCUTLOCATORSYS *locatorsys, instNUGCUTLOCATOR *ilocator, NUGCUTLOCATOR *locator, float current_frame, NUMTX *wm, int paused) {
    NUGCUTLOCATORTYPE *loctype;

    loctype = &locatorsys->locator_types[locator->locator_type];
    if (loctype->flags & CUTLOCATOR_DEBRIS) {
        if (!paused) {
            instNuGCutDebrisLocatorUpdate(locatorsys, ilocator, locator, current_frame, wm);
        }
    } else if (loctype->flags & CUTLOCATOR_FN) {
        if (locatorfns[loctype->ix].updatefn != NULL && loctype->ix != 0xffff) {
            locatorfns[loctype->ix].updatefn(icutscene, locatorsys, ilocator, locator, current_frame, wm, paused);
        }
    } else if (loctype->flags & CUTLOCATOR_SOUNDFX) {
        if (NuCutSceneSFXUpdate != NULL && icutscene->rate != 0.0f) {
            NuCutSceneSFXUpdate(locatorsys, ilocator, locator, current_frame, wm, paused);
        }
    } else if (loctype->flags & CUTLOCATOR_LOOKAT) {
        if (!paused) {
            instNuGCutLookAtLocatorUpdate(locatorsys, ilocator, locator, current_frame, wm, icutscene);
        }
    }
}

/* Moves the sourced, non-instanced rigids (scene specials) to their matrices at
 * current_frame and updates the locators they carry. */
// FUNCTION: BIONICLE 0x561e80
static void instNuGCutRigidSysUpdate(instNUGCUTSCENE *icutscene, float current_frame, int paused) {
    NUGCUTRIGID *rigid;
    instNUGCUTRIGID *irigid;
    int i;
    int j;
    NUMTX mtx;
    NUGCUTSCENE *cutscene;
    NUGCUTRIGIDSYS *rigidsys;
    instNUGCUTRIGIDSYS *irigidsys;
    unsigned char newvisibilitystate;
    NUGCUTLOCATORSYS *locatorsys;
    instNUGCUTLOCATORSYS *ilocatorsys;
    int locix;

    cutscene = icutscene->cutscene;
    rigidsys = cutscene->rigids;
    irigidsys = icutscene->irigids;
    for (i = 0; i < rigidsys->nrigids; i++) {
        rigid = &rigidsys->rigids[i];
        irigid = &irigidsys->irigids[i];
        if (!(rigid->flags & CUTRIGID_IS_INSTANCE) && (rigid->flags & CUTRIGID_IS_SOURCED)) {
            if (rigid->visibiltyanim != NULL &&
                StateAnimEvaluate(rigid->visibiltyanim, (unsigned char *)&irigid->visibleframeix, &newvisibilitystate, current_frame)) {
                if (newvisibilitystate) {
                    NuSpecialSetVisibility(&irigid->special, 1);
                } else {
                    NuSpecialSetVisibility(&irigid->special, 0);
                }
            }
            if (NuSpecialGetVisibilityFn(&irigid->special)) {
                NuGCutRigidCalcMtx(rigid, current_frame, &mtx);
                if (icutscene->has_mtx) {
                    NuMtxMul(&mtx, &mtx, &icutscene->mtx);
                }
                NuSpecialSetDrawMtx(&irigid->special, &mtx);
                if (NuSpecialGetVisibilityFn(&irigid->special) && rigid->first_locator != 0xff) {
                    locatorsys = cutscene->locators;
                    ilocatorsys = icutscene->ilocators;
                    for (j = 0; j < rigid->nlocators; j++) {
                        locix = rigid->first_locator + j;
                        instNuGCutLocatorUpdate(icutscene, locatorsys, &ilocatorsys->ilocators[locix], &locatorsys->locators[locix], current_frame, &mtx, paused);
                    }
                }
            }
        }
    }
}

/* Draws the instanced rigids that are visible at current_frame and updates the locators
 * they carry. */
// FUNCTION: BIONICLE 0x562010
static void instNuGCutRigidSysRender(instNUGCUTSCENE *icutscene, float current_frame, int paused) {
    NUGCUTRIGID *rigid;
    instNUGCUTRIGID *irigid;
    int i;
    int j;
    NUMTX mtx;
    NUGCUTSCENE *cutscene;
    NUGCUTRIGIDSYS *rigidsys;
    instNUGCUTRIGIDSYS *irigidsys;
    unsigned char newvisibilitystate;
    NUGCUTLOCATORSYS *locatorsys;
    instNUGCUTLOCATORSYS *ilocatorsys;
    int locix;

    cutscene = icutscene->cutscene;
    rigidsys = cutscene->rigids;
    irigidsys = icutscene->irigids;
    for (i = 0; i < rigidsys->nrigids; i++) {
        rigid = &rigidsys->rigids[i];
        irigid = &irigidsys->irigids[i];
        if ((rigid->flags & CUTRIGID_IS_INSTANCE) && (rigid->flags & CUTRIGID_IS_SOURCED)) {
            if (rigid->visibiltyanim != NULL &&
                StateAnimEvaluate(rigid->visibiltyanim, (unsigned char *)&irigid->visibleframeix, &newvisibilitystate, current_frame)) {
                irigid->visible = newvisibilitystate != 0;
            }
            if (irigid->visible) {
                NuGCutRigidCalcMtx(rigid, current_frame, &mtx);
                if (icutscene->has_mtx) {
                    NuMtxMul(&mtx, &mtx, &icutscene->mtx);
                }
                if (icutscene->alpha == 1.0f) {
                    NuSpecialDrawAt(&irigid->special, &mtx);
                } else {
                    NuSpecialDrawAtAlpha(&irigid->special, &mtx, icutscene->alpha);
                }
                if (NuCutSceneRigidPostRender != NULL && (rigid->flags & (CUTRIGID_SHADOW | CUTRIGID_REFLECTION))) {
                    NuCutSceneRigidPostRender(rigid, irigid, &mtx);
                }
                if (NuCutSceneRigidCollisionCheck != NULL) {
                    NuCutSceneRigidCollisionCheck(rigid, &mtx);
                }
                if (rigid->first_locator != 0xff) {
                    locatorsys = cutscene->locators;
                    ilocatorsys = icutscene->ilocators;
                    for (j = 0; j < rigid->nlocators; j++) {
                        locix = rigid->first_locator + j;
                        instNuGCutLocatorUpdate(icutscene, locatorsys, &ilocatorsys->ilocators[locix], &locatorsys->locators[locix], current_frame, &mtx, paused);
                    }
                }
            }
        }
    }
}

#ifdef __clang__
/* NuGCutSceneFixPtrs with the cutscene's version 2 animations (its characters' face animations; the others are
 * 'ANI4') converted into buff, after skip bytes from it (the file, when it was loaded there), and checked against
 * the file (nuanim.c's NuAnimData2Convert, docs/64bit.md 5); returns the bytes they took. A streamed cutscene keeps
 * its stream buffers there, so its go to the heap (no shipped cutscene streams). */
static int GCutSceneFixPtrsIn(NUGCUTSCENE *cutscene, int anim_address_offset, VARIPTR *buff, VARIPTR *endbuff, int skip,
                              char *fname, int streams) {
    VARIPTR conv;

    conv.intaddr = buff->intaddr + skip;
    NuAnimData2ConvertBegin(streams ? NULL : &conv, endbuff, cutscene, cutscene->FileSize, fname);
    NuGCutSceneFixPtrs(cutscene, anim_address_offset, 0);
    NuAnimData2ConvertEnd();
    return streams ? 0 : (int)(conv.intaddr - (buff->intaddr + skip));
}
#endif

/* Loads a cutscene file into buff and fixes it up. A streamed one keeps only its header
 * here and gets its stream buffers and filename after it. */
// FUNCTION: BIONICLE 0x561750
NUGCUTSCENE *NuGCutSceneLoad(char *fname, VARIPTR *buff, VARIPTR *endbuff, int streamed_load) {
    char filename[1024];
    NUGCUTSCENE *cutscene;
    int fsize;
#ifdef __clang__
    int extra;
#endif
    int anim_address_offset;
    char *copyfilename;
    VARIPTR vp;
    int size;

    size = (int)(endbuff->intaddr - buff->intaddr);
    strcpy(filename, fname);
    buff->intaddr = (buff->intaddr + 0xf) & ~0xf;
    fsize = NuFileLoadBuffer(filename, buff->voidptr, size);
    if (fsize == 0) {
        return NULL;
    }
    cutscene = buff->voidptr;
#ifdef __clang__
    /* the port builds' converting loader (port/loaders/cutscene.c, docs/64bit.md 5): the structs after the file,
     * the file not written; a cutscene that streams (none shipped) keeps the in-place load */
    if (cutscene->version >= 10 && !(bh_cutscene_streams(cutscene) && !streamed_load) && !bh_cutscene_inplace) {
        buff->intaddr += fsize;
        return bh_cutscene_load(fname, cutscene, fsize, buff, endbuff);
    }
#endif
    if (cutscene->version >= 10) {
        cutscene->address_offset = (int)(bh_intptr_t)cutscene - cutscene->address_offset;
        cutscene->FileSize = fsize;
        anim_address_offset = cutscene->anim_address_offset = (int)(bh_intptr_t)cutscene - cutscene->anim_address_offset;
        if (!cutscene->preload) {
#ifdef __clang__
            extra = GCutSceneFixPtrsIn(cutscene, anim_address_offset, buff, endbuff, fsize, fname,
                                       cutscene->is_streaming && !streamed_load);
#else
            NuGCutSceneFixPtrs(cutscene, anim_address_offset, 0);
#endif
            if (cutscene->is_streaming && !streamed_load) {
                vp.intaddr = buff->intaddr + cutscene->header_size;
                cutscene->streambuff[0] = (unsigned char *)((vp.intaddr + 0xf) & ~0xf);
                vp.intaddr = ((vp.intaddr + 0xf) & ~0xf) + cutscene->buffer_size + 0x400;
                if (NumCommonStreamingBuffers == 0) {
                    cutscene->streambuff[1] = (unsigned char *)((vp.intaddr + 0xf) & ~0xf);
                    vp.intaddr = ((vp.intaddr + 0xf) & ~0xf) + cutscene->buffer_size + 0x400;
                }
                buff->intaddr = vp.intaddr;
                size = NuStrLen(fname);
                copyfilename = buff->s8;
                buff->intaddr += size + 4;
                NuStrCpy(copyfilename, fname);
                cutscene->filename = copyfilename;
            } else {
                buff->intaddr += fsize;
#ifdef __clang__
                buff->intaddr += extra;
#endif
            }
        } else {
            NuGCutSceneFixPtrs(cutscene, 0, 0);
            buff->intaddr += fsize;
        }
        NuGCutSceneRemapFocusIdToLocaterNum(cutscene, buff);
        return cutscene;
    }
    cutscene->address_offset = (int)(bh_intptr_t)cutscene - cutscene->address_offset;
    if (cutscene->version >= 2) {
        anim_address_offset = cutscene->anim_address_offset = (int)(bh_intptr_t)cutscene - cutscene->anim_address_offset;
    } else {
        anim_address_offset = cutscene->address_offset;
    }
    if (cutscene->version >= 2 && cutscene->preload) {
        NuGCutSceneFixPtrs(cutscene, 0, 0);
    } else {
        NuGCutSceneFixPtrs(cutscene, anim_address_offset, 0);
        if (cutscene->version >= 2 && cutscene->is_streaming && !streamed_load) {
            vp.voidptr = NULL;
            if (cutscene->cameras != NULL && cutscene->cameras->camanim != NULL) {
                vp.voidptr = cutscene->cameras->camanim;
            } else if (cutscene->rigids != NULL && cutscene->rigids->rigids->anim != NULL) {
                vp.voidptr = cutscene->rigids->rigids->anim;
            } else if (cutscene->chars != NULL && cutscene->chars->chars->char_anim != NULL) {
                vp.voidptr = cutscene->chars->chars->char_anim;
            } else if (cutscene->chars != NULL && cutscene->chars->chars->joint_anim != NULL) {
                vp.voidptr = cutscene->chars->chars->joint_anim;
            }
            if (cutscene->header_size != 0) {
                vp.intaddr = buff->intaddr + cutscene->header_size;
            }
            cutscene->streambuff[0] = (unsigned char *)((vp.intaddr + 0xf) & ~0xf);
            vp.intaddr = ((vp.intaddr + 0xf) & ~0xf) + cutscene->buffer_size + 0x400;
            if (NumCommonStreamingBuffers == 0) {
                cutscene->streambuff[1] = (unsigned char *)((vp.intaddr + 0xf) & ~0xf);
                vp.intaddr = ((vp.intaddr + 0xf) & ~0xf) + cutscene->buffer_size + 0x400;
            }
            buff->intaddr = vp.intaddr;
            size = NuStrLen(fname);
            copyfilename = buff->s8;
            buff->intaddr += size + 4;
            NuStrCpy(copyfilename, fname);
            cutscene->filename = copyfilename;
            return cutscene;
        }
    }
    buff->intaddr += fsize;
    return cutscene;
}

/* Fixes up a cutscene already in memory (version 10 on). */
// FUNCTION: BIONICLE 0x5619a0
NUGCUTSCENE *NuGCutSceneLoadAddr(char *fname, void *data, int fsize, VARIPTR *buff, VARIPTR *endbuff, int streamed_load) {
    NUGCUTSCENE *cutscene;
    int anim_address_offset;

    cutscene = data;
#ifdef __clang__
    /* the port builds' converting loader (port/loaders/cutscene.c, docs/64bit.md 5); the in-place load below for
     * its check's copy */
    if (cutscene->version >= 10 && !bh_cutscene_inplace) {
        return bh_cutscene_load(fname, data, fsize, buff, endbuff);
    }
#endif
    if (cutscene->version >= 10) {
        cutscene->FileSize = fsize;
        cutscene->address_offset = (int)(bh_intptr_t)cutscene - cutscene->address_offset;
        anim_address_offset = cutscene->anim_address_offset = (int)(bh_intptr_t)cutscene - cutscene->anim_address_offset;
        if (cutscene->preload) {
            NuGCutSceneFixPtrs(cutscene, 0, 0);
        } else {
#ifdef __clang__
            buff->intaddr += GCutSceneFixPtrsIn(cutscene, anim_address_offset, buff, endbuff, 0, fname, 0);
#else
            NuGCutSceneFixPtrs(cutscene, anim_address_offset, 0);
#endif
        }
        NuGCutSceneRemapFocusIdToLocaterNum(cutscene, buff);
        cutscene->address_offset = 0;
        return cutscene;
    }
    return NULL;
}

/* Back to the first frame and the first chunk, stopped, with the systems reset. */
// FUNCTION: BIONICLE 0x561a00
void instNuGCutSceneReset(instNUGCUTSCENE *icutscene) {
    if (icutscene != NULL) {
        icutscene->cframe = 1.0f;
        icutscene->eval_frame = 1.0f;
        icutscene->is_playing = 0;
        icutscene->is_paused = 0;
        icutscene->played_first_frame = 0;
        icutscene->is_finished = 0;
        icutscene->next_to_play = NULL;
        icutscene->endfn = NULL;
        icutscene->wait_at_end = 0;
        icutscene->camera_change = 0;
        if (icutscene->rate < 0.0f) {
            icutscene->rate = -icutscene->rate;
        }
        icutscene->cutscene = icutscene->Firstcutscene;
        if (icutscene->irigids != NULL) {
            instNuGCutRigidSysReset(icutscene->irigids, icutscene->cutscene->rigids);
        }
        if (icutscene->ilocators != NULL) {
            instNuGCutLocatorSysReset(icutscene);
        }
        if (icutscene->itriggersys != NULL) {
            instNuGCutTriggerSysReset(icutscene);
        }
        if (icutscene->ichars != NULL && NuCutSceneResetCharactersFn != NULL) {
            NuCutSceneResetCharactersFn(icutscene);
        }
        instNuGCutSceneResetCamLock(icutscene);
    }
}

/* Finishes the instance: its systems are evaluated on the last frame (the first one when
 * inverted). */
// FUNCTION: BIONICLE 0x561ae0
void instNuGCutSceneEnd(instNUGCUTSCENE *icutscene) {
    NUGCUTSCENE *cutscene;

    cutscene = icutscene->cutscene;
    instNuGCutSceneEndButNotSystems(icutscene);
    icutscene->cframe = cutscene->nframes;
    icutscene->is_playing = 0;
    icutscene->is_finished = 1;
    icutscene->wait_at_end = 0;
    ForcePlayEndFrame = 1;
    if (icutscene->inverted) {
        if (cutscene->rigids != NULL) {
            instNuGCutRigidSysEnd(icutscene, icutscene->cutscene->nframes - icutscene->cframe);
        }
        if (icutscene->ichars != NULL) {
            instNuGCutCharSysEnd(icutscene, icutscene->cutscene->nframes - icutscene->cframe);
        }
        if (icutscene->ilocators != NULL) {
            instNuGCutLocatorSysEnd(icutscene->ilocators, cutscene->locators, icutscene->cutscene->nframes - icutscene->cframe);
        }
    } else {
        if (cutscene->rigids != NULL) {
            instNuGCutRigidSysEnd(icutscene, icutscene->cframe);
        }
        if (icutscene->ichars != NULL) {
            instNuGCutCharSysEnd(icutscene, icutscene->cframe);
        }
        if (icutscene->ilocators != NULL) {
            instNuGCutLocatorSysEnd(icutscene->ilocators, cutscene->locators, icutscene->cframe);
        }
    }
    ForcePlayEndFrame = 0;
    instNuGCutSceneResetCamLock(icutscene);
}

/* Stops the instance on its first frame, with the systems evaluated there. */
// FUNCTION: BIONICLE 0x561be0
void instNuGCutSceneEndFirstFrame(instNUGCUTSCENE *icutscene) {
    NUGCUTSCENE *cutscene;

    icutscene->cframe = 1.0f;
    icutscene->eval_frame = 1.0f;
    cutscene = icutscene->cutscene;
    icutscene->is_playing = 0;
    icutscene->is_finished = 0;
    icutscene->wait_at_end = 0;
    if (icutscene->inverted) {
        if (cutscene->rigids != NULL) {
            instNuGCutRigidSysEnd(icutscene, cutscene->nframes - icutscene->cframe);
        }
        if (icutscene->ichars != NULL) {
            instNuGCutCharSysEnd(icutscene, icutscene->cutscene->nframes - icutscene->cframe);
        }
        if (icutscene->ilocators != NULL) {
            instNuGCutLocatorSysEnd(icutscene->ilocators, cutscene->locators, icutscene->cutscene->nframes - icutscene->cframe);
        }
    } else {
        if (cutscene->rigids != NULL) {
            instNuGCutRigidSysEnd(icutscene, icutscene->cframe);
        }
        if (icutscene->ichars != NULL) {
            instNuGCutCharSysEnd(icutscene, icutscene->cframe);
        }
        if (icutscene->ilocators != NULL) {
            instNuGCutLocatorSysEnd(icutscene->ilocators, cutscene->locators, icutscene->cframe);
        }
    }
    instNuGCutSceneResetCamLock(icutscene);
}

/* Puts the instance straight on its last frame: rigids and locators only. */
// FUNCTION: BIONICLE 0x561cc0
void instNuGCutSceneJumpToEnd(instNUGCUTSCENE *icutscene) {
    NUGCUTSCENE *cutscene;

    cutscene = icutscene->cutscene;
    icutscene->cframe = cutscene->nframes;
    icutscene->is_playing = 0;
    icutscene->played_first_frame = 1;
    icutscene->is_finished = 1;
    icutscene->wait_at_end = 0;
    ForcePlayEndFrame = 1;
    if (icutscene->inverted) {
        if (cutscene->rigids != NULL) {
            instNuGCutRigidSysEnd(icutscene, icutscene->cutscene->nframes - icutscene->cframe);
        }
        if (icutscene->ilocators != NULL) {
            instNuGCutLocatorSysEnd(icutscene->ilocators, cutscene->locators, icutscene->cutscene->nframes - icutscene->cframe);
        }
    } else {
        if (cutscene->rigids != NULL) {
            instNuGCutRigidSysEnd(icutscene, icutscene->cframe);
        }
        if (icutscene->ilocators != NULL) {
            instNuGCutLocatorSysEnd(icutscene->ilocators, cutscene->locators, icutscene->cframe);
        }
    }
    ForcePlayEndFrame = 0;
    instNuGCutSceneResetCamLock(icutscene);
}

/* Ends the instance if it is playing and takes it off the active list. */
// FUNCTION: BIONICLE 0x5621e0
void instNuGCutSceneDestroy(instNUGCUTSCENE *icutscene) {
    icutscene->cutscene = icutscene->Firstcutscene;
    if (icutscene->is_playing) {
        instNuGCutSceneEnd(icutscene);
    }
    if (icutscene->ichars != NULL) {
        instNuCGutCharSysDestroy(icutscene);
    }
    if (icutscene->next != NULL) {
        icutscene->next->prev = icutscene->prev;
    }
    if (icutscene->prev != NULL) {
        icutscene->prev->next = icutscene->next;
    } else {
        active_cutscene_instances = icutscene->next;
    }
}

/* Advances an instance by one frame: requests its sound when the camera is inside its
 * sound box, waits for the sound stream, starts it, handles skipping, steps the frame
 * (looping, oscillating, repeating, chaining and streaming the next chunk at either end)
 * and updates its cameras, triggers and rigids. */
// FUNCTION: BIONICLE 0x562230
static void instNuGCutSceneUpdate(instNUGCUTSCENE *icutscene, int paused, int quit, float _FRAMETIME) {
    NUGCUTSCENE *cutscene;
    float dt;
    NUMTX *cammtx;

    cutscene = icutscene->cutscene;
    icutscene->synchro_counter = cutscene_synchro_counter;
    icutscene->camera_change = 0;
    if (!icutscene->is_disabled) {
        if (cutscene->preload) {
            return;
        }
        icutscene->FrameTime = _FRAMETIME;
        if (NuCutSceneRequestSFX != NULL && cutscene->hassfx && icutscene->got_soundbox) {
            cammtx = NuCameraGetMtx();
            if (cammtx != NULL && cammtx->_30 < icutscene->sboxmax.x && cammtx->_30 > icutscene->sboxmin.x &&
                cammtx->_31 < icutscene->sboxmax.y && cammtx->_31 > icutscene->sboxmin.y &&
                cammtx->_32 < icutscene->sboxmax.z && cammtx->_32 > icutscene->sboxmin.z) {
                NuCutSceneRequestSFX(icutscene);
            }
        }
        icutscene->waitsoundstream = 0;
        if (icutscene->SoundStreamId != 0 && !icutscene->played_first_frame && icutscene->waitsoundtimer != 0) {
            icutscene->waitsoundtimer--;
            icutscene->waitsoundstream = 1;
            paused = 1;
        }
        if (!icutscene->is_playing) {
            if (icutscene->played_first_frame) {
                return;
            }
            if (!icutscene->autostart) {
                return;
            }
            instNuGCutSceneStart(icutscene);
        }
        if (cutscene->preload && !icutscene->next_loaded) {
            return;
        }
        if (icutscene->cutscene->version >= 2 && icutscene->is_streaming && cutscene_load_instance == NULL &&
            !icutscene->next_loaded) {
            if (icutscene->chain_index != icutscene->Firstcutscene->nchunks) {
                cutscene_load_instance = icutscene;
            } else if (icutscene->next_preload != NULL) {
                cutscene_load_instance = icutscene->next_preload;
                icutscene->next_preload = NULL;
            }
        }
        instNuGCutSceneClipTest(icutscene);
        if (!icutscene->is_visible) {
            return;
        }
        if (icutscene->is_paused) {
            paused = 1;
        }
        if ((termcutstream_hack != 0 || icutscene->can_quit) && cutscene->version >= 2 && cutscene->is_streaming) {
            if (!quit) {
                cutscene_quit_prompt = 1;
            } else {
                icutscene->is_quitting = 1;
            }
        } else if (icutscene->can_quit) {
            if (quit) {
                icutscene->cframe = (cutscene->nframes - 1.0f) - icutscene->rate * _FRAMETIME;
                cutscene_has_quit = 1;
            } else {
                cutscene_quit_prompt = 1;
            }
        }
        if (icutscene->lock_player) {
            cutscene_lock_player = 1;
        }
        if (icutscene->played_first_frame) {
            if (!paused) {
                icutscene->cframe += _FRAMETIME * icutscene->rate;
                if (icutscene->is_quitting) {
                    quitStreamingCutscene(icutscene, _FRAMETIME);
                }
                if (icutscene->cframe < 1.0f) {
                    if (icutscene->oscillate) {
                        if (icutscene->looping) {
                            if (icutscene->rate < 0.0f) {
                                icutscene->rate = -icutscene->rate;
                            }
                            icutscene->cframe = 2.0f - icutscene->cframe;
                        } else if (icutscene->repeat > 0) {
                            dt = 1.0f - icutscene->cframe;
                            icutscene->repeat--;
                            instNuGCutSceneStart(icutscene);
                            icutscene->cframe += dt;
                            icutscene->played_first_frame = 1;
                        } else if (icutscene->next_to_play != NULL) {
                            dt = 1.0f - icutscene->cframe;
                            instNuGCutSceneEndFirstFrame(icutscene);
                            instNuGCutSceneStart(icutscene->next_to_play);
                            icutscene->next_to_play->cframe += dt;
                            instNuGCutSceneClipTest(icutscene->next_to_play);
                            instNuGCutSceneUpdate(icutscene->next_to_play, 0, quit, _FRAMETIME);
                            icutscene->next_to_play = NULL;
                            return;
                        } else {
                            instNuGCutSceneEndFirstFrame(icutscene);
                            return;
                        }
                    } else if (icutscene->dont_stop_at_start) {
                        icutscene->cframe = 1.0f;
                    } else {
                        instNuGCutSceneEndFirstFrame(icutscene);
                    }
                } else if (icutscene->cframe >= cutscene->nframes - 1.0f) {
                    if (2 <= icutscene->cutscene->version && icutscene->cutscene->is_streaming) {
                        if (icutscene->chain_index >= icutscene->Firstcutscene->nchunks) {
        if (icutscene->wait_at_end) {
                                icutscene->cframe = cutscene->nframes - 1.0f;
                                icutscene->is_finished = 1;
                            } else {
                                instNuGCutSceneEnd(icutscene);
                                icutscene->gframe = 0.0f;
                            }
                        } else if (!icutscene->next_loaded) {
                            icutscene->cframe = icutscene->cutscene->nframes - 1.0f;
                        } else {
                            dt = icutscene->cframe - (icutscene->cutscene->nframes - 1.0f);
                            if (dt > icutscene->cutscene->nframes) {
                                dt = 0.0f;
                            }
                            icutscene->chain_index++;
                            icutscene->gframe = icutscene->cutscene->nframes + icutscene->gframe;
                            if (instNuGCutSceneSwapBuffers(icutscene) == 0) {
                                icutscene->cframe = icutscene->cutscene->nframes - 1.0f;
                                icutscene->chain_index--;
                            } else {
                                if (NumCommonStreamingBuffers < 2) {
                                    copyAnims(icutscene->cutscene, icutscene->streambuff[icutscene->doublebuff & 1].voidptr);
                                } else {
                                    NewCopyAnims(icutscene);
                                }
                                icutscene->next_loaded = 0;
                                instNuGCutSceneStart(icutscene);
                                icutscene->played_first_frame = 1;
                                icutscene->cframe += dt;
                            }
                        }
                    } else if (icutscene->oscillate) {
                        dt = icutscene->cframe - (cutscene->nframes - 1.0f);
                        icutscene->cframe = (cutscene->nframes - 1.0f) - dt;
                        if (icutscene->rate > 0.0f) {
                            icutscene->rate = -icutscene->rate;
                        }
                    } else if (icutscene->wait_at_end) {
                        icutscene->cframe = cutscene->nframes - 1.0f;
                        icutscene->is_finished = 1;
                    } else {
                        if (icutscene->endfn != NULL) {
                            NUCUTSCENEFINISHEDCALLBACKFN *endfn = icutscene->endfn;
                            icutscene->endfn = NULL;
                            endfn(icutscene);
                        }
                        if (icutscene->repeat > 0) {
                            icutscene->repeat--;
                            dt = icutscene->cframe - (cutscene->nframes - 1.0f);
                            if (dt > cutscene->nframes) {
                                dt = 0.0f;
                            }
                            instNuGCutSceneStart(icutscene);
                            icutscene->cframe += dt;
                            icutscene->played_first_frame = 1;
                        } else if (icutscene->next_to_play != NULL) {
                            dt = icutscene->cframe - (cutscene->nframes - 1.0f);
                            if (dt > cutscene->nframes) {
                                dt = 0.0f;
                            }
                            instNuGCutSceneEnd(icutscene);
                            instNuGCutSceneStart(icutscene->next_to_play);
                            icutscene->next_to_play->cframe += dt;
                            instNuGCutSceneClipTest(icutscene->next_to_play);
                            instNuGCutSceneUpdate(icutscene->next_to_play, 0, quit, _FRAMETIME);
                            icutscene->next_to_play = NULL;
                            return;
                        } else if (icutscene->looping) {
                            dt = icutscene->cframe - (cutscene->nframes - 1.0f);
                            if (dt > cutscene->nframes) {
                                dt = 0.0f;
                            }
                            instNuGCutSceneStart(icutscene);
                            icutscene->cframe += dt;
                            icutscene->played_first_frame = 1;
                        } else {
                            instNuGCutSceneEnd(icutscene);
                        }
                    }
                }
            }
        } else if (!paused) {
            icutscene->played_first_frame = 1;
        }
        if (!icutscene->is_playing) {
            return;
        }
        icutscene->eval_frame = icutscene->cframe;
        if (icutscene->inverted) {
            if (do_cameras && icutscene->icameras != NULL) {
                instNuGCutCamSysUpdate(icutscene, cutscene->nframes - icutscene->cframe);
            }
            if (icutscene->itriggersys != NULL) {
                instNuGCutTriggerSysUpdate(icutscene, cutscene->nframes - icutscene->eval_frame);
            }
            if (do_rigids && icutscene->irigids != NULL) {
                instNuGCutRigidSysUpdate(icutscene, cutscene->nframes - icutscene->eval_frame, paused);
            }
        } else {
            if (do_cameras && icutscene->icameras != NULL) {
                instNuGCutCamSysUpdate(icutscene, icutscene->cframe);
            }
            if (icutscene->itriggersys != NULL) {
                instNuGCutTriggerSysUpdate(icutscene, icutscene->eval_frame);
            }
            if (do_rigids && icutscene->irigids != NULL) {
                instNuGCutRigidSysUpdate(icutscene, icutscene->eval_frame, paused);
            }
        }
    }
}

/* Updates the locators that aren't carried by a character or a rigid, in the instance's
 * space. */
// FUNCTION: BIONICLE 0x562aa0
static void instNuGCutLocatorSysUpdate(instNUGCUTSCENE *icutscene, float current_frame, int paused) {
    unsigned int i;
    NUGCUTLOCATOR *locator;
    NUGCUTSCENE *cutscene;
    NUGCUTLOCATORSYS *locatorsys;
    instNUGCUTLOCATORSYS *ilocatorsys;

    cutscene = icutscene->cutscene;
    locatorsys = cutscene->locators;
    ilocatorsys = icutscene->ilocators;
    for (i = 0; i < locatorsys->nlocators; i++) {
        locator = &locatorsys->locators[i];
        if (!(locator->flags & (LOCATOR_CHARACTER | LOCATOR_RIGID))) {
            if (icutscene->has_mtx) {
                instNuGCutLocatorUpdate(icutscene, locatorsys, &ilocatorsys->ilocators[i], locator, current_frame, &icutscene->mtx, paused);
            } else {
                instNuGCutLocatorUpdate(icutscene, locatorsys, &ilocatorsys->ilocators[i], locator, current_frame, NULL, paused);
            }
        }
    }
}

/* Updates each active instance once per frame (a chained instance updated by its
 * predecessor this frame is skipped). Skipping is ignored while paused. */
// FUNCTION: BIONICLE 0x562b30
void NuGCutSceneSysUpdate(int paused, int quit, float _FRAMETIME) {
    instNUGCUTSCENE *icutscene;

    icutscene = active_cutscene_instances;
    cutscene_synchro_counter++;
    if (cutscene_synchro_counter > 255) {
        cutscene_synchro_counter = 1;
    }
    cutscene_quit_prompt = 0;
    cutscene_has_quit = 0;
    cutscene_lock_player = 0;
    cutscenecamchange = 0;
    if (paused) {
        quit = 0;
    }
    while (icutscene != NULL) {
        if (icutscene->synchro_counter != cutscene_synchro_counter) {
            instNuGCutSceneUpdate(icutscene, paused, quit, _FRAMETIME);
        }
        icutscene = icutscene->next;
    }
}

/* Draws a playing, visible instance's rigids and characters and updates its free
 * locators (not while it waits on its last frame or for its sound stream). */
// FUNCTION: BIONICLE 0x562bc0
static void instNuGCutSceneRender(instNUGCUTSCENE *icutscene, int paused) {
    if (icutscene->is_disabled || !icutscene->is_playing || !icutscene->is_visible) {
        return;
    }
    if (icutscene->inverted) {
        if (do_rigids && icutscene->irigids != NULL) {
            instNuGCutRigidSysRender(icutscene, icutscene->cutscene->nframes - icutscene->eval_frame, paused);
        }
        if (do_chars && icutscene->ichars != NULL) {
            instNuGCutCharSysRender(icutscene, icutscene->cutscene->nframes - icutscene->eval_frame, paused);
        }
        if ((!icutscene->wait_at_end || icutscene->cframe != icutscene->cutscene->nframes - 1.0f) &&
            !icutscene->waitsoundstream && do_locator && icutscene->ilocators != NULL) {
            instNuGCutLocatorSysUpdate(icutscene, icutscene->cutscene->nframes - icutscene->eval_frame, paused);
        }
    } else {
        if (do_rigids && icutscene->irigids != NULL) {
            instNuGCutRigidSysRender(icutscene, icutscene->eval_frame, paused);
        }
        if (do_chars && icutscene->ichars != NULL) {
            instNuGCutCharSysRender(icutscene, icutscene->eval_frame, paused);
        }
        if ((!icutscene->wait_at_end || icutscene->cframe != icutscene->cutscene->nframes - 1.0f) &&
            !icutscene->waitsoundstream && do_locator && icutscene->ilocators != NULL) {
            instNuGCutLocatorSysUpdate(icutscene, icutscene->eval_frame, paused);
        }
    }
}

/* Draws every active instance. */
// FUNCTION: BIONICLE 0x562d60
void NuGCutSceneSysRender(int paused) {
    instNUGCUTSCENE *icutscene;

    for (icutscene = active_cutscene_instances; icutscene != NULL; icutscene = icutscene->next) {
        instNuGCutSceneRender(icutscene, paused);
    }
}

/* The same for the statics below, until their callers are decompiled. */
void gcutscn_keep_statics(instNUGCUTSCENE *icutscene, NUMTX *mtx, VARIPTR *buff, int a, int b) {
    icutscene->name[0] = (char)FindLocatorFn(icutscene->name);
    instNuGCutLocatorSysReset(icutscene);
    instNuGCutCharSysEnd(icutscene, icutscene->cframe);
    instNuGCutRigidSysEnd(icutscene, icutscene->cframe);
    instNuGCutTriggerSysReset(icutscene);
}

/* The same for StateAnimEvaluate, in the shape of its real callers. */
int gcutscn_keep_stateanim(NUSTATEANIM **anims, unsigned char *ix, int n, float frame) {
    int i;
    int total;
    unsigned char state;

    total = 0;
    for (i = 0; i < n; i++) {
        total += StateAnimEvaluate(anims[i], &ix[i], &state, frame) + state;
    }
    return total;
}
