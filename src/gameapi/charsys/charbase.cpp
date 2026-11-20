#include "charsys/charbase.h"

extern "C" {
#include "numem.h"
#include "nufile.h"
#include "nufpar.h"
#include "nurdp.h"
#include "nustring.h"
#include "nufloat.h"
#include "nuanimv3.h"
#include "nuthread.h"
#include "nufilepak.h"
#include "numtx.h"
#include "nuvec.h"
#include "folded.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
}

/* gameapi/charsys/charbase.cpp: part 1 (0x4c5450-). */

extern "C" void tbrRelease(int idx);
int charbaseSetAnim(CHARINST *i, int state, int flags);

// GLOBAL: BIONICLE 0x6c5f64
static int char_anim_buffer_pos;

// GLOBAL: BIONICLE 0x6c5f70
static CHARANIMGROUP *cur_anim_group;

// GLOBAL: BIONICLE 0x6c5f6c
static CHARANIMENTRY *cur_anim_entry;

// GLOBAL: BIONICLE 0x6c5f74
static CHARANIMNEXT *cur_anim_next;

// GLOBAL: BIONICLE 0x6c5f78
static int cur_anim_next_auto;

// GLOBAL: BIONICLE 0x60803c
static float cur_character_default_blend_time = 0.0f;

// GLOBAL: BIONICLE 0x608040
static float cur_character_default_rate = 1.0f;

// FUNCTION: BIONICLE 0x4c5450
static int cbDefSFXLookUp(char *pname) {
    return -1;
}

// FUNCTION: BIONICLE 0x4c5460
static char *cbDefStringAlloc(char *txt) {
    char *rv;

    // STRING: BIONICLE 0x5d9c20
    rv = (char *)NuMemAllocFn(NuStrLen(txt) + 1, ".\\charsys\\charbase.cpp", 0x37b);
    if (rv != NULL) {
        NuStrCpy(rv, txt);
    }
    return rv;
}

// GLOBAL: BIONICLE 0x608044
static charbaseappdataparsefn *charbaseAppDataParse = (charbaseappdataparsefn *)NuEmptyFolded;

// GLOBAL: BIONICLE 0x608048
charbaseappdataallocfn *charbaseAppDataAlloc = (charbaseappdataallocfn *)NuZeroFolded;

// GLOBAL: BIONICLE 0x60804c
charbaseappdatafreefn *charbaseAppDataFree = (charbaseappdatafreefn *)NuEmptyFolded;

// GLOBAL: BIONICLE 0x608050
charbaseallocfn *charbaseAlloc = (charbaseallocfn *)NuZeroFolded;

// GLOBAL: BIONICLE 0x608054
charbasestringallocfn *charbaseStringAlloc = cbDefStringAlloc;

// GLOBAL: BIONICLE 0x608058
charbasesfxplayfn *charbaseSFXPlay = (charbasesfxplayfn *)NuEmptyFolded;

// GLOBAL: BIONICLE 0x60805c
charbasesfxlookupfn *charbaseSFXLookUp = cbDefSFXLookUp;

// GLOBAL: BIONICLE 0x6c1980
static NUFPAR *cur_fp;

// GLOBAL: BIONICLE 0x6c5f40
static CHARDEF *cur_char_def;

// GLOBAL: BIONICLE 0x6c5f28
static CHARDEF *chardefs_used;

// GLOBAL: BIONICLE 0x6c1918
static CHARDEF *chardefs_free;

// GLOBAL: BIONICLE 0x6c1944
static int char_def_cnt;

// GLOBAL: BIONICLE 0x6c197c
static int char_anim_cnt;

// GLOBAL: BIONICLE 0x6c1910
static int char_anim_flag_name_cnt;

// GLOBAL: BIONICLE 0x6c1990
static char *char_anim_flag_names[32];

// GLOBAL: BIONICLE 0x6c1510
static char char_anim_flag_buffer[1024];

// GLOBAL: BIONICLE 0x6c1ee8
static char *animattrs[16];

// GLOBAL: BIONICLE 0x6c1924
static int char_anim_poidatahandlers_cnt;

// GLOBAL: BIONICLE 0x6c1a5c
static CHARANIMPOIDATAHANDLER *char_anim_poidatahandlers;

// GLOBAL: BIONICLE 0x6c5f3c
static int char_anim_semhandlers_cnt;

// GLOBAL: BIONICLE 0x6c1a38
static CHARANIMSEMHANDLER *char_anim_semhandlers;

// GLOBAL: BIONICLE 0x6c191c
static int maxcharanimentrys;

// GLOBAL: BIONICLE 0x6c1938
static int char_anim_entry_cnt;

// GLOBAL: BIONICLE 0x6c192c
static int maxcharanimsems;

// GLOBAL: BIONICLE 0x6c1a10
static int char_anim_sem_cnt;

// GLOBAL: BIONICLE 0x6c1934
static int char_anim_group_cnt;

// GLOBAL: BIONICLE 0x6c1a54
static int maxcharanimgroups;

// GLOBAL: BIONICLE 0x6c193c
static int maxcharanimnexts;

// GLOBAL: BIONICLE 0x6c1974
static int char_anim_next_cnt;

// GLOBAL: BIONICLE 0x6c1940
static int maxcharanimlayers;

// GLOBAL: BIONICLE 0x6c1970
static int char_anim_layer_cnt;

// GLOBAL: BIONICLE 0x6c1950
static int maxcharanimsfxs;

// GLOBAL: BIONICLE 0x6c1a28
static int char_anim_sfx_cnt;

// GLOBAL: BIONICLE 0x6c1978
static int maxcharanimflags;

// GLOBAL: BIONICLE 0x6c1a3c
static int char_anim_flag_cnt;

// GLOBAL: BIONICLE 0x6c1a18
static int maxcharjointdefs;

// GLOBAL: BIONICLE 0x6c1a1c
static int char_joint_def_cnt;

// GLOBAL: BIONICLE 0x6c1a2c
static int maxcharpoidefs;

// GLOBAL: BIONICLE 0x6c5f38
static int char_poi_def_cnt;

// GLOBAL: BIONICLE 0x6c1508
static CHARANIMGROUP *char_anim_groups;

// GLOBAL: BIONICLE 0x6c1930
static CHARANIMENTRY *char_anim_entrys;

// GLOBAL: BIONICLE 0x6c1968
static CHARANIM *char_anims;

// GLOBAL: BIONICLE 0x6c1984
static CHARPOIDEF *char_poi_defs;

// GLOBAL: BIONICLE 0x6c1914
static CHARJOINTDEF *char_joint_defs;

// GLOBAL: BIONICLE 0x6c1954
static CHARANIMPOIINFO *char_anim_pois;

// GLOBAL: BIONICLE 0x6c1a34
static int char_anim_poi_cnt;

// GLOBAL: BIONICLE 0x6c5f58
static CHARANIMSEM *char_anim_sems;

// GLOBAL: BIONICLE 0x6c1988
static CHARANIMFLAG *char_anim_flags;

// GLOBAL: BIONICLE 0x6c1948
static CHARANIMNEXT *char_anim_nexts;

// GLOBAL: BIONICLE 0x6c1a24
static CHARANIMSFX *char_anim_sfxs;

// GLOBAL: BIONICLE 0x6c1a40
static CHARANIMLAYERINFO *char_anim_layers;

// GLOBAL: BIONICLE 0x6c1928
static VARIPTR cur_char_buffer_end;

// GLOBAL: BIONICLE 0x6c5f68
static VARIPTR *cur_char_buffer_ptr;

// GLOBAL: BIONICLE 0x608034
static float charsys_terr_r = 0.3f;

// GLOBAL: BIONICLE 0x608038
static float charsys_terr_sy = 1.0f;

// GLOBAL: BIONICLE 0x6c5f80
static NUVEC charsys_terr_off;

// GLOBAL: BIONICLE 0x6c5f44
static char bsa_ext[16];

// GLOBAL: BIONICLE 0x6c1a44
static char ani_ext[16];

// GLOBAL: BIONICLE 0x6c1958
static char geom_ext[16];

// GLOBAL: BIONICLE 0x608030
static int charbase_usepakfile = 1;

// GLOBAL: BIONICLE 0x6c5f7c
static int charbase_onlyusepakfile;

// GLOBAL: BIONICLE 0x6c1504
static int char_modules_cnt;

// GLOBAL: BIONICLE 0x6c1a68
CHARMODULEINFO char_modules[32];

// GLOBAL: BIONICLE 0x6c1920
NULSTHDR *charinst_pool;

// GLOBAL: BIONICLE 0x6c1a64
static CHARPOIREQ *poireqs_free;

// GLOBAL: BIONICLE 0x6c1a58
static CHARJOINTREQ *jointreqs_free;

// GLOBAL: BIONICLE 0x6c1f28
static NUMTX global_mtx_array[256];

// GLOBAL: BIONICLE 0x6c1a20
static CHARINST *cbInst;

static void cbError(char *msg, ...);

// FUNCTION: BIONICLE 0x4c54a0
static void charbaseFixAnimEntry(CHARDEF *cd, CHARANIMENTRY *e) {
    int i;
    float fscale;
    CHARANIMSEM *s;
    CHARANIMPOIINFO *poi;
    NUANIMDATA2 *anim;

    if (e->loop_frame != -1 && e->exit_frame == -1) {
        e->exit_frame = e->loop_frame;
    }
    e->exit_time = 1.0f;
    e->loop_time = (float)e->loop_frame;
    if (e->anim < 0) {
        return;
    }
    anim = cd->anims[e->anim].anim;
    if (anim == NULL) {
        return;
    }
    if (e->exit_frame != -1) {
        e->exit_time = (float)e->exit_frame / NuAnimEndFrameOld((NUANIMDATA *)anim);
    }
    poi = &cd->activepoi_base[e->activepois];
    for (i = 0; i < e->activepoicnt; poi++, i++) {
        if (poi->frames) {
            fscale = 1.0f / NuAnimEndFrameOld((NUANIMDATA *)cd->anims[e->anim].anim);
            poi->from = fscale * poi->base_from;
            if (!poi->debounce) {
                poi->to = fscale * poi->base_to;
            }
            poi->frames = 0;
        }
    }
    s = &cd->sem_base[e->sems];
    for (i = 0; i < e->sem_cnt; s++, i++) {
        if (s->frames) {
            fscale = 1.0f / NuAnimEndFrameOld((NUANIMDATA *)cd->anims[e->anim].anim);
            s->from = fscale * s->base_from;
            if (!s->debounce) {
                s->to = fscale * s->base_to;
            }
            s->frames = 0;
        }
    }
}

// FUNCTION: BIONICLE 0x4c5610
static void charbaseFixAnimEntries(CHARDEF *cd) {
    int g;
    int n;
    CHARANIMGROUP *ag;
    CHARANIMENTRY *e;

    ag = cd->anim_groups;
    for (g = cd->anim_group_cnt; g != 0; g--) {
        n = ag->entry_cnt;
        e = &cd->anim_entries[ag->entries];
        for (; n != 0; n--) {
            charbaseFixAnimEntry(cd, e);
            e++;
        }
        ag++;
    }
}

// FUNCTION: BIONICLE 0x4c5670
static short AllocCharAnim(CHARDEF *cd, char *name, int bsa, int noload) {
    int n;

    for (n = 0; n < cd->anim_cnt; n++) {
        if (NuStrICmp(name, cd->text_base + cd->anims[n].anim_name) == 0 && cd->anims[n].bsa == bsa) {
            return (short)n;
        }
    }
    cd->anims[n].anim_name = (short)(charbaseStringAlloc(name) - cd->text_base);
    cd->anims[n].anim = NULL;
    cd->anims[n].bsa = bsa;
    cd->anims[n].noload = noload;
    cd->anims[n].animhdr = NULL;
    cd->anim_cnt++;
    char_anim_cnt++;
    return (short)n;
}

