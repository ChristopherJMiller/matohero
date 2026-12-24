# The replay harness (unit replay1, 2026-12-24)

A deterministic replay for the port builds, as docs/plugins.md 7.3 designs it: record a session's input, play it
back, and compare a state line every frame. It is in the platform layer (`port/replay/`), compiled into both port
builds (the clang-cl exe and the Linux build) whatever `BH_PLUGINS` is, and compiled out of the matching MSVC
build: its seams in `src/` are macros (`port/replay/bh_replay.h`) that are empty without `BH_REPLAY`, as the
plugin hook macros are (MSVC exact 6282 -> 6282 with them).

```sh
# Linux (set BH_PLAY_DIR to a folder of your own); the Wine session the same without --linux, --exe build-clang/Bionicle.exe
tools/replay.py record --linux OUT.bhr            # then drive it with tools/playgame --linux ...; playgame stop ends it
tools/replay.py record --linux --route R.txt OUT.bhr   # or R.txt's playgame commands, one a line
tools/replay.py play --linux OUT.bhr              # replay; RESULT and the first frame whose state line differs
tools/replay.py compare A B                       # two recordings or replay logs (two runs, two builds)
```

Or by hand: `BH_REPLAY_RECORD=FILE` records, `BH_REPLAY_PLAY=FILE` replays (the game exits at the recording's
end, status 0 if every frame matched, 3 if not), `BH_REPLAY_LOG=FILE` writes every frame's state line in either
mode, and with `BH_REPLAY_GUI=1` a `# gui N: name:state ... sel=name` line whenever the active GUI windows
change (what the state line's `gui` hash covers, readable). Recording only: `BH_REPLAY_STEP=HZ` (the fixed
step, default 30), `BH_REPLAY_SEED=N`, `BH_REPLAY_END=N` (stop after frame N). Replay only: `BH_REPLAY_AFTER=N` (frames to go on after the first difference, default 30,
-1 to the end). On Linux, `BH_CRT_RAND=msvc` gives the game MSVC's `rand()` in place of glibc's (any mode;
Results, below). Under Wine the paths are Windows names (`Z:\home\...`; tools/replay.py converts them). Without
any of these variables the game runs as without the harness: each seam is a load and an untaken branch.

## What the harness does in both modes

| What | Where (seam) | Why |
|---|---|---|
| Keyboard: the 256-byte state recorded after each read, or the recording's put in | `NuKeyboardOwner::PollKeyboard` (pcapi.cpp), after `GetDeviceState(0x100, ...)`: `BH_REPLAY_KEYBOARD`; the `Poll` result before it: `BH_REPLAY_POLL_OK` | the PC game reads the keyboard itself, not only through the pads: `PcInput_KeyDown`/`KeyChanged` (menus, movies, the binding screen) read `pc_key_states`, and the keyboard's pad bindings (`TranslateBindings`) read the same buffer |
| Mouse: the 16-byte `DIMOUSESTATE` (absolute axes, 4 buttons) | `NuKeyboardOwner::PollMouse`, after `GetDeviceState(0x10, ...)`: `BH_REPLAY_MOUSE`; `BH_REPLAY_POLL_OK` on its `Poll` | the camera reads the mouse deltas (`PcInput_GetMouseDeltaX`, `UpdateMouse`), not a pad |
| No pads | `NuKeyboardOwner::Setup` and `RescanDevices`: `BH_REPLAY_LIVE(dinput->EnumDevices(...))`; `RescanDevices`'s `XInputGetCapabilities`: `BH_REPLAY_NO_PAD` | pads aren't recorded (below); so that a pad on the machine can't add live input |
| The window counts as active | in each input seam and the frame-time seam (`pc_app_active = 1`) | an inactive window zeroes the pads (`ReadSample`) and stops `NuFrameEnd` |
| Fixed step | `NuFrameEnd` (nuapi.c), after the measured `last_frame_time`: `BH_REPLAY_FRAME_TIME` | `FRAMETIME` comes from it (main.cpp, LoadingScreen.cpp): every timer of the game logic, the GUI, `DayNightStuff`'s (through `ProcessTimer`), `Game.LevelTime`, the pad rescan timer |
| State line | the end of `NuFrameEnd`, after `NuPadUpdatePads`: `BH_REPLAY_FRAME_END` | after the frame's logic and its input read; one line a frame |
| Foreground load | `multithreaded = 0` before main (state.cpp's static initialiser), so `LoadingScreenLoop_New` takes `LoadingScreenLoop_NoBgLoad` and no loader thread starts | the background load's pace isn't deterministic (docs/matching.md, round 60) |
| No movies | `NuFmvPlayV` (dsplay_bink.cpp): `BH_REPLAY_MOVIE` | the movie player calls its callback (`cbPlayVideo`, which reads the keyboard and the pads) at the movie's pace in real time, and the Bink players differ between the builds (binkw32.dll, FFmpeg) |
| Request list before `bgProcInit` | `NuFrameEndBgLoadPS` (bgproc_pc.c): `BH_REPLAY_BG_READY` | with `multithreaded` 0 from the start, the intro's frames come before StartGame's `bgProcInit`; the original then reads `bg_list->head` through a null pointer (its own `NOBGLOAD` switch crashes at the intro the same way: the first run here died there with SIGSEGV at 0x8) |
| Saves to the null device | `saveloadASSave` (saveload.c): `BH_REPLAY_SAVE_PATH` on both files' paths, `BH_REPLAY_LIVE(createslotfolder(...))` | a replay that goes wrong on the save screen writes nothing (under Wine the prefix's save folder must stay empty); the save's own status timer is `GetTickCount`, real time |
| Read-only views of the generators' static state | `bh_replay_qrand_seed` (gamesys.cpp), `bh_replay_nurand` (nurand.c), `bh_replay_debris_seed` (debris.c), each at the end of its file under `#if BH_REPLAY` | for the state line and the seed |

