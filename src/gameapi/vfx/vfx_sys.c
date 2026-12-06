#include "vfx_sys.h"
#include "gamelib/audio.h"
#include "nustring.h"
#include "nuspecial.h"
#include "numtl.h"
#include "numemblk.h"
#include "numem.h"
#include "debris.h"
#include "effects/objects/part.h"
#include "nuvu0.h"
#include "nutrig.h"
#include "nucamera.h"
#include "nurndr.h"
#include "nuqfnt.h"
#include "nufile.h"
#include <stdio.h>
#include <string.h>

/* The game's visual-effects system (PS2: gameapi/vfx/vfx_sys.c). */

// GLOBAL: BIONICLE 0x6c5f98
static char *xCutsceneList[512];

// GLOBAL: BIONICLE 0x6c6798
VFX_DATA *vfx_data;

// GLOBAL: BIONICLE 0x6c679c
static VFX_DESC *pVFX;

// GLOBAL: BIONICLE 0x6c67a0
static int tempflags;

// GLOBAL: BIONICLE 0x6c67a4
static int SearchKeyid;

// GLOBAL: BIONICLE 0x6c67a8
static int vfx_debug;

// GLOBAL: BIONICLE 0x6c67b0
static NUMTX tempmtx;

// GLOBAL: BIONICLE 0x6c67f0
static int already_loaded;

// GLOBAL: BIONICLE 0x608348
static int vfx_face_on = 1;

// GLOBAL: BIONICLE 0x60834c
static int vfx_draw_debug = 0;

// GLOBAL: BIONICLE 0x608350
static NUVEC4 vfx_up = {0.0f, 1.0f, 0.0f, 1.0f};

// GLOBAL: BIONICLE 0x608360
static NUVEC4 vfx_zero = {0.0f, 0.0f, 0.0f, 1.0f};

extern int freedebkeyptr;
extern int maxdebkeys;
extern int freedebchkptr;
extern int debrischunks;

/* VuVec::Magnitude (0x401000, C++; SSE). Called from here as a __fastcall with the vector
 * in ecx. */
#pragma comment(linker, "/alternatename:@VuVecMagnitude@4=?Magnitude@VuVec@@QAEMXZ")
float __fastcall VuVecMagnitude(void *v);

static void fnVFXBegin(NUFPAR *fp);
static void fnVFXVFX(NUFPAR *fp);
static void fnVFXSpecial(NUFPAR *fp);

/* VuMtx::Mult on PC (name ours): dst = b * a, rotation and translation only. A static with
 * register arguments (a in eax, b in ecx); vfx_ed.c has its own copy. */
// FUNCTION: BIONICLE 0x4cc5b0
static void VuMtxMult(NUMTX *dst, NUMTX *b, NUMTX *a) {
    _VUMTX tm0;

    tm0.m._00 = (b->_00 * a->_00 + b->_02 * a->_20) + a->_10 * b->_01;
    tm0.m._01 = (b->_02 * a->_21 + a->_11 * b->_01) + a->_01 * b->_00;
    tm0.m._02 = (a->_22 * b->_02 + a->_12 * b->_01) + b->_00 * a->_02;
    tm0.m._03 = 0.0f;
    tm0.m._10 = (b->_12 * a->_20 + b->_10 * a->_00) + b->_11 * a->_10;
    tm0.m._11 = a->_01 * b->_10 + b->_11 * a->_11 + b->_12 * a->_21;
    tm0.m._12 = (b->_11 * a->_12 + b->_10 * a->_02) + b->_12 * a->_22;
    tm0.m._13 = 0.0f;
    tm0.m._20 = (b->_22 * a->_20 + b->_20 * a->_00) + a->_10 * b->_21;
    tm0.m._21 = (b->_22 * a->_21 + a->_01 * b->_20) + a->_11 * b->_21;
    tm0.m._22 = (a->_12 * b->_21 + b->_20 * a->_02) + b->_22 * a->_22;
    tm0.m._23 = 0.0f;
    tm0.m._30 = ((b->_31 * a->_10 + b->_32 * a->_20) + b->_30 * a->_00) + a->_30;
    tm0.m._31 = ((b->_31 * a->_11 + b->_30 * a->_01) + b->_32 * a->_21) + a->_31;
    tm0.m._32 = ((b->_30 * a->_02 + a->_22 * b->_32) + a->_12 * b->_31) + a->_32;
    tm0.m._33 = 1.0f;
    NuMtxCopy(dst, &tm0.m);
}

/* VuMtx::RotateZ on PC (name ours). */
// FUNCTION: BIONICLE 0x4cc720
static void VuMtxRotateZ(NUMTX *m, NUANG a) {
    float cosx = NU_COS_LUT(a);
    float sinx = NU_SIN_LUT(a);
    float m00 = m->_00;
    float m10 = m->_10;
    float m20 = m->_20;
    float m30 = m->_30;

    m->_00 = m00 * cosx - m->_01 * sinx;
    m->_01 = m00 * sinx + m->_01 * cosx;
    m->_10 = m10 * cosx - m->_11 * sinx;
    m->_11 = m10 * sinx + m->_11 * cosx;
    m->_20 = m20 * cosx - m->_21 * sinx;
    m->_21 = (m20 * sinx) + m->_21 * cosx;
    m->_30 = m30 * cosx - m->_31 * sinx;
    m->_31 = (m30 * sinx) + (m->_31 * cosx);
}

/* VuMtx::RotateX on PC (name ours); the original's copy is folded into debris.c's (0x4e35d0). */
static void VuMtxRotateX(NUMTX *m, NUANG a) {
    float cosx = NU_COS_LUT(a);
    float sinx = NU_SIN_LUT(a);
    float m01 = m->_01;
    float m11 = m->_11;
    float m21 = m->_21;
    float m31 = m->_31;

    m->_01 = m01 * cosx - m->_02 * sinx;
    m->_02 = m01 * sinx + m->_02 * cosx;
    m->_11 = m11 * cosx - m->_12 * sinx;
    m->_12 = m11 * sinx + m->_12 * cosx;
    m->_21 = m21 * cosx - m->_22 * sinx;
    m->_22 = m21 * sinx + m->_22 * cosx;
    m->_31 = m31 * cosx - m->_32 * sinx;
    m->_32 = m31 * sinx + m->_32 * cosx;
}

/* VuMtx::RotateY on PC (name ours); folded into debris.c's copy (0x4e36c0). */
static void VuMtxRotateY(NUMTX *m, NUANG a) {
    float cosx = NU_COS_LUT(a);
    float sinx = NU_SIN_LUT(a);
    float m00 = m->_00;
    float m10 = m->_10;
    float m20 = m->_20;
    float m30 = m->_30;

    m->_00 = m00 * cosx + m->_02 * sinx;
    m->_02 = m->_02 * cosx - m00 * sinx;
    m->_10 = m10 * cosx + m->_12 * sinx;
    m->_12 = m->_12 * cosx - m10 * sinx;
    m->_20 = m20 * cosx + m->_22 * sinx;
    m->_22 = m->_22 * cosx - m20 * sinx;
    m->_30 = m30 * cosx + m->_32 * sinx;
    m->_32 = m->_32 * cosx - m30 * sinx;
}

/* Copies a string into the "not found" name buffer (the PS2 inlines it; name ours). */
// FUNCTION: BIONICLE 0x4cc810
static char *AddNotFoundString(char *string) {
    char *txt = NULL;
    int sz;

    if (string != NULL && vfx_data != NULL && vfx_data->notfound_buffer != NULL) {
        sz = NuStrLen(string) + 1;
        if ((int)vfx_data->notfound_buffer + sz > (int)vfx_data->notfound_start + 0x2800) {
            return NULL;
        }
        txt = vfx_data->notfound_buffer;
        vfx_data->notfound_buffer = txt + sz;
        if (txt != NULL) {
            NuStrCpy(txt, string);
        }
    }
    return txt;
}

/* The name of a cutscene in the list, by its id. */
// FUNCTION: BIONICLE 0x4cc880
__inline char *FindCutSceneNameById(int id) {
    if (id >= 0 && id <= vfx_data->VFXcutscene_count) {
        return xCutsceneList[id];
    }
    return NULL;
}

/* The id of a cutscene name in the list, or -1. */
// FUNCTION: BIONICLE 0x4cc8b0
int FindCutSceneID(char *cutname) {
    int i;

    for (i = 0; i < vfx_data->VFXcutscene_count; i++) {
        if (NuStrICmp(cutname, xCutsceneList[i]) == 0) {
            return i;
        }
    }
    return -1;
}

/* Adds a cutscene name to the list unless it is there already. */
// FUNCTION: BIONICLE 0x4cc900
__inline int AddCutsceneToList(char *cutname) {
    int val = FindCutSceneID(cutname);

    if (val < 0) {
        val = vfx_data->VFXcutscene_count++;
        xCutsceneList[val] = AddNotFoundString(cutname);
    }
    return val;
}

