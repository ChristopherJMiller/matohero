# Plugins: design for the plugin system and its Rust SDK

Unit plugin1, 2026-12-23, on main 82f16986. This is a design. Unit sdk1 (2026-12-23) built its SDK side against a
mock host: `sdk/` (sdk/README.md), with what the prototype changed in 4.9. Unit plugv0 (2026-12-23) built the game's
side, v0 on both port builds (clang-cl under Wine and native Linux): `src/plugin/` and three hook points, 4.10.
Chris's aim (2026-12-23): "I'm kind of hoping for plugins we can build a rust plugin sdk for it? so we can build in
safe languages most of the time, and it'll hook into our systems here effectively." The design below takes that as
three goals: plugins written mostly in safe Rust, hooks placed in the game's own systems (not only at the edges), and
the base game unchanged when no plugin is loaded.

The short version: hook points compiled into the source (events, filters, later exclusive overrides and registries),
compiled out of the MSVC matching build; a small, versioned C ABI of function tables with opaque, generation-checked
handles; a Rust SDK of a bindgen `-sys` crate over the C header plus a safe crate whose callbacks take a main-thread
context token and catch panics; plugins as folders with a manifest, a cdylib and optional data files that overlay
`bionicle.dat`; and v0 as three events and a text call in the port build, with an SDK and mock host that need no
game at all.

## Decisions for Chris

Each with the options and my recommendation (marked **rec**). Sections below give the reasons.

**Chris's answers, 2026-12-23:** 1-5 and 7-9 accepted as recommended; 6 approved as (a), and the prototype is built
(unit sdk1, 4.9); 10 deferred, so everything stays under the repository's GPLv3 for now. Each item says so too.

1. **Hook model** (section 2). (a) Hook points compiled into the source; (b) function detours, as the hook DLL does
   today; (c) (a) as the supported API plus an opt-in detour escape hatch later. **Rec: (a)** for v0-v2. Revisit (c)
   only when a plugin needs something a one-line source change can't give it. *Accepted (a), 2026-12-23.*
2. **Hook points in the MSVC matching build** (section 7). (a) Compiled out: `#if BH_PLUGINS`, which tools/build.py
   never defines, so the matching build is byte-identical; (b) compiled in everywhere. **Rec: (a), whatever is decided
   about the matching gate.** If the gate goes, the `BH_PLUGINS=0` build stays as the "vanilla" reference that the
   replay comparison checks the plugin build against. *Accepted (a), 2026-12-23.*
3. **Where v0 runs first** (section 8). (a) The clang-cl Windows build (CMake, unit clang1) once it boots; (b) our MSVC
   standalone exe (M4, unit boot1), with a second, non-matching MSVC build flavour; (c) a plugin variant of the hook
   DLL inside the original exe, which works today because every v0 host function is exact. **Rec: (a).** Start the
   SDK, the C header and a mock host now, since they need no game. Take (c) only if the clang exe is more than about
   two weeks from booting. *Accepted (a), 2026-12-23.*
4. **ABI shape** (section 3). (a) One small core table, plus subsystem tables fetched by name and version
   (`get_interface("bh.render2d", 0)`); (b) one table that grows forever; (c) C symbols exported from the exe that
   plugins link against. **Rec: (a).** *Accepted (a), 2026-12-23.*
5. **Source of truth for the ABI** (section 4). (a) A hand-written C header (`sdk/include/bh_plugin.h`), with the Rust
   bindings generated from it by bindgen and committed; (b) Rust first, with cbindgen writing the header; (c) an
   interface file plus a generator in tools/. **Rec: (a) now, (c) once a third language binding exists.**
   *Accepted, 2026-12-23.*
6. **Rust toolchain and Windows target** (section 4.4). Rust is not in the dev shell (no rustc or cargo on the
   development machine). (a) Add rustc with the `i686-pc-windows-gnu` and `i686-unknown-linux-gnu` standard libraries, and
   mingw-w64 from nixpkgs, to flake.nix; (b) `i686-pc-windows-msvc`, which needs the current MSVC CRT and Windows SDK
   import libraries to link on Linux (xwin, under Microsoft's licence); (c) both. **Rec: (a).** Plugin DLLs use the
   -gnu target with a static runtime and only the C ABI crosses into the clang-cl (MSVC-ABI) game. Use (b) only if a
   plugin needs an MSVC-only library. This is a download, so the ask-before rule applies. *Approved (a),
   2026-12-23; built by unit sdk1: Rust 1.100.1 from rust-overlay, pinned in flake.lock (4.4, 4.9).*
7. **Hot reload** (section 4.6). (a) None in v1; (b) a dev-only reload at a level boundary later; (c) full hot reload.
   **Rec: (a), then (b).** Rust cdylibs can't be unloaded safely in general. *Accepted, 2026-12-23.*
8. **Load order and conflicts** (section 2.5). (a) Each plugin's manifest declares `after`/`before` and a priority,
   and ties are broken by plugin id. Overrides are exclusive: a second claim refuses to load the later plugin, with a
   message. A file provided twice goes to the later plugin, and the conflict is reported. (b) A user-edited
   load-order file, Bethesda style; (c) filesystem order. **Rec: (a)**, with (b) added later as a user override.
   *Accepted, 2026-12-23.*
9. **Data mods** (section 6). (a) An overlay file system in `NuFileOpen`/`NuFileSize`/`NuFileExists`: loose files in
   mod folders override `bionicle.dat`, using the same relative paths as inside the dat; (b) rebuild `bionicle.dat`
   for each set of mods. **Rec: (a).** *Accepted (a), 2026-12-23.*
10. **Licence** (section 5). The repository is GPLv3. Under the FSF's reading, a plugin that runs in the game's
    process and shares its data structures forms one work with it. (a) Leave it as it is: plugins must be
    GPL-compatible. (b) Add a plugin exception for code that uses only the SDK interface, and license the SDK crates
    and header permissively. **Rec: decide before anything is published.** (b) if third parties are meant to write
    plugins. This is a licence change, so the ask-before rule applies. *Deferred, 2026-12-23: until then the
    SDK, like the rest of the repository, is GPLv3, and nothing in sdk/ presumes the answer.*

**Open since v1 (unit plugv1, 2026-12-24; 4.11).** Each is built as the recommendation, so nothing waits on it.

11. **`damage_applied` for a hit the game ignores.** The player's grace after a hit makes `SetHealth` ignore the
    next hits for a moment, so health doesn't change. (a) Fire anyway, with `health_before == health_after`, as for
    any hit that reached the apply step; (b) fire only when health changed or the victim died. **Rec: (a)**, as
    built: a plugin can tell the two apart from the payload, and with (b) it couldn't see those hits at all.
12. **The damage payloads' aggressor.** The design sketched a `bh_target` handle (creature, shootable or pickup).
    (a) A `bh_creature` now, 0 when no creature is behind the hit, and shootables later as their own handle kind in
    the same 32 bits; (b) define `bh_target` now. **Rec: (a)**, as built: nothing yet hands out shootable or pickup
    handles, so (b) would be a type with one kind.
13. **Where a user's plugin settings live.** (a) `plugin-config/<id>.toml` next to plugins.log (the user folder),
    on top of the plugin's own `config.toml`, so an update that replaces the plugin folder keeps them; (b) the user
    edits the plugin folder's `config.toml`; (c) one file for all plugins. **Rec: (a)**, as built, with the TOML
    subset 4.11 describes (no arrays yet).

**Open since v2 (unit plugv2, 2026-12-24; 4.12).** Each was built as recommended, so nothing waits on it.

14. **Two mods that change the same game file.** gui-mod replaces all of `gui/game_global.guic` to add ten lines, so
    a second mod that changes the title screen can't be combined with it. One of the two wins, with a conflict line.
    (a) Whole files only, as built. A mod that changes a game file ships the changes and a script that makes the
    file from the player's dat (gui-mod's `make-data.py`), never the game's data. (b) A patch format the host
    applies at load, such as "insert these lines after the line `Name MainMenu`" for text files, so that mods
    compose. **Rec: (a) now, (b) when a second mod needs the same file.** (b) is a format to design and keep stable.
15. **GUI names the game already has.** (a) Refused when the GUI is made, with a log line, as built. Overriding a
    game action is for v3, as an exclusive override claim (decision 8). (b) A plugin may replace a game action or
    query now. **Rec: (a).** The game's actions save, load and start levels; an override wants the claim rules
    first.
16. **Shootable damage: its own filter or the damage filter's.** (a) `BH_FL_SHOOTABLE_DAMAGE` with its own
    payload, as built; (b) `BH_FL_DAMAGE` with a target kind and a victim of 0 for shootables. **Rec: (a).** With
    (a), a 0.2 plugin sees the same hits as before, and the two payloads stay simple.
17. **Level things: read, or also add.** (a) v2 finds the level's named creatures, shootables and puzzles and reads
    them, as built; (b) also a registry of plugin things that a level's data names (`AddLevelExtraThing`).
    **Rec: (a) for v2, (b) in v3** with level data a mod changes. Nothing can name a plugin thing until a mod
    changes a level.
18. **What the overlay covers.** (a) Read opens of the dat's paths, from each enabled plugin's `data/` folder, as
    built. The sound streams, which the game reads out of the dat by offset, are not covered. (b) Also a callback
    for code plugins to provide files they make; (c) also the sound streams. **Rec: (a)**, with (b) and (c) when a
    mod needs them.

## 1. Where the game's systems are

Hook points go where the game already passes through a system once per event. These are the entry points, with their
file, line and original address. Status is from build/counted.json on 82f16986. Every function named as a v0 or v1
host is exact or counted, which matters only for option 3(c).

**Start-up and the main loop**

- `WinMain`, src/nu2api/nuwin32/pcapi.cpp:3277 (0x57b330, exact) calls `main` (src/game/biomain.cpp:56, 0x401ee0),
  which calls `NuMain` (src/game/main.cpp:2073). `NuMain` parses the command line in `SetOverrides` (main.cpp:2098,
  defined at main.cpp:1495), then runs `InitHardware` (main.cpp:2134; biomain.cpp:165). `NuInitHardware` opens
  `bionicle.dat` (pcapi.cpp:5512) and reads the `multithreaded` token (pcapi.cpp:5501). Next come the fonts,
  `InitCharBase`, `Game.Initialise` and `CreatureManager::Initialise`, and finally `StartGame` (main.cpp:2174,
  0x489480, exact).
- `StartGame` makes the GUI (`GUIMaker::Create(2)`, main.cpp:2206), registers the game's GUI actions and queries
  (`GUI_AddGameSpecificActions`, main.cpp:2210), plays the intro, starts the loader thread (`bgProcInit`,
  main.cpp:2234), loads the GUI data set, opens "Splash" (main.cpp:2252), and then runs `for (;;) PlayLevel();`
  (main.cpp:2259). The front end is a level too (the "FrontEndCode" thing, below), so menus run through the same
  loop.
- `PlayLevel`, main.cpp:426 (0x489320, exact): `LoadingScreenLoop_New(LoadLevelFn, 0)` (main.cpp:434), then
  `MainLevelLoop()` (main.cpp:439), then `Game.ExitLevel` (main.cpp:440), `Game.RemoveTempOnly`, and the
  end-of-level movies.
- `MainLevelLoop`, main.cpp:380 (0x489240, exact) runs `ProcessScreenDump()` until `Game.QuitLevelNow` is set.
  `ProcessScreenDump` (main.cpp:1348, 0x489000, exact) is one frame: `NuFrameBegin`, `MainProcessFrame()`
  (main.cpp:1371), each picture-in-picture window's `RenderPipWindow`, `MainRender2d(1, 2)` (main.cpp:1383), and then
  `NuFrameEnd` (main.cpp:1401), which sets `FRAMETIME`.
- `MainProcessFrame`, main.cpp:1408 (0x4886c0, exact): `Game.Process()` (src/game/gamesys.cpp:2331, the timers),
  `ProcessInputs()`, `theGuiMaker->Process(FRAMETIME)`, the in-game editor, `NuGScnUpdate`, `Game.Process(GamePad,
  jpad, paused)` (gamesys.cpp:3041, 0x450ec0, effective), texture and material animation, wind, and last
  `Game.UpdatePauseFlagAtEndOfFrame()` (main.cpp:1457).
- `NuFrameBegin`/`NuFrameEnd`, src/nu2api/nucore/nuapi.c:50/58: the frame clock (`NuTimeGet`). This is where a replay
  harness fixes time.

**Things: the game's managers**

- src/game/things.h: `struct Thing` is the base class of every manager. Its virtuals are `LoadLevelData`,
  `BeginLevel`, `ExitLevel`, `RemoveDependancies`, `Process`, `ProcessEvenWhenPaused`, `ProcessOnlyWhenPaused`,
  `ProcessLateEvenWhenPaused`, `Render`, `PostFxRender`, `PostRender`, `ResetGame`, `Reset`, `Effects` and `Display`.
  `operator new(size, clear)` bumps the level buffer (`DAT_0064ecd0`).
- src/game/things.cpp: `Things[75]` (things.cpp:39). `AddOnceOnlyThings` (things.cpp:84, 0x4ac0f0) makes
  GameManager, JiggyManager, SoundManager, DownloadManager, CutSceneManager, EffectsManager, GameAI and SceneManager.
  `AddLevelExtraThing` (things.cpp:131, 0x4ac680) makes things by the names a level's data asks for: "FrontEndCode",
  "Standard" (CreatureManager, TargetManager, WeaponManager, FPSPlayer, LevelManager, PickupManager, Help,
  RadarManager), "Camera" and "Credits". A level lists up to 4 of these (`leveldata_s::LevelExtraThingNames`,
  src/game/lev.h:633). `ProcessThings` (things.cpp:288, 0x4ad180, exact) runs the four process passes; it is called
  from `GameSystem::Process` (gamesys.cpp:3341). `RenderThings` and the related passes are at things.cpp:326 and
  after. `EnterLevelThings` and `ExitLevelThings` are called from `GameSystem::BeginLevel`/`ExitLevel`
  (gamesys.cpp:436, 496).

**Level load**

- `LoadingScreenLoop_New`, src/game/LoadingScreen.cpp:3065: with `multithreaded == 0` it runs
  `LoadingScreenLoop_NoBgLoad` (LoadingScreen.cpp:3122) on the main thread. Otherwise it posts `LoadLevelFn` to the
  background loader (`bgPostRequest`; `bgThreadMain`, src/nu2api/nucore/pc/bgproc_pc.c:59).
- `LoadLevelFn`, main.cpp:1089 (0x488340, exact; usually on the **loader thread**) runs `LoadStartFn` once
  (main.cpp:1003), `InitLevelObj`, `EffectsManager::LoadEffectsData`, `Game.LevelPreLoad`, the level editor data
  (`<path>/<name>.led`), wind and fade, `Game.AddLevelOnly`, and then `Game.BeginLevel` (gamesys.cpp:405). The
  current level is `CURLEV` (`(leveldata_s *)DAT_006509e8`, main.cpp:982), and its `Name` and `Path` are at
  lev.h:634-635.

**Characters and creatures**

- The creature pool: `CreatureManager::Initialise` makes `CreatureList::memblk` with
  `NuMemBlkCreateEx(0xf40, 0x30, 0xf, ...)` (src/game/creaturemgr.cpp:1300), 48 blocks of 0xf40 bytes. A creature's
  `m_id` is its block index (src/game/creature.cpp:4213), and the player's is 0x2f (creature.cpp:4210). The player is
  `DAT_00652cbc` (`FPSPlayer *`), which holds its Creature at +0x10 (creaturemgr.cpp, `ProcessPush`).
- Spawning: `CreatureManager::NewCreature` (creaturemgr.cpp:580, 0x41ab60, exact) and `AddDynamicCreature`
  (creaturemgr.cpp:597, 0x41ac30, exact); the spawn list is `SpawnList`, creaturemgr.cpp:796. Removal:
  `CreatureManager::RemoveCreature` (creaturemgr.cpp:755, 0x41c0f0, exact), which unlinks the creature, destroys it
  and frees its block.
- The per-frame update: `CreatureManager::Process` (creaturemgr.cpp:1337, 0x41d150, exact) runs the AI system
  (`AISysProcess`, `ManageAICreatures`), line-of-sight, then `m_Creatures.ProcessBegin()`, `ProcessAi()` and
  `ProcessMove()` (creaturemgr.cpp:1379; the list loops are at creature.cpp:1449, 1499 and 1508), and then
  `ProcessPush`. The player: `FPSPlayer::Process`, src/game/player.cpp:5066.

**Damage**

- `TargetInfo` (src/game/shootable.h:155) carries `DamageFn` (+0x3c, type `TARGETDAMAGEFN`, shootable.h:151) and
  `DamageFnDataParent`. Creatures set `Creature::TargetDamageCallback` and `HitTargetDamageCallback`
  (creature.cpp:4298, 4327). Shootables set `ShootableDamageFn` (src/game/levelmgr.cpp:6476).
- Callers of `DamageFn`: `TargetManager::SplashDamage` (src/game/target.cpp:238, the call at about :336),
  `CollideContactDamageTargets` (target.cpp:1267, at :1288), `WeaponManager::DamageTarget`
  (src/game/WeaponManager.cpp:927), `WeaponManager::ProcessBullets` (WeaponManager.cpp:1264, at about :1427), and the
  blast in levelmgr.cpp:3447. Each loads `Target->DamageFn` before its impulse stores, in the original's order.
