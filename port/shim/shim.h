/* The port layer's own declarations (port/shim, port/sdl): logging of stubbed calls and the path
 * translation. Not seen by the decompiled source. */
#ifndef BH_PORT_SHIM_H
#define BH_PORT_SHIM_H

#include <stddef.h>

/* Logs a call of a stub: "bh-stub: <function><text>" on stderr, the first BH_STUB_LOG_LIMIT
 * (environment, default 16) calls of each function; the counts of all go out at exit. */
#define BH_STUB(...) bh_stub_log(__func__, __VA_ARGS__)
/* Reads BH_STUB_LOG_LIMIT (calls of each function logged; default 16) and arranges the counts
 * summary at exit or abort. The first bh_stub_log calls it if the entry point hasn't. */
void bh_stub_log_init(void);
void bh_stub_log(const char *function, const char *format, ...) __attribute__((format(printf, 2, 3)));
/* A line of the port's own (not a stub call). */
void bh_port_log(const char *format, ...) __attribute__((format(printf, 1, 2)));
/* The wait for DXVK's background shader compiles at the end of a level's load (dxvk.c; main.cpp's LoadLevelFn
 * declares it too). */
void bh_dxvk_wait_compiles(void);

/* A Windows path (`\\` or `/`, any case) as a Linux one, in out (size bytes). Relative paths are
 * resolved against the current directory, where everything the game writes goes; for reading,
 * a file that isn't there is looked up in BH_GAME_DIR, the game's own folder, which is never
 * written to. Returns out, or NULL when the path is refused (a write into BH_GAME_DIR). */
char *bh_path_native(const char *path, int for_write, char *out, size_t size);
/* The folder SHGetFolderPathA(CSIDL_LOCAL_APPDATA) gives (system.c): BH_USER_DIR, $XDG_DATA_HOME or
 * ~/.local/share. */
void bh_user_folder(char *path, size_t size);

/* Win32 handles (sync.c, file.c, kernel32.c): each object starts with its kind. */
struct bh_handle {
    unsigned kind;
};
#define BH_MUTEX_MAGIC 0x4d555458u
#define BH_PSEUDO_PROCESS ((void *)(long)-1)
#define BH_PSEUDO_THREAD ((void *)(long)-2)
/* GetLastError's value, per thread. */
extern __thread unsigned int bh_last_error; /* a DWORD */
/* CloseHandle of an event or a thread (sync.c); 0 if it is neither. */
int bh_close_sync(void *handle);

/* Win32 error codes the shims set beyond windows.h's. */
#define ERROR_NOT_ENOUGH_MEMORY 8L
#define ERROR_NEGATIVE_SEEK 131L

/* dinput.c: SDL's keyboard and mouse events (port/sdl/events.c) for the DirectInput devices. */
void bh_dinput_key(int scancode, int down);
void bh_dinput_mouse_motion(float dx, float dy);
void bh_dinput_mouse_wheel(float dy);
void bh_dinput_mouse_button(int button, int down);
/* The game's window takes the mouse for itself (SDL's relative mode) or gives it back (port/sdl/window.c). */
void bh_sdl_mouse_exclusive(int on);

/* port/sdl/pads.c: SDL's joysticks and gamepads as the game's pads (XInput users 0-3, DirectInput joysticks). */
typedef struct {
    unsigned id;                    /* SDL's joystick instance */
    int xinput_user;                /* 0-3, or -1 for a DirectInput joystick */
    unsigned short vendor, product; /* as DirectInput and WMI report them */
    const char *name;
    int axes, buttons, hats;
} bh_pad_info;
/* XINPUT_GAMEPAD. */
typedef struct {
    unsigned short buttons;
    unsigned char left_trigger, right_trigger;
    short thumb_lx, thumb_ly, thumb_rx, thumb_ry;
} bh_xinput_gamepad;
/* SDL's joysticks now (opens new ones, closes those gone). */
void bh_pads_sync(void);
/* The index-th pad in DirectInput's order (the XInput pads first); 0 past the last. */
int bh_pads_get(int index, bh_pad_info *info);
/* An XInput user's state; 0 if no pad is there. */
int bh_pads_xinput_state(int user, bh_xinput_gamepad *gamepad);
/* wmi.c: CoCreateInstance of WMI's locator (1, *object set); 0 for any other class. */
struct _GUID;
int bh_wmi_create(const struct _GUID *clsid, void **object);
/* A DirectInput joystick's state (SDL's ranges and hat bits); 0 if it is gone. */
int bh_pads_joystick_state(unsigned id, int axes[8], unsigned char buttons[128], unsigned char hats[4]);

#endif
