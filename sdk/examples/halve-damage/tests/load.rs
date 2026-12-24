//! halve-damage as a real cdylib in the mock host: the player's hits are halved, the odd half carried to
//! the next hit; other creatures' hits and cancelled hits are left alone; the config's percent applies.
#![cfg(unix)]

use bh_mock::{Host, sys};

fn load(host: &Host) {
    host.load_library(&bh_mock::built_library("halve_damage"), "halve-damage")
        .unwrap_or_else(|e| panic!("{e}\n{}", host.log_text()));
}

// One test: the library is loaded once per process, so its state is shared; the cases run in turn.
#[test]
fn halve_damage_in_the_mock_host() {
    the_player_takes_half();
    the_config_sets_the_share();
}

fn the_player_takes_half() {
    let host = Host::new();
    let player = host.spawn_named("player", 100, 100, [0.0; 3]);
    host.set_player(player);
    let crab = host.spawn_named("crab", 30, 30, [1.0, 0.0, 0.0]);
    load(&host);
    host.set_level(Some("piraka_bluff"));
    host.level_start();
    host.frame();

    assert_eq!(host.damage(player, crab, 20, 1).amount, 10);
    assert_eq!(host.creature_health(player), Some(90));
    // Odd hits: 5 -> 2 (half a point owed), then 5 -> 3: 5 of 10.
    assert_eq!(host.damage(player, crab, 5, 1).amount, 2);
    assert_eq!(host.damage(player, crab, 5, 1).amount, 3);
    assert_eq!(host.creature_health(player), Some(85));
    // Anyone else's hits are the game's.
    assert_eq!(host.damage(crab, player, 20, 1).amount, 20);
    assert_eq!(host.creature_health(crab), Some(10));
    host.render_2d();
    assert_eq!(host.texts(), ["halve-damage: 3 hits on the player, damage 30 -> 15"]);

    host.shutdown();
    let log = host.log_text();
    assert!(log.contains("[halve-damage] info: the player takes 50% of each hit"), "{log}");
    assert!(log.contains("[halve-damage] info: player hit 1: damage 20 -> 10 (type 0x1, frame 1)"), "{log}");
    assert!(log.contains("[halve-damage] info: shut down: 3 hits on the player, damage 30 -> 15"), "{log}");
    assert!(host.violations().is_empty(), "{:?}", host.violations());
}

fn the_config_sets_the_share() {
    let host = Host::new();
    host.set_config("halve-damage", "percent", sys::BH_CFG_INTEGER, "25");
    host.set_config("halve-damage", "on_screen", sys::BH_CFG_BOOLEAN, "false");
    let player = host.spawn_creature(100, [0.0; 3]);
    host.set_player(player);
    load(&host);
    assert_eq!(host.damage(player, 0, 40, 0).amount, 10);
    host.render_2d();
    assert!(host.texts().is_empty());
    assert!(host.log_text().contains("the player takes 25% of each hit"));
    host.shutdown();
}
