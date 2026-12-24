#ifndef PCAPI_H
#define PCAPI_H

#include "nutypes.h" /* bh_long32_t, bh_ulong32_t: the COM methods' 32-bit results */

/* The PC platform layer's input code (pcapi.cpp): the input runtime that samples the
 * pads (XInput and DirectInput joysticks), the keyboard and the mouse, translates them
 * through per-port binding tables into PS2 pad values, and loads and saves the button
 * configuration (Mappings.dat). C++ only.
 *
 * Layouts are from our own assembly; names follow the PC decompilation of LEGO Star Wars:
 * The Complete Saga (opensagadev/saga-pc, src/nu2api/PCInput.h, GPL-3.0) where its code
 * clearly corresponds (its input runtime is a later, larger rewrite). */

struct HWND__;
struct HINSTANCE__;

/* A DirectInput device: dinput.h's IDirectInputDevice8 COM interface, through Poll (the
 * methods this file calls are typed). */
struct NuKeyboardDevice {
    virtual bh_long32_t __stdcall QueryInterface(const void *iid, void **out) = 0; /* +0x00 */
    virtual bh_ulong32_t __stdcall AddRef() = 0;
    virtual bh_ulong32_t __stdcall Release() = 0;
    virtual bh_long32_t __stdcall GetCapabilities(void *caps) = 0;
    virtual bh_long32_t __stdcall EnumObjects(void *callback, void *ref, bh_ulong32_t flags) = 0;
    virtual bh_long32_t __stdcall GetProperty(const void *prop, void *header) = 0;
    virtual bh_long32_t __stdcall SetProperty(const void *prop, const void *header) = 0;
    virtual bh_long32_t __stdcall Acquire() = 0;                                       /* +0x1c */
    virtual bh_long32_t __stdcall Unacquire() = 0;
    virtual bh_long32_t __stdcall GetDeviceState(bh_ulong32_t size, void *data) = 0;  /* +0x24 */
    virtual bh_long32_t __stdcall GetDeviceData(bh_ulong32_t size, void *data, bh_ulong32_t *count, bh_ulong32_t flags) = 0;
    virtual bh_long32_t __stdcall SetDataFormat(const void *format) = 0;
    virtual bh_long32_t __stdcall SetEventNotification(void *event) = 0;
    virtual bh_long32_t __stdcall SetCooperativeLevel(void *hwnd, bh_ulong32_t flags) = 0;
    virtual bh_long32_t __stdcall GetObjectInfo(void *info, bh_ulong32_t obj, bh_ulong32_t how) = 0;
    virtual bh_long32_t __stdcall GetDeviceInfo(void *info) = 0;
    virtual bh_long32_t __stdcall RunControlPanel(void *hwnd, bh_ulong32_t flags) = 0;
    virtual bh_long32_t __stdcall Initialize(void *instance, bh_ulong32_t version, const void *guid) = 0;
    virtual bh_long32_t __stdcall CreateEffect(const void *guid, const void *effect, void **out, void *outer) = 0;
    virtual bh_long32_t __stdcall EnumEffects(void *callback, void *ref, bh_ulong32_t type) = 0;
    virtual bh_long32_t __stdcall GetEffectInfo(void *info, const void *guid) = 0;
    virtual bh_long32_t __stdcall GetForceFeedbackState(bh_ulong32_t *state) = 0;
    virtual bh_long32_t __stdcall SendForceFeedbackCommand(bh_ulong32_t flags) = 0;
    virtual bh_long32_t __stdcall EnumCreatedEffectObjects(void *callback, void *ref, bh_ulong32_t flags) = 0;
    virtual bh_long32_t __stdcall Escape(void *escape) = 0;
    virtual bh_long32_t __stdcall Poll() = 0;                                          /* +0x64 */
};

/* DIMOUSESTATE as NuKeyboardOwner::PollMouse returns it (axes widened to ints). */
struct PC_DI_MOUSE_STATE { /* size 0x14 */
    int axes[3];           /* 0x00 */
    unsigned char buttons[8]; /* 0x0c */
};

/* DIJOYSTATE2 (0x110 bytes) as the DirectInput joystick format delivers it. */
struct PC_DI_JOYSTICK_STATE {
    int axes[8];          /* 0x000 */
    int pov[4];           /* 0x020 */
    unsigned char buttons[128]; /* 0x030 */
    int extended_axes[24]; /* 0x0b0 */
};

/* DIPROPRANGE: a DIPROPHEADER, then the range (DIPROP_RANGE). */
struct PC_DI_PROPRANGE { /* size 0x18 */
    bh_ulong32_t size;        /* 0x00 */
    bh_ulong32_t header_size; /* 0x04 */
    bh_ulong32_t object;      /* 0x08: the axis' offset in the data format (DIPH_BYOFFSET) */
    bh_ulong32_t how;         /* 0x0c */
    bh_long32_t min;                  /* 0x10 */
    bh_long32_t max;                  /* 0x14 */
};

