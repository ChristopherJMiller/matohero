#define _WIN32_WINNT 0x0501
#define _WIN32_IE 0x0600
/* The game's newer Platform SDK declares VerSetConditionMask NTSYSAPI (dllimport); ours
 * doesn't, so its declaration is moved aside and the import declared here. */
#define VerSetConditionMask VerSetConditionMask_PlatformSDK
#include <windows.h>
#undef VerSetConditionMask
extern "C" __declspec(dllimport) ULONGLONG WINAPI VerSetConditionMask(ULONGLONG condition, DWORD type, BYTE operation);

#include "pcapi.h"
#include "pcdisplay.h"
#include "d3dCalls.h"
/* The replay harness's seams (docs/replay.md): empty unless the port build has BH_REPLAY. */
#include "../../../port/replay/bh_replay.h"

#include <shlobj.h>
#include <wbemidl.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
#include "nufile.h"
#include "nulang.h"
#include "nupad.h"
#include "nustring.h"
#include "nutime.h"
#include "nuthread.h"
#include "nutex.h"
#include "numath.h"

void NuMemMove(void *dest, void *src, int size);
void NuPCEmptyFolded(...);

/* The rest of the PC platform layer (second half of this file, not decompiled yet). */
char *PcGetUserFolder(void);
FILE *PCBuildUserFilePath(const char *path, const char *directory, int flags, const char *mode);
int PcInput_KeyDown(int scan_code);

/* nu3d: the viewport (nuvport.h, whose d3d declarations clash with d3dCalls.h) and the
 * render target's size in pixels (pc/nurndrq.c). */
void NuVpSetSize(float w, float h);
void NuVpUpdate(void);
extern int nurndr_pixel_width;
extern int nurndr_pixel_height;

/* The PS2 screen centre the renderer works from (nu3d). */
extern int PS2_VCNTR_X;
extern int PS2_VCNTR_Y;

#include "nvcpl.h"

/* Writes nuconfig.txt (game code: a wrapper of 0x528bc0; name ours). */
extern "C" void PCWriteNuConfig(void);

/* Later in this file. */
int PCSetRenderTarget(int target);
extern "C" int PCCreateVertexDeclarations(void);

/* Optimized code past the engine (numath/nugamma.c, name ours). */
extern "C" void PCInitUnknown5c5060(void);

/* Not placed yet (src/stubs). */
extern "C" void NuRndrQueueCreateBuffers(void);
extern "C" void NuEmptyFolded();
void PCFlagSetPair(void);
void PCFlagClearPair(void);

/* Feature 0 enabled, and drawing while the window is inactive (pc/pcapi_stubs.c). */
extern int pc_unknown_3513db0;
extern int pc_render_inactive;

/* The PC configuration table (src/stubs; not decompiled yet). */
extern int pc_config_table[24];

/* biomain.c: the game's main. */
int main(int argc, char **argv);

/* The CPU feature probe (not decompiled yet). */
void CpuDetectFeatures(void);

/* Whether the user may play (Game Explorer), reporting it if asked (not decompiled yet). */
bool PcCheckGamePermissions(bool report);

/* nu3d (not decompiled yet): an identity matrix (name ours). */
void PCUnknown558090(void *matrix);

/* Later in this file. */
void PcShutdown(void);
void PcRelaunchMediaCenter(void);

/* The rest of the PC layer's shutdown (not decompiled yet; names ours). */
void PCShutdownPlatform(void);
void PCShutdownRender(void);

/* InputEnumDevices, DirectInput's callback for each joystick. */
struct PC_DI_DEVICE_INSTANCE;
int __stdcall InputEnumDevices(const PC_DI_DEVICE_INSTANCE *instance, void *ref);

/* The PC layer's "application is active" flag (pc/pcapi_stubs.c). */
extern int pc_app_active;

/* XInput (xinput1_1.dll). */
DWORD __stdcall XInputGetState(DWORD user, PC_XINPUT_STATE *state);
DWORD __stdcall XInputGetCapabilities(DWORD user, DWORD flags, PC_XINPUT_CAPABILITIES *caps);
}

/* The input runtime and what it shares with the rest of the PC layer (src/stubs: their
 * users are in the second half of this file). */
extern PC_INPUT_RUNTIME *nu_input_state;
extern TEXT_INPUT_LABELS *TextInputLabels;
extern unsigned int mbuttons;
extern unsigned int PcMousePressedMask;
extern char PcInputWriteDatConfigs;
extern char PcInputWriteTextConfigs;
extern void (*PcInputStateInitializedCallback)(PC_INPUT_RUNTIME *);
extern int PcInputKeyboardOverride;
extern NuKeyboardOwner nu_keyboard_owner;
extern char **TextInputKeyNames;
extern const char *PcCompanyName;
extern const char *PcGameTitle;

extern TEXT_INPUT_LABELS PcInputLabelsEnglish;
extern TEXT_INPUT_LABELS PcInputLabelsFrench;
extern TEXT_INPUT_LABELS PcInputLabelsSpanish;
extern TEXT_INPUT_LABELS PcInputLabelsGerman;
extern TEXT_INPUT_LABELS PcInputLabelsItalian;
extern TEXT_INPUT_LABELS PcInputLabelsDanish;
extern TEXT_INPUT_LABELS PcInputLabelsPolish;
extern TEXT_INPUT_LABELS PcInputLabelsRussian;

