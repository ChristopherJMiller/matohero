//! ABI 0.3 against the mock host: GUI actions and queries (bh.gui), the level's named creatures,
//! shootables and puzzles (bh.level), and the shootable damage filter. As mock.rs, each test declares its
//! plugins with `plugin_entry!`.

use std::cell::Cell;

use bh::prelude::*;
use bh::{Error, PuzzleState, ShootableState, sys};
use bh_mock::{Config, GuiAnswer, GuiArg, Host, PluginState};

fn log_has(host: &Host, needle: &str) -> bool {
    host.log_text().contains(needle)
}

fn assert_logged(host: &Host, wants: &[&str]) {
    for want in wants {
        assert!(log_has(host, want), "missing {want:?} in\n{}", host.log_text());
    }
}

// --- GUI actions: registration, names and parameters -------------------------------------------------

struct GuiA;
impl Plugin for GuiA {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        assert!(reg.has_gui());
        reg.on_gui_action("Give_Widgets", |_me, ctx, a| {
            log::info!(
                "action {} from {:?}: {:?} at frame {}",
                a.name(),
                a.caller(),
                a.param(),
                ctx.frame_count()
            );
        })?;
        reg.on_gui_action("shared", |_me, _ctx, _a| log::info!("gui-a has shared"))?;
        // The host checks the names.
        assert_eq!(reg.on_gui_action("give widgets", |_, _, _| ()), Err(Error::BadArg));
        assert_eq!(reg.on_gui_action("", |_, _, _| ()), Err(Error::BadArg));
        assert_eq!(reg.on_gui_action("caf\u{e9}", |_, _, _| ()), Err(Error::BadArg));
        assert_eq!(
            reg.on_gui_action("GIVE_WIDGETS", |_, _, _| ()),
            Err(Error::BadArg),
            "this plugin's already, whatever the case"
        );
        // Actions and queries are separate lists.
        reg.on_gui_query("give_widgets", |_me, _ctx, q| q.set_text("a query too"))?;
        Ok(GuiA)
    }
}
bh::plugin_entry!(fn gui_a_entry, GuiA, id = "gui-a");
// Each entry keeps one instance of its plugin, and tests run in parallel: a plugin loaded by two tests
// has an entry for each.
bh::plugin_entry!(fn gui_a2_entry, GuiA, id = "gui-a");

