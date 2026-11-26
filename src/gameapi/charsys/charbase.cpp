#include "charsys/charbase.h"

extern "C" {
#include "nurndr.h"
#include "nuvu0.h"
#include "nutrig.h"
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
#include <float.h>
#include <stdio.h>
#include <string.h>
}

/* gameapi/charsys/charbase.cpp: part 1 (0x4c5450-). */

extern "C" void tbrRelease(int idx);
int charbaseSetAnim(CHARINST *i, int state, int flags);
int charbaseEvalInst(CHARINST *i, NUMTX *altmtx, NUMTX *mtx_array, unsigned short *layer_mask, int simple_eval);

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

// GLOBAL: BIONICLE 0x6c5f54
static int maxanimpois;

// GLOBAL: BIONICLE 0x6c194c
static int maxchardefs;

// GLOBAL: BIONICLE 0x6c196c
static int maxcharanims;

// GLOBAL: BIONICLE 0x6c1500
static int maxcharinsts;

// GLOBAL: BIONICLE 0x6c1a14
static int maxpoireqs;

// GLOBAL: BIONICLE 0x6c5f34
static int maxjointreqs;

// GLOBAL: BIONICLE 0x6c5f2c
static int maxcharanimpoidatahandlers;

// GLOBAL: BIONICLE 0x6c1a30
static int maxcharanimsemhandlers;

// GLOBAL: BIONICLE 0x6c5f5c
int charbase_draw_terr_obj;

// GLOBAL: BIONICLE 0x6c5f60
int charbase_draw_collision;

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

// GLOBAL: BIONICLE 0x6c5f30
static CHARPOIREQ *poireqs;

// GLOBAL: BIONICLE 0x6c1a64
static CHARPOIREQ *poireqs_free;

// GLOBAL: BIONICLE 0x6c1a60
static CHARJOINTREQ *jointreqs;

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