/* The configurations built in for known pads, searched after the saved ones. */
// GLOBAL: BIONICLE 0x617a40
PC_INPUT_CONFIG PcStaticInputConfigs[10] = {
    {"USB Joystick     ", 0x30e8f, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 12, 1, 4, {0, 0, 0, 0, 0},
     {{2, 0, 0}, {2, 1, 1}, {2, 5, 5}, {2, 2, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{1, 4}, {1, 5}, {1, 6}, {1, 7}, {1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 8}, {1, 10}, {1, 11}, {1, 9}, {1, 128}, {1, 129}, {1, 130}, {1, 131}}},
    {"XBOX 360 For Windows (Controller)", 0x28e045e, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 10, 1, 5, {0, 0, 0, 0, 0},
     {{2, 0, 0}, {2, 1, 1}, {2, 3, 3}, {2, 4, 4}, {0, 0, 0}, {2, 2, 2}, {0, 0, 0}, {3, 2, 2}},
     {{0, 0}, {0, 0}, {1, 4}, {1, 5}, {1, 3}, {1, 1}, {1, 0}, {1, 2}, {1, 6}, {1, 8}, {1, 9}, {1, 7}, {1, 128}, {1, 129}, {1, 130}, {1, 131}}},
    {"PS Vibration Feedback Converter ", 0x50c12, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 12, 1, 4, {0, 0, 0, 0, 0},
     {{2, 0, 0}, {2, 1, 1}, {2, 5, 5}, {2, 2, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{1, 4}, {1, 5}, {1, 6}, {1, 7}, {1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 11}, {1, 9}, {1, 10}, {1, 8}, {1, 128}, {1, 129}, {1, 130}, {1, 131}}},
    {"Rockfire PSX\\USB Bridge", 0x20500583, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 12, 1, 4, {0, 0, 0, 0, 0},
     {{2, 0, 0}, {2, 1, 1}, {2, 5, 5}, {2, 6, 6}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{1, 6}, {1, 7}, {1, 4}, {1, 5}, {1, 3}, {1, 1}, {1, 0}, {1, 2}, {1, 10}, {1, 8}, {1, 9}, {1, 11}, {1, 128}, {1, 129}, {1, 130}, {1, 131}}},
    {"Logic3 12 button vibration", 0x31207b5, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 12, 1, 4, {0, 0, 0, 0, 0},
     {{2, 0, 0}, {2, 1, 1}, {2, 5, 5}, {2, 2, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{1, 5}, {1, 7}, {1, 4}, {1, 6}, {1, 1}, {1, 3}, {1, 2}, {1, 0}, {1, 8}, {1, 10}, {1, 11}, {1, 9}, {1, 128}, {1, 129}, {1, 130}, {1, 131}}},
    {"Interact Gaming Device", 0x262a05fd, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 10, 1, 4, {0, 0, 0, 0, 0},
     {{2, 0, 0}, {2, 1, 1}, {2, 2, 2}, {2, 5, 5}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{1, 8}, {1, 9}, {1, 6}, {1, 7}, {1, 1}, {1, 4}, {1, 3}, {1, 0}, {1, 10}, {1, 2}, {1, 5}, {1, 11}, {1, 128}, {1, 129}, {1, 130}, {1, 131}}},
    {"KeyboardMouse", 0x1, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 255, 0, 0, {0, 0, 0, 0, 0},
     {{10, 30, 32}, {10, 17, 31}, {10, 203, 205}, {10, 208, 200}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{7, 16}, {7, 73}, {7, 2}, {7, 55}, {4, 2}, {4, 1}, {4, 0}, {7, 82}, {7, 59}, {7, 29}, {7, 157}, {7, 60}, {7, 200}, {7, 205}, {7, 208}, {7, 203}}},
    {"Keyboard", 0x2, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 10, 30, 32, {10, 17, 31, 10, 203},
     {{205, 10, 208}, {200, 255, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{7, 16}, {7, 73}, {7, 2}, {7, 55}, {7, 72}, {7, 77}, {7, 80}, {7, 75}, {7, 59}, {7, 29}, {7, 157}, {7, 60}, {7, 200}, {7, 205}, {7, 208}, {7, 203}}},
    {"PLAYSTATION(R)3 Controller", 0x268054c, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 12, 1, 2, {0, 0, 0, 0, 0},
     {{2, 0, 0}, {2, 1, 1}, {0, 5, 5}, {0, 2, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{1, 8}, {1, 9}, {1, 10}, {1, 11}, {1, 12}, {1, 13}, {1, 14}, {1, 15}, {1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 4}, {1, 5}, {1, 6}, {1, 7}}},
    {"Saitek P2900 Wireless Pad", 0x40c06a3, 0, 0, {0, 0, 80, 73, 68, 86, 73, 68}, 14, 1, 4, {0, 0, 0, 0, 0},
     {{2, 0, 0}, {2, 1, 1}, {2, 5, 5}, {2, 2, 2}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
     {{1, 6}, {1, 7}, {1, 4}, {1, 5}, {1, 3}, {1, 2}, {1, 1}, {1, 0}, {1, 9}, {1, 10}, {1, 11}, {1, 8}, {1, 128}, {1, 129}, {1, 130}, {1, 131}}},
};

/* How a binding's kind reads in the saved .txt configurations (index = PC_BINDING kind
 * of an axis or button slot: the axis kinds 0-3 and 10-11, the button kinds 0-7). */
// GLOBAL: BIONICLE 0x618958
char *PcInputBindingKindNames[14] = {
    // STRING: BIONICLE 0x5e26e8
    "NOTSET",
    // STRING: BIONICLE 0x5e26dc
    "PADDIGITAL",
    // STRING: BIONICLE 0x5e26cc
    "PADANALOGUEPOS",
    // STRING: BIONICLE 0x5e26bc
    "PADANALOGUENEG",
    // STRING: BIONICLE 0x5e26ac
    "MOUSEDIGITAL",
    // STRING: BIONICLE 0x5e269c
    "MOUSEMOVEPOS",
    // STRING: BIONICLE 0x5e268c
    "MOUSEMOVENEG",
    // STRING: BIONICLE 0x5e2680
    "KEYDIGITAL",
    // STRING: BIONICLE 0x5e2670
    "KEYDIGITALPOS",
    // STRING: BIONICLE 0x5e2660
    "KEYDIGITALNEG",
    // STRING: BIONICLE 0x5e2650
    "KEYANALOGUEPAIR",
    // STRING: BIONICLE 0x5e2640
    "PADANALOGUEPAIR",
    // STRING: BIONICLE 0x5e2630
    "FORCEDMOUSEX",
    // STRING: BIONICLE 0x5e2620
    "FORCEDMOUSEY",
};

/* The hat switch's four directions as button bits, by DirectInput POV angle / 4500. */
// GLOBAL: BIONICLE 0x618990
signed char PcInputPovBits[8] = {1, 3, 2, 6, 4, 12, 8, 9};

/* The pad's stick directions as menu buttons: axis, the command's drive (1 = negative
 * direction), PS2 button bit. */
// GLOBAL: BIONICLE 0x618998
unsigned short PcInputStickButtons[12] = {1, 1, 0x1000, 0, 2, 0x2000, 1, 2, 0x4000, 0, 1, 0x8000};

/* The label (an index into TEXT_INPUT_LABELS) for each analogue slot's two directions,
 * and for each of the pad's buttons. */
// GLOBAL: BIONICLE 0x6189b0
signed char PcInputAxisLabels[10] = {14, 15, 16, 17, 29, 28, 18, 19, 20, 21};

// GLOBAL: BIONICLE 0x6189bc
signed char PcInputButtonLabels[11] = {24, 23, 25, 22, 26, 27, 33, 32, 30, 31, 0};

/* The runtime's constructor: clears the tables, loads the saved configuration, builds the
 * default command list and binds the keyboards. */
// FUNCTION: BIONICLE 0x5743c0
PC_INPUT_RUNTIME::PC_INPUT_RUNTIME() {
    int language;

    memset(devices, 0, sizeof(devices));
    memset(primary, 0, sizeof(primary));
    memset(secondary, 0, sizeof(secondary));
    memset(&mouse, 0, sizeof(mouse));
    memset(&keyboard_state, 0, sizeof(keyboard_state));
    memset(&raw_sample, 0, sizeof(raw_sample));
    ResetInputRecords();
    InitConfiguration();
    field_1b80 = -1;
    first_mouse = 1;
    field_2fcc = 0;
    field_30f9 = 0;
    pending_mask = 0;
    ClearDeviceBindings();
    SetMouseSmoothing(0.25f, 32, 0.1f);
    read_mask = 0;
    keyboard_polled = 0;
    mouse_polled = 0;
    keyboard_ui_override = 0;
    field_31bf = 0;
    InitializeDefaultRecords();
    if (PcInputStateInitializedCallback != NULL) {
        PcInputStateInitializedCallback(this);
    }
    InitKeyboardProfiles();
    InitializeDefaultSettings();
    language = NuLanguageGet();
    switch (language) {
        default:
            TextInputLabels = &PcInputLabelsEnglish;
            break;
        case 1:
            TextInputLabels = &PcInputLabelsEnglish;
            break;
        case 2:
            TextInputLabels = &PcInputLabelsFrench;
            break;
        case 5:
            TextInputLabels = &PcInputLabelsItalian;
            break;
        case 4:
            TextInputLabels = &PcInputLabelsGerman;
            break;
        case 3:
            TextInputLabels = &PcInputLabelsSpanish;
            break;
        case 8:
            TextInputLabels = &PcInputLabelsDanish;
            break;
        case 12:
            TextInputLabels = &PcInputLabelsRussian;
            break;
        case 11:
            TextInputLabels = &PcInputLabelsPolish;
            break;
    }
}

/* Forgets the command list. */
// FUNCTION: BIONICLE 0x5745e0
PC_INPUT_RUNTIME::~PC_INPUT_RUNTIME() {
    record_count = 0;
}

/* Sets the axis threshold (as a fraction of full travel), the mouse motion threshold and
 * the time the keys take to ramp an axis. */
// FUNCTION: BIONICLE 0x574600
void PC_INPUT_RUNTIME::SetMouseSmoothing(float threshold, int motion, float ramp) {
    if (threshold >= 0.0f && threshold <= 1.0f) {
        axis_threshold = (int)(threshold * 32767.0f);
    }
    if (motion > 0) {
        motion_threshold = motion;
    }
    if (ramp >= 0.0f) {
        ramp_seconds = ramp;
    }
}

/* The input runtime. */
// FUNCTION: BIONICLE 0x574680
extern "C" PC_INPUT_RUNTIME *PcInput_GetRuntime(void) {
    return nu_input_state;
}

/* Maps each of the first count PS2 pads to the next input port that has a device and binds
 * its preferred configuration. */
// FUNCTION: BIONICLE 0x574690
void PC_INPUT_RUNTIME::AutoConfigurePads(int count) {
    int pad;
    int dev;

    dev = 0;
    for (pad = 0; pad < count; pad++) {
        for (; dev < 12; dev++) {
            if (devices[dev].kind != 0) {
                NuPadSetStatus(pad, 0);
                NuPadMapPortToPS2Port(pad, dev);
                NuPadSetStatus(pad, 1);
                BindPreferredConfig(7, dev);
                dev++;
                break;
            }
        }
    }
}

/* Zeroes every port's held axis values. */
// FUNCTION: BIONICLE 0x574740
void PC_INPUT_RUNTIME::ClearDeviceBindings() {
    int device;
    int i;

    for (device = 0; device < 12; device++) {
        for (i = 0; i < 32; i++) {
            devices[device].axis_values[i].first = 0;
            devices[device].axis_values[i].second = 0;
        }
    }
}

/* The default command list: the PS2 pad's axes and buttons, then the digital ones. */
// FUNCTION: BIONICLE 0x5747d0
void PC_INPUT_RUNTIME::InitializeDefaultRecords() {
    ResetInputRecords();
    AddInputRecord(1, 0, 0x13, 0);
    AddInputRecord(2, 0, 0x11, 0);
    AddInputRecord(1, 1, 0x10, 0);
    AddInputRecord(2, 1, 0x12, 0);
    AddInputRecord(1, 2, 0x17, 0);
    AddInputRecord(2, 2, 0x15, 0);
    AddInputRecord(1, 3, 0x14, 0);
    AddInputRecord(2, 3, 0x16, 0);
    AddInputRecord(3, -1, 0xc, 0);
    AddInputRecord(3, -1, 0xd, 0);
    AddInputRecord(3, -1, 0xe, 0);
    AddInputRecord(3, -1, 0xf, 0);
    AddInputRecord(3, -1, 4, 0);
    AddInputRecord(3, -1, 5, 0);
    AddInputRecord(3, -1, 6, 0);
    AddInputRecord(3, -1, 7, 0);
    AddInputRecord(2, 4, 2, 0);
    AddInputRecord(2, 5, 0, 0);
    AddInputRecord(2, 6, 3, 0);
    AddInputRecord(2, 7, 1, 0);
    AddInputRecord(3, -1, 9, 0);
    AddInputRecord(3, -1, 0xa, 0);
    AddInputRecord(3, -1, 8, 0);
    AddInputRecord(3, -1, 0xb, 0);
}

/* A port's button, axis and hat counts. */
// FUNCTION: BIONICLE 0x574970
void PC_INPUT_RUNTIME::GetDeviceCounts(int port, int *buttons, int *axes, int *povs) {
    *buttons = devices[port].button_count;
    *axes = devices[port].axis_count;
    *povs = devices[port].pov_count;
}

/* Whether a configuration is available for the port. */
// FUNCTION: BIONICLE 0x5749d0
int PC_INPUT_RUNTIME::HasConfig(int port, int mask) {
    PC_INPUT_CONFIG *config;

    config = FindConfig(mask, port);
    return config != NULL;
}

/* Moves the configuration with the same product (or the last one) to the front of a list,
 * and copies config over the front. */
// FUNCTION: BIONICLE 0x574a00
void PC_INPUT_RUNTIME::PromoteConfig(PC_INPUT_CONFIG *records, int count, PC_INPUT_CONFIG *config) {
    int i;

    for (i = 0; i < count; i++) {
        if (config->product_id == records[i].product_id) {
            break;
        }
    }
    if (i == count) {
        i = count - 1;
    }
    if (i > 0) {
        NuMemMove(records + 1, records, i * sizeof(PC_INPUT_CONFIG));
    }
    NuMemMove(records, config, sizeof(PC_INPUT_CONFIG));
}

/* Promotes config in the primary list (16 entries). */
// FUNCTION: BIONICLE 0x574aa0
void PC_INPUT_RUNTIME::PromoteConfig(PC_INPUT_CONFIG *config) {
    PromoteConfig(primary, 16, config);
}

/* Saves a list of configurations to Mappings.dat in directory (a "VPAM" header, the
 * version 4 and the entries), and each as its own .txt and .dat when those are enabled. */
// FUNCTION: BIONICLE 0x574ac0
void PC_INPUT_RUNTIME::WriteConfiguration(PC_INPUT_CONFIG *records, int count, const char *directory) {
    char path[1024];
    FILE *f;
    int i;

    NuStrCpy(path, (char *)directory);
    // STRING: BIONICLE 0x5e25f0
    NuStrCat(path, "Mappings.dat");
    f = PCBuildUserFilePath(BH_REPLAY_WRITE_PATH(path), "", 0, "wb");
    if (f != NULL) {
        i = 0x4d415056;
        fwrite(&i, 4, 1, f);
        i = 4;
        fwrite(&i, 4, 1, f);
        fwrite(records, count * sizeof(PC_INPUT_CONFIG), 1, f);
        fclose(f);
    }
    for (i = 0; i < count; i++) {
        if (records[i].name[0] != 0) {
            if (PcInputWriteTextConfigs) {
                WriteConfigText(directory, &records[i]);
            }
            if (PcInputWriteDatConfigs) {
                WriteConfigDat(directory, &records[i]);
            }
        }
    }
}

/* Reads Mappings.dat from directory into a list of configurations (version 4 only). */
// FUNCTION: BIONICLE 0x574c10
void PC_INPUT_RUNTIME::ReadConfiguration(PC_INPUT_CONFIG *records, const char *directory) {
    char filename[1024];
    FILE *s;
    int l;
    int g;
    int from;

    g = 0;
    NuStrCpy(filename, (char *)directory);
    NuStrCat(filename, "Mappings.dat");
    s = PCBuildUserFilePath(filename, "", 0, "rb");
    BH_REPLAY_MAPPINGS(s);
    if (s != NULL) {
        fseek(s, 0, SEEK_END);
        from = (int)ftell(s);
        fseek(s, 0, SEEK_SET);
        fread(&l, 4, 1, s);
        if (l == 0x4d415056) {
            fread(&g, 4, 1, s);
            from -= 8;
        } else {
            fseek(s, 0, SEEK_SET);
        }
        if (g == 4) {
            fread(records, from, 1, s);
        }
        fclose(s);
    }
}

/* Loads the saved configuration from the user's folder. */
// FUNCTION: BIONICLE 0x574d40
void PC_INPUT_RUNTIME::InitConfiguration() {
    char directory[1024];

    // STRING: BIONICLE 0x5e2600
    sprintf(directory, "%s\\%s\\%s\\", PcGetUserFolder(), PcCompanyName, PcGameTitle);
    memset(this, 0, 16 * sizeof(PC_INPUT_CONFIG));
    ReadConfiguration(primary, directory);
}

/* Saves the configuration to the user's folder. */
// FUNCTION: BIONICLE 0x574dc0
void PC_INPUT_RUNTIME::SaveConfiguration() {
    char directory[1024];

    sprintf(directory, "%s\\%s\\%s\\", PcGetUserFolder(), PcCompanyName, PcGameTitle);
    WriteConfiguration(primary, 16, directory);
}

/* Copies a configuration name keeping only letters, digits and underscores (a file name). */
// FUNCTION: BIONICLE 0x574e30
void PC_INPUT_RUNTIME::SanitizeConfigName(const char *name, char *destination) {
    char *out;
    char *in;

    NuMemMove(destination, (void *)name, 127);
    destination[127] = 0;
    out = destination;
    in = out;
    while (*in != 0) {
        if ((*in >= 'a' && *in <= 'z') || (*in >= 'A' && *in <= 'Z') || (*in >= '0' && *in <= '9') || *in == '_') {
            *out = *in;
            out++;
        }
        in++;
    }
    *out = 0;
}

/* Writes one configuration as <name>.dat. */
// FUNCTION: BIONICLE 0x574ee0
void PC_INPUT_RUNTIME::WriteConfigDat(const char *directory, PC_INPUT_CONFIG *config) {
    char file[128];
    char path[1024];
    FILE *fp;

    if (config->name[0] == 0) {
        return;
    }
    SanitizeConfigName(config->name, file);
    // STRING: BIONICLE 0x5e260c
    strcat(file, ".dat");
    strcpy(path, directory);
    strcat(path, "\\");
    strcat(path, file);
    fp = PCBuildUserFilePath(BH_REPLAY_WRITE_PATH(path), "", 0, "wb");
    if (fp != NULL) {
        fwrite(config, sizeof(PC_INPUT_CONFIG), 1, fp);
        fclose(fp);
    }
}

/* Writes one configuration as <name>.txt. */
// FUNCTION: BIONICLE 0x574fd0
void PC_INPUT_RUNTIME::WriteConfigText(const char *directory, PC_INPUT_CONFIG *config) {
    char name[128];
    char buf[1024];
    FILE *fp;
    char text[2048];
    int size;

    if (config->name[0] == 0) {
        return;
    }
    SanitizeConfigName(config->name, name);
    // STRING: BIONICLE 0x5e2618
    strcat(name, ".txt");
    strcpy(buf, directory);
    strcat(buf, "\\");
    strcat(buf, name);
    fp = PCBuildUserFilePath(BH_REPLAY_WRITE_PATH(buf), "", 0,
                             // STRING: BIONICLE 0x5e2614
                             "w");
    if (fp != NULL) {
        FormatConfigText(text, config);
        size = NuStrLen(text);
        fwrite(text, size, 1, fp);
        fclose(fp);
    }
}

/* Formats a configuration as the text the .txt files hold: the name, product GUID and the
 * binding kinds with their axis and button numbers. */
// FUNCTION: BIONICLE 0x575100
void PC_INPUT_RUNTIME::FormatConfigText(char *destination, PC_INPUT_CONFIG *config) {
    char buf[256];
    char string[256];
    int i;

    // STRING: BIONICLE 0x5e27c0
    sprintf(string, "\t\"%s\",\t0x%x,%d,%d, {", config->name, config->product_id, config->guid_data2, config->guid_data3);
    for (i = 0; i < 8; i++) {
        int byte;
        char chr[2];

        byte = config->guid_data4[i];
        if (byte < 32) {
            sprintf(buf, "%d", byte);
            strcat(string, buf);
        } else {
            chr[0] = byte;
            chr[1] = 0;
            // STRING: BIONICLE 0x5e27b8
            sprintf(buf, "'%s'", chr);
            strcat(string, buf);
        }
        if (i < 7) {
            // STRING: BIONICLE 0x5cf76c
            strcat(string, ",");
        } else {
            // STRING: BIONICLE 0x5e27a4
            strcat(string, "}, //Guid stuff\n");
        }
    }
    NuStrCpy(destination, string);
    // STRING: BIONICLE 0x5e27a0
    NuStrCpy(string, "\t");
    for (i = 0; i < 4; i++) {
        // STRING: BIONICLE 0x5e2794
        sprintf(buf, "%s,%d,%d, ", PcInputBindingKindNames[config->axes[i][0]], config->axes[i][1], config->axes[i][2]);
        NuStrCat(string, buf);
    }
    // STRING: BIONICLE 0x5e2778
    NuStrCat(string, "//analogue thumb sticks\n");
    NuStrCat(destination, string);
    NuStrCpy(string, "\t");
    for (i = 0; i < 4; i++) {
        sprintf(buf, "%s,%d,%d, ", PcInputBindingKindNames[config->axes[i + 4][0]], config->axes[i + 4][1], config->axes[i + 4][2]);
        NuStrCat(string, buf);
    }
    // STRING: BIONICLE 0x5e2758
    NuStrCat(string, "//analogue shoulder buttons\n");
    NuStrCat(destination, string);
    NuStrCpy(string, "\t");
    for (i = 0; i < 4; i++) {
        // STRING: BIONICLE 0x5e2750
        sprintf(buf, "%s,%d, ", PcInputBindingKindNames[config->buttons[i][0]], config->buttons[i][1]);
        NuStrCat(string, buf);
    }
    // STRING: BIONICLE 0x5e2740
    NuStrCat(string, "//l2,r2,l1,r1\n");
    NuStrCat(destination, string);
    NuStrCpy(string, "\t");
    for (i = 0; i < 4; i++) {
        sprintf(buf, "%s,%d, ", PcInputBindingKindNames[config->buttons[i + 4][0]], config->buttons[i + 4][1]);
        NuStrCat(string, buf);
    }
    // STRING: BIONICLE 0x5e2724
    NuStrCat(string, "//rup,rright,rdown,rleft\n");
    NuStrCat(destination, string);
    NuStrCpy(string, "\t");
    for (i = 0; i < 4; i++) {
        sprintf(buf, "%s,%d, ", PcInputBindingKindNames[config->buttons[i + 8][0]], config->buttons[i + 8][1]);
        NuStrCat(string, buf);
    }
    // STRING: BIONICLE 0x5e270c
    NuStrCat(string, "//select,l3,r3,start\n");
    NuStrCat(destination, string);
    NuStrCpy(string, "\t");
    for (i = 0; i < 4; i++) {
        sprintf(buf, "%s,%d, ", PcInputBindingKindNames[config->buttons[i + 12][0]], config->buttons[i + 12][1]);
        NuStrCat(string, buf);
    }
    // STRING: BIONICLE 0x5e26f0
    NuStrCat(string, "//lup,lright,ldown,lleft\n");
    NuStrCat(destination, string);
}

/* Builds the configuration for a port from its current bindings (the inverse of
 * BindPreferredConfig): each command's binding goes to the axis or button slot it drives. */
// FUNCTION: BIONICLE 0x575670
void PC_INPUT_RUNTIME::ExportConfig(int port, PC_INPUT_CONFIG *config) {
    PC_INPUT_BINDING *record;
    int i;
    int type;
    int drive;
    int axisIndex;
    int button;
    int len;

    record = devices[port].bindings;
    for (i = 0; i < 8; i++) {
        config->axes[i][0] = 0;
        config->axes[i][1] = 0xff;
        config->axes[i][2] = 0xff;
    }
    for (i = 0; i < 16; i++) {
        config->buttons[i][0] = 0;
        config->buttons[i][1] = 0;
    }
    for (i = 0; i < record_count; i++) {
        drive = commands[i].active;
        axisIndex = commands[i].axis;
        button = commands[i].button;
        type = record[i].kind;
        if (type != 0 && axisIndex >= 0) {
            if (type == 12 || type == 13) {
                config->axes[axisIndex][0] = type;
                config->axes[axisIndex][1] = (unsigned char)record[i].value;
                config->axes[axisIndex][2] = config->axes[axisIndex][1];
            } else if (type == 2 || type == 3) {
                config->axes[axisIndex][1] = (unsigned char)record[i].value;
                config->axes[axisIndex][2] = (unsigned char)record[i].value;
                if (drive == 3) {
                    if (type == 2) {
                        config->axes[axisIndex][0] = 2;
                    } else {
                        config->axes[axisIndex][0] = 3;
                    }
                } else if ((drive == 2 && type == 2) || (drive == 1 && type == 3)) {
                    config->axes[axisIndex][0] = 2;
                } else {
                    config->axes[axisIndex][0] = 3;
                }
            } else if (type == 1) {
                config->axes[axisIndex][0] = 11;
                if (drive == 2 || drive == 3) {
                    config->axes[axisIndex][2] = (unsigned char)record[i].value;
                } else {
                    config->axes[axisIndex][1] = (unsigned char)record[i].value;
                }
            } else if (type == 7) {
                config->axes[axisIndex][0] = 10;
                if (drive == 2 || drive == 3) {
                    config->axes[axisIndex][2] = (unsigned char)record[i].value;
                } else {
                    config->axes[axisIndex][1] = (unsigned char)record[i].value;
                }
            }
        }
        if (type != 0 && button >= 0 && (type == 2 || type == 3 || type == 1 || type == 7 || type == 4 || type == 5 || type == 6 || type == 12 || type == 13)) {
            config->buttons[button][0] = type;
            config->buttons[button][1] = (unsigned char)record[i].value;
        }
    }
    for (i = 0; i < 8; i++) {
        if (config->axes[i][1] == 0xff || config->axes[i][2] == 0xff) {
            config->axes[i][0] = 0;
            config->axes[i][2] = 0;
            config->axes[i][1] = 0;
        }
    }
    memset(config, 0, 128);
    len = NuStrLen(devices[port].name);
    NuMemMove(config->name, devices[port].name, len);
    config->product_id = devices[port].product_id;
    config->guid_data2 = devices[port].guid_data2;
    config->guid_data3 = devices[port].guid_data3;
    for (i = 0; i < 8; i++) {
        config->guid_data4[i] = devices[port].guid_data4[i];
    }
    config->button_count = devices[port].button_count;
    config->pov_count = devices[port].pov_count;
    config->axis_count = devices[port].axis_count;
}

/* Finds the configuration for a port's product: in the secondary list (mask 4), the
 * primary list (2) and the built-in ones (1), in that order. */
// FUNCTION: BIONICLE 0x575ba0
PC_INPUT_CONFIG *PC_INPUT_RUNTIME::FindConfig(int mask, int port) {
    int i;

    if (port < 0) {
        return NULL;
    }
    if (mask & 4) {
        for (i = 0; i < 16; i++) {
            if (secondary[i].product_id == devices[port].product_id) {
                return &secondary[i];
            }
        }
    }
    if (mask & 2) {
        for (i = 0; i < 16; i++) {
            if (primary[i].product_id == devices[port].product_id) {
                return &primary[i];
            }
        }
    }
    if (mask & 1) {
        for (i = 0; i < sizeof(PcStaticInputConfigs) / sizeof(PC_INPUT_CONFIG); i++) {
            if (PcStaticInputConfigs[i].product_id == devices[port].product_id) {
                return &PcStaticInputConfigs[i];
            }
        }
    }
    return NULL;
}

/* Finds a configuration by name, in the same lists as FindConfig. */
// FUNCTION: BIONICLE 0x575cd0
PC_INPUT_CONFIG *PC_INPUT_RUNTIME::FindConfigByName(int mask, const char *name) {
    int i;

    if (mask & 4) {
        for (i = 0; i < 16; i++) {
            if (NuStrICmp(secondary[i].name, (char *)name) == 0) {
                return &PcStaticInputConfigs[i];
            }
        }
    }
    if (mask & 2) {
        for (i = 0; i < 16; i++) {
            if (NuStrICmp(primary[i].name, (char *)name) == 0) {
                return &PcStaticInputConfigs[i];
            }
        }
    }
    if (mask & 1) {
        for (i = 0; i < sizeof(PcStaticInputConfigs) / sizeof(PC_INPUT_CONFIG); i++) {
            if (NuStrICmp(PcStaticInputConfigs[i].name, (char *)name) == 0) {
                return &PcStaticInputConfigs[i];
            }
        }
    }
    return NULL;
}

/* Binds a port to the configuration FindConfig gives it: each command's binding is read
 * from the configuration's axis or button slot. Locals named for their /Od stack order
 * (tools/odrank.py). */
// FUNCTION: BIONICLE 0x575de0
void PC_INPUT_RUNTIME::BindPreferredConfig(int mask, int port) {
    PC_INPUT_CONFIG *p;
    int i;
    int stick;
    int buttonIndex;
    int type;
    int minusKey;
    int plusKey;
    int data;

    devices[port].config_dirty = 0;
    p = FindConfig(mask, port);
    devices[port].config_present = p != NULL;
    if (p != NULL) {
        for (i = 0; i < 32; i++) {
            devices[port].bindings[i].kind = 0;
            devices[port].bindings[i].value = 0;
        }
        devices[port].config_installed = 1;
        for (i = 0; i < 32; i++) {
            if (commands[i].active != 0) {
                stick = commands[i].axis;
                buttonIndex = commands[i].button;
                if (stick >= 0) {
                    type = p->axes[stick][0];
                    minusKey = p->axes[stick][1];
                    plusKey = p->axes[stick][2];
                    switch (type) {
                        case 2:
                        case 3:
                        case 12:
                        case 13:
                            devices[port].bindings[i].value = plusKey;
                            devices[port].bindings[i].kind = type;
                            break;
                        case 10:
                            devices[port].bindings[i].kind = 7;
                            if (commands[i].active == 2) {
                                devices[port].bindings[i].value = plusKey;
                            } else {
                                devices[port].bindings[i].value = minusKey;
                            }
                            break;
                        case 11:
                            devices[port].bindings[i].kind = 1;
                            if (commands[i].active == 2) {
                                devices[port].bindings[i].value = plusKey;
                            } else {
                                devices[port].bindings[i].value = minusKey;
                            }
                            break;
                    }
                }
                if (buttonIndex >= 0 && buttonIndex < 16 && devices[port].bindings[i].kind == 0) {
                    type = p->buttons[buttonIndex][0];
                    data = p->buttons[buttonIndex][1];
                    switch (type) {
                        case 1:
                        case 2:
                        case 3:
                        case 4:
                        case 7:
                            devices[port].bindings[i].value = data;
                            devices[port].bindings[i].kind = type;
                            break;
                        case 5:
                        case 6:
                            devices[port].bindings[i].value = data;
                            devices[port].bindings[i].kind = type;
                            break;
                    }
                }
            }
        }
    }
}

/* Names and binds the two keyboard ports (10: keyboard and mouse, 11: keyboard only). */
// FUNCTION: BIONICLE 0x5761f0
void PC_INPUT_RUNTIME::InitKeyboardProfiles() {
    if (nu_keyboard_owner.HasDevice()) {
        // STRING: BIONICLE 0x5c73f8
        NuStrCpy(devices[10].name, "KeyboardMouse");
        devices[10].kind = PC_INPUT_DEVICE_KEYBOARD_MOUSE;
        devices[10].product_id = 1;
        devices[10].config_dirty = 1;
        devices[10].capabilities_valid = 1;
        devices[10].button_count = 0xff;
        BindPreferredConfig(3, 10);
        // STRING: BIONICLE 0x5c73dc
        NuStrCpy(devices[11].name, "Keyboard");
        devices[11].kind = PC_INPUT_DEVICE_KEYBOARD;
        devices[11].product_id = 2;
        devices[11].config_dirty = 1;
        devices[11].capabilities_valid = 1;
        devices[11].button_count = 0xff;
        BindPreferredConfig(3, 11);
    }
}

/* Counts an XInput pad's buttons and hats from its capabilities (the Xbox 360 pad is
 * fixed at 10 buttons and a hat). */
// FUNCTION: BIONICLE 0x5762d0
void PC_INPUT_RUNTIME::InitXInputCaps(const PC_XINPUT_CAPABILITIES *caps, PC_INPUT_DEVICE *device) {
    int i;

    device->pov_count = 0;
    device->button_count = 0;
    device->axis_count = 5;
    if (device->product_id == 0x28e045e) {
        device->button_count = 10;
        device->pov_count = 1;
    } else {
        for (i = 0; i < 32; i++) {
            if (caps->gamepad.buttons & (1 << i)) {
                device->button_count++;
            }
        }
        if ((caps->gamepad.buttons & 0xf) == 0xf) {
            device->pov_count++;
            device->button_count -= 4;
        }
    }
}

/* Reads a port's raw state: an XInput pad (ports 0-3) or a DirectInput joystick, as 32
 * axes and 132 button flags (128 buttons, then the hat as four).
 * Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x576390
int PC_INPUT_RUNTIME::SampleDevice(int port, PC_INPUT_RAW_SAMPLE *sample) {
    unsigned short bit;
    PC_XINPUT_CAPABILITIES caps;
    PC_XINPUT_STATE xstate;
    DWORD xresult;
    PC_DI_JOYSTICK_STATE s;
    NuKeyboardDevice *device;
    HRESULT res;
    int p;

    memset(sample->axes, 0, sizeof(sample->axes));
    memset(sample->buttons, 0, sizeof(sample->buttons));
    if (port < 0) {
        return 0;
    }
    if (port < 4) {
        BH_REPLAY_XINPUT_STATE(xresult = XInputGetState(port, &xstate), port, xresult, &xstate);
        if (devices[port].kind != PC_INPUT_DEVICE_XINPUT) {
            return 0;
        }
        if (xresult == 0) {
            if (!devices[port].capabilities_valid) {
                BH_REPLAY_XINPUT_CAPS(xresult = XInputGetCapabilities(port, 1, &caps), port, xresult, &caps);
                devices[port].capabilities_valid = xresult == 0;
                if (devices[port].capabilities_valid) {
                    InitXInputCaps(&caps, &devices[port]);
                }
            }
            bit = xstate.gamepad.buttons;
            sample->buttons[7] = (bit & 0x10) != 0;
            sample->buttons[6] = (bit & 0x20) != 0;
            sample->buttons[128] = (bit & 1) != 0;
            sample->buttons[130] = (bit & 2) != 0;
            sample->buttons[131] = (bit & 4) != 0;
            sample->buttons[129] = (bit & 8) != 0;
            sample->buttons[3] = (bit & 0x8000) != 0;
            sample->buttons[1] = (bit & 0x2000) != 0;
            sample->buttons[0] = (bit & 0x1000) != 0;
            sample->buttons[2] = (bit & 0x4000) != 0;
            sample->buttons[4] = (bit & 0x100) != 0;
            sample->buttons[5] = (bit & 0x200) != 0;
            sample->buttons[8] = (bit & 0x40) != 0;
            sample->buttons[9] = (bit & 0x80) != 0;
            sample->axes[0] = xstate.gamepad.thumb_lx;
            if (xstate.gamepad.thumb_ly == -32768) {
                xstate.gamepad.thumb_ly++;
            }
            sample->axes[1] = -xstate.gamepad.thumb_ly;
            sample->axes[3] = xstate.gamepad.thumb_rx;
            if (xstate.gamepad.thumb_ry == -32768) {
                xstate.gamepad.thumb_ry++;
            }
            sample->axes[4] = -xstate.gamepad.thumb_ry;
            sample->axes[2] = (xstate.gamepad.left_trigger - xstate.gamepad.right_trigger) << 7;
            return 1;
        }
        return 0;
    }
    device = devices[port].device;
    if (device == NULL) {
        return 0;
    }
    res = device->Poll();
    if (res < 0) {
        res = device->Acquire();
        if (res != 0 || res != 1) {
            return 0;
        }
    }
    res = device->GetDeviceState(sizeof(s), &s);
    if (res != 0) {
        return 0;
    }
    if (s.axes[0] < 30000) {
        s.axes[0] = s.axes[0];
    }
    sample->axes[0] = s.axes[0];
    sample->axes[1] = s.axes[1];
    sample->axes[2] = s.axes[2];
    sample->axes[3] = s.axes[3];
    sample->axes[4] = s.axes[4];
    sample->axes[5] = s.axes[5];
    sample->axes[6] = s.axes[6];
    sample->axes[7] = s.axes[7];
    sample->axes[8] = s.extended_axes[0];
    sample->axes[9] = s.extended_axes[1];
    sample->axes[10] = s.extended_axes[2];
    sample->axes[11] = s.extended_axes[3];
    sample->axes[12] = s.extended_axes[4];
    sample->axes[13] = s.extended_axes[5];
    sample->axes[14] = s.extended_axes[6];
    sample->axes[15] = s.extended_axes[7];
    sample->axes[16] = s.extended_axes[8];
    sample->axes[17] = s.extended_axes[9];
    sample->axes[18] = s.extended_axes[10];
    sample->axes[19] = s.extended_axes[11];
    sample->axes[20] = s.extended_axes[12];
    sample->axes[21] = s.extended_axes[13];
    sample->axes[22] = s.extended_axes[14];
    sample->axes[23] = s.extended_axes[15];
    sample->axes[24] = s.extended_axes[16];
    sample->axes[25] = s.extended_axes[17];
    sample->axes[26] = s.extended_axes[18];
    sample->axes[27] = s.extended_axes[19];
    sample->axes[28] = s.extended_axes[20];
    sample->axes[29] = s.extended_axes[21];
    sample->axes[30] = s.extended_axes[22];
    sample->axes[31] = s.extended_axes[23];
    NuMemMove(sample->buttons, s.buttons, devices[port].button_count);
    p = s.pov[0];
    if (p >= 0) {
        p = p / 4500;
        sample->buttons[128] = (PcInputPovBits[p] & 1) != 0;
        sample->buttons[129] = (PcInputPovBits[p] & 2) != 0;
        sample->buttons[130] = (PcInputPovBits[p] & 4) != 0;
        sample->buttons[131] = (PcInputPovBits[p] & 8) != 0;
    } else {
        sample->buttons[131] = 0;
        sample->buttons[130] = 0;
        sample->buttons[129] = 0;
        sample->buttons[128] = 0;
    }
    return 1;
}

/* Polls the keyboard once a frame. */
// FUNCTION: BIONICLE 0x5769b0
int PC_INPUT_RUNTIME::PollKeyboardOnce() {
    if (!keyboard_polled) {
        keyboard_polled = 1;
        keyboard_state = nu_keyboard_owner.PollKeyboard();
    }
    return 1;
}

/* Polls the mouse once a frame: its position change (wrapped to 16 bits), and the button
 * flags with those newly pressed. Returns whether there was a new sample. */
// FUNCTION: BIONICLE 0x5769f0
int PC_INPUT_RUNTIME::UpdateMouse() {
    int axes;
    int buttons;
    int idx;
    unsigned int prev;
    const PC_DI_MOUSE_STATE *s;
    int change;

    if (!mouse_polled) {
        nu_keyboard_owner.GetMouseCaps(&axes, &buttons);
        mouse_polled = 1;
        s = nu_keyboard_owner.PollMouse();
        mouse.previous[0] = mouse.current[0];
        mouse.previous[1] = mouse.current[1];
        mouse.previous[2] = mouse.current[2];
        if (s != NULL) {
            mouse.current[0] = s->axes[0];
            mouse.current[1] = s->axes[1];
            mouse.current[2] = s->axes[2];
            if (first_mouse) {
                first_mouse = 0;
                mouse.previous[0] = s->axes[0];
                mouse.previous[1] = s->axes[1];
                mouse.previous[2] = s->axes[2];
            }
            change = mouse.current[0] - mouse.previous[0];
            if (change > 0x7fff) {
                change -= 0x10000;
            }
            if (change < -0x8000) {
                change += 0x10000;
            }
            mouse.delta[0] = change;
            change = mouse.current[1] - mouse.previous[1];
            if (change > 0x7fff) {
                change -= 0x10000;
            }
            if (change < -0x8000) {
                change += 0x10000;
            }
            mouse.delta[1] = change;
            change = mouse.current[2] - mouse.previous[2];
            if (change > 0x7fff) {
                change -= 0x10000;
            }
            if (change < -0x8000) {
                change += 0x10000;
            }
            mouse.delta[2] = change;
            prev = mbuttons;
            mbuttons = 0;
            for (idx = 0; idx < buttons; idx++) {
                if (mouse.buttons[idx]) {
                    mbuttons |= 1 << idx;
                }
            }
            PcMousePressedMask = (mbuttons ^ prev) & mbuttons;
            memset(mouse.buttons, 0, 8);
            NuMemMove(mouse.buttons, (void *)s->buttons, buttons);
            return 1;
        }
        memset(mouse.buttons, 0, 8);
        memset(mouse.buttons_old, 0, 8);
        mouse.previous[0] = mouse.current[0];
        mouse.previous[1] = mouse.current[1];
        mouse.previous[2] = mouse.current[2];
        mouse.delta[2] = 0;
        mouse.delta[1] = 0;
        mouse.delta[0] = 0;
    }
    return 0;
}

/* Turns a port's raw state into PS2 pad values: for each command, reads its binding (key,
 * mouse or pad), drives the axis (keys ramp it) and sets the button bit.
 * Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x576d20
int PC_INPUT_RUNTIME::TranslateBindings(int port, PC_INPUT_SAMPLE *out, int valid, PC_INPUT_RAW_SAMPLE *raw, PC_INPUT_MOUSE *motion, char **keys) {
    char *key_state;
    short sums[8];
    char unused_b;
    int in;
    int value1;
    int idx;
    int step;
    char pressed;
    char digitalNum;
    int n;
    char unu;
    unsigned int buttonsValue;

    buttonsValue = 0;
    key_state = *keys;
    unu = 0;
    unused_b = 0;
    digitalNum = 1;
    idx = port;
    if (ramp_seconds == 0.0f) {
        step = 0x8000;
    } else {
        step = (int)(32768.0f / ramp_seconds * NuTimeGetFrameTime());
        if (step == 0) {
            step = 1;
        }
    }
    for (n = 0; n < 8; n++) {
        sums[n] = 0;
    }
    for (n = 0; n < record_count; n++) {
        digitalNum = 1;
        in = devices[idx].bindings[n].value;
        pressed = 0;
        if (in >= 0) {
            switch (devices[idx].bindings[n].kind) {
                case PC_BINDING_MOUSE_BUTTON:
                    pressed = motion->buttons[in];
                    break;
                case PC_BINDING_MOUSE_AXIS:
                    pressed = motion->delta[in] > 0;
                    break;
                case PC_BINDING_MOUSE_AXIS_REVERSED:
                    pressed = motion->delta[in] < 0;
                    break;
                case PC_BINDING_KEY:
                    pressed = key_state[in];
                    if (pressed) {
                        pressed = pressed;
                    }
                    break;
                case PC_BINDING_JOYSTICK_BUTTON:
                    if (valid) {
                        pressed = raw->buttons[in];
                    }
                    break;
                case PC_BINDING_JOYSTICK_AXIS:
                case PC_BINDING_JOYSTICK_AXIS_REVERSED:
                    if (valid) {
                        value1 = raw->axes[in];
                        if (devices[idx].bindings[n].kind == PC_BINDING_JOYSTICK_AXIS_REVERSED) {
                            value1 = -value1;
                        }
                        if (value1 > 0x7fff) {
                            value1 = 0x7fff;
                        }
                        pressed = value1 > axis_threshold;
                        if (commands[n].active == 2 || commands[n].active == 3) {
                            if (value1 > 0) {
                                devices[idx].axis_values[n].first = value1;
                            } else {
                                devices[idx].axis_values[n].first = 0;
                            }
                        } else {
                            if (value1 < 0) {
                                devices[idx].axis_values[n].first = value1;
                            } else {
                                devices[idx].axis_values[n].first = 0;
                            }
                        }
                        digitalNum = 0;
                    }
                    break;
            }
            if (commands[n].button >= 0) {
                if (pressed) {
                    buttonsValue |= 1 << commands[n].button;
                } else if (!digitalNum) {
                    if (devices[idx].axis_values[n].first > axis_threshold) {
                        buttonsValue |= 1 << commands[n].button;
                    }
                    if (devices[idx].axis_values[n].first < -axis_threshold) {
                        buttonsValue |= 1 << commands[n].button;
                    }
                }
            }
        }
        if (commands[n].axis >= 0) {
            if (digitalNum) {
                if (pressed) {
                    if (commands[n].active == 2 || commands[n].active == 3) {
                        value1 = devices[idx].axis_values[n].first;
                        value1 += step;
                        if (value1 > 0x7fff) {
                            value1 = 0x7fff;
                        }
                        devices[idx].axis_values[n].first = value1;
                    } else {
                        value1 = devices[idx].axis_values[n].first;
                        value1 -= step;
                        if (value1 < -0x8000) {
                            value1 = -0x8000;
                        }
                        devices[idx].axis_values[n].first = value1;
                    }
                } else {
                    value1 = devices[idx].axis_values[n].first;
                    if (value1 < 0) {
                        value1 += step;
                        if (value1 > 0) {
                            value1 = 0;
                        }
                    } else {
                        value1 -= step;
                        if (value1 < 0) {
                            value1 = 0;
                        }
                    }
                    devices[idx].axis_values[n].first = value1;
                }
            }
            sums[commands[n].axis] += devices[idx].axis_values[n].first;
        }
    }
    out->analog[0] = (sums[0] + 0x8000) >> 8;
    out->analog[1] = (sums[1] + 0x8000) >> 8;
    out->analog[2] = (sums[2] + 0x8000) >> 8;
    out->analog[3] = (sums[3] + 0x8000) >> 8;
    out->analog[4] = sums[4] >> 7;
    out->analog[5] = sums[5] >> 7;
    out->analog[6] = sums[6] >> 7;
    out->analog[7] = sums[7] >> 7;
    out->buttons = buttonsValue;
    return 1;
}

/* Makes the next mouse sample start from rest. */
// FUNCTION: BIONICLE 0x577380
void PC_INPUT_RUNTIME::ResetMouseAccumulation() {
    field_30f9 = 1;
    pending_mask = -1;
}

/* Turns the keyboard menu mode on or off. */
// FUNCTION: BIONICLE 0x5773b0
void PC_INPUT_RUNTIME::SetKeyboardUiOverride(int value) {
    if (keyboard_ui_override != value) {
        ResetMouseAccumulation();
    }
    keyboard_ui_override = value;
}

/* The keys that press menu buttons (the arrows, Enter, Escape, Backspace, Space). */
// FUNCTION: BIONICLE 0x5773e0
void PC_INPUT_RUNTIME::InitializeDefaultSettings() {
    ui_key_count = 8;
    ui_keys[0].key = 0xc8;
    ui_keys[0].buttons = 0x1000;
    ui_keys[1].key = 0xcd;
    ui_keys[1].buttons = 0x2000;
    ui_keys[2].key = 0xd0;
    ui_keys[2].buttons = 0x4000;
    ui_keys[3].key = 0xcb;
    ui_keys[3].buttons = 0x8000;
    ui_keys[4].key = 0x1c;
    ui_keys[4].buttons = 0x40;
    ui_keys[5].key = 1;
    ui_keys[5].buttons = 0x10;
    ui_keys[6].key = 0xe;
    ui_keys[6].buttons = 0x10;
    ui_keys[7].key = 0x39;
    ui_keys[7].buttons = 0x40;
}

/* The command bound to a PS2 button (a digital command), or -1. */
// FUNCTION: BIONICLE 0x5774c0
int PC_INPUT_RUNTIME::FindRecordForButton(int button) {
    int i;

    for (i = 0; i < record_count; i++) {
        if (commands[i].active == 3 && commands[i].button == button) {
            return i;
        }
    }
    return -1;
}

/* The command that drives a PS2 axis in a direction, or -1. */
// FUNCTION: BIONICLE 0x577530
int PC_INPUT_RUNTIME::FindRecordForAxis(int axis, int active) {
    int i;

    for (i = 0; i < record_count; i++) {
        if (commands[i].active == active && commands[i].axis == axis) {
            return i;
        }
    }
    return -1;
}

/* In the menus, adds the buttons the keyboard and mouse press to a pad's: the pad's own
 * buttons become Cross, its hat and stick the d-pad, plus the keys of ui_keys and the
 * mouse buttons and wheel. */
// FUNCTION: BIONICLE 0x5775a0
unsigned int PC_INPUT_RUNTIME::CombineUiButtons(int port, unsigned int buttons) {
    int k;
    int val;
    int v1;
    int type;
    int i;

    if (port >= 0 && port < 10) {
        i = FindRecordForButton(6);
        if (i < 0 || devices[port].bindings[i].kind == 0) {
            buttons &= 0x810;
            for (i = 0; i < devices[port].button_count; i++) {
                if (raw_sample.buttons[i]) {
                    buttons |= 0x40;
                    break;
                }
            }
        } else {
            buttons &= 0x850;
        }
        if (devices[port].pov_count > 0) {
            if (raw_sample.buttons[128]) {
                buttons |= 0x1000;
            }
            if (raw_sample.buttons[129]) {
                buttons |= 0x2000;
            }
            if (raw_sample.buttons[130]) {
                buttons |= 0x4000;
            }
            if (raw_sample.buttons[131]) {
                buttons |= 0x8000;
            }
        }
        for (k = 0; k < 4; k++) {
            i = FindRecordForAxis(PcInputStickButtons[k * 3], PcInputStickButtons[k * 3 + 1]);
            if (i >= 0) {
                type = devices[port].bindings[i].kind;
                v1 = devices[port].bindings[i].value;
                if (v1 >= 0 && (type == 3 || type == 2)) {
                    val = raw_sample.axes[v1];
                    if (type == 3) {
                        val = -val;
                    }
                    if (PcInputStickButtons[k * 3 + 1] == 1) {
                        if (val < -axis_threshold) {
                            buttons |= PcInputStickButtons[k * 3 + 2];
                        }
                    } else if (val > axis_threshold) {
                        buttons |= PcInputStickButtons[k * 3 + 2];
                    }
                }
            }
        }
    } else {
        buttons = 0;
    }
    for (i = 0; i < ui_key_count; i++) {
        if (PcInput_KeyDown(ui_keys[i].key)) {
            buttons |= ui_keys[i].buttons;
        }
    }
    if (mouse.buttons[0]) {
        buttons |= 0x40;
    }
    if (mouse.buttons[1]) {
        buttons |= 0x10;
    }
    if (mouse.delta[2] > 0) {
        buttons |= 0x1000;
    }
    if (mouse.delta[2] < 0) {
        buttons |= 0x4000;
    }
    return buttons;
}

/* Copies a port's bindings to (or from) the shared binding table. */
// FUNCTION: BIONICLE 0x5778c0
void PC_INPUT_RUNTIME::CopyBindings(int port, int to_shared) {
    if (port < 0) {
        return;
    }
    if (to_shared) {
        NuMemMove(shared_bindings, devices[port].bindings, 0x80);
    } else {
        NuMemMove(devices[port].bindings, shared_bindings, 0x80);
    }
}

/* The kind of a shared binding. */
// FUNCTION: BIONICLE 0x577940
int PC_INPUT_RUNTIME::GetSharedBindingKind(int index) {
    return shared_bindings[index].kind;
}

/* Scans every port not in excluded_mask for a new input (a key, a mouse button or movement,
 * a pad axis or button), leaving what it found in captured_kind, captured_value and
 * captured_port (-1 for nothing): how the configuration screen binds a control. */
// FUNCTION: BIONICLE 0x577960
void PC_INPUT_RUNTIME::CaptureBinding() {
    int z;
    int my;
    int mx;
    int ax;
    int btn;
    int ok;
    int i;
    int port;

    nu_keyboard_owner.GetMouseCaps(&ax, &btn);
    captured_port = -1;
    PollKeyboardOnce();
    UpdateMouse();
    capture_requested = 1;
    for (port = 0; port < 12; port++) {
        if (!((1 << port) & excluded_mask)) {
            ok = SampleDevice(port, &raw_sample);
            if (port >= 10 && port < 12) {
                ok = 1;
            }
            if (ok) {
                if (port >= 10 && port < 12) {
                    for (i = 0; i < 256; i++) {
                        if (keyboard_state[i]) {
                            captured_kind = 7;
                            captured_value = i;
                            if (port == 10) {
                                if (ax < 2 || btn < 2) {
                                    port = 11;
                                }
                            }
                            captured_port = port;
                            return;
                        }
                    }
                    if (port == 10 && ax >= 2 && btn >= 2) {
                        for (i = 0; i < 8; i++) {
                            if (mouse.buttons[i]) {
                                captured_kind = 4;
                                captured_value = i;
                                captured_port = port;
                                return;
                            }
                        }
                        if (!capture_keyboard_only) {
                            mx = mouse.current[0] - committed_mouse[0];
                            my = mouse.current[1] - committed_mouse[1];
                            z = mouse.current[2] - committed_mouse[2];
                            if (mx > 0x7fff) {
                                mx -= 0x10000;
                            }
                            if (mx < -0x8000) {
                                mx += 0x10000;
                            }
                            if (my > 0x7fff) {
                                my -= 0x10000;
                            }
                            if (my < -0x8000) {
                                my += 0x10000;
                            }
                            if (z > 0x7fff) {
                                z -= 0x10000;
                            }
                            if (z < -0x8000) {
                                z += 0x10000;
                            }
                            if (abs(mx) > abs(my)) {
                                if (abs(mx) > motion_threshold) {
                                    if (mx > 0) {
                                        captured_kind = 5;
                                    } else {
                                        captured_kind = 6;
                                    }
                                    captured_value = 0;
                                    captured_port = port;
                                    return;
                                }
                            } else if (abs(my) > motion_threshold) {
                                if (my > 0) {
                                    captured_kind = 5;
                                } else {
                                    captured_kind = 6;
                                }
                                captured_value = 1;
                                captured_port = port;
                                return;
                            }
                            if (z != 0) {
                                if (z > 0) {
                                    captured_kind = 5;
                                } else {
                                    captured_kind = 6;
                                }
                                captured_value = 2;
                                captured_port = port;
                                return;
                            }
                        }
                    }
                } else {
                    if (!capture_keyboard_only) {
                        for (i = 0; i < 32; i++) {
                            if (raw_sample.axes[i] > 0x4000) {
                                captured_kind = 2;
                                captured_value = i;
                                captured_port = port;
                                return;
                            }
                            if (raw_sample.axes[i] < -0x4000) {
                                captured_kind = 3;
                                captured_value = i;
                                captured_port = port;
                                return;
                            }
                        }
                    }
                    for (i = 0; i < devices[port].button_count; i++) {
                        if (raw_sample.buttons[i]) {
                            captured_kind = 1;
                            captured_value = i;
                            captured_port = port;
                            return;
                        }
                    }
                    for (i = 128; i <= 131; i++) {
                        if (raw_sample.buttons[i]) {
                            captured_kind = 1;
                            captured_value = i;
                            captured_port = port;
                            return;
                        }
                    }
                }
            }
        }
    }
}

/* Reads a port's PS2 pad values (what NuPadReadPS returns): rescans the devices when a
 * rescan is pending, samples and translates the port once a frame, and handles a pending
 * binding capture and the menu-mode mouse reset. */
// FUNCTION: BIONICLE 0x577e80
int PC_INPUT_RUNTIME::ReadSample(int port, unsigned char *lx, unsigned char *ly, unsigned char *rx, unsigned char *ry, unsigned char *l1, unsigned char *l2, unsigned char *r1, unsigned char *r2, unsigned int *buttons) {
    PC_INPUT_SAMPLE *state;
    int valid;
    int first;

    valid = 0;
    first = 0;
    if (!keyboard_polled && nu_keyboard_owner.rescan_count > 0) {
        nu_keyboard_owner.rescan_timer = nu_keyboard_owner.rescan_timer - NuTimeGetFrameTime();
        if (nu_keyboard_owner.rescan_timer <= 0.0f) {
            nu_keyboard_owner.rescan_timer = nu_keyboard_owner.rescan_timer + nu_keyboard_owner.rescan_interval;
            nu_keyboard_owner.rescan_count--;
            nu_keyboard_owner.RescanDevices();
        }
    }
    PollKeyboardOnce();
    UpdateMouse();
    if (port == 0) {
        if (field_30f9 && pending_mask == 0) {
            field_30f9 = 0;
        }
        pending_mask = 0;
        if (capture_requested != capture_last) {
            CommitMouseRanges();
        }
        capture_last = capture_requested;
        capture_requested = 0;
        if (field_2fcc) {
            field_2fcc = 0;
            CaptureBinding();
        } else {
            captured_port = -1;
        }
    }
    state = &devices[port].sample;
    if (!((1 << port) & read_mask)) {
        first = 1;
        read_mask |= 1 << port;
        valid = SampleDevice(port, &raw_sample);
        if (port >= 10 && port < 12) {
            valid = 1;
        }
        TranslateBindings(port, state, valid, &raw_sample, &mouse, &keyboard_state);
        if (keyboard_ui_override) {
            state->buttons = CombineUiButtons(port, state->buttons);
        }
    }
    if (pc_app_active == 0) {
        *lx = 0x80;
        *ly = 0x80;
        *rx = 0x80;
        *ry = 0x80;
        *l1 = 0x80;
        *l2 = 0x80;
        *r1 = 0x80;
        *r2 = 0x80;
        *buttons = 0;
    } else {
        *lx = state->analog[0];
        *ly = state->analog[1];
        *rx = state->analog[2];
        *ry = state->analog[3];
        *l1 = state->analog[4];
        *l2 = state->analog[5];
        *r1 = state->analog[6];
        *r2 = state->analog[7];
        *buttons = state->buttons;
    }
    if (field_30f9) {
        if (*buttons != 0) {
            pending_mask |= 1 << port;
        }
        if (port == 0) {
            if (PcInputKeyboardOverride != 0 || mbuttons != 0) {
                pending_mask |= 0x400;
            }
        }
        *buttons = 0;
    }
    return valid;
}

/* Remembers the mouse position as the origin for the next capture. */
// FUNCTION: BIONICLE 0x5781b0
void PC_INPUT_RUNTIME::CommitMouseRanges() {
    committed_mouse[0] = mouse.current[0];
    committed_mouse[1] = mouse.current[1];
    committed_mouse[2] = mouse.current[2];
}

/* Empties the command list. */
// FUNCTION: BIONICLE 0x578200
void PC_INPUT_RUNTIME::ResetInputRecords() {
    int i;

    for (i = 0; i < 32; i++) {
        commands[i].active = 0;
        commands[i].button = -1;
        commands[i].axis = -1;
        commands[i].unknown_04 = 0;
    }
    record_count = 0;
}

/* Names a command's binding for the controller screens ("Button 3", "Hat Up", "Mouse X"
 * from the current language's labels). */
// FUNCTION: BIONICLE 0x578280
void PC_INPUT_RUNTIME::GetCtrlInputString(int port, int index, char *destination, int shared) {
    int polish;
    int dir;
    int val;
    int is_pad;
    int kind;

    is_pad = port < 4;
    if (shared) {
        kind = shared_bindings[index].kind;
        val = shared_bindings[index].value;
    } else {
        kind = devices[port].bindings[index].kind;
        val = devices[port].bindings[index].value;
    }
    dir = 2;
    switch (kind) {
        default:
            NuStrCpy(destination, TextInputLabels->no_input);
            break;
        case 1:
            if (is_pad && val <= 10) {
                NuStrCpy(destination, ((char **)TextInputLabels)[PcInputButtonLabels[val]]);
            } else if (val >= 0x80 && val <= 0x83) {
                NuStrCpy(destination, TextInputLabels->hat[val - 0x80]);
            } else {
                sprintf(destination, "%s %d", TextInputLabels->button, val);
            }
            break;
        case 3:
            dir = 1;
        case 2:
            if (val >= 0) {
                if (commands[index].active == 3 && kind == 2) {
                    dir = 3;
                }
                if (is_pad && val < 5) {
                    val = val << 1;
                    if (commands[index].active == dir) {
                        val = val + 1;
                    }
                    NuStrCpy(destination, ((char **)TextInputLabels)[PcInputAxisLabels[val]]);
                } else if (val < 6) {
                    if (commands[index].active == dir) {
                        // STRING: BIONICLE 0x5c9bd0
                        sprintf(destination, "%s %s", TextInputLabels->axis[val], TextInputLabels->axis_high);
                    } else {
                        sprintf(destination, "%s %s", TextInputLabels->axis[val], TextInputLabels->axis_low);
                    }
                } else {
                    polish = NuLanguageGet() == 11;
                    if (commands[index].active == dir) {
                        if (!polish) {
                            sprintf(destination, TextInputLabels->axis_format, val, TextInputLabels->axis_high);
                        } else {
                            sprintf(destination, TextInputLabels->axis_format, TextInputLabels->axis_high, val);
                        }
                    } else if (!polish) {
                        sprintf(destination, TextInputLabels->axis_format, val, TextInputLabels->axis_low);
                    } else {
                        sprintf(destination, TextInputLabels->axis_format, TextInputLabels->axis_low, val);
                    }
                }
            }
            break;
        case 12:
            if (commands[index].active == 1) {
                NuStrCpy(destination, TextInputLabels->mouse_negative[0]);
            } else {
                NuStrCpy(destination, TextInputLabels->mouse_positive[0]);
            }
            break;
        case 13:
            if (commands[index].active == 1) {
                NuStrCpy(destination, TextInputLabels->mouse_negative[1]);
            } else {
                NuStrCpy(destination, TextInputLabels->mouse_positive[1]);
            }
            break;
        case 4:
            if (val >= 0 && val < 3) {
                NuStrCpy(destination, TextInputLabels->mouse_button[val]);
            } else {
                sprintf(destination, TextInputLabels->mouse_button_format, val);
            }
            break;
        case 6:
            if (val >= 0 && val < 3) {
                NuStrCpy(destination, TextInputLabels->mouse_negative[val]);
            }
            break;
        case 5:
            if (val >= 0 && val < 3) {
                NuStrCpy(destination, TextInputLabels->mouse_positive[val]);
            }
            break;
        case 7:
        case 8:
        case 9:
            if (val >= 1) {
                NuStrCpy(destination, TextInputKeyNames[val]);
            }
            break;
    }
}

/* Appends a command (if the list has room). */
// FUNCTION: BIONICLE 0x578730
void PC_INPUT_RUNTIME::AddInputRecord(int active, int axis, int button, int unknown) {
    if (record_count < 32) {
        InsertInputRecord(record_count, active, axis, button, unknown);
        record_count++;
    }
}

/* Sets a command, complaining (in debug) when another command already drives the same axis
 * or button in the same way. */
// FUNCTION: BIONICLE 0x578780
void PC_INPUT_RUNTIME::InsertInputRecord(int index, int active, int axis, int button, int unknown) {
    int i;

    if (index >= 0 && index < 32) {
        for (i = 0; i < 32; i++) {
            if (active == commands[i].active) {
                if (axis >= 0 && axis == commands[i].axis) {
                    // STRING: BIONICLE 0x5e27d8
                    NuPCEmptyFolded("GameInput Duplicated");
                    return;
                }
                if (button >= 0 && button == commands[i].button) {
                    NuPCEmptyFolded("GameInput Duplicated");
                    return;
                }
            }
        }
        commands[index].active = active;
        commands[index].axis = axis;
        commands[index].button = button;
        commands[index].unknown_04 = unknown;
    }
}

/* A command's fields. */
// FUNCTION: BIONICLE 0x578880
int PC_INPUT_RUNTIME::GetInputRecord(int index, int *active, int *axis, int *button, int *unknown) {
    if (index >= 0 && index < 32) {
        *active = commands[index].active;
        *axis = commands[index].axis;
        *button = commands[index].button;
        *unknown = commands[index].unknown_04;
        return 1;
    }
    return 0;
}

/* What an axis binding becomes when another command takes the other direction of the same
 * axis, indexed by 4 (the new one is kind 2) + 2 (the old one is kind 2) + 1 (the old
 * command is a positive half, active 2) + 8 (a whole axis, active 3) (name ours). */
// GLOBAL: BIONICLE 0x6189c8
static unsigned char pc_axis_pair_kind[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 3, 3, 0, 0};

/* Binds a command to an input in a port's table (or the shared one). An axis taken by
 * another command is shared out between them by direction; anything else bound to the
 * same input is cleared first. Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x578900
void PC_INPUT_RUNTIME::AssignBinding(int index, int port, unsigned int kind, int value, int unknown, int shared) {
    int i;
    int active;
    PC_INPUT_BINDING *record;
    int which;
    int axisIndex;

    if (shared) {
        record = shared_bindings;
    } else {
        record = devices[port].bindings;
    }
    active = commands[index].active;
    if (1) {
        if (kind == PC_BINDING_JOYSTICK_AXIS || kind == PC_BINDING_JOYSTICK_AXIS_REVERSED) {
            if (active == 3) {
                record[index].kind = kind;
                record[index].value = value;
                for (i = 0; i < 32; i++) {
                    if (i != index && (record[i].kind == PC_BINDING_JOYSTICK_AXIS || record[i].kind == PC_BINDING_JOYSTICK_AXIS_REVERSED) && record[i].value == value) {
                        which = 0;
                        if (kind == PC_BINDING_JOYSTICK_AXIS) {
                            which += 4;
                        }
                        if (record[i].kind == PC_BINDING_JOYSTICK_AXIS) {
                            which += 2;
                        }
                        if (commands[i].active == 2) {
                            which += 1;
                        }
                        if (commands[i].active == 3) {
                            which += 8;
                        }
                        record[i].kind = pc_axis_pair_kind[which];
                        if (record[i].kind == PC_BINDING_NONE) {
                            record[i].value = 0;
                        } else {
                            record[i].value = value;
                        }
                    }
                }
                return;
            } else {
                if ((kind == PC_BINDING_JOYSTICK_AXIS && active == 2) || (kind == PC_BINDING_JOYSTICK_AXIS_REVERSED && active == 1)) {
                    kind = PC_BINDING_JOYSTICK_AXIS;
                } else {
                    kind = PC_BINDING_JOYSTICK_AXIS_REVERSED;
                }
                for (i = 0; i < 32; i++) {
                    if ((record[i].kind == PC_BINDING_JOYSTICK_AXIS || record[i].kind == PC_BINDING_JOYSTICK_AXIS_REVERSED) && record[i].value == value) {
                        record[i].kind = PC_BINDING_NONE;
                        record[i].value = 0;
                    }
                }
                axisIndex = commands[index].axis;
                if (active == 2 || (active == 1 && axisIndex >= 0)) {
                    for (i = 0; i < 32; i++) {
                        if ((commands[i].active == 2 || commands[i].active == 1) && commands[i].axis == axisIndex) {
                            record[i].kind = kind;
                            record[i].value = value;
                        }
                    }
                }
            }
            return;
        }
        for (i = 0; i < 32; i++) {
            if (record[i].kind == kind && record[i].value == value) {
                record[i].kind = PC_BINDING_NONE;
                record[i].value = 0;
            }
        }
    }
    record[index].kind = kind;
    record[index].value = value;
}

/* The game window (d3dCalls.cpp; dsplay_bink.cpp defines it with C++ linkage). */
struct HWND__;
extern HWND__ *pc_hwnd;

/* The keyboard and mouse states DirectInput last delivered, two of each so the previous
 * one stays readable (names ours). */
// GLOBAL: BIONICLE 0x34d7028
static unsigned char pc_mouse_states[2][0x80];

// GLOBAL: BIONICLE 0x34d7128
static char pc_key_states[2][0x100];

/* The joysticks InputEnumDevices has set up in the current scan (name ours). */
// GLOBAL: BIONICLE 0x34d7338
int pc_joystick_count;

/* The first key down in the previous poll (name ours). */
// GLOBAL: BIONICLE 0x34d733c
int pc_key_down_last;

/* Cleared when no key is down (name ours). */
// GLOBAL: BIONICLE 0x34d7340
int pc_key_repeat;

/* Which of the two keyboard and mouse states is the current one (names ours). */
// GLOBAL: BIONICLE 0x34d7348
static char pc_key_state_index;

// GLOBAL: BIONICLE 0x34d7349
static char pc_mouse_state_index;

/* DIDEVICEINSTANCEA, as EnumDevices passes it (only the fields used here). */
struct PC_DI_DEVICE_INSTANCE {
    DWORD size;               /* 0x000 */
    GUID instance;            /* 0x004 */
    GUID product;             /* 0x014 */
    DWORD dev_type;           /* 0x024: the type in the low byte */
    char instance_name[260];  /* 0x028 */
    char product_name[260];   /* 0x12c */
};

/* DIDEVCAPS. */
struct PC_DI_DEVICE_CAPS { /* size 0x2c */
    DWORD size;
    DWORD flags;
    DWORD dev_type;
    DWORD axes;
    DWORD buttons;
    DWORD povs;
    DWORD ff_sample_period;
    DWORD ff_min_time_resolution;
    DWORD firmware_revision;
    DWORD hardware_revision;
    DWORD ff_driver_version;
};

/* The joystick data format (dinput8.lib's, linked into the exe). */
extern "C" const unsigned char c_dfDIJoystick2[];

// GLOBAL: BIONICLE 0x5e2884
extern "C" const CLSID CLSID_WbemLocator = {0x4590f811, 0x1d3a, 0x11d0, {0x89, 0x1f, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};

// GLOBAL: BIONICLE 0x5e2894
extern "C" const IID IID_IWbemLocator = {0xdc12a687, 0x737f, 0x11cf, {0x88, 0x4d, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};

#define SAFE_RELEASE(p) { if (p) { (p)->Release(); (p) = NULL; } }

/* Whether a DirectInput product is an XInput device: Microsoft's IsXInputDevice (DirectX
 * SDK sample), word for word. Asks WMI for every Win32_PNPEntity and looks for "IG_" in
 * its device ID, then compares the VID and PID with the product GUID's first dword. */
// FUNCTION: BIONICLE 0x578c40
extern "C" BOOL IsXInputDevice(const GUID *pGuidProductFromDirectInput) {
    IWbemLocator *pIWbemLocator = NULL;
    IEnumWbemClassObject *pEnumDevices = NULL;
    IWbemClassObject *pDevices[20] = {0};
    IWbemServices *pIWbemServices = NULL;
    BSTR bstrNamespace = NULL;
    BSTR bstrDeviceID = NULL;
    BSTR bstrClassName = NULL;
    DWORD uReturned = 0;
    bool bIsXinputDevice = false;
    UINT iDevice = 0;
    VARIANT var;
    HRESULT hr;

    // CoInit if needed
    hr = CoInitialize(NULL);
    bool bCleanupCOM = SUCCEEDED(hr);

    // Create WMI
    hr = CoCreateInstance(CLSID_WbemLocator, NULL, CLSCTX_INPROC_SERVER, IID_IWbemLocator, (LPVOID *)&pIWbemLocator);
    if (FAILED(hr) || pIWbemLocator == NULL)
        goto LCleanup;

    // STRING: BIONICLE 0x5e2864
    bstrNamespace = SysAllocString(L"\\\\.\\root\\cimv2");
    if (bstrNamespace == NULL)
        goto LCleanup;
    // STRING: BIONICLE 0x5e2844
    bstrClassName = SysAllocString(L"Win32_PNPEntity");
    if (bstrClassName == NULL)
        goto LCleanup;
    // STRING: BIONICLE 0x5e2830
    bstrDeviceID = SysAllocString(L"DeviceID");
    if (bstrDeviceID == NULL)
        goto LCleanup;

    // Connect to WMI
    hr = pIWbemLocator->ConnectServer(bstrNamespace, NULL, NULL, 0L, 0L, NULL, NULL, &pIWbemServices);
    if (FAILED(hr) || pIWbemServices == NULL)
        goto LCleanup;

    // Switch security level to IMPERSONATE.
    CoSetProxyBlanket(pIWbemServices, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, RPC_C_AUTHN_LEVEL_CALL,
                      RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);

    hr = pIWbemServices->CreateInstanceEnum(bstrClassName, 0, NULL, &pEnumDevices);
    if (FAILED(hr) || pEnumDevices == NULL)
        goto LCleanup;

    // Loop over all devices
    for (;;) {
        // Get 20 at a time
        hr = pEnumDevices->Next(10000, 20, pDevices, &uReturned);
        if (FAILED(hr))
            goto LCleanup;
        if (uReturned == 0)
            break;

        for (iDevice = 0; iDevice < uReturned; iDevice++) {
            // For each device, get its device ID
            hr = pDevices[iDevice]->Get(bstrDeviceID, 0L, &var, NULL, NULL);
            if (SUCCEEDED(hr) && var.vt == VT_BSTR && var.bstrVal != NULL) {
                // Check if the device ID contains "IG_".  If it does, then it's an XInput device
                // This information can not be found from DirectInput
                // STRING: BIONICLE 0x5e2828
                if (wcsstr(var.bstrVal, L"IG_")) {
                    // If it does, then get the VID/PID from var.bstrVal
                    DWORD dwPid = 0, dwVid = 0;
                    // STRING: BIONICLE 0x5e281c
                    WCHAR *strVid = wcsstr(var.bstrVal, L"VID_");
                    // STRING: BIONICLE 0x5e280c
                    if (strVid && swscanf(strVid, L"VID_%4X", &dwVid) != 1)
                        dwVid = 0;
                    // STRING: BIONICLE 0x5e2800
                    WCHAR *strPid = wcsstr(var.bstrVal, L"PID_");
                    // STRING: BIONICLE 0x5e27f0
                    if (strPid && swscanf(strPid, L"PID_%4X", &dwPid) != 1)
                        dwPid = 0;

                    // Compare the VID/PID to the DInput device
                    DWORD dwVidPid = MAKELONG(dwVid, dwPid);
                    if (dwVidPid == pGuidProductFromDirectInput->Data1) {
                        bIsXinputDevice = true;
                        goto LCleanup;
                    }
                }
            }
            SAFE_RELEASE(pDevices[iDevice]);
        }
    }

LCleanup:
    if (bstrNamespace)
        SysFreeString(bstrNamespace);
    if (bstrDeviceID)
        SysFreeString(bstrDeviceID);
    if (bstrClassName)
        SysFreeString(bstrClassName);
    for (iDevice = 0; iDevice < 20; iDevice++)
        SAFE_RELEASE(pDevices[iDevice]);
    SAFE_RELEASE(pEnumDevices);
    SAFE_RELEASE(pIWbemLocator);
    SAFE_RELEASE(pIWbemServices);

    if (bCleanupCOM)
        CoUninitialize();

    return bIsXinputDevice;
}

void ConfigureJoystickRanges(NuKeyboardDevice *device);

/* dinput.h's DIJOYSTATE2, for its field offsets (the data format the joysticks use). */
struct DIJOYSTATE2 {
    LONG lX, lY, lZ, lRx, lRy, lRz;
    LONG rglSlider[2];
    DWORD rgdwPOV[4];
    BYTE rgbButtons[128];
    LONG lVX, lVY, lVZ, lVRx, lVRy, lVRz;
    LONG rglVSlider[2];
    LONG lAX, lAY, lAZ, lARx, lARy, lARz;
    LONG rglASlider[2];
    LONG lFX, lFY, lFZ, lFRx, lFRy, lFRz;
    LONG rglFSlider[2];
};

#define DIJOFS_SLIDER(n) (FIELD_OFFSET(DIJOYSTATE2, rglSlider) + (n) * sizeof(LONG))

/* Gives every axis of a joystick the range -32768 to 32767 (DIPROP_RANGE, by offset). */
// FUNCTION: BIONICLE 0x579060
void ConfigureJoystickRanges(NuKeyboardDevice *device) {
    PC_DI_PROPRANGE range;
    HRESULT hr;

    if (device == NULL) {
        return;
    }
    range.size = sizeof(PC_DI_PROPRANGE);
    range.header_size = 0x10;
    range.how = 1;
    range.min = -32768;
    range.max = 32767;
    range.object = FIELD_OFFSET(DIJOYSTATE2, lX);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lY);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lZ);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lRx);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lRy);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lRz);
    hr = device->SetProperty((const void *)4, &range);
    range.object = DIJOFS_SLIDER(0);
    hr = device->SetProperty((const void *)4, &range);
    range.object = DIJOFS_SLIDER(1);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lVX);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lVY);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lVZ);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lVRx);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lVRy);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lVRz);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, rglVSlider[0]);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, rglVSlider[1]);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lAX);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lAY);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lAZ);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lARx);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lARy);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lARz);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, rglASlider[0]);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, rglASlider[1]);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lFX);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lFY);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lFZ);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lFRx);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lFRy);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, lFRz);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, rglFSlider[0]);
    hr = device->SetProperty((const void *)4, &range);
    range.object = FIELD_OFFSET(DIJOYSTATE2, rglFSlider[1]);
    hr = device->SetProperty((const void *)4, &range);
}

