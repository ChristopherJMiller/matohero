/* bh_replay.h: the replay harness's seams in the game (docs/replay.md). The harness itself is in this folder
 * (replay.c, the platform half; state.cpp, the half that reads the game's state); both port builds compile it
 * with BH_REPLAY=1 (the CMake option BH_REPLAY, on by default, whatever BH_PLUGINS is). The matching build
 * (tools/build.py) compiles the files that hold seams too: there BH_REPLAY is undefined, every seam is an empty
 * statement (or, for BH_REPLAY_LIVE, the statement itself) and the preprocessor removes it before cl sees anything,
 * so the matching build's code doesn't change. Fixed arity: MSVC 7.1 has no __VA_ARGS__.
 *
 * Without BH_REPLAY_RECORD or BH_REPLAY_PLAY in the environment, bh_replay_mode is 0 and each seam is a load and
 * an untaken branch. */
#ifndef BH_REPLAY_H
#define BH_REPLAY_H

#if BH_REPLAY
#ifdef __cplusplus
extern "C" {
#endif

/* 0: off; 1: recording (BH_REPLAY_RECORD); 2: replaying (BH_REPLAY_PLAY). Set once, before main. */
extern int bh_replay_mode;
extern const char bh_replay_null_file[];

void bh_replay_keyboard(char *keys);          /* the 256-byte DirectInput keyboard state, just read */
void bh_replay_mouse(unsigned char *state);   /* the 16-byte DIMOUSESTATE, just read */
void bh_replay_frame_time(float *seconds);    /* NuFrameEnd's measured frame time */
void bh_replay_frame_end(void);               /* the end of NuFrameEnd: the state line */
unsigned int bh_replay_ticks(void);           /* GetTickCount's stand-in: the frames so far at the fixed step, in ms */
void bh_replay_mappings(void *file);          /* the user folder's Mappings.dat as the game opened it (a FILE *), or 0 */
const char *bh_replay_write_path(const char *path); /* a file of settings the game writes: the null device */
void bh_replay_nuconfig(void);                /* nuconfig.txt as PCLoadNuConfig read it: settings that change play */

/* Pads (pads.cpp; replay3). 0: no pads (a recording without them: none are enumerated, XInput finds none);
 * 1: recording what the game reads of them; 2: replaying that. Set once, before main. */
extern int bh_replay_pads;
unsigned int bh_replay_xinput_state(int port, unsigned int result, void *state);
unsigned int bh_replay_xinput_caps(int port, unsigned int result, void *caps);
int bh_replay_is_xinput(int live);
int bh_replay_create_device(int hr, void **device); /* an HRESULT: 32 bits */
void bh_replay_enum_devices(void *dinput);
int bh_replay_device_change(void);

/* A diagnostic line of the harness's in the game's files (nusound.cpp): stderr and BH_LOG_FILE (port/diag/bh_diag.h,
 * diag.c; winlog1). */
void bh_diag_printf(const char *format, ...);

#ifdef __cplusplus
}
#endif

/* A device's Poll result: success while recording or replaying, so both take the same path (the state read
 * comes next, and the recording says what it held). */
#define BH_REPLAY_POLL_OK(result) do { if (bh_replay_mode) (result) = 0; } while (0)
/* After the keyboard's and the mouse's GetDeviceState: record what was read, or put the recording's in. */
#define BH_REPLAY_KEYBOARD(keys) do { if (bh_replay_mode) bh_replay_keyboard((char *)(keys)); } while (0)
#define BH_REPLAY_MOUSE(state) do { if (bh_replay_mode) bh_replay_mouse((unsigned char *)(state)); } while (0)
/* A statement only outside the harness (saveloadASSave's slot folder). */
#define BH_REPLAY_LIVE(stmt) do { if (!bh_replay_mode) { stmt; } } while (0)
/* Pads (docs/replay.md, "Pads"): what the game reads of them is recorded where it reads it, and a replay feeds it
 * back without asking the machine, so a pad on the machine can't add live input and the replaying machine needs
 * none. The joystick enumeration (NuKeyboardOwner::Setup, RescanDevices): recording, the harness's callback around
 * InputEnumDevices notes each device and what InputEnumDevices read of it; replaying, the harness calls
 * InputEnumDevices with the recorded devices. Without pads (bh_replay_pads 0, the version 1 recordings) there are
 * none: no enumeration, and XInput answers ERROR_DEVICE_NOT_CONNECTED. */
