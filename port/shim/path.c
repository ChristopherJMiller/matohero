/* Windows paths on Linux (shim.h): the CRT's fopen for the decompiled source (bh-linux.h sends
 * every fopen here) and the path translation the other shims use.
 *
 * The game names files Windows-style: `\\` separators, any case (the shipped tree mixes it:
 * Movies/files_EFIGSD/...), relative to its folder. Here a relative path is the current
 * directory's, where everything the game writes goes; reading a file that isn't there looks in
 * BH_GAME_DIR, the game's folder, matching each name case-insensitively. Nothing is ever written
 * under BH_GAME_DIR. */
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "shim.h"

/* path with '/' separators and no drive letter. */
static void to_slashes(const char *path, char *out, size_t size) {
    size_t i, n = 0;

    if (((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) && path[1] == ':') {
        path += 2;
    }
    for (i = 0; path[i] != '\0' && n + 1 < size; i++) {
        char c = path[i] == '\\' ? '/' : path[i];

        /* Collapse doubled separators. */
        if (c == '/' && n > 0 && out[n - 1] == '/') {
            continue;
        }
        out[n++] = c;
    }
    out[n] = '\0';
}

/* base/rel with each of rel's names matched case-insensitively where the exact one is missing.
 * Returns 1 if the whole path exists. */
static int resolve(const char *base, const char *rel, char *out, size_t size) {
    char work[PATH_MAX];
    char *name, *save = NULL;
    size_t n;
    struct stat st;
    int exists = 1;

    snprintf(out, size, "%s", base);
    snprintf(work, sizeof(work), "%s", rel);
    for (name = strtok_r(work, "/", &save); name != NULL; name = strtok_r(NULL, "/", &save)) {
        n = strlen(out);
        if (strcmp(name, ".") == 0) {
            continue;
        }
        if (exists) {
            snprintf(out + n, size - n, "%s%s", n > 0 && out[n - 1] != '/' ? "/" : "", name);
            if (stat(out, &st) != 0) {
                DIR *dir;
                struct dirent *e;

                out[n] = '\0';
                exists = 0;
                dir = opendir(n > 0 ? out : ".");
                if (dir != NULL) {
                    while ((e = readdir(dir)) != NULL) {
                        if (strcasecmp(e->d_name, name) == 0) {
                            name = e->d_name;
                            exists = 1;
                            break;
                        }
                    }
                }
                snprintf(out + n, size - n, "%s%s", n > 0 && out[n - 1] != '/' ? "/" : "", name);
                if (dir != NULL) {
                    closedir(dir);
                }
            }
        } else {
            snprintf(out + n, size - n, "%s%s", n > 0 && out[n - 1] != '/' ? "/" : "", name);
        }
    }
    return exists;
}

/* Whether path is inside dir (both absolute or both relative to the current directory). */
static int inside(const char *path, const char *dir) {
    char real_dir[PATH_MAX], real_path[PATH_MAX], parent[PATH_MAX];
    char *slash;
    size_t n;

    if (realpath(dir, real_dir) == NULL) {
        return 0;
    }
    /* The file may not exist yet: its folder's real path. */
    if (realpath(path, real_path) == NULL) {
        snprintf(parent, sizeof(parent), "%s", path);
        slash = strrchr(parent, '/');
        if (slash == NULL) {
            snprintf(parent, sizeof(parent), ".");
        } else {
            *slash = '\0';
        }
        if (realpath(parent[0] != '\0' ? parent : "/", real_path) == NULL) {
            return 0;
        }
    }
    n = strlen(real_dir);
    return strncmp(real_path, real_dir, n) == 0 && (real_path[n] == '\0' || real_path[n] == '/');
}

/* The installer's language folders. BIONICLE Heroes.msi installs some files from per-language source folders
 * whose target is their parent ("." in the Directory table: Movies' NEW_DIRECTORY14 is ".:files_EFIGSD"), so on
 * Windows the localized intro is Movies\Bionicle_IntroV3_PC_1109.bik, which is the path the game asks for (it
 * knows nothing of languages there). msiextract, which made run/game, puts them in the source folders instead
 * (Movies/files_EFIGSD/...). So a read the game folder can't satisfy looks in the same folder's files_<set>
 * folders, BH_LANGUAGE_SET's first (default EFIGSD, the set this tree's bionicle.dat is). Returns 1 if found. */
static int resolve_language_folder(const char *game, const char *rel, char *out, size_t size) {
    const char *set = getenv("BH_LANGUAGE_SET");
    char dir_rel[PATH_MAX], dir[PATH_MAX], try_rel[PATH_MAX], wanted[64];
    const char *slash = strrchr(rel, '/'), *name = slash != NULL ? slash + 1 : rel;
    struct dirent *e;
    DIR *d;
    int pass, found = 0;

    snprintf(dir_rel, sizeof(dir_rel), "%.*s", slash != NULL ? (int)(slash - rel) : 0, rel);
    if (!resolve(game, dir_rel[0] != '\0' ? dir_rel : ".", dir, sizeof(dir))) {
        return 0;
    }
    snprintf(wanted, sizeof(wanted), "files_%s", set != NULL ? set : "EFIGSD");
    for (pass = 0; pass < 2 && !found; pass++) {
        if ((d = opendir(dir)) == NULL) {
            return 0;
        }
        while (!found && (e = readdir(d)) != NULL) {
            if (pass == 0 ? strcasecmp(e->d_name, wanted) != 0 : strncasecmp(e->d_name, "files_", 6) != 0) {
                continue;
            }
            snprintf(try_rel, sizeof(try_rel), "%s/%s", e->d_name, name);
            found = resolve(dir, try_rel, out, size);
        }
        closedir(d);
    }
    if (found) {
        bh_port_log("\"%s\": installed from the language folder, \"%s\"", rel, out);
    }
    return found;
}

char *bh_path_native(const char *path, int for_write, char *out, size_t size) {
    const char *game = getenv("BH_GAME_DIR");
    char rel[PATH_MAX];
    int absolute;

    to_slashes(path, rel, sizeof(rel));
    absolute = rel[0] == '/';
    if (resolve(absolute ? "/" : "", absolute ? rel + 1 : rel, out, size) || for_write || absolute || game == NULL) {
        if (for_write && game != NULL && inside(out, game)) {
            bh_port_log("refused a write into BH_GAME_DIR: \"%s\" (%s)", path, out);
            return NULL;
        }
        return out;
    }
    /* Reading something the current directory doesn't have: the game's copy. */
    if (!resolve(game, rel, out, size)) {
        char alt[PATH_MAX];

        if (resolve_language_folder(game, rel, alt, sizeof(alt))) {
            snprintf(out, size, "%s", alt);
        }
    }
    return out;
}

/* BH_NO_SAVES=1 (test runs; tools/playgame --linux sets it): writes of the save slots' files go to /dev/null,
 * so a key that slips through the save screen can't make a save. Not a failed fopen: saveloadASSave writes
 * through the FILE * unchecked, as the original. */
static int is_save_write(const char *native, int for_write) {
    const char *name = strrchr(native, '/'), *env = getenv("BH_NO_SAVES");

    name = name != NULL ? name + 1 : native;
    return for_write && env != NULL && *env != '\0' && strcmp(env, "0") != 0 &&
           (strcasecmp(name, "savegame.bin") == 0 || strcasecmp(name, "code.bin") == 0);
}

/* mkdir -p of path's folder. */
static void make_parents(const char *path) {
    char dir[PATH_MAX];
    char *p;

    snprintf(dir, sizeof(dir), "%s", path);
    for (p = dir + 1; *p != '\0'; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(dir, 0755);
            *p = '/';
        }
    }
}