/* DirectInput's callback for each game controller: an XInput pad takes the next of ports
 * 0-3 (the XInput code reads it), any other joystick or gamepad the first free one of
 * ports 4-9, set up with its capabilities, the joystick data format and the axis ranges.
 * Either way the port's preferred configuration is bound. */
// FUNCTION: BIONICLE 0x579440
extern "C" int __stdcall InputEnumDevices(const PC_DI_DEVICE_INSTANCE *instance, void *ref) {
    PC_DI_DEVICE_CAPS joy_caps;
    int name_len;
    int name_size;
    NuKeyboardDevice *di_device;
    HRESULT hr;
    PC_INPUT_RUNTIME *runtime;
    NuDirectInput *dinput;
    PC_INPUT_DEVICE *device_records;
    int i;

    runtime = PcInput_GetRuntime();
    device_records = runtime->devices;
    if (BH_REPLAY_IS_XINPUT(IsXInputDevice(&instance->product))) {
        i = pc_joystick_count;
        *(GUID *)&device_records[i].product_id = instance->product;
        name_size = strlen(instance->product_name);
        if (name_size > 127) {
            name_size = 127;
        }
        memset(device_records[i].name, 0, 127);
        NuMemMove(device_records[i].name, (void *)instance->product_name, name_size);
        device_records[i].kind = 4;
        device_records[i].capabilities_valid = 0;
        runtime->BindPreferredConfig(7, i);
        pc_joystick_count++;
        return 1;
    }
    dinput = nu_keyboard_owner.GetDirectInput();
    switch (instance->dev_type & 0xff) {
    case 0x14: /* DI8DEVTYPE_JOYSTICK */
    case 0x15: /* DI8DEVTYPE_GAMEPAD */
        BH_REPLAY_CREATE_DEVICE(hr = dinput->CreateDevice(&instance->instance, &di_device, NULL), hr, di_device);
        if (hr >= 0) {
            for (i = 4; i < 10; i++) {
                if (device_records[i].kind == 0) {
                    joy_caps.size = sizeof(PC_DI_DEVICE_CAPS);
                    hr = di_device->GetCapabilities(&joy_caps);
                    device_records[i].capabilities_valid = hr == 0;
                    device_records[i].button_count = (char)joy_caps.buttons;
                    device_records[i].pov_count = joy_caps.povs;
                    device_records[i].axis_count = joy_caps.axes;
                    device_records[i].kind = 3;
                    device_records[i].config_dirty = 1;
                    device_records[i].device = di_device;
                    *(GUID *)&device_records[i].product_id = instance->product;
                    name_len = strlen(instance->product_name);
                    if (name_len > 127) {
                        name_len = 127;
                    }
                    memset(device_records[i].name, 0, 127);
                    NuMemMove(device_records[i].name, (void *)instance->product_name, name_len);
                    hr = di_device->SetDataFormat(c_dfDIJoystick2);
                    hr = di_device->SetCooperativeLevel(pc_hwnd, 9);
                    hr = di_device->Acquire();
                    ConfigureJoystickRanges(di_device);
                    runtime->BindPreferredConfig(7, i);
                    nu_keyboard_owner.device_count++;
                    break;
                }
            }
        }
        break;
    }
    return 1;
}

