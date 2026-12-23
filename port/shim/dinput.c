/* DirectInput 8 for the Linux build, stage L1 (docs/linux.md 1.4, 3.1): the system mouse and
 * keyboard as devices that exist, accept the game's set-up (data format, co-operative level, axis
 * properties) and report no input; no joysticks are enumerated. NuKeyboardOwner::Setup
 * (pcapi.cpp) uses DirectInput8Create's object and the two devices without checking them, so start-up
 * needs this much. L2 fills GetDeviceState from SDL's keyboard and mouse (SDL_Scancode to DIK_*), L4
 * adds SDL joysticks.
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

static HRESULT dev_set_property(bh_didevice *self, const void *prop, const void *header) {
    return DI_OK;
}

/* No keys down, the mouse still (L2: SDL's state). */
static HRESULT dev_get_device_state(bh_didevice *self, DWORD size, void *data) {
    memset(data, 0, size);
    return DI_OK;
}

static HRESULT dev_get_device_data(bh_didevice *self, DWORD size, void *data, DWORD *count, DWORD flags) {
    *count = 0;
    return DI_OK;
}

static HRESULT dev_set_data_format(bh_didevice *self, const void *format) {
    return DI_OK;
}

static HRESULT dev_set_cooperative_level(bh_didevice *self, void *hwnd, DWORD flags) {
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
    (void *)dev_ok,              /* Acquire */
    (void *)dev_ok,              /* Unacquire */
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
    BH_STUB("(%s) = DI_OK, %p (no input until L2)", keyboard ? "GUID_SysKeyboard" : "GUID_SysMouse", (void *)d);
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
