#include "nutexanim.h"

#include "nufile.h"
#include "nufilepak.h"
#include "numem.h"
#include "nufpar.h"
#include "nurand.h"
#include "nustring.h"
#include "nuthread.h"

#include <stddef.h> /* offsetof */
#include <string.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* The material's shader description (as in pc/numtl.c). */

/* Texture animation scripts (PS2: nu3d/nutexanm.c): a .cfg of commands assembled into
 * code by the parser callbacks below, then run per animated texture. */

// STRING: BIONICLE 0x5e0270
// __FILE__, passed to NuMemAllocFn: ".\\nutexanm.c"

// GLOBAL: BIONICLE 0x348f6ec
static NUTEXANIMPROG *sys_progs;

// GLOBAL: BIONICLE 0x348f6f0
NUTEXANIMLIST *ntal_first;

// GLOBAL: BIONICLE 0x348f6f4
NUTEXANIMLIST *ntal_free;

// GLOBAL: BIONICLE 0x616ca8
unsigned short script_mask = 0xffff;

// GLOBAL: BIONICLE 0x35bbc60
NUTEXANIMLIST ntalsysbuff[64];

// GLOBAL: BIONICLE 0x348f188
static unsigned int nta_sig_old;

// GLOBAL: BIONICLE 0x348f194
static unsigned int nta_sig_on;

// GLOBAL: BIONICLE 0x348f19c
static unsigned int nta_sig_off;

// GLOBAL: BIONICLE 0x348f190
static int nta_iframetime;

// GLOBAL: BIONICLE 0x348f6e8
static unsigned short nta_script_mask;

// GLOBAL: BIONICLE 0x35bbb60
int nta_labels[64];

// GLOBAL: BIONICLE 0x348f1a8
static char labtab[64][21];

// GLOBAL: BIONICLE 0x348f198
static int labtabcnt;

// GLOBAL: BIONICLE 0x348dc88
static char xdeflabtab[256][21];

// GLOBAL: BIONICLE 0x348f18c
static int xdeflabtabcnt;

// GLOBAL: BIONICLE 0x348f1a0
static NUTEXANIMPROG *parprog;

/* Appends a word of code to the program being assembled. */
#define NTA_CODE(x) (parprog->code[parprog->eop++] = (short)(x))

// FUNCTION: BIONICLE 0x54dc80
void NuTexAnimProgSysInit(void) {
    int n;

    sys_progs = NULL;
    for (n = 0; n < 63; n++) {
        ntalsysbuff[n].succ = &ntalsysbuff[n + 1];
    }
    ntalsysbuff[63].succ = NULL;
    ntal_free = ntalsysbuff;
    ntal_first = NULL;
    xdeflabtabcnt = 0;
    nta_sig_old = 0;
    nta_sig_off = 0;
    nta_sig_on = 0;
}

// FUNCTION: BIONICLE 0x54dcd0
NUTEXANIMPROG *NuTexAnimProgFind(char *name) {
    NUTEXANIMPROG *p;

    for (p = sys_progs; p != NULL; p = p->succ) {
        if (NuStrICmp(name, p->name) == 0) {
            break;
        }
    }
    return p;
}

// FUNCTION: BIONICLE 0x54dd00
void NuTexAnimProgInit(NUTEXANIMPROG *p) {
    int n;

    if (p != NULL) {
        for (n = 0; n < 32; n++) {
            p->off_sig[n] = -1;
            p->on_sig[n] = -1;
        }
        p->dynalloc = 0;
        p->eop = 0;
        p->on_mask = 0;
        p->off_mask = 0;
        p->name[0] = '\0';
        p->xdef_cnt = 0;
        p->script_mask = 1;
    }
}

