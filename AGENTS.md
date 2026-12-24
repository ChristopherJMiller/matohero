# Rules for coding agents

You are working on a decompilation of BIONICLE Heroes and its source port. Follow these rules; the reasons
are in [CONTRIBUTING.md](CONTRIBUTING.md) and [docs/decisions.md](docs/decisions.md). When a rule and a
request conflict, stop and ask.

## Running the game

- **Headless only.** The game runs on a private Xvfb, never on a visible desktop: unset `DISPLAY` and
  `WAYLAND_DISPLAY` for every game run. Use `tools/playgame` (both builds), `tools/smoke.py`,
  `tools/smoke_linux.py`, `tools/replay.py`, or for a Linux check `tools/playgame run --linux
  [--timeout SECS] [--route FILE] [-- ARGS]` (one run, no session, nothing left running; it takes no lock;
  `--route` drives it with playgame commands, keys, mouse, shots and pads, so a busy Linux lock needn't hold
  you up).
- **Software rendering only.** Never use or probe a GPU: no GPU tools, no other Vulkan or OpenGL driver than
  llvmpipe and lavapipe, which playgame and rungame set up. A new tool that starts Wine (even the compiler) or a
  GL or Vulkan program calls `softgpu.apply()` (tools/softgpu.py) or sources tools/softgpu.sh first. Never play
  sound aloud (no `--sound` under Wine).
- **Set `PLAYGAME_OWNER`** to your name for every playgame command, and for Linux runs `BH_PLAY_DIR` to a
  folder of your own. In a workspace (`tools/workspace.py`) playgame defaults them to the workspace's name and
  its `build/scratch/NAME/play-linux`. Start with `start --wait`: it queues behind the session that holds the
  lock (the game lock for Wine, the `linux` lock for the Linux build), for as long as the command waits (killed
  or interrupted while queued, it starts nothing later). One game of yours at a time.
- **Stop only your own session.** Always `tools/playgame stop` when done. Never stop a session you didn't start;
  never use `stop --force`.
- **Never save in the shared Wine prefix.** Its save folder must hold only `nuconfig.txt`. On the save screen
  press Escape, never Return. A test that must save uses `start --prefix` with a copy of the prefix, or
  `start --linux --saves DIR`.
- **No fixed-time key boots** (`tools/rungame --keys`): the movies' length varies and the keys can land on a
  save slot. Boot with `tools/playboot.py` (a session left at the hub), `tools/smoke.py --quick`, or with
  playgame, taking a screenshot before each key on the save screens.
- **Compare with the original game in the hub and the menus only.** At a level's entry the original under Wine
  mostly loses its own level-change race: compare with our MSVC exe (`build/Bionicle.exe`) there, and take a
  stuck verdict on the original (`tools/portal.py`) as the original's behaviour, not a failure.
- **Plugins in a test:** `tools/playgame start --plugins DIR` (or `run --plugins DIR`) on a `BH_PLUGINS=ON` exe.
- Don't install the hook DLL into `run/game` unless your task is about it.

## Changing code

- **The gate.** The MSVC build must not change. Before you change anything, `tools/gate.py save`; after source
  changes, `tools/gate.py` (and `--same-exe` for port-only changes): no drop, the exact count unchanged.
- **Port changes** go in `port/`, `src/plugin/`, `sdk/`, `tools/`, or behind `#if` seams in `src/` that leave
  the MSVC output byte-identical. Keep decompiled behaviour, except undefined behaviour that breaks a port
  build; document each such fix in docs/linux.md or docs/clang.md.
- **The ratchet.** `tools/syntax64.py --check` must not rise.
- **The reference replays** (`tests/replays/`) must stay `IDENTICAL` on the Linux build; every merge checks
  them (`tools/verify_merge.py`).
- Annotation markers (`// FUNCTION:`, `// GLOBAL:`) stay directly above their line.
- Ported code keeps its licence header; record its origin in the docs. LGPL-2.1+, MIT, zlib, BSD and public
  domain are fine; ask before anything else.
- Never commit game data, data from the original exe, saves, or files under `build/`.
- Don't change the behaviour of `tools/workspace.py merge`, `tools/playgame`, `tools/rungame` or
  `tools/smoke.py` without being asked; adding commands is fine.

## Working

- **Output hygiene.** Send long output to a file under `build/scratch/NAME/` and read only what you need; never
  print more than about 150 lines at once.
- **Your files** (logs, notes, scripts, screenshots, the handover) go in `build/scratch/NAME/`, where NAME is
  your unit or task. Keep a log there; before your context runs out, write `build/scratch/NAME/handover.md`.
- Wait on a pid or a file with a time limit, never on `pgrep -f`. Leave nothing running when you hand back.
- Delete core dumps once read. Never delete anything outside your worktree.
- Ask before large downloads, licence changes and publishing anything.
- In parallel work, commit only on your own branch (`tools/workspace.py`); don't push.

## Docs to update

- A new or changed command: its `--help`, and the doc of its area ([docs/README.md](docs/README.md)).
- What a player or modder sees: the [README](README.md) (the availability table claims only what was tested)
  or [sdk/README.md](sdk/README.md).
- A fix of undefined behaviour: docs/linux.md or docs/clang.md. A decision the maintainer made:
  [docs/decisions.md](docs/decisions.md).
- No machine-specific content (home paths, machine names, local setup) in any file in the repository.
- `tools/linkcheck.py` passes.
