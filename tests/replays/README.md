# Reference replay recordings

Recordings of the replay harness ([docs/replay.md](../../docs/replay.md)): the keyboard, the mouse and (since
format version 2) the pads as the game read them, at a fixed step of 30 frames a second, and the game's state line for every frame. Replaying one on a
port build feeds the same input back and compares each frame's state line with the stored one. They are
xz-compressed (`xz -9`); `tools/replay.py` reads them as they are.

| Recording | Made with | Frames | What it covers |
|---|---|---|---|
| `hub1.bhr.xz` | the Linux build | 9142 (5 min) | the title, New Game, Escape on the save screen and Yes to cancel the save, the hub (walking, firing, the pause menu), the corridor to Smugglers Cove, a mouse turn to the Piraka Bluff portal, the level loaded, a fight at its start (up to 7 creatures, the player hit), the pause menu |
| `whub2.bhr.xz` | the clang-cl exe under Wine | 21870 (12 min) | the same route, longer: the Zone Select room and Vezok's Coastline, the portal, the level's opening cut-scene, a fight in which the player is hit three times (health 100 to 70), the pause menu |
| `pad1.bhr.xz` | the Linux build, with its virtual pads (version 2) | 5859 (3 min) | played with pads only (the keyboard just for Escape on the save screen): an XInput pad attached at the start, the title, New Game, the save cancelled, the hub's route to the Piraka Bluff portal (walking and turning with the left stick), the level's opening, three Toa changes (Y, RB, LB), walking, looking with the right stick, firing, the pause menu and Resume; then the XInput pad unplugged and a DirectInput joystick plugged in ("USB Joystick", 0E8F:0003), which takes over with its start button: walking, turning, firing, a Toa change, the right stick, the hat, the pause menu, a fight; Quit to Windows from the pause menu |

A recording skips the movies, loads levels in the foreground and saves nothing; both build flavours read the
same files. hub1 and whub2 are version 1 recordings (no pads); they replay with no pads, as they were made.

## Replaying

In the dev shell, from a port build (the Linux build, or the clang-cl exe under Wine), one game at a time:

```sh
# Linux: BH_PLAY_DIR is the session's folder, one of your own
BH_PLAY_DIR=$PWD/build/scratch/me/play PLAYGAME_OWNER=me \
    tools/replay.py play --linux --exe build-linux/bionicle tests/replays/whub2.bhr.xz

# Wine: the clang-cl exe, queued behind any other Wine session
PLAYGAME_OWNER=me tools/replay.py play --exe build-clang/Bionicle.exe tests/replays/whub2.bhr.xz
```

`play` unpacks the recording into `build/scratch/replay/` (`--work DIR` moves it), runs it in a headless
`tools/playgame` session, writes the replay's state lines there (`whub2.replay.log`; `--log` names another
file) and prints the result. With `--linux --run` it is one `playgame run --linux` instead of a session: no Linux
lock, so it doesn't wait for another Linux session (`tools/verify_merge.py` replays them this way at every
merge). A replay runs as fast as the game renders in software: a few minutes for hub1, about 9 for whub2.

**The expected result is `IDENTICAL`** on every frame (exit status 0): the build reproduces the recorded
session exactly. A difference prints the first frame whose state line differs and the fields that differ
(position, health, creatures, the random state, the GUI; docs/replay.md has the fields), and the replay
stops 30 frames later (`--after -1` goes on to the end). `tools/replay.py compare A B` compares two logs, for
example the same recording replayed on two builds.

Four notes:

- **Custom controller bindings (Mappings.dat).** The game binds keys and pads through the user folder's
  Mappings.dat when there is one (the controls screen's Accept writes it). A replay warns, without stopping,
  when the replaying machine's user folder has one that the recording didn't note (`replay: warning: this
  machine's user folder has a Mappings.dat ...`, also in the replay log): these recordings were made without
  one, and playgame's Linux sessions and runs and the Wine prefix have none, so a warning means a user folder of
  your own (`start --linux --saves DIR`, say). Since replay4 a new recording notes the file in its header
  (docs/replay.md, "Pads"), and since replay5 the game's writes of it go to the null device while recording or
  replaying, so a recording that presses Accept on the controls screen leaves the user folder as it was.
- **nuconfig.txt's settings.** The mouse's sensitivity and Invert Y and widescreen change play.
  These recordings predate the header's note of them (replay6: `nuconfig NU_PCMOUSESENSE=5 ...`), so a replay
  says once, not as a warning, that the recording has no note, with this machine's values. They were made with
  playgame's settings, which its Linux sessions and runs and the Wine prefix still have: `NU_PCMOUSESENSE` 5,
  no `NU_PCMOUSEINVERT` line (-1), `NU_PCWIDESCREEN` 0. Since replay6 the game's writes of
  nuconfig.txt go to the null device while recording or replaying (docs/replay.md, "nuconfig.txt").
- **hub1's state lines were refreshed** (`tools/replay.py refresh`, below) on 2026-12-24, after two deliberate
  changes to the Linux build (MSVC's `rand()`, and the construction prompts' fix; docs/linux.md 1.19) had made
  the original lines differ from frame 7447 (the debris generator's seed); the inputs are the original
  recording's.
- **whub2's first difference at frame 20070**, which some Linux builds showed, was the level intro waiting on
  the music stream's thread, in real time; since wine2 the harness settles the streams and whub2 replays
  `IDENTICAL` on both builds (docs/replay.md, "Music streams" and the replay3 results).

## Refreshing a recording

When a change to the game's behaviour is deliberate (and checked), a recording's stored state lines can be
brought up to date from a replay on the current build, keeping its header and every input:

```sh
BH_PLAY_DIR=$PWD/build/scratch/me/play tools/replay.py refresh --linux --exe build-linux/bionicle \
    tests/replays/hub1.bhr.xz build/scratch/me/hub1.bhr.xz
tools/replay.py compare tests/replays/hub1.bhr.xz build/scratch/me/hub1.bhr.xz   # what changed, then copy it over
```

`refresh` replays to the end (whatever the differences), checks that the replay reached the recording's end
and logged every frame, and writes the new file (compressed when its name ends in `.xz`). Replay the new file
on both builds before committing it: it must be `IDENTICAL` on each.

## Making a new one

`tools/replay.py record` (docs/replay.md), then `xz -9` the file (`record --linux --run --route FILE` records
without a session: no Linux lock). Keep a recording to what it needs to cover; note here what it covers and which
build made it. Record without a Mappings.dat in the user folder (playgame's sessions and runs have none): its header
should say `mappings none`, and `record` warns when it doesn't. With playgame's nuconfig.txt the header's
`nuconfig` line (which `record` prints) says `NU_PCMOUSESENSE=5 NU_PCMOUSEINVERT=-1 NU_PCWIDESCREEN=0`.
