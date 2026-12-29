# Contributing

Thank you for looking. This file is for people who want to change the code or the docs: how the tree is
laid out, the rules every change keeps and why, where the plans are, how to build each flavour and run each
check. Coding agents also follow [AGENTS.md](AGENTS.md). Start with the [README](README.md) to get the game
files and a first build.

## The tree

| Path | What |
|---|---|
| `src/` | The decompiled game, laid out as the original source tree recovered from the PS2 prototype: `nu2api/<module>/` (the Nu2 engine), `gameapi/` (Traveller's Tales' game framework), `game/` (BIONICLE Heroes itself), with `pc/` where the PS2 tree has `ps2/`. `src/stubs/` holds placeholders for functions not decompiled yet; `src/plugin/` is the plugin host (port builds only). |
| `port/` | The platform layer of the port builds: `shim/` (the Win32, DirectSound, DirectInput, XInput and WMI calls the game makes, on SDL3), `sdl/` (entry point, window, events, gamepads), `bhdx9/` (D3DX9 from Wine's code and vkd3d-shader), `mixer/`, `bink/` (FFmpeg), `replay/`, `include/` (the Windows headers for Linux), `msvc71/` (glue for clang-cl and the MSVC 7.1 CRT), `deps/` (building SDL3, DXVK, FFmpeg, vkd3d), `package/` (the Linux package). |
| `sdk/` | The plugin ABI (`include/bh_plugin.h`), the Rust SDK, a mock host, examples ([sdk/README.md](sdk/README.md)). |
| `tools/` | Every tool: building, comparing, running the game, testing. Each has `--help`. |
| `cmake/`, `CMakeLists.txt` | The clang builds (Windows and Linux). `tools/build.py` is the MSVC build. |
| `nix/`, `flake.nix` | The dev shell. |
| `tests/replays/` | Reference replay recordings ([README](tests/replays/README.md)). |
| `docs/` | Design notes, plans and records ([index](docs/README.md)). |
| `orig/`, `run/`, `toolchain/`, `build/` | Not in git: your game files, the runnable copy and its Wine prefix, the MSVC 7.1 toolchain, build output and scratch space. |

### Four builds from one source

| Build | How | Output | For |
|---|---|---|---|
| matching MSVC | `tools/build.py` (MSVC 7.1 SP1 under Wine) | `build/Bionicle.exe` | the decompilation: reccmp compares it with the original, function by function |
| clang-cl | CMake, `cmake/clang-cl-i686.cmake` | `build-clang/Bionicle.exe` | the Windows port; plugins and replays |
| Linux | CMake, `cmake/clang-linux-i686.cmake` | `build-linux/bionicle` | the native port |
| Linux release | CMake, `cmake/clang-linux-i686-release.cmake` (x86_64: `cmake/clang-linux-x86_64-release.cmake`) | `build-linux-rel/bionicle` (`build-linux64-rel/bionicle`) | the package for glibc 2.31 and later (`tools/bh package` without Nix) |

`-DBH_PLUGINS=ON` adds the plugin host to either clang build; configure it into a folder of its own
(`build-linux-plug/`, `build-clang-plug/`; CMake refuses folders under `build/`, which belongs to
`tools/build.py`). The commands are in the [README](README.md#build-and-run).

**Contributors use Nix:** the dev shell (`flake.nix`, `nix develop`, or `tools/devshell CMD`) pins every tool the
checks need, and the gate, reccmp, `tools/syntax64.py` and the replays are measured with them. The container build
(`tools/bh`, `port/container/`; the README's [Without Nix](README.md#without-nix)) is for players: it makes the
Linux release package (i686 or x86_64) and nothing else, with Debian's clang 21.1.8 rather than the dev shell's
(docs/linux.md 4.6 says what differs).

## Design tenets

These hold for every change. [docs/decisions.md](docs/decisions.md) has each decision with its date and
reason.

### The gate

- **The matching build's output stays byte-identical, and reccmp's exact count never drops.** After any change
  to `src/`, build with `tools/build.py`, run reccmp, and compare with the report from before your change:
  `tools/regress.py` must show no drop. `tools/gate.py` does all three (below). The matching build is the
  reference every port is checked against; while the gate holds, the bytes prove the behaviour.
- **Port changes go behind seams.** Platform code goes in `port/`, `src/plugin/`, `sdk/` or `tools/`. Where
  `src/` must change for a port, the change sits behind `#if` (`#ifndef _MSC_VER`, `#ifdef __clang__`,
  `BH_PLUGINS`, `BH_REPLAY`) so that the MSVC build compiles exactly what it did. Check it with
  `tools/gate.py --same-exe`: the exe's `.text` and `.data` must not change.
- **Decompiled behaviour is kept.** The port runs the original's logic, quirks included. The exception is
  undefined or MSVC-only behaviour that breaks a port build (an Itanium vtable layout, a read before
  initialisation, a race the port's threads lose): fix it behind a seam, and document each fix in
  [docs/linux.md](docs/linux.md) or [docs/clang.md](docs/clang.md).
- **The 64-bit ratchet.** `tools/syntax64.py --check` counts the 64-bit problems in the code; the count may fall
  and never rise without a recorded decision ([docs/64bit.md](docs/64bit.md) section 5). `tools/scan64.py --check`
  does the same for the raw offsets (fields read by byte offset) and the sizes written for 4-byte pointers (a cl
  struct size as a literal, `sizeof(int)` for an array of pointers) the port builds compile. The merge gate runs
  both.

### Tests

- **Tests render in software.** Game runs use Mesa's llvmpipe (OpenGL, under Wine) and lavapipe (Vulkan, on
  Linux), never a GPU: the pictures are reproducible, and the reference screenshots are software-rendered
  too. `tools/playgame` and `tools/rungame` set this up, and every other tool that starts Wine (the MSVC
  compiler, reccmp's cvdump) does it through `tools/softgpu.py` or `tools/softgpu.sh`: Wine and Mesa probe the
  GPUs as they start, even when nothing is drawn.
- **Game runs are headless**, on a private Xvfb, muted (Wine plays into a throwaway null sink, the Linux build
  into SDL's dummy or disk audio driver). One Wine game and one Linux game run at a time on a machine, each
  under its lock.
- **The original game is the reference in the hub and the menus.** At a level's entry it mostly loses its own
  level-change race under Wine, so comparisons there use our MSVC exe (the original's code), and a stuck
  verdict on the original is accepted ([decisions](docs/decisions.md#testing)).
- **The reference replays stay `IDENTICAL`**: `tools/verify_merge.py` replays `tests/replays/` at every merge
  (each one `playgame run --linux`: no Linux lock, so the check doesn't wait for a tester's session).
- **Never commit game data or saves.** No assets, no data from the original exe (the build extracts it from
  `orig/`), no screenshots beyond the handful in `docs/images/`, no save games. Tests never save into the
  shared Wine prefix: a test that must save uses a copy of the prefix (`playgame start --prefix`) or a
  scratch user folder (`playgame start --linux --saves DIR`).

### Third-party code

Code under LGPL-2.1+, MIT, zlib, BSD or public domain may be ported or bundled; keep its licence header and
record its origin in the docs. Anything else is asked about first.

## Planning

- [docs/roadmap.md](docs/roadmap.md): the milestones (M0-M6), the working rules, the queue of work and its
  history, and the full record of the maintainer's decisions.
- [docs/decisions.md](docs/decisions.md): the standing decisions, curated.
- Each subsystem's plan is in its own doc ([linux.md](docs/linux.md), [plugins.md](docs/plugins.md),
  [64bit.md](docs/64bit.md), [replay.md](docs/replay.md)), with a "Decisions" section where choices were put
  to the maintainer.
- Ask the maintainer before: large downloads, deleting anything outside `build/`, licence changes, and
  publishing anything (a release, a package, a change sent to another project).

## Decompiling

Source lives in `src/`, mirroring the original tree. Each original project compiled from its own directory,
and assert strings embed `__FILE__` relative to it, so `tools/build.py` does the same (its `PROJECTS`
table): `src/nu2api/gamelib/listman.c` compiles as `.\listman.c`. Annotate each decompiled function with its
original address:

```c
// FUNCTION: BIONICLE 0x565840
NULNKHDR *NuLstGetByIdx(NULSTHDR *list, i32 index) {
```

Use the original names and types from the PS2 prototype (`orig/ps2proto/stdump/`, see
[docs/ps2-prototype.md](docs/ps2-prototype.md)). Globals use `// GLOBAL:`, string literals `// STRING:`, and
placeholders for callees not decompiled yet `// STUB:` (new stubs go in `src/stubs/<address>.c`). See the
[reccmp annotation docs](https://github.com/isledecomp/reccmp/blob/master/docs/annotations.md).

- Put notes *above* the marker. A comment between `// FUNCTION:` and the definition makes reccmp silently skip
  the function.
- Don't use `#line` to reproduce an original `__LINE__`: it shifts every later line and reccmp pairs functions
  with the wrong addresses. Pass the number explicitly (see `NuMemAllocAt`).
- Code that touches an undefined global or function compares as a mismatch. Define the global with
  `// GLOBAL:` or add a `// STUB:` so reccmp can map the address.

```sh
tools/build.py                           # compile src/ under Wine, link build/Bionicle.exe + PDB
tools/reccmp reccmp --target BIONICLE    # per-function similarity report
tools/reccmp reccmp --target BIONICLE --verbose 0x565550   # diff one function
tools/objinfo.py numath/nuvec --asm      # what's known about an object before decompiling it
tools/permute.py NuVecRotateX            # search source variants of a near-miss (--apply)
tools/msvctest.py t.c                    # emission order and remaining calls of a test file
tools/progress.py                        # refresh docs/progress.md
```

`tools/reccmp` writes `reccmp-user.yml` and `reccmp-build.yml` (paths relative to the tree) when they're
missing. [docs/matching.md](docs/matching.md) collects the MSVC 7.1 patterns learned so far; search
[docs/log.md](docs/log.md) for a function before working on it.

### Ghidra

```sh
tools/ghidra import                 # create ghidra/BionicleHeroes and auto-analyse (about 90 s)
tools/ghidra export                 # function list and source hints -> ghidra/export/
tools/ps2names.py && tools/ghidra names   # name functions from the PS2 prototype
tools/ghidra decompile 0x565840     # print decompiled C
```

The project in `ghidra/` is not in git; every step can be rerun.

## Checks

Run them in the dev shell (`tools/devshell CMD`, which also removes the temporary folder `nix develop` leaves
behind; `BH_DEVSHELL=PATH` for a shell saved with `nix develop --profile PATH`). Long output goes to a file;
read the summary.

| Check | Command | Passes when |
|---|---|---|
| The gate | `tools/gate.py save` before you start, `tools/gate.py` after (add `--same-exe` for port-only changes, `--syntax64` for the ratchet) | `GATE PASS`: no drop in `tools/regress.py`, and the exe's code and data unchanged with `--same-exe` |
| The 64-bit ratchet | `tools/syntax64.py --check` | the count in code is not above `tools/syntax64-baseline.tsv` |
| The raw-offset ratchet | `tools/scan64.py --check` | no raw-offset kind, and no `size32-port` (sizes written for 4-byte pointers), above `tools/scan64-baseline.tsv` |
| Inline asm against its C | `tools/asmeq.py` (a few seconds; after a change to an `__asm` seam or the C beside it, [64bit.md 3.1](docs/64bit.md#31-inline-asm)) | `ASMEQ PASS` |
| Smoke route under Wine | `tools/smoke.py --exe build/Bionicle.exe` (or `build-clang/Bionicle.exe`); `--quick` is the boot and the hub (about 3.5 minutes) | all 18 checkpoints pass against `build/smoke-ref` |
| Smoke route on Linux | `BH_PLAY_DIR=DIR tools/smoke_linux.py --exe build-linux/bionicle` (about 10 minutes) | all 18 checkpoints pass |
| The x86_64 title | `BH_PLAY_DIR=DIR tools/title_linux.py --exe build-linux64/bionicle` ([running.md](docs/running.md#the-title-check-toolstitlelinuxpy-s64m-2026-12-28)) | `TITLE-LINUX PASS`: the title drawn, not black |
| Replays | `BH_PLAY_DIR=DIR tools/replay.py play --linux tests/replays/whub2.bhr.xz` ([tests/replays](tests/replays/README.md)) | `IDENTICAL` on every frame |
| Plugins in the game | `tools/replay.py test-plugins --linux --exe build-linux-plug/bionicle --plugins DIR REC` ([running.md](docs/running.md#replays-toolsreplaypy-replay1-2026-12-24)) | `TEST-PLUGINS PASS` |
| The SDK | `sdk/check.sh` (about a minute once built) | it ends without an error |
| Section compare | `tools/seccmp.py A B` (two exes, two ELF files, two trees of objects) | `same` where you expect it |
| The key table | `tools/diktable.py` | `DIKTABLE PASS` |
| Docs | `tools/linkcheck.py` | no broken relative link or image |

The smoke routes and the replays run the game headless through `tools/playgame` (below): set `BH_PLAY_DIR` to
a folder of your own for Linux runs, and `PLAYGAME_OWNER` to your name (in a workspace, playgame defaults
both). The smoke references come from the original exe (`tools/smoke.py --original --update-ref`).

## Running the game in tests

`tools/playgame` keeps a headless game running between commands, so a test (or a person) can play it step
by step: `start`, `key`, `keys`, `hold`, `mouse`, `shot`, `wait`, `status`, `log`, `stop`; `--linux` for the
native build. [docs/running.md](docs/running.md) has it all, with the boot timeline (the movies take minutes;
take a screenshot before each key on the save screens, and press Escape there, never Return).
`tools/playboot.py [--linux] [--exe EXE]` starts a session and boots it to the hub that way (tools/smoke.py's
boot, each key checked from a screenshot), then leaves it running for you to drive. `tools/playgame run --linux
[--timeout SECS] [--route FILE] [-- ARGS]` runs the Linux build once without a session (a quick check, a replay
with `BH_REPLAY_PLAY` set, or with `--route` a route of playgame commands: keys, mouse, shots, pads) and prints
the log's tail and the exit status; `start --plugins DIR` and `run --plugins DIR`
point a `BH_PLUGINS=ON` exe at a folder of plugins.

`tools/mcp/playgame_mcp.py` offers the same commands as tools to an MCP client (stdio, standard library only;
it keeps playgame's locks, owners and software rendering, and refuses to run without `PLAYGAME_OWNER`).
Nothing in the repository turns it on (the maintainer's choice for now); an MCP client is pointed at it with a
command like `PLAYGAME_OWNER=me python3 tools/mcp/playgame_mcp.py`, for Claude Code
`claude mcp add --env PLAYGAME_OWNER=me playgame -- python3 tools/mcp/playgame_mcp.py`.

## Parallel work and merging

Several people or agents can work at once, each in a git worktree of its own ([docs/parallel.md](docs/parallel.md)):

```sh
tools/workspace.py create NAME        # <tree>-worktrees/NAME on branch worker/NAME, built and compared
tools/workspace.py list               # branches, changed files, scores, collisions
tools/workspace.py merge NAME         # squash worker/NAME into staging: dupcheck, build, reccmp, regress, syntax64, scan64
tools/workspace.py remove NAME
```

A worker commits only on its own branch. The integrator merges each branch into `staging` with
`tools/workspace.py merge` (which refuses a drop unless the address is named in `BH_ALLOW_DROP` after review),
moves `main` up with `git merge --ff-only staging`, and checks the result in the main tree:
`tools/verify_merge.py save` before, `tools/verify_merge.py` after (the MSVC exe's code and data against the
pre-merge exe, the Linux build, the two 64-bit ratchets (syntax64, scan64), `tools/smoke_linux.py`, the x86_64
title where build-linux64 is configured (`tools/title_linux.py`) and the reference replays, each of which must be
`IDENTICAL`). Review a hand-back's whole file list
(`git diff --stat staging worker/NAME`), not only the source diff: `build/` is ignored, but a forced add gets
past that.

## Docs

- A player or a modder needs it: the [README](README.md) or the [SDK guide](sdk/README.md), linked from there.
- How a subsystem works or was built: its doc in `docs/` (linked from [docs/README.md](docs/README.md)); a
  stage of the port adds a dated section to it. Fixes of undefined behaviour go in
  [docs/linux.md](docs/linux.md) or [docs/clang.md](docs/clang.md).
- A decision: [docs/decisions.md](docs/decisions.md), with its date, reason, status and links.
- A matching pattern: [docs/matching.md](docs/matching.md); progress: `tools/progress.py`.
- A new tool: its `--help`, and a line in the doc of the area it serves.
- Nothing specific to one machine: no home paths, no machine names, no local setup. "Use the dev shell" is
  the generic form. Links are relative, and `tools/linkcheck.py` checks them.
