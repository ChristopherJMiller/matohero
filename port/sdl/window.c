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

/* DirectInput's exclusive mouse (port/shim/dinput.c): SDL's relative mode, which hides the cursor and
 * reports motion past the window's edges (on X11 from XInput2's raw motion: build/deps' SDL has it since L5,
 * and it works under Xvfb, xdotool's relative moves included). Where SDL can't (an SDL or X server without
 * XInput2: SDL_SetWindowRelativeMouseMode fails), the port measures the motion itself (bh_sdl_mouse_poll):
 * the pointer's position once a frame, and the pointer put back in the window's middle when it nears an
 * edge (L4's way). Only once the window exists, and only on a change. */
static int mouse_poll = 0;
static float mouse_last_x, mouse_last_y;

static void mouse_recentre(SDL_Window *window) {
    int wx, wy, w, h;

    SDL_GetWindowPosition(window, &wx, &wy);
    SDL_GetWindowSize(window, &w, &h);
    SDL_WarpMouseInWindow(window, (float)(w / 2), (float)(h / 2));
    mouse_last_x = (float)(wx + w / 2);
    mouse_last_y = (float)(wy + h / 2);
}

void bh_sdl_mouse_exclusive(int on) {
    static int current = -1;
    SDL_Window *window = (SDL_Window *)pc_hwnd;

    if (window == NULL || on == current) {
        return;
    }
    current = on;
    mouse_poll = 0;
    if (SDL_SetWindowRelativeMouseMode(window, on != 0)) {
        bh_port_log("mouse %s", on ? "exclusive (SDL's relative mode)" : "shared");
        return;
    }
    if (on) {
        SDL_HideCursor();
        mouse_recentre(window);
        mouse_poll = 1;
        bh_port_log("mouse exclusive (SDL's relative mode: %s; the pointer is followed instead)", SDL_GetError());
    } else {
        SDL_ShowCursor();
        bh_port_log("mouse shared");
    }
}

/* Once a frame, after the events (port/sdl/events.c): in poll mode, the pointer's motion since the last
 * frame from its position on the screen (XQueryPointer: exact, whatever the events queued), and back to the
 * middle within a quarter of the window from an edge. Returns whether poll mode is on (the motion events
 * are then not counted). */
int bh_sdl_mouse_poll(int read) {
    SDL_Window *window = (SDL_Window *)pc_hwnd;
    float x, y;
    int wx, wy, w, h;

    if (!mouse_poll || window == NULL) {
        return 0;
    }
    if (!read) {
        return 1;
    }
    SDL_GetGlobalMouseState(&x, &y);
    bh_dinput_mouse_motion(x - mouse_last_x, y - mouse_last_y);
    mouse_last_x = x;
    mouse_last_y = y;
    SDL_GetWindowPosition(window, &wx, &wy);
    SDL_GetWindowSize(window, &w, &h);
    if (x < wx + w / 4 || x > wx + w - w / 4 || y < wy + h / 4 || y > wy + h - h / 4) {
        mouse_recentre(window);
    }
    return 1;
}
