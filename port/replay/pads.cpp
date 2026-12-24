/* pads.cpp: the replay harness's pads (docs/replay.md, "Pads"; replay3). What the game reads of its game
 * controllers, where it reads it (pcapi.cpp, through bh_replay.h's seams), is recorded as input lines; a replay
 * gives the game the recording's answers and asks the machine nothing, so it needs no pad and a pad on the
 * replaying machine adds nothing. Compiled with the game's flags and include path (as state.cpp). Main thread only.
 *
 * The lines (one each, in the order the game made the calls; replay.c's K, M and F lines around them):
 *   E TYPE PRODUCT ISX CREATE CAPS AXES BUTTONS POVS NAME
 *            a device DirectInput's EnumDevices gave InputEnumDevices: its type (dwDevType), product GUID (16
 *            bytes, hex) and product name, and what InputEnumDevices learned of it: IsXInputDevice's answer, and for
 *            a DirectInput joystick CreateDevice's and GetCapabilities' results and the axis, button and POV counts
 *   E end    the end of an enumeration (NuKeyboardOwner::Setup, RescanDevices)
 *   C PORT RESULT [TYPE SUBTYPE FLAGS BUTTONS LT RT LX LY RX RY MOTORL MOTORR]
 *            XInputGetCapabilities(PORT): its result, and the capabilities when it is 0
 *   X PORT RESULT [BUTTONS LT RT LX LY RX RY]
 *            XInputGetState(PORT) (SampleDevice, once a frame for each of ports 0-3): its result, and the gamepad
 *            when it is 0 (the packet number isn't read by the game)
 *   J ID P|A HR          a DirectInput joystick's Poll or Acquire (SampleDevice), ID counting CreateDevice's devices
 *   J ID S HR [I=V ...]  its GetDeviceState: the result and the DIJOYSTATE2's 32-bit words that aren't 0
 *   R        a device change (WM_DEVICECHANGE; Linux: an SDL joystick added or removed): ScheduleRescan(2 s, 3)
 *
 * The calls inside an enumeration that the game doesn't look at (SetDataFormat, SetCooperativeLevel, Acquire,
 * SetProperty) aren't recorded; replaying, they succeed. Release and Unacquire likewise. */
extern "C" {
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
}

#include "pcapi.h"
#include "bh_replay.h"

#if defined(_WIN32)
#define snprintf _snprintf
#endif

extern NuKeyboardOwner nu_keyboard_owner;

extern "C" {
int __stdcall InputEnumDevices(const void *instance, void *ref); /* pcapi.cpp */
PC_INPUT_RUNTIME *PcInput_GetRuntime(void);                     /* pcapi.cpp */
int NuPadGetFirstActivePad(void);                               /* nupad.c */

/* replay.c: the recording's lines */
void bh_replay_put(const char *line);
const char *bh_replay_take(char c, const char *what);
const char *bh_replay_peek(void);
void bh_replay_drop(void);
void bh_replay_desync(const char *what, const char *line);
/* replay.c and state.cpp call these */
void bh_replay_pads_frame(void);
void bh_replay_pads_debug(char *out, int cap);
}

#define LINE 1024
#define NOT_CONNECTED 1167u       /* ERROR_DEVICE_NOT_CONNECTED */
#define BH_E_FAIL ((bh_long32_t)0x80004005)
#define BH_E_NOTIMPL ((bh_long32_t)0x80004001)

/* DIDEVICEINSTANCEA, all of it (a replay passes its own to InputEnumDevices). */
struct BhDeviceInstance {
    bh_ulong32_t size;           /* 0x000 */
    unsigned char instance[16];  /* 0x004 */
    unsigned char product[16];   /* 0x014 */
    bh_ulong32_t dev_type;       /* 0x024 */
    char instance_name[260];     /* 0x028 */
    char product_name[260];      /* 0x12c */
    unsigned char ff_driver[16]; /* 0x230 */
    unsigned short usage_page;   /* 0x240 */
    unsigned short usage;        /* 0x242 */
};

/* DIDEVCAPS, the fields InputEnumDevices reads. */
struct BhDeviceCaps {
    bh_ulong32_t size, flags, dev_type, axes, buttons, povs;
};

/* The device InputEnumDevices is looking at: recording, what it learned (written as the E line when it returns);
 * replaying, the recording's E line. */
static struct {
    bh_ulong32_t dev_type;
    unsigned char product[16];
    char name[260];
    int isx;
    bh_long32_t create_hr;
    bh_long32_t caps_hr;
    unsigned int axes, buttons, povs;
} cur;
static int in_enum;
static int next_id;