// FUNCTION: BIONICLE 0x4c5740
static short FindAnimEntry(CHARDEF *cd, short group, short name) {
    CHARANIMGROUP *ag;
    CHARANIMENTRY *ce;
    char *txt;
    int n;

    ag = &cd->anim_groups[group];
    ce = &cd->anim_entries[ag->entries];
    txt = cd->text_base + name;
    for (n = 0; n < ag->entry_cnt; n++, ce++) {
        if (NuStrICmp(cd->text_base + ce->name, txt) == 0) {
            return (short)(ag->entries + n);
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4c57c0
static short FindPOIDataHandler(char *name) {
    int n;

    n = char_anim_poidatahandlers_cnt;
    while (n != 0) {
        n--;
        if (NuStrICmp(char_anim_poidatahandlers[n].name, name) == 0) {
            return (short)n;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4c5800
void charbaseAddPOIDataHandler(char *name, charbasepoidataparsefn *parsefn, charpoifn *channelfn) {
    char_anim_poidatahandlers[char_anim_poidatahandlers_cnt].name = name;
    char_anim_poidatahandlers[char_anim_poidatahandlers_cnt].ParseFn = parsefn;
    char_anim_poidatahandlers[char_anim_poidatahandlers_cnt].ChannelFn = channelfn;
    char_anim_poidatahandlers_cnt++;
}

// FUNCTION: BIONICLE 0x4c5830
int charbaseAddAnimFlag(char *name) {
    int len;
    int n;

    for (n = 0; n < char_anim_flag_name_cnt; n++) {
        if (NuStrICmp(name, char_anim_flag_names[n]) == 0) {
            return n;
        }
    }
    len = NuStrLen(name) + 1;
    NuStrCpy(&char_anim_flag_buffer[char_anim_buffer_pos], name);
    char_anim_flag_names[char_anim_flag_name_cnt] = &char_anim_flag_buffer[char_anim_buffer_pos];
    char_anim_buffer_pos += len;
    char_anim_flag_name_cnt++;
    return char_anim_flag_name_cnt - 1;
}

// FUNCTION: BIONICLE 0x4c58b0
static int FindSemHandler(char *name) {
    int n;

    n = char_anim_semhandlers_cnt;
    while (n != 0) {
        n--;
        if (NuStrICmp(char_anim_semhandlers[n].name, name) == 0) {
            return n;
        }
    }
    return -1;
}

static void NuError(char *msg) {
}

// FUNCTION: BIONICLE 0x4c58f0
static void cbError(char *msg, ...) {
    char txt[512];
    va_list args;

    // STRING: BIONICLE 0x5d9c38
    sprintf(txt, "Character %s Line %d - ", cur_fp->fname, cur_fp->line_num);
    va_start(args, msg);
    vsprintf(txt + NuStrLen(txt), msg, args);
    NuError(txt);
}

// FUNCTION: BIONICLE 0x4c5970
static void xInclude(NUFPAR *Fp) {
    NUFPAR *fp;

    NuFParGetWord(Fp);
    NuFParSuspend(Fp);
    fp = NuFParCreate(Fp->wbuff);
    if (fp != NULL) {
        NuFParPushCom(fp, Fp->comstack.jmp[Fp->compos]);
        while (NuFParGetLine(fp)) {
            NuFParGetWord(fp);
            NuFParInterpretWord(fp);
        }
        NuFParDestroy(fp);
    }
    NuFParResume(Fp);
}

// FUNCTION: BIONICLE 0x4c59f0
static void xPath(NUFPAR *fp) {
    CHARDEF *cd;
    char *path;

    NuFParGetWord(fp);
    path = fp->wbuff;
    cd = cur_char_def;
    cur_char_def->data_path = (short)(charbaseStringAlloc(path) - cd->text_base);
}

// FUNCTION: BIONICLE 0x4c5a30
static void xObject(NUFPAR *fp) {
    char name[256];
    CHARDEF *cd;

    NuFParGetWord(fp);
    NuFileExtRemove(name, fp->wbuff, 256);
    cd = cur_char_def;
    cur_char_def->obj_name = (short)(charbaseStringAlloc(name) - cd->text_base);
}

// FUNCTION: BIONICLE 0x4c5aa0
static void xFriction(NUFPAR *fp) {
    cur_char_def->friction = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c5ac0
static void xAnimEntry(NUFPAR *fp) {
    char anim_name[64];
    char bsa_name[64];
    int noload;
    CHARDEF *cd;

    if (char_anim_entry_cnt >= maxcharanimentrys) {
        // STRING: BIONICLE 0x5d9c70
        cbError("Too many CHARANIMENTRY's");
    }
    if (cur_anim_entry != NULL) {
        // STRING: BIONICLE 0x5d9c58
        cbError("Missing ENDANIMENTRY");
    }
    cur_anim_entry = &cur_char_def->anim_entries[cur_anim_group->entries + cur_anim_group->entry_cnt++];
    cur_char_def->anim_entry_cnt++;
    char_anim_entry_cnt++;
    NuFParGetWord(fp);
    cd = cur_char_def;
    cur_anim_entry->name = (short)(charbaseStringAlloc(fp->wbuff) - cd->text_base);
    cur_anim_entry->rate = cur_character_default_rate;
    cur_anim_entry->backwards = 0;
    cur_anim_entry->anim = -1;
    cur_anim_entry->bsa = -1;
    cur_anim_entry->ratecontrol_id = -1;
    cur_anim_entry->ratecontrol_x = 0;
    cur_anim_entry->ratecontrol_y = 0;
    cur_anim_entry->ratecontrol_z = 0;
    cur_anim_entry->speedrate_cycle = 0;
    cur_anim_entry->track_root = 0;
    cur_anim_entry->blend_time = cur_character_default_blend_time;
    cur_anim_entry->ratecontrol_min = -3.4028235e+38f;
    cur_anim_entry->ratecontrol_max = 3.4028235e+38f;
    cur_anim_entry->speedrate = 0.0f;
    cur_anim_entry->blend_out_time = -1.0f;
    cur_anim_entry->lock_before_time = -1.0f;
    cur_anim_entry->blend_vel.x = 0.0f;
    cur_anim_entry->blend_vel.y = 0.0f;
    cur_anim_entry->blend_vel.z = 0.0f;
    cur_anim_entry->run_vel.x = 0.0f;
    cur_anim_entry->run_vel.y = 0.0f;
    cur_anim_entry->run_vel.z = 0.0f;
    cur_anim_entry->vel_sin_scale = 0.0f;
    cur_anim_entry->vel_sin_offset = 0.0f;
    cur_anim_entry->vel_sin_apply = 0;
    cur_anim_entry->vel_from = 0.0f;
    cur_anim_entry->ratecontrol_scale = 1.0f;
    cur_anim_entry->vel_to = 1.0f;
    cur_anim_entry->activepois = cd->active_poi_cnt;
    cur_anim_entry->activepoicnt = 0;
    cur_anim_entry->sfxcnt = 0;
    cur_anim_entry->sfxs = cd->animsfx_cnt;
    cur_anim_entry->layer_cnt = 0;
    cur_anim_entry->layer_off_cnt = 0;
    cur_anim_entry->layer_on_cnt = 0;
    cur_anim_entry->blend_pri = 0;
    cur_anim_entry->terr_r = cd->terr_r;
    cur_anim_entry->terr_sy = cd->terr_sy;
    cur_anim_entry->terr_off = cd->terr_off;
    cur_anim_entry->tbrscale.x = cur_anim_entry->tbrscale.y = cur_anim_entry->tbrscale.z = 0.0f;
    cur_anim_entry->exit_frame = -1;
    cur_anim_entry->loop_frame = -1;
    cur_anim_entry->next_cnt = 0;
    cur_anim_entry->next = cd->animnext_cnt;
    cur_anim_entry->sem_cnt = 0;
    cur_anim_entry->sems = cd->sem_cnt;
    cur_anim_entry->anim_flag_cnt = 0;
    cur_anim_entry->anim_flags = cd->animflag_cnt;
    cur_anim_entry->hold_at_end = 0;
    cur_anim_entry->loop_at_end = 1;
    cur_anim_entry->anim_attr = 0;
    anim_name[0] = '\0';
    bsa_name[0] = '\0';
    noload = 0;
    NuFParGetWord(fp);
    while (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        // STRING: BIONICLE 0x5d9c50
        if (NuStrIStr(fp->wbuff, "noload")) {
            noload = 1;
        } else if (anim_name[0] == '\0') {
            NuFileExtRemove(anim_name, fp->wbuff, 64);
        } else if (bsa_name[0] == '\0') {
            NuFileExtRemove(bsa_name, fp->wbuff, 64);
        }
        NuFParGetWord(fp);
    }
    if (anim_name[0] != '\0') {
        cur_anim_entry->anim = AllocCharAnim(cur_char_def, anim_name, 0, noload);
    }
    if (bsa_name[0] != '\0') {
        cur_anim_entry->bsa = AllocCharAnim(cur_char_def, bsa_name, 1, noload);
    }
}

// FUNCTION: BIONICLE 0x4c5db0
static void xEndAnimEntry(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("ENDANIMENTRY");
    }
    cur_anim_entry = NULL;
}

// FUNCTION: BIONICLE 0x4c5de0
static void xRate(NUFPAR *fp) {
    float rate;
    int backwards;

    rate = NuFParGetFloatRDP(fp);
    backwards = rate < 0.0f;
    if (cur_anim_entry != NULL) {
        cur_anim_entry->rate = NuFabs(rate);
        cur_anim_entry->backwards = backwards;
    } else {
        cur_character_default_rate = rate;
    }
}

// FUNCTION: BIONICLE 0x4c5e50
static void xSpeedRate(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        // STRING: BIONICLE 0x5d9c8c
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->speedrate = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c5e80
static void xSpeedRateCycle(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->speedrate = NuFParGetFloatRDP(fp);
    cur_anim_entry->speedrate_cycle = 1;
}

// FUNCTION: BIONICLE 0x4c5ec0
static void xRateControl(NUFPAR *fp) {
    int xyz_set = 0;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->ratecontrol_id = (short)NuFParGetIntRDP(fp);
    if (cur_anim_entry->ratecontrol_id >= 8 || cur_anim_entry->ratecontrol_id < 0) {
        // STRING: BIONICLE 0x5d9ca0
        cbError("Ratecontrol ID out of range (0 - %d)", 8);
    }
    cur_anim_entry->ratecontrol_scale = NuFParGetFloatRDP(fp);
    cur_anim_entry->ratecontrol_anim = 0;
    NuFParGetWord(fp);
    while (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        // STRING: BIONICLE 0x5c8a28
        if (NuStrICmp(fp->wbuff, "MIN") == 0) {
            cur_anim_entry->ratecontrol_min = NuFParGetFloatRDP(fp);
        } else if (NuStrICmp(fp->wbuff, "MAX") == 0) {
            cur_anim_entry->ratecontrol_max = NuFParGetFloatRDP(fp);
        }
        // STRING: BIONICLE 0x5c8ac0
        if (NuStrICmp(fp->wbuff, "ANIM") == 0) {
            cur_anim_entry->ratecontrol_anim = 1;
        } else {
            // STRING: BIONICLE 0x5d04e0
            if (NuStrIStr(fp->wbuff, "X")) {
                cur_anim_entry->ratecontrol_x = 1;
                xyz_set = 1;
            }
            // STRING: BIONICLE 0x5d056c
            if (NuStrIStr(fp->wbuff, "Y")) {
                cur_anim_entry->ratecontrol_y = 1;
                xyz_set = 1;
            }
            // STRING: BIONICLE 0x5d04e4
            if (NuStrIStr(fp->wbuff, "Z")) {
                cur_anim_entry->ratecontrol_z = 1;
                xyz_set = 1;
            }
        }
        NuFParGetWord(fp);
    }
    if (!xyz_set) {
        cur_anim_entry->ratecontrol_x = 1;
        cur_anim_entry->ratecontrol_y = 1;
        cur_anim_entry->ratecontrol_z = 1;
        cur_anim_entry->ratecontrol_anim = 1;
    }
}

// FUNCTION: BIONICLE 0x4c6070
static void xBlend(NUFPAR *fp) {
    float blend_time;

    blend_time = NuFParGetFloatRDP(fp);
    if (cur_anim_entry != NULL) {
        cur_anim_entry->blend_time = blend_time;
    } else {
        cur_character_default_blend_time = blend_time;
    }
}

// FUNCTION: BIONICLE 0x4c60a0
static void xBlendOut(NUFPAR *fp) {
    float blend_out_time;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    blend_out_time = NuFParGetFloatRDP(fp);
    cur_anim_entry->blend_out_time = blend_out_time;
}

// FUNCTION: BIONICLE 0x4c60e0
static void xTrackRoot(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->track_root = 1;
}

// FUNCTION: BIONICLE 0x4c6110
static void xAnimAttr(NUFPAR *fp) {
    int ix;
    char *txt;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    NuFParGetWord(fp);
    txt = fp->wbuff;
    while (*txt != '\0' && *txt != ';') {
        for (ix = 0; ix < 16; ix++) {
            if (animattrs[ix] != NULL && NuStrICmp(txt, animattrs[ix]) == 0) {
                if (ix != -1) {
                    cur_anim_entry->anim_attr |= 1 << ix;
                }
                break;
            }
        }
        NuFParGetWord(fp);
        txt = fp->wbuff;
    }
}

// FUNCTION: BIONICLE 0x4c61b0
static void xAnimEntryTBRScale(NUFPAR *fp) {
    cur_anim_entry->tbrscale.x = NuFParGetFloatRDP(fp);
    cur_anim_entry->tbrscale.y = NuFParGetFloatRDP(fp);
    cur_anim_entry->tbrscale.z = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c61f0
static void xNextBetween(NUFPAR *fp) {
    if (cur_anim_next == NULL) {
        // STRING: BIONICLE 0x5d9cc8
        cbError("Missing \"NextAnim\"");
    }
    cur_anim_next->if_cycle_ge = NuFParGetFloatRDP(fp);
    cur_anim_next->if_cycle_le = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c6230
static void xNextFrom(NUFPAR *fp) {
    if (cur_anim_next == NULL) {
        cbError("Missing \"NextAnim\"");
    }
    cur_anim_next->entry_time = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c6260
static void xNextBetweenFrame(NUFPAR *fp) {
    if (cur_anim_next == NULL) {
        cbError("Missing \"NextAnim\"");
    }
    cur_anim_next->if_cycle_ge = NuFParGetFloatRDP(fp);
    cur_anim_next->if_cycle_le = NuFParGetFloatRDP(fp);
    cur_anim_next->use_frames = 1;
}

// FUNCTION: BIONICLE 0x4c62b0
static void xNextFromFrame(NUFPAR *fp) {
    if (cur_anim_next == NULL) {
        cbError("Missing \"NextAnim\"");
    }
    cur_anim_next->entry_time = NuFParGetFloatRDP(fp);
    cur_anim_next->use_frames = 1;
}

// FUNCTION: BIONICLE 0x4c62f0
static void xNextMatchCycle(NUFPAR *fp) {
    if (cur_anim_next == NULL) {
        cbError("Missing \"NextAnim\"");
    }
    cur_anim_next->match_cycle = 1;
}

// FUNCTION: BIONICLE 0x4c6310
static void xNextBlend(NUFPAR *fp) {
    if (cur_anim_next == NULL) {
        cbError("Missing \"NextAnim\"");
    }
    cur_anim_next->blend_time = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c6340
static void xNextBlendVel(NUFPAR *fp) {
    if (cur_anim_next == NULL) {
        cbError("Missing \"NextAnim\"");
    }
    cur_anim_next->blend_vel.x = NuFParGetFloatRDP(fp);
    cur_anim_next->blend_vel.y = NuFParGetFloatRDP(fp);
    cur_anim_next->blend_vel.z = NuFParGetFloatRDP(fp);
    cur_anim_next->use_blend_vel = 1;
}

// FUNCTION: BIONICLE 0x4c63a0
static void xNextGroup(NUFPAR *fp) {
    CHARDEF *cd;
    char *name;

    if (cur_anim_next == NULL) {
        cbError("Missing \"NextAnim\"");
    }
    NuFParGetWord(fp);
    name = fp->wbuff;
    cd = cur_char_def;
    cur_anim_next->next_group_name = (short)(charbaseStringAlloc(name) - cd->text_base);
}

// FUNCTION: BIONICLE 0x4c63f0
static void xNextGroupEntry(NUFPAR *fp) {
    CHARDEF *cd;
    char *name;

    if (cur_anim_next == NULL) {
        cbError("Missing \"NextAnim\"");
    }
    NuFParGetWord(fp);
    name = fp->wbuff;
    cd = cur_char_def;
    cur_anim_next->entry_name = (short)(charbaseStringAlloc(name) - cd->text_base);
}

// FUNCTION: BIONICLE 0x4c6440
static void xNextFreeze(NUFPAR *fp) {
    cur_anim_next->freeze_current = 1;
}

// FUNCTION: BIONICLE 0x4c6450
static void xNextLockBefore(NUFPAR *fp) {
    cur_anim_next->lock_before_time = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c6470
static void xNextAfter(NUFPAR *fp) {
    cur_anim_next->after = (char)NuFParGetIntRDP(fp);
}

// FUNCTION: BIONICLE 0x4c6490
static void xNextAlways(NUFPAR *fp) {
    cur_anim_next->autoalways = 1;
}

// FUNCTION: BIONICLE 0x4c64a0
static void xNextHold(NUFPAR *fp) {
    cur_anim_next->hold = 1;
}

// GLOBAL: BIONICLE 0x608060
static NUFPCOMJMP cfgtab_Next_Anim[17] = {
    // STRING: BIONICLE 0x5d9c18
    {"BETWEEN", xNextBetween},
    // STRING: BIONICLE 0x5d9c10
    {"FROM", xNextFrom},
    // STRING: BIONICLE 0x5d9c00
    {"BETWEENFRAME", xNextBetweenFrame},
    // STRING: BIONICLE 0x5d9bf4
    {"FROMFRAME", xNextFromFrame},
    // STRING: BIONICLE 0x5d9be8
    {"MATCHCYCLE", xNextMatchCycle},
    // STRING: BIONICLE 0x5d9be0
    {"BLEND", xNextBlend},
    // STRING: BIONICLE 0x5d9bd4
    {"BLENDVEL", xNextBlendVel},
    // STRING: BIONICLE 0x5d9bcc
    {"GROUP", xNextGroup},
    // STRING: BIONICLE 0x5d9bc0
    {"GROUPENTRY", xNextGroupEntry},
    // STRING: BIONICLE 0x5d9bb8
    {"FREEZE", xNextFreeze},
    // STRING: BIONICLE 0x5d9ba8
    {"FREEZECURRENT", xNextFreeze},
    // STRING: BIONICLE 0x5d9b9c
    {"LOCKBEFORE", xNextLockBefore},
    // STRING: BIONICLE 0x5d9b94
    {"AFTER", xNextAfter},
    // STRING: BIONICLE 0x5d9b8c
    {"ALWAYS", xNextAlways},
    // STRING: BIONICLE 0x5d9b84
    {"HOLD", xNextHold},
    // STRING: BIONICLE 0x5d9b78
    {"CYCLEOFF", xNextHold},
    {NULL, NULL}
};


// FUNCTION: BIONICLE 0x4c64b0
static void xNextAnim(NUFPAR *fp) {
    CHARDEF *cd;
    char *name;

    if (char_anim_next_cnt >= maxcharanimnexts) {
        // STRING: BIONICLE 0x5d9cf0
        cbError("Too many CHARANIMNEXTS");
    }
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (cur_anim_next != NULL) {
        // STRING: BIONICLE 0x5d9cdc
        cbError("Extra \"NextAnim\"");
    }
    cd = cur_char_def;
    cur_anim_next = &cd->animnext_base[cur_anim_entry->next + cur_anim_entry->next_cnt++];
    cd->animnext_cnt++;
    char_anim_next_cnt++;
    NuFParGetWord(fp);
    name = fp->wbuff;
    cd = cur_char_def;
    cur_anim_next->group_name = (short)(charbaseStringAlloc(name) - cd->text_base);
    cur_anim_next->blend_time = -1.0f;
    cur_anim_next->lock_before_time = -1.0f;
    cur_anim_next->next_group_name = -1;
    cur_anim_next->entry_name = -1;
    cur_anim_next->group = -1;
    cur_anim_next->entry = -1;
    cur_anim_next->next_group = -1;
    cur_anim_next->if_cycle_ge = 0.0f;
    cur_anim_next->if_cycle_le = 1.0f;
    cur_anim_next->entry_time = 0.0f;
    cur_anim_next->blend_vel.x = 0.0f;
    cur_anim_next->blend_vel.y = 0.0f;
    cur_anim_next->blend_vel.z = 0.0f;
    cur_anim_next->run_vel.x = 0.0f;
    cur_anim_next->run_vel.y = 0.0f;
    cur_anim_next->run_vel.z = 0.0f;
    cur_anim_next->vel_sin_scale = 0.0f;
    cur_anim_next->vel_sin_offset = 0.0f;
    cur_anim_next->vel_sin_apply = 0;
    cur_anim_next->after = 0;
    cur_anim_next->match_cycle = 0;
    cur_anim_next->use_blend_vel = 0;
    cur_anim_next->use_run_vel = 0;
    cur_anim_next->autoselect = cur_anim_next_auto;
    cur_anim_next->use_frames = 0;
    cur_anim_next->hold = 0;
    NuFParPushCom(fp, cfgtab_Next_Anim);
    NuFParGetWord(fp);
    while (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        NuFParInterpretWord(fp);
        NuFParGetWord(fp);
    }
    NuFParPopCom(fp);
    cur_anim_next = NULL;
}

// FUNCTION: BIONICLE 0x4c6630
static void xNextAnimAuto(NUFPAR *fp) {
    cur_anim_next_auto = 1;
    xNextAnim(fp);
    cur_anim_next_auto = 0;
}

// FUNCTION: BIONICLE 0x4c6660
static void xBlendVel(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->blend_vel.x = NuFParGetFloatRDP(fp);
    cur_anim_entry->blend_vel.y = NuFParGetFloatRDP(fp);
    cur_anim_entry->blend_vel.z = NuFParGetFloatRDP(fp);
    NuFParGetWord(fp);
}

// FUNCTION: BIONICLE 0x4c66c0
static void xTerrInfo(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->terr_r = NuFParGetFloatRDP(fp);
    cur_anim_entry->terr_sy = NuFParGetFloatRDP(fp);
    cur_anim_entry->terr_off.y = NuFParGetFloatRDP(fp);
    NuFParGetWord(fp);
    if (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        cur_anim_entry->terr_off.x = cur_anim_entry->terr_off.y;
        cur_anim_entry->terr_off.y = NuRDPF(fp->wbuff);
        cur_anim_entry->terr_off.z = NuFParGetFloatRDP(fp);
    }
}

// FUNCTION: BIONICLE 0x4c6760
static void xVel(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    NuFParGetWord(fp);
    // STRING: BIONICLE 0x5d9d10
    if (NuStrICmp(fp->wbuff, "current") == 0) {
        cur_anim_entry->run_vel.x = 3.4028235e+38f;
    } else {
        cur_anim_entry->run_vel.x = NuRDPF(fp->wbuff);
    }
    NuFParGetWord(fp);
    if (NuStrICmp(fp->wbuff, "current") == 0) {
        cur_anim_entry->run_vel.y = 3.4028235e+38f;
    } else {
        cur_anim_entry->run_vel.y = NuRDPF(fp->wbuff);
    }
    NuFParGetWord(fp);
    if (NuStrICmp(fp->wbuff, "current") == 0) {
        cur_anim_entry->run_vel.z = 3.4028235e+38f;
    } else {
        cur_anim_entry->run_vel.z = NuRDPF(fp->wbuff);
    }
    NuFParGetWord(fp);
    while (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        // STRING: BIONICLE 0x5d9d0c
        if (NuStrICmp(fp->wbuff, "SIN") == 0) {
            NuFParGetWord(fp);
            if (NuStrIStr(fp->wbuff, "X")) {
                cur_anim_entry->vel_sin_apply |= 1;
            }
            if (NuStrIStr(fp->wbuff, "Y")) {
                cur_anim_entry->vel_sin_apply |= 2;
            }
            if (NuStrIStr(fp->wbuff, "Z")) {
                cur_anim_entry->vel_sin_apply |= 4;
            }
            if (cur_anim_entry->vel_sin_apply == 0) {
                cur_anim_entry->vel_sin_apply = 7;
                cur_anim_entry->vel_sin_scale = NuRDPF(fp->wbuff);
            } else {
                cur_anim_entry->vel_sin_scale = NuFParGetFloatRDP(fp);
            }
            cur_anim_entry->vel_sin_offset = NuFParGetFloatRDP(fp);
        } else if (NuStrICmp(fp->wbuff, "FROM") == 0) {
            cur_anim_entry->vel_from = NuFParGetFloatRDP(fp);
        } else if (NuStrICmp(fp->wbuff, "TO") == 0) {
            cur_anim_entry->vel_to = NuFParGetFloatRDP(fp);
        }
        NuFParGetWord(fp);
    }
}

// FUNCTION: BIONICLE 0x4c69b0
static void xHold(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->loop_at_end = 0;
    cur_anim_entry->hold_at_end = 1;
}

// FUNCTION: BIONICLE 0x4c69e0
static void xLoop(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->loop_at_end = 1;
}

// FUNCTION: BIONICLE 0x4c6a10
static void xLockBefore(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->lock_before_time = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c6a40
static void xBlendPriority(NUFPAR *fp) {
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    cur_anim_entry->blend_pri = (char)NuFParGetIntRDP(fp);
}

// FUNCTION: BIONICLE 0x4c6a70
static float GetFVal(NUFPAR *fp) {
    float fVal;

    NuFParGetWord(fp);
    // STRING: BIONICLE 0x5d1260
    if (NuStrCmp(fp->wbuff, "0.0") == 0 || NuStrCmp(fp->wbuff, "0") == 0) {
        fVal = 0.0f;
    } else {
        // STRING: BIONICLE 0x5d9d18
        if (NuStrCmp(fp->wbuff, "1.0") == 0 ||
            // STRING: BIONICLE 0x5d05c4
            NuStrCmp(fp->wbuff, "1") == 0) {
            fVal = 1.0f;
        } else {
            NuFParUnGetWord(fp);
            fVal = NuFParGetFloatRDP(fp);
        }
    }
    return fVal;
}

// FUNCTION: BIONICLE 0x4c6b10
static void xActivateSem(NUFPAR *fp) {
    CHARANIMSEM *s;
    int handler_id;
    float fVal;

    // STRING: BIONICLE 0x5d9d40
    cbError("\n\n!!! Using depreciated command ACTIVATESEM. Use ACTIVATEPOI with poi NONE instead. !!!\n\n");
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_sem_cnt >= maxcharanimsems) {
        // STRING: BIONICLE 0x5d9d28
        cbError("Too many ACTIVATESEM's");
    }
    s = &cur_char_def->sem_base[cur_anim_entry->sems + cur_anim_entry->sem_cnt];
    NuFParGetWord(fp);
    handler_id = FindSemHandler(fp->wbuff);
    if (handler_id < 0) {
        // STRING: BIONICLE 0x5c8ff0
        handler_id = FindSemHandler("default");
        if (handler_id < 0) {
            // STRING: BIONICLE 0x5d9d1c
            cbError("Unknown sem");
        }
    }
    s->data = NULL;
    s->handler_id = (char)handler_id;
    fVal = GetFVal(fp);
    s->base_to = 1.0f;
    s->to = 1.0f;
    s->from = fVal;
    s->state_id = cur_char_def->anim_group_cnt - 1;
    s->entry_id = cur_anim_group->entry_cnt - 1;
    s->debounce = 1;
    if (fVal > 1.0f) {
        s->frames = 1;
    }
    NuFParGetWord(fp);
    if (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        if (char_anim_semhandlers[handler_id].ParseFn != NULL) {
            char_anim_semhandlers[handler_id].ParseFn(fp, s);
        }
    }
    cur_anim_entry->sem_cnt++;
    cur_char_def->sem_cnt++;
    char_anim_sem_cnt++;
}

// FUNCTION: BIONICLE 0x4c6c70
static void xActivateFunction(NUFPAR *fp) {
    CHARANIMSEM *s;
    int handler_id;
    float fVal;

    // STRING: BIONICLE 0x5d9dd0
    cbError("\n\n!!! Using depreciated command ACTIVATEFUNCTION. Use ACTIVATEPOI with poi NONE instead. !!!\n\n");
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_sem_cnt >= maxcharanimsems) {
        // STRING: BIONICLE 0x5d9db0
        cbError("Too many ACTIVATEFUNCTION's");
    }
    s = &cur_char_def->sem_base[cur_anim_entry->sems + cur_anim_entry->sem_cnt];
    s->data = NULL;
    fVal = GetFVal(fp);
    s->base_from = fVal;
    s->from = fVal;
    fVal = GetFVal(fp);
    s->base_to = fVal;
    s->to = fVal;
    s->state_id = cur_char_def->anim_group_cnt - 1;
    s->debounce = 0;
    s->entry_id = cur_anim_group->entry_cnt - 1;
    if (s->from > 1.0f || fVal > 1.0f) {
        s->frames = 1;
    }
    NuFParGetWord(fp);
    handler_id = FindSemHandler(fp->wbuff);
    if (handler_id < 0) {
        handler_id = FindSemHandler("default");
        if (handler_id < 0) {
            // STRING: BIONICLE 0x5d9d9c
            cbError("Unknown Function");
        }
    }
    s->handler_id = (char)handler_id;
    NuFParGetWord(fp);
    if (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        if (char_anim_semhandlers[handler_id].ParseFn != NULL) {
            char_anim_semhandlers[handler_id].ParseFn(fp, s);
        }
    }
    cur_anim_entry->sem_cnt++;
    cur_char_def->sem_cnt++;
    char_anim_sem_cnt++;
}

// FUNCTION: BIONICLE 0x4c6de0
static void xActivateFunctionOnce(NUFPAR *fp) {
    CHARANIMSEM *s;
    int handler_id;
    float fVal;

    // STRING: BIONICLE 0x5d9e50
    cbError("Using depreciated command ACTIVATEFUNCTIONONCE. Use ACTIVATEPOI with poi NONE instead.");
    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_sem_cnt >= maxcharanimsems) {
        // STRING: BIONICLE 0x5d9e30
        cbError("Too many ACTIVATEFUNCTIONONCE's");
    }
    s = &cur_char_def->sem_base[cur_anim_entry->sems + cur_anim_entry->sem_cnt];
    s->data = NULL;
    fVal = GetFVal(fp);
    s->base_from = fVal;
    s->from = fVal;
    s->base_to = 1.0f;
    s->to = 1.0f;
    s->state_id = cur_char_def->anim_group_cnt - 1;
    s->entry_id = cur_anim_group->entry_cnt - 1;
    s->debounce = 1;
    if (fVal > 1.0f) {
        s->frames = 1;
    }
    NuFParGetWord(fp);
    handler_id = FindSemHandler(fp->wbuff);
    if (handler_id < 0) {
        handler_id = FindSemHandler("default");
        if (handler_id < 0) {
            cbError("Unknown Function");
        }
    }
    s->handler_id = (char)handler_id;
    NuFParGetWord(fp);
    if (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        if (char_anim_semhandlers[handler_id].ParseFn != NULL) {
            char_anim_semhandlers[handler_id].ParseFn(fp, s);
        }
    }
    cur_anim_entry->sem_cnt++;
    cur_char_def->sem_cnt++;
    char_anim_sem_cnt++;
}

// FUNCTION: BIONICLE 0x4c6f40
static void xSetAnimFlag(NUFPAR *fp) {
    CHARANIMFLAG *af;
    int ix;
    float fVal;

    if (char_anim_flag_cnt >= maxcharanimflags) {
        // STRING: BIONICLE 0x5d9ea8
        cbError("ANIMFLAG: too many animflags at line %d, increase the CB_CHARMAXANIMFLAGS entry in charbaseInit", fp->line_num);
    }
    af = &cur_char_def->animflag_base[cur_anim_entry->anim_flags + cur_anim_entry->anim_flag_cnt];
    af->bit_mask = 0;
    af->use_frames = 0;
    af->from = NuFParGetFloatRDP(fp);
    fVal = NuFParGetFloatRDP(fp);
    af->to = fVal;
    if (af->from > 1.0f || fVal > 1.0f) {
        af->use_frames = 1;
    }
    NuFParGetWord(fp);
    while (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        ix = charbaseAddAnimFlag(fp->wbuff);
        if (ix < 0) {
            ix = charbaseAddAnimFlag(fp->wbuff);
        }
        if (ix >= 0) {
            af->bit_mask |= 1 << ix;
        }
        NuFParGetWord(fp);
    }
    cur_anim_entry->anim_flag_cnt++;
    cur_char_def->animflag_cnt++;
    char_anim_flag_cnt++;
}

// FUNCTION: BIONICLE 0x4c7070
static void xPlaySFX(NUFPAR *fp) {
    int id;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_sfx_cnt >= maxcharanimsfxs) {
        // STRING: BIONICLE 0x5d9f08
        cbError("Too many PLAYSFX's");
        return;
    }
    NuFParGetWord(fp);
    id = charbaseSFXLookUp(fp->wbuff);
    if (id != -1) {
        cur_char_def->animsfx_base[cur_anim_entry->sfxs + cur_anim_entry->sfxcnt].id = id;
        cur_char_def->animsfx_base[cur_anim_entry->sfxs + cur_anim_entry->sfxcnt].time = NuFParGetFloatRDP(fp);
        cur_char_def->animsfx_cnt++;
        cur_anim_entry->sfxcnt++;
        char_anim_sfx_cnt++;
    }
}

// FUNCTION: BIONICLE 0x4c7130
static void ReadLayers(NUFPAR *fp, CHARANIMLAYERINFO *layers) {
    int clear;

    clear = 0;
    layers->from = NuFParGetFloatRDP(fp);
    layers->to = NuFParGetFloatRDP(fp);
    *(int *)layers->layer_mask = 0;
    NuFParGetWord(fp);
    while (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        // STRING: BIONICLE 0x5cbe94
        if (NuStrIStr(fp->wbuff, "set")) {
            clear = 0;
        } else {
            // STRING: BIONICLE 0x5d9f1c
            if (NuStrIStr(fp->wbuff, "clear")) {
                clear = 1;
            } else {
                layers->layer_mask[clear] |= 1 << NuAToI(fp->wbuff);
            }
        }
        NuFParGetWord(fp);
    }
}

// FUNCTION: BIONICLE 0x4c71d0
static void xActiveLayers(NUFPAR *fp) {
    CHARANIMLAYERINFO *pCharAnimLayers;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_layer_cnt >= maxcharanimlayers) {
        // STRING: BIONICLE 0x5d9f24
        cbError("Too many ACTIVELAYERS");
    }
    if (cur_anim_entry->layer_cnt == 0) {
        cur_anim_entry->layers = cur_char_def->animlayer_cnt;
    }
    pCharAnimLayers = &cur_char_def->animlayer_base[cur_anim_entry->layers];
    ReadLayers(fp, pCharAnimLayers);
    cur_anim_entry->layer_cnt++;
    char_anim_layer_cnt++;
    cur_char_def->animlayer_cnt++;
}

// FUNCTION: BIONICLE 0x4c7270
static void xActiveLayersMaskOn(NUFPAR *fp) {
    CHARANIMLAYERINFO *pCharAnimLayers;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_layer_cnt >= maxcharanimlayers) {
        // STRING: BIONICLE 0x5d9f3c
        cbError("Too many ACTIVELAYERSMASKON");
    }
    if (cur_anim_entry->layer_on_cnt == 0) {
        cur_anim_entry->layers_on = cur_char_def->animlayer_cnt;
    }
    pCharAnimLayers = &cur_char_def->animlayer_base[cur_anim_entry->layers_on];
    ReadLayers(fp, pCharAnimLayers);
    cur_anim_entry->layer_on_cnt++;
    char_anim_layer_cnt++;
    cur_char_def->animlayer_cnt++;
}

// FUNCTION: BIONICLE 0x4c7310
static void xActiveLayersMaskOff(NUFPAR *fp) {
    CHARANIMLAYERINFO *pCharAnimLayers;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_layer_cnt >= maxcharanimlayers) {
        // STRING: BIONICLE 0x5d9f58
        cbError("Too many ACTIVELAYERSMASKOFF");
    }
    if (cur_anim_entry->layer_off_cnt == 0) {
        cur_anim_entry->layers_off = cur_char_def->animlayer_cnt;
    }
    pCharAnimLayers = &cur_char_def->animlayer_base[cur_anim_entry->layers_off];
    ReadLayers(fp, pCharAnimLayers);
    cur_anim_entry->layer_off_cnt++;
    char_anim_layer_cnt++;
    cur_char_def->animlayer_cnt++;
}

// FUNCTION: BIONICLE 0x4c73b0
static void xExitFrame(NUFPAR *fp) {
    cur_anim_entry->exit_frame = (short)(int)NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c73d0
static void xLoopFrame(NUFPAR *fp) {
    cur_anim_entry->loop_frame = (short)(int)NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c73f0
static void xEndAnimGroup(NUFPAR *fp) {
    NuFParPopCom(fp);
    cur_anim_group = NULL;
    cur_anim_entry = NULL;
}

/* The parts of this file not decompiled yet; their stubs are in src/stubs. */
void xActivatePOI(NUFPAR *fp);
void xActivatePOIOnce(NUFPAR *fp);
void xActivateGlobalPOI(NUFPAR *fp);
void xEndCharacter(NUFPAR *fp);

static void xAnimGroup(NUFPAR *fp);

// GLOBAL: BIONICLE 0x6080e8
static NUFPCOMJMP cfgtab_Anim_Group[42] = {
    // STRING: BIONICLE 0x5d9b6c
    {"ANIMENTRY", xAnimEntry},
    // STRING: BIONICLE 0x5d9b5c
    {"ENDANIMENTRY", xEndAnimEntry},
    // STRING: BIONICLE 0x5c8a9c
    {"RATE", xRate},
    // STRING: BIONICLE 0x5d9b50
    {"FRAMERATE", xRate},
    // STRING: BIONICLE 0x5d9b44
    {"SPEEDRATE", xSpeedRate},
    // STRING: BIONICLE 0x5d9b34
    {"FRAMEDISTANCE", xSpeedRate},
    // STRING: BIONICLE 0x5d9b24
    {"SPEEDRATECYCLE", xSpeedRateCycle},
    // STRING: BIONICLE 0x5d9b14
    {"CYCLEDISTANCE", xSpeedRateCycle},
    // STRING: BIONICLE 0x5d9b08
    {"RATECONTROL", xRateControl},
    {"BLEND", xBlend},
    // STRING: BIONICLE 0x5d9b00
    {"BLENDIN", xBlend},
    // STRING: BIONICLE 0x5d9af4
    {"BLENDOUT", xBlendOut},
    // STRING: BIONICLE 0x5d9ae8
    {"TRACKROOT", xTrackRoot},
    // STRING: BIONICLE 0x5d9adc
    {"NEXTANIM", xNextAnim},
    // STRING: BIONICLE 0x5d9ad0
    {"IFNEXTANIM", xNextAnim},
    // STRING: BIONICLE 0x5d9ac0
    {"NEXTANIMAUTO", xNextAnimAuto},
    {"BLENDVEL", xBlendVel},
    // STRING: BIONICLE 0x5d9abc
    {"VEL", xVel},
    // STRING: BIONICLE 0x5d9ab0
    {"TERRINFO", xTerrInfo},
    {"HOLD", xHold},
    {"CYCLEOFF", xHold},
    // STRING: BIONICLE 0x5d9aa8
    {"LOOP", xLoop},
    // STRING: BIONICLE 0x5d9aa0
    {"CYCLEON", xLoop},
    // STRING: BIONICLE 0x5d9a90
    {"BLENDPRIORITY", xBlendPriority},
    {"LOCKBEFORE", xLockBefore},
    // STRING: BIONICLE 0x5d9a84
    {"SETANIMFLAG", xSetAnimFlag},
    // STRING: BIONICLE 0x5d9a78
    {"ACTIVATEPOI", xActivatePOI},
    // STRING: BIONICLE 0x5d9a68
    {"ACTIVATEPOIONCE", xActivatePOIOnce},
    // STRING: BIONICLE 0x5d9a5c
    {"ACTIVATESEM", xActivateSem},
    // STRING: BIONICLE 0x5d9a48
    {"ACTIVATEFUNCTION", xActivateFunction},
    // STRING: BIONICLE 0x5d9a30
    {"ACTIVATEFUNCTIONONCE", xActivateFunctionOnce},
    // STRING: BIONICLE 0x5d9a28
    {"PLAYSFX", xPlaySFX},
    // STRING: BIONICLE 0x5d9a18
    {"ACTIVELAYERS", xActiveLayers},
    // STRING: BIONICLE 0x5d9a04
    {"ACTIVELAYERSMASKOFF", xActiveLayersMaskOff},
    // STRING: BIONICLE 0x5d99f0
    {"ACTIVELAYERSMASKON", xActiveLayersMaskOn},
    // STRING: BIONICLE 0x5d99e4
    {"ANIMATTR", xAnimAttr},
    // STRING: BIONICLE 0x5d99d8
    {"TBRSCALE", xAnimEntryTBRScale},
    // STRING: BIONICLE 0x5d99cc
    {"EXITFRAME", xExitFrame},
    // STRING: BIONICLE 0x5d99c0
    {"LOOPFRAME", xLoopFrame},
    // STRING: BIONICLE 0x5d99b4
    {"ANIMGROUP", xAnimGroup},
    // STRING: BIONICLE 0x5d99a4
    {"ENDANIMGROUP", xEndAnimGroup},
    {NULL, NULL}
};

// FUNCTION: BIONICLE 0x4c7410
static void xAnimGroup(NUFPAR *fp) {
    CHARDEF *cd;
    char *name;

    if (cur_anim_group != NULL) {
        // STRING: BIONICLE 0x5d9f98
        cbError("Missing ENDANIMGROUP");
    }
    NuFParPushCom(fp, cfgtab_Anim_Group);
    if (char_anim_group_cnt >= maxcharanimgroups) {
        // STRING: BIONICLE 0x5d9f78
        cbError("Too many CHARANIMGROUPS defined");
    }
    cur_anim_group = &cur_char_def->anim_groups[cur_char_def->anim_group_cnt];
    NuFParGetWord(fp);
    name = fp->wbuff;
    cd = cur_char_def;
    cur_anim_group->name = (short)(charbaseStringAlloc(name) - cd->text_base);
    cur_anim_group->entries = cur_char_def->anim_entry_cnt;
    char_anim_group_cnt++;
    cur_anim_group->entry_cnt = 0;
    cur_char_def->anim_group_cnt++;
}

// FUNCTION: BIONICLE 0x4c74c0
static void xDefaultTerrInfo(NUFPAR *fp) {
    cur_char_def->terr_r = NuFParGetFloatRDP(fp);
    cur_char_def->terr_sy = NuFParGetFloatRDP(fp);
    cur_char_def->terr_off.y = NuFParGetFloatRDP(fp);
    NuFParGetWord(fp);
    if (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        cur_anim_entry->terr_off.x = cur_anim_entry->terr_off.y;
        cur_char_def->terr_off.y = NuRDPF(fp->wbuff);
        cur_char_def->terr_off.z = NuFParGetFloatRDP(fp);
    }
}

// FUNCTION: BIONICLE 0x4c7540
static void xDefinePOI(NUFPAR *fp) {
    CHARPOIDEF *poi;
    CHARDEF *cd;

    if (char_poi_def_cnt >= maxcharpoidefs) {
        // STRING: BIONICLE 0x5d9fb0
        cbError("Too many POI defs");
    }
    NuFParGetWord(fp);
    cd = cur_char_def;
    poi = &cd->poidefs[cd->poi_def_cnt];
    poi->name = (short)(charbaseStringAlloc(fp->wbuff) - cd->text_base);
    poi->id = (short)NuFParGetIntRDP(fp);
    char_poi_def_cnt++;
    cur_char_def->poi_def_cnt++;
}

// FUNCTION: BIONICLE 0x4c75c0
static void xDefineJoint(NUFPAR *fp) {
    CHARJOINTDEF *joint;
    CHARDEF *cd;

    if (char_joint_def_cnt >= maxcharjointdefs) {
        // STRING: BIONICLE 0x5d9fc4
        cbError("Too many joint defs");
    }
    NuFParGetWord(fp);
    cd = cur_char_def;
    joint = &cd->jointdefs[cd->joint_def_cnt];
    joint->name = (short)(charbaseStringAlloc(fp->wbuff) - cd->text_base);
    joint->id = (short)NuFParGetIntRDP(fp);
    char_joint_def_cnt++;
    cur_char_def->joint_def_cnt++;
}

// FUNCTION: BIONICLE 0x4c7640
static void xTBRScale(NUFPAR *fp) {
    cur_char_def->tbrscale.x = NuFParGetFloatRDP(fp);
    cur_char_def->tbrscale.y = NuFParGetFloatRDP(fp);
    cur_char_def->tbrscale.z = NuFParGetFloatRDP(fp);
}

// FUNCTION: BIONICLE 0x4c7680
static void xBeginAppData(NUFPAR *fp) {
    charbaseAppDataParse(fp, cur_char_def);
}

// GLOBAL: BIONICLE 0x608238
static NUFPCOMJMP cfgtab_Character[17] = {
    // STRING: BIONICLE 0x5c7ab4
    {"INCLUDE", xInclude},
    // STRING: BIONICLE 0x5d3410
    {"PATH", xPath},
    // STRING: BIONICLE 0x5c9134
    {"OBJECT", xObject},
    // STRING: BIONICLE 0x5d9998
    {"FRICTION", xFriction},
    {"ANIMGROUP", xAnimGroup},
    {"TERRINFO", xDefaultTerrInfo},
    // STRING: BIONICLE 0x5d998c
    {"DEFINEPOI", xDefinePOI},
    // STRING: BIONICLE 0x5d9978
    {"ACTIVATEGLOBALPOI", xActivateGlobalPOI},
    // STRING: BIONICLE 0x5d996c
    {"DEFINEJOINT", xDefineJoint},
    {"TBRSCALE", xTBRScale},
    // STRING: BIONICLE 0x5d995c
    {"BEGINAPPDATA", xBeginAppData},
    // STRING: BIONICLE 0x5c7a44
    {"ENDCHARACTER", xEndCharacter},
    {"BLEND", xBlend},
    {"BLENDIN", xBlend},
    {"RATE", xRate},
    {"FRAMERATE", xRate},
    {NULL, NULL}
};

// FUNCTION: BIONICLE 0x4c76a0
static CHARDEF *AllocCharDef(void) {
    CHARDEF *cd;

    cd = chardefs_free;
    if (cd != NULL) {
        chardefs_free = cd->succ;
        cd->succ = chardefs_used;
        cd->prev = NULL;
        if (chardefs_used != NULL) {
            chardefs_used->prev = cd;
        }
        cd->used = 1;
        chardefs_used = cd;
        char_def_cnt++;
    }
    return cd;
}

#define ALIGN4(x) (((x) + 3) & ~3)
#define ALIGN16(x) (((x) + 15) & ~15)

// FUNCTION: BIONICLE 0x4c76f0
void charbaseRelocateCharDef(CHARDEF *cd, VARIPTR *ptr, VARIPTR end) {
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
    unsigned int start;

    start = ALIGN4(ptr->intaddr);
    text_base = (char *)ALIGN4(start);
    ptr->intaddr = ALIGN4(start);
    anim_groups = (CHARANIMGROUP *)ALIGN4(ptr->intaddr + cd->text_size);
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->text_size);
    anim_entries = (CHARANIMENTRY *)ALIGN4(ptr->intaddr + cd->anim_group_cnt * sizeof(CHARANIMGROUP));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->anim_group_cnt * sizeof(CHARANIMGROUP));
    anims = (CHARANIM *)ALIGN4(ptr->intaddr + cd->anim_entry_cnt * sizeof(CHARANIMENTRY));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->anim_entry_cnt * sizeof(CHARANIMENTRY));
    poidefs = (CHARPOIDEF *)ALIGN4(ptr->intaddr + cd->anim_cnt * sizeof(CHARANIM));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->anim_cnt * sizeof(CHARANIM));
    jointdefs = (CHARJOINTDEF *)ALIGN4(ptr->intaddr + cd->poi_def_cnt * sizeof(CHARPOIDEF));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->poi_def_cnt * sizeof(CHARPOIDEF));
    activepoi_base = (CHARANIMPOIINFO *)ALIGN4(ptr->intaddr + cd->joint_def_cnt * sizeof(CHARJOINTDEF));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->joint_def_cnt * sizeof(CHARJOINTDEF));
    sem_base = (CHARANIMSEM *)ALIGN4(ptr->intaddr + cd->active_poi_cnt * sizeof(CHARANIMPOIINFO));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->active_poi_cnt * sizeof(CHARANIMPOIINFO));
    animflag_base = (CHARANIMFLAG *)ALIGN4(ptr->intaddr + cd->sem_cnt * sizeof(CHARANIMSEM));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->sem_cnt * sizeof(CHARANIMSEM));
    animnext_base = (CHARANIMNEXT *)ALIGN4(ptr->intaddr + cd->animflag_cnt * sizeof(CHARANIMFLAG));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->animflag_cnt * sizeof(CHARANIMFLAG));
    animsfx_base = (CHARANIMSFX *)ALIGN4(ptr->intaddr + cd->animnext_cnt * sizeof(CHARANIMNEXT));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->animnext_cnt * sizeof(CHARANIMNEXT));
    animlayer_base = (CHARANIMLAYERINFO *)ALIGN4(ptr->intaddr + cd->animsfx_cnt * sizeof(CHARANIMSFX));
    ptr->intaddr = ALIGN4(ptr->intaddr + cd->animsfx_cnt * sizeof(CHARANIMSFX));
    ptr->intaddr += cd->animlayer_cnt * sizeof(CHARANIMLAYERINFO);
    NuMemMove(text_base, cd->text_base, cd->text_size);
    NuMemMove(anim_groups, cd->anim_groups, cd->anim_group_cnt * sizeof(CHARANIMGROUP));
    NuMemMove(anim_entries, cd->anim_entries, cd->anim_entry_cnt * sizeof(CHARANIMENTRY));
    NuMemMove(anims, cd->anims, cd->anim_cnt * sizeof(CHARANIM));
    NuMemMove(poidefs, cd->poidefs, cd->poi_def_cnt * sizeof(CHARPOIDEF));
    NuMemMove(jointdefs, cd->jointdefs, cd->joint_def_cnt * sizeof(CHARJOINTDEF));
    NuMemMove(activepoi_base, cd->activepoi_base, cd->active_poi_cnt * sizeof(CHARANIMPOIINFO));
    NuMemMove(sem_base, cd->sem_base, cd->sem_cnt * sizeof(CHARANIMSEM));
    NuMemMove(animflag_base, cd->animflag_base, cd->animflag_cnt * sizeof(CHARANIMFLAG));
    NuMemMove(animnext_base, cd->animnext_base, cd->animnext_cnt * sizeof(CHARANIMNEXT));
    NuMemMove(animsfx_base, cd->animsfx_base, cd->animsfx_cnt * sizeof(CHARANIMSFX));
    NuMemMove(animlayer_base, cd->animlayer_base, cd->animlayer_cnt * sizeof(CHARANIMLAYERINFO));
    NuThreadDisableThreadSwap();
    cd->anim_groups = anim_groups;
    cd->anim_entries = anim_entries;
    cd->anims = anims;
    cd->poidefs = poidefs;
    cd->jointdefs = jointdefs;
    cd->activepoi_base = activepoi_base;
    cd->sem_base = sem_base;
    cd->animflag_base = animflag_base;
    cd->animnext_base = animnext_base;
    cd->text_base = text_base;
    cd->animsfx_base = animsfx_base;
    cd->animlayer_base = animlayer_base;
    ptr->intaddr = ALIGN4(ptr->intaddr);
    cd->def_start.intaddr = start;
    cd->def_end = *ptr;
    NuThreadEnableThreadSwap();
}

