/* Game controllers on SDL3 (docs/linux.md 2.3, 3.1; L5): SDL's joysticks as the pads the game finds through
 * DirectInput's EnumDevices, WMI's IsXInputDevice and XInput (pcapi.cpp's InputEnumDevices, RescanDevices and
 * SampleDevice, which run unchanged).
 *
 * - A joystick SDL knows as a gamepad (its mapping database, or a virtual pad of the gamepad type) is an XInput
 *   pad: SDL's gamepad layout is XInput's (south = A, ...). The first four, in the order they arrived, are
 *   XInput users 0-3, kept compact (a pad leaving moves the later ones down) because the game gives the n-th
 *   XInput device DirectInput lists the port n and reads XInputGetState(n) there; the rescan that follows each
 *   arrival or removal (events.c, as WM_DEVICECHANGE) binds them again. They show the Xbox 360 pad's identity
 *   (VID 045E, PID 028E: DirectInput's product GUID and the WMI device ID), so the game's own configuration for
 *   that pad (PcStaticInputConfigs, "XBOX 360 For Windows (Controller)") binds them, as it would on Windows; the
 *   name is SDL's.
 * - Any other joystick is a DirectInput joystick (DIJOYSTATE2: SDL's axes 0-7 in lX..rglSlider[1], -32768..32767
 *   scaled to the range DIPROP_RANGE set, up to 128 buttons, hats as POVs), with its own VID and PID.
 * - Hot plug: SDL's joystick events (events.c) open and close them here, then schedule the game's rescan.
 *
 * Tests without hardware (BH_PAD_FIFO=PATH): commands from a FIFO (or a file), read once a frame, drive SDL's
 * virtual joysticks, which SDL then reports like any other (tools/playgame --linux pad):
 *   attach [NAME]                             a virtual gamepad (an XInput pad)
 *   attachjoy VID PID AXES BUTTONS HATS [NAME] a virtual joystick that isn't a gamepad (a DirectInput joystick)
 *   detach N                                  the N-th virtual device attached (0 first), still attached
 *   button N NAME|INDEX 0|1                   a gamepad button (a, b, x, y, back, guide, start, leftstick,
 *                                             rightstick, leftshoulder, rightshoulder, up, down, left, right) or a
 *                                             joystick's button by index
 *   axis N NAME|INDEX VALUE                   leftx, lefty, rightx, righty, lefttrigger, righttrigger, or an index;
 *                                             -32768..32767 (SDL's: y down, triggers 0..32767)
 *   hat N INDEX MASK                          SDL's hat bits (1 up, 2 right, 4 down, 8 left)
 * BH_PAD_LOG=1 logs each XInput and joystick state that changes. */
#include <SDL3/SDL.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "port.h"
#include "../shim/shim.h"

#define MAX_PADS 16

typedef struct {
    SDL_JoystickID id;
    SDL_Gamepad *gamepad;   /* an XInput pad */
    SDL_Joystick *joystick; /* the gamepad's joystick, or a DirectInput joystick */
    char name[128];
    Uint16 vendor, product;
    Uint64 arrived;         /* arrival order */
} bh_pad;

static bh_pad pads[MAX_PADS];
static int pad_count;
static Uint64 arrivals;

static int pad_log(void) {
    static int on = -1;

    if (on < 0) {
        on = bh_env_flag("BH_PAD_LOG");
    }
    return on;
}

static bh_pad *find(SDL_JoystickID id) {
    int i;

    for (i = 0; i < pad_count; i++) {
        if (pads[i].id == id) {
            return &pads[i];
        }
    }
    return NULL;
}

static void add(SDL_JoystickID id) {
    bh_pad *p;
    const char *name;

    if (find(id) != NULL || pad_count == MAX_PADS) {
        return;
    }
    p = &pads[pad_count];
    memset(p, 0, sizeof(*p));
    p->id = id;
    if (SDL_IsGamepad(id)) {
        p->gamepad = SDL_OpenGamepad(id);
        p->joystick = p->gamepad != NULL ? SDL_GetGamepadJoystick(p->gamepad) : NULL;
    } else {
        p->joystick = SDL_OpenJoystick(id);
    }
    if (p->joystick == NULL) {
        bh_port_log("pads: joystick %u: %s", (unsigned)id, SDL_GetError());
        return;
    }
    name = p->gamepad != NULL ? SDL_GetGamepadName(p->gamepad) : SDL_GetJoystickName(p->joystick);
    snprintf(p->name, sizeof(p->name), "%s", name != NULL ? name : "Joystick");
    p->vendor = SDL_GetJoystickVendor(p->joystick);
    p->product = SDL_GetJoystickProduct(p->joystick);
    p->arrived = ++arrivals;
    pad_count++;
    bh_port_log("pads: %s %u arrived, \"%s\" (%04x:%04x), %d axes, %d buttons, %d hats", p->gamepad ? "gamepad" : "joystick",
                (unsigned)id, p->name, p->vendor, p->product, SDL_GetNumJoystickAxes(p->joystick),
                SDL_GetNumJoystickButtons(p->joystick), SDL_GetNumJoystickHats(p->joystick));
}