- Receivers: `Creature::TargetDamage` (creature.cpp:4091, 0x40d4b0, effective; it applies the ×4 cheat and the Lego
  drop) calls `Creature::GenericDamage` (creature.cpp:3923, 0x409070, exact). `GenericDamage` takes the player's
  health from `FPSPlayer::PlayerHealth`, applies invulnerability, the elemental multipliers and the Toa strength, and
  stores health. `Creature::HitTargetDamage` (creature.cpp:4127, exact) handles sub-targets, and
  `Creature::ApplyContactDamage` (creature.cpp:2327) handles contact damage.

**GUI and menus**

- `GUIMaker` (src/gameapi/gui/guimaker/): .gui scripts call named actions and queries. Their types are `GUIACTIONFN`
  and `GUIQUERYFN` (guimaker.h:309-310), registered with `GUIActionList::NewAction` and `GUIQueryList::NewQuery`
  (guimaker.h:328, 334). The game's own tables are `GUI_AddGameSpecificQueries` (src/game/GuiGame.cpp:8353) and
  `GUI_AddGameSpecificActions` (GuiGame.cpp:8636), for example `NewAction("ResumeGame", GUI_ResumeGame)`. The
  per-frame calls are `theGuiMaker->Process` (in `MainProcessFrame`) and `theGuiMaker->Render()` (in
  `MainRender2d`, main.cpp:1307).
- The debug and editor menus (`EDUIMENU`, for example `EdGameFlagsCreate`, gamesys.cpp:1015) are drawn by `edmainRender`
  and `DrawMenu`.

**Files**

- `NuFileOpen`, src/nu2api/nucore/nufile.c:945 (0x567470, exact): if the path names no device and a dat is current
  (`curr_dat`, set by `NuDatSet`, nufile.c:424), it reads from the dat through `NuDatFileOpen` (nufile.c:901, 0x567270,
  effective). That path never falls back to a loose file, and the dat allows one open file at a time
  (`ndh->dfhandle`). The other entry points are `NuFileSize` (nufile.c:1052, which looks up the dat first),
  `NuFileLoadBuffer` (nufile.c:1354) and `NuFileExists` (src/nu2api/nucore/pc/nufile_pc.c:38). File reads run on the
  loader thread under `file_criticalsection`.

**Rendering**

- `RenderPipWindow` (main.cpp:348, 0x488f40, exact) runs `MainRender3d` (main.cpp:333; `DrawObj`), `MainRenderFx`
  (main.cpp:1223: debris, fog, lights, bloom, motion blur, depth of field, shadows) and `Game.RenderPostFx`.
  `GameSystem::Render`/`PostRender` (gamesys.cpp:279, 300) call `RenderThings`/`PostRenderThings`.
- `MainRender2d` (main.cpp:1289, 0x488de0, exact) works inside one 2D scene: tints (its full-screen
  `NuRndrRect2di(0, 0, 0x2800, 0xf00, ...)`, main.cpp:1296), `Game.Display()`, the GUI, `DrawMenu`, rain and the
  editor. The scene ends with `NuRndrEndScene()` at main.cpp:1325. The primitives are `NuRndrBeginSceneEx` and
  `NuRndrEndScene` (src/nu2api/nu3d/pc/nurndr.c:321, 1110), `NuRndrRect2di` (src/nu2api/nu3d/pc/nurndr2d.c:113),
  `NuQFntPrintEx(fnt, x, y, origin, fmt, ...)` (src/nu2api/nu3d/nuqfnt.c:886, 0x538350, exact), and
  `NuQFntSetColour`/`NuQFntSetScale` (nuqfnt.h:129-130). `system_qfont` is the debug font (main.cpp:2139).

**Input and configuration**

- `ProcessInputs` (main.cpp:469, 0x4862e0, exact) reads both pads (`NuPs2ReadPad(jpad[i])`, main.cpp:483) and turns
  them into `GamePad` (`Game.InterpretPad`, main.cpp:502). On the PC, `NuPadRead` (pcapi.cpp:2764) maps keyboard and
  mouse through the input runtime, whose default bindings are in `InputCreateCallback` (biomain.cpp).
- Named flags: `GameSystem::SetGenFlag(name, val)` (gamesys.cpp:174) over `GenFlagLists`. Config tokens use
  `NUFPCOMJMP` tables of `{name, handler}` (src/nu2api/nucore/nufpar.h:13), for example `creat_tab` in
  src/game/creaturedata.cpp:345 with `{"HEALTH", xHealth}`.

**Threads.** The game logic and rendering run on the main thread. The loader thread (bgproc_pc.c:59) runs level loads
and file reads, and the sound code has its own workers. The hook trace's offmain.txt lists 1393 hooked functions
called off the main thread on the smoke route (docs/roadmap.md, round 61).

## 2. Hook model

### 2.1 Options

**(a) Compiled-in hook points.** A line in the source, such as `BH_HOOK_RENDER_2D();`, calls the plugin layer, and the
plugin layer dispatches to the plugins that subscribed. This is what Ship of Harkinian's GameInteractor does
(`DEFINE_HOOK(OnActorUpdate, ...)`, then `ExecuteHooks<...>` at each site), and what sm64coopdx's
`hook_event(HOOK_MARIO_UPDATE, ...)` does with Lua on top.

- For: the hook is part of the source, so every compiler (MSVC 7.1, clang-cl, clang for Linux) sees a call that may
  write memory. Nothing is held in a caller-saved register across it, and no load is kept across it. The hook DLL's
  two fragility classes cannot occur at a hook point (2.2). Its signature is ours to design: C types and handles,
  not `thiscall` member functions or decomp-era struct layouts. It survives refactors, renames (`Field0a0`,
  `Func_49f990`) and compiler changes. It can be placed exactly where the state is well defined, for example after
  the original's stores complete.
- Against: each new hook point is a source change and an ABI addition. Plugin authors depend on us to add points, and
  a point nobody asked for doesn't exist.

**(b) Function detours.** The plugin patches a function's entry with a jump, as tools/hook/hookmain.c's `patch()`
does to the original exe (`jmp rel32` at each `bh_hooks[]` address). N64: Recompiled's `RECOMP_HOOK`/`RECOMP_PATCH`
hook any function by symbol too, but that runtime recompiles the hooked function with hook slots instead of patching
bytes.

- For: any function can be hooked without asking, which is good for experiments.
- Against, from what this project has already measured:
  - **Inlined code has no entry.** `AddThing` is `__forceinline` (things.cpp:74). The PS2 inlined
    `Creature::RemoveDependancies` into the list's version (creature.cpp:1457). MSVC 7.1 /Ob1 inlines what is
    declared inline, and clang inlines what it likes. The set of detourable functions changes with the compiler and
    with every build.
  - **Identical-code folding merges functions.** Both links use /OPT:ICF (Decisions, 2026-12-22). Detouring the folded
    `NuMtxCopy` at 0x414140 detours 24 copies. `NuEmptyFolded` is one empty body behind hundreds of casts: PlayLevel
    alone calls it twice as stand-ins for PS2 debug calls (main.cpp:437-438). A detour can't tell its callers apart.
  - **Callers can rely on caller-saved registers.** MSVC knows that a same-file callee it compiled first leaves a
    register alone, and it keeps a value there across the call. `ClosestPointsLineLine` keeps its destination in ecx
    across both `Clamp01` calls (orig 0x5a43c2, 0x5a4443). A detour on `Clamp01` that uses ecx breaks our build only.
    `TargetManager::HitTarget`/`HitTargetElectric` had the same problem across `NuMtxCopy` until e19 (docs/matching.md,
    "Reliance on a caller-saved register across a call"). LTO and clang's inter-procedural optimisations add more
    cases.
  - **Callers keep loads across calls they know write no memory.** `SetCutscene`'s `NuStrIStr` and
    `MapRoomStuff::Process`'s `NuSpecialGetDrawMtx` are accepted as the same behaviour (Decisions, 2026-12-22) only
    because the callee writes nothing. A detour that makes such a callee write exposes a different order of loads
    and stores. The equivalence phase restored the original's order in 21 + 8 counted functions for this reason
    (e21, e22).
  - **The calling convention depends on the platform.** A C++ member function is `thiscall` (this in ecx) on Windows
    i686, but takes `this` on the stack (Itanium C++ ABI) on Linux i686. Many targets (`Creature::GenericDamage`,
    `GUIMaker::Render`) are member functions, so a Rust detour would need per-platform shims.
  - **Signatures are decomp-era internals.** Every rename or retyping in src/ breaks plugins silently. N64:
    Recompiled's guide calls a callback signature mismatch "undefined behavior". SKSE's history is a sequence of
    breakages, one for each game update (addresses, then struct layouts, then the address database encoding).
    Appendix A has the details.

**(c) Mixed.** Compiled-in points as the supported, versioned API, plus an unsupported detour facility by symbol name
for experiments. Clang has `-fpatchable-function-entry` and MSVC has `/hotpatch`, so this could be added later
without changing the ABI.

**Rec: (a).** We have the source, so the cost of (a), a pull request per new hook point, is small, and everything
(b) costs is a class of bug this project spent the equivalence phase removing. If (c) is added later, it should
detour only functions marked `noinline`, outside ICF (`/OPT:NOICF` for that object, or a unique body), and should
refuse members. That is a lot of conditions, which is why it isn't in v0-v2.

### 2.2 What compiled-in points avoid, and what they don't

The dispatch is an out-of-line call to a function the compiler can't see into. At that call the compiler must
assume all escaped memory may change, and it may keep nothing in eax/ecx/edx. Neither hook-DLL fragility class (above)
can occur at a hook point. Two hazards remain, and each placement must be checked for them:

- **Rounding points.** At every call the x87 stack must be empty, so a float temporary that is live across the hook
  call gets stored and reloaded at its declared precision. MSVC 7.1 always uses x87, and clang does too if built with
  `-mfpmath=387`. That store is a new rounding point (docs/matching.md, "Rounding points"). Place hooks where no float
  temporary is live: at a function's entry or exit, next to a call the code already makes (the stack is empty there
  anyway), or between statements whose float results are already stored. 7.2 gives the check.
- **Observed order.** A plugin that reads game memory during a hook sees whatever the code has stored by then.
  Where our order of independent stores differs from the original's, a plugin sees a state the original never had.
  The equivalence phase's order fixes (e21, e22) make this rare in counted functions. The rule: put a hook point
  after a function's stores complete or before they start, never in the middle of a run of stores that the original
  orders differently.

### 2.3 Four kinds of hook point

1. **Events (observe).** The game tells plugins that something happened: `frame`, `render_2d`, `level_start`,
   `level_exit`, `creature_spawned`, `creature_removed`, `damage_applied`. A subscriber can't change the outcome
   through the event. It can call the API, but state-changing calls are deferred to a safe point (3.8). Every
   subscriber runs.
2. **Filters (modify).** The game hands plugins a value before it acts on it, and the plugins may change it:
   `damage` (amount, type, cancel) and `input` (the pads after `NuPs2ReadPad`). Subscribers run in order. Each sees
   the previous subscriber's result and may change the payload, including a `cancel` flag. Every subscriber runs,
   even after a cancel, and the game acts on the final payload. Harmony and HarmonyX disagree on whether a skip stops
   later prefixes (Appendix A), so we state it here: everyone runs, and the cancel flag is visible to all.
3. **Overrides (replace), v3 and later.** A plugin replaces one behaviour and is handed the original as a function to
   call, for example a creature type's AI step. Each override point has at most one owner. A second claim is a load
   error that names both plugins, as N64: Recompiled's `ModConflict` does. Overrides are the last resort: a filter
   or event almost always does the job and composes.
4. **Registries (extend).** A plugin adds named things the game's data can refer to:
   - GUI actions and queries for .gui scripts, registered next to `GUI_AddGameSpecificActions`/`Queries`
     (GuiGame.cpp:8636, 8353);
   - level things a level's data can name (`AddLevelExtraThing`, things.cpp:131);
   - later, config tokens (`NUFPCOMJMP` tables) and debug menu entries.
   Registries are where code plugins and data mods meet (section 6).

### 2.4 The first hook points

| Kind | Name | Where (after which line) | Thread | Stage |
|---|---|---|---|---|
| event | `game_ready` | `StartGame`, after the GUI data set loads and "Splash" opens (main.cpp:2252) | main | v0 |
| event | `frame` | `MainProcessFrame`, before `Game.UpdatePauseFlagAtEndOfFrame()` (main.cpp:1457) | main | v0 |
| event | `render_2d` | `MainRender2d`, before its `NuRndrEndScene()` (main.cpp:1325) | main | v0 |
| event | `level_start` | `PlayLevel`, after `LoadingScreenLoop_New` returns and `Game.Reset()` (main.cpp:434-435) | main | v1 |
| event | `level_exit` | `PlayLevel`, after `MainLevelLoop()` and before `Game.ExitLevel` (main.cpp:439) | main | v1 |
| filter | `input` | `ProcessInputs`, after the `NuPs2ReadPad` loop (main.cpp:481-488) | main | v1 |
| event | `creature_spawned` | `CreatureManager::NewCreature`, after `m_Creatures.Add(cr)` (creaturemgr.cpp:589) | main | v1 |
| event | `creature_removed` | `CreatureManager::RemoveCreature`, before `m_Creatures.Unlink(cr)` (creaturemgr.cpp:789) | main | v1 |
| filter | `damage` | `Creature::GenericDamage` entry (creature.cpp:3923), before any state changes | main | v1 |
| event | `damage_applied` | `Creature::GenericDamage`, after health is stored | main | v1 |
| registry | GUI actions/queries | after `GUI_AddGameSpecificActions`/`Queries` (main.cpp:2210-2211) | main | v2 |
| registry | level things | `AddLevelExtraThing`, for names the game doesn't know (things.cpp:131) | loader | v2 |
| registry | files | `NuFileOpen`/`NuFileSize`/`NuFileExists` (section 6) | any | v2 |

Notes on placement:

- `frame` fires once per game frame, on menus too (the front end is a level), and after the GUI and game logic.
  `ctx.paused()` reports `Game.Paused()`. The safe point for deferred commands is right after it.
- `render_2d` runs inside the scene `MainRender2d` began, after the GUI and menus, so plugin text draws on top.
- `damage` sits at `GenericDamage`'s entry and not at the five `DamageFn` call sites. The entry is one place, every
  creature path goes through it, and no float is live there. The call sites load `Target->DamageFn` among x87 work
  in the original's order (target.cpp:330, WeaponManager.cpp:954). Shootables (`ShootableDamageFn`) get their own
  filter later. The payload's amount is after `TargetDamage`'s ×4 cheat and before the elemental and Toa multipliers.
- `level_start` and `level_exit` fire on the main thread. `LoadLevelFn` usually runs on the loader thread, so v0-v2
  run no plugin code during a load. The level-thing registry (v2) fits this: the host creates its proxy Thing on the
  loader thread (`AddLevelExtraThing`, then `EnterLevelThings` from `GameSystem::BeginLevel`), and the plugin's
  callbacks for it start at `level_start`. The file registry is the exception (3.8). A `level_loading` event on the
  loader thread can come later, for plugins that are `Send`.
- `creature_spawned` fires for every creature from the pool: `NewCreature` holds the only `new (1) Creature`
  (creaturemgr.cpp:582). Its callers (`AddDynamicCreature`, `AddDynamicSplineCreature` and `ManageAICreatures`,
  creaturemgr.cpp:597, 607, 1117) set the position and script afterwards, so the event carries the handle only, and
  the plugin reads the position on its next `frame`.
- *As built (4.11):* the v1 rows are in, at the lines 4.11's table gives (main.cpp:438, 443, 493;
  creaturemgr.cpp:592, 792; creature.cpp:3936, 4078). `damage_applied` sits at GenericDamage's `done:` label, the
  one end every applying path reaches. The player isn't made by `NewCreature`, so it has no `creature_spawned`; and
  a level's creatures go at its exit without `RemoveCreature`, so they have no `creature_removed` (their handles go
  stale at `level_exit`).

### 2.5 Ordering and conflicts

- **Load order** is computed from the manifests before any plugin code runs. The `after` and `before` lists are hard
  edges, and a cycle is an error that names the cycle. Ties are broken by `priority` (lower first), then by plugin id
  in byte order. Never filesystem order. This is LOOT's approach: hard edges plus stable tie-breaks (Appendix A).
- **Subscriber order** within one hook: an `order` value per subscription (int, default 0, lower first), then the
  load order. A plugin that must see damage after a balance mod sets `order = 100`, or declares `after = ["balance"]`.
- **Compatibility is data.** `abi = "0.1"` in the manifest is checked before the library loads. A plugin's code is
  never asked whether it is compatible (SKSE's lesson). `incompatible = ["id", ...]` refuses to load both, as in
  sm64coopdx's tokens.
- **Conflicts that are errors:** two overrides of one point, a missing required dependency, an ABI major mismatch, or
  an ABI minor newer than the host's. **Conflicts that are reports:** two plugins providing the same data file (the
  later in load order wins), and two plugins registering the same GUI action name (the later wins). Both are listed in
  `plugins.log` at start-up.

### 2.6 The hook macros

MSVC 7.1 has no variadic macros (they arrived in Visual C++ 2005), and the matching build must still compile files
that contain hook points. So each hook point gets its own fixed-arity macro in `src/plugin/bh_hooks.h`. The disabled
form is an empty statement, so the preprocessor removes it before MSVC sees anything:

