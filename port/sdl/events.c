/* The event pump on SDL3 (docs/linux.md 3.1): pcapi.cpp's PCProcessMessages and what its
 * WindowProc does with each message, for Linux. Called by NuFrameEnd every frame, and in a loop
 * (with Sleep(1)) while the game hasn't the focus.
 *
 * - focus gained or lost: pc_app_active, as WM_ACTIVATE; on gaining it the cursor is set as
 *   WM_ACTIVATE's PC_SET_CURSOR does. BH_KEEP_ACTIVE=1 ignores losing it (tests: Xvfb has no
 *   window manager to give the focus back);
 * - close or quit: as WM_CLOSE, which shuts the game down and exits;
 * - gamepads and joysticks arriving or leaving: opened or closed (port/sdl/pads.c), then as
 *   WM_DEVICECHANGE, a rescan of the input devices (nu_keyboard_owner.ScheduleRescan(2.0f, 3));
 * - keys, mouse motion, buttons and the wheel: to the DirectInput devices (port/shim/dinput.c), which the
 *   game polls; the exclusive mouse's motion, where SDL's relative mode is missing (no XInput2), from the
 *   pointer's position after the events (port/sdl/window.c);
 * - before the events, the virtual pads' test commands (BH_PAD_FIFO, pads.c).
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

/* BH_FPS_LOG=N: every N seconds, how many times the pump ran per second (NuFrameEnd pumps once a frame, the
 * loading screens and the focus wait too), for checks on the frame rate (playgame --linux sets 30). Also each
 * pump that comes a second or more after the one before, "long frame: MS ms at S s" (S: since the first pump):
 * a level's first frame on a cold shader cache can take seconds (docs/linux.md 1.26), as can a load.
 * BH_FPS_LOG_LONG_MS sets that threshold (default 1000; docs/linux.md 1.28 used 100). */
static void fps_log(void) {
    static int every = -1;
    static Uint64 since, calls, first, last, threshold = 1000;
    Uint64 now;

    if (every < 0) {
        const char *v = getenv("BH_FPS_LOG");
        const char *t = getenv("BH_FPS_LOG_LONG_MS");
        every = v ? atoi(v) : 0;
        if (t != NULL && atoi(t) > 0) {
            threshold = (Uint64)atoi(t);
        }
        since = SDL_GetTicks();
    }
    if (every <= 0) {
        return;
    }
    calls++;
    now = SDL_GetTicks();
    if (first == 0) {
        first = now != 0 ? now : 1;
    } else if (now - last >= threshold) {
        bh_port_log("long frame: %llu ms at %.1f s", (unsigned long long)(now - last), (now - first) / 1000.0);
    }
    last = now;
    if (now - since >= (Uint64)every * 1000) {
        bh_port_log("frames: %.1f/s over %.0f s", calls * 1000.0 / (double)(now - since), (now - since) / 1000.0);
        since = now;
        calls = 0;
    }
}

int PCProcessMessages(void) {
    static int keep_active = -1;
    SDL_Event e;

    if (keep_active < 0) {
        keep_active = bh_env_flag("BH_KEEP_ACTIVE");
    }
    fps_log();
    bh_pads_test_poll();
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
            if (!bh_sdl_mouse_poll(0)) { /* the exclusive mouse without SDL's relative mode: below */
                bh_dinput_mouse_motion(e.motion.xrel, e.motion.yrel);
            }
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
            bh_pads_event(&e);
            bh_game_schedule_input_rescan();
            break;
        default:
            break;
        }
    }
    bh_sdl_mouse_poll(1);
    return 1;
}
