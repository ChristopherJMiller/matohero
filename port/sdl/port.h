/* The port files' view of the game (docs/linux.md 3.1): the globals and functions of pcapi.cpp and
 * the engine that the entry point, the window and the event pump stand in for or call. All have C
 * names (namespace-scope variables aren't mangled, and the functions are extern "C"); the C++ objects
 * are reached through port/shim/game.cpp. */
#ifndef BH_PORT_SDL_PORT_H
#define BH_PORT_SDL_PORT_H

#include <windows.h>

/* pcapi.cpp */
extern HWND pc_hwnd;
extern HWND PcInstanceWindow;
extern HINSTANCE pc_hinstance;
extern int pc_show_command;
extern char *PcWindowTitle;
extern int PcWindowWidth;
extern int PcWindowHeight;
extern int PcWindowQuit;
extern int pc_cursor_mode;
extern int PcArgc;
extern char *PcArgv[]; /* pcapi.cpp: 100 entries in the port builds */
void ParsePlatformArguments(char *command_line);
_Bool PcCheckGamePermissions(_Bool report);
void PcShutdown(void);
/* pcapi_stubs.c: whether the game has the focus (it pauses in NuFrameEnd without it). */
extern int pc_app_active;
/* d3dCalls.cpp */
int PCDeviceIsAbsent(void);
int d3dShowCursor(BOOL show);
/* cpuid.cpp, nulang.c */
void CpuDetectFeatures(void);
void NuLanguageSet(int language);
/* biomain.cpp's main, under -Wl,--wrap=main. */
int __real_main(int argc, char **argv);

/* port/shim/game.cpp */
int bh_game_requested_windowed(void);
void bh_game_set_requested_windowed(int windowed);
void bh_game_schedule_input_rescan(void);

/* Whether an environment variable is set to something other than "" or "0". */
int bh_env_flag(const char *name);
/* The exclusive mouse followed by its position where SDL has no relative mode (window.c), for the event
 * pump: with read 0 only whether it is on; with read 1 the motion since the last call, to DirectInput. */
int bh_sdl_mouse_poll(int read);
/* pads.c: a joystick or gamepad event (arrival, removal), and the test commands of BH_PAD_FIFO, once a frame. */
union SDL_Event;
void bh_pads_event(const union SDL_Event *e);
void bh_pads_test_poll(void);

#endif