The input seams are at the device reads themselves, below everything that reads input: `NuPadUpdatePads` ->
`NuPadReadPS` -> `ReadSample` -> `PollKeyboardOnce`/`UpdateMouse`/`SampleDevice`, which `NuPadRead`
(pcapi.cpp) and `ProcessInputs` (main.cpp) only see the result of. plugv1's `input` filter in `ProcessInputs`, after
the pad read, sits above them: the harness feeds the devices, plugins see and change the pads made from them.

The keyboard and the mouse are each read once a frame (`keyboard_polled`/`mouse_polled`, cleared by
`PCPresentFrame`), at the end of `NuFrameEnd`; a recording's frame is the input lines the game read in it and then
its F line. On replay, a seam that finds another kind of line, or input the game didn't read, counts as a desync
(the replay's RESULT line has them).

**Pads.** XInput pads and DirectInput joysticks aren't recorded. Their presence comes from `EnumDevices` (with the
WMI query `IsXInputDevice` marking XInput pads) and `XInputGetCapabilities` at start and at each rescan, and their
state from `XInputGetState`/`GetDeviceState` per port in `SampleDevice`; recording them means recording the
enumeration too. With the keyboard and the mouse a session plays as with a pad (playgame and smoke drive those).

**Randomness.** Every generator starts from a constant and `GameSystem::Reset` (gamesys.cpp) puts them back at
each level start: `srand(0)`, `qrand_seed = 0x3039`, `NuRandSeed(0)` (`fseed`), `DebrisSetSeed(0)`,
`NuRandSetSeed(NULL, 0)`; `NuWindQS` and `Game.EssentialRandSeed` (13) are fixed too. Nothing is seeded from a
clock, so the game is deterministic in its random numbers already; the header's seed (`BH_REPLAY_SEED`, 0 by
default: the game's own) sets them all at start, until the first Reset. The CRT's `rand()` (`RandomInt`,
`RandomFloat` in support.cpp; debris.c) is the one generator the state line can't see: its state is inside the C
library. It differs between the builds (below).

## The recording and the state line

Text, one line each:

```
BHREPLAY 1
build clang i686-linux-gnu, clang 21.1.8
step 30
seed 0
settings nobgload movies=off pads=off saves=null
start
K 1c=80                         the keyboard: the bytes that aren't 0 (scan code=value)
M -312 -184 0 80000000          the mouse: x y z (absolute) and the four buttons
F 1 fb5e421b lvl=e3160fb1 lt=00000000 rnd=00000000,3039,00000001,1365,005c0999,0000000d p=00000000,00000000,00000000 hp=00000000 cr=0:811c9dc5 gui=0:e3160fb1 ft=00000000
...
end 1234                        (when the recording stopped itself)
```

The F line (state.cpp, `bh_replay_state`, which only reads) is the frame number, a hash of the fields after it,
and the fields as hex bit patterns: `lvl` the current level's name (CURLEV), `lt` `Game.LevelTime`, `rnd`
`fseed`, `qrand_seed`, NuRand's `idum`, `NuWindQS`, the debris seed and `Game.EssentialRandSeed`; `p` and `hp` the
player's position (`Creature::GetPos`) and `PlayerHealth`; `cr` the live creatures' count and a hash of each one's
slot (`m_id`), position and `Health`, in list order; `gui` the active GUI windows' count and a hash of their names
and states and the selected window's name (so a menu that goes elsewhere shows before anything moves); `ft`
`FRAMETIME`. A replay's log has the same F lines; `tools/replay.py compare` names the fields that differ.

## Results

The route (both builds, driven with tools/playgame, screenshots before each key on the save screens): the
title, New Game, Escape on the save screen and Yes to "cancel the Save?", the hub; walk 3 s, fire 1.5 s, the
pause menu and Resume; through the corridor to Smugglers Cove (locked), a mouse turn to the Piraka Bluff
portal, fire at it; the level loads (in the foreground); a fight at the start of Piraka Bluff (up to 7
creatures alive, the player hit, studs collected), the pause menu again, Resume, stop.

| Recording | Build | Frames | Replay 1 | Replay 2 |
|---|---|---|---|---|
| rec/hub1.bhr | Linux (build-linux/bionicle) | 9142 (322 s) | identical, 0 desyncs | identical, 0 desyncs |
| rec/whub1.bhr | clang-cl exe under Wine (build-clang/Bionicle.exe) | 10814 (363 s) | identical, 0 desyncs | identical, 0 desyncs |