/* DIPROPDWORD: a DIPROPHEADER, then the value. */
struct PC_DI_PROPDWORD { /* size 0x14 */
    bh_ulong32_t size;        /* 0x00 */
    bh_ulong32_t header_size; /* 0x04 */
    bh_ulong32_t object;      /* 0x08 */
    bh_ulong32_t how;         /* 0x0c */
    bh_ulong32_t data;        /* 0x10 */
};

/* XInput (xinput.h) structures, as the thunks take them. */
struct PC_XINPUT_GAMEPAD {
    unsigned short buttons;
    unsigned char left_trigger;
    unsigned char right_trigger;
    short thumb_lx;
    short thumb_ly;
    short thumb_rx;
    short thumb_ry;
};

struct PC_XINPUT_STATE { /* size 0x10 */
    unsigned int packet_number;
    PC_XINPUT_GAMEPAD gamepad;
};

struct PC_XINPUT_CAPABILITIES { /* size 0x14 */
    unsigned char type;
    unsigned char subtype;
    unsigned short flags;
    PC_XINPUT_GAMEPAD gamepad;
    unsigned short motor_left;
    unsigned short motor_right;
};

/* The DirectInput object: dinput.h's IDirectInput8 COM interface, through EnumDevices. */
struct NuDirectInput {
    virtual bh_long32_t __stdcall QueryInterface(const void *iid, void **out) = 0; /* +0x00 */
    virtual bh_ulong32_t __stdcall AddRef() = 0;
    virtual bh_ulong32_t __stdcall Release() = 0;
    virtual bh_long32_t __stdcall CreateDevice(const void *guid, NuKeyboardDevice **device, void *outer) = 0; /* +0x0c */
    virtual bh_long32_t __stdcall EnumDevices(bh_ulong32_t type, void *callback, void *ref, bh_ulong32_t flags) = 0; /* +0x10 */
};

/* DirectInput's device enumeration callback (InputEnumDevices). */
typedef int(__stdcall *PC_DI_ENUM_CALLBACK)(const void *instance, void *ref);

/* The owner of the DirectInput objects: the keyboard and mouse, and the joystick scan (the
 * exe's one instance is nu_keyboard_owner). Laid out from Bionicle's own code; saga-pc's
 * class of the same name differs from +0x20 on. */
struct NuKeyboardOwner {
    float rescan_interval;          /* +0x00 */
    int rescan_count;               /* +0x04 */
    float rescan_timer;             /* +0x08 */
    int device_count;               /* +0x0c: XInput pads found by the last scan */
    unsigned char key_flags[0x10];  /* +0x10: PCGetKeyFlag */
    NuKeyboardDevice *keyboard;     /* +0x20 */
    NuDirectInput *dinput;          /* +0x24 */
    NuKeyboardDevice *mouse;        /* +0x28 */
    int mouse_axes;                 /* +0x2c */
    int mouse_buttons;              /* +0x30 */
    int mouse_exclusive;            /* +0x34 */

    NuKeyboardOwner();
    ~NuKeyboardOwner();
    NuDirectInput *GetDirectInput();
    int GetMouseCaps(int *axes, int *buttons);
    void SetMouseCooperative(int exclusive);
    const PC_DI_MOUSE_STATE *PollMouse();
    void RescanDevices();
    void Shutdown();
    void ScheduleRescan(float interval, int count);
    int HasDevice();
    char *PollKeyboard();
    void Setup(HWND__ *window, HINSTANCE__ *instance); /* HWND, HINSTANCE */
};

/* One joystick/keyboard button configuration, as saved in Mappings.dat and the per-config
 * .dat files (0xdc bytes). */
struct PC_INPUT_CONFIG {
    char name[128];                /* 0x00 */
    unsigned int product_id;       /* 0x80: the DirectInput product GUID's Data1 */
    unsigned int guid_data2;       /* 0x84 */
    unsigned int guid_data3;       /* 0x88 */
    unsigned char guid_data4[8];   /* 0x8c */
    short button_count;            /* 0x94 */
    short pov_count;               /* 0x96 */
    short axis_count;              /* 0x98 */
    short unknown_9a[5];           /* 0x9a */
    unsigned char axes[8][3];      /* 0xa4: binding kind, axis, second axis (both directions) */
    unsigned char buttons[16][2];  /* 0xbc: binding kind, index */
};

/* PC_INPUT_BINDING.kind: what the runtime reads for a command (value is the button, axis
 * or key index). The saved configurations also use 10 (key pair) and 11 (button pair on an
 * axis). */