// FUNCTION: BIONICLE 0x4c79e0
CHARDEF *charbaseDefineCharacterByName(NUFPAR *fp, char *name, VARIPTR *ptr, VARIPTR end) {
    CHARDEF *prev;
    CHARDEF *succ;
    CHARDEF *rv;
    short used;

    NuFParPushCom(fp, cfgtab_Character);
    cur_fp = fp;
    cur_char_def = AllocCharDef();
    if (cur_char_def == NULL) {
        // STRING: BIONICLE 0x5d9fdc
        cbError("Too many characters defined");
    }
    prev = cur_char_def->prev;
    succ = cur_char_def->succ;
    used = cur_char_def->used;
    memset(cur_char_def, 0, sizeof(CHARDEF));
    cur_char_def->prev = prev;
    cur_char_def->succ = succ;
    cur_char_def->used = used;
    // STRING: BIONICLE 0x5d9fd8
    cur_char_def->text_base = charbaseStringAlloc("!");
    rv = cur_char_def;
    rv->anim_groups = &char_anim_groups[char_anim_group_cnt];
    rv->anim_entries = &char_anim_entrys[char_anim_entry_cnt];
    rv->anims = &char_anims[char_anim_cnt];
    rv->activepoi_base = &char_anim_pois[char_anim_poi_cnt];
    rv->jointdefs = &char_joint_defs[char_joint_def_cnt];
    rv->poidefs = &char_poi_defs[char_poi_def_cnt];
    rv->sem_base = &char_anim_sems[char_anim_sem_cnt];
    rv->animflag_base = &char_anim_flags[char_anim_flag_cnt];
    rv->animnext_base = &char_anim_nexts[char_anim_next_cnt];
    rv->animsfx_base = &char_anim_sfxs[char_anim_sfx_cnt];
    rv->animlayer_base = &char_anim_layers[char_anim_layer_cnt];
    cur_char_def->name = (short)(charbaseStringAlloc(name) - rv->text_base);
    cur_char_def->friction = 0.9f;
    cur_char_def->anim_group_cnt = 0;
    cur_char_def->anim_entry_cnt = 0;
    cur_char_def->anim_cnt = 0;
    cur_char_def->global_poi_cnt = 0;
    cur_char_def->active_poi_cnt = 0;
    cur_char_def->tbrscale.x = 1.0f;
    cur_char_def->tbrscale.y = 1.0f;
    cur_char_def->tbrscale.z = 1.0f;
    cur_char_def->appdata = charbaseAppDataAlloc();
    cur_char_def->terr_r = charsys_terr_r;
    cur_char_def->terr_sy = charsys_terr_sy;
    cur_char_def->terr_off = charsys_terr_off;
    cur_anim_group = NULL;
    cur_anim_entry = NULL;
    cur_char_buffer_end = end;
    cur_character_default_blend_time = 0.1f;
    cur_character_default_rate = 24.0f;
    cur_char_buffer_ptr = ptr;
    return cur_char_def;
}

