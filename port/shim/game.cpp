/* What the SDL port files (port/sdl, compiled without the game's layout flags, docs/linux.md 4.3)
 * need of the game's C++ objects: plain C functions over pc_display and nu_keyboard_owner. Compiled
 * with the game's flags and headers (cmake/linux.cmake: bh_port_game). */
#include <windows.h>

#include "pcdisplay.h"
#include "pcapi.h"
#include "../replay/bh_replay.h"

extern NuKeyboardOwner nu_keyboard_owner;

extern "C" {

int bh_game_requested_windowed(void) {
    return pc_display.requested_windowed;
}

void bh_game_set_requested_windowed(int windowed) {
    pc_display.SetRequestedWindowed(windowed);
}

/* WindowProc's WM_DEVICECHANGE (DBT_DEVICEARRIVAL, DBT_DEVNODES_CHANGED), with its replay seam. */
void bh_game_schedule_input_rescan(void) {
    BH_REPLAY_DEVICE_CHANGE(nu_keyboard_owner.ScheduleRescan(2.0f, 3));
}

}
