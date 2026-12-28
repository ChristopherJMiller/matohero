/* replay.c: the deterministic replay harness, platform half (docs/replay.md). Both port builds (the clang-cl exe
 * against MSVC 7.1's CRT, and the Linux build against glibc) compile it; it uses only the C library.
 *
 *   BH_REPLAY_RECORD=FILE   record a session: the keyboard, the mouse and the pads as the game reads them, one state
 *                           line a frame
 *   BH_REPLAY_PLAY=FILE     replay one: the recording's input in place of the devices, each frame's state line
 *                           compared with the recording's; the game exits at the recording's end
 *   BH_REPLAY_LOG=FILE      both: every frame's state line (and the replay's findings) to FILE too
 *   BH_REPLAY_STEP=HZ       recording: the fixed step, 1/HZ seconds a frame (default 30)
 *   BH_REPLAY_SEED=N        recording: a seed for the game's generators at start (default 0: the game's own)
 *   BH_REPLAY_END=N         recording: end (and exit) after frame N
 *   BH_REPLAY_PADS=0        recording: no pads (as the version 1 recordings: none enumerated, none read)
 *   BH_REPLAY_AFTER=N       replay: frames to go on after the first difference before exiting (default 30; -1 all)
 *   BH_REPLAY_GUI=1         both: the log also names the active GUI windows (and their states) when they change
 *   BH_REPLAY_DEBUG=A-B     both: the log also has a "# dbg N:" line for frames A to B (1: every frame): the
 *                           camera, the targets and the ability target (state.cpp, bh_replay_debug)
 *
 * In both modes: a fixed step in place of the measured frame time (NuFrameEnd), the foreground load
 * (multithreaded = 0, LoadingScreenLoop_NoBgLoad), no movies, the pads from the recording (pads.cpp), the window
 * treated as active, the save status's clock from the frame count, and saves to the null device. The recording is
 * text: a header (the build, the step, the seed, the settings), then per frame the input lines the game read (K
 * keyboard, M mouse; the pads: E enumerated devices, C and X XInput's capabilities and state, J a DirectInput
 * joystick's calls, R a device change) and the frame's F line (the state, state.cpp). Version 1 recordings (no
 * pads) replay as they were made: without pads. Since replay4 the header also notes the user folder's Mappings.dat
 * ("mappings none" or its size and hash; bh_replay_mappings), and a replay warns on another one; since replay6 the
 * nuconfig.txt settings that change play ("nuconfig NU_PCMOUSESENSE=5 ..."; bh_replay_nuconfig), the same way. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../diag/bh_diag.h"
#include "bh_replay.h"

#if defined(_WIN32)
#define BH_REPLAY_BUILD "clang-cl i686-pc-windows-msvc"
/* MSVC 7.1's CRT has no C99 snprintf; _snprintf doesn't terminate a cut string (every buffer here is
 * terminated by hand after it). */
#define snprintf bh_snprintf
#include <stdarg.h>
static int bh_snprintf(char *buf, size_t cap, const char *fmt, ...) {
    va_list args;
    int n;

    va_start(args, fmt);
    n = _vsnprintf(buf, cap, fmt, args);
    va_end(args);
    buf[cap - 1] = '\0';
    return n < 0 ? (int)cap - 1 : n;
}
const char bh_replay_null_file[] = "NUL";
#else
#include <unistd.h>
#if defined(__x86_64__)
#define BH_REPLAY_BUILD "clang x86_64-linux-gnu"
#else
#define BH_REPLAY_BUILD "clang i686-linux-gnu"
#endif
const char bh_replay_null_file[] = "/dev/null";
#endif

/* 2 (replay3): the pads. Version 1 recordings (replay1, replay2) have none and still replay. */
#define VERSION 2
#define LINE_MAX_LEN 4096

/* The game's globals the harness sets (C linkage: bgproc_pc.c, pcapi_stubs.c), and the config table it reads
 * (src/stubs: nuconfig.txt's settings, PCLoadNuConfig). */
extern int multithreaded;
extern int pc_app_active;
extern int pc_config_table[24];

