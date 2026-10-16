#ifndef NUTEXANIM_H
#define NUTEXANIM_H

/* PS2: nu3d/nutexanim.c. Texture animations (layouts from the PS2 prototype). */

#include "numtl.h"
#include "nutypes.h"

typedef struct nutexanimprog_s NUTEXANIMPROG;
typedef struct nutexanimenv_s NUTEXANIMENV;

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