static void put_hex(char *out, const unsigned char *b, int n) {
    static const char digits[] = "0123456789abcdef";
    int i;

    for (i = 0; i < n; i++) {
        out[2 * i] = digits[b[i] >> 4];
        out[2 * i + 1] = digits[b[i] & 15];
    }
    out[2 * n] = '\0';
}

static int get_hex(const char *s, unsigned char *b, int n) {
    int i;
    unsigned int v;

    for (i = 0; i < n; i++) {
        if (sscanf(s + 2 * i, "%2x", &v) != 1) {
            return 0;
        }
        b[i] = (unsigned char)v;
    }
    return 1;
}

/* The harness's DirectInput joystick: recording, around the real device (each call goes to it, and what the game
 * reads is recorded); replaying, alone (the recording's answers). */
struct BhPadDevice : NuKeyboardDevice {
    NuKeyboardDevice *real;
    int id;
    int refs;

    BhPadDevice(NuKeyboardDevice *r, int i) : real(r), id(i), refs(1) {}

    /* Replaying: the recording's J line for this device and call (OP), or NULL (a desync). */
    const char *take(char op) {
        char what[64];
        const char *l;
        int lid, n = 0;
        char lop = 0;

        snprintf(what, sizeof(what), "joystick %d (%c)", id, op);
        what[sizeof(what) - 1] = '\0';
        l = bh_replay_take('J', what);
        if (l == NULL) {
            return NULL;
        }
        if (sscanf(l, "J %d %c%n", &lid, &lop, &n) != 2 || lid != id || lop != op) {
            bh_replay_desync(what, l);
            return NULL;
        }
        return l + n;
    }
    bh_long32_t result_line(char op, bh_long32_t hr) {
        char line[64];
        const char *l;
        unsigned int v;

        if (bh_replay_pads == 1) {
            snprintf(line, sizeof(line), "J %d %c %x", id, op, (unsigned int)hr);
            line[sizeof(line) - 1] = '\0';
            bh_replay_put(line);
            return hr;
        }
        l = take(op);
        return l != NULL && sscanf(l, " %x", &v) == 1 ? (bh_long32_t)v : BH_E_FAIL;
    }