/* state.cpp */
void bh_replay_state(char *out, int cap);
void bh_replay_gui_names(char *out, int cap);
void bh_replay_seed_generators(unsigned int seed);
void bh_replay_debug(char *out, int cap);
/* pads.cpp */
void bh_replay_pads_frame(void);

int bh_replay_mode;
int bh_replay_pads;

static FILE *rec;        /* the recording: written (1) or read (2) */
static FILE *logf_;      /* BH_REPLAY_LOG */
static int gui_names;    /* BH_REPLAY_GUI=1: the log also names the GUI windows when they change */
static char last_gui[LINE_MAX_LEN];
static unsigned int debug_from, debug_to; /* BH_REPLAY_DEBUG's frames (0, 0: none) */
static unsigned int frame;
static unsigned int step_hz = 30;
static float step;
static unsigned int seed;
static unsigned int end_frame;
static int after = 30;
static int version;      /* the recording's (replay), VERSION (recording) */
static int start_pending; /* recording: the header is open, "start" not written yet (begin) */
/* The user folder's Mappings.dat (replay4): recording, written in the header ("mappings none", "mappings N bytes
 * fnv1a H"); replaying, the recording's note ("" when it has none: made before replay4). */
static char mappings_note[128];
static int mappings_done;
/* nuconfig.txt's settings that change play (replay6): recording, written in the header ("nuconfig NAME=V ...");
 * replaying, the recording's note ("" when it has none: made before replay6). */
static char nuconfig_note[256];
static int nuconfig_done;

/* Replay: one line of lookahead, the last mouse state (kept when the recording has none), the findings. */
static char pending[LINE_MAX_LEN];
static int have_pending;
static int at_eof;
static unsigned char last_mouse[16];
static unsigned int diffs, first_diff, desyncs, first_desync;
static int left_after = -1;

static void say(const char *fmt, const char *a, unsigned int n) {
    char msg[LINE_MAX_LEN];

    snprintf(msg, sizeof(msg), fmt, a, n);
    bh_diag_printf("replay: %s\n", msg);
    if (logf_ != NULL) {
        fprintf(logf_, "# %s\n", msg);
        fflush(logf_);
    }
}

/* Recording: the header ends ("start") just before the first line of the session itself, so that what the game reads
 * before it (the user folder's Mappings.dat, at the input's setup) can still go in it. */
static void begin(void) {
    if (start_pending) {
        start_pending = 0;
        fprintf(rec, "start\n");
    }
}

static void finish(int code) {
    if (rec != NULL) {
        if (bh_replay_mode == 1) {
            begin();
            fprintf(rec, "end %u\n", frame);
        }
        fclose(rec);
        rec = NULL;
    }
    if (logf_ != NULL) {
        fclose(logf_);
        logf_ = NULL;
    }
    _exit(code);
}

static void replay_result(const char *why) {
    char msg[LINE_MAX_LEN];

    snprintf(msg, sizeof(msg), "RESULT %s frames=%u diffs=%u first_diff=%u desyncs=%u first_desync=%u", why, frame,
             diffs, first_diff, desyncs, first_desync);
    say("%s", msg, 0);
    finish(diffs != 0 || desyncs != 0 ? 3 : 0);
}

/* Replay: the next line of the recording (comments skipped), or NULL at its end. */
static const char *peek_line(void) {
    size_t n;

    while (!have_pending && !at_eof) {
        if (fgets(pending, sizeof(pending), rec) == NULL) {
            at_eof = 1;
            break;
        }
        n = strlen(pending);
        if (n == 0 || pending[n - 1] != '\n') {
            at_eof = 1; /* a line cut off when the recording session was killed */
            break;
        }
        pending[--n] = '\0';
        if (n > 0 && pending[n - 1] == '\r') {
            pending[--n] = '\0'; /* CRLF: written in text mode on Windows (the first recordings) */
        }
        if (pending[0] == '#' || pending[0] == '\0') {
            continue;
        }
        if (strncmp(pending, "end", 3) == 0) {
            at_eof = 1;
            break;
        }
        have_pending = 1;
    }
    return have_pending ? pending : NULL;
}