/* Asks the game to load every cutscene a VFX uses. */
// FUNCTION: BIONICLE 0x4cc940
void RequestCutscenes(VFX_DESC *desc, char force_reload) {
    int i;

    if (vfx_data != NULL && vfx_data->RequestCutscene != NULL) {
        if (desc != NULL) {
            for (i = 0; i < desc->key_count; i++) {
                if (desc->key[i].type == VFX_CUTSCENE) {
                    desc->key[i].flags &= ~VFX_KEY_FLAG_REQUESTED;
                }
            }
            for (i = 0; i < desc->key_count; i++) {
                if (desc->key[i].type == VFX_CUTSCENE) {
                    if (desc->key[i].handle == 0 || force_reload) {
                        if (!(desc->key[i].flags & VFX_KEY_FLAG_REQUESTED)) {
                            desc->key[i].flags |= VFX_KEY_FLAG_REQUESTED;
                            vfx_data->RequestCutscene(FindCutSceneNameById(desc->key[i].CutId));
                        }
                    }
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4cca10
void VFX_RequestCutscenes(int vfx_id, char force_reload) {
    if (vfx_data != NULL && vfx_id >= 0 && vfx_id <= vfx_data->VFXCount) {
        RequestCutscenes(&vfx_data->VFXList[vfx_id], force_reload);
    }
}

/* Marks the sounds of a VFX's sfx keys as used in SfxBits. */
// FUNCTION: BIONICLE 0x4cca40
void VFX_SetSfxBits(int vfx_id) {
    VFX_DESC *cVFX;
    int i;

    if (vfx_data != NULL) {
        if (vfx_id >= 0 && vfx_id <= vfx_data->VFXCount) {
            cVFX = &vfx_data->VFXList[vfx_id];
            for (i = 0; i < cVFX->key_count; i++) {
                if (cVFX->key[i].type == VFX_SFX) {
                    SetSoundBitsBySingleId(cVFX->key[i].handle, SetSfxBit_On);
                }
            }
        }
    }
}

/* The next cutscene name a VFX uses, one per call (restarts after the last). */
// FUNCTION: BIONICLE 0x4ccab0
char *VFX_GetCutsceneNamesForVFX(int vfx_id) {
    VFX_DESC *cVFX;
    int numReturned;
    int i;
    int id;

    if (vfx_id < 0 || vfx_id > vfx_data->VFXCount) {
        SearchKeyid = 0;
        return NULL;
    }
    cVFX = &vfx_data->VFXList[vfx_id];
    numReturned = 0;
    for (i = 0; i < cVFX->key_count; i++) {
        if (cVFX->key[i].type == VFX_CUTSCENE) {
            numReturned++;
            if (numReturned >= SearchKeyid) {
                id = cVFX->key[i].CutId;
                SearchKeyid++;
                return FindCutSceneNameById(id);
            }
        }
    }
    SearchKeyid = 0;
    return NULL;
}

/* Called when a cutscene finishes loading: stores it in the keys that wanted it. */
// FUNCTION: BIONICLE 0x4ccb50
char VFX_CutsceneLoaded(char *name, NUGCUTSCENE *cut) {
    char ret = 0;
    int cutid;
    int i;
    int j;

    if (name == NULL || vfx_data == NULL) {
        return 0;
    }
    cutid = FindCutSceneID(name);
    for (i = 0; i < vfx_data->VFXCount; i++) {
        for (j = 0; j < vfx_data->VFXList[i].key_count; j++) {
            if (vfx_data->VFXList[i].key[j].type == VFX_CUTSCENE && vfx_data->VFXList[i].key[j].CutId == cutid) {
                vfx_data->VFXList[i].key[j].flags &= ~VFX_KEY_FLAG_REQUESTED;
                vfx_data->VFXList[i].key[j].handle = (int)cut;
                ret = 1;
            }
        }
    }
    return ret;
}

// FUNCTION: BIONICLE 0x4ccc10
void VFX_SetFailsafeTimeout(char frame_count) {
    if (vfx_data != NULL) {
        vfx_data->failsafe_timeout = frame_count;
    }
}

// FUNCTION: BIONICLE 0x4ccc30
static void fnVFXWait(NUFPAR *fp) {
    if (pVFX != NULL) {
        pVFX->duration += NuFParGetFloat(fp);
    }
}

// FUNCTION: BIONICLE 0x4ccc50
static void fnVFXWaitUntil(NUFPAR *fp) {
    if (pVFX != NULL) {
        pVFX->duration = NuFParGetFloat(fp);
    }
}

// FUNCTION: BIONICLE 0x4ccc70
static void fnVFXMove(NUFPAR *fp) {
    if (pVFX != NULL) {
        tempmtx._30 += NuFParGetFloat(fp);
        tempmtx._31 += NuFParGetFloat(fp);
        tempmtx._32 += NuFParGetFloat(fp);
    }
}

// FUNCTION: BIONICLE 0x4cccc0
static void fnVFXMoveTo(NUFPAR *fp) {
    if (pVFX != NULL) {
        tempmtx._30 = NuFParGetFloat(fp);
        tempmtx._31 = NuFParGetFloat(fp);
        tempmtx._32 = NuFParGetFloat(fp);
    }
}

// FUNCTION: BIONICLE 0x4ccd00
static void fnVFXMatrix(NUFPAR *fp) {
    if (pVFX != NULL) {
        tempmtx._00 = NuFParGetFloat(fp);
        tempmtx._01 = NuFParGetFloat(fp);
        tempmtx._02 = NuFParGetFloat(fp);
        tempmtx._03 = NuFParGetFloat(fp);
        tempmtx._10 = NuFParGetFloat(fp);
        tempmtx._11 = NuFParGetFloat(fp);
        tempmtx._12 = NuFParGetFloat(fp);
        tempmtx._13 = NuFParGetFloat(fp);
        tempmtx._20 = NuFParGetFloat(fp);
        tempmtx._21 = NuFParGetFloat(fp);
        tempmtx._22 = NuFParGetFloat(fp);
        tempmtx._23 = NuFParGetFloat(fp);
        tempmtx._30 = NuFParGetFloat(fp);
        tempmtx._31 = NuFParGetFloat(fp);
        tempmtx._32 = NuFParGetFloat(fp);
        tempmtx._33 = NuFParGetFloat(fp);
    }
}

// FUNCTION: BIONICLE 0x4ccde0
static void fnVFXKeyFlags(NUFPAR *fp) {
    if (pVFX != NULL) {
        tempflags = NuFParGetInt(fp);
    }
}

// FUNCTION: BIONICLE 0x4cce00
static void fnVFXParticle(NUFPAR *fp) {
    int debris;
    int priority_override;

    if (pVFX != NULL && pVFX->key_count < 32) {
        NuFParGetWord(fp);
        debris = LookupDebrisEffectPage(fp->wbuff, 0);
        pVFX->key[pVFX->key_count].type = VFX_PARTICLE;
        pVFX->key[pVFX->key_count].handle = debris;
        pVFX->key[pVFX->key_count].parameter1 = (float)NuFParGetInt(fp);
        priority_override = NuFParGetInt(fp);
        if (priority_override <= 0) {
            priority_override = DebrisQueryPriority(debris);
        }
        pVFX->key[pVFX->key_count].priority = priority_override;
        pVFX->key[pVFX->key_count].time = pVFX->duration;
        NuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
        pVFX->key[pVFX->key_count].flags = tempflags;
        if (debris < 0) {
            pVFX->key[pVFX->key_count].notfound = AddNotFoundString(fp->wbuff);
        }
        if (pVFX->key[pVFX->key_count].parameter1 < 1.0f) {
            pVFX->key[pVFX->key_count].parameter1 = 1.0f;
        }
        pVFX->key_count++;
        tempflags = 0;
    }
}

// FUNCTION: BIONICLE 0x4ccf40
static void fnVFXPART(NUFPAR *fp) {
    int type;

    if (pVFX != NULL && pVFX->key_count < 32) {
        NuFParGetWord(fp);
        type = PARTLookupType(fp->wbuff);
        pVFX->key[pVFX->key_count].type = VFX_PART;
        pVFX->key[pVFX->key_count].handle = type;
        pVFX->key[pVFX->key_count].parameter1 = (float)NuFParGetInt(fp);
        pVFX->key[pVFX->key_count].time = pVFX->duration;
        NuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
        pVFX->key[pVFX->key_count].flags = tempflags;
        if (type < 0) {
            pVFX->key[pVFX->key_count].notfound = AddNotFoundString(fp->wbuff);
        }
        if (pVFX->key[pVFX->key_count].parameter1 < 1.0f) {
            pVFX->key[pVFX->key_count].parameter1 = 1.0f;
        }
        pVFX->key_count++;
        tempflags = 0;
    }
}

// FUNCTION: BIONICLE 0x4cd050
static void fnVFXSoundFX(NUFPAR *fp) {
    int id;

    if (pVFX != NULL && pVFX->key_count < 32) {
        NuFParGetWord(fp);
        id = GetSfxId(fp->wbuff);
        pVFX->key[pVFX->key_count].type = VFX_SFX;
        pVFX->key[pVFX->key_count].handle = id;
        pVFX->key[pVFX->key_count].parameter1 = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].time = pVFX->duration;
        NuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
        pVFX->key[pVFX->key_count].flags = tempflags;
        if (id < 0) {
            pVFX->key[pVFX->key_count].notfound = AddNotFoundString(fp->wbuff);
        } else {
            pVFX->key[pVFX->key_count].notfound = NULL;
        }
        pVFX->key_count++;
        tempflags = 0;
    }
}

// FUNCTION: BIONICLE 0x4cd150
static void fnVFXParam(NUFPAR *fp) {
    float *param;
    char *testname;
    int found;
    int count;
    int i;

    if (vfx_data != NULL && vfx_data->GetNumParams != NULL && vfx_data->GetParamInfo != NULL && pVFX != NULL && pVFX->key_count < 32) {
        NuFParGetWord(fp);
        param = NULL;
        testname = NULL;
        found = 0;
        count = vfx_data->GetNumParams();
        for (i = 0; i < count; i++) {
            vfx_data->GetParamInfo(i, &testname, &param);
            if (NuStrICmp(testname, fp->wbuff) == 0) {
                found = 1;
                break;
            }
        }
        testname = NULL;
        if (found == 0) {
            param = NULL;
            testname = AddNotFoundString(fp->wbuff);
        }
        pVFX->key[pVFX->key_count].type = VFX_PARAM;
        pVFX->key[pVFX->key_count].handle = (int)param;
        pVFX->key[pVFX->key_count].time = pVFX->duration;
        pVFX->key[pVFX->key_count].parameter1 = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].mtx = numtx_identity;
        pVFX->key[pVFX->key_count].flags = tempflags;
        pVFX->key[pVFX->key_count].notfound = AddNotFoundString(testname);
        pVFX->key_count++;
        tempflags = 0;
    }
}

// FUNCTION: BIONICLE 0x4cd2d0
static void fnVFXCutscene(NUFPAR *fp) {
    NUGCUTSCENE *cut;
    char *testname;
    int found;
    int count;
    int i;

    if (vfx_data != NULL && pVFX != NULL && pVFX->key_count < 32) {
        NuFParGetWord(fp);
        cut = NULL;
        testname = NULL;
        found = 0;
        if (vfx_data->GetNumCutScenes != NULL && vfx_data->GetCutSceneInfo != NULL) {
            count = vfx_data->GetNumCutScenes();
            for (i = 0; i < count; i++) {
                vfx_data->GetCutSceneInfo(i, &testname, &cut);
                if (NuStrICmp(testname, fp->wbuff) == 0) {
                    found = 1;
                    break;
                }
            }
        }
        testname = AddNotFoundString(fp->wbuff);
        if (found == 0) {
            cut = NULL;
        }
        pVFX->key[pVFX->key_count].type = VFX_CUTSCENE;
        pVFX->key[pVFX->key_count].handle = (int)cut;
        pVFX->key[pVFX->key_count].time = pVFX->duration;
        NuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
        pVFX->key[pVFX->key_count].flags = tempflags;
        pVFX->key[pVFX->key_count].parameter1 = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].fadein = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].fadeout = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].alpha = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].notfound = NULL;
        pVFX->key[pVFX->key_count].CutId = AddCutsceneToList(testname);
        if (pVFX->key[pVFX->key_count].parameter1 == 0.0f) {
            pVFX->key[pVFX->key_count].parameter1 = 30.0f;
        }
        if (pVFX->key[pVFX->key_count].alpha == 0.0f) {
            pVFX->key[pVFX->key_count].alpha = 1.0f;
        }
        pVFX->key_count++;
        tempflags = 0;
    }
}

