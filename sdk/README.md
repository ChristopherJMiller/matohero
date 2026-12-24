# The plugin SDK: a modder's guide

![The hello, halve-damage and event-logger plugins in Piraka Bluff](../docs/images/plugin-halve-damage.jpg)

A plugin is a library the game loads at start-up: it gets the game's events (each frame, levels starting
and ending, creatures arriving and leaving, every hit), can change damage and pad input before the game
uses them, can set a creature's health, draws text and boxes on the screen, and reads a config file. You
write it in Rust with this SDK (or in C against the header alone); the same source builds for both port
builds, the Linux build (`libNAME.so`) and the clang-cl Windows exe (`NAME.dll`).

This guide goes from nothing to a plugin in the game. The ABI's details (the C structs, versioning, lifetimes,
threads) are in [docs/plugins.md](../docs/plugins.md); you don't need them to write a plugin.

## What you need

- The project's dev shell (`nix develop`): Rust 1.100 with the `i686-unknown-linux-gnu` and
  `i686-pc-windows-gnu` targets, the linker wrappers for both, and mingw-w64 for the Windows DLLs.
- A port build with plugins, from the game files you extracted ([README](../README.md#get-the-game-files)),
  after `port/deps/build.sh` as for the [Linux build](../README.md#linux):

  ```sh
  cmake -S . -B build-linux-plug -G Ninja --toolchain cmake/clang-linux-i686.cmake -DBH_PLUGINS=ON
  ninja -C build-linux-plug             # build-linux-plug/bionicle
  ```

  For Windows, the clang-cl build with `-DBH_PLUGINS=ON`, into `build-clang-plug/`.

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
sdk/stage.sh i686-unknown-linux-gnu OUT hello halve-damage    # the examples, by name
```

The game looks for plugin folders, in order:

1. `BH_PLUGIN_DIR`, if set: that folder only (under Wine a Windows path, `Z:\...` for a Linux folder);
2. `plugins/` in the user folder (on Linux `~/.local/share/EIDOS/BIONICLE Heroes/plugins/`, on Windows
   `%LOCALAPPDATA%\EIDOS\BIONICLE Heroes\plugins\`);
3. `plugins/` beside the exe.

So copy `OUT/my-plugin` into the user folder's `plugins/`, or point the game at `OUT`. For a headless test
session (docs/running.md, "Plugins"):

```sh
BH_PLUGIN_DIR=$PWD/OUT BH_PLAY_DIR=$PWD/build/scratch/me/play PLAYGAME_OWNER=me \
    tools/playgame start --linux --exe build-linux-plug/bionicle
```

`BH_NO_PLUGINS=1` loads none. A game built without `-DBH_PLUGINS=ON` (the default, and always the matching
MSVC exe) has no plugin support at all.

### plugins.log

The game writes `plugins.log` in the user folder (with `BH_PLUGIN_DIR`, in that folder): what it found, the
load order, each plugin's config keys, who subscribed to what, any conflicts, and every line your plugin logs
with the `log` crate. From a run with the examples and a plugin made from the template:

```
host: plugin ABI 0.2; log OUT/plugins.log
host: load order: event-logger, halve-damage, hello, my-plugin
host: halve-damage's config: 2 keys from its config.toml
[halve-damage] info: the player takes 50% of each hit
host: loaded halve-damage 0.1.0 (ABI 0.2) from OUT/halve-damage/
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

### Events (API v1, ABI 0.2)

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
abi = "0.2"              # the ABI it was built for: the game refuses another major or a newer minor
library = "my_plugin"    # libmy_plugin.so, my_plugin.dll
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

![The hello plugin's line on the title screen](../docs/images/plugin-hello.jpg)

In Piraka Bluff with halve-damage, a crab's hit takes a quarter of a heart instead of a half, and a green line
above the hearts counts the hits; `plugins.log` has each one ("player hit 1: damage 10 -> 5") and the total
at shutdown.

## Troubleshooting

- **Nothing happens.** Read `plugins.log`. If there is none, the game was built without `-DBH_PLUGINS=ON` or
  `BH_NO_PLUGINS` is set. If your plugin isn't in "load order", its folder lacks `plugin.toml` or isn't where
  the game looks.
- **"refused" in plugins.log:** the line says why: an `abi` this game doesn't support, a library without the
  entry point, an `incompatible` plugin present, a `requires` missing, `init` returning an error.
- **"disabled"**, or a red line on the screen: the plugin panicked; the lines before say where.
- **The Windows DLL won't load:** build it with `sdk/stage.sh i686-pc-windows-gnu`, which links its runtime
  statically so that it imports only system DLLs. Rust's standard library needs Windows 10 or later.
- **Under Wine** the plugin lines don't reach the game's output: read the file.

## The SDK itself

The Cargo workspace is `sdk/` itself, so that the examples, Rust and C, are members next to the crates:

```
include/bh_plugin.h         the ABI, version 0.2: the source of truth (C99; modern compilers only, never MSVC 7.1)
rust/bh-sys/                raw bindings, generated from the header by tools/bindgen-sdk.sh and committed
rust/bh/                    the safe crate plugins use: Plugin, Registrar, Ctx, Render2d, CreatureId, the
                            payloads (Damage, DamageApplied, Input, Pad, Buttons), Config, export_plugin!
rust/bh-mock/               the mock host: the game's tables in Rust, recording log lines, draws and misuse
examples/                   the examples above
template/                   what sdk/new-plugin.sh copies
tests/abi_layout.c          every header struct's i686 size, alignment and field offsets, as _Static_asserts
tests/wine/loader.c         a tiny Windows host, to run the plugin DLLs under Wine
check.sh                    the whole check (below)
stage.sh, new-plugin.sh     above
```

```sh
sdk/check.sh                                   # bindings, header, layout, cargo test (host and i686), DLLs, Wine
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
