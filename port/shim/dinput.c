/* DirectInput 8 for the Linux build (docs/linux.md 1.4, 3.1): the system mouse and keyboard as devices
 * that accept the game's set-up (data format, co-operative level, axis properties) and report what SDL's
 * events said (GetDeviceState, the only way the game reads them; SDL_Scancode to DIK_*; L4: absolute axes and
 * the exclusive mouse). No joysticks
 * are enumerated yet (L4: SDL joysticks). NuKeyboardOwner::Setup (pcapi.cpp) uses DirectInput8Create's
 * object and the two devices without checking them.
 *
 * The objects are C structs whose first member points at a table of functions in the interfaces'
 * order (pcapi.h's NuDirectInput and NuKeyboardDevice): the Itanium C++ ABI's layout for a class of
 * virtual functions, with `this` as the first argument (cdecl: bh-linux.h defines __stdcall away). */
#include <windows.h>

#include <stdlib.h>
#include <string.h>

#include "shim.h"

#define DI_OK 0L
#define DI_NOEFFECT 1L
#define DIERR_DEVICENOTREG ((HRESULT)0x80040154L)
#define DIERR_UNSUPPORTED ((HRESULT)0x80004001L)
#define E_NOINTERFACE_ ((HRESULT)0x80004002L)
#define DIDC_ATTACHED 0x00000001
#define DI8DEVTYPE_MOUSE 0x12
#define DI8DEVTYPE_KEYBOARD 0x13

/* src/stubs (dinput8.lib's GUIDs, as the exe holds them). */
extern const GUID GUID_SysMouse;
extern const GUID GUID_SysKeyboard;

/* DIDEVCAPS. */
typedef struct {
    DWORD size, flags, dev_type, axes, buttons, povs;
    DWORD ff_sample_period, ff_min_time_resolution, firmware_revision, hardware_revision, ff_driver_version;
} bh_didevcaps;

typedef struct bh_didevice bh_didevice;
typedef HRESULT (*bh_fn)(void);

struct bh_didevice {
    const void *const *vtbl;
    int keyboard;
    LONG refs;
    int absolute;  /* DIPROP_AXISMODE: DIPROPAXISMODE_ABS (the game's choice) or _REL (DirectInput's default) */
    DWORD coop;    /* SetCooperativeLevel's flags */
    int acquired;
};

static HRESULT dev_query_interface(bh_didevice *self, const void *iid, void **out) {
    *out = NULL;
    return E_NOINTERFACE_;
}

static ULONG dev_add_ref(bh_didevice *self) {
    return (ULONG)++self->refs;
}

static ULONG dev_release(bh_didevice *self) {
    LONG refs = --self->refs;

    if (refs == 0) {
        free(self);
    }
    return (ULONG)refs;
}

static HRESULT dev_get_capabilities(bh_didevice *self, bh_didevcaps *caps) {
    DWORD size = caps->size;

    memset(caps, 0, size < sizeof(*caps) ? size : sizeof(*caps));
    caps->size = size;
    caps->flags = DIDC_ATTACHED;
    caps->dev_type = self->keyboard ? DI8DEVTYPE_KEYBOARD : DI8DEVTYPE_MOUSE;
    caps->axes = self->keyboard ? 0 : 3;
    caps->buttons = self->keyboard ? 128 : 3;
    return DI_OK;
}

static HRESULT dev_ok(bh_didevice *self) {
    return DI_OK;
}

static HRESULT dev_get_property(bh_didevice *self, const void *prop, void *header) {
    return DIERR_UNSUPPORTED;
}

#define DIPROP_AXISMODE_ ((const void *)2)
#define DISCL_EXCLUSIVE_ 0x1

/* DIPROPDWORD: a DIPROPHEADER (size, header size, object, how) and the value. Only the axis mode matters:
 * NuKeyboardOwner::Setup asks for absolute axes and computes the motion itself (UpdateMouse). */
static HRESULT dev_set_property(bh_didevice *self, const void *prop, const void *header) {
    if (prop == DIPROP_AXISMODE_ && !self->keyboard) {
        self->absolute = ((const DWORD *)header)[4] == 0; /* DIPROPAXISMODE_ABS */
    }
    return DI_OK;
}

