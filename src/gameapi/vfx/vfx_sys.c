#include "vfx_sys.h"
#include "gamelib/audio.h"
#include "nustring.h"
#include "nuspecial.h"
#include "numtl.h"
#include "numemblk.h"
#include "numem.h"
#include "debris.h"
#include "nuvu0.h"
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

// GLOBAL: BIONICLE 0x6c67b0
static NUMTX tempmtx;

// GLOBAL: BIONICLE 0x6c67f0
static int already_loaded;

// GLOBAL: BIONICLE 0x608348
static int vfx_face_on = 1;

// GLOBAL: BIONICLE 0x60834c
static int vfx_draw_debug = 0;

/* A private copy of numtx.h's header-static NuMtxCopy (0x414140: src in eax, dst in ecx; the
 * linker folds the copies). A second user of the annotated one breaks reccmp's mapping of
 * 0x414140 and with it NuCameraSetEx's call, so vfx_sys keeps its own unannotated copy
 * (name ours; PS2: VuMtx's VU0 moves). */
static void VuMtxCopy(NUMTX *dst, NUMTX *src) {
    dst->_00 = src->_00;
    dst->_01 = src->_01;
    dst->_02 = src->_02;
    dst->_03 = src->_03;
    dst->_10 = src->_10;
    dst->_11 = src->_11;
    dst->_12 = src->_12;
    dst->_13 = src->_13;
    dst->_20 = src->_20;
    dst->_21 = src->_21;
    dst->_22 = src->_22;
    dst->_23 = src->_23;
    dst->_30 = src->_30;
    dst->_31 = src->_31;
    dst->_32 = src->_32;
    dst->_33 = src->_33;
}

static void fnVFXBegin(NUFPAR *fp);
static void fnVFXVFX(NUFPAR *fp);
static void fnVFXSpecial(NUFPAR *fp);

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
        VuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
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
        VuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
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
        VuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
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
        VuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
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
    int i;
    int j;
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
        vfx_data->VFXList = (VFX_DESC *)scratch.voidptr;
        space -= 150 * sizeof(VFX_DESC) + 15;
        memset(scratch.voidptr, 0, 150 * sizeof(VFX_DESC));
    }
    for (i = 0; i < 150; i++) {
        if (space > 32 * sizeof(VFX_KEY) + 15) {
            scratch.intaddr = (scratch.intaddr - 32 * sizeof(VFX_KEY)) & ~15;
            vfx_data->VFXList[i].key = (VFX_KEY *)scratch.voidptr;
            space -= 32 * sizeof(VFX_KEY) + 15;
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
        if (alloc_edit_space) {
            size = 150 * sizeof(VFX_DESC) + 15;
        } else {
            size = vfx_data->VFXCount * sizeof(VFX_DESC) + 15;
        }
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

    VuMtxCopy(&tm0.m, mIn);
    VuMtxCopy(this_, &tm0.m);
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
        VuMtxCopy(mtx, &vfx_data->ActiveVFX[id].mtx);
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
    VuMtxCopy(&tempmtx, &numtx_identity);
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
        VuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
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
        VuMtxCopy(&pVFX->key[pVFX->key_count].mtx, &tempmtx);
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

/* Stops a VFX and frees its slot. */
// FUNCTION: BIONICLE 0x4cf880
__inline void VFX_Release(int id) {
    VFX_INSTANCE *ivfx;

    if (id >= 0 && vfx_data->ActiveVFX[id].handle >= 0) {
        VFX_Stop(id);
        ivfx = &vfx_data->ActiveVFX[id];
        ivfx->handle = -1;
        ivfx->time = 0.0f;
        VuMtxCopy(&ivfx->mtx, &numtx_identity);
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
