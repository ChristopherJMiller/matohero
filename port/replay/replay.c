/* replay.c: the deterministic replay harness, platform half (docs/replay.md). Both port builds (the clang-cl exe
 * against MSVC 7.1's CRT, and the Linux build against glibc) compile it; it uses only the C library.
 *
 *   BH_REPLAY_RECORD=FILE   record a session: the keyboard and mouse as the game reads them, one state line a frame
 *   BH_REPLAY_PLAY=FILE     replay one: the recording's input in place of the devices, each frame's state line
 *                           compared with the recording's; the game exits at the recording's end
 *   BH_REPLAY_LOG=FILE      both: every frame's state line (and the replay's findings) to FILE too
 *   BH_REPLAY_STEP=HZ       recording: the fixed step, 1/HZ seconds a frame (default 30)
 *   BH_REPLAY_SEED=N        recording: a seed for the game's generators at start (default 0: the game's own)
 *   BH_REPLAY_END=N         recording: end (and exit) after frame N
 *   BH_REPLAY_AFTER=N       replay: frames to go on after the first difference before exiting (default 30; -1 all)
 *   BH_REPLAY_GUI=1         both: the log also names the active GUI windows (and their states) when they change
 *   BH_CRT_RAND=msvc        Linux, any mode: MSVC's rand()/srand() in place of glibc's (below)
 *
 * In both modes: a fixed step in place of the measured frame time (NuFrameEnd), the foreground load
 * (multithreaded = 0, LoadingScreenLoop_NoBgLoad), no movies, no pads, the window treated as active, and saves to
 * the null device. The recording is text: a header (the build, the step, the seed, the settings), then per frame
 * the input lines the game read (K keyboard, M mouse) and the frame's F line (the state, state.cpp). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
#define BH_REPLAY_BUILD "clang i686-linux-gnu"
const char bh_replay_null_file[] = "/dev/null";

/* BH_CRT_RAND=msvc (Linux only, any mode): rand() and srand() as MSVC's CRT has them, the clang-cl build's and
 * the original's (the multithreaded CRT's per-thread _holdrand, starting at 1; RAND_MAX 32767). Otherwise
 * glibc's own: its rand() is random() and its srand() srandom() (glibc's stdlib/rand.c), so without the variable
 * these two are exactly glibc's. The game calls rand() in RandomInt/RandomFloat (support.cpp) and debris.c, and
 * glibc's generator is another algorithm with RAND_MAX 2^31-1: the first difference between the builds' replays
 * (docs/replay.md, Results). An experiment for that comparison, not a fix: whether the Linux build should use
 * MSVC's generator always is Chris's decision. */
static int crt_rand_mode = -1;
static __thread unsigned int msvc_holdrand = 1;

static int crt_rand_msvc(void) {
    if (crt_rand_mode < 0) {
        const char *v = getenv("BH_CRT_RAND");

        crt_rand_mode = v != NULL && strcmp(v, "msvc") == 0;
    }
    return crt_rand_mode;
}

int rand(void) {
    if (crt_rand_msvc()) {
        msvc_holdrand = msvc_holdrand * 214013u + 2531011u;
        return (int)((msvc_holdrand >> 16) & 0x7fff);
    }
    return (int)random();
}

void srand(unsigned int seed) {
    if (crt_rand_msvc()) {
        msvc_holdrand = seed;
        return;
    }
    srandom(seed);
}
#endif

#define VERSION 1
#define LINE_MAX_LEN 4096

/* The game's globals the harness sets (C linkage: bgproc_pc.c, pcapi_stubs.c). */
extern int multithreaded;
extern int pc_app_active;

/* state.cpp */
void bh_replay_state(char *out, int cap);
void bh_replay_gui_names(char *out, int cap);
void bh_replay_seed_generators(unsigned int seed);

int bh_replay_mode;

static FILE *rec;        /* the recording: written (1) or read (2) */
static FILE *logf_;      /* BH_REPLAY_LOG */
static int gui_names;    /* BH_REPLAY_GUI=1: the log also names the GUI windows when they change */
static char last_gui[LINE_MAX_LEN];
static unsigned int frame;
static unsigned int step_hz = 30;
static float step;
static unsigned int seed;
static unsigned int end_frame;
static int after = 30;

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
    fprintf(stderr, "replay: %s\n", msg);
    fflush(stderr);
    if (logf_ != NULL) {
        fprintf(logf_, "# %s\n", msg);
        fflush(logf_);
    }
}