/* Steps over the code once the script is read, turning label numbers into addresses. */
// FUNCTION: BIONICLE 0x54dd70
void NuTexAnimProgAssembleEnd(NUTEXANIMPROG *p) {
    short ix;

    for (ix = 0; ix < p->eop;) {
        switch (p->code[ix]) {
        case 0:
            ix += 2;
            break;
        case 1:
            ix += 2;
            break;
        case 2:
            ix += 4;
            break;
        case 3:
            ix += 5;
            break;
        case 0xb:
            p->code[ix + 3] = nta_labels[p->code[ix + 3]];
            ix += 4;
            break;
        case 4:
            ix += 3;
            break;
        case 7:
            ix += 3;
            break;
        case 9:
            p->code[ix + 1] = nta_labels[p->code[ix + 1]];
            ix += 2;
            break;
        case 0xa:
            p->code[ix + 1] = nta_labels[p->code[ix + 1]];
            ix += 2;
            break;
        case 0xc:
            ix++;
            break;
        case 0xd:
            ix += 3;
            break;
        case 0xe:
            ix++;
            break;
        case 0xf:
            ix += 3;
            break;
        case 0x10:
            ix++;
            break;
        case 0x11:
            ix += 2;
            break;
        }
    }
}

// FUNCTION: BIONICLE 0x54de30
NUTEXANIMENV *NuTexAnimEnvCreate(VARIPTR *buff, NUMTL *mtl, short *tids, NUTEXANIMPROG *p) {
    NUTEXANIMENV *rv;

    if (buff != NULL) {
        buff->intaddr = (buff->intaddr + 3) & ~3;
        rv = (NUTEXANIMENV *)buff->intaddr;
        buff->intaddr += sizeof(NUTEXANIMENV);
    } else {
        rv = NuMemAllocAt(sizeof(NUTEXANIMENV), 502);
    }
    if (rv != NULL) {
        rv->prog = p;
        rv->mtl = mtl;
        rv->pc = 0;
        rv->rep_ix = 0;
        rv->ra_ix = 0;
        rv->pause = 0;
        rv->pause_r = 0;
        rv->pause_cnt = 0;
        rv->tids = tids;
        rv->tex_ix = 0;
        if (buff != NULL) {
            rv->dynalloc = 0;
        } else {
            rv->dynalloc = 1;
        }
    }
    return rv;
}

/* Tests a against b with a condition as GetCondition numbers them (inline on PS2, name
 * ours). */
// FUNCTION: BIONICLE 0x54ded0
static int CheckCondition(int cc, int a, int b) {
    switch (cc) {
    case 0:
        if (a == b) {
            return 1;
        }
        break;
    case 1:
        if (a < b) {
            return 1;
        }
        break;
    case 2:
        if (a > b) {
            return 1;
        }
        break;
    case 3:
        if (a <= b) {
            return 1;
        }
        break;
    case 4:
        if (a >= b) {
            return 1;
        }
        break;
    case 5:
        if (a != b) {
            return 1;
        }
        break;
    }
    return 0;
}

/* A condition: "=" 0, "<" 1, ">" 2, "<=" 3, ">=" 4, "<>" and "!..." 5 (inline on PS2;
 * name ours). */
// FUNCTION: BIONICLE 0x54df30
static int GetCondition(NUFPAR *fp) {
    NuFParGetWord(fp);
    switch (fp->wbuff[0]) {
    case '<':
        switch (fp->wbuff[1]) {
        case '=':
            return 3;
        case '>':
            return 5;
        }
        return 1;
    case '>':
        return fp->wbuff[1] == '=' ? 4 : 2;
    case '!':
        return 5;
    case '=':
        return 0;
    }
    return 0;
}

/* The index of a jump label, added if new (inline on PS2; name ours). */
// FUNCTION: BIONICLE 0x54dfc0
static int GetLabel(char *txt) {
    int n;

    if (strlen(txt) >= 21) {
        txt[20] = '\0';
    }
    for (n = 0; n < labtabcnt; n++) {
        if (NuStrICmp(labtab[n], txt) == 0) {
            return n;
        }
    }
    NuStrCpy(labtab[labtabcnt++], txt);
    return labtabcnt - 1;
}

/* The same for the labels shared between scripts (inline on PS2; name ours). */
// FUNCTION: BIONICLE 0x54e040
static int GetXDefLabel(char *txt) {
    int n;

    if (strlen(txt) >= 21) {
        txt[20] = '\0';
    }
    for (n = 0; n < xdeflabtabcnt; n++) {
        if (NuStrICmp(xdeflabtab[n], txt) == 0) {
            return n;
        }
    }
    NuStrCpy(xdeflabtab[xdeflabtabcnt++], txt);
    return xdeflabtabcnt - 1;
}

