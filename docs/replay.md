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
tools/replay.py record --linux --run --route R.txt OUT.bhr   # the same in one playgame run: no session, no lock
tools/replay.py play --linux OUT.bhr              # replay; RESULT and the first frame whose state line differs
tools/replay.py compare A B                       # two recordings or replay logs (two runs, two builds)
tools/replay.py refresh --linux REC OUT           # REC's inputs with the state lines of a replay on this build
```

The reference recordings are in tests/replays/ ([README](../tests/replays/README.md)), xz-compressed: every
command reads `.bhr.xz` files directly.

Or by hand: `BH_REPLAY_RECORD=FILE` records, `BH_REPLAY_PLAY=FILE` replays (the game exits at the recording's
end, status 0 if every frame matched, 3 if not), `BH_REPLAY_LOG=FILE` writes every frame's state line in either
mode, and with `BH_REPLAY_GUI=1` a `# gui N: name:state ... sel=name` line whenever the active GUI windows
change (what the state line's `gui` hash covers, readable). Recording only: `BH_REPLAY_STEP=HZ` (the fixed
step, default 30), `BH_REPLAY_SEED=N`, `BH_REPLAY_END=N` (stop after frame N), `BH_REPLAY_PADS=0` (no pads: below). Replay only: `BH_REPLAY_AFTER=N` (frames to go on after the first difference, default 30,
-1 to the end). Either mode: `BH_REPLAY_DEBUG=A-B` (or `1`: every frame) adds a `# dbg N: ...` line for frames
A to B with what the state line doesn't cover (state.cpp, `bh_replay_debug`; replay2, below): the C library's
`rand()` state (`crand`), a hash of the sine table and of three ease factors, the player's pitch, terrain matrix
and camera matrix (`cam`, all 16 floats), the auto-aim's target list, each ability target's position in camera
space, the ability target the player has and its construction's flags, and the construction prompt's state
(`help`); `tools/replay.py compare` compares those lines too when both logs have them. Under Wine the paths are Windows names (your Wine prefix's `Z:\...` path of the Linux folder; tools/replay.py converts them). Without
any of these variables the game runs as without the harness: each seam is a load and an untaken branch. The
harness's own lines (`replay: replaying ...`, its warnings, the `RESULT` line) go to stderr and, with `BH_LOG_FILE`
set, to that file too: a playgame Wine session sets it to run/play/port.log, as the exe's stderr reaches nothing
there (winlog1; docs/running.md, "The port's log file"); the replay log's `#` lines have them in both builds.

## What the harness does in both modes

| What | Where (seam) | Why |
|---|---|---|
| Keyboard: the 256-byte state recorded after each read, or the recording's put in | `NuKeyboardOwner::PollKeyboard` (pcapi.cpp), after `GetDeviceState(0x100, ...)`: `BH_REPLAY_KEYBOARD`; the `Poll` result before it: `BH_REPLAY_POLL_OK` | the PC game reads the keyboard itself, not only through the pads: `PcInput_KeyDown`/`KeyChanged` (menus, movies, the binding screen) read `pc_key_states`, and the keyboard's pad bindings (`TranslateBindings`) read the same buffer |
| Mouse: the 16-byte `DIMOUSESTATE` (absolute axes, 4 buttons) | `NuKeyboardOwner::PollMouse`, after `GetDeviceState(0x10, ...)`: `BH_REPLAY_MOUSE`; `BH_REPLAY_POLL_OK` on its `Poll` | the camera reads the mouse deltas (`PcInput_GetMouseDeltaX`, `UpdateMouse`), not a pad |
| Pads (replay3) | `NuKeyboardOwner::Setup` and `RescanDevices`: `BH_REPLAY_ENUM_DEVICES(dinput->EnumDevices(...))`; `InputEnumDevices`: `BH_REPLAY_IS_XINPUT(IsXInputDevice(...))`, `BH_REPLAY_CREATE_DEVICE`; `SampleDevice` and `RescanDevices`: `BH_REPLAY_XINPUT_STATE`, `BH_REPLAY_XINPUT_CAPS`; `WindowProc`'s `WM_DEVICECHANGE` (port/shim/game.cpp on Linux): `BH_REPLAY_DEVICE_CHANGE` | what the game reads of its controllers is recorded where it reads it, and a replay asks the machine nothing ("Pads", below) |
| The window counts as active | in each input seam and the frame-time seam (`pc_app_active = 1`) | an inactive window zeroes the pads (`ReadSample`) and stops `NuFrameEnd` |
| Fixed step | `NuFrameEnd` (nuapi.c), after the measured `last_frame_time`: `BH_REPLAY_FRAME_TIME` | `FRAMETIME` comes from it (main.cpp, LoadingScreen.cpp): every timer of the game logic, the GUI, `DayNightStuff`'s (through `ProcessTimer`), `Game.LevelTime`, the pad rescan timer |
| State line | the end of `NuFrameEnd`, after `NuPadUpdatePads`: `BH_REPLAY_FRAME_END` | after the frame's logic and its input read; one line a frame |
| Foreground load | `multithreaded = 0` before main (state.cpp's static initialiser), so `LoadingScreenLoop_New` takes `LoadingScreenLoop_NoBgLoad` and no loader thread starts | the background load's pace isn't deterministic (docs/matching.md, round 60) |
| No movies | `NuFmvPlayV` (dsplay_bink.cpp): `BH_REPLAY_MOVIE` | the movie player calls its callback (`cbPlayVideo`, which reads the keyboard and the pads) at the movie's pace in real time, and the Bink players differ between the builds (binkw32.dll, FFmpeg) |
| Request list before `bgProcInit` | `NuFrameEndBgLoadPS` (bgproc_pc.c): `BH_REPLAY_BG_READY` | with `multithreaded` 0 from the start, the intro's frames come before StartGame's `bgProcInit`; the original then reads `bg_list->head` through a null pointer (its own `NOBGLOAD` switch crashes at the intro the same way: the first run here died there with SIGSEGV at 0x8) |
| Saves to the null device | `saveloadASSave` (saveload.c): `BH_REPLAY_SAVE_PATH` on both files' paths, `BH_REPLAY_LIVE(createslotfolder(...))` | a replay that goes wrong on the save screen writes nothing (under Wine the prefix's save folder must stay empty) |
| Save status clock (replay3) | `saveloadASLoad`, `saveloadASSave`, `saveloadASCallEachFrame` (saveload.c): `BH_REPLAY_TICKS(GetTickCount())` | the status goes back to idle (1) a second after a load or a save by the wall clock, and the save and load screens wait for it; with the frames so far at the fixed step in its place it is always the same frame (31 frames after, at 30 Hz) |
| Music streams settled | `SoundQueue::GetStatus` (nusound.cpp): `bh_queue_settle`, under `#if BH_REPLAY` with the per-stream counts in `SendCommand` and `Run` | each stereo stream's queue does its commands (open, seek, fill) on its own thread, and a cutscene with streamed audio waits for that seek: the frame it starts on followed the thread's speed (wine2, Results) |
| Sample voices settled (replay4) | `SetVoice` and `UpdateVoices` (nusound.cpp): `bh_voice_status` after each `GetStatus`, `bh_voice_played` after `Play`, a reset in `AllocateVoice`, under `#if BH_REPLAY`; the loops' clock `BH_REPLAY_TICKS(timeGetTime())` | a safety margin: the status follows the mixer in real time, though the game's logic never reads it ("Real time and threads") |
| Mappings.dat noted (replay4) | `PC_INPUT_RUNTIME::ReadConfiguration` (pcapi.cpp): `BH_REPLAY_MAPPINGS` on the file the game opened | custom bindings change what the recorded keys and pads do ("Pads") |
| Controller bindings to the null device (replay5) | `PC_INPUT_RUNTIME::WriteConfiguration`, `WriteConfigDat`, `WriteConfigText` (pcapi.cpp): `BH_REPLAY_WRITE_PATH` on each file's path | a session that presses Accept on the controls screen writes no Mappings.dat into the user folder (under Wine the prefix's), where it would change every later session's bindings ("Pads") |
| nuconfig.txt to the null device (replay6) | `NuConfigWrite` (nuconfig.c): `BH_REPLAY_WRITE_PATH` on its path and `BH_REPLAY_WRITE_FLAGS` on `PCBuildUserFilePath`'s flags (the user folder's name becomes the null device's full path) | the options screens and the controls screen's Accept rewrite nuconfig.txt (`TheProfile.WriteNuConfig`); a session leaves the user folder's (the prefix's) as it was ("nuconfig.txt", below) |
| nuconfig.txt noted (replay6) | `PCLoadNuConfig` (pcapi.cpp), after the reads: `BH_REPLAY_NUCONFIG` | the mouse's sensitivity and Invert Y and widescreen change play ("nuconfig.txt", below) |
| Read-only views of the generators' static state | `bh_replay_qrand_seed` (gamesys.cpp), `bh_replay_nurand` (nurand.c), `bh_replay_debris_seed` (debris.c), each at the end of its file under `#if BH_REPLAY` | for the state line and the seed |