// FUNCTION: BIONICLE 0x4c7c10
CHARDEF *charbaseFindCharDef(char *name) {
    CHARDEF *cd;

    for (cd = chardefs_used; cd != NULL; cd = cd->succ) {
        if (NuStrICmp(name, cd->text_base + cd->name) == 0) {
            return cd;
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4c7c50
CHARDEF *charbaseGetCharDef(CHARDEF *cd) {
    if (cd == NULL) {
        return chardefs_used;
    }
    return cd->succ;
}

// FUNCTION: BIONICLE 0x4c7c70
int charbaseCloseCharDef(CHARDEF *cd) {
    int i;
    int rv;

    rv = 0;
    if (cd != NULL) {
        if (cd->refcnt != 0) {
            cd->refcnt--;
            if (cd->refcnt == 0) {
                for (i = 0; i < cd->anim_cnt; i++) {
                    cd->anims[i].anim = NULL;
                }
                if (cd->obj != NULL) {
                    NuHGobjDestroy(cd->obj);
                }
                cd->obj = NULL;
            }
        }
        rv = cd->refcnt;
    }
    return rv;
}

// GLOBAL: BIONICLE 0x617238
static char *charbase_platform = "PC";

// FUNCTION: BIONICLE 0x4c7ce0
int charbaseInitCharDef(CHARDEF *cd, VARIPTR *ptr, VARIPTR end, char *prefix) {
    int n;
    char fname[256];
    char fnameps[256];
    char tempfname[256];
    void *fph;
    int obj_handle;
    int anim_handle;
    int anim_size;
    VARIPTR objhdr;

    if (cd->refcnt == 0) {
        ptr->intaddr = (ptr->intaddr + 0x3f) & 0xffffffc0;
        cd->start = *ptr;
        if (charbase_usepakfile) {
            if (cd->data_path >= 0) {
                if (prefix != NULL) {
                    // STRING: BIONICLE 0x5da010
                    sprintf(fname, "%s\\%s%s_%s.pak", cd->text_base + cd->data_path, prefix, cd->text_base + cd->name, charbase_platform);
                } else {
                    // STRING: BIONICLE 0x5da000
                    sprintf(fname, "%s\\%s_%s.pak", cd->text_base + cd->data_path, cd->text_base + cd->name, charbase_platform);
                }
                fph = NuFilePakLoad(fname, ptr, end, 16);
                if (fph == NULL && prefix != NULL) {
                    sprintf(fname, "%s\\%s_%s.pak", cd->text_base + cd->data_path, cd->text_base + cd->name, charbase_platform);
                    fph = NuFilePakLoad(fname, ptr, end, 16);
                }
                if (fph != NULL) {
                    NuStrCpy(tempfname, cd->text_base + cd->obj_name);
                    if (prefix != NULL) {
                        sprintf(fnameps, "%s%s", prefix, tempfname);
                        NuStrCpy(tempfname, fnameps);
                    }
                    NuStrCat(tempfname, geom_ext);
                    obj_handle = NuFilePakGetItem(fph, tempfname);
                    if (obj_handle == 0 && prefix != NULL) {
                        NuStrCpy(tempfname, cd->text_base + cd->obj_name);
                        NuStrCat(tempfname, geom_ext);
                        obj_handle = NuFilePakGetItem(fph, tempfname);
                    }
                    NuFilePakSetItemRequired(fph, obj_handle, 1);
                    for (n = 0; n < cd->anim_cnt; n++) {
                        if (!cd->anims[n].noload) {
                            NuStrCpy(tempfname, cd->text_base + cd->anims[n].anim_name);
                            NuStrCat(tempfname, cd->anims[n].bsa ? bsa_ext : ani_ext);
                            anim_handle = NuFilePakGetItem(fph, tempfname);
                            cd->anims[n].anim = (NUANIMDATA2 *)anim_handle;
                            NuFilePakSetItemRequired(fph, anim_handle, 1);
                        }
                    }
                    ptr->intaddr -= NuFilePakCondense(fph);
                    NuFilePakGetItemInfo(fph, obj_handle, (void **)&objhdr, NULL);
                    cd->obj = NuGHGFixup(objhdr, ptr, end);
                    for (n = 0; n < cd->anim_cnt; n++) {
                        if (!cd->anims[n].noload) {
                            NuFilePakGetItemInfo(fph, (int)cd->anims[n].anim, (void **)&cd->anims[n].animhdr, &anim_size);
                            cd->anims[n].anim = NuAnimData2Fixup(anim_size, &cd->anims[n].animhdr);
                        }
                    }
                    charbaseFixAnimEntries(cd);
                    cd->end = *ptr;
                    goto done;
                }
            }
            NuFileExists(fname);
        }
        if (cd->data_path >= 0) {
            NuStrCpy(fname, cd->text_base + cd->data_path);
            NuStrCat(fname, "\\");
        } else {
            fname[0] = '\0';
        }
        NuStrCat(fname, cd->text_base + cd->obj_name);
        NuStrCat(fname, geom_ext);
        if (prefix != NULL) {
            char path[256];
            char filename[256];
            char ext[8];

            ((void (*)(char *, char *, int))NuStrGetExt)(ext, fname, 8);
            ((void (*)(char *, char *, int))NuStrGetPath)(path, fname, 256);
            ((void (*)(char *, char *, int))NuStrGetFilenameNoExt)(filename, fname, 256);
            NuStrCpy(fname, path);
            NuStrCat(fname, "\\");
            // STRING: BIONICLE 0x5c97e8
            NuStrCat(fname, "hr_");
            NuStrCat(fname, filename);
            NuStrCat(fname, ".");
            NuStrCat(fname, ext);
        }
        cd->obj = NuGHGRead(fname, ptr, end);
        if (cd->obj == NULL && prefix != NULL) {
            if (cd->data_path >= 0) {
                NuStrCpy(fname, cd->text_base + cd->data_path);
                NuStrCat(fname, "\\");
            } else {
                fname[0] = '\0';
            }
            NuStrCat(fname, cd->text_base + cd->obj_name);
            NuStrCat(fname, geom_ext);
            cd->obj = NuGHGRead(fname, ptr, end);
        }
        for (n = 0; n < cd->anim_cnt; n++) {
            if (!cd->anims[n].noload) {
                if (cd->data_path >= 0) {
                    NuStrCpy(fname, cd->text_base + cd->data_path);
                    NuStrCat(fname, "\\");
                } else {
                    fname[0] = '\0';
                }
                NuStrCat(fname, cd->text_base + cd->anims[n].anim_name);
                NuStrCat(fname, cd->anims[n].bsa ? bsa_ext : ani_ext);
                cd->anims[n].anim = NuAnimData2LoadBuffEx(fname, ptr, &end, &cd->anims[n].animhdr);
            }
        }
        cd->end = *ptr;
    }
    charbaseFixAnimEntries(cd);
done:
    cd->refcnt++;
    return cd->refcnt;
}

// FUNCTION: BIONICLE 0x4c8270
static void charbaseLoadAnim(CHARDEF *cd, CHARANIM *anim, VARIPTR *buffer, VARIPTR end) {
    char fname[256];

    if (cd->data_path >= 0) {
        NuStrCpy(fname, cd->text_base + cd->data_path);
        NuStrCat(fname, "\\");
    } else {
        fname[0] = '\0';
    }
    NuStrCat(fname, cd->text_base + anim->anim_name);
    NuStrCat(fname, anim->bsa ? bsa_ext : ani_ext);
    if (anim->anim == NULL) {
        anim->anim = NuAnimData2LoadBuffEx(fname, buffer, &end, &anim->animhdr);
        anim->animhdr = NULL;
    }
}

// FUNCTION: BIONICLE 0x4c8330
void charbaseLoadAnimationStateId(CHARDEF *cd, int state, VARIPTR *buffer, VARIPTR end) {
    CHARANIMGROUP *ag;
    CHARANIMENTRY *e;
    CHARANIM *ca_anim;
    CHARANIM *ca_bsa;
    int i;

    if (state >= 0 && state < cd->anim_group_cnt) {
        ag = &cd->anim_groups[state];
        for (i = 0; i < ag->entry_cnt; i++) {
            e = &cd->anim_entries[ag->entries + i];
            ca_anim = &cd->anims[e->anim];
            if (ca_anim->noload) {
                charbaseLoadAnim(cd, ca_anim, buffer, end);
            }
            if (e->bsa >= 0) {
                ca_bsa = &cd->anims[e->bsa];
                if (ca_bsa->noload) {
                    charbaseLoadAnim(cd, ca_bsa, buffer, end);
                }
            }
            charbaseFixAnimEntry(cd, e);
        }
    }
}

// FUNCTION: BIONICLE 0x4c8410
void charbaseUnloadAnimationStateId(CHARDEF *cd, int state) {
    CHARANIMGROUP *ag;
    CHARANIMENTRY *e;
    CHARANIM *ca_anim;
    CHARANIM *ca_bsa;
    int i;

    if (state >= 0 && state < cd->anim_group_cnt) {
        ag = &cd->anim_groups[state];
        for (i = 0; i < ag->entry_cnt; i++) {
            e = &cd->anim_entries[ag->entries + i];
            ca_anim = &cd->anims[e->anim];
            if (ca_anim->noload) {
                ca_anim->anim = NULL;
                ca_anim->animhdr = NULL;
            }
            if (e->bsa >= 0) {
                ca_bsa = &cd->anims[e->bsa];
                if (ca_bsa->noload) {
                    ca_bsa->anim = NULL;
                    ca_bsa->animhdr = NULL;
                }
            }
        }
    }
}

// FUNCTION: BIONICLE 0x4c84a0
void charbaseUnloadAnimations(CHARDEF *cd) {
    int state;

    for (state = 0; state < cd->anim_group_cnt; state++) {
        charbaseUnloadAnimationStateId(cd, state);
    }
}

// FUNCTION: BIONICLE 0x4c84d0
int charbaseFindAnimState(CHARINST *i, char *name) {
    int n;

    for (n = 0; n < i->cd->anim_group_cnt; n++) {
        if (NuStrICmp(name, i->cd->text_base + i->cd->anim_groups[n].name) == 0) {
            return n;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4c8520
int charbaseFindAnimStateByDef(CHARDEF *cd, char *name) {
    int n;

    for (n = 0; n < cd->anim_group_cnt; n++) {
        if (NuStrICmp(name, cd->text_base + cd->anim_groups[n].name) == 0) {
            return n;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4c8570
CHARANIMNEXT *EvalNextAnim(CHARINST *i, CHARANIMSTATE *st, CHARANIMENTRY *en, int nextstate) {
    float cycle;
    int n;
    CHARDEF *cd;
    CHARANIMNEXT *nxt;
    short ng;

    cd = i->cd;
    if (st == NULL || en == NULL || en->anim < 0 || cd->anims[en->anim].anim == NULL) {
        return NULL;
    }
    cycle = st->time / NuAnimEndFrameOld((NUANIMDATA *)cd->anims[en->anim].anim);
    ng = (short)nextstate;
    nxt = &cd->animnext_base[en->next] - 1;
    for (n = 0; n < en->next_cnt; n++) {
        nxt++;
        if (nxt->group == ng) {
            if (nxt->use_frames) {
                if (!(st->time > nxt->if_cycle_le) && !(st->time < nxt->if_cycle_ge) && st->loopcnt >= nxt->after) {
                    return nxt;
                }
            } else {
                if (!(cycle > nxt->if_cycle_le) && !(cycle < nxt->if_cycle_ge) && st->loopcnt >= nxt->after) {
                    return nxt;
                }
            }
        }
    }
    return NULL;
}

// FUNCTION: BIONICLE 0x4c8eb0
void charbaseModuleFree(CHARINST *i) {
    int n;

    for (n = 0; n < char_modules_cnt; n++) {
        if (char_modules[n].module.destroy != NULL) {
            char_modules[n].module.destroy(i, (char *)i + sizeof(CHARINST) + char_modules[n].offset);
        }
    }
}

// FUNCTION: BIONICLE 0x4c8ef0
void charbaseFreeInst(CHARINST *ci) {
    if (ci != NULL) {
        charbaseModuleFree(ci);
        if (ci->tbrinfo.handle != 0) {
            tbrRelease(ci->tbrinfo.handle);
        }
        NuLstFree((NULNKHDR *)ci);
    }
}

// FUNCTION: BIONICLE 0x4c8f20
void charbaseModuleAlloc(CHARINST *i) {
    int n;

    for (n = 0; n < char_modules_cnt; n++) {
        if (char_modules[n].module.create != NULL) {
            char_modules[n].module.create(i, (char *)i + sizeof(CHARINST) + char_modules[n].offset);
        }
    }
}

// FUNCTION: BIONICLE 0x4c8f60
CHARINST *charbaseAllocInstByCharDef(CHARDEF *cd) {
    CHARINST *i;
    NUVEC vec;
    int n;

    i = NULL;
    if (cd != NULL && cd->refcnt != 0) {
        i = (CHARINST *)NuLstAllocFree(charinst_pool);
        if (i != NULL) {
            i->mtx = numtx_identity;
            i->cd = cd;
            for (n = 0; n < 8; n++) {
                i->ratecontrols[n] = 0.0f;
            }
            i->poilist_tail = NULL;
            i->poilist_head = NULL;
            i->post_rfn = NULL;
            i->jointlist_head = NULL;
            i->jointlist_tail = NULL;
            i->tbrinfo.handle = 0;
            i->lastpos.x = i->lastpos.y = i->lastpos.z = 3.4028235e+38f;
            i->tbrinfo.scale.x = cd->tbrscale.x;
            i->tbrinfo.scale.y = cd->tbrscale.y;
            i->tbrinfo.scale.z = cd->tbrscale.z;
            i->tbrinfo.timebaserender = 0;
            i->tbrinfo.inhibit = 0;
            i->tbrinfo.min = i->cd->obj->min;
            i->tbrinfo.max = i->cd->obj->max;
            i->terr_r = charsys_terr_r;
            i->terr_sy = charsys_terr_sy;
            i->terr_off = charsys_terr_off;
            if (cd->anim_groups != NULL && cd->anim_groups->entries != 0) {
                i->terr_r = cd->anim_entries[cd->anim_groups->entries].terr_r;
                i->terr_sy = cd->anim_entries[cd->anim_groups->entries].terr_sy;
                i->terr_off = cd->anim_entries[cd->anim_groups->entries].terr_off;
            }
            i->terr_yoff = i->terr_off.y;
            NuVecAdd(&i->tbrinfo.offset, &cd->obj->min, &cd->obj->max);
            NuVecScale(&i->tbrinfo.offset, &i->tbrinfo.offset, 0.5f);
            NuVecSub(&vec, &i->tbrinfo.max, &i->tbrinfo.min);
            if (vec.x > vec.y || vec.z > vec.y) {
                i->tbrinfo.orientation = TBR_LANDSCAPE;
            } else {
                i->tbrinfo.orientation = TBR_PORTRAIT;
            }
            i->cur_state.state = -1;
            i->next_state.state = -1;
            i->state_cache = -1;
            i->rootfn = NULL;
            i->disable_shadow = 0;
            i->layer_on_mask = 0;
            i->layer_off_mask = 0;
            i->speedscale = 1.0f;
            i->anim_flags = 0;
            i->anim_flags_on = 0;
            i->anim_flags_off = 0;
            charbaseSetAnim(i, 0, 1);
            NuLstAttachTail(charinst_pool, (NULNKHDR *)i);
            charbaseModuleAlloc(i);
        }
    }
    return i;
}

// FUNCTION: BIONICLE 0x4c9200
static void charbaseProcessSFXs(CHARINST *i, CHARANIMENTRY *e, float time, float oldtime) {
    CHARANIMSFX *sfx;
    int n;

    n = e->sfxcnt;
    while (n != 0) {
        n--;
        sfx = &i->cd->animsfx_base[e->sfxs + n];
        if (time >= sfx->time && oldtime < sfx->time) {
            charbaseSFXPlay(sfx->id, (NUVEC *)&i->mtx._30, 100.0f);
        }
    }
}

// FUNCTION: BIONICLE 0x4c9260
void charbaseModuleUpdate(CHARINST *i) {
    int n;

    for (n = 0; n < char_modules_cnt; n++) {
        if (char_modules[n].module.process != NULL) {
            char_modules[n].module.process(i, (char *)i + sizeof(CHARINST) + char_modules[n].offset);
        }
    }
}

// FUNCTION: BIONICLE 0x4ca240
int charbaseFindPOI(CHARINST *i, char *name) {
    CHARDEF *cd;
    int n;

    cd = i->cd;
    for (n = 0; n < cd->poi_def_cnt; n++) {
        if (NuStrICmp(cd->text_base + cd->poidefs[n].name, name) == 0) {
            return n;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4ca290
int charbaseFindPOIByDef(CHARDEF *cd, char *name) {
    int n;

    for (n = 0; n < cd->poi_def_cnt; n++) {
        if (NuStrICmp(cd->text_base + cd->poidefs[n].name, name) == 0) {
            return n;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4ca2e0
static void charbaseProcessSems(CHARINST *i) {
    CHARANIMSEM *sems;
    CHARANIMSEM *semlist[32];
    CHARANIMSEM **sems_ptr;
    int semcnt;
    int ix;

    semcnt = 0;
    if (i->cur_state.state != -1 && i->cur_state.entry != NULL) {
        ix = i->cur_state.entry->sem_cnt;
        sems = &i->cd->sem_base[i->cur_state.entry->sems + ix];
        while (sems != &i->cd->sem_base[i->cur_state.entry->sems]) {
            sems--;
            ix--;
            if (i->cur_state.cycle_time >= sems->from && i->cur_state.cycle_time <= sems->to) {
                if (!(i->cur_state.sem_db & (1 << ix)) && sems->handler_id != -1) {
                    if (sems->debounce) {
                        i->cur_state.sem_db |= 1 << ix;
                    }
                    semlist[semcnt] = sems;
                    semcnt++;
                }
            }
        }
    }
    if (i->next_state.state != -1 && i->next_state.entry != NULL) {
        ix = i->next_state.entry->sem_cnt;
        sems = &i->cd->sem_base[i->next_state.entry->sems + ix];
        while (sems != &i->cd->sem_base[i->next_state.entry->sems]) {
            sems--;
            ix--;
            if (i->next_state.cycle_time >= sems->from && i->next_state.cycle_time <= sems->to) {
                if (!(i->next_state.sem_db & (1 << ix)) && sems->handler_id != -1) {
                    if (sems->debounce) {
                        i->next_state.sem_db |= 1 << ix;
                    }
                    semlist[semcnt] = sems;
                    semcnt++;
                }
            }
        }
    }
    sems_ptr = &semlist[semcnt];
    while (sems_ptr != semlist) {
        sems_ptr--;
        char_anim_semhandlers[(*sems_ptr)->handler_id].EventFn(i, *sems_ptr, i->sem_data);
    }
}

// FUNCTION: BIONICLE 0x4ca470
void charbaseProcessAnimFlags(CHARINST *i) {
    CHARANIMFLAG *af;
    unsigned int old_anim_flags;

    old_anim_flags = i->anim_flags;
    i->anim_flags = 0;
    if (i->cur_state.state != -1 && i->cur_state.entry != NULL) {
        af = &i->cd->animflag_base[i->cur_state.entry->anim_flags + i->cur_state.entry->anim_flag_cnt];
        while (af != &i->cd->animflag_base[i->cur_state.entry->anim_flags]) {
            af--;
            if (af->use_frames) {
                if (i->cur_state.time >= af->from && i->cur_state.time <= af->to) {
                    i->anim_flags |= af->bit_mask;
                }
            } else {
                if (i->cur_state.cycle_time >= af->from && i->cur_state.cycle_time <= af->to) {
                    i->anim_flags |= af->bit_mask;
                }
            }
        }
    }
    if (i->next_state.state != -1 && i->next_state.entry != NULL) {
        af = &i->cd->animflag_base[i->next_state.entry->anim_flags + i->next_state.entry->anim_flag_cnt];
        while (af != &i->cd->animflag_base[i->next_state.entry->anim_flags]) {
            af--;
            if (af->use_frames) {
                if (i->next_state.time >= af->from && i->next_state.time <= af->to) {
                    i->anim_flags |= af->bit_mask;
                }
            } else {
                if (i->next_state.cycle_time >= af->from && i->next_state.cycle_time <= af->to) {
                    i->anim_flags |= af->bit_mask;
                }
            }
        }
    }
    i->anim_flags_on = (i->anim_flags ^ old_anim_flags) & i->anim_flags;
    i->anim_flags_off = ~i->anim_flags & (i->anim_flags ^ old_anim_flags);
}

// FUNCTION: BIONICLE 0x4ca600
int charbaseGetPOIMtx(CHARINST *i, NUMTX *mtx_array, char *poiname, NUMTX *mtx) {
    CHARDEF *cd;
    int n;

    if (mtx_array == NULL) {
        mtx_array = global_mtx_array;
    }
    cd = i->cd;
    for (n = 0; n < cd->poi_def_cnt; n++) {
        if (NuStrICmp(cd->text_base + cd->poidefs[n].name, poiname) == 0) {
            NuHGobjPOILocalMtxFromIX(cd->obj, cd->obj->poi_ixs[cd->poidefs[n].id], mtx_array, mtx);
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4ca680
static void charbaseProcessGlobalPOIChannels(CHARINST *i, NUMTX *mtx_array) {
    CHARANIMPOIINFO *poiinfo;
    NUMTX mtx;
    NUMTX *poimtx;
    int poiid;
    int n;
    int id;
    short handler;

    poiinfo = i->cd->activepoi_base;
    for (n = 0; n < i->cd->global_poi_cnt; n++, poiinfo++) {
        poimtx = NULL;
        id = poiinfo->id;
        if (id >= 0) {
            poiid = i->cd->poidefs[id].id;
            if (poiid < i->cd->obj->num_poi_ixs) {
                NuHGobjPOILocalMtxFromIX(i->cd->obj, i->cd->obj->poi_ixs[poiid], mtx_array, &mtx);
                poimtx = &mtx;
            }
        }
        handler = poiinfo->handler;
        if (handler >= 0 && handler < char_anim_poidatahandlers_cnt && char_anim_poidatahandlers[handler].ChannelFn != NULL) {
            char_anim_poidatahandlers[handler].ChannelFn(i, poimtx, i->poi_channel_data, poiinfo);
        }
    }
}

// FUNCTION: BIONICLE 0x4ca730
static void charbaseProcessPOIChannels(CHARINST *i, NUMTX *mtx_array) {
    CHARANIMPOIINFO *poiinfo;
    NUMTX mtx;
    NUMTX *poimtx;
    int poiid;
    CHARANIMPOIINFO *infos[32];
    CHARANIMPOIINFO **info_ptr;
    int infocnt;
    int cnt;
    int n;
    int dupe;
    int id;
    unsigned int bit;

    infocnt = 0;
    if (i->cur_state.state != -1 && i->cur_state.entry != NULL) {
        cnt = i->cur_state.entry->activepoicnt;
        poiinfo = &i->cd->activepoi_base[i->cur_state.entry->activepois + cnt];
        while (cnt != 0) {
            poiinfo--;
            cnt--;
            if (i->cur_state.cycle_time >= poiinfo->from && i->cur_state.cycle_time <= poiinfo->to) {
                if ((!poiinfo->debounce || !(i->cur_state.poi_db & (1 << cnt))) && poiinfo->handler >= 0) {
                    bit = 1 << cnt;
                    if (!(i->cur_state.poi_db & bit)) {
                        poiinfo->first_call = 1;
                    }
                    infos[infocnt] = poiinfo;
                    i->cur_state.poi_db |= bit;
                    infocnt++;
                }
            }
        }
    }
    if (i->next_state.state != -1 && i->next_state.entry != NULL) {
        cnt = i->next_state.entry->activepoicnt;
        poiinfo = &i->cd->activepoi_base[i->next_state.entry->activepois + cnt];
        while (cnt != 0) {
            poiinfo--;
            cnt--;
            if (i->next_state.cycle_time >= poiinfo->from && i->next_state.cycle_time <= poiinfo->to) {
                if ((!poiinfo->debounce || !(i->next_state.poi_db & (1 << cnt))) && poiinfo->handler >= 0) {
                    dupe = 0;
                    for (n = 0; n < infocnt; n++) {
                        if (infos[n] == poiinfo) {
                            dupe = 1;
                        }
                    }
                    if (!dupe) {
                        if (!(i->next_state.poi_db & (1 << cnt))) {
                            poiinfo->first_call = 1;
                        }
                        infos[infocnt] = poiinfo;
                        infocnt++;
                    }
                    i->next_state.poi_db |= 1 << cnt;
                }
            }
        }
    }
    info_ptr = &infos[infocnt];
    while (info_ptr != infos) {
        info_ptr--;
        poiinfo = *info_ptr;
        poimtx = NULL;
        id = poiinfo->id;
        if (id >= 0) {
            poiid = i->cd->poidefs[id].id;
            if (poiid < i->cd->obj->num_poi_ixs) {
                NuHGobjPOILocalMtxFromIX(i->cd->obj, i->cd->obj->poi_ixs[poiid], mtx_array, &mtx);
                poimtx = &mtx;
            }
        }
        id = poiinfo->handler;
        if (id < char_anim_poidatahandlers_cnt && id >= 0 && char_anim_poidatahandlers[id].ChannelFn != NULL) {
            char_anim_poidatahandlers[id].ChannelFn(i, poimtx, i->poi_channel_data, poiinfo);
        }
        poiinfo->first_call = 0;
    }
}

// FUNCTION: BIONICLE 0x4ca980
static void charbaseProcessPOIListApprox(CHARINST *i, NUMTX *mtx_array) {
    CHARPOIREQ *req;
    NUMTX mtx;
    NUMTX *poimtx;

    for (req = i->poilist_head; req != NULL; req = req->succ) {
        if (req->Fn != NULL) {
            poimtx = NULL;
            if (req->id >= 0 && req->id < i->cd->obj->num_poi_ixs) {
                NuHGobjPOILocalMtxFromIX(i->cd->obj, i->cd->obj->poi_ixs[req->id], mtx_array, &mtx);
                poimtx = &mtx;
            }
            req->Fn(i, poimtx, req->data, req->poi);
        }
    }
}

// FUNCTION: BIONICLE 0x4ca9f0
void charbaseFlushPOIList(CHARINST *i) {
    if (i->poilist_tail != NULL) {
        i->poilist_tail->succ = poireqs_free;
        poireqs_free = i->poilist_head;
        i->poilist_tail = NULL;
        i->poilist_head = NULL;
    }
}

// FUNCTION: BIONICLE 0x4caa30
int charbaseFindJoint(CHARINST *i, char *name) {
    CHARDEF *cd;
    int n;

    cd = i->cd;
    for (n = 0; n < cd->joint_def_cnt; n++) {
        if (NuStrICmp(cd->text_base + cd->jointdefs[n].name, name) == 0) {
            return n;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4caa80
int charbaseFindJointByDef(CHARDEF *cd, char *name) {
    int n;

    for (n = 0; n < cd->joint_def_cnt; n++) {
        if (NuStrICmp(cd->text_base + cd->jointdefs[n].name, name) == 0) {
            return n;
        }
    }
    return -1;
}

// FUNCTION: BIONICLE 0x4caad0
int charbaseRequestJoint(CHARINST *i, int id, charjointfn *Fn, void *data) {
    CHARJOINTREQ *rv;
    int jointid;

    if (i != NULL && i->cd != NULL && i->cd->obj != NULL && id >= 0 && id < i->cd->joint_def_cnt) {
        jointid = i->cd->jointdefs[id].id;
        if (jointid >= 0 && jointid < i->cd->obj->num_joint_ixs && jointreqs_free != NULL) {
            rv = jointreqs_free;
            jointreqs_free = rv->succ;
            rv->succ = NULL;
            rv->prev = i->jointlist_tail;
            i->jointlist_tail = rv;
            if (rv->prev != NULL) {
                rv->prev->succ = rv;
            } else {
                i->jointlist_head = rv;
            }
            rv->id = jointid;
            rv->Fn = Fn;
            rv->data = data;
            return 1;
        }
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4cab70
int charbaseProcessJointList(CHARINST *i, void **joint_data, int *joints, int size) {
    CHARJOINTREQ *req;
    int count;

    count = 0;
    for (req = i->jointlist_head; req != NULL; req = req->succ) {
        if (count >= size) {
            return 0;
        }
        if (req->Fn != NULL) {
            joint_data[count] = req;
            joints[count] = req->id;
            count++;
        }
    }
    joint_data[count] = NULL;
    joints[count] = -1;
    return count;
}

// FUNCTION: BIONICLE 0x4cabd0
static unsigned short charbaseLayerMask(CHARANIMSTATE *s, int n, CHARANIMLAYERINFO *layers, int ix) {
    int j;
    unsigned short mask;

    mask = 0;
    for (j = 0; j < n; j++) {
        if (s->cycle_time >= layers[j].from && s->cycle_time <= layers[j].to) {
            mask |= layers[j].layer_mask[ix];
        }
    }
    return mask;
}

// FUNCTION: BIONICLE 0x4cad80
static void charbaseEvalAnimEntry(CHARINST *i, CHARANIMSTATE *cas, CHARANIMENTRY *cae, unsigned short *layer_mask) {
    CHARDEF *cd;

    cd = i->cd;
    if (cae->layer_on_cnt) {
        i->layer_on_mask |= charbaseLayerMask(cas, cae->layer_on_cnt, &cd->animlayer_base[cae->layers_on], 0);
        i->layer_on_mask &= ~charbaseLayerMask(cas, cae->layer_on_cnt, &cd->animlayer_base[cae->layers_on], 1);
    }
    if (cae->layer_off_cnt) {
        i->layer_off_mask |= charbaseLayerMask(cas, cae->layer_off_cnt, &cd->animlayer_base[cae->layers_off], 0);
        i->layer_off_mask &= ~charbaseLayerMask(cas, cae->layer_off_cnt, &cd->animlayer_base[cae->layers_off], 1);
    }
    if (cae->layer_cnt) {
        *layer_mask |= charbaseLayerMask(cas, cae->layer_cnt, &cd->animlayer_base[cae->layers], 0);
    }
}

// FUNCTION: BIONICLE 0x4cae80
static void charbaseGetEntryAnims(CHARINST *i, CHARANIMENTRY *cae, float *time, NUANIMDATA2 **anm, NUANIMDATA2 **bsa) {
    CHARDEF *cd;
    float endframe;

    cd = i->cd;
    if (cae->anim >= 0) {
        *anm = cd->anims[cae->anim].anim;
    }
    if (cae->bsa >= 0) {
        *bsa = cd->anims[cae->bsa].anim;
    }
    if (cae->backwards) {
        if (cae->anim >= 0) {
            endframe = NuAnimEndFrameOld((NUANIMDATA *)cd->anims[cae->anim].anim);
            *time = endframe - *time;
        } else {
            endframe = 1.0f;
            *time = endframe - *time;
        }
    }
}

// FUNCTION: BIONICLE 0x4caf10
static void charbaseAnimBuffEvalCB(NUMTX *WT, CHARJOINTREQ *req) {
    if (req->Fn != NULL) {
        ((void (*)(CHARINST *, NUMTX *, void *))req->Fn)(cbInst, WT, req->data);
    }
}

// FUNCTION: BIONICLE 0x4cb4c0
int charbaseAddModule(CHARMODULE *module) {
    CHARMODULEINFO *mod;
    int i;
    int id;

    id = -1;
    if (char_modules_cnt <= 32) {
        id = char_modules_cnt;
        mod = &char_modules[id];
        char_modules_cnt++;
        mod->module = *module;
        mod->offset = 0;
        for (i = 0; i < id; i++) {
            mod->offset += (char_modules[i].module.datasize + char_modules[i + 1].module.dataalign) & ~char_modules[i + 1].module.dataalign;
        }
    }
    return id;
}

// FUNCTION: BIONICLE 0x4cb520
int charbaseGetTotalModuleDataSize(void) {
    int i;
    int datasize;
    int total;

    total = 0;
    for (i = 0; i < char_modules_cnt; i++) {
        datasize = char_modules[i].module.datasize;
        if (i < char_modules_cnt - 1) {
            datasize = (datasize + char_modules[i + 1].module.dataalign) & ~char_modules[i + 1].module.dataalign;
        } else {
            datasize = ALIGN16(datasize);
        }
        total += datasize;
    }
    return total;
}

// FUNCTION: BIONICLE 0x4cb6e0
int charbaseIterateAnimEntries(CHARDEF *cd, CHARITERATOR *i, CHARANIMENTRY **rv) {
    if (i->item_ix < cd->anim_entry_cnt) {
        *rv = &cd->anim_entries[i->item_ix];
        i->item_ix++;
        return 1;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x4cb570
int charbaseIteratePOIData(CHARDEF *cd, charpoifn *handler, CHARITERATOR *i, void **rv) {
    CHARANIMGROUP *ag;
    CHARANIMENTRY *e;
    CHARANIMPOIINFO *poi;

    if (i->global_ix < cd->global_poi_cnt) {
        do {
            poi = &cd->activepoi_base[i->global_ix];
            if (poi->handler >= 0 && char_anim_poidatahandlers[poi->handler].ChannelFn == handler) {
                *rv = poi->data;
                i->global_ix++;
                return 1;
            }
            i->global_ix++;
        } while (i->global_ix < cd->global_poi_cnt);
    }
    if (i->group_ix < cd->anim_group_cnt) {
        do {
            ag = &cd->anim_groups[i->group_ix];
            if (i->entry_ix < ag->entry_cnt) {
                do {
                    e = &cd->anim_entries[ag->entries + i->entry_ix];
                    if (i->item_ix < e->activepoicnt) {
                        do {
                            poi = &cd->activepoi_base[i->item_ix + e->activepois];
                            if (poi->handler >= 0 && char_anim_poidatahandlers[poi->handler].ChannelFn == handler) {
                                *rv = poi->data;
                                i->item_ix++;
                                return 1;
                            }
                            i->item_ix++;
                        } while (i->item_ix < e->activepoicnt);
                    }
                    i->item_ix = 0;
                    i->entry_ix++;
                } while (i->entry_ix < ag->entry_cnt);
            }
            i->entry_ix = 0;
            i->group_ix++;
        } while (i->group_ix < cd->anim_group_cnt);
    }
    return 0;
}

/* Not in the original: keeps the statics alive (reccmp only sees functions that were
 * compiled) until their real callers are decompiled. */
void *charbaseKeepPart1(CHARDEF *cd) {
    charbaseFixAnimEntries(cd);
    FindAnimEntry(cd, 0, 0);
    FindPOIDataHandler(cd->text_base);
    AllocCharDef();
    charbaseRelocateCharDef(cd, NULL, cd->end);
    charbaseDefineCharacterByName(NULL, NULL, NULL, cd->end);
    charbaseFindCharDef(NULL);
    charbaseGetCharDef(cd);
    charbaseCloseCharDef(cd);
    charbaseProcessSFXs((CHARINST *)cd, cd->anim_entries, 0.0f, 0.0f);
    charbaseProcessSems((CHARINST *)cd);
    charbaseEvalAnimEntry((CHARINST *)cd, NULL, cd->anim_entries, NULL);
    charbaseGetEntryAnims((CHARINST *)cd, cd->anim_entries, NULL, NULL, NULL);
    charbaseAnimBuffEvalCB(NULL, NULL);
    charbaseProcessPOIChannels((CHARINST *)cd, NULL);
    charbaseProcessGlobalPOIChannels((CHARINST *)cd, NULL);
    charbaseProcessPOIListApprox((CHARINST *)cd, NULL);
    return cfgtab_Character;
}