// FUNCTION: BIONICLE 0x54e0c0
static void pftaScriptMask(NUFPAR *fp) {
    parprog->script_mask = NuFParGetInt(fp);
}

// FUNCTION: BIONICLE 0x54e0e0
static void pftaTex(NUFPAR *fp) {
    int tid;

    tid = NuFParGetInt(fp);
    NTA_CODE(0);
    NTA_CODE(tid);
}

// FUNCTION: BIONICLE 0x54e130
static void pftaTexR(NUFPAR *fp) {
    int tid;

    tid = NuFParGetInt(fp);
    NTA_CODE(1);
    NTA_CODE(tid);
}

// FUNCTION: BIONICLE 0x54e180
static void pftaTexAdj(NUFPAR *fp) {
    int tid;
    int mi;
    int ma;

    tid = NuFParGetInt(fp);
    mi = NuFParGetInt(fp);
    ma = NuFParGetInt(fp);
    NTA_CODE(2);
    NTA_CODE(tid);
    NTA_CODE(mi);
    NTA_CODE(ma);
}

// FUNCTION: BIONICLE 0x54e210
static void pftaTexAdjR(NUFPAR *fp) {
    int rmi;
    int rma;
    int mi;
    int ma;

    rmi = NuFParGetInt(fp);
    rma = NuFParGetInt(fp);
    mi = NuFParGetInt(fp);
    ma = NuFParGetInt(fp);
    NTA_CODE(3);
    NTA_CODE(rmi);
    NTA_CODE(rma);
    NTA_CODE(mi);
    NTA_CODE(ma);
}

/* Times are given in frames at 60 Hz and stored in 1/4096 seconds. The cast keeps MSVC
 * from folding the two constants into one. */
#define NTA_TIME(frames) ((float)((float)(frames) / 60.0f) * 4096.0f)

// FUNCTION: BIONICLE 0x54e2c0
static void pftaWait(NUFPAR *fp) {
    int fcnt;
    int fcnt2;

    fcnt = NuFParGetInt(fp);
    fcnt2 = NuFParGetInt(fp);
    NTA_CODE(4);
    NTA_CODE(NTA_TIME(fcnt));
    NTA_CODE(NTA_TIME(fcnt2));
}

// FUNCTION: BIONICLE 0x54e360
static void pftaRate(NUFPAR *fp) {
    int fcnt;
    int fcnt2;

    fcnt = NuFParGetInt(fp);
    fcnt2 = NuFParGetInt(fp);
    NTA_CODE(7);
    NTA_CODE(NTA_TIME(fcnt));
    NTA_CODE(NTA_TIME(fcnt2));
}

// FUNCTION: BIONICLE 0x54e400
static void pftaOn(NUFPAR *fp) {
    int sig;

    sig = NuFParGetInt(fp);
    parprog->on_sig[sig] = parprog->eop;
    parprog->on_mask |= 1 << sig;
}

// FUNCTION: BIONICLE 0x54e440
static void pftaOff(NUFPAR *fp) {
    int sig;

    sig = NuFParGetInt(fp);
    parprog->off_sig[sig] = parprog->eop;
    parprog->off_mask |= 1 << sig;
}

// FUNCTION: BIONICLE 0x54e480
static void pftaLabel(NUFPAR *fp) {
    int lab;

    NuFParGetWord(fp);
    lab = GetLabel(fp->wbuff);
    nta_labels[lab] = parprog->eop;
}

// FUNCTION: BIONICLE 0x54e4c0
static void pftaXDef(NUFPAR *fp) {
    int lab;

    NuFParGetWord(fp);
    lab = GetXDefLabel(fp->wbuff);
    parprog->xdef_ids[parprog->xdef_cnt] = lab;
    parprog->xdef_addrs[parprog->xdef_cnt] = parprog->eop;
    parprog->xdef_cnt++;
}

// FUNCTION: BIONICLE 0x54e520
static void pftaGoto(NUFPAR *fp) {
    int lab;

    NuFParGetWord(fp);
    lab = GetLabel(fp->wbuff);
    NTA_CODE(9);
    NTA_CODE(lab);
}

// FUNCTION: BIONICLE 0x54e580
static void pftaXRef(NUFPAR *fp) {
    int lab;

    NuFParGetWord(fp);
    lab = GetXDefLabel(fp->wbuff);
    NTA_CODE(0x11);
    NTA_CODE(lab);
}

