#include "gui/gamemenu/nuconfig.h"

#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include "nustring.h"
#include "nufile.h"
#include "numem.h"
#include "folded.h"
/* The replay harness's seams (docs/replay.md): empty unless the port build has BH_REPLAY. */
#include "../../../../port/replay/bh_replay.h"

/* nuconfig.txt's reader and writer (names ours). */
FILE *PCBuildUserFilePath(const char *name, const char *directory, int flags, const char *mode);
int *PCGetConfigTable(void);

/* Reads one word of the file into buf: runs of letters, digits, punctuation, spaces and
 * tabs; -1 at the end of the file, else the word's length. */
// FUNCTION: BIONICLE 0x5281a0
static int NuConfigReadToken(char *buf, FILE *fp) {
    char c;
    int len;

    buf[0] = 0;
    while (fread(&c, 1, 1, fp) != 0) {
        if (c != ' ' && !isalnum(c) && !ispunct(c) && c != '\t') {
            return NuStrLen(buf);
        }
        len = NuStrLen(buf);
        buf[len] = c;
        buf[len + 1] = 0;
    }
    return -1;
}

static __inline char *NuConfigSkipBlanks(char *s) {
    while (*s != 0 && (*s == ' ' || *s == '\t')) {
        s++;
    }
    return s;
}

static __inline char *NuConfigSkipWord(char *s) {
    while (*s != 0 && *s != ' ' && *s != '\t') {
        s++;
    }
    return s;
}

/* The key named in the line's second word, stored for control `ctrl` (as the default if
 * defaults is 1); -1 if the name isn't a key. */
// FUNCTION: BIONICLE 0x528230
static int NuConfigParseKey(int ctrl, char *line, int defaults) {
    char tok[256];
    char *p;
    int i;
    int ret;

    ret = -1;
    line = NuConfigSkipBlanks(line);
    line = NuConfigSkipWord(line);
    line = NuConfigSkipBlanks(line);
    NuStrCpy(tok, line);
    p = tok;
    while (*p != 0 && *p != ' ' && *p != '\t') {
        p++;
    }
    *p = 0;
    for (i = 0; i < 0x139; i++) {
        if (NuStrLen(NuConfigKeyNames[i]) > 0 && NuStrICmp(tok, NuConfigKeyNames[i]) == 0) {
            if (defaults != 1) {
                PcInputMap[NuConfigDevice][ctrl] = i;
            } else {
                PcInputDefaults[NuConfigDevice][ctrl] = i;
            }
            ret = i;
            break;
        }
    }
    return ret;
}

/* Restores the default bindings. */
// FUNCTION: BIONICLE 0x528370
void ConfigRestoreDefaults(void) {
    NuMemMove(PcInputMap, PcInputDefaults, 0x180);
}

/* The index of the first character of s that is in set, or -1. */
// FUNCTION: BIONICLE 0x528390
int NuConfigFindChar(char *s, char *set) {
    char one[2];
    int len;
    int i;

    one[1] = 0;
    len = NuStrLen(s);
    for (i = 0; i < len; i++) {
        one[0] = s[i];
        if (NuStrStr(set, one) != 0) {
            return i;
        }
    }
    return -1;
}

/* Reads setting `idx`'s number from the line into the table. */
// FUNCTION: BIONICLE 0x5283f0
static void NuConfigParseSetting(char *line, int *table, int idx) {
    char buf[256];
    int pos;
    int val;

    if (table != 0) {
        pos = NuConfigFindChar(line,
                               // STRING: BIONICLE 0x5df448
                               "-0123456789");
        if (pos >= 0) {
            NuStrCpy(buf, line);
            sscanf(buf + pos, "%d", &val);
            if (idx == 3) {
                menu_6c978c = (val >> 16) & 0x7fff;
                val &= 0xffff;
            }
            table[idx] = val;
        }
    }
}

// FUNCTION: BIONICLE 0x528480
int NuConfigParseSettingLine(char *line, int *table) {
    int i;

    NuStrUpr(line, line);
    for (i = 0; i < 0x18; i++) {
        if (NuStrStr(line, NuConfigSettingNames[i]) != 0) {
            NuConfigParseSetting(line, table, i);
        }
    }
    return 0;
}

/* One line of the bindings: which device, then which controls it names (bit 0 if a key
 * from the first set is named, bit 1 for the second). */
// FUNCTION: BIONICLE 0x5284d0
static unsigned int NuConfigParseLine(char *line, int defaults) {
    unsigned int r;
    int i;
    int key;

    r = 0;
    NuStrUpr(line, line);
    if (NuStrStr(line, NuConfigDeviceNames[0]) != 0) {
        NuConfigDevice = 0;
    } else if (NuStrStr(line, NuConfigDeviceNames[1]) != 0) {
        NuConfigDevice = 1;
    } else if (NuStrStr(line, NuConfigDeviceNames[2]) != 0) {
        NuConfigDevice = 2;
    } else if (NuStrStr(line, NuConfigDeviceNames[3]) != 0) {
        NuConfigDevice = 3;
    } else if (NuStrStr(line, NuConfigDeviceNames[4]) != 0) {
        NuConfigDevice = 4;
    } else if (NuStrStr(line, NuConfigDeviceNames[5]) != 0) {
        NuConfigDevice = 5;
    }
    for (i = 0; i < 0x18; i++) {
        if (NuStrStr(line, NuConfigControlNames[i]) != 0) {
            key = NuConfigParseKey(i, line, defaults);
            if (key > 0x117) {
                r |= 2;
            } else if (key > 0xf6) {
                r |= 1;
            }
        }
    }
    return r;
}

