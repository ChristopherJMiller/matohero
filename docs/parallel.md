# Parallel workers

Several worker subagents can decompile at once, each in its own git worktree (a
*workspace*), while the integrator (the main session) reviews and merges their branches.
The machine may be shared with other builds and other work, so heavy steps are throttled
machine-wide. The tools:

| | |
|---|---|
| `tools/workspace.py` | create, list, merge, remove workspaces; link-ref (the smoke references) |
| `tools/dupcheck.py` | addresses or globals annotated twice |
| `tools/jobslot` | machine-wide limit on heavy jobs (cl, link, reccmp, headless Ghidra) |
| `tools/gamelock` | one game run at a time |

## Briefing a hand pass

Before briefing a worker on a function, run `tools/explain.py 0xADDR [...]` after a build and
a `reccmp --json` run, and paste its block into the brief. The block shows:
- the frame and slot difference;
- the residue class (pure reorder; reorder plus at most 4 instructions; genuinely different),
  with the instruction shapes found only in the original or only in ours;
- the first differing instruction, with the source line it maps to;
- the detector signals, with their usual source pattern;
- float sums whose grouping differs;
- earlier `docs/log.md` lines about the function.

A function flagged "only the extent artifact" needs no work: ours is shorter, so reccmp's
trailing `pop`/`ret` isn't a real difference. A slot line "same profiles, only numbered
differently" means slot numbering, not a missing local. Use `--long` for more and `--fresh`
after a rebuild.

Skip functions whose block says "pure reorder (+reg/slot)" with "signals: none": a finisher on the
top 10 uncounted 99.4-99.8% functions (2026-11-30) found that residue was scheduling every time
(0 of 10). Pick functions by lead, not by score alone. On 2026-11-29, 12 small 92-94% functions picked
for being near gave 0 gains: their residue was register, slot and layout choice.

## Spinning up workers

```sh
tools/workspace.py create nurndr3 pcapi d3dcalls   # ~5 s, plus a build of main if it moved
```

Each name gets `../<tree>-worktrees/<name>` (`<tree>` is the main tree's directory name: `../matohero-worktrees/<name>` here) on branch `worker/<name>`, off `main`
(`--base` for another commit). In it:

- symlinks to the main tree's read-only data: `orig`, `.venv`, `toolchain/msvc71` and the
  compiler's Wine prefix `toolchain/wineprefix` (shared: see *Measurements*;
  `--own-prefix` copies it, 542 MB);
- its own copy of `ghidra/` (40 MB): headless Ghidra locks a project even with
  `-readOnly`, so workers can't share one;
- `reccmp-user.yml` and `reccmp-build.yml` with relative paths (`tools/reccmp` writes these
  in any tree that lacks them, and refuses a `reccmp-build.yml` pointing at another tree);
- `build/` copied from the seed, so the first build only links, and
  `build/report.base.json` to compare against. The seed (`../<tree>-worktrees/.seed`) is
  a clean worktree of the same commit, built and compared; `create` brings it up to date
  first. No game copy: `run/` exists only in the main tree.
