//! The SDK against the mock host, in one process: each test declares its plugins with `plugin_entry!`
//! (so several can load at once) and drives them through `bh_mock::Host`.

use std::sync::atomic::{AtomicU32, Ordering};

use bh::prelude::*;
use bh::sys;
use bh_mock::{Config, Host, LoadError, PluginState};

fn log_has(host: &Host, needle: &str) -> bool {
    host.log_text().contains(needle)
}

// --- Registration and the three v0 events ------------------------------------------------------------

struct Events {
    frames: u32,
}

impl Plugin for Events {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        assert_eq!(reg.id(), "events");
        reg.on_game_ready(0, |_me, ctx| log::info!("game_ready at frame {}", ctx.frame_count()))?;
        reg.on_frame(10, |me, ctx| {
            me.frames += 1;
            log::info!("frame {} (late), paused {}", ctx.frame_count(), ctx.paused());
        })?;
        reg.on_frame(-10, |_me, ctx| log::info!("frame {} (early)", ctx.frame_count()))?;
        reg.on_render_2d(0, |me, r2d| {
            r2d.rect(0, 0, 100, 20, Rgba::BLACK)?;
            r2d.text(
                4,
                4,
                Rgba::new(0x12, 0x34, 0x56, 0x78),
                &format!("events: {} frames", me.frames),
            )
        })?;
        Ok(Events { frames: 0 })
    }

    fn shutdown(&mut self) {
        log::info!("shutdown after {} frames", self.frames);
    }
}
bh::plugin_entry!(fn events_entry, Events, id = "events");

#[test]
fn registration_and_the_v0_events() {
    let host = Host::new();
    let id = host.load(events_entry, "events").unwrap();
    assert_eq!(host.subscriptions(id), 4);
    assert!(log_has(&host, "[host] info: loaded events"));

    host.game_ready();
    host.run_frame();
    host.set_paused(true);
    host.run_frame();

    let lines: Vec<String> = host
        .log_lines()
        .into_iter()
        .filter(|l| l.plugin == "events")
        .map(|l| l.text)
        .collect();
    assert_eq!(
        lines,
        [
            "game_ready at frame 0",
            "frame 1 (early)", // order -10 runs before order 10
            "frame 1 (late), paused false",
            "frame 2 (early)",
            "frame 2 (late), paused true",
        ]
    );
    let draws = host.draws();
    assert_eq!(draws.len(), 4);
    assert_eq!(
        draws[3],
        bh_mock::Draw::Text {
            plugin: "events".into(),
            frame: 2,
            x: 4,
            y: 4,
            rgba: 0x1234_5678,
            text: "events: 2 frames".into()
        }
    );
    assert_eq!(
        draws[2],
        bh_mock::Draw::Rect {
            plugin: "events".into(),
            frame: 2,
            rect: (0, 0, 100, 20),
            rgba: 0xff
        }
    );

    host.shutdown();
    assert_eq!(host.state(id), PluginState::Shutdown);
    assert!(log_has(&host, "[events] info: shutdown after 2 frames"));
    assert!(host.violations().is_empty());
}

// --- The game accessors --------------------------------------------------------------------------------

struct Level;

impl Plugin for Level {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, ctx| {
            let name = ctx.level_name();
            log::info!("level {name:?}, dt {}", ctx.frame_time());
        })?;
        Ok(Level)
    }
}
bh::plugin_entry!(fn level_entry, Level, id = "level");

#[test]
fn level_name_and_frame_time() {
    let host = Host::new();
    host.load(level_entry, "level").unwrap();
    host.frame();
    host.set_level(Some("FrontEnd"));
    host.frame();
    let long = "L".repeat(200); // longer than the SDK's first buffer
    host.set_level(Some(&long));
    host.frame();
    let dt = 1.0f32 / 60.0;
    assert!(log_has(&host, &format!("[level] info: level None, dt {dt}")));
    assert!(log_has(
        &host,
        &format!("[level] info: level Some(\"FrontEnd\"), dt {dt}")
    ));
    assert!(log_has(&host, &format!("[level] info: level Some(\"{long}\")")));
}

// --- A panic disables the plugin -----------------------------------------------------------------------

struct Panics {
    frames: u32,
}