// FUNCTION: BIONICLE 0x54e5e0
static void pftaBtex(NUFPAR *fp) {
    int cc;
    int tid;
    int lab;

    cc = GetCondition(fp);
    tid = NuFParGetInt(fp);
    NuFParGetWord(fp);
    lab = GetLabel(fp->wbuff);
    NTA_CODE(0xb);
    NTA_CODE(cc);
    NTA_CODE(tid);
    NTA_CODE(lab);
}

// FUNCTION: BIONICLE 0x54e670
static void pftaGosub(NUFPAR *fp) {
    int lab;

    NuFParGetWord(fp);
    lab = GetLabel(fp->wbuff);
    NTA_CODE(0xa);
    NTA_CODE(lab);
}

// FUNCTION: BIONICLE 0x54e6d0
static void pftaRet(NUFPAR *fp) {
    NTA_CODE(0xc);
}

// FUNCTION: BIONICLE 0x54e6f0
static void pftaRepeat(NUFPAR *fp) {
    int cnt;
    int lab;

    cnt = NuFParGetInt(fp);
    if (cnt == 0) {
        cnt = 0x7fffffff;
    }
    lab = NuFParGetInt(fp);
    NTA_CODE(0xd);
    NTA_CODE(cnt);
    NTA_CODE(lab);
}

// FUNCTION: BIONICLE 0x54e760
static void pftaRepend(NUFPAR *fp) {
    NTA_CODE(0xe);
}

// FUNCTION: BIONICLE 0x54e780
static void pftaUntiltex(NUFPAR *fp) {
    int cc;
    int tid;

    cc = GetCondition(fp);
    tid = NuFParGetInt(fp);
    NTA_CODE(0xf);
    NTA_CODE(cc);
    NTA_CODE(tid);
}

// FUNCTION: BIONICLE 0x54e7f0
static void pftaEnd(NUFPAR *fp) {
    NTA_CODE(0x10);
}

// FUNCTION: BIONICLE 0x54e810
static void pftaScriptname(NUFPAR *fp) {
    NuFParGetWord(fp);
    fp->wbuff[32] = '\0';
    strcpy(parprog->name, fp->wbuff);
}

// GLOBAL: BIONICLE 0x616cb0
static NUFPCOMJMP nutexanimcomtab[] = {
    // STRING: BIONICLE 0x5e0264
    {"scriptmask", pftaScriptMask},
    // STRING: BIONICLE 0x5e0260
    {"tex", pftaTex},
    // STRING: BIONICLE 0x5e0258
    {"texr", pftaTexR},
    // STRING: BIONICLE 0x5e0250
    {"texadj", pftaTexAdj},
    // STRING: BIONICLE 0x5e0248
    {"texadjr", pftaTexAdjR},
    // STRING: BIONICLE 0x5cbfdc
    {"wait", pftaWait},
    // STRING: BIONICLE 0x5cbfc8
    {"rate", pftaRate},
    // STRING: BIONICLE 0x5e0244
    {"on", pftaOn},
    // STRING: BIONICLE 0x5e0240
    {"off", pftaOff},
    // STRING: BIONICLE 0x5e0238
    {"label", pftaLabel},
    // STRING: BIONICLE 0x5dac08
    {"goto", pftaGoto},
    // STRING: BIONICLE 0x5e0230
    {"btex", pftaBtex},
    // STRING: BIONICLE 0x5e0228
    {"gosub", pftaGosub},
    // STRING: BIONICLE 0x5e0224
    {"ret", pftaRet},
    // STRING: BIONICLE 0x5e021c
    {"repeat", pftaRepeat},
    // STRING: BIONICLE 0x5e0214
    {"repend", pftaRepend},
    // STRING: BIONICLE 0x5e0208
    {"untiltex", pftaUntiltex},
    // STRING: BIONICLE 0x5cc3c8
    {"end", pftaEnd},
    // STRING: BIONICLE 0x5e01fc
    {"scriptname", pftaScriptname},
    // STRING: BIONICLE 0x5e01f4
    {"xdef", pftaXDef},
    // STRING: BIONICLE 0x5e01ec
    {"xref", pftaXRef},
    {NULL, NULL},
};

