#include "gcutscn.h"

#include "nustring.h"

#include <float.h>
#include <string.h>

/* Cutscenes (PS2: gamelib/gcutscn.c). Instances are created into one of two lists:
 * active ones, and ones still loading in the background. */

// GLOBAL: BIONICLE 0x617140
int NuGCutAudioStream = -1;

// GLOBAL: BIONICLE 0x34b6cf0
static instNUGCUTSCENE *background_cutscene_instances;

// GLOBAL: BIONICLE 0x34b6cf4
static instNUGCUTSCENE *active_cutscene_instances;

// GLOBAL: BIONICLE 0x34b6d6c
NUGCUTLOCFNDATA *locatorfns;

// GLOBAL: BIONICLE 0x34b6d04
char set_cutscenecammtx;

// GLOBAL: BIONICLE 0x34b6d05
char CutSceneCameraCTRL;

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

/* The centre of the cutscene's bounding box, through mtx if there is one. */
// FUNCTION: BIONICLE 0x55ddd0
static void instNuGCutSceneCalculateCentre(instNUGCUTSCENE *icutscene, NUMTX *mtx) {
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
        cutscene->locators = (NUGCUTLOCATORSYS *)((int)cutscene->locators + address_offset);
        locsys = cutscene->locators;
        locsys->locators = locsys->locators != NULL ? (NUGCUTLOCATOR *)((int)locsys->locators + address_offset) : NULL;
        if (locsys->locators != NULL && anim_address_offset != 0) {
            for (i = 0; i < locsys->nlocators; i++) {
                locator = &locsys->locators[i];
                if (locator->anim != NULL) {
                    locator->anim = NuAnimData2FixPtrs(locator->anim, anim_address_offset, RelocateFlag);
                }
            }
        }
        locsys->locator_types = locsys->locator_types != NULL ? (NUGCUTLOCATORTYPE *)((int)locsys->locator_types + address_offset) : NULL;
        if (locsys->locator_types != NULL) {
            for (i = 0; i < locsys->ntypes; i++) {
                loctype = &locsys->locator_types[i];
                if (loctype->name != NULL) {
                    if (RelocateFlag == 0) {
                        loctype->name = cutscene->name_table + (int)loctype->name - 1;
                    } else {
                        loctype->name += address_offset;
                    }
                }
            }
        }
    }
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

/* Calls the static clip test so it is emitted (with its register argument) until its
 * caller, instNuGCutSceneUpdate, is decompiled. */
void gcutscn_keep_cliptest(instNUGCUTSCENE *icutscene) {
    instNuGCutSceneClipTest(icutscene);
}

/* The same for the statics below, until their callers are decompiled. */
void gcutscn_keep_statics(instNUGCUTSCENE *icutscene, NUMTX *mtx, VARIPTR *buff, int a, int b) {
    instNuGCutSceneCalculateCentre(icutscene, mtx);
    icutscene->icameras = instNuCGutCamSysCreate(icutscene->cutscene->cameras, buff);
    instNuGCutCamSysStart(icutscene->icameras, icutscene->cutscene->cameras);
    NuGCutLocatorSysFixPtrs(icutscene->cutscene, a, b, a);
    icutscene->name[0] = (char)FindLocatorFn(icutscene->name);
}