#define PC_BINDING_NONE 0
#define PC_BINDING_JOYSTICK_BUTTON 1
#define PC_BINDING_JOYSTICK_AXIS 2
#define PC_BINDING_JOYSTICK_AXIS_REVERSED 3
#define PC_BINDING_MOUSE_BUTTON 4
#define PC_BINDING_MOUSE_AXIS 5
#define PC_BINDING_MOUSE_AXIS_REVERSED 6
#define PC_BINDING_KEY 7

struct PC_INPUT_BINDING { /* size 0x4 */
    unsigned char kind;   /* 0x0 */
    unsigned char unknown_01;
    short value;          /* 0x2 */
};

/* PC_INPUT_DEVICE.kind: InitKeyboardProfiles sets the two keyboard ports 10 and 11; a pad
 * port is an XInput pad. */
#define PC_INPUT_DEVICE_KEYBOARD_MOUSE 1
#define PC_INPUT_DEVICE_KEYBOARD 2
#define PC_INPUT_DEVICE_XINPUT 4

/* The text the controller screens show (one table per language, 0xd0 bytes). */
struct TEXT_INPUT_LABELS {
    char *hat[4];              /* 0x00: Hat Up, Right, Down, Left */
    char *button;              /* 0x10 */
    char *axis_low;            /* 0x14 */
    char *axis_high;           /* 0x18 */
    char *axis_format;         /* 0x1c: "Analogue %d %s" */
    char *axis[6];             /* 0x20 */
    char *other[23];           /* 0x38: the XInput buttons, Start, Back */
    char *mouse_negative[3];   /* 0x94: Left, Up, Wheel Down */
    char *mouse_positive[3];   /* 0xa0: Right, Down, Wheel Up */
    char *mouse_button[3];     /* 0xac */
    char *mouse_button_format; /* 0xb8 */
    char *no_input;            /* 0xbc */
    char *messages[4];         /* 0xc0 */
};

struct PC_INPUT_SAMPLE { /* size 0xc: a PS2 pad's values */
    unsigned char analog[8];
    unsigned int buttons;
};

struct PC_INPUT_DEVICE { /* size 0x1ac: one input port (0-3 XInput, 4-9 DirectInput, 10-11 keyboard) */
    int kind;                      /* 0x000 */
    NuKeyboardDevice *device;      /* 0x004 */
    unsigned int product_id;       /* 0x008: the product GUID */
    unsigned short guid_data2;     /* 0x00c */
    unsigned short guid_data3;     /* 0x00e */
    unsigned char guid_data4[8];   /* 0x010 */
    short button_count;            /* 0x018 */
    signed char axis_count;        /* 0x01a */
    signed char pov_count;         /* 0x01b */
    unsigned char config_dirty;    /* 0x01c */
    unsigned char config_installed; /* 0x01d */
    unsigned char config_present;  /* 0x01e */
    char capabilities_valid; /* 0x01f */
    char name[128];                /* 0x020 */
    PC_INPUT_BINDING bindings[32]; /* 0x0a0 */
    struct {
        short first;               /* the held axis value */
        short second;
    } axis_values[32];             /* 0x120 */
    PC_INPUT_SAMPLE sample;        /* 0x1a0 */
};

/* One command of the PS2 pad the bindings drive. */
struct PC_INPUT_COMMAND { /* size 0x6 */
    signed char active;   /* 0x0: how the axis is driven (1-3), 0 for none */
    signed char axis;     /* 0x1: the PS2 axis it feeds, or -1 */
    signed char button;   /* 0x2: the PS2 button bit it feeds, or -1 */
    unsigned char unknown_03;
    unsigned short unknown_04;
};

struct PC_INPUT_RAW_SAMPLE { /* size 0xc4: one port's raw state */
    short axes[32];
    unsigned char buttons[132]; /* 0-127 buttons, 128-131 the hat as four buttons */
};

struct PC_INPUT_MOUSE { /* size 0x30 */
    short current[3];           /* 0x00 */
    short previous[3];          /* 0x06 */
    short delta[3];             /* 0x0c */
    unsigned char unknown_12[14]; /* 0x12 */
    unsigned char buttons[8];   /* 0x20 */
    unsigned char buttons_old[8]; /* 0x28 */
};

struct PC_INPUT_UI_KEY { /* a key and the PS2 button it presses in the menus */
    unsigned short key;
    unsigned short buttons;
};

