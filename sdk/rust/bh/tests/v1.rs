//! ABI 0.2 against the mock host: the level and creature events, the damage and input filters, and
//! configuration. As mock.rs, each test declares its plugins with `plugin_entry!`.

use std::cell::RefCell;

use bh::prelude::*;
use bh::{Buttons, ConfigValue, sys};
use bh_mock::Host;

fn log_has(host: &Host, needle: &str) -> bool {
    host.log_text().contains(needle)
}

// --- Filters: in order, each seeing the one before, all running after a cancel -------------------------

struct Halver;
impl Plugin for Halver {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_damage(0, |_me, _ctx, d| {
            log::info!("halver sees {} cancelled={}", d.amount(), d.is_cancelled());
            d.set_amount(d.amount() / 2);
        })?;
        Ok(Halver)
    }
}
bh::plugin_entry!(fn halver_entry, Halver, id = "halver");

struct Shield;
impl Plugin for Shield {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        // order -10: runs before halver, though it loads later.
        reg.on_damage(-10, |_me, ctx, d| {
            log::info!("shield sees {}", d.amount());
            if d.victim() == ctx.player() && d.amount() >= 100 {
                d.set_cancelled(true);
            }
            d.set_damage_type(d.damage_type() | sys::BH_DMG_GOLD);
        })?;
        Ok(Shield)
    }
}
bh::plugin_entry!(fn shield_entry, Shield, id = "shield");

#[test]
fn damage_filters_compose_in_order() {
    let host = Host::new();
    let player = host.spawn_creature(100, [0.0; 3]);
    host.set_player(player);
    host.load(halver_entry, "halver").unwrap();
    host.load(shield_entry, "shield").unwrap();

    let d = host.damage(player, 0, 40, 1);
    assert_eq!((d.amount, d.type_, d.cancel), (20, 1 | sys::BH_DMG_GOLD, 0));
    assert_eq!(host.creature_health(player), Some(80));
    let text = host.log_text();
    assert!(text.find("shield sees 40").unwrap() < text.find("halver sees 40").unwrap(), "{text}");

    // A cancel is seen by everyone after, and the game skips the hit.
    let d = host.damage(player, 0, 100, 1);
    assert_eq!((d.amount, d.cancel), (50, 1));
    assert!(log_has(&host, "halver sees 100 cancelled=true"));
    assert_eq!(host.creature_health(player), Some(80));
}

// --- Level and creature events, handles ---------------------------------------------------------------

#[derive(Default)]
struct Tracker {
    seen: Vec<CreatureId>,
}
impl Plugin for Tracker {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_level_start(0, |_me, ctx| log::info!("start {}", ctx.level_name().unwrap_or_default()))?;
        reg.on_level_exit(0, |me, ctx| {
            let live = me.seen.iter().filter(|id| ctx.creature(**id).is_some()).count();
            log::info!("exit with {live} live");
        })?;
        reg.on_creature_spawned(0, |me, ctx, id| {
            let c = ctx.creature(id).expect("a spawned creature is live");
            log::info!("spawned {} max {}", c.name()?, c.max_health()?);
            me.seen.push(id);
            Ok::<(), bh::Error>(())
        })?;
        reg.on_creature_removed(0, |_me, ctx, id| {
            let c = ctx.creature(id).expect("readable during creature_removed");
            log::info!("removed {} at health {}", c.name()?, c.health()?);
            Ok::<(), bh::Error>(())
        })?;
        reg.on_frame(0, |me, ctx| {
            let live: Vec<bool> = me.seen.iter().map(|id| ctx.creature(*id).is_some()).collect();
            log::info!("frame {}: {live:?}", ctx.frame_count());
        })?;
        reg.on_damage_applied(0, |_me, _ctx, hit| {
            log::info!(
                "hit {} {} -> {} killed={}",
                hit.amount,
                hit.health_before,
                hit.health_after,
                hit.killed
            );
        })?;
        Ok(Tracker::default())
    }
}
bh::plugin_entry!(fn tracker_entry, Tracker, id = "tracker");