#[test]
fn gui_actions_get_their_caller_and_parameter() {
    let host = Host::new();
    let a = host.load(gui_a_entry, "gui-a").unwrap();
    assert_eq!(host.gui_registrations(a), 3);
    host.frame();
    let calls = [
        ("give_widgets", "", GuiArg::None),
        ("GIVE_widgets", "Main", GuiArg::Int(-7)),
        ("give_widgets", "Shop", GuiArg::Text("buy".into())),
        ("give_widgets", "Shop", GuiArg::Window("Inventory".into())),
        ("give_widgets", "Shop", GuiArg::Icon("Mask_Gold".into())),
        ("give_widgets", "Shop", GuiArg::Unknown(77)),
    ];
    for (name, caller, param) in calls {
        assert!(host.call_gui_action(name, caller, param));
    }
    assert!(
        !host.call_gui_action("take_widgets", "Main", GuiArg::None),
        "no such action"
    );
    assert_logged(
        &host,
        &[
            r#"[gui-a] info: action give_widgets from "": None at frame 1"#,
            r#"action give_widgets from "Main": Int(-7) at frame 1"#,
            r#"action give_widgets from "Shop": Text("buy")"#,
            r#"action give_widgets from "Shop": Window("Inventory")"#,
            r#"action give_widgets from "Shop": Icon("Mask_Gold")"#,
        ],
    );
    let unknown = host
        .log_text()
        .lines()
        .filter(|l| l.contains(r#"from "Shop": None"#))
        .count();
    assert_eq!(unknown, 1, "an unknown kind is None");
    assert_eq!(
        host.gui_query("give_widgets", "", sys::BH_GUIQ_TEXT, 0),
        Some(GuiAnswer::Text("a query too".into()))
    );
    assert!(host.violations().is_empty());
}

// --- GUI queries: each kind of answer ------------------------------------------------------------------

struct Answers;
impl Plugin for Answers {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_gui_query("by_kind", |_me, _ctx, q| {
            log::info!(
                "query {} from {} kind {:?} param {}",
                q.name(),
                q.caller(),
                q.kind(),
                q.param()
            );
            assert!(!q.answered());
            match q.kind() {
                GuiQueryKind::Text if q.param() == 1 => q.set_text(&"\u{20ac}".repeat(100)), // 3 bytes each
                GuiQueryKind::Text => q.set_text("Lewa"),
                GuiQueryKind::State => q.set_state(q.param() != 0),
                GuiQueryKind::Other(_) => q.set_float(1.0), // the host can't use it
                _ => q.set_float(12.5 + q.param() as f32),
            }
            assert!(q.answered());
        })?;
        reg.on_gui_query("raw_int", |_me, _ctx, q| q.set_int(q.param() * 3))?;
        reg.on_gui_query("silent", |_me, _ctx, q| log::info!("silent answered {}", q.answered()))?;
        Ok(Answers)
    }
}
bh::plugin_entry!(fn answers_entry, Answers, id = "answers");
bh::plugin_entry!(fn answers_small_entry, Answers, id = "answers");
bh::plugin_entry!(fn answers_tiny_entry, Answers, id = "answers");

#[test]
fn gui_queries_answer_text_numbers_and_states() {
    let host = Host::new();
    host.load(answers_entry, "answers").unwrap();
    let q = |ty, param| host.gui_query("BY_KIND", "Hud", ty, param);
    assert_eq!(q(sys::BH_GUIQ_TEXT, 0), Some(GuiAnswer::Text("Lewa".into())));
    // 256 bytes of buffer hold 85 three-byte characters: the text is cut before the 86th, not inside it.
    assert_eq!(q(sys::BH_GUIQ_TEXT, 1), Some(GuiAnswer::Text("\u{20ac}".repeat(85))));
    for (ty, kind) in [
        (sys::BH_GUIQ_POSX, "PosX"),
        (sys::BH_GUIQ_POSY, "PosY"),
        (sys::BH_GUIQ_WIDTH, "Width"),
        (sys::BH_GUIQ_HEIGHT, "Height"),
        (sys::BH_GUIQ_Z, "Z"),
        (sys::BH_GUIQ_ALPHA, "Alpha"),
        (sys::BH_GUIQ_ANGLE, "Angle"),
    ] {
        assert_eq!(q(ty, 2), Some(GuiAnswer::Float(14.5)));
        assert!(log_has(&host, &format!("query by_kind from Hud kind {kind} param 2")));
    }
    assert_eq!(q(sys::BH_GUIQ_STATE, 1), Some(GuiAnswer::Int(1)));
    assert_eq!(q(sys::BH_GUIQ_STATE, 0), Some(GuiAnswer::Int(0)));
    assert_eq!(q(sys::BH_GUIQ_OTHER, 0), None);
    assert_eq!(q(1, 0), None, "a type the host doesn't know");
    assert_logged(
        &host,
        &[
            "query by_kind from Hud kind State param 1",
            "query by_kind from Hud kind Other(4294967295) param 0",
            "query by_kind from Hud kind Other(1) param 0",
        ],
    );
    assert_eq!(
        host.gui_query("raw_int", "", sys::BH_GUIQ_STATE, 5),
        Some(GuiAnswer::Int(15))
    );
    assert_eq!(host.gui_query("silent", "", sys::BH_GUIQ_TEXT, 0), None);
    assert!(log_has(&host, "silent answered false"));
    assert!(host.violations().is_empty());

    // A host with no text buffer gets an empty answer, and nothing is written.
    let small = Host::with_config(Config {
        gui_text_cap: 0,
        ..Config::default()
    });
    small.load(answers_small_entry, "answers").unwrap();
    assert_eq!(
        small.gui_query("by_kind", "", sys::BH_GUIQ_TEXT, 0),
        Some(GuiAnswer::Text(String::new()))
    );
    let tiny = Host::with_config(Config {
        gui_text_cap: 4,
        ..Config::default()
    });
    tiny.load(answers_tiny_entry, "answers").unwrap();
    assert_eq!(
        tiny.gui_query("by_kind", "", sys::BH_GUIQ_TEXT, 1),
        Some(GuiAnswer::Text("\u{20ac}".into()))
    );
    assert!(small.violations().is_empty() && tiny.violations().is_empty());
}

// --- Two plugins, one name -----------------------------------------------------------------------------

struct GuiB;
impl Plugin for GuiB {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_gui_action("SHARED", |_me, _ctx, a| log::info!("gui-b has {}", a.name()))?;
        Ok(GuiB)
    }
}
bh::plugin_entry!(fn gui_b_entry, GuiB, id = "gui-b");
bh::plugin_entry!(fn gui_b2_entry, GuiB, id = "gui-b");

