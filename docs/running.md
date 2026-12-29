# Running the game

`tools/rungame` runs the original game (or any build of it) under Wine from a working
copy in `run/` (gitignored).

```sh
tools/rungame setup        # copy orig/game -> run/game and finish the install
tools/rungame              # play it (needs a display)
tools/rungame --headless=90 --keys "20:Escape 40:Return"   # Xvfb, screenshots in run/shots/
                                     # (keys are held 0.3 s; the game samples once a frame)
tools/rungame --headless=90 --sound  # headless but audible
tools/rungame --mute                 # play without sound
tools/rungame --display xwayland     # windowed on the running Xwayland (a Wayland desktop's)
```

`--display` puts a windowed run on an existing X session's display rather than the shell's `DISPLAY` (for
example the machine's own desktop when the shell runs in a remote desktop session). `--display xwayland` (or
its older name `kde`) picks the first running Xwayland server, a Wayland desktop session's; `--display :N`
takes any running X server. The auth file comes from the server's command line.

Headless runs are muted by default. The game plays into a temporary PipeWire null sink
(`pw-cli create-node`, picked by `PULSE_SINK`), so its sound code runs as usual but
nothing reaches the speakers; the sink is removed when the run ends. Without `pw-cli`,
Wine gets no sound server and the game has no audio device.

## What setup does

The MSI only lays down files. The InstallShield script finishes the install in two
steps, which `setup` repeats:

- **Music:** `Audio/Ogg2Wav.exe /recursive /quiet <Audio dir>` runs the bundled
  `oggdec.exe` on every `.ogg` under `_Music/` and `_Cutscenes/`, writing `.wgt` files
  (the extension the exe loads) and deleting the originals: 170 files.
- **Controller config:** the disc's per-language `files_<LANG>/nuconfig.txt` goes next to
  the exe. We use the UK one (`orig/nuconfig.txt`, saved by `tools/extract_orig.py`).

The intro movie is in `Movies/` itself (2026-12-23, route1): the MSI's Directory table installs its
`files_<languages>` folders into their parents (target `.`), and `tools/extract_orig.py` now does the same
after `msiextract`, which kept `Movies/files_EFIGSD/Bionicle_IntroV3_PC_1109.bik` where the game, asking for
`movies\Bionicle_IntroV3_PC_1109.bik`, never found it (docs/linux.md 1.14). Until then the original under
Wine went from the logo straight to the title; now it plays the intro (88 s) and the title comes at about
160 s. A tree extracted before: rerun `tools/extract_orig.py IMAGE` (it fixes an existing orig/game too)
and `tools/rungame setup`, or move the file up by hand in orig/game and run/game.

One game runs at a time: `tools/rungame` and `tools/hook.py --install` take a machine-wide
lock and exit 75 when it's held; `tools/gamelock` holds it across a hook install and its
run (see [parallel.md](parallel.md)). Neither runs from a worker workspace.

The game uses its own Wine prefix, `run/prefix`. Wine's builtin `d3d9`, `d3dx9_30`,
`dsound`, `dinput8` and `xinput1_1` are enough; the bundled DirectX redistributable
isn't needed.

## Headless runs

`--headless` runs the game in Xvfb (1024×768) inside a Wine **virtual desktop**, saving
a screenshot every 5 seconds to `run/shots/`. The virtual desktop is required: the game
switches to fullscreen at startup, Xvfb can't change display modes, and without the
desktop Direct3D device creation fails ("d3d device unavailable").