```c
/* src/plugin/bh_hooks.h: the hook points the game calls. Fixed arity (MSVC 7.1 has no __VA_ARGS__). */
#ifndef BH_HOOKS_H
#define BH_HOOKS_H
#if BH_PLUGINS
#ifdef __cplusplus
extern "C" {
#endif
enum { BH_HP_GAME_READY, BH_HP_FRAME, BH_HP_RENDER_2D, BH_HP_DAMAGE, /* ... */ BH_HP_COUNT };
extern unsigned char bh_live[BH_HP_COUNT]; /* nonzero once some plugin subscribed */
void bh_fire_game_ready(void);
void bh_fire_frame(void);
void bh_fire_render_2d(void);
int bh_filter_damage(void *victim, int *damage, int *type, void *aggressor); /* nonzero: cancelled */
#ifdef __cplusplus
}
#endif
#define BH_HOOK_GAME_READY() do { if (bh_live[BH_HP_GAME_READY]) bh_fire_game_ready(); } while (0)
#define BH_HOOK_FRAME() do { if (bh_live[BH_HP_FRAME]) bh_fire_frame(); } while (0)
#define BH_HOOK_RENDER_2D() do { if (bh_live[BH_HP_RENDER_2D]) bh_fire_render_2d(); } while (0)
#define BH_FILTER_DAMAGE(victim, damage, type, aggressor, on_cancel) \
    do { \
        if (bh_live[BH_HP_DAMAGE] && bh_filter_damage((victim), (damage), (type), (aggressor))) { on_cancel; } \
    } while (0)
#else
#define BH_HOOK_GAME_READY() ((void)0)
#define BH_HOOK_FRAME() ((void)0)
#define BH_HOOK_RENDER_2D() ((void)0)
#define BH_FILTER_DAMAGE(victim, damage, type, aggressor, on_cancel) ((void)0)
#endif
#endif
```

At the site:

```cpp
int Creature::GenericDamage(int Damage, int DamageType, TargetInfo *Aggressor, SUBTARGET *sub, int Flags) {
    ...locals...
    BH_FILTER_DAMAGE(this, &Damage, &DamageType, Aggressor, return 0);
    if (m_IsPlayer != 0) {
```

- The `bh_live` test keeps the no-subscriber path to one byte load and a branch. Arguments are evaluated only when
  a plugin subscribed, so the disabled path has no side effects.
- `bh_live` is written only between frames, at load and when the plugin set changes, never during a frame.
- Taking `&Damage` makes the local addressable in the plugin build. That changes the register allocation of
  `GenericDamage` in that build only, not its behaviour, and is checked as in 7.2. The `on_cancel` argument is the
  game's own early return (`return 0`, as the function already does for gold damage).
- `__LINE__` must not move anything: adding lines to a file shifts it. Today nothing in src/ uses it. The
  `NuMemAlloc`/`NuMemFree` macros that do (src/nu2api/nucore/numem.h:46-47) have no callers, and the code passes the
  original's line numbers explicitly (main.cpp's `NuMemAllocFn(..., ".\\main.cpp", 4147)`). The hook review
  checklist keeps it that way.
- src/plugin/ is not in tools/build.py's `PROJECTS`, so the matching build never compiles the host. The CMake build
  adds it when `BH_PLUGINS=ON`, from a "port-only" source list kept next to the shared file list that unit clang1 is
  making.
- *As built (4.11):* `bh_hooks.h` has eleven macros, the four of v0 and seven of v1, each with its place in the
  file's header comment. The damage site is as above. The two damage points have a `bh_live` byte each
  (`BH_HP_DAMAGE`, `BH_HP_DAMAGE_APPLIED`); the level pair shares one, and so does the creature pair.

## 3. The ABI

### 3.1 Shape

- **A plugin exports one symbol**, `bh_plugin_entry`, which returns a constant descriptor: its ABI version, id,
  version and `init`/`shutdown` functions. The game exports nothing. A plugin links against no game symbol, so there
  are no exe exports on Windows, no `-rdynamic` on Linux, and no import library to ship.
- **The host passes `init` a core table** (`bh_core`): logging, subscribing, the plugin's folder, and
  `get_interface(name, version)`, which returns a subsystem table (`"bh.game"`, `"bh.render2d"`, `"bh.creature"`,
  `"bh.gui"`, `"bh.file"`) or NULL. This is Source's `CreateInterface` with version strings, kept per subsystem
  (Appendix A). A plugin asks only for what it uses, and an old version of a table can be kept alive behind a shim
  after a new one appears.
- **Each table starts with `uint32_t size`** and only grows at the end within a major version. A plugin checks
  `size` before calling a function added in a later minor version, and the SDK does that check for Rust. The same
  rule applies to every payload struct: `size` first, fields appended only.
- **Two opaque pointer types:** `bh_host *` (one per plugin, valid from `init` to `shutdown`) and `bh_ctx *` (valid
  only during one callback, main thread). Every game-state function takes a `bh_ctx *`, so it can't be called
  outside a callback by construction.

### 3.2 Versioning and stability

- `BH_ABI_MAJOR.MINOR`. Minor adds functions, tables and payload fields at the end. Major is anything else. The host
  loads a plugin whose major equals its own and whose minor is not newer than its own. A plugin built for minor N
  runs on any host with minor N or later.
- Before 1.0 (the v0-v2 stages), any minor may break; 0.x plugins are rebuilt with the game. 1.0 is declared when
  Linux runs (M6), creature handles have lived through a release, and a C plugin and a Rust plugin both build from
  the header.
- Deprecation: a table version that is replaced stays available for one major version behind a shim, as Source keeps
  `VEngineServer021`/`022` next to `023`. OpenRCT2's `targetApiVersion` (which keeps an old behaviour per declared
  version) is a good model if a behaviour, not a signature, has to change.
- The header has a test: `sdk/tests/abi_layout.c` asserts every struct's size and field offsets with
  `_Static_assert`, for each target (a table for i686 and, since plug64, one for x86_64). bindgen emits the same
  checks as Rust layout tests. A layout change that isn't a major bump fails both.

### 3.3 Types allowed across the ABI

These rules exist because the host and plugins are built by different compilers for three targets: clang-cl (MSVC
ABI), mingw-w64 or rustc's `-gnu` target, and Linux i686. They also keep the header pointer-width clean: on Linux
x86_64 (4.13) only the layout changes, where a pointer is.

- **Allowed:** `int32_t`/`uint32_t`, `uint8_t` arrays, `float`, data pointers, function pointers with `BH_CALL`
  (`__cdecl`), and the structs below built from these.
- **Not allowed:**
  - `bool`, which has no common size between C89 and C++; use `int32_t`.
  - C `enum` types in signatures or structs, because a Rust `enum` holding an unknown value is undefined behaviour.
    Use `uint32_t` with `#define`d constants, and bindgen maps them to constants.
  - `double`, `int64_t`/`uint64_t` and `long double` in structs. On Linux i686 they align to 4 inside structs; on
    Windows (MSVC and mingw) to 8. `long double` is 8 bytes on MSVC and 12 with gcc.
  - Structs passed or returned by value. Small-struct returns use registers on Windows i686 and a hidden pointer on
    Linux i686. Use out-pointers.
  - `wchar_t`, which is 2 bytes on Windows and 4 on Linux.
  - `FILE *`, `malloc`/`free` across the boundary, and C++ types. The host's CRT and the plugin's are different
    libraries.
- **Strings** are `bh_str { const char *ptr; uint32_t len; }`, UTF-8 and not NUL-terminated (3.6).
- **Vectors** are `bh_vec3 { float x, y, z; }` and `bh_vec4`, which have the same layout as `NUVEC`/`VuVec`, so the host
  can copy them without conversion.
- **Calling convention:** every function in the ABI is `__cdecl` on Windows and the default on Linux (`BH_CALL`).
  Rust's `extern "C"` is the same on all three targets. `thiscall`, `fastcall` and `stdcall` never cross.

### 3.4 Game objects: opaque handles and accessors

The game's C++ objects are not exposed by layout. Plugins see handles and call accessors:
`creature_position(ctx, h, &out)`, `creature_health(ctx, h)`, `creature_set_health(ctx, h, v)`.

- The decomp's struct and field names are still changing (`Field0a0`, `DAT_00652cbc`, `Func_49f990`). A layout in the
  ABI would freeze our current understanding.
- The layouts themselves are fixed: the data files are loaded in place, and the sizes are asserted
  (things.cpp:51-66). But the meanings of fields aren't settled, and a field's meaning is what a plugin depends on.
