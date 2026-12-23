//! The hello plugin, built as a real cdylib, in the mock host: the way the game will load it.
#![cfg(unix)]

#[test]
fn hello_runs_in_the_mock_host() {
    let host = bh_mock::Host::new();
    host.set_level(Some("FrontEnd"));
    let player = host.spawn_creature(100, [1.0, 2.0, 3.0]);
    host.set_player(player);
    let id = host
        .load_library(&bh_mock::built_library("hello"), "hello")
        .unwrap_or_else(|e| panic!("{e}\n{}", host.log_text()));
    assert_eq!(host.subscriptions(id), 3);

    host.game_ready();
    for _ in 0..3 {
        host.run_frame();
    }
    assert_eq!(
        host.texts(),
        ["Hello from Rust: frame 3 in FrontEnd", "player health 100"]
    );

    host.set_level(Some("Hub"));
    host.run_frame();
    assert_eq!(host.texts(), ["Hello from Rust: frame 4 in Hub", "player health 100"]);

    // The player goes and another creature takes its slot: hello's kept handle is stale, not the new one.
    host.remove_creature(player);
    let other = host.spawn_creature(50, [0.0; 3]);
    assert_eq!(other & 0xfff, player & 0xfff, "the slot is reused");
    assert_ne!(other, player, "with a new generation");
    host.set_player(other);
    host.run_frame();
    assert_eq!(host.texts(), ["Hello from Rust: frame 5 in Hub", "player: gone"]);

    host.shutdown();
    let log = host.log_text();
    assert!(log.contains("[hello] info: loaded from plugins/hello/"), "{log}");
    assert!(log.contains("[hello] info: entered FrontEnd on frame 1"), "{log}");
    assert!(log.contains("[hello] info: entered Hub on frame 4"), "{log}");
    assert!(log.contains("[hello] info: shut down after 5 frames"), "{log}");
    assert!(host.violations().is_empty(), "{:?}", host.violations());
}