struct PC_INPUT_RUNTIME { /* size 0x3294 */
    PC_INPUT_CONFIG primary[16];   /* 0x0000 */
    PC_INPUT_CONFIG secondary[16]; /* 0x0dc0 */
    int field_1b80;                /* 0x1b80 */
    unsigned int read_mask;        /* 0x1b84: the ports sampled this frame */
    char keyboard_polled; /* 0x1b88 */
    char mouse_polled;    /* 0x1b89 */
    PC_INPUT_DEVICE devices[12];   /* 0x1b8c */
    PC_INPUT_MOUSE mouse;          /* 0x2f9c */
    char field_2fcc;      /* 0x2fcc: a binding capture was requested */
    char capture_keyboard_only; /* 0x2fcd */
    unsigned int excluded_mask;    /* 0x2fd0: ports the capture skips */
    int captured_value;            /* 0x2fd4 */
    int captured_kind;             /* 0x2fd8 */
    int captured_port;             /* 0x2fdc */
    PC_INPUT_BINDING shared_bindings[32]; /* 0x2fe0 */
    int axis_threshold;            /* 0x3060 */
    int motion_threshold;          /* 0x3064 */
    float ramp_seconds;            /* 0x3068 */
    unsigned int pending_mask;     /* 0x306c */
    short committed_mouse[3];      /* 0x3070 */
    PC_INPUT_UI_KEY ui_keys[32];   /* 0x3076 */
    short ui_key_count;            /* 0x30f6 */
    char first_mouse;     /* 0x30f8 */
    char field_30f9;      /* 0x30f9 */
    PC_INPUT_RAW_SAMPLE raw_sample; /* 0x30fa */
    char keyboard_ui_override; /* 0x31be */
    char field_31bf;      /* 0x31bf */
    char capture_requested; /* 0x31c0 */
    char capture_last;      /* 0x31c1 */
    unsigned char unknown_31c2[2]; /* 0x31c2 */
    int record_count;              /* 0x31c4 */
    unsigned char unknown_31c8[8]; /* 0x31c8 */
    PC_INPUT_COMMAND commands[32]; /* 0x31d0 */
    char *keyboard_state;          /* 0x3290 */

    PC_INPUT_RUNTIME();
    ~PC_INPUT_RUNTIME();
    void SetMouseSmoothing(float threshold, int motion, float ramp);
    void AutoConfigurePads(int count);
    void ClearDeviceBindings();
    void InitializeDefaultRecords();
    void GetDeviceCounts(int port, int *buttons, int *axes, int *povs);
    int HasConfig(int port, int mask);
    void PromoteConfig(PC_INPUT_CONFIG *records, int count, PC_INPUT_CONFIG *config);
    void PromoteConfig(PC_INPUT_CONFIG *config);
    void WriteConfiguration(PC_INPUT_CONFIG *records, int count, const char *directory);
    void ReadConfiguration(PC_INPUT_CONFIG *records, const char *directory);
    void InitConfiguration();
    void SaveConfiguration();
    void SanitizeConfigName(const char *name, char *destination);
    void WriteConfigDat(const char *directory, PC_INPUT_CONFIG *config);
    void WriteConfigText(const char *directory, PC_INPUT_CONFIG *config);
    void FormatConfigText(char *destination, PC_INPUT_CONFIG *config);
    void ExportConfig(int port, PC_INPUT_CONFIG *config);
    PC_INPUT_CONFIG *FindConfig(int mask, int port);
    PC_INPUT_CONFIG *FindConfigByName(int mask, const char *name);
    void BindPreferredConfig(int mask, int port);
    void InitKeyboardProfiles();
    void InitXInputCaps(const PC_XINPUT_CAPABILITIES *caps, PC_INPUT_DEVICE *device);
    int SampleDevice(int port, PC_INPUT_RAW_SAMPLE *sample);
    int PollKeyboardOnce();
    int UpdateMouse();
    int TranslateBindings(int port, PC_INPUT_SAMPLE *out, int valid, PC_INPUT_RAW_SAMPLE *raw, PC_INPUT_MOUSE *motion, char **keys);
    void ResetMouseAccumulation();
    void SetKeyboardUiOverride(int value);
    void InitializeDefaultSettings();
    int FindRecordForButton(int button);
    int FindRecordForAxis(int axis, int active);
    unsigned int CombineUiButtons(int port, unsigned int buttons);
    void CopyBindings(int port, int to_shared);
    int GetSharedBindingKind(int index);
    void CaptureBinding();
    int ReadSample(int port, unsigned char *lx, unsigned char *ly, unsigned char *rx, unsigned char *ry, unsigned char *l1, unsigned char *l2, unsigned char *r1, unsigned char *r2, unsigned int *buttons);
    void CommitMouseRanges();
    void ResetInputRecords();
    void GetCtrlInputString(int port, int index, char *destination, int shared);
    void AddInputRecord(int active, int axis, int button, int unknown);
    void InsertInputRecord(int index, int active, int axis, int button, int unknown);
    int GetInputRecord(int index, int *active, int *axis, int *button, int *unknown);
    void AssignBinding(int index, int port, unsigned int kind, int value, int unknown, int shared);
};

#endif