// FUNCTION: BIONICLE 0x4cd500
static void fnVFXCallback(NUFPAR *fp) {
    vfxgamefunc *fn;
    char *testname;
    int found;
    int count;
    int i;

    if (vfx_data != NULL && vfx_data->GetNumGameFuncs != NULL && vfx_data->GetGameFuncInfo != NULL && pVFX != NULL && pVFX->key_count < 32) {
        NuFParGetWord(fp);
        fn = NULL;
        testname = NULL;
        found = 0;
        count = vfx_data->GetNumGameFuncs();
        for (i = 0; i < count; i++) {
            vfx_data->GetGameFuncInfo(i, &testname, &fn);
            if (NuStrICmp(testname, fp->wbuff) == 0) {
                found = 1;
                break;
            }
        }
        testname = NULL;
        if (found == 0) {
            fn = NULL;
            testname = AddNotFoundString(fp->wbuff);
        }
        pVFX->key[pVFX->key_count].type = VFX_CALLBACK;
        pVFX->key[pVFX->key_count].handle = (int)fn;
        pVFX->key[pVFX->key_count].time = pVFX->duration;
        pVFX->key[pVFX->key_count].parameter1 = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].mtx = numtx_identity;
        pVFX->key[pVFX->key_count].flags = tempflags;
        pVFX->key[pVFX->key_count].notfound = AddNotFoundString(testname);
        pVFX->key_count++;
        tempflags = 0;
    }
}

// FUNCTION: BIONICLE 0x4cd680
static void fnVFXEnd(NUFPAR *fp) {
    int i;

    pVFX->duration = 0.0f;
    for (i = 0; i < pVFX->key_count; i++) {
        if (pVFX->key[i].time > pVFX->duration) {
            pVFX->duration = pVFX->key[i].time;
        }
    }
    pVFX->duration += 0.01f;
    pVFX = NULL;
}

/* Sets one of the editor's or the game's hooks. */
// FUNCTION: BIONICLE 0x4cd6e0
void VFX_RegisterCallback(VFX_CALLBACK_TYPE type, void *func) {
    if (vfx_data != NULL) {
        switch (type) {
        case VFX_CB_GETNUMCUTSCENES:
            vfx_data->GetNumCutScenes = func;
            break;
        case VFX_CB_GETCUTSCENEINFO:
            vfx_data->GetCutSceneInfo = func;
            break;
        case VFX_CB_GETCUTSCENENAME:
            vfx_data->GetCutsceneName = func;
            break;
        case VFX_CB_REQUESTCUTSCENE:
            vfx_data->RequestCutscene = func;
            break;
        case VFX_CB_EDSTART:
            vfx_data->EnterEd = func;
            break;
        case VFX_CB_EDEXIT:
            vfx_data->ExitEd = func;
            break;
        case VFX_CB_GETNUMPARAMS:
            vfx_data->GetNumParams = func;
            break;
        case VFX_CB_GETPARAMINFO:
            vfx_data->GetParamInfo = func;
            break;
        case VFX_CB_GETNUMGAMEFUNCS:
            vfx_data->GetNumGameFuncs = func;
            break;
        case VFX_CB_GETGAMEFUNCINFO:
            vfx_data->GetGameFuncInfo = func;
            break;
        }
    }
}

// FUNCTION: BIONICLE 0x4cd7a0
void VFX_RegisterScene(NUGSCN *scene) {
    vfx_data->VFXSpecialScene = scene;
}

/* Sets up the system's memory from the level buffer. */
// FUNCTION: BIONICLE 0x4cd7c0
void VFX_Init(VARIPTR *buff, VARIPTR buffend, int count, int size, int editmode) {
    unsigned int mask;
    unsigned int space;
    unsigned int memsize;

    space = buffend.intaddr - buff->intaddr;
    numtl_vfx_alpha = NuMtlCreate(1);
    numtl_vfx_alpha->diffuse.r = 0.5f;
    numtl_vfx_alpha->diffuse.g = 0.5f;
    numtl_vfx_alpha->diffuse.b = 0.5f;
    numtl_vfx_alpha->attrib.cull = 2;
    numtl_vfx_alpha->attrib.zmode = 3;
    numtl_vfx_alpha->alpha = 1.0f;
    numtl_vfx_alpha->attrib.alpha = 1;
    numtl_vfx_alpha->K = -100;
    numtl_vfx_alpha->L = 0;
    numtl_vfx_alpha->attrib.only2d = 1;
    NuMtlUpdate(numtl_vfx_alpha);
    if (space > sizeof(VFX_DATA)) {
        buff->intaddr = (buff->intaddr + 15) & ~15;
        vfx_data = (VFX_DATA *)buff->voidptr;
        memset(vfx_data, 0, sizeof(VFX_DATA));
        space -= sizeof(VFX_DATA);
        buff->intaddr += sizeof(VFX_DATA);
    }
    mask = 15;
    memsize = NuMemBlkSize(size, count, mask);
    if (memsize < space) {
        buff->intaddr = (buff->intaddr + 15) & ~15;
        space -= memsize;
        vfx_data->icut_buffer_memblk = NuMemBlkCreateEx(size, count, mask, buff->voidptr);
        buff->intaddr += memsize;
        vfx_data->icut_buffer_size = size;
        vfx_data->icut_buffer_count = count;
        vfx_data->SpecialCount = 0;
    }
    vfx_data->notfound_start = vfx_data->notfound_buffer = NULL;
    vfx_data->flag_editmode = 0;
    if (space > 0x2800) {
        vfx_data->notfound_buffer = buff->s8;
        vfx_data->notfound_start = vfx_data->notfound_buffer;
        buff->intaddr += 0x2800;
    }
    vfx_data->flag_editmode = editmode;
}

/* Starts a new, empty VFX description (NULL if full or the name is taken). */
// FUNCTION: BIONICLE 0x4cd980
VFX_DESC *VFX_CreateEmpty(char *name) {
    VFX_DESC *newVFX;
    int i;

    if (vfx_data == NULL) {
        return NULL;
    }
    if (vfx_data->VFXCount < 150) {
        newVFX = &vfx_data->VFXList[vfx_data->VFXCount];
    } else {
        newVFX = NULL;
    }
    if (newVFX != NULL) {
        for (i = 0; i < vfx_data->VFXCount; i++) {
            if (NuStrICmp(name, vfx_data->VFXList[i].name) == 0) {
                return NULL;
            }
        }
        newVFX->key_count = 0;
        newVFX->duration = 0.0f;
        newVFX->flags = 0;
        NuStrNCpy(newVFX->name, name, 31);
        vfx_data->VFXCount++;
    }
    return newVFX;
}