static __inline short FindAnimGroup(CHARDEF *cd, short name) {
    CHARANIMGROUP *ag;
    char *txt;
    int n;

    ag = cd->anim_groups;
    txt = cd->text_base + name;
    for (n = 0; n < cd->anim_group_cnt; ag++, n++) {
        if (NuStrICmp(cd->text_base + ag->name, txt) == 0) {
            return (short)n;
        }
    }
    return -1;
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
        } else if (
            // STRING: BIONICLE 0x5d9d08
            NuStrICmp(fp->wbuff, "TO") == 0) {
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

/* Defined at the end of the file (the cfgtab tables above use them). */
static void xActivatePOI(NUFPAR *fp);
static void xActivatePOIOnce(NUFPAR *fp);
static void xActivateGlobalPOI(NUFPAR *fp);
static void xEndCharacter(NUFPAR *fp);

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

            NuStrGetExt(ext, fname, 8);
            NuStrGetPath(path, fname, 256);
            NuStrGetFilenameNoExt(filename, fname, 256);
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

// FUNCTION: BIONICLE 0x4c8650
int charbaseSetAnim(CHARINST *i, int state, int flags) {
    CHARANIMSTATE *cas;
    CHARANIMNEXT *next;
    float lock_before_time;
    float cycle;
    float next_blend_val;
    float blend_time;
    float endframe;
    CHARDEF *cd;
    CHARANIMSTATE cur_state;
    CHARANIMENTRY *entry;

    next_blend_val = 0.0f;
    if (i == NULL) {
        return -1;
    }
    if (state < 0) {
        return i->cur_state.state;
    }
    cd = i->cd;
    if (i->anim_pair) {
        i->blend_val = 0.0f;
        i->next_state.state = -1;
        i->next_state.group = NULL;
        i->next_state.entry = NULL;
        i->next_state.sem_db = 0;
        i->next_state.poi_db = 0;
        i->next_state.hold_at_end = 0;
        i->anim_pair = 0;
    }
    cas = &i->cur_state;
    i->state_cache = -1;
    if (state != i->cur_state.state || (flags & 4) || i->next_state.state != -1) {
        if ((flags & 2) == 0 && i->cur_state.state != -1) {
            next = EvalNextAnim(i, &i->cur_state, i->cur_state.entry, i->cur_state.state);
            if (next != NULL && next->autoselect && next->autoalways) {
                return i->cur_state.state;
            }
        }
        if ((flags & 1) == 0 && i->cur_state.state != -1) {
            if (state == i->next_state.state && (flags & 4) == 0) {
                return i->cur_state.state;
            }
            entry = i->cur_state.entry;
            blend_time = entry->blend_out_time;
            if (i->next_state.state != -1) {
                if (i->blend_val > 0.5f) {
                    next_blend_val = 1.0f - i->blend_val;
                    cur_state = i->next_state;
                } else {
                    next_blend_val = i->blend_val;
                    cur_state = i->cur_state;
                }
                entry = &cd->anim_entries[i->cd->anim_groups[state].entries];
                lock_before_time = cur_state.lock_before_time;
                next = EvalNextAnim(i, &i->cur_state, i->cur_state.entry, state);
                if (next != NULL) {
                    if (next->entry >= 0) {
                        entry = &cd->anim_entries[next->entry];
                    }
                    if (next->lock_before_time >= 0.0f) {
                        lock_before_time = next->lock_before_time;
                    }
                    if (next->hold) {
                        i->cur_state.hold_at_end = 1;
                    }
                }
                if (lock_before_time > 0.0f && cur_state.entry != NULL && (flags & 2) == 0) {
                    endframe = NuAnimEndFrameOld((NUANIMDATA *)cd->anims[cur_state.entry->anim].anim);
                    if (endframe <= 0.0f) {
                        endframe = 1.0f;
                    }
                    if (cur_state.time / endframe < lock_before_time) {
                        return i->cur_state.state;
                    }
                }
                if (entry->blend_pri < i->next_state.entry->blend_pri) {
                    return i->cur_state.state;
                }
            }
            i->blend_val = next_blend_val;
            i->next_state.state = -1;
            i->next_state.group = NULL;
            i->next_state.entry = NULL;
            i->next_state.loopcnt = 0;
            i->next_state.sem_db = 0;
            i->next_state.poi_db = 0;
            i->next_state.hold_at_end = 0;
            cas = &i->next_state;
            if (i->cur_state.state == -1) {
                cas = &i->cur_state;
            }
            cas->state = state;
            cas->realtime = 1.0f;
            cas->time = 1.0f;
            cas->cycle_time = 0.0f;
            cas->group = NULL;
            cas->entry = NULL;
            cas->lock_before_time = -1.0f;
            cas->sem_db = 0;
            cas->poi_db = 0;
            cas->hold_at_end = 0;
            if (cd->anim_group_cnt != 0) {
                cas->group = &cd->anim_groups[state];
                if (cas->group->entry_cnt != 0) {
                    cas->entry = &cd->anim_entries[i->cd->anim_groups[state].entries];
                    lock_before_time = i->cur_state.lock_before_time;
                    if (flags & 8) {
                        endframe = NuAnimEndFrameOld((NUANIMDATA *)cd->anims[cas->entry->anim].anim);
                        cas->time = endframe;
                        cas->cycle_time = 1.0f;
                    }
                    next = EvalNextAnim(i, &i->cur_state, i->cur_state.entry, state);
                    if (next != NULL) {
                        if (next->entry >= 0) {
                            cas->entry = &cd->anim_entries[next->entry];
                            if (next->next_group >= 0) {
                                cas->state = next->next_group;
                                cas->group = &cd->anim_groups[next->next_group];
                            }
                        }
                        if (next->lock_before_time >= 0.0f) {
                            lock_before_time = next->lock_before_time;
                        }
                        if (next->hold) {
                            i->cur_state.hold_at_end = 1;
                        }
                    }
                    if (lock_before_time > 0.0f && i->cur_state.entry != NULL && (flags & 2) == 0) {
                        endframe = NuAnimEndFrameOld((NUANIMDATA *)cd->anims[i->cur_state.entry->anim].anim);
                        if (endframe <= 0.0f) {
                            endframe = 1.0f;
                        }
                        if (i->cur_state.time / endframe < lock_before_time) {
                            cas->group = NULL;
                            cas->entry = NULL;
                            cas->sem_db = 0;
                            cas->poi_db = 0;
                            cas->state = -1;
                            cas->hold_at_end = 0;
                            return i->cur_state.state;
                        }
                    }
                    entry = cas->entry;
                    cas->rate = entry->rate;
                    cas->run_vel.x = entry->run_vel.x;
                    cas->run_vel.y = entry->run_vel.y;
                    cas->run_vel.z = entry->run_vel.z;
                    if (cas->run_vel.x == FLT_MAX) {
                        cas->run_vel.x = i->cur_state.run_vel.x;
                    }
                    if (cas->run_vel.y == FLT_MAX) {
                        cas->run_vel.y = i->cur_state.run_vel.y;
                    }
                    if (cas->run_vel.z == FLT_MAX) {
                        cas->run_vel.z = i->cur_state.run_vel.z;
                    }
                    if (cas->run_vel.x == FLT_MAX) {
                        cas->run_vel.x = 0.0f;
                    }
                    if (cas->run_vel.y == FLT_MAX) {
                        cas->run_vel.y = 0.0f;
                    }
                    if (cas->run_vel.z == FLT_MAX) {
                        cas->run_vel.z = 0.0f;
                    }
                    if (blend_time < 0.0f) {
                        blend_time = cas->entry->blend_time;
                    }
                    entry = cas->entry;
                    cas->blend_vel.x = entry->blend_vel.x;
                    cas->blend_vel.y = entry->blend_vel.y;
                    cas->blend_vel.z = entry->blend_vel.z;
                    cas->blend_time = blend_time;
                    entry = cas->entry;
                    cas->vel_sin_scale = entry->vel_sin_scale;
                    cas->vel_sin_offset = entry->vel_sin_offset;
                    cas->vel_sin_apply = entry->vel_sin_apply;
                    cas->lock_before_time = entry->lock_before_time;
                    cas->frozen = 0;
                    if (next != NULL) {
                        endframe = NuAnimEndFrameOld((NUANIMDATA *)cd->anims[entry->anim].anim);
                        if (endframe <= FLT_EPSILON) {
                            endframe = 1.0f;
                        }
                        cas->realtime = next->entry_time;
                        cas->time = next->entry_time;
                        cas->cycle_time = cas->time / endframe;
                        if (next->blend_time >= 0.0f) {
                            cas->blend_time = next->blend_time;
                        }
                        if (next->use_blend_vel) {
                            cas->blend_vel.x = next->blend_vel.x;
                            cas->blend_vel.y = next->blend_vel.y;
                            cas->blend_vel.z = next->blend_vel.z;
                        }
                        if (next->use_run_vel) {
                            cas->run_vel.x = next->run_vel.x;
                            cas->run_vel.y = next->run_vel.y;
                            cas->run_vel.z = next->run_vel.z;
                            if (next->vel_sin_scale != 0.0f) {
                                cas->vel_sin_scale = next->vel_sin_scale;
                                cas->vel_sin_offset = next->vel_sin_offset;
                                cas->vel_sin_apply = next->vel_sin_apply;
                            }
                        }
                        if (next->match_cycle && i->cur_state.entry != NULL) {
                            cas->realtime = i->cur_state.realtime;
                            cycle = i->cur_state.cycle_time;
                            cas->cycle_time = cycle;
                            cas->time = cycle * endframe;
                        }
                        if (cas != &i->cur_state && next->freeze_current) {
                            i->cur_state.rate = 0.0f;
                        }
                        if (cas->blend_time == 0.0f) {
                            i->cur_state = *cas;
                            i->blend_val = 0.0f;
                            cas->group = NULL;
                            cas->entry = NULL;
                            cas->sem_db = 0;
                            cas->poi_db = 0;
                            cas->state = -1;
                            cas->hold_at_end = 0;
                            return i->cur_state.state;
                        }
                    }
                }
            }
        } else {
            i->blend_val = 0.0f;
            i->next_state.state = -1;
            i->next_state.group = NULL;
            i->next_state.entry = NULL;
            i->next_state.sem_db = 0;
            i->next_state.poi_db = 0;
            i->next_state.hold_at_end = 0;
            i->cur_state.realtime = 1.0f;
            i->cur_state.time = 1.0f;
            i->cur_state.state = state;
            i->cur_state.cycle_time = 0.0f;
            i->cur_state.group = NULL;
            i->cur_state.entry = NULL;
            i->cur_state.sem_db = 0;
            i->cur_state.poi_db = 0;
            i->cur_state.hold_at_end = 0;
            i->cur_state.loopcnt = 0;
            if (cd->anim_group_cnt != 0) {
                i->cur_state.group = &cd->anim_groups[state];
                if (i->cur_state.group->entry_cnt != 0) {
                    i->cur_state.entry = &cd->anim_entries[i->cd->anim_groups[state].entries];
                    i->cur_state.rate = i->cur_state.entry->rate;
                    i->cur_state.run_vel.x = i->cur_state.entry->run_vel.x;
                    i->cur_state.run_vel.y = i->cur_state.entry->run_vel.y;
                    i->cur_state.run_vel.z = i->cur_state.entry->run_vel.z;
                    if (i->cur_state.run_vel.x == FLT_MAX) {
                        i->cur_state.run_vel.x = 0.0f;
                    }
                    if (i->cur_state.run_vel.y == FLT_MAX) {
                        i->cur_state.run_vel.y = 0.0f;
                    }
                    if (i->cur_state.run_vel.z == FLT_MAX) {
                        i->cur_state.run_vel.z = 0.0f;
                    }
                    i->cur_state.vel_sin_scale = i->cur_state.entry->vel_sin_scale;
                    i->cur_state.vel_sin_offset = i->cur_state.entry->vel_sin_offset;
                    i->cur_state.vel_sin_apply = i->cur_state.entry->vel_sin_apply;
                    i->cur_state.blend_vel.x = i->cur_state.entry->blend_vel.x;
                    i->cur_state.blend_vel.y = i->cur_state.entry->blend_vel.y;
                    i->cur_state.blend_vel.z = i->cur_state.entry->blend_vel.z;
                    i->cur_state.lock_before_time = i->cur_state.entry->lock_before_time;
                    i->cur_state.frozen = 0;
                    i->cur_state.hold_at_end = 0;
                    if ((flags & 8) && cd->anims[i->cur_state.entry->anim].anim != NULL) {
                        i->cur_state.time = NuAnimEndFrameOld((NUANIMDATA *)cd->anims[i->cur_state.entry->anim].anim);
                        i->cur_state.cycle_time = 1.0f;
                    }
                }
            }
        }
    }
    return i->cur_state.state;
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

// FUNCTION: BIONICLE 0x4c92a0
int charbaseUpdateInst(CHARINST *i, float time_inc) {
    CHARANIMSTATE *cas[2];
    CHARANIMENTRY *cae[2];
    NUANIMDATA2 *anm[2];
    NUVEC vel[2];
    NUVEC tmp;
    float ratescale;
    float speed;
    float endframe;
    float terr_r[2];
    float terr_sy[2];
    NUVEC terr_off[2];
    float oldCycleTime;
    CHARDEF *cd;
    CHARANIMNEXT *next;
    float rs;
    float axis;

    cd = i->cd;
    if (i->lastpos.x == FLT_MAX || i->lastpos.y == FLT_MAX || i->lastpos.z == FLT_MAX) {
        i->lastpos.x = i->mtx._30;
        i->lastpos.y = i->mtx._31;
        i->lastpos.z = i->mtx._32;
    }
    tmp.x = i->mtx._30 - i->lastpos.x;
    tmp.y = i->mtx._31 - i->lastpos.y;
    tmp.z = i->mtx._32 - i->lastpos.z;
    speed = NuVecMag(&tmp) * i->speedscale;
    anm[0] = NULL;
    if (i->anim_pair) {
        cae[0] = i->cur_state.entry;
        if (cae[0] != NULL) {
            if (cae[0]->anim >= 0) {
                endframe = NuAnimEndFrameOld((NUANIMDATA *)cd->anims[cae[0]->anim].anim);
                if (endframe <= 0.0f) {
                    endframe = 1.0f;
                }
                if (cae[0]->speedrate == 0.0f) {
                    i->cur_state.realtime += time_inc * i->cur_state.rate;
                } else if (!cae[0]->speedrate_cycle) {
                    i->cur_state.realtime += (speed * i->cur_state.rate) / cae[0]->speedrate;
                } else {
                    i->cur_state.realtime += ((endframe / i->cur_state.rate) * i->cur_state.rate * speed) / cae[0]->speedrate;
                }
                if (cae[0]->loop_frame == -1) {
                    if (i->cur_state.realtime > endframe) {
                        if (!i->cur_state.hold_at_end) {
                            if (!cae[0]->loop_at_end) {
                                if (cae[0]->hold_at_end) {
                                    i->cur_state.realtime = endframe;
                                    i->cur_state.loopcnt |= 1;
                                }
                            } else if (endframe < i->cur_state.realtime) {
                                int cnt = i->cur_state.loopcnt;
                                float curtime = i->cur_state.realtime;
                                do {
                                    curtime = curtime - (endframe - 1.0f);
                                    cnt++;
                                } while (endframe < curtime);
                                i->cur_state.poi_db = 0;
                                i->cur_state.sem_db = 0;
                                i->cur_state.realtime = curtime;
                                i->cur_state.loopcnt = cnt;
                            }
                        } else {
                            i->cur_state.realtime = endframe;
                            i->cur_state.loopcnt |= 1;
                        }
                    } else if (i->cur_state.realtime < 0.0f) {
                        int cnt = i->cur_state.loopcnt;
                        float curtime = i->cur_state.realtime;
                        do {
                            curtime = curtime + (endframe - 1.0f);
                            cnt++;
                        } while (curtime < 0.0f);
                        i->cur_state.realtime = curtime;
                        i->cur_state.loopcnt = cnt;
                    }
                } else if (endframe < i->cur_state.realtime) {
                    i->cur_state.realtime = cae[0]->loop_time;
                    i->cur_state.loopcnt++;
                    i->cur_state.sem_db = 0;
                    i->cur_state.poi_db = 0;
                }
            }
            i->cur_state.time = i->cur_state.realtime;
        }
        cae[1] = i->next_state.entry;
        if (cae[1] != NULL) {
            if (cae[1]->anim >= 0) {
                endframe = NuAnimEndFrameOld((NUANIMDATA *)cd->anims[cae[1]->anim].anim);
                if (endframe <= 0.0f) {
                    endframe = 1.0f;
                }
                if (cae[1]->speedrate == 0.0f) {
                    i->next_state.realtime += time_inc * i->next_state.rate;
                } else if (!cae[1]->speedrate_cycle) {
                    i->next_state.realtime += (speed * i->next_state.rate) / cae[1]->speedrate;
                } else {
                    i->next_state.realtime += ((endframe / i->next_state.rate) * i->next_state.rate * speed) / cae[1]->speedrate;
                }
                if (cae[1]->loop_frame == -1) {
                    if (i->next_state.realtime > endframe) {
                        if (!i->next_state.hold_at_end) {
                            if (!cae[1]->loop_at_end) {
                                if (cae[1]->hold_at_end) {
                                    i->next_state.realtime = endframe;
                                    i->next_state.loopcnt |= 1;
                                }
                            } else if (endframe < i->next_state.realtime) {
                                int cnt = i->next_state.loopcnt;
                                float curtime = i->next_state.realtime;

                                do {
                                    curtime = curtime - (endframe - 1.0f);
                                    cnt++;
                                } while (endframe < curtime);
                                i->next_state.poi_db = 0;
                                i->next_state.sem_db = 0;
                                i->next_state.realtime = curtime;
                                i->next_state.loopcnt = cnt;
                            }
                        } else {
                            i->next_state.realtime = endframe;
                            i->next_state.loopcnt |= 1;
                        }
                    } else if (i->next_state.realtime < 0.0f) {
                        int cnt = i->next_state.loopcnt;
                        float curtime = i->next_state.realtime;

                        do {
                            curtime = curtime + (endframe - 1.0f);
                            cnt++;
                        } while (curtime < 0.0f);
                        i->next_state.realtime = curtime;
                        i->next_state.loopcnt = cnt;
                    }
                } else if (endframe < i->next_state.realtime) {
                    i->next_state.realtime = cae[1]->loop_time;
                    i->next_state.loopcnt++;
                    i->next_state.sem_db = 0;
                    i->next_state.poi_db = 0;
                }
            }
            i->next_state.time = i->next_state.realtime;
        }
        i->anim_vel.z = 0.0f;
        i->anim_vel.y = 0.0f;
        i->anim_vel.x = 0.0f;
        i->lastpos.z = i->mtx._32;
        i->lastpos.x = i->mtx._30;
        i->lastpos.y = i->mtx._31;
        if (i->cur_state.state == -1 || i->cur_state.entry == NULL) {
            i->tbrinfo.scale.x = i->cd->tbrscale.x;
            i->tbrinfo.scale.y = i->cd->tbrscale.y;
            i->tbrinfo.scale.z = i->cd->tbrscale.z;
            return i->cur_state.state;
        }
        if (i->cur_state.entry->tbrscale.z == 0.0f) {
            i->tbrinfo.scale.x = i->cd->tbrscale.x;
            i->tbrinfo.scale.y = i->cd->tbrscale.y;
            i->tbrinfo.scale.z = i->cd->tbrscale.z;
            return i->cur_state.state;
        }
        i->tbrinfo.scale.x = i->cur_state.entry->tbrscale.x;
        i->tbrinfo.scale.y = i->cur_state.entry->tbrscale.y;
        i->tbrinfo.scale.z = i->cur_state.entry->tbrscale.z;
        return i->cur_state.state;
    } else {
        cae[0] = i->cur_state.entry;
        cas[0] = &i->cur_state;
        anm[1] = NULL;
        if (cae[0] != NULL) {
            if (i->next_state.state == -1) {
                next = EvalNextAnim(i, cas[0], cae[0], cas[0]->state);
                if (next != NULL && next->autoselect) {
                    charbaseSetAnim(i, cas[0]->state, 6);
                }
            }
            if (cae[0]->anim >= 0) {
                anm[0] = cd->anims[cae[0]->anim].anim;
            }
            ratescale = 1.0f;
            rs = 1.0f;
            if (anm[0] != NULL) {
                endframe = NuAnimEndFrameOld((NUANIMDATA *)anm[0]);
                if (endframe <= FLT_EPSILON) {
                    endframe = 1.0f;
                }
                if (cae[0]->ratecontrol_id != -1) {
                    ratescale = i->ratecontrols[cae[0]->ratecontrol_id];
                    if (ratescale <= cae[0]->ratecontrol_min) {
                        ratescale = cae[0]->ratecontrol_min;
                    }
                    if (cae[0]->ratecontrol_max <= ratescale) {
                        ratescale = cae[0]->ratecontrol_max;
                    }
                    ratescale = ratescale * cae[0]->ratecontrol_scale;
                }
                if (cae[0]->speedrate == 0.0f) {
                    axis = ratescale;
                    if (!cae[0]->ratecontrol_anim) {
                        axis = 1.0f;
                    }
                    cas[0]->realtime += axis * cas[0]->rate * time_inc;
                } else if (!cae[0]->speedrate_cycle || cas[0]->rate == 0.0f) {
                    cas[0]->realtime += (speed * cas[0]->rate) / cae[0]->speedrate;
                } else {
                    cas[0]->realtime += ((endframe / cas[0]->rate) * cas[0]->rate * speed) / cae[0]->speedrate;
                }
                if (cae[0]->loop_frame == -1) {
                    if (cas[0]->realtime > endframe) {
                        if (!cas[0]->hold_at_end) {
                            if (!cae[0]->loop_at_end) {
                                if (cae[0]->hold_at_end) {
                                    cas[0]->realtime = endframe;
                                    cas[0]->loopcnt |= 1;
                                }
                            } else if (endframe < cas[0]->realtime) {
                                int cnt = cas[0]->loopcnt;
                                float curtime = cas[0]->realtime;
                                float f = endframe - 1.0f;
                                do {
                                    curtime = curtime - f;
                                    cnt++;
                                    cas[0]->poi_db = 0;
                                } while (endframe < curtime);
                                cas[0]->sem_db = 0;
                                cas[0]->loopcnt = cnt;
                                cas[0]->realtime = curtime;
                            }
                        } else {
                            cas[0]->realtime = endframe;
                            cas[0]->loopcnt |= 1;
                        }
                    } else if (cas[0]->realtime < 0.0f) {
                        int cnt = cas[0]->loopcnt;
                        float curtime = cas[0]->realtime;
                        do {
                            curtime = curtime + (endframe - 1.0f);
                            cnt++;
                        } while (curtime < 0.0f);
                        cas[0]->loopcnt = cnt;
                        cas[0]->realtime = curtime;
                    }
                } else if (endframe < cas[0]->realtime) {
                    cas[0]->realtime = cae[0]->loop_time;
                    cas[0]->loopcnt++;
                    cas[0]->sem_db = 0;
                    cas[0]->poi_db = 0;
                }
                cas[0]->time = cas[0]->realtime;
                oldCycleTime = cas[0]->cycle_time;
                cas[0]->cycle_time = cas[0]->realtime / endframe;
                charbaseProcessSFXs(i, cae[0], cas[0]->cycle_time, oldCycleTime);
                rs = ratescale;
            }
            terr_sy[0] = cae[0]->terr_sy;
            terr_r[0] = cae[0]->terr_r;
            terr_off[0] = cae[0]->terr_off;
            axis = rs;
            if (!cae[0]->ratecontrol_x) {
                axis = 1.0f;
            }
            vel[0].x = axis * cas[0]->run_vel.x;
            axis = rs;
            if (!cae[0]->ratecontrol_y) {
                axis = 1.0f;
            }
            vel[0].y = axis * cas[0]->run_vel.y;
            axis = rs;
            if (!cae[0]->ratecontrol_z) {
                axis = 1.0f;
            }
            vel[0].z = axis * cas[0]->run_vel.z;
            if (cae[0]->vel_to <= cas[0]->cycle_time || cas[0]->cycle_time < cae[0]->vel_from) {
                vel[0].z = 0.0f;
                vel[0].y = 0.0f;
                vel[0].x = 0.0f;
            }
            if (cas[0]->vel_sin_scale != 0.0f) {
                float cycle;
                float sinval;

                cycle = cas[0]->cycle_time;
                cycle = cycle * cas[0]->vel_sin_scale;
                cycle = cycle + cas[0]->vel_sin_offset;
                cycle = cycle * 16384.0f;
                sinval = NU_SIN_LUT((int)cycle);
                if (cas[0]->vel_sin_apply & 1) {
                    vel[0].x = sinval * vel[0].x;
                }
                if (cas[0]->vel_sin_apply & 2) {
                    vel[0].y = sinval * vel[0].y;
                }
                if (cas[0]->vel_sin_apply & 4) {
                    vel[0].z = sinval * vel[0].z;
                }
            }
            i->anim_vel.x = vel[0].x;
            i->anim_vel.y = vel[0].y;
            i->anim_vel.z = vel[0].z;
            i->terr_off.x = terr_off[0].x;
            i->terr_sy = terr_sy[0];
            i->terr_off.y = terr_off[0].y;
            i->terr_off.z = terr_off[0].z;
            i->terr_r = terr_r[0];
            i->terr_yoff = i->terr_off.y;
        }
        cae[1] = i->next_state.entry;
        cas[1] = &i->next_state;
        if (cae[1] != NULL) {
            if (cae[1]->anim >= 0) {
                anm[1] = cd->anims[cae[1]->anim].anim;
            }
            ratescale = 1.0f;
            if (anm[1] != NULL) {
                endframe = NuAnimEndFrameOld((NUANIMDATA *)anm[1]);
                if (endframe <= FLT_EPSILON) {
                    endframe = 1.0f;
                }
                if (cae[1]->ratecontrol_id != -1) {
                    ratescale = i->ratecontrols[cae[1]->ratecontrol_id];
                    if (ratescale <= cae[1]->ratecontrol_min) {
                        ratescale = cae[1]->ratecontrol_min;
                    }
                    if (cae[1]->ratecontrol_max <= ratescale) {
                        ratescale = cae[1]->ratecontrol_max;
                    }
                    ratescale = ratescale * cae[1]->ratecontrol_scale;
                }
                if (cae[1]->speedrate == 0.0f) {
                    axis = ratescale;
                    if (!cae[1]->ratecontrol_anim) {
                        axis = 1.0f;
                    }
                    cas[1]->realtime += axis * cas[1]->rate * time_inc;
                } else if (!cae[1]->speedrate_cycle) {
                    cas[1]->realtime += (speed * cas[1]->rate) / cae[1]->speedrate;
                } else {
                    cas[1]->realtime += ((endframe / cas[1]->rate) * cas[1]->rate * speed) / cae[1]->speedrate;
                }
                if (cae[1]->loop_frame == -1) {
                    if (cas[1]->realtime > endframe) {
                        if (!cae[1]->loop_at_end) {
                            if (cae[1]->hold_at_end) {
                                cas[1]->realtime = endframe;
                            }
                        } else if (endframe < cas[1]->realtime) {
                            int cnt = cas[1]->loopcnt;
                            float curtime = cas[1]->realtime;
                            float f = endframe - 1.0f;
                            do {
                                curtime = curtime - f;
                                cnt++;
                                cas[1]->poi_db = 0;
                            } while (endframe < curtime);
                            cas[1]->sem_db = 0;
                            cas[1]->loopcnt = cnt;
                            cas[1]->realtime = curtime;
                        }
                    } else if (cas[1]->realtime < 0.0f) {
                        int cnt = cas[1]->loopcnt;
                        float curtime = cas[1]->realtime;
                        do {
                            curtime = curtime + (endframe - 1.0f);
                            cnt++;
                        } while (curtime < 0.0f);
                        cas[1]->realtime = curtime;
                        cas[1]->loopcnt = cnt;
                    }
                } else if (endframe < cas[1]->realtime) {
                    cas[1]->realtime = cae[1]->loop_time;
                    cas[1]->loopcnt++;
                    cas[1]->sem_db = 0;
                    cas[1]->poi_db = 0;
                }
                cas[1]->time = cas[1]->realtime;
                oldCycleTime = cas[1]->cycle_time;
                cas[1]->cycle_time = cas[1]->realtime / endframe;
                charbaseProcessSFXs(i, cae[1], cas[1]->cycle_time, oldCycleTime);
            }
            terr_r[1] = cae[1]->terr_r;
            terr_sy[1] = cae[1]->terr_sy;
            terr_off[1] = cae[1]->terr_off;
            axis = ratescale;
            if (!cae[1]->ratecontrol_x) {
                axis = 1.0f;
            }
            vel[1].x = axis * cas[1]->run_vel.x;
            axis = ratescale;
            if (!cae[1]->ratecontrol_y) {
                axis = 1.0f;
            }
            vel[1].y = axis * cas[1]->run_vel.y;
            axis = ratescale;
            if (!cae[1]->ratecontrol_z) {
                axis = 1.0f;
            }
            vel[1].z = axis * cas[1]->run_vel.z;
            if (cae[1]->vel_to <= cas[1]->cycle_time || cas[1]->cycle_time < cae[1]->vel_from) {
                vel[1].z = 0.0f;
                vel[1].y = 0.0f;
                vel[1].x = 0.0f;
            }
            if (cas[1]->vel_sin_scale != 0.0f) {
                float cycle;
                float sinval;

                cycle = cas[1]->cycle_time;
                cycle = cycle * cas[1]->vel_sin_scale;
                cycle = cycle + cas[1]->vel_sin_offset;
                cycle = cycle * 16384.0f;
                sinval = NU_SIN_LUT((int)cycle);
                if (cas[1]->vel_sin_apply & 1) {
                    vel[1].x = sinval * vel[1].x;
                }
                if (cas[1]->vel_sin_apply & 2) {
                    vel[1].y = sinval * vel[1].y;
                }
                if (cas[1]->vel_sin_apply & 4) {
                    vel[1].z = sinval * vel[1].z;
                }
            }
            if (anm[1] != NULL) {
                if (cas[1]->blend_time > 0.0f) {
                    i->blend_val = time_inc / cas[1]->blend_time + i->blend_val;
                } else {
                    i->blend_val = 1.0f;
                }
                if (i->blend_val < 1.0f) {
                    NuVecLerp(&i->anim_vel, &vel[1], &vel[0], i->blend_val);
                    i->terr_r = terr_r[1] * i->blend_val + (1.0f - i->blend_val) * terr_r[0];
                    i->terr_sy = terr_sy[1] * i->blend_val + (1.0f - i->blend_val) * terr_sy[0];
                    NuVecLerp(&i->terr_off, &terr_off[1], &terr_off[0], i->blend_val);
                    i->terr_yoff = i->terr_off.y;
                    NuVecScale(&tmp, &cas[1]->blend_vel, time_inc);
                    NuVecAdd(&i->anim_vel, &i->anim_vel, &tmp);
                } else {
                    i->cur_state = i->next_state;
                    i->anim_vel.x = vel[1].x;
                    i->anim_vel.y = vel[1].y;
                    i->anim_vel.z = vel[1].z;
                    i->terr_r = terr_r[1];
                    i->terr_sy = terr_sy[1];
                    i->terr_off.x = terr_off[1].x;
                    i->terr_off.y = terr_off[1].y;
                    i->next_state.state = -1;
                    i->next_state.group = NULL;
                    i->next_state.entry = NULL;
                    i->blend_val = 0.0f;
                    i->terr_off.z = terr_off[1].z;
                    i->terr_yoff = i->terr_off.y;
                    if (i->state_cache != -1) {
                        charbaseSetAnim(i, i->state_cache, i->flag_cache);
                        i->state_cache = -1;
                    }
                }
            }
        }
        i->lastpos.x = i->mtx._30;
        i->lastpos.y = i->mtx._31;
        i->lastpos.z = i->mtx._32;
        if (i->cur_state.state != -1 && i->cur_state.entry != NULL) {
            if (i->cur_state.entry->tbrscale.z == 0.0f) {
                i->tbrinfo.scale.x = i->cd->tbrscale.x;
                i->tbrinfo.scale.y = i->cd->tbrscale.y;
                i->tbrinfo.scale.z = i->cd->tbrscale.z;
                charbaseModuleUpdate(i);
                return i->cur_state.state;
            }
            i->tbrinfo.scale.x = i->cur_state.entry->tbrscale.x;
            i->tbrinfo.scale.y = i->cur_state.entry->tbrscale.y;
            i->tbrinfo.scale.z = i->cur_state.entry->tbrscale.z;
            charbaseModuleUpdate(i);
            return i->cur_state.state;
        }
        i->tbrinfo.scale.x = i->cd->tbrscale.x;
        i->tbrinfo.scale.y = i->cd->tbrscale.y;
        i->tbrinfo.scale.z = i->cd->tbrscale.z;
        charbaseModuleUpdate(i);
        return i->cur_state.state;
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

// FUNCTION: BIONICLE 0x4cace0
static void charbaseDrawCylinder(NUHGOBJ *obj, NUVEC *pos, NUCOLOUR32 col) {
    int n;
    NUVTX_TC1 pt[2];
    NUVEC boff;
    NUVEC toff;

    pt[1].diffuse = col;
    pt[0].diffuse = col;
    boff.x = 0.0f;
    boff.y = obj->cylinder_yoff;
    boff.z = obj->cylinder_radius;
    toff.x = 0.0f;
    toff.y = obj->cylinder_height + obj->cylinder_yoff;
    toff.z = boff.z;
    for (n = 0; n < 16; n++) {
        NuVecAdd(&pt[0].pnt, &boff, pos);
        NuVecAdd(&pt[1].pnt, &toff, pos);
        NuRndrLine3d(pt, NULL, NULL);
        NuVecRotateY(&boff, &boff, 0x1000);
        NuVecRotateY(&toff, &toff, 0x1000);
    }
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
    volatile float endframe;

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

// FUNCTION: BIONICLE 0x4caf40
int charbaseEvalInst(CHARINST *i, NUMTX *altmtx, NUMTX *mtx_array, unsigned short *layer_mask, int simple_eval) {
    CHARANIMENTRY *cae[2];
    NUANIMDATA2 *anm[2];
    NUANIMDATA2 *bsa[2];
    nuhgobjevalanimblendrootfn *rootfn;
    float times[2];
    void *joint_data[32];
    int joints[32];
    unsigned short layer_bits;

    layer_bits = 0;
    if (i->cd->refcnt == 0) {
        if (i->jointlist_tail != NULL) {
            i->jointlist_tail->succ = jointreqs_free;
            jointreqs_free = i->jointlist_head;
            i->jointlist_tail = NULL;
            i->jointlist_head = NULL;
        }
        return 0;
    }
    if (mtx_array == NULL) {
        mtx_array = global_mtx_array;
    }
    if (layer_mask == NULL) {
        layer_mask = &layer_bits;
    }
    *layer_mask = 0;
    times[0] = i->cur_state.time;
    cae[0] = i->cur_state.entry;
    cae[1] = i->next_state.entry;
    anm[1] = NULL;
    anm[0] = NULL;
    times[1] = i->next_state.time;
    if (cae[0] != NULL) {
        charbaseEvalAnimEntry(i, &i->cur_state, cae[0], layer_mask);
        charbaseGetEntryAnims(i, cae[0], &times[0], &anm[0], &bsa[0]);
    }
    if (cae[1] != NULL) {
        charbaseEvalAnimEntry(i, &i->next_state, cae[1], layer_mask);
        charbaseGetEntryAnims(i, cae[1], &times[1], &anm[1], &bsa[1]);
    }
    *layer_mask |= i->layer_on_mask;
    *layer_mask &= ~i->layer_off_mask;
    if (anm[0] != NULL) {
        rootfn = NULL;
        if (cae[0] != NULL && cae[0]->track_root) {
            rootfn = i->rootfn;
        }
        if (charbaseProcessJointList(i, joint_data, joints, 32) > 0) {
            cbInst = i;
            NuAnimBuffEvaluateCallback((NUANIMBUFFEVALUATECB)charbaseAnimBuffEvalCB, joint_data, joints);
        }
        if (anm[1] != NULL) {
            NuAnimBuffAccumulate_3(NULL, (ANI3_ANIMHEADER *)anm[0], times[0], 1, 0.0f, 0, i->cd->obj, &i->cur_state.root_trans);
            NuAnimBuffAccumulate_3(NULL, (ANI3_ANIMHEADER *)anm[1], times[1], 0, i->blend_val, 0, i->cd->obj, &i->next_state.root_trans);
            NuAnimBuffEvaluate_3(NULL, i->cd->obj, mtx_array, (ANI3_ANIMHEADER *)anm[0], (ANI3_ANIMHEADER *)anm[1], rootfn, NULL, i->rootdata);
        } else {
            NuAnimBuffAccumulate_3(NULL, (ANI3_ANIMHEADER *)anm[0], times[0], 1, 0.0f, 0, i->cd->obj, &i->cur_state.root_trans);
            NuAnimBuffEvaluate_3(NULL, i->cd->obj, mtx_array, (ANI3_ANIMHEADER *)anm[0], NULL, rootfn, NULL, i->rootdata);
        }
    } else {
        NuHGobjEvalX(i->cd->obj, NULL, NULL, 0, mtx_array, NULL, NULL);
    }
    if (simple_eval == 0) {
        if (i->jointlist_tail != NULL) {
            i->jointlist_tail->succ = jointreqs_free;
            jointreqs_free = i->jointlist_head;
            i->jointlist_tail = NULL;
            i->jointlist_head = NULL;
        }
        if (i->post_rfn != NULL) {
            i->post_rfn(i, mtx_array);
        }
        charbaseProcessGlobalPOIChannels(i, mtx_array);
        if (i->poilist_head != NULL) {
            charbaseProcessPOIListApprox(i, mtx_array);
            charbaseFlushPOIList(i);
        }
        charbaseProcessPOIChannels(i, mtx_array);
        charbaseProcessSems(i);
        charbaseProcessAnimFlags(i);
    }
    return 1;
}

// FUNCTION: BIONICLE 0x4cb250
int charbaseRenderInst(CHARINST *i, NUMTX *altmtx, NUMTX *mtx_array, unsigned short *layer_mask, int simple_eval) {
    CHARANIMENTRY *cae[2];
    NUANIMDATA2 *bsa[2];
    short layerlist[16] = {0};
    NUMTX mtx;
    DEFORMERWEIGHTSARRAY **dwa_array;
    int layer_cnt;
    int lval;
    int rv;
    float times[2];
    unsigned short layer_bits;

    layer_bits = 0;
    if (layer_mask != NULL) {
        layer_bits = *layer_mask;
    }
    if (mtx_array == NULL) {
        mtx_array = global_mtx_array;
        charbaseEvalInst(i, altmtx, mtx_array, &layer_bits, simple_eval);
    }
    if (altmtx == NULL) {
        altmtx = &i->mtx;
    }
    mtx = *altmtx;
    cae[0] = i->cur_state.entry;
    cae[1] = i->next_state.entry;
    bsa[1] = NULL;
    times[0] = i->cur_state.time;
    bsa[0] = NULL;
    times[1] = i->next_state.time;
    {
        NUANIMDATA2 *anm[2];

        anm[0] = NULL;
        anm[1] = NULL;
        if (cae[0] != NULL) {
            charbaseGetEntryAnims(i, cae[0], &times[0], &anm[0], &bsa[0]);
        }
        if (cae[1] != NULL) {
            charbaseGetEntryAnims(i, cae[1], &times[1], &anm[1], &bsa[1]);
        }
    }
    layer_cnt = 0;
    if (layer_bits != 0) {
        lval = 0;
        do {
            if (layer_bits & 1) {
                layerlist[layer_cnt] = (short)lval;
                layer_cnt++;
            }
            lval++;
            layer_bits >>= 1;
        } while (0 != layer_bits);
    } else {
        layerlist[0] = 0;
        layer_cnt = 1;
    }
    if (bsa[0] != NULL || (bsa[1] != NULL && i->blend_val > 0.0f)) {
        dwa_array = NuHGobjEvalDwaBlend2(layer_cnt, layerlist, bsa[0], times[0], bsa[1], times[1], i->blend_val);
    } else {
        dwa_array = NULL;
    }
    if (i->cd->obj != NULL) {
        i->cd->obj->shadowoff = (unsigned char)i->disable_shadow;
        rv = NuHGobjRndrMtxDwa(i->cd->obj, &mtx, layer_cnt, layerlist, mtx_array, dwa_array, 0);
        if (simple_eval == 0) {
            if (charbase_draw_terr_obj != 0) {
                NUVEC terrpos;

                NuVecMtxTransform(&terrpos, &i->terr_off, &i->mtx);
                terrpos.y = i->terr_sy * i->terr_r + terrpos.y;
                NuRndrSphereEx(&terrpos, i->terr_r, 0x80800000, i->terr_sy, 0x2000);
            }
            if (charbase_draw_collision != 0) {
                charbaseDrawCylinder(i->cd->obj, (NUVEC *)&i->mtx._30, 0xffff0000);
            }
        }
    } else {
        rv = 0;
    }
    return rv;
}

// FUNCTION: BIONICLE 0x4cb4c0
int charbaseAddModule(CHARMODULE *module, VARIPTR *ptr, VARIPTR end) {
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

// FUNCTION: BIONICLE 0x4cb720
void charbaseInit(VARIPTR *ptr, VARIPTR end, ...) {
    int n;
    int tokid;
    va_list args;

    NuFileExtGetExt(geom_ext, 16, 2);
    NuFileExtGetExt(ani_ext, 16, 0);
    NuFileExtGetExt(bsa_ext, 16, 1);
    maxchardefs = 16;
    maxcharinsts = 16;
    maxcharanims = 64;
    maxcharanimnexts = 64;
    maxcharanimsems = 0;
    maxcharanimflags = 64;
    maxcharanimentrys = 64;
    maxcharanimgroups = 64;
    maxcharpoidefs = 64;
    maxpoireqs = 64;
    maxcharjointdefs = 64;
    maxjointreqs = 64;
    maxanimpois = 64;
    maxcharanimlayers = 0;
    maxcharanimsfxs = 0;
    va_start(args, end);
    while (1) {
        tokid = va_arg(args, int);
        switch (tokid) {
        case CB_CHARMAXCHARDEFS:
            maxchardefs = va_arg(args, int);
            break;
        case CB_CHARMAXANIMS:
            maxcharanims = va_arg(args, int);
            break;
        case CB_CHARMAXANIMNEXTS:
            maxcharanimnexts = va_arg(args, int);
            break;
        case CB_CHARMAXANIMSEMS:
            maxcharanimsems = va_arg(args, int);
            break;
        case CB_CHARMAXANIMFLAGS:
            maxcharanimflags = va_arg(args, int);
            break;
        case CB_CHARMAXANIMENTRYS:
            maxcharanimentrys = va_arg(args, int);
            break;
        case CB_CHARMAXANIMGROUPS:
            maxcharanimgroups = va_arg(args, int);
            break;
        case CB_CHARMAXINSTS:
            maxcharinsts = va_arg(args, int);
            break;
        case CB_CHARMAXPOIDEFS:
            maxcharpoidefs = va_arg(args, int);
            break;
        case CB_CHARMAXPOIREQS:
            maxpoireqs = va_arg(args, int);
            break;
        case CB_CHARMAXJOINTDEFS:
            maxcharjointdefs = va_arg(args, int);
            break;
        case CB_CHARMAXJOINTREQS:
            maxjointreqs = va_arg(args, int);
            break;
        case CB_CHARMAXANIMPOIS:
            maxanimpois = va_arg(args, int);
            break;
        case CB_ALLOC:
            charbaseAlloc = va_arg(args, charbaseallocfn *);
            break;
        case CB_STRINGALLOC:
            charbaseStringAlloc = va_arg(args, charbasestringallocfn *);
            break;
        case CB_APPDATAALLOC:
            charbaseAppDataAlloc = va_arg(args, charbaseappdataallocfn *);
            break;
        case CB_APPDATAFREE:
            charbaseAppDataFree = va_arg(args, charbaseappdatafreefn *);
            break;
        case CB_APPDATAPARSE:
            charbaseAppDataParse = va_arg(args, charbaseappdataparsefn *);
            break;
        case CB_DONTUSEPAKFILE:
            if (va_arg(args, int) != 0) {
                charbase_onlyusepakfile = 0;
                charbase_usepakfile = 0;
            }
            break;
        case CB_USEPAKFILE:
            if (va_arg(args, int) != 0) {
                charbase_onlyusepakfile = 1;
                charbase_usepakfile = 1;
            }
            break;
        case CB_CHARMAXANIMLAYERS:
            maxcharanimlayers = va_arg(args, int);
            break;
        case CB_CHARMAXPOIDATAHANDLERS:
            maxcharanimpoidatahandlers = va_arg(args, int);
            break;
        case CB_CHARMAXSEMHANDLERS:
            maxcharanimsemhandlers = va_arg(args, int);
            break;
        case CB_CHARMAXANIMSFXS:
            maxcharanimsfxs = va_arg(args, int);
            break;
        case CB_SFXPLAY:
            charbaseSFXPlay = va_arg(args, charbasesfxplayfn *);
            break;
        case CB_SFXLOOKUP:
            charbaseSFXLookUp = va_arg(args, charbasesfxlookupfn *);
            break;
        case CB_MODULE:
            charbaseAddModule(va_arg(args, CHARMODULE *), ptr, end);
            break;
        default:
            if (tokid == 0) {
                chardefs_free = (CHARDEF *)ALIGN4(ptr->intaddr);
                char_anims = (CHARANIM *)ALIGN4((unsigned int)chardefs_free + maxchardefs * sizeof(CHARDEF));
                char_anim_nexts = (CHARANIMNEXT *)ALIGN4((unsigned int)char_anims + maxcharanims * sizeof(CHARANIM));
                char_anim_sems = (CHARANIMSEM *)ALIGN4((unsigned int)char_anim_nexts + maxcharanimnexts * sizeof(CHARANIMNEXT));
                char_anim_flags = (CHARANIMFLAG *)ALIGN4((unsigned int)char_anim_sems + maxcharanimsems * sizeof(CHARANIMSEM));
                char_anim_entrys = (CHARANIMENTRY *)ALIGN4((unsigned int)char_anim_flags + maxcharanimflags * sizeof(CHARANIMFLAG));
                char_anim_groups = (CHARANIMGROUP *)ALIGN4((unsigned int)char_anim_entrys + maxcharanimentrys * sizeof(CHARANIMENTRY));
                char_poi_defs = (CHARPOIDEF *)ALIGN4((unsigned int)char_anim_groups + maxcharanimgroups * sizeof(CHARANIMGROUP));
                poireqs_free = (CHARPOIREQ *)ALIGN4((unsigned int)char_poi_defs + maxcharpoidefs * sizeof(CHARPOIDEF));
                char_joint_defs = (CHARJOINTDEF *)ALIGN4((unsigned int)poireqs_free + maxpoireqs * sizeof(CHARPOIREQ));
                jointreqs_free = (CHARJOINTREQ *)ALIGN4((unsigned int)char_joint_defs + maxcharjointdefs * sizeof(CHARJOINTDEF));
                char_anim_pois = (CHARANIMPOIINFO *)ALIGN4((unsigned int)jointreqs_free + maxjointreqs * sizeof(CHARJOINTREQ));
                char_anim_sfxs = (CHARANIMSFX *)ALIGN4((unsigned int)char_anim_pois + maxanimpois * sizeof(CHARANIMPOIINFO));
                char_anim_layers = (CHARANIMLAYERINFO *)ALIGN4((unsigned int)char_anim_sfxs + maxcharanimsfxs * sizeof(CHARANIMSFX));
                char_anim_poidatahandlers = (CHARANIMPOIDATAHANDLER *)ALIGN4((unsigned int)char_anim_layers + maxcharanimlayers * sizeof(CHARANIMLAYERINFO));
                char_anim_semhandlers = (CHARANIMSEMHANDLER *)ALIGN4((unsigned int)char_anim_poidatahandlers + maxcharanimpoidatahandlers * sizeof(CHARANIMPOIDATAHANDLER));
                ptr->intaddr = (unsigned int)char_anim_semhandlers + maxcharanimsemhandlers * sizeof(CHARANIMSEMHANDLER);
                poireqs = poireqs_free;
                jointreqs = jointreqs_free;
                chardefs_used = NULL;
                for (n = 0; n < maxchardefs; n++) {
                    chardefs_free[n].prev = &chardefs_free[n - 1];
                    chardefs_free[n].succ = &chardefs_free[n + 1];
                }
                chardefs_free[0].prev = NULL;
                chardefs_free[maxchardefs - 1].succ = NULL;
                if (maxpoireqs == 0) {
                    poireqs_free = NULL;
                } else {
                    memset(poireqs_free, 0, maxpoireqs * sizeof(CHARPOIREQ));
                    for (n = 0; n < maxpoireqs - 1; n++) {
                        poireqs_free[n].succ = &poireqs_free[n + 1];
                    }
                }
                if (maxjointreqs == 0) {
                    jointreqs_free = NULL;
                } else {
                    memset(jointreqs_free, 0, maxjointreqs * sizeof(CHARJOINTREQ));
                    for (n = 0; n < maxjointreqs - 1; n++) {
                        jointreqs_free[n].succ = &jointreqs_free[n + 1];
                    }
                }
                charinst_pool = NuLstCreateBuff(maxcharinsts, charbaseGetTotalModuleDataSize() + sizeof(CHARINST), ptr, end, 16);
                memset(animattrs, 0, sizeof(animattrs));
                char_anim_poidatahandlers_cnt = 0;
                char_anim_semhandlers_cnt = 0;
                char_anim_flag_name_cnt = 0;
                char_anim_buffer_pos = 0;
                char_def_cnt = 0;
                char_anim_cnt = 0;
                char_anim_next_cnt = 0;
                char_anim_sem_cnt = 0;
                char_anim_flag_cnt = 0;
                char_anim_entry_cnt = 0;
                char_anim_group_cnt = 0;
                char_poi_def_cnt = 0;
                char_joint_def_cnt = 0;
                char_anim_poi_cnt = 0;
                char_anim_sfx_cnt = 0;
                char_anim_layer_cnt = 0;
                for (n = 0; n < char_modules_cnt; n++) {
                    if (char_modules[n].module.initialise != NULL) {
                        char_modules[n].module.initialise(n, ptr, end);
                    }
                }
                return;
            }
            break;
        }
    }
}

// FUNCTION: BIONICLE 0x4cbd80
static void xActivatePOI(NUFPAR *fp) {
    CHARINST dummy_inst;
    short poidh;
    CHARANIMPOIINFO *poi;
    CHARANIMPOIDATAHANDLER *han;
    float fVal;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_poi_cnt >= maxanimpois) {
        // STRING: BIONICLE 0x5da050
        cbError("Too many ACTIVEPOI's");
    }
    poi = &cur_char_def->activepoi_base[cur_char_def->active_poi_cnt];
    NuFParGetWord(fp);
    dummy_inst.cd = cur_char_def;
    poi->id = charbaseFindPOI(&dummy_inst, fp->wbuff);
    if (poi->id < 0) {
        if (NuStrICmp(fp->wbuff, "NONE") == 0) {
            poi->id = -1;
        } else {
            // STRING: BIONICLE 0x5da040
            cbError("Unkown POI %s", fp->wbuff);
        }
    }
    fVal = GetFVal(fp);
    poi->base_from = fVal;
    poi->from = fVal;
    fVal = GetFVal(fp);
    poi->base_to = fVal;
    poi->to = fVal;
    poi->data = NULL;
    poi->datatype = 0;
    poi->handler = -1;
    poi->state_id = cur_char_def->anim_group_cnt - 1;
    poi->entry_id = cur_anim_group->entry_cnt - 1;
    poi->debounce = 0;
    if (poi->from > 1.0f || fVal > 1.0f) {
        poi->frames = 1;
    }
    NuFParGetWord(fp);
    if (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        poidh = FindPOIDataHandler(fp->wbuff);
        if (poidh < 0) {
            poidh = FindPOIDataHandler("default");
        }
        if (poidh >= 0) {
            poi->handler = poidh;
            han = &char_anim_poidatahandlers[poidh];
            if (han->ParseFn != NULL) {
                han->ParseFn(fp, poi);
            }
        } else {
            // STRING: BIONICLE 0x5da024
            cbError("Unknown POI data handler %s", fp->wbuff);
        }
    }
    cur_anim_entry->activepoicnt++;
    cur_char_def->active_poi_cnt++;
    char_anim_poi_cnt++;
}

// FUNCTION: BIONICLE 0x4cbf50
static void xActivatePOIOnce(NUFPAR *fp) {
    CHARINST dummy_inst;
    short poidh;
    CHARANIMPOIINFO *poi;
    CHARANIMPOIDATAHANDLER *han;
    float fVal;

    if (cur_anim_entry == NULL) {
        cbError("Missing \"AnimEntry\"");
    }
    if (char_anim_poi_cnt >= maxanimpois) {
        cbError("Too many ACTIVEPOI's");
    }
    poi = &cur_char_def->activepoi_base[cur_char_def->active_poi_cnt];
    NuFParGetWord(fp);
    dummy_inst.cd = cur_char_def;
    poi->id = charbaseFindPOI(&dummy_inst, fp->wbuff);
    if (poi->id < 0) {
        if (NuStrICmp(fp->wbuff, "NONE") == 0) {
            poi->id = -1;
        } else {
            cbError("Unkown POI %s", fp->wbuff);
        }
    }
    fVal = GetFVal(fp);
    poi->base_from = fVal;
    poi->from = fVal;
    poi->base_to = 1.0f;
    poi->to = 1.0f;
    poi->data = NULL;
    poi->datatype = 0;
    poi->handler = -1;
    poi->state_id = cur_char_def->anim_group_cnt - 1;
    poi->entry_id = cur_anim_group->entry_cnt - 1;
    poi->debounce = 1;
    if (fVal > 1.0f) {
        poi->frames = 1;
    }
    NuFParGetWord(fp);
    if (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        poidh = FindPOIDataHandler(fp->wbuff);
        if (poidh < 0) {
            poidh = FindPOIDataHandler("default");
        }
        if (poidh >= 0) {
            poi->handler = poidh;
            han = &char_anim_poidatahandlers[poidh];
            if (han->ParseFn != NULL) {
                han->ParseFn(fp, poi);
            }
        } else {
            cbError("Unknown POI data handler %s", fp->wbuff);
        }
    }
    cur_anim_entry->activepoicnt++;
    cur_char_def->active_poi_cnt++;
    char_anim_poi_cnt++;
}

// FUNCTION: BIONICLE 0x4cc100
static void xActivateGlobalPOI(NUFPAR *fp) {
    CHARINST dummy_inst;
    short poidh;
    CHARANIMPOIINFO *poi;
    CHARANIMPOIDATAHANDLER *han;

    if (char_anim_poi_cnt >= maxanimpois) {
        cbError("Too many ACTIVEPOI's");
    }
    if (cur_char_def->anim_group_cnt != 0) {
        // STRING: BIONICLE 0x5da0a8
        cbError("ActivateGlobalPOI must appear before all anim groups");
    }
    poi = &cur_char_def->activepoi_base[cur_char_def->global_poi_cnt];
    NuFParGetWord(fp);
    dummy_inst.cd = cur_char_def;
    poi->id = charbaseFindPOI(&dummy_inst, fp->wbuff);
    if (poi->id < 0) {
        // STRING: BIONICLE 0x5da09c
        cbError("Unkown POI");
    }
    poi->from = 0.0f;
    poi->to = 1.0f;
    poi->data = NULL;
    poi->datatype = 0;
    poi->handler = -1;
    poi->state_id = -1;
    poi->entry_id = -1;
    poi->debounce = 0;
    NuFParGetWord(fp);
    if (*fp->wbuff != '\0' && *fp->wbuff != ';') {
        poidh = FindPOIDataHandler(fp->wbuff);
        if (poidh < 0) {
            poidh = FindPOIDataHandler("default");
        }
        if (poidh >= 0) {
            han = &char_anim_poidatahandlers[poidh];
            poi->handler = poidh;
            if (han->ParseFn != NULL) {
                han->ParseFn(fp, &cur_char_def->activepoi_base[cur_char_def->global_poi_cnt]);
            }
        } else {
            cbError("Unknown POI data handler %s", fp->wbuff);
        }
    }
    if (poi->handler == -1) {
        // STRING: BIONICLE 0x5da068
        cbError("ActivateGlobalPOI without handler - kinda pointless");
    }
    cur_char_def->global_poi_cnt++;
    cur_char_def->active_poi_cnt++;
    char_anim_poi_cnt++;
}

// FUNCTION: BIONICLE 0x4cc270
static void xEndCharacter(NUFPAR *fp) {
    CHARANIMGROUP *gp;
    int n;
    int o;
    CHARANIMENTRY *ae;
    int m;
    CHARANIMNEXT *nxt;

    NuFParPopCom(fp);
    gp = cur_char_def->anim_groups;
    for (n = 0; n < cur_char_def->anim_group_cnt; gp++, n++) {
        ae = &cur_char_def->anim_entries[gp->entries];
        for (m = 0; m < gp->entry_cnt; ae++, m++) {
            nxt = &cur_char_def->animnext_base[ae->next];
            for (o = 0; o < ae->next_cnt; o++, nxt++) {
                if (nxt->group_name >= 0) {
                    nxt->group = FindAnimGroup(cur_char_def, nxt->group_name);
                    if (nxt->group < 0) {
                        // STRING: BIONICLE 0x5da10c
                        cbError("Unknown anim group \"%s\"", cur_char_def->text_base + nxt->group_name);
                    } else {
                        if (nxt->next_group_name >= 0) {
                            nxt->next_group = FindAnimGroup(cur_char_def, nxt->next_group_name);
                            if (nxt->next_group < 0) {
                                // STRING: BIONICLE 0x5da0e0
                                cbError("Unknown anim entry \"%s\" in group def \"%s\"", cur_char_def->text_base + nxt->next_group_name,
                                        cur_char_def->text_base + nxt->group_name);
                            } else {
                                nxt->entry = cur_char_def->anim_groups[nxt->next_group].entries;
                            }
                        }
                        if (nxt->entry_name >= 0) {
                            if (nxt->next_group >= 0) {
                                nxt->entry = FindAnimEntry(cur_char_def, nxt->next_group, nxt->entry_name);
                                if (nxt->entry < 0) {
                                    cbError("Unknown anim entry \"%s\" in group def \"%s\"", cur_char_def->text_base + nxt->entry_name,
                                            cur_char_def->text_base + nxt->next_group_name);
                                }
                            } else {
                                nxt->entry = FindAnimEntry(cur_char_def, n, nxt->entry_name);
                                if (nxt->entry < 0) {
                                    cbError("Unknown anim entry \"%s\" in group def \"%s\"", cur_char_def->text_base + nxt->entry_name,
                                            cur_char_def->text_base + gp->name);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    cur_char_def->text_size = (short)(charbaseStringAlloc("!") - cur_char_def->text_base);
    if (cur_char_buffer_ptr != NULL) {
        charbaseRelocateCharDef(cur_char_def, cur_char_buffer_ptr, cur_char_buffer_end);
        char_def_cnt = 0;
        char_anim_cnt = 0;
        char_anim_next_cnt = 0;
        char_anim_sem_cnt = 0;
        char_anim_flag_cnt = 0;
        char_anim_entry_cnt = 0;
        char_anim_group_cnt = 0;
        char_poi_def_cnt = 0;
        char_joint_def_cnt = 0;
        char_anim_poi_cnt = 0;
        char_anim_sfx_cnt = 0;
        char_anim_layer_cnt = 0;
    }
    cur_char_def = NULL;
    cur_char_buffer_ptr = NULL;
    cur_fp = NULL;
}