// GLOBAL: BIONICLE 0x616d60
int nutexanim_usepakfile = 1;

// GLOBAL: BIONICLE 0x616d64
int nutexanim_onlyusepakfile = 0;

/* A program assembled without a buffer gets cl's 0x400 bytes: its header (0x1ba bytes to the code) and the code.
 * Where pointers are 8 bytes the header is larger, and the code keeps cl's room (docs/64bit.md 5, step 11). */
#define NTA_PROG_ALLOC (0x400 - 0x1ba + (int)offsetof(NUTEXANIMPROG, code))
typedef char check_texanimprog_code[BH_LAYOUT32(offsetof(NUTEXANIMPROG, code) == 0x1ba) ? 1 : -1];

/* Assembles one script file into a program and adds it to the list. */
// FUNCTION: BIONICLE 0x54e850
NUTEXANIMPROG *NuTexAnimProgParseFile(int fh, VARIPTR *buff, VARIPTR end, int framerate) {
    NUFPAR *fp;
    NUTEXANIMPROG *p;
    NUTEXANIMPROG *rv;
    int lab;
    int wlen;

    if (buff != NULL) {
        p = (NUTEXANIMPROG *)((buff->intaddr + 3) & ~3);
    } else {
        p = NuMemAllocAt(NTA_PROG_ALLOC, 915);
    }
    memset(labtab, 0, sizeof(labtab));
    labtabcnt = 0;
    rv = NULL;
    fp = NuFParOpen(fh);
    if (fp != NULL) {
        NuFParPushCom(fp, nutexanimcomtab);
        NuTexAnimProgInit(p);
        parprog = p;
        while (NuFParGetLine(fp)) {
            wlen = NuFParGetWord(fp);
            if (wlen != 0 && NuFParInterpretWord(fp) == 0 && fp->wbuff[0] != '\0' &&
                fp->wbuff[wlen - 1] == ':') {
                fp->wbuff[wlen - 1] = '\0';
                lab = GetLabel(fp->wbuff);
                nta_labels[lab] = parprog->eop;
            }
        }
        if (buff != NULL) {
            buff->voidptr = &p->code[p->eop];
        }
        NuFParClose(fp);
        NuTexAnimProgAssembleEnd(p);
        p->succ = sys_progs;
        if (sys_progs != NULL) {
            sys_progs->prev = p;
        }
        p->prev = NULL;
        sys_progs = p;
        rv = p;
    }
    return rv;
}

/* Reads one script file (inline in NuTexAnimProgReadCFG on PC; no copy of its own). */
__inline NUTEXANIMPROG *NuTexAnimProgReadScript(char *fname, VARIPTR *buff, VARIPTR end, int framerate) {
    int fh;
    NUTEXANIMPROG *p;

    p = NULL;
    fh = NuFileOpen(fname, NUFILE_READ);
    if (fh != 0) {
        p = NuTexAnimProgParseFile(fh, buff, end, framerate);
        NuFileClose(fh);
    }
    return p;
}

/* Reads the scripts a .cfg lists, one name per line. The names are stacked down from end;
 * with nutexanim_usepakfile the .cfg and the scripts come from the .pak of the same name. */