A third replay of each was identical too: rec/hub1.bhr on the Linux build with the `rand()` wrapper (below), on
a private Xvfb; rec/whub1.bhr on the final clang-cl exe with `BH_REPLAY_GUI=1`. (rec/ is
build/scratch/replay1/rec/ in the replay1 worktree; not committed.) A replay runs as fast as the game renders:
about 6 minutes for either recording, mostly the level load.

**Across the builds** (L5 item 21; docs/linux.md 5.3). The Linux recording replayed by the clang-cl exe under
Wine (rec/hub1.wine.log) has the same state line on every frame up to 7446: the boot and the title, the
menus and the save screen, the whole hub (walking, firing, the pause menu, the mouse turns), the portal, the
foreground load of Piraka Bluff and its first seconds. The first difference is at **frame 7447**, in Piraka
Bluff before any creature is alive, and it is the debris generator's seed alone (`rnd`'s fifth field): from the
same seed at 7446 the Linux build drew 48 numbers from `debrisseed` in that frame and the clang-cl exe 42, six
fewer, one particle's worth (a particle's start and emit vectors are six draws, debris.c's generators). Frames
7449, 7451, 7454, 7456 and on differ the same way; the player's position, health, the creatures and the GUI
were still the same 30 frames later, when the replay stopped. (The two recordings themselves, made by hand on
each build, agree on every state line for the 1430 frames before their input first differs.)

The cause is the C library's `rand()`, the one generator the state line can't see. The clang-cl exe has MSVC
7.1's CRT (`_holdrand * 214013 + 2531011`, RAND_MAX 32767), as the original; the Linux build has glibc's
(another algorithm, RAND_MAX 2^31-1). The game calls it in `RandomInt`/`RandomFloat` (support.cpp: creatures,
pickups, weapons, the level manager, the loading screen) and in debris.c's `GenCodeImplode`, which gives an
imploding particle the life rate `64 / (rand() * etime / 1503238528 + etime)` (the other generators: `64 /
etime`). 1503238528 is 0.7 * 2^31: the formula is for a 31-bit `rand()` (the consoles'), so on the PC the term
is under 2.2e-5 of `etime` and such a particle lives as long as any other, while on Linux it is up to 1.43
times `etime` and the particle lives up to 2.43 times as long. So the Linux build differs from the original in
play, not only in replays: other random sequences everywhere `RandomInt` is used, longer-lived imploding debris.

The experiment that shows it: port/replay/replay.c defines `rand()` and `srand()` in the Linux exe, glibc's own
(`random()`, `srandom()`) unless `BH_CRT_RAND=msvc`, which gives MSVC's (per thread, from 1). The Wine recording
(rec/whub1.bhr, which also has the level's opening cutscene) replayed on Linux:

| Linux replay of rec/whub1.bhr | First difference | Then |
|---|---|---|
| glibc's `rand()` (the default) | frame 9435, `gui` | the debris seed too from 9440 on, every frame to the stop (9465) |
| `BH_CRT_RAND=msvc` | frame 9435, `gui` | `gui` alone for frames 9435-9472 (38 frames), then every state line the same up to the stop, 300 frames after the first difference (9735) |

With MSVC's `rand()` the random state never parts; with glibc's it parts in the first seconds of the fight.
The `gui` difference is another one, the same with either `rand()`. With `BH_REPLAY_GUI=1` on both builds
(rec/whub1.wine-gui.log, rec/whub1.linux-gui.log): at frame 9435 both open the hint `Tooltip_GenHint1`, and
the clang-cl exe also opens `Tooltip_ConstractToa` for 38 frames, which the Linux build never shows. That
prompt (help.cpp, `Help::Process`) follows the player's ability target, `TargetManager::FindBestTarget`
(target.cpp): the target's position in camera space against width and height thresholds, then a ray cast,
all through the camera matrix (`UseCamMtx`). The state line doesn't cover the camera or the target, and the
player's position, health, the creatures and the random state are the same on both builds through those
frames, so the likeliest cause is a float difference in the camera or the target maths that tips a borderline
choice: the C library's maths functions (MSVC 7.1's against glibc's) or D3DX (Wine's d3dx9 against the
port's). Not shown; the next step is the camera matrix and the target in the state line (or in
`BH_REPLAY_GUI`'s lines).

(Run on a private Xvfb with port/deps/run.sh and playgame's environment, as the Linux lock was taken; the Linux
recording replayed the same way a third time, identical.)

## The game's own recorder

`GameSystem::Initialise` (gamesys.cpp) takes a 0x54600-byte `PadRecBuffer` from the game's buffer when `RecMode`
is set, and with `RecMode` 2 reads `Test.Rec` into it; `BeginLevel` sets `RecActive`, `Process` counts
`RecIndx` (level frames, not paused), and `DebugSupport::Process` uses that count for `StepAtFrame` and
`ResetAtFrame`. Nothing on the PC reads pads from the buffer (`PadRecordInit`, main.cpp, calls an empty function),
so it isn't a replay here; `RecMode` is 0.
