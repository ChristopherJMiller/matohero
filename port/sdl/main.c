/* The Linux build's entry point (docs/linux.md 3.1): pcapi.cpp's WinMain for Linux. The C
 * runtime's call of main comes here (-Wl,--wrap=main, cmake/linux.cmake), and __real_main is the
 * game's own main (biomain.cpp).
 *
 * What WinMain does, in its order: the instance and show command, the CPU probe, the language set
 * to 1 before the command line is read, the command line (made from argv as Windows passes it), the
 * Game Explorer check (Vista only: always granted here), the game's main, PcShutdown. What it does
 * only for Windows is left out: the accessibility hotkeys and the screen saver and power settings
 * (SystemParametersInfoA; SDL keeps the screen saver off while it has a window), COM, and the
 * process and thread priorities. Before it, SDL's video, events and game controllers, and DXVK's window system
 * (DXVK_WSI_DRIVER=SDL3 unless the environment says otherwise). */
#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "../shim/shim.h"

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
    bh_port_log("main(\"%s\"), game folder BH_GAME_DIR=%s", command_line,
                getenv("BH_GAME_DIR") != NULL ? getenv("BH_GAME_DIR") : "(unset: the current directory)");
    setenv("DXVK_WSI_DRIVER", "SDL3", 0);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD)) {
        bh_port_log("SDL_Init: %s", SDL_GetError());
        return 1;
    }
    bh_port_log("SDL %d.%d.%d, video driver %s", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION,
                SDL_GetCurrentVideoDriver());

    pc_hinstance = GetModuleHandleA(NULL);
    pc_show_command = SW_SHOWNORMAL;
    CpuDetectFeatures();
    NuLanguageSet(1);
    ParsePlatformArguments(command_line);
    if (!PcCheckGamePermissions(1)) {
        PcShutdown();
        return 0;
    }
    __real_main(PcArgc, PcArgv);
    PcShutdown();
    return 0;
}