/* SDL_Scancode (USB HID usage) to DirectInput's key codes (DIK_*, PC set-1 scan codes); 0 for none. */
static const unsigned char sdl_to_dik[232] = {
    [4] = 0x1e, [5] = 0x30, [6] = 0x2e, [7] = 0x20, [8] = 0x12, [9] = 0x21, [10] = 0x22, [11] = 0x23,
    [12] = 0x17, [13] = 0x24, [14] = 0x25, [15] = 0x26, [16] = 0x32, [17] = 0x31, [18] = 0x18, [19] = 0x19,
    [20] = 0x10, [21] = 0x13, [22] = 0x1f, [23] = 0x14, [24] = 0x16, [25] = 0x2f, [26] = 0x11, [27] = 0x2d,
    [28] = 0x15, [29] = 0x2c, [30] = 0x02, [31] = 0x03, [32] = 0x04, [33] = 0x05, [34] = 0x06, [35] = 0x07,
    [36] = 0x08, [37] = 0x09, [38] = 0x0a, [39] = 0x0b, [40] = 0x1c, [41] = 0x01, [42] = 0x0e, [43] = 0x0f,
    [44] = 0x39, [45] = 0x0c, [46] = 0x0d, [47] = 0x1a, [48] = 0x1b, [49] = 0x2b, [50] = 0x2b, [51] = 0x27,
    [52] = 0x28, [53] = 0x29, [54] = 0x33, [55] = 0x34, [56] = 0x35, [57] = 0x3a, [58] = 0x3b, [59] = 0x3c,
    [60] = 0x3d, [61] = 0x3e, [62] = 0x3f, [63] = 0x40, [64] = 0x41, [65] = 0x42, [66] = 0x43, [67] = 0x44,
    [68] = 0x57, [69] = 0x58, [70] = 0xb7, [71] = 0x46, [72] = 0xc5, [73] = 0xd2, [74] = 0xc7, [75] = 0xc9,
    [76] = 0xd3, [77] = 0xcf, [78] = 0xd1, [79] = 0xcd, [80] = 0xcb, [81] = 0xd0, [82] = 0xc8, [83] = 0x45,
    [84] = 0xb5, [85] = 0x37, [86] = 0x4a, [87] = 0x4e, [88] = 0x9c, [89] = 0x4f, [90] = 0x50, [91] = 0x51,
    [92] = 0x4b, [93] = 0x4c, [94] = 0x4d, [95] = 0x47, [96] = 0x48, [97] = 0x49, [98] = 0x52, [99] = 0x53,
    [100] = 0x56, [101] = 0xdd, [224] = 0x1d, [225] = 0x2a, [226] = 0x38, [227] = 0xdb, [228] = 0x9d,
    [229] = 0x36, [230] = 0xb8, [231] = 0xdc,
};

/* What SDL's events (port/sdl/events.c) have reported. A key or button pressed and released between two of
 * the game's polls still reads as down once (latched), so short presses (xdotool's, a slow frame) aren't
 * lost. The mouse reports its motion and wheel summed since the last poll (DIPROPAXISMODE_REL, DirectInput's
 * default) or since the start (DIPROPAXISMODE_ABS, which NuKeyboardOwner::Setup asks for: UpdateMouse takes
 * the difference of two polls). The main thread does both, so no lock. */
static unsigned char key_down[256], key_latch[256];
static LONG mouse_dx, mouse_dy, mouse_dz; /* since the last poll (DIPROPAXISMODE_REL) */
static LONG mouse_x, mouse_y, mouse_z;    /* all the motion so far (DIPROPAXISMODE_ABS) */
static unsigned char button_down[4], button_latch[4];

void bh_dinput_key(int scancode, int down) {
    int dik = scancode >= 0 && scancode < (int)sizeof(sdl_to_dik) ? sdl_to_dik[scancode] : 0;

    if (dik == 0) {
        return;
    }
    key_down[dik] = down != 0;
    if (down) {
        key_latch[dik] = 1;
    }
}