impl Plugin for Panics {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |me, _ctx| {
            me.frames += 1;
            if me.frames == 3 {
                panic!("boom at frame {}", me.frames);
            }
        })?;
        reg.on_render_2d(0, |me, r2d| {
            r2d.text(0, 0, Rgba::WHITE, &format!("panics: {}", me.frames))
        })?;
        Ok(Panics { frames: 0 })
    }

    fn shutdown(&mut self) {
        log::info!("shutdown must not run after a panic");
    }
}
bh::plugin_entry!(fn panics_entry, Panics, id = "panics");

struct Survivor;

impl Plugin for Survivor {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_render_2d(0, |_me, r2d| {
            let n = r2d.frame_count();
            r2d.text(0, 20, Rgba::WHITE, &format!("survivor: {n}"))
        })?;
        Ok(Survivor)
    }
}
bh::plugin_entry!(fn survivor_entry, Survivor, id = "survivor");

#[test]
fn a_panic_disables_only_that_plugin() {
    let host = Host::new();
    let bad = host.load(panics_entry, "panics").unwrap();
    let good = host.load(survivor_entry, "survivor").unwrap();
    host.run_frame();
    host.run_frame();
    assert_eq!(host.texts(), ["panics: 2", "survivor: 2"]);

    host.run_frame();
    assert_eq!(
        host.state(bad),
        PluginState::Disabled("its frame callback returned -1".into())
    );
    assert_eq!(host.subscriptions(bad), 0);
    assert_eq!(
        host.texts(),
        ["survivor: 3"],
        "the panicking plugin's render_2d no longer runs"
    );
    let log = host.log_text();
    let line = log
        .lines()
        .find(|l| l.starts_with("[panics] error: panic in frame:"))
        .expect(&log);
    assert!(line.contains("boom at frame 3 (at rust/bh/tests/mock.rs:"), "{line}");

    host.run_frame();
    assert_eq!(host.texts(), ["survivor: 4"]);
    host.shutdown();
    assert!(!log_has(&host, "shutdown must not run"));
    assert_eq!(host.state(good), PluginState::Shutdown);
    assert!(host.violations().is_empty());
}

struct PanicsInInit;

impl Plugin for PanicsInInit {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, _ctx| ())?;
        panic!("no config file");
    }
}
bh::plugin_entry!(fn panics_in_init_entry, PanicsInInit, id = "panics-in-init");

struct FailsInInit;

impl Plugin for FailsInInit {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, _ctx| ())?;
        Err(bh::Error::Unsupported)
    }
}
bh::plugin_entry!(fn fails_in_init_entry, FailsInInit, id = "fails-in-init");

#[test]
fn init_that_panics_or_fails_is_not_loaded() {
    let host = Host::new();
    assert_eq!(
        host.load(panics_in_init_entry, "panics-in-init"),
        Err(LoadError::InitFailed(sys::BH_ERR_PANIC))
    );
    assert_eq!(host.subscriptions(0), 0, "what init registered is dropped");
    assert!(log_has(
        &host,
        "[panics-in-init] error: panic in init: no config file (at rust/bh/tests/mock.rs:"
    ));

    assert_eq!(
        host.load(fails_in_init_entry, "fails-in-init"),
        Err(LoadError::InitFailed(sys::BH_ERR_UNSUPPORTED))
    );
    assert_eq!(host.subscriptions(1), 0);
    assert!(log_has(
        &host,
        "[fails-in-init] error: fails-in-init: init failed: not supported by this host"
    ));
    host.run_frame();
    host.shutdown();
}

// --- A callback's Err is a warning, not a failure ------------------------------------------------------

struct Errs;

impl Plugin for Errs {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, _ctx| Err(bh::Error::Stale))?;
        Ok(Errs)
    }
}
bh::plugin_entry!(fn errs_entry, Errs, id = "errs");

#[test]
fn a_callback_err_is_logged_and_the_plugin_stays() {
    let host = Host::new();
    let id = host.load(errs_entry, "errs").unwrap();
    host.frame();
    host.frame();
    assert!(host.is_enabled(id));
    assert_eq!(
        host.log_text()
            .matches("[errs] warn: frame callback: the object is gone (stale handle)")
            .count(),
        2
    );
}

// --- ABI versions --------------------------------------------------------------------------------------

static INITS: AtomicU32 = AtomicU32::new(0);

unsafe extern "C" fn counting_init(_host: *mut sys::bh_host, _core: *const sys::bh_core) -> i32 {
    INITS.fetch_add(1, Ordering::SeqCst);
    0
}