- Vtables (Thing's 15 virtuals; `Creature`) and inheritance (`FPSPlayer` holds its Creature at +0x10) can't be
  expressed across a C ABI without per-platform shims (2.1, the calling-convention point).
- An accessor can validate a handle, and a raw pointer can't.

The exceptions are plain value types (`bh_vec3`, `bh_vec4`, `bh_mtx`) and payload structs designed for the ABI.

### 3.5 Lifetimes: handles with generations

The engine reuses memory, so a pointer kept across frames can end up pointing at a different object:

- creatures come from the 48-block `CreatureList::memblk` pool and are freed by `RemoveCreature` (creaturemgr.cpp:791);
- Things and most level objects are bump-allocated in the level buffer and wiped at level exit (`RemoveTemporaryThings`,
  things.cpp:208). `PlayLevel` then fills the buffer with 0xcd (main.cpp, end of `PlayLevel`);
- a `TargetInfo` is embedded in its owner (a creature, a shootable or a pickup), so an aggressor pointer dies with its
  owner.

A handle is a `uint32_t`, with 0 meaning none. The low 12 bits are a slot and the high 20 bits a generation. The
host's plugin layer keeps one side table of generations per kind (`uint32_t creature_gen[48]`), outside the game's
structs, whose sizes must not change. The table is bumped at the existing lifetime points: `NewCreature`
(creaturemgr.cpp:580) and `RemoveCreature` (creaturemgr.cpp:755) for creatures, and every level-scoped slot at
`level_exit`. Every accessor checks the generation first. A stale handle returns "gone"
(`BH_ERR_STALE`), never a different creature. Handles are a different C typedef per kind (`bh_creature`,
`bh_target`), and a different Rust newtype per kind (`CreatureId`), so a creature handle can't be passed where a
pickup is expected.

Borrowed pointers, for example a `bh_str` returned by `level_name`, are valid only until the callback returns. In
Rust their lifetime is tied to the context (`&'ctx str`).

### 3.6 Strings and text

- **Into the game:** UTF-8 `bh_str`. The host copies the string into a NUL-terminated buffer and converts it to the
  game's code page. The game's text is 8-bit, drawn by `NuQFntPrintEx`, with a wide path (`NuQFntPrintCharW`) for
  some languages. Characters the font lacks become '?'. The host never stores the plugin's pointer.
- **Out of the game:** a `bh_str` borrowed until the callback returns, converted to UTF-8 in a per-call scratch
  buffer, or written into a caller-provided buffer (`char *buf, uint32_t cap`, returning the length needed).
- Names that are identifiers (GUI action names, level names, flag names) are ASCII and matched case-insensitively,
  as the game's `NuStrICmp` does (things.cpp:133).

### 3.7 Memory ownership

- Whoever allocates frees. The host never frees plugin memory, and a plugin never frees game memory. No API returns
  memory the caller must free.
- **Plugins never allocate from the game's allocators.** The level buffer (`DAT_0064ecd0`), `BigBuffer`, the
  `NuMemBlk` pools and `NuMemAllocFn` all have fixed budgets. One extra allocation shifts every later address in the
  buffer and can push a level over its budget. That changes behaviour even when the plugin does nothing else.
  `LoadLevelFn` records the buffer each level used (`BufferSizeUsed`, main.cpp:1134). Plugins use their own heap:
  Rust's global allocator, or `malloc` for C.
- The same holds for the host: a plugin "Thing" made for a level (v2) lives in host storage, not in the level
  buffer, so the level's allocations stay where they were. `Things[75]` has room: the "Standard" set plus the
  once-only things is about 18.
- **Plugin data attached to game objects** is kept by the plugin, keyed by handle (`HashMap<CreatureId, MyData>`), and
  cleared on `creature_removed`. The host offers no "user data slot" in game objects.
- Save data: plugins never write into the game's save files (`savegame_0`), which must stay readable by the original.
  A plugin gets a sidecar file next to the save slot, through `bh.save` (v3).

### 3.8 Threads, re-entrancy and deferred commands

- Every v0-v2 callback runs on the main thread, and `bh_ctx *` is only valid there. The one exception is the file
  registry (v2): file opens run on the loader thread, so a file provider must be thread-safe. Its Rust type is
  `Send + Sync` and it gets no `bh_ctx`.
- **No re-entrant callbacks.** A plugin call that would make the game fire an event (spawning a creature fires
  `creature_spawned`; applying damage fires `damage`) doesn't run immediately. It is queued and applied at the safe
  point after `frame` (2.4), outside every game list iteration. That keeps the game's loops safe (`ProcessMove`
  walks `m_Creatures` while a plugin's damage filter runs), and it means a plugin's `&mut self` is never aliased
  (4.3). The one-frame delay is documented per call. Ship of Harkinian defers unregistering in the same way
  (Appendix A).
- Reads are immediate: `creature_health` during a filter returns the value at that moment.

### 3.9 Floating point and the stack

- **x87 state.** Direct3D 9 sets the x87 precision control to 24 bits unless the device is created with
  `D3DCREATE_FPU_PRESERVE`, and the game's float behaviour depends on its control word. A C plugin that calls
  `_controlfp` would change the game's arithmetic. The host saves the x87 control word and MXCSR before each plugin
  call. Debug builds compare and log if they changed, and every build restores them. That costs two instructions
  each way. Rust on the i686 targets does float math in SSE2, so it doesn't disturb the x87 state and gets its own
  results, not the game's x87 results. That's fine for plugin logic. A plugin that must reproduce a game formula
  exactly calls the game for it.
- **Stack alignment.** Windows i686 guarantees 4-byte alignment at calls, and Rust's Windows targets assume no more.
  Linux i686 code, including Rust's, may assume 16 bytes. The game's own code (its `__asm` blocks, code from the MSVC
  era) may not keep 16. The host's dispatch functions realign before calling a plugin
  (`__attribute__((force_align_arg_pointer))` on Linux).

### 3.10 Errors and failing plugins

- API functions return `int32_t` status codes (`BH_OK`, `BH_ERR_STALE`, `BH_ERR_BAD_ARG`, `BH_ERR_UNSUPPORTED`, ...) and
  write their results through out-pointers.
- Callbacks return `int32_t`: `BH_OK`, or `BH_ERR_PANIC` from the SDK's panic guard. If a plugin's callback fails,
  the host **disables** the plugin: it unsubscribes all its hooks, leaves its registry entries pointing at a stub
  that does nothing, keeps the library loaded (unloading is unsafe, 4.6), logs the reason, and shows a one-line
  notice through `render_2d` for a few seconds. The game continues.
- A native crash (an access violation) in a plugin takes the game down, as with any native code. The host doesn't
  try to catch it: continuing after an access violation in arbitrary native code isn't safe. Plugins are trusted
  code, and the docs say so. A sandbox would mean WebAssembly (section 5).

### 3.11 The v0 header

The design's listing. The built header is `sdk/include/bh_plugin.h`: the same ABI 0.1 with a few additions (4.9),
and it is the one to read. It is ABI 0.2 since v1 (4.11), which differs from the v1 sketch below: the filter ids
are 0x101 and 0x102, `bh_target` isn't there (the aggressor is a `bh_creature`), and `bh_creature_v0` has `next`
second and adds `max_health` and `name`.

```c
/* sdk/include/bh_plugin.h: the plugin ABI, version 0.1. C99; includes no game header. */
#ifndef BH_PLUGIN_H
#define BH_PLUGIN_H
#include <stdint.h>

#define BH_ABI_MAJOR 0u
#define BH_ABI_MINOR 1u

#if defined(_WIN32)
#define BH_CALL __cdecl
#define BH_EXPORT __declspec(dllexport)
#else
#define BH_CALL
#define BH_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct bh_host bh_host; /* one per plugin, from init to shutdown */
typedef struct bh_ctx bh_ctx;   /* one per callback, main thread only */

typedef struct bh_str {
    const char *ptr; /* UTF-8, not NUL-terminated */
    uint32_t len;
} bh_str;

typedef struct bh_vec3 {
    float x, y, z;
} bh_vec3;

/* Status codes. */
#define BH_OK 0
#define BH_ERR_PANIC (-1)
#define BH_ERR_STALE (-2)
#define BH_ERR_BAD_ARG (-3)
#define BH_ERR_UNSUPPORTED (-4)

/* Log levels. */
#define BH_LOG_ERROR 1u
#define BH_LOG_WARN 2u
#define BH_LOG_INFO 3u
#define BH_LOG_DEBUG 4u

/* Events (v0). Payload: none for all three. */
#define BH_EV_GAME_READY 1u /* once, after the GUI and title screen load (StartGame) */
#define BH_EV_FRAME 2u      /* each frame, after the game's logic (MainProcessFrame) */
#define BH_EV_RENDER_2D 3u  /* each frame, in the 2D scene after the GUI (MainRender2d) */

typedef int32_t(BH_CALL *bh_event_fn)(bh_ctx *ctx, const void *payload, void *user);

typedef struct bh_core {
    uint32_t size; /* bytes the host filled in; check before calling a later field */
    uint32_t abi_major;
    uint32_t abi_minor;
    void(BH_CALL *log)(bh_host *host, uint32_t level, bh_str message);
    /* order: lower runs first; ties go by load order. Returns BH_OK or an error. */
    int32_t(BH_CALL *subscribe)(bh_host *host, uint32_t event, int32_t order, bh_event_fn fn, void *user);
    /* The plugin's folder (plugins/<id>/), UTF-8, valid until shutdown. */
    int32_t(BH_CALL *plugin_dir)(bh_host *host, bh_str *out);
    /* A subsystem table, or NULL if the host has no such name or version. */
    const void *(BH_CALL *get_interface)(bh_host *host, const char *name, uint32_t version);
} bh_core;

/* "bh.game" version 0 */
typedef struct bh_game_v0 {
    uint32_t size;
    uint32_t(BH_CALL *frame_count)(bh_ctx *ctx); /* frames since start-up */
    float(BH_CALL *frame_time)(bh_ctx *ctx);     /* FRAMETIME, seconds */
    int32_t(BH_CALL *paused)(bh_ctx *ctx);       /* Game.Paused() */
    /* The current level's name (CURLEV->Name) into buf; returns the length needed, or 0 if no level. */
    uint32_t(BH_CALL *level_name)(bh_ctx *ctx, char *buf, uint32_t cap);
} bh_game_v0;

/* "bh.render2d" version 0: only inside BH_EV_RENDER_2D. Coordinates: a 640x480 virtual screen, origin top
 * left; the host scales to the engine's 2D units (NuRndrRect2di's full screen is 0x2800 by 0xf00). */
typedef struct bh_render2d_v0 {
    uint32_t size;
    /* NuQFntPrintEx on system_qfont after NuQFntSetColour; rgba is 0xRRGGBBAA. */
    int32_t(BH_CALL *text)(bh_ctx *ctx, int32_t x, int32_t y, uint32_t rgba, bh_str text);
    int32_t(BH_CALL *rect)(bh_ctx *ctx, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t rgba);
} bh_render2d_v0;

typedef struct bh_plugin_desc {
    uint32_t size;
    uint32_t abi_major; /* what the plugin was built against */
    uint32_t abi_minor;
    const char *id;      /* must equal the manifest's id */
    const char *version; /* SemVer, informational */
    int32_t(BH_CALL *init)(bh_host *host, const bh_core *core); /* BH_OK or an error: not loaded */
    void(BH_CALL *shutdown)(bh_host *host);                      /* at exit; the library is never unloaded */
} bh_plugin_desc;

/* The one symbol a plugin exports. */
BH_EXPORT const bh_plugin_desc *BH_CALL bh_plugin_entry(void);

#ifdef __cplusplus
}
#endif
#endif
```

`bh_event_fn` gets `const void *payload`: each event documents its payload struct (none in v0; `bh_damage` in v1,
below). Filters get the payload through the same pointer, cast to a non-const struct the host owns for the call.

The v1 additions follow the same pattern:

```c
typedef uint32_t bh_creature; /* handle: slot in bits 0-11, generation in 12-31; 0 = none */
typedef uint32_t bh_target;   /* a TargetInfo's owner as a handle: creature, shootable or pickup */

#define BH_FL_DAMAGE 1u /* filter; payload bh_damage */
typedef struct bh_damage {
    uint32_t size;
    bh_creature victim;
    bh_target aggressor;  /* 0 if none */
    int32_t amount;       /* in/out */
    uint32_t type;        /* in/out: the game's damage-type bits as GenericDamage reads them */
    int32_t cancel;       /* in/out: nonzero after the chain skips the damage */
} bh_damage;

/* "bh.creature" version 0 */
typedef struct bh_creature_v0 {
    uint32_t size;
    bh_creature(BH_CALL *player)(bh_ctx *ctx);
    int32_t(BH_CALL *position)(bh_ctx *ctx, bh_creature c, bh_vec3 *out);
    int32_t(BH_CALL *health)(bh_ctx *ctx, bh_creature c, int32_t *out);
    int32_t(BH_CALL *set_health)(bh_ctx *ctx, bh_creature c, int32_t health); /* deferred to the safe point */
    /* Iterates the live creatures: returns the next after prev (0 starts), 0 at the end. */
    bh_creature(BH_CALL *next)(bh_ctx *ctx, bh_creature prev);
} bh_creature_v0;
```

## 4. The Rust SDK

### 4.1 Crates and where they live

As built (sdk/README.md; 4.9 says what moved and why):

```
sdk/include/bh_plugin.h        the ABI (section 3), the source of truth
sdk/tests/abi_layout.c         size and offset asserts, compiled for each target
sdk/Cargo.toml                 the workspace: the crates and the examples
sdk/rust/bh-sys/               raw bindings: src/bindings_x86.rs and bindings_x86_64.rs, generated by bindgen and
                               committed; no build.rs
sdk/rust/bh/                   the safe crate plugins use
sdk/rust/bh-mock/              a mock host for cargo test without the game, written from bh-sys alone
sdk/examples/hello/            the hello-world plugin (4.7)
sdk/examples/hello-panic/      hello that panics on frame 100 (the v0 "done when" case, section 8)
sdk/examples/hello-c/          the same plugin in C, to prove the header alone is enough
sdk/tests/wine/loader.c        a stub host for Windows, to run the plugin DLLs under Wine
sdk/check.sh                   the whole SDK check
tools/bindgen-sdk.sh           regenerates bh-sys; --check diffs it and compares it with abi_layout.c
src/plugin/                    the host (port builds only): loader, manifests, dispatch, the API tables (4.10)
```

- **bh-sys** contains only what bindgen produces: `#[repr(C)]` structs, constants and function-pointer types, plus
  layout tests. It's generated by `tools/bindgen-sdk.sh` and committed, so plugin authors need neither libclang nor
  the game source. A check regenerates it and diffs, so the header and the crate can't drift.
- **bh** is the safe layer (4.3): the `Plugin` trait, registration, the context types, typed handles, the panic
  guard, a `log` crate backend, and `export_plugin!`.
- **No proc-macro in v0.** A `macro_rules!` export macro is enough (4.8). An attribute macro (`#[bh::plugin]`) can
  come later if registration boilerplate grows. red4ext-rs gets by with `export_plugin_symbols!` and a trait
  (Appendix A).
- **No abi_stable or stabby.** Host and plugin talk C, and Rust-to-Rust layouts never cross. Those crates matter
  only if plugins come to share Rust types with each other (plugin-to-plugin APIs, v4 or later).
- The SDK is versioned with the game, in this repository, until the ABI reaches 1.0. Publishing crates is a
  publishing decision for Chris.

### 4.2 bindgen

The header is the source of truth (Decision 5), and bindgen turns it into Rust:

- run with `--use-core` and `--default-macro-constant-type unsigned`, layout tests on (bindgen's default), so the
  `BH_*` constants become `pub const` and nothing becomes a Rust enum (3.3);
- run once per target triple, because layout tests are target-specific. As built, `tools/bindgen-sdk.sh` runs it for
  i686-unknown-linux-gnu, i686-w64-windows-gnu and i686-pc-windows-msvc, requires the three outputs to be the same
  file (`bindings_x86.rs`: every struct follows 3.3), and writes `bindings_x86_64.rs`, which differs only in its
  layout asserts: the host tests' and, since plug64 (4.13), the x86_64 Linux build's plugins'. `--check` regenerates
  both and diffs, and compares bindgen's sizes, alignments and offsets with `sdk/tests/abi_layout.c`'s, each
  architecture's with its table, so the hand-written numbers can't drift either;
- `--default-macro-constant-type unsigned` makes `BH_OK` a `u32` and the negative `BH_ERR_*` `i32`s. Nothing
  depends on `BH_OK`'s Rust type: `bh` compares status codes with 0;
- the hand-written C plugin (`sdk/examples/hello-c/hello.c`) is the proof that the header is complete.

cbindgen (Rust first, with the header generated) would suit a Rust-only world. But the header is what C, C++, Zig
and any scripting bridge consume, so it should be the thing that is reviewed.

### 4.3 Safety model

- **Game access needs a context.** Callbacks receive `&mut Ctx<'f>` (or `&mut Render2d<'f>`), which wraps the
  `bh_ctx *` and is `!Send + !Sync` (it holds a `PhantomData<*mut ()>`). Every game call is a method on it, so a
  plugin can't touch the game from another thread or outside a callback. The type system enforces 3.8.
- **Borrowed views.** `ctx.creature(id) -> Option<CreatureRef<'_>>` borrows `ctx`, and the view's methods
  (`position()`, `health()`) go through the table. A view can't be kept past the callback. To refer to a creature
  later, the plugin keeps the `CreatureId`, which is `Copy + Eq + Hash`, and asks again. A stale id gives `None`.
- **Writes are commands.** `creature.set_health(10)` queues a deferred command (3.8). The method takes `&mut Ctx`, so
  a plugin can't hold two mutable views. Holding a view makes no difference to the game's state anyway.
- **Panics stop at the boundary.** Every `extern "C"` function that the export macro and the registration generate
  wraps its body in `std::panic::catch_unwind(AssertUnwindSafe(...))`. A panic is logged with its message and
  location, and turned into `BH_ERR_PANIC` (3.10). No unwind crosses into the game. Since Rust 1.81 a panic escaping
  an `extern "C"` function aborts the process (Appendix A), so the guard is what turns that abort into "plugin
  disabled". Plugins must build with `panic = "unwind"` (the default). With `panic = "abort"` the guard can't catch,
  and a panic aborts the game.
- **Plugin state.** The SDK owns the plugin's `Self` in a `static` cell, created in `init` and dropped in
  `shutdown`. Callbacks get `&mut Self` through a `RefCell`-style borrow flag. Re-entrancy can't happen (3.8), but if
  it ever did, the flag would catch it as a panic inside the guard and not as aliased `&mut`.
- **Unsafe code** sits in `bh` only, in the FFI layer. `bh` has `#![deny(unsafe_op_in_unsafe_fn)]` and a
  `// SAFETY:` note on each block. Plugins written with `bh` need no `unsafe`.
- **Versions.** `bh` checks each table's `size` before calling a later function. A plugin that uses a newer function
  gets `Err(Unsupported)` on an older host, not a jump through garbage.

### 4.4 Targets and toolchain

| Game build | Plugin target | Notes |
|---|---|---|
| clang-cl, Windows i686 (CMake, unit clang1) | `i686-pc-windows-gnu` (rec) or `i686-pc-windows-msvc` | only the C ABI crosses; each side has its own CRT |
| clang, Linux i686 (M6) | `i686-unknown-linux-gnu` | the same source; `.so` |
| clang, Linux x86_64 (the build attempt, [64bit.md](64bit.md); 4.13) | `x86_64-unknown-linux-gnu` | the same source; `.so`; a 32-bit library is refused |
| MSVC 7.1 matching build | none | hook points compiled out (Decision 2) |

- **Building Windows plugins on this Linux machine.** `i686-pc-windows-msvc` needs the current MSVC CRT and Windows
  SDK import libraries to link. We have MSVC 7.1's, which are far too old for Rust's std. Getting current ones means
  xwin (a download under Microsoft's licence). `i686-pc-windows-gnu` links with mingw-w64, which nixpkgs packages.
  A `-gnu` DLL loaded by a clang-cl exe is fine under 3.3's rules: no CRT objects, no C++ and no unwinding cross the
  boundary. Check each plugin DLL's imports (`objdump -p`) and link the runtime statically
  (`-C target-feature=+crt-static`, plus static libgcc if it is pulled in), so it needs only system DLLs.
- **CPU baseline.** Rust's i686 targets assume SSE2, so plugins need a CPU from about 2001 onwards. That isn't a
  practical limit. The game's own code stays on x87.
- **Dev shell (built, 2026-12-23).** flake.nix takes rust-overlay as an input (locked in flake.lock, its nixpkgs
  following ours) and merges `nix/rust.nix` into the shell: Rust 1.100.1 (rustc, cargo, rustfmt) with the std for
  the host, `i686-unknown-linux-gnu` and `i686-pc-windows-gnu`; nixpkgs' rust-bindgen (libclang 21); and two linker
  wrappers, which the shell names in `CARGO_TARGET_*_LINKER` and `CC_<target>`:
  - `i686-windows-gnu-cc`: nixpkgs' mingw-w64 gcc (`pkgsCross.mingw32`). Rust 1.100 ships no `rust-mingw`
    component for `i686-pc-windows-gnu` (only `crt2.o` and `dllcrt2.o`), so the libraries a `+crt-static` std
    needs come from nixpkgs: winpthreads for rustc's `-l:libpthread.a`, and gcc's `libgcc_eh` for unwinding, whose
    `mcf` thread model needs `libmcfgthread.a` (named statically, or the DLL's import library wins). A plugin DLL
    then imports only system DLLs: kernel32, ntdll, msvcrt, userenv, ws2_32, bcryptprimitives and
    api-ms-win-core-synch-l1-2-0. Rust's std on this target needs Windows 10 or later (since Rust 1.78); a C plugin
    doesn't.
  - `i686-linux-gnu-cc`: clang 21 and lld against nixpkgs' 32-bit glibc and libgcc_s, so the i686 tests run on
    a machine without a 32-bit gcc. Two stand-ins replace that gcc's files: `crtbegin*.o` with only
    `__dso_handle`, and an empty `libgcc.a` that `libgcc_s.so`'s linker script names.
  `cargo build --target i686-pc-windows-gnu -p hello` then produces `hello.dll`.

### 4.5 Building, packaging and loading

A plugin is a folder:

```
<game>/plugins/hello/plugin.toml
<game>/plugins/hello/hello.dll          libhello.so on Linux
<game>/plugins/hello/data/...           optional: files that overlay bionicle.dat (section 6)
```

```toml
# plugin.toml
id = "hello"            # [a-z0-9_-], unique; the Rust crate checks it equals bh_plugin_desc.id
name = "Hello"
version = "0.1.0"
abi = "0.1"             # checked before the library is loaded
library = "hello"       # hello.dll / libhello.so; leave out for a data-only mod
after = []              # ids that must load first (hard)
before = []
priority = 0
incompatible = []
```

- **The loader** (src/plugin/loader.cpp) runs in `NuMain` right after `SetOverrides` (main.cpp:2098), before
  `InitHardware` opens `bionicle.dat`. That way the file overlay is in place before the first game file is read, and
  `-noplugins` and `-plugin=<id>` can come from the command line. It reads `plugins/*/plugin.toml` with a small TOML
  subset parser (strings, integers, string arrays; about 150 lines, no dependency), sorts (2.5), and loads each
  library with `LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH)` on Windows, so a plugin's own DLLs resolve
  from its folder, or `dlopen(path, RTLD_NOW | RTLD_LOCAL)` on Linux. It then checks the descriptor against the
  manifest and calls `init`. `BH_EV_GAME_READY` fires from `StartGame`.
- `plugins.log` next to the exe: the order, each decision (loaded, disabled and why, conflicts), and the plugins' log
  lines. SKSE's lesson is to give a precise reason for every plugin it refuses.
- *As built (4.10):* the loader is `src/plugin/loader.c`; plugins.log is in the user folder (or `BH_PLUGIN_DIR`);
  the user folder's `plugins/` is searched before the exe's; `-noplugins` exists but `-plugin=<id>` doesn't. A
  command-line switch has a cost here: with any argument at all, biomain.cpp's `main` no longer substitutes its 16
  default arguments (`DefaultArgv`: `DFS bionicle.dat`, `mouse`, `music`, ...), so `BH_NO_PLUGINS=1` is the switch
  that changes nothing else.
- Packaging: `cargo xtask package` writes the folder as a zip. That's a convenience for later, not part of v0.

### 4.6 Hot reload: not yet

- **Rust cdylibs can't be unloaded safely in general.** `thread_local!` destructors registered against the library
  turn `dlclose` into a use-after-free (rust-lang/rust#88737, open). Threads a plugin started outlive it. And any
  function pointer the host kept (subscriptions, GUI actions in `GUIActionList`) dangles.
- Windows locks a loaded DLL, so a rebuild can't overwrite it in place. hot-lib-reloader copies it first and lists
  what still breaks: signature or layout changes, globals, and TypeIds (Appendix A).
- **Later, as a dev tool (Decision 7(b)).** A plugin opts in with `reloadable = true`. On a key press the host waits
  for the next `level_exit`, unsubscribes everything the plugin registered (registries record their owner), asks it
  for a `save_state` blob, calls `shutdown`, keeps the old library loaded (a leak, but a safe one), loads a renamed
  copy of the new build, and calls `init` and then `restore_state`. That gives a fast edit-and-run loop without
  pretending unloading works.

### 4.7 Hello world

```rust
// sdk/examples/hello/src/lib.rs (the design's sketch; the built one also tracks the player, 4.9, and draws a
// translucent box behind its line, 4.10)
use bh::prelude::*;

struct Hello {
    frames: u32,
    level: String,
}

impl Plugin for Hello {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        log::info!("hello: loaded from {}", reg.plugin_dir().display());
        reg.on_frame(0, |me, ctx| {
            me.frames += 1;
            if let Some(name) = ctx.level_name() {
                if name != me.level {
                    me.level = name.to_owned();
                }
            }
        })?;
        reg.on_render_2d(0, |me, r2d| {
            r2d.text(16, 16, Rgba::WHITE, &format!("Hello from Rust: frame {} in {}", me.frames, me.level));
        })?;
        Ok(Hello { frames: 0, level: String::new() })
    }
}

bh::export_plugin!(Hello, id = "hello");
```

```toml
# sdk/examples/hello/Cargo.toml (as built, it takes these from the workspace)
[package]
name = "hello"
version = "0.1.0"
edition = "2024"

[lib]
crate-type = ["cdylib", "rlib"]  # rlib: so cargo builds it for its own tests

[dependencies]
bh = { path = "../../rust/bh" }
log = "0.4"
```

The v1 version of "changes a value": halve the damage the player takes.

```rust
reg.on_damage(0, |_me, ctx, dmg: &mut Damage| {
    if Some(dmg.victim()) == ctx.player() {
        dmg.set_amount(dmg.amount() / 2);
    }
})?;
```

### 4.8 What `export_plugin!` expands to

```rust
#[no_mangle]
pub extern "C" fn bh_plugin_entry() -> *const bh::sys::bh_plugin_desc {
    static DESC: bh::sys::bh_plugin_desc = bh::sys::bh_plugin_desc {
        size: core::mem::size_of::<bh::sys::bh_plugin_desc>() as u32,
        abi_major: bh::sys::BH_ABI_MAJOR,
        abi_minor: bh::sys::BH_ABI_MINOR,
        id: b"hello\0".as_ptr().cast(),
        version: concat!(env!("CARGO_PKG_VERSION"), "\0").as_ptr().cast(),
        init: Some(bh::__rt::init::<Hello>),     // catch_unwind; builds the Registrar; stores Self
        shutdown: Some(bh::__rt::shutdown::<Hello>),
    };
    &DESC
}
```

The real macro wraps the descriptor in a `#[repr(transparent)]` newtype with `unsafe impl Sync`, because it holds
raw pointers and a `static` must be `Sync`. As built, a callback returns `()` or `bh::Result<()>`, so it can use
`?`. An `Err` is logged as a warning and the plugin stays enabled; only a panic disables it. An API call that fails
(a stale handle, a function an older host lacks) returns a `Result`, which is `#[must_use]`, so ignoring one is a
compile-time warning rather than the debug-build log first planned (a dropped `Result` can't be seen at run time).
`bh::plugin_entry!(fn name, Type, id = "...")` is the same descriptor under another function name, without the
exported symbol; `export_plugin!` is `plugin_entry!` plus `bh_plugin_entry`. Tests use it to load several plugins
into one test binary.

Each `reg.on_*` stores the closure in the plugin's runtime cell and subscribes one generic trampoline per event,
`extern "C" fn trampoline<P, E>(ctx, payload, user) -> i32`, with `user` pointing at the closure. The trampoline
wraps the call in `catch_unwind` and borrows `Self`.

### 4.9 What the prototype changed (unit sdk1, 2026-12-23)

The SDK side of v0 is built in `sdk/` against a mock host (sdk/README.md). It kept the design: the header is the
source of truth, bindgen output is committed, every entry point is guarded, handles carry generations and writes
wait for the safe point. These changed, each for the reason given:

- **The mock host is its own crate, `bh-mock`, written from `bh-sys` alone**, not `bh::mock` behind a feature. A
  host that shares no code with the SDK tests the SDK through the C ABI, as the game will, and the C plugin is
  tested by the same host. It is also a draft of `src/plugin/`'s rules: the ABI check before `init`, `subscribe`
  only during that plugin's `init`, dispatch by (order, load order, subscription order), disabling on a non-zero
  return, the deferred queue applied after `frame`, shutdown in reverse load order and only for enabled plugins
  (a disabled plugin's state may be mid-panic).
- **The workspace is `sdk/Cargo.toml` and the examples are `sdk/examples/{hello,hello-panic,hello-c}`** (4.1),
  so the Rust and C examples are members of one workspace and `cargo test` loads each, built for the target under
  test. `hello-c` is a package whose `build.rs` compiles `hello.c` with the target's C compiler. hello.c uses no
  C library, so the same file builds for every target.
- **Two binding files** (4.2): bindgen's layout asserts are pointer-size specific. The i686 file is checked to be
  the same for all three i686 targets; the x86_64 one exists so the SDK's tests also run on the host.
- **Header additions, all within ABI 0.1:** `BH_ERR_CONTEXT` (-5), for a call made where it isn't valid (drawing
  outside `render_2d`, a `bh_ctx` kept past its callback), which 3.10 had no code for; `BH_HAS(ptr, type, field)`,
  the size check for C callers; `bh_plugin_entry_fn` and `BH_PLUGIN_ENTRY_NAME`, for loaders; and the header says
  at its top that it is for modern compilers only (the plugin and port builds), never MSVC 7.1, which has no
  `stdint.h` (the matching build compiles the hook points out anyway).
- **`bh.creature` version 0 is in the 0.1 header as a preview** of v1 (3.11's table, with `next` moved after
  `player`). The game's v0 host returns NULL for it, and `bh` then reports no creatures (`has_creatures()` is
  false, `player()` is `None`). The mock implements it, so handles, generations, staleness and deferred writes are
  tested now, before any game code. Its order is fixed when v1 ships.
- **Callbacks return `()` or `bh::Result<()>`**, and ignored errors are compile-time `#[must_use]` warnings, not
  debug-build logs (4.8).
- **Versions are checked on both sides.** The host refuses a descriptor whose major differs or whose minor is newer
  than its own, before `init`; `bh`'s `init` also refuses a host whose major differs or whose minor is older, so a
  host that skipped its check still can't call into a mismatched plugin. `bh` requires `bh.game` v0 whole and
  `bh.render2d` present at `init`; later functions are checked by `size` at each call.
- **Panics:** `bh` installs a process panic hook (once, chaining the previous one) that records the message and
  location while a guard is active, so the log line reads `panic in frame: frame 100 is one too many (at
  examples/hello-panic/src/lib.rs:14:17)`. The same first `init` sets `bh` as the `log` crate's backend. This
  works per DLL: each plugin has its own std, so its own hook and logger.
- **`ctx.level_name()` returns `Option<String>`**, copied into a buffer that grows if the name is longer than 64
  bytes, rather than a borrowed `&str`: the ABI copies into the caller's buffer anyway (3.6).
- **A plugin crate is `crate-type = ["cdylib", "rlib"]`**: cargo builds a cdylib-only package's library for its
  integration tests only if it also has an rlib. `bh_mock::built_library("hello")` finds it.

Results (sdk/check.sh, all passing): the bindings check; abi_layout.c with clang for i686-unknown-linux-gnu,
i686-w64-windows-gnu and i686-pc-windows-msvc and with mingw-w64 gcc; 17 tests and 3 doctests on x86_64 and on i686-linux (14 in
`bh/tests/mock.rs`, three loading the built Rust, panicking Rust and C libraries); the three DLLs for
i686-pc-windows-gnu, each exporting only `bh_plugin_entry` and importing only system DLLs; and under Wine, the stub
host drives each DLL: hello and hello-c draw their lines, hello-panic is disabled at frame 100 with its panic
logged, and no call changes the FPU state.

### 4.10 The game's side as built (unit plugv0, 2026-12-23)

v0 on both port builds: the clang-cl exe under Wine and the native Linux exe. The header is unchanged (ABI 0.1,
`sdk/include/bh_plugin.h` as sdk1 left it), and so is the Rust SDK; the same plugin source builds as
`hello.dll` (`i686-pc-windows-gnu`) and `libhello.so` (`i686-unknown-linux-gnu`).

**Files.** `src/plugin/`: `bh_hooks.h` (the macros, 2.6), `loader.c` (discovery, load order, libraries, the core
table, dispatch, the guards, plugins.log), `manifest.c` (plugin.toml and the sort), `game.cpp` (what `bh.game` reads
and `bh.render2d` draws) and `host.h` between them. tools/build.py skips `src/plugin/` (`PORT_ONLY`), so the matching
build never compiles it. The CMake option `BH_PLUGINS` (default OFF) defines `BH_PLUGINS=1` for the game's projects
and adds the host: on clang-cl one object library with the game's flags; on Linux `loader.c` and `manifest.c` are
compiled as the port layer is (they call glibc and `dlopen` and include no game header, so no `-malign-double
-mms-bitfields`) and `game.cpp` with the game's flags. Only ints, floats and char pointers cross between the halves.

```sh
cmake -S . -B build-clang -G Ninja --toolchain cmake/clang-cl-i686.cmake -DBH_PLUGINS=ON
cmake -S . -B build-linux -G Ninja --toolchain cmake/clang-linux-i686.cmake -DBH_PLUGINS=ON
```

**Hook points** (src/game/main.cpp), each a statement next to a call the code already makes, where no float is
live (2.2): `BH_PLUGINS_LOAD(argc, argv)` right after `SetOverrides` in `NuMain`; `BH_HOOK_GAME_READY()` in
`StartGame` just before `for (;;) PlayLevel();` (after "Splash" opens, the buffer fill and `SetGameFont`);
`BH_HOOK_FRAME()` in `MainProcessFrame` before `Game.UpdatePauseFlagAtEndOfFrame()`; `BH_HOOK_RENDER_2D()` in
`MainRender2d` before its `NuRndrEndScene()`. `BH_PLUGINS_LOAD` is a fifth macro the 2.6 listing lacked (a call, not a
`bh_live` test). With MSVC every macro is `((void)0)`: exact 6282 -> 6282.

**Where plugins come from** (`loader.c`'s header), each folder holding `<id>/plugin.toml`:

- `BH_PLUGIN_DIR` if set (tests; under Wine a Windows path, your Wine prefix's `Z:\...` path of the folder; playgame's `--plugins` makes it): that folder only.
- Otherwise the user folder's `plugins/` and then `plugins/` beside the exe. The user folder is the game's:
  `PcGetUserFolder()` (`SHGetFolderPathA(CSIDL_LOCAL_APPDATA)`, the port's on Linux: `$BH_USER_DIR`, else
  `$XDG_DATA_HOME`, else `~/.local/share`) plus `EIDOS/BIONICLE Heroes`, the names biomain.cpp gives
  `NuInitHardware` (which runs after the loader, so the host names them itself). On Windows that is
  `%LOCALAPPDATA%\EIDOS\BIONICLE Heroes\plugins\`, on Linux `~/.local/share/EIDOS/BIONICLE Heroes/plugins/`.
- A second folder with an id already found is reported and skipped; `-noplugins` or `BH_NO_PLUGINS=1` loads none.
- **plugins.log** is written to the user folder, not beside the exe (4.5): the game folder may be read-only
  (docs/linux.md 2.7), and playgame runs a copy of the exe. With `BH_PLUGIN_DIR` it goes into that folder, so a
  test writes nowhere else. It is written only when some plugin folder was found,
  so the plugin build without plugins writes nothing; every line also goes to stderr (`plugins: ...`: in
  playgame's game.log on Linux; under Wine the exe's stderr doesn't reach it) and to `BH_LOG_FILE` when it is set
  (a playgame Wine session's port.log: docs/running.md, "The port's log file"; winlog1).

**Loading** follows 4.5 and 2.5: the manifest's `abi` is checked before the library loads, `incompatible` refuses
both plugins, `after`/`before` are hard edges (an id that isn't installed is no edge), ties go by `priority` and
then id, and a cycle refuses the plugins in or after it, naming the cycle. Libraries load with
`LoadLibraryExW(..., LOAD_WITH_ALTERED_SEARCH_PATH)` or `dlopen(RTLD_NOW | RTLD_LOCAL)`; the descriptor must match
the manifest's id and the host's ABI (major equal, minor not newer) before `init` runs. `subscribe` works only
during the plugin's own `init`. `get_interface` gives `bh.game` and `bh.render2d` version 0, and NULL for anything
else (with a log line: the SDK asks for `bh.creature` at init). A data-only plugin (no `library`) is accepted and
does nothing until v2.

**The tables.** `frame_count` counts frame events (the frame point is live whenever a plugin is enabled, so the
count doesn't depend on who subscribed), `frame_time` is `FRAMETIME`, `paused` is `Game.Paused()`, `level_name` is
`CURLEV->Name`. The title screen and the hub are both `frontend_hub`: the front end is the hub level. The engine's
2D units are the PS2's field, `PS2_VREZ_W` x `PS2_VREZ_H` = 640x224 (not 640x480 or 640x448), which coordinate
mode 0 scales to the viewport; the host pushes mode 0 for the dispatch and maps the ABI's 640x480 onto the field.
`text` draws with `NuQFntPrintEx(system_qfont, x, y, 0, "%s", ...)` in the qfont's pixel coordinate system at
scale 1 (the font's own size: about 7.5 units a character and 13 high on the 640x480 screen). Its `y` is the top
of the line: NuQFnt's own y is the baseline, so the host adds the font's baseline back. UTF-8 becomes printable
ASCII with '?' for anything else. The system font's colour, scale, inter-character gap and the global space width
are saved before each render_2d dispatch, set for plugins, and restored after, so the game's own debug text is
unaffected. `rect` is `NuRndrRect2di` (12.4 fixed point on the field) with a host material (untextured, blended
as the player tint), made at `game_ready` only when some plugin is loaded: it takes a slot of the material store,
which the game without plugins doesn't. Coordinates are clamped to +-8192 before they are scaled. hello draws a
translucent box behind its line with `rect`; there is no text width in v0, so it estimates.

**Dispatch and guards.** Subscribers run by (order, load order, subscription order). Each event has one static
`bh_ctx`, live only during a callback, so a kept context gets `BH_ERR_CONTEXT`. The x87 control word and MXCSR are
saved before every call into a plugin (entry, init, callbacks, shutdown) and restored after it; a change to a
control bit is logged once per plugin (MXCSR's sticky exception flags don't count). On Linux the host's entry
points have `force_align_arg_pointer` (3.9). A callback that returns an error disables its plugin: no more
callbacks, the library stays loaded, a log line, and a red line at the bottom left for 8 seconds of game time
("Plugin hello-panic disabled (panic in frame): see plugins.log"). Shutdown runs from
`atexit`, in reverse load order, for enabled plugins only.

### 4.11 v1 as built: gameplay (unit plugv1, 2026-12-24)

ABI 0.2 on both port builds. A 0.1 plugin loads unchanged (its minor isn't newer than the host's); a 0.2 plugin
on a 0.1 host is refused before its library loads. `sdk/include/bh_plugin.h` is the reference; what it adds:

- **Events** `BH_EV_LEVEL_START` 4, `BH_EV_LEVEL_EXIT` 5, `BH_EV_CREATURE_SPAWNED` 6 and `BH_EV_CREATURE_REMOVED` 7
  (payload `bh_creature_event`: the handle), `BH_EV_DAMAGE_APPLIED` 8 (`bh_damage_applied`). **Filters**
  `BH_FL_DAMAGE` 0x101 (`bh_damage`) and `BH_FL_INPUT` 0x102 (`bh_input`), subscribed with the same `subscribe`;
  filter ids have bit 8 set so they can't be mistaken for events. Every payload starts with `size`.
- **`bh.creature` version 0** (3.11's sketch, plus `max_health` and `name`), and `BH_ERR_NOT_FOUND`.
- **`bh_core.config_get`** (appended to the core table, so a 0.1 host's shorter table reads as "no config").
- The design's `bh_target` isn't in 0.2: the damage payloads' aggressor is a `bh_creature`, 0 when the hit has no
  creature behind it (a trap, a shootable). A target handle can come with shootable damage in v2 without changing
  the field's size.

**Hook points**, each a statement where no float is live (2.2), and empty in the matching build (exact 6282 ->
6282). src/plugin/bh_hooks.h lists them with their places:

| Macro | Where |
|---|---|
| `BH_HOOK_LEVEL_START()` | `PlayLevel`, right after `Game.Reset()` (main.cpp:438) |
| `BH_HOOK_LEVEL_EXIT()` | `PlayLevel`, after `MainLevelLoop()`, before `Game.ExitLevel(...)` (main.cpp:443) |
| `BH_FILTER_INPUT(jpad, NumPadInputs)` | `ProcessInputs`, after the `for (i = 0; i < 2; i++)` loop that calls `NuPs2ReadPad(jpad[i])`, before `Game.MonitorHardwareTRC(jpad[0])` (main.cpp:493) |
| `BH_HOOK_CREATURE_SPAWNED(cr)` | `CreatureManager::NewCreature`, after `m_Creatures.Add(cr)` (creaturemgr.cpp:592) |
| `BH_HOOK_CREATURE_REMOVED(cr)` | `CreatureManager::RemoveCreature`, after `SetAttackStatus(cr, 0)`, before `m_Creatures.Unlink(cr)` (creaturemgr.cpp:792) |
| `BH_FILTER_DAMAGE(this, &Damage, &DamageType, Aggressor, return 0)` | `Creature::GenericDamage`, after its locals, before `if (m_IsPlayer != 0)` (creature.cpp:3936) |
| `BH_HOOK_DAMAGE_APPLIED(this, Damage, DamageType, Aggressor, DeadThisFrame)` | `Creature::GenericDamage`, at its `done:` label, before `return DeadThisFrame` (creature.cpp:4078) |

The level and creature points are live whenever a plugin is enabled (the host keeps the handles whether anyone
listens or not), the input point only while someone subscribes to the input filter, and GenericDamage's two points
only while someone subscribes to the damage filter or damage_applied.

**The input filter and the replay harness (7.3).** The filter runs once a frame in `ProcessInputs`, after both
pads are read and before the game looks at them (`MonitorHardwareTRC`, the pause and the player's controls). The
reads go `NuPs2ReadPad` -> `NuPadRead` -> `NuPadReadMapped`, so a replay that injects at `NuPadRead` comes first:
the filter sees the replayed pads, as it sees live ones, and the game sees the filter's result. A recording made
at `NuPadRead` is of the raw pads, without plugin changes, so a replay with the same plugins gives the same frames
(for plugins that are deterministic). Only the pads pass through: the mouse's look and aim reach the game another
way, and the filter doesn't see them.

**Handles** (3.4-3.5). A creature's slot is its block in the creature pool (`Creature::m_id`, 0-46); the player,
FPSPlayer's Creature, which `NewCreature` doesn't make, is slot 47 from `level_start` (or the first `player()`
call). A slot's 20-bit generation is bumped when a creature arrives and when it leaves, and every slot's at level
exit, since `~CreatureManager` frees the rest without `RemoveCreature`: there is no `creature_removed` for them.
A handle is readable during its own `creature_removed` and stale after it. The player keeps its handle through a
death and the next Toa (the same Creature). A creature event on another thread (none seen; a load could) waits for
the main thread's next event, and the host logs it once.

**`bh.creature`.** `position` is `GetPos()`. `health` is `FPSPlayer::PlayerHealth` (a float, truncated) for the
player and `Creature::Health` otherwise; for the player 100 is five hearts, 20 a heart. `max_health` is the same
pair's maximum. `set_health` is deferred to the safe point after `frame`, clamped to 1..max (it never kills); the
player's goes through `SetHealth(v, 1)`. `name` is the creature data's name: `1_Vohtarak`, `2_Boggarak`,
`4_kohrak_kal` and `shopkeeper` in the first level and the hub. `next` iterates live slots in order, the player
last.

**Damage.** The filter's `amount` is GenericDamage's at entry: before invulnerability, the element and sub-target
multipliers and, for the player, the Toa's strength. Every subscriber runs, in order, each seeing the one before's
changes, also after a cancel (it may un-cancel). A cancel makes GenericDamage return 0 at once: no `LastHitBy`, no
hit flash, nothing. An amount of 0 is different: the game still records the hit (`TimeLastHit`, the attacker) but
takes no health. `damage_applied` fires at the end when the damage after the multipliers is above 0 and the victim
has a handle: `amount` is that damage (for the player before the Toa's strength), `health_before` was read at the
entry, `health_after` at the end. The two can be equal: the player's grace after a hit (`SetHealth(.., 0)` ignores
the hit) shows as "health 80 -> 80" in the first level. Not seen by either: damage the game writes with `SetHealth`
directly (falls, edges: levelmgr.cpp:2713, 3393) and shootables' damage (v2).

**Input.** `bh_input` holds both pads; a pad is `bh_pad`: `valid`, `buttons` (`paddata`), `pressed` (`paddata_db`),
`released` (`paddata_dbr`) and the sticks' bytes (`l_alg_x` ... `r_alg_y`, 0x80 the centre). Buttons are the PS2's
bits (`BH_PAD_*`), whatever the device: the PC's input maps keys and pads onto them. The host writes a pad back only
if a subscriber changed it. When the buttons change, the edges are worked out again from the buttons the game got
the frame before (unless the subscriber set `pressed` or `released` itself), so a press a plugin adds is seen once,
and so is its release; when the sticks change, their derived values are worked out as `NuPadProcessReadData` does.

**Config files** (2.5). A plugin's configuration is its folder's `config.toml`, with the user's
`plugin-config/<id>.toml` on top: in the folder `plugins.log` is in (the user folder, or `BH_PLUGIN_DIR`). The
format is a TOML subset: `key = "string" | integer | float | true/false`, comments, and `[table]` headers, which make
dotted keys (`display.colour`); arrays and inline tables are errors. An error is logged with the file and line, and
the keys before it are kept. `config_get(host, key, &type, &value)` gives the value's text and type
(`BH_CFG_STRING`, `_INTEGER`, `_FLOAT`, `_BOOLEAN`) or `BH_ERR_NOT_FOUND`; it works any time after `init` starts, and
the text lives until shutdown. plugins.log says where each plugin's keys came from ("event-logger's config: 2 keys
from its config.toml, 1 from .../plugin-config/event-logger.toml (1 overriding)"). In Rust: `reg.config()` or
`ctx`'s, with `str`, `int`, `float` and `bool`.

**Conflicts in plugins.log** (2.5). Errors: a missing `requires` (the new manifest key: a list of ids that must be
installed and load first; refused before anything loads, transitively), `incompatible`, a cycle, an ABI mismatch, a
second folder with the same id. Reports: a data file under `data/` that two plugins have (compared without case, the
later in load order wins; v2 overlays them), and a filter that more than one plugin subscribes to (they compose).
After the plugins' init the log lists each hook's subscribers in dispatch order, then a summary: "host: conflicts:
1 refused, 1 reported (the lines with "conflict:" above)"; each such line starts with "conflict:".

**The SDK.** `bh` adds `Registrar::on_level_start`, `on_level_exit`, `on_creature_spawned`, `on_creature_removed`,
`on_damage_applied` (a `DamageApplied` value), `on_damage` (a `Damage` with setters) and `on_input` (an `Input` of
`Pad`s, with `Buttons`), `config()`, and `CreatureRef::max_health`, `name` and `is_player`. A payload shorter than
the struct the SDK was built with fails the callback with `BadArg` (so a host with a shorter struct can't be read
past). bh-mock fires all of it (`level_start`, `level_exit`, `spawn_named`, `remove_creature`, `damage`, `input`,
`set_config`); rust/bh/tests/v1.rs tests filter order and cancels, handles across removal and level exit, the input
filter and typed config. sdk/tests/wine/loader.c drives a level with the player taking hits, so check.sh runs the
new examples under Wine too. Two examples:

- `examples/halve-damage`: the player takes `percent` (config, default 50) of each hit, the remainder carried in
  hundredths so that it is exact over many hits; it logs each hit and draws "halve-damage: N hits on the player,
  damage A -> B" above the hearts.
- `examples/event-logger`: logs every v1 event with its frame and shows the last `lines` at the top right; with
  `input = true` also pad 0's presses (the input filter, reading only).

**In the game** (sdk/stage.sh copies config.toml too). On Linux (playgame --linux, `BH_PLUGIN_DIR` at the staged
folder): level_start frontend_hub; the shopkeeper spawned (#0.1) and removed when the Toa walked off; level_exit
frontend_hub and level_start water1 (Piraka Bluff) when the portal was shot; nine creatures spawned as Lewa walked
in (`1_Vohtarak`, `2_Boggarak`, `4_kohrak_kal`; slot 0 came back as #0.3); the crabs' hits went 10 -> 5 each ("player
hit 1: damage 10 -> 5 (type 0x20040, frame 16828)", health 100 -> 95: a quarter heart a hit instead of a half), 15
-> 7 then 15 -> 8 with the carry, Lewa killed at "health 2 -> 0, killed" and the next Toa back at 100; Lewa's shots
on a Kohrak-Kal as "damage_applied 4_kohrak_kal #7.1 by the player: 15 (type 0x40004), health 80 -> 65"; Quit gave
"level_exit water1: 9 spawned, 0 removed, 81 hits". halve-damage's shutdown: "79 hits on the player, damage 812 ->
406".
Under Wine (the clang-cl exe, playgame, `BH_PLUGIN_DIR` a `Z:\` path; event-logger with `input = true`): the same
plugins.log, with "input filter: event-logger" too; the input filter read Return as 0x40 (cross), the arrows in
menus as the d-pad bits, and Escape as 0x10 (triangle) on the save screen but 0x800 (start) in the level (the PC's
input maps keys per context); the same nine spawns in water1 and the
crabs' hits halved (10 -> 5, health 100 -> 95); a Vohtarak shot down by Lewa ("health 15 -> 0, killed", then
"creature_removed 1_Vohtarak #5.1 (health 0, at 11 1 20)"), slots coming back with later generations (#0.11, #8.9),
and Quit: "level_exit water1: 17 spawned, 9 removed, 46 hits". (playgame's stop ends the exe under Wine without its
atexit, so no shutdown lines there.)

### 4.12 v2 as built: data and the game's registries (unit plugv2, 2026-12-24)

ABI 0.3 on both port builds. `bh_core` and every 0.2 table and payload are unchanged, so a 0.2 plugin loads on a
0.3 host as it is (a library built with the 0.2 SDK, not rebuilt, is in the test below); a plugin built with the 0.3
SDK refuses a 0.2 host at init. The additions, in `sdk/include/bh_plugin.h`:

- **`bh.level` version 0**, the level's named things, from `level_start` to `level_exit`: `find_creature` (a
  creature the level's AI names, `CreatureManager::FindNamedCreature`, as a `bh_creature`), shootables
  (`find_shootable` by name, `next_shootable`, `shootable_name`, `shootable_position`, `shootable_state`: hits left,
  active, triggered, room) and puzzles by name (`puzzle_state`: steps done, steps, complete, room; the level's
  switches, rebuilds and doors drive them). A shootable is a new handle kind, `bh_shootable`: its slot is its index
  in LevelManager's table, its generation the level's, bumped at every level exit, so a kept handle goes stale
  there and never names the next level's shootable.
- **`BH_FL_SHOOTABLE_DAMAGE`** (0x103), a filter of its own with `bh_shootable_damage` (shootable, aggressor,
  amount, type, cancel), at `LevelManager::ShootableDamage`'s entry, before the game checks the shootable's
  vulnerabilities. `BH_FL_DAMAGE` is unchanged: a 0.2 plugin sees the same hits as before.
- **`bh.gui` version 0**: `register_action` and `register_query`, during init. The callbacks are `bh_event_fn`s with a
  `bh_gui_action` payload (the name, the calling window's name, the parameter: none, a number, a word, a window or an
  icon) or a `bh_gui_query` (name, caller, what the script asked for: `BH_GUIQ_TEXT`, `_STATE`, `_POSX` ...
  `_ANGLE`, or `_OTHER`; the script's number; and the answer: `answered` with `int_value`, `float_value`, or text
  written into the host's buffer).
- **The data overlay** has no API: a plugin's `data/` folder is enough (section 6).

**Hook points**, empty in the matching build (exact 6282 -> 6282):

| Macro or block | Where |
|---|---|
| `BH_HOOK_GUI_REGISTER()` | `StartGame`, right after `GUI_AddGameSpecificActions`/`Queries` (main.cpp), before the GUI data loads |
| `BH_FILTER_SHOOTABLE_DAMAGE(Shootable, &DamageAmount, &DamageType, Aggressor, return)` | `LevelManager::ShootableDamage`, after its locals, before `KillAllType = 0` (levelmgr.cpp) |
| `#if BH_PLUGINS` blocks calling `bh_file_overlay` | `NuFileOpen` (after the device lookup: an overlaid path jumps to `NuPSFileOpen` with the loose file's path), `NuFileSize` and `NuFileLoadBuffer` (they skip the dat for an overlaid path; `NuFileExists` is `NuFileSize`) in nufile.c |

**The overlay** (section 6, as built). After every plugin's init (so before `InitHardware` opens the dat), the host
lists each enabled plugin's `data/` in load order and keeps one entry per path, the last plugin's; each file two
plugins have is a conflict line ("data/gui/x.guic is in a, b: b's wins"). Keys are the dat's paths as the game asks
for them: without case, `/` or `\`, without NuDatFileFindTree's `@xxx` prefix or a leading `.\`. The table is sorted
and read only afterwards, so the loader thread reads it without a lock. A hit opens the loose file through the PC
device (`fopen`, so on Windows a path in the system code page, at most 250 bytes; a file whose path doesn't fit is
left out with a log line). Only reads without a device prefix go through it: not writes, not mode 3, not the sound
streams (nusound.cpp reads them out of the dat by offset with `NuDatGetFileInfo`). `BH_FILE_TRACE=1` logs every file
the game asks for (opens, sizes and loads), and which come from the overlay, to plugins.log: how a modder finds a
file's path.
`tools/datfile.py list|extract` lists and copies files out of `bionicle.dat` (unpacked ones; NuPP-packed files are
listed only); `tools/datfile.py patch` writes a copy of the dat with files replaced, to try a data mod on an exe
without the overlay (the original under Wine; docs/running.md, "Data mods without plugins"). The GUI scripts in the dat are the condensed `.guic` (plain text, no indentation), which
`GUIMaker::LoadScript` tries before the `.gui`, so a mod replaces the `.guic`.

**The GUI registry.** The game calls an action as `fn(caller, param)` and a query as `fn(caller, destination,
param)`, with no word saying which one, so each plugin entry has a trampoline of its own (64 actions and 64 queries,
templates in game.cpp). Their `GUIAction`/`GUIQuery` objects are the host's, not from the GUI's pools, with the
host's strings as names (`SetName` takes from BigBuffer, 3.7), appended to `theGuiMaker`'s lists after the game's
own; the GUI never clears those lists. A name the game has is refused then (a conflict line; overriding the game's
actions is for v3), and the last plugin in load order that registers a name has it (a conflict line). Each registered
name is listed in plugins.log ("host: GUI action gui_demo_opened: gui-demo"). What the parameter is, the host works
out as the parser made it (GuiParser.cpp): a value from -65536 to 65535 is a number (`Action name 3`, `OnActivate name int
3`); a pointer with GUIWindow's vtable is a window, one in an icon list an icon; otherwise, for a button's `Action`,
the word the parser allocated, and for an `OnActivate`/`OnProcess`/... line, the string-table entry it looked up. A
query's use is the calling window's interaction slot that holds it (`Text ? name N` is `BH_GUIQ_TEXT` with param
N; the first slot, if a window names one query twice); a text answer becomes printable ASCII ('?' for the rest)
widened into a buffer of the host's per query (so two windows that ask one query share its last answer), and a
newline becomes the GUI's `\n` line break. Icon, style and tooltip queries arrive as `BH_GUIQ_OTHER` and can't
be answered yet. A failing callback disables its plugin as any other; its actions and
queries then do nothing (a text window keeps its last text).

**The first data mod** is two examples. `examples/gui-demo` (code) registers the actions `gui_demo_opened` and
`gui_demo_tick` and the query `gui_demo_text`, which answers "Modded: gui-demo's actions ran N times".
`examples/gui-mod` (data only, `requires = ["gui-demo"]`) replaces `gui/game_global.guic` with the game's own plus
ten lines: a text window in `MainMenu` (the title: the logo and "Press any button") with `Text ? gui_demo_text 0`,
`OnActivate gui_demo_opened int 7` and `OnProcess gui_demo_tick`. The repository holds no game data, so the script
isn't in it: `make-data.py` takes it from the player's `bionicle.dat` and adds the lines, and `sdk/stage.sh` runs it
when it stages a data mod.

![gui-mod's line on the title screen, from gui-demo's query](images/plugin-gui-mod.jpg)

**Checked (2026-12-24).** The matching build matches as before: exact 6282 -> 6282, no drop. In the vanilla port builds
(Linux and clang-cl, no `BH_PLUGINS`), the three game files with seams compile to the same code and data as before
the change: nufile.c, levelmgr.cpp and main.cpp, from HEAD and from the change, with the paths mapped alike. The
same comparison with `BH_PLUGINS=1` shows all three differ, so the method sees the seams. On both plugin builds with
`BH_NO_PLUGINS=1`, hub1 replays identically to its recording. `sdk/check.sh` passes all its steps, Wine included.
On the Linux plugin build (port/deps/run.sh, Return to skip the movies), gui-mod's script loads from its `data/`
folder. The title shows gui-demo's line, and plugins.log has "gui_demo_opened called by the window GuiModBanner
with the number 7" and, at shutdown, "opened 1 times, 773 ticks" (the screenshot above). The halve-damage and
event-logger libraries built with the 0.2 SDK, not rebuilt, load on the 0.3 Linux host ("loaded halve-damage 0.1.0
(ABI 0.2)"), subscribe as before, and shut down cleanly.
`tools/replay.py test-plugins` passes with the third replay on hub1, on the Linux build and on the clang-cl exe
under Wine, and on whub2 on the Linux build (7.4 has the results). The test-api and gui-mod checks pass on both builds.

### 4.13 x86_64 as built (unit plug64, 2026-12-28)

The x86_64 Linux build ([64bit.md](64bit.md), still a build attempt) loads plugins built for
`x86_64-unknown-linux-gnu`. The ABI is the same (version 0.3, the same header, tables and order); only the
layout differs where a pointer is (3.3): `bh_str` is 16 bytes, and the tables and descriptors that hold pointers
are aligned to 8 with 8-byte slots. sdk/tests/abi_layout.c states both layouts, and check.sh checks both (7.4).
A plugin is one source built once per architecture; the i686 plugins don't change.

```sh
BH_ARCH=x86_64 port/deps/build.sh
cmake -S . -B build-linux64-plug -G Ninja --toolchain cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON -DBH_PLUGINS=ON
ninja -C build-linux64-plug                                   # build-linux64-plug/bionicle
sdk/stage.sh x86_64-unknown-linux-gnu OUT64 hello halve-damage   # OUT64/hello/libhello.so, ...
BH_PLUGIN_DIR=$PWD/OUT64 ...                                  # or playgame's --plugins OUT64
```

playgame takes the x86_64 libraries (build/deps64) for an exe in a folder named `build-linux64`; for another
folder, `--deps build/deps64` (`start`, `run`), or, for tools that don't pass it (tools/replay.py), a copy of the
exe in a folder named build-linux64 beside a `build/deps64` link.

**A library for the other architecture is refused.** `dlopen` can't load a 32-bit library into the 64-bit game (nor
the other way round); the host then reads the library's ELF header and, if its class and machine aren't the
game's, says so instead of glibc's "wrong ELF class":

```
host: refused hello: OUT/hello/libhello.so is a 32-bit library (i686), and this game is 64-bit (x86_64): build the plugin for x86_64-unknown-linux-gnu (sdk/stage.sh x86_64-unknown-linux-gnu DIR)
```

The game goes on with the other plugins. A data mod has no library and is the same folder for every build.
The Windows exe is i686 only; there is no 64-bit Windows build, so no Windows 64 plugin target.

**One fix in the host.** `gui_param` (src/plugin/game.cpp) tested whether a GUI action's parameter is a number by
its low 32 bits; it tests the whole pointer now (64bit.md step 16).

**Checked** (64bit.md step 16). `sdk/check.sh` passes with its x86_64 steps. On the x86_64 plugin build the
seven examples built for x86_64 load at the boot (hello, hello-panic, halve-damage, event-logger, test-api,
gui-demo, gui-mod's data), and `tools/replay.py test-plugins --linux --run` on tests/replays/hub1.bhr.xz passes with
i686's numbers (7.4): "5 hits on the player, damage 50 -> 25 (50%)", the first hit at frame 8511, health differing
on 632 frames and nothing else, test-api's "4 ok lines, 1 creature handles stale after removal, 2 hits cancelled,
the panic disabled it", and gui-mod's script calling gui-demo with the number 7. Its replay without plugins is
identical to the recording, and its three replays are identical to the i686 plugin build's, state and debug lines,
every frame (the third replay's plugins.log the same but for its folders). Two i686 libraries offered to the x86_64 game, and an x86_64 one to the i686 game, are
refused with the line above while the others load.

## 5. Other languages

- **C and C++** work from the header alone: `sdk/examples/hello-c/hello.c` proves it. A header-only C++ wrapper
  (`bh_plugin.hpp`: RAII handles, lambdas for callbacks, `std::string_view` for `bh_str`) is a convenience for v3.
  It must not let C++ exceptions escape. Its trampolines catch everything, as Rust's do.
- **Zig, Odin, C3 and anything else with a C FFI** work too, given the 3.3 rules.
- **Scripting as a plugin, not in the core.** A Lua bridge (`plugins/lua`, written in Rust with mlua) would load
  `scripts/*.lua`, expose the same events and tables to Lua, and live entirely on the public ABI. That keeps the core
  small, and it tests the ABI's completeness for free. sm64coopdx shows the per-mod environment and per-hook return
  conventions that a Lua layer needs (Appendix A).
- **WebAssembly, if sandboxing ever matters** (for example, mods downloaded from strangers). A bridge plugin would
  embed an interpreter and expose the same API as imports. wasmtime's compiler, Cranelift, has no 32-bit x86 backend,
  so on i686 this means an interpreter (wasmi, or wasmtime's portable interpreter if it fits by then). Each frame's
  hooks pay for copies across the sandbox boundary (Extism's model, Appendix A). Not before a real need.
- **The licence** applies to all of these (Decision 10).

## 6. Data mods and code plugins

**One package format.** A data mod is a plugin folder with a `data/` directory and no `library`. Code plugins can
carry data too. Both share one load order, one conflict report and one `plugins.log`. SADX's Mod Loader and Ship of
Harkinian both separate "code" from "replacement files" in practice. One format means a mod that needs both is still
one mod.

**The overlay file system** (v2) has its hook points in src/nu2api/nucore/nufile.c:

- `NuFileOpen` (nufile.c:945) for read modes: before the device lookup, the host maps the game's path (relative,
  backslashes, case-insensitive, as inside the dat) to the first plugin in reverse load order that has
  `data/<path>`. If one does, it opens that file through the PC device (`NuPSFileOpen`), and the dat is skipped.
  Otherwise the game's code runs unchanged.
- `NuFileSize` (nufile.c:1052) looks up the dat first and only then opens the file, and `NuFileExists`
  (nufile_pc.c:38) does its own check. Both get the same mapping, or a mod file would be found by open and
  mis-sized by size.
- The mapping is a hash table built once at start-up from the folders' file lists. It is read-only afterwards, so it
  is safe on the loader thread with no lock. The one-open-file limit of the dat (`ndh->dfhandle`) doesn't apply to
  loose files.
- Paths match those inside `bionicle.dat`, so files extracted with the community's existing tools (QuickBMS
  `ttgames.bms`, docs/prior-art.md) drop in unchanged. The existing BIONICLE Heroes mod manager and HeroHookDLL (also
  in docs/prior-art.md) deserve a look before v2, to keep their layout working. I haven't checked how they work.

*As built (v2, 4.12):* as planned, with these differences. The table is sorted and binary-searched rather than
hashed. `NuFileExists` is `NuFileSize(name) > 0` in this build, so the two checks are one; `NuFileLoadBuffer` gets
the check too, since it reads the dat directly. The paths may have `/` or `\`, any case, and the dat lookup's `@xxx`
prefix or a leading `.\`. Only read opens without a device prefix go through the overlay. The sound streams
(`NuDatGetFileInfo` offsets into the dat, nusound.cpp) don't. `tools/datfile.py` lists and extracts the dat's files
(the unpacked ones), so the QuickBMS script isn't needed for a first mod. The mod manager and HeroHookDLL are still
unchecked.

**What data mods can change, and what they can't yet:**

- **Textures and models** (`.nup`, `.ghg`/`.hgp`): replaced as whole files. Formats are documented in the
  community wiki.
- **Text:** language files replaced as whole files. Changing one string by id needs an API (`bh.text`, v3) over
  `NuLang`/the TCR strings (`LoadTCRStrings`, main.cpp:690).
- **GUI:** .gui scripts replaced as whole files (`guifile`, `GUI\\game_global_ru.gui`). A replaced script can call
  actions and queries that a code plugin registered, which is the main bridge. *As built:* the dat has only the
  condensed scripts, `gui\game_global.guic` and so on, which the game tries first, so a mod replaces the `.guic`
  (examples/gui-mod, 4.12).
- **Levels:** a level's data names its extra things (`LevelExtraThingNames`). With a level-thing registry, a
  data mod's level could ask for a code plugin's thing by name, and `AddLevelExtraThing` (things.cpp:131) would find it.
  *As built, v2 only reads the level's named things* (`bh.level`: creatures, shootables, puzzles, 4.12). Plugin
  things to add to a level are left for v3, with level data a mod can change.
  New levels need the level list (`LevelAvailName`, `AssesAllAvailableLevels`) to accept added entries. That's v3,
  and it needs a closer look at `LEVELSAVAIL`.
- **Config:** creature and level data tokens (`creat_tab`, creaturedata.cpp:345) are parsed by `NuFPar` tables. A
  registry for new tokens (v3) would let a data mod's config file carry a code plugin's data.

**What doesn't overlap.** Code plugins don't edit data files in memory after loading. They either provide a whole
file or use an API. Field-level merging of game records (the problem Bethesda's load order and LOOT fight, Appendix
A) is avoided by having no shared record format to merge.

## 7. Testing and equivalence

### 7.1 Build flavours

| Build | Compiler | `BH_PLUGINS` | Purpose |
|---|---|---|---|
| matching (tools/build.py) | MSVC 7.1 | undefined | reccmp, counting, hook DLL; unchanged byte for byte |
| vanilla port | clang (Windows, then Linux) | 0 | the reference the plugin build is compared against |
| plugin port | clang (Windows, then Linux) | 1 | what players run |

The comparison that matters is between the vanilla and plugin builds of the **same compiler and flags**. The clang
build's own equivalence to the original is a separate question for the clang work, and it shouldn't be mixed up with
the hook layer's.

### 7.2 "No plugin loaded" behaves like no plugin support

What's guaranteed by construction:

- In the MSVC build, hook points are removed by the preprocessor (2.6), so the matching build is identical. The merge
  gate's reccmp and regress check proves it on every change that adds a hook point: no drop, and the same exact
  count.
- With `BH_PLUGINS=1` and no plugin loaded, every `bh_live[...]` is 0. Each hook point is a byte load and an untaken
  branch, with no argument evaluated. The loader with no `plugins/` folder allocates nothing in the game's buffers
  (3.7).

What has to be checked, per hook point:

- **Rounding points (2.2).** Compile the host function with MSVC 7.1 both ways (`BH_PLUGINS` undefined, and 1), and
  check that the `BH_PLUGINS=1` object adds no x87 store and reload. This is the comparison `tools/fgroup.py
  --rounding` already makes against the original, pointed at the two flavours (a small extension). Do the same
  check, by disassembly, on the clang objects. Hook points placed by the 2.2 rules should pass trivially.
- **Taken addresses.** `&Damage` in `BH_FILTER_DAMAGE` makes a local addressable in the plugin build. The review
  confirms that the function never reads it uninitialised.

What's tested by running (7.3):

- The replay harness plays one recorded input stream in both builds, with no plugins, and compares a per-frame state
  hash. Any difference fails, and the first differing frame is reported.
- The smoke route (tools/smoke.py) on the plugin build with no plugins must pass its checkpoints. With a
  test plugin, the route also exercises v0's events (below).

### 7.3 A replay harness, and how it relates to plugins

A deterministic replay is the strongest test for both the base game and plugins. **Built (replay1, 2026-12-24):
docs/replay.md** (port/replay, tools/replay.py; where the seams went, and what differs from the design below).
The design here assumes it lives in the **platform layer**, compiled into every port build and independent of
`BH_PLUGINS`, so the vanilla build can be replayed too:

- **Input:** record and inject at `NuPadRead` (pcapi.cpp:2764), so `ProcessInputs` (main.cpp:469) sees the recorded
  pads. The game's own pad recorder is compiled out on the PC: `PadRecordInit` (main.cpp:664) calls an empty
  function. (`GameSystem::BeginLevel` sets a `RecActive` flag and `GameSystem::Process` steps `RecIndx`,
  gamesys.cpp:437, 3342; not looked at yet.)
- **Time:** a fixed step from `NuFrameEnd` (nuapi.c:58) in place of `NuTimeGet`'s real time, since `FRAMETIME` feeds
  the game logic.
- **Loading:** `multithreaded = 0`, so `LoadingScreenLoop_New` takes `LoadingScreenLoop_NoBgLoad`
  (LoadingScreen.cpp:3122) and the load's pace stops varying (docs/matching.md, round 60: "The load's pace is not
  deterministic").
- **Randomness:** seeded at start (`qrand`, gamesys.cpp:101; numath's `nurand.c`).
- **State hash** at the end of each frame: the player's position and health, each live creature's slot, position
  and health, `Game.LevelTime`, the random state and the current level. It's computed by a read-only function, so
  calling it can't change the game.

The plugin input filter (`input`, v1) is the same kind of hook as the harness's injection, but it sits after it. The
harness feeds the recorded pads, and plugins see and may change them. A replay of a session with plugins is
reproducible only if the plugins are deterministic. The SDK offers `ctx.random()` from a plugin-private generator,
seeded from the replay seed. Plugins never draw from the game's `qrand`, because consuming the game's random numbers
changes the game. Factorio's lesson (Appendix A): document which plugin actions break replays.

### 7.4 Testing plugins and the SDK

- **SDK tests, without the game (built):** `sdk/check.sh`. The mock host is its own crate, `bh-mock` (4.9), which
  fills the tables with Rust functions and records log lines, draws and misuse. `bh/tests/mock.rs` covers
  registration and ordering, the three v0 events, text and rect, handle staleness (and the raw `BH_ERR_STALE`
  under it), `size` checks against an "old host", a panic in a callback or in init, an `Err` from a callback, ABI
  mismatches refused by the host and by the SDK, deferred writes, a host without `bh.creature`, and a `bh_ctx` kept
  past its callback. Each example's `tests/load.rs` loads the real library (Rust `.so`, C `.so`) through `dlopen`.
  All of it runs on x86_64 and natively on i686-linux.
- **ABI tests:** `sdk/tests/abi_layout.c` compiled by clang for the three i686 targets and by mingw-w64 gcc, and
  for x86_64-unknown-linux-gnu (its x86_64 table, 4.13), bindgen's layout asserts compiled by rustc for each Rust
  target, and `tools/bindgen-sdk.sh --check` comparing the two sets of numbers (3.2); the C hello plugin built
  against the header for each target. check.sh also stages the Rust examples and a plugin made from the template
  for x86_64-unknown-linux-gnu and checks each library's ELF class, machine and exports.
- **Windows DLLs without Windows:** check.sh checks each plugin DLL's exports and imports with llvm-objdump, and
  runs it under Wine in `sdk/tests/wine/loader.c`, a stub host that also checks that no plugin call changes the x87
  control word or MXCSR (3.9). None does.
- **In-game tests:** `plugins/test-events` logs every event with its frame number, and `plugins/test-api` checks API
  results. `test-api` checks that a creature handle goes stale after `creature_removed` and after `level_exit`, that
  text draws (screenshot non-blank in the expected region), that a deliberate panic disables only the test plugin,
  and that a filter's cancel works. A `tools/plugintest.py` runs them headless (Xvfb, as smoke.py does) on the replay
  harness and compares the event log with a stored expectation.
  *As built (plugv2, 2026-12-24):* `sdk/examples/test-api`, run by `tools/replay.py test-plugins` as a third replay
  (below) rather than by a tool of its own; event-logger takes `test-events`' place. It logs "ok: ..." and
  "FAIL: ..." lines to plugins.log. It checks that a creature removed is readable in its `creature_removed` and
  stale on the next frame, and that every creature and shootable handle kept at `level_exit` is stale at the next
  `level_start`. It checks that `text` succeeds every frame (the return value, not the screen). At each
  `level_start` it lists the level's shootables and checks that `find_shootable` of the first one's name gives
  the same handle. It cancels every hit on the player (`config.toml`: `cancel`), and no `damage_applied` for the
  player may follow. On the frame after the second cancel (`panic_after`) it panics. Its mock test
  (`tests/load.rs`) runs the same checks without the game.
- **The smoke route** with `test-events` loaded covers v0's events today. The route reaches no enemies or damage
  (docs/running.md), so damage tests need the replay harness or a level the route doesn't visit.
- **The plugin replay test (built, replay2, 2026-12-24):** `tools/replay.py test-plugins` (docs/running.md,
  "Replays"). It replays a recording that reaches damage on a `BH_PLUGINS=ON` exe twice, without plugins
  (`BH_NO_PLUGINS=1`) and with halve-damage and event-logger, and fails (exit 3) unless: plugins.log shows both
  plugins loaded and none disabled; the logger saw `level_start`, `level_exit`, `creature_spawned` and
  `damage_applied`; every hit on the player that halve-damage logs is the original damage times its percent, with
  its carry of the odd half (reset at each level), and its shutdown totals (when logged) add up; and the two
  replays' state lines cover the same frames and differ only in the player's health, never lower with the plugins,
  and only from the first frame the player is hit; the `rand()` state in `BH_REPLAY_DEBUG`'s lines is the same in
  both, which shows the plugins draw nothing from the game's generator (7.3; nor do they import `rand`, docs/linux.md
  1.19). Result on rec/hub1.bhr (replay1's Linux recording: the hub, the Piraka Bluff portal, a fight; 9142
  frames), the same on both builds (build-linux-plug/bionicle through `playgame --linux`, before and after the
  vtable fix of docs/linux.md 1.19, and the clang-cl `BH_PLUGINS=ON` exe under Wine):
  "5 hits on the player, damage 50 -> 25 (50%); events: creature_removed 2, creature_spawned 8, damage_applied 12,
  level_exit 1, level_start 2"; "9142 frames; the first hit at frame 8511; health differs on 632 frames, nothing
  else; the rand() state compared on 9142 frames". The plugin build's replay without plugins is identical to the
  vanilla build's and, on the fixed Linux build, to the clang-cl exe's under Wine (every state and debug line).
  The replay ends the process with `_exit` at the recording's end, so the plugins' shutdown lines aren't written
  in a replay and that check is skipped.
- **The third replay (built, plugv2, 2026-12-24):** with test-api in the staged folder, `test-plugins` replays the
  recording a third time with test-api, event-logger, gui-demo and gui-mod, each replay loading its own copy of the
  plugins it names. It fails unless test-api loaded and logged no "FAIL", and logged its ok lines: the handles stale
  after a level exit, a level-exit summary, and the level's shootables. It must have drawn text and cancelled at
  least one hit. At the base run's first hit on the player, the player must lose no health in this run. The
  deliberate panic must be logged, the host must disable test-api and no other plugin, and event-logger must log
  on after it. gui-demo's actions and query must be added, gui-mod's file overlaid, and gui-mod's script (the title
  screen, which every recording passes) must call gui-demo's action. Result on tests/replays/hub1.bhr.xz,
  Linux plugin build (`--linux --run`): "TEST-PLUGINS PASS". Replays 2 and 3 as before. The test-api line was "4
  ok lines, 1 creature handles stale after removal, 2 hits cancelled, the panic disabled it; the first hit at frame
  8511; gui-mod's script called gui-demo: gui_demo_opened called by the window GuiModBanner with the number 7".
  Its ok lines: frontend_hub has no shootables; water1 has 259, `find_shootable("redToaShootable")` is the first
  (hits 150, active, room 4). The shootable filter saw the player's shots on Bio_Shrubs1 (15 each). The panic came
  on the frame after the second cancelled hit, and event-logger logged on to the end. The clang-cl
  `BH_PLUGINS=ON` exe under Wine gives the same lines, also "TEST-PLUGINS PASS". The third replay's state and
  debug lines are identical on the two builds, every frame, so the cancels, the panic and the GUI calls fall on
  the same frames. On both builds the replay without plugins is identical to the recording. On
  tests/replays/whub2.bhr.xz (21870 frames), Linux plugin build: "TEST-PLUGINS PASS", with "5 hits on the player,
  damage 55 -> 27 (50%)", the first hit at frame 21223, "4 ok lines, 1 creature handles stale after removal, 2 hits
  cancelled, the panic disabled it", and gui-mod calling gui-demo. Its replay without plugins is identical to the
  recording. whub2 was not run under Wine. *x86_64 (plug64, 2026-12-28; 4.13):* hub1 on the x86_64 plugin build with
  the examples built for `x86_64-unknown-linux-gnu`: "TEST-PLUGINS PASS", every summary line as on i686, and each
  of its three replays identical to the i686 build's, every frame.

### 7.5 The matching gate

- **If the gate stays:** hook points stay compiled out of the matching build (Decision 2). Plugin work never
  touches a counted function's bytes. The hook DLL keeps measuring what it measures now.
- **If the gate goes:** keep `#if BH_PLUGINS` anyway. The vanilla port build becomes the reference that replays
  compare against, and the switch is the cheapest proof that the plugin layer is the only difference. Hook points
  can then go into functions without worrying about scores. The 2.2 placement rules (rounding points, observed
  order) still apply, because they are about behaviour, not bytes.

## 8. Staging

### v0: the smallest version worth building

- **Contents:** `sdk/include/bh_plugin.h` (3.11), `bh-sys`, `bh` with the mock host, the Rust and C hello plugins, and
  src/plugin/ (the loader, manifest parsing, the core, game and render2d tables, panic and FPU guards). Three hook
  points: `game_ready`, `frame` and `render_2d`, in main.cpp. The CMake option `BH_PLUGINS`.
- **Done when:**
  - the plugin build with `plugins/hello/` shows "Hello from Rust: frame N in <level>" on the title screen and in
    the hub, under `tools/rungame --headless`;
  - the same build without the folder passes the smoke route;
  - the matching build's reccmp counts are unchanged;
  - a hello variant that panics on frame 100 is disabled with a log line and the game continues.
- *Done on both port builds, 2026-12-23 (unit plugv0, 4.10).* Under Wine (the clang-cl exe, playgame) and on Linux
  (playgame --linux), with `BH_PLUGIN_DIR` pointing at `sdk/stage.sh`'s folders: hello draws "Hello from Rust: frame
  N in frontend_hub" on the title and in the hub; hello-panic is disabled at frame 100 with its panic in plugins.log,
  and hello and the game go on. Without plugins smoke_linux.py passes 18/18; smoke.py --exe passes 17/18 in both
  runs, missing 02-hub-ledges on the save prompt (route1 had just moved the shared prefix's old save, which the
  route then assumed). The matching build stays exact 6282 -> 6282.
- **Depends on:** a port build that boots to the title screen. That's the clang-cl build (clang1) together with the
  boot fixes (boot1). It also needs Rust in the dev shell (Decision 6).
- **Doesn't depend on the game:** the header, `bh-sys`, `bh`, the mock host and the C example can all be done now.
  *Done, 2026-12-23 (unit sdk1, 4.9), including the panic-on-frame-100 variant against the mock host and Wine.*
  So can the host's loader, as a unit test harness that loads `hello.dll` under Wine with a stub game. If the port
  build is late, Decision 3(c) puts the same host into a variant of the hook DLL inside the original exe: hookmain.c
  loads plugins after patching, and the three host functions are exact and hooked. It would need a second object
  build of main.cpp with `BH_PLUGINS=1`, and that is the part that would be thrown away.

### v1: gameplay

Creature handles and the generation table, `bh.creature` (player, iterate, position, health, deferred writes),
`level_start`/`level_exit`, `creature_spawned`/`removed`, the `damage` filter and `damage_applied`, the `input` filter,
per-plugin config files, and `plugins.log` conflict reporting. Tests: `test-api` on the replay harness, which v1
should land together with, since damage can't be reached on the smoke route.

*Done on both port builds, 2026-12-24 (unit plugv1, 4.11), ABI 0.2.* Everything listed above, plus the manifest key
`requires`, `max_health` and `name` in `bh.creature`, and the examples halve-damage and event-logger. In the first
level, Piraka Bluff, under Wine and on Linux, the logger shows level_start and level_exit, creatures spawning and
being removed with their type names and the hits, and halve-damage turns the crabs' 10 into 5 (a quarter heart a hit
instead of a half; the screenshots of the hearts went with the unit's report). Without plugins (the same
`BH_PLUGINS=ON` exes, no plugin folder) the smoke route passes 18/18 on both builds (smoke.py --exe under Wine,
smoke_linux.py). The matching build stays exact 6282 -> 6282. Not done then: a test on the replay harness, which unit
replay1 was building at the same time; replay2 built it (`tools/replay.py test-plugins`, 7.4). The input filter is placed so that the harness's injection at `NuPadRead` comes
before it (4.11); it is tested against the mock host and, reading only, in the game.

### v2: data and the game's registries

*Built (unit plugv2, 2026-12-24; 4.12): ABI 0.3.* What was planned: the overlay file system (section 6), GUI actions
and queries, level things by name, shootable damage, and the first real mod as a proof, a data mod that replaces a
.gui script and calls a code plugin's GUI action.

What was built:

- **The overlay**: each enabled plugin's `data/` replaces or adds the dat's files by path, the later in load order
  winning a shared path (a conflict line). `NuFileOpen`, `NuFileSize` and `NuFileLoadBuffer` check it, in
  `#if BH_PLUGINS` blocks. `BH_FILE_TRACE=1` logs every file the game asks for, and `tools/datfile.py` lists and
  extracts the dat's files.
- **`bh.gui`**: up to 64 actions and 64 queries, added to the game's lists after its own, before the GUI data
  loads. A name the game has is refused, and the later plugin has a shared name. Action parameters are a number,
  a word, a window or an icon. Queries answer text, a state, or a position, size, alpha or angle.
- **`bh.level`**: the level's named creatures, shootables (a new handle kind, stale at `level_exit`) and puzzles,
  read only.
- **`BH_FL_SHOOTABLE_DAMAGE`**: a filter on hits on shootables, separate from the creatures' damage filter.
- **The first mod**: `examples/gui-mod`, a data mod, puts a line on the title screen, "Modded: gui-demo's actions
  ran N times". The line is the answer to `examples/gui-demo`'s query, and the window calls gui-demo's actions when
  it opens and every frame. The script is generated from the player's dat at staging, so no game data is in the
  repository (docs/images/plugin-gui-mod.jpg).
- **`examples/test-api`**, the in-game API test of 7.4, run by `tools/replay.py test-plugins` as a third replay.

Left for later: plugin things added to a level (`AddLevelExtraThing`'s registry), replacing the game's own GUI
actions (an exclusive override, v3), a file provider for code plugins, a patch format for game files that several
mods change, and overlaying the sound streams.

### v3 and later

Linux i686 (M6) with the same plugins rebuilt for `i686-unknown-linux-gnu`, the C++ wrapper, exclusive overrides for
behaviours (creature AI step first), spawning commands, `bh.text`, `bh.save` sidecar files, config tokens, debug menu
entries, dev-only reload (4.6), a Lua bridge plugin, and ABI 1.0.

### What to prototype first

The header, `bh` and the mock host, with the hello plugin passing `cargo test` against the mock. That needs no game
and no port build, and it settles the shape of `Ctx`, the registration closures, the panic guard and the size checks
before any C++ is written. Next, the three-line host in main.cpp, as soon as a port build reaches the title screen.

## Appendix A: Prior art

Researched 2026-12-23. The searches named only the public projects. Each link was opened.

**N64: Recompiled (Zelda64Recomp).** A mod is an `.nrm` zip: a manifest, MIPS code plus symbols that are recompiled
at start-up, and optional native libraries. `RECOMP_HOOK`/`RECOMP_HOOK_RETURN` add entry and return hooks by symbol.
Any number of mods can hook one function, because the runtime rebuilds hooked functions with hook slots.
`RECOMP_PATCH` replaces a function and is exclusive: a second replacement is a `ModConflict`, and replacing a
function the base port patched is a `BaseRecompConflict` unless forced. Mods can export to each other
(`RECOMP_EXPORT`/`IMPORT`) and declare events. `mod.toml` lists a minimum runtime version and versioned
dependencies. **Copy:** many hooks, one replacement, conflicts detected at load; versioned dependencies.
**Avoid:** unchecked callback signatures (the guide calls a mismatch "undefined behavior").
<https://hackmd.io/@Wiseguy/HyhUXwiV0>,
<https://github.com/N64Recomp/N64ModernRuntime/blob/main/librecomp/src/mods.cpp>,
<https://github.com/Zelda64Recomp/MMRecompModTemplate/blob/main/mod.toml>

**Ship of Harkinian (Ocarina of Time port).** GameInteractor is about 85 events compiled into the game
(`DEFINE_HOOK(OnActorUpdate, (void* actor))`). Code registers with `RegisterGameHook<H>` or its ForID, ForPtr and
ForFilter variants, and the game calls `ExecuteHooks<H>(...)`. Unregistering is deferred to the next execute.
`OnVanillaBehavior(flag, bool* should, ...)` vetoes original behaviour at marked points. Execution order is
explicitly not guaranteed (the storage is an `unordered_map`), and every hook user lives in the same tree. Data mods
are `.otr`/`.o2r` archives in `mods/`. **Copy:** typed compiled-in hooks; registration filtered by id or pointer;
"should" vetoes at decision points; deferred unregistering. **Avoid:** unspecified order and `va_list` arguments,
neither of which works across a C ABI to Rust.
<https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Enhancements/game-interactor/GameInteractor.h>,
<https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Enhancements/game-interactor/GameInteractor_HookTable.h>

**sm64coopdx (Super Mario 64 port).** Lua mods with `hook_event(HOOK_MARIO_UPDATE, fn)` and others, and a return
convention documented per hook (`HOOK_ALLOW_INTERACT` returns true to allow, `HOOK_ON_DEATH` false to prevent). Also
`hook_behavior`, `hook_mario_action` and `hook_chat_command`. Each mod gets its own `_ENV` with `load`, `loadstring`,
`dofile` and `collectgarbage` removed. The host sends the mod list with file sizes and hashes. Two mods sharing an
`incompatible` token can't both be enabled. **Copy:** incompatibility tokens; per-event cancel conventions; a
host-authoritative mod set with hashes. **Avoid:** cross-mod order left unstated.
<https://github.com/coop-deluxe/sm64coopdx/blob/main/docs/lua/guides/hooks.md>,
<https://github.com/coop-deluxe/sm64coopdx/blob/main/src/pc/lua/smlua.c>

**Quake II's game DLL, Source and Metamod.** Quake II's engine calls `GetGameApi(game_import_t *)` and gets a
`game_export_t *`: two tables of function pointers, refused unless `apiversion == GAME_API_VERSION`. `edict_t` has a
shared prefix that the game extends, with `edict_size` exported. Only one game DLL can load. Source's
`CreateInterface(name, &rc)` uses version strings and keeps old ones exported (`VEngineServer021`, `022`, `023`). The
rule in interface.h: expose an appended-only interface under both names, and give an incompatible one a new name with
the old one wrapped. Metamod:Source's SourceHook stacks pre and post hooks on virtual functions, with results
`IGNORED`/`HANDLED`/`OVERRIDE`/`SUPERCEDE`. **Copy:** tables negotiated at load; a version string per interface with
old ones kept; append-only; a size or prefix on shared structs. **Avoid:** one global version integer that must
match exactly; a design that allows one module only.
<https://github.com/id-Software/Quake-2/blob/master/game/game.h>,
<https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/tier1/interface.h>,
<https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/eiface.h>,
<https://wiki.alliedmods.net/SourceHook_Development>

**SADX Mod Loader (Sonic Adventure DX).** A mod DLL exports `SADXModInfo`: a version, an init function, and arrays
of raw patches, jumps, calls and pointers that the loader writes into the exe. Optional exports (`Init`, `OnFrame`,
`OnInput`, `OnControl`, `OnExit`, `OnRenderDeviceReset`) are found with `GetProcAddress`. `HelperFunctions` has a
version field, with members marked "Requires version >= N", and each mod checks it itself. Data mods use a `system/`
folder and `ReplaceFiles`, and the later mod wins. Code patches are written in load order with no ownership check,
so the last writer silently wins. **Copy:** a folder overlay with a defined priority; a helper table that only grows.
**Avoid:** raw address writes with no record of who owns each address.
<https://github.com/X-Hax/sadx-mod-loader/blob/master/SADXModLoader/include/SADXModInfo.h>,
<https://github.com/X-Hax/sadx-mod-loader/blob/master/SADXModLoader/dllmain.cpp>

**SKSE and Address Library (Skyrim).** A plugin exports version data and `SKSEPlugin_Load(const SKSEInterface *)`.
Structures only grow at the end. Under the old query-function scheme, plugins claimed to be compatible and then
failed at start-up after the Anniversary Edition update. Compatibility is now declared as data: a list of exact
runtime versions, or flags for independence from addresses (Address Library), signature scanning, or the newer
struct layout. Each game update can break three things separately: addresses, struct layouts, and the address
database's encoding. SKSE gives a reason string for each plugin it disables. **Copy:** compatibility as data read
without running plugin code; precise refusal reasons. **Avoid:** asking the plugin's code whether it is compatible.
<https://github.com/ianpatt/skse64/blob/master/skse64/PluginAPI.h>,
<https://github.com/ianpatt/skse64/blob/master/skse64/PluginManager.cpp>,
<https://github.com/meh321/AddressLibraryDatabase>

**Rust.**

- red4ext-rs, Rust over Cyberpunk 2077's C++ SDK: a `Plugin` trait (`NAME`, `AUTHOR`, `VERSION`, `exports()`), a
  cdylib, and `export_plugin_symbols!`. It tells authors to free engine memory with the engine's allocator, never
  Rust's.
- abi_stable and stabby make Rust-to-Rust ABIs with layout checks at load. abi_stable supports plugins "without
  support for unloading"; stabby lists its own limits (leaked vtables, compile time).
- The `"C-unwind"` ABI arrived in Rust 1.71. Since 1.81, a panic escaping `extern "C"` aborts.
- hot-lib-reloader works with libloading, a watcher and a shadow copy, and lists what breaks. rust-lang/rust#88737
  (thread-local destructors make `dlclose` a use-after-free) is open, and the advice is not to unload.

**Copy:** a catch_unwind guard in the export macro; append-only tables; C ABI and bindgen between host and plugin.
**Avoid:** promising unload or hot reload.
<https://github.com/jac3km4/red4ext-rs>, <https://docs.rs/abi_stable/latest/abi_stable/>,
<https://github.com/ZettaScaleLabs/stabby>, <https://blog.rust-lang.org/2024/09/05/Rust-1.81.0/>,
<https://github.com/rust-lang/rust/issues/88737>, <https://github.com/rksm/hot-lib-reloader-rs>

**WebAssembly hosts (Extism, Zed).** Extism injects host functions that the plugin sees as imports, and passes data
as offsets into the plugin's memory. A manifest limits hosts, paths and memory. Zed's extensions are Rust compiled to
`wasm32-wasip2` components on wasmtime, with the interface in WIT. Each extension is instantiated against the frozen
API snapshot it was built for. **Copy:** frozen per-version interface snapshots; a capability manifest. **Avoid,
for every-frame game hooks:** each call copies across the sandbox and can't hold game pointers.
<https://extism.org/docs/concepts/host-functions>, <https://extism.org/docs/concepts/manifest>,
<https://zed.dev/docs/extensions/developing-extensions>, <https://zed.dev/blog/zed-decoded-extensions>

**Factorio and OpenRCT2.** Factorio's data stage runs three passes (`data.lua`, `data-updates.lua`,
`data-final-fixes.lua`) so mods can adjust each other's prototypes. Load order is by dependency depth, then by name.
In `on_load`, anything beyond three allowed actions "will lead to desyncs, breaking both multiplayer and replays".
OpenRCT2's JavaScript plugins declare `targetApiVersion`, which keeps the old behaviour for each breaking change, and
`minApiVersion`. State changes go through game actions with a query step and an execute step. **Copy:** versioning by
behaviour (target plus minimum); a query/execute split; stating what breaks replays. **Avoid:** state changes outside
a defined point.
<https://lua-api.factorio.com/latest/auxiliary/data-lifecycle.html>,
<https://github.com/OpenRCT2/OpenRCT2/blob/develop/distribution/scripting/scripting.md>,
<https://github.com/OpenRCT2/OpenRCT2/blob/develop/distribution/scripting/openrct2.d.ts>

**Fabric Mixin and Harmony/HarmonyX.** Mixin rewrites bytecode before a class loads. Injectors chain on one target,
"overwriting is inherently incompatible", and a target takes one redirector. Harmony has prefixes, postfixes and
transpilers, with `[HarmonyPriority]` (default 400) and `[HarmonyBefore]`/`[HarmonyAfter]` by id. In Harmony the
first prefix that returns false skips the remaining prefixes that have side effects. HarmonyX runs all prefixes and
exposes `__runOriginal`. **Copy:** priority plus before/after by id; one shared "will the original run" flag that
everyone sees. **Avoid:** whole replacement as the default; leaving skip semantics unstated (the two libraries
differ).
<https://wiki.fabricmc.net/tutorial:mixin_introduction>, <https://harmony.pardeike.net/articles/priorities.html>,
<https://harmony.pardeike.net/articles/patching-prefix.html>,
<https://github.com/BepInEx/HarmonyX/wiki/Difference-between-Harmony-and-HarmonyX>

**Bethesda load order and LOOT.** The "rule of one": the last-loaded plugin's version of a record wins. LOOT sorts a
graph of hard edges (masters, requirements, load-after metadata) and soft ones (groups, overlap), breaks ties by the
current order and then by filename, and reports cycles. **Copy:** a deterministic order from declared edges with
stable tie-breaks. **Avoid:** whole-record overrides as the only way to merge.
<https://loot.github.io/docs/help/introduction-to-load-orders>, <https://loot.readthedocs.io/en/latest/app/sorting.html>

**OpenGOAL (Jak and Daxter port).** A mod is a whole copy of the source tree made from the OG-Mod-Base template, with
its own binaries. The launcher installs mods from a catalogue URL. Nothing composes: two mods can't be combined
without merging their source. **Copy:** a JSON mod catalogue. **Avoid:** modding by fork.
<https://github.com/OpenGOAL-Mods/OG-Mod-Base>, <https://opengoal.dev/docs/faq>

**Not confirmed:** the Address Library's Nexus page (it refused the fetch; the database repository is cited
instead). Microsoft Flight Simulator and Veloren were skipped.