/* SDL reports fractions of a pixel in relative mode: kept until they make a whole one. */
void bh_dinput_mouse_motion(float dx, float dy) {
    static float fx, fy;
    LONG ix, iy;

    fx += dx;
    fy += dy;
    ix = (LONG)fx;
    iy = (LONG)fy;
    fx -= (float)ix;
    fy -= (float)iy;
    mouse_dx += ix;
    mouse_dy += iy;
    mouse_x += ix;
    mouse_y += iy;
}

void bh_dinput_mouse_wheel(float dy) {
    LONG dz = (LONG)(dy * 120.0f); /* WHEEL_DELTA a notch */

    mouse_dz += dz;
    mouse_z += dz;
}

/* button: SDL's (1 left, 2 middle, 3 right), to DirectInput's 0 left, 1 right, 2 middle. */
void bh_dinput_mouse_button(int button, int down) {
    int i = button == 1 ? 0 : button == 3 ? 1 : button == 2 ? 2 : button == 4 ? 3 : -1;

    if (i < 0) {
        return;
    }
    button_down[i] = down != 0;
    if (down) {
        button_latch[i] = 1;
    }
}

/* The keyboard: 256 bytes, 0x80 for a key down. The mouse: DIMOUSESTATE (lX, lY, lZ, rgbButtons[4]). */
static HRESULT dev_get_device_state(bh_didevice *self, DWORD size, void *data) {
    unsigned char *b = data;
    int i;

    memset(data, 0, size);
    if (self->keyboard) {
        for (i = 0; i < 256 && i < (int)size; i++) {
            b[i] = (key_down[i] || key_latch[i]) ? 0x80 : 0;
        }
        memset(key_latch, 0, sizeof(key_latch));
    } else if (size >= 16) {
        LONG *axes = data;

        axes[0] = self->absolute ? mouse_x : mouse_dx;
        axes[1] = self->absolute ? mouse_y : mouse_dy;
        axes[2] = self->absolute ? mouse_z : mouse_dz;
        for (i = 0; i < 4; i++) {
            b[12 + i] = (button_down[i] || button_latch[i]) ? 0x80 : 0;
        }
        mouse_dx = mouse_dy = mouse_dz = 0;
        memset(button_latch, 0, sizeof(button_latch));
    }
    return DI_OK;
}

static HRESULT dev_get_device_data(bh_didevice *self, DWORD size, void *data, DWORD *count, DWORD flags) {
    *count = 0;
    return DI_OK;
}

static HRESULT dev_set_data_format(bh_didevice *self, const void *format) {
    return DI_OK;
}

/* An exclusive mouse (SetMouseCooperative(1), once the game has started) is the game's alone: on Windows
 * the cursor is hidden and the motion has no screen edge. Here SDL's relative mouse mode does the same
 * while the device is acquired (port/sdl/window.c). */
static void dev_update_mouse_mode(bh_didevice *self) {
    if (!self->keyboard) {
        bh_sdl_mouse_exclusive(self->acquired && (self->coop & DISCL_EXCLUSIVE_) != 0);
    }
}

static HRESULT dev_set_cooperative_level(bh_didevice *self, void *hwnd, DWORD flags) {
    BH_STUB("(%s, %p, %#lx) = DI_OK", self->keyboard ? "keyboard" : "mouse", hwnd, flags);
    self->coop = flags;
    dev_update_mouse_mode(self);
    return DI_OK;
}

static HRESULT dev_acquire(bh_didevice *self) {
    self->acquired = 1;
    dev_update_mouse_mode(self);
    return DI_OK;
}

static HRESULT dev_unacquire(bh_didevice *self) {
    self->acquired = 0;
    dev_update_mouse_mode(self);
    return DI_OK;
}

static HRESULT dev_unsupported(bh_didevice *self) {
    return DIERR_UNSUPPORTED;
}

static HRESULT dev_poll(bh_didevice *self) {
    return DI_NOEFFECT;
}