// FUNCTION: BIONICLE 0x54e980
void NuTexAnimProgReadCFG(char *fname, VARIPTR *ptr, VARIPTR end) {
    VARIPTR temp_mem;
    VARIPTR temp_start;
    char *ext;
    char *sname;
    char tempfile[128];
    void *addr;
    void *fph;
    NUFPAR *fp;
    int hndl;
    int size;
    int fh;

    if (nutexanim_usepakfile) {
        NuStrCpy(tempfile, fname);
        ext = NuStrRChr(tempfile, '.');
        if (ext != NULL) {
            *ext = '\0';
        }
        // STRING: BIONICLE 0x5e028c
        NuStrCat(tempfile, ".pak");
        size = NuFileSize(tempfile);
        if (size == 0) {
            return;
        }
        temp_start.intaddr = (end.intaddr - size) & ~0xf;
        temp_mem = temp_start;
        fph = NuFilePakLoad(tempfile, &temp_mem, end, 16);
        if (fph != NULL) {
            sname = NuStrRChr(fname, '/');
            if (sname == NULL) {
                sname = NuStrRChr(fname, '\\');
            }
            sname = sname == NULL ? fname : sname + 1;
            NuStrCpy(tempfile, sname);
            ext = NuStrRChr(tempfile, '.');
            if (ext != NULL) {
                *ext = '\0';
            }
            // STRING: BIONICLE 0x5e0284
            NuStrCat(tempfile, ".cfg");
            hndl = NuFilePakGetItem(fph, tempfile);
            NuFilePakGetItemInfo(fph, hndl, &addr, &size);
            fh = NuMemFileOpen(addr, size, NUFILE_READ);
            if (fh != 0) {
                fp = NuFParOpen(fh);
                if (fp != NULL) {
                    *--temp_start.s8 = '\0';
                    while (NuFParGetLine(fp)) {
                        NuFParGetWord(fp);
                        sname = NuStrRChr(fp->wbuff, '/');
                        if (sname == NULL) {
                            sname = NuStrRChr(fp->wbuff, '\\');
                        }
                        sname = sname == NULL ? fp->wbuff : sname + 1;
                        temp_start.s8 -= NuStrLen(sname) + 1;
                        NuStrCpy(temp_start.s8, sname);
                    }
                    NuFParClose(fp);
                }
                NuFileClose(fh);
            }
            for (temp_mem = temp_start; *temp_mem.s8 != '\0'; temp_mem.s8 += NuStrLen(temp_mem.s8) + 1) {
                hndl = NuFilePakGetItem(fph, temp_mem.s8);
                NuFilePakGetItemInfo(fph, hndl, &addr, &size);
                fh = NuMemFileOpen(addr, size, NUFILE_READ);
                if (fh != 0) {
                    NuTexAnimProgParseFile(fh, ptr, temp_start, 0);
                    NuFileClose(fh);
                }
            }
        }
        ptr->intaddr = (ptr->intaddr + 0xf) & ~0xf;
        return;
    }
    temp_start = end;
    *temp_start.s8-- = '\0';
    fp = NuFParCreate(fname);
    if (fp != NULL) {
        *temp_start.s8 = '\0';
        while (NuFParGetLine(fp)) {
            NuFParGetWord(fp);
            temp_start.s8 -= NuStrLen(fp->wbuff) + 1;
            NuStrCpy(temp_start.s8, fp->wbuff);
        }
        NuFParDestroy(fp);
    }
    for (temp_mem = temp_start; *temp_mem.s8 != '\0'; temp_mem.s8 += NuStrLen(temp_mem.s8) + 1) {
        NuTexAnimProgReadScript(temp_mem.s8, ptr, temp_start, 0);
    }
    ptr->intaddr = (ptr->intaddr + 0xf) & ~0xf;
}

/* Jumps every other running script that defines the shared label lid to it (the xref
 * command; inline on PS2, name ours). */
// FUNCTION: BIONICLE 0x54ecd0
void NuTexAnimXRef(int lid, NUTEXANIMENV *ignore) {
    NUTEXANIMLIST *rv;
    NUTEXANIM *nta;
    NUTEXANIMENV *e;
    NUTEXANIMPROG *p;
    int n;

    for (rv = ntal_first; rv != NULL; rv = rv->succ) {
        for (nta = rv->nta; nta != NULL; nta = nta->succ) {
            e = nta->env;
            if (e != NULL && e != ignore) {
                p = e->prog;
                if (p != NULL) {
                    for (n = 0; n < p->xdef_cnt; n++) {
                        if (p->xdef_ids[n] == lid) {
                            e->pc = p->xdef_addrs[n];
                            e->pause_cnt = 0;
                            e->ra_ix = 0;
                            e->rep_ix = 0;
                            break;
                        }
                    }
                }
            }
        }
    }
}

/* Sets the material's texture to the script's current one. */
#define NTA_SETTEX(e, mtl)                                                                  \
    {                                                                                       \
        (mtl)->tid = (e)->tids[(e)->tex_ix];                                                \
        if ((mtl)->unknown_b4) {                                                            \
            (mtl)->desc.layer_tex[0] = ((unsigned short)(e)->tids[(e)->tex_ix] & 0x7fff) + 1; \
        }                                                                                   \
    }

