/* The Linux build's entry point (docs/linux.md 3.1): what Windows does before the game's WinMain.
 * The C runtime's call of main comes here (-Wl,--wrap=main, cmake/linux.cmake); this calls
 * WinMain (nuwin32/pcapi.cpp) as Windows would, with the command line made from argv, and WinMain
 * calls the game's main (biomain.cpp) as on Windows. Stage L0: WinMain runs unchanged on the
 * logging stubs (port/shim); L1 replaces the Windows-only parts of it here. */
#include <windows.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../shim/shim.h"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show);

int __wrap_main(int argc, char **argv) {
    static char command_line[4096];
    size_t n = 0;
    int i;

    /* As Windows passes it: the arguments after the program's name, quoted where they have spaces. */
    for (i = 1; i < argc; i++) {
        int quote = strchr(argv[i], ' ') != NULL;

        n += (size_t)snprintf(command_line + n, sizeof(command_line) - n, "%s%s%s%s", i > 1 ? " " : "",
                              quote ? "\"" : "", argv[i], quote ? "\"" : "");
        if (n >= sizeof(command_line)) {
            fprintf(stderr, "bh-port: command line too long\n");
            return 1;
        }
    }
    bh_stub_log_init();
    bh_port_log("WinMain(\"%s\"), game folder BH_GAME_DIR=%s", command_line,
                getenv("BH_GAME_DIR") != NULL ? getenv("BH_GAME_DIR") : "(unset: the current directory)");
    return WinMain(GetModuleHandleA(NULL), NULL, command_line, SW_SHOWNORMAL);
}