unsafe extern "C" fn no_shutdown(_host: *mut sys::bh_host) {}

struct RawDesc(sys::bh_plugin_desc);
unsafe impl Sync for RawDesc {}

macro_rules! raw_plugin {
    ($name:ident, $major:expr, $minor:expr) => {
        extern "C" fn $name() -> *const sys::bh_plugin_desc {
            static DESC: RawDesc = RawDesc(sys::bh_plugin_desc {
                size: size_of::<sys::bh_plugin_desc>() as u32,
                abi_major: $major,
                abi_minor: $minor,
                id: c"raw".as_ptr(),
                version: c"1.0.0".as_ptr(),
                init: Some(counting_init),
                shutdown: Some(no_shutdown),
            });
            &DESC.0
        }
    };
}
raw_plugin!(raw_next_major, 1, 0);
raw_plugin!(raw_newer_minor, 0, sys::BH_ABI_MINOR + 1);
raw_plugin!(raw_older_minor, 0, 0);

#[test]
fn the_host_refuses_an_abi_mismatch_before_init() {
    let host = Host::new();
    assert_eq!(
        host.load(raw_next_major, "raw"),
        Err(LoadError::AbiMismatch {
            plugin: (1, 0),
            host: (0, sys::BH_ABI_MINOR)
        })
    );
    assert_eq!(
        host.load(raw_newer_minor, "raw"),
        Err(LoadError::AbiMismatch {
            plugin: (0, sys::BH_ABI_MINOR + 1),
            host: (0, sys::BH_ABI_MINOR)
        })
    );
    assert_eq!(INITS.load(Ordering::SeqCst), 0, "init never ran");
    assert!(log_has(
        &host,
        &format!(
            "[host] error: refused raw: built for ABI 1.0, the host has 0.{}",
            sys::BH_ABI_MINOR
        )
    ));
    // A plugin built for an older minor runs on a newer host.
    assert!(host.load(raw_older_minor, "raw").is_ok());
    assert_eq!(INITS.load(Ordering::SeqCst), 1);
    // The descriptor's id must be the manifest's.
    assert_eq!(
        host.load(raw_older_minor, "other"),
        Err(LoadError::IdMismatch {
            expected: "other".into(),
            found: "raw".into()
        })
    );
}

struct Versioned;

impl Plugin for Versioned {
    fn init(_reg: &mut Registrar<Self>) -> bh::Result<Self> {
        Ok(Versioned)
    }
}
bh::plugin_entry!(fn versioned_old_host, Versioned, id = "versioned");
bh::plugin_entry!(fn versioned_new_major, Versioned, id = "versioned");

#[test]
fn the_sdk_refuses_an_abi_mismatch_too() {
    // Hosts that skip the check: the SDK's init refuses by itself.
    let old = Host::with_config(Config {
        abi_minor: 0,
        check_abi: false,
        ..Config::default()
    });
    assert_eq!(
        old.load(versioned_old_host, "versioned"),
        Err(LoadError::InitFailed(sys::BH_ERR_UNSUPPORTED))
    );
    assert!(log_has(
        &old,
        &format!(
            "versioned: built for plugin ABI 0.{}, but the host has 0.0",
            sys::BH_ABI_MINOR
        )
    ));

    let next = Host::with_config(Config {
        abi_major: 1,
        abi_minor: 0,
        check_abi: false,
        ..Config::default()
    });
    assert_eq!(
        next.load(versioned_new_major, "versioned"),
        Err(LoadError::InitFailed(sys::BH_ERR_UNSUPPORTED))
    );
    assert!(log_has(
        &next,
        &format!(
            "versioned: built for plugin ABI 0.{}, but the host has 1.0",
            sys::BH_ABI_MINOR
        )
    ));
}

// --- Table sizes from an older host ----------------------------------------------------------------------

struct Sizes;

impl Plugin for Sizes {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, ctx| {
            let id = ctx.player().expect("a player");
            let r = ctx.creature_mut(id).expect("live").set_health(1);
            log::info!("set_health: {r:?}");
        })?;
        reg.on_render_2d(0, |_me, r2d| {
            let rect = r2d.rect(0, 0, 1, 1, Rgba::WHITE);
            let text = r2d.text(0, 0, Rgba::WHITE, "still here");
            log::info!("rect: {rect:?}, text: {text:?}");
        })?;
        Ok(Sizes)
    }
}
bh::plugin_entry!(fn sizes_entry, Sizes, id = "sizes");

