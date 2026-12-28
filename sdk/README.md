# The plugin SDK: a modder's guide

![The hello, halve-damage and event-logger plugins in Piraka Bluff](../docs/images/plugin-halve-damage.jpg)

A plugin is a library the game loads at start-up: it gets the game's events (each frame, levels starting
and ending, creatures arriving and leaving, every hit), can change damage and pad input before the game
uses them, can set a creature's health, draws text and boxes on the screen, finds the level's named things,
adds actions and queries the game's GUI scripts can call, and reads a config file. You write it in Rust with
this SDK (or in C against the header alone); the same source builds for every port build: the Linux build
(`libNAME.so`, for i686 or x86_64) and the clang-cl Windows exe (`NAME.dll`). A plugin can also carry files that
replace the game's (a `data/` folder), or be only that: a data mod ([below](#data-mods)).

This guide goes from nothing to a plugin in the game. The ABI's details (the C structs, versioning, lifetimes,
threads) are in [docs/plugins.md](../docs/plugins.md); you don't need them to write a plugin.

## What you need

- The project's dev shell (`nix develop`): Rust 1.100 with the `i686-unknown-linux-gnu` and
  `i686-pc-windows-gnu` targets (and the host's, `x86_64-unknown-linux-gnu`), the linker wrappers for both,
  and mingw-w64 for the Windows DLLs.
- A port build with plugins, from the game files you extracted ([README](../README.md#get-the-game-files)),
  after `port/deps/build.sh` as for the [Linux build](../README.md#linux):

  ```sh
  cmake -S . -B build-linux-plug -G Ninja --toolchain cmake/clang-linux-i686.cmake -DBH_PLUGINS=ON
  ninja -C build-linux-plug             # build-linux-plug/bionicle
  ```

  For Windows, the clang-cl build with `-DBH_PLUGINS=ON`, into `build-clang-plug/`. For the x86_64 Linux build
  (`build-linux64`, still a build attempt: [docs/64bit.md](../docs/64bit.md)), the same option with its toolchain,
  after `BH_ARCH=x86_64 port/deps/build.sh`:

  ```sh
  cmake -S . -B build-linux64-plug -G Ninja --toolchain cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON \
      -DBH_PLUGINS=ON
  ninja -C build-linux64-plug           # build-linux64-plug/bionicle
  ```

## A new plugin

```sh
sdk/new-plugin.sh my-plugin ../my-plugin    # a crate of its own: Cargo.toml, plugin.toml, config.toml, src/lib.rs, tests/
cd ../my-plugin && cargo test               # the plugin in the SDK's mock host: no game needed
```

`my-plugin` is the plugin's id (lower case letters, digits, hyphens); its library is `my_plugin`. The template
draws a line with the level's name and the frame count at the top left, logs each level it enters, and reads
one setting, `greeting`, from its config. Its test loads the built library into the mock host, starts a level,
runs a frame and checks what it drew. Change `src/lib.rs`, and keep `cargo test` passing.

## Build, stage, load

`sdk/stage.sh` builds plugins for a target and lays them out as the game loads them: one folder per plugin
with its `plugin.toml`, `config.toml` and library.

```sh
sdk/stage.sh i686-unknown-linux-gnu OUT ../my-plugin          # OUT/my-plugin/: plugin.toml config.toml libmy_plugin.so
sdk/stage.sh i686-pc-windows-gnu OUT ../my-plugin             # OUT/my-plugin/: plugin.toml config.toml my_plugin.dll
sdk/stage.sh x86_64-unknown-linux-gnu OUT64 ../my-plugin      # the same for the x86_64 Linux build
sdk/stage.sh i686-unknown-linux-gnu OUT hello halve-damage    # the examples, by name
```

**One library per architecture.** A plugin's library runs inside the game's process, so it must be built for the
game's architecture: `i686-unknown-linux-gnu` for the i686 Linux build, `x86_64-unknown-linux-gnu` for the x86_64
one, `i686-pc-windows-gnu` for the clang-cl exe. The source, `plugin.toml` and `config.toml` are the same for all
of them (the SDK hides the pointer size), so stage each build its own folder. A library built for the other
architecture is refused, and the game goes on without it; plugins.log says what to build:

```
host: refused my-plugin: OUT/my-plugin/libmy_plugin.so is a 32-bit library (i686), and this game is 64-bit (x86_64): build the plugin for x86_64-unknown-linux-gnu (sdk/stage.sh x86_64-unknown-linux-gnu DIR)
```

A data mod (no library) is the same folder for every build.

The game looks for plugin folders, in order:

1. `BH_PLUGIN_DIR`, if set: that folder only (under Wine a Windows path, `Z:\...` for a Linux folder);
2. `plugins/` in the user folder (on Linux `~/.local/share/EIDOS/BIONICLE Heroes/plugins/`, on Windows
   `%LOCALAPPDATA%\EIDOS\BIONICLE Heroes\plugins\`);
3. `plugins/` beside the exe.

So copy `OUT/my-plugin` into the user folder's `plugins/`, or point the game at `OUT`. For a headless test
session (docs/running.md, "Plugins"):

```sh
BH_PLAY_DIR=$PWD/build/scratch/me/play PLAYGAME_OWNER=me \
    tools/playgame start --linux --exe build-linux-plug/bionicle --plugins OUT
```

`BH_NO_PLUGINS=1` loads none. A game built without `-DBH_PLUGINS=ON` (the default, and always the matching
MSVC exe) has no plugin support at all.

### plugins.log

The game writes `plugins.log` in the user folder (with `BH_PLUGIN_DIR`, in that folder): what it found, the
load order, each plugin's config keys, who subscribed to what, any conflicts, and every line your plugin logs
with the `log` crate. From a run with the examples and a plugin made from the template:

```
host: plugin ABI 0.3; log OUT/plugins.log
host: load order: event-logger, halve-damage, hello, my-plugin
host: halve-damage's config: 2 keys from its config.toml
[halve-damage] info: the player takes 50% of each hit
host: loaded halve-damage 0.1.0 (ABI 0.3) from OUT/halve-damage/
host: damage filter: halve-damage (order 0)
host: conflicts: 0 refused, 0 reported
[my-plugin] info: level frontend_hub on frame 0
[event-logger] info: frame 3086: creature_spawned shopkeeper #0.1
[halve-damage] info: player hit 1: damage 10 -> 5 (type 0x20040, frame 16828)
```

On Linux the same lines are in the game's output too (`plugins: ...`).

## Writing a plugin

One type implements `bh::Plugin`; its `init` registers closures and returns the plugin's state, and
`bh::export_plugin!` exports it:

```rust
use bh::prelude::*;

struct Counter {
    frames: u32,
}

impl Plugin for Counter {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |me, _ctx| me.frames += 1)?;
        reg.on_render_2d(0, |me, r2d| r2d.text(16, 56, Rgba::WHITE, &format!("{} frames", me.frames)))?;
        Ok(Counter { frames: 0 })
    }
}

bh::export_plugin!(Counter, id = "counter");
```

Every `on_*` takes an order first (lower runs first among the plugins that subscribe) and a closure that gets
your state (`me`) and the game's context. A closure returns `()` or `bh::Result<()>`; an `Err` is logged as
a warning. A panic is caught: the plugin is disabled, a red line on the screen says so, and the game goes on
(the `hello-panic` example shows it). `shutdown(&mut self)` runs when the game exits.

### Events (ABI 0.3)

| Registrar | When | The closure gets |
|---|---|---|
| `on_game_ready` | once, after the GUI and the title screen load | `me, ctx` |
| `on_frame` | every frame, after the game's logic; writes are applied right after | `me, ctx` |
| `on_render_2d` | every frame, in the 2D scene after the game's GUI: the only place to draw | `me, r2d` |
| `on_level_start` | a level (the front end and the hub too) has loaded, before its first frame | `me, ctx` |
| `on_level_exit` | after a level's last frame; every creature id is stale afterwards | `me, ctx` |
| `on_creature_spawned` | a creature joins the level (its position is set by the next frame) | `me, ctx, id` |
| `on_creature_removed` | a creature leaves the level (still readable during the call) | `me, ctx, id` |
| `on_damage_applied` | a hit got through (health went down; hits the game ignores too) | `me, ctx, hit` |
| `on_damage` | **filter**: before the game applies a hit | `me, ctx, dmg` (mutable) |
| `on_input` | **filter**: each frame, after the game reads the pads and before it uses them | `me, ctx, input` (mutable) |
| `on_shootable_damage` | **filter**: before the game applies a hit on a shootable (a target, a switch, a lock) | `me, ctx, dmg` (mutable) |
| `on_gui_action(name, ..)` | a GUI script calls the action `name` (below); no order | `me, ctx, action` |
| `on_gui_query(name, ..)` | a GUI script asks the query `name` for a window's text or a value | `me, ctx, query` (mutable) |

In a filter every subscriber runs in order, each seeing the one before's changes, and the game acts on the
last.

- **The context** (`ctx`): `frame_count()`, `frame_time()`, `paused()`, `level_name()`, `player()`,
  `creatures()`, `creature(id)` (`position()`, `health()`, `max_health()`, `name()`, `is_player()`),
  `creature_mut(id)` (`set_health()`), `config()`.
- **Drawing** (`r2d`, which reads creatures as `ctx` does): `text(x, y, colour, str)` in the game's debug
  font and `rect(x, y, w, h, colour)`, on a 640x480 virtual screen; colours are `Rgba::new(r, g, b, a)` or
  `Rgba::WHITE`, `GREEN`, `YELLOW` and the like.
- **Damage** (`dmg`): `victim()`, `aggressor()` (the creature behind the hit, if any), `amount()`,
  `set_amount()`, `damage_type()`, `set_damage_type()`, `is_cancelled()`, `set_cancelled()`. An applied hit
  (`hit`) has `victim`, `aggressor`, `amount`, `damage_type`, `health_before` and `health_after`.
- **Input** (`input`): `pad(i)` gives each pad's `buttons()`, `pressed()`, `released()`, `left_stick()`,
  `right_stick()` and their setters. `Buttons` has the game's PlayStation names (`CROSS`, `START`, `UP`, ...):
  the PC version maps keys and pads onto them, per screen.
- **Creature ids** carry a generation: an id kept after its creature left reads as gone (`None`), never as the
  next creature in that slot.
- **The level's things** (ABI 0.3; `ctx.has_level()`), from `level_start` to `level_exit`:
  `find_creature(name)` (a creature the level's AI names), `shootables()` and `find_shootable(name)`, giving
  a `ShootableId`, and `shootable(id)` (`name()`, `position()`, `state()`: hits left, active, triggered, room);
  `puzzle(name)` (progress, segments, complete, room). Shootable ids go stale at `level_exit` like creature ids.
  A shootable hit (`dmg` in `on_shootable_damage`) has `shootable()`, `aggressor()`, `amount()`, `set_amount()`,
  `damage_type()`, `set_damage_type()`, `is_cancelled()` and `set_cancelled()`.

### GUI actions and queries

The game's menus and screens are GUI scripts (`gui/*.guic` in the dat: windows, their text, and what they do
when they open, each frame and when pressed). A script calls *actions* by name (`OnActivate name`, a
button's `Action name 3`) and asks *queries* for a window's text or a value (`Text ? name 0`). A plugin adds
its own during `init` (`reg.has_gui()` says whether the game has them):

```rust
reg.on_gui_action("my_plugin_opened", |me, ctx, action| {
    log::info!("{} from {} with {:?}", action.name(), action.caller(), action.param());
})?;
reg.on_gui_query("my_plugin_text", |me, _ctx, q| {
    if q.kind() == GuiQueryKind::Text {
        q.set_text("a line from my plugin"); // also set_int, set_float, set_state
    }
})?;
```

Names are `[a-z0-9_]`, matched without regard to case, at most 64 actions and 64 queries in all; a name the
game already has is refused (plugins.log says so), and when two plugins add one name the later in load order
has it. The game's scripts don't know your names: a data mod's script calls them ([gui-mod](#data-mods)). The
action's parameter (`GuiParam`) is `None`, `Int` (`Action name 3`; `OnActivate name int 3`), `Text`, or a
`Window` or `Icon` by name. Query text is drawn in the game's font: ASCII, `\n` breaks the line.

### Config files

`reg.config()` reads the plugin's `config.toml` (beside its `plugin.toml`), with the player's
`plugin-config/<id>.toml` (beside `plugins.log`) on top, so players change settings without touching the
plugin's folder:

```rust
let percent = reg.config().int("percent").unwrap_or(50); // also str(), float(), bool()
```

```sh
mkdir -p OUT/plugin-config && printf 'percent = 25\n' > OUT/plugin-config/halve-damage.toml
```

### plugin.toml

```toml
id = "my-plugin"         # unique
name = "my-plugin"
version = "0.1.0"
abi = "0.3"              # the ABI it was built for: the game refuses another major or a newer minor
library = "my_plugin"    # libmy_plugin.so, my_plugin.dll (none: a data mod)
after = []               # ids this plugin loads after
before = []              # ids it loads before
priority = 0             # the order between plugins that after and before don't order
incompatible = []        # ids it refuses to load with
requires = []            # ids it needs
```

## The examples

| Example | What it shows |
|---|---|
| [hello](examples/hello/src/lib.rs) | frames, the level's name and the player's health, drawn at the top left |
| [hello-panic](examples/hello-panic/src/lib.rs) | a plugin that panics on frame 100: it is disabled, the game goes on |
| [hello-c](examples/hello-c/hello.c) | the hello plugin in C, from the header alone |
| [halve-damage](examples/halve-damage/src/lib.rs) | the damage filter: the player takes `percent` of each hit, exactly over many hits |
| [event-logger](examples/event-logger/src/lib.rs) | every v1 event, logged and shown at the top right; with `input = true` the input filter |
| [gui-demo](examples/gui-demo/src/lib.rs) | two GUI actions and a query; nothing visible alone: gui-mod's script calls them |
| [gui-mod](examples/gui-mod/make-data.py) | a data mod: the title screen's script with a line of text from gui-demo's query |
| [test-api](examples/test-api/src/lib.rs) | the in-game API test `tools/replay.py test-plugins` runs: stale ids, text, a cancel, a panic, the level's things |

![The hello plugin's line on the title screen](../docs/images/plugin-hello.jpg)

In Piraka Bluff with halve-damage, a crab's hit takes a quarter of a heart instead of a half, and a green line
above the hearts counts the hits; `plugins.log` has each one ("player hit 1: damage 10 -> 5") and the total
at shutdown.

## Data mods

A plugin folder may have a `data/` folder: its files replace the game's files of the same path inside
`bionicle.dat`, or add new ones (`data/gui/game_global.guic` replaces `gui\game_global.guic`; paths in any
case, `/` or `\`). A folder with a `plugin.toml` and no `library` is a data mod and nothing else. When two
plugins have a file, the later in load order wins and plugins.log says so; a disabled plugin's files are not
used. To find a file's path, list the dat (`tools/datfile.py list 'gui/*'`) or run the game with
`BH_FILE_TRACE=1`, which logs every file it asks for to plugins.log; `tools/datfile.py extract --out DIR PATH`
copies a file out to start from (packed files are listed, not extracted).

![gui-mod's line on the title screen, from gui-demo's query](../docs/images/plugin-gui-mod.jpg)

The example, [gui-mod](examples/gui-mod/), adds a text window to the title screen whose text is gui-demo's
query and which calls gui-demo's actions; its `plugin.toml` has `requires = ["gui-demo"]`. The script is the
game's, so it isn't in the SDK: `make-data.py` takes it from your `bionicle.dat` and adds ten lines, and
`sdk/stage.sh` runs it (`BH_DAT=/path/to/bionicle.dat sdk/stage.sh TARGET OUT gui-demo gui-mod`). Ship a mod
the same way when its files are the game's with changes: the changes and a script, not the game's data.

## Troubleshooting

- **Nothing happens.** Read `plugins.log`. If there is none, the game was built without `-DBH_PLUGINS=ON` or
  `BH_NO_PLUGINS` is set. If your plugin isn't in "load order", its folder lacks `plugin.toml` or isn't where
  the game looks.
- **"refused" in plugins.log:** the line says why: an `abi` this game doesn't support, a library built for the
  other architecture (32-bit for the 64-bit game or the other way round: stage it for the game's target), a
  library without the entry point, an `incompatible` plugin present, a `requires` missing, `init` returning an
  error.
- **"disabled"**, or a red line on the screen: the plugin panicked; the lines before say where.
- **The Windows DLL won't load:** build it with `sdk/stage.sh i686-pc-windows-gnu`, which links its runtime
  statically so that it imports only system DLLs. Rust's standard library needs Windows 10 or later.
- **Under Wine** the plugin lines don't reach the game's output: read the file.

## The SDK itself

The Cargo workspace is `sdk/` itself, so that the examples, Rust and C, are members next to the crates:

```
include/bh_plugin.h         the ABI, version 0.3: the source of truth (C99; modern compilers only, never MSVC 7.1)
rust/bh-sys/                raw bindings, generated from the header by tools/bindgen-sdk.sh and committed
rust/bh/                    the safe crate plugins use: Plugin, Registrar, Ctx, Render2d, CreatureId,
                            ShootableId, the payloads (Damage, DamageApplied, ShootableDamage, Input, Pad,
                            Buttons, GuiAction, GuiQuery), Config, export_plugin!
rust/bh-mock/               the mock host: the game's tables in Rust, recording log lines, draws and misuse
examples/                   the examples above
template/                   what sdk/new-plugin.sh copies
tests/abi_layout.c          every header struct's size, alignment and field offsets on i686 and on x86_64, as
                            _Static_asserts
tests/wine/loader.c         a tiny Windows host, to run the plugin DLLs under Wine
check.sh                    the whole check (below)
stage.sh, new-plugin.sh     above
```

```sh
sdk/check.sh                                   # bindings, header, layout, cargo test (host and i686), the
                                               # x86_64 libraries, DLLs, Wine
cd sdk && cargo test                           # the host (x86_64)
cargo test --target i686-unknown-linux-gnu     # the 32-bit build, run natively
cargo doc -p bh --open                         # the crate's documentation
```

`tools/bindgen-sdk.sh` regenerates bh-sys after a header change; `--check` fails if the committed bindings are
out of date. A plugin crate is `crate-type = ["cdylib", "rlib"]` (the rlib lets its tests load it) and must
keep `panic = "unwind"`; `bh` refuses to build with `panic = "abort"`.

## Licence

Everything here is under the repository's licence, GPLv3 (`../LICENSE`), for now. Whether plugins and the SDK
get an exception or a different licence is an open decision ([docs/plugins.md](../docs/plugins.md),
decision 10).
