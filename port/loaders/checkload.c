/* checkload.c: BH_DAT_CHECK_LOAD, every file of some kinds through the port builds' converting loaders (docs/64bit.md
 * 5, step 5). Port builds only (tools/build.py never compiles port/), with the game's flags and include path.
 *
 * The game itself reads only the files a route reaches, and some kinds (the version 2 animations, most cutscenes,
 * most light sets) hardly any route does. With BH_DAT_CHECK=FILE and BH_DAT_CHECK_LOAD=KINDS (extensions, separated
 * by commas: bsa, rtl, cu2, hgp, nup), the port builds load every file of those kinds in bionicle.dat, once the dat is set
 * (NuDatSet), into a buffer of their own through the game's loader (NuAnimData2LoadBuffEx, rtlLoadSet,
 * NuGCutSceneLoad; cu2 also each item of every cutscene_cu2.pak, NuGCutSceneLoadAddr, as cutscn.cpp loads them:
 * in the port builds both go to cutscene.c's converter; hgp: every .hgp and every .hgp item of every pak through
 * ghg.c's converter, as NuGHGLoad and charbase.cpp place them, the conversion only; nup: every scene through scene.c's
 * converters, nugscn.c's bh_gscn_check_load: the seven readers whose records it converts) with its check on, so each loaded structure is compared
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
static int checkload_counts[7];

/* is want among the kinds (extensions, separated by commas)? */
static int checkload_listed(const char *kinds, const char *want) {
    char k[16];
    int n;

    for (; *kinds != '\0'; kinds += n + (kinds[n] == ',')) {
        n = (int)strcspn(kinds, ",");
        if (n < (int)sizeof k) {
            memcpy(k, kinds, n);
            k[n] = '\0';
            if (NuStrICmp(k, (char *)want) == 0) {
                return 1;
            }
        }
    }
    return 0;
}

static int checkload_is_cutscene_pak(const char *path) {
    const char *slash = strrchr(path, '\\');

    return NuStrICmp((char *)(slash != NULL ? slash + 1 : path), "cutscene_cu2.pak") == 0;
}

/* 0 .bsa, 1 .rtl, 2 .cu2, 3 a pak to walk (cutscene_cu2.pak for cu2, every pak for hgp), 4 .hgp, 6 .nup; -1 none */
static int checkload_kind(const char *kinds, const char *path) {
    static const char *exts[] = {"bsa", "rtl", "cu2"};
    const char *dot = strrchr(path, '.');
    int i;

    if (dot == NULL) {
        return -1;
    }
    for (i = 0; i < 3; i++) {
        if (NuStrICmp((char *)dot + 1, (char *)exts[i]) == 0 && checkload_listed(kinds, exts[i])) {
            return i;
        }
    }
    if (NuStrICmp((char *)dot + 1, "pak") == 0 &&
        ((checkload_listed(kinds, "cu2") && checkload_is_cutscene_pak(path)) || checkload_listed(kinds, "hgp"))) {
        return 3;
    }
    if (NuStrICmp((char *)dot + 1, "hgp") == 0 && checkload_listed(kinds, "hgp")) {
        return 4;
    }
    if (NuStrICmp((char *)dot + 1, "nup") == 0 && checkload_listed(kinds, "nup")) {
        return 6;
    }
    return -1;
}

static int checkload_item_is(const char *name, const char *ext) {
    const char *dot = strrchr(name, '.');

    return dot != NULL && NuStrICmp((char *)dot + 1, (char *)ext) == 0;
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

/* an object (.hgp) at data through the converter, placed as NuGHGLoad places it, without what the game does with
 * the result (the materials, textures and buffers need the renderer, not up when the dat is set) */
static void checkload_ghg(void *data, VARIPTR *buff, VARIPTR end, char *name) {
    VARIPTR start;

    start.voidptr = data;
    bh_ghg_check_only = 1;
    bh_ghg_fixup(start, buff, end, name);
    bh_ghg_check_only = 0;
}

static void checkload_one(const char *kinds, int kind, char *path) {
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
        int cu2 = checkload_listed(kinds, "cu2") && checkload_is_cutscene_pak(path);
        int hgp = checkload_listed(kinds, "hgp");

        pak.voidptr = checkload_buffer + CHECKLOAD_BUFFER / 2;
        if ((fph = NuFilePakLoad(path, &pak, end, 16)) == NULL) {
            break;
        }
        n = ((NUFILEPAKHDR *)fph)->numitems;
        for (i = 1; i <= n; i++) {
            if (NuFilePakGetItemInfo(fph, i, &data, &size) && size > 0) {
                char name[300];
                char *item = (char *)fph + checkload_items((NUFILEPAKHDR *)fph)[i - 1].noffset;

                buff.voidptr = checkload_buffer;
                end.voidptr = checkload_buffer + CHECKLOAD_BUFFER / 2;
                sprintf(name, "%s:%s", path, item);
                if (cu2 && checkload_item_is(item, "cu2")) {
                    NuGCutSceneLoadAddr(name, data, size, &buff, &end, 0);
                    checkload_counts[3]++;
                } else if (hgp && checkload_item_is(item, "hgp")) {
                    /* as charbase.cpp fixes a character's model up: from the pak, into the buffer after it */
                    buff = pak;
                    end.voidptr = checkload_buffer + CHECKLOAD_BUFFER;
                    checkload_ghg(data, &buff, end, name);
                    checkload_counts[5]++;
                }
            }
        }
        break;
    }
    case 4: {
        VARIPTR buf;

        /* NuGHGLoad's placement: the file 4-aligned, the object after the file's first word's bytes */
        buf.intaddr = (buff.intaddr + 3) & ~(bh_uintptr_t)3;
        if (NuFileLoadBuffer(path, buf.voidptr, CHECKLOAD_BUFFER / 2) > 0) {
            void *data = buf.voidptr;

            buf.intaddr += *(int *)data;
            checkload_ghg(data, &buf, end, path);
            checkload_counts[4]++;
        }
        break;
    }
    case 6:
        checkload_counts[6] += bh_gscn_check_load(path, checkload_buffer, CHECKLOAD_BUFFER);
        break;
    }
    if (kind < 3) {
        checkload_counts[kind]++; /* a pak's items count as cutscenes (3) or objects (5) */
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
            checkload_one(kinds, kind, path);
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
    fprintf(stderr,
            "bh: BH_DAT_CHECK_LOAD=%s: %d .bsa, %d .rtl, %d .cu2 and %d cutscenes in paks loaded, %d .hgp and %d objects "
            "in paks converted, %d scenes; exiting\n",
            kinds, checkload_counts[0], checkload_counts[1], checkload_counts[2], checkload_counts[3],
            checkload_counts[4], checkload_counts[5], checkload_counts[6]);
    exit(0);
}