/* The first run (docs/linux.md 1.17): the user folder has no nuconfig.txt yet, so the game would read the game
 * folder's, the installer's, whose NU_PCSHADERVER 0 makes PCInitGraphicsCaps pick shader model 1 with software
 * vertex processing (as on Windows, where nothing else writes that setting until the player changes it in the
 * video options); vkd3d-shader can't write all of shader model 1 (1.14). So the port puts a copy of the game
 * folder's file there first, with NU_PCSHADERVER -1: the game then asks the device's caps (3.0 on DXVK) and
 * writes the user's nuconfig.txt with what it chose (PCWriteNuConfig), as its own code does for -1. */
static void seed_nuconfig(const char *native) {
    char user[PATH_MAX], game[PATH_MAX], line[512];
    FILE *in, *out;
    int seen = 0;
    struct stat st;
    size_t n;

    /* Only the user folder's (the path the game makes from SHGetFolderPathA's, which may not exist yet). */
    bh_user_folder(user, sizeof(user));
    n = strlen(user);
    while (n > 1 && user[n - 1] == '/') {
        n--;
    }
    if (stat(native, &st) == 0 || strncmp(native, user, n) != 0 || native[n] != '/' ||
        bh_path_native("nuconfig.txt", 0, game, sizeof(game)) == NULL || (in = fopen(game, "rb")) == NULL) {
        return;
    }
    make_parents(native);
    if ((out = fopen(native, "wb")) == NULL) {
        fclose(in);
        return;
    }
    while (fgets(line, sizeof(line), in) != NULL) {
        if (strncasecmp(line, "NU_PCSHADERVER", 14) == 0 && (line[14] == ' ' || line[14] == '\t')) {
            fputs("NU_PCSHADERVER\t\t-1\r\n", out);
            seen = 1;
        } else {
            fputs(line, out);
        }
    }
    if (!seen) {
        fputs("NU_PCSHADERVER\t\t-1\r\n", out);
    }
    fclose(in);
    fclose(out);
    bh_port_log("first run: \"%s\" seeded from \"%s\" with NU_PCSHADERVER -1 (the device's best)", native, game);
}

FILE *bh_fopen(const char *path, const char *mode) {
    char native[PATH_MAX];
    int for_write = strpbrk(mode, "wa+") != NULL;
    const char *name;
    FILE *f;

    if (bh_path_native(path, for_write, native, sizeof(native)) == NULL) {
        errno = EACCES;
        return NULL;
    }
    name = strrchr(native, '/');
    if (!for_write && strcasecmp(name != NULL ? name + 1 : native, "nuconfig.txt") == 0) {
        seed_nuconfig(native);
    }
    if (is_save_write(native, for_write)) {
        bh_port_log("save discarded (BH_NO_SAVES): fopen(\"%s\", \"%s\") -> /dev/null", path, mode);
        return fopen("/dev/null", mode);
    }
    f = fopen(native, mode);
    bh_port_log("fopen(\"%s\", \"%s\") -> \"%s\": %s", path, mode, native, f != NULL ? "ok" : strerror(errno));
    return f;
}