/* DirectInput's entry point and the objects and formats Setup asks for (dinput8 and dxguid
 * data in the exe; src/stubs). */
extern "C" {
HRESULT __stdcall DirectInput8Create(HINSTANCE instance, DWORD version, const GUID *iid, void **out, void *outer);
extern const GUID IID_IDirectInput8A;
extern const GUID GUID_SysMouse;
extern const GUID GUID_SysKeyboard;
extern const unsigned char c_dfDIMouse[];
extern const unsigned char c_dfDIKeyboard[];
}

/* Creates DirectInput, the mouse (if attached: non-exclusive foreground, absolute axes)
 * and the keyboard (non-exclusive foreground, no Windows key), then the input runtime,
 * and scans the joysticks, rescanning three times at 0.2 s. */
// FUNCTION: BIONICLE 0x579850
void NuKeyboardOwner::Setup(HWND__ *window, HINSTANCE__ *instance) {
    HRESULT hr;
    PC_DI_DEVICE_CAPS caps;
    PC_DI_PROPDWORD axis_mode;

    DirectInput8Create(instance, 0x800, &IID_IDirectInput8A, (void **)&dinput, NULL);
    hr = dinput->CreateDevice(&GUID_SysMouse, &mouse, NULL);
    caps.size = sizeof(PC_DI_DEVICE_CAPS);
    hr = mouse->GetCapabilities(&caps);
    if (caps.flags & 1) { /* DIDC_ATTACHED */
        mouse_axes = caps.axes;
        mouse_buttons = caps.buttons;
        hr = mouse->SetCooperativeLevel(window, 6);
        hr = mouse->SetDataFormat(c_dfDIMouse);
        axis_mode.header_size = 0x10;
        axis_mode.size = sizeof(PC_DI_PROPDWORD);
        axis_mode.how = 0;
        axis_mode.object = 0;
        axis_mode.data = 0; /* DIPROPAXISMODE_ABS */
        hr = mouse->SetProperty((const void *)2, &axis_mode); /* DIPROP_AXISMODE */
        hr = mouse->Acquire();
    } else {
        mouse_axes = 0;
        mouse_buttons = 0;
    }
    hr = dinput->CreateDevice(&GUID_SysKeyboard, &keyboard, NULL);
    if (hr == 0) {
        hr = keyboard->SetCooperativeLevel(window, 0x16);
        hr = keyboard->SetDataFormat(c_dfDIKeyboard);
        hr = keyboard->Acquire();
    }
    nu_input_state = new PC_INPUT_RUNTIME;
    device_count = 0;
    pc_joystick_count = 0;
    BH_REPLAY_ENUM_DEVICES(dinput->EnumDevices(4, (void *)InputEnumDevices, NULL, 1), dinput);
    nu_keyboard_owner.ScheduleRescan(0.2f, 3);
}

/* The DirectInput object. */
// FUNCTION: BIONICLE 0x579790
NuDirectInput *NuKeyboardOwner::GetDirectInput() {
    return dinput;
}

// FUNCTION: BIONICLE 0x5797b0
NuKeyboardOwner::NuKeyboardOwner() {
    rescan_interval = 0.0f;
    rescan_count = 0;
    rescan_timer = 0.0f;
    device_count = 0;
    mouse_exclusive = 0;
    pc_key_state_index = 0;
    memset(pc_key_states, 0, sizeof(pc_key_states));
}

// FUNCTION: BIONICLE 0x579810
NuKeyboardOwner::~NuKeyboardOwner() {
    rescan_interval = 0.0f;
    rescan_count = 0;
    rescan_timer = 0.0f;
    device_count = 0;
}

/* The mouse's axis and button counts, if it has both. */
// FUNCTION: BIONICLE 0x579aa0
int NuKeyboardOwner::GetMouseCaps(int *axes, int *buttons) {
    if (mouse_axes != 0 && mouse_buttons != 0) {
        *axes = mouse_axes;
        *buttons = mouse_buttons;
        return 1;
    }
    *axes = 0;
    *buttons = 0;
    return 0;
}

/* Takes the mouse for the game alone (exclusive, 5) or shares it (6), in the foreground. */
// FUNCTION: BIONICLE 0x579af0
void NuKeyboardOwner::SetMouseCooperative(int exclusive) {
    HRESULT result;

    if (mouse_exclusive == exclusive) {
        return;
    }
    mouse_exclusive = exclusive;
    if (mouse != NULL) {
        mouse->Unacquire();
        if (exclusive) {
            result = mouse->SetCooperativeLevel(pc_hwnd, 5);
        } else {
            result = mouse->SetCooperativeLevel(pc_hwnd, 6);
        }
        mouse->Acquire();
    }
}

/* Reads the mouse into the other state buffer and returns it, or NULL if it isn't there
 * (then asks for it back). */
// FUNCTION: BIONICLE 0x579b90
const PC_DI_MOUSE_STATE *NuKeyboardOwner::PollMouse() {
    HRESULT result;

    if (mouse == NULL) {
        return NULL;
    }
    result = mouse->Poll();
    BH_REPLAY_POLL_OK(result);
    if (result < 0) {
        mouse->Acquire();
        return NULL;
    }
    pc_mouse_state_index ^= 1;
    result = mouse->GetDeviceState(0x10, pc_mouse_states[pc_mouse_state_index]);
    BH_REPLAY_MOUSE(pc_mouse_states[pc_mouse_state_index]);
    return (const PC_DI_MOUSE_STATE *)pc_mouse_states[pc_mouse_state_index];
}

/* Finds the pads again: the XInput ones through XInputGetCapabilities, the DirectInput
 * joysticks through EnumDevices (InputEnumDevices sets them up). Locals named for their
 * /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x579c30
void NuKeyboardOwner::RescanDevices() {
    PC_XINPUT_CAPABILITIES capsInfo;
    DWORD j;
    NuKeyboardDevice *joystick;
    PC_INPUT_RUNTIME *state;
    PC_INPUT_DEVICE *devices;
    int i;

    state = PcInput_GetRuntime();
    devices = state->devices;
    device_count = 0;
    pc_joystick_count = 0;
    for (i = 0; i < 4; i++) {
        BH_REPLAY_XINPUT_CAPS(j = XInputGetCapabilities(i, 1, &capsInfo), i, j, &capsInfo);
        if (j == 0) {
            devices[i].capabilities_valid = 1;
            state->InitXInputCaps(&capsInfo, &devices[i]);
            devices[i].config_dirty = 1;
            device_count++;
        } else {
            devices[i].kind = 0;
            devices[i].capabilities_valid = 0;
            devices[i].device = NULL;
        }
    }
    for (i = 4; i < 10; i++) {
        joystick = devices[i].device;
        if (joystick != NULL) {
            joystick->Unacquire();
            joystick->Release();
        }
        devices[i].kind = 0;
        devices[i].device = NULL;
        devices[i].capabilities_valid = 0;
    }
    device_count = 0;
    pc_joystick_count = 0;
    BH_REPLAY_ENUM_DEVICES(dinput->EnumDevices(4, (void *)InputEnumDevices, NULL, 1), dinput);
}

/* Releases the joysticks, the keyboard, the mouse and DirectInput, and the input runtime.
 * Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x579de0
void NuKeyboardOwner::Shutdown() {
    NuKeyboardDevice *dev;
    PC_INPUT_RUNTIME *state;
    PC_INPUT_DEVICE *devices;
    int i;

    state = PcInput_GetRuntime();
    devices = state->devices;
    for (i = 4; i < 12; i++) {
        dev = devices[i].device;
        if (dev != NULL) {
            dev->Unacquire();
            dev->Release();
            devices[i].device = NULL;
        }
    }
    if (keyboard != NULL) {
        keyboard->Unacquire();
        keyboard->Release();
        keyboard = NULL;
    }
    if (mouse != NULL) {
        mouse->Unacquire();
        mouse->Release();
        mouse = NULL;
    }
    if (dinput != NULL) {
        dinput->Release();
        dinput = NULL;
    }
    delete nu_input_state;
}

// SYNTHETIC: BIONICLE 0x579f20
// PC_INPUT_RUNTIME::`scalar deleting destructor'

/* Scans for pads count more times, interval seconds apart. */
// FUNCTION: BIONICLE 0x579f50
void NuKeyboardOwner::ScheduleRescan(float interval, int count) {
    rescan_interval = interval;
    rescan_count = count;
    rescan_timer = rescan_interval;
}

// FUNCTION: BIONICLE 0x579f80
int NuKeyboardOwner::HasDevice() {
    return keyboard != NULL;
}

/* Reads the keyboard into the other state buffer and returns it (all keys up if the
 * keyboard can't be had), noting the first key down. */
// FUNCTION: BIONICLE 0x579fa0
char *NuKeyboardOwner::PollKeyboard() {
    HRESULT result;
    int i;
    int count;

    if (keyboard == NULL) {
        return pc_key_states[pc_key_state_index];
    }
    result = keyboard->Poll();
    BH_REPLAY_POLL_OK(result);
    if (result < 0) {
        result = keyboard->Acquire();
        if (result < 0) {
            for (i = 0; i < 0x100; i++) {
                pc_key_states[pc_key_state_index][i] = 0;
            }
            return pc_key_states[pc_key_state_index];
        }
        result = keyboard->Poll();
    }
    pc_key_state_index ^= 1;
    keyboard->GetDeviceState(0x100, pc_key_states[pc_key_state_index]);
    BH_REPLAY_KEYBOARD(pc_key_states[pc_key_state_index]);
    count = 0;
    pc_key_down_last = PcInputKeyboardOverride;
    PcInputKeyboardOverride = 0;
    for (i = 0; i < 0x100; i++) {
        if (pc_key_states[pc_key_state_index][i] != 0) {
            PcInputKeyboardOverride = i;
            break;
        }
    }
    if (PcInputKeyboardOverride == 0) {
        pc_key_repeat = 0;
    }
    return pc_key_states[pc_key_state_index];
}

/* The PC layer's input API: C entry points over the input runtime. */

/* A pad's input port. Folded into NuPadGetFirstActivePad (0x56c3d0), whose body is the
 * same: the PC ignores the pad (name ours). */
#define PcInput_GetPadPort ((int (*)(int))NuPadGetFirstActivePad)

/* Forgets which ports and devices have been read this frame (name ours). */
// FUNCTION: BIONICLE 0x57a120
extern "C" void PcInput_ClearPolled(void) {
    PC_INPUT_RUNTIME *state;

    state = PcInput_GetRuntime();
    state->read_mask = 0;
    state->keyboard_polled = 0;
    state->mouse_polled = 0;
}

/* The mouse's motion this frame, scaled. */
// FUNCTION: BIONICLE 0x57a160
extern "C" float PcInput_GetMouseDeltaX(void) {
    return nu_input_state->mouse.delta[0] * -4.0f;
}

// FUNCTION: BIONICLE 0x57a180
extern "C" float PcInput_GetMouseDeltaY(void) {
    return nu_input_state->mouse.delta[1] * -4.0f;
}

/* Asks the runtime to capture the next input on a port not in excluded (keyboard only if
 * asked), and returns the last capture: its port (-1 if none), kind and value. */
// FUNCTION: BIONICLE 0x57a1a0
extern "C" int PcInput_ScanForAnyInput(unsigned int excluded, char keyboard_only, int *kind, int *value) {
    PC_INPUT_RUNTIME *state;
    int port;

    state = PcInput_GetRuntime();
    state->excluded_mask = excluded;
    state->field_2fcc = 1;
    state->capture_keyboard_only = keyboard_only;
    *value = state->captured_value;
    *kind = state->captured_kind;
    port = state->captured_port;
    state->captured_port = -1;
    return port;
}

/* Saves a pad's bindings as its configuration and writes the configurations out. */
// FUNCTION: BIONICLE 0x57a210
extern "C" void PcInput_SavePlayerConfig(int pad) {
    PC_INPUT_RUNTIME *state;
    PC_INPUT_CONFIG config;

    state = PcInput_GetRuntime();
    state->ExportConfig(PcInput_GetPadPort(pad), &config);
    state->PromoteConfig(&config);
    state->SaveConfiguration();
}

// FUNCTION: BIONICLE 0x57a280
extern "C" void PcInput_AssignBinding(int index, int port, unsigned int kind, int value, int unknown, int shared) {
    PC_INPUT_RUNTIME *state;

    state = PcInput_GetRuntime();
    state->AssignBinding(index, port, kind, value, unknown, shared);
}

/* Binds the command that drives a PS2 axis in a given way. Locals named for their /Od
 * stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x57a2b0
extern "C" void PcInput_RebindAction(int axis, int active, int port, unsigned int kind, int value, int unknown, int shared) {
    int record_active;
    int ext;
    PC_INPUT_RUNTIME *runtime;
    int record_axis;
    int i;
    int record_buttonValue;

    runtime = PcInput_GetRuntime();
    for (i = 0; i < 32; i++) {
        runtime->GetInputRecord(i, &record_active, &record_axis, &record_buttonValue, &ext);
        if (record_axis == axis && record_active == active) {
            runtime->AssignBinding(i, port, kind, value, unknown, shared);
            break;
        }
    }
}

/* Clears a port's bindings, or the shared ones. */
// FUNCTION: BIONICLE 0x57a330
extern "C" void PcInput_ClearBindings(int port, int shared) {
    PC_INPUT_RUNTIME *state;
    int i;

    state = PcInput_GetRuntime();
    if (shared) {
        for (i = 0; i < 32; i++) {
            state->shared_bindings[i].kind = PC_BINDING_NONE;
            state->shared_bindings[i].value = 0;
        }
    } else if (port >= 0) {
        for (i = 0; i < 32; i++) {
            state->devices[port].bindings[i].kind = PC_BINDING_NONE;
            state->devices[port].bindings[i].value = 0;
        }
    }
}

/* The text for what a command is bound to (name ours). */
// GLOBAL: BIONICLE 0x34d7350
static char pc_ctrl_input_string[128];

// FUNCTION: BIONICLE 0x57a3e0
extern "C" char *PcInput_GetCtrlInputString(int port, int index, int shared) {
    PC_INPUT_RUNTIME *state;

    state = PcInput_GetRuntime();
    state->GetCtrlInputString(port, index, pc_ctrl_input_string, shared);
    return pc_ctrl_input_string;
}

// FUNCTION: BIONICLE 0x57a410
extern "C" void PcInput_CopyBindings(int port, int to_shared) {
    PC_INPUT_RUNTIME *state;

    state = PcInput_GetRuntime();
    state->CopyBindings(port, to_shared);
}

// FUNCTION: BIONICLE 0x57a430
extern "C" void PcInput_CommitMouseRanges(void) {
    PC_INPUT_RUNTIME *state;

    state = PcInput_GetRuntime();
    state->CommitMouseRanges();
}

/* Whether a pad is the keyboard (port 10). */
// FUNCTION: BIONICLE 0x57a450
extern "C" int PcInput_PortIsKeyboard(int pad) {
    int port;

    port = PcInput_GetPadPort(pad);
    return port == 10;
}

/* Whether a pad is a keyboard port (10 or 11). */
// FUNCTION: BIONICLE 0x57a470
extern "C" int PcInput_PortIsKeyboardMouse(int pad) {
    int port;

    port = PcInput_GetPadPort(pad);
    return port == 10 || port == 11;
}

/* Called once the input runtime exists. */
// FUNCTION: BIONICLE 0x57a4b0
extern "C" void PcInput_SetCreateCallback(void (*callback)(PC_INPUT_RUNTIME *)) {
    PcInputStateInitializedCallback = callback;
}

