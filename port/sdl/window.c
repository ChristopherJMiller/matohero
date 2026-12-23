/* The game window on SDL3 (docs/linux.md 3.1): pcapi.cpp's CreateGameWindow for Linux. The window
 * is an SDL window made for Vulkan, and its SDL_Window * is pc_hwnd: DXVK native's SDL3 window
 * system takes it as the HWND (include/native/wsi/native_sdl3.h). As on Windows it is the title's
 * size (PcWindowWidth by PcWindowHeight), a popup for full screen and a framed window otherwise,
 * shown with the game's show command. Not kept from the original: the window class, the icon and
 * the single-instance mutex (two copies on Linux each have their own user folder and window).
 *
 * BH_WINDOWED=1 asks for a window whatever the configuration says (tests under Xvfb, which can't
 * change modes: docs/linux.md 5.1). */
#include <SDL3/SDL.h>

#include <stdlib.h>

#include "port.h"
#include "../shim/shim.h"

int bh_env_flag(const char *name) {
    const char *v = getenv(name);

    return v != NULL && *v != '\0' && strcmp(v, "0") != 0;
}

int CreateGameWindow(HINSTANCE instance, int show) {
    SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN;
    SDL_Window *window;

    if (bh_env_flag("BH_WINDOWED")) {
        bh_game_set_requested_windowed(1);
    }
    if (!bh_game_requested_windowed()) {
        flags |= SDL_WINDOW_BORDERLESS;
    }
    window = SDL_CreateWindow(PcWindowTitle, PcWindowWidth, PcWindowHeight, flags);
    if (window == NULL) {
        bh_port_log("SDL_CreateWindow(\"%s\", %dx%d): %s", PcWindowTitle, PcWindowWidth, PcWindowHeight,
                    SDL_GetError());
        MessageBoxA(NULL, "Window Creation Failed!", "Error!", MB_ICONEXCLAMATION | MB_OK);
        return 0;
    }
    bh_port_log("CreateGameWindow: SDL window %p, \"%s\", %dx%d, %s (video driver %s)", (void *)window, PcWindowTitle,
                PcWindowWidth, PcWindowHeight, bh_game_requested_windowed() ? "windowed" : "full screen",
                SDL_GetCurrentVideoDriver());
    PcInstanceWindow = (HWND)window;
    if (show != SW_HIDE) {
        SDL_ShowWindow(window);
    }
    SDL_SyncWindow(window);
    pc_hwnd = (HWND)window;
    return 1;
}