#[test]
fn the_later_plugin_has_a_name_both_register() {
    let host = Host::new();
    host.load(gui_a2_entry, "gui-a").unwrap();
    host.load(gui_b_entry, "gui-b").unwrap();
    assert!(host.call_gui_action("shared", "", GuiArg::None));
    assert!(log_has(&host, "[gui-b] info: gui-b has shared"));
    assert!(!log_has(&host, "gui-a has shared"));
    assert!(log_has(&host, "gui action shared: gui-b has it, not gui-a"));
    // gui-a's other action is still its own.
    assert!(host.call_gui_action("give_widgets", "", GuiArg::None));
}

// --- Registration only during init, and the host's limit -----------------------------------------------

thread_local! {
    static RAW_HOST: Cell<*mut sys::bh_host> = const { Cell::new(std::ptr::null_mut()) };
    static RAW_GUI: Cell<*const sys::bh_gui_v0> = const { Cell::new(std::ptr::null()) };
    static RAW_CODES: Cell<(i32, i32)> = const { Cell::new((1, 1)) };
}

unsafe extern "C" fn raw_action(
    _ctx: *mut sys::bh_ctx,
    _payload: *const core::ffi::c_void,
    _user: *mut core::ffi::c_void,
) -> i32 {
    0
}

fn raw_register(host: *mut sys::bh_host, name: &str) -> i32 {
    let gui = RAW_GUI.get();
    let s = sys::bh_str {
        ptr: name.as_ptr().cast(),
        len: name.len() as u32,
    };
    // SAFETY: the table is the mock's and lives as long as it; the name is read during the call.
    unsafe { ((*gui).register_action.unwrap())(host, s, Some(raw_action), std::ptr::null_mut()) }
}

/// A C-style plugin that keeps its host pointer, which the SDK's types don't allow.
unsafe extern "C" fn keeper_init(host: *mut sys::bh_host, _core: *const sys::bh_core) -> i32 {
    RAW_HOST.set(host);
    let first = raw_register(host, "kept");
    RAW_CODES.set((first, RAW_CODES.get().1));
    0
}

/// A second one that registers with the first's host during its own init.
unsafe extern "C" fn borrower_init(_host: *mut sys::bh_host, _core: *const sys::bh_core) -> i32 {
    let code = raw_register(RAW_HOST.get(), "borrowed");
    RAW_CODES.set((RAW_CODES.get().0, code));
    0
}

macro_rules! raw_plugin {
    ($name:ident, $id:literal, $init:ident) => {
        extern "C" fn $name() -> *const sys::bh_plugin_desc {
            struct D(sys::bh_plugin_desc);
            // SAFETY: immutable; points at 'static data only.
            unsafe impl Sync for D {}
            static DESC: D = D(sys::bh_plugin_desc {
                size: core::mem::size_of::<sys::bh_plugin_desc>() as u32,
                abi_major: sys::BH_ABI_MAJOR,
                abi_minor: sys::BH_ABI_MINOR,
                id: concat!($id, "\0").as_ptr().cast(),
                version: c"0.0.0".as_ptr(),
                init: Some($init),
                shutdown: None,
            });
            &DESC.0
        }
    };
}
raw_plugin!(keeper_entry, "keeper", keeper_init);
raw_plugin!(borrower_entry, "borrower", borrower_init);