/* A bit for each command with a shared binding. Locals named for their /Od stack order
 * (tools/odrank.py). */
// FUNCTION: BIONICLE 0x57a4c0
extern "C" unsigned int PcInput_GetActiveActionMask(void) {
    unsigned int m;
    int bu;
    PC_INPUT_RUNTIME *state;
    int j;
    int axisId;
    int i2;
    int a;

    m = 0;
    state = PcInput_GetRuntime();
    for (i2 = 0; i2 < 32; i2++) {
        if (state->GetInputRecord(i2, &a, &axisId, &bu, &j) && a && state->shared_bindings[i2].kind) {
            m |= 1 << i2;
        }
    }
    return m;
}

// FUNCTION: BIONICLE 0x57a540
extern "C" int NuPadRead(NUPAD *pad, int port) {
    return NuPadReadMapped(pad);
}

/* The mouse state the last poll read. */
// FUNCTION: BIONICLE 0x57a560
extern "C" const PC_DI_MOUSE_STATE *PcInput_GetMouseSample(void) {
    return (const PC_DI_MOUSE_STATE *)pc_mouse_states[pc_mouse_state_index];
}

// FUNCTION: BIONICLE 0x57a580
extern "C" int PcInput_PollKeyboard(void) {
    PC_INPUT_RUNTIME *state;

    state = PcInput_GetRuntime();
    return state->PollKeyboardOnce();
}

/* A port's PS2 pad values, through the input runtime (0 before there is one). */
// FUNCTION: BIONICLE 0x57a5a0
extern "C" int NuPadReadPS(int port, unsigned char *l_alg_x, unsigned char *l_alg_y, unsigned char *r_alg_x, unsigned char *r_alg_y, unsigned char *l1_alg, unsigned char *l2_alg, unsigned char *r1_alg, unsigned char *r2_alg, unsigned int *paddata) {
    if (nu_input_state != NULL) {
        return nu_input_state->ReadSample(port, l_alg_x, l_alg_y, r_alg_x, r_alg_y, l1_alg, l2_alg, r1_alg, r2_alg, paddata);
    }
    return 0;
}

/* The input ports: 4 XInput, 6 DirectInput, 2 keyboard. */
// FUNCTION: BIONICLE 0x57a5f0
extern "C" int NuPadGetMaxDevicesPS(void) {
    return 12;
}

/* The `return 0` the linker folded the memory-card layer and the pad deadzone query into
 * (src/nu2api/nucore/folded.h): it lies among this file's functions, built with /Od. */
// FUNCTION: BIONICLE 0x57a600
extern "C" int NuPCZeroFolded() {
    return 0;
}

// FUNCTION: BIONICLE 0x57a610
extern "C" void PcInput_SetKeyboardUiOverride(int value) {
    PC_INPUT_RUNTIME *state;

    state = PcInput_GetRuntime();
    state->SetKeyboardUiOverride(value);
}

/* After a movie: forgets what's been read (dsplay_bink.cpp). */
// FUNCTION: BIONICLE 0x57a630
extern "C" void PcInput_ClearPolledFlags(void) {
    PcInput_ClearPolled();
}

/* Whether a key is down, by DirectInput scan code. */
// FUNCTION: BIONICLE 0x57a640
extern "C" int PcInput_KeyDown(int scan_code) {
    return pc_key_states[pc_key_state_index][scan_code];
}

/* Whether a key is down now and wasn't in the previous poll. */
// FUNCTION: BIONICLE 0x57a660
extern "C" int PcInput_KeyChanged(int scan_code) {
    return pc_key_states[pc_key_state_index][scan_code] && (pc_key_states[pc_key_state_index][scan_code] ^ pc_key_states[pc_key_state_index ^ 1][scan_code]);
}

/* The first key down in the last keyboard poll. */
// FUNCTION: BIONICLE 0x57a6d0
extern "C" int PcInput_GetKeyboardOverride(void) {
    return PcInputKeyboardOverride;
}

/* The game window's class and the message loop's message (saga-pc's names). */
// GLOBAL: BIONICLE 0x34d7430
WNDCLASSEXA PcWindowClass;

// GLOBAL: BIONICLE 0x34d7460
MSG win_message;

/* Set when the window is closing (saga-pc's name). */
// GLOBAL: BIONICLE 0x34b6ce0
int PcWindowQuit;

/* 1 to show the game's own cursor over the window (name ours). */
// GLOBAL: BIONICLE 0x34d761c
int pc_cursor_mode;

/* Shows the game's cursor or none, unless the device is lost (name ours). */
#define PC_SET_CURSOR()                                 \
    if (pc_cursor_mode == 1) {                          \
        SetCursor(PcWindowClass.hCursor);               \
        d3dShowCursor(TRUE);                            \
    } else {                                            \
        SetCursor(NULL);                                \
        d3dShowCursor(FALSE);                           \
    }

#ifdef _MSC_VER /* Linux: port/sdl/events.c */
/* The game window's messages. */
// FUNCTION: BIONICLE 0x57a6e0
extern "C" LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_ACTIVATE:
        if (LOWORD(wparam) == 0) {
            pc_app_active = 0;
        } else {
            pc_app_active = 1;
            if (!PCDeviceIsAbsent()) {
                PC_SET_CURSOR();
            }
        }
        break;
    case WM_SIZE:
        break;
    case WM_SETCURSOR:
        if (!PCDeviceIsAbsent()) {
            PC_SET_CURSOR();
        }
        break;
    case WM_SYSKEYDOWN:
        return 1;
    case WM_DEVICECHANGE:
        switch (wparam) {
        case 0x8000: /* DBT_DEVICEARRIVAL */
            BH_REPLAY_DEVICE_CHANGE(nu_keyboard_owner.ScheduleRescan(2.0f, 3));
            break;
        case 7: /* DBT_DEVNODES_CHANGED */
            BH_REPLAY_DEVICE_CHANGE(nu_keyboard_owner.ScheduleRescan(2.0f, 3));
            break;
        }
        return 1;
    case WM_KEYDOWN:
        break;
    case WM_CLOSE:
        PcWindowQuit = 1;
        DestroyWindow(window);
        PcShutdown();
        exit(0);
    case WM_DESTROY:
        PcWindowQuit = 1;
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
    return 0;
}
#endif

/* The accessibility settings at startup, to put back on the way out (saga-pc's names). */
// GLOBAL: BIONICLE 0x6189f4
STICKYKEYS PcStickyKeys = {sizeof(STICKYKEYS), 0};

// GLOBAL: BIONICLE 0x6189fc
TOGGLEKEYS PcToggleKeys = {sizeof(TOGGLEKEYS), 0};

// GLOBAL: BIONICLE 0x618a04
FILTERKEYS PcFilterKeys = {sizeof(FILTERKEYS), 0};

/* Restores the sticky, toggle and filter keys settings (restore true), or turns off their
 * hotkeys where the feature itself is off, so they can't interrupt the game: Microsoft's
 * sample from "Disabling Shortcut Keys in Games". */
// FUNCTION: BIONICLE 0x57a8c0
extern "C" void SetAccessibility(bool restore) {
    if (restore) {
        STICKYKEYS sk = PcStickyKeys;
        TOGGLEKEYS tk = PcToggleKeys;
        FILTERKEYS fk = PcFilterKeys;

        SystemParametersInfoA(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &PcStickyKeys, 0);
        SystemParametersInfoA(SPI_SETTOGGLEKEYS, sizeof(TOGGLEKEYS), &PcToggleKeys, 0);
        SystemParametersInfoA(SPI_SETFILTERKEYS, sizeof(FILTERKEYS), &PcFilterKeys, 0);
    } else {
        STICKYKEYS skOff = PcStickyKeys;
        if ((skOff.dwFlags & SKF_STICKYKEYSON) == 0) {
            skOff.dwFlags &= ~SKF_HOTKEYACTIVE;
            skOff.dwFlags &= ~SKF_CONFIRMHOTKEY;
            SystemParametersInfoA(SPI_SETSTICKYKEYS, sizeof(STICKYKEYS), &skOff, 0);
        }

        TOGGLEKEYS tkOff = PcToggleKeys;
        if ((tkOff.dwFlags & TKF_TOGGLEKEYSON) == 0) {
            tkOff.dwFlags &= ~TKF_HOTKEYACTIVE;
            tkOff.dwFlags &= ~TKF_CONFIRMHOTKEY;
            SystemParametersInfoA(SPI_SETTOGGLEKEYS, sizeof(TOGGLEKEYS), &tkOff, 0);
        }

        FILTERKEYS fkOff = PcFilterKeys;
        if ((fkOff.dwFlags & FKF_FILTERKEYSON) == 0) {
            fkOff.dwFlags &= ~FKF_HOTKEYACTIVE;
            fkOff.dwFlags &= ~FKF_CONFIRMHOTKEY;
            SystemParametersInfoA(SPI_SETFILTERKEYS, sizeof(FILTERKEYS), &fkOff, 0);
        }
    }
}

/* Relaunch Media Center on the way out if the game was started from it (saga-pc's name). */
// GLOBAL: BIONICLE 0x34d7614
int PcRelaunchMce;

/* The screen saver and power settings at startup (the first is saga-pc's name). */
// GLOBAL: BIONICLE 0x34d7620
int PcScreenSaverEnabled;

// GLOBAL: BIONICLE 0x34d7624
int PcLowPowerActive;

// GLOBAL: BIONICLE 0x34d7628
int PcPowerOffActive;

/* Shuts the PC layer down and puts the system settings back. */
// FUNCTION: BIONICLE 0x57b240
extern "C" void PcShutdown(void) {
    PCShutdownRender();
    PCShutdownPlatform();
    CoUninitialize();
    SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, PcScreenSaverEnabled, NULL, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETLOWPOWERACTIVE, PcLowPowerActive, NULL, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETPOWEROFFACTIVE, PcPowerOffActive, NULL, SPIF_SENDCHANGE);
    SetAccessibility(true);
    PcRelaunchMediaCenter();
}

/* Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x57b2a0
extern "C" void PcRelaunchMediaCenter(void) {
    HINSTANCE result;
    char exe[MAX_PATH];

    if (GetSystemMetrics(SM_MEDIACENTER) == 0) {
        return;
    }
    if (PcRelaunchMce == 0) {
        return;
    }
    // STRING: BIONICLE 0x5e29d4
    if (ExpandEnvironmentStringsA("%SystemRoot%\\ehome\\ehshell.exe", exe, MAX_PATH) == 0) {
        return;
    }
    if (GetFileAttributesA(exe) == INVALID_FILE_ATTRIBUTES) {
        return;
    }
    // STRING: BIONICLE 0x5cb174
    result = ShellExecuteA(NULL, "open", exe, NULL, NULL, SW_SHOWNORMAL);
}

/* The game's language from the installer's registry key, if it set one (US English
 * otherwise); returns the language in force.
 * Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x57aa40
extern "C" int PcReadRegistryLanguage(const char *subkey) {
    DWORD cb;
    DWORD language;
    HKEY key;

    cb = sizeof(language);
    if (RegOpenKeyExA(HKEY_CLASSES_ROOT, subkey, 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        // STRING: BIONICLE 0x5e28c4
        RegQueryValueExA(key, "LanguageVal", NULL, NULL, (LPBYTE)&language, &cb);
        RegCloseKey(key);
        switch (language) {
        case 0x409: /* English (US) */
            NuLanguageSet(1);
            break;
        case 0x40c: /* French */
            NuLanguageSet(2);
            break;
        case 0x407: /* German */
            NuLanguageSet(4);
            break;
        case 0x410: /* Italian */
            NuLanguageSet(5);
            break;
        case 0x40a: /* Spanish */
            NuLanguageSet(3);
            break;
        case 0x406: /* Danish */
            NuLanguageSet(8);
            break;
        case 0x413: /* Dutch */
            NuLanguageSet(6);
            break;
        case 0x408: /* Greek */
            NuLanguageSet(9);
            break;
        case 0x405: /* Czech */
            NuLanguageSet(10);
            break;
        case 0x415: /* Polish */
            NuLanguageSet(11);
            break;
        case 0x419: /* Russian */
            NuLanguageSet(12);
            break;
        case 0x411: /* Japanese */
            NuLanguageSet(0);
            break;
        case 0x412: /* Korean */
            NuLanguageSet(13);
            break;
        case 0x41d: /* Swedish */
            NuLanguageSet(14);
            break;
        case 0x414: /* Norwegian */
            NuLanguageSet(15);
            break;
        case 0x416: /* Portuguese (Brazil) */
            NuLanguageSet(16);
            break;
        default:
            NuLanguageSet(1);
            break;
        }
    }
    return NuLanguageGet();
}

/* The command line, split into PcArgv for the game's main (saga-pc's names). */
// GLOBAL: BIONICLE 0x618a1c
int PcArgc = 1;

#ifdef __clang__
/* The port builds: the room the original has. Its next global is at 0x34d7610 (0x190 bytes, 100 pointers,
 * no code refers to the rest), and ParsePlatformArguments and SetOverrides go past the 16 named entries with
 * 15 or more arguments (the null after the last one, and the arguments themselves): with the default list and
 * one more (FRENCH, say), the original writes into that free space, where the port's layout had a path's
 * text (docs/linux.md 1.18). */
char *PcArgv[100];
#else
// GLOBAL: BIONICLE 0x34d7480
char *PcArgv[16];
#endif

// GLOBAL: BIONICLE 0x34d7630
char PcModuleFilename[MAX_PATH];

// GLOBAL: BIONICLE 0x3607680
char PcExecutableFilename[MAX_PATH];

// FUNCTION: BIONICLE 0x57ac00
char *SkipArgumentSpaces(char *cursor) {
    while (*cursor == ' ') {
        cursor++;
    }
    return cursor;
}

/* Cuts the next argument out of the command line in place: up to terminator (a space, or
 * the closing quote); an empty one is NULL. */
// FUNCTION: BIONICLE 0x57ac20
char *ParseArgumentToken(char *cursor, char terminator, char **argument) {
    int length;

    length = 0;
    if (*cursor == terminator) {
        cursor++;
    }
    *argument = cursor;
    while (*cursor != '\0') {
        if (*cursor == terminator) {
            *cursor = '\0';
            cursor++;
            break;
        }
        length++;
        cursor++;
    }
    if (length == 0) {
        *argument = NULL;
    }
    return cursor;
}

/* Splits the command line into PcArgv after the module's path, noting -RelaunchMCE. */
// FUNCTION: BIONICLE 0x57aca0
extern "C" void ParsePlatformArguments(char *command_line) {
    char *cursor;

    PcArgc = 1;
    GetModuleFileNameA(GetModuleHandleA(NULL), PcModuleFilename, MAX_PATH);
    PcArgv[0] = PcModuleFilename;
    strcpy(PcExecutableFilename, PcModuleFilename);
    PcRelaunchMce = 0;
    cursor = command_line;
    while (*cursor != '\0') {
        cursor = SkipArgumentSpaces(cursor);
        if (*cursor == '"') {
            cursor = ParseArgumentToken(cursor, '"', &PcArgv[PcArgc]);
        } else {
            cursor = ParseArgumentToken(cursor, ' ', &PcArgv[PcArgc]);
        }
        // STRING: BIONICLE 0x5e28d0
        if (NuStrICmp(PcArgv[PcArgc], "-RelaunchMCE") == 0) {
            PcRelaunchMce = 1;
        } else if (PcArgv[PcArgc] != NULL) {
            PcArgc++;
        }
    }
}

/* Whether this is Windows Vista (6.0) or later. */
// FUNCTION: BIONICLE 0x57adb0
extern "C" BOOL PcIsVistaOrLater(void) {
    OSVERSIONINFOEXA info;
    DWORDLONG condition;

    condition = 0;
    memset(&info, 0, sizeof(info));
    info.dwOSVersionInfoSize = sizeof(info);
    info.dwMajorVersion = 6;
    info.dwMinorVersion = 0;
    condition = VerSetConditionMask(condition, VER_MAJORVERSION, VER_GREATER_EQUAL);
    condition = VerSetConditionMask(condition, VER_MINORVERSION, VER_GREATER_EQUAL);
    return VerifyVersionInfoA(&info, VER_MAJORVERSION | VER_MINORVERSION, condition);
}

/* The window title and class name, and the window's client size (names ours). */
// GLOBAL: BIONICLE 0x6189dc
// STRING: BIONICLE 0x5e28b8
char *PcWindowTitle = "TitleNotSet";

// GLOBAL: BIONICLE 0x6189e8
int PcWindowWidth = 800;

// GLOBAL: BIONICLE 0x6189ec
int PcWindowHeight = 600;

/* The running game's window, in a section every instance shares, so a second copy can
 * bring the first forward (name ours). */
#pragma data_seg(".shr")
// GLOBAL: BIONICLE 0x362c000
HWND PcInstanceWindow = NULL;
#pragma data_seg()
#pragma comment(linker, "/SECTION:.shr,RWS")

#ifdef _MSC_VER /* Linux: port/sdl/window.c */
/* Registers the window class and opens the game window, unless the game is already
 * running: then brings that one forward and fails.
 * Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x57aff0
extern "C" int CreateGameWindow(HINSTANCE instance, int show) {
    HWND myWindow;
    bool already;
    HANDLE hMutex;
    DWORD flags;
    RECT rect;

    memset(&win_message, 0, sizeof(win_message));
    PcWindowClass.cbSize = sizeof(WNDCLASSEXA);
    PcWindowClass.style = CS_HREDRAW | CS_VREDRAW;
    PcWindowClass.lpfnWndProc = WindowProc;
    PcWindowClass.cbClsExtra = 0;
    PcWindowClass.cbWndExtra = 0;
    PcWindowClass.hInstance = instance;
    // STRING: BIONICLE 0x5e29c4
    PcWindowClass.hIcon = LoadIconA(instance, "gameicon.ico");
    PcWindowClass.hCursor = LoadCursorA(NULL, IDC_ARROW);
    PcWindowClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    PcWindowClass.lpszMenuName = NULL;
    PcWindowClass.lpszClassName = PcWindowTitle;
    PcWindowClass.hIconSm = LoadIconA(PcWindowClass.hInstance, "gameicon.ico");
    if (!RegisterClassExA(&PcWindowClass)) {
        // STRING: BIONICLE 0x5e29a0
        MessageBoxA(NULL, "Window Registration Failed!",
                    // STRING: BIONICLE 0x5e29bc
                    "Error!", MB_ICONEXCLAMATION | MB_OK);
        return 0;
    }
    if (pc_display.requested_windowed) {
        flags = WS_OVERLAPPEDWINDOW;
    } else {
        flags = WS_POPUP | WS_VISIBLE;
    }
    rect.left = 0;
    rect.right = PcWindowWidth;
    rect.bottom = PcWindowHeight;
    rect.top = 0;
    AdjustWindowRect(&rect, flags, FALSE);
    rect.right = rect.right - rect.left;
    rect.left = 0;
    rect.bottom = rect.bottom - rect.top;
    rect.top = 0;
    myWindow = CreateWindowExA(0, PcWindowTitle, PcWindowTitle, flags, rect.left, rect.top, rect.right, rect.bottom, NULL, NULL, instance, NULL);
    if (myWindow == NULL) {
        // STRING: BIONICLE 0x5e2988
        MessageBoxA(NULL, "Window Creation Failed!", "Error!", MB_ICONEXCLAMATION | MB_OK);
        return 0;
    }
    already = false;
    // STRING: BIONICLE 0x5e2958
    hMutex = CreateMutexA(NULL, TRUE, "TTales-{BB049982-BDFA-42a0-8584-3917255CBA0E} ");
    already = GetLastError() == ERROR_ALREADY_EXISTS;
    if (hMutex != NULL) {
        ReleaseMutex(hMutex);
    }
    if (already) {
        HWND other = PcInstanceWindow;

        if (other != NULL) {
            SetForegroundWindow(other);
            if (IsIconic(other)) {
                ShowWindow(other, SW_RESTORE);
            }
        }
        CoUninitialize();
        return 0;
    }
    PcInstanceWindow = myWindow;
    ShowWindow(myWindow, show);
    UpdateWindow(myWindow);
    pc_hwnd = myWindow;
    return 1;
}
#else
extern "C" int CreateGameWindow(HINSTANCE instance, int show);
#endif

/* The instance and the show command WinMain was given (names ours). */
// GLOBAL: BIONICLE 0x34b6ce4
HINSTANCE pc_hinstance;

// GLOBAL: BIONICLE 0x34b6cec
int pc_show_command;

#ifdef _MSC_VER /* Linux: port/sdl/main.c */
/* Saves and switches off the accessibility hotkeys, the screen saver and power saving,
 * starts COM, reads the command line and, if the user may play, runs the game at high
 * priority; then puts it all back. */
// FUNCTION: BIONICLE 0x57b330
extern "C" int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show) {
    BOOL result;
    HANDLE process;

    pc_hinstance = instance;
    pc_show_command = show;
    SystemParametersInfoA(SPI_GETSTICKYKEYS, sizeof(STICKYKEYS), &PcStickyKeys, 0);
    SystemParametersInfoA(SPI_GETTOGGLEKEYS, sizeof(TOGGLEKEYS), &PcToggleKeys, 0);
    SystemParametersInfoA(SPI_GETFILTERKEYS, sizeof(FILTERKEYS), &PcFilterKeys, 0);
    SetAccessibility(false);
    SystemParametersInfoA(SPI_GETSCREENSAVEACTIVE, 0, &PcScreenSaverEnabled, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_GETLOWPOWERACTIVE, 0, &PcLowPowerActive, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_GETPOWEROFFACTIVE, 0, &PcPowerOffActive, SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_SETSCREENSAVEACTIVE, 0, NULL, SPIF_SENDCHANGE);
    CpuDetectFeatures();
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    NuLanguageSet(1);
    ParsePlatformArguments(command_line);
    if (!PcCheckGamePermissions(true)) {
        PcShutdown();
        return 0;
    }
    process = GetCurrentProcess();
    result = SetPriorityClass(process, HIGH_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    main(PcArgc, PcArgv);
    PcShutdown();
    return 0;
}
#endif

/* The configuration table nuconfig.txt fills (src/stubs). */
// FUNCTION: BIONICLE 0x57b450
extern "C" int *PCGetConfigTable(void) {
    return pc_config_table;
}

// FUNCTION: BIONICLE 0x57b460
extern "C" void PCSetConfigValue(int index, int value) {
    pc_config_table[index] = value;
}

// FUNCTION: BIONICLE 0x57b480
extern "C" int PCGetConfigValue(int index) {
    return pc_config_table[index];
}

#ifdef _MSC_VER /* Linux: port/sdl/events.c */
/* Handles the window messages waiting; 0 once the game is told to quit. */
// FUNCTION: BIONICLE 0x57b490
extern "C" int PCProcessMessages(void) {
    while (PeekMessageA(&win_message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&win_message);
        DispatchMessageA(&win_message);
        if (win_message.message == WM_QUIT) {
            return 0;
        }
    }
    return 1;
}
#endif

/* The user's local application data folder (name ours). */
// GLOBAL: BIONICLE 0x34d7738
static char pc_user_folder[MAX_PATH];

// FUNCTION: BIONICLE 0x57b680
extern "C" char *PcGetUserFolder(void) {
    if (SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, pc_user_folder) >= 0) {
        return pc_user_folder;
    }
    return NULL;
}

/* Writes the save folder (TTales\<title>\ under the user folder, created if missing) to
 * path. */
// FUNCTION: BIONICLE 0x57b6b0
extern "C" void PCGetSaveFolder(char *path) {
    DWORD attributes;

    strcpy(path, PcGetUserFolder());
    strcat(path, "\\");
    strcat(path, PcCompanyName);
    strcat(path, "\\");
    strcat(path, PcGameTitle);
    attributes = GetFileAttributesA(path);
    strcat(path, "\\");
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        SHCreateDirectoryExA(NULL, path, NULL);
    }
}

/* Sets the window title, and the company and game names the user folder goes under. */
// FUNCTION: BIONICLE 0x57b900
extern "C" void PCSetWindowTitle(char *title) {
    PcWindowTitle = title;
}

// FUNCTION: BIONICLE 0x57b910
extern "C" void PCSetGameNames(const char *company, const char *title) {
    PcCompanyName = company;
    PcGameTitle = title;
}

/* A PC setting the game sets once (name ours). */
// GLOBAL: BIONICLE 0x34d7618
int pc_unknown_34d7618;

// FUNCTION: BIONICLE 0x57b930
extern "C" void PCSetUnknown34d7618(int value) {
    pc_unknown_34d7618 = value;
}

/* The critical section the frame and the loaders share (name ours). */
// GLOBAL: BIONICLE 0x35133b4
int pc_frame_section;

// FUNCTION: BIONICLE 0x57b940
extern "C" void PCFrameLock(void) {
    NuThreadCriticalSectionBegin(pc_frame_section);
}

// FUNCTION: BIONICLE 0x57b960
extern "C" void PCFrameUnlock(void) {
    NuThreadCriticalSectionEnd(pc_frame_section);
}

/* The world transform as an identity matrix (name ours). */
// GLOBAL: BIONICLE 0x35133c0
D3DMATRIX pc_world_identity;

// FUNCTION: BIONICLE 0x57b980
extern "C" void PCSetWorldIdentity(void) {
    PCUnknown558090(&pc_world_identity);
    d3dSetTransform(D3DTS_WORLD, &pc_world_identity);
}