- `build/smoke-ref`, the smoke routes' reference screenshots (the original under Wine, `tools/smoke.py
  --original --update-ref`), as a symlink to the main tree's (lvlog1, 2026-12-25), so `tools/smoke_linux.py` and
  `tools/smoke.py` find them; without them smoke_linux's boot can't tell its screens apart (it now refuses at
  once). Read only: `tools/smoke.py --update-ref` refuses where `build/smoke-ref` is a symlink (winlog1,
  2026-12-25: `smoke.py: --update-ref refused: ... is a symlink (to ...), as in a workspace; references are updated
  from the main tree only`, exit 2, before any run), since it would write through the link into the main tree's. A
  workspace made before has none: `tools/workspace.py link-ref [NAME ...]` links it (default: the workspace you
  are in; a `build/smoke-ref` of its own is left as it is). `tools/build.py --clean` removes `build/` and the link
  with it (not the main tree's files): link it again. `remove` unlinks it first, as the other links.

Workspace records live in each worktree's git dir (`bh-workspace`), so nothing new shows
up in `git status`.

Before briefing a unit, check that its range is still open: count the addresses in it that
already have markers in `src` (`grep -rn 'BIONICLE 0x4d[1-8]' src`), and read every
roadmap entry for the file, not just part 1. A worker once got `aisys.c` part 2, which was
already merged.

## What a worker does

Every command runs in its own workspace (`cd ../matohero-worktrees/<name> && …`;
subagent shells don't keep a working directory):

```sh
tools/build.py && tools/reccmp reccmp --target BIONICLE --silent --json build/report.json
tools/regress.py build/report.base.json build/report.json
tools/dupcheck.py
git add -A src && git commit -m "nu3d/pc/nurndr.c: part 3 (12 exact, 3 near)"   # its own branch only
```

`tools/gate.py` runs the first two lines and summarises them (`tools/gate.py save` first keeps the baseline;
`--same-exe` also checks that a port-only change left the exe's code and data byte-identical, with
`tools/seccmp.py`).

Game code (`src/game`): a class belongs to its file's header (`LevelManager` in
levelmgr.h). A worker that needs another file's class extends the declaration where it
lives (gamesys.h has partial `Profile`, `FPSPlayer`, `GenWeapon`...) instead of declaring a
local partial copy: three merges on 2026-11-19 had to reconcile duplicate `GameSystem`,
`FPSPlayer` and `LEVELSET` definitions and placeholder globals by hand. Placeholder globals
for another file's data go in `src/stubs/` under the name the owner will use, once known.

Never use `git stash` in a workspace: stashes are shared by all worktrees of the repository,
so a `pop` with nothing of your own stashed pops another worker's (it happened once).

Temporary files (scripts, diffs, notes) go in `build/scratch/` of the worker's own
workspace: the session's scratchpad directory is shared by all workers, and one worker's
`cmp.sh` there was overwritten by another's.

Also fine: `tools/permute.py`, `tools/msvctest.py`, `tools/odrank.py`, `tools/objinfo.py`, `tools/ghidra
decompile`, `tools/progress.py` (prints only; it won't rewrite `docs/progress.md` in a
workspace).

Not allowed: killing processes by pattern (`pkill -f`, `killall`, `pgrep -f … | xargs kill`: they match other workers' builds and the integrator's game runs; kill only PIDs you started yourself), running scratch scripts from a shared directory (a stray `bisect.py` there once shadowed the standard library), `tools/hook.py --install`, `tools/rungame` and `tools/smoke.py --update-ref` (all three refuse in a workspace; smoke.py since winlog1, as its `build/smoke-ref` is a symlink to the main tree's),
commits to any branch but its own, `git push`, merging or rebasing, `wineserver -k`, edits
under `docs/` (findings for `docs/matching.md` go in the hand-back message instead),
`tools/setup_msvc.py`, `tools/extract_orig.py`, `tools/ps2map.py`, `tools/ps2names.py` (they write through the
symlinks into the main tree), and anything outside its workspace.

Don't wait on a background job with `until ! pgrep -f permute.py; do sleep 5; done`: `pgrep -f`
matches the waiting shell's own command line, so the loop never ends (two such loops outlived
their worker on 2026-11-26). Wait on the PID you started (`wait $!`, or `while kill -0 $pid`).
Better still, don't start background jobs at all: run long commands in the foreground. Two
background `ls ... | head` pipes hung for an hour in workers' shells on 2026-11-27 (`ls` was
aliased to `eza` in those shells, and its stdin was the harness's socket); use `command ls` or `find`
in scripts. A command that runs past the shell's default two minutes is moved to the background
by the harness (a 25-variant search script on 2026-11-28, about 8 s a variant): give a long
foreground command an explicit timeout of up to 10 minutes, or split it into runs that fit.

Run your own scripts under a memory cap, in a subshell:
`(ulimit -v 4000000; .venv/bin/python3 - <<'EOF' … EOF)`. A worker's inline analysis script
once grew to 18 GB and outlived its worker, pushing the machine's other work into swap; under the cap
it stops with `MemoryError`. Not around the repo's tools: Wine reserves more address space
than that.

Header statics folded by the original's linker, like `numtx.h`'s `NuMtxCopy`, may be called from any file (`tools/offsetmatch.py` scores the callers; `docs/matching.md`).

A new `// GLOBAL:` (or a placeholder in `src/stubs/`) at an address inside an existing global
is a field of that global, not a variable of its own: name it through the existing one
(`global_camera.mtx._31`, `NuTrigTable[8647]`, `GameDebug.DrawEnabled`). Otherwise every
function reading it drops to "identical apart from unnamed addresses" (five times on
2026-11-26). `tools/globalcheck.py` (after a build) lists annotated globals inside others
with the offset to use; check that your new ones aren't among them.