#[test]
fn gui_registration_only_during_the_plugins_own_init() {
    let host = Host::new();
    RAW_GUI.set(host.gui_table());
    let keeper = host.load(keeper_entry, "keeper").unwrap();
    host.load(borrower_entry, "borrower").unwrap();
    assert_eq!(
        RAW_CODES.get(),
        (0, sys::BH_ERR_CONTEXT),
        "during init: its own host only"
    );
    assert_eq!(raw_register(RAW_HOST.get(), "later"), sys::BH_ERR_CONTEXT, "after init");
    assert_eq!(host.gui_registrations(keeper), 1);
    assert!(host.call_gui_action("kept", "", GuiArg::None));
    assert!(!host.call_gui_action("later", "", GuiArg::None));
}

struct Many;
impl Plugin for Many {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        for i in 0..64 {
            reg.on_gui_action(&format!("action_{i}"), |_, _, _| ())?;
        }
        assert_eq!(reg.on_gui_action("action_64", |_, _, _| ()), Err(Error::Unsupported));
        reg.on_gui_query("a_query", |_, _, q| q.set_state(true))?;
        Ok(Many)
    }
}
bh::plugin_entry!(fn many_entry, Many, id = "many");

#[test]
fn gui_names_past_the_hosts_limit_are_unsupported() {
    let host = Host::new();
    let id = host.load(many_entry, "many").unwrap();
    assert_eq!(host.gui_registrations(id), 65);
    assert!(host.call_gui_action("action_63", "", GuiArg::None));
    assert!(!host.call_gui_action("action_64", "", GuiArg::None));
}

// --- A failing GUI callback disables its plugin; the game goes on --------------------------------------

struct GuiPanic;
impl Plugin for GuiPanic {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        // The closure never returns, so say what it would return.
        reg.on_gui_action::<()>("boom", |_me, _ctx, a| panic!("{} pressed", a.name()))?;
        reg.on_gui_action("fine", |_me, _ctx, _a| log::info!("fine ran"))?;
        reg.on_gui_action("shared", |_me, _ctx, _a| log::info!("gui-panic has shared"))?;
        reg.on_gui_query("text", |_me, _ctx, q| q.set_text("from gui-panic"))?;
        reg.on_gui_query("err", |_me, _ctx, _q| Err::<(), _>(Error::BadArg))?;
        reg.on_frame(0, |_me, ctx| log::info!("gui-panic frame {}", ctx.frame_count()))?;
        Ok(GuiPanic)
    }
}
bh::plugin_entry!(fn gui_panic_entry, GuiPanic, id = "gui-panic");

struct Bystander;
impl Plugin for Bystander {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, ctx| log::info!("bystander frame {}", ctx.frame_count()))?;
        Ok(Bystander)
    }
}
bh::plugin_entry!(fn bystander_entry, Bystander, id = "bystander");

#[test]
fn a_panicking_gui_action_disables_its_plugin() {
    let host = Host::new();
    host.load(gui_b2_entry, "gui-b").unwrap();
    let bad = host.load(gui_panic_entry, "gui-panic").unwrap();
    let good = host.load(bystander_entry, "bystander").unwrap();
    host.frame();
    assert!(host.call_gui_action("fine", "", GuiArg::None));
    assert!(host.call_gui_action("shared", "", GuiArg::None));
    assert!(log_has(&host, "gui-panic has shared"));
    // An Err is a warning; the plugin stays.
    assert_eq!(host.gui_query("err", "", sys::BH_GUIQ_TEXT, 0), None);
    assert!(log_has(
        &host,
        "[gui-panic] warn: gui query err callback: invalid argument"
    ));
    assert!(host.is_enabled(bad));

    assert!(host.call_gui_action("boom", "Main", GuiArg::None));
    assert_eq!(
        host.state(bad),
        PluginState::Disabled("its gui action boom callback returned -1".into())
    );
    let log = host.log_text();
    let line = log
        .lines()
        .find(|l| l.starts_with("[gui-panic] error: panic in gui action boom:"))
        .expect(&log);
    assert!(line.contains("boom pressed (at rust/bh/tests/v2.rs:"), "{line}");

    // Its actions and queries now do nothing, and its name isn't handed back to gui-b.
    assert!(!host.call_gui_action("fine", "", GuiArg::None));
    assert!(!host.call_gui_action("shared", "", GuiArg::None));
    assert!(!log_has(&host, "gui-b has"));
    assert_eq!(host.gui_query("text", "", sys::BH_GUIQ_TEXT, 0), None);
    host.frame();
    assert_logged(&host, &["gui-panic frame 1", "bystander frame 1", "bystander frame 2"]);
    assert!(!log_has(&host, "gui-panic frame 2"));
    assert!(host.is_enabled(good));
    assert_eq!(host.log_text().matches("fine ran").count(), 1);
    assert!(host.violations().is_empty());
}