/* Replay: the game quits by itself (Quit to Windows in the recording, replay3). If that was the recording's last
 * frame, the recording ends there, as when the next frame finds nothing more; before it, there is no result. */
static void replay_at_exit(void) {
    if (rec == NULL || bh_replay_mode != 2) {
        return;
    }
    if (peek_line() == NULL) {
        replay_result("end-of-recording");
    }
    say("the game exited at frame %s%u, before the recording's end", "", frame);
}

static void desync(const char *what) {
    desyncs++;
    if (desyncs == 1) {
        first_desync = frame + 1;
        say("first input desync: %s at frame %u", what, frame + 1);
    }
}

/* Replay: a desync on reading WHAT (the keyboard, the mouse, a pad), with the line the recording has instead. */
void bh_replay_desync(const char *what, const char *line) {
    char msg[LINE_MAX_LEN];

    snprintf(msg, sizeof(msg), "the game read %s, the recording has \"%.200s\"", what, line != NULL ? line : "");
    desync(msg);
}

/* Replay: the next line of the recording (comments skipped), NULL at its end; bh_replay_drop takes it. */
const char *bh_replay_peek(void) {
    return peek_line();
}

void bh_replay_drop(void) {
    have_pending = 0;
}

/* Replay: the next input line of kind c ('K', 'M', and pads.cpp's) for this frame, or NULL (a desync) if the
 * recording has another kind next. At the recording's end, the replay's result. */
const char *bh_replay_take(char c, const char *what) {
    const char *l = peek_line();

    if (l == NULL) {
        replay_result("end-of-recording");
        return NULL;
    }
    if (l[0] != c || (l[1] != ' ' && l[1] != '\0')) {
        bh_replay_desync(what, l);
        return NULL;
    }
    have_pending = 0;
    return l;
}

/* Recording: an input line (pads.cpp's). */
void bh_replay_put(const char *line) {
    if (bh_replay_mode == 1 && rec != NULL) {
        begin();
        fprintf(rec, "%s\n", line);
    }
}

void bh_replay_keyboard(char *keys) {
    char line[LINE_MAX_LEN];
    const char *l;
    unsigned int k, v;
    int i, n, pos;

    pc_app_active = 1;
    if (bh_replay_mode == 1) {
        begin();
        pos = snprintf(line, sizeof(line), "K");
        for (i = 0; i < 256; i++) {
            if (keys[i] != 0) {
                pos += snprintf(line + pos, sizeof(line) - pos, " %02x=%02x", i, (unsigned char)keys[i]);
            }
        }
        fprintf(rec, "%s\n", line);
        return;
    }
    memset(keys, 0, 256);
    l = bh_replay_take('K', "the keyboard");
    if (l == NULL) {
        return;
    }
    l++;
    while (sscanf(l, " %x=%x%n", &k, &v, &n) == 2) {
        if (k < 256) {
            keys[k] = (char)v;
        }
        l += n;
    }
}

void bh_replay_mouse(unsigned char *state) {
    const char *l;
    int x, y, z;
    unsigned int b;

    pc_app_active = 1;
    if (bh_replay_mode == 1) {
        begin();
        memcpy(&x, state, 4);
        memcpy(&y, state + 4, 4);
        memcpy(&z, state + 8, 4);
        fprintf(rec, "M %d %d %d %02x%02x%02x%02x\n", x, y, z, state[12], state[13], state[14], state[15]);
        return;
    }
    l = bh_replay_take('M', "the mouse");
    if (l == NULL || sscanf(l + 1, " %d %d %d %x", &x, &y, &z, &b) != 4) {
        memcpy(state, last_mouse, 16);
        return;
    }
    memcpy(state, &x, 4);
    memcpy(state + 4, &y, 4);
    memcpy(state + 8, &z, 4);
    state[12] = (unsigned char)(b >> 24);
    state[13] = (unsigned char)(b >> 16);
    state[14] = (unsigned char)(b >> 8);
    state[15] = (unsigned char)b;
    memcpy(last_mouse, state, 16);
}