    bh_long32_t __stdcall QueryInterface(const void *iid, void **out) {
        if (real != NULL) {
            return real->QueryInterface(iid, out);
        }
        *out = NULL;
        return (bh_long32_t)0x80004002; /* E_NOINTERFACE */
    }
    bh_ulong32_t __stdcall AddRef() {
        if (real != NULL) {
            real->AddRef();
        }
        return (bh_ulong32_t)++refs;
    }
    bh_ulong32_t __stdcall Release() {
        int left = --refs;

        if (real != NULL) {
            real->Release();
        }
        if (left == 0) {
            delete this;
        }
        return (bh_ulong32_t)left;
    }
    bh_long32_t __stdcall GetCapabilities(void *caps) {
        BhDeviceCaps *c = (BhDeviceCaps *)caps;
        bh_long32_t hr;

        if (bh_replay_pads == 1) {
            hr = real->GetCapabilities(caps);
            if (in_enum) {
                cur.caps_hr = hr;
                cur.axes = c->axes;
                cur.buttons = c->buttons;
                cur.povs = c->povs;
            }
            return hr;
        }
        c->flags = 1; /* DIDC_ATTACHED */
        c->dev_type = cur.dev_type;
        c->axes = cur.axes;
        c->buttons = cur.buttons;
        c->povs = cur.povs;
        return (bh_long32_t)cur.caps_hr;
    }
    bh_long32_t __stdcall EnumObjects(void *callback, void *ref, bh_ulong32_t flags) {
        return real != NULL ? real->EnumObjects(callback, ref, flags) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall GetProperty(const void *prop, void *header) {
        return real != NULL ? real->GetProperty(prop, header) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall SetProperty(const void *prop, const void *header) {
        return real != NULL ? real->SetProperty(prop, header) : 0;
    }
    bh_long32_t __stdcall Acquire() {
        bh_long32_t hr = real != NULL ? real->Acquire() : 0;

        return in_enum ? hr : result_line('A', hr);
    }
    bh_long32_t __stdcall Unacquire() {
        return real != NULL ? real->Unacquire() : 0;
    }
    bh_long32_t __stdcall GetDeviceState(bh_ulong32_t size, void *data) {
        char line[LINE];
        const char *l;
        bh_ulong32_t *w = (bh_ulong32_t *)data;
        unsigned int i, v, words = size / 4;
        int n, pos;
        bh_long32_t hr;

        if (bh_replay_pads == 1) {
            hr = real->GetDeviceState(size, data);
            pos = snprintf(line, sizeof(line), "J %d S %x", id, (unsigned int)hr);
            for (i = 0; i < words && pos < (int)sizeof(line) - 24; i++) {
                if (w[i] != 0) {
                    pos += snprintf(line + pos, sizeof(line) - pos, " %x=%x", i, (unsigned int)w[i]);
                }
            }
            line[sizeof(line) - 1] = '\0';
            bh_replay_put(line);
            return hr;
        }
        memset(data, 0, size);
        l = take('S');
        if (l == NULL || sscanf(l, " %x%n", &v, &n) != 1) {
            return BH_E_FAIL;
        }
        hr = (bh_long32_t)v;
        l += n;
        while (sscanf(l, " %x=%x%n", &i, &v, &n) == 2) {
            if (i < words) {
                w[i] = v;
            }
            l += n;
        }
        return hr;
    }
    bh_long32_t __stdcall GetDeviceData(bh_ulong32_t size, void *data, bh_ulong32_t *count, bh_ulong32_t flags) {
        return real != NULL ? real->GetDeviceData(size, data, count, flags) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall SetDataFormat(const void *format) {
        return real != NULL ? real->SetDataFormat(format) : 0;
    }
    bh_long32_t __stdcall SetEventNotification(void *event) {
        return real != NULL ? real->SetEventNotification(event) : 0;
    }
    bh_long32_t __stdcall SetCooperativeLevel(void *hwnd, bh_ulong32_t flags) {
        return real != NULL ? real->SetCooperativeLevel(hwnd, flags) : 0;
    }
    bh_long32_t __stdcall GetObjectInfo(void *info, bh_ulong32_t obj, bh_ulong32_t how) {
        return real != NULL ? real->GetObjectInfo(info, obj, how) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall GetDeviceInfo(void *info) {
        return real != NULL ? real->GetDeviceInfo(info) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall RunControlPanel(void *hwnd, bh_ulong32_t flags) {
        return real != NULL ? real->RunControlPanel(hwnd, flags) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall Initialize(void *instance, bh_ulong32_t version, const void *guid) {
        return real != NULL ? real->Initialize(instance, version, guid) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall CreateEffect(const void *guid, const void *effect, void **out, void *outer) {
        return real != NULL ? real->CreateEffect(guid, effect, out, outer) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall EnumEffects(void *callback, void *ref, bh_ulong32_t type) {
        return real != NULL ? real->EnumEffects(callback, ref, type) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall GetEffectInfo(void *info, const void *guid) {
        return real != NULL ? real->GetEffectInfo(info, guid) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall GetForceFeedbackState(bh_ulong32_t *state) {
        return real != NULL ? real->GetForceFeedbackState(state) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall SendForceFeedbackCommand(bh_ulong32_t flags) {
        return real != NULL ? real->SendForceFeedbackCommand(flags) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall EnumCreatedEffectObjects(void *callback, void *ref, bh_ulong32_t flags) {
        return real != NULL ? real->EnumCreatedEffectObjects(callback, ref, flags) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall Escape(void *escape) {
        return real != NULL ? real->Escape(escape) : BH_E_NOTIMPL;
    }
    bh_long32_t __stdcall Poll() {
        return result_line('P', real != NULL ? real->Poll() : 0);
    }
};

/* XInputGetState (SampleDevice). */
unsigned int bh_replay_xinput_state(int port, unsigned int result, void *state) {
    PC_XINPUT_GAMEPAD *g = &((PC_XINPUT_STATE *)state)->gamepad;
    char line[128];
    const char *l;
    unsigned int r, b, lt, rt;
    int p, lx, ly, rx, ry, n;

    if (bh_replay_pads == 0) {
        return NOT_CONNECTED;
    }
    if (bh_replay_pads == 1) {
        if (result == 0) {
            snprintf(line, sizeof(line), "X %d 0 %x %u %u %d %d %d %d", port, g->buttons, g->left_trigger,
                     g->right_trigger, g->thumb_lx, g->thumb_ly, g->thumb_rx, g->thumb_ry);
        } else {
            snprintf(line, sizeof(line), "X %d %x", port, result);
        }
        line[sizeof(line) - 1] = '\0';
        bh_replay_put(line);
        return result;
    }
    l = bh_replay_take('X', "an XInput pad's state");
    if (l == NULL || sscanf(l, "X %d %x%n", &p, &r, &n) != 2 || p != port) {
        if (l != NULL) {
            bh_replay_desync("an XInput pad's state (another port)", l);
        }
        return NOT_CONNECTED;
    }
    if (r == 0) {
        if (sscanf(l + n, " %x %u %u %d %d %d %d", &b, &lt, &rt, &lx, &ly, &rx, &ry) != 7) {
            bh_replay_desync("an XInput pad's state (the gamepad)", l);
            return NOT_CONNECTED;
        }
        memset(state, 0, sizeof(PC_XINPUT_STATE));
        g->buttons = (unsigned short)b;
        g->left_trigger = (unsigned char)lt;
        g->right_trigger = (unsigned char)rt;
        g->thumb_lx = (short)lx;
        g->thumb_ly = (short)ly;
        g->thumb_rx = (short)rx;
        g->thumb_ry = (short)ry;
    }
    return r;
}

/* XInputGetCapabilities (RescanDevices, SampleDevice). */
unsigned int bh_replay_xinput_caps(int port, unsigned int result, void *caps) {
    PC_XINPUT_CAPABILITIES *c = (PC_XINPUT_CAPABILITIES *)caps;
    char line[160];
    const char *l;
    unsigned int r, type, sub, flags, b, lt, rt, ml, mr;
    int p, lx, ly, rx, ry, n;

    if (bh_replay_pads == 0) {
        return NOT_CONNECTED;
    }
    if (bh_replay_pads == 1) {
        if (result == 0) {
            snprintf(line, sizeof(line), "C %d 0 %u %u %x %x %u %u %d %d %d %d %u %u", port, c->type, c->subtype,
                     c->flags, c->gamepad.buttons, c->gamepad.left_trigger, c->gamepad.right_trigger,
                     c->gamepad.thumb_lx, c->gamepad.thumb_ly, c->gamepad.thumb_rx, c->gamepad.thumb_ry, c->motor_left,
                     c->motor_right);
        } else {
            snprintf(line, sizeof(line), "C %d %x", port, result);
        }
        line[sizeof(line) - 1] = '\0';
        bh_replay_put(line);
        return result;
    }
    l = bh_replay_take('C', "an XInput pad's capabilities");
    if (l == NULL || sscanf(l, "C %d %x%n", &p, &r, &n) != 2 || p != port) {
        if (l != NULL) {
            bh_replay_desync("an XInput pad's capabilities (another port)", l);
        }
        return NOT_CONNECTED;
    }
    if (r == 0) {
        if (sscanf(l + n, " %u %u %x %x %u %u %d %d %d %d %u %u", &type, &sub, &flags, &b, &lt, &rt, &lx, &ly, &rx,
                   &ry, &ml, &mr) != 12) {
            bh_replay_desync("an XInput pad's capabilities (the fields)", l);
            return NOT_CONNECTED;
        }
        memset(caps, 0, sizeof(PC_XINPUT_CAPABILITIES));
        c->type = (unsigned char)type;
        c->subtype = (unsigned char)sub;
        c->flags = (unsigned short)flags;
        c->gamepad.buttons = (unsigned short)b;
        c->gamepad.left_trigger = (unsigned char)lt;
        c->gamepad.right_trigger = (unsigned char)rt;
        c->gamepad.thumb_lx = (short)lx;
        c->gamepad.thumb_ly = (short)ly;
        c->gamepad.thumb_rx = (short)rx;
        c->gamepad.thumb_ry = (short)ry;
        c->motor_left = (unsigned short)ml;
        c->motor_right = (unsigned short)mr;
    }
    return r;
}

/* InputEnumDevices's IsXInputDevice (WMI). */
int bh_replay_is_xinput(int live) {
    if (bh_replay_pads == 1) {
        cur.isx = live;
        return live;
    }
    return cur.isx;
}

/* InputEnumDevices's CreateDevice: the harness's device, around the real one or alone. */
int bh_replay_create_device(int hr, void **device) {
    if (bh_replay_pads == 1) {
        cur.create_hr = hr;
        if (hr >= 0 && *device != NULL) {
            *device = static_cast<NuKeyboardDevice *>(new BhPadDevice((NuKeyboardDevice *)*device, next_id++));
        }
        return hr;
    }
    hr = cur.create_hr;
    *device = NULL;
    if (hr >= 0) {
        *device = static_cast<NuKeyboardDevice *>(new BhPadDevice(NULL, next_id++));
    }
    return hr;
}

/* Recording: the harness's EnumDevices callback, around InputEnumDevices; the E line once it has looked. */
static int __stdcall enum_callback(const void *instance, void *ref) {
    const BhDeviceInstance *d = (const BhDeviceInstance *)instance;
    char line[LINE];
    char product[33];
    int r;

    memset(&cur, 0, sizeof(cur));
    cur.dev_type = d->dev_type;
    memcpy(cur.product, d->product, 16);
    strncpy(cur.name, d->product_name, sizeof(cur.name) - 1);
    r = InputEnumDevices(instance, ref);
    put_hex(product, cur.product, 16);
    snprintf(line, sizeof(line), "E %x %s %d %x %x %u %u %u %s", (unsigned int)cur.dev_type, product, cur.isx,
             (unsigned int)cur.create_hr, (unsigned int)cur.caps_hr, cur.axes, cur.buttons, cur.povs, cur.name);
    line[sizeof(line) - 1] = '\0';
    bh_replay_put(line);
    return r;
}

/* NuKeyboardOwner::Setup's and RescanDevices' EnumDevices(DI8DEVCLASS_GAMECTRL, InputEnumDevices). */
void bh_replay_enum_devices(void *dinput) {
    BhDeviceInstance d;
    const char *l;
    unsigned int type, ch, cp;
    int isx, n;
    char product[40];

    if (bh_replay_pads == 1) {
        in_enum = 1;
        ((NuDirectInput *)dinput)->EnumDevices(4, (void *)enum_callback, NULL, 1);
        in_enum = 0;
        bh_replay_put("E end");
        return;
    }
    for (;;) {
        l = bh_replay_take('E', "the joystick enumeration");
        if (l == NULL || strcmp(l, "E end") == 0) {
            return;
        }
        memset(&cur, 0, sizeof(cur));
        if (sscanf(l, "E %x %32s %d %x %x %u %u %u%n", &type, product, &isx, &ch, &cp, &cur.axes, &cur.buttons,
                   &cur.povs, &n) != 8 ||
            !get_hex(product, cur.product, 16)) {
            bh_replay_desync("the joystick enumeration (the device)", l);
            continue;
        }
        cur.dev_type = type;
        cur.isx = isx;
        cur.create_hr = (bh_long32_t)ch;
        cur.caps_hr = (bh_long32_t)cp;
        l += n;
        if (*l == ' ') {
            l++;
        }
        strncpy(cur.name, l, sizeof(cur.name) - 1);
        memset(&d, 0, sizeof(d));
        d.size = sizeof(d);
        memcpy(d.product, cur.product, 16);
        d.dev_type = cur.dev_type;
        strncpy(d.product_name, cur.name, sizeof(d.product_name) - 1);
        strncpy(d.instance_name, cur.name, sizeof(d.instance_name) - 1);
        in_enum = 1;
        InputEnumDevices(&d, NULL);
        in_enum = 0;
    }
}

/* WM_DEVICECHANGE: recording, an R line and the live rescan; replaying, not the live one (the recording's comes at
 * the start of its frame: bh_replay_pads_frame). */
int bh_replay_device_change(void) {
    if (bh_replay_pads == 1) {
        bh_replay_put("R");
        return 1;
    }
    return 0;
}

/* Replaying, at NuFrameEnd's frame time, just before PCProcessMessages: the recording's device changes there. */
void bh_replay_pads_frame(void) {
    const char *l;

    while ((l = bh_replay_peek()) != NULL && l[0] == 'R' && (l[1] == '\0' || l[1] == ' ')) {
        bh_replay_drop();
        nu_keyboard_owner.ScheduleRescan(2.0f, 3);
    }
}

/* BH_REPLAY_DEBUG's pads (state.cpp): the rescan schedule, the scan's counts, ports 0-9's kinds (and whether a
 * device is set), and game pad 0's port. */
void bh_replay_pads_debug(char *out, int cap) {
    PC_INPUT_RUNTIME *rt = PcInput_GetRuntime();
    unsigned int bits;
    int n, i;

    memcpy(&bits, &nu_keyboard_owner.rescan_timer, 4);
    n = snprintf(out, cap, "pads=%d,%08x,%d,", nu_keyboard_owner.rescan_count, bits, nu_keyboard_owner.device_count);
    for (i = 0; i < 10 && rt != NULL && n > 0 && n < cap - 4; i++) {
        n += snprintf(out + n, cap - n, "%d%s", rt->devices[i].kind, rt->devices[i].device != NULL ? "d" : "");
    }
    if (n > 0 && n < cap - 8) {
        snprintf(out + n, cap - n, ",%d", NuPadGetFirstActivePad());
    }
    out[cap - 1] = '\0';
}