/* Whether a special key uses a glass material (and flags the key). */
// FUNCTION: BIONICLE 0x4cda20
int VFX_CheckKeyForGlass(VFX_KEY *key) {
    int i;
    int mtls;
    NUMTL *mtl;
    NUHSPECIAL *obj;

    if (key != NULL) {
        key->flags &= ~VFX_KEY_FLAG_GLASS;
        if (key->type == VFX_SPECIAL) {
            obj = (NUHSPECIAL *)key->handle;
            if (obj != NULL) {
                mtls = NuSpecialNumMtls(obj);
                for (i = 0; i < mtls; i++) {
                    mtl = NuSpecialGetMtl(obj, i);
                    if (mtl != NULL && mtl->fxid == 0x82) {
                        key->flags |= VFX_KEY_FLAG_GLASS;
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
}

/* Finds (or adds) the special a name refers to, and a slot for its extra data. */
// FUNCTION: BIONICLE 0x4cda90
void FindVFXSpecialByName(char *name, NUHSPECIAL **obj, VFX_KEY_EXTRA_SPECIAL **extra) {
    int i;

    *obj = NULL;
    *extra = NULL;
    for (i = 0; i < vfx_data->SpecialCount; i++) {
        if (NuStrICmp(name, NuSpecialGetName(&vfx_data->Specials[i])) == 0) {
            *obj = &vfx_data->Specials[i];
            break;
        }
    }
    if (*obj == NULL && vfx_data->SpecialCount < 350) {
        *obj = &vfx_data->Specials[vfx_data->SpecialCount];
        vfx_data->SpecialCount++;
        NuSpecialFind(vfx_data->VFXSpecialScene, *obj, name, 0);
    }
    if (vfx_data->VFXExtraSpecialCount < 350) {
        *extra = &vfx_data->VFXExtraSpecials[vfx_data->VFXExtraSpecialCount];
        vfx_data->VFXExtraSpecialCount++;
    }
}

/* The script's commands (read by VFX_LoadData). */
// GLOBAL: BIONICLE 0x6082c0
static NUFPCOMJMP VFX_com[17] = {
    {"Begin", fnVFXBegin},
    {"Particle", fnVFXParticle},
    {"PART", fnVFXPART},
    {"SFX", fnVFXSoundFX},
    {"VFX", fnVFXVFX},
    {"Wait", fnVFXWait},
    {"WaitUntil", fnVFXWaitUntil},
    {"Move", fnVFXMove},
    {"MoveTo", fnVFXMoveTo},
    {"Matrix", fnVFXMatrix},
    {"Param", fnVFXParam},
    {"Cutscene", fnVFXCutscene},
    {"Special", fnVFXSpecial},
    {"Callback", fnVFXCallback},
    {"Flags", fnVFXKeyFlags},
    {"End", fnVFXEnd},
    {NULL, NULL},
};

/* Loads the VFX script: the descriptions, keys and extra specials are read at the end of
 * the buffer, then moved to the front (shrunk to size unless the editor wants room). */
// FUNCTION: BIONICLE 0x4cdb90
int VFX_LoadData(char *filename, VARIPTR *buff, VARIPTR buffend, int alloc_edit_space) {
    int j;
    int i;
    unsigned int size;
    unsigned int space;
    VARIPTR scratch;
    NUFPAR *fp;
    VFX_DESC *temp_VFX_list;
    VFX_KEY_EXTRA_SPECIAL *temp_VFXExtraSpecials;
    unsigned int extra_special_fixup_offset;

    if (vfx_data->flag_editmode) {
        alloc_edit_space = 1;
    }
    if (already_loaded != 0) {
        return 0;
    }
    vfx_data->VFXCount = 0;
    scratch = buffend;
    space = scratch.intaddr - buff->intaddr;
    if (space > 150 * sizeof(VFX_DESC) + 15) {
        scratch.intaddr = (scratch.intaddr - 150 * sizeof(VFX_DESC)) & ~15;
        space -= 150 * sizeof(VFX_DESC) + 15;
        vfx_data->VFXList = (VFX_DESC *)scratch.voidptr;
        memset(scratch.voidptr, 0, 150 * sizeof(VFX_DESC));
    }
    for (i = 0; i < 150; i++) {
        if (space > 32 * sizeof(VFX_KEY) + 15) {
            scratch.intaddr = (scratch.intaddr - 32 * sizeof(VFX_KEY)) & ~15;
            vfx_data->VFXList[i].key = (VFX_KEY *)scratch.voidptr;
            space = space - (32 * sizeof(VFX_KEY) + 15);
            memset(scratch.voidptr, 0, 32 * sizeof(VFX_KEY));
        }
    }
    if (space > 350 * sizeof(VFX_KEY_EXTRA_SPECIAL) + 15) {
        scratch.intaddr = (scratch.intaddr - 350 * sizeof(VFX_KEY_EXTRA_SPECIAL)) & ~15;
        vfx_data->VFXExtraSpecials = (VFX_KEY_EXTRA_SPECIAL *)scratch.voidptr;
        vfx_data->VFXExtraSpecialCount = 0;
        space -= 350 * sizeof(VFX_KEY_EXTRA_SPECIAL) + 15;
        memset(scratch.voidptr, 0, 350 * sizeof(VFX_KEY_EXTRA_SPECIAL));
    }
    fp = NuFParCreate(filename);
    if (fp != NULL) {
        NuFParPushCom(fp, VFX_com);
        while (NuFParGetLine(fp)) {
            NuFParGetWord(fp);
            if (fp->wbuff[0] != '\0') {
                NuFParInterpretWord(fp);
            }
        }
        NuFParDestroy(fp);
        temp_VFX_list = vfx_data->VFXList;
        temp_VFXExtraSpecials = vfx_data->VFXExtraSpecials;
        extra_special_fixup_offset = 0;
        if (alloc_edit_space) {
            size = 350 * sizeof(VFX_KEY_EXTRA_SPECIAL) + 15;
        } else {
            size = vfx_data->VFXExtraSpecialCount * sizeof(VFX_KEY_EXTRA_SPECIAL) + 15;
        }
        if (size < space) {
            buff->intaddr = (buff->intaddr + 15) & ~15;
            vfx_data->VFXExtraSpecials = (VFX_KEY_EXTRA_SPECIAL *)buff->voidptr;
            buff->intaddr += size - 15;
            space -= size;
            extra_special_fixup_offset = (unsigned int)temp_VFXExtraSpecials - (unsigned int)vfx_data->VFXExtraSpecials;
            NuMemMove(vfx_data->VFXExtraSpecials, temp_VFXExtraSpecials, size - 15);
        }
        size = alloc_edit_space ? 150 * sizeof(VFX_DESC) + 15 : vfx_data->VFXCount * sizeof(VFX_DESC) + 15;
        if (size < space) {
            buff->intaddr = (buff->intaddr + 15) & ~15;
            vfx_data->VFXList = (VFX_DESC *)buff->voidptr;
            space -= size;
            buff->intaddr += size - 15;
            NuMemMove(vfx_data->VFXList, temp_VFX_list, size - 15);
        }
        for (i = 0; i < (alloc_edit_space ? 150 : vfx_data->VFXCount); i++) {
            if (alloc_edit_space) {
                size = 32 * sizeof(VFX_KEY) + 15;
            } else {
                size = vfx_data->VFXList[i].key_count * sizeof(VFX_KEY) + 15;
            }
            if (size < space) {
                buff->intaddr = (buff->intaddr + 15) & ~15;
                vfx_data->VFXList[i].key = (VFX_KEY *)buff->voidptr;
                space -= size;
                buff->intaddr += size - 15;
                NuMemMove(vfx_data->VFXList[i].key, temp_VFX_list[i].key, size - 15);
                for (j = 0; j < vfx_data->VFXList[i].key_count; j++) {
                    if (vfx_data->VFXList[i].key[j].type == VFX_SPECIAL && vfx_data->VFXList[i].key[j].extra != NULL) {
                        vfx_data->VFXList[i].key[j].extra = (void *)((unsigned int)vfx_data->VFXList[i].key[j].extra - extra_special_fixup_offset);
                    }
                }
            }
        }
        already_loaded = 1;
        return 1;
    }
    vfx_data->VFXList = NULL;
    return 0;
}

/* The name of a cutscene the editor knows (NULL if not found). */
// FUNCTION: BIONICLE 0x4cdef0
char *VFX_GetCutsceneName(NUGCUTSCENE *cutscene) {
    NUGCUTSCENE *cut;
    char *testname;
    int count;
    int i;

    if (cutscene == NULL) {
        return NULL;
    }
    if (vfx_data->GetNumCutScenes == NULL) {
        return NULL;
    }
    if (vfx_data->GetCutSceneInfo == NULL) {
        return NULL;
    }
    cut = NULL;
    testname = NULL;
    count = vfx_data->GetNumCutScenes();
    for (i = 0; i < count; i++) {
        vfx_data->GetCutSceneInfo(i, &testname, &cut);
        if (cutscene == cut) {
            return testname;
        }
    }
    return NULL;
}

/* The name of a parameter the game registered. */
// FUNCTION: BIONICLE 0x4cdf70
char *VFX_GetParamName(float *param) {
    float *testparam;
    char *testname;
    int count;
    int i;

    if (param == NULL) {
        return NULL;
    }
    if (vfx_data->GetNumParams == NULL) {
        return NULL;
    }
    if (vfx_data->GetParamInfo == NULL) {
        return NULL;
    }
    testparam = NULL;
    testname = NULL;
    count = vfx_data->GetNumParams();
    for (i = 0; i < count; i++) {
        vfx_data->GetParamInfo(i, &testname, &testparam);
        if (param == testparam) {
            return testname;
        }
    }
    return NULL;
}

/* The name of a game callback the game registered. */
// FUNCTION: BIONICLE 0x4cdff0
char *VFX_GetGameFuncName(void *gamefunc) {
    vfxgamefunc *testfunc;
    char *testname;
    int count;
    int i;

    if (gamefunc == NULL) {
        return NULL;
    }
    if (vfx_data->GetNumGameFuncs == NULL) {
        return NULL;
    }
    if (vfx_data->GetGameFuncInfo == NULL) {
        return NULL;
    }
    testfunc = NULL;
    testname = NULL;
    count = vfx_data->GetNumGameFuncs();
    for (i = 0; i < count; i++) {
        vfx_data->GetGameFuncInfo(i, &testname, &testfunc);
        if (gamefunc == testfunc) {
            return testname;
        }
    }
    return NULL;
}

/* VuMtx's assignment (the PS2 does it with VU0 moves; PC goes through a temporary; name ours). */
static __inline void VuMtxAssign(NUMTX *this_, NUMTX *mIn) {
    _VUMTX tm0;

    NuMtxCopy(&tm0.m, mIn);
    NuMtxCopy(this_, &tm0.m);
}

/* Starts a VFX playing at a matrix; the handle, or -1 if there is no free slot. */
// FUNCTION: BIONICLE 0x4ce070
int VFX_Trigger(int vfx_id, NUMTX *mtx) {
    int j;
    int n;

    if (vfx_data != NULL && vfx_id >= 0 && vfx_id < vfx_data->VFXCount && vfx_data->VFXList[vfx_id].key_count > 0) {
        for (j = 0; j < 40; j++) {
            if (vfx_data->ActiveVFX[j].handle < 0) {
                vfx_data->ActiveVFX[j].handle = vfx_id;
                vfx_data->ActiveVFX[j].time = 0.0f;
                VuMtxAssign(&vfx_data->ActiveVFX[j].mtx, mtx);
                for (n = 0; n < 16; n++) {
                    vfx_data->ActiveVFX[j].debris[n] = -1;
                    vfx_data->ActiveVFX[j].debris_key[n] = -1;
                }
                for (n = 0; n < 16; n++) {
                    vfx_data->ActiveVFX[j].icut[n] = NULL;
                    vfx_data->ActiveVFX[j].icut_key[n] = -1;
                }
                vfx_data->ActiveVFX[j].is_playing = 1;
                vfx_data->ActiveVFX[j].is_persistent = 0;
                vfx_data->ActiveVFX[j].mtx_changed = 0;
                return j;
            }
        }
    }
    return -1;
}

/* Moves a playing VFX to a new matrix. */
// FUNCTION: BIONICLE 0x4ce1b0
void VFX_UpdateMtx(int id, NUMTX *mtx) {
    if (vfx_data != NULL && vfx_data->ActiveVFX[id].handle >= 0) {
        VuMtxAssign(&vfx_data->ActiveVFX[id].mtx, mtx);
        vfx_data->ActiveVFX[id].is_persistent = 1;
        vfx_data->ActiveVFX[id].mtx_changed = 1;
        vfx_data->ActiveVFX[id].frames_since_last_touched = 0;
    }
}

/* Moves a playing VFX by an offset. */
// FUNCTION: BIONICLE 0x4ce230
void VFX_OffsetPos(int id, NUVEC *pos) {
    _VUVEC vIn;
    NUVEC *v1;

    if (vfx_data != NULL && vfx_data->ActiveVFX[id].handle >= 0) {
        vIn.v = *pos;
        v1 = NUMTX_GET_ROW_VEC(&vfx_data->ActiveVFX[id].mtx, 3);
        v1->x += vIn.v.x;
        v1->y += vIn.v.y;
        v1->z += vIn.v.z;
        vfx_data->ActiveVFX[id].is_persistent = 1;
        vfx_data->ActiveVFX[id].mtx_changed = 1;
        vfx_data->ActiveVFX[id].frames_since_last_touched = 0;
    }
}

// FUNCTION: BIONICLE 0x4ce2e0
void VFX_GetMtx(int id, NUMTX *mtx) {
    if (vfx_data != NULL && vfx_data->ActiveVFX[id].handle >= 0) {
        NuMtxCopy(mtx, &vfx_data->ActiveVFX[id].mtx);
    }
}

// FUNCTION: BIONICLE 0x4ce310
int VFX_IsPlaying(int id) {
    if (id < 0) {
        return 0;
    }
    return vfx_data->ActiveVFX[id].is_playing;
}

/* Stops a playing VFX and frees what it was using. */
// FUNCTION: BIONICLE 0x4ce340
void VFX_Stop(int id) {
    int i;

    if (id >= 0 && vfx_data->ActiveVFX[id].handle >= 0) {
        for (i = 0; i < 16; i++) {
            if (vfx_data->ActiveVFX[id].debris[i] >= 0) {
                DebFreeInstantly(&vfx_data->ActiveVFX[id].debris[i]);
                vfx_data->ActiveVFX[id].debris[i] = -1;
            }
        }
        for (i = 0; i < 16; i++) {
            if (vfx_data->ActiveVFX[id].icut[i] != NULL) {
                instNuGCutSceneDestroy(vfx_data->ActiveVFX[id].icut[i]);
                NuMemBlkFree(vfx_data->icut_buffer_memblk, vfx_data->ActiveVFX[id].icut[i]);
                vfx_data->ActiveVFX[id].icut[i] = NULL;
                vfx_data->ActiveVFX[id].icut_key[i] = -1;
            }
        }
        for (i = 0; i < 16; i++) {
            if (vfx_data->ActiveVFX[id].part[i] >= 0) {
                RemovePARTEffect(vfx_data->ActiveVFX[id].part[i]);
                vfx_data->ActiveVFX[id].part[i] = -1;
            }
        }
        for (i = 0; i < 16; i++) {
            if (vfx_data->ActiveVFX[id].special[i] != NULL) {
                vfx_data->ActiveVFX[id].special[i] = NULL;
                vfx_data->ActiveVFX[id].special_key[i] = -1;
            }
        }
        vfx_data->ActiveVFX[id].is_playing = 0;
    }
}

// FUNCTION: BIONICLE 0x4ce480
int VFX_GetCount(void) {
    if (vfx_data == NULL) {
        return 0;
    }
    return vfx_data->VFXCount;
}

// FUNCTION: BIONICLE 0x4ce490
char *VFX_GetName(int id) {
    if (vfx_data != NULL && id < vfx_data->VFXCount) {
        return vfx_data->VFXList[id].name;
    }
    return NULL;
}

/* The description of a VFX by its number. */
// FUNCTION: BIONICLE 0x4ce4c0
VFX_DESC *VFX_GetByNum(int id) {
    if (vfx_data != NULL && id < vfx_data->VFXCount) {
        return &vfx_data->VFXList[id];
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4ce4f0
int VFX_GetByName(char *vfx_name) {
    int i;

    if (vfx_data == NULL) {
        return -1;
    }
    if (vfx_name != NULL) {
        for (i = 0; i < vfx_data->VFXCount; i++) {
            if (NuStrICmp(vfx_name, vfx_data->VFXList[i].name) == 0) {
                return i;
            }
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4ce550
instNUGCUTSCENE *VFX_GetIcut(int handle, int slot) {
    if (handle >= 0 && slot >= 0 && slot <= 16) {
        return vfx_data->ActiveVFX[handle].icut[slot];
    }
    return NULL;
}

/* Draws the VFX debug box: how many VFX are playing, how many look stuck, and the debris
 * key and chunk use. */
// FUNCTION: BIONICLE 0x4ce580
static void VFX_DrawDebug(void) {
    char txt[128];
    int vfx_playing;
    int long_playing;
    int i;

    if (vfx_debug != 0 && editing_vfx_timeline == 0) {
        vfx_playing = 0;
        long_playing = 0;
        NuRndrRect2di(480, 880, 3200, 680, 0x60180000, numtl_vfx_alpha);
        NuRndrLineRect2di(480, 880, 3200, 680, 0xff800000, numtl_defaultmtl2d);
        NuQFntPushPrintMode(2);
        NuQFntPushCoordinateSystem(1);
        NuQFntSet(vfx_qfont);
        NuQFntSetScale(vfx_qfont, 1.0f, 1.0f);
        NuQFntSetColour(vfx_qfont, 0x80808080);
        for (i = 0; i < 40; i++) {
            if (vfx_data->ActiveVFX[i].is_playing && vfx_data->ActiveVFX[i].handle != -1) {
                vfx_playing++;
                if (vfx_data->ActiveVFX[i].time > 10.0f) {
                    long_playing++;
                }
            }
        }
        // STRING: BIONICLE 0x5da1c4
        sprintf(txt, "VFX playing = %d", vfx_playing);
        NuQFntPrintEx(vfx_qfont, 480, 1040, 0, txt);
        // STRING: BIONICLE 0x5da1b4
        sprintf(txt, "VFX stuck? = %d", long_playing);
        NuQFntPrintEx(vfx_qfont, 480, 1200, 0, txt);
        // STRING: BIONICLE 0x5da19c
        sprintf(txt, "Used ptl keys = %d/%d", freedebkeyptr, maxdebkeys);
        NuQFntPrintEx(vfx_qfont, 480, 1360, 0, txt);
        // STRING: BIONICLE 0x5da184
        sprintf(txt, "Used ptl chunks = %d/%d", freedebchkptr, debrischunks);
        NuQFntPrintEx(vfx_qfont, 480, 1520, 0, txt);
    }
}


// FUNCTION: BIONICLE 0x4ce8c0
int VFX_UsingEditor(void) {
    return editing_vfx_timeline;
}

// FUNCTION: BIONICLE 0x4ce8d0
int VFX_DisableLevelDrawRequested(void) {
    return disable_level_draw;
}

// FUNCTION: BIONICLE 0x4ce8e0
static void fnVFXBegin(NUFPAR *fp) {
    NuFParGetWord(fp);
    pVFX = VFX_CreateEmpty(fp->wbuff);
    NuMtxCopy(&tempmtx, &numtx_identity);
}

// FUNCTION: BIONICLE 0x4ce910
static void fnVFXVFX(NUFPAR *fp) {
    int id;
    int num;

    if (pVFX != NULL && pVFX->key_count < 32) {
        NuFParGetWord(fp);
        id = VFX_GetByName(fp->wbuff);
        num = NuFParGetInt(fp);
        if (id < 0) {
            id = num;
        }
        pVFX->key[pVFX->key_count].type = VFX_VFX;
        pVFX->key[pVFX->key_count].handle = id;
        pVFX->key[pVFX->key_count].parameter1 = 0.0f;
        pVFX->key[pVFX->key_count].time = pVFX->duration;
        NuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
        pVFX->key[pVFX->key_count].flags = tempflags;
        pVFX->key[pVFX->key_count].notfound = NULL;
        pVFX->key_count++;
        tempflags = 0;
    }
}

// FUNCTION: BIONICLE 0x4ce9e0
static void fnVFXSpecial(NUFPAR *fp) {
    char txt[64];
    NUHSPECIAL *obj;
    VFX_KEY_EXTRA_SPECIAL *extra;

    if (vfx_data != NULL && pVFX != NULL && pVFX->key_count < 32) {
        NuFParGetWord(fp);
        NuStrCpy(txt, fp->wbuff);
        obj = NULL;
        extra = NULL;
        FindVFXSpecialByName(txt, &obj, &extra);
        pVFX->key[pVFX->key_count].type = VFX_SPECIAL;
        pVFX->key[pVFX->key_count].handle = (int)obj;
        pVFX->key[pVFX->key_count].time = pVFX->duration;
        NuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
        pVFX->key[pVFX->key_count].flags = tempflags;
        pVFX->key[pVFX->key_count].parameter1 = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].fadein = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].fadeout = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].alpha = NuFParGetFloat(fp);
        pVFX->key[pVFX->key_count].notfound = NULL;
        if (NuSpecialExistsFn(obj) == 0) {
            pVFX->key[pVFX->key_count].notfound = AddNotFoundString(txt);
        }
        pVFX->key[pVFX->key_count].extra = extra;
        if (extra != NULL) {
            memset(extra, 0, sizeof(VFX_KEY_EXTRA_SPECIAL));
            extra->scale_start = NuFParGetFloat(fp);
            extra->scale_end = NuFParGetFloat(fp);
            extra->rot_x_start = NuFParGetFloat(fp);
            extra->rot_x_end = NuFParGetFloat(fp);
            extra->rot_y_start = NuFParGetFloat(fp);
            extra->rot_y_end = NuFParGetFloat(fp);
            extra->rot_z_start = NuFParGetFloat(fp);
            extra->rot_z_end = NuFParGetFloat(fp);
            extra->move_x_start = NuFParGetFloat(fp);
            extra->move_x_end = NuFParGetFloat(fp);
            extra->move_y_start = NuFParGetFloat(fp);
            extra->move_y_end = NuFParGetFloat(fp);
            extra->move_z_start = NuFParGetFloat(fp);
            extra->move_z_end = NuFParGetFloat(fp);
            extra->scale_x_start = NuFParGetFloat(fp);
            extra->scale_x_end = NuFParGetFloat(fp);
            extra->scale_y_start = NuFParGetFloat(fp);
            extra->scale_y_end = NuFParGetFloat(fp);
            extra->scale_z_start = NuFParGetFloat(fp);
            extra->scale_z_end = NuFParGetFloat(fp);
            if (extra->scale_start == 0.0f) {
                extra->scale_start = 1.0f;
            }
            if (extra->scale_end == 0.0f) {
                extra->scale_end = 1.0f;
            }
            if (extra->scale_x_start == 0.0f) {
                extra->scale_x_start = 1.0f;
            }
            if (extra->scale_x_end == 0.0f) {
                extra->scale_x_end = 1.0f;
            }
            if (extra->scale_y_start == 0.0f) {
                extra->scale_y_start = 1.0f;
            }
            if (extra->scale_y_end == 0.0f) {
                extra->scale_y_end = 1.0f;
            }
            if (extra->scale_z_start == 0.0f) {
                extra->scale_z_start = 1.0f;
            }
            if (extra->scale_z_end == 0.0f) {
                extra->scale_z_end = 1.0f;
            }
        }
        if (pVFX->key[pVFX->key_count].parameter1 == 0.0f) {
            pVFX->key[pVFX->key_count].parameter1 = 1.0f;
        }
        if (pVFX->key[pVFX->key_count].alpha == 0.0f) {
            pVFX->key[pVFX->key_count].alpha = 1.0f;
        }
        VFX_CheckKeyForGlass(&pVFX->key[pVFX->key_count]);
        pVFX->key_count++;
        tempflags = 0;
    }
}


/* The name a key refers to (the "not found" name if the thing doesn't exist). */
// FUNCTION: BIONICLE 0x4ced60
char *VFX_GetKeyName(VFX_KEY *key) {
    char *name = NULL;

    if (key == NULL) {
        return NULL;
    }
    switch (key->type) {
    case VFX_PARTICLE:
        name = DebrisGetName(key->handle);
        break;
    case VFX_PART:
        name = GetPartName(key->handle);
        break;
    case VFX_SFX:
        name = GetSfxName(key->handle);
        break;
    case VFX_VFX:
        name = VFX_GetName(key->handle);
        break;
    case VFX_CUTSCENE:
        if (key->CutId != 0 && key->handle != 0) {
            name = FindCutSceneNameById(key->CutId);
        } else {
            name = VFX_GetCutsceneName((NUGCUTSCENE *)key->handle);
        }
        break;
    case VFX_SPECIAL:
        name = NuSpecialGetName((NUHSPECIAL *)key->handle);
        break;
    case VFX_PARAM:
        name = VFX_GetParamName((float *)key->handle);
        break;
    case VFX_CALLBACK:
        name = VFX_GetGameFuncName((void *)key->handle);
        break;
    }
    if (name == NULL) {
        name = key->notfound;
    }
    return name;
}

/* Writes the VFX script (a text file; the previous one is kept as .bak). */
// FUNCTION: BIONICLE 0x4cee20
int VFX_SaveData(char *filename) {
    char txt[512];
    NUFILE fh;
    int j;
    int i;
    _VUMTX m;
    float *extra;

    if (NULL == vfx_data) {
        return 0;
    }
    if (NuFileExists(filename)) {
        // STRING: BIONICLE 0x5da54c
        sprintf(txt, "%s.bak", filename);
        NuFileRename(txt, filename);
    }
    fh = NuFileOpen(filename, NUFILE_WRITE);
    if (fh < 0) {
        return 0;
    }
        // STRING: BIONICLE 0x5da518
        NuStrCpy(txt, "; VFX data file\r\n; ----------------\r\n;\r\n; USAGE:\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
        // STRING: BIONICLE 0x5da4c8
        NuStrCpy(txt, "; Particle \"name\"\tTrigger particle effect (Particle names are CASE SENSITIVE)\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
        // STRING: BIONICLE 0x5da49c
        NuStrCpy(txt, "; SFX \"name\"\t\tTrigger sound effect\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
        // STRING: BIONICLE 0x5da474
        NuStrCpy(txt, "; Cutscene \"name\"\tTrigger cutscene\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
        // STRING: BIONICLE 0x5da410
        NuStrCpy(txt, "; Param\t\"name\" n\tSet global game parameter to n (it will blend smoothly during \"wait\" commands)\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
        // STRING: BIONICLE 0x5da3e4
        NuStrCpy(txt, "; Move x y z\t\tMove origin of effect\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
        // STRING: BIONICLE 0x5da3c4
        NuStrCpy(txt, "; Wait n\t\tDelay for n seconds\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
        // STRING: BIONICLE 0x5cd0d4
        NuStrCpy(txt, "\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
    for (i = 0; i < vfx_data->VFXCount; i++) {
        // STRING: BIONICLE 0x5da3b8
        sprintf(txt, "BEGIN\t%s\r\n", vfx_data->VFXList[i].name);
        NuFileWrite(fh, txt, NuStrLen(txt));
        for (j = 0; j < vfx_data->VFXList[i].key_count; j++) {
            // STRING: BIONICLE 0x5da3a4
            sprintf(txt, "\tWaitUntil\t%.02f\r\n", vfx_data->VFXList[i].key[j].time);
            NuFileWrite(fh, txt, NuStrLen(txt));
            m.m._00 = vfx_data->VFXList[i].key[j].mtx._00;
            m.m._02 = vfx_data->VFXList[i].key[j].mtx._02;
            m.m._01 = vfx_data->VFXList[i].key[j].mtx._01;
            m.m._10 = vfx_data->VFXList[i].key[j].mtx._10;
            m.m._11 = vfx_data->VFXList[i].key[j].mtx._11;
            m.m._03 = vfx_data->VFXList[i].key[j].mtx._03;
            m.m._13 = vfx_data->VFXList[i].key[j].mtx._13;
            m.m._12 = vfx_data->VFXList[i].key[j].mtx._12;
            m.m._21 = vfx_data->VFXList[i].key[j].mtx._21;
            m.m._20 = vfx_data->VFXList[i].key[j].mtx._20;
            m.m._23 = vfx_data->VFXList[i].key[j].mtx._23;
            m.m._22 = vfx_data->VFXList[i].key[j].mtx._22;
            m.m._31 = vfx_data->VFXList[i].key[j].mtx._31;
            m.m._30 = vfx_data->VFXList[i].key[j].mtx._30;
            m.m._32 = vfx_data->VFXList[i].key[j].mtx._32;
            m.m._33 = vfx_data->VFXList[i].key[j].mtx._33;
            // STRING: BIONICLE 0x5da338
            sprintf(txt, "\tMatrix\t\t%.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f \r\n", m.m._00, m.m._01, m.m._02, m.m._03, m.m._10, m.m._11, m.m._12, m.m._13, m.m._20, m.m._21, m.m._22, m.m._23, m.m._30, m.m._31, m.m._32, m.m._33);
            NuFileWrite(fh, txt, NuStrLen(txt));
            if (vfx_data->VFXList[i].key[j].flags != 0) {
                // STRING: BIONICLE 0x5da328
                sprintf(txt, "\tFlags\t%d\r\n", vfx_data->VFXList[i].key[j].flags);
                NuFileWrite(fh, txt, NuStrLen(txt));
            }
            switch (vfx_data->VFXList[i].key[j].type) {
            case VFX_PARTICLE:
                // STRING: BIONICLE 0x5da310
                sprintf(txt, "\tParticle\t\"%s\"\t%d\t%d\r\n", VFX_GetKeyName(&vfx_data->VFXList[i].key[j]), (int)vfx_data->VFXList[i].key[j].parameter1, vfx_data->VFXList[i].key[j].priority);
                NuFileWrite(fh, txt, NuStrLen(txt));
                break;
            case VFX_PART:
                // STRING: BIONICLE 0x5da300
                sprintf(txt, "\tPART\t\"%s\"\t%d\r\n", VFX_GetKeyName(&vfx_data->VFXList[i].key[j]), (int)vfx_data->VFXList[i].key[j].parameter1);
                NuFileWrite(fh, txt, NuStrLen(txt));
                break;
            case VFX_SFX:
                // STRING: BIONICLE 0x5da2ec
                sprintf(txt, "\tSfx\t\t\"%s\"\t%.02f\r\n", VFX_GetKeyName(&vfx_data->VFXList[i].key[j]), vfx_data->VFXList[i].key[j].parameter1);
                NuFileWrite(fh, txt, NuStrLen(txt));
                break;
            case VFX_VFX:
                // STRING: BIONICLE 0x5da2dc
                sprintf(txt, "\tVfx\t\t\"%s\"\t%d\r\n", VFX_GetKeyName(&vfx_data->VFXList[i].key[j]), vfx_data->VFXList[i].key[j].handle);
                NuFileWrite(fh, txt, NuStrLen(txt));
                break;
            case VFX_CUTSCENE:
                // STRING: BIONICLE 0x5da2b4
                sprintf(txt, "\tCutscene\t\"%s\"\t%d %.02f %.02f %.02f\r\n", FindCutSceneNameById(vfx_data->VFXList[i].key[j].CutId), (int)vfx_data->VFXList[i].key[j].parameter1, vfx_data->VFXList[i].key[j].fadein, vfx_data->VFXList[i].key[j].fadeout, vfx_data->VFXList[i].key[j].alpha);
                NuFileWrite(fh, txt, NuStrLen(txt));
                break;
            case VFX_SPECIAL:
                // STRING: BIONICLE 0x5da28c
                sprintf(txt, "\tSpecial\t\"%s\"\t%.02f %.02f %.02f %.02f", VFX_GetKeyName(&vfx_data->VFXList[i].key[j]), vfx_data->VFXList[i].key[j].parameter1, vfx_data->VFXList[i].key[j].fadein, vfx_data->VFXList[i].key[j].fadeout, vfx_data->VFXList[i].key[j].alpha);
                NuFileWrite(fh, txt, NuStrLen(txt));
                extra = (float *)vfx_data->VFXList[i].key[j].extra;
                if (NULL != extra) {
                    // STRING: BIONICLE 0x5da210
                    sprintf(txt, " %.02f %.02f %.01f %.01f %.01f %.01f %.01f %.01f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f %.02f\r\n", extra[0], extra[1], extra[2], extra[3], extra[4], extra[5], extra[6], extra[7], extra[8], extra[9], extra[10], extra[11], extra[12], extra[13], extra[14], extra[15], extra[16], extra[17], extra[18], extra[19]);
                } else {
                    NuStrCpy(txt, "\r\n");
                }
                NuFileWrite(fh, txt, NuStrLen(txt));
                break;
            case VFX_PARAM:
                // STRING: BIONICLE 0x5da1f8
                sprintf(txt, "\tParam\t\t\"%s\"\t%.02f\r\n", VFX_GetKeyName(&vfx_data->VFXList[i].key[j]), vfx_data->VFXList[i].key[j].parameter1);
                NuFileWrite(fh, txt, NuStrLen(txt));
                break;
            case VFX_CALLBACK:
                // STRING: BIONICLE 0x5da1e0
                sprintf(txt, "\tCallback\t\t\"%s\"\t%.02f\r\n", VFX_GetKeyName(&vfx_data->VFXList[i].key[j]), vfx_data->VFXList[i].key[j].parameter1);
                NuFileWrite(fh, txt, NuStrLen(txt));
                break;
            }
        }
        // STRING: BIONICLE 0x5da1d8
        NuStrCpy(txt, "END\r\n\r\n");
        NuFileWrite(fh, txt, NuStrLen(txt));
    }
    NuFileClose(fh);
    return 1;
}

/* VFX_Trigger by name (a C++ overload on the PS2; name ours). */
// FUNCTION: BIONICLE 0x4cf640
int VFX_TriggerByName(char *vfx_name, NUMTX *mtx) {
    int i;

    if (vfx_data == NULL) {
        return -1;
    }
    if (vfx_name != NULL) {
        for (i = 0; i < vfx_data->VFXCount; i++) {
            if (NuStrICmp(vfx_name, vfx_data->VFXList[i].name) == 0) {
                return VFX_Trigger(i, mtx);
            }
        }
    }
    return -1;
}

/* Turns a matrix to face the camera, keeping its scale and position. */
// FUNCTION: BIONICLE 0x4cf6a0
void VFX_RotateMtxToFaceOn(NUMTX *pmtx) {
    _VUVEC pos;
    _VUVEC scale;
    _VUVEC look;
    NUVEC4 *r1;
    NUVEC4 *r2;
    NUVEC4 *r3;

    if (pmtx != NULL && vfx_face_on) {
        pos.x = pmtx->_30;
        pos.y = pmtx->_31;
        pos.z = pmtx->_32;
        pos.w = pmtx->_33;
        scale.x = VuVecMagnitude(&pmtx->_00);
        r1 = (NUVEC4 *)&pmtx->_10;
        scale.y = VuVecMagnitude(r1);
        r2 = (NUVEC4 *)&pmtx->_20;
        scale.z = VuVecMagnitude(r2);
        NuMtxCopy(pmtx, &numtx_identity);
        look.x = global_camera.mtx._30;
        look.y = global_camera.mtx._31;
        look.z = global_camera.mtx._32;
        look.x = look.x - pos.x;
        look.y = look.y - pos.y;
        look.w = 1.0f;
        look.z = look.z - pos.z;
        NuVecNorm((NUVEC *)&look, (NUVEC *)&look);
        look.w = 1.0f;
        *(_VUVEC *)r2 = look;
        *(_VUVEC *)r1 = *(_VUVEC *)&vfx_up;
        NuVecCross((NUVEC *)pmtx, (NUVEC *)r1, (NUVEC *)r2);
        NuVecNorm((NUVEC *)pmtx, (NUVEC *)pmtx);
        pmtx->_03 = 1.0f;
        NuVecCross((NUVEC *)r1, (NUVEC *)r2, (NUVEC *)pmtx);
        NuVecNorm((NUVEC *)r1, (NUVEC *)r1);
        r1->w = 1.0f;
        pmtx->_00 = scale.x * pmtx->_00;
        pmtx->_01 = scale.x * pmtx->_01;
        pmtx->_02 = scale.x * pmtx->_02;
        r1->x = scale.y * r1->x;
        r1->y = scale.y * r1->y;
        r1->z = scale.y * r1->z;
        r2->x = scale.z * r2->x;
        r2->y = scale.z * r2->y;
        r2->z = scale.z * r2->z;
        pmtx->_33 = 1.0f;
        r3 = (NUVEC4 *)&pmtx->_30;
        pmtx->_30 = 0.0f;
        pmtx->_31 = 0.0f;
        pmtx->_32 = 0.0f;
        pmtx->_03 = 0.0f;
        pmtx->_13 = 0.0f;
        pmtx->_23 = 0.0f;
        *(_VUVEC *)r3 = pos;
    }
}

/* Stops a VFX and frees its slot. */
// FUNCTION: BIONICLE 0x4cf880
__inline void VFX_Release(int id) {
    VFX_INSTANCE *ivfx;

    if (id >= 0 && vfx_data->ActiveVFX[id].handle >= 0) {
        VFX_Stop(id);
        ivfx = &vfx_data->ActiveVFX[id];
        ivfx->handle = -1;
        ivfx->time = 0.0f;
        NuMtxCopy(&ivfx->mtx, &numtx_identity);
    }
}

/* Stops every playing VFX. */
// FUNCTION: BIONICLE 0x4cf8e0
void VFX_Reset(void) {
    int i;

    if (vfx_data != NULL) {
        for (i = 0; i < 40; i++) {
            VFX_Release(i);
        }
    }
}

/* Called when a cutscene is freed: stops the VFX that use it and clears the keys' handles. */
// FUNCTION: BIONICLE 0x4d09b0
char VFX_CutsceneUnloaded(char *name, NUGCUTSCENE *cut) {
    char ret = 0;
    int cutid;
    int i;
    int j;
    int k;

    if (name == NULL) {
        return 0;
    }
    cutid = FindCutSceneID(name);
    for (i = 0; i < vfx_data->VFXCount; i++) {
        for (j = 0; j < vfx_data->VFXList[i].key_count; j++) {
            if (vfx_data->VFXList[i].key[j].type == VFX_CUTSCENE && vfx_data->VFXList[i].key[j].CutId == cutid) {
                for (k = 0; k < 40; k++) {
                    if (vfx_data->ActiveVFX[k].handle == i) {
                        if (vfx_data->ActiveVFX[k].is_persistent) {
                            VFX_Stop(k);
                        } else {
                            VFX_Release(k);
                        }
                    }
                }
                vfx_data->VFXList[i].key[j].flags &= ~VFX_KEY_FLAG_REQUESTED;
                vfx_data->VFXList[i].key[j].handle = 0;
                ret = 1;
            }
        }
    }
    return ret;
}

/* NuMtxCopy expanded in place (the original's debris and part arms copy element by element). */
#define MTX_COPY_INLINE(d, s) \
    ((d)._00 = (s)._00, (d)._01 = (s)._01, (d)._02 = (s)._02, (d)._03 = (s)._03, (d)._10 = (s)._10, (d)._11 = (s)._11, \
     (d)._12 = (s)._12, (d)._13 = (s)._13, (d)._20 = (s)._20, (d)._21 = (s)._21, (d)._22 = (s)._22, (d)._23 = (s)._23, \
     (d)._30 = (s)._30, (d)._31 = (s)._31, (d)._32 = (s)._32, (d)._33 = (s)._33)

/* VFX_Release as the update loop inlines it (the identity copy expanded, not called). */
static __forceinline void VFX_ReleaseInl(int id) {
    VFX_INSTANCE *ivfx;

    if (id >= 0 && vfx_data->ActiveVFX[id].handle >= 0) {
        VFX_Stop(id);
        ivfx = &vfx_data->ActiveVFX[id];
        ivfx->handle = -1;
        ivfx->time = 0.0f;
        MTX_COPY_INLINE(ivfx->mtx, numtx_identity);
    }
}

/* Updates the playing VFX: fades and moves their cutscenes, particles and parts, ends the keys
 * that have run out and releases the VFX that have finished. */
// FUNCTION: BIONICLE 0x4cf950
void VFX_UpdateSystems(float dt) {
    int j;
    int i;
    NUMTX md;
    int still_playing;
    float fadein;
    float fadeout;
    VFX_INSTANCE *ivfx;
    VFX_KEY *tkey;
    NUMTX mc;
    NUMTX m;
    _VUMTX tc;
    _VUMTX td;
    NUMTX mp;
    _VUMTX tp;
    float time_passed;

    for (i = 0; 40 > i; i++) {
        ivfx = &vfx_data->ActiveVFX[i];
        still_playing = 0;
        if (ivfx != NULL && ivfx->is_playing && ivfx->handle >= 0) {
            for (j = 0; j < 16; j++) {
                if (ivfx->icut[j] != NULL) {
                    if (ivfx->icut_key[j] >= 0) {
                        time_passed = ivfx->time - vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].time;
                        if (vfx_data->VFXList[ivfx->handle].key[ivfx->icut_key[j]].fadein > 0.0001f) {
                            fadein = vfx_data->VFXList[ivfx->handle].key[ivfx->icut_key[j]].fadein;
                        } else {
                            fadein = 0.0001f;
                        }
                        if (vfx_data->VFXList[ivfx->handle].key[ivfx->icut_key[j]].fadeout > 0.0001f) {
                            fadeout = vfx_data->VFXList[ivfx->handle].key[ivfx->icut_key[j]].fadeout;
                        } else {
                            fadeout = 0.0001f;
                        }
                        time_passed = time_passed / fadein;
                        ivfx->icut[j]->alpha = time_passed < 1.0f ? time_passed : 1.0f;
                        ivfx->icut[j]->alpha = instNuGCutSceneTimeLeft(vfx_data->ActiveVFX[i].icut[j]) / fadeout < ivfx->icut[j]->alpha ? instNuGCutSceneTimeLeft(vfx_data->ActiveVFX[i].icut[j]) / fadeout : ivfx->icut[j]->alpha;
                        ivfx->icut[j]->alpha = vfx_data->VFXList[ivfx->handle].key[ivfx->icut_key[j]].alpha * ivfx->icut[j]->alpha;
                    }
                    if (instNuGCutSceneIsFinished(ivfx->icut[j])) {
                        instNuGCutSceneDestroy(ivfx->icut[j]);
                        NuMemBlkFree(vfx_data->icut_buffer_memblk, ivfx->icut[j]);
                        ivfx->icut[j] = NULL;
                        ivfx->icut_key[j] = -1;
                    } else {
                        tkey = &vfx_data->VFXList[ivfx->handle].key[ivfx->icut_key[j]];
                        if (ivfx->mtx_changed || (tkey->flags & VFX_KEY_FLAG_FACEON) || editing_vfx_timeline != 0) {
                            VuMtxMult(&mc, &tkey->mtx, &ivfx->mtx);
                            tc.m = mc;
                            NuMtxCopy(&m, &tc.m);
                            if (tkey->flags & VFX_KEY_FLAG_FACEON) {
                                VFX_RotateMtxToFaceOn(&m);
                            }
                            instNuGCutSceneSetMtx(ivfx->icut[j], &m);
                        }
                        still_playing = 1;
                    }
                }
            }
            for (j = 0; j < 16; j++) {
                if (ivfx->special[j] != NULL && ivfx->special_key[j] >= 0) {
                    if (vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].parameter1 <
                        (float)(ivfx->time - vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].time)) {
                        ivfx->special_key[j] = -1;
                        ivfx->special[j] = NULL;
                    }
                    still_playing = 1;
                }
            }
            for (j = 0; j < 16; j++) {
                if (ivfx->debris[j] >= 0) {
                    tkey = &vfx_data->VFXList[ivfx->handle].key[ivfx->debris_key[j]];
                    if (tkey->time + 0.2f < ivfx->time || (ivfx->time < tkey->time && tkey->time > 0.2f)) {
                        if (DebrisGetParticleCount(ivfx->debris[j]) == 0) {
                            DebFreeInstantly(&ivfx->debris[j]);
                            ivfx->debris[j] = -1;
                            continue;
                        }
                    }
                    if (ivfx->mtx_changed) {
                        VuMtxMult(&md, &vfx_data->VFXList[ivfx->handle].key[ivfx->debris_key[j]].mtx, &ivfx->mtx);
                        td.m = md;
                        MTX_COPY_INLINE(m, td.m);
                        DebrisPosOrientationMtx(ivfx->debris[j], &m);
                    }
                    still_playing = 1;
                }
            }
            for (j = 0; j < 16; j++) {
                if (ivfx->part[j] >= 0) {
                    float part_time;
                    tkey = &vfx_data->VFXList[ivfx->handle].key[ivfx->part_key[j]];
                    if (PARTGetTotalOffTime(tkey->handle) != 0.0f || still_playing) {
                        part_time = ivfx->time;
                        if (part_time > PARTGetTotalOnTime(tkey->handle) + tkey->time) {
                            RemovePARTEffect(ivfx->part[j]);
                            ivfx->part[j] = -1;
                        } else {
                            if (ivfx->mtx_changed) {
                                VuMtxMult(&mp, &vfx_data->VFXList[ivfx->handle].key[ivfx->part_key[j]].mtx, &ivfx->mtx);
                                tp.m = mp;
                                MTX_COPY_INLINE(m, tp.m);
                                PARTEmitterPos(ivfx->part[j], m._30, m._31, m._32);
                            }
                            still_playing = 1;
                        }
                    } else {
                        RemovePARTEffect(ivfx->part[j]);
                        ivfx->part[j] = -1;
                    }
                }
            }
            if (!still_playing) {
                if (ivfx->time > vfx_data->VFXList[ivfx->handle].duration) {
                    if (editing_vfx_timeline == 0 || !(vfx_data->VFXList[ivfx->handle].flags & VFX_FLAG_LOOPING) ||
                        editing_vfx != &vfx_data->VFXList[ivfx->handle]) {
                        if (ivfx->is_persistent) {
                            VFX_Stop(i);
                        } else {
                            VFX_ReleaseInl(i);
                        }
                    } else if (1.2f * vfx_data->VFXList[ivfx->handle].duration < ivfx->time) {
                        ivfx->time = 0.0f;
                    }
                }
            }
            if (ivfx->is_persistent) {
                if (vfx_data->failsafe_timeout != 0) {
                    if (ivfx->frames_since_last_touched++ > vfx_data->failsafe_timeout) {
                        VFX_ReleaseInl(i);
                    }
                }
            }
            ivfx->mtx_changed = 0;
        }
    }
}

/* Starts the keys of every playing VFX that fall inside this frame, then updates the playing keys. */
// FUNCTION: BIONICLE 0x4d0b10
void VFX_Process(float dt) {
    int deb;
    instNUGCUTSCENE *newcut;
    int i;
    int j;
    int ic;
    NUMTX m;
    NUMTX m2;
    _VUMTX tm0;
    VFX_DESC *vfx;
    VARIPTR icut_ptr;
    char *icut_name;
    NUGCUTSCENE *cutscene;
    float duration;

    if (vfx_data != NULL) {
        for (i = 0; i < 40; i++) {
            if (vfx_data->ActiveVFX[i].is_playing && vfx_data->ActiveVFX[i].handle != -1) {
                vfx = &vfx_data->VFXList[vfx_data->ActiveVFX[i].handle];
                if (vfx != NULL) {
                    for (j = 0; j < vfx->key_count; j++) {
                        if ((editing_vfx_timeline == 0 || !(vfx->key[j].flags & VFX_KEY_FLAG_HIDE)) &&
                            vfx->key[j].time >= vfx_data->ActiveVFX[i].time &&
                            vfx->key[j].time < dt + vfx_data->ActiveVFX[i].time) {
                            VuMtxMult(&m, &vfx->key[j].mtx, &vfx_data->ActiveVFX[i].mtx);
                            tm0.m = m;
                            NuMtxCopy(&m2, &tm0.m);
                            switch (vfx->key[j].type) {
                            case VFX_PARTICLE:
                                if (0 <= vfx->key[j].handle) {
                                    for (deb = 0; deb < 16; deb++) {
                                        if (vfx_data->ActiveVFX[i].debris[deb] == -1) {
                                            break;
                                        }
                                    }
                                    if (deb != 16) {
                                        vfx_data->ActiveVFX[i].debris[deb] = -1;
                                        vfx_data->ActiveVFX[i].debris_key[deb] = j;
                                        AddFiniteShotDebrisEffect(&vfx_data->ActiveVFX[i].debris[deb], vfx->key[j].handle,
                                                                  (NUVEC *)&m2._30, -1);
                                        DebrisSetPriority(vfx_data->ActiveVFX[i].debris[deb], (unsigned short)vfx->key[j].priority, 0);
                                        DebrisPosOrientationMtx(vfx_data->ActiveVFX[i].debris[deb], &m2);
                                        duration = DebrisGetDuration(vfx->key[j].handle) + vfx->key[j].time;
                                        if (duration > vfx->duration) {
                                            vfx->duration = duration;
                                        }
                                    }
                                }
                                break;
                            case VFX_PART:
                                if (vfx->key[j].handle >= 0) {
                                    for (ic = 0; ic < 16; ic++) {
                                        if (vfx_data->ActiveVFX[i].part[ic] == -1) {
                                            break;
                                        }
                                    }
                                    if (ic != 16) {
                                        vfx_data->ActiveVFX[i].part_key[ic] = j;
                                        if (PARTGetTotalOffTime(vfx->key[j].handle) > 0.0f) {
                                            vfx_data->ActiveVFX[i].part[ic] = AddFiniteShotPART(vfx->key[j].handle, (NUVEC *)&m2._30, 1);
                                        } else {
                                            vfx_data->ActiveVFX[i].part[ic] = AddPARTEffect(vfx->key[j].handle, (NUVEC *)&m2._30);
                                        }
                                        PARTEmitterPos(vfx_data->ActiveVFX[i].part[ic], m2._30, m2._31, m2._32);
                                    }
                                }
                                break;
                            case VFX_SFX:
                                if (vfx->key[j].handle >= 0) {
                                    PlaySfxById(vfx->key[j].handle, (NUVEC *)&m2._30);
                                }
                                break;
                            case VFX_VFX:
                                if (vfx->key[j].handle >= 0) {
                                    if (vfx->key[j].handle == vfx_data->ActiveVFX[i].handle) {
                                        vfx_data->ActiveVFX[i].time = 0.0f - dt;
                                    } else {
                                        VFX_Trigger(vfx->key[j].handle, &m2);
                                    }
                                }
                                break;
                            case VFX_CALLBACK:
                                if (vfx->key[j].handle != 0) {
                                    ((void (*)(NUMTX *))vfx->key[j].handle)(&m2);
                                }
                                break;
                            case VFX_CUTSCENE:
                                if (vfx->key[j].handle != 0) {
                                    ic = 0;
                                    while (ic < 16) {
                                        if (vfx_data->ActiveVFX[i].icut[ic] == NULL) {
                                            break;
                                        }
                                        ic++;
                                    }
                                    if (ic < 16) {
                                        icut_name = VFX_GetCutsceneName((NUGCUTSCENE *)vfx->key[j].handle);
                                        icut_ptr.voidptr = NuMemBlkAlloc(vfx_data->icut_buffer_memblk);
                                        cutscene = (NUGCUTSCENE *)vfx->key[j].handle;
                                        newcut = instNuGCutSceneCreate(cutscene, NULL, NULL, icut_name, &icut_ptr, 0);
                                        if (newcut != NULL) {
                                            if (vfx->key[j].flags & VFX_KEY_FLAG_FACEON) {
                                                VFX_RotateMtxToFaceOn(&m2);
                                            }
                                            newcut->alpha = 0.0f;
                                            newcut->rate = vfx->key[j].parameter1;
                                            instNuGCutSceneReset(newcut);
                                            instNuGCutSceneSetMtx(newcut, &m2);
                                            instNuGCutSceneWaitAtEnd(newcut, 0);
                                            if (vfx->key[j].flags & VFX_KEY_FLAG_BACKWARDS) {
                                                instNuGCutSceneJumpToEnd(newcut);
                                                instNuGCutScenePlay(newcut, 0);
                                            } else {
                                                instNuGCutScenePlay(newcut, 1);
                                            }
                                            if (editing_vfx_timeline != 0) {
                                                ((void (*)(instNUGCUTSCENE *))NuEmptyFolded)(newcut);
                                            }
                                            vfx_data->ActiveVFX[i].icut[ic] = newcut;
                                            vfx_data->ActiveVFX[i].icut_key[ic] = j;
                                        }
                                    }
                                }
                                break;
                            case VFX_SPECIAL:
                                if (vfx->key[j].handle != 0) {
                                    for (ic = 0; ic < 16; ic++) {
                                        if (vfx_data->ActiveVFX[i].special[ic] == NULL) {
                                            break;
                                        }
                                    }
                                    if (ic < 16) {
                                        vfx_data->ActiveVFX[i].special[ic] = (NUHSPECIAL *)vfx->key[j].handle;
                                        vfx_data->ActiveVFX[i].special_key[ic] = j;
                                    }
                                }
                                break;
                            }
                        }
                    }
                    vfx_data->ActiveVFX[i].time = dt + vfx_data->ActiveVFX[i].time;
                }
            }
        }
        VFX_UpdateSystems(dt);
    }
}

/* Draws the playing VFX's specials, scaled, rotated and faded as their keys say. */
// FUNCTION: BIONICLE 0x4d0300
void VFX_Render(int paused) {
    _VUVEC pos;
    int i;
    int j;
    int rotated;
    float scale = 1.0f;
    float xscale = 1.0f;
    float yscale = 1.0f;
    float zscale = 1.0f;
    float xpos = 0.0f;
    float ypos;
    float zpos = 0.0f;
    NUANG xrot = 0;
    NUANG yrot = 0;
    NUANG zrot = 0;
    VFX_INSTANCE *ivfx;
    VFX_KEY *tkey;
    VFX_KEY_EXTRA_SPECIAL *extra;
    NUMTX m;
    NUMTX faceon;
    NUMTX prod;
    NUMTX scale_m;
    _VUMTX tm0;
    _VUVEC temp;
    float time_passed;
    float time_left;
    float fadein;
    float fadeout;
    float blend;
    float ang;
    float rot;
    ypos = 0.0f;

    for (i = 0; i < 40; i++) {
        ivfx = &vfx_data->ActiveVFX[i];
        if (ivfx != NULL && ivfx->is_playing && ivfx->handle >= 0) {
            NuMtxCopy(&faceon, &numtx_identity);
            *(_VUVEC *)&faceon._30 = *(_VUVEC *)&ivfx->mtx._30;
            VFX_RotateMtxToFaceOn(&faceon);
            *(_VUVEC *)&faceon._30 = *(_VUVEC *)&vfx_zero;
            for (j = 0; j < 16; j++) {
                if (ivfx->special[j] != NULL && ivfx->special_key[j] >= 0) {
                    time_passed = ivfx->time - vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].time;
                    time_left = vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].parameter1 + vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].time - ivfx->time;
                    if (vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].fadein > 0.0001f) {
                        fadein = vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].fadein;
                    } else {
                        fadein = 0.0001f;
                    }
                    tkey = &vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]];
                    if (tkey->fadeout > 0.0001f) {
                        fadeout = tkey->fadeout;
                    } else {
                        fadeout = 0.0001f;
                    }
                    blend = time_passed / fadein;
                    blend = blend < 1.0f ? blend : 1.0f;
                    if (time_left / fadeout < blend) {
                        blend = time_left / fadeout;
                    }
                    blend = blend * vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].alpha;
                    rotated = 0;
                    if (vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].extra != NULL) {
                        extra = (VFX_KEY_EXTRA_SPECIAL *)vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].extra;
                        ang = time_passed / vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].parameter1;
                        scale = (extra->scale_end - extra->scale_start) * ang + extra->scale_start;
                        rot = (extra->rot_x_end - extra->rot_x_start) * ang + extra->rot_x_start;
                        xrot = (NUANG)(rot * 182.04445f);
                        rot = (extra->rot_y_end - extra->rot_y_start) * ang + extra->rot_y_start;
                        yrot = (NUANG)(rot * 182.04445f);
                        rot = (extra->rot_z_end - extra->rot_z_start) * ang + extra->rot_z_start;
                        zrot = (NUANG)(rot * 182.04445f);
                        if (xrot != 0 || yrot != 0 || zrot != 0) {
                            rotated = 1;
                        }
                        xpos = (extra->move_x_end - extra->move_x_start) * ang + extra->move_x_start;
                        ypos = (extra->move_y_end - extra->move_y_start) * ang + extra->move_y_start;
                        zpos = (extra->move_z_end - extra->move_z_start) * ang + extra->move_z_start;
                        xscale = (extra->scale_x_end - extra->scale_x_start) * ang + extra->scale_x_start;
                        yscale = (extra->scale_y_end - extra->scale_y_start) * ang + extra->scale_y_start;
                        zscale = (extra->scale_z_end - extra->scale_z_start) * ang + extra->scale_z_start;
                    }
                    VuMtxMult(&prod, &tkey->mtx, &ivfx->mtx);
                    tm0.m = prod;
                    NuMtxCopy(&m, &tm0.m);
                    if (rotated || scale != 1.0f || xscale != 1.0f || yscale != 1.0f || 1.0f != zscale) {
                        pos.x = m._30;
                        pos.y = m._31;
                        pos.z = m._32;
                        pos.w = m._33;
                        m._32 = 0.0f;
                        m._31 = 0.0f;
                        m._30 = 0.0f;
                        NuMtxCopy(&scale_m, &numtx_identity);
                        scale_m._11 = yscale * scale;
                        scale_m._00 = xscale * scale;
                        scale_m._22 = zscale * scale;
                        if (xrot != 0) {
                            VuMtxRotateX(&scale_m, xrot);
                        }
                        if (yrot != 0) {
                            VuMtxRotateY(&scale_m, yrot);
                        }
                        if (zrot != 0) {
                            VuMtxRotateZ(&scale_m, zrot);
                        }
                        VuMtxMult(&m, &m, &scale_m);
                        m._30 = pos.x;
                        m._31 = pos.y;
                        m._32 = pos.z;
                        m._33 = pos.w;
                    }
                    if (vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].flags & VFX_KEY_FLAG_FACEON) {
                        temp.x = m._30;
                        temp.y = m._31;
                        temp.z = m._32;
                        m._30 = xpos;
                        m._31 = ypos;
                        m._32 = zpos;
                        m._33 = 1.0f;
                        VuMtxMult(&m, &m, &faceon);
                        m._30 = temp.x + m._30;
                        m._31 = temp.y + m._31;
                        m._32 = temp.z + m._32;
                    } else {
                        m._31 = m._31 + ypos;
                        m._30 = m._30 + xpos;
                        m._32 = m._32 + zpos;
                    }
                    if (vfx_data->VFXList[ivfx->handle].key[ivfx->special_key[j]].flags & VFX_KEY_FLAG_GLASS) {
                        NuSpecialDrawAt(ivfx->special[j], &m);
                    } else {
                        NuSpecialDrawAtAlpha(ivfx->special[j], &m, blend);
                    }
                }
            }
        }
    }
    VFX_DrawDebug();
}