/* Runs a script until it shows a texture, waits or ends. Opcodes as the pfta callbacks
 * emit them: 0-3 tex/texr/texadj/texadjr, 4 wait, 7 rate, 9 goto, 0xa gosub, 0xb btex,
 * 0xc ret, 0xd repeat, 0xe repend, 0xf untiltex, 0x10 end, 0x11 xref. */
// FUNCTION: BIONICLE 0x54ed70
void NuTexAnimEnvProc(NUTEXANIMENV *e) {
    NUTEXANIMPROG *p;
    NUMTL *mtl_layer;
    int done;
    int n;
    int r;
    int newix;

    p = e->prog;
    if (p == NULL || (p->script_mask & nta_script_mask) == 0) {
        return;
    }
    mtl_layer = e->mtl;
    if (nta_sig_off & p->off_mask) {
        for (n = 0; n < 32; n++) {
            if (nta_sig_off & (p->off_mask & (1 << n))) {
                e->pc = p->off_sig[n];
                e->pause_cnt = 0;
                e->ra_ix = 0;
                e->rep_ix = 0;
                break;
            }
        }
    }
    if (nta_sig_on & p->on_mask) {
        for (n = 0; n < 32; n++) {
            if (nta_sig_on & (p->on_mask & (1 << n))) {
                e->pc = p->on_sig[n];
                e->pause_cnt = 0;
                e->ra_ix = 0;
                e->rep_ix = 0;
                break;
            }
        }
    }
    done = 0;
    if (e->pause_cnt != 0) {
        e->pause_cnt -= nta_iframetime;
    }
    if (e->pause_cnt > 0) {
        done = 1;
    }
    if (!done) {
        do {
            newix = e->pc;
            switch (p->code[newix]) {
            case 0:
                e->tex_ix = p->code[e->pc + 1];
                NTA_SETTEX(e, mtl_layer);
                e->pc = e->pc + 2;
                e->pause_cnt = e->pause_cnt + e->pause;
                if (e->pause_r != 0) {
                    e->pause_cnt = e->pause_cnt + NuRand(NULL) % e->pause_r;
                }
                done = 1;
                break;
            case 1:
                e->tex_ix = NuRand(NULL) % p->code[e->pc + 1];
                NTA_SETTEX(e, mtl_layer);
                e->pc = e->pc + 2;
                e->pause_cnt = e->pause_cnt + e->pause;
                if (e->pause_r != 0) {
                    e->pause_cnt = e->pause_cnt + NuRand(NULL) % e->pause_r;
                }
                done = 1;
                break;
            case 2:
                e->tex_ix = MIN(p->code[e->pc + 3], MAX(p->code[e->pc + 2], p->code[e->pc + 1] + e->tex_ix));
                NTA_SETTEX(e, mtl_layer);
                e->pc = e->pc + 4;
                e->pause_cnt = e->pause_cnt + e->pause;
                if (e->pause_r != 0) {
                    e->pause_cnt = e->pause_cnt + NuRand(NULL) % e->pause_r;
                }
                done = 1;
                break;
            case 3:
                newix = e->pc;
                r = p->code[newix + 2] - p->code[newix + 1] + 1;
                r = NuRand(NULL) % r + p->code[newix + 1];
                e->tex_ix = MIN(p->code[newix + 4], MAX(p->code[newix + 3], e->tex_ix + r));
                mtl_layer->tid = e->tids[e->tex_ix];
                if (mtl_layer->unknown_b4) {
                    mtl_layer->desc.layer_tex[0] = (e->tids[e->tex_ix] & 0x7fff) + 1;
                }
                e->pc = e->pc + 5;
                e->pause_cnt = e->pause_cnt + e->pause;
                if (e->pause_r != 0) {
                    e->pause_cnt = e->pause_cnt + NuRand(NULL) % e->pause_r;
                }
                done = 1;
                break;
            case 4:
                newix = e->pc;
                e->pause_cnt += p->code[newix + 1];
                if (p->code[newix + 2] != 0) {
                    e->pause_cnt = e->pause_cnt + NuRand(NULL) % p->code[newix + 2];
                }
                e->pc = newix + 3;
                done = 1;
                break;
            case 7:
                e->pause = p->code[newix + 1];
                e->pause_r = p->code[newix + 2];
                e->pc = newix + 3;
                break;
            case 9:
                e->pc = p->code[newix + 1];
                break;
            case 0xb:
                if (CheckCondition(p->code[newix + 1], e->tex_ix, p->code[newix + 2])) {
                    e->pc = p->code[newix + 3];
                } else {
                    e->pc = newix + 4;
                }
                break;
            case 0xa:
                e->ra[e->ra_ix] = newix + 2;
                e->ra_ix = e->ra_ix + 1;
                e->pc = p->code[e->pc + 1];
                break;
            case 0xc:
                e->ra_ix = e->ra_ix - 1;
                e->pc = e->ra[e->ra_ix];
                break;
            case 0xd:
                e->rep_count[e->rep_ix] = p->code[newix + 1];
                if (p->code[e->pc + 2] != 0) {
                    e->rep_count[e->rep_ix] += NuRand(NULL) % p->code[e->pc + 2];
                }
                e->pc = e->pc + 3;
                e->rep_start[e->rep_ix] = e->pc;
                e->rep_ix++;
                break;
            case 0xe:
                if (e->rep_count[e->rep_ix - 1] == 0) {
                    e->rep_ix = e->rep_ix - 1;
                    e->pc = newix + 1;
                } else {
                    e->pc = e->rep_start[e->rep_ix - 1];
                    e->rep_count[e->rep_ix - 1]--;
                }
                break;
            case 0xf:
                if (!CheckCondition(p->code[newix + 1], e->tex_ix, p->code[newix + 2]) &&
                    e->rep_count[e->rep_ix - 1] != 0) {
                    e->pc = e->rep_start[e->rep_ix - 1];
                    e->rep_count[e->rep_ix - 1]--;
                } else {
                    e->pc = newix + 3;
                    e->rep_ix = e->rep_ix - 1;
                }
                break;
            case 0x10:
                done = 1;
                break;
            case 0x11:
                NuTexAnimXRef(p->code[newix + 1], e);
                e->pc = e->pc + 2;
                break;
            }
        } while (!done);
    }
    if (e->pause_cnt < 0) {
        e->pause_cnt = 0;
    }
}

