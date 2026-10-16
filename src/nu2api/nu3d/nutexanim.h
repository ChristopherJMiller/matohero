#ifndef NUTEXANIM_H
#define NUTEXANIM_H

/* PS2: nu3d/nutexanim.c. Texture animations (layouts from the PS2 prototype). */

#include "numtl.h"
#include "nutypes.h"


/* A texture animation script, assembled into 16-bit code (opcode, then operands). */
typedef struct nutexanimprog_s {
    struct nutexanimprog_s *succ;
    struct nutexanimprog_s *prev;
    char name[32];
    int on_sig[32];
    int off_sig[32];
    unsigned int on_mask;
    unsigned int off_mask;
    short xdef_ids[32];
    short xdef_addrs[32];
    int xdef_cnt;
    short eop;
    short dynalloc : 1;
    unsigned short script_mask;
    short code[1];
} NUTEXANIMPROG;

/* A running script: program counter, repeat and return stacks, the pause timer, and the
 * material whose texture it animates (PS2 layout). */
typedef struct nutexanimenv_s {
    NUTEXANIMPROG *prog;
    int pc;
    int rep_count[16];
    int rep_start[16];
    int rep_ix;
    int ra[16];
    int ra_ix;
    int pause;
    int pause_r;
    int pause_cnt;
    NUMTL *mtl;
    short *tids;
    int tex_ix;
    int dynalloc : 1;
} NUTEXANIMENV;

typedef struct nutexanim_s {
    struct nutexanim_s *succ;
    struct nutexanim_s *prev;
    short *tids;
    short numtids;
    unsigned char dynalloc;
    unsigned char layer;
    NUMTL *mtl;
    NUTEXANIMENV *env;
    char *ntaname;
    char *scriptname;
} NUTEXANIM;

typedef struct nutexanimlist_s {
    NUTEXANIM *nta;
    struct nutexanimlist_s *succ;
    struct nutexanimlist_s *prev;
} NUTEXANIMLIST;

/* nutexanm.c */
void NuTexAnimProgSysInit(void);
NUTEXANIMPROG *NuTexAnimProgFind(char *name);
void NuTexAnimProgInit(NUTEXANIMPROG *p);
void NuTexAnimProgAssembleEnd(NUTEXANIMPROG *p);
NUTEXANIMENV *NuTexAnimEnvCreate(VARIPTR *buff, NUMTL *mtl, short *tids, NUTEXANIMPROG *p);
NUTEXANIMPROG *NuTexAnimProgParseFile(int fh, VARIPTR *buff, VARIPTR end, int framerate);
void NuTexAnimProgReadCFG(char *fname, VARIPTR *ptr, VARIPTR end);
void NuTexAnimXRef(int lid, NUTEXANIMENV *ignore);
void NuTexAnimSetSignals(unsigned int sig);
void NuTexAnimAddList(NUTEXANIM *nta);
void NuTexAnimRemoveList(NUTEXANIM *nta);
void NuTexAnimSetMask(unsigned short mask);
void NuTexAnimProcess(float frametime);
void NuTexAnimEnvProc(NUTEXANIMENV *e);

#endif