/* The render target PCBeginScene last set, and a flag to set it again (names ours). */
// GLOBAL: BIONICLE 0x34dc890
int pc_rendertarget_dirty;

// GLOBAL: BIONICLE 0x34d7a40
int pc_rendertarget_current;

// FUNCTION: BIONICLE 0x57b9b0
extern "C" void PCInvalidateRenderTarget(void) {
    pc_rendertarget_dirty = 1;
    pc_rendertarget_current = -1;
}

/* A texture's surface for a level. */
// FUNCTION: BIONICLE 0x57b9d0
extern "C" void NudxTx_GetTextureSurface(void *texture, int level, void **surface) {
    if (texture == NULL) {
        // STRING: BIONICLE 0x5e2a14
        NuPCEmptyFolded("NudxTx_GetTextureSurface , pTexture = NULL");
    } else if (((IDirect3DTexture9 *)texture)->GetSurfaceLevel(level, (IDirect3DSurface9 **)surface) < 0) {
        // STRING: BIONICLE 0x5e29f4
        NuPCEmptyFolded("Failed to d3dGetSurfaceLevel");
    }
}

/* A texture's surface description for a level (in one buffer). */
// GLOBAL: BIONICLE 0x34dc870
static D3DSURFACE_DESC pc_texture_desc;

// FUNCTION: BIONICLE 0x57ba10
extern "C" D3DSURFACE_DESC *NudxTx_GetTextureDesc(void *texture, int level) {
    if (texture != NULL) {
        if (((IDirect3DTexture9 *)texture)->GetLevelDesc(level, &pc_texture_desc) < 0) {
            // STRING: BIONICLE 0x5e2a40
            NuPCEmptyFolded("Failed to d3dGetLevelDesc");
        }
    } else {
        return NULL;
    }
    return &pc_texture_desc;
}

/* Starts a frame on a render target, setting it first unless it's the current one. */
// FUNCTION: BIONICLE 0x57ba50
extern "C" int PCBeginScene(int target) {
    if (target - 1 != pc_rendertarget_current || target != -1) {
        PCSetRenderTarget(target);
    }
    d3dBeginScene();
    return 0;
}

/* nuconfig.txt's reader and its defaults (game code next to edsubsys; src/stubs, names
 * ours): the user folder's copy, then the game folder's. */
extern "C" {
int ConfigReadUserSettings(char *file);
int ConfigReadUserTable(char *file, int *table);
int ConfigReadGameSettings(void);
int ConfigReadGameTable(int *table);
void ConfigRestoreDefaults(void);
void ConfigInitUnknown5277b0(void *a, void *b, void *c);
extern int pc_config_unknown_6cb228;
}

/* Loads the configuration: defaults from the window size, then nuconfig.txt from the user
 * folder, else the game folder; then applies the multisample, mode, window and quality
 * settings. */
// FUNCTION: BIONICLE 0x57b4e0
extern "C" void PCLoadNuConfig(void) {
    char olddir[160];
    int read_settings;
    char curpath[160];
    int values;

    memset(pc_config_table, -1, sizeof(pc_config_table));
    pc_config_table[4] = 10;
    pc_config_table[3] = 32;
    pc_config_table[1] = PcWindowHeight;
    pc_config_table[0] = PcWindowWidth;
    pc_config_table[2] = 60;
    pc_config_table[6] = 10;
    pc_config_table[5] = 10;
    pc_config_table[4] = 10;
    pc_config_table[7] = 0;
    // STRING: BIONICLE 0x5df454
    read_settings = ConfigReadUserSettings("nuconfig.txt");
    values = ConfigReadUserTable("nuconfig.txt", pc_config_table);
    NuFileGetCurrentDirectory(olddir);
    NuFileGetCurrentPath(curpath);
    NuFileSetCurrentDirectory("");
    ConfigReadGameSettings();
    if (values == -1) {
        ConfigReadGameTable(pc_config_table);
    }
    if (read_settings == -1) {
        ConfigRestoreDefaults();
    }
    NuFileSetCurrentDirectory(olddir);
    BH_REPLAY_NUCONFIG();
    if (pc_config_table[10] == -1) {
        pc_config_table[10] = 0;
    }
    pc_display.SetMultisampleChecked(pc_config_table[10]);
    pc_display.SetRequestedMode(pc_config_table[0], pc_config_table[1], 0);
    pc_display.SetRequestedWindowed(pc_display.requested_windowed);
    pc_config_unknown_6cb228 = pc_config_table[7];
    if (pc_config_table[9] == -1) {
        PCSetQualityLevel(20);
    } else {
        PCSetQualityLevel(pc_config_table[9]);
    }
    ConfigInitUnknown5277b0(NULL, NULL, NULL);
}

/* The folder and the full path PCBuildUserFilePath builds (names ours). */
// GLOBAL: BIONICLE 0x34d7940
char pc_user_file_dir[256];

// GLOBAL: BIONICLE 0x34d7840
char pc_user_file_path[256];

/* Opens name in directory: under the user's "<company>\<title>\" folder if flags is 1
 * (making the folders if the first try fails), else as given. */
// FUNCTION: BIONICLE 0x57b750
extern "C" FILE *PCBuildUserFilePath(const char *name, const char *directory, int flags, const char *mode) {
    FILE *fp;

    if (flags == 1) {
        strcpy(pc_user_file_dir, PcGetUserFolder());
        strcat(pc_user_file_dir, "\\");
        strcat(pc_user_file_dir, PcCompanyName);
        strcat(pc_user_file_dir, "\\");
        strcat(pc_user_file_dir, PcGameTitle);
        strcat(pc_user_file_dir, "\\");
        strcat(pc_user_file_dir, directory);
    } else {
        strcpy(pc_user_file_dir, directory);
    }
    strcpy(pc_user_file_path, pc_user_file_dir);
    strcat(pc_user_file_path, name);
    fp = fopen(pc_user_file_path, mode);
    if (fp == NULL) {
        strcpy(pc_user_file_dir, PcGetUserFolder());
        strcat(pc_user_file_dir, "\\");
        strcat(pc_user_file_dir, PcCompanyName);
        CreateDirectoryA(pc_user_file_dir, NULL);
        strcat(pc_user_file_dir, "\\");
        strcat(pc_user_file_dir, PcGameTitle);
        CreateDirectoryA(pc_user_file_dir, NULL);
        strcat(pc_user_file_dir, "\\");
        strcat(pc_user_file_dir, directory);
        CreateDirectoryA(pc_user_file_dir, NULL);
        fp = fopen(pc_user_file_path, mode);
    }
    directory = pc_user_file_path; /* a dead store, in the original too */
    return fp;
}

/* The Direct3D buffers other modules release before a device reset and make again after
 * it (src/stubs; names ours), and the Bink player's and the textures' hooks. */
extern "C" {
void DebrisReleaseD3DBuffers(void);
void NuRndrQueueReleaseBuffers(void);
void NuRndrQueueCreateBuffers(void);
void PCResetDevice(void);
void NuRndrReleaseVertexBuffer(void);
void NuRndrCreateVertexBuffer(void);
void NuDlistReleaseVertexBuffer(void);
void NuDlistCreateVertexBuffer(void);
void DebrisCreateD3DBuffers(void);
int NuZeroFolded();
void NuWaterReleaseForReset(void);
void NuTexReleaseForReset(void);
void NuTexRecreateRenderTargets(void);
}
void NuFmvLostDevice(void);
void NuFmvMtlLostDevice(void);
void NuFmvResetDevice(void);
void NuFmvMtlResetDevice(void);

/* Releases the default-pool resources before a device reset (or at shutdown): unbinds the
 * textures and streams, then the effects, the render queue's buffers, the display's
 * surfaces and targets, every module's vertex buffers, the font and the movie player's. */
// FUNCTION: BIONICLE 0x57ba90
extern "C" void PCReleaseRenderResources(void) {
    if (!PCDeviceIsAbsent()) {
        d3dSetTexture(0, NULL);
        d3dSetTexture(1, NULL);
        d3dSetTexture(2, NULL);
        d3dSetTexture(3, NULL);
        d3dSetStreamSource(0, NULL, 0, 0);
        d3dSetStreamSource(1, NULL, 0, 0);
        d3dSetStreamSource(2, NULL, 0, 0);
        d3dSetStreamSource(3, NULL, 0, 0);
    }
    PCEffectsOnLostDevice();
    NuEmptyFolded();
    NuZeroFolded();
    NuEmptyFolded();
    NuRndrQueueReleaseBuffers();
    if (pc_display.back_buffer != NULL) {
        pc_display.back_buffer->Release();
        pc_display.back_buffer = NULL;
    }
    if (pc_display.depth_surface != NULL) {
        pc_display.depth_surface->Release();
        pc_display.depth_surface = NULL;
    }
    if (pc_display.unknown_200 != NULL) {
        pc_display.unknown_200->Release();
        pc_display.unknown_200 = NULL;
    }
    if (pc_display.unknown_1fc != NULL) {
        pc_display.unknown_1fc->Release();
        pc_display.unknown_1fc = NULL;
    }
    pc_display.ReleaseDefaultTargets();
    PCReleaseOffscreenTargets();
    NuRndrReleaseVertexBuffer();
    NuDlistReleaseVertexBuffer();
    NuEmptyFolded();
    DebrisReleaseD3DBuffers();
    NuWaterReleaseForReset();
    NuTexReleaseForReset();
    if (pc_display.font != NULL) {
        pc_display.font->Release();
        pc_display.font = NULL;
    }
    NuFmvLostDevice();
    NuFmvMtlLostDevice();
}

/* Makes everything PCReleaseRenderResources released again, after the reset. */
// FUNCTION: BIONICLE 0x57bc20
extern "C" void PCRecreateRenderResources(void) {
    pc_display.DetectFeatureSupport();
    PCInvalidateRenderTarget();
    pc_display.CreateDefaultTargets();
    NuEmptyFolded();
    NuRndrQueueCreateBuffers();
    PCEffectsOnResetDevice();
    pc_display.ReleaseDefaultPoolResources();
    PCCreateOffscreenTargets();
    NuRndrCreateVertexBuffer();
    NuDlistCreateVertexBuffer();
    DebrisCreateD3DBuffers();
    NuEmptyFolded();
    NuZeroFolded();
    NuEmptyFolded();
    NuTexRecreateRenderTargets();
    d3dxCreateFont(14, 0, 0, 0, FALSE, 0, 0, 0, 0, "Arial", (void **)&pc_display.font);
    PCResetDevice();
    NuFmvResetDevice();
    NuFmvMtlResetDevice();
}

/* Switches the display to a mode: full screen at the refresh rate, or a window. */
// FUNCTION: BIONICLE 0x57bcc0
extern "C" void PCSetVideoMode(int width, int height, int refresh, int windowed) {
    if (windowed == 0) {
        pc_display.SetRequestedMode(width, height, refresh);
        pc_display.SetRequestedWindowed(0);
    } else {
        pc_display.SetRequestedWindowed(1);
        pc_display.SetRequestedMode(width, height, 0);
    }
    pc_display.CreateOrResetDevice();
}

/* Fills a 256-entry table with i^gamma scaled so 255 maps to 255 * brightness, clamped to
 * 255 (optimized code past the engine: numath/nugamma.c, name ours). */
extern "C" void NuBuildGammaTable(float gamma, float brightness, unsigned char *table);

/* The gamma table the ramp is built from (name ours). */
// GLOBAL: BIONICLE 0x3513400
unsigned char pc_gamma_table[256];

/* Sets the display's gamma ramp from a gamma and a brightness, the same on all three
 * channels (pc-names' PCSaveScreenshot). */
// FUNCTION: BIONICLE 0x57bdf0
extern "C" void PCSetGamma(float gamma, float brightness) {
    int j;
    D3DGAMMARAMP ramp;
    int value;

    NuBuildGammaTable(gamma, brightness, pc_gamma_table);
    for (j = 0; j < 256; j++) {
        value = pc_gamma_table[j];
        value <<= 8;
        ramp.red[j] = value;
        ramp.green[j] = value;
        ramp.blue[j] = value;
    }
    PCDeviceSetGammaRamp(&ramp);
}

/* Windows Vista's Game Explorer (gameux.h), as the parental controls check uses it. */
struct IGameExplorer {
    virtual HRESULT __stdcall QueryInterface(const IID &iid, void **out) = 0;
    virtual ULONG __stdcall AddRef() = 0;
    virtual ULONG __stdcall Release() = 0;
    virtual HRESULT __stdcall AddGame(BSTR binary_path, BSTR install_dir, int scope, GUID *instance) = 0;
    virtual HRESULT __stdcall RemoveGame(GUID instance) = 0;
    virtual HRESULT __stdcall UpdateGame(GUID instance) = 0;
    virtual HRESULT __stdcall VerifyAccess(BSTR binary_path, BOOL *has_access) = 0; /* +0x18 */
};

// GLOBAL: BIONICLE 0x5e2938
const GUID CLSID_GameExplorer = {0x9a5ea990, 0x3034, 0x4d6f, {0x91, 0x28, 0x01, 0xf3, 0xc6, 0x10, 0x22, 0xbc}};

// GLOBAL: BIONICLE 0x5e2948
const GUID IID_IGameExplorer = {0xe7b2fb72, 0xd728, 0x49b3, {0xa5, 0xf2, 0x18, 0xeb, 0xf5, 0xf1, 0x34, 0x9e}};

/* Whether parental controls let this user play: Game Explorer's VerifyAccess on the exe
 * (Microsoft's sample); always yes where there's no Game Explorer (before Vista). Shows a
 * message if not and report is set. */
// FUNCTION: BIONICLE 0x57ae60
extern "C" bool PcCheckGamePermissions(bool report) {
    IGameExplorer *explorer;
    BOOL has_access;
    bool cleanup_com;
    HRESULT res;

    has_access = TRUE;
    res = E_FAIL;
    cleanup_com = false;
    explorer = NULL;
    res = CoInitialize(NULL);
    cleanup_com = SUCCEEDED(res);
    res = CoCreateInstance(CLSID_GameExplorer, NULL, CLSCTX_INPROC_SERVER, IID_IGameExplorer, (void **)&explorer);
    if (FAILED(res) || explorer == NULL) {
        has_access = TRUE;
    } else {
        WCHAR binary_path[MAX_PATH] = {0};
        BSTR path_bstr = NULL;

        MultiByteToWideChar(CP_ACP, 0, PcExecutableFilename, MAX_PATH, binary_path, MAX_PATH);
        path_bstr = SysAllocString(binary_path);
        res = explorer->VerifyAccess(path_bstr, &has_access);
        if (path_bstr != NULL) {
            SysFreeString(path_bstr);
        }
        if (FAILED(res)) {
            has_access = FALSE;
        }
    }
    if (explorer != NULL) {
        explorer->Release();
    }
    if (cleanup_com) {
        CoUninitialize();
    }
    if (!has_access && report) {
        char *caption;
        char *message;

        switch (NuLanguageGet()) {
        default:
            // STRING: BIONICLE 0x5e291c
            caption = "Insufficient Permissions";
            // STRING: BIONICLE 0x5e28e0
            message = "You do not have sufficient permissions to play this game.";
            break;
        }
        MessageBoxA(pc_hwnd, message, caption, MB_ICONERROR);
    }
    return has_access == TRUE;
}

/* Returns 1. The linker folded identical functions into this one: NuInitHardware's
 * DirectX 9.0c check (which passes a caption and a message) and two values the renderer's
 * init reads (0x53b4c0), so it takes any arguments. */
// FUNCTION: BIONICLE 0x57ba80
extern "C" int PCReturnTrue(...) {
    return 1;
}

/* The display's refresh rates for a size, its field at 0x188, and a copy of its back buffer
 * (names ours). */
// FUNCTION: BIONICLE 0x57bd20
extern "C" int PCGetRefreshRates(int width, int height, int *rates) {
    return pc_display.GetRefreshRates(width, height, rates);
}

// FUNCTION: BIONICLE 0x57bd40
extern "C" int PCDisplayGetField188(void) {
    return pc_display.GetField188();
}

// FUNCTION: BIONICLE 0x57bd50
extern "C" void PCCopyBackBuffer(IDirect3DSurface9 *surface) {
    d3dStretchRect(pc_display.GetBackBuffer(), NULL, surface, NULL, D3DTEXF_NONE);
}

/* Releases a COM object, if there is one. */
// FUNCTION: BIONICLE 0x57bd80
extern "C" int PCReleaseComObject(IUnknown *object) {
    if (object != NULL) {
        object->Release();
        object = NULL;
    }
    return 0;
}

/* Creates a texture: a managed one with its mip levels, or a one-level render target. */
// FUNCTION: BIONICLE 0x57bda0
extern "C" void NudxTx_CreateTexture(int format, int width, int height, int levels, int rendertarget, void **texture) {
    if (rendertarget == 0) {
        d3dCreateTexture(width, height, levels, 0, format, D3DPOOL_MANAGED, texture);
    } else {
        d3dCreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, texture);
    }
}

/* Keeps a vector and copies it out (names ours). */
// GLOBAL: BIONICLE 0x34d7a44
NUVEC pc_stored_vec;

// FUNCTION: BIONICLE 0x57c380
extern "C" NUVEC PCStoreVec3(float x, float y, float z) {
    pc_stored_vec.x = x;
    pc_stored_vec.y = y;
    pc_stored_vec.z = z;
    return pc_stored_vec;
}

/* The back buffer's size. */
// FUNCTION: BIONICLE 0x57c470
extern "C" UINT PCGetScreenWidth(void) {
    return pc_display.pp.BackBufferWidth;
}

// FUNCTION: BIONICLE 0x57c480
extern "C" UINT PCGetScreenHeight(void) {
    return pc_display.pp.BackBufferHeight;
}

/* The render target in use: 0 the back buffer, else a texture id + 1 (name ours). */
// GLOBAL: BIONICLE 0x3513500
int pc_rendertarget_index;

/* Renders to the back buffer (target 1) or a texture's top level (target = its id + 1),
 * and sets the viewport and the PS2-style screen size to the target's size.
 * Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x57c520
extern "C" int PCSetRenderTarget(int target) {
    NUSYSTEX *systex;
    IDirect3DSurface9 *surface;
    D3DVIEWPORT9 viewport;
    D3DSURFACE_DESC desc;
    int ind;

    ind = target - 1;
    if (ind == pc_rendertarget_index) {
        /* (already current) */
    } else {
        pc_rendertarget_index = ind;
    }
    if (ind == 0) {
        d3dSetRenderTarget(0, pc_display.GetBackBuffer());
        d3dSetDepthStencilSurface(pc_display.depth_surface);
        pc_display.GetBackBuffer()->GetDesc(&desc);
        nurndr_pixel_width = desc.Width;
        nurndr_pixel_height = desc.Height;
        nurndr_pixel_width = pc_display.pp.BackBufferWidth;
        nurndr_pixel_height = pc_display.pp.BackBufferHeight;
    } else {
        surface = NULL;
        systex = NuTexGetSysTex(ind + 1);
        ((IDirect3DTexture9 *)systex->d3dtexture)->GetSurfaceLevel(0, &surface);
        d3dSetRenderTarget(0, surface);
        d3dSetDepthStencilSurface(NULL);
        desc = *NudxTx_GetTextureDesc(systex->d3dtexture, 0);
        nurndr_pixel_width = desc.Width;
        nurndr_pixel_height = desc.Height;
        if (surface != NULL) {
            surface->Release();
            surface = NULL;
        }
    }
    viewport.Height = nurndr_pixel_height;
    viewport.Width = nurndr_pixel_width;
    viewport.MinZ = 0.0f;
    viewport.MaxZ = 1.0f;
    viewport.X = 0;
    viewport.Y = 0;
    d3dSetViewport(&viewport);
    NuVpSetSize(nurndr_pixel_width * 16.0f, nurndr_pixel_height * 16.0f);
    NuVpUpdate();
    PS2_VCNTR_X = nurndr_pixel_width / 2;
    PS2_VCNTR_Y = nurndr_pixel_height / 2;
    return 0;
}