void bh_replay_frame_time(float *seconds) {
    *seconds = step;
    pc_app_active = 1;
    if (bh_replay_pads == 2) {
        bh_replay_pads_frame(); /* the recording's device changes, where PCProcessMessages had them */
    }
}

/* The save status's clock (saveload.c): the frames so far, at the fixed step, in milliseconds. */
unsigned int bh_replay_ticks(void) {
    return frame * 1000u / step_hz; /* 32 bits: 39 hours at 30 Hz */
}

/* What a Mappings.dat is: "none", or its size and FNV-1a hash. Reads FILE to its end and puts it back at the start
 * (the game seeks it itself next). */
static void mappings_describe(FILE *f, char *out, size_t cap) {
    unsigned int h = 2166136261u;
    unsigned long size = 0;
    int c;

    if (f == NULL) {
        snprintf(out, cap, "none");
        return;
    }
    fseek(f, 0, SEEK_SET);
    while ((c = getc(f)) != EOF) {
        h = (h ^ (unsigned char)c) * 16777619u;
        size++;
    }
    clearerr(f);
    fseek(f, 0, SEEK_SET);
    snprintf(out, cap, "%lu bytes fnv1a %08x", size, h);
}

/* PC_INPUT_RUNTIME::ReadConfiguration has opened the user folder's Mappings.dat (FILE, NULL if there is none): the
 * bindings the keys and the pads go through (docs/replay.md, "Pads"). A recording notes it in its header and warns
 * when there is one; a replay warns when this machine's isn't the recording's. Neither refuses. */
void bh_replay_mappings(void *file) {
    char here[128];
    char msg[LINE_MAX_LEN];

    if (mappings_done) {
        return; /* read once, at the input's setup */
    }
    mappings_done = 1;
    mappings_describe((FILE *)file, here, sizeof(here));
    if (bh_replay_mode == 1) {
        if (start_pending) {
            fprintf(rec, "mappings %s\n", here);
        } else {
            fprintf(rec, "# mappings %s (read after the session began)\n", here); /* not the header's: a comment */
        }
        if (file != NULL) {
            snprintf(msg, sizeof(msg), "warning: recording with a Mappings.dat in the user folder (%s): custom "
                     "controller bindings; a replay needs the same file (the recording's header notes it)", here);
            say("%s", msg, 0);
        }
        return;
    }
    if (mappings_note[0] != '\0' && strcmp(mappings_note, here) == 0) {
        return;
    }
    if (mappings_note[0] == '\0' || strcmp(mappings_note, "none") == 0) {
        if (file == NULL) {
            return; /* none here, and none recorded (or a recording from before the note: made without one) */
        }
        snprintf(msg, sizeof(msg), "warning: this machine's user folder has a Mappings.dat (%s) and the recording %s: "
                 "its bindings may change what the recorded keys and pads do", here,
                 mappings_note[0] == '\0' ? "has no note of one (made before replay4)" : "was made without one");
    } else if (file == NULL) {
        snprintf(msg, sizeof(msg), "warning: the recording was made with a Mappings.dat (%s) and this machine's user "
                 "folder has none: the recorded keys and pads may do other things here", mappings_note);
    } else {
        snprintf(msg, sizeof(msg), "warning: this machine's Mappings.dat (%s) is not the recording's (%s): its bindings "
                 "may change what the recorded keys and pads do", here, mappings_note);
    }
    say("%s", msg, 0);
}

/* PC_INPUT_RUNTIME::WriteConfiguration and its per-configuration files (replay5), and NuConfigWrite (replay6): the
 * controller bindings and the settings the game writes (the controls screen's Accept, the options screens) go to the
 * null device while recording or replaying, as the saves do, so the user folder's Mappings.dat and nuconfig.txt (or
 * the Wine prefix's) stay as they were; the game's reads of them are left alone (bh_replay_mappings,
 * bh_replay_nuconfig). Says so on stderr and in the replay log. */
const char *bh_replay_write_path(const char *path) {
    say("the game's write of %s goes to the null device (the user folder's file is left as it is)", path, 0);
    return bh_replay_null_file;
}

