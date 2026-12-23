/* The event pump on SDL3 (docs/linux.md 3.1): pcapi.cpp's PCProcessMessages and what its
 * WindowProc does with each message, for Linux. Called by NuFrameEnd every frame, and in a loop
 * (with Sleep(1)) while the game hasn't the focus.
 *
 * - focus gained or lost: pc_app_active, as WM_ACTIVATE; on gaining it the cursor is set as
 *   WM_ACTIVATE's PC_SET_CURSOR does. BH_KEEP_ACTIVE=1 ignores losing it (tests: Xvfb has no
 *   window manager to give the focus back);
 * - close or quit: as WM_CLOSE, which shuts the game down and exits;
 * - gamepads and joysticks arriving or leaving: as WM_DEVICECHANGE, a rescan of the input devices
 *   (nu_keyboard_owner.ScheduleRescan(2.0f, 3));
 * - keys, mouse motion, buttons and the wheel: to the DirectInput devices (port/shim/dinput.c), which the
 *   game polls.
 *
 * It returns 1, as PCProcessMessages does until WM_QUIT, which only follows the window's
 * destruction (and WM_CLOSE has exited by then). */
#include <SDL3/SDL.h>

#include <stdlib.h>

#include "port.h"
#include "../shim/shim.h"

static void set_cursor(void) {
    if (pc_cursor_mode == 1) {
        SDL_ShowCursor();
        d3dShowCursor(TRUE);
    } else {
        SDL_HideCursor();
        d3dShowCursor(FALSE);
    }
}

int PCProcessMessages(void) {
    static int keep_active = -1;
    SDL_Event e;

    if (keep_active < 0) {
        keep_active = bh_env_flag("BH_KEEP_ACTIVE");
    }
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            pc_app_active = 1;
            if (!PCDeviceIsAbsent()) {
                set_cursor();
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (!keep_active) {
                pc_app_active = 0;
            }
            break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_QUIT:
            bh_port_log("PCProcessMessages: %s: shutting down", e.type == SDL_EVENT_QUIT ? "quit" : "window closed");
            PcWindowQuit = 1;
            PcShutdown();
            exit(0);
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (!e.key.repeat) {
                bh_dinput_key(e.key.scancode, e.type == SDL_EVENT_KEY_DOWN);
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            bh_dinput_mouse_motion(e.motion.xrel, e.motion.yrel);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            bh_dinput_mouse_button(e.button.button, e.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            bh_dinput_mouse_wheel(e.wheel.y);
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
        case SDL_EVENT_JOYSTICK_ADDED:
        case SDL_EVENT_JOYSTICK_REMOVED:
            bh_game_schedule_input_rescan();
            break;
        default:
            break;
        }
    }
    return 1;
}