// --- The shootable damage filter -----------------------------------------------------------------------

struct CrateLogger;
impl Plugin for CrateLogger {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_shootable_damage(0, |_me, ctx, d| {
            let id = d.shootable().expect("a shootable");
            log::info!(
                "logger sees {} {} type {:#x} cancelled={} by {:?}",
                ctx.shootable(id).map(|s| s.name()).transpose()?.unwrap_or_default(),
                d.amount(),
                d.damage_type(),
                d.is_cancelled(),
                d.aggressor().map(|a| a.slot())
            );
            Ok::<(), Error>(())
        })?;
        Ok(CrateLogger)
    }
}
bh::plugin_entry!(fn crate_logger_entry, CrateLogger, id = "crate-logger");

struct CrateGuard;
impl Plugin for CrateGuard {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        // order -5: runs before crate-logger, though it loads later.
        reg.on_shootable_damage(-5, |_me, ctx, d| {
            let precious = ctx.find_shootable("precious");
            if d.shootable() == precious {
                d.set_cancelled(true);
            } else {
                d.set_amount(d.amount() * 2);
                d.set_damage_type(d.damage_type() | sys::BH_DMG_GOLD);
            }
        })?;
        Ok(CrateGuard)
    }
}
bh::plugin_entry!(fn crate_guard_entry, CrateGuard, id = "crate-guard");

#[test]
fn shootable_damage_filters_compose_in_order() {
    let host = Host::new();
    let player = host.spawn_creature(100, [0.0; 3]);
    let crate_ = host.add_shootable("crate", [0.0; 3], 5);
    let precious = host.add_shootable("precious", [0.0; 3], 1);
    host.load(crate_logger_entry, "crate-logger").unwrap();
    host.load(crate_guard_entry, "crate-guard").unwrap();

    let d = host.shootable_damage(crate_, player, 2, 1);
    assert_eq!((d.amount, d.type_, d.cancel), (4, 1 | sys::BH_DMG_GOLD, 0));
    assert_eq!(host.shootable_hits(crate_), Some(1));
    assert!(log_has(
        &host,
        "logger sees crate 4 type 0x81 cancelled=false by Some(0)"
    ));

    let d = host.shootable_damage(precious, 0, 1, 0);
    assert_eq!((d.amount, d.cancel), (1, 1));
    assert_eq!(host.shootable_hits(precious), Some(1), "a cancelled hit is ignored");
    assert!(log_has(&host, "logger sees precious 1 type 0x0 cancelled=true by None"));
}

// --- Shootable handles ---------------------------------------------------------------------------------

#[derive(Default)]
struct LevelReader {
    kept: Option<ShootableId>,
}
impl Plugin for LevelReader {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        assert!(reg.has_level());
        reg.on_level_start(0, |me, ctx| {
            assert!(ctx.has_level());
            me.kept = ctx.find_shootable("CRATE_1");
            log::info!("kept slot {:?}", me.kept.map(|k| k.slot()));
            for id in ctx.shootables() {
                let s = ctx.shootable(id).expect("listed, so there");
                assert_eq!(s.id(), id);
                let p = s.position()?;
                log::info!(
                    "shootable {:?} at ({}, {}, {}): {:?}",
                    s.name()?,
                    p.x,
                    p.y,
                    p.z,
                    s.state()?
                );
            }
            Ok::<(), Error>(())
        })?;
        reg.on_frame(0, |me, ctx| {
            let state = me.kept.and_then(|k| ctx.shootable(k)).map(|s| s.state());
            log::info!("frame {}: kept {state:?}", ctx.frame_count());
        })?;
        Ok(LevelReader::default())
    }
}
bh::plugin_entry!(fn level_reader_entry, LevelReader, id = "level-reader");

