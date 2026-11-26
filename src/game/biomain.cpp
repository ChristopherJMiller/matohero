#include "main.h"

/* game/biomain.cpp (PS2: Bionicle.ps2/ps2/biomain.cpp; the PC's main, 0x401ee0): with no
 * command line it runs with a default one. */



// GLOBAL: BIONICLE 0x5f90d8
char *DefaultArgv[16] = {
    // STRING: BIONICLE 0x5c73cc
    "bionicle.exe",
    // STRING: BIONICLE 0x5c73c0
    "_noconsole",
    // STRING: BIONICLE 0x5c73b4
    "newstatus",
    // STRING: BIONICLE 0x5c73ac
    "path",
    // STRING: BIONICLE 0x5c73a8
    ".\\",
    // STRING: BIONICLE 0x5c73a0
    "Hints",
    // STRING: BIONICLE 0x5c739c
    "DFS",
    // STRING: BIONICLE 0x5c738c
    "bionicle.dat",
    // STRING: BIONICLE 0x5c7384
    "mouse",
    // STRING: BIONICLE 0x5c737c
    "music",
    // STRING: BIONICLE 0x5c7378
    "fmv",
    // STRING: BIONICLE 0x5c736c
    "attractfmv",
    // STRING: BIONICLE 0x5c7364
    "cfgc",
    // STRING: BIONICLE 0x5c7358
    "noambsfx",
    // STRING: BIONICLE 0x5c734c
    "stream_ext",
    // STRING: BIONICLE 0x5c7344
    ".wgt",
};

// FUNCTION: BIONICLE 0x401ee0
int main(int argc, char **argv) {
    if (argc <= 1) {
        argv = DefaultArgv;
        argc = 16;
    }
    return NuMain(argc, argv);
}
