/* XInput 1.1 for the Linux build (docs/linux.md 1.4, 3.1; L5): the game's two imports on SDL's gamepads
 * (port/sdl/pads.c: users 0-3 are the first four, in the order they arrived). The game polls XInputGetState for
 * ports 0-3 every frame (PC_INPUT_RUNTIME::SampleDevice) and asks XInputGetCapabilities when it scans
 * (NuKeyboardOwner::RescanDevices) and the first time a pad reads. */
#include <windows.h>

#include <string.h>

#include "shim.h"

#define ERROR_DEVICE_NOT_CONNECTED 1167L
#define XINPUT_DEVTYPE_GAMEPAD 1
#define XINPUT_DEVSUBTYPE_GAMEPAD 1

/* XINPUT_STATE and XINPUT_CAPABILITIES (pcapi.h's PC_XINPUT_STATE, _CAPABILITIES: 0x10 and 0x14 bytes). */
typedef struct {
    DWORD packet_number;
    bh_xinput_gamepad gamepad;
} bh_xinput_state;

typedef struct {
    BYTE type, subtype;
    WORD flags;
    bh_xinput_gamepad gamepad;
    WORD motor_left, motor_right;
} bh_xinput_capabilities;

typedef char bh_xinput_state_size[sizeof(bh_xinput_state) == 0x10 ? 1 : -1];
typedef char bh_xinput_caps_size[sizeof(bh_xinput_capabilities) == 0x14 ? 1 : -1];

/* The packet number changes when the state does, as XInput's. */
DWORD WINAPI XInputGetState(DWORD user, void *out) {
    static bh_xinput_gamepad last[4];
    static DWORD packets[4];
    bh_xinput_state *state = out;
    bh_xinput_gamepad g;

    if (user >= 4 || !bh_pads_xinput_state((int)user, &g)) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    if (memcmp(&g, &last[user], sizeof(g)) != 0) {
        last[user] = g;
        packets[user]++;
    }
    state->packet_number = packets[user];
    state->gamepad = g;
    return ERROR_SUCCESS;
}

/* A gamepad with all of an Xbox 360 pad's controls (the values XInput reports for one). */
DWORD WINAPI XInputGetCapabilities(DWORD user, DWORD flags, void *out) {
    bh_xinput_capabilities *caps = out;
    bh_xinput_gamepad g;

    if (user >= 4 || !bh_pads_xinput_state((int)user, &g)) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    memset(caps, 0, sizeof(*caps));
    caps->type = XINPUT_DEVTYPE_GAMEPAD;
    caps->subtype = XINPUT_DEVSUBTYPE_GAMEPAD;
    caps->gamepad.buttons = 0xf3ff;
    caps->gamepad.left_trigger = caps->gamepad.right_trigger = 0xff;
    caps->gamepad.thumb_lx = caps->gamepad.thumb_ly = caps->gamepad.thumb_rx = caps->gamepad.thumb_ry = (short)0xffc0;
    caps->motor_left = caps->motor_right = 0xffff;
    BH_STUB("(%lu, %#lx) = ERROR_SUCCESS (an SDL gamepad)", user, flags);
    return ERROR_SUCCESS;
}
