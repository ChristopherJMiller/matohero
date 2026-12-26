/* checkload.c: BH_DAT_CHECK_LOAD, every file of some kinds through the port builds' converting loaders (docs/64bit.md
 * 5, step 5). Port builds only (tools/build.py never compiles port/), with the game's flags and include path.
 *
 * The game itself reads only the files a route reaches, and some kinds (the version 2 animations, most cutscenes,
 * most light sets) hardly any route does. With BH_DAT_CHECK=FILE and BH_DAT_CHECK_LOAD=KINDS (extensions, separated
 * by commas: bsa, rtl, cu2), the port builds load every file of those kinds in bionicle.dat, once the dat is set
 * (NuDatSet), into a buffer of their own through the game's loader (NuAnimData2LoadBuffEx, rtlLoadSet,
 * NuGCutSceneLoad; cu2 also each item of every cutscene_cu2.pak, NuGCutSceneLoadAddr, as cutscn.cpp loads them:
 * in the port builds both go to cutscene.c's converter) with its check on, so each loaded structure is compared
 * with the original's in-place load and dumped to FILE; then the game exits. A test mode: nothing of the game runs after it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nufile.h"
#include "nufilepak.h"
#include "nuanim.h"
#include "nustring.h"
#include "rtl/rtl.h"
#include "gcutscn.h"
#include "bh_loaders.h"

#define CHECKLOAD_BUFFER (64 * 1024 * 1024)

static char *checkload_buffer;
static int checkload_counts[4];

static int checkload_kind(const char *kinds, const char *path) {
    static const char *exts[] = {"bsa", "rtl", "cu2"};
    const char *dot = strrchr(path, '.');
    const char *slash = strrchr(path, '\\');
    char want[16];
    const char *k;
    int i;
    int n;

    if (dot == NULL) {
        return -1;
    }
    for (i = 0; i < 4; i++) {
        if (i < 3 ? NuStrICmp((char *)dot + 1, (char *)exts[i]) != 0
                  : NuStrICmp((char *)(slash != NULL ? slash + 1 : path), "cutscene_cu2.pak") != 0) {
            continue;
        }
        /* in the list? */
        for (k = kinds; *k != '\0'; k += n + (k[n] == ',')) {
            n = (int)strcspn(k, ",");
            if (n < (int)sizeof want) {
                memcpy(want, k, n);
                want[n] = '\0';
                if (NuStrICmp(want, (char *)exts[i < 3 ? i : 2]) == 0) {
                    return i;
                }
            }
        }
    }
    return -1;
}

/* a pak's item table (nufilepak.c's GetItems) */
static NUFILEPAKITEM *checkload_items(NUFILEPAKHDR *hdr) {
    switch (hdr->type) {
    case 0x12345678:
        return (NUFILEPAKITEM *)((NUFILEPAKHDR_V0 *)hdr + 1);
    case 0x1234567a:
        return (NUFILEPAKITEM *)(hdr + 1);
    default:
        return (NUFILEPAKITEM *)((NUFILEPAKHDR_V1 *)hdr + 1);
    }
}

static void checkload_one(int kind, char *path) {
    VARIPTR buff;
    VARIPTR end;
    NUANIMDATAHDR *hdr;

    buff.voidptr = checkload_buffer;
    end.voidptr = checkload_buffer + CHECKLOAD_BUFFER;
    switch (kind) {
    case 0:
        NuAnimData2LoadBuffEx(path, &buff, &end, &hdr);
        break;
    case 1:
        rtlLoadSet(path, &buff, end);
        break;
    case 2:
        NuGCutSceneLoad(path, &buff, &end, 0);
        break;
    case 3: {
        /* the pak at the end of the buffer, each item fixed up from there into the start, one at a time */
        VARIPTR pak;
        void *fph;
        void *data;
        int size;
        int n;
        int i;

        pak.voidptr = checkload_buffer + CHECKLOAD_BUFFER / 2;
        if ((fph = NuFilePakLoad(path, &pak, end, 16)) == NULL) {
            break;
        }
        n = ((NUFILEPAKHDR *)fph)->numitems;
        for (i = 1; i <= n; i++) {
            if (NuFilePakGetItemInfo(fph, i, &data, &size) && size > 0) {
                char name[300];

                buff.voidptr = checkload_buffer;
                end.voidptr = checkload_buffer + CHECKLOAD_BUFFER / 2;
                sprintf(name, "%s:%s", path, (char *)fph + checkload_items((NUFILEPAKHDR *)fph)[i - 1].noffset);
                NuGCutSceneLoadAddr(name, data, size, &buff, &end, 0);
                checkload_counts[3]++;
            }
        }
        break;
    }
    }
    if (kind < 3) {
        checkload_counts[kind]++; /* a pak's items count as cutscenes (3) */
    }
}

static void checkload_walk(NUDATHDR *ndh, int ix, char *path, int len, const char *kinds) {
    char *name;
    int kind;
    int l;

    for (; ix > 0 && ix < ndh->treecnt; ix = ndh->filetree[ix].sibix) {
        name = NUDFNODE_TXT(ndh, ix);
        l = len + (len != 0) + (int)strlen(name);
        if (l >= 255) {
            continue;
        }
        sprintf(path + len, len != 0 ? "\\%s" : "%s", name);
        if (ndh->filetree[ix].childix > 0) {
            checkload_walk(ndh, ndh->filetree[ix].childix, path, l, kinds);
        } else if ((kind = checkload_kind(kinds, path)) >= 0) {
            checkload_one(kind, path);
        }
        path[len] = '\0';
    }
}

void bh_check_loaders(NUDATHDR *ndh) {
    const char *kinds = getenv("BH_DAT_CHECK_LOAD");
    char path[256];

    if (ndh == NULL || kinds == NULL || *kinds == '\0' || getenv("BH_DAT_CHECK") == NULL) {
        return;
    }
    if ((checkload_buffer = (char *)malloc(CHECKLOAD_BUFFER)) == NULL) {
        fprintf(stderr, "bh: BH_DAT_CHECK_LOAD: no memory\n");
        exit(1);
    }
    path[0] = '\0';
    checkload_walk(ndh, ndh->filetree[0].childix, path, 0, kinds);
    fprintf(stderr, "bh: BH_DAT_CHECK_LOAD=%s: %d .bsa, %d .rtl, %d .cu2 and %d cutscenes in paks loaded; exiting\n", kinds,
            checkload_counts[0], checkload_counts[1], checkload_counts[2], checkload_counts[3]);
    exit(0);
}