The test aids (`BH_TEST_CHEATS`, [running.md](running.md) "Test aids") are refused while recording or replaying: the
game says so on stderr (`bh-test-cheats: BH_TEST_CHEATS=... refused: BH_REPLAY_RECORD is set ...`) and runs without
them, so a recording is always of the game as it plays.

The input seams are at the device reads themselves, below everything that reads input: `NuPadUpdatePads` ->
`NuPadReadPS` -> `ReadSample` -> `PollKeyboardOnce`/`UpdateMouse`/`SampleDevice`, which `NuPadRead`
(pcapi.cpp) and `ProcessInputs` (main.cpp) only see the result of. plugv1's `input` filter in `ProcessInputs`, after
the pad read, sits above them: the harness feeds the devices, plugins see and change the pads made from them.

The keyboard and the mouse are each read once a frame (`keyboard_polled`/`mouse_polled`, cleared by
`PCPresentFrame`), at the end of `NuFrameEnd`; a recording's frame is the input lines the game read in it and then
its F line. On replay, a seam that finds another kind of line, or input the game didn't read, counts as a desync
(the replay's RESULT line has them). The replay ends at the recording's end: the first read after its last F line,
or (replay3) the game's own exit right after it, when the recording ends with Quit to Windows (an `atexit` handler;
an exit before the recording's end gives no RESULT line, which `tools/replay.py play` reports).

**Pads** (replay3, below): what the game reads of its XInput pads and DirectInput joysticks is in the
recording since version 2, so a session played with a pad replays on a machine without one.

**Randomness.** Every generator starts from a constant and `GameSystem::Reset` (gamesys.cpp) puts them back at
each level start: `srand(0)`, `qrand_seed = 0x3039`, `NuRandSeed(0)` (`fseed`), `DebrisSetSeed(0)`,
`NuRandSetSeed(NULL, 0)`; `NuWindQS` and `Game.EssentialRandSeed` (13) are fixed too. Nothing is seeded from a
clock, so the game is deterministic in its random numbers already; the header's seed (`BH_REPLAY_SEED`, 0 by
default: the game's own) sets them all at start, until the first Reset. The CRT's `rand()` (`RandomInt`,
`RandomFloat` in support.cpp; debris.c) is the one generator the state line can't see: its state is inside the C
library (`BH_REPLAY_DEBUG`'s `crand` shows it). Since replay2 both port builds have MSVC 7.1's, as the original
(port/shim/crt.c on Linux; Results, below).

## The recording and the state line

Text, one line each:

```
BHREPLAY 2
build clang i686-linux-gnu, clang 21.1.8
step 30
seed 0
settings nobgload movies=off pads=on saves=null
nuconfig NU_PCMOUSESENSE=5 NU_PCMOUSEINVERT=-1 NU_PCWIDESCREEN=0                   nuconfig.txt's settings that change play (since replay6)
mappings none                   the user folder's Mappings.dat: none, or "N bytes fnv1a H" (since replay4)
start
E end                           the joystick enumeration at start (none here; "Pads", below)
K 1c=80                         the keyboard: the bytes that aren't 0 (scan code=value)
M -312 -184 0 80000000          the mouse: x y z (absolute) and the four buttons
X 0 48f                         XInputGetState(0): ERROR_DEVICE_NOT_CONNECTED (ports 0-3, each frame)
X 1 0 1000 0 0 -1200 30000 0 0  XInputGetState(1): a pad, A held, the left stick up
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

## Pads (replay3)

Since version 2 a recording has the game's controllers as the game reads them (port/replay/pads.cpp). The game
finds them with DirectInput's `EnumDevices(DI8DEVCLASS_GAMECTRL)` at start (`NuKeyboardOwner::Setup`) and at
each rescan (`RescanDevices`: three at 0.2 s after the start, and three at 2 s after each `WM_DEVICECHANGE`);
`InputEnumDevices` asks `IsXInputDevice` (WMI) about each one and puts an XInput pad at the next of ports 0-3, or
makes a DirectInput device for any other joystick at ports 4-9; `RescanDevices` asks `XInputGetCapabilities`
about ports 0-3; and every frame `SampleDevice` reads `XInputGetState` for ports 0-3 and each joystick's `Poll`
and `GetDeviceState`. Each of those calls is a seam: recording, the call is made and its answer written as a
line, in the order the game made the calls; replaying, the line is the answer and the call isn't made.

| Line | The game's call | Notes |
|---|---|---|
| `E TYPE PRODUCT ISX CREATE CAPS AXES BUTTONS POVS NAME` | a device `EnumDevices` gave `InputEnumDevices`: its type, product GUID and product name, `IsXInputDevice`'s answer, and for a DirectInput joystick `CreateDevice`'s and `GetCapabilities`' results and the counts | replaying, the harness calls `InputEnumDevices` with each recorded device |
| `E end` | the end of an enumeration | |
| `C PORT RESULT [...]` | `XInputGetCapabilities(PORT)` (`RescanDevices`; `SampleDevice` the first time) | the capabilities when RESULT is 0 |
| `X PORT RESULT [BUTTONS LT RT LX LY RX RY]` | `XInputGetState(PORT)` | ports 0-3 every frame: `X 0 48f` without a pad (0x48f, ERROR_DEVICE_NOT_CONNECTED) |
| `J ID P HR`, `J ID A HR`, `J ID S HR [I=V ...]` | a DirectInput joystick's `Poll`, `Acquire` and `GetDeviceState` (`SampleDevice`), ID counting the joysticks created | the state as the DIJOYSTATE2's 32-bit words that aren't 0; the harness's device (`BH_REPLAY_CREATE_DEVICE`) wraps the real one while recording and stands alone in a replay |
| `R` | a device change: `WindowProc`'s `WM_DEVICECHANGE`, on Linux an SDL joystick added or removed (port/shim/game.cpp), which calls `ScheduleRescan(2 s, 3)` | written during `PCProcessMessages`; a replay drops the live ones and schedules the recording's at the frame-time seam, just before `PCProcessMessages` in the same `NuFrameEnd` |

So a replay needs no pad and a pad on the replaying machine adds nothing (it is never asked about), and a session
played with the Linux build's virtual pads (`BH_PAD_FIFO`, `tools/playgame --linux pad`) replays on the clang-cl
exe under Wine, which has none. Not recorded: what the game doesn't look at (the enumeration's
`SetDataFormat`, `SetCooperativeLevel`, `SetProperty` and `Acquire`, `Unacquire` and `Release`: in a replay they
succeed), the XInput packet number, force feedback (the game sets none). The pads' bindings are the game's own
configurations (`PcStaticInputConfigs`, found by product ID: an XInput pad is the 360 pad's) unless the user
folder has a Mappings.dat (the controls screen's Accept writes one, except while recording or replaying: below); a
replay must have the same, which in playgame's Linux sessions and runs and the Wine prefix is none.

**Mappings.dat (replay4).** A recording notes the user folder's Mappings.dat in its header, where the game reads it
(`ReadConfiguration`, at the input's setup, before the first input line): `mappings none`, or `mappings N bytes
fnv1a H` (its size and FNV-1a hash). With one present the game prints `replay: warning: recording with a
Mappings.dat in the user folder (...)` to its log, and `tools/replay.py record` repeats it from the header. A
replay compares this machine's file with the note and warns (stderr and the replay log's `#` lines, which
`tools/replay.py play` prints) when they differ: another file, a file where the recording had none, none where it
had one; a recording from before the note (hub1, whub2, pad1: made in playgame's user folders, without one) warns
only when this machine has one. Nothing is refused: the replay goes on, and its first difference shows what the
bindings changed. (So that the note can go in the header, a recording's `start` line is written just before its
first input line, not at boot.) Tested on the Linux build with a Mappings.dat that binds nothing (`VPAM`, version 4,
no records: the game reads it and binds as without one): recorded with it, the header said `mappings 8 bytes fnv1a
89564bcd` and both warnings came; replayed without it, with the same file and with another (version 5, which the
game ignores), each 450 frames `IDENTICAL`, with the warning for none and for the other file and none for the same
one; hub1 and a new `mappings none` recording replayed with the file warned ("no note of one", "made without one").

**Its writes go nowhere (replay5).** While recording or replaying, the game's writes of the controller bindings
go to the null device (NUL, /dev/null), as the saves do: `BH_REPLAY_WRITE_PATH` in `WriteConfiguration`
(Mappings.dat, which the controls screen's Accept writes through `PcInput_SavePlayerConfig`) and in
`WriteConfigDat` and `WriteConfigText` (each configuration as its own file, which the game never turns on:
`PcInputWriteDatConfigs` and `PcInputWriteTextConfigs` stay 0). So a session that presses Accept leaves the user
folder's Mappings.dat (or the Wine prefix's) as it was, and the game says so on stderr and in the replay log
(`replay: the game's write of ...\Mappings.dat goes to the null device (the user folder's file is left as it
is)`). The reads are left as they are, with the note and the warnings above; within the session the bindings the
player accepted are in the game's memory, as without the harness. Accept also writes nuconfig.txt
(`TheProfile.WriteNuConfig`: the mouse sensitivity and Invert Y, `NU_PCMOUSEINVERT`), which since replay6 goes to
the null device too ("nuconfig.txt", below). Tested with a route that goes to Options > Configure Controls and
presses Accept, on the Linux build
(`playgame run`, each run's user folder emptied at its start) and on the clang-cl exe under Wine (a playgame
session in a copy of the prefix, `start --prefix`):

| Run | Build | Mappings.dat in the user folder after it |
|---|---|---|
| recording (1559 frames) | worker/replay5, Linux | none; the log line above |
| the same route recorded | main e9617d99 (no seam), Linux | written, 3528 bytes (`VPAM`, version 4, the keyboard's configuration) |
| replay of the first recording | worker/replay5, Linux | none; `IDENTICAL` on all 1559 frames |
| replay of the first recording | main e9617d99, Linux | written, 3528 bytes; `IDENTICAL` too |
| recording (2355 frames), screenshots before each key | worker/replay5, clang-cl exe under Wine | none in the prefix's save folder, which held nuconfig.txt alone (rewritten by Accept) |
| its replay, in the same prefix | worker/replay5, clang-cl exe under Wine | none; `IDENTICAL` on all 2355 frames; the replay log's `# the game's write of C:\users\...\Mappings.dat goes to the null device` |

Version 1 recordings (hub1, whub2) have no pad lines and replay as they were made, with no pads: none
enumerated, XInput answering ERROR_DEVICE_NOT_CONNECTED, device changes left alone (as replay1's seams did).
`BH_REPLAY_PADS=0` records that way too (`pads=off` in the settings line). `BH_REPLAY_DEBUG`'s line ends with
`pads=` (the rescans left, the rescan timer's bits, the XInput pads the last scan found, ports 0-9's device
kinds, `d` where a DirectInput device is set, and game pad 0's port).

## nuconfig.txt (replay6)

nuconfig.txt holds the PC's settings (24 values: the window, the renderer's effects, the volumes, the mouse) and
an old set of key bindings. `PCLoadNuConfig` (pcapi.cpp) reads the user folder's copy, else the game folder's,
into the config table at start; the options screens and the controls screen's Accept rewrite the user folder's
(`TheProfile.WriteNuConfig` -> `NuConfigWrite`, nuconfig.c: replay5's route added `NU_PCMOUSEINVERT -1`, which the
disc's file lacks), and so does `PCInitGraphicsCaps` when the shader version is -1 (the best, written back).

**Its writes go nowhere.** While recording or replaying, `NuConfigWrite` writes to the null device, as the saves
and Mappings.dat do (`BH_REPLAY_WRITE_PATH` on its path, `BH_REPLAY_WRITE_FLAGS` on `PCBuildUserFilePath`'s flags:
the path is a name in the user folder, the null device's a full one), and says so on stderr and in the replay log
(`replay: the game's write of nuconfig.txt goes to the null device ...`; Accept writes it twice). Within the session
the settings are in the game's memory, as without the harness.

**The note.** A recording's header notes the settings that change play, as `PCLoadNuConfig` read them (-1 where
neither file has the line): `nuconfig NU_PCMOUSESENSE=5 NU_PCMOUSEINVERT=-1 NU_PCWIDESCREEN=0`
(playgame's file). A replay compares this machine's values with each one the note has and warns once when any
differs (stderr and the replay log's `#` lines, which `tools/replay.py play` prints): `warning: this machine's
nuconfig.txt is not the recording's in settings that change play: NU_PCMOUSESENSE 8 (recorded 5), ...; the replay
may differ`. The values are compared as read, so -1 and a value warn even where the game takes them alike (a
missing `NU_PCMOUSESENSE` plays as 4). Nothing is refused: the replay goes on, and its first difference shows what
the settings changed. A recording from before replay6 (hub1, pad1, whub2, the recordings in tests/replays) has no note and replays as
before, with one line, not a warning: `the recording has no note of nuconfig.txt's settings (made before replay6):
not compared; this machine's: ...`. `tools/replay.py record` prints the note.

Which settings, and why (each read where the game's logic reads it, src/):

| Setting | Noted | What reads it |
|---|---|---|
| `NU_PCMOUSESENSE` | yes | `Preferences.Field20` at boot (biomain.cpp; `Profile`'s reset, profile.cpp: -1 or above 9 is 4), the scale of `GamePad->MouseX`/`MouseY` (gamesys.cpp): how far a mouse move turns the camera. The options' sensitivity slider starts at it |
| `NU_PCMOUSEINVERT` | yes | the options' Invert Y slider starts at it (`GUI_GetCurMouseInvert`), and its change (`GUI_ChangeInvertY`, which the controls screen's Accept runs) sets `Preferences.Field1c`, the sign of the look up and down (player.cpp). A recording that passes the controls screen depends on it |
| `NU_PCWIDESCREEN` | yes | `Preferences.WideScreenMode` at boot: the camera's aspect and FOV (`Camera::WidescreenCode`), the targets' screen x (target.cpp), the HUD's letterbox window (player.cpp), the save slots' and icons' places (GuiGame.cpp, profile.cpp) |
| `NU_PCTEXQUALITY` | no | `Preferences.Field18` at boot: whether a level loads the weapons' `hr_` character definitions (`WeaponResidentManager::BgProc`, download.cpp): other models in the level's buffer. Not noted: hub1 replays `IDENTICAL` with it changed (below), so a mismatch would only warn needlessly (the maintainer's choice, 2026-12-25) |
| `NU_PCRESW`, `NU_PCRESH`, `NU_PCREFRESH`, `NU_PCPIXDEPTH` | no | the window and the display mode; the game's logic works in its 640x480 frame, and the camera's aspect is the widescreen setting's, not the window's |
| `NU_PCANTIALIAS`, `NU_PCEFFECT_*`, `NU_PCSHADERVER`, `NU_PCBRIGHTNESS`, `NU_PCGAMMA` | no | the renderer (`PCSetHwFeatureIfValid`, `PCInitGraphicsCaps`, `PCSetGamma`); `NU_PCMOUSESENSE` also goes to `PCSetQualityLevel`, whose two values nothing reads (docs/linux.md 1.22) |
| `NU_PCVOLUME`, `NU_PCMUSICVOLUME`, `NU_PCSOUNDVOLUME` | no | the sound's volumes, which no frame depends on ("Real time and threads", below) |
| `NU_PCVIBRATION`, `NU_PCMUSICONOFF` | no | read by nothing: the vibration the game uses is the profile's (`Preferences.Vibration`, the options screen and the save), not nuconfig.txt's, and the game sets no force feedback anyway |
| `NU_PCMOUSEMODE` and the bindings (`NUPAD1` ... `NUMOUSE2`, `PcInputMap`) | no | only the engine's own controls menu (apiinput.cpp: menus 0x3fe and 0x3ff, `MenuEnterControls`; in the original exe `NU_PCMOUSEMODE`'s global, 0x6cb228, is read only by that menu's draw and update functions, 0x5273c0 and 0x527de0, not decompiled yet) and the button names in texts; the keys and pads the game plays with go through `PC_INPUT_RUNTIME`'s configurations (its own, or Mappings.dat: "Pads", above) |

Measured on hub1 (tests/replays: the hub with mouse turns, the Piraka Bluff fight), replayed on the Linux build with
one setting changed from playgame's file each time:

| Changed | Result |
|---|---|
| `NU_PCMOUSESENSE` 8 (5) | first difference at frame 5179: the player's position, after a mouse turn |
| `NU_PCWIDESCREEN` 1 (0) | first difference at frame 3907: `gui` (the HUD's letterbox window) |
| `NU_PCTEXQUALITY` 0 (1) | `IDENTICAL` on all 9142 frames: not noted (the game's logic reads it, which models a level loads, but this route shows no difference) |
| `NU_PCRESW`/`NU_PCRESH` 800x600 (1024x768) | `IDENTICAL` on all 9142 frames |

Tested with replay5's route (title, Options > Configure Controls, Accept) on the Linux build, each run a `playgame run
--linux` whose user folder starts with a known nuconfig.txt (`BH_NUCONFIG`: playgame's own, or one with the
sensitivity 8 and Invert Y 1), and compared with it after the run; and on the clang-cl exe under Wine. A playgame
Wine start puts the prefix's nuconfig.txt back to its own settings (tools/gamesettings.py), so there the changed
values came from the recording's side: a copy of the recording whose note says 8 and 1.

| Run | Build | nuconfig.txt after it | Result |
|---|---|---|---|
| recording (2747 frames) | worker/replay6 | the same bytes; the log's two `... nuconfig.txt goes to the null device` | header `nuconfig NU_PCMOUSESENSE=5 NU_PCMOUSEINVERT=-1 NU_PCWIDESCREEN=0 NU_PCTEXQUALITY=1` (texture quality was dropped from the note after these runs) |
| the same route recorded | main f5b43024 (without this seam) | rewritten: `NU_PCMOUSEINVERT -1` added, 3844 -> 3866 bytes | - |
| replay of the recording | worker/replay6 | the same bytes | `IDENTICAL` on all 2747 frames, no warning |
| replay, sensitivity 8 and Invert Y 1 | worker/replay6 | the same bytes (the changed file) | the warning (`NU_PCMOUSESENSE 8 (recorded 5), NU_PCMOUSEINVERT 1 (recorded -1)`); `IDENTICAL` on all 2747 frames (the route looks nowhere after Accept) |
| replay of replay5's recording (no note) | worker/replay6 | the same bytes | the "no note" line; `IDENTICAL` on all 1559 frames |
| recording (2749 frames), a screenshot before each key | worker/replay6, clang-cl exe under Wine, a copy of the prefix (`start --prefix`) | the same bytes; no Mappings.dat in the copy | the same header note |
| its replay, in the same copy | the same | the same bytes | `RESULT ... diffs=0 desyncs=0` on all 2749 frames, no warning; the log's `# the game's write of nuconfig.txt goes to the null device` |
| a replay of a copy whose note says `NU_PCMOUSESENSE=8 NU_PCMOUSEINVERT=1`, in the same copy | the same | the same bytes | the warning (`NU_PCMOUSESENSE 5 (recorded 8), NU_PCMOUSEINVERT -1 (recorded 1)`); `diffs=0 desyncs=0` on all 2749 frames |

## Real time and threads (replay3)

What could make a frame depend on more than the recording's input, and what the harness does about it:

| Source | Where | Reaches the game's state? | In a replay |
|---|---|---|---|
| The frame time | `NuFrameEnd`: `QueryPerformanceCounter` | yes: `FRAMETIME` and every timer | the fixed step (replay1) |
| The background loader thread | bgproc_pc.c, `LoadingScreenLoop_New` | yes: when a level's data is there | the foreground load, `multithreaded` 0 (replay1) |
| The music streams' threads | `SoundQueue::Run` and `GetStatus` | yes: a cutscene with streamed audio waits for the music's seek | settled (wine2) |
| The save status timer | saveload.c: `GetTickCount` | yes: `saveload_status` goes back to 1 a second after a load or a save, and the screens wait for it | the frames so far (replay3) |
| Device arrival | `WM_DEVICECHANGE` | yes: the rescan schedule | the recording's R lines (replay3) |
| Window focus | `WM_ACTIVATE`: `pc_app_active` | yes: an inactive window zeroes the pads and stops `NuFrameEnd`; `AllocateVoice` refuses | active in both modes (replay1) |
| The movie player | dsplay_bink.cpp: `QueryPerformanceCounter`, `cbPlayVideo` | yes: the callback reads the keyboard and the pads at the movie's pace | no movies (replay1) |
| The sample voices' DirectSound status | nusound.cpp: `SetVoice` (`GetStatus`: start the voice unless it plays), `UpdateVoices` (`GetStatus`: stop the one-shots that have ended, fade the loops held longer than their hold time by `timeGetTime`, with the measured `last_frame_time`) | no (below) | settled (replay4, below) |
| The sample loader thread | nusound.cpp: `PCSoundSampleWorker` loads and unloads the requested samples and sets each one's `valid_byte` | no: a sample not loaded yet only means that `NuSoundPlay*` plays nothing | left as it is |
| The PC frame timer | `PCDISPLAY::UpdateFrameTimer` | no: run once at start (`ResetFrameTimer`), and `frame_time`/`frame_rate` are never read | - |
| The time bars | nutimebar.c | no: a debug display | - |
| `NuTimeGetTime` | main.cpp, twice | no: the result is dropped | - |
| Input time stamps | - | none: the keyboard, the mouse and the joysticks are read with `GetDeviceState` (no buffered data, no time stamps); XInput's packet number isn't read | - |

**The voices can't change a frame.** The game reaches them only through `NuSoundPlay`, `NuSoundPlayPri`,
`NuSoundPlay3d`, `NuSoundPlay3dPri`, `NuSoundPlay3dLoopSfx`, `NuSoundStopSFX` and `NuSoundKillAllAudio`, which
return nothing; the voice table (`SoundVoiceManager.voices`), the samples' `valid_byte`, `PCSoundUpdateClock`
and the voice counters (`PCSoundStartedOneShotCount` and the others) are read nowhere outside nusound.cpp. A
voice's status decides which of the 64 voices are free, so whether a later sound is heard, never a value the
game's logic reads. The worker thread reads the dat's file tree (`NuDatGetFileInfo`, `NuFileGetCurrentDirectory`:
reads only) and writes only the samples' own fields and DirectSound buffers (the Linux shim's are `calloc`'d, not
the game's heap). The one value of the sound layer the game reads is the stereo streams' status
(`NuSoundGetStereoStreamStatus`: audio.c's music state machine, `MusicSeeking` for the cutscenes and soundmgr.cpp),
which wine2 settled; a stream's status changes only by its commands (a non-looping stream plays silence after
its end and stays "playing"), except on a read error. The replays below agree on every frame across Wine's
DirectSound and the Linux build's mixer (SDL's dummy driver), whose voices end at other times.

**Settled all the same (replay4).** The maintainer wanted the voices settled as a safety margin. While recording
or replaying, the status `SetVoice` and `UpdateVoices` read is the one a mixer in step with the fixed step would
give: `bh_voice_played` notes, at each `Play`, the frame clock (`bh_replay_ticks`: the frames so far at the fixed
step, in ms), the buffer and its length (`GetCaps`' bytes over `GetFormat`'s block size times `GetFrequency`); a
one-shot then plays for that length on the frame clock and has ended after it, a looping voice plays until it is
stopped, and a voice `AllocateVoice` has just given out has not started. The loops' hold time
(`PCSoundUpdateClock`, `timeGetTime` in `UpdateVoices`) runs on the frame clock too (`BH_REPLAY_TICKS`), and the
fade's `last_frame_time` was the fixed step already. So which voices are free, and so whether a later sound is
heard, no longer depends on the machine's speed, on Wine's DirectSound or the Linux build's mixer. The real
buffers still play as the mixer plays them: in a replay that runs faster than real time a one-shot can be stopped
before it has been heard to its end, and in one that runs slower it is stopped late (a muted test hears neither).
Without the harness's variables nothing changes, and the MSVC build doesn't see the seams. Still left as it is:
the sample loader thread (whether a sample is loaded when the game first plays it), which only decides whether a
sound is heard.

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

The experiment that showed it (replay1): port/replay/replay.c defined `rand()` and `srand()` in the Linux exe,
glibc's own (`random()`, `srandom()`) unless `BH_CRT_RAND=msvc`, which gave MSVC's (per thread, from 1). The Wine
recording (rec/whub1.bhr, which also has the level's opening cutscene) replayed on Linux:

| Linux replay of rec/whub1.bhr | First difference | Then |
|---|---|---|
| glibc's `rand()` (the default then) | frame 9435, `gui` | the debris seed too from 9440 on, every frame to the stop (9465) |
| `BH_CRT_RAND=msvc` | frame 9435, `gui` | `gui` alone for frames 9435-9472 (38 frames), then every state line the same up to the stop, 300 frames after the first difference (9735) |

With MSVC's `rand()` the random state never parted; with glibc's it parted in the first seconds of the fight.
The `gui` difference was another one, the same with either `rand()`: with `BH_REPLAY_GUI=1` on both builds, at
frame 9435 both opened the hint `Tooltip_GenHint1`, and the clang-cl exe also opened `Tooltip_ConstractToa` for
38 frames, which the Linux build never showed. replay1 guessed at a float difference in the camera or the
target maths; it was a bug in the Linux build (below).

(replay1's Linux runs of whub1 were on a private Xvfb with port/deps/run.sh and playgame's environment, as the
Linux lock was taken; the Linux recording replayed the same way a third time, identical.)

### Across the builds, replay2

**`rand()`.** The Linux build now has MSVC 7.1's `rand()` and `srand()` always (port/shim/crt.c: per thread,
from 1, 15 bits, as the original's LIBCMT; docs/linux.md 1.19), and the `BH_CRT_RAND` switch is gone.

**The construction prompt.** `BH_REPLAY_DEBUG` (above) puts beside the state line what the prompt depends on.
rec/whub1.bhr was gone with replay1's worktree, but rec/hub1.bhr (the Linux recording) shows the same thing: the
clang-cl exe opens `Tooltip_ConstractToa` at frame 7840 for 19 frames and the Linux build doesn't. With debug
lines on every frame, the two builds' replays of hub1 had the same `rand()` state, sine table, ease factors,
camera matrix (every bit of all 16 floats), target lists, ability target, the puzzle segment's flags and the
help state on every frame to 7839, and at 7840 too; at 7841 `ConstractPromptLocationActive` was 1 under Wine
and 0 on Linux. A temporary probe in `Help::Process` showed the Linux build taking the same branch, to
`AlternateFlashGuiWindows(Prompt_ConstractToa, NULL, ...)`, and the window still inactive after it: the flash's
`Activate` call wasn't reaching `GUIWindow::Activate`. support.cpp calls it through a stand-in class that
counts the destructor as one virtual slot, as MSVC does; the Itanium ABI of the Linux build gives it two, so
the call landed one slot early, on `ContainsRotRectPoint`. Every construction prompt was missing on Linux, in
play too, not only in replays. Fixed in the stand-in (and the same flaw in levelmgr.cpp's view of the
cut-scene manager), docs/linux.md 1.19. So no float difference was involved: none of the values above differed
by a bit.

| Replay (to the end, `BH_REPLAY_GUI=1`, `BH_REPLAY_DEBUG=1`) | Result |
|---|---|
| rec/hub1.bhr (Linux recording, 9142 frames) on the fixed Linux build against the clang-cl exe under Wine | identical: every state line, `gui` line and debug line on all 9142 frames |
| rec/hub1.bhr on the Linux build before the vtable fix, against the clang-cl exe | `gui` alone differs, on 57 frames: 7840-7858, 8986-9004 and 9054-9072, the three times the clang-cl exe shows the prompt (19 frames each); every other field and every debug line the same |
| rec/whub2.bhr (a new Wine recording, the clang-cl exe, 21870 frames) on the fixed Linux build, against the recording's own state lines | identical: `diffs=0` on all 21870 frames |

The hub1 replays differ from hub1's own state lines from frame 7447 on (the debris seed), as the recording
was made with glibc's `rand()`; that is the recording's build, not the replays'.

rec/whub2.bhr stands in for replay1's whub1 (whose file was lost with replay1's worktree): recorded with the
clang-cl exe under Wine (the `_MSC_VER` side, unchanged by the fix), by playgame: the title, New Game, Escape
on the save screen and Yes, the hub (walking, firing, the pause menu), the Zone Select room, Vezok's
Coastline, the Piraka Bluff portal shot, the level loaded, a fight (up to 7 creatures, the player hit three
times, 100 to 70), the pause menu, stop. The Linux build replays it with every state line the recording has:
the debris seed through the fight, the creatures, the GUI (`Tooltip_ConstractToa` at frame 20897 included).
The `rand()` state (`crand`) took 16154 values over the replay. (rec/ is build/scratch/replay2/rec/ in the
replay2 worktree; not committed. The Linux replays of whub2 and of hub1 ran on a private Xvfb with
port/deps/run.sh and playgame's environment; the plugin tests through playgame.)

### Music streams, wine2

After wine1's merge the Linux build replayed rec/whub2.bhr with a first difference at frame 20070 and rec/hub1.bhr
at 6507, both the second frame in Piraka Bluff: the recording's level intro had begun there and the replay's began
a frame later. Disabling wine1's race fix made whub2 pass once, which looked like a layout effect, but the build of
main itself passed hub1's level start here and failed whub2's (the same moment, the same values), and a build that
differed only in its debug line failed hub1's. `BH_REPLAY_DEBUG`'s line now has `mus=` (the
music's mode, preseek, current stream, play count, `SeekNotDone`, `fake_seeking`, and the status of stereo streams 0
and 1: 0 idle, 1 playing, 2 busy) and `pend=` (a pending cutscene: whether there is one, its sound id, streamed, the
fade timer and the preseek timeout as bits, `m_PreSeekFailed`). In the failing replay: frame 6506 ends with the
intro pending on stream 1's seek (`pend=1,58,1,...,41100000`, stream 1 busy), 6507 ends with stream 1 idle but the
cutscene still pending, and it starts in 6508; in a passing one the seek was done before 6507's
`CutSceneManager::Process` looked. The queue's thread runs in real time, so a seek's length in frames followed the
machine's load. The harness now settles the two queues (the table above): while recording or replaying, `GetStatus`
waits until the queue's thread has done every command sent to it (at most 5 s, with a line on stderr if not), so
the game always sees a thread that is never late, which is what the recordings mostly saw. docs/linux.md 1.20.

| Replay (`BH_REPLAY_GUI=1`, `BH_REPLAY_DEBUG` near the level start) | Result |
|---|---|
| rec/hub1.bhr, the Linux build of main bd564c15 (wine1's fix in) | first difference at 7447 (the expected one: the recording predates MSVC's `rand()`, above) |
| rec/whub2.bhr, the same exe | first difference at 20070 |
| rec/hub1.bhr, the same with the `mus=`/`pend=` fields added to the debug line | first difference at 6507 |
| rec/hub1.bhr, with the settled streams | first difference at 7447 (the intro at 6507 as recorded) |
| rec/whub2.bhr, with the settled streams | identical: `diffs=0` on all 21870 frames |
| rec/whub2.bhr, with the settled streams, a scratch build with `-ftrivial-auto-var-init=pattern` | identical: `diffs=0` on all 21870 frames |

### Pads and the clock, replay3

The builds of worker/replay3 (main 20248871 with the pads, the save clock and the `atexit` result; the Linux build
in `build-linux`, the clang-cl exe in `build-clang`, both with `BH_REPLAY` on). The Linux replays ran with
`tools/playgame run --linux` (a private Xvfb, the session's environment, no lock: the Linux session was taken), the
Wine ones with `tools/replay.py play --exe build-clang/Bionicle.exe`; `--after -1` throughout.

| Recording | Linux build | clang-cl exe under Wine | `replay.py compare` of the two logs |
|---|---|---|---|
| hub1 (version 1) | identical: `diffs=0 desyncs=0` on all 9142 frames | identical on all 9142 frames | identical: every state line the same |
| whub2 (version 1) | identical on all 21870 frames | identical on all 21870 frames | identical: every state line the same |
| pad1 (version 2, pads) | identical on all 5859 frames (`RESULT end-of-recording` from the `atexit` handler: the recording ends with Quit to Windows) | identical on all 5859 frames (the `atexit` result too) | identical: every state line the same |

pad1 was recorded on the Linux build with its virtual pads (`BH_PAD_FIFO`) through `tools/playgame --linux pad`,
from a script that steered with the state lines' positions (the hub's route from hub1's); 27739 X lines, 1404 J,
43 C, 17 E and 5 R, 112 KB compressed. Two things seen on the way: the left stick's x axis turns the player
(`GamePad->Turn`) and the right stick looks around (`FreeLookX`/`Y`), so the pads have no strafe; and each rescan
makes a new DirectInput device for a joystick that is already there (the J lines' IDs 0, 1, 2: three rescans after
it arrived), the game's own behaviour, which the recording keeps. The title ignored the pad's first button press,
at frame 441 (the rescan had found the pad at about 410); the next one, at about 1140, took.

### Sample voices and Mappings.dat, replay4

The Linux build of worker/replay4 (main dd7a6f86 with the sample voices settled and the Mappings.dat note), the
replays run with `tools/replay.py play --linux --run`, each next to main's Linux build of dd7a6f86 run the same way
just after it:

| Recording | worker/replay4 | main dd7a6f86 |
|---|---|---|
| hub1 | identical on all 9142 frames, 496 s | identical, 410 s |
| pad1 | identical on all 5859 frames, 360 s | identical, 346 s |
| whub2 | identical on all 21870 frames, 907 s (an earlier run: 1036 s) | identical, 644 s |

None warned about a Mappings.dat (playgame's run folders have none). The speed cost isn't settled: the machine's
load average was 16 to 25 throughout (other builds and replays), and worker/replay4's run went first in each pair,
so the wall times are no measure; that worker/replay4 was slower in all three pairs (+21 %, +4 %, +41 %) is worth a
CPU-time comparison on a quiet machine. By what the seams do it should be small: per frame `UpdateVoices`
compares 64 voices with the table (a lookup and a subtraction each), and each `Play` reads the buffer's caps,
format and frequency (three calls under the mixer's lock).

## The game's own recorder

`GameSystem::Initialise` (gamesys.cpp) takes a 0x54600-byte `PadRecBuffer` from the game's buffer when `RecMode`
is set, and with `RecMode` 2 reads `Test.Rec` into it; `BeginLevel` sets `RecActive`, `Process` counts
`RecIndx` (level frames, not paused), and `DebugSupport::Process` uses that count for `StepAtFrame` and
`ResetAtFrame`. Nothing on the PC reads pads from the buffer (`PadRecordInit`, main.cpp, calls an empty function),
so it isn't a replay here; `RecMode` is 0.