#[test]
fn a_function_an_older_host_lacks_is_unsupported() {
    let host = Host::with_config(Config {
        // Tables that stop before their last function, as an older host's would.
        render2d_size: core::mem::offset_of!(sys::bh_render2d_v0, rect) as u32,
        creature_size: core::mem::offset_of!(sys::bh_creature_v0, set_health) as u32,
        ..Config::default()
    });
    let player = host.spawn_creature(10, [0.0; 3]);
    host.set_player(player);
    host.load(sizes_entry, "sizes").unwrap();
    host.run_frame();
    assert!(log_has(&host, "[sizes] info: set_health: Err(Unsupported)"));
    assert!(log_has(&host, "[sizes] info: rect: Err(Unsupported), text: Ok(())"));
    assert_eq!(host.texts(), ["still here"]);
    assert_eq!(host.creature_health(player), Some(10));
}

// --- Creature handles: stale, never another creature -----------------------------------------------------

#[derive(Default)]
struct Watcher {
    kept: Option<CreatureId>,
}

impl Plugin for Watcher {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        assert!(reg.has_creatures());
        reg.on_game_ready(0, |me, ctx| me.kept = ctx.creatures().next())?;
        reg.on_frame(0, |me, ctx| {
            let kept = me.kept.unwrap();
            let all: Vec<u32> = ctx.creatures().map(|c| c.slot()).collect();
            match ctx.creature(kept) {
                Some(c) => log::info!(
                    "kept: health {} at {:?}; live slots {all:?}",
                    c.health()?,
                    c.position()?
                ),
                None => log::info!(
                    "kept: gone (slot {}, generation {}); live slots {all:?}",
                    kept.slot(),
                    kept.generation()
                ),
            }
            Ok::<(), bh::Error>(())
        })?;
        Ok(Watcher::default())
    }
}
bh::plugin_entry!(fn watcher_entry, Watcher, id = "watcher");

#[test]
fn a_stale_handle_is_gone_not_the_slots_next_creature() {
    let host = Host::new();
    let first = host.spawn_creature(30, [1.0, 2.0, 3.0]);
    host.spawn_creature(40, [0.0; 3]);
    host.load(watcher_entry, "watcher").unwrap();
    host.game_ready();
    host.frame();
    assert!(log_has(
        &host,
        "[watcher] info: kept: health 30 at Vec3 { x: 1.0, y: 2.0, z: 3.0 }; live slots [0, 1]"
    ));

    host.remove_creature(first);
    let reused = host.spawn_creature(99, [0.0; 3]);
    assert_eq!(reused & 0xfff, first & 0xfff);
    host.frame();
    assert!(log_has(
        &host,
        "[watcher] info: kept: gone (slot 0, generation 1); live slots [0, 1]"
    ));
    assert!(
        !log_has(&host, "health 99"),
        "the new creature in the slot is not the old one"
    );
}

#[test]
fn the_raw_abi_says_stale() {
    // The C-level contract under the SDK's Option: BH_ERR_STALE.
    let host = Host::new();
    let c = host.spawn_creature(5, [0.0; 3]);
    host.remove_creature(c);
    assert_eq!(host.creature_health(c), None);
    struct Raw;
    impl Plugin for Raw {
        fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
            reg.on_frame(0, |_me, ctx| {
                // SAFETY: the table and ctx are the host's, used during the callback.
                let code = unsafe {
                    let t = &*sys_creature_table();
                    let mut out = 0;
                    (t.health.unwrap())(ctx.as_raw(), 1 << sys::BH_HANDLE_SLOT_BITS, &mut out)
                };
                log::info!("raw health: {code}");
            })?;
            Ok(Raw)
        }
    }
    bh::plugin_entry!(fn raw_entry, Raw, id = "raw-stale");
    CREATURE_TABLE.with(|t| t.set(host.creature_table()));
    host.load(raw_entry, "raw-stale").unwrap();
    host.frame();
    assert!(log_has(
        &host,
        &format!("[raw-stale] info: raw health: {}", sys::BH_ERR_STALE)
    ));
}