/* The settings of nuconfig.txt that change play, by their place in the config table (the names are the file's,
 * NuConfigSettingNames). Each is read by the game's logic, not only by the renderer, the sound or the menus:
 *   NU_PCMOUSESENSE   the mouse's turn speed: Preferences.Field20 at boot (biomain.cpp, Profile's reset), which scales
 *                     GamePad->MouseX/Y (gamesys.cpp)
 *   NU_PCMOUSEINVERT  Invert Y: the options' slider starts at it, and its change (GUI_ChangeInvertY, the controls
 *                     screen's Accept) sets Preferences.Field1c, the look's sign (player.cpp)
 *   NU_PCWIDESCREEN   Preferences.WideScreenMode at boot: the camera's aspect and FOV (Camera::WidescreenCode), the
 *                     targets' screen x (target.cpp), the HUD's letterbox window (player.cpp)
 * Left out (docs/replay.md, "nuconfig.txt"): NU_PCTEXQUALITY (which weapon models a level loads: hub1 replayed
 * IDENTICAL with it changed, so the maintainer dropped it from the note, 2026-12-25), the window, the renderer's effects and quality, the volumes (no frame
 * depends on them), NU_PCVIBRATION and NU_PCMUSICONOFF (read by nothing), NU_PCMOUSEMODE and the bindings (only the
 * engine's own controls menu reads them; the pads go through PC_INPUT_RUNTIME, Mappings.dat). */
static const struct {
    int index;
    const char *name;
} nuconfig_settings[] = {
    {9, "NU_PCMOUSESENSE"},
    {8, "NU_PCMOUSEINVERT"},
    {0x15, "NU_PCWIDESCREEN"},
};
#define NUCONFIG_COUNT (sizeof(nuconfig_settings) / sizeof(nuconfig_settings[0]))

/* This machine's values: "NAME=V NAME=V ...", -1 where neither nuconfig.txt (the user folder's, the game folder's)
 * has the line. */
static void nuconfig_describe(char *out, size_t cap) {
    size_t i, pos = 0;

    out[0] = '\0';
    for (i = 0; i < NUCONFIG_COUNT && pos < cap; i++) {
        pos += (size_t)snprintf(out + pos, cap - pos, "%s%s=%d", i ? " " : "", nuconfig_settings[i].name,
                                pc_config_table[nuconfig_settings[i].index]);
    }
}

/* The recording's value of setting NAME (the note's "NAME=V"); 0 if the note has none. */
static int nuconfig_noted(const char *name, int *value) {
    size_t n = strlen(name);
    const char *p = nuconfig_note;

    while ((p = strstr(p, name)) != NULL) {
        if ((p == nuconfig_note || p[-1] == ' ') && p[n] == '=') {
            return sscanf(p + n + 1, "%d", value) == 1;
        }
        p += n;
    }
    return 0;
}

/* PCLoadNuConfig has read nuconfig.txt into the config table. A recording notes the settings that change play in its
 * header; a replay warns when this machine's differ from the note (each setting the note has), and says once that a
 * recording from before replay6 has no note. Neither refuses: the replay goes on, and its first difference shows
 * what the settings changed. Reads the table only. */
void bh_replay_nuconfig(void) {
    char here[256];
    char diff[LINE_MAX_LEN];
    char msg[LINE_MAX_LEN];
    size_t i, pos = 0;
    int v, mine;

    if (nuconfig_done) {
        return; /* read once, at the start */
    }
    nuconfig_done = 1;
    nuconfig_describe(here, sizeof(here));
    if (bh_replay_mode == 1) {
        if (start_pending) {
            fprintf(rec, "nuconfig %s\n", here);
        } else {
            fprintf(rec, "# nuconfig %s (read after the session began)\n", here); /* not the header's: a comment */
        }
        return;
    }
    if (nuconfig_note[0] == '\0') {
        say("the recording has no note of nuconfig.txt's settings (made before replay6): not compared; this "
            "machine's: %s", here, 0);
        return;
    }
    diff[0] = '\0';
    for (i = 0; i < NUCONFIG_COUNT && pos < sizeof(diff); i++) {
        mine = pc_config_table[nuconfig_settings[i].index];
        if (nuconfig_noted(nuconfig_settings[i].name, &v) && v != mine) {
            pos += (size_t)snprintf(diff + pos, sizeof(diff) - pos, "%s%s %d (recorded %d)", pos ? ", " : "",
                                    nuconfig_settings[i].name, mine, v);
        }
    }
    if (diff[0] == '\0') {
        return;
    }
    snprintf(msg, sizeof(msg), "warning: this machine's nuconfig.txt is not the recording's in settings that change "
             "play: %s; the replay may differ from the recording (docs/replay.md, \"nuconfig.txt\")", diff);
    say("%s", msg, 0);
}

