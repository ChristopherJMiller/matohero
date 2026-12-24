# The plugin SDK

The C ABI and the Rust SDK for game plugins, as docs/plugins.md designs them, with a mock host so that all of it
builds and is tested without the game (docs/plugins.md 4.9). The game's side, the host in `src/plugin/` and the hook
points, is built into the port builds with the CMake option `BH_PLUGINS=ON` (docs/plugins.md 4.10).

## Layout

The Cargo workspace is `sdk/` itself (`sdk/Cargo.toml`), so that the examples, Rust and C, are members next to the
crates.

```
include/bh_plugin.h         the ABI, version 0.2: the source of truth (C99; modern compilers only, never MSVC 7.1)
rust/bh-sys/                raw bindings, generated from the header by tools/bindgen-sdk.sh and committed
                            (bindings_x86.rs for every i686 target, bindings_x86_64.rs for host tests)
rust/bh/                    the safe crate plugins use: Plugin, Registrar, Ctx, Render2d, CreatureId, the
                            v1 payloads (Damage, DamageApplied, Input, Pad, Buttons) and Config,
                            export_plugin!, the panic guard, the version and size checks, a log backend
rust/bh/tests/mock.rs       the SDK's behaviour against the mock host, in one process
rust/bh/tests/v1.rs         the same for ABI 0.2: level and creature events, the filters, config
rust/bh-mock/               the mock host: the core, bh.game, bh.render2d and bh.creature tables in Rust,
                            written from bh-sys alone (not from bh), recording log lines, draws and misuse
examples/hello/             the hello-world plugin (plugins.md 4.7), a cdylib, with plugin.toml
examples/hello-panic/       a hello that panics on frame 100, to show it is disabled and the game goes on
examples/hello-c/           the same plugin in C (hello.c, the header alone); build.rs compiles it per target
examples/halve-damage/      the player takes half of each hit (the damage filter; config.toml: percent)
examples/event-logger/      logs the level, creature and damage events, and shows the last ones on screen
tests/abi_layout.c          the i686 size, alignment and field offset of every header struct, as _Static_asserts
tests/wine/loader.c         a tiny Windows host, to run the plugin DLLs under Wine
check.sh                    everything below, in order
stage.sh                    builds examples for a target and lays them out as plugin folders for the game
                            (plugin.toml, config.toml if there is one, the library)
```

`tools/bindgen-sdk.sh` (in the repository's tools/) regenerates bh-sys; `--check` fails if the committed bindings
are out of date, if the three i686 targets would give different bindings, or if abi_layout.c's numbers and
bindgen's layout asserts disagree. Plugin authors need neither bindgen nor libclang.

## Building and testing

In the dev shell (flake.nix brings in nix/rust.nix: Rust 1.100.1 with the std for the host,
`i686-unknown-linux-gnu` and `i686-pc-windows-gnu`, bindgen, and the two linker wrappers):

```sh
sdk/check.sh                                   # the whole check, about a minute once built
cd sdk && cargo test                           # host (x86_64)
cargo test --target i686-unknown-linux-gnu     # the 32-bit build, run natively
cargo build --target i686-pc-windows-gnu -p hello   # target/i686-pc-windows-gnu/debug/hello.dll
```

- **i686-pc-windows-gnu** links with nixpkgs' mingw-w64 gcc through `i686-windows-gnu-cc`, statically
  (`+crt-static`, in `.cargo/config.toml`). A plugin DLL exports only `bh_plugin_entry` and imports only system DLLs;
  check.sh checks both with llvm-objdump. Rust's std needs Windows 10 or later.
- **i686-unknown-linux-gnu** links with clang 21 and lld against nixpkgs' 32-bit glibc through `i686-linux-gnu-cc`.
- A plugin crate is `crate-type = ["cdylib", "rlib"]`: with `rlib` too, cargo builds the library for the package's
  integration tests, which load it with `bh_mock::Host::load_library(&bh_mock::built_library("name"), "id")`.
- A plugin must keep `panic = "unwind"`; `bh` refuses to build with `panic = "abort"`.

## Running a plugin in the game

Build the game with `-DBH_PLUGINS=ON` (docs/plugins.md 4.10), then lay the plugins out as folders:

```sh
sdk/stage.sh i686-pc-windows-gnu OUT          # OUT/hello/{plugin.toml,hello.dll}, OUT/hello-panic/...
sdk/stage.sh i686-unknown-linux-gnu OUT       # OUT/hello/{plugin.toml,libhello.so}, ...
```

The game loads every `<id>/plugin.toml` folder from `BH_PLUGIN_DIR` if it is set (under Wine, a Windows path such
as `Z:\home\...`), otherwise from the user folder's `plugins/` and then the `plugins/` beside the exe, and writes
`plugins.log` in the user folder (docs/running.md, "Plugins").

## Writing a plugin

See `examples/hello/src/lib.rs` and the crate docs (`cargo doc -p bh --open`). In short: one type implementing
`bh::Plugin`, whose `init` registers closures with `reg.on_game_ready`, `reg.on_frame` and `reg.on_render_2d`, and
`bh::export_plugin!(Type, id = "my-plugin")`. Callbacks return `()` or `bh::Result<()>`; an `Err` is logged as a
warning, a panic disables the plugin.

ABI 0.2 (docs/plugins.md 4.11) adds `reg.on_level_start`, `on_level_exit`, `on_creature_spawned`,
`on_creature_removed`, `on_damage_applied`, and the filters `on_damage` and `on_input`, whose closures get the payload
mutably: every subscriber runs in order, each seeing the one before's changes, and the game acts on the last.
`reg.config()` reads the plugin's `config.toml` (with the user's `plugin-config/<id>.toml` on top).
`examples/halve-damage/src/lib.rs` is the smallest filter, `examples/event-logger/src/lib.rs` uses every event.

## Licence

Everything here is under the repository's licence, GPLv3 (`../LICENSE`), for now. Whether plugins and the SDK get
an exception or a different licence is docs/plugins.md Decision 10, which is open.
