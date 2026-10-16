#ifndef NUTEXANIM_H
#define NUTEXANIM_H

/* PS2: nu3d/nutexanim.c. Texture animations (layouts from the PS2 prototype). */

#include "numtl.h"
#include "nutypes.h"

typedef struct nutexanimenv_s NUTEXANIMENV;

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

/* Not decompiled yet (nu3d_stubs.c). */
NUTEXANIMPROG *NuTexAnimProgFind(char *name);
NUTEXANIMENV *NuTexAnimEnvCreate(VARIPTR *buff, NUMTL *mtl, short *tids, NUTEXANIMPROG *p);
void NuTexAnimAddList(NUTEXANIM *nta);
void NuTexAnimRemoveList(NUTEXANIM *nta);

#endif