#[test]
fn shootable_handles_are_found_listed_and_go_stale_at_level_exit() {
    let host = Host::new();
    host.load(level_reader_entry, "level-reader").unwrap();
    host.set_level(Some("piraka_bluff"));
    let crate_1 = host.add_shootable("crate_1", [1.0, 2.0, 3.0], 3);
    host.add_shootable("", [0.0; 3], 1);
    let long = "switch_".repeat(20); // longer than the SDK's first buffer
    let switch = host.add_shootable(&long, [-4.0, 0.5, 9.0], 1);
    assert!(host.set_shootable(switch, 0, false, true, 7));
    host.level_start();
    host.frame();
    host.shootable_damage(crate_1, 0, 1, 0);
    host.frame();
    host.level_exit();
    let again = host.add_shootable("crate_1", [1.0, 2.0, 3.0], 3);
    assert_eq!(again & 0xfff, crate_1 & 0xfff, "the slot is reused");
    assert_ne!(again, crate_1);
    host.frame();
    host.level_start();
    host.frame();
    let state = |hits, active, triggered, room| ShootableState {
        hits,
        active,
        triggered,
        room,
    };
    assert_logged(
        &host,
        &[
            "kept slot Some(0)",
            &format!("shootable \"crate_1\" at (1, 2, 3): {:?}", state(3, true, false, -1)),
            &format!("shootable \"\" at (0, 0, 0): {:?}", state(1, true, false, -1)),
            &format!("shootable {long:?} at (-4, 0.5, 9): {:?}", state(0, false, true, 7)),
            &format!("frame 1: kept Some(Ok({:?}))", state(3, true, false, -1)),
            &format!("frame 2: kept Some(Ok({:?}))", state(2, true, false, -1)),
            "frame 3: kept None",
            &format!("frame 4: kept Some(Ok({:?}))", state(3, true, false, -1)),
        ],
    );
    assert_eq!(host.shootable_hits(crate_1), None, "stale for the host too");
}

// --- Named creatures and puzzles -----------------------------------------------------------------------

struct Finder;
impl Plugin for Finder {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, ctx| {
            let vezok = ctx.find_creature("Vezok");
            let name = vezok.and_then(|v| ctx.creature(v)).map(|c| c.name()).transpose()?;
            log::info!(
                "frame {}: vezok {:?} ({name:?}), nobody {:?}",
                ctx.frame_count(),
                vezok.map(|v| v.slot()),
                ctx.find_creature("nobody")
            );
            log::info!("door {:?}, nope {:?}", ctx.puzzle("door_1"), ctx.puzzle("nope"));
            Ok::<(), Error>(())
        })?;
        Ok(Finder)
    }
}
bh::plugin_entry!(fn finder_entry, Finder, id = "finder");

#[test]
fn named_creatures_and_puzzles() {
    let host = Host::new();
    host.load(finder_entry, "finder").unwrap();
    host.spawn_named("crab_r", 10, 10, [0.0; 3]);
    let v = host.spawn_named("vezok", 100, 100, [0.0; 3]);
    assert!(host.name_creature(v, "VEZOK"));
    host.set_puzzle("Door_1", 2, 5, false);
    host.frame();
    host.set_puzzle("door_1", 5, 5, true);
    host.frame();
    host.level_exit();
    host.frame();
    let door = |progress, complete| PuzzleState {
        progress,
        segments: 5,
        complete,
        room: -1,
    };
    assert_logged(
        &host,
        &[
            r#"frame 1: vezok Some(1) (Some("vezok")), nobody None"#,
            &format!("door {:?}, nope None", Some(door(2, false))),
            &format!("door {:?}, nope None", Some(door(5, true))),
            "frame 3: vezok None (None), nobody None",
            "door None, nope None",
        ],
    );
}

// --- A host without bh.level or bh.gui, or with a short bh.level ---------------------------------------