#[test]
fn creature_events_and_handles() {
    let host = Host::new();
    host.load(tracker_entry, "tracker").unwrap();
    host.set_level(Some("piraka_bluff"));
    host.level_start();
    let a = host.spawn_named("crab_r", 30, 30, [0.0; 3]);
    let b = host.spawn_named("crab_b", 40, 50, [0.0; 3]);
    host.frame();
    host.damage(a, b, 30, 0);
    host.remove_creature(a);
    host.frame();
    let c = host.spawn_named("crab_r", 30, 30, [0.0; 3]);
    assert_eq!(c & 0xfff, a & 0xfff, "the slot is reused");
    host.frame();
    host.level_exit();
    host.frame();
    for want in [
        "start piraka_bluff",
        "spawned crab_r max 30",
        "spawned crab_b max 50",
        "frame 1: [true, true]",
        "hit 30 30 -> 0 killed=true",
        "removed crab_r at health 0",
        "frame 2: [false, true]",
        "frame 3: [false, true, true]",
        "exit with 2 live",
        "frame 4: [false, false, false]",
    ] {
        assert!(log_has(&host, want), "missing {want:?} in\n{}", host.log_text());
    }
}

// --- The input filter ---------------------------------------------------------------------------------

struct AutoJump;
impl Plugin for AutoJump {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_input(0, |_me, _ctx, input| {
            assert_eq!(input.len(), 2);
            let mut pad = input.pad(0).expect("pad 0");
            if pad.buttons().contains(Buttons::SQUARE) {
                pad.set_buttons(pad.buttons() | Buttons::CROSS);
            }
            let (x, _) = pad.left_stick();
            pad.set_left_stick(x, 0); // full forward
            assert!(input.pad(2).is_none());
        })?;
        Ok(AutoJump)
    }
}
bh::plugin_entry!(fn autojump_entry, AutoJump, id = "autojump");

#[test]
fn the_input_filter_changes_the_pads() {
    let host = Host::new();
    host.load(autojump_entry, "autojump").unwrap();
    let pad = |buttons| sys::bh_pad {
        valid: 1,
        buttons,
        pressed: buttons,
        released: 0,
        lx: 0x80,
        ly: 0x80,
        rx: 0x80,
        ry: 0x80,
    };
    let out = host.input([pad(sys::BH_PAD_SQUARE), pad(0)]);
    assert_eq!(out.pads[0].buttons, sys::BH_PAD_SQUARE | sys::BH_PAD_CROSS);
    assert_eq!((out.pads[0].lx, out.pads[0].ly), (0x80, 0));
    assert_eq!(out.pads[1].buttons, 0);
    assert_eq!(out.pads[1].ly, 0x80, "pad 1 untouched");
}

// --- Configuration ------------------------------------------------------------------------------------

thread_local! {
    static CONFIG: RefCell<Vec<String>> = const { RefCell::new(Vec::new()) };
}

struct Configured;
impl Plugin for Configured {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        let c = reg.config();
        CONFIG.with(|v| {
            v.borrow_mut().push(format!(
                "{:?} {:?} {:?} {:?} {:?} {:?} {:?}",
                c.str("name"),
                c.int("count"),
                c.float("count"),
                c.float("scale"),
                c.bool("on"),
                c.int("name"),
                c.get("missing")
            ))
        });
        assert_eq!(c.get("scale"), Some(ConfigValue::Float(1.5)));
        Ok(Configured)
    }
}
bh::plugin_entry!(fn configured_entry, Configured, id = "configured");

#[test]
fn config_values_by_type() {
    let host = Host::new();
    host.set_config("configured", "name", sys::BH_CFG_STRING, "Lewa");
    host.set_config("configured", "count", sys::BH_CFG_INTEGER, "-3");
    host.set_config("configured", "scale", sys::BH_CFG_FLOAT, "1.5");
    host.set_config("configured", "on", sys::BH_CFG_BOOLEAN, "true");
    host.set_config("someone-else", "missing", sys::BH_CFG_STRING, "not ours");
    host.load(configured_entry, "configured").unwrap();
    CONFIG.with(|v| {
        assert_eq!(
            v.borrow().as_slice(),
            [r#"Some("Lewa") Some(-3) Some(-3.0) Some(1.5) Some(true) None None"#]
        )
    });
}