#define BH_REPLAY_ENUM_DEVICES(stmt, dinput) \
    do { if (!bh_replay_mode) { stmt; } else if (bh_replay_pads) { bh_replay_enum_devices((void *)(dinput)); } } while (0)
/* XInputGetState and XInputGetCapabilities: STMT is the call, which sets RESULT (and STATE or CAPS). */
#define BH_REPLAY_XINPUT_STATE(stmt, port, result, state) \
    do { \
        if (bh_replay_pads != 2) { stmt; } \
        if (bh_replay_mode) (result) = bh_replay_xinput_state((port), (unsigned int)(result), (void *)(state)); \
    } while (0)
#define BH_REPLAY_XINPUT_CAPS(stmt, port, result, caps) \
    do { \
        if (bh_replay_pads != 2) { stmt; } \
        if (bh_replay_mode) (result) = bh_replay_xinput_caps((port), (unsigned int)(result), (void *)(caps)); \
    } while (0)
/* InputEnumDevices: IsXInputDevice's answer (WMI), and the DirectInput joystick: CreateDevice gives the harness's
 * device, which records (around the real one) or replays its calls (Poll, Acquire, GetDeviceState, GetCapabilities). */
#define BH_REPLAY_IS_XINPUT(expr) \
    (bh_replay_pads == 2 ? bh_replay_is_xinput(0) : bh_replay_pads == 1 ? bh_replay_is_xinput((expr) ? 1 : 0) : (expr))
#define BH_REPLAY_CREATE_DEVICE(stmt, hr, device) \
    do { \
        if (bh_replay_pads != 2) { stmt; } \
        if (bh_replay_pads) (hr) = bh_replay_create_device((int)(hr), (void **)&(device)); \
    } while (0)
/* WM_DEVICECHANGE's rescan (WindowProc; port/shim/game.cpp on Linux): recorded as an R line; a replay drops the
 * live one and schedules the recording's at the same frame. */
#define BH_REPLAY_DEVICE_CHANGE(stmt) do { if (!bh_replay_pads || bh_replay_device_change()) { stmt; } } while (0)
/* NuFrameEnd: the fixed step in place of the measured time, and the frame's state line at its end. */
#define BH_REPLAY_FRAME_TIME(seconds) do { if (bh_replay_mode) bh_replay_frame_time(&(seconds)); } while (0)
#define BH_REPLAY_FRAME_END() do { if (bh_replay_mode) bh_replay_frame_end(); } while (0)
/* NuFmvPlayV: no movies (their callbacks run at the movie's pace, not per frame). */
#define BH_REPLAY_MOVIE(fname) do { if (bh_replay_mode) (fname) = 0; } while (0)
/* NuFrameEndBgLoadPS: with multithreaded 0 from the start, the frames before StartGame's bgProcInit (the intro's)
 * have no request list yet. The original reads bg_list->head there (a null read: its NOBGLOAD switch crashes at
 * the intro the same way); the harness's frames skip the list until it exists. */
#define BH_REPLAY_BG_READY(list) do { if (bh_replay_mode && (list) == 0) return; } while (0)
/* saveloadASSave: the slot's files go to the null device (NUL, /dev/null). */
#define BH_REPLAY_SAVE_PATH(path) do { if (bh_replay_mode) (path) = (char *)bh_replay_null_file; } while (0)
/* saveloadASLoad/ASSave/ASCallEachFrame: GetTickCount (the status goes back to idle a second after a load or save)
 * becomes the frames so far at the fixed step, so that second is always the same number of frames. */