static void finish(int code) {
    if (rec != NULL) {
        if (bh_replay_mode == 1) {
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

static void desync(const char *what) {
    desyncs++;
    if (desyncs == 1) {
        first_desync = frame + 1;
        say("first input desync: %s at frame %u", what, frame + 1);
    }
}

/* Replay: the next input line of kind c ('K' or 'M') for this frame, or NULL (a desync) if the recording has
 * another kind next, or nothing. */
static const char *take_input(char c) {
    const char *l = peek_line();

    if (l == NULL) {
        replay_result("end-of-recording");
        return NULL;
    }
    if (l[0] != c || (l[1] != ' ' && l[1] != '\0')) {
        desync(c == 'K' ? "the game read the keyboard, the recording has something else" :
                          "the game read the mouse, the recording has something else");
        return NULL;
    }
    have_pending = 0;
    return l;
}

void bh_replay_keyboard(char *keys) {
    char line[LINE_MAX_LEN];
    const char *l;
    unsigned int k, v;
    int i, n, pos;

    pc_app_active = 1;
    if (bh_replay_mode == 1) {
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
    l = take_input('K');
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
        memcpy(&x, state, 4);
        memcpy(&y, state + 4, 4);
        memcpy(&z, state + 8, 4);
        fprintf(rec, "M %d %d %d %02x%02x%02x%02x\n", x, y, z, state[12], state[13], state[14], state[15]);
        return;
    }
    l = take_input('M');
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
        fprintf(logf_, "%s\n", line);
        fflush(logf_);
    }
    if (bh_replay_mode == 1) {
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
    int version = 0;

    if (fgets(line, sizeof(line), rec) == NULL || sscanf(line, "BHREPLAY %d", &version) != 1 || version != VERSION) {
        fprintf(stderr, "replay: %s is not a version %d recording\n", path, VERSION);
        return 0;
    }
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
        if (logf_ != NULL) {
            fprintf(logf_, "# recording: %s\n", line);
        }
    }
    fprintf(stderr, "replay: %s has no start line\n", path);
    return 0;
}

static void write_header(FILE *f) {
    fprintf(f, "BHREPLAY %d\n", VERSION);
    fprintf(f, "build %s, clang %s\n", BH_REPLAY_BUILD, __clang_version__);
    fprintf(f, "step %u\n", step_hz);
    fprintf(f, "seed %u\n", seed);
    fprintf(f, "settings nobgload movies=off pads=off saves=null\n");
#if !defined(_WIN32)
    if (crt_rand_msvc()) {
        fprintf(f, "crt_rand msvc\n");
    }
#endif
}

static void boot(void) {
    const char *play = getenv("BH_REPLAY_PLAY");
    const char *record = getenv("BH_REPLAY_RECORD");
    const char *log = getenv("BH_REPLAY_LOG");

    if (log != NULL && *log != '\0') {
        logf_ = fopen(log, "wb");
        if (logf_ == NULL) {
            fprintf(stderr, "replay: can't write %s\n", log);
        }
    }
    if (play != NULL && *play != '\0') {
        rec = fopen(play, "r");
        if (rec == NULL) {
            fprintf(stderr, "replay: can't read %s\n", play);
            exit(2);
        }
        if (logf_ != NULL) {
            fprintf(logf_, "BHREPLAY-LOG %d\nreplay %s\nbuild %s, clang %s\n", VERSION, play, BH_REPLAY_BUILD,
                    __clang_version__);
#if !defined(_WIN32)
            if (crt_rand_msvc()) {
                fprintf(logf_, "crt_rand msvc\n");
            }
#endif
        }
        if (!read_header(play)) {
            exit(2);
        }
        after = (int)env_uint("BH_REPLAY_AFTER", 30);
        bh_replay_mode = 2;
    } else if (record != NULL && *record != '\0') {
        rec = fopen(record, "wb"); /* binary: LF line ends from both builds */
        if (rec == NULL) {
            fprintf(stderr, "replay: can't write %s\n", record);
            exit(2);
        }
        step_hz = env_uint("BH_REPLAY_STEP", 30);
        seed = env_uint("BH_REPLAY_SEED", 0);
        end_frame = env_uint("BH_REPLAY_END", 0);
        write_header(rec);
        fprintf(rec, "start\n");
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
    if (step_hz == 0 || step_hz > 1000) {
        step_hz = 30;
    }
    step = 1.0f / (float)step_hz;
    multithreaded = 0;
    if (seed != 0) {
        bh_replay_seed_generators(seed);
    }
    fprintf(stderr, "replay: %s %s, step 1/%u s, seed %u\n", bh_replay_mode == 1 ? "recording" : "replaying",
            bh_replay_mode == 1 ? record : play, step_hz, seed);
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