Rendering is software (Mesa llvmpipe through WineD3D). The original exe reaches the
**"Press any button" title screen at about 160 s** after the Eidos/TT logo (57 s), the intro
(88 s, since route1's install fix; before it, about 80 s), the legal screen and the loading
screen. About 28 s after the title its attract movie starts (the intro again). This is the baseline smoke test for modified builds (hook DLL).

### Video settings (`tools/gamesettings.py`, 2026-12-23)

Headless runs show the game as on period hardware: 1024x768 (the virtual desktop's size, so the
picture fills it), shader version 3.0, texture quality High, no antialiasing, 4:3. `tools/rungame`
(headless) and `tools/playgame` run `tools/gamesettings.py` before each start; it is idempotent
(`--check` reports, `--undo` takes everything back out) and makes the same three changes in
`run/prefix` for every exe:

- **`nuconfig.txt` in the user folder** (`drive_c/users/$USER/AppData/Local/EIDOS/BIONICLE
  Heroes/`). `PCLoadNuConfig` reads that copy first and falls back to the game folder's, the
  disc's (640x480, `NU_PCSHADERVER 0`, `NU_PCTEXQUALITY 0`). The written copy is the disc's
  with `NU_PCRESW/H 1024/768`, `NU_PCSHADERVER 4` and `NU_PCTEXQUALITY 1`. Shader version 0 is
  neither "auto" (-1) nor a model: `PCInitGraphicsCaps` then falls back to shader model 1 with
  software vertex processing, which is what every run had before (video menu: 640x480, 1.1, Low).
  Texture quality 1 loads the `hr_` (high-resolution) character definitions. The game rewrites
  this file only when the video options are accepted with a change (or with shader version -1).
- **The GPU Wine reports** (`HKCU\Software\Wine\Direct3D`: `VideoPciVendorID` 0x10de,
  `VideoPciDeviceID` 0x0092, `VideoMemorySize` 256): a GeForce 7800 GT. `PCDetectGpuVendor`
  looks NVIDIA cards up in `pc_gpu_table` (0x0090-0x0095 are "NVIDIA Other", feature bits 0x43);
  for any other vendor `PCDetectHardwareFeatures` turns off shadow maps, depth textures and the
  extra render targets. Wine accepts only ids from its own GPU list (it logs "Invalid GPU
  override" and ignores the 7800 GTX's 0x0091).
- **Microsoft's `d3dx9_30.dll`** in `drive_c/windows/syswow64` with `HKCU\Software\Wine\
  DllOverrides` `d3dx9_30=native,builtin`, taken with `cabextract` from the game's own DirectX
  redistributable (`run/game/DirectX_9c_Runtime_aug/Apr2006_d3dx9_30_x86.cab`; on Windows the
  installer's DirectX setup installs it). The game compiles its generated HLSL at run time
  (`D3DXCompileShader` in `PCShaderCreateD3DShaders`); Wine's builtin d3dx9_30 fails the shader
  model 2.0 and 3.0 programs, and then no 3D is drawn at all (only the HUD, the menus and the
  day/night tint): seen with shader versions 2.0 and 3.0.

With these the player's Toa shows, third person at the bottom left, as in real PC screenshots
(collected during the work in a local scratch folder, not in the tree); with the shipped settings it never did, for the original or
ours. The original's hub runs at 45-63 fps at 1024x768 against 35-44 with the shipped settings
(Wine's fps trace; shader model 1 with software vertex processing is the slower path under
WineD3D), ours about 5% slower than the original; the level is up about 2 s after the last boot key.

Log: `run/game.log`. Wine debug channels go through `WINEDEBUG`, e.g.
`WINEDEBUG=err+all,warn+d3d tools/rungame --headless=20`.

## Interactive sessions (`tools/playgame`, 2026-12-23)

`tools/playgame` keeps the game running headless between commands, so an agent can play it a step
at a time: press keys, look at a screenshot, decide, press more.

```sh
tools/playgame start [--exe build/Bionicle.exe] [--prefix DIR] [--plugins DIR] [--wait [--detach]] [--sound] [--timeout MIN] [-- ARGS]
tools/playgame wait 90                 # wait (returns early if the game exits or crashes)
tools/playgame shot title              # run/play/title.png (prints the path)
tools/playgame key Return              # one key, held 0.3 s (key Return 0.8 holds longer)
tools/playgame keys "Return wait:4 Down Return"   # in order, 0.5 s apart (--gap); KEY:HOLD
tools/playgame hold "Up Left" 2        # several keys held together for 2 s (walk and turn);
                                       # mouse1..mouse5 are mouse buttons: hold "Down mouse1" 3
tools/playgame down Up / up Up         # press or release and leave it so
tools/playgame mouse rel 40 0 5        # mouse look: 5 relative moves; also move X Y,
                                       # click [BUTTON] [HOLD], down B, up B
tools/playgame log                     # the game's log (Wine noise filtered), the port's port.log and any crash
tools/playgame status                  # running or not, uptime, crash
tools/playgame stop                    # always: kills only its own wineserver, frees the lock (and cancels your detached starts)
```

- **One session at a time, under the game lock.** `start` exits 75 when another run holds it
  (`--wait` queues). A supervisor process holds the lock for the session's life and tears the
  session down on `stop`, when the game exits or crashes, or after `--timeout` minutes (default
  120), so a forgotten session doesn't block other runs for long. Don't wrap it in
  `tools/gamelock`. Always `stop` when done.
- **A queued start lives as long as its command (replay4, 2026-12-24).** With `--wait` the supervisor queues for
  the lock only while the `start` command that asked for it still waits. Killed or interrupted while queued
  (Ctrl-C, `timeout`, its agent's shell gone), `start` starts nothing later: an interrupted one tells its
  supervisor and prints `playgame: start interrupted (SIGINT): the supervisor (pid N) gave up before it had the
  lock: no session started`; a killed one's supervisor sees its parent gone within a second and gives up; and a
  `start` whose own caller (the shell or tool that ran it) has ended stops waiting as if interrupted. Either
  way supervisor.log and `status` say `gave up: the start that queued this session (pid N) was gone|interrupted
  before the lock was free; no session started`. A session that had the lock already goes on (the message says
  so): `stop` it. Before this the supervisor stayed queued and took the lock when it freed: plugv2's killed start
  ran the Linux build idle at the title for 80 minutes, holding the Linux lock, while s64b's start queued behind
  it. The queue itself is unchanged (a blocking `flock`; a one-second timer checks the parent). Tested with a
  private lock folder (`BH_LOCK_DIR`): SIGKILL, SIGTERM, SIGINT and `timeout` on a queued `start --linux --wait`,
  and a start whose shell ended, then the lock freed: no session, the lock free; a start that kept waiting got its
  session as before; the same for a Wine start in a stand-in tree.
- **A detached start outlives its caller (`--detach`, replay5, 2026-12-24).** For a script that queues a session
  and returns: `start --detach` (it implies `--wait`) goes on in the background, in a process session of its own
  (stdin `/dev/null`, its output appended to the session folder's `start.log`), and the command returns as soon as
  the background start says where it is, exit 0: `started: ...` when the lock was free, else `queued: ...` (behind
  the folder's session or another start, or its supervisor waiting for the lock, with the lock's holder), then
  `playgame: detached: the start (pid N) waits by itself ...`. If the background start fails first (a missing
  exe), its error and its status are the command's. The background start is the start `--wait` would be, with no
  caller to watch: it and its supervisor keep waiting after the calling shell has exited (as every queued start
  did before replay4) and start the session when its turn comes; it holds the folder's `.start.lock` meanwhile, so
  another start in the folder waits behind it as behind any start. `status` shows it while it waits (`queued: a
  detached start (pid N, owner O) waits ...`); `stop` cancels it (its owner's: below), or `kill N` (TERM, INT or
  HUP: its supervisor gives up, as above). The session it starts is like any other: drive it and `stop` it. The
  default, without `--detach`, stays the one above. Tested with a private lock folder and session folder: behind a held Linux lock, `start --linux
  --detach` from a shell that then exited returned `queued` in about a second, the start and its supervisor waited
  on and the session started when the lock freed; killed while queued, nothing started; with the lock free it
  returned `started`; behind a session of the same folder it returned `queued: behind the Linux session ...` and
  started once that session was stopped; a missing exe gave the error and status 1; the default `start --wait`
  from an exiting shell still gave up. The Wine path the same in a stand-in tree (queued, then past the lock; or
  cancelled).
- **`stop` cancels your own detached starts (replay6, 2026-12-25).** Before it stops the session, `stop` cancels
  the caller's own detached starts that still wait in the session folder (the same owner: `PLAYGAME_OWNER`, as for
  sessions; each one's note, `detached.PID.json`), so none of them starts a session after the stop. Each gets
  SIGTERM, ends as an interrupted start, and `stop` says what it did: `cancelled: the detached start (pid N, owner
  O, queued Ts for the Linux session): the supervisor (pid M) gave up before it had the lock: no session started`
  (or `nothing was started`, when it waited behind the folder's session; or, when it had the lock already, that its
  session goes on, which is then the session `stop` ends). Another owner's detached starts are never cancelled,
  `--force` or not: `stop` names them (`not cancelling the detached start (pid N) of O: not yours ...`) and leaves
  them waiting. Then the session as before; a `stop` that cancelled one of yours leaves another owner's session
  alone without an error (exit 0). Tested with a private lock folder and session folder: behind a held Linux lock,
  `stop` by the owner cancelled the queued start (its supervisor gave up; nothing started when the lock freed);
  `stop` by another owner refused (exit 0), the start still queued and its session started when the lock freed,
  and the owner's `stop` then stopped that running session as before; with the owner's session running and a
  detached start behind it, `stop` cancelled the start and then stopped the session (no second session); with
  another owner's session running, `stop` cancelled the start and left that session alone. The Wine path the same
  in a stand-in tree (cancelled; refused, then past the lock).
- **Sessions have owners (2026-12-23).** `start` records `$PLAYGAME_OWNER`, else the caller's working
  directory, and `status` shows it. `stop` refuses a live session someone else started unless `--force`
  (only for an abandoned one), and `start` exits 75 while another session runs, or with `--wait`
  queues until it has ended (fixed 2026-12-24: `--wait` used to exit 75 too when the other session
  ran from the same session folder, as every Wine session does; starts in one folder now take turns
  on its `.start.lock`). Agents set `PLAYGAME_OWNER` to their unit's name. Before this, any `stop` ended whatever session was running:
  it ended look1's and, while testing this fix, clang2's.
- **Per-workspace defaults (devex2, 2026-12-24).** With the working directory inside a `tools/workspace.py`
  worktree (`<tree>-worktrees/NAME`, the main tree's playgame or the worktree's own), `PLAYGAME_OWNER` defaults
  to the workspace's name and, for `--linux`, `BH_PLAY_DIR` to that worktree's `build/scratch/NAME/play-linux`,
  unless they are set; `start` and `run` print the defaults they took (`workspace NAME: defaults ...`). So in a
  workspace `tools/playgame start --linux --wait` needs neither variable; tools that drive playgame (smoke_linux.py,
  replay.py, playboot.py) see the same session. In the main tree, or outside any tree, nothing changed: the
  owner is the working directory and the Linux session folder `run/play-linux`. A session started from a
  workspace before this (owned by its working directory) can still be stopped from there without the variable.
- **Headless only.** Each session has its own Xvfb (1024x768) and the Wine virtual desktop, as
  `rungame --headless`, and the video settings above: the game fills the screen at 1024x768.
  Muted by default (a PipeWire null sink); `--sound` plays aloud.
- **From a workspace too:** the game always runs from the main tree's `run/game` with the shared
  prefix `run/prefix`; `--exe` takes any build (default: the original, `run/game/Bionicle.exe`).
  A build runs as a copy (with its map) in `run/play/exe/`, so rebuilding during a session is
  safe; running the build in place, a relink would kill the game silently (seen once).
  With the original, a hook DLL in `run/game` is loaded as with rungame; with another exe it is
  not (and `start` logs a warning: move it aside for standalone runs).
- **Another prefix (`--prefix DIR`, wine1, 2026-12-24):** for a test that must write into the prefix
  (a save game, a changed nuconfig.txt), run with a copy of it: `cp -a run/prefix DIR` (about 543 MB;
  DIR in a scratch folder; best while no Wine session runs, or the copy keeps that session's crash-debugger
  registry values), then `start --prefix DIR`. Everything the session does to a prefix
  (tools/gamesettings.py, the crash debugger's registry values, `wineserver -k`) then happens in DIR;
  session.json records it (`prefix`), and `stop` uses it. The rest is as always: run/game, run/play, the
  game lock. Without `--prefix` (or with run/prefix itself) nothing changes. Delete the copy afterwards.
- **Files:** `run/play/`: `session.json` (state), `game.log`, `port.log` (a port build's own lines: below),
  `crash.txt`, `supervisor.log`, and the screenshots (`shot NAME`; a name with a `/` is a path).
- **The port's lines: port.log (winlog1, 2026-12-25).** Under `explorer /desktop` the game has no standard
  handles, so what an exe writes to stderr reaches no file (game.log gets only what Wine itself writes). A Wine
  session sets `BH_LOG_FILE` to `run/play/port.log` (as its `Z:\...` path, in supervisor.log; a new file each
  session, in place of any `BH_LOG_FILE` of the caller's), the port builds (build-clang's exe) append their own lines
  to it, and `log` prints its last LINES lines after game.log's, under `--- the port's lines (...)`. The original
  and the MSVC exe write none. See "The port's log file" below.
- **Crashes come back as text.** For the session's life the prefix's AeDebug debugger is
  `cmd /c winedbg --auto %ld %ld >> run/play/crash.txt` and Wine's crash dialog is off
  (`HKCU\Software\Wine\WineDbg\ShowCrashDialog=0`); both are put back on teardown (the dialog
  value removed, the debugger back to `winedbg --auto %ld %ld`). `log` shows the exception, the
  registers, winedbg's backtrace and a **stack scan**: the code addresses among the 24 stack
  words winedbg dumps, resolved against the exe's map file (`build/Bionicle.map`). Our builds
  omit frame pointers, so winedbg's own backtrace usually stops after a frame or two; the scan
  is the useful part. (`winedbg --file CMDS PID EVENT` for a longer dump fails under Wine 11
  with "Can't attach process: error 5".)
- **Input timing.** The game samples the keyboard once a frame through DirectInput; keys are
  held 0.3 s by default so a slow frame doesn't miss them. Under heavy machine load (software
  rendering) give menus a few seconds between keys and check with `shot`.
- **Timeline (original exe, idle machine):** the title ("Press any button") at about 160 s after
  the logo and the intro (route1's install fix; 80 s before it); Return opens the main menu. Under load the movies run slower (our exe reached
  the title at 240 s with the load average at 46). `shot` before pressing: a Return during the
  title's attract movie is a different screen than at the title.

### Known: a black screen at a level change (wine1, 2026-12-24)

Now and then the game goes black when a level change starts (the hub's portal to Piraka Bluff in every case
seen) and stays black: the CPU stays busy, Escape does nothing, the level never comes. The cause is a race in
the game's own code (below), seen directly in run m4; it does not depend on PipeWire or on recording the
session's sink (runs below).

- **What happens.** `DownloadManager::ProcessEvenWhenPaused` (src/game/download.cpp) queues a background
  download with `BGProc = bgPostRequest(BGDo, BGAck, ...)`. `bgPostRequest` (bgproc_pc.c) wakes the loader
  thread with `SetEvent` before it returns, and the loader's `BGDo` and `BGAck` set `BGProc = NULL` when the
  job is done. When the loader finishes the job before the main thread gets back from `SetEvent`, the main
  thread then stores the stale pointer, and nothing clears it again. Nothing shows at first (no further
  background download is queued); at the next level change `MainLevelLoop` (main.cpp) waits for
  `QuitLevelNow && BGProc == NULL` for ever: the hub keeps running and drawing under the full fade
  (`DAT_0065173c` = 1.0, the front end's `ChangingLevel` set, `LevelManager.FadeOutLevelNow` set), the loader
  thread idles in `WaitForSingleObject(bg_event)`, and the level is never loaded. Under Wine, `SetEvent` is a
  server call and the woken loader can run first, the more so when llvmpipe keeps every core busy. Each
  download is a draw (the hub queues one every minute or so, and more while moving about), so the longer the
  session has been in the hub, the likelier the next portal hangs. How often it loses on Windows is not known.
- **Telling it** from a running session without stopping it: `TheDownloadManager` (0x64ce84) +0x40c0 `BGProc`
  non-NULL while `bg_active` (0x34c428c) is NULL and `BGInfo.BGAction` (+0x40e4) is 0 for more than a few
  seconds means the race is lost and the next portal will hang. `tools/winpeek` reads them
  (ReadProcessMemory through the session's wineserver, no debugger; `tools/winpeek/build.sh` in the dev shell
  builds build/winpeek/peek.exe):
  `WINEPREFIX=run/prefix wine build/winpeek/peek.exe 130 *64ce84+40c0 34c428c *64ce84+40e4` (130: the game's
  Windows pid, as `winedbg`'s `info process` lists it; `-n COUNT -i MS` samples repeatedly), with the
  software-GPU variables tools/playgame sets (`LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe`, and
  `VK_DRIVER_FILES`/`VK_ICD_FILENAMES` set to the x86_64 lavapipe) in its environment, as for anything under
  Wine. The addresses are the original's; our MSVC build's are in build/Bionicle.map (`TheDownloadManager`
  0x2f7ce28 at the time of writing).
- **Don't attach winedbg to a session you want to keep:** under Wine 11's wow64, `winedbg` `attach` (for
  `bt all`) injects a break-in thread that faults at 0xfff40d6c, and the game dies when winedbg detaches.
- **Workarounds.** (1) In a test that must reach a level, read `BGProc` before shooting the portal (above)
  and restart the session if it is stuck; spending less time in the hub (fewer downloads) makes it rarer,
  not impossible (m4 lost it 35 s in). tools/portal.py does this (below); in wine2's four sessions the
  original lost the race in every one, three times at the 13th download 23 s into the hub (the same stale
  pointer, 0x4d48a48, as m4), so on a loaded machine a restart seldom helps.
  (2) Out: the original's `NOBGLOAD` argument (`multithreaded = 0`: the jobs would run at the end of the
  frame on the main thread, after the store), given with the whole default list, since any argument
  replaces it (docs/linux.md 1.18): `tools/playgame start -- _noconsole newstatus path .\ Hints DFS
  bionicle.dat mouse music fmv attractfmv cfgc noambsfx stream_ext .wgt NOBGLOAD`. Tried by wine2: the
  original crashes in the intro (a read of 0x8 at 0x56587a: the request list is still NULL before
  `bgProcInit`, the null read the replay harness steps around, docs/replay.md). (3) Recording a session
  (sound1's `pw-record` of its own null sink) needs nothing special: it is not the cause.
- **Runs** (wine1; each its own `start --wait` session, the boot by screens as tools/smoke.py's, play3's route
  to the portal finished by a screenshot-guided approach until the shoot icon shows, fire, a screenshot every
  2-10 s and the game's CPU until the level shows or 4 minutes pass; build/scratch/wine1/piraka.py, runs/,
  not in the tree). "Hub" is the time from the boot's last key to the shot; "fire to level" the first lit
  frame after the black (the level's intro cut-scene).

  | Run | Condition | Result | Fire to level | Hub | `BGProc` stuck before firing |
  |---|---|---|---|---|---|
  | x0 | original, muted (route by hand) | black screen, 4 min | - | 259 s | not read |
  | m1 | original, muted | black screen, 4 min | - | 329 s | not read |
  | m2 | original, muted | missed the portal 3 times | - | 296 s | no |
  | r1 | original, muted + pw-record | level | 11 s | 57 s | no |
  | m3 | original, muted | level | 18 s | 59 s | no |
  | r2 | original, muted + pw-record | level | 19 s | 84 s | no |
  | o1 | ours (MSVC build), muted | level | 19 s | 59 s | not read |
  | m4 | original, muted | black screen, 4 min | - | 92 s | yes, 35 s after the boot |
  | r3 | original, muted + pw-record | level | 19 s | 56 s | no |
  | o2 | ours (MSVC build), muted | level | 18 s | 54 s | no |

  Counts: the original muted, 4 entries (m2 never got in), 3 black screens; the original recorded, 3 entries,
  none; ours, 2 entries, none. Every load took 11-19 s from the shot to the level's first lit frame. m4 was
  the prediction: its poller saw `BGProc` stuck (0x4d48a48, with the loader idle in `bgThreadMain`'s
  `WaitForSingleObject` and `BGAction` 0) 35 s into the hub, so it went to the portal at
  once; the shot gave the black screen, and through it `QuitLevelNow` was 1, the fade 1.0 and `BGProc`
  still the stale pointer, while the main thread went on drawing frames (`NuRndrSwapScreen` to `d3dPresent`)
  at 350-700% CPU with llvmpipe. Recording made no difference: its three entries loaded, as did the muted m3
  and both of ours, all with `BGProc` clear before the shot (o1 unread). In a black screen the fade goes straight to black; a good load shows the
  white vortex (mean brightness 0.85) for about 6 s first. x0 to m3 ran before main 5ec12b11 (playgame's
  software-GPU variables), r2 to o2 after, with the variables checked in the game's environment; the
  rasterizer is the same llvmpipe in both. `BGProc` was not read in x0 or m1 (the poller came later; winedbg's
  attach ended both sessions) nor in o1 (the original's addresses).
- **The port builds** don't have it any more (docs/linux.md 1.20).

### Portal check (`tools/portal.py`, wine2, 2026-12-24)

wine1's route as a tool: each entry is a session of its own, booted, kept in the hub for a while, walked to
Piraka Bluff's portal and shot into it, with a verdict per entry and `BGProc` read all along.

```sh
tools/portal.py [--entries N] [--hub-wait 30,330,90] [--exe EXE] [--out DIR]   # Wine (default: the original)
tools/portal.py --linux [--exe build-linux/bionicle] [--race] ...               # the Linux build
tools/portal.py --linux --after-lit 40 ...      # then 40 s of shots: the level's opening cut-scene
```

- **The route:** `playgame start --wait` (the game lock, or the Linux lock with `--linux`), the boot by screens
  (tools/smoke.py's `boot_by_screens`: anchored on the title music, each key checked on a screenshot; the save
  screen cancelled with Escape, Up, Yes, Return, never Return on a slot), the hub wait at the spawn (`--hub-wait`:
  seconds, one value or a list cycled over the entries; default 30), wine1's walk (play3's route), then a visual
  servo: turn the portal's blue glow to the middle and step in until the "Piraka Bluff" caption shows (its white
  text's box, no reference image), then small turns until the shoot icon shows under it; the shot (mouse1). When
  the walk has drifted and no glow is in sight the servo turns a full circle looking for it; when it still finds
  no icon under the caption, the session is restarted ("lost", not an entry). After the shot a screenshot every
  2 s with the game's CPU load: dark then lit is the level; dark for `--watch` seconds (240) is a black screen
  (the last shot kept as black.png); never dark in 40 s is a miss (two more approaches). Then `playgame stop`.
  Under Wine it checks afterwards that the prefix's save folder holds nuconfig.txt alone. The same route works
  on Linux (the mouse turns differ a little; the servo takes the rest).
- **`--after-lit SECS`** (s64f): once the level shows, a screenshot every 2 s for SECS seconds before the stop
  (after-NNN.png in the entry's folder): Piraka Bluff's opening cut-scene, which plays at the level's entry. The
  environment passes through to the game, so `BH_DAT_CHECK=FILE tools/portal.py --linux --after-lit 40` checks
  the level's loads (its cutscenes, docs/64bit.md 5) while the cut-scene is filmed.
- **`BGProc`:** under Wine through tools/winpeek (`build/winpeek/peek.exe`, this tree's or the main one's:
  `tools/winpeek/build.sh`), with the original's addresses or the exe's map file (playgame copies it beside the
  exe: build/Bionicle.map, build-clang/Bionicle.map); on Linux from `/proc/PID/mem` with build-linux/bionicle.map's
  addresses plus the exe's load address (the build is PIE since s64c; added by portal1); not on an x86_64 exe
  (`--exe build-linux64/bionicle`, s64n: the offsets are the 32-bit builds', so those entries go unchecked) (no
  debugger, no port change: the tool makes itself a child subreaper, `PR_SET_CHILD_SUBREAPER`, so
  the supervisor that `playgame start` leaves behind is reparented to it and the game is its descendant, which
  Yama's `ptrace_scope` 1 allows). Also `BGRequestsPosted` (downloads posted). Stuck is wine1's definition: `BGProc`
  non-NULL with `BGAction` 0 and the loader's `bg_active` NULL (where the map has it; the MSVC map lacks statics)
  in 3 samples running (every 4 s under Wine, 2 s on Linux).
- **The workaround** (Chris's choice for the original): when `BGProc` is stuck in the hub wait or at the portal,
  the entry says so and the session is restarted instead of entering (`--restarts`, default 3, shared with
  "lost"); `--enter-stuck` enters anyway, to see the hang.
- **`--race`** (Linux only): the game runs with `BH_TEST_SETEVENT_WAIT=BGWorkToDo` (port/shim/sync.c, docs/linux.md
  1.20): every download the hub's `DownloadManager` posts is done before the post returns, the order that
  loses the race, and the entries go in whatever `BGProc` says. The switch holds the main thread while the
  loader works, and the walk itself sets off a long download a few seconds in (the switch's 10 s cap runs out),
  so the timed walk falls short and ends at Vezok's Coastline's portal: the fixed build has not reached Piraka
  Bluff with `--race` yet (the runs below; a walk steered by the Toa's position would fix it). A build without
  the fix: configure a scratch tree with `-DCMAKE_C_FLAGS=-DBH_NO_BGPROC_FIX -DCMAKE_CXX_FLAGS=-DBH_NO_BGPROC_FIX`
  (for example `cmake -S . -B build-linux-nofix -G Ninja --toolchain cmake/clang-linux-i686.cmake ...`; playgame
  finds build/deps beside it) and give `--exe build-linux-nofix/bionicle`.
- **Output:** one line per entry and a summary on stdout; OUT (default build/scratch/portal/TIME) gets a folder
  per entry (run.log, peek.log or mem.log, the boot screens, the route's and the servo's shots, lit.png or
  black.png). Exit status 0 when every entry loaded, 1 on a black screen, 2 when an entry never got in. Set
  `PLAYGAME_OWNER` and, with `--linux`, `BH_PLAY_DIR`.
- **Runs** (wine2, 2026-12-24; build/scratch/wine2/portal/, not in the tree). "Hub" is the time from the boot's
  last key to the shot, "shot to level" the first lit frame after the black; `BGProc` sampled every 4 s under
  Wine, 2 s on Linux; "busy" is a sample with a job in hand (`BGProc` set while the loader works on it), never
  three running; "downloads" are those posted while sampled, the new level's own included (`BGRequestsPosted`
  is 12 when the hub starts, so the 13th is the hub's first). The Linux series and the Wine series ran side by
  side (12 cores, each game at 400-900% CPU with llvmpipe). The original's "o1" is one entry that never went
  in: stuck in all four sessions (`--restarts 3`), so the series was stopped there.

  | Run | Build | Hub wait | Result | Shot to level | Hub | `BGProc` |
  |---|---|---|---|---|---|---|
  | t1 | original | 30 s | level | 19 s | 79 s | clear (24 samples) |
  | c1 | clang-cl exe, Wine | 30 s | level | 19 s | 78 s | clear (24 samples) |
  | c2 | clang-cl exe, Wine | 330 s | level | 14 s | 386 s | clear (98 samples, 1 busy) |
  | c3 | clang-cl exe, Wine | 90 s | level | 18 s | 135 s | clear (38 samples) |
  | c4 | clang-cl exe, Wine | 240 s | level | 12 s | 285 s | clear (73 samples, 1 busy) |
  | c5 | clang-cl exe, Wine | 60 s | level | 24 s | 106 s | clear (32 samples, 1 busy) |
  | c6 | clang-cl exe, Wine | 180 s | level | 9 s | 225 s | clear (58 samples) |
  | lt | Linux build | 30 s | level | 19 s | 75 s | clear (48 samples, 21 downloads) |
  | l1 | Linux build | 30 s | level | 18 s | 76 s | clear (48 samples, 1 busy, 21 downloads) |
  | l2 | Linux build | 330 s | level | 19 s | 376 s | clear (198 samples, 1 busy, 28 downloads) |
  | l3 | Linux build | 90 s | level | 19 s | 135 s | clear (78 samples, 22 downloads) |
  | l4 | Linux build | 240 s | level | 19 s | 287 s | clear (154 samples, 26 downloads) |
  | l5 | Linux build | 60 s | level | 19 s | 106 s | clear (63 samples, 21 downloads) |
  | l6 | Linux build | 180 s | level | 19 s | 233 s | clear (126 samples, 27 downloads) |
  | o1 | original | 260 s | not entered: stuck, restarted | - | - | stuck 23 s into the hub (0x4d48a48, download 13) |
  | o1-r1 | original | 260 s | not entered: stuck, restarted | - | - | stuck 23 s into the hub (0x4d48a48, download 13) |
  | o1-r2 | original | 260 s | not entered: stuck, restarted | - | - | stuck 113 s into the hub (0x4d48c98, download 15) |
  | o1-r3 | original | 260 s | not entered: stuck (3 restarts: the entry given up) | - | - | stuck 23 s into the hub (0x4d48a48, download 13) |
  | oe | original, `--enter-stuck` | 60 s | black screen, 4 min, CPU 389% | - | 107 s | stuck 23 s into the hub (0x4d489e8, download 13) |
  | on | original, `NOBGLOAD` (the whole default list) | - | crashed in the intro (read of 0x8 at 0x56587a) | - | - | - |
  | rn1 | Linux build without the fix, `--race` | 30 s | black screen, 4 min, CPU 556% | - | 76 s | stuck 22 s into the hub (0x7395578, download 13) |
  | rn2 | Linux build without the fix, `--race` | 60 s | black screen, 4 min, CPU 895% | - | 108 s | stuck 24 s into the hub (0x6df77d8, download 13) |
  | rf1 | Linux build, `--race` | 30 s | missed the portal 3 times (the walk drifted to Vezok's Coastline) | - | - | clear (208 samples, 5 busy, 5 more downloads) |
  | rf2 | Linux build, `--race` | 60 s | lost (the same drift: the switch held the main thread through a long download as the walk began; restart stopped) | - | - | clear (5 busy, 2 more downloads) |
  | rf3 | Linux build, `--race` (a trial portal.py that began the walk with the loader idle) | 60 s | lost (the walk set off the long download 4 s in; restart stopped) | - | - | clear (5 busy, 3 more downloads) |

  Counts: the clang-cl exe loaded the level 6 times in 6 and the Linux build 7 in 7 (lt, l1-l6), hub waits
  30-330 s, with `BGProc` never stuck in over 1,000 samples; the busy samples are the job in hand, which
  wine1's fix now stores before the post. The original lost the race in five sessions of six, always early
  in the hub (four times at the hub's first download, 23 s in, once at its third, 113 s in), and the tool saw
  it before the portal each time; the one of them sent in anyway (oe) went black, as wine1's m4 did, and t1,
  where it held, loaded. With the race switch the Linux build without the fix lost at the hub's first download
  both times (rn1, rn2) and went black; the fixed build kept `BGProc` clear through every download the switch
  delayed (10 in rf1-rf3), but its walk fell short each time (above), so with the switch it has no level
  entry yet.

### Known: player 1 is the device that takes the title (play5, 2026-12-24)

The device that presses a button at "Press any button" is player 1 until it goes away (docs/linux.md 1.21).
The keyboard always drives the menus, but it drives the Toa only when it is player 1. So when a pad
(`playgame pad --linux`) took the title, in the hub and the levels the keys do nothing, and the credits
ignore Escape and Return and end on the pad's buttons. Escape still opens the pause menu. After
`pad detach`, Escape (the keyboard's Start) makes the keyboard player 1, so pause, Resume, and the keys work.
With the keyboard as player 1, Escape ends the credits and Return does not, as in the original. All of this is
the original game's own code. To play with the keys, take the title with Return.

### The Linux build (`playgame --linux`, L4, 2026-12-23)

The same commands drive the native Linux build (docs/linux.md), with `--linux` on each of them
(before or after the command name). Build it first (docs/linux.md 4.1: `port/deps/build.sh`, cmake,
ninja).

```sh
tools/playgame start --linux [--exe build-linux/bionicle] [--deps build/deps] [--wait] [--sound] [--saves DIR]
tools/playgame key --linux Return      # or: tools/playgame --linux key Return
tools/playgame shot --linux hub        # run/play-linux/hub.png
tools/playgame pad --linux attach      # a virtual gamepad (L5); pad press 0 a, pad axis 0 leftx -32768 ...
tools/playgame stop --linux
```

- **Its own lock, not the game lock.** A Linux session shares nothing with the Wine runs (no
  prefix, no wineserver, no writes to run/game), so it takes the `linux` lock beside the game lock
  (`$XDG_RUNTIME_DIR/biheroes-locks/linux`): one Linux session at a time on the machine, which
  keeps the load predictable, while Wine runs go on. `start` exits 75 if another Linux session
  runs (`--wait` queues). A command without `--linux` always means the Wine session, so an agent
  can't send keys to the wrong game, and `stop --linux` can only end the Linux session. Owners
  as for Wine sessions: `start` records `$PLAYGAME_OWNER` (else the working directory), and
  `stop --linux` refuses another owner's live session unless `--force`.
- **What it runs:** a copy of the exe (default: this tree's `build-linux/bionicle`) in
  `run/play-linux/exe/`, with the libraries of the exe's tree (`build/deps` beside its
  `build-linux`, build/deps64 beside the x86_64 build attempt's `build-linux64`, or `--deps`): lavapipe for Vulkan, DXVK's SDL3 window system, on a private Xvfb
  at the game's resolution. The game folder is the main tree's `run/game`, read only
  (`BH_GAME_DIR`); every write goes to the session folder: `user/` (`BH_USER_DIR`: nuconfig.txt,
  Mappings.dat, the save folder) and `cwd/` (the current directory), both emptied at each start,
  and DXVK's log. `BH_PLAY_DIR` moves the session folder (workers: their scratch folder; set it for
  every command, or in a workspace let the default, `build/scratch/NAME/play-linux`, apply).
- **Shader caches (2026-12-27):** DXVK's and Mesa's (`DXVK_SHADER_CACHE_PATH`, `MESA_SHADER_CACHE_DIR`:
  never `~/.cache`) are shared by every Linux session and run, of every worktree, in the main tree's
  `run/shader-cache/` (`dxvk/`, `mesa/`), and kept. A level's first frame then finds its pipelines
  compiled: from nothing, on lavapipe, it takes seconds (3.7 s at Stronghold2's start), long enough to
  change what a timed cutscene does (docs/linux.md 1.26), and every run used to start from nothing in its
  own folder. DXVK's cache is the one that shortens those frames (Mesa's alone doesn't). Mesa's is safe
  to share (a file for each entry, written whole); DXVK appends to its two files without a lock, so one
  game at a time uses the shared DXVK cache (`run/shader-cache/dxvk.lock`), and a game started while
  another has it gets a copy of it in its folder's `dxvk-cache/`, replaced at each start and never copied
  back (run.log or supervisor.log says which). `--cold-cache` (`start --linux`, `run --linux`) or `BH_COLD_CACHE=1`: empty caches of the
  game's own, in its folder's `cold-cache/`, emptied at each start, for a test of the cold case (a
  first start on a new machine). Caches from before, in the session and run folders (`*.dxvk.bin`,
  `mesa-cache/`), are no longer read; delete them when you like.
- **Settings as the Wine runs:** user/'s nuconfig.txt is run/game's with tools/gamesettings.py's
  values (1024x768, shader version 3.0, High textures; `BH_NUCONFIG=FILE` gives another file), and
  DXVK reports the Wine runs' GPU, a GeForce 7800 GT (`d3d9.customVendorId`/`customDeviceId` in the
  session's dxvk.conf; without an NVIDIA card in pc_gpu_table the game turns off shadow maps, depth
  textures and the extra render targets).
- **No saves:** the session sets `BH_NO_SAVES=1`, so the port sends writes of `savegame.bin` and
  `code.bin` to /dev/null (a slipped key on the save screen saves nothing; refusing the `fopen`
  would crash the game, which writes through the result unchecked).
- **Saves, for a save test only (`--saves DIR`, L5):** the session runs as a user's install would:
  no `BH_USER_DIR`, no `BH_NO_SAVES`, and `XDG_DATA_HOME`/`XDG_CONFIG_HOME`/`XDG_CACHE_HOME` set to
  DIR/data, DIR/config and DIR/cache, so the user folder is `DIR/data/EIDOS/BIONICLE Heroes/` and
  is kept between sessions (saves, Mappings.dat, nuconfig.txt). No nuconfig.txt is written for it:
  on a first run the port seeds one itself (docs/linux.md 1.17), so the game runs at the installer's
  640x480 until it is changed in the options. DIR must be a scratch folder; never the main tree's.
  Never save under Wine: the Wine prefix's save folder must stay empty.
- **Gamepads (`pad`, L5):** the session's `pads` FIFO (`BH_PAD_FIFO`) takes lines for SDL's virtual
  joysticks (port/sdl/pads.c): `attach [NAME]` (a gamepad: an XInput pad to the game; NAME one
  word), `attachjoy VID PID AXES BUTTONS HATS [NAME]` (a DirectInput joystick), `detach N`,
  `button N B 0|1` (a b x y back guide start leftstick rightstick leftshoulder rightshoulder up down
  left right, or an index), `axis N A VALUE` (leftx lefty rightx righty lefttrigger righttrigger, or
  an index; SDL's -32768..32767, y down), `hat N I MASK` (SDL's bits: 1 up, 2 right, 4 down, 8
  left); `pad press N B [SECS]` presses and releases a button. N counts attaches from 0 in the
  session, detached ones included. The game rescans 2 s after a plug event; the pad that presses a
  button at "Press any button" is player 1 (docs/linux.md 1.17). `BH_PAD_LOG=1` (set before
  `start`) logs every pad state change to game.log.
- **Never aloud:** SDL's dummy audio driver; `--sound` (unlike the Wine mode's) records instead,
  with SDL's disk driver: `audio.raw` in the session folder (interleaved stereo 32-bit floats at
  44.1 kHz, in real time: about 350 KB/s, so only for short sessions), as port/deps/run.sh does.
- **Focus:** Xvfb has no window manager, and SDL takes keys only after its window has had the
  focus: the supervisor moves the pointer into the window and focuses it once it shows, and each
  key press focuses it again (xdotool `windowfocus`). The exclusive mouse follows the pointer and
  puts it back in the window's middle near an edge (docs/linux.md 1.16), so `mouse rel` turns the
  camera without limit.
- **Crashes:** the port prints the signal, the faulting address and a backtrace to game.log (the exe's
  code addresses relative to where it loaded, since the Linux build is a PIE; a library's as
  `name+offset`, port/shim/log.c); when the game dies of a signal the supervisor writes crash.txt with
  the exe's addresses resolved by `llvm-symbolizer` against the copy (it has its debug
  information), and `log`/`status` show it. No core files (the limit is 0).
- **Level changes (lvlog1):** game.log gets `bh-port: level:` lines when a vortex jump starts, when
  ChangeLevel accepts or refuses a level (and which of its checks refused it), when a jump ends, when a shot
  at a portal does nothing (not in its select spline facing the door) and when LoadLevel loads a level: a few
  lines per level change, none per frame (docs/linux.md 1.24). The clang-cl exe writes the same lines to its
  stderr, which a Wine session's game.log doesn't get (playgame starts the game through `explorer /desktop`,
  which passes it no standard handles), and to `BH_LOG_FILE`: a Wine session's port.log (winlog1; "The port's
  log file").
- **Frame rate:** game.log gets the event pump's rate every 30 s (`BH_FPS_LOG=30`: `frames:
  N/s`); the hub runs at 17-37 frames a second on lavapipe on a 12-core test machine (the menus' and
  movies' lines count their own loops). With it, each frame of a second or more gets `long frame: MS ms at S s`;
  `BH_FPS_LOG_LONG_MS=MS` sets that threshold (docs/linux.md 1.28 counted frames of 100 ms and more).
- **Shader compiles at a load's end:** each level's load ends with `shader compiles: waited MS ms at the end of the
  load`, the wait for DXVK's background pipeline compiles (port/deps' DXVK patch; `BH_SHADER_WAIT_MS` sets its
  limit, 0 turns it off; docs/linux.md 1.27). On lavapipe it is 0 ms: the level's first frame waits for lavapipe's
  own draw-time compiles instead.
- **The shader precompile (precomp1):** the Linux builds record every pipeline state each level draws with in the
  user folder's `shaders/LEVEL.txt` (`BH_SHADER_RECORD_DIR=DIR`: in DIR instead), and at each later load of the
  level draw them once off-screen behind the loading screen, before the wait above, so the driver compiles them
  then and not in the first frames: game.log's `shader precompile: LEVEL: N states (...) in MS ms (...)`, or
  `no record of LEVEL yet` on a first visit (docs/linux.md 1.28). `BH_SHADER_PRECOMPILE=0` turns it off (no
  recording either); `BH_SHADER_PRECOMPILE_DEBUG=1` logs counts every 5 s and each item that fails. A
  `playgame run --linux` has a fresh user folder each time, so it records but never precompiles unless
  `BH_SHADER_RECORD_DIR` names a folder that keeps the records (the replays and smoke routes pass with and
  without one). With `--cold-cache` the precompile takes 8 to 14 s at a level's load on lavapipe; with the warm
  shared caches about a second (the replays: 0.8 to 1.6 s).
- **The loaders' check:** with `BH_DAT_CHECK=FILE` (passed through like the rest of the
  environment) the port builds check each `.dat` index they open, each font, each native texture,
  each 'ANI4' animation (`A`) and version 2 animation (`B`), each scene's pointer blocks (`K`, `D`, `P`),
  each light set (`R`), each cutscene (`U`), each hierarchical object (`G`, the `.hgp` models) and each scene's
  converted records (`S`, with the scene buffer's room left after them; `disp N` for a scene with display scenes,
  which no shipped file has: they are converted too, their records counted by kind, `ds`, `item`, `clipobj`,
  `specobj`, `sortpri`, `dlistp`, `dlist`, `rstate`, `gstate`, `gcall`, `dlset`, `dlsetp`, and tools/dispscene.py
  tests them on made-up scenes, docs/64bit.md 5, step 9d) against the
  original's in-place load and append a dump of it to FILE, each
  ending `OK` or `FAIL`, and list every file the game opens or loads whole (`O`, `L`; docs/64bit.md
  5, step 5). With `BH_DAT_CHECK_LOAD=KINDS` too (`bsa`, `rtl`, `cu2`, `hgp`, `nup`, separated by commas) the game
  loads every file of those kinds in bionicle.dat through its loaders once the dat is open (`cu2`: the
  `.cu2` files and every cutscene_cu2.pak's items; `hgp`: the `.hgp` files and every pak's `.hgp` item, through
  the converter only, without the materials, textures and buffers, which need the renderer; `nup`: every scene's
  name table and the seven kinds of record the readers convert, without textures and buffers, and a count of its
  display scenes, `DISP` blocks), checking each, and
  exits: a test mode (`tools/playgame run --linux` passes it through).
- **Timeline (idle machine):** the long Eidos/TT logo (57 s; Return skips it only in a window
  counted in loop iterations, which on Linux closes about 7 s in: docs/linux.md 1.15), the intro (88 s; in `Movies/` since route1, as under Wine; the port also
  looks in `Movies/files_EFIGSD`, where older extractions left it), the legal screen, then the title
  about 10 s after the intro. New Game: the save screen (Down selects Cancel), the cancel prompt (Up
  selects Yes), and the hub is up a few seconds later.

### One run of the Linux build (`playgame run --linux`, devex2, 2026-12-24)

For a short check, or a replay driven by environment variables, without a session to start and stop:

```sh
tools/playgame run --linux [--exe build-linux/bionicle] [--timeout 600] [--out DIR] [--plugins DIR] [--route FILE] [--saves DIR] [-- ARGS]
BH_REPLAY_PLAY=$PWD/rec.bhr BH_REPLAY_LOG=$PWD/rec.log tools/playgame run --linux --timeout 1500
```

It runs the exe once with a Linux session's environment (the same nuconfig.txt and dxvk.conf GPU, SDL's dummy
audio, `BH_NO_SAVES`, lavapipe, the libraries of the exe's tree or `--deps`) on a private Xvfb of its own, until
the game exits or `--timeout` seconds pass (default 600; the game is stopped with SIGTERM, then SIGKILL),
prints the last `--lines` lines of the log (default 20) and the exit status, and leaves nothing running. Its
exit status is the game's own, 124 when the timeout stopped it, 128+N when the game died of signal N (crash.txt
then has the symbolized backtrace, as for a session), 2 when it could not start. Everything else in the
environment passes through to the game (`BH_REPLAY_*`, `BH_NUCONFIG`, `BH_FPS_LOG` ...).

Its folder is `--out DIR`, default `run/` inside the Linux session folder (`$BH_PLAY_DIR/run/`, in a workspace
`build/scratch/NAME/play-linux/run/`): game.log, crash.txt, run.log (what the run did), dxvk.conf, DXVK's log,
a copy of the exe in `exe/`, and `user/` and `cwd/`, emptied at each run (the shader caches are the shared
ones of "Shader caches" above, or with `--cold-cache` its own). A run
shares nothing with a session: its own folder, display and exe copy, and run/game only read. So it takes no
lock, Linux or game, and may run while a Linux or Wine session runs (yours or another agent's); count it as
one of your games all the same. Two runs in one folder are refused (exit 75): give the second its own `--out`.
It replaces the per-unit `xr.sh` scripts (port/deps/run.sh with playgame's environment) of replay1 and replay2;
port/deps/run.sh stays for its screenshots at fixed times.

**Saves allowed (`--saves DIR`, portal1, 2026-12-24).** A run doesn't save (`BH_NO_SAVES`); with `--saves DIR` it
saves as `start --linux --saves DIR` does: the user folder in DIR's XDG folders (`DIR/data/EIDOS/BIONICLE
Heroes/`), kept between runs, so one run can save a New Game and the next Load it. A first run writes the runs'
nuconfig.txt there; later runs use the one they find (its resolution sizes the Xvfb). DIR is a scratch folder of
your own, never the Wine prefix. Tested: a route that saved a New Game in slot 1 with one run and a route that
loaded it with the next.

**Driven like a session (`--route FILE`, replay4, 2026-12-24).** A run plays a route of playgame commands, so a
test that needs keys, the mouse, screenshots or pads doesn't wait for the Linux lock:

```sh
tools/playgame run --linux --timeout 300 --route route.txt          # shots in the run's folder
BH_REPLAY_RECORD=$PWD/rec.bhr tools/playgame run --linux --route route.txt   # a recording, no session
tools/replay.py record --linux --run --route route.txt rec.bhr      # the same through replay.py
```

```
# route.txt: one playgame command a line, as for tools/replay.py record --route
wait 60
shot title
key Return
wait 4
shot menu
keys "Down Up"
hold "Up Left" 2
mouse rel 40 0 5
pad attach
wait 3
pad press 0 a
```

The lines are checked before the game starts (a line that isn't `key`, `keys`, `hold`, `down`, `up`, `mouse`,
`shot`, `wait` or `pad`, or has bad arguments, exits 2 with its line number; a leading `tools/playgame` and
`--linux` are allowed). They run in order on the run's display, each printed with the seconds since the start;
the game's window gets the focus as in a session, `pad` lines go to the run's own pads FIFO (`BH_PAD_FIFO`; the
game opens it a few seconds in, so `wait` before the first), shots land in the run's folder (`NAME.png`; a name
with a `/` is a path), and `wait` returns early if the game ends. After the last line the game is stopped. Exit
status: 0 the route ran to its end (the game's own status if the game exited during the last line, a final long
`wait` for a recording with `BH_REPLAY_END`); 3 a line failed (an xdotool error, a pad line before the game opened
the FIFO) or the game exited before the last line; 124 the timeout; 128+N a crash. Without `--route` a run is as
before (no pads FIFO, no window focus). The MCP server's `playgame_run` takes `route` as a list of lines and
returns the route's screenshots. Tested: a recording made through `record --run --route` (the title, Return, the
main menu, keys, a pad attached and moved, the mouse; 1110 frames) replayed `IDENTICAL` with `play --run`; a bad
line, the timeout and a pad line before the game was up gave 2, 124 and 3.

### Smoke route on Linux (`tools/smoke_linux.py`, L4)

`tools/smoke_linux.py [--exe build-linux/bionicle] [--out build/smoke-linux] [--ref DIR]` plays
tools/smoke.py's route (imported: the same steps, checkpoints and schedule, judged by `smoke.check()`)
through `playgame --linux`, and compares each checkpoint with the references (default this tree's
build/smoke-ref, as smoke.py; the original under Wine). Since route1 (2026-12-23) the boot is smoke.py's
`boot_by_screens` (the movies play out, the keys at fixed times after the title music, which a
`MusicWatch` on run/game's music folder sees this session's game open, each key checked from a
screenshot) and the route keeps smoke.py's schedule, so the checkpoints meet the day/night cycle in the
references' phase and the colour and hue checks apply as under Wine. Set `BH_PLAY_DIR` to a folder of your
own (the session's files). OUT gets the screenshots, steps.log, music.log, results.txt (pass, fail or
not reached per checkpoint, and the phase line) and cmp/NAME.png (Linux left, reference right). About
10 minutes. The port's mouse turns differ from Wine's for the same moves (the half turn before the shop
lands tens of degrees apart), so `FACE` matters more here.

**Missing references are refused at once (lvlog1, 2026-12-25).** Without the references (each checkpoint's
screenshot and the boot's `boot-*.png`, the 22 files `smoke.py --update-ref` writes) the boot can't tell its
screens apart, and its recovery once opened New Game's save screen, so every checkpoint failed after 10
minutes (portal1, s64d: a fresh workspace had no build/smoke-ref). Now smoke_linux.py checks them first and,
if any is missing, starts nothing and exits 2 with what is missing and how to get it: `--ref DIR`, the main
tree's build/smoke-ref (named in the message), which `tools/workspace.py create` links into each new workspace
and `tools/workspace.py link-ref` into an older one (docs/parallel.md).

### The title check (`tools/title_linux.py`, s64m, 2026-12-28)

`tools/title_linux.py [--exe build-linux64/bionicle] [--out build/title-linux] [--ref DIR] [--wait] [--movies]`
boots a Linux exe (default the x86_64 build's) to the title in one `playgame start --linux` session and checks that
the title draws, and not black: the x86_64 title once drew black (docs/64bit.md 5, steps 9b and 10; a fade that read the
front end at cl's offsets). The game gets its default command line less `fmv attractfmv`, as `--level` does, so the
intro movies don't play (`--movies`: the full boot). The title's music is the anchor, as for the smoke route's boot
(a `MusicWatch` on run/game's music folder); 6, 7 and 8 s after it three screenshots, then the session stops. A
screenshot passes if its mean gray is at least 0.06 and its standard deviation at least 0.02 (lit, not flat) and the
logo's region ("BIONICLE HEROES", the top of the 320x240 reduction) matches the reference's by normalised
cross-correlation, which ignores brightness and contrast (ImageMagick's NCC distortion at most 0.3: the title over
the hub at other times of day and camera angles scores 0.02 to 0.20, the intro movie's frames and a black screen
0.38 to 0.50). The check passes if one of the three does. The reference is smoke.py's `17-title.png` in --ref
(default this tree's build/smoke-ref, the original under Wine; missing: refused, exit 2). OUT gets the screenshots,
cmp.png (the best left, the reference right), steps.log, music.log and results.txt; exit 0 pass, 1 fail (or no title
music in time), 2 refused. Set `PLAYGAME_OWNER` and `BH_PLAY_DIR` as for any Linux session; `--wait` queues for the
Linux lock. About 15 s once the lock is free (about 160 s with `--movies`, the music 150 s after the start). `tools/verify_merge.py` runs it on
build-linux64/bionicle (`title64`, after building it) when build-linux64 is configured, and says it skipped it
otherwise.

### Key table and package (L5)

- `tools/diktable.py [--nuconfig FILE] [--mappings FILE]` checks port/shim/dinput.c's SDL-to-DIK
  table against SDL's scancode names and the game's key names, and that every key the built-in
  keyboard configurations (and the given nuconfig.txt or Mappings.dat) bind can be pressed; it
  prints `DIKTABLE PASS` or the failures (docs/linux.md 1.17).
- `port/package/package.sh [OUT]` (in the dev shell, after building build-linux) makes
  build/package/bionicle-heroes-linux-i686/ and its .tar.xz: the exe, its libraries and licences,
  the `bionicle-heroes` launcher and a README (docs/linux.md 7), stripped, with the debug information
  in OUT.debug/ beside it and each ELF's glibc needs in OUT.glibc.txt. On a system whose loader isn't at
  /lib/ld-linux.so.2 (NixOS, for one), try it by starting the exe through the store's loader on a private
  Xvfb. It ships DXVK's and vkd3d's licence files from port/deps/build.sh's clones in build/deps/src; a copied
  build/deps has no src/, and package.sh then stops at once and says to run `port/deps/build.sh licenses`
  (the three files alone, about 30 KB, at the pinned commits, hash-checked, into build/deps/licenses).

### Release build and other distributions (rel1)

The release build needs glibc 2.31 at most (docs/linux.md 4.5; its licences: docs/release.md):

```sh
port/deps/sysroot.sh                                       # build/sysroot/debian11-i386 (Docker; BH_HOST_NETWORK=1: host network)
BH_DEPS=build/deps-rel BH_SYSROOT=build/sysroot/debian11-i386 port/deps/build.sh
cmake -S . -B build-linux-rel -G Ninja --toolchain cmake/clang-linux-i686-release.cmake
ninja -C build-linux-rel -j2
port/package/package.sh --release                          # build/package-rel/; fails above glibc 2.31
```

The x86_64 package: `port/deps/sysroot.sh --arch amd64`, `BH_ARCH=x86_64 BH_DEPS=build/deps64-rel
BH_SYSROOT=build/sysroot/debian11-amd64 port/deps/build.sh`, `cmake/clang-linux-x86_64-release.cmake` into
build-linux64-rel, `port/package/package.sh --release --arch x86_64`. Without Nix, `tools/bh package [--arch
x86_64]` makes either in a container (docs/linux.md 4.6).

`port/package/distrotest.sh` runs a package on another distribution in Docker (no network, the
distribution's own libraries of the package's architecture, a private Xvfb from the store, the game folder read
only, a scratch HOME): `image DIST` once (debian11, debian12, debian13, ubuntu2404, fedora45 for the i686 package;
the same with `-x86_64`, debian13-x86_64 and so on, for the x86_64 one; on Docker's default network, or with
BH_HOST_NETWORK=1 the host's, where the default one has no DNS, as for sysroot.sh), then `start DIST PKG GAME OUT` (GAME a game
folder, or a disc image: the launcher installs from it), `shot DIST NAME` (OUT/NAME.png), `key DIST KEY`, `stop
DIST`. The game runs windowed with SDL's dummy audio and
lavapipe, its window in the 1024x768 screen's top left corner. From the title: Return
(main menu), Return (New Game: the save screen), Escape (the cancel prompt), Up (Yes: the chosen item
blinks), Return (the hub). OUT is the container's HOME, so saves made there stay in OUT; a save copied into
OUT/home/.local/share/EIDOS/BIONICLE Heroes/ before `start` shows in Load Game (title: Return, Down, Return,
Return on the slot, Up for Yes on Confirm Load, Return, Return on the autosave notice).

### Replays (`tools/replay.py`, replay1, 2026-12-24)

Reference recordings to replay: tests/replays/ ([README](../tests/replays/README.md)).
Both port builds record and replay sessions (docs/replay.md): `tools/replay.py record [--linux] [--exe EXE] OUT`
starts a playgame session that records the keyboard, the mouse and the pads at a fixed step (drive it with playgame, then
`playgame stop`), `tools/replay.py play [--linux] [--exe EXE] OUT` replays it and reports the first frame whose
state line differs, and `tools/replay.py compare A B` compares two recordings or replay logs. `record --linux --run
--route FILE OUT` records in one `playgame run --linux --route` (replay4): no session and no lock. A recording or a
replay skips the movies (the title comes about 50 s after the start), loads in the foreground, and saves nothing:
no save game, no Mappings.dat (replay5), no nuconfig.txt (replay6) is written into the user folder (or the Wine
prefix). The recording's header notes the user folder's Mappings.dat and nuconfig.txt's settings that change play
(the mouse's sensitivity and Invert Y, widescreen), and a replay warns where this machine's differ
(docs/replay.md, "nuconfig.txt"). Without `BH_REPLAY_RECORD`/`BH_REPLAY_PLAY` the game is as before.

Since replay2: `BH_REPLAY_DEBUG=A-B` (or `1`, every frame) adds a `# dbg` line per frame with the C library's
`rand()` state, the camera matrix, the target list and the ability target, the construction prompt's state
(docs/replay.md), which `compare` compares too. `tools/replay.py test-plugins [--linux] [--exe EXE] --plugins DIR
REC` is the plugin test (docs/plugins.md 7.4): on a `BH_PLUGINS=ON` exe it replays REC without plugins and with
DIR's halve-damage and event-logger (`sdk/stage.sh TARGET DIR halve-damage event-logger`), checks plugins.log and
that the state lines differ only in the player's health after the first hit, and exits 3 on a difference. For
example, on Linux:

```sh
sdk/stage.sh i686-unknown-linux-gnu build/scratch/me/plugins-linux halve-damage event-logger
BH_PLAY_DIR=$PWD/build/scratch/me/play tools/replay.py test-plugins --linux --exe build-linux-plug/bionicle \
    --plugins build/scratch/me/plugins-linux build/scratch/me/hub1.bhr
```

Since plugv2 (2026-12-24): with test-api staged too (and gui-demo and gui-mod, whose script `sdk/stage.sh` makes
from the dat: `BH_DAT=/path/to/bionicle.dat`), a third replay runs test-api, event-logger, gui-demo and gui-mod
and checks test-api's lines (docs/plugins.md 7.4): stale creature and shootable handles, text drawn, the level's
shootables found by name, its cancelling filter (the base run's first hit on the player takes no health in this
one), its deliberate panic disabling only it while event-logger logs on, and gui-mod's title-screen script
calling gui-demo's action. Each replay loads its own copy of the plugins (OUT/pass2, OUT/pass3, each with its
plugins.log). `--run` (with `--linux`, for `play` and `test-plugins` too) replays with one `playgame run --linux`
each instead of a session, so the replays don't wait for another unit's Linux session:

```sh
BH_DAT=$PWD/run/game/bionicle.dat sdk/stage.sh i686-unknown-linux-gnu build/scratch/me/plugins-linux \
    halve-damage event-logger test-api gui-demo gui-mod
BH_PLAY_DIR=$PWD/build/scratch/me/play tools/replay.py test-plugins --linux --run --exe build-linux-plug/bionicle \
    --work build/scratch/me/replay --plugins build/scratch/me/plugins-linux tests/replays/hub1.bhr.xz
```

Data mods and the file trace: `BH_FILE_TRACE=1` logs every file the game asks for to plugins.log ("host: file
PATH", and the loose file when a mod's `data/` has it); `tools/datfile.py list [PATTERN]` and `extract --out DIR
PATH...` list and copy files out of `bionicle.dat` (docs/plugins.md 6).

Data mods without plugins (s64q, 2026-12-28): with its dat open the game reads no loose file (`NuFileOpen` looks
only in the dat), so a mod's `data/` reaches only a `BH_PLUGINS=ON` exe. For the original and the MSVC exe under
Wine, or any build without plugins, `tools/datfile.py patch --out DIR/bionicle.dat PATH=FILE...` writes a copy of the
dat (830 MB: delete it after) in which PATH holds FILE, and the game's own `path` switch, after `--level`, points it
at DIR, which holds the copy and links to the game folder's `Audio` and `Movies`:

```
mkdir -p build/scratch/me/g && ln -s "$PWD/run/game/Audio" "$PWD/run/game/Movies" build/scratch/me/g/
tools/datfile.py patch --out build/scratch/me/g/bionicle.dat bionicle.cfgc=build/scratch/me/bionicle.cfgc
tools/playgame start --wait --exe build/Bionicle.exe --level Water1 -- path 'Z:\path\to\build\scratch\me\g'
tools/playgame run --linux --level Water1 -- path /path/to/build/scratch/me/g
```

The folder must be an absolute path (`NuFileReldirFix` folds a leading `..\` away) of at most 63 characters (the
game copies it into a 64-byte `app_path`; a longer one overruns it). Under Wine, `WINEDEBUG=-all,trace+file`
before playgame shows the game opening `...\G\BIONICLE.DAT`.

A cutscene list that names a scene in an older layout crashes the game, the original as well (s64q; docs/64bit.md,
step 15). 61 of the dat's 251 scenes (.nup) have material records of 176 bytes where the PC reads 0x214 a material:
51 in `Levels\TestArea\cutscene_assets\` (among them the scenes of five cutscenes VFX keys name: `MUZZ_BLUE_ELEC`,
`ice_beamflash`, `electric_surround`, `green2_spikes`, `star_green`, and `BROOTAKA_SWORD`'s, whose shipped line
names no scene); the others are in `Levels\TestArea\`'s other folders, `Levels\MountainTest\`,
`Levels\Mountain3_All\` and a weapon's `broken_export\`, none of them a level's own folder. A material set whose
count doesn't fit its block (16 bytes, then 0x214 a material) is one. With two materials the second is read from the
blocks that follow, and its render list is 0xffffffff from them: `CUTSCENE "MUZZ_BLUE_ELEC" "MUZZ_BLUE_ELEC.cu2" ""
"MUZZ_BLUE_ELEC.gsc"` in bionicle.cfgc's list faults every build at Water1's loading screen (the port builds in
`NuRndrItem`, the original and the MSVC exe in `NuTexSetMtl`, drawing that material).

### Plugins (`BH_PLUGINS=ON`, plugv0, 2026-12-23)

Writing one: the SDK guide, [sdk/README.md](../sdk/README.md).

The port builds configured with `-DBH_PLUGINS=ON` load plugins (docs/plugins.md 4.10). `sdk/stage.sh TARGET OUT`
builds the example plugins and lays them out as folders (`OUT/hello/plugin.toml` with `hello.dll` or
`libhello.so`); `BH_PLUGIN_DIR` points the game at such a folder. playgame's `--plugins DIR` (devex2,
2026-12-24; `start` and `run`) sets it, under Wine as the `Z:\...` path Wine needs, and refuses an exe without
the plugin host:

```sh
sdk/stage.sh i686-pc-windows-gnu build/scratch/me/plugins-win
tools/playgame start --exe build-clang-plug/Bionicle.exe --plugins build/scratch/me/plugins-win
sdk/stage.sh i686-unknown-linux-gnu build/scratch/me/plugins-linux
tools/playgame start --linux --exe build-linux-plug/bionicle --plugins build/scratch/me/plugins-linux
```

By hand it is the variable, which playgame passes through: `BH_PLUGIN_DIR=$PWD/build/scratch/me/plugins-linux`
for the Linux build, and under Wine your Wine prefix's `Z:` path of the folder (`Z:` is `/`:
`BH_PLUGIN_DIR="Z:$(echo $PWD/build/scratch/me/plugins-win | tr / '\\')"`).

Without `BH_PLUGIN_DIR` the game looks in the user folder's `plugins/` and beside the exe, and writes `plugins.log`
in the user folder (under Wine `run/prefix/drive_c/users/$USER/AppData/Local/EIDOS/BIONICLE Heroes/`, on Linux
`$BH_PLAY_DIR/user/EIDOS/BIONICLE Heroes/`). With the variable, `plugins.log` goes into that folder, so a test
writes nothing into run/game or the shared prefix. On Linux its lines are in playgame's game.log too
(`plugins: ...`). The hello plugin draws "Hello from Rust: frame N in frontend_hub" at the top left, on a
translucent box, on the title and in the hub; hello-panic panics at frame 100 and a red line at the bottom left
says it was disabled. `BH_NO_PLUGINS=1` loads none.

Since v1 (ABI 0.2, plugv1, 2026-12-24; docs/plugins.md 4.11) the examples include halve-damage (the player takes
half of each hit; a green line above the hearts counts them) and event-logger (level, creature and damage events at
the top right, and in plugins.log). Stage them by name: `sdk/stage.sh TARGET OUT halve-damage event-logger`; each
folder gets the example's `config.toml`. A plugin's settings can be overridden without touching its folder, in
`plugin-config/<id>.toml` next to plugins.log (with `BH_PLUGIN_DIR`, inside that folder):

```sh
mkdir -p build/scratch/me/plugins-linux/plugin-config
printf 'percent = 25\n' > build/scratch/me/plugins-linux/plugin-config/halve-damage.toml
```

plugins.log then lists the load order, each plugin's config keys, who subscribes to which hook, and the conflicts
("conflict: ..." lines, with a summary). The quickest damage to test against is the first level, Piraka Bluff:
its crabs attack as soon as the Toa walks in. From the hub's spawn: hold Up through the Zone Select corridor (about
12 s), then Up+Right and Up to Vezok's Coastline's Zone Details; the hex gates beyond are Smugglers Cove and
Shattered Wreck (locked), and the blue portal to their left is Piraka Bluff. Face it until the shoot icon shows
under its caption and hold the fire button: the level loads in about 20 s. Mouse turns settle over a second or two
(the camera eases), so screenshot after a short wait.

### Test aids (`BH_TEST_CHEATS`, cheat1, 2026-12-25)

**For testing only.** To get a play-test past fights it can't win yet (the first level's crab swarms kill a Toa in
8-10 s while Hewkii builds for 12-16 s), or to a level's end and its save, the port builds (the Linux build and
build-clang's exe; not the original or the MSVC exe) turn on some of the original's own debug flags from the
environment, as the maintainer decided (docs/decisions.md, "Testing"): the game's own code, HUD included, then
does the rest.

```sh
BH_TEST_CHEATS=invincible,unlock tools/playgame start --linux --wait --saves build/scratch/me/saves
tools/playgame start --linux --wait --cheats invincible      # the same through playgame (start and run)
```

| Aid | The game's flag (GenFlagLists) | What it does |
|---|---|---|
| `invincible` | `NoPlayerDeath` (`Game.GenFlags[2]`; the debug GUI's "GOD MODE") | no Toa dies: `FPSPlayer::SetHealth` fills the health again when a hit would take it to 0. Hits still take health (the hearts go down, then back to full) |
| `hero` | `PermGoldMode` (`GenFlags[0x44]`) | hero mode all the time, in the hub too: `ProcessGoldMode` keeps the invulnerability time up, so no hit takes health at all; the Toa is gold (gold hearts, the hero music), and the gold constructions can be built, which a normal game allows only in hero mode |
| `unlock` | `UnlockLevels` (`GenFlags[0x78]`) | every level counts as unlocked (`Profile::GetLevelUnlocked`): the hub's zones open, their unlock cutscenes play when the Toa walks past, and the hub has all six Toa |
| `alltoa` | `AllToa` (`GenFlags[5]`) | all six Toa from a level's start (`FPSPlayer::Process` gives each its mask), and the Piraka unlocked (from the code; not tried in a game yet) |
| `finish` | `AutoComplete` (`GenFlags[0xa8]`) | every level finishes by itself 2 s into it, through the game's own end of a level: the ranking, the level-complete screen with its stats and unlocks, the autosave (below). Not in the hub |

- **Read once, at start:** `NuMain` calls `bh_test_aids_start` (port/testaids/testaids.cpp) after `SetOverrides`,
  which sets each flag with `GameSystem::SetGenFlag`, as the original's command line does for an argument
  `SetFlag_NAME` (or a bare flag name). Words are separated by commas or spaces, in any case; an unknown one is
  left out with a line saying so. Unset, empty or `0`: nothing changes.
- **The log** (stderr: game.log on Linux; port.log in a Wine session, `BH_LOG_FILE`) says which aids are on:
  `bh-test-cheats: test aids on, for testing only (BH_TEST_CHEATS=invincible):` and a line for each.
- **Never in recordings or replays:** with `BH_REPLAY_RECORD` or `BH_REPLAY_PLAY` set the game refuses the aids
  (`bh-test-cheats: BH_TEST_CHEATS=... refused: BH_REPLAY_RECORD is set ...`) and runs without them;
  `playgame --cheats` refuses to start then.
- **No saves while they are on:** the flags themselves are not saved, but what they let a test do would be (a
  level finished without dying, the hub's unlock cutscenes marked as played under `unlock`), so `saveloadASSave`
  sends both slot files to the null device, as a replay does (`BH_TEST_AIDS_SAVE_PATH`), and makes no new slot
  folder. Loads work as always: load a hub save (a copy, with `--saves DIR`) and test from there. The game still
  shows its "saving" messages.
- **`saves`, to test the saves themselves** (the save at a level's end, then Load Game showing that progress): the
  word `saves` in the list (`BH_TEST_CHEATS=invincible,saves`, `--cheats invincible,saves`) is not an aid, it lets
  the game write its saves as normal while the aids are on. The progress in them was made with the aids, so use it
  **only with a private save folder** (`start --linux --saves DIR`, a copy), never the one you play from. The log
  says which: `bh-test-cheats: saves: the game writes its saves as normal ...` or `saves go to the null device ...`.
- **`finish`, the end of a level** (cheat2): the original's own debug flag `AutoComplete`. While it is on,
  `GameSystem::Process` (0x450a80) sets the one-shot flag `LevelComplete` (`GenFlags[0x4b]`, the debug menu's
  "LevelComplete") once the level has run 2 s (`Game.LevelTime`) and no front end is up (the hub has one, so
  never there). `LevelManager::LevelComplete` (0x46fe40) then answers yes, as it does when the Toa walks into the
  level's `LevelComplete` spline or the level's script sets its `LevelComplete` message, and
  `FPSPlayer::ProcessCheckpoints` (0x4965e0) runs the finish a real one runs: the studs and kills to the profile,
  the ranking (`CalcRanking` 0x4947d0), `Profile::SetLevelCompleted` (0x49c470, pending until the hub), the fade.
  `GUI_QuitLevel` (0x455cc0) goes back to the hub; `LoadingScreenLoop_New` (0x484e60) shows the level-complete
  screen, commits the completion (`ActionPendingBionicleLevel` 0x49c4d0) and asks for the autosave; the hub's
  `FrontEnd::Process` (0x439510) flushes what is still pending (`FlushPending` 0x49c5e0), and the profile's
  process (0x49e4b0) writes the save once the hub has run 1 s with no cutscene playing. Only what a level's script
  plays at its real end (an end cutscene, a boss) is left out. A cinematic that is playing holds the finish back
  (up to 4 s or 60 s, `LevelComplete`'s own safety timers): in Piraka Bluff the level ended after 11 s or more of
  its opening cutscene, about 15 s after it loaded. There is no key: the original's other ways to finish a level are its debug menu (Game
  Flags > Useful: `LevelComplete`, and `LevelPerfect`, which also counts each of the level's unlock pickups as
  collected, `AddPickupsUnlocked` 0x48b200; Less Useful: `AutoComplete`; with GameDebug on), and the profile's
  "Level Completion" sliders and the flag `Nearly Complete`, which set the profile's completion directly and skip
  the level's end. No key or pad combination sets `LevelComplete`.
- **The original's other ways** to set these flags, for the record: its debug menu (`EdGameFlagsCreate`'s "Game
  Flags", with GameDebug on: the command line's `DEBUG`), the GUI actions `ToggleGodMode` and `GiveAllToa` (no
  shipped GUI script uses them), the loading screen's pad combination (`ProcessBuildInfoStage`, which needs a save
  whose preferences carry the cheat bits; the PC game never writes them), and the command line. That last one is
  open to the port builds as it was to the original (`tools/playgame start --linux -- ...`), but any argument
  replaces the original's whole default command line (biomain.cpp's `DefaultArgv`: `DFS bionicle.dat`, `mouse`,
  `fmv`, ...; `--level` below passes that line), so `BH_TEST_CHEATS` is the way to use them. The shop's goodies have no invincibility: its string
  ("Invincibility", `SHOP_CHEAT_TITLE7`) is in the game, but shop.cfg comments the entry out and no code reads it.
  The main menu's Extras hold only the credits and a trailer: the PC game has no code entry.

Tested (cheat1, Linux build, a copy of a hub save at 0% loaded with `--saves`, the same hub route and the same spot
in Piraka Bluff's first crab swarm, standing without firing): without an aid Lewa went from 5 hearts to 0 in about
25 s and died (his mask lost), and Kopaka, who took over, was at 2 hearts 20 s later. With `invincible` Lewa's hearts
went down to 1 and back to full twice in 45 s and he never died. With `hero` the Toa was gold from the hub on, and
kept all 5 hearts through 75 s among the crabs. With `unlock` the hub's HUD showed all six Toa masks at once (one
without), a zone's unlock cutscene played on the way, and the Toa walked into Hakann's Volcano, a zone the save had
not opened. With an aid on, New Game's save over slot 1 and into the empty slot 2 ("Autosave will now use Game 2")
left slot 1's files byte-identical and made no slot 2 folder; no session changed its save folder. With
`invincible,saves` the same save into the empty slot 2 wrote its folder and both files; with `invincible` alone, run
again on the same build, it still wrote nothing. A replay of
tests/replays/hub1 with all four aids set was refused by the game and stayed `IDENTICAL`. build-clang's exe builds
with the aids but was not run with them under Wine.

Tested (cheat2, Linux build, copies of play9's hub save at 0% loaded with `--saves`, play8's hub route to Piraka
Bluff's portal): with `finish,saves` the level loaded, played its opening cutscene and ended by itself about 15 s
after the shot into the portal (game.log: `LoadLevel(slot 9 Water1)`, then `ChangeLevel("FrontEnd_Hub" ..., 2)`).
The level-complete screen showed Silver Canisters 0/5, LEGO pieces 0, "Unlocked new character Guurahk", "Piraka
Bluff Completed" and the level's token on the unlock grid, then "Press [fire] to continue" (the fire button, mouse1;
Return does nothing there). Back in the hub two zone-unlock cutscenes played, then the shop hint ("Visit Balta ...")
with the autosave icon, and savegame_0 was written (savegame.bin 4100 bytes, code.bin 4). The pause menu said "Game
Progress : 1%". In a new session without aids, Load Game showed slot 1 at "Completed: 1%" (0% before), the hub's HUD
had all six Toa masks (one before: `GetCheckpointInitialMasks` gives the hub all six once a level is completed),
Shattered Wreck's portal was no longer "Locked", and Piraka Bluff's portal showed "Completion Grade: Standard". With
`finish` alone the same finish wrote both files to /dev/null and the save folder stayed byte-identical. What the
save gained (savegame.bin's chunks, `Profile::GameToMemState` 0x49bb10): `LevelsCompleted[5]` 0 -> 1 (Piraka Bluff's
completion id, rank 1: no studs, no canisters), `PlayedZoneUnlockCutscene[1..3]` 0 -> 1, the shop hint's
`ToolTips[51]`, `ToolTips[52]` 1000 -> 0 and `LvlsCompSinceShop` 0 -> 2 (help.cpp), the last 4 bytes (apisave.c's
`ChecksumSaveData`), and code.bin 0 -> 17 (`SaveMemCardInt`: tenths of a percent, 1.7%). One more change is the
original's own: `MemStateWritePreferences` (0x49b0b0) writes the invert-look setting as a float and
`MemStateReadPreferences` (0x49b1e0) reads it back as an int (both match the original), so after a load the next
save turns 1.0 into 1065353216.0; it stays nonzero.

**Straight into a level: the original's `Level NAME` switch** (lvarg1, 2026-12-26). The aids still leave a tester
walking through the hub to each portal. The original has a developer switch that skips that, and every build keeps
it as it is: `SetOverrides` (main.cpp) reads `Level NAME` and sets `Game.LevelName` (the level the game starts in,
otherwise `FrontEnd_Hub`), the flags `AllowSkip` (`GenFlags[0x4e]`) and `QuickStart` (`GenFlags[0x71]`),
`Game.SkipLanguageSelect`, and `GameDebug.FinalMenus = 0` (nothing reads it). playgame's `--level NAME` (`start`
and `run`, under Wine and on Linux, with any exe, the original too) passes it with what it needs:

```sh
tools/playgame run --linux --level Water1 --saves build/scratch/me/saves --route route.txt
tools/playgame start --linux --wait --level Desert1 --cheats invincible --saves build/scratch/me/saves
tools/playgame start --wait --exe build/Bionicle.exe --prefix build/scratch/me/prefix --level Water1   # Wine
```

- **What `--level` passes.** The game gets
  `_noconsole newstatus path .\ Hints DFS bionicle.dat mouse music cfgc noambsfx stream_ext .wgt Level NAME`,
  then the caller's own `-- ARGS` if any. The game reads its arguments in order, so the caller's win where they set
  the same thing (`--level Water1 -- DISPLAYFPS`). A `Level` among them is refused (one level a start). NAME must
  be one of the game's level names (below): playgame reads bionicle.cfg's list from run/game's bionicle.dat
  (`tools/datfile.py`'s reader), ignores case, passes the list's spelling, and refuses any other name, on which the
  game would crash. It refuses `Hub` too (any case, before it starts anything; s64q, 2026-12-28): that slot is the
  developers' test area, which crashes the original as well (below), and the hub is `frontend_hub`. And `Intro`
  (endings1, 2026-12-28): that slot is no level and crashes the original too (below); the intro is the start-up
  movie. Where the list can't be read it says so and doesn't check. A level a data mod adds isn't in that
  list: pass the line above by hand after `--` (quote `.\` for the shell; in zsh don't keep the line in one
  variable, which zsh passes as one argument).
- **Why the default line.** `main` (biomain.cpp) uses its `DefaultArgv` only when there are no arguments at all;
  any argument replaces all of it. The line above is `DefaultArgv` without `fmv attractfmv`, which only add the
  intro movies before the level; playgame keeps a copy of it, with a comment saying where it comes from.
  `Level Water1` alone has no `path .\` and no `DFS bionicle.dat`, so `InitHardware` points the
  file system at the developers' server (`DefaultServerPath`, `\\dev4\drive\projects\bionicle\working\data`)
  with no archive. Nothing loads: the GUI script `GUI\game_global.gui` and its fonts are missing, and `StartGame`
  dies on `theGuiMaker->FindFont("default")->qfnt` (the font is NULL, so it reads address 0x44). The original
  does the same under Wine (a page fault reading 0x44 at 0x48979c, StartGame+0x31c), and so do the MSVC exe
  (StartGame+0x31c), build-clang's exe (main.cpp:2268) and the Linux build (SIGSEGV at main.cpp:2268, 1 s in).
  So this is the original's behaviour, and the port doesn't change it.
- **What it does.** The game goes straight into the level. There is no language screen, no title, no main menu
  and no save slot: `QuickStart` leaves `Game.QuitFlag3c8` at 0, and that flag is what puts the main menu over the
  hub. Then come the level's loading, its opening cutscene and play. Under Wine the logo and the Splash art show
  while the level loads. Escape (the pad's Start) skips a cutscene: with `AllowSkip` set, main.cpp's pad code
  calls `CutSceneManager::Skip`, which a normal game never does. In play Escape opens the pause menu as always.
  The level plays normally: the Toa walks, turns, locks on and shoots, Num 0 changes Toa, the HUD (hearts, Toa
  masks, radar) and the level's hints show, and the pause menu has Resume, Options, Quit and Quit to Windows.
  Pause > Quit > Quit goes to the hub (`ChangeLevel("FrontEnd_Hub", 2)`, as after any level): the portal room,
  as a Matoran, with no menu over it.
- **It loads no save.** The game reads only the slots' code.bin files (their percentages, for a save screen),
  never a savegame.bin, so it plays with a new profile whatever the save folder holds.
- **Saves.** Quitting a level writes nothing, and neither does the hub after it. But no slot was chosen at the
  start, so the first autosave, back in the hub after a completed level, asks for one: the Save Game screen, SLOT 1
  to 3 and Cancel. **Press Escape there, then Up and Return** ("Do you want to cancel the Save?", Yes): the game
  goes on in the hub and saves nothing (the pause menu then says "Game Progress : 1%", which is only in memory).
  Return on a slot asks again first: "Confirm Save?" on an empty slot, "Do you wish to overwrite previous Save?" on
  a used one (where a second Return answered No and nothing was written). A Yes there writes the run's new profile,
  with only what this run did, into that slot ("Game Saved", "Autosave will now use Game 1"), over the save that
  was there. With the aids on, the save goes to the null device, unless the list has `saves`. With your own save
  folder, don't answer Yes; better, use a copy (`--saves DIR`).
- **The aids work with it** (`--cheats`, as above). With `finish` the level ends by itself after its opening
  cutscene: the level-complete screen ("Piraka Bluff Completed", "Unlocked new character Guurahk"; in BigBad
  "Vezon Unlocked"), then fire goes to the hub, where the zone-unlock cutscenes play and the save screen above
  comes up.

Tested (lvarg1): under Wine, with a copy of the prefix, `Level Water1` alone crashed the original, the MSVC exe and
build-clang's exe as described. With the line above (and once with `fmv attractfmv` too, on the original), all three
went into Water1 (Piraka Bluff) and played, and the original also went into Desert1 (Desert Outpost). There was no
level-change race: the level is the first one the game loads. The prefix's save folder was unchanged. `--level`
itself: build-clang's exe under Wine (`start --level Water1`, a copy of the prefix) went into Water1 and played; on
Linux `run --level Water1` loaded and played Water1, and a session `start --level Desert1 --cheats invincible --
DISPLAYFPS` gave the game the default line, `Level Desert1` and `DISPLAYFPS` in that order (the FPS box showed, the
Toa went down to one heart and didn't die); `--level Water5`, `--level water5` and `--level Water1 -- Level Desert1`
were refused with exit 2 before anything started, and a plain `run --linux` still gave the game no arguments. The
other tests, on the Linux build with the line above and a private save folder (`--saves`) holding no save or a copy
of a hub save:

| `Level` | LoadLevel's line | Area name | Toa at the start | Tested |
|---|---|---|---|---|
| `Water1` | `slot 9 Water1` | Piraka Bluff | green | play, Num 0, pause, Quit to the hub; Escape skipped the cutscene; `finish` (alone, with the save screen cancelled; `finish,saves` saved into an empty slot, and was refused over a hub save's slot); also under Wine (above) |
| `water2` | `slot 10 Water2` | Smugglers Cove | white | play, Quit to the hub (the name in lower case) |
| `Water3` | `slot 11 Water3` | Shattered Wreck | white | play, Quit to the hub (locked in a new game's hub) |
| `Jungle2` | `slot 22 Jungle2` | Ancient Forest | green | play after a long opening cutscene (about 55 s; Escape skipped what was left); locked in a new game's hub |
| `Jungle3` | `slot 23 Jungle3` | Forgotten Shrine | green | play, Quit to the hub |
| `Desert1` | `slot 25 Desert1` | Desert Outpost | gold | play, Quit to the hub; `invincible`; also the original under Wine |
| `BigBad` | `slot 29 BigBad` | Vezon's Awakening | green, with the other five Toa's masks on the HUD | play (no opening cutscene), Quit to the hub; `finish` ("Vezon Unlocked", then the hub and the save screen, not the outro) |
| `Outro` | `slot 33 Outro` | none (the ending) | none (a cutscene) | the Outro, then the Credits and the hub, the game's own way; also the x86_64 build and the MSVC exe under Wine (below) |
| `Credits` | `slot 34 Credits` | none | none | the credits; Return nothing, Escape to the title (below) |

The names are the `LEVEL` entries of bionicle.cfg's `LEVELSAVAIL Default`, case ignored (`FindLevelSlotByName`),
in slot order: Intro, Hub, DemoHub, frontend_hub, pirakabeach, Volcano1-4, Water1-4, Stronghold1-4, Mountain1-4,
Jungle1-4, Desert1-4, BigBad, Bonus1-3, Outro and Credits (slots 0 to 34). Only the ones in the table were tried,
and `Intro`, which crashes (below).
A name that isn't in the list (`--level` refuses it) crashes the game a few seconds in, the original as well:
`FindLevelSlotByName` gives -1, game.log says `LoadLevel(slot -1 ?)`, and the background loader reads a NULL
level's `CharacterMemSize` in `CharacterResidentManager::LoadLevelData` (download.cpp). On Linux that is a SIGSEGV
at 0x14c, 7 s in; under Wine the original page-faults on the same instruction (0x42998b).

`Hub` (slot 1) is not the hub but a developers' test area, and it crashes the game at the end of its load, the
original as well (s64p, 2026-12-28). bionicle.cfg gives it `Levels/TestArea/FrontEnd/Level.cfg`, whose extra things
are `HubCode` (for which `AddLevelExtraThing` creates nothing) and `Camera`. Without `Standard` no level manager is
made, so `DAT_006517c0` stays NULL. `PlayLevel`'s `Game.Reset()` then resets the things, and `GameAI::Reset` calls
`LevelManager::FindColSplineMessages` through that NULL: its first read is `NumEdgeCollisionSplines`, at 0x970.
Under Wine (`start --level Hub`, 95 s in) the original page-faults reading 0x970 at 0x470294
(`FindColSplineMessages`+4, `mov eax, [edi+0x970]` with edi 0), and the MSVC exe does the same at 0x47e184 (its
`FindColSplineMessages`+4). On Linux both builds get SIGSEGV at 0x970 in levelmgr.cpp's `FindColSplineMessages`,
6 s in. So this is the original's behaviour, and the port doesn't change it. The hub is `frontend_hub` (slot 3,
`Levels/Hub/frontend_hub/Level.cfg`: `Standard`, `Camera`, `HintCode` and `FrontEndCode`), the level the title
and a quit from a level go to. `--level frontend_hub` goes into it: the portal room, as a Matoran,
with no menu over it (the original under Wine, 3 minutes with no crash; the Linux build, where the Matoran walked).
Since s64q (the maintainer's decision of 2026-12-28) playgame refuses `--level Hub` (`start` and `run`, Wine and
Linux, every exe; any case) before it starts anything, with a message that names the test area and `frontend_hub`.
The game itself still takes `Level Hub` in its own arguments, and crashes as above.

`Intro` (slot 0) is no level, and it crashes the game at the start of its load, the original as well (endings1,
2026-12-28). bionicle.cfg's line is `LEVEL Intro NotStarted`, with no Level.cfg, and the dat holds no
`levels\intro\`, so `LoadLevel` (lev.cpp) gets no level data and reads `Level->GUIScript` through a NULL `Level`.
Under Wine (`start --level Intro`, the shared prefix's save folder unchanged) the original page-faults reading 0xce4
at 0x46d29e (`LoadLevel`+0x15e, `mov eax, [ebp+0xce4]` with ebp 0) 40 s in, and the MSVC exe the same at 0x47cdde
(its `LoadLevel`+0x15e) 44 s in. On Linux the i686 build gets SIGSEGV at 0xce4 and the x86_64 build at 0x11a0 (the
same field on 8-byte pointers), both at lev.cpp:3556, 4 s in. So this is the original's behaviour, and the port
doesn't change it. The game's intro is its start-up movies (the Intro, the Outro and the Credits, below). As the
maintainer decided (2026-12-28), playgame refuses `--level Intro` (`start` and `run`, Wine and Linux, every exe; any
case) before it starts anything, with a message that the intro is the start-up movie, played by the boot (start
without `--level`) or by the title's attract loop. Tested: `start --level Intro`, `start --exe build/Bionicle.exe
--level intro`, `run --linux --level INTRO` and `start --linux --wait --level Intro` were each refused with exit 2
and no session; `run --linux --level frontend_hub` still went into the hub (`LoadLevel(slot 3 frontend_hub)`, the
portal room as a Matoran).

**The Intro, the Outro and the Credits** (endings1, 2026-12-28). How the shipped game gets to each, from the
decompiled code and the levels' own scripts (bionicle.dat's `levels\outro\ai\ai.pak`, `levels\credits\ai\ai.pak`,
`levels\bigbad\ai\ai.pak`):

- **The intro is the start-up movies,** not the `Intro` slot (above). `StartGame` runs `PlayIntro` (main.cpp) when
  the command line has `fmv` (the default one does): `Eidos_TT_Logo_PC_0409.bik` (1708 frames, 57 s; its keys are
  held off by `LogoSkipDelay`, and Escape 8 s in didn't skip it), then `Bionicle_IntroV3_PC_1109.bik` (2658 frames,
  89 s; Return, Space or Escape skip it), then the legal screen and the title. New Game plays no movie: it goes to
  the save slots and the hub. Left alone 31-32 s, the title's attract loop (`PlayAttract`) plays the intro movie
  again. `--level` passes no `fmv`, so a `--level` start plays neither movie.
- **The Outro** comes only after Vezon's Awakening (BigBad). When Vezon and Fenrahk are beaten (their
  `DeathThroes` state), the script sets the AI message `GoToCredits` to 2 if `PercentComplete == 100`, else to 1,
  then `LevelComplete` and the ending cutscene (`AltOutro` if Vezon is hit again within 6 s, else `Outro`). At the
  level's end `GUI_QuitLevel` (GuiGame.cpp) reads it: 2 goes to `ChangeLevel("Outro", 0)` and sets the profile's
  `EverPlayedOutro`, 1 goes straight to the Credits, anything else to the hub. So a game finished below 100% gets the
  Credits without the Outro, and `finish` in BigBad (no boss beaten, `GoToCredits` never set) goes to the hub. The
  Outro level (`levels/outro`: the scene `outroALT`, one cutscene) has a one-state script: `GoToCredits` 3,
  `LevelComplete` 1, `PlayCutscene Name=Outro NoHold UntilFinished SFX=Final_Outro`
  (`Audio\_Cutscenes\Outro\Final_Outro_EN.wgt`, the language's file). When the cutscene ends, `GUI_QuitLevel` sees 3
  and goes to the Credits with `Game.Field108` set.
- **The Credits** (`levels/credits`: the Piraka dancing in the cutscene `pirakadj`, which its script loops, the
  music `Piraka_Playground_1.wgt`, `gui/Bionicle_english_credits.txt` scrolling, 281 lines at 50 pixels a second)
  come from the main menu's Extras > Credits (`GUI_PlayCredits`) or after the Outro (or after BigBad below 100%).
  They end when the text has scrolled off (about 4 minutes) or on a button of player 1's (`Credits::Process`; with
  the keyboard as player 1 Escape ends them and Return does not, play5 above), then the fade and `GUI_QuitLevel`.
  From Extras (`Field108` clear) the game goes to the title (`QuitFlag3c8`, `ChangeLevel("FrontEnd_Hub", 0)`); after
  the Outro it clears `Field108` and goes on as after a level, to the hub (`ChangeLevel("FrontEnd_Hub", 2)`).

The tests reached the Outro with `--level Outro`, from where the game goes on its own way (the Outro's script, then
the Credits, then the hub); the shipped way needs Vezon beaten with the game at 100%, which no test has done. The
Intro and the Credits were reached the game's own way (the boot; Extras), and the Credits also with `--level
Credits`. The same points were shot on each build and the shots compared side by side; the music and the movies
are the files the game opened (inotify on run/game's `Audio\_Music`, `Audio\_Cutscenes\*` and `Movies`, counting
only the run's own game), with their times from the start:

| What | Linux i686 | Linux x86_64 | MSVC exe under Wine |
|---|---|---|---|
| The boot | the logo (+0.6 s), the intro movie (+57.7 s), the legal screen, the title (`Titles.wgt`, +153 s) | the same (+0.6, +58.2, +152.7 s) | the same (+9.6, +66.6, +160.6 s) |
| Escape in the movies | 8 s into the logo: nothing; 10 s into the intro: skipped, then the legal screen and the title | the same | the intro skipped the same way (the logo test came before the movie under Wine) |
| Extras > Credits | the credits over the Piraka's dance (`Piraka_Playground_1.wgt`); Return nothing; Escape: the title; the second time to their end (about 4 minutes): the title, then the attract loop's intro movie 31 s later | the same | the same (a loading screen shows for a second before the title) |
| `--level Outro` | `Final_Outro_EN.wgt` (+5.8 s), the Outro (about 50 s: the Toa on the beach, a white flash, the island), the Credits (+58 s) to their end, the hub as a Matoran (+311 s) | the same (+5.1, +53.9, +295 s; a second run +4.8, +55.3, +306 s and 65 s in the hub, no save screen) | the same after a loading screen (+30.2, +80.4, +343.9 s); 70 s in the hub, no save screen; a copy of the prefix, its save folder unchanged |
| `--level Credits` | the credits (`Piraka_Playground_1.wgt`, +4.8 s); Return nothing; Escape: the title | the same (+4.3 s) | the same after a loading screen (+23.5 s) |

- After the Outro the Linux builds log `ChangeLevel("Credits" ...) accepted`, then the same call `refused: a level
  change is under way`: a second call that the game turns down, as it would in any build; the MSVC exe logs
  nothing to compare.
- How often a music file is opened differs between runs (the level's music manager against the looping
  cutscene, by timing), never which file.
- In one x86_64 boot a Return (held 0.3 s) at the title wasn't taken, and the fixed route went off (into the attract
  movie, then New Game; a Linux run discards saves). It didn't happen again: a rerun, and a run that pressed the
  title's Return and 24 menu keys of 0.3 s, took every key. The port latches each key press (port/shim/dinput.c).

### The port's log file (`BH_LOG_FILE`, winlog1, 2026-12-25)

The port builds' own lines go to stderr: the level-change lines (`bh-port: level: ...`, docs/linux.md 1.24), the
replay harness's (`replay: ...`, docs/replay.md), the test aids' (`bh-test-cheats: ...`, above) and the plugin
host's (`plugins: ...`, docs/plugins.md). Under Wine that reaches nothing: playgame (as rungame) starts the game
through `explorer /desktop`, which gives it no standard handles. So, as the maintainer chose (2026-12-25), with
`BH_LOG_FILE=PATH` in the environment the port builds append the same lines to PATH as well:

```sh
BH_LOG_FILE=/tmp/bh.log build-linux/bionicle ...                    # any port build; under Wine a Windows path
tools/playgame start --exe build-clang/Bionicle.exe --wait            # a Wine session sets it: run/play/port.log
tools/playgame log                                                    # game.log, then port.log's last lines
```

- **What it gets:** every line the writers above send to stderr, the same text, appended (a run's lines begin
  with `bh-log: the clang-cl exe at 2026-12-25 05:04:46: its lines from here`, a line only the file has), flushed
  at each write, so a crash keeps every line before it; LF line ends from both builds. The file is opened at the
  first line; if it can't be, a line on stderr says so (`bh-port: BH_LOG_FILE=...: can't append to it (...)`) and
  the lines go to stderr only. stderr gets what it got before.
- **Both port builds:** the clang-cl exe and the Linux build; the original and the MSVC exe know nothing of it.
  The Linux build also appends its port layer's `bh-port:` lines (`bh_port_log`, port/shim/log.c: the level
  lines are among them, so the file holds the same port lines from both builds); its `bh-stub:` lines and what
  the libraries print (DXVK, SDL, Mesa) stay on stderr only. A Linux session doesn't set it: its game.log is the
  game's stderr already.
- **playgame's Wine sessions** set it to `run/play/port.log` (`Z:\...`, as supervisor.log notes; a new file each
  session, in place of any `BH_LOG_FILE` of the caller's), and `tools/playgame log [LINES]` prints its last LINES
  lines after game.log's, under `--- the port's lines (.../port.log, BH_LOG_FILE; last N of M):`. tools/replay.py
  and tools/portal.py run their Wine sessions through playgame, so they get it too; tools/smoke.py's runs go
  through tools/rungame, which doesn't set it.
- **The code:** port/diag/bh_diag.h and diag.c: `bh_diag_printf` (as `fprintf(stderr, ...)`, flushed, then the
  same to the file) and `bh_diag_file`, called by bh_levlog.h (the clang-cl exe's level lines), replay.c (and the
  one line in nusound.cpp's `#if BH_REPLAY` seam), testaids.cpp and src/plugin/loader.c. The matching build compiles
  none of it (`tools/gate.py --same-exe`: unchanged).

Tested (winlog1, 2026-12-25): the clang-cl exe in a playgame Wine session to the hub and into Piraka Bluff
(`tools/portal.py --exe build-clang/Bionicle.exe`, this tree's playgame): game.log stayed empty, port.log had the
`bh-log:` line and the whole chain, `LoadLevel(slot 3 frontend_hub)` to `LoadLevel(slot 9 Water1)`, and
`playgame log` showed it. tests/replays/hub1 replayed by the clang-cl exe under Wine (`tools/replay.py play`, with
`BH_TEST_CHEATS=invincible` set, which a replay refuses): `IDENTICAL` on all 9142 frames, and port.log had the
`replay:` lines (the start, the nuconfig note, the `RESULT`), the `bh-test-cheats: ... refused` line and the same
level chain as the Linux build's replay (the shot ignored at 0.59, the door 11.0 away). The Linux build: hub1 and
whub2 with `BH_LOG_FILE` set stayed `IDENTICAL`, the file held exactly game.log's `bh-port:` and `replay:` lines,
and game.log matched lvlog1's run of the same replay but for the frame-rate lines; two runs with one file appended
(two `bh-log:` lines); a path in a missing folder gave the `can't append` line on stderr and nothing else. The
save folder held nuconfig.txt alone after each Wine run.

## The standalone exe (M4, 2026-12-23)

`build/Bionicle.exe` runs the game alone (no original exe, no hook DLL): intro movies, title,
New Game, the save prompt and the hub, and tools/smoke.py's whole route played through
playgame passes all 18 checkpoints against build/smoke-ref. Run it with
`tools/playgame start --exe build/Bionicle.exe` (or `tools/rungame --headless=N --exe ...`).
The hook DLL must not be in run/game for these runs (our exe would load it and be patched at
the original's addresses); playgame warns when it is.

Two build steps exist only for it (tools/build.py runs both):
- `tools/blobs.py` extracts the original's opaque data (the six D3DX effects, the built-in font,
  the shader builder's HLSL) from orig/Bionicle.exe into build/gen/*.inc, which the defining
  sources include; nothing of it is committed.
- `tools/pools.py` writes build/gen/pools.obj: the reserved rest of the big pools the source
  declares with one element (reccmp reads immediates inside a declared array as offsets), and
  the gaps of the PC feature block PCInitGraphicsCaps clears whole. Their sources put the heads
  and the block's globals in sections named `.bhp$NNa` / `.bhf$<address>` (`#pragma bss_seg`);
  the linker orders them by name and `/MERGE` folds them into .bss. Neither changes code.

`tools/datacheck.py` lists what is still different from the original's initial data.

The clang-cl build (docs/clang.md) runs the same way: `tools/playgame start --exe
build-clang/Bionicle.exe`. It takes the blobs from the same generator into build-clang/gen, and
declares the pools whole instead of linking pools.obj (docs/clang.md, "The standalone exe's
build-time pieces"). playgame's stack scan reads lld-link's map as well as link.exe's.
`tools/smoke.py --exe build-clang/Bionicle.exe` passes all 18 checkpoints (clang2, 2026-12-23,
look1's 1024x768 settings; our MSVC exe in the run after it: 17, the title's blinking prompt caught
dark).

## Hook DLL: decompiled code in the original game

```sh
tools/hook.py --install          # build build/hook/xinput1_1.dll and copy it into run/game
tools/rungame --headless=85      # run/game/bhhook.log: "bhhook: redirected N functions"
rm run/game/xinput1_1.dll        # back to the unmodified game
```

**Gameplay smoke test** (the standard hook test since 2026-11-18). It plays into the first
level without writing a save: New Game, then cancel the save screen, then Yes. The prompts
default to No.

```sh
tools/smoke.py --quick            # hooked; --original or --exe PATH for the unhooked exes
```

`--quick` (route1, 2026-12-23) is the full route's boot and its first checkpoint, 01-level (about
4 minutes, no coverage check): the keys follow the title music and each is checked on the screen
first (see "Smoke route"). It replaces the fixed-time keys this section used to give (`--headless=125
--keys "90:Return 92:Return 98:Down 100:Return 104:Up 106:Return"`, then t120's standard deviation:
a rendered level scores about 0.2, a blank one with only the HUD about 0): they assumed the title at
80 s, and with the intro installed (route1) it comes at 157-180 s under Wine, with the title's attract
movie 28 s later. **Don't use fixed key times for the boot any more**: a key that lands a screen
early or late can reach a save slot (a Return on a slot, then Up and Return, writes a save into the
shared prefix). The level run reaches about 365 hooked functions (cutscenes, wind, fading scenery,
the material renderer), against far fewer at the save prompt.

**Running mismatching code:** the hook replaces only matched functions (exact, or effective
or identical and counted by `tools/progress.py`, from `build/counted.json`: Chris's decision,
2026-12-23; `hook.py`'s docstring); everything else stays the exe's, so the default smoke test
never runs it. `tools/hook.py --install --also A,B` hooks the named functions (names or prefixes)
anyway, to check that written-but-mismatching code works in the game. The trace counts only
calls that come in from the exe, so a function called from other hooked code shows 0 even
when it runs. Bisect a broken `--also` run the same way as a broken hook: hook halves of the
list (2026-11-26: `FPSPlayer::Terrain`, found in three runs, restored a whole matrix where
the original restores three rows). A crash in the default hook set after a merge is
bisected the same way with `--skip` (2026-11-26: `ShaderCompilerBase` in four runs; an
"effective" caller pushing a mismatching callee's arguments in the wrong order). Since
then `hook.py` leaves to the exe any effective function whose differing block pushes the same
operands in a different order, and prints `not hooked: NAME (...): effective, but pushes
reordered`. A mismatching `static` that an `--also` function calls may have its own
register convention in our build (MSVC picks one with its callers in the same object:
frontend.cpp's `FindCutLocator` takes `icut` in ebx); bound to the exe's copy, the `--also`
caller passed garbage and `CShopRoom::Initialise` crashed the game (2026-11-27). `hook.py`
keeps ours the statics an `--also` function calls directly (read from the call targets in
our build) and prints `kept ours: NAME`. Only those: keeping every mismatching static of the
object also ran our unverified ones under matched callers, and GuiParser.cpp's
`fnParseBegin` recursed forever (a logic bug: see the roadmap). The default set is
unaffected: an exactly matching caller calls a static the original's way.

**Finding a function that breaks the game:** bisect with `tools/hook.py --skip`. A skipped
function is unbound in the DLL as well, so the DLL's own callers use the exe's copy. Two
cautions. The match is by name prefix (`NuMtlRender` also skips `NuMtlRenderItems`). And
the trace counts only calls that come in through a hook, so functions called only from
other hooked code show 0. The first bisect (2026-11-18) took 12 runs and found
`NuMtlRenderListAdd`. It was exact, but `hook.py` couldn't parse its two-dimensional
`rlist_head`/`rlist_tail` annotations. The DLL queued every item in its own copy of the
lists, so nothing in the level was drawn.

The game imports `xinput1_1.dll`, so the hook DLL takes that name (`rungame` adds the
`xinput1_1=n,b` override when it's present). Its `XInputGetState`/`GetCapabilities`/…
pass through to `xinput1_3`. On load, `DllMain` writes a `jmp` over the first five bytes
of each hooked function in the exe, pointing at the recompiled copy.

`tools/hook.py` assembles the DLL from the matching build. It stops if an annotated
`GLOBAL` in a hooked object can't be bound to the exe; otherwise the DLL would silently
use its own copy. It handles arrays of any rank, function pointers and function-scope
statics (`?name@?1??function@@9@9`).

- **Objects:** every object with at least one matched (exact or effective) function, as a
  patched copy (`tools/coffpatch.py` rewrites its COFF symbol table). Matched functions
  get hooked; static ones are made external under a per-object name so the hook table
  can reference them. Stubs, still-mismatching functions and annotated `GLOBAL`s are
  *unbound*: references to them are redirected to new undefined externals, so the
  object's code uses the exe's copies, not its own. (The local definition survives as
  `<name>$dead`, because `/O2` puts every function in a COMDAT section that needs its
  defining symbol.) A file can therefore be hook-tested while partly done.
- **Everything else they touch stays in the exe.** Unresolved references from a first
  link pass are bound to their original addresses in a generated `glue.asm`. Globals
  become absolute symbols (`_nu_current_thread_id EQU 03517EF0h`); functions become
  `jmp [slot]` thunks, because `link` treats absolute symbols as RVAs for `call rel32`.
  The DLL is `/FIXED` at `0x10000000`, so none of this needs relocating.
- Functions shorter than 5 bytes aren't patched.
- **The C runtime is split.** The DLL statically links its own CRT. Pure helpers
  (`_ftol2`, `strlen`, `__security_check_cookie` with the DLL's own cookie) can stay
  local, but anything with state shared with the exe must be the exe's copy: a `FILE*`
  from the exe's `fopen` passed to the DLL's `fseek` hung the game at boot. `hook.py`
  renames our objects' references to the functions in its `EXE_CRT` list (stdio,
  `malloc`/`free`) to `_bh_crt_<name>` and thunks those to the exe's copies (addresses
  from `src/library.h`); add to it when decompiled code starts calling `rand`, … Only our
  objects are redirected: overriding `malloc` DLL-wide crashed the game before it showed
  anything, since the DLL's CRT startup allocates before the exe's heap exists.
- A hook that breaks the game can be bisected with
  `tools/hook.py --install --skip NuPSFile,DEV_` (names or prefixes left to the exe).

### Trace mode

`tools/hook.py --trace --install` routes each hook through a trampoline
(`lock inc [counter]; jmp function`), and a DLL thread rewrites `run/game/bhhook-trace.txt`
every 5 s. Calls between functions inside the DLL bypass the trampolines, so only calls
coming from the exe are counted.

Booting to the title screen with `listman.c` and `numath/nurand.c` redirected (19
functions; `nurand`'s `fseed`, `NuWindQS` and static `global_rand` bound to the exe's):
`NuRandFloatSeeded` ran 3,444 times, `NuRandIntSeeded` 3,338, `NuLstGetNext` ~35,000.
The listman-only run:

```
         1 005654c0 NuLstCreate
         3 00565550 NuLstCreateBuff
         0 00565600 NuLstAllocHead      (reached via NuLstAlloc inside the DLL)
         1 00565680 NuLstAllocTail
        20 00565700 NuLstAllocFree
        20 00565760 NuLstAttachTail
         1 005657b0 NuLstFree
         0 00565840 NuLstGetByIdx
     35780 00565860 NuLstGetNext
       259 00565890 NuLstAlloc
```

The fixed-time boots (`--keys` at 90-106 s) missed the level now and then when the machine's load
shifted the menus (a stuck main menu, keys landing one screen early); the advice for them (rerun,
shift every key 15 s) is in git history before route1. smoke.py's boot checks each screen instead.

## Data check (`tools/datacheck.py`, 2026-12-23)

Hooked code reads the original exe's globals, so nothing above checks the initial values of
ours; a standalone build/Bionicle.exe (M4) starts from them. `tools/datacheck.py` (after
`tools/build.py` and a reccmp `--json` run, ~40 s; `--trace run/game/bhhook-trace.txt` marks
what a smoke run touches) pairs our globals with original addresses (reccmp's `// GLOBAL:` and
`// VTABLE:` matching, plus code-derived pairs: the absolute operands of aligned instructions in
every paired function, which also pair unannotated statics, vtables, strings and floats, and
correct reccmp where exact code disagrees with its by-name pairing of two same-named file
statics) and compares the bytes over our PDB type, pointers by what they point at (a paired
symbol at the same offset, the same string text, a function with the same code). It writes
build/datacheck.txt: classes `same`, `missing-init`, `extra-init`, `differs`, flags
`const`/`overlap`/`tail`/`pairing`, the original's dynamic initialisers (.CRT$XCU) paired with
ours, the coverage of the original's game .rdata and .data with the largest uncovered runs, and
first the items start-up code references (a depth-first walk of our call graph from the static
initialisers, then WinMain), in approximate execution order, with the point it reaches
`MaxNameIdList` (the first standalone boot's crash, from a static initialiser) marked. `--emit NAME[,NAME]` prints a C initialiser
for a paired global from the original's bytes (strings as literals, paired pointers by name,
unresolved pointers left as comments), for filling stubs. Tests: tools/datacheck_test.py.

## Scripted smoke route (`tools/smoke.py`, 2026-11-28)

**Reference screenshots (2026-11-29):** build/smoke-ref/ holds the 18 checkpoints of an
unhooked original run (`tools/smoke.py --original --update-ref`, approved by Chris; it passed
every checkpoint and wrote no save). Menu checkpoints now compare against them instead of only
testing "not blank". Regenerate them only if the route changes. The run uses fixed waits (no
trace), so a slow machine can shift a frame: compare by eye before trusting a failure there.
**Since 2026-12-23 (look1)** they are 1024x768 frames under the video settings above (shader 3.0,
High textures, the player's Toa visible); the 640x480 set of 2026-11-29 is in
build/smoke-ref-640/.

**The hub's day/night cycle (2026-12-23).** The hub's cfg has `DAY_NIGHT 40 10 20 10 40 10 20
10`: day 40 s, 10 s into sunset, sunset 20 s, 10 s into night, night 40 s, and dawn the same
way, 160 s a cycle (`DayNightStuff::Process`), each phase with its `TINT_COLOURPC` screen tint
and light fades. Day is a cyan sky with dark shadows, sunset red-brown, night blue-grey, dawn
olive. Every scene checkpoint is shot in some phase of it, and the phase depends on timing, not
code: our exe and the original, booted the same way, draw the same view identically in every
phase (colour distance 0.001 day and sunset, 0.01 night; look1).

**What drives it, and how the route pins it (route1, 2026-12-23).** `DayNightStuff::Init` (state 0,
day, its timers full) runs when the hub's LevelManager is built, at the load before the title (the
title's background is the hub). Each frame `LevelManager::ProcessEvenWhenPaused` calls
`DayNightStuff::Process` unless a blocking menu is up (`Game.Field3c0`; the title's demo pan runs it
anyway), and `ProcessTimer` counts the state's timer down by `FRAMETIME`, the real frame time from
`NuFrameEnd`. New Game's soft reset (`LevelManager::Reset`, `Initialise(1)`) doesn't touch it. So the
phase at a checkpoint is the time since the title came up, less the time spent in blocking menus (the
save screens, the pause menu), and every run pins it by doing everything at fixed times after the
title: there is no switch for it in the original (only the editor's "Force Day/NightState" slider,
`Game.ForceDayNight`, reset to -1 by every level load). The anchor is the moment the game opens
`Audio/_Music/Titles.wgt` (the title music starts with the title): `smoke.MusicWatch` watches the
music folder with inotify and counts an open only when a process holding the file carries the run's
`BH_RUN_MARK` in its environment (another unit's game, Wine or Linux, reads the same files; theirs are
logged as `other` in OUT/music.log). The boot's keys come at fixed times after it (`BOOT_PLAN`: +6 s
Return, the main menu; +10 New Game; +15 Escape on the save screen, the "cancel the save?" prompt; +18
Up, Yes; +20 Return), each sent only if a screenshot shows the screen it is meant for
(`screen_state`: the save screens against templates kept with the references, `boot-*.png`, and the
"cancel the save?" prompt's Yes or No by the brighter of the two rows, since the chosen item blinks
and in its dim phase both templates are equally near; the main menu by its "New Game" text). A
screen still changing is looked at again until half a second before the key; then `recover()`
takes over, one key per look, never Return on a save screen. The route starts `BOOT_SETTLE` (14 s) after the last key and runs on a schedule
(`schedule()`: each step `STEP_GAP` 2 s after the previous step's own time), the same in every mode,
Wine (`--original`, hooked, `--exe`) and Linux (smoke_linux.py), so a slow step catches up at the next
and the driver's speed (rungame's one-second key slots, playgame's commands) doesn't move the
checkpoints. smoke.py prints the result per run (`phase (s after the title music): ...`). The colour
check could instead have been made phase-aware (normalising each frame's tint, or references per
phase), but that throws away what it is for: a frame in the wrong colours.

**Colour check (2026-12-23, enforced again since route1).** Scene checkpoints also compare colour
with the reference: each frame is reduced to 4x3 cells (mean RGB per cell, `region_colours`), and the
largest mean absolute channel difference over the cells (`colour_distance`, 0..1) must stay within
`COLOUR_MAX` (0.2; 05-shop-left 0.25, `COLOUR_MAX_AT`: it is shot at the end of the hub's fade into dawn, and a
game clock slowed by load puts it in the night, 0.200-0.221; docs/clang.md). The same view in day and in sunset is
0.35 apart, a frame with no 3D (only the HUD and the tint, as with Wine's D3DX) 0.43. `BH_SMOKE_COLOUR=0` makes it report-only. The title and the
main menu are also drawn over the hub, so their text check (`MENU_CROP`) looks only at the band with
their text.

**Hue check (s64r, 2026-12-29; the maintainer's decision of that day).** The colour check passed the x86_64 build
when it drew every character with the wrong lights, Jaller dark grey instead of red (02: 0.070; docs/64bit.md 5, step
17): a Toa fills too little of a 4x3 cell. So 02-hub-shop-back also checks Jaller's hue where he stands
(`HUE_CHECKS`, `hue_check`): in a 140 x 380 region at 90,360 of the frame at the game's resolution (his helmet and
body), the share of the pixels with r - g > 0.12 must be at least `HUE_MIN` (half) of the reference's share, 0.850.
The hub's warm tint keeps r - g near 0.09 on a grey Toa, and a red one above 0.12. Measured: 0.848-0.861 in 17 runs
of the original, the MSVC and clang-cl exes under Wine, the i686 Linux build and its release exe and the fixed x86_64
build, 0.005 in the three of the x86_64 build before its fix, which fails the route there and only there; Jaller 60
px off his place still gives 0.495 or more, and the same region in the other checkpoints' light (day, dawn) 0.73-0.79
on the reference (docs/64bit.md 5, step 17, has the table).
`BH_SMOKE_COLOUR=0` makes it report-only too.

**`--exe PATH` (2026-12-23):** runs another exe unhooked through the same route and fixed
timeline as the references (our standalone build: `tools/smoke.py --exe build/Bionicle.exe`;
smoke.py runs a copy, next to OUT). Like a hooked run it ends with SMOKE PASS/FAIL, without the
coverage check. A playgame script that walks the route with its own waits (boot1's hub.sh)
reaches the checkpoints sooner, in another phase of the day/night cycle, so its scene colours
and the title's background differ from the references for timing reasons alone.

**The timeout counts from the game lock (2026-12-23):** `run_route`'s timeout (900 s) used to
include the wait for the lock, and a run queued behind another worker's game was killed in
mid-route; it now starts when the lock file names this run's gamelock. `BH_T0` (the fixed
timeline's clock) likewise starts with rungame, not before the lock wait.

**Coverage drifts down as matching grows:** the trace counts calls that enter through the
original's entry point, so a callee of a newly hooked caller is called inside our DLL and stops
counting. On 2026-11-28 coverage fell from 1334 to 1306 with no behaviour change: an old-commit
run and a trace comparison showed every one of the 24 functions that went to 0 sits under a caller
that became hooked (`GUIMaker::DrawBox`, `PCShaderCreateD3DShaders`, `instNuGCutSceneUpdate`,
`Camera::Process`). Check a drop that way before treating it as a regression.

**Don't wrap `tools/smoke.py` in `tools/gamelock`:** it takes the game lock itself for each run,
so an outer `gamelock --wait` deadlocks it (the inner request waits on the outer lock forever;
seen 2026-11-28, 15 minutes before it was noticed).

The route boots, cancels the save prompt, and plays into the first level, which is the hub. Since
route1 (2026-12-23) it goes straight to the shop: at the spawn the canister HUD and a change of Toa,
then 12 s walking backwards (the shop is straight behind the spawn; no turn, so no mouse error), a
half turn (600 px) and `FACE` (small turns until the "Enter Shop" prompt shows: it shows only when
the Toa faces the shop, and is found on the screen against the reference 03-shop-door.png), fire
(the shop), browse the shop (arrows, one refused purchase), leave it (which puts the Toa at a fixed
place facing the shop, whatever came before), change Toa, construct, wheel, shoot, the pause menu and
its Options screens (video, audio, controls, actions, movements), resume, then the ledges beside the
shop for the code they run (shooting things, constructing, changing Toa, strafing, the canister HUD;
no checkpoint depends on where that walk ends), quit to the title and the main menu. 18 checkpoints
(02 is now `02-hub-shop-back`, the hub seen from the shop). The old tour of the ledges before the shop
(git history before route1) drifted at 1024x768: timed holds and nine mouse turns, shooting on the
way (a locked target turns the Toa: `FPSPlayer::ProcessMove`'s `TargetLocked`), and Wine's mouse turns
are only good to a few degrees (+400 and -400 px don't come back to the same view; the port's turn
for the same moves differs by tens of degrees); the original left it in one of two runs.

Verified on 2026-12-23 (route1), colour check enforced: the unmodified original 5 of 5, our exe
(`--exe build/Bionicle.exe`) 3 of 3, all-hooked 3 of 3 (coverage 2950-2952), Linux (smoke_linux.py)
2 of 2, all 18 checkpoints each; colour distances 0.002-0.050 except 05-shop-left (0.035-0.106: the
light changes there), text distances up to 0.044 of 0.05 (the menus drawn over the hub: 08, 11, 14,
16, 17). FACE found the prompt without turning in every run.

A run takes about 10 minutes (the intro adds 88 s to the boot): run it in the background (with a
queue on the game lock it waits). Not reached: enemies, damage, deaths (every zone is locked in a
fresh game and the hub has no creatures), the map room (it can't be left once entered; the first
version of the route walked into it, reaching `MapRoomStuff::Process`, so test map-room changes with
`--also` on the quick test or that version from git history), the Trophy Room and the Unlock Room
screens. Hooked functions outside the default set (below 100%) are only called when passed with
`--also`.

It installs the hook with `--trace` (`--also` and `--skip` pass through), runs under
`tools/gamelock --wait`, checks the checkpoints (a 3D frame must not be blank and must be within
`COLOUR_MAX` of the reference's colours, and 02's Jaller red, the hue check; menu screens must match references in
`build/smoke-ref/`),
prints PASS or FAIL for each plus the coverage count, and exits non-zero on failure (it retries once
with longer waits). The route drives the game through a shim `xdotool` on PATH (rungame stays the
launcher): it holds keys and mouse buttons for chosen times on the schedule above. Controls: arrow
keys walk and strafe, the mouse turns and looks, left button shoots, right button constructs, Num 0
changes Toa, the wheel cycles Toa, right Ctrl shows the canister HUD, Esc pauses (no jump key). No mode
waits on the trace any more (the hooked run used to, and so took other times than the references);
the trace still gives the coverage count. The boot never presses Return on a save screen: a Return on
a slot asks to confirm and a second writes a save into the shared prefix (one was written by accident
during the route's development, `run/prefix/drive_c/users/$USER/AppData/Local/EIDOS/BIONICLE
Heroes/savegame_0`; on Chris's decision, 2026-12-23, it was moved out of the prefix into a local scratch
folder, so the runs start from a fresh install's state).
`--original --update-ref` runs the unhooked exe the same way to make the references; it also stores
the boot's save-screen templates (`boot-*.png`). In the main tree only: where build/smoke-ref is a symlink (a
workspace's, linked to the main tree's) it refuses at once, exit 2 (winlog1, 2026-12-25). Use it as the
standard smoke test for merges that touch gameplay code; the quick key-timeline test still suits boot-only changes (with the intro, its
keys come about 85 s later).

## Variant search (`tools/permute.py`, `tools/permbatch.py`, 2026-11-29)

```
tools/permute.py --list FILE [--patience 90] [--min-variants 100] [--max-minutes 8]
                 [--max-score 0.93] [--skip-searched OLD_RESULTS...] [--seed N]
tools/permute.py --list FILE --minutes N     # the old fixed budget per function
tools/permute.py 0xADDR --minutes 2          # one function
tools/permbatch.py apply WS [WS...] [--dry-run]
```

- **Budget.** A function stops after `--patience` seconds and `--min-variants` variants with no
  improvement. It keeps going while improving, up to `--max-minutes`. It skips functions at
  `--max-score` or above, and ones listed in earlier results unless their body has changed.
  Each result line is followed by `# ADDR stop=REASON variants=N ...`.
  - **The body comparison needs the old batch's workspace.** Once that workspace is removed,
    a copied results file can only skip by address, so every function is skipped. To
    re-search functions changed since, list those whose current score differs from their
    last result's before/best scores, and run without `--skip-searched` (batch 23,
    2026-11-30: 52 functions, 15 gains).
- **Reduced translation units.** Each variant is scored in a smaller copy of its file:
  - the other non-static, non-inline functions' bodies are stripped (except ones before the
    target that it calls);
  - the leading `#include` block is precompiled (`#pragma hdrstop`, `/Yc`/`/Yu`);
  - header parsing was most of the per-variant cost, so variants per run rise 5-15x on big
    files (57 to 743 in 2 minutes on `levelmgr.cpp`).
- **The guard.** Once per function, the unmodified body is scored in both the full file and the
  reduced one, and the reduced one is used only if the scores are identical. Otherwise the log
  says why, and the full file is used. `--full-tu` forces the old behaviour. Gains are confirmed
  anyway by a real build when applied.
- **Applying (`tools/permbatch.py apply`).** Run it in the main tree after refreshing
  `build/report.prev.json`. It:
  - applies the un-held gains;
  - runs `tools/fgroup.py` before and after the held (`bracket-sum`) variants, and keeps one
    only if fgroup pairs at least half its sums and none goes from SAME to DIFFERENT;
  - restores from git HEAD any applied function that regresses;
  - prints a summary, including a REVIEW list (cache-read, inline-local) whose diffs need
    reading.
  Then check STRING markers, run the smoke test, commit and push.