/* Puts the device's render, sampler and texture stage states back to the game's defaults. */
// FUNCTION: BIONICLE 0x57c6e0
extern "C" void PCResetDevice(void) {
    int i;

    PCFrameLock();
    d3dSetRenderState(D3DRS_LIGHTING, FALSE);
    d3dSetRenderState(7 /* D3DRS_ZENABLE */, TRUE);
    d3dSetRenderState(14 /* D3DRS_ZWRITEENABLE */, TRUE);
    d3dSetRenderState(15 /* D3DRS_ALPHATESTENABLE */, FALSE);
    d3dSetRenderState(D3DRS_SRCBLEND, 2 /* D3DBLEND_ONE */);
    d3dSetRenderState(D3DRS_DESTBLEND, 1 /* D3DBLEND_ZERO */);
    d3dSetRenderState(24 /* D3DRS_ALPHAREF */, 0);
    d3dSetRenderState(25 /* D3DRS_ALPHAFUNC */, 8 /* D3DCMP_ALWAYS */);
    d3dSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    d3dSetRenderState(52 /* D3DRS_STENCILENABLE */, FALSE);
    for (i = 0; i < 8; i++) {
        d3dSetSamplerState(i, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        d3dSetSamplerState(i, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        d3dSetSamplerState(i, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    }
    d3dSetTexture(0, NULL);
    d3dSetTexture(1, NULL);
    d3dSetRenderState(22 /* D3DRS_CULLMODE */, D3DCULL_NONE);
    d3dSetTextureStageState(1, 1 /* D3DTSS_COLOROP */, 1 /* D3DTOP_DISABLE */);
    d3dSetTextureStageState(1, 4 /* D3DTSS_ALPHAOP */, 1 /* D3DTOP_DISABLE */);
    PCFrameUnlock();
}

/* Meant to pick the value nearest a target (75, for refresh rates); as written it keeps
 * any value within 10000 of the one before.
 * Locals named for their /Od stack order (tools/odrank.py). */
// FUNCTION: BIONICLE 0x57c830
extern "C" int PCPickClosestValue(int unused, int *values, int count) {
    int target;
    int bestdiff;
    int i;
    int closest;

    target = 75;
    closest = 0;
    bestdiff = 10000;
    for (i = 0; i < count; i++) {
        if (abs(values[i] - closest) < bestdiff) {
            closest = values[i];
        }
    }
    return closest;
}

// FUNCTION: BIONICLE 0x57c8a0
extern "C" IDirect3DSurface9 *PCGetBackBuffer(void) {
    return pc_display.GetBackBuffer();
}

// FUNCTION: BIONICLE 0x57c8b0
extern "C" int PCSetMultisample(int index) {
    return pc_display.SetMultisampleChecked(index);
}

// FUNCTION: BIONICLE 0x57c8d0
extern "C" int PCSupportsMultisample(int index) {
    return pc_display.SupportsMultisample(index);
}

/* One of the owner's key flags (name ours). */
// FUNCTION: BIONICLE 0x57d670
extern "C" int PCGetKeyFlag(int index) {
    return nu_keyboard_owner.key_flags[index];
}

/* A PC setting, -1 until set (names ours). */
// GLOBAL: BIONICLE 0x618af4
int pc_unknown_618af4 = -1;

// FUNCTION: BIONICLE 0x5806b0
extern "C" int PCGetGlobal_618af4(void) {
    return pc_unknown_618af4;
}

/* Two flags, and counters that set them when they run out (names ours). */
// GLOBAL: BIONICLE 0x3517ed8
int pc_flag_0;

// GLOBAL: BIONICLE 0x3517edc
int pc_flag_1;

// GLOBAL: BIONICLE 0x3517ee0
int pc_flag_pair_enabled;

// GLOBAL: BIONICLE 0x3517ee8
int pc_flag_0_count;

// GLOBAL: BIONICLE 0x3517eec
int pc_flag_1_count;

// FUNCTION: BIONICLE 0x5806c0
extern "C" void PCFlagSet(int which) {
    if (which == 1) {
        pc_flag_1 = 1;
    } else if (which == 0) {
        pc_flag_0 = 1;
    }
}

// FUNCTION: BIONICLE 0x5806f0
extern "C" void PCFlagClear(int which) {
    if (which == 1) {
        pc_flag_1 = 0;
    } else if (which == 0) {
        pc_flag_0 = 0;
    }
}

// FUNCTION: BIONICLE 0x580720
extern "C" void PCFlagCountDecrement(void) {
    if (--pc_flag_0_count == 0) {
        pc_flag_0 = 1;
    }
}

// FUNCTION: BIONICLE 0x580740
extern "C" void PCFlagCountIncrement(void) {
    if (pc_flag_0_count == 0) {
        pc_flag_0 = 0;
    }
    pc_flag_0_count++;
}

// FUNCTION: BIONICLE 0x580770
extern "C" void PCFlagThunkA(void) {
    PCFlagSetPair();
    PCFlagCountDecrement();
}

// FUNCTION: BIONICLE 0x580780
extern "C" void PCFlagThunkB(void) {
    PCFlagClearPair();
    PCFlagCountIncrement();
}

// FUNCTION: BIONICLE 0x580790
extern "C" void PCFlagSetPair(void) {
    if (pc_flag_pair_enabled) {
        if (--pc_flag_1_count == 0) {
            PCFlagSet(1);
        }
    }
}

// FUNCTION: BIONICLE 0x5807c0
extern "C" void PCFlagClearPair(void) {
    if (pc_flag_pair_enabled) {
        if (pc_flag_1_count == 0) {
            PCFlagClear(1);
        }
        pc_flag_1_count++;
    }
}

/* The PS2's 16 KB scratchpad, as a stack in main memory: each allocation keeps the previous
 * top just after itself, for NuScratchRelease (names ours). */
// GLOBAL: BIONICLE 0x3513e78
static unsigned char pc_scratchpad[0x4000];

// GLOBAL: BIONICLE 0x618af8
bh_uintptr_t pc_scratch_top = (bh_uintptr_t)pc_scratchpad;

// FUNCTION: BIONICLE 0x5807f0
extern "C" void *NuScratchAlloc32(int size) {
    bh_uintptr_t previous;
    bh_uintptr_t block;

    previous = pc_scratch_top;
    block = (pc_scratch_top + 3) & ~3;
    pc_scratch_top = ((size + 3) & ~3) + block;
    *(bh_uintptr_t *)pc_scratch_top = previous;
    pc_scratch_top += sizeof(bh_uintptr_t);
    return (void *)block;
}

// FUNCTION: BIONICLE 0x580840
extern "C" void *NuScratchAlloc64(int size) {
    bh_uintptr_t previous;
    bh_uintptr_t block;

    previous = pc_scratch_top;
    block = (pc_scratch_top + 7) & ~7;
    pc_scratch_top = ((size + 3) & ~3) + block;
    *(bh_uintptr_t *)pc_scratch_top = previous;
    pc_scratch_top += sizeof(bh_uintptr_t);
    return (void *)block;
}

// FUNCTION: BIONICLE 0x580890
extern "C" void NuScratchRelease(void) {
    pc_scratch_top = ((bh_uintptr_t *)pc_scratch_top)[-1];
}

/* A pad read the PS2 way: through NuPadRead. */
// FUNCTION: BIONICLE 0x5808b0
extern "C" int NuPs2ReadPad(NUPAD *pad) {
    return NuPadRead(pad, -1);
}

/* The open DMA tag, and the template vpDmaTag_EndEx starts one from (names ours). */
// GLOBAL: BIONICLE 0x3517e78
bh_uintptr_t pc_dmatag_start;

/* A PS2 quadword (name ours). */
struct PC_QWORD {
    unsigned int w[4];
};

// GLOBAL: BIONICLE 0x618b5c
PC_QWORD pc_dmatag_template = {{0x60000000, 0, 0, 0}};

/* Closes the open DMA tag: its quadword count. */
// FUNCTION: BIONICLE 0x5808d0
extern "C" VARIPTR vpDmaTag_End(VARIPTR ptr) {
    int qwc;

    if (pc_dmatag_start == 0) {
        // STRING: BIONICLE 0x5e302c
        NuPCEmptyFolded("Attempted to DmaTag_End without Begin or Add");
    }
    qwc = (int)(((ptr.intaddr - pc_dmatag_start) >> 4) - 1);
    if (qwc > 0xffff) {
        // STRING: BIONICLE 0x5e3008
        NuPCEmptyFolded("Warning - dma packet exceeds 1MB");
    }
    *(unsigned short *)pc_dmatag_start = qwc;
    pc_dmatag_start = 0;
    return ptr;
}

/* Opens a DMA tag at ptr with d0 and d1 in its upper words. */
// FUNCTION: BIONICLE 0x580930
extern "C" VARIPTR vpDmaTag_EndEx(VARIPTR ptr, unsigned int d0, unsigned int d1) {
    pc_dmatag_start = ptr.intaddr;
    pc_dmatag_template.w[2] = d0;
    pc_dmatag_template.w[3] = d1;
    *(PC_QWORD *)ptr.u32 = pc_dmatag_template;
    ptr.intaddr += 16;
    return ptr;
}

/* A stick axis (0-255) with a dead zone around the centre, scaled to -127..127. */
// FUNCTION: BIONICLE 0x580990
extern "C" int NuPs2ApplyDeadZone(int v, int deadrng) {
    v -= 0x80;
    if (v > deadrng) {
        return (v - deadrng) * 0x7f / (0x7f - deadrng);
    }
    if (v < -deadrng) {
        return (v + deadrng) * 0x7f / (0x7f - deadrng);
    }
    return 0;
}

/* Chains the particle sets' DMA tags: each points at the next, the last ends the chain. */
// FUNCTION: BIONICLE 0x5809e0
extern "C" void LinkDmaParticalSets(int **table, int count) {
    int *tag;
    int i;

    tag = table[count - 1];
    *tag = (*tag & 0x8fffffff) + 0x60000000;
    for (i = count - 2; i >= 0; i--) {
        tag = table[i];
        *tag = (*tag & 0x8fffffff) + 0x20000000;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ != 4
        /* The next set's address whole, over tag[2] (a VIF word no PC code reads): NuPartDrawChunk reads a
         * pointer at tag + 4 (docs/64bit.md step 10). */
        memcpy(&tag[1], &table[i + 1], sizeof(table[i + 1]));
#else
        tag[1] = (int)(bh_intptr_t)table[i + 1];
#endif
    }
}

/* The hardware features, by index: whether each is on, and (index + 50) whether the device
 * supports it (d3dCalls.cpp names those it uses; the rest are ours). */
extern int pc_feature_3513e1c;
extern int pc_shadow_map_enabled;
extern "C" int pc_shadow_map_supported;
extern int pc_extra_targets_enabled;
extern int pc_extra_targets_supported;
extern "C" int pc_depth_texture_enabled;
extern "C" int pc_depth_texture_supported;
extern int pc_feature_3513dd0;
extern int pc_feature_3513e3c;

#pragma bss_seg(".bhf$dbc") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513dbc
int pc_hw_feature_1;
#pragma bss_seg()

#pragma bss_seg(".bhf$e28") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513e28
int pc_hw_feature_1_supported;
#pragma bss_seg()

#pragma bss_seg(".bhf$db8") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513db8
int pc_hw_feature_4;
#pragma bss_seg()

#pragma bss_seg(".bhf$e24") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513e24
int pc_hw_feature_4_supported;
#pragma bss_seg()

#pragma bss_seg(".bhf$da8") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513da8
int pc_hw_feature_5;
#pragma bss_seg()

#pragma bss_seg(".bhf$e14") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513e14
int pc_hw_feature_5_supported;
#pragma bss_seg()

#pragma bss_seg(".bhf$dac") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513dac
int pc_hw_feature_7;
#pragma bss_seg()

#pragma bss_seg(".bhf$e18") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513e18
int pc_hw_feature_7_supported;
#pragma bss_seg()

#pragma bss_seg(".bhf$db4") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513db4
int pc_hw_feature_8;
#pragma bss_seg()

#pragma bss_seg(".bhf$e20") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513e20
int pc_hw_feature_8_supported;
#pragma bss_seg()

#pragma bss_seg(".bhf$dcc") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513dcc
int pc_hw_feature_10;
#pragma bss_seg()

#pragma bss_seg(".bhf$e38") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513e38
int pc_hw_feature_10_supported;
#pragma bss_seg()

// FUNCTION: BIONICLE 0x5802d0
extern "C" int PCGetHwFeature(int feature) {
    switch (feature) {
    case 0:
        return pc_unknown_3513db0;
    case 1:
        return pc_hw_feature_1;
    case 2:
        return pc_shadow_map_enabled;
    case 3:
        return pc_extra_targets_enabled;
    case 4:
        return pc_hw_feature_4;
    case 5:
        return pc_hw_feature_5;
    case 6:
        return pc_depth_texture_enabled;
    case 7:
        return pc_hw_feature_7;
    case 8:
        return pc_hw_feature_8;
    case 9:
        return pc_feature_3513dd0;
    case 10:
        return pc_hw_feature_10;
    case 50:
        return pc_feature_3513e1c;
    case 51:
        return pc_hw_feature_1_supported;
    case 59:
        return pc_feature_3513e3c;
    case 52:
        return pc_shadow_map_supported;
    case 53:
        return pc_extra_targets_supported;
    case 54:
        return pc_hw_feature_4_supported;
    case 55:
        return pc_hw_feature_5_supported;
    case 56:
        return pc_depth_texture_supported;
    case 58:
        return pc_hw_feature_8_supported;
    case 57:
        return pc_hw_feature_7_supported;
    case 60:
        return pc_hw_feature_10_supported;
    default:
        return 0;
    }
}

/* Turns a feature on or off, if the device supports it (feature 0 only ever on). */
// FUNCTION: BIONICLE 0x580440
extern "C" void PCSetHwFeatureIfValid(int feature, int value) {
    if (value == -1) {
        return;
    }
    switch (feature) {
    case 0:
        if (pc_feature_3513e1c) {
            pc_unknown_3513db0 = 1;
        }
        break;
    case 1:
        if (pc_hw_feature_1_supported) {
            pc_hw_feature_1 = value;
        }
        break;
    case 2:
        if (pc_shadow_map_supported) {
            pc_shadow_map_enabled = value;
        }
        break;
    case 3:
        if (pc_extra_targets_supported) {
            pc_extra_targets_enabled = value;
        }
        break;
    case 4:
        if (pc_hw_feature_4_supported) {
            pc_hw_feature_4 = value;
        }
        break;
    case 5:
        if (pc_hw_feature_5_supported) {
            pc_hw_feature_5 = value;
        }
        break;
    case 6:
        if (pc_depth_texture_supported) {
            pc_depth_texture_enabled = value;
        }
        break;
    case 7:
        if (pc_hw_feature_7_supported) {
            pc_hw_feature_7 = value;
        }
        break;
    case 8:
        if (pc_hw_feature_8_supported) {
            pc_hw_feature_8 = value;
        }
        break;
    case 9:
        if (pc_feature_3513e3c) {
            pc_feature_3513dd0 = value;
        }
        break;
    case 10:
        if (pc_hw_feature_10_supported) {
            pc_hw_feature_10 = value;
        }
        break;
    }
}

/* Sets a feature's support and state together. Case 2 sets feature 9's flags (in the
 * original too). */
// FUNCTION: BIONICLE 0x580580
extern "C" void PCSetHwFeature(int feature, int value) {
    switch (feature) {
    case 0:
        pc_feature_3513e1c = value;
        pc_unknown_3513db0 = value;
        break;
    case 1:
        pc_hw_feature_1_supported = value;
        pc_hw_feature_1 = value;
        break;
    case 9:
        pc_feature_3513e3c = value;
        pc_feature_3513dd0 = value;
        break;
    case 2:
        pc_feature_3513e3c = value;
        pc_feature_3513dd0 = value;
        break;
    case 3:
        pc_extra_targets_supported = value;
        pc_extra_targets_enabled = value;
        break;
    case 4:
        pc_hw_feature_4_supported = value;
        pc_hw_feature_4 = value;
        break;
    case 5:
        pc_hw_feature_5_supported = value;
        pc_hw_feature_5 = value;
        break;
    case 6:
        pc_depth_texture_supported = value;
        pc_depth_texture_enabled = value;
        break;
    case 8:
        pc_hw_feature_8_supported = value;
        pc_hw_feature_8 = value;
        break;
    case 7:
        pc_hw_feature_7_supported = value;
        pc_hw_feature_7 = value;
        break;
    case 10:
        pc_hw_feature_10_supported = value;
        pc_hw_feature_10 = value;
    }
}

/* Checks the device each frame: a device that can be reset is reset; a driver error or
 * anything unexpected closes the game. */
// FUNCTION: BIONICLE 0x57dd80
extern "C" void PCCheckDevice(void) {
    HRESULT result;

    if (pc_app_active == 0 && pc_render_inactive == 0) {
        return;
    }
    result = PCDeviceTestCooperativeLevel();
    if (result < 0) {
        switch (result) {
        case D3DERR_DEVICELOST:
            break;
        case D3DERR_DEVICENOTRESET:
            pc_display.CreateOrResetDevice();
            break;
        case D3DERR_DRIVERINTERNALERROR:
            // STRING: BIONICLE 0x5e2f88
            NuPCEmptyFolded("Internal driver error. Aplication will now shut down. Please restart");
            SendMessageA(pc_hwnd, WM_CLOSE, 0, 0);
            break;
        default:
            NuPCEmptyFolded("Unknown Error. Aplication will now shut down. Please restart");
            SendMessageA(pc_hwnd, WM_CLOSE, 0, 0);
            break;
        }
    }
}

/* The vertex declarations, by VTXDCLTYPE (PCCreateVertexDeclarations makes them; name
 * ours). */
// GLOBAL: BIONICLE 0x3513ce8
void *pc_vertex_declarations[28];

// FUNCTION: BIONICLE 0x57de30
extern "C" void PCSetVertexDeclaration(int type) {
    if (pc_vertex_declarations[type] != NULL) {
        d3dSetVertexDeclaration(pc_vertex_declarations[type]);
    } else {
        // STRING: BIONICLE 0x5e2fd0
        NuPCEmptyFolded("Attempted to set NULL vertex declaration VTXDCLTYPE<%i>", type);
    }
}

/* Makes the game's 26 fixed vertex declarations (slots 1 to 26 of pc_vertex_declarations):
 * position, normal, colour and texture coordinates in stream 0, with skinning, extra
 * texture coordinates, tangents and per-instance streams in the later ones. The arrays are
 * named for their /Od stack order. */
// FUNCTION: BIONICLE 0x57de70
extern "C" int PCCreateVertexDeclarations(void) {
    D3DVERTEXELEMENT9 vd1[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vd1, &pc_vertex_declarations[1]);
    D3DVERTEXELEMENT9 decls_2[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decls_2, &pc_vertex_declarations[2]);
    D3DVERTEXELEMENT9 vtx3[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {1, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vtx3, &pc_vertex_declarations[3]);
    D3DVERTEXELEMENT9 vtx4[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {1, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vtx4, &pc_vertex_declarations[4]);
    D3DVERTEXELEMENT9 vd_5[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {1, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0},
        {1, 24, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vd_5, &pc_vertex_declarations[5]);
    D3DVERTEXELEMENT9 elements_6[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(elements_6, &pc_vertex_declarations[6]);
    D3DVERTEXELEMENT9 dcl23[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {2, 0, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(dcl23, &pc_vertex_declarations[23]);
    D3DVERTEXELEMENT9 dcl24[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {1, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        {2, 0, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 2},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(dcl24, &pc_vertex_declarations[24]);
    D3DVERTEXELEMENT9 vd_25[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vd_25, &pc_vertex_declarations[25]);
    D3DVERTEXELEMENT9 layout26[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {1, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        {2, 0, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 2},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(layout26, &pc_vertex_declarations[26]);
    D3DVERTEXELEMENT9 vtx7[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 28, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {0, 36, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vtx7, &pc_vertex_declarations[7]);
    D3DVERTEXELEMENT9 decl8[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decl8, &pc_vertex_declarations[8]);
    D3DVERTEXELEMENT9 decl_18[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decl_18, &pc_vertex_declarations[18]);
    D3DVERTEXELEMENT9 layout_9[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 1},
        {1, 16, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 2},
        {1, 32, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 3},
        {1, 48, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 4},
        {1, 64, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 5},
        {1, 80, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 6},
        {1, 96, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 7},
        {1, 112, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 8},
        {1, 128, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 9},
        {1, 144, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 10},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(layout_9, &pc_vertex_declarations[9]);
    D3DVERTEXELEMENT9 decl_10[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 1},
        {2, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decl_10, &pc_vertex_declarations[10]);
    D3DVERTEXELEMENT9 vtx11[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 1},
        {2, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {2, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vtx11, &pc_vertex_declarations[11]);
    D3DVERTEXELEMENT9 decl12[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 1},
        {2, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {2, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decl12, &pc_vertex_declarations[12]);
    D3DVERTEXELEMENT9 vd13[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 1},
        {2, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {2, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0},
        {2, 24, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vd13, &pc_vertex_declarations[13]);
    D3DVERTEXELEMENT9 dcl_14[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(dcl_14, &pc_vertex_declarations[14]);
    D3DVERTEXELEMENT9 decl15[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {1, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decl15, &pc_vertex_declarations[15]);
    D3DVERTEXELEMENT9 decl_16[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {1, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decl_16, &pc_vertex_declarations[16]);
    D3DVERTEXELEMENT9 ve_17[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0},
        {0, 20, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0},
        {0, 32, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
        {0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 48, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0},
        {1, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0},
        {1, 24, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(ve_17, &pc_vertex_declarations[17]);
    D3DVERTEXELEMENT9 d19[] = {
        {0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITIONT, 0},
        {0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 20, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(d19, &pc_vertex_declarations[19]);
    D3DVERTEXELEMENT9 vtx20[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        {0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(vtx20, &pc_vertex_declarations[20]);
    D3DVERTEXELEMENT9 dcl_21[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(dcl_21, &pc_vertex_declarations[21]);
    D3DVERTEXELEMENT9 decl_22[] = {
        {0, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
        {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {2, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 1},
        {3, 0, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
        D3DDECL_END(),
    };
    d3dCreateVertexDeclaration(decl_22, &pc_vertex_declarations[22]);
    return 1;
}

/* Which hardware features the options allow, by feature (name ours). */
// GLOBAL: BIONICLE 0x3513cb8
int pc_hw_feature_allowed[11];

/* The GPU's table record, the NVIDIA driver's details, and whether that driver suits
 * (names ours). */
// GLOBAL: BIONICLE 0x3513e48
PCGPURECORD *pc_gpu;

// GLOBAL: BIONICLE 0x3513e4c
PC_NV_DRIVER_INFO *pc_nv_driver;

// GLOBAL: BIONICLE 0x3513e50
int pc_nv_driver_ok;

/* Works out the hardware features from the GPU table and the NVIDIA driver, turns off those
 * the options don't allow, and has the display recreated if the extra targets or shadow
 * maps are supported. */
// FUNCTION: BIONICLE 0x57d680
extern "C" void PCDetectHardwareFeatures(void) {
    int i;

    pc_gpu = PCGetGpuRecord();
    if (pc_gpu == NULL) {
        pc_nv_driver = NULL;
        PCSetHwFeature(3, 0);
        PCSetHwFeature(6, 0);
        PCSetHwFeature(2, 0);
        PCSetHwFeature(9, 0);
    } else {
        pc_nv_driver = PCQueryNvidiaDriver();
        if (pc_nv_driver != NULL) {
            if (pc_nv_driver->sli_gpu_count >= 2 && (pc_nv_driver->sli_flags & 0x10000000) && !(pc_nv_driver->sli_flags & 4)) {
                pc_nv_driver_ok = 1;
            } else {
                pc_nv_driver_ok = 0;
            }
            switch (pc_nv_driver->aa_mode) {
            case 0:
                pc_unknown_618af4 = -1;
                break;
            default:
                pc_unknown_618af4 = 2;
                break;
            }
        }
        if (pc_hw_feature_1_supported) {
            pc_hw_feature_1 = (pc_gpu->unknown_04 & 1) != 0;
        }
        if (pc_feature_3513e1c) {
            pc_unknown_3513db0 = (pc_gpu->unknown_04 & 2) != 0;
        }
        if (pc_feature_3513e3c) {
            pc_feature_3513dd0 = (pc_gpu->unknown_04 & 0x40) != 0;
        }
    }
    for (i = 0; i < 11; i++) {
        if (pc_hw_feature_allowed[i] == 0) {
            PCSetHwFeature(i, 0);
        }
    }
    if (PCGetHwFeature(53) || PCGetHwFeature(52)) {
        pc_display.SetCreated(0);
    }
}

/* Not placed yet (src/stubs): the debris code's release of its three Direct3D buffers
 * (name ours). */
extern "C" void DebrisReleaseD3DBuffers(void);
extern "C" void PCReleaseRenderResources(void);
extern "C" void NuRndrQueueReleaseBuffers(void);
extern "C" int pc_render_flags;
extern IDirect3DSurface9 *pc_target_quarter_surface;

/* Whether to copy the back buffer into the quarter-size target at the end of the frame, and
 * a flag cleared then (names ours). */
// GLOBAL: BIONICLE 0x337a374
int pc_copy_back_buffer_pending;

// GLOBAL: BIONICLE 0x3518780
int pc_unknown_3518780;

/* Two more hardware feature flags: only the init memset writes them (names ours). */
#pragma bss_seg(".bhf$dec") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513dec
int pc_feature_3513dec;
#pragma bss_seg()

#pragma bss_seg(".bhf$e0c") /* the feature block PCInitGraphicsCaps clears, in the original's order */
// GLOBAL: BIONICLE 0x3513e0c
int pc_feature_3513e0c;
#pragma bss_seg()

/* A pretransformed, coloured, textured vertex (D3DFVF_XYZRHW | DIFFUSE | TEX1; name
 * ours). */
struct PC_SCREEN_VERTEX {
    NUVEC pos;
    float rhw;
    unsigned int colour;
    float u;
    float v;
};

/* Draws the render texture over the screen (half-texel offset, clamped, linear) into the
 * back buffer; while the device is being created, only resets the state. */
// FUNCTION: BIONICLE 0x57beb0
extern "C" void PCDrawFullscreenQuad(void) {
    PC_SCREEN_VERTEX quad[4];

    if (pc_display.IsCreated()) {
        d3dSetRenderTarget(0, pc_display.GetBackBuffer());
        d3dSetVertexShader(NULL);
        d3dSetPixelShader(NULL);
        d3dSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        d3dSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        d3dSetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    } else {
        d3dSetRenderTarget(0, pc_display.back_buffer);
        d3dSetVertexShader(NULL);
        d3dSetPixelShader(NULL);
        d3dBeginScene();
        quad[0].pos = PCStoreVec3(0.0f, 0.0f, 0.5f);
        quad[0].rhw = 1.0f;
        quad[0].colour = 0xffffffff;
        quad[0].u = 1.0f / pc_display.pp.BackBufferWidth / 2.0f + 0.0f;
        quad[0].v = 1.0f / pc_display.pp.BackBufferHeight / 2.0f + 0.0f;
        quad[1].pos = PCStoreVec3((float)pc_display.pp.BackBufferWidth, 0.0f, 0.5f);
        quad[1].rhw = 1.0f;
        quad[1].colour = 0xffffffff;
        quad[1].u = 1.0f / pc_display.pp.BackBufferWidth / 2.0f + 1.0f;
        quad[1].v = 1.0f / pc_display.pp.BackBufferHeight / 2.0f + 0.0f;
        quad[2].pos = PCStoreVec3((float)pc_display.pp.BackBufferWidth, (float)pc_display.pp.BackBufferHeight, 0.5f);
        quad[2].rhw = 1.0f;
        quad[2].colour = 0xffffffff;
        quad[2].u = 1.0f / pc_display.pp.BackBufferWidth / 2.0f + 1.0f;
        quad[2].v = 1.0f / pc_display.pp.BackBufferHeight / 2.0f + 1.0f;
        quad[3].pos = PCStoreVec3(0.0f, (float)pc_display.pp.BackBufferHeight, 0.5f);
        quad[3].rhw = 1.0f;
        quad[3].colour = 0xffffffff;
        quad[3].u = 1.0f / pc_display.pp.BackBufferWidth / 2.0f + 0.0f;
        quad[3].v = 1.0f / pc_display.pp.BackBufferHeight / 2.0f + 1.0f;
        d3dSetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        d3dSetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        d3dSetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        d3dSetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        d3dSetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        d3dSetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        PCSetVertexDeclaration(0x13);
        d3dSetTexture(0, (IDirect3DBaseTexture9 *)pc_display.GetRenderTexture());
        d3dSetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        d3dSetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        d3dSetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        d3dSetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        d3dSetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        d3dSetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        d3dDrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, quad, sizeof(PC_SCREEN_VERTEX));
        d3dEndScene();
    }
}

/* Ends the frame (NuRndrClear calls it): the back buffer copy if one was asked for, the
 * full-screen pass, Present, back to the back buffer; counts the frame, clears the polled
 * pads and sets up the next frame's target. */
// FUNCTION: BIONICLE 0x57c3c0
extern "C" int PCPresentFrame(void) {
    if (pc_copy_back_buffer_pending) {
        PCCopyBackBuffer(pc_target_quarter_surface);
    }
    pc_copy_back_buffer_pending = 0;
    PCDrawFullscreenQuad();
    d3dPresent(NULL, NULL, NULL, NULL);
    d3dSetRenderTarget(0, pc_display.GetBackBuffer());
    pc_unknown_3518780 = 0;
    pc_render_flags++;
    PcInput_ClearPolled();
    if (pc_extra_targets_enabled) {
        if (pc_feature_3513dec && pc_feature_3513e0c) {
            PCRestoreBackBufferTarget(1);
        } else {
            PCRestoreBackBufferTarget(0);
        }
    } else {
        PCRestoreBackBufferTarget(0);
    }
    return 0;
}

/* Sets up the display adapter and frame timer, the keyboard and mouse, the render queue
 * buffers and the warning box; the frame critical section unless the device is
 * multithreaded. */
// FUNCTION: BIONICLE 0x57c490
extern "C" void PCInitPlatform(HWND hwnd, HINSTANCE instance) {
    if (!pc_display.multithreaded) {
        pc_frame_section = NuThreadCreateCriticalSection();
    }
    pc_display.InitializeAdapter();
    pc_display.ResetFrameTimer();
    nu_keyboard_owner.Setup(hwnd, instance);
    PCInvalidateRenderTarget();
    PCInitUnknown5c5060();
    NuEmptyFolded();
    NuRndrQueueCreateBuffers();
    PCNativeWarningDebugState.Initialize();
}

/* Shuts down the warning box, the keyboard and mouse, the render resources and the
 * display. */
// FUNCTION: BIONICLE 0x57c4f0
extern "C" void PCShutdownPlatform(void) {
    PCNativeWarningDebugState.Shutdown();
    nu_keyboard_owner.Shutdown();
    PCReleaseRenderResources();
    pc_display.Shutdown();
}

/* Releases the effects, the textures, the render queue buffers and the debris buffers. */
// FUNCTION: BIONICLE 0x57c800
extern "C" void PCShutdownRender(void) {
    PCReleaseEffectPool();
    NuEmptyFolded();
    NuTexClose();
    NuEmptyFolded();
    NuRndrQueueReleaseBuffers();
    DebrisReleaseD3DBuffers();
}

/* The Intel Extreme Graphics chips (82865G, 82852/855GM, 82845G, 82830M; name ours). */
extern "C" {
// GLOBAL: BIONICLE 0x3513e44
int pc_intel_extreme_graphics;
}

/* Picks the shader model: the configured one (config value 0x13) if the card has it, else
 * the best the card has, written back to nuconfig.txt. A card without pixel shaders 1.1
 * gets software vertex processing if it has 1.0 or is an Intel chip, else a message in the
 * game's language. Then the hardware features each model allows, the input, the effects
 * and the vertex declarations. memset clears the feature block from pc_hw_feature_5 to
 * shader_model (0x98 bytes; declared as separate globals here). */
#ifdef __clang__
extern "C" int pc_unknown_3513de8;
extern "C" int pc_unknown_3513e08;
#endif
// FUNCTION: BIONICLE 0x57d820
extern "C" int PCInitGraphicsCaps(void) {
    int config;
    HRESULT hr;
    D3DADAPTER_IDENTIFIER9 adapter;

#ifdef __clang__
    /* The block's 26 globals, each cleared, in the original's order (0x3513da8-0x3513e3c). The
     * MSVC build lays them out as the original through `.bhf$<address>` sections and
     * tools/pools.py's fillers; clang ignores bss_seg for C's tentative definitions and puts
     * C++'s in initialised sections, so lld-link can't keep that order (docs/clang.md). The
     * words between them no source declares, so nothing reads them. */
    pc_hw_feature_5 = 0;
    pc_hw_feature_7 = 0;
    pc_unknown_3513db0 = 0;
    pc_hw_feature_8 = 0;
    pc_hw_feature_4 = 0;
    pc_hw_feature_1 = 0;
    pc_depth_texture_enabled = 0;
    pc_extra_targets_enabled = 0;
    pc_shadow_map_enabled = 0;
    pc_hw_feature_10 = 0;
    pc_feature_3513dd0 = 0;
    pc_unknown_3513de8 = 0;
    pc_feature_3513dec = 0;
    pc_unknown_3513e08 = 0;
    pc_feature_3513e0c = 0;
    pc_hw_feature_5_supported = 0;
    pc_hw_feature_7_supported = 0;
    pc_feature_3513e1c = 0;
    pc_hw_feature_8_supported = 0;
    pc_hw_feature_4_supported = 0;
    pc_hw_feature_1_supported = 0;
    pc_depth_texture_supported = 0;
    pc_extra_targets_supported = 0;
    pc_shadow_map_supported = 0;
    pc_hw_feature_10_supported = 0;
    pc_feature_3513e3c = 0;
#else
    memset(&pc_hw_feature_5, 0, 0x98);
#endif
    pc_unknown_3513db0 = 1;
    pc_display.InitializeFactory();
    PCDetectGpuVendor();
    config = PCGetConfigValue(0x13);
    if (config > 0) {
        switch (config) {
        case 1:
            if (pc_display.caps.VertexShaderVersion >= D3DVS_VERSION(1, 1)) {
                if (pc_display.caps.PixelShaderVersion >= D3DPS_VERSION(1, 1)) {
                    shader_model = 1;
                } else {
                    config = -1;
                }
            } else {
                config = -1;
            }
            break;
        case 2:
            if (pc_display.caps.VertexShaderVersion >= D3DVS_VERSION(2, 0)) {
                if (pc_display.caps.PixelShaderVersion >= D3DPS_VERSION(2, 0)) {
                    shader_model = 2;
                } else {
                    config = -1;
                }
            } else {
                config = -1;
            }
            break;
        case 3:
            if (pc_display.caps.VertexShaderVersion > D3DVS_VERSION(2, 0)) {
                if (pc_display.caps.PixelShaderVersion > D3DPS_VERSION(2, 0)) {
                    shader_model = 3;
                } else {
                    config = -1;
                }
            } else {
                config = -1;
            }
            break;
        case 4:
            if (pc_display.caps.VertexShaderVersion >= D3DVS_VERSION(3, 0)) {
                if (pc_display.caps.PixelShaderVersion >= D3DPS_VERSION(3, 0)) {
                    shader_model = 4;
                } else {
                    config = -1;
                }
            } else {
                config = -1;
            }
            break;
        default:
            config = -1;
            break;
        }
    }
    if (config == -1) {
        if (pc_display.caps.VertexShaderVersion >= D3DVS_VERSION(1, 1) && pc_display.caps.PixelShaderVersion >= D3DPS_VERSION(1, 1)) {
            shader_model = 1;
        }
        if (pc_display.caps.VertexShaderVersion >= D3DVS_VERSION(2, 0) && pc_display.caps.PixelShaderVersion >= D3DPS_VERSION(2, 0)) {
            shader_model = 2;
        }
        if (pc_display.caps.VertexShaderVersion > D3DVS_VERSION(2, 0) && pc_display.caps.PixelShaderVersion > D3DPS_VERSION(2, 0)) {
            shader_model = 3;
        }
        if (pc_display.caps.VertexShaderVersion >= D3DVS_VERSION(3, 0) && pc_display.caps.PixelShaderVersion >= D3DPS_VERSION(3, 0)) {
            shader_model = 4;
        }
        if (shader_model != 0) {
            PCSetConfigValue(0x13, shader_model);
            PCWriteNuConfig();
        }
    }
    if (shader_model == 0) {
        if (pc_display.caps.PixelShaderVersion >= D3DPS_VERSION(1, 0)) {
            pc_display.force_software = 1;
            shader_model = 1;
        } else {
            hr = pc_display.d3d->GetAdapterIdentifier(0, 0, &adapter);
            if (hr == 0 && adapter.VendorId == 0x8086) {
                pc_display.force_software = 1;
                shader_model = 1;
                if (adapter.DeviceId == 0x2572 || adapter.DeviceId == 0x3582 || adapter.DeviceId == 0x2562 ||
                    adapter.DeviceId == 0x3577) {
                    pc_intel_extreme_graphics = 1;
                }
            }
        }
    }
    if (PCGetAdapterVendorId() == 0x10de) {
        /* NVIDIA GeForce FX 5200 to 5700 class chips: shader model 1 at most. */
        switch (PCGetAdapterDeviceId()) {
        case 0x311:
        case 0x312:
        case 0x314:
        case 0x321:
        case 0x322:
        case 0x323:
        case 0x326:
        case 0x341:
        case 0x342:
        case 0x343:
        case 0x344:
            if (shader_model > 1) {
                shader_model = 1;
            }
            break;
        }
    }
    if (shader_model == 0) {
        switch (NuLanguageGet()) {
        case 2: /* French */
            PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                      // STRING: BIONICLE 0x5e2ea8
                                      "Impossible de lancer ce jeu sur votre ordinateur.\nUne carte graphique compatible avec Pixel Shaders v.1.1 est n\351cessaire.\nLe jeu va maintenant \352tre ferm\351.");
            break;
        case 4: /* German */
            PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                      // STRING: BIONICLE 0x5e2e10
                                      "Das Spiel kann auf diesem System leider nicht ausgef\374hrt werden.\nDu brauchst eine Pixel Shader v1.1-kompatible Grafikkarte.\nDas Spiel wird nun beendet.");
            break;
        case 5: /* Italian */
            PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                      // STRING: BIONICLE 0x5e2d78
                                      "Purtroppo, il tuo sistema non \350 in grado di eseguire il gioco.\n\310 necessaria una scheda video che supporti Pixel Shaders v1.1.\nIl gioco verr\340 chiuso.");
            break;
        case 3: /* Spanish */
            PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                      // STRING: BIONICLE 0x5e2cd8
                                      "Lo sentimos, pero tu ordenador no puede ejecutar este juego.\nSe necesita una tarjeta gr\341fica compatible con Pixel Shaders v1.1.\nEl juego finalizar\341 ahora.");
            break;
        case 8: /* Danish */
            PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                      // STRING: BIONICLE 0x5e2c40
                                      "Beklager, men din maskine kan ikke k\370re dette spil.\nDen skal have et grafikkort der underst\370tter Pixel Shaders v1.1.\nSpillet vil nu blive lukket.");
            break;
        case 6: /* Dutch */
            PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                      // STRING: BIONICLE 0x5e2ba8
                                      "Helaas is je pc niet geschikt voor dit spel.\nJe hebt een grafische kaart met Pixel Shaders v1.1-ondersteuning nodig.\nHet spel wordt nu afgesloten.");
            break;
        default:
            PCGraphicsFatalDiagnostic(&PCNativeWarningDebugState,
                                      // STRING: BIONICLE 0x5e2b18
                                      "Sorry, but your machine is unable to run this game.\nIt requires a graphics card which supports Pixel Shaders v1.1.\nThe game will now exit.");
            break;
        }
    }
    PCSetHwFeature(10, 1);
    PCSetHwFeature(8, 1);
    if (shader_model >= 1) {
        PCSetHwFeature(0, 1);
    }
    if (shader_model >= 2) {
        PCSetHwFeature(0, 1);
        PCSetHwFeature(5, 1);
        PCSetHwFeature(1, 1);
        PCSetHwFeature(6, 1);
        PCSetHwFeature(4, 1);
    }
    if (shader_model >= 3) {
        PCSetHwFeature(3, 1);
    }
    if (shader_model >= 4) {
        PCSetHwFeature(9, 1);
    }
    if (pc_display.caps.NumSimultaneousRTs > 0 && shader_model >= 3) {
        PCSetHwFeature(2, 1);
    }
    PCDetectHardwareFeatures();
    PCInitPlatform(pc_hwnd, pc_hinstance);
    PCCreateEffects();
    PCCreateVertexDeclarations();
    SetCursor(NULL);
    d3dShowCursor(FALSE);
    d3dSetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    return 1;
}

/* The rest of NuInitHardware's start-up calls (src/stubs where not placed yet; the
 * NuRndrInit*, NuInitUnknown* and NuFileInitLock names are ours). */
extern "C" {
#include "numem.h"
#include "nuapi.h"
void NuTimeBarInit(void);
void NuLightInit(void);
void NuLightMatInit(void);
void NuTrigInit(void);
void NuMtlInit(void);
void NuMtlVariantsInit(int count, VARIPTR *buff, VARIPTR *buffend);
void NuDisplayListInit(VARIPTR *buff, VARIPTR buffend);
void NuQFntInit(VARIPTR *buff, VARIPTR buffend);
int NuQFntSetCoordinateSystem(int mode);
void NuAnimInit(int max_joints, VARIPTR *buff, VARIPTR buffend);
void NuGScnSetPCParams(float a, float b, int c);
int NuSoundInitV(VARIPTR *buff, VARIPTR buffend, int StreamChannels, int tokid, ...);
void NuSoundSetRequestTable(short *tab, int shortcount);
void NuSoundUpdate(void);
void NuVpInit(void);
void NuRndrQueueInit(VARIPTR *buff, VARIPTR buffend);
void NuRndrSetCoordMode(int mode);
void NuFileInitLock(void);
void NuRndrInitDefaults(void);
void NuRndrInitBuffers(void);
void NuRndrInitEx(int streambuffersize, VARIPTR *buff, VARIPTR buffend);
void NuTexInit(void);
void NuInitUnknown5587b0(void);
void NuInitBloom(VARIPTR *buff, VARIPTR buffend);
void NuShaderManagerInit(VARIPTR *buff, VARIPTR buffend);
void PCLoadNuConfig(void);
extern int nurndrq_max_vtx2d;
extern int nurndrq_max_vtx3d;
extern int nurndrq_cmd_size;
}

/* An empty set-up taking the buffer, folded into NuEmptyFolded (its name is lost). */
#define NuInitFoldedEmpty ((void (*)(VARIPTR *, VARIPTR))NuEmptyFolded)

/* The hardware features to drop when the card lacks them: the feature's supported flag
 * (index + 50), the feature, and the config value that asks for it (names ours). */
// GLOBAL: BIONICLE 0x618aa8
int pc_config_feature_check[5] = {51, 50, 58, 60, 59};

// GLOBAL: BIONICLE 0x618ac0
int pc_config_feature[5] = {1, 0, 8, 10, 9};

// GLOBAL: BIONICLE 0x618ad8
int pc_config_feature_value[5] = {11, 12, 13, 14, 15};

/* Starts the engine: reads the token list (token, then its values; 0 ends it), sets up the
 * file system, the window and the display, the hardware features from the config, then
 * each subsystem in turn, allocating from *ptr up to *end (a 64 MB heap first if heap_size
 * is set). As the PS2's (nups2/ps2api.c), whose local names these are, with PC tokens
 * from 0x2a for the window, the registry key and the display. */
// FUNCTION: BIONICLE 0x57c8f0
extern "C" int NuInitHardware(VARIPTR *ptr, VARIPTR *end, int heap_size, ...) {
    VARIPTR block;
    void *sfxfileinfo;
    VARIPTR *mpb_free;
    int ignored;
    int screen_y;
    int video_res_w;
    int soundstream_ptrs[8];
    int *tbhandle;
    NUPAD **pad1;
    int feature_arg;
    int reboot_iop;
    int reverbvol;
    int token29_value_idx;
    int unused2;
    int flickerfix;
    int unknown_34d7618;
    int created_set;
    NUDATHDR *dfs;
    short *soundtable;
    VARIPTR *mpb_base;
    int maxtexid;
    int filtermode;
    int video_res_h;
    int token28_num;
    int host;
    char *window_title;
    int screen_width;
    int glassrenderplane;
    int soundstreams_cnt;
    int maxmtl;
    int zmode;
    int cur_fs;
    int sfxfilemax;
    int *cddvdmode;
    int streamchannels;
    int tokid;
    int rndrstreamsize;
    int unused_1_name;
    int soundstreams[8];
    int windowed_val;
    int disabled_feature_arg;
    int soundtablesize;
    int swapmode;
    char *game_name_opt;
    int multithreaded;
    int i;
    unsigned int *tbcols;
    int eject_disc;
    int screen_x;
    char *regkey;
    int sound_enabled;
    int reverbtype;
    NUPAD **pad0;
    va_list args;
    int mpb_size;
    char *company_set;
    int videomode;
    int arg_token28_size;
    int data_streams_set;
    int screen_height;
    // GLOBAL: BIONICLE 0x618af0
    static char *dfs_name = "";
    // GLOBAL: BIONICLE 0x3513ce4
    static char *sfxdfs_name;

    cur_fs = 0;
    reboot_iop = 1;
    rndrstreamsize = 0x200000;
    tbcols = NULL;
    tbhandle = NULL;
    sfxfileinfo = NULL;
    sfxfilemax = 0;
    soundtable = NULL;
    soundtablesize = 0;
    sound_enabled = 0;
    reverbtype = 0;
    reverbvol = 0;
    pad0 = NULL;
    pad1 = NULL;
    videomode = 0;
    mpb_base = NULL;
    mpb_size = 0;
    mpb_free = NULL;
    glassrenderplane = 1;
    maxtexid = 0x400;
    filtermode = -1;
    token28_num = 4;
    arg_token28_size = 0x1000;
    token29_value_idx = 0;
    eject_disc = 0;
    unused_1_name = 0;
    unused2 = 0;
    cddvdmode = NULL;
    flickerfix = 0;
    screen_x = 0;
    screen_y = 0;
    video_res_w = 640;
    video_res_h = 224;
    soundstreams_cnt = 0;
    maxmtl = 0x200;
    zmode = 0x18;
    streamchannels = 3;
    data_streams_set = 0;
    swapmode = 2;
    // STRING: BIONICLE 0x5e2b0c
    regkey = "TTalesKey";
    window_title = NULL;
    company_set = NULL;
    game_name_opt = NULL;
    unknown_34d7618 = 0;
    windowed_val = 1;
    screen_width = 0;
    screen_height = 0;
    disabled_feature_arg = 0;
    created_set = 0;
    multithreaded = 0;
    NuAPIInit();
    if (heap_size != 0) {
        // STRING: BIONICLE 0x5e2b00
        block.voidptr = NuMemAllocFn(0x4000000, ".\\pcapi.cpp", 140);
        *ptr = block;
        end->intaddr = block.intaddr + 0x4000000;
    }
    for (i = 0; i < 11; i++) {
        pc_hw_feature_allowed[i] = 1;
    }
    NuFileInitLock();
    NuGScnSetPCParams(1.0f, 0.5f, 0);
    va_start(args, heap_size);
    do {
        tokid = va_arg(args, int);
        switch (tokid) {
        case 0:
            break;
        case 6:
            reboot_iop = va_arg(args, int);
            break;
        case 7:
            eject_disc = va_arg(args, int);
            break;
        case 4:
            cur_fs = va_arg(args, int);
            break;
        case 5:
            cddvdmode = va_arg(args, int *);
            break;
        case 0x16:
            dfs_name = va_arg(args, char *);
            break;
        case 0x17:
            sfxdfs_name = va_arg(args, char *);
            break;
        case 8:
            rndrstreamsize = va_arg(args, int);
            break;
        case 9:
            tbhandle = va_arg(args, int *);
            tbcols = va_arg(args, unsigned int *);
            break;
        case 0xa:
            sound_enabled = 1;
            sfxfileinfo = va_arg(args, void *);
            sfxfilemax = va_arg(args, int);
            soundtable = va_arg(args, short *);
            soundtablesize = va_arg(args, int);
            break;
        case 0x1a:
            sound_enabled = 0;
            ignored = va_arg(args, int);
            ignored = va_arg(args, int);
            ignored = va_arg(args, int);
            ignored = va_arg(args, int);
            break;
        case 0x21:
            if (soundstreams_cnt == 8) {
                // STRING: BIONICLE 0x5e2ad4
                NuPCEmptyFolded("Too many soundstreams reserved maximum = %d", 8);
            }
            soundstreams[soundstreams_cnt] = va_arg(args, int);
            soundstream_ptrs[soundstreams_cnt] = va_arg(args, int);
            soundstreams_cnt++;
            break;
        case 0x22:
            streamchannels = va_arg(args, int);
            break;
        case 0xb:
            reverbtype = va_arg(args, int);
            reverbvol = va_arg(args, int);
            break;
        case 0xe:
            pad0 = va_arg(args, NUPAD **);
            break;
        case 0xf:
            pad1 = va_arg(args, NUPAD **);
            break;
        case 0x12:
            videomode = va_arg(args, int);
            if (video_res_h == 224) {
                switch (videomode) {
                case 2:
                case 8:
                    video_res_h = 256;
                }
            }
            break;
        case 0x1f:
            video_res_w = va_arg(args, int);
            video_res_h = va_arg(args, int);
            break;
        case 0x20:
            swapmode = va_arg(args, int);
            break;
        case 0x24:
            zmode = va_arg(args, int);
            break;
        case 0x13:
            mpb_base = va_arg(args, VARIPTR *);
            mpb_size = va_arg(args, int);
            mpb_free = va_arg(args, VARIPTR *);
            break;
        case 0x14:
            screen_x = va_arg(args, int);
            screen_y = va_arg(args, int);
            break;
        case 0x15:
            glassrenderplane = va_arg(args, int);
            break;
        case 0x18:
            maxtexid = va_arg(args, int);
            break;
        case 0x19:
            filtermode = va_arg(args, int);
            break;
        case 0x1c:
            token28_num = va_arg(args, int);
            arg_token28_size = va_arg(args, int);
            break;
        case 0x1d:
            token29_value_idx = va_arg(args, int);
            break;
        case 0x1e:
            flickerfix = va_arg(args, int);
            break;
        case 0x23:
            maxmtl = va_arg(args, int);
            break;
        case 0x28:
            data_streams_set = va_arg(args, int);
            break;
        case 0x25:
            data_streams_set = va_arg(args, int);
            break;
        case 0x26:
            data_streams_set = va_arg(args, int);
            break;
        case 0x27:
            data_streams_set = va_arg(args, int);
            break;
        case 0x2b:
            regkey = va_arg(args, char *);
            break;
        case 0x2a:
            window_title = va_arg(args, char *);
            break;
        case 0x2c:
            company_set = va_arg(args, char *);
            break;
        case 0x2d:
            game_name_opt = va_arg(args, char *);
            break;
        case 0x2e:
            unknown_34d7618 = va_arg(args, int);
            break;
        case 0x2f:
            windowed_val = va_arg(args, int);
            break;
        case 0x30:
            screen_width = va_arg(args, int);
            screen_height = va_arg(args, int);
            break;
        case 0x31:
            disabled_feature_arg = va_arg(args, int);
            if (disabled_feature_arg < 11) {
                pc_hw_feature_allowed[disabled_feature_arg] = 0;
            }
            break;
        case 0x32:
            created_set = va_arg(args, int);
            pc_display.SetCreated(created_set);
            break;
        case 0x33:
            nurndrq_max_vtx2d = va_arg(args, int);
            break;
        case 0x34:
            nurndrq_max_vtx3d = va_arg(args, int);
            break;
        case 0x35:
            nurndrq_cmd_size = va_arg(args, int);
            break;
        case 0x36:
            multithreaded = va_arg(args, int);
            break;
        default:
            // STRING: BIONICLE 0x5e2ab0
            NuPCEmptyFolded("Unknown token %d in NuInitHardware", tokid);
            break;
        }
    } while (tokid != 0);
    va_end(args);
    host = NuFileInitEx(cur_fs, reboot_iop, eject_disc);
    if (dfs_name != NULL && *dfs_name != '\0') {
        dfs = NuDatOpen(dfs_name, NULL, NULL);
        NuDatSet(dfs);
    }
    PcReadRegistryLanguage(regkey);
    if (window_title != NULL) {
        PCSetWindowTitle(window_title);
    }
    if (company_set != NULL && game_name_opt != NULL) {
        PCSetGameNames(company_set, game_name_opt);
    }
    if (unknown_34d7618 != 0) {
        PCSetUnknown34d7618(unknown_34d7618);
    }
    // STRING: BIONICLE 0x5e2a64
    if (!PCReturnTrue("DirectX 9.0c not installed",
                        // STRING: BIONICLE 0x5e2a80
                        "This application requires DirectX 9.0c to run.")) {
        exit(1);
    }
    if (screen_width != 0 && screen_height != 0) {
        pc_display.SetRequestedMode(screen_width, screen_height, 0);
    }
    pc_display.SetRequestedWindowed(windowed_val);
    pc_display.multithreaded = multithreaded;
    PCLoadNuConfig();
    if (!CreateGameWindow(pc_hinstance, pc_show_command)) {
        exit(1);
    }
    NuRndrQueueInit(ptr, *end);
    PCInitGraphicsCaps();
    PCSetHwFeatureIfValid(1, PCGetConfigValue(0xb));
    PCSetHwFeatureIfValid(0, PCGetConfigValue(0xc));
    PCSetHwFeatureIfValid(8, PCGetConfigValue(0xd));
    PCSetHwFeatureIfValid(10, PCGetConfigValue(0xe));
    PCSetHwFeatureIfValid(9, PCGetConfigValue(0xf));
    PCSetHwFeatureIfValid(4, PCGetConfigValue(0x10));
    for (feature_arg = 0; feature_arg < 5; feature_arg++) {
        if (!PCGetHwFeature(pc_config_feature_check[feature_arg])) {
            PCSetConfigValue(pc_config_feature_value[feature_arg], 0);
            PCSetHwFeatureIfValid(pc_config_feature[feature_arg], 0);
        }
    }
    SetCursor(NULL);
    if (!PCDeviceIsAbsent()) {
        d3dShowCursor(FALSE);
    }
    NuTimeInitPS();
    NuTimeBarInit();
    NuRndrInitDefaults();
    NuRndrInitBuffers();
    NuLightInit();
    NuTrigInit();
    NuVpInit();
    NuDisplayListInit(ptr, *end);
    NuMtlInit();
    NuTexInit();
    NuRndrInitEx(0x200000, ptr, *end);
    NuLightMatInit();
    NuInitUnknown5587b0();
    NuInitFoldedEmpty(ptr, *end);
    NuInitBloom(ptr, *end);
    NuShaderManagerInit(ptr, *end);
    NuQFntInit(ptr, *end);
    NuAnimInit(0x80, ptr, *end);
    if (sound_enabled) {
        NuSoundInitV(ptr, *end, streamchannels, 1, sfxfileinfo, 2, sfxfilemax, 3, reverbtype, 4, reverbvol, 0);
    }
    if (sfxfileinfo != NULL && soundtable != NULL && soundtablesize != 0) {
        NuSoundSetRequestTable(soundtable, soundtablesize);
    }
    NuSoundUpdate();
    NuRndrSetCoordMode(0);
    NuQFntSetCoordinateSystem(1); /* NUQFNT_CSMODE_PS2 */
    if (pad0 != NULL) {
        *pad0 = NuPadOpen(0, 0);
    }
    if (pad1 != NULL) {
        *pad1 = NuPadOpen(1, 0);
    }
    NuMtlVariantsInit(0x200, ptr, end);
    return 1;
}