/* IDirectInputDevice8A's 26 methods, in order. */
static const void *const device_vtbl[] = {
    (void *)dev_query_interface, (void *)dev_add_ref, (void *)dev_release, (void *)dev_get_capabilities,
    (void *)dev_unsupported,     /* EnumObjects */
    (void *)dev_get_property, (void *)dev_set_property,
    (void *)dev_acquire, (void *)dev_unacquire,
    (void *)dev_get_device_state, (void *)dev_get_device_data, (void *)dev_set_data_format,
    (void *)dev_ok,              /* SetEventNotification */
    (void *)dev_set_cooperative_level,
    (void *)dev_unsupported,     /* GetObjectInfo */
    (void *)dev_unsupported,     /* GetDeviceInfo */
    (void *)dev_unsupported,     /* RunControlPanel */
    (void *)dev_ok,              /* Initialize */
    (void *)dev_unsupported,     /* CreateEffect */
    (void *)dev_unsupported,     /* EnumEffects */
    (void *)dev_unsupported,     /* GetEffectInfo */
    (void *)dev_unsupported,     /* GetForceFeedbackState */
    (void *)dev_unsupported,     /* SendForceFeedbackCommand */
    (void *)dev_unsupported,     /* EnumCreatedEffectObjects */
    (void *)dev_unsupported,     /* Escape */
    (void *)dev_poll,
};

/* IDirectInput8A */

typedef struct {
    const void *const *vtbl;
} bh_dinput;

static HRESULT di_query_interface(bh_dinput *self, const void *iid, void **out) {
    *out = NULL;
    return E_NOINTERFACE_;
}

/* One static object: references aren't counted. */
static ULONG di_add_ref(bh_dinput *self) {
    return 1;
}

static ULONG di_release(bh_dinput *self) {
    return 1;
}

static HRESULT di_create_device(bh_dinput *self, const GUID *guid, bh_didevice **out, void *outer) {
    int keyboard = memcmp(guid, &GUID_SysKeyboard, sizeof(GUID)) == 0;
    bh_didevice *d;

    *out = NULL;
    if (!keyboard && memcmp(guid, &GUID_SysMouse, sizeof(GUID)) != 0) {
        BH_STUB("({%08lx-...}) = DIERR_DEVICENOTREG", guid->Data1);
        return DIERR_DEVICENOTREG;
    }
    d = calloc(1, sizeof(*d));
    if (d == NULL) {
        return E_FAIL;
    }
    d->vtbl = device_vtbl;
    d->keyboard = keyboard;
    d->refs = 1;
    BH_STUB("(%s) = DI_OK, %p (input from SDL's events)", keyboard ? "GUID_SysKeyboard" : "GUID_SysMouse", (void *)d);
    *out = d;
    return DI_OK;
}

/* No joysticks or gamepads (L4: SDL's). */
static HRESULT di_enum_devices(bh_dinput *self, DWORD type, void *callback, void *ref, DWORD flags) {
    BH_STUB("(%#lx, %#lx) = DI_OK, none", type, flags);
    return DI_OK;
}

static HRESULT di_unsupported(bh_dinput *self) {
    return DIERR_UNSUPPORTED;
}

/* IDirectInput8A's 11 methods, in order. */
static const void *const dinput_vtbl[] = {
    (void *)di_query_interface, (void *)di_add_ref, (void *)di_release, (void *)di_create_device,
    (void *)di_enum_devices,
    (void *)di_unsupported, /* GetDeviceStatus */
    (void *)di_unsupported, /* RunControlPanel */
    (void *)di_unsupported, /* Initialize */
    (void *)di_unsupported, /* FindDevice */
    (void *)di_unsupported, /* EnumDevicesBySemantics */
    (void *)di_unsupported, /* ConfigureDevices */
};

static bh_dinput dinput = {dinput_vtbl};

HRESULT WINAPI DirectInput8Create(HINSTANCE instance, DWORD version, const GUID *iid, void **out, void *outer) {
    BH_STUB("(%p, %#lx) = DI_OK", (void *)instance, version);
    *out = &dinput;
    return DI_OK;
}
