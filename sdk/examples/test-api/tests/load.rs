//! test-api as a real cdylib in the mock host: every check it makes in the game passes here, the cancel
//! cancels, and its deliberate panic disables it.
#![cfg(unix)]

use bh_mock::Host;

#[test]
fn test_api_in_the_mock_host() {
    let host = Host::new();
    let player = host.spawn_named("player", 100, 100, [0.0; 3]);
    host.set_player(player);
    let crab = host.spawn_named("crab", 30, 30, [1.0, 0.0, 0.0]);
    host.add_shootable("door_lock", [1.0, 2.0, 3.0], 3);
    host.add_shootable("crate", [4.0, 5.0, 6.0], 1);
    let me = host
        .load_library(&bh_mock::built_library("test_api"), "test-api")
        .unwrap_or_else(|e| panic!("{e}\n{}", host.log_text()));
    host.set_level(Some("piraka_bluff"));
    host.level_start();
    host.frame();
    host.render_2d();
    assert_eq!(host.texts(), ["test-api: 0 stale, 0 cancelled"]);

    // A creature removed: readable in its event, stale on the next frame.
    let gone = host.spawn_named("bat", 10, 10, [2.0, 0.0, 0.0]);
    host.remove_creature(gone);
    host.frame();
    // A shootable hit, read only.
    assert_eq!(host.shootable_damage(host.add_shootable("barrel", [0.0; 3], 2), crab, 1, 1).amount, 1);
    // The first hit on the player is cancelled; others' hits are not.
    assert_eq!(host.damage(player, crab, 20, 1).cancel, 1);
    assert_eq!(host.creature_health(player), Some(100));
    assert_eq!(host.damage(crab, player, 5, 1).cancel, 0);
    host.level_exit();
    // The next level: new creatures (the old handles are stale, which test-api checks at level_start).
    let player = host.spawn_named("player", 100, 100, [0.0; 3]);
    host.set_player(player);
    let crab = host.spawn_named("crab", 30, 30, [1.0, 0.0, 0.0]);
    host.set_level(Some("piraka_bluff"));
    host.level_start();
    // The second cancel arms the panic, the next frame panics, and the host disables it.
    assert_eq!(host.damage(player, crab, 20, 1).cancel, 1);
    host.frame();
    let log = host.log_text();
    assert!(!log.contains("FAIL"), "{log}");
    for want in [
        "ok: level piraka_bluff has 2 shootables; find_shootable(\"door_lock\") is the first",
        "ok: level_exit piraka_bluff: 1 creature handles stale after creature_removed, 1 lines drawn, 1 hits on \
         the player cancelled, 1 shootable hits",
        "handles kept at level_exit are stale at level_start piraka_bluff",
        "shootable hit 1: barrel for 1",
        "the deliberate panic after 2 cancelled hits",
    ] {
        assert!(log.contains(want), "no {want:?} in\n{log}");
    }
    assert!(!host.is_enabled(me), "{log}");
}
