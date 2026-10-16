#include "nutexanim.h"

#include "nufpar.h"
#include "nustring.h"

#include <string.h>

/* Texture animation scripts (PS2: nu3d/nutexanm.c): a .cfg of commands assembled into
 * code by the parser callbacks below, then run per animated texture. */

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

/* Keeps the table (and so the callbacks) until NuTexAnimProgReadCFG is decompiled. */
NUFPCOMJMP *nutexanim_comtab = nutexanimcomtab;