static void drop(int i) {
    bh_port_log("pads: %s %u left, \"%s\"", pads[i].gamepad ? "gamepad" : "joystick", (unsigned)pads[i].id, pads[i].name);
    if (pads[i].gamepad != NULL) {
        SDL_CloseGamepad(pads[i].gamepad);
    } else {
        SDL_CloseJoystick(pads[i].joystick);
    }
    memmove(&pads[i], &pads[i + 1], (size_t)(pad_count - i - 1) * sizeof(pads[0]));
    pad_count--;
}

/* SDL's joysticks now: the new ones opened, those gone closed (in arrival order, so the XInput users stay in
 * the order the pads came). */
void bh_pads_sync(void) {
    static int init = 0;
    SDL_JoystickID *ids;
    int n, i, j;

    if (!init) {
        init = 1;
        if (!SDL_WasInit(SDL_INIT_GAMEPAD) && !SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            bh_port_log("pads: SDL_InitSubSystem(GAMEPAD): %s", SDL_GetError());
        }
    }
    ids = SDL_GetJoysticks(&n);
    if (ids == NULL) {
        return;
    }
    for (i = pad_count - 1; i >= 0; i--) {
        for (j = 0; j < n && ids[j] != pads[i].id; j++) {
        }
        if (j == n || !SDL_JoystickConnected(pads[i].joystick)) {
            drop(i);
        }
    }
    for (j = 0; j < n; j++) {
        add(ids[j]);
    }
    SDL_free(ids);
}

/* A joystick event from the pump (events.c). A joystick that becomes a gamepad (a mapping added) is opened
 * again as one. */