// FUNCTION: BIONICLE 0x54f330
void NuTexAnimSetSignals(unsigned int sig) {
    nta_sig_on = (nta_sig_old ^ sig) & sig;
    nta_sig_off = (nta_sig_old ^ sig) & ~sig;
    nta_sig_old = sig;
}

// FUNCTION: BIONICLE 0x54f360
void NuTexAnimAddList(NUTEXANIM *nta) {
    NUTEXANIMLIST *l;

    NuThreadDisableThreadSwap();
    if (ntal_free != NULL) {
        l = ntal_free;
        ntal_free = ntal_free->succ;
        l->succ = ntal_first;
        l->prev = NULL;
        l->nta = nta;
        if (l->succ != NULL) {
            l->succ->prev = l;
        }
        ntal_first = l;
    }
    NuThreadEnableThreadSwap();
}

// FUNCTION: BIONICLE 0x54f3b0
void NuTexAnimRemoveList(NUTEXANIM *nta) {
    NUTEXANIMLIST *l;

    NuThreadDisableThreadSwap();
    for (l = ntal_first; l != NULL; l = l->succ) {
        if (l->nta == nta) {
            if (l->succ != NULL) {
                l->succ->prev = l->prev;
            }
            if (l->prev != NULL) {
                l->prev->succ = l->succ;
            } else {
                ntal_first = l->succ;
            }
            l->succ = ntal_free;
            ntal_free = l;
            NuThreadEnableThreadSwap();
            return;
        }
    }
    NuThreadEnableThreadSwap();
}

// FUNCTION: BIONICLE 0x54f410
void NuTexAnimSetMask(unsigned short mask) {
    script_mask = mask;
}

// FUNCTION: BIONICLE 0x54f420
void NuTexAnimProcess(float frametime) {
    NUTEXANIMLIST *l;
    NUTEXANIM *nta;

    nta_iframetime = frametime * 4096.0f;
    nta_script_mask = script_mask;
    for (l = ntal_first; l != NULL; l = l->succ) {
        for (nta = l->nta; nta != NULL; nta = nta->succ) {
            if (nta->env != NULL) {
                NuTexAnimEnvProc(nta->env);
            }
        }
    }
}