A brief should name the workspace path and say: commit on your branch when done, leave
nothing uncommitted, and run `tools/dupcheck.py` before handing back.

## Stubs

New stubs (and placeholder `GLOBAL`s) go one per file in `src/stubs/`, named by address:

```c
// src/stubs/0x53aca0.c
#include "nurndr.h"

// STUB: BIONICLE 0x53aca0
int NuRndrBeginScene(int hRT) {
    return 0;
}
```

- Check first: `ls src/stubs/0x53aca0.*` and `grep -rn "0x53aca0" src` (the shared
  `*_stubs.c` files hold the older ones). If it's there, use it.
- `.cpp` for C++ (member functions); headers by project-root path (`"pc/pcdisplay.h"`).
  `src/stubs/` is its own project in `tools/build.py`, compiled in one `cl` run per
  language and kept off the other projects' include paths.
- A worker that decompiles a function deletes its stub, wherever it is (`git rm
  src/stubs/0x….c`, or the block in a shared `*_stubs.c`).

This keeps stubs out of their callers' files (`docs/matching.md`: a stub in the same file
changes the caller's code) and makes merges mechanical: two workers adding the same stub
identically merge cleanly; differently, it's a conflict on one file; a stub left for a
function decompiled elsewhere is a `dupcheck` error. Existing `*_stubs.c` files stay as they
are; moving a stub out of one changes nothing in the comparison (stubs aren't matched).

Shared headers still collide when two workers add declarations at the same spot. Add them
next to the related declarations rather than at the end of the file; the integrator
resolves what's left (usually keeping both).

## Integrating

```sh
tools/workspace.py list                 # per workspace: commits, files, scores, collisions
git diff main...worker/nurndr3          # review
tools/workspace.py merge nurndr3 -m "nu3d/pc/nurndr.c: part 3 (12 exact, 3 near)"
git merge --ff-only staging             # in the main tree
```

`list` also checks annotations across workspaces: an address added by two workers, or one
a worker's changes would collide with on `main` as it is now.

`merge` works in a staging worktree (`../<tree>-worktrees/staging`, branch `staging`,
created on first use). It first fast-forwards staging to `main` if `main` has moved
(it refuses if the two have diverged), builds a baseline report if staging has none for its
HEAD, then squash-merges `worker/<name>` and checks:

1. conflicts and leftover conflict markers (in every tracked text file);
2. `tools/dupcheck.py` against staging's HEAD (only new problems count);
3. `tools/build.py` (duplicate symbols fail the link);
4. reccmp and `tools/regress.py` against the report from before the merge;
5. `tools/syntax64.py --check` (the 64-bit ratchet);
6. `tools/scan64.py --check` (the raw-offset ratchet, docs/64bit.md section 5).

All pass: it commits on `staging` (message `-m`, or the worker's commit subjects) and
records the merged tip. Anything fails: it stops and leaves the merge in staging. Fix it
there and run `tools/workspace.py merge --continue`, or drop it with `--abort`. Nothing is
resolved automatically; `--no-commit` stops after the checks.

What the checks read is what is committed (replay4, 2026-12-24): before checking, `merge` stages staging's
working tree, every change to a tracked file wherever it is (it lists the files it staged) and new files under
`src/`, `tools/` and `docs/`, so a fix made in staging goes into the commit without `git add`. Before, only
`src/`, `tools/` and `docs/` were staged: the integrator's fix in `port/replay/` for a ratchet failure passed
`--continue`'s checks and was left out of the squash commit (it went in as a commit of its own, 40aeb038). A new
file anywhere else stops the merge with its name: `git add` it in staging if it belongs to the merge, or remove
it, then `--continue`. Several branches can go
through staging before `main` is brought up to it once. Commit on `main` (docs, progress)
only after that fast-forward, or staging and `main` diverge.

Then in the main tree, as before: rebuild (`tools/verify_merge.py save` before the fast-forward and
`tools/verify_merge.py` after it compare the new MSVC exe with the pre-merge one and rebuild and smoke the
Linux build), hook test, `tools/progress.py`, docs, then
`tools/workspace.py remove nurndr3 --delete-branch` (it refuses on uncommitted changes or
processes inside; it keeps an unmerged branch unless `--force`).

## Limits

**Job slots** (`tools/jobslot`). `tools/msvc`, `tools/reccmp` and `tools/ghidra` run their
tool in one of `BH_JOBS` slots shared by every worktree (lock files in
`$XDG_RUNTIME_DIR/biheroes-locks`):

| Variable | Default | |
|---|---|---|
| `BH_JOBS` | 4 | slots; 0 turns slots and checks off |
| `BH_MAX_LOAD` | 10 | above this 1-minute load average, jobs run one at a time |
| `BH_MIN_MEM_GB` | 6 | below this MemAvailable, jobs wait |
| `BH_NICE` | 10 | jobs also get idle I/O priority (`ionice -c3`) |

Waiting for the load average to drop instead of running one at a time stalled four
workers' builds for ~50 s at a time: the average lags and our own jobs keep it up.

**Game** (`tools/gamelock`). `tools/rungame` and `tools/hook.py --install` take one
machine-wide lock and exit 75 with the holder's command line when busy. A hook test holds
it across install and run:

```sh
tools/gamelock sh -c 'tools/hook.py --trace --install && tools/rungame --headless=40'
tools/gamelock --wait …        # queue instead of failing
```

(tools/smoke.py takes the lock itself and queues; `tools/smoke.py --quick` is the short hook test,
[running.md](running.md). Fixed `--keys` boot timelines are out of step since the intro plays, route1.)

**Ghidra.** Headless runs on one project queue on `ghidra/.bh-lock` instead of failing,
and each takes a job slot.

## Measurements

2026-11-18, on a 16-core test machine with 31 GB, shared with other work (~2.4 cores, 7 GB) and headless
game runs.
Load average 6–9 throughout, so the default gate was often close.

| Step (one worker) | Before | Now |
|---|---:|---:|
| full build, 72 objects | 30.6 s (16 jobs) | 8.6 s (16 jobs), 14.5 s (4 slots); 46 CPU-s, ≤350 MB |
| one-file incremental build | 12.4 s | 1.1–1.4 s warm, ~3 s cold |
| build with nothing to compile (link) | 6.4 s | 1.0 s |
| reccmp | 4.4 s | 2.1–2.5 s warm, 3.7 s cold; ~2.2 CPU-s, 90–120 MB |
| edit loop (build, reccmp, regress) | | 3.2 s warm, 5.9 s cold; 3.3–4.9 CPU-s, ≤125 MB |
| `tools/ghidra decompile` | | 8.5–13 s, ~9 CPU-s, ~360 MB (JVM) |
| `create` (seed already built) | | ~1 s per workspace, 48 MB disk |

"Before" was the pipe problem: the first Wine process starts the prefix's services, which
inherited its stdout, so `build.py` (reading `cl`'s output through a pipe) waited for EOF
until wineserver exited ~3 s after the last client. `tools/msvc` now hands Wine temp files.

Concurrent workers (edit loop, 4 slots):

| | wall | CPU | peak RAM |
|---|---:|---:|---:|
| 2 at once, shared prefix | 5.1 s | 8.9 s | 205 MB |
| 2 at once, own prefixes | 5.1 s | 10.2 s | 258 MB |
| 4 at once, shared prefix | 7.3 s | 16.4 s | 333 MB |
| 4 at once, own prefixes | 8.1 s | 20.9 s | 524 MB |
| 4 workers × 3 loops back to back, shared | 23.6 s (4.2–12 s per loop) | 48 s | 390 MB |
| 2 full builds at once | 27 s each | 89 s | 385 MB |

One wineserver for all is cheaper than one per worker (each starts its own services, ~170
MB while active) and was never the bottleneck, so the prefix is shared by default.
8- and 16-way runs weren't made: the machine had no headroom for them.

**How many workers.** A worker spends most of its time reasoning. One edit loop is ~4
slot-seconds; at one loop a minute, 8 workers keep 4 slots ~13% busy, and even one slot
(machine above the load gate) ~55% busy, a few seconds of queueing per loop. A header edit
rebuilds only the objects that include it (`tools/build.py` keeps each object's include list
and flags in `<obj>.d.json`); a widely used one still costs up to ~46 slot-seconds, ~12–15 s on 4 slots, ~50 s on one. Recommended: **6–8
workers** on that machine as it was usually loaded, up to ~12 when it's otherwise idle; beyond
that the queue grows without bound whenever the load gate drops to one job. Peak memory stays
around 1.5 GB for the heavy steps, since at most 4 run at once.