void bh_replay_frame_end(void) {
    char state[LINE_MAX_LEN];
    char line[LINE_MAX_LEN];
    const char *l;

    frame++;
    bh_replay_state(state, sizeof(state));
    snprintf(line, sizeof(line), "F %u %s", frame, state);
    if (logf_ != NULL) {
        if (gui_names) {
            bh_replay_gui_names(state, sizeof(state));
            if (strcmp(state, last_gui) != 0) {
                fprintf(logf_, "# gui %u: %s\n", frame, state);
                strcpy(last_gui, state);
            }
        }
        if (debug_to != 0 && frame >= debug_from && frame <= debug_to) {
            bh_replay_debug(state, sizeof(state));
            fprintf(logf_, "# dbg %u: %s\n", frame, state);
        }
        fprintf(logf_, "%s\n", line);
        fflush(logf_);
    }
    if (bh_replay_mode == 1) {
        begin();
        fprintf(rec, "%s\n", line);
        fflush(rec);
        if (end_frame != 0 && frame >= end_frame) {
            say("recording ended at frame %s%u (BH_REPLAY_END)", "", frame);
            finish(0);
        }
        return;
    }
    /* Replay: input the game didn't read this frame is a desync; then the recording's F line. */
    for (;;) {
        l = peek_line();
        if (l == NULL) {
            replay_result("end-of-recording");
            return;
        }
        if (l[0] == 'F') {
            break;
        }
        desync("the recording has input the game didn't read");
        have_pending = 0;
    }
    have_pending = 0;
    if (strcmp(l, line) != 0) {
        diffs++;
        if (diffs == 1) {
            first_diff = frame;
            say("first difference at frame %s%u", "", frame);
            say("  recorded: %s", l, 0);
            say("  replayed: %s", line, 0);
            left_after = after;
        }
    }
    if (left_after >= 0 && left_after-- == 0) {
        replay_result("stopped-after-difference");
    }
}

static unsigned int env_uint(const char *name, unsigned int dflt) {
    const char *v = getenv(name);

    return v != NULL && *v != '\0' ? (unsigned int)strtoul(v, NULL, 0) : dflt;
}

/* Replay: the header, up to "start". */
static int read_header(const char *path) {
    char line[LINE_MAX_LEN];
    size_t n;

    if (fgets(line, sizeof(line), rec) == NULL || sscanf(line, "BHREPLAY %d", &version) != 1 || version < 1 ||
        version > VERSION) {
        bh_diag_printf("replay: %s is not a version 1 to %d recording\n", path, VERSION);
        return 0;
    }
    bh_replay_pads = 0; /* version 1: no pads; version 2 says (the settings line) */
    while (fgets(line, sizeof(line), rec) != NULL) {
        n = strlen(line);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
            line[--n] = '\0';
        }
        if (strcmp(line, "start") == 0) {
            return 1;
        }
        sscanf(line, "step %u", &step_hz);
        sscanf(line, "seed %u", &seed);
        if (version >= 2 && strncmp(line, "settings ", 9) == 0) {
            bh_replay_pads = strstr(line, " pads=on") != NULL ? 2 : 0;
        }
        if (strncmp(line, "mappings ", 9) == 0) {
            snprintf(mappings_note, sizeof(mappings_note), "%s", line + 9);
        }
        if (strncmp(line, "nuconfig ", 9) == 0) {
            snprintf(nuconfig_note, sizeof(nuconfig_note), "%s", line + 9);
        }
        if (logf_ != NULL) {
            fprintf(logf_, "# recording: %s\n", line);
        }
    }
    bh_diag_printf("replay: %s has no start line\n", path);
    return 0;
}