struct Without;
impl Plugin for Without {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        let gui = reg.on_gui_action("anything", |_, _, _| ());
        let query = reg.on_gui_query("anything", |_, _, _| ());
        log::info!(
            "has_gui {}, has_level {}, action {gui:?}, query {query:?}",
            reg.has_gui(),
            reg.has_level()
        );
        reg.on_frame(0, |_me, ctx| {
            log::info!(
                "has_level {}: {:?} {:?} {} {:?}",
                ctx.has_level(),
                ctx.find_creature("vezok"),
                ctx.find_shootable("crate"),
                ctx.shootables().count(),
                ctx.puzzle("door")
            );
        })?;
        Ok(Without)
    }
}
bh::plugin_entry!(fn without_entry, Without, id = "without");

#[test]
fn without_bh_level_and_bh_gui() {
    let host = Host::with_config(Config {
        level: false,
        gui: false,
        ..Config::default()
    });
    let v = host.spawn_creature(1, [0.0; 3]);
    host.name_creature(v, "vezok");
    host.add_shootable("crate", [0.0; 3], 1);
    host.set_puzzle("door", 0, 1, false);
    host.load(without_entry, "without").unwrap();
    host.frame();
    assert_logged(
        &host,
        &[
            "has_gui false, has_level false, action Err(Unsupported), query Err(Unsupported)",
            "has_level false: None None 0 None",
        ],
    );
}

struct Short;
impl Plugin for Short {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, ctx| {
            let id = ctx.find_shootable("crate").expect("find_shootable is there");
            let s = ctx.shootable(id).expect("shootable_position is there");
            log::info!(
                "position {:?}, state {:?}, puzzle {:?}",
                s.position(),
                s.state(),
                ctx.puzzle("door")
            );
        })?;
        Ok(Short)
    }
}
bh::plugin_entry!(fn short_entry, Short, id = "short");

#[test]
fn a_function_a_short_bh_level_lacks_is_unsupported() {
    let host = Host::with_config(Config {
        level_size: core::mem::offset_of!(sys::bh_level_v0, shootable_state) as u32,
        ..Config::default()
    });
    host.add_shootable("crate", [1.0, 0.0, 0.0], 1);
    host.set_puzzle("door", 0, 1, false);
    host.load(short_entry, "short").unwrap();
    host.frame();
    assert!(log_has(
        &host,
        "position Ok(Vec3 { x: 1.0, y: 0.0, z: 0.0 }), state Err(Unsupported), puzzle None"
    ));
}

// --- The raw ABI: a state struct only as long as the caller knows it ------------------------------------

thread_local! {
    static RAW_LEVEL: Cell<*const sys::bh_level_v0> = const { Cell::new(std::ptr::null()) };
}

struct RawState;
impl Plugin for RawState {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |_me, ctx| {
            let t = RAW_LEVEL.get();
            let id = ctx.shootables().next().expect("one shootable");
            // A caller that knows only size and hits: the host must not write past them.
            let mut out = sys::bh_shootable_state {
                size: core::mem::offset_of!(sys::bh_shootable_state, active) as u32,
                hits: 0,
                active: 99,
                triggered: 99,
                room: 99,
            };
            // SAFETY: the mock's table; out is valid and its size says what the host may fill in.
            let code = unsafe { ((*t).shootable_state.unwrap())(ctx.as_raw(), id.raw(), &mut out) };
            log::info!(
                "code {code}: {} {} {} {}",
                out.hits,
                out.active,
                out.triggered,
                out.room
            );
            out.size = 0;
            // SAFETY: as above.
            let code = unsafe { ((*t).shootable_state.unwrap())(ctx.as_raw(), id.raw(), &mut out) };
            log::info!("size 0: code {code}");
        })?;
        Ok(RawState)
    }
}
bh::plugin_entry!(fn raw_state_entry, RawState, id = "raw-state");

#[test]
fn the_host_fills_in_only_what_the_caller_knows() {
    let host = Host::new();
    RAW_LEVEL.set(host.level_table());
    host.add_shootable("crate", [0.0; 3], 4);
    host.load(raw_state_entry, "raw-state").unwrap();
    host.frame();
    assert_logged(
        &host,
        &["code 0: 4 99 99 99", &format!("size 0: code {}", sys::BH_ERR_BAD_ARG)],
    );
}
