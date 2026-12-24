//! event-logger as a real cdylib in the mock host: each ABI 0.2 event becomes a log line.
#![cfg(unix)]

use bh_mock::Host;

#[test]
fn every_event_is_logged() {
    let host = Host::new();
    host.load_library(&bh_mock::built_library("event_logger"), "event-logger")
        .unwrap_or_else(|e| panic!("{e}\n{}", host.log_text()));
    host.set_level(Some("piraka_bluff"));
    let player = host.spawn_named("player", 100, 100, [0.0; 3]);
    host.set_player(player);
    host.level_start();
    host.frame();
    let crab = host.spawn_named("crab_r", 30, 30, [10.0, 2.0, -5.0]);
    host.frame();
    host.damage(player, crab, 20, 1);
    host.damage(crab, player, 40, 2);
    host.remove_creature(crab);
    host.frame();
    host.render_2d();
    host.level_exit();

    let log = host.log_text();
    let slot = crab & 0xfff;
    let generation = crab >> 12;
    for want in [
        "[event-logger] info: frame 0: creature_spawned player #0.1".to_owned(),
        "[event-logger] info: frame 0: level_start piraka_bluff".to_owned(),
        format!("[event-logger] info: frame 1: creature_spawned crab_r #{slot}.{generation}"),
        format!(
            "[event-logger] info: frame 2: damage_applied the player by crab_r #{slot}.{generation}: 20 (type 0x1), health 100 -> 80"
        ),
        format!(
            "[event-logger] info: frame 2: damage_applied crab_r #{slot}.{generation} by the player: 40 (type 0x2), health 30 -> 0, killed"
        ),
        format!("[event-logger] info: frame 2: creature_removed crab_r #{slot}.{generation} (health 0, at 10 2 -5)"),
        "[event-logger] info: frame 3: level_exit piraka_bluff: 2 spawned, 1 removed, 2 hits".to_owned(),
    ] {
        assert!(log.contains(&want), "missing {want:?} in\n{log}");
    }
    let texts = host.texts();
    assert_eq!(texts.len(), 6, "{texts:?}");
    assert!(texts.iter().all(|t| t.len() <= 44), "{texts:?}");
    assert!(host.violations().is_empty(), "{:?}", host.violations());
}