#define BH_REPLAY_TICKS(expr) (bh_replay_mode ? bh_replay_ticks() : (expr))
/* PC_INPUT_RUNTIME::ReadConfiguration: the user folder's Mappings.dat (custom controller bindings), just opened (or
 * NULL: none). Recording notes it in the header (a warning if there is one); replaying warns when this machine's
 * differs from the recording's note (replay4). Reads it and puts the position back; changes nothing the game reads. */
#define BH_REPLAY_MAPPINGS(file) do { if (bh_replay_mode) bh_replay_mappings((void *)(file)); } while (0)
/* PC_INPUT_RUNTIME::WriteConfiguration, WriteConfigDat and WriteConfigText: the controller bindings' files
 * (Mappings.dat, and each configuration's .dat and .txt where those are on) go to the null device (NUL, /dev/null)
 * while recording or replaying, as the saves do (replay5): a session that presses Accept on the controls screen
 * writes nothing into the user folder. An expression, the path to open; the reads (ReadConfiguration) stay. Also
 * nuconfig.txt's path in NuConfigWrite (replay6), with BH_REPLAY_WRITE_FLAGS. */
#define BH_REPLAY_WRITE_PATH(path) (bh_replay_mode ? bh_replay_write_path(path) : (const char *)(path))
/* NuConfigWrite (nuconfig.c): nuconfig.txt goes to the null device too (replay6: the settings screens' and the
 * controls screen's Accept write it through TheProfile.WriteNuConfig). Its path is a name in the user folder
 * (PCBuildUserFilePath's flags 1 put the folder before it); the null device's is a full one, so with
 * BH_REPLAY_WRITE_PATH the flags become 0. */
#define BH_REPLAY_WRITE_FLAGS(flags) (bh_replay_mode ? 0 : (flags))
/* PCLoadNuConfig, once nuconfig.txt is read (the user folder's, else the game folder's): recording notes the settings
 * that change play in the header (the mouse's sensitivity and Invert Y, widescreen); replaying warns
 * when this machine's differ from the note (replay6). Reads the config table only. */
#define BH_REPLAY_NUCONFIG() do { if (bh_replay_mode) bh_replay_nuconfig(); } while (0)
#else
#define BH_REPLAY_POLL_OK(result) ((void)0)
#define BH_REPLAY_KEYBOARD(keys) ((void)0)
#define BH_REPLAY_MOUSE(state) ((void)0)
#define BH_REPLAY_LIVE(stmt) stmt
#define BH_REPLAY_ENUM_DEVICES(stmt, dinput) stmt
#define BH_REPLAY_XINPUT_STATE(stmt, port, result, state) stmt
#define BH_REPLAY_XINPUT_CAPS(stmt, port, result, caps) stmt
#define BH_REPLAY_IS_XINPUT(expr) (expr)
#define BH_REPLAY_CREATE_DEVICE(stmt, hr, device) stmt
#define BH_REPLAY_DEVICE_CHANGE(stmt) stmt
#define BH_REPLAY_FRAME_TIME(seconds) ((void)0)
#define BH_REPLAY_FRAME_END() ((void)0)
#define BH_REPLAY_MOVIE(fname) ((void)0)
#define BH_REPLAY_BG_READY(list) ((void)0)
#define BH_REPLAY_SAVE_PATH(path) ((void)0)
#define BH_REPLAY_TICKS(expr) (expr)
#define BH_REPLAY_MAPPINGS(file) ((void)0)
#define BH_REPLAY_WRITE_PATH(path) (path)
#define BH_REPLAY_WRITE_FLAGS(flags) (flags)
#define BH_REPLAY_NUCONFIG() ((void)0)
#endif

#endif
