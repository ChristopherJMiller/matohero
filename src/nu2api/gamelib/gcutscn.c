#include "gcutscn.h"

#include <float.h>

/* Cutscenes (PS2: gamelib/gcutscn.c). Instances are created into one of two lists:
 * active ones, and ones still loading in the background. */

// GLOBAL: BIONICLE 0x34b6cf0
static instNUGCUTSCENE *background_cutscene_instances;

// GLOBAL: BIONICLE 0x34b6cf4
static instNUGCUTSCENE *active_cutscene_instances;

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

/* Calls the static clip test so it is emitted (with its register argument) until its
 * caller, instNuGCutSceneUpdate, is decompiled. */
void gcutscn_keep_cliptest(instNUGCUTSCENE *icutscene) {
    instNuGCutSceneClipTest(icutscene);
}
