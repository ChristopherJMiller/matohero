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

#ifdef __cplusplus
}
#endif

/* A device's Poll result: success while recording or replaying, so both take the same path (the state read
 * comes next, and the recording says what it held). */
#define BH_REPLAY_POLL_OK(result) do { if (bh_replay_mode) (result) = 0; } while (0)
/* After the keyboard's and the mouse's GetDeviceState: record what was read, or put the recording's in. */
#define BH_REPLAY_KEYBOARD(keys) do { if (bh_replay_mode) bh_replay_keyboard((char *)(keys)); } while (0)
#define BH_REPLAY_MOUSE(state) do { if (bh_replay_mode) bh_replay_mouse((unsigned char *)(state)); } while (0)
/* Pads aren't recorded: while recording or replaying there are none (no joystick enumeration, and
 * XInputGetCapabilities answers ERROR_DEVICE_NOT_CONNECTED), so a pad on the machine can't add live input. */
#define BH_REPLAY_LIVE(stmt) do { if (!bh_replay_mode) { stmt; } } while (0)
#define BH_REPLAY_NO_PAD(result) do { if (bh_replay_mode) (result) = 1167; } while (0)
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
#else
#define BH_REPLAY_POLL_OK(result) ((void)0)
#define BH_REPLAY_KEYBOARD(keys) ((void)0)
#define BH_REPLAY_MOUSE(state) ((void)0)
#define BH_REPLAY_LIVE(stmt) stmt
#define BH_REPLAY_NO_PAD(result) ((void)0)
#define BH_REPLAY_FRAME_TIME(seconds) ((void)0)
#define BH_REPLAY_FRAME_END() ((void)0)
#define BH_REPLAY_MOVIE(fname) ((void)0)
#define BH_REPLAY_BG_READY(list) ((void)0)
#define BH_REPLAY_SAVE_PATH(path) ((void)0)
#endif

#endif