static void write_header(FILE *f) {
    fprintf(f, "BHREPLAY %d\n", VERSION);
    fprintf(f, "build %s, clang %s\n", BH_REPLAY_BUILD, __clang_version__);
    fprintf(f, "step %u\n", step_hz);
    fprintf(f, "seed %u\n", seed);
    fprintf(f, "settings nobgload movies=off pads=%s saves=null\n", bh_replay_pads ? "on" : "off");
}

static void boot(void) {
    const char *play = getenv("BH_REPLAY_PLAY");
    const char *record = getenv("BH_REPLAY_RECORD");
    const char *log = getenv("BH_REPLAY_LOG");

    if (log != NULL && *log != '\0') {
        logf_ = fopen(log, "wb");
        if (logf_ == NULL) {
            bh_diag_printf("replay: can't write %s\n", log);
        }
    }
    if (play != NULL && *play != '\0') {
        rec = fopen(play, "r");
        if (rec == NULL) {
            bh_diag_printf("replay: can't read %s\n", play);
            exit(2);
        }
        if (logf_ != NULL) {
            fprintf(logf_, "BHREPLAY-LOG %d\nreplay %s\nbuild %s, clang %s\n", VERSION, play, BH_REPLAY_BUILD,
                    __clang_version__);
        }
        if (!read_header(play)) {
            exit(2);
        }
        after = (int)env_uint("BH_REPLAY_AFTER", 30);
        bh_replay_mode = 2;
        atexit(replay_at_exit);
    } else if (record != NULL && *record != '\0') {
        rec = fopen(record, "wb"); /* binary: LF line ends from both builds */
        if (rec == NULL) {
            bh_diag_printf("replay: can't write %s\n", record);
            exit(2);
        }
        step_hz = env_uint("BH_REPLAY_STEP", 30);
        seed = env_uint("BH_REPLAY_SEED", 0);
        end_frame = env_uint("BH_REPLAY_END", 0);
        version = VERSION;
        bh_replay_pads = env_uint("BH_REPLAY_PADS", 1) != 0 ? 1 : 0;
        write_header(rec);
        start_pending = 1; /* "start" goes in before the first input line (begin): the header can take the notes */
        fflush(rec);
        if (logf_ != NULL) {
            fprintf(logf_, "BHREPLAY-LOG %d\nrecord %s\n", VERSION, record);
            write_header(logf_);
        }
        bh_replay_mode = 1;
    } else {
        if (logf_ != NULL) {
            fclose(logf_);
            logf_ = NULL;
        }
        return;
    }
    gui_names = (int)env_uint("BH_REPLAY_GUI", 0);
    {
        const char *d = getenv("BH_REPLAY_DEBUG");

        if (d != NULL && *d != '\0') {
            if (sscanf(d, "%u-%u", &debug_from, &debug_to) != 2) {
                debug_from = 1;
                debug_to = 0xffffffffu;
            }
        }
    }
    if (step_hz == 0 || step_hz > 1000) {
        step_hz = 30;
    }
    step = 1.0f / (float)step_hz;
    multithreaded = 0;
    if (seed != 0) {
        bh_replay_seed_generators(seed);
    }
    bh_diag_printf("replay: %s %s (version %d), step 1/%u s, seed %u, pads %s\n",
            bh_replay_mode == 1 ? "recording" : "replaying", bh_replay_mode == 1 ? record : play, version, step_hz, seed,
            bh_replay_pads ? "on" : "off");
}

/* Before main (state.cpp's static initialiser calls it), so multithreaded is 0 before the game starts its
 * background loader. */
void bh_replay_boot(void) {
    static int done;

    if (!done) {
        done = 1;
        boot();
    }
}