thread_local! {
    /// The test host's bh.creature table, for the raw-ABI tests' plugins (callbacks run on the test's thread).
    static CREATURE_TABLE: std::cell::Cell<*const sys::bh_creature_v0> = const { std::cell::Cell::new(std::ptr::null()) };
}

fn sys_creature_table() -> *const sys::bh_creature_v0 {
    CREATURE_TABLE.with(|t| t.get())
}

// --- Writes are deferred to the safe point -----------------------------------------------------------------

struct Healer;

impl Plugin for Healer {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, ctx| {
            let id = ctx.player().unwrap();
            let before = ctx.creature(id).unwrap().health()?;
            ctx.creature_mut(id).unwrap().set_health(before + 10)?;
            let after = ctx.creature(id).unwrap().health()?;
            log::info!("in frame: {before} -> {after}");
            Ok::<(), bh::Error>(())
        })?;
        reg.on_render_2d(0, |_me, r2d| {
            let id = r2d.player().unwrap();
            let hp = r2d.creature(id).unwrap().health()?;
            r2d.text(0, 0, Rgba::WHITE, &format!("health {hp}"))
        })?;
        Ok(Healer)
    }
}
bh::plugin_entry!(fn healer_entry, Healer, id = "healer");

#[test]
fn writes_wait_for_the_safe_point() {
    let host = Host::new();
    let player = host.spawn_creature(50, [0.0; 3]);
    host.set_player(player);
    host.load(healer_entry, "healer").unwrap();
    host.run_frame();
    // Inside the frame the write was queued, not applied; after the safe point it is.
    assert!(log_has(&host, "[healer] info: in frame: 50 -> 50"));
    assert_eq!(host.creature_health(player), Some(60));
    assert_eq!(host.texts(), ["health 60"]);
    host.run_frame();
    assert!(log_has(&host, "[healer] info: in frame: 60 -> 60"));
    assert_eq!(host.creature_health(player), Some(70));
}

// --- No bh.creature: the game's v0 host --------------------------------------------------------------------

struct NoCreatures;

impl Plugin for NoCreatures {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        let has = reg.has_creatures();
        reg.on_frame(0, move |_me, ctx| {
            log::info!(
                "has {has}, player {:?}, {} creatures",
                ctx.player(),
                ctx.creatures().count()
            )
        })?;
        Ok(NoCreatures)
    }
}
bh::plugin_entry!(fn no_creatures_entry, NoCreatures, id = "no-creatures");

#[test]
fn without_bh_creature_there_are_no_creatures() {
    let host = Host::with_config(Config {
        creatures: false,
        ..Config::default()
    });
    host.spawn_creature(1, [0.0; 3]);
    host.load(no_creatures_entry, "no-creatures").unwrap();
    host.frame();
    assert!(log_has(
        &host,
        "[no-creatures] info: has false, player None, 0 creatures"
    ));
}

// --- The host refuses a ctx outside its callback -----------------------------------------------------------

struct Keeper {
    old: Option<*mut sys::bh_ctx>,
}

impl Plugin for Keeper {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |me, ctx| {
            if let Some(old) = me.old {
                // What the SDK's types prevent and a C plugin could do: keep a ctx. The host refuses it.
                let t = sys_creature_table();
                // SAFETY: the table is the host's; the ctx is stale on purpose.
                let p = unsafe { ((*t).player.unwrap())(old) };
                log::info!("player through a kept ctx: {p}");
            }
            me.old = Some(ctx.as_raw());
        })?;
        Ok(Keeper { old: None })
    }
}
bh::plugin_entry!(fn keeper_entry, Keeper, id = "keeper");

#[test]
fn a_kept_ctx_is_refused() {
    let host = Host::new();
    let p = host.spawn_creature(1, [0.0; 3]);
    host.set_player(p);
    CREATURE_TABLE.with(|t| t.set(host.creature_table()));
    host.load(keeper_entry, "keeper").unwrap();
    host.frame();
    host.frame();
    assert!(log_has(&host, "[keeper] info: player through a kept ctx: 0"));
    assert_eq!(
        host.violations(),
        ["keeper: a bh_ctx was used after its callback returned"]
    );
}

#[test]
fn plugin_ids_are_checked_when_the_plugin_compiles() {
    assert!(bh::__rt::valid_id("hello-c_2"));
    assert!(!bh::__rt::valid_id("Hello"));
    assert!(!bh::__rt::valid_id(""));
    assert!(!bh::__rt::valid_id("a b"));
}