/* Reads the settings from the game folder's nuconfig.txt. */
// FUNCTION: BIONICLE 0x5285f0
int ConfigReadGameTable(int *table) {
    char buf[256];
    FILE *fp;
    int r;

    buf[0] = 0;
    fp = PCBuildUserFilePath("nuconfig.txt", "", 0, "rb");
    if (fp == NULL) {
        return -1;
    }
    r = NuConfigReadToken(buf, fp);
    while (r != -1) {
        if (r != 0) {
            NuConfigParseSettingLine(buf, table);
        }
        r = NuConfigReadToken(buf, fp);
    }
    fclose(fp);
    if (table != NULL) {
        NuConfigSettings = *(NUCONFIGSETTINGS *)table;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x5286c0
int ConfigReadUserTable(char *file, int *table) {
    char buf[256];
    FILE *fp;
    int r;

    fp = PCBuildUserFilePath(file, "", 1, "rb");
    if (fp == NULL) {
        return -1;
    }
    r = NuConfigReadToken(buf, fp);
    while (r != -1) {
        if (r != 0) {
            NuConfigParseSettingLine(buf, table);
        }
        r = NuConfigReadToken(buf, fp);
    }
    fclose(fp);
    if (table != NULL) {
        NuConfigSettings = *(NUCONFIGSETTINGS *)table;
    }
    return 0;
}

// FUNCTION: BIONICLE 0x528780
int ConfigReadUserSettings(char *file) {
    char buf[256];
    FILE *fp;
    int r;

    fp = PCBuildUserFilePath(file, "", 1, "rb");
    if (fp == NULL) {
        return -1;
    }
    r = NuConfigReadToken(buf, fp);
    while (r != -1) {
        if (r != 0) {
            NuConfigParseLine(buf, 0);
        }
        r = NuConfigReadToken(buf, fp);
    }
    fclose(fp);
    return 1;
}

// FUNCTION: BIONICLE 0x528830
int ConfigReadGameSettings(void) {
    char buf[256];
    FILE *fp;
    int r;

    fp = PCBuildUserFilePath("nuconfig.txt", "", 0, "rb");
    if (fp == NULL) {
        return -1;
    }
    r = NuConfigReadToken(buf, fp);
    while (r != -1) {
        if (r != 0) {
            NuConfigParseLine(buf, 1);
        }
        r = NuConfigReadToken(buf, fp);
    }
    fclose(fp);
    return 1;
}

/* Writes the bindings and settings to a file in the user folder. */
// FUNCTION: BIONICLE 0x5288e0
int NuConfigWrite(char *file, int *table) {
    FILE *fp;
    int dev;
    int i;
    int j;
    char num[12];
    char *s;
    fp = PCBuildUserFilePath(BH_REPLAY_WRITE_PATH(file), "", BH_REPLAY_WRITE_FLAGS(1), "wb");
    for (dev = 0; dev < 6; dev++) {
        fwrite(NuConfigNewline, 2, 1, fp);
        fwrite(NuConfigNewline, 2, 1, fp);
        if (dev == 0) {
            fwrite(NuConfigDeviceNames[0], strlen(NuConfigDeviceNames[0]), 1, fp);
        } else if (dev == 1) {
            fwrite(NuConfigDeviceNames[1], strlen(NuConfigDeviceNames[1]), 1, fp);
        } else if (dev == 2) {
            fwrite(NuConfigDeviceNames[2], strlen(NuConfigDeviceNames[2]), 1, fp);
        } else if (dev == 3) {
            fwrite(NuConfigDeviceNames[3], strlen(NuConfigDeviceNames[3]), 1, fp);
        } else if (dev == 4) {
            fwrite(NuConfigDeviceNames[4], strlen(NuConfigDeviceNames[4]), 1, fp);
        } else {
            fwrite(NuConfigDeviceNames[5], strlen(NuConfigDeviceNames[5]), 1, fp);
        }
        fwrite(NuConfigNewline, 2, 1, fp);
        fwrite(NuConfigNewline, 2, 1, fp);
        for (i = 0; i < 24; i++) {
            fwrite(NuConfigControlNames[i], strlen(NuConfigControlNames[i]), 1, fp);
            // STRING: BIONICLE 0x5df468
            fwrite("\t\t", 2, 1, fp);
            if (PcInputMap[dev][i] == -1) {
                fwrite(NuConfigUnboundName, strlen(NuConfigUnboundName), 1, fp);
            } else {
                fwrite(NuConfigKeyNames[PcInputMap[dev][i]], strlen(NuConfigKeyNames[PcInputMap[dev][i]]), 1, fp);
            }
            fwrite(NuConfigNewline, 2, 1, fp);
        }
    }
    fwrite(NuConfigNewline, 2, 1, fp);
    fwrite(NuConfigNewline, 2, 1, fp);
    table[3] |= menu_6c978c << 16;
    for (j = 0; j < 24; j++) {
        s = NuConfigSettingNames[j];
        fwrite(s, strlen(s), 1, fp);
        fwrite("\t\t", 2, 1, fp);
        sprintf(num, "%d", table[j]);
        fwrite(num, strlen(num), 1, fp);
        fwrite(NuConfigNewline, 2, 1, fp);
    }
    fclose(fp);
    return 1;
}

/* Writes nuconfig.txt from the current settings. */
// FUNCTION: BIONICLE 0x528bc0
static void NuConfigWriteFile(void) {
    char olddir[512];

    NuFileGetCurrentDirectory(olddir);
    NuFileSetCurrentDirectory("");
    NuEmptyFolded();
    NuConfigWrite("nuconfig.txt", PCGetConfigTable());
    NuFileSetCurrentDirectory(olddir);
}

// FUNCTION: BIONICLE 0x528c20
void PCWriteNuConfig(void) {
    NuConfigWriteFile();
}