void bh_pads_event(const SDL_Event *e) {
    bh_pad *p;

    switch (e->type) {
    case SDL_EVENT_JOYSTICK_ADDED:
        add(e->jdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        p = find(e->gdevice.which);
        if (p != NULL && p->gamepad == NULL) {
            drop((int)(p - pads));
        }
        add(e->gdevice.which);
        break;
    case SDL_EVENT_JOYSTICK_REMOVED:
        p = find(e->jdevice.which);
        if (p != NULL) {
            drop((int)(p - pads));
        }
        break;
    default:
        break;
    }
}

/* The pads in DirectInput's order: the XInput pads (users 0-3) first, then the other joysticks. Returns NULL
 * past the last. */
static bh_pad *nth(int index, int *xinput_user) {
    int i, n = 0, users = 0;

    for (i = 0; i < pad_count; i++) {
        if (pads[i].gamepad != NULL && users < 4) {
            if (n++ == index) {
                *xinput_user = users;
                return &pads[i];
            }
            users++;
        }
    }
    for (i = 0; i < pad_count; i++) {
        if (pads[i].gamepad == NULL) {
            if (n++ == index) {
                *xinput_user = -1;
                return &pads[i];
            }
        }
    }
    return NULL;
}

int bh_pads_get(int index, bh_pad_info *info) {
    int user;
    bh_pad *p = nth(index, &user);

    if (p == NULL) {
        return 0;
    }
    info->id = (unsigned)p->id;
    info->xinput_user = user;
    info->vendor = user >= 0 ? 0x045e : p->vendor;
    info->product = user >= 0 ? 0x028e : p->product;
    info->name = p->name;
    info->axes = SDL_GetNumJoystickAxes(p->joystick);
    info->buttons = SDL_GetNumJoystickButtons(p->joystick);
    info->hats = SDL_GetNumJoystickHats(p->joystick);
    return 1;
}

static bh_pad *xinput_pad(int user) {
    int i, users = 0;

    for (i = 0; i < pad_count; i++) {
        if (pads[i].gamepad != NULL) {
            if (users == user) {
                return &pads[i];
            }
            if (++users == 4) {
                break;
            }
        }
    }
    return NULL;
}

/* XINPUT_GAMEPAD from SDL's gamepad: the buttons as XInput's bits, the sticks with y up, the triggers 0..255. */
int bh_pads_xinput_state(int user, bh_xinput_gamepad *g) {
    static const struct {
        SDL_GamepadButton button;
        unsigned short bit;
    } map[] = {
        {SDL_GAMEPAD_BUTTON_DPAD_UP, 0x0001},       {SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0x0002},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0x0004},     {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0x0008},
        {SDL_GAMEPAD_BUTTON_START, 0x0010},         {SDL_GAMEPAD_BUTTON_BACK, 0x0020},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, 0x0040},    {SDL_GAMEPAD_BUTTON_RIGHT_STICK, 0x0080},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0x0100}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0x0200},
        {SDL_GAMEPAD_BUTTON_SOUTH, 0x1000},         {SDL_GAMEPAD_BUTTON_EAST, 0x2000},
        {SDL_GAMEPAD_BUTTON_WEST, 0x4000},          {SDL_GAMEPAD_BUTTON_NORTH, 0x8000},
    };
    bh_pad *p = xinput_pad(user);
    size_t i;
    int v;

    if (p == NULL || !SDL_GamepadConnected(p->gamepad)) {
        return 0;
    }
    memset(g, 0, sizeof(*g));
    for (i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        if (SDL_GetGamepadButton(p->gamepad, map[i].button)) {
            g->buttons |= map[i].bit;
        }
    }
    g->left_trigger = (unsigned char)(SDL_GetGamepadAxis(p->gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >> 7);
    g->right_trigger = (unsigned char)(SDL_GetGamepadAxis(p->gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >> 7);
    g->thumb_lx = SDL_GetGamepadAxis(p->gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    v = -(int)SDL_GetGamepadAxis(p->gamepad, SDL_GAMEPAD_AXIS_LEFTY);
    g->thumb_ly = (short)(v > 32767 ? 32767 : v);
    g->thumb_rx = SDL_GetGamepadAxis(p->gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
    v = -(int)SDL_GetGamepadAxis(p->gamepad, SDL_GAMEPAD_AXIS_RIGHTY);
    g->thumb_ry = (short)(v > 32767 ? 32767 : v);
    if (pad_log()) {
        static bh_xinput_gamepad last[4];

        if (memcmp(&last[user], g, sizeof(*g)) != 0) {
            last[user] = *g;
            bh_port_log("pads: XInput %d: buttons %04x, triggers %u %u, left %d %d, right %d %d", user, g->buttons,
                        g->left_trigger, g->right_trigger, g->thumb_lx, g->thumb_ly, g->thumb_rx, g->thumb_ry);
        }
    }
    return 1;
}

/* A DirectInput joystick's state: axes -32768..32767 (SDL's), buttons 0 or 1, hats as SDL's bits. A gamepad
 * reads as its joystick here (DirectInput lists the XInput pads too, as on Windows). */
int bh_pads_joystick_state(unsigned id, int axes[8], unsigned char buttons[128], unsigned char hats[4]) {
    bh_pad *p = find((SDL_JoystickID)id);
    int i, n;

    if (p == NULL || !SDL_JoystickConnected(p->joystick)) {
        return 0;
    }
    n = SDL_GetNumJoystickAxes(p->joystick);
    for (i = 0; i < 8; i++) {
        axes[i] = i < n ? SDL_GetJoystickAxis(p->joystick, i) : 0;
    }
    n = SDL_GetNumJoystickButtons(p->joystick);
    for (i = 0; i < 128; i++) {
        buttons[i] = i < n && SDL_GetJoystickButton(p->joystick, i);
    }
    n = SDL_GetNumJoystickHats(p->joystick);
    for (i = 0; i < 4; i++) {
        hats[i] = i < n ? SDL_GetJoystickHat(p->joystick, i) : 0;
    }
    return 1;
}

/* BH_PAD_FIFO: the virtual devices' commands (above). */
static SDL_JoystickID virtuals[16];
static int virtual_count;

static SDL_Joystick *virtual_device(int n) {
    return n >= 0 && n < virtual_count && virtuals[n] != 0 ? SDL_GetJoystickFromID(virtuals[n]) : NULL;
}

static int lookup(const char *s, const char *const *names, int count) {
    int i;

    for (i = 0; i < count; i++) {
        if (names[i] != NULL && strcasecmp(s, names[i]) == 0) {
            return i;
        }
    }
    return atoi(s);
}

static void command(char *line) {
    /* SDL_GamepadButton's and SDL_GamepadAxis's order: a virtual gamepad's buttons and axes. */
    static const char *const buttons[] = {"a", "b", "x", "y", "back", "guide", "start", "leftstick", "rightstick",
                                          "leftshoulder", "rightshoulder", "up", "down", "left", "right"};
    static const char *const axes[] = {"leftx", "lefty", "rightx", "righty", "lefttrigger", "righttrigger"};
    char *arg[8] = {0};
    int n = 0;
    char *save = NULL, *t;
    SDL_Joystick *j;

    for (t = strtok_r(line, " \t\r\n", &save); t != NULL && n < 8; t = strtok_r(NULL, " \t\r\n", &save)) {
        arg[n++] = t;
    }
    if (n == 0 || arg[0][0] == '#') {
        return;
    }
    if (strcmp(arg[0], "attach") == 0 || strcmp(arg[0], "attachjoy") == 0) {
        SDL_VirtualJoystickDesc d;
        int pad = arg[0][6] == '\0';
        SDL_JoystickID id;

        if (virtual_count == 16 || (!pad && n < 6)) {
            bh_port_log("pads: \"%s\": no room, or VID PID AXES BUTTONS HATS missing", arg[0]);
            return;
        }
        SDL_INIT_INTERFACE(&d);
        if (pad) {
            d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
            d.naxes = SDL_GAMEPAD_AXIS_COUNT;
            d.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
            d.name = n > 1 ? arg[1] : "Virtual pad";
        } else {
            d.type = SDL_JOYSTICK_TYPE_FLIGHT_STICK;
            d.vendor_id = (Uint16)strtol(arg[1], NULL, 16);
            d.product_id = (Uint16)strtol(arg[2], NULL, 16);
            d.naxes = (Uint16)atoi(arg[3]);
            d.nbuttons = (Uint16)atoi(arg[4]);
            d.nhats = (Uint16)atoi(arg[5]);
            d.name = n > 6 ? arg[6] : "Virtual joystick";
        }
        id = SDL_AttachVirtualJoystick(&d);
        bh_port_log("pads: virtual %s %d: %s", pad ? "gamepad" : "joystick", virtual_count,
                    id != 0 ? "attached" : SDL_GetError());
        virtuals[virtual_count++] = id;
        if (id != 0) {
            /* Opened here so its state can be set (the pads' own handle is another reference). */
            SDL_OpenJoystick(id);
        }
        return;
    }
    j = virtual_device(n > 1 ? atoi(arg[1]) : -1);
    if (j == NULL) {
        bh_port_log("pads: \"%s %s\": no such virtual device", arg[0], n > 1 ? arg[1] : "");
        return;
    }
    if (strcmp(arg[0], "detach") == 0) {
        SDL_JoystickID id = virtuals[atoi(arg[1])];

        SDL_CloseJoystick(j);
        virtuals[atoi(arg[1])] = 0;
        bh_port_log("pads: virtual %s detached: %s", arg[1], SDL_DetachVirtualJoystick(id) ? "ok" : SDL_GetError());
    } else if (strcmp(arg[0], "button") == 0 && n == 4) {
        SDL_SetJoystickVirtualButton(j, lookup(arg[2], buttons, 15), atoi(arg[3]) != 0);
    } else if (strcmp(arg[0], "axis") == 0 && n == 4) {
        SDL_SetJoystickVirtualAxis(j, lookup(arg[2], axes, 6), (Sint16)atoi(arg[3]));
    } else if (strcmp(arg[0], "hat") == 0 && n == 4) {
        SDL_SetJoystickVirtualHat(j, atoi(arg[2]), (Uint8)atoi(arg[3]));
    } else {
        bh_port_log("pads: unknown command \"%s\"", arg[0]);
    }
}

/* Once a frame, before the events (events.c). */
void bh_pads_test_poll(void) {
    static int fd = -2;
    static char buf[4096];
    static size_t have;
    const char *path;
    ssize_t r;
    char *nl;

    if (fd == -2) {
        path = getenv("BH_PAD_FIFO");
        fd = path != NULL && *path != '\0' ? open(path, O_RDONLY | O_NONBLOCK) : -1;
        if (path != NULL && *path != '\0') {
            bh_port_log("pads: test commands from %s%s%s", path, fd < 0 ? ": " : "", fd < 0 ? strerror(errno) : "");
        }
    }
    if (fd < 0) {
        return;
    }
    while ((r = read(fd, buf + have, sizeof(buf) - 1 - have)) > 0) {
        have += (size_t)r;
        buf[have] = '\0';
        while ((nl = strchr(buf, '\n')) != NULL) {
            *nl = '\0';
            command(buf);
            memmove(buf, nl + 1, have - (size_t)(nl + 1 - buf) + 1);
            have -= (size_t)(nl + 1 - buf);
        }
        if (have == sizeof(buf) - 1) {
            have = 0; /* a line too long: dropped */
        }
    }
}
