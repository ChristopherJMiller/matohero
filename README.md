# BIONICLE Heroes: decompilation and source port

![Piraka Bluff, the first level, in the native Linux build](docs/images/linux-piraka-bluff.jpg)

A reconstruction of **BIONICLE Heroes** (PC, 2006, Traveller's Tales / Eidos) as C and C++ source. It began
as a **matching decompilation**: source that the original compiler (Visual C++ .NET 2003, MSVC 7.1 SP1)
turns back into code identical to the shipped executable, function by function. From that source the
project has grown into a **source port**:

- **the Windows exe**, rebuilt from the source, both with MSVC 7.1 (the matching build) and with clang-cl;
- **a native Linux build** (32-bit x86), with Direct3D 9 on Vulkan through DXVK, SDL3 for the window, input
  and sound, and FFmpeg for the Bink movies, plus a release package for other distributions;
- **a plugin system with a Rust SDK**, for mods written in Rust or C ([SDK guide](sdk/README.md));
- **a replay harness** that records a session's input and replays it frame for frame on any port build.

**Status (December 2026).** 6502 of the game's 6790 functions are matched (95.8%; [progress](docs/progress.md)).
The rebuilt exe runs the game on its own; the port builds boot, play the hub and fight in the first level,
with sound, movies, saves and (virtual) gamepads on Linux. Testing has been headless and automated, on Linux:
the Windows exes have been run under Wine only, never on Windows itself, and no level has yet been played
through to its end in testing. The [availability table](#availability) says exactly what was tested where.

| | |
|---|---|
| ![The title screen](docs/images/title.jpg) | ![The hub's gate to Vezok's Coastline](docs/images/hub.jpg) |
| The title screen (the rebuilt exe under Wine) | The hub |
| ![A fight in Piraka Bluff](docs/images/piraka-bluff-fight.jpg) | ![The shop](docs/images/shop.jpg) |
| A fight in Piraka Bluff, the first level | The shop |

## Legal

You need your own copy of the game. This repository contains **no game data**: no assets, no movies, no
music and none of the original executable's code or data. The build reads what it needs (the original's
embedded data blobs) from your own copy at build time, and the game runs from your own installed game folder.

BIONICLE and LEGO are trademarks of the LEGO Group; Eidos and Traveller's Tales are their owners' names
and marks. This project is not affiliated with or endorsed by any of them.

The source is licensed under the GPL-3.0 ([LICENSE](LICENSE)). Parts of the Nu2 engine code are ported from
[opensagadev/saga](https://github.com/opensagadev/saga) (GPL-3.0), a matching decompilation of LEGO Star Wars:
The Complete Saga, which shares the engine, and a few from
[denzi-gh/crashwoc-decomp-ps2](https://github.com/denzi-gh/crashwoc-decomp-ps2) (GPL-3.0), Crash Bandicoot:
The Wrath of Cortex. The port bundles third-party libraries under their own licences (LGPL-2.1+, zlib, MIT
and others; [docs/release.md](docs/release.md)). Whether a binary built from this source may be published,
and on what terms, is an open question ([docs/release.md](docs/release.md) section 6); nothing has been
published.

## Get the game files

Everything is built and run in the project's Nix dev shell: install [Nix](https://nixos.org/download/) with
flakes, then run `nix develop` (or `direnv allow`) in the repository. It brings the compilers, Wine, Python
and the tools below. To build only the Linux package, Nix isn't needed: see [Without Nix](#without-nix).

From your own disc or disc image (the retail disc as a .bin/.cue in a .zip, a .bin or .iso, or the "No
DRM" .iso):

```sh
tools/extract_orig.py path/to/your-disc.iso
```

This fills `orig/` (ignored by git): `orig/Bionicle.exe`, the reference executable (checked by SHA-1),
and `orig/game/`, the installed game (data, movies, music, DLLs). Then `tools/rungame setup` copies the game
into `run/game` and finishes the install as the installer would (the music conversion, the controller
settings). An existing install of the game works as a game folder too: the Linux launcher takes its folder,
and the Windows exe goes into it. The Linux launcher also takes the disc image itself (below).

## Build and run

All the builds read the same `src/`. Which one you want:

| You want to | Build |
|---|---|
| play on Linux | the [Linux build](#linux) and its package |
| play on Windows, or under Wine | the [clang-cl exe](#windows-the-clang-cl-exe) |
| work on the decompilation | the [matching MSVC build](#windows-the-matching-msvc-build) (and [CONTRIBUTING.md](CONTRIBUTING.md)) |
| write a plugin | either port build with `-DBH_PLUGINS=ON` ([SDK guide](sdk/README.md)) |

### Linux

Needs `orig/Bionicle.exe` (above) and the dev shell; no Windows toolchain.

```sh
port/deps/build.sh                    # once: SDL3, DXVK, FFmpeg and vkd3d-shader, built into build/deps
cmake -S . -B build-linux -G Ninja --toolchain cmake/clang-linux-i686.cmake
ninja -C build-linux                  # build-linux/bionicle
```

That is the development build: the one the tests run (headless, through `tools/playgame --linux`;
[docs/running.md](docs/running.md)). It links against the dev shell's glibc (2.44), newer than any
distribution ships, so **to play, build the release package**, against Debian 11's glibc 2.31 (the sysroot is
made in Docker):

```sh
port/deps/sysroot.sh                                       # build/sysroot/debian11-i386
BH_DEPS=build/deps-rel BH_SYSROOT=build/sysroot/debian11-i386 port/deps/build.sh
cmake -S . -B build-linux-rel -G Ninja --toolchain cmake/clang-linux-i686-release.cmake
ninja -C build-linux-rel
port/package/package.sh --release                          # build/package-rel/bionicle-heroes-linux-i686/ and its .tar.xz
```

The package is a folder that runs where it is copied: the exe, its libraries, the licences and a launcher.
Give the launcher your game folder the first time (it remembers it):

```sh
build/package-rel/bionicle-heroes-linux-i686/bionicle-heroes "/path/to/BIONICLE Heroes"
```

Or give it the PC disc's image (the .iso, a raw .bin or its .cue, or a .zip of one): it copies the game's data
(bionicle.dat, Audio, Movies, nuconfig.txt; about 1 GB, no program) into `~/.local/share/bionicle-heroes/game` once,
checked against the installer's sizes and MD5s, and plays from there. That needs `python3`.

```sh
build/package-rel/bionicle-heroes-linux-i686/bionicle-heroes /path/to/disc.iso
```

It needs, in 32-bit versions: glibc 2.31 or later, the Vulkan loader with a **32-bit Vulkan 1.3 driver**
(NVIDIA's, Mesa's radv or anv, or Mesa 25's lavapipe; Debian 11 and 12 and Ubuntu 20.04 have none that
DXVK accepts), libX11, libXext and libXi, and PipeWire, PulseAudio or ALSA for sound. A 64-bit system with
Steam installed usually has them. The package's README has the details; `BH_WINDOWED=1` gives a window
instead of full screen.

**The x86_64 package** is the same game built for 64-bit (docs/64bit.md), with 64-bit libraries only: it needs the
64-bit Vulkan driver and libraries a desktop system has anyway, no 32-bit ones. Its sysroot is Debian 11's amd64
one:

```sh
port/deps/sysroot.sh --arch amd64                          # build/sysroot/debian11-amd64
BH_ARCH=x86_64 BH_DEPS=build/deps64-rel BH_SYSROOT=build/sysroot/debian11-amd64 port/deps/build.sh
cmake -S . -B build-linux64-rel -G Ninja --toolchain cmake/clang-linux-x86_64-release.cmake
ninja -C build-linux64-rel
port/package/package.sh --release --arch x86_64           # build/package-rel/bionicle-heroes-linux-x86_64/
```

### Without Nix

The player's package can be built without Nix, in a container, by `tools/bh` (Python 3, nothing else). Install
**Podman** (or Docker) and **Python 3**, clone the repository, then:

```sh
tools/bh doctor                       # what is installed and what is missing, with package names
tools/bh setup path/to/your-disc.iso  # orig/ from your disc (tools/extract_orig.py; in the container if need be)
tools/bh package                      # build-release/package/bionicle-heroes-linux-i686/ and its .tar.xz
tools/bh package --arch x86_64        # build-release/package/bionicle-heroes-linux-x86_64/
build-release/package/bionicle-heroes-linux-x86_64/bionicle-heroes path/to/your-disc.iso   # needs python3
```

The first `bh package` builds the container image (port/container/Containerfile: Debian 13 with clang 21.1.8 from
its backports, every package and source pinned; about 0.4 GB to download, 2.2 GB on disk) and then the package in
it, without network (docs/linux.md 4.6 has the times). If the image build stops with "Temporary failure resolving
'deb.debian.org'", the container engine's network has no DNS on that machine: add `--host-network` (or set
`BH_HOST_NETWORK=1`) to build the image on the host's network. With Nix installed, `tools/bh` uses the dev shell instead (as
above); with neither Nix nor a container engine, it tries this system's own tools (best effort: `tools/bh doctor`
lists them). [docs/linux.md](docs/linux.md) 4.6 has the details.

### Windows: the clang-cl exe

The Windows builds compile against the original's own C runtime and Platform SDK, from Visual Studio .NET
2003 and its SP1. Download `VisualStudio2003.zip` and `VisualStudio2003-sp1.zip` from
[archive.org](https://archive.org/details/visual-studio-2003-unpacked), then:

```sh
tools/setup_msvc.py path/to/VisualStudio2003.zip path/to/VisualStudio2003-sp1.zip   # once: toolchain/msvc71
cmake -S . -B build-clang -G Ninja --toolchain cmake/clang-cl-i686.cmake
ninja -C build-clang                  # build-clang/Bionicle.exe
```

Under Wine, from the copy `tools/rungame setup` made:

```sh
tools/rungame --exe build-clang/Bionicle.exe       # in a window on your desktop
```

On Windows, copy `Bionicle.exe` into the game's install folder, next to `bionicle.dat` (not tried yet).

### Windows: the matching MSVC build

The build that decompilation work is measured with: MSVC 7.1 itself, run under Wine, after the same
`tools/setup_msvc.py` step.

```sh
tools/build.py                            # build/Bionicle.exe, .pdb, .map
tools/reccmp reccmp --target BIONICLE     # each function against the original
tools/rungame --exe build/Bionicle.exe    # it runs the game too
```

[CONTRIBUTING.md](CONTRIBUTING.md) has the rest: the checks, the gate, parallel work.

## Play

### Controls

The game's own defaults (Options > Configure Controls changes them):

| Action | Keyboard and mouse | Gamepad (Xbox 360 layout) |
|---|---|---|
| Walk forward, back | Up, Down | left stick |
| Strafe left, right | Left, Right | |
| Turn and look | the mouse | right stick |
| Shoot | left mouse button | |
| Build ("Constract") | right mouse button | |
| Change Toa | keypad 0 | |
| Next, previous Toa | mouse wheel up, down | |
| Canister HUD | right Ctrl | |
| Pause | Escape | Start |
| Menus | arrows, Return; Escape goes back | d-pad, A |

On Linux any pad SDL knows as a gamepad plays as an Xbox 360 pad (up to four), and other joysticks as
DirectInput joysticks, which the controls menu can bind; pads can be plugged in while the game runs. The
pad that presses a button at "Press any button" is player 1. Gamepads were tested with SDL's virtual pads
only, so the gamepad column lists only what was seen working; the controls menu shows the rest.

### Settings

Options > Video sets the resolution, the shader version, texture quality, brightness, gamma, antialiasing
and widescreen; Options > Audio the volumes. The game writes them to `nuconfig.txt` in your user folder.
On Linux the first run picks the best shader version the driver offers (shader model 3) and writes
`nuconfig.txt` itself; on Windows the game starts at 640x480 and shader version 1.1 until you raise them.

### Saves and settings

| Platform | Folder |
|---|---|
| Windows | `%LOCALAPPDATA%\EIDOS\BIONICLE Heroes\` |
| Wine | `drive_c/users/<you>/AppData/Local/EIDOS/BIONICLE Heroes/` in the Wine prefix |
| Linux | `~/.local/share/EIDOS/BIONICLE Heroes/` (`$XDG_DATA_HOME`; `BH_USER_DIR` overrides it) |

Each holds the save slots (`savegame_N/`), `nuconfig.txt` and `Mappings.dat` (the controller mappings), and
with plugins `plugins/` and `plugins.log`. The files are the same on every platform: a save copied across
loads (a save the original wrote under Wine loads on Linux). The Linux launcher keeps the game folder's
path in `~/.config/bionicle-heroes/` and DXVK's shader cache and log in `~/.cache/bionicle-heroes/`. On Linux
the user folder also gets `shaders/`, a file per level of the shader states the level drew with: from the second
visit on, the level's loading screen compiles them, so the level starts without the stalls of a first visit
(the loading screen stays up longer while the driver's cache is cold). Deleting it is safe;
`BH_SHADER_PRECOMPILE=0` turns it off.

### Known issues

- **No level has been finished in testing yet:** the hub, the shop and Piraka Bluff's fights were played, and
  the later levels are untested.
- **A black screen at a level change** is the original game's own race between its threads (it shows when the
  game has run a while in the hub). The port builds fix it; the matching MSVC exe keeps the original's code,
  so it can happen there and in the original: restart the game.
  ([running.md](docs/running.md#known-a-black-screen-at-a-level-change-wine1-2026-12-24))
- **Linux needs a 32-bit Vulkan 1.3 driver;** without one the game stops at start-up and the launcher says so.
- The camera can sit inside the rock on Piraka Bluff's first slope, and the game spells "Constract" and
  "Brigthness": all three are the original's.
- **The game's ending is untested the shipped way:** the Outro follows Vezon's Awakening only with the game at
  100% (below that the Credits follow at once). The Outro, the Credits after it and the hub after them play on the
  MSVC exe under Wine and on both Linux builds, started with the test aid `--level Outro`; the Credits from Extras
  too. `--level Intro` is refused: that slot is no level and crashes the original as well; the intro is the
  start-up movie ([running.md](docs/running.md#test-aids-bhtestcheats-cheat1-2026-12-25)).
- **The device that takes the title ("Press any button") is player 1:** the keys drive the menus whatever it
  is, but the Toa only when the keyboard took the title; with a pad as player 1 the credits end on the pad's
  buttons, not on Escape. This is the original's own code
  ([running.md](docs/running.md#known-player-1-is-the-device-that-takes-the-title-play5-2026-12-24)).

## Availability

What each build does, as recorded in the docs and test logs. **Untested** means nobody has tried it; it is
not a claim that it fails. Everything marked as working was tested headless on Linux, the Windows exes
**under Wine**: nothing has been run on Windows itself.

| Platform, build | Builds | Boots | Plays | Sound | Movies | Gamepads | Saves | Plugins | Replays | Status |
|---|---|---|---|---|---|---|---|---|---|---|
| Windows, matching MSVC exe (`build/Bionicle.exe`) | yes (MSVC 7.1 under Wine) | yes, under Wine (smoke route 18/18) | hub, shop, Piraka Bluff fights, the Outro and the Credits (under Wine) | untested (runs muted in tests) | yes (intro, extras trailer) | untested | untested (tests never save under Wine) | no (compiled out) | no (compiled out) | the decompilation's reference build |
| Windows, clang-cl exe (`build-clang/Bionicle.exe`) | yes (CMake, Ninja) | yes, under Wine (smoke route 18/18) | hub, shop, Piraka Bluff fights (under Wine) | untested | yes (boot to the title) | untested | untested | yes, v2 (under Wine) | yes | runs under Wine; Windows itself untested |
| Linux i686, development build (`build-linux/bionicle`) | yes (dev shell) | yes (smoke route 18/18) | hub, shop, Piraka Bluff fights, the Outro and the Credits | yes (compared with the original under Wine, sample by sample) | yes (logo, intro, trailer; FFmpeg) | virtual pads only: XInput and DirectInput paths, hot plug | yes (written and loaded; the original's save loads) | yes, v2 | yes (identical to the clang-cl exe on every frame) | works; needs the dev shell's glibc |
| Linux i686, release package (glibc 2.31+, a 32-bit Vulkan 1.3 driver) | yes (Debian 11 sysroot: Nix and Docker, or `tools/bh package` without Nix) | yes on Debian 13, Ubuntu 24.04 and Fedora 45 (containers); Debian 11 and 12 lack a Vulkan 1.3 driver | title, menus, hub (containers; on Ubuntu 24.04 installed from the disc image by the launcher); smoke route 18/18 on its exe (Nix-built and container-built) | untested (silent driver in tests) | yes (logo, in a container) | untested | a save loads (container) | not built in | the three reference replays `IDENTICAL` (the container-built exe) | ready but unpublished: licence questions open |
| Linux x86_64, release package (glibc 2.31+, a 64-bit Vulkan 1.3 driver) | yes (Debian 11 amd64 sysroot: Nix and Docker, or `tools/bh package --arch x86_64` without Nix) | yes on Debian 13, Ubuntu 24.04 and Fedora 45 (containers); Debian 12 lacks a Vulkan 1.3 driver | title, menus, hub (containers; on Fedora 45 installed from the disc image by the launcher); Jaller is drawn dark grey, not red (the x86_64 build's, docs/linux.md 4.5) | untested (silent driver in tests) | yes (logo, in a container) | untested | untested | not built in | the three reference replays `IDENTICAL` (the container-built exe) | ready but unpublished: licence questions open |
| Linux x86_64, build attempt (`build-linux64/bionicle`, `-DBH_TRY_X86_64=ON`) | yes (dev shell, opt-in; `BH_ARCH=x86_64 port/deps/build.sh`) | yes (smoke route 18/18) | hub, shop, Piraka Bluff and its fights (also the ASan build), the other 24 levels' openings (a short route each), the Outro and the Credits; Jaller is drawn dark grey, not red (docs/linux.md 4.5) | untested (runs muted in tests) | yes (logo, intro, the attract loop's movie) | untested | yes (byte-identical to i686's; each build loads the other's) | yes, v2 (with `-DBH_PLUGINS=ON`; the examples built for x86_64; the plugin replay test on hub1) | hub1, whub2 and pad1 identical to i686 | in progress: [docs/64bit.md](docs/64bit.md) 5, step 16 |
| macOS | no | | | | | | | | | not planned (no DXVK Direct3D 9 on macOS; a second renderer would be needed) |

Sources: [running.md](docs/running.md), [linux.md](docs/linux.md) (sections 1.17, 1.18, 4.5, 4.6, 7),
[clang.md](docs/clang.md), [plugins.md](docs/plugins.md) (4.10-4.12), [replay.md](docs/replay.md),
[release.md](docs/release.md).

## Plugins

![The hello and halve-damage plugins at work](docs/images/plugin-halve-damage.jpg)

The port builds configured with `-DBH_PLUGINS=ON` load plugins: native libraries (Rust or C) that get the
game's events (frames, levels, creatures, damage) and can change damage and input, draw text, find the level's
named things, add actions and queries for the game's GUI scripts, and read a config file. A plugin's `data/`
folder replaces the game's files by path, so a data mod is a folder of files (the example puts a line on the
title screen from a code plugin's GUI query). The [SDK guide](sdk/README.md) takes you from a new plugin to seeing it in the game; the design
and the ABI are in [docs/plugins.md](docs/plugins.md).

## More

- [CONTRIBUTING.md](CONTRIBUTING.md): how the tree is organised, the design tenets, the checks, parallel work
- [AGENTS.md](AGENTS.md): the rules for coding agents working on this project
- [sdk/README.md](sdk/README.md): the plugin SDK guide
- [docs/README.md](docs/README.md): an index of every document
- [docs/decisions.md](docs/decisions.md): the design decisions and why
- [tests/replays/README.md](tests/replays/README.md): the reference replay recordings
